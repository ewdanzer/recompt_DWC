// HP and TP between battles and the infirmary (docs/plano-remake-batalha.md, task 13; docs/rom-facts.md, "HP e TP
// entre lutas" and "Enfermaria"): the natural return with the measured numbers, the infirmary by the hour and over the
// night, waking when full, and the refusals of rest and wake.
#include <algorithm>
#include <cstdio>
#include <string>

#include "growth_data.hpp"
#include "growth_fixture.hpp"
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

// The fixture's facilities plus an infirmary as the original's Mini Infirmary: no training (weight 100, no gains) and
// HP +8 every 2 ticks (invented here like the rest of the fixture, shaped as rom-facts "Enfermaria").
std::string facilities() {
    std::string f = kGrowthFacilities;
    const std::string infirmary = R"(,
    {"id": "mini_infirmary", "index": 15, "name": "Mini Infirmary", "outcomes": [{"weight": 100, "gains": []}],
     "effects": [], "timed": [{"every": 2, "kind": "hp", "amount": 8}]},
    {"id": "zoo", "index": 24, "name": "Zoo", "outcomes": [{"weight": 100, "gains": []}],
     "effects": [], "timed": [{"every": 3, "kind": "hp", "amount": 5}]}]})";
    return f.replace(f.rfind("]}"), 2, infirmary);
}

GrowthData growth(const std::string& facility_layer = facilities()) {
    std::string error;
    auto g = GrowthData::load("", "", facility_layer, growth_rules(), botamon_table(), error);
    if (!g) {
        std::fprintf(stderr, "growth: %s\n", error.c_str());
        std::abort();
    }
    return *g;
}

// The slice's farm (08:40), which has the Mini Infirmary (new_game.json), without it.
Farm no_infirmary() {
    Farm f = slice_farm();
    std::erase_if(f.facilities, [](const Facility& x) { return x.id == "mini_infirmary"; });
    return f;
}

// The slice's farm with its infirmary at `level`, its Botamon at max HP 3 000, HP 100, max TP 200 and TP 0.
Farm hurt(uint32_t level = 0) {
    Farm f = no_infirmary();
    f.facilities.push_back({"mini_infirmary", level});
    Digimon& d = f.digimon[0];
    d.max_hp = 3000;
    d.hp = 100;
    d.max_tp = 200;
    d.tp = 0;
    return f;
}

bool has(const std::vector<Event>& events, EventKind kind) {
    return std::any_of(events.begin(), events.end(), [&](const Event& e) { return e.kind == kind; });
}

void test_natural_return() {
    // max / 100 every 11 ticks of 2 minutes: 48 minutes are 24 ticks, two steps (hp_regen_high: 160)
    Farm f = hurt();
    f.step(48);
    CHECK(f.digimon[0].hp == 160 && f.digimon[0].tp == 0);  // TP does not come back by day (tp_regen)
    // six hours: 180 ticks, 16 steps
    Farm six = hurt();
    six.step(360);
    CHECK(six.digimon[0].hp == 100 + 16 * 30 && six.digimon[0].tp == 0);
    // the slice's 320: 3 a step, the 106 of hp_regen
    Farm slice = slice_farm();
    slice.digimon[0].hp = 100;
    slice.step(48);
    CHECK(slice.digimon[0].hp == 106);
    // the night: max / 30 (10 for 320, 100 for 3 000) and TP full
    std::vector<Event> events;
    Farm night = hurt();
    pass_night(night, 0, events);
    CHECK(night.digimon[0].hp == 200 && night.digimon[0].tp == 200);
    // the morning rebuilds the base: the count of ticks starts again (10 ticks, the night, 1 tick: no step)
    Farm again = hurt();
    again.step(20);
    pass_night(again, 0, events);
    again.step(2);
    CHECK(again.digimon[0].hp == 200);
    // the count runs only while HP is below the maximum (ov018:0x0211CBD8): 10 ticks full, then 1 tick: no step
    Farm was_full = hurt();
    was_full.digimon[0].hp = 3000;
    was_full.step(20);
    was_full.digimon[0].hp = 100;
    was_full.step(2);
    CHECK(was_full.digimon[0].hp == 100);
    was_full.step(20);
    CHECK(was_full.digimon[0].hp == 130);
    // up to the maximum, never past it; an egg gets nothing
    Farm full = slice_farm();
    full.step(48);
    pass_night(full, 0, events);
    CHECK(full.digimon[0].hp == 320);
    Farm egg = hurt();
    egg.digimon[0].stage = 0;
    egg.step(48);
    pass_night(egg, 0, events);
    CHECK(egg.digimon[0].hp == 100 && egg.digimon[0].tp == 0);
}

void test_infirmary() {
    const GrowthData g = growth();
    // 48 minutes in the Mini Infirmary: 12 x 8 on top of the two natural steps (rom-facts: 256)
    Farm f = hurt();
    CommandResult r = f.rest(0, g);
    CHECK(r.refusal == Refusal::None && r.events.size() == 1 && r.events[0].kind == EventKind::Rested &&
          f.digimon[0].resting);
    f.step(48, &g);
    CHECK(f.digimon[0].hp == 256 && f.digimon[0].tp == 0 && f.digimon[0].resting);
    // a level 1 infirmary doubles the HP effect (the fixture's effect_hp level1)
    Farm better = hurt(1);
    better.rest(0, g);
    better.step(48, &g);
    CHECK(better.digimon[0].hp == 100 + 60 + 12 * 16);
    // the night: max / 30 plus 8 x (540 / 2 / 2) = 8 x 135 (arm9:0x020843CC; rom-facts: 404 -> 1 584), and TP full
    Farm night = hurt();
    night.digimon[0].hp = 318;
    night.rest(0, g);
    std::vector<Event> events;
    pass_night(night, 0, events, &g);
    CHECK(night.digimon[0].hp == 318 + 100 + 8 * 135 && night.digimon[0].tp == 200 && night.digimon[0].resting);
    // a cage of kind 24 (the zoo) heals by day but not at night: only kinds 15, 18 and 28 do (arm9:0x020843CC)
    Farm zoo = no_infirmary();
    zoo.facilities.push_back({"zoo", 0});
    zoo.digimon[0].max_hp = 3000;
    zoo.digimon[0].hp = 318;
    CHECK(zoo.rest(0, g).refusal == Refusal::None);
    std::vector<Event> zoo_events;
    pass_night(zoo, 0, zoo_events, &g);
    CHECK(zoo.digimon[0].hp == 318 + 100);
    // without the growth data the infirmary does nothing more than the natural return
    Farm blind = hurt();
    blind.rest(0, g);
    blind.step(48);
    CHECK(blind.digimon[0].hp == 160);
    // hunger goes on as outside over ten hours, but no waste comes out in the infirmary's bed: the original's waste
    // needs a floor tile under the Digimon (ov018:0x0211DFCC); the counter keeps running and it comes out once awake
    Farm out = hurt(), in = hurt();
    in.rest(0, g);
    out.step(600, &g);
    in.step(600, &g);
    CHECK(in.digimon[0].satiety == out.digimon[0].satiety && in.digimon[0].stage_clock == out.digimon[0].stage_clock);
    CHECK(!out.waste.empty() && in.waste.empty() && in.digimon[0].since_waste > 190);
    CHECK(in.wake(0).refusal == Refusal::None);
    in.step(2, &g);
    CHECK(in.waste.size() == 1);
    // back from a battle (pass_away, arm9:0x020843CC with the battle's units): 113 units act the HP +8 of the
    // Mini Infirmary (113 / 2) / 2 = 28 times, without the night's max / 30; the zoo (kind 24) gives nothing
    Farm away = hurt();
    away.rest(0, g);
    std::vector<Event> back;
    pass_away(away, 0, 113, back, &g);
    CHECK(away.digimon[0].hp == 100 + 8 * 28 && away.digimon[0].tp == 0 && away.digimon[0].resting);
    Farm zoo_away = no_infirmary();
    zoo_away.facilities.push_back({"zoo", 0});
    zoo_away.digimon[0].max_hp = 3000;
    zoo_away.digimon[0].hp = 318;
    CHECK(zoo_away.rest(0, g).refusal == Refusal::None);
    pass_away(zoo_away, 0, 113, back, &g);
    CHECK(zoo_away.digimon[0].hp == 318);
    // nor on the morning while it rests (HP 100 + 100 + 8 x 135 is still below 3 000)
    Farm bed = hurt();
    bed.rest(0, g);
    bed.digimon[0].since_waste = 100;
    std::vector<Event> morning;
    pass_night(bed, 0, morning, &g);
    CHECK(bed.digimon[0].resting && bed.waste.empty() && bed.digimon[0].since_waste == 640);
}

void test_waking() {
    const GrowthData g = growth();
    // full HP and TP: it wakes by itself
    Farm f = hurt();
    f.digimon[0].hp = 2995;
    f.digimon[0].tp = 200;
    f.rest(0, g);
    const auto events = f.step(4, &g);
    CHECK(f.digimon[0].hp == 3000 && !f.digimon[0].resting && has(events, EventKind::Woke));
    // HP full by day but TP empty: it stays until the night fills TP, and wakes in the morning
    Farm tp = hurt();
    tp.digimon[0].hp = 2995;
    tp.rest(0, g);
    tp.step(60, &g);
    CHECK(tp.digimon[0].hp == 3000 && tp.digimon[0].resting);
    std::vector<Event> night;
    pass_night(tp, 0, night, &g);
    CHECK(!tp.digimon[0].resting && has(night, EventKind::Woke));
    // wake takes it out at once
    Farm w = hurt();
    w.rest(0, g);
    const CommandResult r = w.wake(0);
    CHECK(r.refusal == Refusal::None && r.events.size() == 1 && r.events[0].kind == EventKind::Woke &&
          !w.digimon[0].resting);
    w.step(48, &g);
    CHECK(w.digimon[0].hp == 160);
}

void test_injury() {
    // the original heals injury only with items, which b1 leaves out: a night in the infirmary heals it (task 5's
    // ruling), and an injured Digimon with full HP and TP may still rest
    const GrowthData g = growth();
    Farm f = hurt();
    Digimon& d = f.digimon[0];
    d.hp = d.max_hp;
    d.tp = d.max_tp;
    d.injured = true;
    CHECK(f.rest(0, g).refusal == Refusal::None);
    f.step(120, &g);
    CHECK(f.digimon[0].injured && f.digimon[0].resting);  // the day does not heal it
    std::vector<Event> events;
    pass_night(f, 0, events, &g);
    CHECK(!f.digimon[0].injured && !f.digimon[0].resting && has(events, EventKind::Woke));
    // outside the infirmary the night leaves it injured
    Farm out = hurt();
    out.digimon[0].injured = true;
    pass_night(out, 0, events, &g);
    CHECK(out.digimon[0].injured);
}

void test_refusals() {
    const GrowthData g = growth();
    // can_rest tells rest's refusal without acting (the sheet's Rest button)
    const auto refused = [&](Farm f, uint32_t who, Refusal why, bool waking = false) {
        const Farm before = f;
        const bool told = waking || f.can_rest(who, g) == why;
        const CommandResult r = waking ? f.wake(who) : f.rest(who, g);
        return told && r.refusal == why && r.events.empty() && f == before;
    };
    CHECK(hurt().can_rest(0, g) == Refusal::None);
    CHECK(refused(hurt(), 3, Refusal::NoSuchDigimon));
    Farm egg = no_infirmary();  // the egg comes first
    egg.digimon[0].stage = 0;
    CHECK(refused(egg, 0, Refusal::IsEgg));
    CHECK(refused(no_infirmary(), 0, Refusal::NoInfirmary));
    Farm resting_nowhere = no_infirmary();
    resting_nowhere.digimon[0].resting = true;
    CHECK(refused(resting_nowhere, 0, Refusal::NoInfirmary));
    Farm again = hurt();
    again.digimon[0].resting = true;
    again.digimon[0].hp = again.digimon[0].max_hp;
    again.digimon[0].tp = again.digimon[0].max_tp;
    CHECK(refused(again, 0, Refusal::Resting));  // already resting, before full
    // Review Focus 5: everything full gives Full; waking one who is not resting gives NotResting
    Farm full = hurt();
    full.digimon[0].hp = full.digimon[0].max_hp;
    full.digimon[0].tp = full.digimon[0].max_tp;
    CHECK(refused(full, 0, Refusal::Full));
    CHECK(refused(hurt(), 0, Refusal::NotResting, true));
    CHECK(refused(hurt(), 5, Refusal::NoSuchDigimon, true));
    // a facility kind with a timed HP effect is what makes an infirmary: the growth data without it has none
    const GrowthData none = growth(kGrowthFacilities);
    Farm f = hurt();
    const Farm before = f;
    CHECK(f.rest(0, none).refusal == Refusal::NoInfirmary && f == before);
    CHECK(infirmary_of(hurt(), g) && infirmary_of(hurt(), g)->id == "mini_infirmary" && !infirmary_of(hurt(), none));
    // the one who rests does not train
    Farm t = hurt();
    t.digimon[0].hp = t.digimon[0].max_hp;
    t.digimon[0].resting = true;
    const Farm t_before = t;
    CHECK(t.train(0, "empty_lot", g).refusal == Refusal::Resting && t == t_before);
}

}  // namespace

int main() {
    test_natural_return();
    test_infirmary();
    test_waking();
    test_injury();
    test_refusals();
    if (failures) std::fprintf(stderr, "%d check(s) failed\n", failures);
    return failures ? 1 : 0;
}
