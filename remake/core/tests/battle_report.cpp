// How long a Rookie trains before it wins its first title half the time (docs/plano-remake-batalha.md, task 19). A
// report, not a test: nothing is asked of the number; it goes to docs/notes/batalha.md.
//   battle_report --base DIR [--species agumon] [--title ID] [--seeds 200] [--days 60]
// With the real base layer (DIR/data/*.json): the new game's farm (the slice's facilities), its Digimon made a Rookie of
// the Botamon line at the start of its species' ranges (as a hatching sets them, evolution.cpp), full. Each day it trains
// 6 sessions in the slice's facility whose preview raises attack and defense the most (the weighted middle of each
// outcome's ranges), and before them it tries the first title of the year open to a Rookie at rank 0 (in calendar
// order) with `seeds` battles of the core, from a copy of the farm on that title's day: the farm never fights. The
// report's own simplifications (the remake's, not the original's): the Digimon is full for each try (as after the
// infirmary), a session refused as too weak is preceded by a refill (the infirmary again), the day passes without
// growth data (no evolution, no deadline: the Rookie stays), and the stock is topped up. Prints a line a day and the
// first day with 50 % of wins or more; exits 77 without the base layer, 1 when the data cannot be read.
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
#include "farm_json.hpp"
#include "growth_data.hpp"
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

// Wins of `seeds` battles from a copy of `f` on the title's day, its Digimon full; -1 when the entry is refused.
int wins(const Farm& f, const BattleData& data, const GrowthData& growth, const Title& t, uint32_t seeds,
         std::string& why) {
    Farm g = f;
    g.clock.minutes = (t.season * kDaysPerSeason + t.day - 1) * kMinutesPerDay + t.start_minute;
    g.money = std::max(g.money, t.fee);
    Digimon& d = g.digimon[0];
    d.hp = d.max_hp;
    d.tp = d.max_tp;
    d.injured = d.resting = false;
    EntryRefusal refusal = EntryRefusal::None;
    const auto setup = prepare(g, data, t.id, {0}, {Strategy::Normal}, refusal);
    if (!setup) {
        why = "entry refused (" + std::to_string(int(refusal)) + ")";
        return -1;
    }
    int won = 0;
    for (uint32_t s = 0; s < seeds; s++) {
        BattleSetup one = *setup;
        one.seed = 0x9E3779B97F4A7C15ull * (s + 1);
        auto battle = Battle::start(one, data, growth.rules(), why);
        if (!battle) return -1;
        battle->run_to_end();
        won += battle->result().player_won;
    }
    return won;
}

}  // namespace

int main(int argc, char** argv) {
    std::string base, species_id = "agumon", title_id;
    uint32_t seeds = 200, days = 60;
    for (int i = 1; i + 1 < argc; i += 2) {
        const std::string a = argv[i];
        if (a == "--base") base = argv[i + 1];
        else if (a == "--species") species_id = argv[i + 1];
        else if (a == "--title") title_id = argv[i + 1];
        else if (a == "--seeds") seeds = uint32_t(std::atoi(argv[i + 1]));
        else if (a == "--days") days = uint32_t(std::atoi(argv[i + 1]));
    }
    if (base.empty()) {
        std::fprintf(stderr, "usage: battle_report --base DIR [--species agumon] [--title ID] [--seeds 200] [--days 60]\n");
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
    std::printf("rookie %s; trains at %s; tries %s (%s, season %u day %u, %u vs %u, fee %u) with %u seeds a day\n",
                rookie->id.c_str(), cage.c_str(), title->id.c_str(), title->name.c_str(), title->season,
                title->day, title->team_size, uint32_t(title->team.size()), title->fee, seeds);
    std::printf("day  hp    tp   atk  def  wis  spd  wins\n");
    int first = -1;
    for (uint32_t day = 1; day <= days; day++) {
        std::string why;
        const int won = wins(f, *data, *growth, *title, seeds, why);
        if (won < 0) {
            std::fprintf(stderr, "battle_report: day %u: %s\n", day, why.c_str());
            return 1;
        }
        std::printf("%3u %5u %4u %4u %4u %4u %4u  %3d/%u\n", day, d.max_hp, d.max_tp, d.attack, d.defense, d.wisdom,
                    d.speed, won, seeds);
        if (first < 0 && won >= kHalf * seeds) first = int(day);
        if (first > 0) break;
        for (uint32_t s = 0; s < kSessionsPerDay; s++) {
            if (preview(f, 0, cage, *growth).refusal == Refusal::TooWeak) d.hp = d.max_hp;  // the infirmary
            f.train(0, cage, *growth);
            d.injured = d.sick = d.near_death = false;
        }
        f.stock.food = f.stock.protein = 50;
        f.step(kMinutesPerDay, nullptr, true);
    }
    if (first > 0) std::printf("first day with 50 %% of wins or more: day %d\n", first);
    else std::printf("no day with 50 %% of wins or more within %u days\n", days);
    return 0;
}
