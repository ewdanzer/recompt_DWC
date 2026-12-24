// The battle's statistics, the port against the core (docs/plano-remake-batalha.md, task 15; docs/desenho-remake-
// batalha.md, "Movimento, alvo e ritmo").
//   battle_stats <stats_port.json> --base DIR [--seeds 200] [--events]
// remake/tools/battle_stats.py fought six match-ups on the port, 20 seeds each, with the numbers it defines (the
// nine battle levels, HP, TP, strategy and nature of every fighter, and the field) and wrote the teams the battle
// had (species and SP by slot), the winner and the counter's frames when it stopped. The core fights each match-up
// with the same fighters and 200 seeds of its own generator. The walking, the reach and the target are the remake's
// (battle.cpp's Pace), so the battles are compared by their statistics:
//   - the player's wins within kWinPoints points of the port's;
//   - the median length within kLengthShare of the port's;
//   - a match-up with a strong side: that side wins kStrongWins or more in both.
// Prints the table (with --events, also the hits of each match-up's first core battle, for the calibration); exits 77
// without the files, 1 out of the tolerances or when a match-up cannot be built.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "battle.hpp"
#include "battle_data.hpp"
#include "damage.hpp"
#include "growth_data.hpp"
#include "json.hpp"
#include "species.hpp"

using namespace remake;
using namespace remake::core;

namespace {

constexpr double kWinPoints = 15.0, kLengthShare = 0.25, kStrongWins = 0.90;  // the design's tolerances

std::string read_text(const std::filesystem::path& p) {
    std::ifstream in(p, std::ios::binary);
    std::stringstream s;
    s << in.rdbuf();
    return s.str();
}

int64_t num(const json::Value& v, const char* key) {
    const json::Value* x = v.find(key);
    return x ? x->as_int() : 0;
}

// The original numbers the strategy 0 more specials, 1 more normals, 2 more SP (rom-facts "Escolha da ação").
Strategy strategy_of(int64_t original) {
    return original == 0 ? Strategy::Special : original == 2 ? Strategy::Support : Strategy::Normal;
}

// The values whose levels (arm9:0x020636A8, battle_levels) are the record's nine: each level's own row of the stat
// table. Fails when a level is past the table or a repeated row would give a higher level.
bool fill(Combatant& c, const json::Value& spec, const Rules& rules, std::string& error) {
    std::array<uint32_t, 9> levels{};
    const auto& items = spec.find("levels")->items();
    if (items.size() != 9) {
        error = "levels: 9 wanted";
        return false;
    }
    for (size_t k = 0; k < 9; k++) {
        levels[k] = uint32_t(items[k].as_int());
        if (levels[k] >= rules.stat_table.size()) {
            error = "level past the stat table";
            return false;
        }
    }
    constexpr size_t kAttack = 2, kDefense = 3, kWisdom = 4, kSpeed = 5, kAp = 6;  // hp tp attack defense ...
    const auto value = [&](size_t level, size_t column) { return rules.stat_table[levels[level]][column]; };
    c.attack = value(0, kAttack);
    c.defense = value(1, kDefense);
    c.wisdom = value(2, kWisdom);
    c.speed = value(3, kSpeed);
    // the record's AP order is heat cold darkness light thunder; the farm's heat cold thunder light darkness
    c.ap = {int32_t(value(4, kAp)), int32_t(value(5, kAp)), int32_t(value(8, kAp)), int32_t(value(7, kAp)),
            int32_t(value(6, kAp))};
    if (battle_levels(rules, c.attack, c.defense, c.wisdom, c.speed, c.ap) != levels) {
        error = "the stat table gives other levels for these values";
        return false;
    }
    c.hp = c.max_hp = uint32_t(num(spec, "hp"));
    c.tp = c.max_tp = uint32_t(num(spec, "tp"));
    c.strategy = strategy_of(num(spec, "strategy"));
    c.nature = uint32_t(num(spec, "nature"));
    return true;
}

std::string median_of(std::vector<uint32_t> v) {
    if (v.empty()) return "-";
    std::sort(v.begin(), v.end());
    return std::to_string(v[v.size() / 2]);
}

struct Stats {
    uint32_t battles = 0, won = 0, time_up = 0;
    std::vector<uint32_t> lengths;
    std::array<std::vector<uint32_t>, 2> taken;  // the hits each side took, a battle (the port's: HP drops)
    double wins() const { return battles ? 100.0 * won / battles : 0.0; }
    double median() const {
        if (lengths.empty()) return 0;
        std::vector<uint32_t> v = lengths;
        std::sort(v.begin(), v.end());
        return v.size() % 2 ? v[v.size() / 2] : (v[v.size() / 2 - 1] + v[v.size() / 2]) / 2.0;
    }
};

const Species* by_index(const SpeciesTable& t, int64_t index) {
    for (const Species& s : t.all())
        if (s.index && int64_t(*s.index) == index) return &s;
    return nullptr;
}

}  // namespace

int main(int argc, char** argv) {
    std::string file, base;
    uint32_t seeds = 200;
    bool events = false;
    uint32_t trace = 0;  // --trace N: every tick of the first core battle up to N, each fighter's place and anim
    for (int i = 1; i < argc; i++) {
        const std::string a = argv[i];
        if (a == "--base" && i + 1 < argc) base = argv[++i];
        else if (a == "--seeds" && i + 1 < argc) seeds = uint32_t(std::atoi(argv[++i]));
        else if (a == "--events") events = true;
        else if (a == "--trace" && i + 1 < argc) trace = uint32_t(std::atoi(argv[++i]));
        else file = a;
    }
    if (file.empty() || base.empty() || seeds == 0) {
        std::fprintf(stderr, "usage: battle_stats <stats_port.json> --base DIR [--seeds N]\n");
        return 2;
    }
    const std::filesystem::path data_dir = std::filesystem::path(base) / "data";
    if (!std::filesystem::exists(file)) {
        std::printf("skipped: %s not found\n", file.c_str());
        return 77;
    }
    if (!std::filesystem::exists(data_dir / "battle.json")) {
        std::printf("skipped: no base layer in %s\n", base.c_str());
        return 77;
    }
    std::string error;
    const auto species = SpeciesTable::load(read_text(data_dir / "species.json"), error);
    if (!species) {
        std::fprintf(stderr, "species: %s\n", error.c_str());
        return 1;
    }
    const auto data =
        BattleData::load(read_text(data_dir / "battle.json"), read_text(data_dir / "titles.json"), *species, error);
    const auto growth = data ? GrowthData::load(read_text(data_dir / "evolutions.json"),
                                                read_text(data_dir / "facilities.json"),
                                                read_text(data_dir / "rules.json"), *species, error)
                             : std::nullopt;
    if (!data || !growth) {
        std::fprintf(stderr, "base layer: %s\n", error.c_str());
        return 1;
    }
    const auto doc = json::parse(read_text(file));
    if (!doc || !doc->find("matchups")) {
        std::fprintf(stderr, "%s: not the port's statistics\n", file.c_str());
        return 1;
    }
    int failures = 0;
    std::printf("%-20s %13s %13s %15s %15s\n", "match-up", "wins port", "wins core", "median port", "median core");
    for (const json::Value& m : doc->find("matchups")->items()) {
        const std::string name = m.find("name")->as_string();
        Stats port, core;
        const json::Value* teams = nullptr;
        for (const json::Value& r : m.find("runs")->items()) {
            if (!r.find("result") || !r.find("result")->as_bool()) continue;
            port.battles++;
            port.won += r.find("won")->as_bool();
            port.lengths.push_back(uint32_t(num(r, "counter")));
            if (const json::Value* changes = r.find("changes")) {
                std::array<uint32_t, 2> n{};
                for (const json::Value& c : changes->items())
                    if (c.items().size() == 4 && c.items()[3].as_int() < 0) n[size_t(c.items()[1].as_int() & 1)]++;
                for (size_t s = 0; s < 2; s++) port.taken[s].push_back(n[s]);
            }
            if (!teams) teams = r.find("teams");
        }
        if (!teams || port.battles == 0) {
            std::printf("%s: no battle of the port ended\n", name.c_str());
            failures++;
            continue;
        }
        BattleSetup setup;
        bool built = true;
        const char* sides[2] = {"player", "opponents"};
        for (size_t side = 0; side < 2 && built; side++) {
            const auto& specs = m.find(sides[side])->items();
            const auto& team = teams->items()[side].items();
            for (size_t k = 0; k < specs.size() && built; k++) {
                Combatant c;
                const Species* s = k < team.size() ? by_index(*species, num(team[k], "species")) : nullptr;
                if (!s) {
                    error = "the species of the port's team is not in the base layer";
                    built = false;
                    break;
                }
                c.species = s->id;
                const auto& sp = team[k].find("sp")->items();
                c.sp = {uint32_t(sp[0].as_int()), uint32_t(sp[1].as_int())};
                built = fill(c, specs[k], growth->rules(), error);
                setup.sides[side].push_back(c);
            }
        }
        setup.field = uint32_t(num(m, "field"));
        if (!built) {
            std::printf("%s: %s\n", name.c_str(), error.c_str());
            failures++;
            continue;
        }
        for (uint32_t k = 0; k < seeds; k++) {
            setup.seed = 0x5eed000000000000ull + k;
            auto b = Battle::start(setup, *data, growth->rules(), error);
            if (!b) {
                std::printf("%s: %s\n", name.c_str(), error.c_str());
                failures++;
                break;
            }
            std::vector<BattleEvent> all;
            while (!b->over()) {
                const auto t = b->tick();
                all.insert(all.end(), t.begin(), t.end());
                if (trace && k == 0 && b->ticks() <= trace) {
                    std::printf("  %s %4u", name.c_str(), b->ticks());
                    for (const FighterView& v : b->view())
                        std::printf(" | x %5.2f y %5.2f anim %d hp %d", v.x / 4096.0, v.y / 4096.0, int(v.anim), v.hp);
                    std::printf("\n");
                }
            }
            if (events && k == 0)
                for (const BattleEvent& e : all)
                    if (e.kind == BattleEventKind::Hit || e.kind == BattleEventKind::Support)
                        std::printf("  %s tick %u: %d -> %d %s %d\n", name.c_str(), e.tick, e.actor, e.target,
                                    e.move.c_str(), e.amount);
            const BattleResult r = b->result();
            std::array<uint32_t, 2> n{};
            for (const BattleEvent& e : all)
                if (e.kind == BattleEventKind::Hit && e.target >= 0)
                    n[e.target < int32_t(setup.sides[0].size()) ? 0 : 1]++;
            for (size_t s = 0; s < 2; s++) core.taken[s].push_back(n[s]);
            core.battles++;
            core.won += r.player_won;
            core.time_up += r.time_up;
            core.lengths.push_back(r.ticks);
        }
        if (core.battles == 0) continue;
        const bool wins_ok = std::fabs(port.wins() - core.wins()) <= kWinPoints;
        const bool length_ok = std::fabs(core.median() - port.median()) <= kLengthShare * port.median();
        bool strong_ok = true;
        if (const json::Value* strong = m.find("strong")) {
            const bool player = strong->as_string() == "player";
            const auto share = [&](const Stats& s) { return (player ? s.won : s.battles - s.won) / double(s.battles); };
            strong_ok = share(port) >= kStrongWins && share(core) >= kStrongWins;
        }
        std::printf("%-20s %12.0f%% %12.0f%% %15.0f %15.0f  %s%s%s (core time up %u)\n", name.c_str(), port.wins(),
                    core.wins(), port.median(), core.median(), wins_ok ? "" : "[wins] ", length_ok ? "" : "[length] ",
                    strong_ok ? "" : "[strong side]", core.time_up);
        std::printf("%-20s hits taken (median): player %s port, %s core; opponents %s port, %s core\n", "",
                    median_of(port.taken[0]).c_str(), median_of(core.taken[0]).c_str(),
                    median_of(port.taken[1]).c_str(), median_of(core.taken[1]).c_str());
        failures += !wins_ok + !length_ok + !strong_ok;
    }
    std::printf(failures ? "battle statistics: %d out of the tolerances\n" : "battle statistics: within the tolerances\n",
                failures);
    return failures ? 1 : 0;
}
