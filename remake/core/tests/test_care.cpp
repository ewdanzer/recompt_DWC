// Hunger, waste and the night in the remake's core (docs/rom-facts.md, "Cuidado na base").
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

const Event* first(const std::vector<Event>& events, EventKind kind) {
    for (const Event& e : events)
        if (e.kind == kind) return &e;
    return nullptr;
}

bool same(const Farm& a, const Farm& b) {
    if (a.clock.minutes != b.clock.minutes || a.clock.year != b.clock.year || a.clock.days != b.clock.days) return false;
    if (a.digimon.size() != b.digimon.size() || a.waste.size() != b.waste.size()) return false;
    for (size_t i = 0; i < a.digimon.size(); i++) {
        const Digimon &x = a.digimon[i], &y = b.digimon[i];
        if (x.satiety != y.satiety || x.stage_clock != y.stage_clock || x.next_hunger != y.next_hunger ||
            x.since_waste != y.since_waste)
            return false;
    }
    return true;
}

bool same(const std::vector<Event>& a, const std::vector<Event>& b) {
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); i++)
        if (a[i].kind != b[i].kind || a[i].digimon != b[i].digimon || a[i].minutes != b[i].minutes) return false;
    return true;
}

void test_slice() {
    const Farm f = slice_farm();
    CHECK(f.clock.minutes == 520 && f.clock.year == 0 && f.clock.days == 0);
    CHECK(f.stock.food == 50 && f.stock.protein == 10 && f.stock.bandages == 10 && f.stock.medicine == 10);
    CHECK(f.waste.empty());
    CHECK(f.digimon.size() == 1);
    const Digimon& d = f.digimon.at(0);
    CHECK(d.species == "botamon" && d.stage == 1 && d.satiety == 4 && d.care.max_satiety == 6);
    CHECK(d.stage_clock == 13 && d.next_hunger == 360 && d.since_waste == 13);
    CHECK(d.max_hp == 320 && d.attack == 10 && d.defense == 11 && d.wisdom == 11 && d.speed == 11);
}

// The hunger clock goes up on odd minutes; satiety drops when it reaches 360 (minute 1213 from the slice).
void test_first_drop_and_waste() {
    Farm f = slice_farm();
    std::vector<Event> e = f.step(1212 - 520);
    CHECK(f.digimon[0].satiety == 4 && f.digimon[0].stage_clock == 359);
    CHECK(count(e, EventKind::Hungry) == 0);
    // waste when +0x198 reaches 190: minute 873, then 380 minutes later
    CHECK(count(e, EventKind::Soiled) == 1 && first(e, EventKind::Soiled)->minutes == 873);
    CHECK(f.waste.size() == 1 && f.waste[0].species == "botamon" && f.waste[0].minutes == 873);
    e = f.step(1);
    CHECK(f.digimon[0].satiety == 3 && f.digimon[0].stage_clock == 360 && f.digimon[0].next_hunger == 480);
    CHECK(count(e, EventKind::Hungry) == 1 && e[0].minutes == 1213 && e[0].digimon == 0);
}

// 22:00: the next day at 07:00; over the night both counters gain 540, the points of the hunger schedule inside that
// jump are skipped, satiety drops 2 down to no less than 3, a waste comes at the day's start, and 07:01 does not tick.
void test_night() {
    Farm f = slice_farm();
    std::vector<Event> e = f.step(1320 - 520);
    CHECK(f.clock.minutes == 1860 && f.clock.days == 1);
    const Event* day = first(e, EventKind::DayStarted);
    CHECK(day && day->minutes == 1860 && day->digimon == -1);
    const Digimon& d = f.digimon[0];
    CHECK(d.satiety == 3 && d.stage_clock == 413 + 540 && d.next_hunger == 960);
    CHECK(f.waste.size() == 3 && f.waste[1].minutes == 1253 && f.waste[2].minutes == 1860 && d.since_waste == 0);
    CHECK(count(e, EventKind::Hungry) == 1);
    e = f.step(2);
    CHECK(f.digimon[0].stage_clock == 953 && f.digimon[0].since_waste == 0);  // 07:01 did not tick
    // the next drop: hunger clock 960, at minute 1875
    e = f.step(12);
    CHECK(count(e, EventKind::Hungry) == 0 && f.digimon[0].satiety == 3);
    e = f.step(1);
    CHECK(count(e, EventKind::Hungry) == 1 && f.digimon[0].satiety == 2 && f.clock.minutes == 1875);
}

// The waste follows the stage: the table at ov018:0x0212FEF4, 60 x (0, 3, 6, 10, 12, 14, 14) ticks, plus the 10 of the
// decision by day (the Botamon's 190); a Rookie written into the slice soiled at +0x198 about 610, and not on the
// morning its counter came to 565 (rom-facts "Cuidado na base").
void test_waste_follows_the_stage() {
    for (const auto& [stage, at] : {std::pair{1u, 190u}, {2u, 370u}, {3u, 610u}, {4u, 730u}, {5u, 850u}, {6u, 850u}}) {
        Farm f = slice_farm();  // 08:40: the next tick is at 08:41
        f.digimon[0].stage = stage;
        f.digimon[0].since_waste = at - 2;
        std::vector<Event> e = f.step(2);  // one tick: at - 1
        CHECK(count(e, EventKind::Soiled) == 0 && f.digimon[0].since_waste == at - 1);
        e = f.step(2);
        CHECK(count(e, EventKind::Soiled) == 1 && f.digimon[0].since_waste == 0);
    }
    // the morning: a waste when the counter, with the night's 540, passes the table's entry
    for (const auto& [stage, since, soiled] : {std::tuple{3u, 25u, false}, {3u, 61u, true}, {3u, 60u, false},
                                               {1u, 0u, true}, {6u, 300u, false}, {6u, 301u, true}}) {
        Farm f = slice_farm();
        f.digimon[0].stage = stage;
        f.digimon[0].since_waste = since;
        std::vector<Event> e;
        pass_night(f, 0, e);
        CHECK((count(e, EventKind::Soiled) == 1) == soiled);
    }
}

// The night costs 2 points of satiety, and the morning starts at 3 at least (probed with 0..6 written at 21:40).
void test_morning_satiety() {
    const uint32_t morning[] = {3, 3, 3, 3, 3, 3, 4};
    for (uint32_t evening = 0; evening <= 6; evening++) {
        Farm f = slice_farm();
        f.step(1300 - 520);
        f.digimon[0].satiety = evening;
        f.step(20);
        CHECK(f.digimon[0].satiety == morning[evening]);
    }
}

// The night costs one more point when the hunger phase (+0x178: time since the last drop, once the 240 after the meal
// are over) is 60 or more at 22:00, and the morning's next drop keeps the phase: (phase + 540) mod 120. Probed with
// the phase written at 21:40: 59 at 22:00 costs 2 (morning phase 119), 64 costs 3 (morning phase 4).
void test_night_cost_follows_the_hunger_phase() {
    for (uint32_t phase : {0u, 59u, 60u, 64u, 119u}) {
        Farm f = slice_farm();
        f.step(1319 - 520);  // 21:59: the next odd minute is the day's last tick
        Digimon& d = f.digimon[0];
        d.satiety = 6;
        d.next_hunger = phase == 0 ? d.stage_clock + 300 : d.stage_clock + (120 - phase);
        const uint32_t clock = d.stage_clock;
        f.step(1);  // 22:00: the night
        const uint32_t morning_phase = (phase + 540) % 120;
        CHECK(d.satiety == (phase >= 60 ? 3u : 4u));
        CHECK(d.stage_clock == clock + 540);
        CHECK(d.next_hunger == d.stage_clock + (120 - morning_phase));
    }
}

void test_never_below_zero() {
    Farm f = slice_farm();
    f.digimon[0].satiety = 0;
    f.digimon[0].next_hunger = f.digimon[0].stage_clock + 1;
    const std::vector<Event> e = f.step(4);
    CHECK(f.digimon[0].satiety == 0 && count(e, EventKind::Hungry) == 0);
}

// Review Focus 2: one big step leaves the same farm and the same events as many steps of a minute.
void test_big_step_equals_small_steps() {
    for (uint32_t total : {700u, 1500u, 3000u}) {
        Farm big = slice_farm(), small = slice_farm();
        const std::vector<Event> b = big.step(total);
        std::vector<Event> s;
        for (uint32_t i = 0; i < total; i++) {
            const std::vector<Event> one = small.step(1);
            s.insert(s.end(), one.begin(), one.end());
        }
        CHECK(same(big, small));
        CHECK(same(b, s));
    }
}

// Review Focus 4: a farm with no Digimon keeps its calendar.
void test_empty_farm() {
    Farm f = slice_farm();
    f.digimon.clear();
    const std::vector<Event> e = f.step(3000);
    CHECK(count(e, EventKind::DayStarted) == 3 && count(e, EventKind::Hungry) == 0 && count(e, EventKind::Soiled) == 0);
    CHECK(f.clock.days == 3 && f.waste.empty());
}

}  // namespace

int main() {
    test_slice();
    test_first_drop_and_waste();
    test_night();
    test_waste_follows_the_stage();
    test_morning_satiety();
    test_night_cost_follows_the_hunger_phase();
    test_never_below_zero();
    test_big_step_equals_small_steps();
    test_empty_farm();
    if (failures) {
        std::fprintf(stderr, "%d check(s) failed\n", failures);
        return 1;
    }
    std::printf("care: all checks passed\n");
    return 0;
}
