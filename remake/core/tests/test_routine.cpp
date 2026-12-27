// The farm's machines (docs/desenho-remake-rotina.md): buying, the rounds, what each does, and the rounds missed away.
#include "../routine.hpp"

#include <algorithm>
#include <cstdio>
#include <string>

#include "../farm_json.hpp"
#include "../titles.hpp"
#include "growth_fixture.hpp"

using namespace remake::core;

static int failures = 0;
#define CHECK(expr)                                                             \
    do {                                                                        \
        if (!(expr)) {                                                          \
            std::fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #expr); \
            failures++;                                                         \
        }                                                                       \
    } while (0)

namespace {

const SpeciesTable& table() {
    static const SpeciesTable t = [] {
        std::string error;
        return SpeciesTable::load(growth_species_layer(), error).value();
    }();
    return t;
}

Farm new_farm() {
    std::string error;
    return new_game(table(), error).value();
}

// `count` Botamon at `minute` of the day, with `satiety` and no hunger due for long.
Farm farm_at(uint32_t minute, uint32_t count = 1, uint32_t satiety = 3) {
    Farm f = new_farm();
    f.clock.minutes = minute;
    Digimon d = f.digimon[0];
    d.satiety = satiety;
    d.next_hunger = d.stage_clock + 100000;
    f.digimon.assign(count, d);
    f.waste.clear();
    return f;
}

long count(const std::vector<Event>& events, EventKind kind) {
    return std::count_if(events.begin(), events.end(), [&](const Event& e) { return e.kind == kind; });
}

void test_buying() {
    Farm f = farm_at(600);
    f.money = 4500;
    CHECK(can_improve(f, Machine::Feeder) == MachineRefusal::None);
    CHECK(improve(f, Machine::Feeder) == MachineRefusal::None && f.routine.feeder == 1 && f.money == 3000);
    CHECK(improve(f, Machine::Feeder) == MachineRefusal::RankTooLow && f.money == 3000);
    f.rank = 2;
    CHECK(improve(f, Machine::Feeder) == MachineRefusal::None && f.routine.feeder == 2 && f.money == 0);
    CHECK(improve(f, Machine::Cleaner) == MachineRefusal::NoMoney && f.routine.cleaner == 0);
    f.rank = 9;
    f.money = 99999;
    CHECK(improve(f, Machine::Feeder) == MachineRefusal::None && f.money == 99999 - 6000);
    CHECK(improve(f, Machine::Feeder) == MachineRefusal::TopLevel && f.routine.feeder == 3 && f.money == 99999 - 6000);
}

void test_the_feeder() {
    Farm none = farm_at(479);
    none.step(1);
    CHECK(none.stock.food == 50 && none.digimon[0].food_on_floor == 0);  // no machine, no round

    Farm f = farm_at(478, 3);
    f.routine.feeder = 1;
    f.digimon[1].satiety = f.digimon[1].care.max_satiety - 1;  // one point does not make room for a portion
    f.digimon[2].stage = 0;                                    // an egg
    f.step(1);
    CHECK(f.stock.food == 50);
    f.step(1);  // 08:00
    CHECK(f.stock.food == 49 && f.digimon[0].food_on_floor == 4 && f.digimon[1].food_on_floor == 0 &&
          f.digimon[2].food_on_floor == 0);
    f.step(1);
    CHECK(f.stock.food == 49);  // once

    // each level adds a round: 08:00, then 18:00, then 13:00
    for (const auto& [minute, level] : {std::pair{480u, 1u}, {1080u, 2u}, {780u, 3u}})
        for (uint32_t have = 0; have <= kTopMachine; have++) {
            Farm g = farm_at(minute - 1);
            g.routine.feeder = have;
            g.step(1);
            CHECK(g.stock.food == (have >= level ? 49u : 50u));
        }
}

void test_no_food() {
    Farm f = farm_at(479, 3);
    f.routine.feeder = 1;
    f.stock.food = 1;
    auto events = f.step(1);
    CHECK(f.stock.food == 0 && f.digimon[0].food_on_floor == 4 && count(events, EventKind::FeederEmpty) == 1);
    Farm full = farm_at(479, 2, 6);
    full.routine.feeder = 1;
    full.stock.food = 0;
    events = full.step(1);
    CHECK(count(events, EventKind::FeederEmpty) == 0);  // nobody asked for any
}

void test_the_cleaner() {
    Farm f = farm_at(479, 2);
    f.routine.cleaner = 1;
    f.waste = {Waste{0, "botamon", 470, f.digimon[0].home}, Waste{1, "botamon", 471, f.digimon[0].home}};
    f.digimon[1].food_on_floor = 2;
    f.digimon[1].food_age = 100000;  // gone bad
    f.digimon[1].satiety = f.digimon[1].care.max_satiety;
    const uint32_t bond = f.digimon[0].bond, gentle = f.digimon[0].gentle;
    const auto events = f.step(1);
    CHECK(f.waste.empty() && f.digimon[1].food_on_floor == 0 && count(events, EventKind::Cleaned) == 1);
    CHECK(f.digimon[0].bond == bond && f.digimon[0].gentle == gentle);  // the hand's, not the machine's

    Farm both = farm_at(479);
    both.routine = {1, 1};
    both.digimon[0].food_on_floor = 2;
    both.digimon[0].food_age = 100000;
    both.step(1);
    CHECK(both.digimon[0].food_on_floor == 4 && both.stock.food == 49);  // cleaned first, then fed
}

void test_missed_rounds() {
    std::vector<Event> events;
    Farm f = farm_at(1100);
    f.routine.feeder = 3;
    routine_missed(f, 470, false, events);  // three rounds missed: one done
    CHECK(f.stock.food == 49);
    Farm later = farm_at(1070);
    later.routine.feeder = 3;
    routine_missed(later, 780, false, events);  // left right after the 13:00 one
    CHECK(later.stock.food == 50);
    Farm night = farm_at(1440 + 420);
    night.routine.feeder = 2;
    routine_missed(night, 1000, true, events);
    CHECK(night.stock.food == 49);
}

// Through a battle's way home: also well past noon, when the original's units are not the minutes that passed.
void test_after_a_battle() {
    std::string error;
    const auto growth =
        GrowthData::load(kGrowthEvolutions, "", kGrowthFacilities, growth_rules(), table(), error);
    CHECK(growth);
    if (!growth) return;
    const uint32_t ticks = 60 * 60;
    for (const auto& [left, fed] : {std::pair{1080u - 1, true}, {1080u + 1, false}}) {
        Farm f = farm_at(left);
        f.routine.feeder = 3;
        come_home(f, *growth, ticks);
        CHECK(minute_of_day(f.clock) > left && f.stock.food == (fed ? 49u : 50u));
    }
}

// A battle over the night: the next morning's round is missed too, and one round, after the night, does for both.
void test_after_the_night() {
    std::string error;
    const auto growth = GrowthData::load(kGrowthEvolutions, "", kGrowthFacilities, growth_rules(), table(), error);
    CHECK(growth);
    if (!growth) return;
    for (const uint32_t left : {21u * 60 + 30, 17u * 60 + 50}) {
        Farm f = farm_at(left);
        f.routine = {1, 1};
        if (left < 18 * 60) f.routine = {2, 2};
        f.digimon[0].since_waste = 100;  // the night's 540 make a mess
        std::vector<Event> events;
        home_after_battle(f, *growth, left < 18 * 60 ? 312 * 25 : 113 * 25, events);
        CHECK(f.clock.minutes > 1440 + 480 && count(events, EventKind::Soiled) >= 1);
        CHECK(f.stock.food == 49 && f.waste.empty());
    }
}

void test_an_empty_cage() {
    Farm f = farm_at(479);
    f.routine.cleaner = 1;
    f.waste = {Waste{0, "botamon", 470, "empty_lot"}};  // its maker lives elsewhere now
    const auto events = f.step(1);
    CHECK(f.waste.empty() && count(events, EventKind::Cleaned) == 1);
}

void test_json() {
    Farm f = new_farm();
    f.routine = {2, 3};
    std::string error;
    const auto read = farm_from_json(farm_to_json(f), table(), error);
    CHECK(read && *read == f);
}

}  // namespace

int main() {
    test_buying();
    test_the_feeder();
    test_no_food();
    test_the_cleaner();
    test_missed_rounds();
    test_after_a_battle();
    test_after_the_night();
    test_an_empty_cage();
    test_json();
    if (!failures) std::puts("routine: all checks passed");
    return failures ? 1 : 0;
}
