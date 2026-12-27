// Stress, sickness, injury, near death and what cures them (docs/desenho-remake-cuidado-completo.md, "Regras";
// docs/rom-facts.md, "Saúde e estresse").
#include <algorithm>
#include <cstdio>
#include <string>

#include "growth_data.hpp"
#include "growth_fixture.hpp"
#include "health.hpp"
#include "species_fixture.hpp"
#include "evolution.hpp"
#include "titles.hpp"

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

GrowthData growth() {
    std::string error, layer = kGrowthFacilities;
    layer.replace(layer.rfind("]}"), 2, R"(,
    {"id": "mini_infirmary", "index": 15, "name": "Mini Infirmary", "outcomes": [{"weight": 100, "gains": []}],
     "effects": [], "timed": [{"every": 2, "kind": "hp", "amount": 8}, {"every": 6, "kind": "stress", "amount": -1}]}]})");
    const auto table = SpeciesTable::load(growth_species_layer(100000), error);  // no deadline gets in the way
    auto g = table ? GrowthData::load("", "", layer, growth_rules(), *table, error) : std::nullopt;
    if (!g) {
        std::fprintf(stderr, "growth: %s\n", error.c_str());
        std::abort();
    }
    return *g;
}

int count(const std::vector<Event>& events, EventKind kind) {
    return int(std::count_if(events.begin(), events.end(), [&](const Event& e) { return e.kind == kind; }));
}

// The slice's Botamon at 08:40, neither hungry nor about to soil for the next days.
Farm calm() {
    Farm f = slice_farm();
    Digimon& d = f.digimon[0];
    d.satiety = 4;
    d.next_hunger = 1000000;
    d.since_waste = 0;
    return f;
}
// `n` ticks of the health alone.
std::vector<Event> ticks(Farm& f, uint32_t n, const GrowthData* g = nullptr) {
    std::vector<Event> events;
    for (uint32_t i = 0; i < n; i++) health_tick(f, 0, events, g);
    return events;
}

void test_waste_stresses() {
    Farm f = calm();
    f.waste = {{0, "botamon", 1}, {0, "botamon", 2}, {5, "botamon", 3, "playground"}};  // the last one is in another cage
    CHECK(dirt_of(f, 0) == 2);
    ticks(f, 60);
    CHECK(f.digimon[0].stress == 0 && f.digimon[0].since_dirty == 60);
    ticks(f, 1);
    CHECK(f.digimon[0].stress == 2 && f.digimon[0].since_dirty == 0);
    // a clean floor lets the counter fall, one a tick (0x0211C560)
    f.digimon[0].since_dirty = 3;
    f.waste.clear();
    ticks(f, 2);
    CHECK(f.digimon[0].since_dirty == 1);
    ticks(f, 2);
    CHECK(f.digimon[0].since_dirty == 0 && f.digimon[0].stress == 2);
    // in the infirmary its floor is not under it
    Farm bed = calm();
    bed.waste = {{0, "botamon", 1}};
    bed.digimon[0].resting = true;
    ticks(bed, 200);
    CHECK(bed.digimon[0].stress == 0);
    // back from a battle the waste counts once; over the night it does not
    Farm away = calm();
    away.waste = {{0, "botamon", 1}, {0, "botamon", 2}};
    health_pass(away, 0, 120, false);
    CHECK(away.digimon[0].stress == 2);
    health_pass(away, 0, 540, true);
    CHECK(away.digimon[0].stress == 2);
}

void test_falls_sick() {
    Farm f = calm();
    f.digimon[0].stress = 99;
    f.digimon[0].bond = 3;
    f.digimon[0].care_mistakes = 6;
    CHECK(ticks(f, 1).empty() && !f.digimon[0].sick);
    f.digimon[0].stress = 100;
    const auto e = ticks(f, 1);
    CHECK(count(e, EventKind::Sick) == 1 && f.digimon[0].sick && f.digimon[0].bond == 0 &&
          f.digimon[0].care_mistakes == 7);
    CHECK(ticks(f, 5).empty() && f.digimon[0].care_mistakes == 7);  // once
}

void test_near_death() {
    // untreated for 1200 ticks; the bond loses 1
    Farm f = calm();
    f.digimon[0].injured = true;
    f.digimon[0].bond = 10;
    f.digimon[0].untreated = 1198;
    CHECK(ticks(f, 1).empty() && f.digimon[0].untreated == 1199 && !f.digimon[0].near_death);
    CHECK(count(ticks(f, 1), EventKind::NearDeath) == 1 && f.digimon[0].near_death && f.digimon[0].bond == 9);
    ticks(f, 10);
    CHECK(f.digimon[0].untreated == 1200 && f.digimon[0].dying == 10);  // the first counter stands still
    // hungry for 1200
    Farm h = calm();
    h.digimon[0].satiety = 2;
    h.digimon[0].starving = 1199;
    CHECK(count(ticks(h, 1), EventKind::NearDeath) == 1 && h.digimon[0].starving == 1200 && !weak_only(h.digimon[0]));
    Farm fed = calm();
    fed.digimon[0].satiety = 3;
    fed.digimon[0].starving = 500;
    ticks(fed, 1);
    CHECK(fed.digimon[0].starving == 500);  // the night's three points do not clear it; a meal does
    fed.digimon[0].satiety = 2;
    health_bite(fed.digimon[0]);  // the point is there when it is called
    CHECK(fed.digimon[0].starving == 500);
    fed.digimon[0].satiety = 3;
    health_bite(fed.digimon[0]);
    CHECK(fed.digimon[0].starving == 0);
    // the HP at a tenth; it comes back above it by itself
    Farm w = calm();
    w.digimon[0].hp = 33;  // of 320
    CHECK(ticks(w, 1).empty());
    w.digimon[0].hp = 32;
    CHECK(count(ticks(w, 1), EventKind::NearDeath) == 1 && weak_only(w.digimon[0]));
    w.digimon[0].hp = 33;
    CHECK(count(ticks(w, 1), EventKind::Recovered) == 1 && !w.digimon[0].near_death && w.digimon[0].dying == 0);
}

void test_gone() {
    const GrowthData g = growth();
    Farm f = calm();
    f.digimon[0].sick = true;
    f.digimon[0].near_death = true;
    f.digimon[0].untreated = 1200;
    f.digimon[0].dying = 1439;
    CHECK(ticks(f, 1, &g).empty() && f.digimon[0].dying == 1440 && f.digimon[0].stage == 1);
    const auto e = ticks(f, 1, &g);
    CHECK(e.size() == 1 && e[0].kind == EventKind::Lost && e[0].outcome == 1 && f.digimon[0].stage == 0 &&
          f.digimon[0].generation == 1 && !f.digimon[0].sick && f.digimon[0].dying == 0 && f.digimon[0].hatch_at > 0);
    CHECK(ticks(f, 5, &g).empty());  // an egg
    // the night's units go to one counter only
    Farm n = calm();
    n.digimon[0].sick = true;
    health_pass(n, 0, 540, true);
    CHECK(n.digimon[0].untreated == 540 && n.digimon[0].dying == 0);
    n.digimon[0].near_death = true;
    health_pass(n, 0, 540, true);
    CHECK(n.digimon[0].untreated == 540 && n.digimon[0].dying == 540);
}

void test_cure() {
    const uint32_t bandage[] = {0, 100, 100, 90, 80, 60, 50}, medicine[] = {0, 50, 50, 60, 80, 90, 100};
    for (uint32_t s = 0; s <= 6; s++)
        CHECK(cure_chance(Cure::Bandage, s) == bandage[s] && cure_chance(Cure::Medicine, s) == medicine[s]);
    Farm f = calm();
    CHECK(f.can_cure(7, Cure::Bandage) == Refusal::NoSuchDigimon);
    CHECK(f.cure(0, Cure::Bandage).refusal == Refusal::NotNeeded && f.stock.bandages == 10);
    Digimon& d = f.digimon[0];
    d.injured = true;
    d.fatigue = 60;
    d.untreated = 1200;
    d.near_death = true;
    d.dying = 50;
    CHECK(f.can_cure(0, Cure::Medicine) == Refusal::NotNeeded);
    const CommandResult r = f.cure(0, Cure::Bandage);
    CHECK(r.refusal == Refusal::None && !r.events.empty() && r.events[0].kind == EventKind::Cured &&
          r.events[0].id == "bandage" && r.events[0].outcome == 1);
    // at once, also out of near death
    CHECK(!d.injured && d.fatigue == 0 && d.untreated == 0 && d.bond == 2 && !d.near_death && d.dying == 0 &&
          count(r.events, EventKind::Recovered) == 1 && f.stock.bandages == 9);
    f.stock.bandages = 0;
    d.injured = true;
    CHECK(f.cure(0, Cure::Bandage).refusal == Refusal::NoItem && d.injured);
    // the medicine works half the times at this stage: each one is spent, a failure stresses it
    int worked = 0, failed = 0;
    for (uint64_t seed = 1; seed <= 400; seed++) {
        Farm m = calm();
        m.rng = seed;
        m.digimon[0].sick = true;
        m.digimon[0].stress = 98;
        const CommandResult c = m.cure(0, Cure::Medicine);
        CHECK(m.stock.medicine == 9 && c.events.size() == 1);
        if (c.events[0].outcome) {
            worked++;
            CHECK(!m.digimon[0].sick && m.digimon[0].stress == 0 && m.digimon[0].bond == 2);
        } else {
            failed++;
            CHECK(m.digimon[0].sick && m.digimon[0].stress == 99 && m.digimon[0].bond == 0);
        }
    }
    CHECK(worked > 160 && failed > 160);
    Farm egg = calm();
    egg.digimon[0].stage = 0;
    CHECK(egg.cure(0, Cure::Medicine).refusal == Refusal::IsEgg);
}

void test_protein_and_bites() {
    Farm f = calm();
    f.digimon[0].satiety = 1;
    f.digimon[0].hp = 100;
    f.digimon[0].stress = 30;
    CHECK(f.feed_protein(0).refusal == Refusal::None && f.stock.protein == 9 && f.stock.food == 50);
    CHECK(f.digimon[0].food_on_floor == 4 && f.digimon[0].protein_on_floor == 4 && f.digimon[0].eating);
    for (uint32_t i = 0; i < 300 && f.digimon[0].food_on_floor; i++) {
        std::vector<Event> events;
        eat_minute(f, 0, events);  // the meal alone: no HP by the hour
    }
    const Digimon& d = f.digimon[0];
    CHECK(d.satiety == 5 && d.hp == 100 + 4 * 3 && d.boost == 1 && d.fatigue == 1 && d.protein_bites == 0 &&
          d.protein_on_floor == 0 && d.stress == 30);  // not full: the stress stays
    f.digimon[0].boost = 5;
    f.digimon[0].protein_bites = 3;
    f.digimon[0].protein_on_floor = f.digimon[0].food_on_floor = 1;
    health_bite(f.digimon[0]);
    CHECK(f.digimon[0].boost == 5 && f.digimon[0].fatigue == 2 && f.digimon[0].protein_bites == 0);
    // full: -10
    f.digimon[0].food_on_floor = 1;
    f.digimon[0].satiety = 6;
    health_bite(f.digimon[0]);
    CHECK(f.digimon[0].stress == 20);
    f.stock.protein = 0;
    f.digimon[0].satiety = 1;
    CHECK(f.feed_protein(0).refusal == Refusal::NoItem);
    f.stock.protein = 1;
    f.digimon[0].satiety = 6;
    CHECK(f.feed_protein(0).refusal == Refusal::Full && f.stock.protein == 1);
    // the new day takes the boost
    std::vector<Event> events;
    pass_night(f, 0, events);
    CHECK(f.digimon[0].boost == 0);
}

void test_rotten_food() {
    Farm f = calm();
    Digimon& d = f.digimon[0];
    d.satiety = 4;
    f.feed(0);
    d.food_age = 1438;
    ticks(f, 1);
    CHECK(d.food_age == 1439 && !rotten(d) && dirt_of(f, 0) == 0);
    ticks(f, 1);
    CHECK(rotten(d) && dirt_of(f, 0) == 1);
    d.food_on_floor = 5;
    CHECK(dirt_of(f, 0) == 2);  // the portions
    CHECK(f.feed(0).refusal == Refusal::Rotten && f.feed_protein(0).refusal == Refusal::Rotten && f.stock.food == 49);
    // a point of it is 4 bites of +50: the next tick it is sick
    health_bite(d);
    CHECK(d.stress == 100);
    const CommandResult r = f.clean(0);
    CHECK(r.refusal == Refusal::None && r.events.size() == 1 && d.food_on_floor == 0 && d.food_age == 0 && !d.eating);
    CHECK(f.clean(0).refusal == Refusal::NothingToClean);
    f.feed(0);
    CHECK(d.food_age == 0 && f.clean(0).refusal == Refusal::NothingToClean);  // good food stays
    health_pass(f, 0, 540, true);
    CHECK(d.food_age == 270);
}

void test_petting() {
    Farm f = calm();
    f.digimon[0].stress = 3;
    CHECK(f.pet(0).refusal == Refusal::None && f.pet(0).refusal == Refusal::Busy);
    ticks(f, 5);
    CHECK(f.digimon[0].stress == 3 && f.digimon[0].bond == 0);
    ticks(f, 1);
    CHECK(f.digimon[0].stress == 2 && f.digimon[0].bond == 1);
    ticks(f, 60);
    CHECK(f.digimon[0].stress == 0 && f.digimon[0].bond == 5 && f.digimon[0].petting == 0);
    CHECK(f.can_pet(0) == Refusal::None && f.can_pet(3) == Refusal::NoSuchDigimon);
    f.digimon[0].eating = true;
    CHECK(f.pet(0).refusal == Refusal::Busy);
    f.digimon[0].resting = true;
    CHECK(f.pet(0).refusal == Refusal::Resting);
    f.digimon[0].stage = 0;
    CHECK(f.pet(0).refusal == Refusal::IsEgg);
}

void test_infirmary() {
    const GrowthData g = growth();
    Farm f = calm();
    f.facilities = {{"mini_infirmary", 0}};
    CHECK(f.can_rest(0, g) == Refusal::Full);
    f.digimon[0].injured = true;
    CHECK(f.can_rest(0, g) == Refusal::Full);  // the bed does not heal it: the bandage does
    f.digimon[0].stress = 2;
    CHECK(f.rest(0, g).refusal == Refusal::None);
    auto e = f.step(24, &g);  // 12 ticks
    CHECK(f.digimon[0].stress == 0 && !f.digimon[0].resting && count(e, EventKind::Woke) == 1);
    f.digimon[0].stress = 100;
    f.digimon[0].sick = true;
    f.rest(0, g);
    pass_night(f, 0, e, &g);
    CHECK(f.digimon[0].stress == 100 - 540 / 2 / 6 && f.digimon[0].injured && f.digimon[0].sick);
    // an infirmary that does not lower the stress does not keep it for that
    std::string error, layer = kGrowthFacilities;
    layer.replace(layer.rfind("]}"), 2, R"(, {"id": "mini_infirmary", "index": 15, "name": "I", "outcomes": [],
        "effects": [], "timed": [{"every": 2, "kind": "hp", "amount": 8}]}]})");
    const auto plain = GrowthData::load("", "", layer, growth_rules(), botamon_table(), error);
    CHECK(plain && f.wake(0).refusal == Refusal::None && f.can_rest(0, *plain) == Refusal::Full);
}

void test_worse_in() {
    Farm f = calm();  // 08:40
    CHECK(!minutes_to_worse(f, 0));
    f.digimon[0].sick = true;
    f.digimon[0].untreated = 1190;
    CHECK(minutes_to_worse(f, 0) == 19);  // the ticks of the odd minutes: 08:41 ... 08:59
    f.digimon[0].untreated = 0;
    // it is what step does
    const uint32_t at = *minutes_to_worse(f, 0);
    Farm run = f;
    CHECK(count(run.step(at - 1), EventKind::NearDeath) == 0 && count(run.step(1), EventKind::NearDeath) == 1);
    const GrowthData g = growth();
    const uint32_t gone = *minutes_to_worse(run, 0);
    CHECK(count(run.step(gone - 1, &g), EventKind::Lost) == 0 && count(run.step(1, &g), EventKind::Lost) == 1);
}

// Hunger has its own countdown, and the earlier one tells. The night, which brings the satiety back to 3, stops it.
void test_worse_by_hunger() {
    Farm f = calm();  // 08:40
    Digimon& d = f.digimon[0];
    d.satiety = 2;
    d.starving = 1100;
    const auto at = minutes_to_worse(f, 0);
    CHECK(at == 199);  // well, but for the hunger
    d.sick = true;
    d.untreated = 100;
    CHECK(minutes_to_worse(f, 0) == 199);
    Farm run = f;
    CHECK(count(run.step(198), EventKind::NearDeath) == 0 && count(run.step(1), EventKind::NearDeath) == 1);
    d.sick = false;
    d.starving = 100;
    CHECK(!minutes_to_worse(f, 0));  // not today
    d.starving = 1100;
    d.food_on_floor = 4;
    CHECK(!minutes_to_worse(f, 0));  // it is going to eat
}

// One portion each morning, more than it eats at once: what is left is never old enough to spoil the new one.
void test_a_portion_a_day_never_spoils() {
    Farm f = slice_farm();
    const GrowthData g = growth();
    f.digimon[0].satiety = 4;
    int sick = 0;
    int spoiled = 0;
    for (int morning = 0; morning < 8; morning++) {  // 08:40, then 07:10 of each day
        CHECK(f.feed(0).refusal == Refusal::None);
        const uint32_t day = f.clock.minutes / 1440;
        while (f.clock.minutes / 1440 == day || f.clock.minutes % 1440 < 430) {
            f.waste.clear();
            sick += count(f.step(1, &g), EventKind::Sick);
            spoiled += rotten(f.digimon[0]);
        }
    }
    CHECK(spoiled == 0);
    CHECK(sick == 0);
}

void test_boost_and_evolution() {
    Farm f = calm();
    f.digimon[0].boost = 3;
    f.digimon[0].protein_bites = 2;
    CHECK(player_side(f, {0}, {})[0].boost == 3);
    std::vector<Event> events;
    FighterEnd end;
    end.digimon = 0;
    end.hp = 100;
    apply_side(f, 1, -1, {end}, true, events);
    CHECK(f.digimon[0].boost == 0 && f.digimon[0].protein_bites == 0);
    // a new body: well again, with the bond it had
    const GrowthData g = growth();
    Digimon& d = f.digimon[0];
    d.sick = d.injured = d.near_death = true;
    d.stress = d.fatigue = 90, d.bond = 40, d.untreated = d.starving = 1200, d.dying = 9, d.petting = 4;
    evolve(f, 0, "koromon", g, events);
    CHECK(d.species == "koromon" && !d.sick && !d.injured && !d.near_death && d.stress == 0 && d.fatigue == 0 &&
          d.bond == 40 && d.untreated == 0 && d.starving == 0 && d.dying == 0 && d.petting == 0);
}

void test_through_the_step() {
    // three days without cleaning or feeding: sick on the way, and nothing breaks
    const GrowthData g = growth();
    Farm f = slice_farm();
    const auto e = f.step(5 * 900, &g);
    CHECK(count(e, EventKind::Hungry) > 0 && f.digimon[0].stress > 0);
    CHECK(f.digimon[0].starving > 0);
}

}  // namespace

int main() {
    test_waste_stresses();
    test_falls_sick();
    test_near_death();
    test_gone();
    test_cure();
    test_protein_and_bites();
    test_rotten_food();
    test_petting();
    test_infirmary();
    test_worse_in();
    test_worse_by_hunger();
    test_a_portion_a_day_never_spoils();
    test_boost_and_evolution();
    test_through_the_step();
    if (failures) std::fprintf(stderr, "%d check(s) failed\n", failures);
    else std::printf("health: all checks passed\n");
    return failures ? 1 : 0;
}
