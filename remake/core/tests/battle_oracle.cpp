// The battle's numbers, the original against the core (docs/plano-remake-batalha.md, task 14).
//   battle_oracle hits <hits.jsonl>... --base DIR
// Each line remake/tools/battle_probe.py hits wrote is one call of the original's damage function
// (ov019:0x0211C468 [A]): the two fighters as the battle had them, the move, the field, the adjustment, the channel-216
// draws and the target's HP after. The core's damage() gets the same fighters and draws, with the move and the tables
// of the base layer's battle.json, and must give the same HP; the layer's move with the same index must have the
// fields the battle used; on a hit whose status was drawn, status_lands must say what the original did. Needs at
// least 300 hits, with a special, a critical, one without damage and the field for and against.
//   battle_oracle rewards <rewards.json> --base DIR
// What remake/tools/battle_probe.py rewards saw around a free battle, the Ace of Spring and a free battle with the
// hunger running: the core's farm gets the record and the state from before, with the counters as the farm was left
// (the result's sheet: nothing writes them in a battle), and the battle's end goes through finish (the title) or
// apply_result, the prize and come_home (the free battle: the core draws its own day's teams, so the original's team
// is not one of its offers), with the original's winner and its final HP and TP. When the base opens again, the units
// the original kept for it (state + 0xC4), the minute the farm was left at, the stage clock, the waste counter, the
// satiety and the time to the next hunger drop must match come_home's; then battles, wins, fame, stress, HP, TP,
// money, the title and the farm's minutes at home. The counters at home are not compared: the base's ticks after it
// opens run from its frames in the original and on odd minutes in the core. The injury at home is drawn by each side
// with its own generator and is not compared.
// Exits 77 without the files, 1 on a difference.
#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#include "battle_data.hpp"
#include "damage.hpp"
#include "farm_json.hpp"
#include "growth_data.hpp"
#include "json.hpp"
#include "species.hpp"
#include "titles.hpp"

using namespace remake;
using namespace remake::core;

namespace {

int failures = 0;
#define CHECK(cond)                                                                    \
    do {                                                                               \
        if (!(cond)) {                                                                 \
            std::fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond); \
            failures++;                                                                \
        }                                                                              \
    } while (0)

constexpr uint32_t kMoves = 0x020D13C4, kMoveSize = 0x68;  // arm9: the move table (docs/rom-facts.md, "Golpes")
constexpr int64_t kUntouchableState = 0x17;  // the fighter's +0x168 while a reaction plays (battle_probe.py)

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

FighterState fighter(const json::Value& v) {
    FighterState f;
    const auto& levels = v.find("levels")->items();
    for (size_t k = 0; k < f.levels.size() && k < levels.size(); k++) f.levels[k] = uint32_t(levels[k].as_int());
    f.buff = uint32_t(num(v, "buff"));
    f.buff2 = uint32_t(num(v, "buff2"));
    f.type = uint32_t(num(v, "type"));
    f.crit_level = uint32_t(num(v, "crit_level"));
    f.hp = int32_t(num(v, "hp"));
    f.max_hp = int32_t(num(v, "max_hp"));
    return f;
}

struct Seen {
    uint32_t compared = 0, specials = 0, criticals = 0, no_damage = 0, field_for = 0, field_against = 0;
    uint32_t statuses = 0, adjusted = 0, buffed = 0, skipped = 0, wrong = 0;
};

bool field_sign(const BattleTables& t, uint32_t type, uint32_t field, int sign) {
    if (type >= t.field_by_type.size() || field >= t.field_by_type[type].size()) return false;
    return sign > 0 ? t.field_by_type[type][field] > 0 : t.field_by_type[type][field] < 0;
}

// One call: false when the core differs.
bool one(const BattleData& data, const json::Value& hit, Seen& seen, const std::string& where) {
    const json::Value& a = *hit.find("attacker");
    const json::Value& t = *hit.find("target");
    const json::Value& m = *hit.find("move");
    const int64_t hp = num(t, "hp"), max_hp = num(t, "max_hp"), after = num(hit, "hp_after");
    const int64_t cls = num(m, "class");
    const auto report = [&](const char* what, int64_t want) {
        if (seen.wrong++ < 20)
            std::fprintf(stderr, "%s: %s: HP %lld -> %lld, the core says %lld\n", where.c_str(), what, (long long)hp,
                         (long long)after, (long long)want);
        return false;
    };
    // the paths the damage does not take (battle_probe.py, expected): a fallen target, a move of no class, a support
    // move (the battle's own, task 11) and a target playing a reaction
    if (hp < 1 || cls < 0 || cls > 2) return after == hp || report("nothing", hp);
    if (cls == 2) {
        seen.skipped++;
        return true;
    }
    const int64_t state = num(t, "state"), reaction = num(t, "reaction"), x17c = num(t, "x17c");
    const bool reacting = state == kUntouchableState && reaction != 0 && reaction != 1 && reaction != 2 &&
                          !(reaction >= 9 && reaction <= 12);
    if (reacting || (x17c - 0x12 >= 0 && x17c - 0x12 < 4)) return after == hp || report("untouchable", hp);
    // the layer's move with the battle's index, and its fields
    const int64_t address = num(m, "address");
    if ((address - kMoves) % kMoveSize != 0) return report("move outside the table", -1);
    const Move* move = data.move("move_" + std::to_string((address - kMoves) / kMoveSize));
    if (!move) return report("move not in the layer", -1);
    const bool fields = int64_t(move->power) == num(m, "power") && int64_t(move->cls) == cls &&
                        int64_t(move->element) == num(m, "element") && int64_t(move->status) == num(m, "status") &&
                        int64_t(move->kind) == num(m, "kind");
    if (!fields) return report("the layer's move differs", -1);
    const FighterState attacker = fighter(a), target = fighter(t);
    const uint32_t field = uint32_t(num(hit, "field"));
    const int32_t adjust = int32_t(num(hit, "adjust"));
    std::vector<int64_t> draws;
    std::vector<std::string> sites;
    for (const auto& d : hit.find("draws")->items()) draws.push_back(d.as_int());
    for (const auto& s : hit.find("draw_sites")->items()) sites.push_back(s.as_string());
    const bool drew = !sites.empty() && (sites[0] == "crit" || sites[0] == "variation");
    const DamageResult r = damage(data.tables(), attacker, target, *move, field, adjust,
                                  drew ? uint32_t(draws[0]) : 0, drew && draws.size() > 1 ? uint32_t(draws[1]) : 0);
    if (r.no_damage == drew) return report(r.no_damage ? "drew on no damage" : "no draws on damage", -1);
    int64_t want = hp;
    if (num(m, "kind") != 5) {
        want = hp - r.amount;
        if (want < 1) want = 0;
        want = std::min(want, max_hp);
    }
    seen.compared++;
    seen.specials += cls == 1 && !r.no_damage;
    seen.criticals += r.critical;
    seen.no_damage += r.no_damage;
    seen.field_for += field_sign(data.tables(), attacker.type, field, +1);
    seen.field_against += field_sign(data.tables(), target.type, field, -1);
    seen.adjusted += adjust != 100;
    seen.buffed += attacker.buff != 0 || attacker.buff2 != 0 || target.buff != 0;
    if (want != after) return report(r.critical ? "critical" : r.no_damage ? "no damage" : "damage", want);
    // the status, when the original drew it: lands below the chance it read
    for (size_t k = 0; k < sites.size() && k < draws.size(); k++)
        if (sites[k] == "status") {
            const bool original = draws[k] < num(hit, "status_chance");
            seen.statuses++;
            if (!hit.find("status_chance")) return report("status without its chance", -1);
            if (status_lands(data.tables(), attacker, target, *move, uint32_t(draws[k])) != original)
                return report("status", -1);
        }
    return true;
}

int run_hits(const BattleData& data, const std::vector<std::string>& files) {
    Seen seen;
    for (const std::string& file : files) {
        std::ifstream in(file);
        std::string line;
        size_t n = 0;
        while (std::getline(in, line)) {
            n++;
            const auto v = json::parse(line);
            if (!v || !v->find("hit")) continue;
            CHECK(one(data, *v->find("hit"), seen, file + ":" + std::to_string(n)));
        }
    }
    std::printf("%u hits compared (%u specials, %u critical, %u without damage, field for %u and against %u, "
                "%u adjusted, %u with a buff, %u statuses drawn); %u support moves left to the battle; %u different\n",
                seen.compared, seen.specials, seen.criticals, seen.no_damage, seen.field_for, seen.field_against,
                seen.adjusted, seen.buffed, seen.statuses, seen.skipped, seen.wrong);
    CHECK(seen.compared >= 300 && seen.specials > 0 && seen.criticals > 0 && seen.no_damage > 0 &&
          seen.field_for > 0 && seen.field_against > 0 && seen.adjusted > 0 && seen.buffed > 0);
    return failures ? 1 : 0;
}

// The core's farm as the original had it before the battle: its first Digimon and the money, at `minutes`.
Farm farm_before(const SpeciesTable& t, const json::Value& before, uint32_t minutes) {
    std::string error;
    Farm f = *new_game(t, error);
    Digimon& d = f.digimon[0];
    const int64_t index = num(before, "species");
    for (const Species& s : t.all())
        if (s.index && int64_t(*s.index) == index) {
            d.species = s.id;
            d.stage = s.stage;
        }
    d.hp = uint32_t(num(before, "hp"));
    d.tp = uint32_t(num(before, "tp"));
    d.max_hp = uint32_t(num(before, "max_hp"));
    d.max_tp = uint32_t(num(before, "max_tp"));
    d.battles = uint32_t(num(before, "battles"));
    d.wins = uint32_t(num(before, "wins"));
    d.renown = uint32_t(num(before, "renown"));
    d.stress = uint32_t(num(before, "stress"));
    d.injured = num(before, "injured") != 0;
    d.care_mistakes = uint32_t(num(before, "care_mistakes"));
    apply_species(d, t);
    f.money = uint32_t(num(before, "money"));
    f.clock.minutes = minutes;
    return f;
}

// The time to the next hunger drop of an original's sheet: 360 - +0x17C while the time since the meal runs (under
// 240), then 120 - +0x178 (negative after a battle shorter than the hunger left, rom-facts "Os minutos da luta").
int64_t until_drop(const json::Value& sheet) {
    const int64_t since_meal = num(sheet, "since_meal");
    return since_meal < 240 ? int64_t(kHungerAfterMeal) - since_meal : 120 - num(sheet, "hunger_phase");
}

// The first Digimon's counters as an original's sheet has them.
void set_counters(Digimon& d, const json::Value& sheet) {
    d.stage_clock = uint32_t(num(sheet, "stage_clock"));
    d.since_waste = uint32_t(num(sheet, "since_waste"));
    d.satiety = uint32_t(num(sheet, "satiety"));
    d.next_hunger = uint32_t(int64_t(d.stage_clock) + until_drop(sheet));
}

int run_rewards(const BattleData& data, const GrowthData& growth, const std::string& file) {
    const auto doc = json::parse(read_text(file));
    if (!doc) {
        std::fprintf(stderr, "%s: not JSON\n", file.c_str());
        return 1;
    }
    for (const char* name : {"free", "title", "hungry"}) {
        const json::Value* c = doc->find(name);
        const json::Value* home_sheet = c ? c->find("sheet_home") : nullptr;
        if (!c || !c->find("after") || !c->find("hp_result") || !home_sheet || home_sheet->type() != json::Value::Type::Object) {
            std::fprintf(stderr, "%s: no battle, or no sheet when the base opened\n", name);
            failures++;
            continue;
        }
        const json::Value& before = *c->find("before");
        const json::Value& after = *c->find("after");
        const uint32_t start = uint32_t(num(*c, "minutes_at_start")), end = uint32_t(num(*c, "minutes_result"));
        Farm f = farm_before(data.species(), before, start);
        set_counters(f.digimon[0], *c->find("sheet_result"));
        BattleResult r;
        r.player_won = num(*c, "won_flag") != 0;
        // the counter's frames: the farm's minutes from the start to the result are (frames + 600) / 25 (rom-facts)
        r.ticks = end > start + 24 ? (end - start) * 25 - 600 : 0;
        // when the base opens again: come_home from the farm as it was left (the rewards do not touch the counters)
        Farm home = f;
        const uint32_t left = minute_of_day(home.clock);
        come_home(home, growth, r.ticks);
        const Digimon& h = home.digimon[0];
        struct Pair {
            const char* what;
            int64_t original, core;
        };
        const Pair at_home[] = {{"left at", num(*c, "left_at"), left},
                                {"units", num(*c, "away_units"), away_units(left, battle_clock(r.ticks))},
                                {"stage clock", num(*home_sheet, "stage_clock"), h.stage_clock},
                                {"waste counter", num(*home_sheet, "since_waste"), h.since_waste},
                                {"satiety", num(*home_sheet, "satiety"), h.satiety},
                                {"next drop", until_drop(*home_sheet), int64_t(h.next_hunger) - int64_t(h.stage_clock)}};
        bool same_home = true;
        for (const Pair& p : at_home)
            if (p.original != p.core) {
                std::fprintf(stderr, "%s: base opened: %s original %lld, core %lld\n", name, p.what,
                             (long long)p.original, (long long)p.core);
                same_home = false;
            }
        std::printf("%s: left at %u, %u minutes, %u units; when the base opened: stage clock %u, waste counter %u, "
                    "satiety %u%s\n", name, left, battle_clock(r.ticks), away_units(left, battle_clock(r.ticks)),
                    h.stage_clock, h.since_waste, h.satiety, same_home ? "; the same as the original" : "");
        CHECK(same_home);
        const int32_t hp = int32_t(c->find("hp_result")->find("0")->items()[0].as_int());
        const int32_t tp = int32_t(c->find("tp_result")->find("0")->items()[0].as_int());
        // the result screen comes after ov019:0x02115C90, which already put a fallen fighter's HP at 1: an HP of 1
        // is taken as a fall (a fighter left with exactly 1 HP would read the same)
        r.player.push_back({0, hp, tp, hp <= 1});
        const uint32_t kind = uint32_t(num(*c, "battle_kind"));
        std::string title;
        if (std::string(name) == "title") {
            title = "title_" + std::to_string(num(*c, "title"));
            EntryRefusal why = EntryRefusal::None;
            const auto setup = prepare(f, data, title, {0}, {}, why);
            if (!setup) {
                std::fprintf(stderr, "title: the core refuses %s (%d)\n", title.c_str(), int(why));
                failures++;
                continue;
            }
            CHECK(finish(f, data, growth, title, *setup, r).refusal == Refusal::None);
        } else {
            std::vector<Event> events;
            apply_result(f, kind, -1, r, events);
            if (r.player_won) f.money += uint32_t(num(*c, "prize"));  // the team's prize, as the game set it
            come_home(f, growth, r.ticks);
            f.step(kMinutesToBase, &growth);
        }
        const Digimon& d = f.digimon[0];
        const bool title_won = std::any_of(f.titles_won.begin(), f.titles_won.end(),
                                           [&](const TitleWin& w) { return w.id == title; });
        const Pair pairs[] = {{"battles", num(after, "battles"), d.battles}, {"wins", num(after, "wins"), d.wins},
                              {"fame", num(after, "renown"), d.renown},     {"stress", num(after, "stress"), d.stress},
                              {"HP", num(after, "hp"), d.hp},               {"TP", num(after, "tp"), d.tp},
                              {"money", num(after, "money"), f.money},
                              {"title", num(after, "ace_won") != 0 && !title.empty(), title_won},
                              {"minutes", num(after, "minutes"), f.clock.minutes}};
        bool same = true;
        for (const Pair& p : pairs)
            if (p.original != p.core) {
                std::fprintf(stderr, "%s: %s original %lld, core %lld\n", name, p.what, (long long)p.original,
                             (long long)p.core);
                same = false;
            }
        std::printf("%s (kind %u, %s): battles %u wins %u fame %u stress %u HP %u TP %u money %u%s\n", name, kind,
                    r.player_won ? "won" : "lost", d.battles, d.wins, d.renown, d.stress, d.hp, d.tp, f.money,
                    same ? "; the same as the original" : "");
        CHECK(same);
    }
    return failures ? 1 : 0;
}

}  // namespace

int main(int argc, char** argv) {
    std::vector<std::string> files;
    std::string base, mode = argc > 1 ? argv[1] : "";
    for (int i = 2; i < argc; i++) {
        if (std::string(argv[i]) == "--base" && i + 1 < argc) base = argv[++i];
        else files.push_back(argv[i]);
    }
    if ((mode != "hits" && mode != "rewards") || base.empty() || files.empty()) {
        std::fprintf(stderr, "usage: battle_oracle hits <hits.jsonl>... --base DIR | rewards <rewards.json> --base DIR\n");
        return 2;
    }
    const std::filesystem::path data_dir = std::filesystem::path(base) / "data";
    for (const std::string& f : files)
        if (!std::filesystem::exists(f)) {
            std::printf("skipped: %s not found\n", f.c_str());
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
    const auto data = BattleData::load(read_text(data_dir / "battle.json"), read_text(data_dir / "titles.json"),
                                       *species, error);
    if (!data) {
        std::fprintf(stderr, "battle data: %s\n", error.c_str());
        return 1;
    }
    if (mode == "hits") return run_hits(*data, files);
    const auto growth = GrowthData::load(read_text(data_dir / "evolutions.json"), read_text(data_dir / "facilities.json"),
                                         read_text(data_dir / "rules.json"), *species, error);
    if (!growth) {
        std::fprintf(stderr, "growth: %s\n", error.c_str());
        return 1;
    }
    return run_rewards(*data, *growth, files[0]);
}
