// Feeding and cleaning in the remake's core (docs/rom-facts.md, "Cuidado na base").
#include <cstdio>
#include <initializer_list>

#include "farm.hpp"
#include "species_fixture.hpp"

using namespace remake::core;

static int failures = 0;
#define CHECK(cond)                                                                    \
    do {                                                                               \
        if (!(cond)) {                                                                 \
            std::fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond); \
            failures++;                                                                \
        }                                                                              \
    } while (0)

namespace {

int count(const std::vector<Event>& events, EventKind kind) {
    int n = 0;
    for (const Event& e : events) n += e.kind == kind;
    return n;
}

// Steps until the satiety of the first Digimon changes; returns the minute it changed (0 if it did not in `limit`).
uint32_t next_change(Farm& f, uint32_t limit) {
    const uint32_t before = f.digimon[0].satiety;
    for (uint32_t i = 0; i < limit; i++) {
        f.step(1);
        if (f.digimon[0].satiety != before) return f.clock.minutes;
    }
    return 0;
}

// Satiety 4 (not hungry): the first point 40 minutes after the food is down, then one every 18 minutes, up to 6;
// the rest of the portion stays on the floor; the next drop comes 360 hunger-clock units after the last point.
void test_feed_not_hungry() {
    Farm f = slice_farm();
    const CommandResult r = f.feed(0);
    CHECK(r.refusal == Refusal::None && r.events.empty());
    CHECK(f.stock.food == 49 && f.digimon[0].food_on_floor == 4 && f.digimon[0].satiety == 4);
    std::vector<Event> e = f.step(39);
    CHECK(f.digimon[0].satiety == 4 && count(e, EventKind::Ate) == 0);
    e = f.step(1);
    CHECK(f.digimon[0].satiety == 5 && count(e, EventKind::Ate) == 1 && e.back().minutes == 560);
    CHECK(next_change(f, 100) == 578 && f.digimon[0].satiety == 6);
    CHECK(f.digimon[0].food_on_floor == 2 && f.digimon[0].hunger_clock == 42 && f.digimon[0].next_hunger == 402);
    e = f.step(200);
    CHECK(f.digimon[0].satiety == 6 && f.digimon[0].food_on_floor == 2 && count(e, EventKind::Ate) == 0);
}

// Satiety 0 (hungry): it goes at once, the first point 24 minutes later; one portion is 4 points.
void test_feed_hungry() {
    Farm f = slice_farm();
    f.digimon[0].satiety = 0;
    CHECK(f.feed(0).refusal == Refusal::None);
    uint32_t minutes[4];
    for (uint32_t& m : minutes) m = next_change(f, 100);
    CHECK(minutes[0] == 544 && minutes[1] == 562 && minutes[2] == 580 && minutes[3] == 598);
    CHECK(f.digimon[0].satiety == 4 && f.digimon[0].food_on_floor == 0);
    CHECK(next_change(f, 300) == 0);
}

// The leftover is eaten when satiety is below the maximum again (the probe writes 5, as here): the Digimon notices on
// the next minute and goes 40 minutes later.
void test_leftover() {
    Farm f = slice_farm();
    f.feed(0);
    f.step(100);  // to 6 at 578, 2 points left
    CHECK(f.clock.minutes == 620 && f.digimon[0].satiety == 6 && f.digimon[0].food_on_floor == 2);
    f.digimon[0].satiety = 5;
    CHECK(next_change(f, 100) == 620 + 1 + 40 && f.digimon[0].satiety == 6 && f.digimon[0].food_on_floor == 1);
    // the natural drop comes 720 minutes after the last point (21:37 here, too late to eat before the night)
    Farm g = slice_farm();
    g.feed(0);
    CHECK(next_change(g, 100) == 560 && next_change(g, 100) == 578 && next_change(g, 800) == 577 + 720);
}

// The night stops a meal; in the morning (satiety 3) the Digimon goes back to the food on the floor. Nothing was
// eaten yesterday, so the hunger schedule still drops at 07:15 (hunger clock 960), before the first point at 07:40.
void test_food_over_the_night() {
    Farm f = slice_farm();
    f.step(1300 - 520);
    f.feed(0);
    f.step(20);
    CHECK(f.clock.minutes == 1860 && f.digimon[0].satiety == 3 && f.digimon[0].food_on_floor == 4);
    CHECK(next_change(f, 100) == 1875 && f.digimon[0].satiety == 2);
    CHECK(next_change(f, 100) == 1900 && f.digimon[0].satiety == 3 && f.digimon[0].food_on_floor == 3);
}

// Review Focus 3: each refusal leaves the farm as it was.
void test_refusals() {
    Farm f = slice_farm();
    f.stock.food = 0;
    Farm before = f;
    CHECK(f.feed(0).refusal == Refusal::NoFood && f == before);
    f = slice_farm();
    f.digimon[0].satiety = 6;
    before = f;
    CHECK(f.feed(0).refusal == Refusal::Full && f == before);
    f = slice_farm();
    before = f;
    CHECK(f.clean(0).refusal == Refusal::NothingToClean && f == before);
    CHECK(f.feed(5).refusal == Refusal::NoSuchDigimon && f == before);
    CHECK(f.clean(5).refusal == Refusal::NoSuchDigimon && f == before);
    const CommandResult r = f.feed(5);
    CHECK(r.events.empty());
}

// A waste when the counter reaches 190; clean removes every waste of that Digimon.
void test_clean() {
    Farm f = slice_farm();
    f.digimon[0].since_waste = 189;
    std::vector<Event> e = f.step(1);  // minute 521 ticks
    CHECK(f.waste.size() == 1 && count(e, EventKind::Soiled) == 1 && f.waste[0].digimon == 0);
    f.digimon[0].since_waste = 189;
    f.step(2);
    CHECK(f.waste.size() == 2);
    const CommandResult r = f.clean(0);
    CHECK(r.refusal == Refusal::None && f.waste.empty());
    CHECK(r.events.size() == 1 && r.events[0].kind == EventKind::Cleaned && r.events[0].digimon == 0 &&
          r.events[0].minutes == f.clock.minutes);
    CHECK(f.clean(0).refusal == Refusal::NothingToClean);
}

// Review Focus 2: with a portion on the floor, one big step is the same as many small ones.
void test_big_step_with_food() {
    for (uint32_t satiety : {0u, 4u}) {
        Farm big = slice_farm();
        big.digimon[0].satiety = satiety;
        big.feed(0);
        Farm small = big;
        const std::vector<Event> b = big.step(3000);
        std::vector<Event> s;
        for (int i = 0; i < 3000; i++) {
            const std::vector<Event> one = small.step(1);
            s.insert(s.end(), one.begin(), one.end());
        }
        CHECK(big == small && b == s);
    }
}

}  // namespace

int main() {
    test_feed_not_hungry();
    test_feed_hungry();
    test_leftover();
    test_food_over_the_night();
    test_refusals();
    test_clean();
    test_big_step_with_food();
    if (failures) {
        std::fprintf(stderr, "%d check(s) failed\n", failures);
        return 1;
    }
    std::printf("commands: all checks passed\n");
    return 0;
}
