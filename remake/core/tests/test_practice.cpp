// The practice battle between the player's own Digimon (docs/plano-remake-treino.md, tasks 1 and 2) with the battle
// fixture: the entry's refusals in order, the setup of both sides, the opponents' ends in the result and the field's
// mark.
#include <cstdio>
#include <string>

#include "battle_fixture.hpp"
#include "farm_json.hpp"
#include "practice.hpp"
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

SpeciesTable table() {
    std::string error;
    auto t = SpeciesTable::load(growth_species_layer(1440, true), error);
    if (!t) std::fprintf(stderr, "species: %s\n", error.c_str());
    return *t;
}
BattleData data() {
    std::string error;
    auto d = BattleData::load(battle_layer(), titles_layer(), table(), error);
    if (!d) std::fprintf(stderr, "battle data: %s\n", error.c_str());
    return *d;
}
// Koromon's default evolution needs care mistakes; numemon -> monzaemon has none (as test_titles.cpp).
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

// The new game with its Botamon made a Koromon (0) and a Numemon added (1), both of type 0 (index % 3), 10 000 bits,
// spring day 3 at 10:00; `copies` more Koromon after them.
Farm farm(size_t copies = 0) {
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
    const Digimon koromon = f.digimon[0];
    f.digimon.push_back(n);
    for (size_t k = 0; k < copies; k++) f.digimon.push_back(koromon);
    f.money = 10000;
    f.clock.minutes = 2 * 1440 + 600;
    return f;
}

void test_refusals() {
    const BattleData d = data();
    const Farm f = farm();
    CHECK(can_practice(f, d, {0}, {1}, 0) == EntryRefusal::None);
    std::string error;
    const BattleData none = *BattleData::load("", "", table(), error);
    CHECK(can_practice(f, none, {0}, {1}, 0) == EntryRefusal::NoData);
    CHECK(can_practice(f, d, {}, {1}, 0) == EntryRefusal::NoTeam);
    CHECK(can_practice(f, d, {0}, {}, 0) == EntryRefusal::NoTeam);
    const Farm six = farm(4);
    CHECK(can_practice(six, d, {0, 1, 2, 3}, {4}, 0) == EntryRefusal::TooMany);
    CHECK(can_practice(six, d, {4}, {0, 1, 2, 3}, 0) == EntryRefusal::TooMany);
    CHECK(can_practice(f, d, {0, 0}, {1}, 0) == EntryRefusal::Repeated);
    CHECK(can_practice(f, d, {0}, {0}, 0) == EntryRefusal::Repeated);
    CHECK(can_practice(f, d, {0}, {9}, 0) == EntryRefusal::NoSuchDigimon);
    const auto with = [&](auto edit) {
        Farm g = farm();
        edit(g.digimon[1]);
        return can_practice(g, d, {0}, {1}, 0);
    };
    CHECK(with([](Digimon& x) { x.stage = 0; }) == EntryRefusal::IsEgg);
    CHECK(with([](Digimon& x) { x.injured = true; }) == EntryRefusal::Unwell);
    CHECK(with([](Digimon& x) { x.sick = true; }) == EntryRefusal::Unwell);
    CHECK(with([](Digimon& x) { x.near_death = true; }) == EntryRefusal::Unwell);
    CHECK(with([](Digimon& x) { x.resting = true; }) == EntryRefusal::Resting);
    CHECK(with([](Digimon& x) { x.stage = 1; }) == EntryRefusal::Stage);
    CHECK(with([](Digimon& x) {
              x.species = "botamon";
              x.stage = 2;
          }) == EntryRefusal::NoBattleData);
    CHECK(can_practice(f, d, {0}, {1}, 3) == EntryRefusal::NoSuchField);
    CHECK(can_practice(f, d, {0}, {1}, 2) == EntryRefusal::None);
    // the order: the teams before the field, Blue's Digimon before Red's
    CHECK(can_practice(f, d, {}, {1}, 99) == EntryRefusal::NoTeam);
    Farm both = farm();
    both.digimon[0].injured = true;
    both.digimon[1].stage = 0;
    CHECK(can_practice(both, d, {0}, {1}, 0) == EntryRefusal::Unwell);
    CHECK(can_practice(both, d, {1}, {0}, 0) == EntryRefusal::IsEgg);
}

void test_prepare() {
    const BattleData d = data();
    Farm f = farm();
    f.digimon[0].hp = 100;
    const Farm before = f;
    EntryRefusal why = EntryRefusal::NoData;
    const auto s = prepare_practice(f, d, {0}, {1}, {Strategy::Special}, {}, 2, why);
    CHECK(s && why == EntryRefusal::None);
    if (s) {
        CHECK(s->sides[0].size() == 1 && s->sides[0][0].digimon == 0);
        CHECK(s->sides[0][0].hp == f.digimon[0].max_hp && s->sides[0][0].strategy == Strategy::Special);
        CHECK(s->sides[1].size() == 1 && s->sides[1][0].digimon == 1);
        CHECK(s->sides[1][0].strategy == Strategy::Normal && s->sides[1][0].nature == f.digimon[1].nature);
        CHECK(s->kind == kPracticeKind && s->kind == 5 && s->field == 2 && s->round == -1 && s->adjust == 100);
        uint64_t peek = f.rng;
        CHECK(s->seed == Rng{peek}.next());
    }
    CHECK(f == before);
    const auto refused = prepare_practice(f, d, {0}, {0}, {}, {}, 0, why);
    CHECK(!refused && why == EntryRefusal::Repeated);
}

void test_rival_in_the_result() {
    const BattleData d = data();
    const GrowthData g = growth();
    const Farm f = farm();
    EntryRefusal why;
    const BattleSetup s = *prepare_practice(f, d, {0}, {1}, {}, {}, 0, why);
    std::string error;
    auto battle = Battle::start(s, d, g.rules(), error);
    CHECK(battle.has_value());
    if (!battle) {
        std::fprintf(stderr, "battle: %s\n", error.c_str());
        return;
    }
    battle->run_to_end();
    const BattleResult r = battle->result();
    CHECK(r.player.size() == 1 && r.player[0].digimon == 0);
    CHECK(r.rival.size() == 1 && r.rival[0].digimon == 1);
}

void test_field_mark() {
    const BattleData d = data();
    const Farm f = farm();
    CHECK(field_mark(d, f.digimon[0], 1) == 1);
    CHECK(field_mark(d, f.digimon[0], 2) == -1);
    CHECK(field_mark(d, f.digimon[0], 0) == 0);
    CHECK(field_mark(d, f.digimon[0], 9) == 0);
    Digimon b = f.digimon[0];
    b.species = "botamon";
    CHECK(field_mark(d, b, 1) == 0);
}

// Blue (the Koromon) won or lost against Red (the Numemon, fallen) in `ticks`.
BattleResult ends(bool won, bool time_up = false, uint32_t ticks = 1000) {
    BattleResult r;
    r.player_won = won;
    r.time_up = time_up;
    r.ticks = ticks;
    r.player = {{0, 200, 10, false}};
    r.rival = {{1, 0, 0, true}};
    return r;
}
BattleSetup setup_of(const Farm& f, const BattleData& d) {
    EntryRefusal why;
    return *prepare_practice(f, d, {0}, {1}, {}, {}, 0, why);
}
bool fought(const std::vector<Event>& events, int32_t digimon, int32_t won) {
    for (const Event& e : events)
        if (e.kind == EventKind::Fought && e.digimon == digimon && e.outcome == won) return true;
    return false;
}

void test_both_teams_rewarded() {
    const BattleData d = data();
    const GrowthData g = growth();
    Farm f = farm();
    const Farm before = f;
    const CommandResult r = finish_practice(f, d, g, setup_of(f, d), ends(true));
    CHECK(r.refusal == Refusal::None);
    const Digimon& blue = f.digimon[0];
    const Digimon& red = f.digimon[1];
    CHECK(blue.battles == before.digimon[0].battles + 1 && blue.wins == before.digimon[0].wins + 1);
    CHECK(blue.bond == before.digimon[0].bond && blue.fatigue == before.digimon[0].fatigue);
    CHECK(red.battles == before.digimon[1].battles + 1 && red.wins == before.digimon[1].wins);
    CHECK(red.fatigue == before.digimon[1].fatigue + 20);  // fell +10, lost +10
    CHECK(f.money == before.money && f.rank == before.rank && f.titles_won.empty());
    CHECK(f.classification == before.classification);
    CHECK(fought(r.events, 0, 1) && fought(r.events, 1, 0));  // the outcome is the win
}

void test_red_wins_at_time_up() {
    const BattleData d = data();
    const GrowthData g = growth();
    Farm f = farm();
    const Farm before = f;
    finish_practice(f, d, g, setup_of(f, d), ends(false, true));
    CHECK(f.digimon[1].wins == before.digimon[1].wins + 1);
    CHECK(f.digimon[0].wins == before.digimon[0].wins && f.digimon[0].fatigue == before.digimon[0].fatigue + 10);
}

void test_the_same_steps_as_by_hand() {
    const BattleData d = data();
    const GrowthData g = growth();
    Farm f = farm();
    for (Digimon& x : f.digimon) x.fatigue = 100;
    Farm hand = f;
    const BattleSetup s = setup_of(f, d);
    const BattleResult r = ends(true);
    finish_practice(f, d, g, s, r);
    std::vector<Event> events;
    Rng{hand.rng}.next();
    apply_side(hand, kPracticeKind, -1, r.player, true, events);
    apply_side(hand, kPracticeKind, -1, r.rival, false, events);
    injury_at_home(hand, {0, 1});
    home_after_battle(hand, g, r.ticks, events);
    CHECK(f == hand);
    CHECK(f.digimon[0].injured && f.digimon[1].injured);
}

void test_minutes_like_a_free_battle() {
    const BattleData d = data();
    const GrowthData g = growth();
    Farm practice = farm();
    Farm free = farm();
    finish_practice(practice, d, g, setup_of(practice, d), ends(true));
    EntryRefusal why;
    BattleResult one;
    one.player_won = true;
    one.ticks = 1000;
    one.player = {{0, 200, 10, false}};
    finish(free, d, g, "free:0", *prepare(free, d, "free:0", {0}, {}, why), one);
    CHECK(practice.clock.minutes == free.clock.minutes);
}

void test_after_rewards_has_both_teams() {
    const BattleData d = data();
    const GrowthData g = growth();
    Farm f = farm();
    f.rank = 2;  // Numemon -> Monzaemon needs stage 4, open at rank 2
    f.digimon[1].stage_clock = g.species().find("numemon")->deadline - 5;
    const Farm before = f;
    std::vector<Digimon> after;
    finish_practice(f, d, g, setup_of(f, d), ends(true), &after);
    CHECK(after.size() == 2);
    if (after.size() == 2) {
        CHECK(after[0].species == "koromon" && after[0].battles == before.digimon[0].battles + 1);
        CHECK(after[1].species == "numemon" && after[1].battles == before.digimon[1].battles + 1);
    }
    CHECK(f.digimon[1].species == "monzaemon");
}

void test_refused_when_no_longer_valid() {
    const BattleData d = data();
    const GrowthData g = growth();
    Farm f = farm();
    const BattleSetup s = setup_of(f, d);
    f.digimon[1].injured = true;
    const Farm before = f;
    const CommandResult r = finish_practice(f, d, g, s, ends(true));
    CHECK(r.refusal == Refusal::NotEntered && f == before);
}

std::vector<Combatant> rivals(const Farm& f) {
    std::vector<Combatant> out = player_side(f, {1}, {});
    out[0].digimon = -1;
    return out;
}

void test_friend_refusals() {
    const BattleData d = data();
    Farm f = farm(4);
    const auto r = rivals(f);
    CHECK(can_friend(f, d, {0}, r, 0) == EntryRefusal::None);
    CHECK(can_friend(f, d, {}, r, 0) == EntryRefusal::NoTeam);
    CHECK(can_friend(f, d, {0, 1, 2, 3}, r, 0) == EntryRefusal::TooMany);
    CHECK(can_friend(f, d, {0, 0}, r, 0) == EntryRefusal::Repeated);
    CHECK(can_friend(f, d, {99}, r, 0) == EntryRefusal::NoSuchDigimon);
    CHECK(can_friend(f, d, {0}, {}, 0) == EntryRefusal::NoCode);
    CHECK(can_friend(f, d, {0}, {r[0], r[0], r[0], r[0]}, 0) == EntryRefusal::NoCode);
    CHECK(can_friend(f, d, {0}, r, 99) == EntryRefusal::NoSuchField);
    f.digimon[0].injured = true;
    CHECK(can_friend(f, d, {0}, {}, 0) == EntryRefusal::Unwell);
}

void test_friend_battle() {
    const BattleData d = data();
    const GrowthData g = growth();
    Farm f = farm();
    auto foe = rivals(f);
    foe[0].digimon = 1;  // whatever it says, it is not the farm's
    const Farm before = f;
    EntryRefusal why = EntryRefusal::NoData;
    const auto s = prepare_friend(f, d, {0}, {Strategy::Special}, foe, 2, why);
    CHECK(s && why == EntryRefusal::None && f == before);
    if (!s) return;
    CHECK(s->sides[0].size() == 1 && s->sides[0][0].digimon == 0 && s->sides[0][0].strategy == Strategy::Special);
    CHECK(s->sides[1].size() == 1 && s->sides[1][0].species == "numemon" && s->sides[1][0].digimon == -1);
    CHECK(s->kind == kPracticeKind && s->field == 2);
    uint64_t peek = f.rng;
    CHECK(s->seed == Rng{peek}.next());
    BattleResult r = ends(true);
    r.rival[0].digimon = -1;
    std::vector<Digimon> after;
    CHECK(finish_friend(f, d, g, *s, r, &after).refusal == Refusal::None);
    CHECK(f.digimon[0].wins == before.digimon[0].wins + 1 && f.digimon[0].bond == before.digimon[0].bond);
    CHECK(f.digimon[1].battles == before.digimon[1].battles && f.digimon[1].fatigue == before.digimon[1].fatigue);
    CHECK(f.money == before.money && f.rank == before.rank && f.clock.minutes > before.clock.minutes);
    CHECK(after.size() == 2 && after[0].wins == before.digimon[0].wins + 1);
    Farm hurt = before;
    hurt.digimon[0].injured = true;
    const Farm same = hurt;
    CHECK(finish_friend(hurt, d, g, *s, r).refusal == Refusal::NotEntered && hurt == same);
}

}  // namespace

int main() {
    test_friend_refusals();
    test_friend_battle();
    test_both_teams_rewarded();
    test_red_wins_at_time_up();
    test_the_same_steps_as_by_hand();
    test_minutes_like_a_free_battle();
    test_after_rewards_has_both_teams();
    test_refused_when_no_longer_valid();
    test_refusals();
    test_prepare();
    test_rival_in_the_result();
    test_field_mark();
    if (failures) std::fprintf(stderr, "%d check(s) failed\n", failures);
    return failures ? 1 : 0;
}
