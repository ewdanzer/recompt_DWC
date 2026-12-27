// Evolution, the end of the cycle and hatching (docs/desenho-remake-ciclo-treino.md, "Evolução", "Fim do ciclo").
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <string>

#include "evolution.hpp"
#include "farm_json.hpp"
#include "growth_data.hpp"
#include "growth_fixture.hpp"
#include "rng.hpp"

using namespace remake::core;

static int failures = 0;
#define CHECK(cond)                                                                       \
    do {                                                                                  \
        if (!(cond)) {                                                                    \
            std::fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond); \
            failures++;                                                                   \
        }                                                                                 \
    } while (0)

namespace {

// The remake layer of these tests: a way out of the Rookie that the morning check sees too (stopped by rank 0), and
// a second Baby I with a path.
constexpr const char* kRemakeEvolutions = R"({"layer": "remake", "format": 2, "evolutions": [
    {"from": "numemon", "to": "monzaemon", "priority": 10, "default": false, "requirements": []},
    {"from": "punimon", "to": "tokomon", "priority": 10, "default": true, "requirements": []}]})";

template <typename T>
T or_die(std::optional<T> v, const std::string& error, const char* what) {
    if (!v) {
        std::fprintf(stderr, "%s: %s\n", what, error.c_str());
        std::abort();
    }
    return *v;
}

SpeciesTable table(int botamon_deadline = 1440) {
    std::string error;
    return or_die(SpeciesTable::load(growth_species_layer(botamon_deadline), error), error, "table");
}

GrowthData growth(const SpeciesTable& t, const std::string& rules = growth_rules(),
                  const char* evolutions = kGrowthEvolutions, const char* remake = kRemakeEvolutions) {
    std::string error;
    return or_die(GrowthData::load(evolutions, remake, kGrowthFacilities, rules, t, error), error, "growth");
}

// new_game.json on the fixture's table: Botamon, 08:40 of day 0, stage clock 13.
Farm farm_on(const SpeciesTable& t) {
    std::string error;
    return or_die(new_game(t, error), error, "farm");
}

constexpr uint32_t at(uint32_t day, uint32_t hour, uint32_t minute) { return day * 1440 + hour * 60 + minute; }

int32_t& holy(Digimon& d) { return d.affinity[size_t(Category::Holy)]; }
int32_t& dark(Digimon& d) { return d.affinity[size_t(Category::Dark)]; }

// Makes digimon[0] a `species` of the table, its stage clock past its deadline.
void become(Farm& f, const SpeciesTable& t, const char* species) {
    const Species* s = t.find(species);
    f.digimon[0].species = species;
    f.digimon[0].stage = s->stage;
    f.digimon[0].care = s->care;
    f.digimon[0].stage_clock = s->deadline + 1;
}

void test_meets() {
    Digimon d;
    using R = Requirement;
    d.affinity[size_t(Category::Holy)] = 20;
    CHECK(meets(d, R{R::Affinity, Category::Holy, 20}) && !meets(d, R{R::Affinity, Category::Holy, 21}));
    CHECK(!meets(d, R{R::Affinity, Category::Dark, 1}) && meets(d, R{R::Affinity, Category::Dark, -5}));
    d.battles = 5;
    d.wins = 3;  // 60 %
    CHECK(meets(d, R{R::Battles, Category::Virus, 5}) && !meets(d, R{R::Battles, Category::Virus, 6}));
    CHECK(meets(d, R{R::WinRate, Category::Virus, 60}) && !meets(d, R{R::WinRate, Category::Virus, 61}));
    d.generation = 2;
    CHECK(meets(d, R{R::EggReturns, Category::Virus, 2}) && !meets(d, R{R::EggReturns, Category::Virus, 3}));
    d.care_mistakes = 3;
    CHECK(meets(d, R{R::CareMistakesMax, Category::Virus, 3}) && !meets(d, R{R::CareMistakesMax, Category::Virus, 2}));
    CHECK(meets(d, R{R::CareMistakesMin, Category::Virus, 3}) && !meets(d, R{R::CareMistakesMin, Category::Virus, 4}));
    d.max_hp = 500;
    d.speed = 40;
    CHECK(meets(d, R{R::Stat, Category::Hp, 500}) && !meets(d, R{R::Stat, Category::Hp, 510}));
    CHECK(meets(d, R{R::Stat, Category::Speed, 40}) && !meets(d, R{R::Stat, Category::Speed, 41}));
    Digimon fresh;  // no battles: a win rate of 0
    CHECK(!meets(fresh, R{R::WinRate, Category::Virus, 1}));
}

void test_branches() {
    const SpeciesTable t = table();
    const GrowthData g = growth(t);
    auto decided = [&](int32_t h, int32_t k, CheckMode mode) {
        Farm f = farm_on(t);
        holy(f.digimon[0]) = h;
        dark(f.digimon[0]) = k;
        return decide(f, 0, mode, g);
    };
    Decision d = decided(20, 0, CheckMode::Deadline);
    CHECK(d.what == Decision::Evolve && d.to == "tokomon");
    d = decided(0, 20, CheckMode::Deadline);
    CHECK(d.what == Decision::Evolve && d.to == "pagumon");
    d = decided(20, 20, CheckMode::Deadline);
    CHECK(d.what == Decision::Evolve && d.to == "tokomon");
    d = decided(19, 0, CheckMode::Deadline);
    CHECK(d.what == Decision::Evolve && d.to == "koromon");  // the default
    CHECK(decided(19, 0, CheckMode::Early).what == Decision::None);
    CHECK(decided(20, 0, CheckMode::Early).to == "tokomon");
}

std::vector<Event> of_kind(const std::vector<Event>& events, EventKind k) {
    std::vector<Event> out;
    for (const Event& e : events)
        if (e.kind == k) out.push_back(e);
    return out;
}

void test_step_at_the_deadline() {
    const SpeciesTable t = table(30);
    const GrowthData g = growth(t);
    Farm before = farm_on(t);
    before.digimon[0].stage_clock = 31;
    before.early_check_day = 0;  // the morning check already ran today
    Farm f = before;
    f.clock.minutes = at(0, 21, 28);
    std::vector<Event> e = f.step(1, &g);
    CHECK(of_kind(e, EventKind::Evolved).size() == 1 && f.digimon[0].species == "koromon");
    if (!of_kind(e, EventKind::Evolved).empty()) {
        const Event ev = of_kind(e, EventKind::Evolved)[0];
        CHECK(ev.minutes == at(0, 21, 29) && ev.species == "koromon" && ev.digimon == 0);
    }
    Farm late = before;
    late.clock.minutes = at(0, 21, 30);
    e = late.step(1, &g);  // 21:31
    CHECK(of_kind(e, EventKind::Evolved).empty() && late.digimon[0].species == "botamon");
    e = late.step(28, &g);  // up to 21:59
    CHECK(of_kind(e, EventKind::Evolved).empty() && late.digimon[0].species == "botamon");
    e = late.step(1, &g);  // 22:00 is 07:00 of day 1
    const auto evolved = of_kind(e, EventKind::Evolved);
    CHECK(evolved.size() == 1 && evolved[0].minutes == at(1, 7, 0) && late.digimon[0].species == "koromon");
    CHECK(late.early_check_day == 1u);  // the morning check ran first, and found nothing
    // No growth data: the care alone, as before.
    Farm plain = before;
    plain.clock.minutes = at(0, 21, 28);
    plain.step(1);
    CHECK(plain.digimon[0].species == "botamon");
}

void test_evolve_sets_the_new_form() {
    const SpeciesTable t = table();
    const GrowthData g = growth(t);
    Farm f = farm_on(t);
    Digimon& d = f.digimon[0];
    d.attack = 21;   // the top of 10..21
    d.defense = 15;  // the same range in both forms
    d.hp = 160;
    d.max_hp = 320;
    d.satiety = 6;
    d.stage_clock = 900;
    d.since_waste = 40;
    d.battles = 4;
    d.wins = 2;
    d.care_mistakes = 1;
    d.deadline_extended = true;
    d.deadline_override = 5760;
    holy(d) = 20;
    std::vector<Event> events;
    evolve(f, 0, "tokomon", g, events);
    CHECK(d.species == "tokomon" && d.stage == 2 && d.attack == 29 && d.defense == 15);
    CHECK(d.max_hp == 400 && d.hp == 200);  // 320 in 280..510 -> 400 in 360..590; half of it as before
    CHECK(d.stage_clock == 0 && d.since_waste == 0 && d.battles == 0 && d.wins == 0 && d.care_mistakes == 0);
    CHECK(!d.deadline_extended && d.deadline_override == 0 && d.next_hunger == 360 && d.satiety == 6);
    CHECK(holy(d) == 20);  // the counters stay
    CHECK(events.size() == 1 && events[0].kind == EventKind::Evolved && events[0].species == "tokomon");
    CHECK(f.guide.paths.size() == 1 && f.guide.paths[0] == std::make_pair(std::string("botamon"), std::string("tokomon")));
    CHECK(f.guide.seen.size() == 2 && f.guide.seen[1] == "tokomon");
    Farm other = farm_on(t);  // seen and walked once only; the bottom of the range goes to the bottom
    other.guide = f.guide;
    other.digimon[0].attack = 10;
    evolve(other, 0, "tokomon", g, events);
    CHECK(other.guide == f.guide && other.digimon[0].attack == 18);
}

void test_enter() {
    const SpeciesTable t = table();
    const GrowthData g = growth(t);
    Farm f = farm_on(t);
    f.clock.minutes = at(3, 7, 0);
    holy(f.digimon[0]) = 20;
    std::vector<Event> e = f.enter(g);
    CHECK(of_kind(e, EventKind::Evolved).size() == 1 && f.early_check_day == 3u);
    Farm again = farm_on(t);
    again.clock.minutes = at(3, 9, 0);
    again.early_check_day = 3;
    holy(again.digimon[0]) = 20;
    const Farm unchanged = again;
    CHECK(again.enter(g).empty() && again == unchanged);
    for (uint32_t minute : {at(3, 6, 59), at(3, 21, 31)}) {
        Farm off = farm_on(t);
        off.clock.minutes = minute;
        holy(off.digimon[0]) = 20;
        CHECK(off.enter(g).empty() && !off.early_check_day.has_value() && off.digimon[0].species == "botamon");
    }
    Farm next_year = farm_on(t);  // the same day of another year is another day
    next_year.clock.minutes = at(3, 10, 0);
    next_year.clock.year = 1;
    next_year.early_check_day = 3;
    holy(next_year.digimon[0]) = 20;
    CHECK(of_kind(next_year.enter(g), EventKind::Evolved).size() == 1 && next_year.early_check_day == 35u);
}

void test_rank() {
    const SpeciesTable t = table();
    const GrowthData g = growth(t);
    Farm f = farm_on(t);
    become(f, t, "numemon");  // a Rookie; rank 0 stops at stage 3
    Decision d = decide(f, 0, CheckMode::Deadline, g);
    CHECK(d.what == Decision::Lose);
    std::vector<Event> events = f.step(1, &g);
    const auto lost = of_kind(events, EventKind::Lost);
    CHECK(lost.size() == 1 && f.digimon[0].species == "digitama" && f.digimon[0].stage == 0);
    CHECK(f.digimon[0].generation == 1 && f.digimon[0].hatch_at == at(1, 7, 0));
    if (!lost.empty()) CHECK(lost[0].species == "digitama");

    Farm famous = farm_on(t);
    become(famous, t, "numemon");
    famous.digimon[0].bond = 50;
    events = famous.step(1, &g);
    CHECK(of_kind(events, EventKind::Extended).size() == 1 && famous.digimon[0].deadline_extended &&
          famous.digimon[0].deadline_override == 17280 && famous.digimon[0].species == "numemon");
    CHECK(deadline_at(famous, 0, t).has_value());
    famous.digimon[0].stage_clock = 17279;  // 08:42 does not tick: the new deadline is not passed
    CHECK(famous.step(1, &g).empty() && famous.digimon[0].stage == 3);
    famous.digimon[0].stage_clock = 17281;
    events = famous.step(1, &g);
    CHECK(of_kind(events, EventKind::Lost).size() == 1 && famous.digimon[0].stage == 0);

    Farm early = farm_on(t);  // the morning check, stopped by the rank: an extension, once
    become(early, t, "numemon");
    early.digimon[0].stage_clock = 0;
    d = decide(early, 0, CheckMode::Early, g);
    CHECK(d.what == Decision::Extend);
    early.digimon[0].deadline_extended = true;
    CHECK(decide(early, 0, CheckMode::Early, g).what == Decision::None);

    Farm higher = farm_on(t);
    become(higher, t, "numemon");
    higher.rank = 2;  // up to stage 4
    d = decide(higher, 0, CheckMode::Deadline, g);
    CHECK(d.what == Decision::Evolve && d.to == "monzaemon");
}

void test_capacity() {
    const SpeciesTable t = table();
    const GrowthData g = growth(t, growth_rules(25, 7, 20));
    Farm f = farm_on(t);
    f.digimon.push_back(f.digimon[0]);  // two of size 12
    holy(f.digimon[0]) = 20;
    CHECK(decide(f, 0, CheckMode::Deadline, g).what == Decision::Blocked);
    f.digimon[0].stage_clock = 1441;
    f.early_check_day = 0;
    f.clock.minutes = at(0, 9, 59);
    std::vector<Event> events = f.step(1, &g);  // 10:00: the warning, once an hour
    CHECK(of_kind(events, EventKind::Blocked).size() == 1 && of_kind(events, EventKind::Evolved).empty());
    CHECK(f.digimon[0].species == "botamon" && f.digimon[0].stage_clock == 1441);
    events = f.step(30, &g);
    CHECK(of_kind(events, EventKind::Blocked).empty() && f.digimon[0].species == "botamon");
    f.digimon.pop_back();  // room again: it evolves at the next minute
    events = f.step(1, &g);
    CHECK(of_kind(events, EventKind::Evolved).size() == 1 && f.digimon[0].species == "tokomon");
}

void test_ultimate_without_a_candidate() {
    const SpeciesTable t = table();
    const GrowthData g = growth(t);
    Farm f = farm_on(t);
    become(f, t, "andromon");
    f.rank = 6;
    CHECK(decide(f, 0, CheckMode::Deadline, g).what == Decision::Lose);
    f.digimon[0].bond = 50;  // stage 5 extends to 30240
    CHECK(decide(f, 0, CheckMode::Deadline, g).what == Decision::Extend);
    become(f, t, "andromon");
    f.digimon[0].bond = 50;
    f.digimon[0].stage = 6;  // stage 6 has no next deadline (0): it leaves
    CHECK(decide(f, 0, CheckMode::Deadline, g).what == Decision::Lose);
}

void test_generations() {
    const SpeciesTable t = table();
    const GrowthData g = growth(t);
    for (uint32_t generation : {99u, 100u}) {
        Farm f = farm_on(t);
        f.digimon[0].generation = generation;
        std::vector<Event> events;
        lose(f, 0, g, events);
        CHECK(f.digimon[0].species == "digitama_7" && f.digimon[0].generation == 100);
    }
    Farm f = farm_on(t);
    f.digimon[0].generation = 2;  // egg 3 is not in the table: the first egg
    std::vector<Event> events;
    lose(f, 0, g, events);
    CHECK(f.digimon[0].species == "digitama" && f.digimon[0].generation == 3);
}

void test_egg() {
    const SpeciesTable t = table();
    const GrowthData g = growth(t);
    Farm f = farm_on(t);
    holy(f.digimon[0]) = 30;
    f.digimon[0].fatigue = 40;
    f.digimon[0].nature = 5;
    f.digimon[0].sp = {3, 4};
    Digimon& poor = f.digimon[0];  // at the bottom of every range: no legacy
    poor.max_hp = poor.max_tp = poor.attack = poor.defense = poor.wisdom = poor.speed = 0;
    poor.heat = poor.cold = poor.thunder = poor.light = poor.darkness = 0;
    std::vector<Event> events;
    lose(f, 0, g, events);
    const Digimon egg = f.digimon[0];
    CHECK(egg.stage == 0 && egg.satiety == 0 && egg.stage_clock == 0 && holy(f.digimon[0]) == 0 && egg.fatigue == 0);
    // the egg keeps the nature (ov018 makes the new record with the old +0x18) and has no SP
    CHECK(egg.nature == 5 && (egg.sp == std::array<uint32_t, 2>{0, 0}));
    f.clock.minutes = at(0, 12, 0);
    events = f.step(599, &g);  // to 21:59: no hunger, no waste, no hatching
    CHECK(events.empty() && f.digimon[0] == egg);
    uint64_t copy = f.rng;
    Rng hand{copy};
    const char* expected = hand.below(2) == 0 ? "botamon" : "punimon";  // the Baby I with a path, in table order
    events = f.step(1, &g);  // 07:00 of day 1
    const auto hatched = of_kind(events, EventKind::Hatched);
    CHECK(hatched.size() == 1 && f.digimon[0].species == expected && f.digimon[0].stage == 1);
    if (!hatched.empty()) CHECK(hatched[0].species == expected && hatched[0].minutes == at(1, 7, 0));
    const Digimon& born = f.digimon[0];
    CHECK(born.nature == 5);
    const StatRange hp = g.range(*t.find(expected), Category::Hp);
    const StatRange attack = g.range(*t.find(expected), Category::Attack);
    const StatRange heat = g.range(*t.find(expected), Category::Heat);
    CHECK(born.max_hp == uint32_t(hp.min) && born.hp == born.max_hp && born.attack == uint32_t(attack.min));
    CHECK(born.heat == heat.min && born.satiety == 6 && born.generation == 1 && born.next_hunger == 360);
    CHECK(std::count(f.guide.seen.begin(), f.guide.seen.end(), std::string(expected)) == 1);

    const GrowthData no_paths = growth(t, growth_rules(), R"({"layer": "base", "format": 2, "extractor": 4,
        "evolutions": []})", R"({"layer": "remake", "format": 2, "evolutions": []})");
    Farm stuck = farm_on(t);
    lose(stuck, 0, g, events);
    stuck.clock.minutes = at(0, 21, 59);
    events = stuck.step(1, &no_paths);
    CHECK(of_kind(events, EventKind::Blocked).size() == 1 && stuck.digimon[0].stage == 0);
}

// The SP of who evolves (docs/plano-remake-batalha.md, task 9; the design's reserve, task 2): one of the new species'
// three pairs, drawn with the farm's generator; a species without battle data leaves the SP as they were.
void test_sp_on_evolution() {
    std::string error;
    const SpeciesTable t = or_die(SpeciesTable::load(growth_species_layer(1440, true), error), error, "table");
    const GrowthData g = growth(t);
    const std::array<std::array<uint32_t, 2>, 3> pairs = t.find("koromon")->battle->sp_pairs;
    Farm f = farm_on(t);
    f.digimon[0].sp = {7, 8};
    uint64_t copy = f.rng;
    Rng hand{copy};
    const auto expected = pairs[hand.below(3)];
    Farm twin = f;
    std::vector<Event> events;
    evolve(f, 0, "koromon", g, events);
    CHECK(f.digimon[0].species == "koromon" && f.digimon[0].sp == expected && f.rng == copy);
    evolve(twin, 0, "koromon", g, events);
    CHECK(twin.digimon[0].sp == f.digimon[0].sp && twin.rng == f.rng);
    bool other = false;  // another seed may draw another pair
    for (uint64_t seed = 1; seed < 20 && !other; seed++) {
        Farm o = farm_on(t);
        o.rng = seed;
        evolve(o, 0, "koromon", g, events);
        other = o.digimon[0].sp != f.digimon[0].sp;
        CHECK(std::find(pairs.begin(), pairs.end(), o.digimon[0].sp) != pairs.end());
    }
    CHECK(other);

    const SpeciesTable plain = table();  // no battle data
    const GrowthData gp = growth(plain);
    Farm p = farm_on(plain);
    p.digimon[0].sp = {7, 8};
    const uint64_t before = p.rng;
    evolve(p, 0, "koromon", gp, events);
    CHECK(p.digimon[0].species == "koromon" && (p.digimon[0].sp == std::array<uint32_t, 2>{7, 8}) && p.rng == before);
}

// The legacy (docs/desenho-remake-heranca.md): a quarter of where each stat was in its range, and a move.
void test_legacy_stats() {
    const SpeciesTable t = table();
    const GrowthData g = growth(t);
    const auto top = [&](Digimon& d) {  // at the top of every range, or past it
        d.max_hp = 9000;
        d.max_tp = d.attack = d.defense = d.wisdom = d.speed = 900;
        d.heat = d.cold = d.thunder = d.light = d.darkness = 900;
    };
    std::vector<Event> events;
    Farm f = farm_on(t);
    become(f, t, "koromon");
    top(f.digimon[0]);
    const StatRange attack = g.range(*t.find("koromon"), Category::Attack);
    f.digimon[0].attack = uint32_t(attack.min);
    f.digimon[0].speed = 0;  // below the range: nothing, not less
    const uint64_t rng = f.rng;
    lose(f, 0, g, events);
    CHECK(f.rng == rng && f.digimon[0].legacy[0] == 250 && f.digimon[0].legacy[10] == 250);
    CHECK(f.digimon[0].legacy[2] == 0 && f.digimon[0].legacy[5] == 0);
    lose(f, 0, g, events);  // an egg keeps it
    CHECK(f.digimon[0].legacy[0] == 250);
    f.clock.minutes = at(0, 21, 59);
    f.step(1, &g);
    const Digimon& born = f.digimon[0];
    CHECK(born.stage == 1 && born.legacy == (std::array<uint32_t, 11>{}));
    const auto place = [&](Category c, int64_t part) {
        const StatRange r = g.range(*t.find(born.species), c);
        return r.min + ((r.max - r.min) * part + 500) / 1000;  // to the nearest
    };
    CHECK(born.max_hp == uint32_t(place(Category::Hp, 250) / 10 * 10) && born.hp == born.max_hp);
    CHECK(born.max_hp > uint32_t(place(Category::Hp, 0)) && born.tp == born.max_tp);
    CHECK(born.defense == uint32_t(place(Category::Defense, 250)) && born.attack == uint32_t(place(Category::Attack, 0)));
    CHECK(born.darkness == place(Category::Darkness, 250));
    // generation after generation with the best training: never more than a quarter
    for (int i = 0; i < 5; i++) {
        top(f.digimon[0]);
        lose(f, 0, g, events);
        CHECK(*std::max_element(f.digimon[0].legacy.begin(), f.digimon[0].legacy.end()) == 250);
        f.clock.minutes = (f.clock.minutes / 1440 + 1) * 1440 - 121;
        f.step(1, &g);
        CHECK(f.digimon[0].stage == 1);
    }
    Farm unknown = farm_on(t);
    top(unknown.digimon[0]);
    unknown.digimon[0].species = "nobody";
    lose(unknown, 0, g, events);
    CHECK(unknown.digimon[0].legacy == (std::array<uint32_t, 11>{}));
}

void test_legacy_move() {
    std::string error;
    const SpeciesTable t = or_die(SpeciesTable::load(growth_species_layer(1440, true), error), error, "table");
    const GrowthData g = growth(t);
    std::vector<Event> events;
    Farm f = farm_on(t);
    f.digimon[0].sp = {7, 2};
    lose(f, 0, g, events);
    CHECK(f.digimon[0].legacy_sp == 7 && (f.digimon[0].sp == std::array<uint32_t, 2>{0, 0}));
    f.clock.minutes = at(0, 21, 59);
    f.step(1, &g);
    CHECK(f.digimon[0].stage == 1 && f.digimon[0].legacy_sp == 7);
    Farm young = f;  // lost before it had a move of its own: the inherited one goes on
    lose(young, 0, g, events);
    CHECK(young.digimon[0].legacy_sp == 7);
    for (const char* to : {"koromon", "tokomon"}) {
        evolve(f, 0, to, g, events);
        CHECK(f.digimon[0].sp[0] >= 1 && f.digimon[0].sp[0] <= 3 && f.digimon[0].sp[1] == 7);
    }
    const uint32_t own = f.digimon[0].sp[0];
    lose(f, 0, g, events);
    CHECK(f.digimon[0].legacy_sp == own);  // its own before the one it had from the egg
    // drawn anyway: not twice
    Farm same = farm_on(t);
    same.digimon[0].legacy_sp = 1;
    for (uint64_t seed = 1; seed < 20; seed++) {
        same.rng = seed;
        evolve(same, 0, "koromon", g, events);
        const auto& sp = same.digimon[0].sp;
        CHECK((sp[0] == 1) != (sp[1] == 1));
    }
    // its own when the draw left the inherited one first, and the inherited one when it is all there is
    for (const auto& [sp, left] : {std::pair<std::array<uint32_t, 2>, uint32_t>{{7, 3}, 3}, {{7, 0}, 7}}) {
        Farm o = farm_on(t);
        o.digimon[0].legacy_sp = 7;
        o.digimon[0].sp = sp;
        lose(o, 0, g, events);
        CHECK(o.digimon[0].legacy_sp == left);
    }
    // a pair with empty places: the inherited one takes the first empty one
    for (const auto& [pair, expected] : {std::pair<std::string, std::array<uint32_t, 2>>{"[0, 0]", {7, 0}}, {"[5, 0]", {5, 7}}}) {
        std::string layer = growth_species_layer(1440, true);
        const std::string pairs = "[[1, 2], [2, 3], [3, 1]]", all = "[" + pair + ", " + pair + ", " + pair + "]";
        for (size_t i = 0; (i = layer.find(pairs, i)) != std::string::npos;) layer.replace(i, pairs.size(), all);
        const SpeciesTable holes = or_die(SpeciesTable::load(layer, error), error, "table");
        const GrowthData gh = growth(holes);
        Farm o = farm_on(holes);
        o.digimon[0].legacy_sp = 7;
        evolve(o, 0, "koromon", gh, events);
        CHECK(o.digimon[0].sp == expected);
    }
    Farm none = farm_on(t);
    lose(none, 0, g, events);
    CHECK(none.digimon[0].legacy_sp == 0);
}

void test_deadline_at() {
    const SpeciesTable t = table();
    const Farm f = farm_on(t);  // 08:40 of day 0, stage clock 13, deadline 1440
    const auto when = deadline_at(f, 0, t);
    CHECK(when.has_value());
    if (!when) return;
    CHECK(day_of_year(*when) == 2 && minute_of_day(*when) >= 7 * 60 && minute_of_day(*when) <= 7 * 60 + 30);
    // And step agrees: no evolution before it, one at it.
    const GrowthData g = growth(t);
    Farm played = f;
    played.early_check_day = 0;
    std::vector<Event> events;
    while (played.clock.minutes < when->minutes && played.digimon[0].stage == 1) {
        const auto e = played.step(1, &g);
        events.insert(events.end(), e.begin(), e.end());
    }
    const auto evolved = of_kind(events, EventKind::Evolved);
    CHECK(evolved.size() == 1 && evolved[0].minutes == when->minutes);
    Farm egg = farm_on(t);
    std::vector<Event> ignored;
    lose(egg, 0, g, ignored);
    CHECK(!deadline_at(egg, 0, t).has_value());
}

}  // namespace

int main() {
    test_meets();
    test_branches();
    test_step_at_the_deadline();
    test_evolve_sets_the_new_form();
    test_enter();
    test_rank();
    test_capacity();
    test_ultimate_without_a_candidate();
    test_generations();
    test_egg();
    test_sp_on_evolution();
    test_legacy_stats();
    test_legacy_move();
    test_deadline_at();
    if (failures) std::fprintf(stderr, "%d check(s) failed\n", failures);
    else std::printf("evolution: all checks passed\n");
    return failures ? 1 : 0;
}
