// The qualifiers and the championship (docs/plano-remake-campeonato.md, tasks 4 and 5) with the battle fixture's
// invented events: the event of the day, the entry and its refusals in order; the run: the round's opponent drawn, the
// rewards and the recovery between rounds, the end (prize, classification, rank, the way back to the base) and the
// farm's minutes while away. The results are made by hand (as test_titles does); one round is fought by Battle.
#include <algorithm>
#include <cstdio>
#include <string>

#include "battle_fixture.hpp"
#include "events.hpp"
#include "farm_json.hpp"
#include "titles.hpp"

static int failures = 0;
#define CHECK(cond)                                                                    \
    do {                                                                               \
        if (!(cond)) {                                                                 \
            std::fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond); \
            failures++;                                                                \
        }                                                                              \
    } while (0)

namespace {

using namespace remake::core;

constexpr uint32_t kDay = 1440;
constexpr uint32_t at_day(uint32_t day_of_year, uint32_t minute) { return day_of_year * kDay + minute; }
constexpr uint32_t kEventDayOfYear = 2 * 8 + 4;  // autumn day 5

SpeciesTable table() {
    std::string error;
    auto t = SpeciesTable::load(growth_species_layer(1440, true), error);
    if (!t) std::fprintf(stderr, "species: %s\n", error.c_str());
    return *t;
}
// Koromon's default evolution needs care mistakes; numemon -> monzaemon has none.
const std::string kEvolutions = std::string(kGrowthEvolutions).replace(
    std::string(kGrowthEvolutions).rfind("]}"), 2,
    R"(, {"from": "numemon", "to": "monzaemon", "priority": 10, "default": true, "requirements": []}]})");
GrowthData growth() {
    std::string error;
    auto g = GrowthData::load(kEvolutions, "", kGrowthFacilities, growth_rules(), table(), error);
    if (!g) {
        std::fprintf(stderr, "growth: %s\n", error.c_str());
        std::abort();
    }
    return *g;
}
BattleData data() {
    std::string error;
    auto d = BattleData::load(battle_layer(), titles_layer(), table(), error);
    if (!d) std::fprintf(stderr, "battle data: %s\n", error.c_str());
    return *d;
}

// The new game with its Botamon made a Koromon (0) and a Numemon added (1), classification 1, autumn day 5 at
// `minute` of year `year`.
Farm farm(uint32_t minute = 600, uint32_t year = 0, uint32_t classification = 1) {
    std::string error;
    const SpeciesTable t = table();
    Farm f = *new_game(t, error);
    Digimon& d = f.digimon[0];
    d.species = "koromon";
    d.stage = 2;
    d.hp = d.max_hp = 500;
    d.tp = d.max_tp = 50;
    d.attack = d.defense = d.wisdom = d.speed = 30;
    d.heat = d.cold = d.thunder = d.light = d.darkness = 30;
    d.sp = {1, 0};
    d.stage_clock = 0;
    apply_species(d, t);
    Digimon n = d;
    n.species = "numemon";
    n.stage = 3;
    apply_species(n, t);
    f.digimon.push_back(n);
    f.money = 10000;
    f.clock.minutes = at_day(kEventDayOfYear, minute);
    f.clock.year = year;
    f.classification = classification;
    return f;
}

const Offer* find(const std::vector<Offer>& list, std::string_view id) {
    const auto it = std::find_if(list.begin(), list.end(), [&](const Offer& o) { return o.id == id; });
    return it != list.end() ? &*it : nullptr;
}

void test_the_event_of_the_day() {
    const BattleData d = data();
    const auto list = offers(farm(), d);
    const Offer* q = find(list, "event_qualifiers");
    CHECK(q && q->event && !q->title && q->rounds == 3 && q->fee == 0 && q->prize == 5000 && q->team_size == 3 &&
          q->name == "Qualifiers" && q->min_stage == kFirstBattleStage && q->max_stage == 6);
    CHECK(!find(list, "event_championship"));
    CHECK(todays_event(farm(), d) == d.event("event_qualifiers"));
    const auto fourth = offers(farm(600, 3), d);
    const Offer* c = find(fourth, "event_championship");
    CHECK(c && c->event && c->rounds == 5 && c->prize == 30000 && !find(fourth, "event_qualifiers"));
    Farm day4 = farm();
    day4.clock.minutes = at_day(kEventDayOfYear - 1, 600);
    CHECK(!find(offers(day4, d), "event_qualifiers") && todays_event(day4, d) == nullptr);
    Farm spring = farm();
    spring.clock.minutes = at_day(4, 600);  // spring day 5
    CHECK(!find(offers(spring, d), "event_qualifiers") && todays_event(spring, d) == nullptr);
    // the offer is there for a farm that cannot enter yet: the refusal says why (as a closed title)
    CHECK(find(offers(farm(600, 0, 0), d), "event_qualifiers"));
}

void test_entering_an_event() {
    const BattleData d = data();
    Farm day4 = farm();
    day4.clock.minutes = at_day(kEventDayOfYear - 1, 600);
    CHECK(can_enter(day4, d, "event_qualifiers", {0}) == EntryRefusal::NotToday);
    CHECK(can_enter(farm(), d, "event_championship", {0}) == EntryRefusal::NotToday);
    CHECK(can_enter(farm(419), d, "event_qualifiers", {0}) == EntryRefusal::Closed);
    CHECK(can_enter(farm(910), d, "event_qualifiers", {0}) == EntryRefusal::Closed);
    CHECK(can_enter(farm(600, 0, 0), d, "event_qualifiers", {0}) == EntryRefusal::NotQualified);
    CHECK(can_enter(farm(600, 3, 1), d, "event_championship", {0}) == EntryRefusal::NotQualified);
    CHECK(can_enter(farm(600, 3, 2), d, "event_championship", {0, 1}) == EntryRefusal::None);
    CHECK(can_enter(farm(420), d, "event_qualifiers", {0}) == EntryRefusal::None);
    CHECK(can_enter(farm(909), d, "event_qualifiers", {0, 1}) == EntryRefusal::None);
    Farm egg = farm();
    egg.digimon[1].stage = 0;
    CHECK(can_enter(egg, d, "event_qualifiers", {1}) == EntryRefusal::IsEgg);
    Farm four = farm();
    four.digimon.push_back(four.digimon[0]);
    four.digimon.push_back(four.digimon[0]);
    CHECK(can_enter(four, d, "event_qualifiers", {0, 1, 2, 3}) == EntryRefusal::TooMany);
    CHECK(can_enter(farm(), d, "event_qualifiers", {}) == EntryRefusal::NoTeam);
    // no fee: a farm without money enters
    Farm poor = farm();
    poor.money = 0;
    CHECK(can_enter(poor, d, "event_qualifiers", {0}) == EntryRefusal::None);
    // an event is fought through its run (task 5), never through prepare and finish
    EntryRefusal why = EntryRefusal::None;
    CHECK(!prepare(farm(), d, "event_qualifiers", {0}, {}, why) && why == EntryRefusal::NoSuchOffer);
}

void test_entering_again_the_same_day() {
    const BattleData d = data();
    Farm f = farm();
    CHECK(can_enter(f, d, "event_qualifiers", {0}) == EntryRefusal::None);
    f.clock.minutes += 200;  // nothing keeps the attempts (ov010:0x02119950)
    CHECK(can_enter(f, d, "event_qualifiers", {0}) == EntryRefusal::None);
}

// A result made by hand: each Digimon of the team with `hp` (0 and fell for the ones in `fell`) and TP 10.
BattleResult result(bool won, const std::vector<uint32_t>& team, uint32_t ticks = 1000, int32_t hp = 200,
                    const std::vector<uint32_t>& fell = {}) {
    BattleResult r;
    r.player_won = won;
    r.ticks = ticks;
    for (const uint32_t i : team) {
        const bool down = std::find(fell.begin(), fell.end(), i) != fell.end();
        r.player.push_back({int32_t(i), down ? 0 : hp, 10, down});
    }
    return r;
}
std::vector<EventKind> kinds(const std::vector<Event>& events) {
    std::vector<EventKind> k;
    for (const Event& e : events) k.push_back(e.kind);
    return k;
}
bool has(const std::vector<Event>& events, EventKind kind, int32_t outcome = -999) {
    return std::any_of(events.begin(), events.end(), [&](const Event& e) {
        return e.kind == kind && (outcome == -999 || e.outcome == outcome);
    });
}
EventRun begin(const Farm& f, const BattleData& d, const char* offer, const std::vector<uint32_t>& team = {0, 1}) {
    EntryRefusal why = EntryRefusal::None;
    auto run = begin_event(f, d, offer, team, {}, why);
    if (!run) {
        std::fprintf(stderr, "begin_event refused: %d\n", int(why));
        std::abort();
    }
    return *run;
}
// Prepares the round and closes it with `r`.
CommandResult round(Farm& f, const BattleData& d, const GrowthData& g, EventRun& run, const BattleResult& r) {
    const auto setup = prepare_round(f, d, run);
    if (!setup) {
        std::fprintf(stderr, "prepare_round refused\n");
        std::abort();
    }
    return finish_round(f, d, g, run, *setup, r);
}

void test_the_round_opponent_is_drawn() {
    const BattleData d = data();
    Farm f = farm();
    EventRun run = begin(f, d, "event_qualifiers");
    CHECK(run.round == 0 && run.won == 0 && !run.over && run.left_at == 600 && run.event == 0);
    const Farm before = f;
    const auto setup = prepare_round(f, d, run);
    CHECK(setup && run.opponent && *run.opponent < 2);
    if (!setup || !run.opponent) return;
    const EventTeam& team = d.event("event_qualifiers")->rounds[0][*run.opponent];
    CHECK(setup->sides[1].size() == team.team.size() && setup->sides[1][0].species == team.team[0].species);
    CHECK(setup->sides[0].size() == 2 && setup->sides[0][1].digimon == 1 && setup->sides[0][0].hp == 500);
    CHECK(setup->field == 1 && setup->kind == 0 && setup->round == 0);
    // the draw took one value of the farm's generator; the seed is the next one, peeked
    uint64_t state = before.rng;
    const uint32_t drawn = Rng{state}.below(2);
    uint64_t peek = state;
    CHECK(drawn == *run.opponent && f.rng == state && setup->seed == Rng{peek}.next());
    // the same farm draws the same; preparing again keeps the drawn team and the generator
    Farm again = before;
    EventRun other = begin(again, d, "event_qualifiers");
    const auto same = prepare_round(again, d, other);
    CHECK(same && other.opponent == run.opponent && same->seed == setup->seed);
    const auto twice = prepare_round(f, d, run);
    CHECK(twice && twice->seed == setup->seed && f.rng == state && run.opponent == other.opponent);
    // the round can be fought
    std::string error;
    auto battle = Battle::start(*setup, d, growth().rules(), error);
    CHECK(battle.has_value());
    if (battle) {
        battle->run_to_end();
        CHECK(battle->over());
    }
}

void test_a_won_round_recovers() {
    const BattleData d = data();
    const GrowthData g = growth();
    Farm f = farm();
    const uint32_t money = f.money, clock = f.digimon[0].stage_clock;
    EventRun run = begin(f, d, "event_qualifiers");
    const CommandResult r = round(f, d, g, run, result(true, {0, 1}, 1000, 200));
    CHECK(r.refusal == Refusal::None && run.round == 1 && run.won == 1 && !run.over);
    // ov019:0x02115C90: HP and TP back by 3 * (max / 10), up to the max; the fame of a won round, 3
    CHECK(round_recovery(500) == 150 && round_recovery(50) == 15 && round_recovery(9) == 0);
    CHECK(f.digimon[0].hp == 350 && f.digimon[0].tp == 25 && f.digimon[1].hp == 350);
    CHECK(f.digimon[0].bond == 3 && f.digimon[0].battles == 1 && f.digimon[0].wins == 1);
    CHECK(f.money == money && !has(r.events, EventKind::TitleWon) && f.digimon[0].stage_clock == clock);
    Farm full = farm();
    EventRun high = begin(full, d, "event_qualifiers");
    round(full, d, g, high, result(true, {0, 1}, 1000, 450));
    CHECK(full.digimon[0].hp == 500);  // up to the max
    // the championship's round: fame 10
    Farm c = farm(600, 3, 2);
    EventRun champ = begin(c, d, "event_championship");
    round(c, d, g, champ, result(true, {0, 1}));
    CHECK(c.digimon[0].bond == 10 && champ.round == 1);
}

void test_the_last_round_gives_no_recovery() {
    const BattleData d = data();
    const GrowthData g = growth();
    Farm f = farm();
    EventRun run = begin(f, d, "event_qualifiers");
    round(f, d, g, run, result(true, {0, 1}));
    round(f, d, g, run, result(true, {0, 1}));
    const CommandResult last = round(f, d, g, run, result(true, {0, 1}, 1000, 200));
    CHECK(run.over && run.won == 3 && f.digimon[0].hp == 200 && last.refusal == Refusal::None);
}

// Given up before any round: no time went by, so the machines missed nothing (docs/desenho-remake-rotina.md).
void test_the_teams_records_before_home() {
    const BattleData d = data();
    const GrowthData g = growth();
    Farm f = farm();
    f.clock.minutes = f.clock.minutes / 1440 * 1440 + 590;  // the trainer's session comes with the way home
    f.routine.trainer = 1;
    f.digimon[0].plan = "empty_lot";
    const uint32_t hp = f.digimon[0].hp;
    EventRun run = begin(f, d, "event_qualifiers");
    std::vector<Digimon> after;
    end_event(f, d, g, run, &after);
    CHECK(after.size() == f.digimon.size() && after[0].hp == hp);
    CHECK(f.digimon[0].hp < hp);
}

void test_given_up_at_once() {
    const BattleData d = data();
    const GrowthData g = growth();
    Farm f = farm();
    f.routine = {3, 3};
    for (Digimon& one : f.digimon) one.satiety = 1, one.food_on_floor = 0;
    CHECK(minute_of_day(f.clock) > 480 && minute_of_day(f.clock) < 750);  // after 08:00's, well before 13:00's
    EventRun run = begin(f, d, "event_qualifiers");
    const uint32_t food = f.stock.food;
    end_event(f, d, g, run);
    CHECK(f.stock.food == food);
}

void test_a_lost_round_ends_it() {
    const BattleData d = data();
    const GrowthData g = growth();
    Farm f = farm();
    const uint32_t money = f.money;
    EventRun run = begin(f, d, "event_qualifiers");
    const CommandResult r = round(f, d, g, run, result(false, {0, 1}, 1000, 100));
    CHECK(run.over && run.won == 0 && f.money == money && f.classification == 1 && f.digimon[0].fatigue >= 10);
    CHECK(!prepare_round(f, d, run) && finish_round(f, d, g, run, BattleSetup{}, result(true, {0})).refusal ==
                                           Refusal::NotEntered);
    CHECK(end_event(f, d, g, run).refusal == Refusal::NotEntered);
    CHECK(has(r.events, EventKind::Fought, 0) && !has(r.events, EventKind::Qualified));
}

void test_winning_the_qualifiers() {
    const BattleData d = data();
    const GrowthData g = growth();
    Farm f = farm();
    f.digimon[0].home = "empty_lot";  // alone: the bond is only the battles' (cages.cpp gives the company's)
    const uint32_t money = f.money;
    EventRun run = begin(f, d, "event_qualifiers");
    std::vector<Event> all;
    for (int k = 0; k < 3; k++) {
        const CommandResult r = round(f, d, g, run, result(true, {0, 1}));
        all.insert(all.end(), r.events.begin(), r.events.end());
    }
    // ov008:0x02114B48, type 0: the prize, classification 2
    CHECK(run.over && f.money == money + 5000 && f.classification == 2 && has(all, EventKind::Qualified, 2));
    CHECK(f.rank == 0 && !has(all, EventKind::RankUp) && f.digimon[0].bond == 9);
    Farm three = farm(600, 0, 3);
    EventRun again = begin(three, d, "event_qualifiers");
    std::vector<Event> more;
    for (int k = 0; k < 3; k++) {
        const CommandResult r = round(three, d, g, again, result(true, {0, 1}));
        more.insert(more.end(), r.events.begin(), r.events.end());
    }
    CHECK(three.classification == 3 && !has(more, EventKind::Qualified));
}

void test_winning_the_championship() {
    const BattleData d = data();
    const GrowthData g = growth();
    Farm f = farm(600, 3, 2);
    const uint32_t money = f.money;
    EventRun run = begin(f, d, "event_championship");
    std::vector<Event> all;
    for (int k = 0; k < 5; k++) {
        CHECK(!run.over);
        const CommandResult r = round(f, d, g, run, result(true, {0, 1}));
        all.insert(all.end(), r.events.begin(), r.events.end());
    }
    // ov008:0x02114B48, type 0 with +0xCE8 = 1: classification 3, rank 8
    CHECK(run.over && run.won == 5 && f.money == money + 30000 && f.classification == 3 && f.rank == 8);
    CHECK(has(all, EventKind::RankUp, 8) && has(all, EventKind::Qualified, 3));
    Farm nine = farm(600, 3, 2);
    nine.rank = 9;
    EventRun top = begin(nine, d, "event_championship");
    for (int k = 0; k < 5; k++) round(nine, d, g, top, result(true, {0, 1}));
    CHECK(nine.rank == 9 && nine.classification == 3);
}

void test_giving_up() {
    const BattleData d = data();
    const GrowthData g = growth();
    Farm f = farm();
    const uint32_t money = f.money, clock = f.digimon[0].stage_clock;
    EventRun run = begin(f, d, "event_qualifiers");
    round(f, d, g, run, result(true, {0, 1}, 1000));
    const uint32_t units = run.away.units;
    const CommandResult r = end_event(f, d, g, run);
    CHECK(r.refusal == Refusal::None && run.over && f.money == money && f.classification == 1);
    CHECK(units == away_units(600, battle_clock(1000)) && f.digimon[0].stage_clock >= clock + units &&
          f.digimon[0].stage_clock <= clock + units + kMinutesToBase);
    CHECK(minute_of_day(f.clock) == 600 + battle_clock(1000) + kMinutesToBase);
    CHECK(!has(r.events, EventKind::DayStarted) && !prepare_round(f, d, run));
}

void test_the_farm_waits_between_rounds() {
    const BattleData d = data();
    const GrowthData g = growth();
    Farm f = farm();
    f.digimon[0].next_hunger = 30;  // due within the first round's minutes: the base does not run while away
    const uint32_t clock = f.digimon[0].stage_clock;
    EventRun run = begin(f, d, "event_qualifiers");
    const uint32_t ticks[3] = {1000, 2000, 1500};
    for (int k = 0; k < 2; k++) {
        const CommandResult r = round(f, d, g, run, result(true, {0, 1}, ticks[k]));
        CHECK(!has(r.events, EventKind::Hungry) && !has(r.events, EventKind::Soiled) &&
              f.digimon[0].stage_clock == clock);
    }
    CHECK(minute_of_day(f.clock) == 600 + battle_clock(1000) + battle_clock(2000));
    round(f, d, g, run, result(true, {0, 1}, ticks[2]));
    const uint32_t units =
        away_units(600, battle_clock(1500), away_units(600, battle_clock(2000), away_units(600, battle_clock(1000))));
    // the second round passes the room: 104 + 600 + 64 > 1320 - 600, so the units stop at 720 (ov019:0x02118340)
    CHECK(run.away.units == units && units == 1320 - 600);
    CHECK(f.digimon[0].stage_clock >= clock + units && f.digimon[0].stage_clock <= clock + units + kMinutesToBase);
    CHECK(minute_of_day(f.clock) ==
          600 + battle_clock(1000) + battle_clock(2000) + battle_clock(1500) + kMinutesToBase);
}

// Review Focus 3: rounds that pass 22:00 (and the next morning) make one night, at the end.
void test_rounds_past_the_night() {
    const BattleData d = data();
    const GrowthData g = growth();
    Farm f = farm(840);  // 14:00; a round of 7 200 ticks is 312 minutes
    EventRun run = begin(f, d, "event_qualifiers");
    std::vector<Event> all;
    for (int k = 0; k < 3; k++) {
        const CommandResult r = round(f, d, g, run, result(true, {0, 1}, 7200));
        all.insert(all.end(), r.events.begin(), r.events.end());
    }
    // 14:00 + 312 = 19:12; + 312 passes 22:00: the next day at 07:00 + 144 = 09:24; + 312 = 14:36; + 19 at the base
    const auto k3 = kinds(all);
    CHECK(battle_clock(7200) == 312 && std::count(k3.begin(), k3.end(), EventKind::DayStarted) == 1);
    CHECK(day_of_year(f.clock) == kEventDayOfYear + 1 && minute_of_day(f.clock) == 876 + kMinutesToBase);
    // five rounds start two days; still one night (invented: docs/desenho-remake-campeonato.md, "O tempo")
    Farm c = farm(840, 3, 2);
    EventRun champ = begin(c, d, "event_championship");
    std::vector<Event> five;
    for (int k = 0; k < 5; k++) {
        const CommandResult r = round(c, d, g, champ, result(true, {0, 1}, 7200));
        five.insert(five.end(), r.events.begin(), r.events.end());
    }
    const auto k5 = kinds(five);
    CHECK(champ.away.days_started == 2 && std::count(k5.begin(), k5.end(), EventKind::DayStarted) == 1);
    CHECK(day_of_year(c.clock) == kEventDayOfYear + 2 && minute_of_day(c.clock) == 600 + kMinutesToBase);
}

// Review Focus 5: a Digimon that falls in a round its team wins goes on with HP 1 and the recovery.
void test_a_fallen_digimon_goes_on() {
    const BattleData d = data();
    const GrowthData g = growth();
    Farm f = farm();
    EventRun run = begin(f, d, "event_qualifiers");
    round(f, d, g, run, result(true, {0, 1}, 1000, 300, {1}));
    CHECK(f.digimon[1].hp == 1 + round_recovery(f.digimon[1].max_hp) && f.digimon[1].fatigue == 10);
    const auto next = prepare_round(f, d, run);  // and fights the next round with the HP full (as every battle)
    CHECK(next && next->sides[0].size() == 2 && next->sides[0][1].digimon == 1 &&
          next->sides[0][1].hp == f.digimon[1].max_hp && next->sides[0][1].tp == f.digimon[1].tp);
}

// The parts come_home is made of give what it gave (the b1's battle is unchanged).
void test_come_home_is_unchanged() {
    const GrowthData g = growth();
    for (const uint32_t minute : {600u, 1250u}) {
        for (const uint32_t ticks : {0u, 1000u, 7200u}) {
            Farm a = farm(minute), b = farm(minute);
            const auto ea = come_home(a, g, ticks);
            AwayClock away;
            clock_away(b, minute_of_day(b.clock), ticks, away);
            const auto eb = back_at_base(b, g, away);
            CHECK(ea == eb && a == b);
        }
    }
}

}  // namespace

int main() {
    test_the_event_of_the_day();
    test_entering_an_event();
    test_entering_again_the_same_day();
    test_the_round_opponent_is_drawn();
    test_a_won_round_recovers();
    test_the_last_round_gives_no_recovery();
    test_the_teams_records_before_home();
    test_given_up_at_once();
    test_a_lost_round_ends_it();
    test_winning_the_qualifiers();
    test_winning_the_championship();
    test_giving_up();
    test_the_farm_waits_between_rounds();
    test_rounds_past_the_night();
    test_a_fallen_digimon_goes_on();
    test_come_home_is_unchanged();
    if (failures) {
        std::fprintf(stderr, "%d check(s) failed\n", failures);
        return 1;
    }
    std::printf("events: all checks passed\n");
    return 0;
}
