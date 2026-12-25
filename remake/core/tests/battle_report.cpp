// How long a Rookie trains before it wins its first title half the time (docs/plano-remake-batalha.md, task 19). A
// report, not a test: nothing is asked of the number; it goes to docs/notes/batalha.md.
//   battle_report --base DIR [--species agumon] [--title ID] [--seeds 200] [--days 60] [--orders greedy]
//                 [--strategy normal|special|support]
// With the real base layer (DIR/data/*.json): the new game's farm (the slice's facilities), its Digimon made a Rookie of
// the Botamon line at the start of its species' ranges (as a hatching sets them, evolution.cpp), full. Each day it trains
// 6 sessions in the slice's facility whose preview raises attack and defense the most (the weighted middle of each
// outcome's ranges), and before them it tries the first title of the year open to a Rookie at rank 0 (in calendar
// order) with `seeds` battles of the core, from a copy of the farm on that title's day: the farm never fights. The
// report's own simplifications (the remake's, not the original's): the Digimon is full for each try (as after the
// infirmary), a session refused as too weak is preceded by a refill (the infirmary again), the day passes without
// growth data (no evolution, no deadline: the Rookie stays), and the stock is topped up. Prints a line a day and the
// first day with 50 % of wins or more; exits 77 without the base layer, 1 when the data cannot be read. With
// `--orders greedy` each battle is also fought with the calibration's greedy orders (order_policy.hpp, b2's ruler:
// docs/desenho-remake-ordens.md), in a second column with the mean of the orders given; the days go on until both
// columns have reached half. `--strategy` is the one the Digimon enters with (normal by default).
//   battle_report --base DIR --event qualifiers|championship [--seeds 200]
// The event's balance (docs/plano-remake-campeonato.md, task 9), a measure: nothing changes. For each round, the chance
// of winning it (the mean over the round's teams, `seeds` battles each) for the strongest species of each stage
// (Champion, Ultimate, Mega: the largest sum of the top of its attack, defense, wisdom and speed ranges) alone and the
// three as a trio, all at the level of the round's highest model (its attributes copied: the largest attack + defense
// + wisdom + speed); then the whole event through the core (the draws, the rewards and the recovery between rounds),
// `seeds` runs, at the level of the event's highest model, with how many rounds each run won.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

#include "battle.hpp"
#include "battle_data.hpp"
#include "calendar.hpp"
#include "events.hpp"
#include "farm_json.hpp"
#include "growth_data.hpp"
#include "order_policy.hpp"
#include "species.hpp"
#include "titles.hpp"
#include "training.hpp"

using namespace remake::core;

namespace {

constexpr uint32_t kSessionsPerDay = 6, kRookie = 3;
constexpr double kHalf = 0.5;

std::string read_text(const std::filesystem::path& p) {
    std::ifstream in(p, std::ios::binary);
    std::stringstream s;
    s << in.rdbuf();
    return s.str();
}

void set(Digimon& d, Category c, int64_t v) {
    const uint32_t u = uint32_t(std::max<int64_t>(v, 0));
    switch (c) {
        case Category::Hp: d.max_hp = u; break;
        case Category::Tp: d.max_tp = u; break;
        case Category::Attack: d.attack = u; break;
        case Category::Defense: d.defense = u; break;
        case Category::Wisdom: d.wisdom = u; break;
        case Category::Speed: d.speed = u; break;
        case Category::Heat: d.heat = int32_t(v); break;
        case Category::Cold: d.cold = int32_t(v); break;
        case Category::Thunder: d.thunder = int32_t(v); break;
        case Category::Light: d.light = int32_t(v); break;
        case Category::Darkness: d.darkness = int32_t(v); break;
        default: break;
    }
}

// The expected attack + defense of one session: each outcome's weight times the middle of its attack and defense
// ranges (the fail weight changes nothing).
double attack_defense(const TrainingPreview& p) {
    double sum = 0;
    for (const OutcomePreview& o : p.outcomes)
        for (const GainRange& g : o.gains)
            if (g.category == Category::Attack || g.category == Category::Defense)
                sum += o.weight * (g.low + g.high) / 2.0;
    return sum / 100.0;
}

// The first title of the year (spring day 1 on) open to a Rookie at rank 0 (not the tutorial's battle).
const Title* first_rookie_title(const BattleData& data) {
    const Title* best = nullptr;
    for (const Title& t : data.titles()) {
        if (t.index >= kYearTitles || t.group != 0 || t.min_stage > kRookie || t.max_stage < kRookie) continue;
        const uint32_t when = t.season * kDaysPerSeason + t.day;
        if (!best || when < best->season * kDaysPerSeason + best->day) best = &t;
    }
    return best;
}

struct Wins {
    int plain = 0, greedy = 0;  // -1: the entry was refused
    uint32_t orders = 0;        // the greedy orders accepted, over every seed
};

// Wins of `seeds` battles from a copy of `f` on the title's day, its Digimon full, and with `orders` the same battles
// fought with the greedy orders.
Wins wins(const Farm& f, const BattleData& data, const GrowthData& growth, const Title& t, uint32_t seeds, bool orders,
          Strategy strategy, std::string& why) {
    Farm g = f;
    g.clock.minutes = (t.season * kDaysPerSeason + t.day - 1) * kMinutesPerDay + t.start_minute;
    g.money = std::max(g.money, t.fee);
    Digimon& d = g.digimon[0];
    d.hp = d.max_hp;
    d.tp = d.max_tp;
    d.injured = d.resting = false;
    EntryRefusal refusal = EntryRefusal::None;
    const auto setup = prepare(g, data, t.id, {0}, {strategy}, refusal);
    Wins w;
    if (!setup) {
        why = "entry refused (" + std::to_string(int(refusal)) + ")";
        w.plain = -1;
        return w;
    }
    for (uint32_t s = 0; s < seeds; s++) {
        BattleSetup one = *setup;
        one.seed = 0x9E3779B97F4A7C15ull * (s + 1);
        auto battle = Battle::start(one, data, growth.rules(), why);
        if (!battle) {
            w.plain = -1;
            return w;
        }
        battle->run_to_end();
        w.plain += battle->result().player_won;
        if (!orders) continue;
        auto ordered = Battle::start(one, data, growth.rules(), why);
        w.orders += play_greedy(*ordered);
        w.greedy += ordered->result().player_won;
    }
    return w;
}

constexpr uint32_t kChampion = 4, kUltimate = 5, kMega = 6;

const Species* strongest(const SpeciesTable& table, const GrowthData& growth, uint32_t stage) {
    const Species* best = nullptr;
    int64_t top = -1;
    for (const Species& s : table.all()) {
        if (s.stage != stage || !s.battle) continue;
        int64_t sum = 0;
        for (Category c : {Category::Attack, Category::Defense, Category::Wisdom, Category::Speed})
            sum += growth.range(s, c).max;
        if (sum > top) top = sum, best = &s;
    }
    return best;
}

uint32_t power(const TeamMember& m) { return m.attack + m.defense + m.wisdom + m.speed; }

const TeamMember* top_model(const std::vector<EventTeam>& teams, const TeamMember* best = nullptr) {
    for (const EventTeam& t : teams)
        for (const TeamMember& m : t.team)
            if (!best || power(m) > power(*best)) best = &m;
    return best;
}

// The Digimon `d` as `s` with the attributes of the model `m`, full and well.
void as_model(Digimon& d, const Species& s, const TeamMember& m) {
    d.species = s.id;
    d.stage = s.stage;
    d.care = s.care;
    set(d, Category::Hp, m.hp);
    set(d, Category::Tp, m.tp);
    set(d, Category::Attack, m.attack);
    set(d, Category::Defense, m.defense);
    set(d, Category::Wisdom, m.wisdom);
    set(d, Category::Speed, m.speed);
    const Category ap[5] = {Category::Heat, Category::Cold, Category::Thunder, Category::Light, Category::Darkness};
    for (size_t k = 0; k < 5; k++) set(d, ap[k], m.ap[k]);
    d.hp = d.max_hp;
    d.tp = d.max_tp;
    d.injured = d.sick = d.near_death = d.resting = false;
    if (s.battle) d.sp = s.battle->sp_pairs[0];
}

// The farm on the event's day with `team` (species) at the level of `m`, classified for it.
Farm event_farm(const Farm& base, const EventData& e, const std::vector<const Species*>& team, const TeamMember& m) {
    Farm f = base;
    f.clock.year = e.index == 1 ? kChampionshipYear : 0;
    f.clock.minutes = ((kEventSeason * kDaysPerSeason) + kEventDay - 1) * kMinutesPerDay + 480;
    f.classification = e.index == 1 ? kChampionshipClass : kQualifiersClass;
    f.digimon.resize(team.size(), f.digimon[0]);
    for (size_t k = 0; k < team.size(); k++) as_model(f.digimon[k], *team[k], m);
    return f;
}

std::vector<uint32_t> indices(size_t n) {
    std::vector<uint32_t> out(n);
    for (size_t k = 0; k < n; k++) out[k] = uint32_t(k);
    return out;
}

// The chance (0..1) of winning round `r` against each of its teams in turn, `seeds` battles each.
double round_chance(const Farm& f, const BattleData& data, const GrowthData& growth, const EventData& e, uint32_t r,
                    uint32_t seeds, std::string& why) {
    uint32_t won = 0, fought = 0;
    for (uint32_t t = 0; t < e.rounds[r].size(); t++) {
        Farm g = f;
        EntryRefusal refusal = EntryRefusal::None;
        const std::vector<uint32_t> team = indices(g.digimon.size());
        auto run = begin_event(g, data, e.id, team, std::vector<Strategy>(team.size(), Strategy::Normal), refusal);
        if (!run) {
            why = "entry refused (" + std::to_string(int(refusal)) + ")";
            return -1;
        }
        run->round = r;
        run->opponent = t;
        const auto setup = prepare_round(g, data, *run);
        for (uint32_t s = 0; setup && s < seeds; s++) {
            BattleSetup one = *setup;
            one.seed = 0x9E3779B97F4A7C15ull * (s + 1);
            auto battle = Battle::start(one, data, growth.rules(), why);
            if (!battle) return -1;
            battle->run_to_end();
            won += battle->result().player_won;
            fought++;
        }
    }
    return fought ? double(won) / fought : -1;
}

// `seeds` runs of the whole event: how many runs won each number of rounds (index = rounds won).
std::vector<uint32_t> event_runs(const Farm& f, const BattleData& data, const GrowthData& growth, const EventData& e,
                                 uint32_t seeds, std::string& why) {
    std::vector<uint32_t> out(e.rounds.size() + 1, 0);
    for (uint32_t s = 0; s < seeds; s++) {
        Farm g = f;
        g.rng = 0x9E3779B97F4A7C15ull * (s + 1) ^ 0xD1B54A32D192ED03ull;
        EntryRefusal refusal = EntryRefusal::None;
        const std::vector<uint32_t> team = indices(g.digimon.size());
        auto run = begin_event(g, data, e.id, team, std::vector<Strategy>(team.size(), Strategy::Normal), refusal);
        if (!run) {
            why = "entry refused (" + std::to_string(int(refusal)) + ")";
            return {};
        }
        while (!run->over) {
            const auto setup = prepare_round(g, data, *run);
            if (!setup) break;
            auto battle = Battle::start(*setup, data, growth.rules(), why);
            if (!battle) return {};
            battle->run_to_end();
            finish_round(g, data, growth, *run, *setup, battle->result());
        }
        out[std::min<size_t>(run->won, e.rounds.size())]++;
    }
    return out;
}

int event_report(const SpeciesTable& table, const BattleData& data, const GrowthData& growth, const Farm& base,
                 const std::string& which, uint32_t seeds) {
    const EventData* e = data.event(which == "championship" ? "event_championship" : "event_qualifiers");
    const Species* stages[3] = {strongest(table, growth, kChampion), strongest(table, growth, kUltimate),
                                strongest(table, growth, kMega)};
    if (!e || !stages[0] || !stages[1] || !stages[2]) {
        std::fprintf(stderr, "battle_report: no %s in the data, or a stage without a species\n", which.c_str());
        return 1;
    }
    std::printf("event %s (%s): %zu rounds, prize %u, %u vs 3, %u seeds\n", e->id.c_str(), e->name.c_str(),
                e->rounds.size(), e->prize, e->team_size, seeds);
    std::printf("strongest: champion %s, ultimate %s, mega %s\n", stages[0]->id.c_str(), stages[1]->id.c_str(),
                stages[2]->id.c_str());
    const std::vector<std::vector<const Species*>> teams = {
        {stages[0]}, {stages[1]}, {stages[2]}, {stages[0], stages[1], stages[2]}};
    const char* names[4] = {"champion", "ultimate", "mega", "trio"};
    std::string why;
    const TeamMember* event_top = nullptr;
    for (uint32_t r = 0; r < e->rounds.size(); r++) {
        const TeamMember* top = top_model(e->rounds[r]);
        event_top = top_model(e->rounds[r], event_top);
        std::printf("round %u: %zu teams, highest model %s (hp %u atk %u def %u wis %u spd %u)", r + 1,
                    e->rounds[r].size(), top->species.c_str(), top->hp, top->attack, top->defense, top->wisdom,
                    top->speed);
        for (size_t k = 0; k < teams.size(); k++) {
            const double c = round_chance(event_farm(base, *e, teams[k], *top), data, growth, *e, r, seeds, why);
            if (c < 0) {
                std::fprintf(stderr, "\nbattle_report: round %u: %s\n", r + 1, why.c_str());
                return 1;
            }
            std::printf("  %s %5.1f %%", names[k], 100.0 * c);
        }
        std::printf("\n");
    }
    std::printf("the whole event at the level of %s (hp %u atk %u def %u wis %u spd %u):\n", event_top->species.c_str(),
                event_top->hp, event_top->attack, event_top->defense, event_top->wisdom, event_top->speed);
    for (size_t k = 0; k < teams.size(); k++) {
        const auto runs = event_runs(event_farm(base, *e, teams[k], *event_top), data, growth, *e, seeds, why);
        if (runs.empty()) {
            std::fprintf(stderr, "battle_report: the whole event: %s\n", why.c_str());
            return 1;
        }
        std::printf("  %-8s won %5.1f %%; runs by rounds won:", names[k], 100.0 * runs.back() / seeds);
        for (size_t w = 0; w < runs.size(); w++) std::printf(" %zu:%u", w, runs[w]);
        std::printf("\n");
    }
    return 0;
}

}  // namespace

int main(int argc, char** argv) {
    std::string base, species_id = "agumon", title_id, event;
    uint32_t seeds = 200, days = 60;
    bool orders = false;
    Strategy strategy = Strategy::Normal;
    for (int i = 1; i + 1 < argc; i += 2) {
        const std::string a = argv[i];
        if (a == "--base") base = argv[i + 1];
        else if (a == "--species") species_id = argv[i + 1];
        else if (a == "--title") title_id = argv[i + 1];
        else if (a == "--seeds") seeds = uint32_t(std::atoi(argv[i + 1]));
        else if (a == "--days") days = uint32_t(std::atoi(argv[i + 1]));
        else if (a == "--orders") orders = std::string(argv[i + 1]) == "greedy";
        else if (a == "--event") event = argv[i + 1];
        else if (a == "--strategy") {
            const std::string v = argv[i + 1];
            strategy = v == "special" ? Strategy::Special : v == "support" ? Strategy::Support : Strategy::Normal;
        }
    }
    if (base.empty()) {
        std::fprintf(stderr, "usage: battle_report --base DIR [--species agumon] [--title ID] [--seeds 200] [--days 60]"
                             " [--orders greedy] [--strategy normal|special|support]\n"
                             "       battle_report --base DIR --event qualifiers|championship [--seeds 200]\n");
        return 2;
    }
    const std::filesystem::path dir = std::filesystem::path(base) / "data";
    if (!std::filesystem::exists(dir / "battle.json")) {
        std::printf("skipped: no base layer in %s\n", base.c_str());
        return 77;
    }
    std::string error;
    const auto table = SpeciesTable::load(read_text(dir / "species.json"), error);
    const auto data = table ? BattleData::load(read_text(dir / "battle.json"), read_text(dir / "titles.json"), *table, error)
                            : std::nullopt;
    const auto growth = table ? GrowthData::load(read_text(dir / "evolutions.json"), read_text(dir / "facilities.json"),
                                                 read_text(dir / "rules.json"), *table, error)
                              : std::nullopt;
    auto farm = table ? new_game(*table, error) : std::nullopt;
    if (!table || !data || !growth || !farm) {
        std::fprintf(stderr, "battle_report: %s\n", error.c_str());
        return 1;
    }
    if (!event.empty()) return event_report(*table, *data, *growth, *farm, event, seeds);
    const Species* rookie = table->find(species_id);
    const Title* title = title_id.empty() ? first_rookie_title(*data) : data->title(title_id);
    if (!rookie || rookie->stage != kRookie || !title) {
        std::fprintf(stderr, "battle_report: %s is no Rookie, or no title is open to one\n", species_id.c_str());
        return 1;
    }
    Farm& f = *farm;
    Digimon& d = f.digimon[0];
    d.species = rookie->id;
    d.stage = rookie->stage;
    d.care = rookie->care;
    for (Category c : {Category::Hp, Category::Tp, Category::Attack, Category::Defense, Category::Wisdom,
                       Category::Speed, Category::Heat, Category::Cold, Category::Thunder, Category::Light,
                       Category::Darkness})
        set(d, c, growth->range(*rookie, c).min);
    d.hp = d.max_hp;
    d.tp = d.max_tp;
    if (rookie->battle) d.sp = rookie->battle->sp_pairs[0];

    std::string cage;
    double best = -1e9;
    for (const Facility& fac : f.facilities) {
        const double v = attack_defense(preview(f, 0, fac.id, *growth));
        std::printf("facility %-16s attack+defense per session %.2f\n", fac.id.c_str(), v);
        if (v > best) best = v, cage = fac.id;
    }
    std::printf("rookie %s (strategy %u); trains at %s; tries %s (%s, season %u day %u, %u vs %u, fee %u) with %u seeds"
                " a day\n",
                rookie->id.c_str(), uint32_t(strategy), cage.c_str(), title->id.c_str(), title->name.c_str(), title->season,
                title->day, title->team_size, uint32_t(title->team.size()), title->fee, seeds);
    std::printf("day  hp    tp   atk  def  wis  spd  wins%s\n", orders ? "     with orders  orders a battle" : "");
    int first = -1, first_ordered = -1;
    for (uint32_t day = 1; day <= days; day++) {
        std::string why;
        const Wins won = wins(f, *data, *growth, *title, seeds, orders, strategy, why);
        if (won.plain < 0) {
            std::fprintf(stderr, "battle_report: day %u: %s\n", day, why.c_str());
            return 1;
        }
        std::printf("%3u %5u %4u %4u %4u %4u %4u  %3d/%u", day, d.max_hp, d.max_tp, d.attack, d.defense, d.wisdom,
                    d.speed, won.plain, seeds);
        if (orders) std::printf("  %3d/%u      %.2f", won.greedy, seeds, double(won.orders) / seeds);
        std::printf("\n");
        if (first < 0 && won.plain >= kHalf * seeds) first = int(day);
        if (first_ordered < 0 && won.greedy >= kHalf * seeds) first_ordered = int(day);
        if (first > 0 && (!orders || first_ordered > 0)) break;
        for (uint32_t s = 0; s < kSessionsPerDay; s++) {
            if (preview(f, 0, cage, *growth).refusal == Refusal::TooWeak) d.hp = d.max_hp;  // the infirmary
            f.train(0, cage, *growth);
            d.injured = d.sick = d.near_death = false;
        }
        f.stock.food = f.stock.protein = 50;
        f.step(kMinutesPerDay, nullptr);
    }
    if (first > 0) std::printf("first day with 50 %% of wins or more: day %d\n", first);
    else std::printf("no day with 50 %% of wins or more within %u days\n", days);
    if (orders && first_ordered > 0) std::printf("with orders: day %d\n", first_ordered);
    else if (orders) std::printf("with orders: no day within %u days\n", days);
    return 0;
}
