// The battle (docs/plano-remake-batalha.md, task 11) with the battle fixture: determinism, the choices' rules (TP,
// support, area, provoke), the ends (a side down, time up, the first side emptied) and the strategy change.
#include <algorithm>
#include <array>
#include <cstdio>
#include <set>
#include <string>

#include "battle.hpp"
#include "battle_fixture.hpp"
#include "species.hpp"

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
using Kind = BattleEventKind;

SpeciesTable species() {
    std::string error;
    auto t = SpeciesTable::load(growth_species_layer(1440, true), error);
    if (!t) std::fprintf(stderr, "species: %s\n", error.c_str());
    return *t;
}
BattleData data(const std::string& battle = battle_layer()) {
    std::string error;
    auto d = BattleData::load(battle, titles_layer(), species(), error);
    if (!d) std::fprintf(stderr, "battle data: %s\n", error.c_str());
    return d ? *d : *BattleData::load("", "", species(), error);
}
// The growth fixture's stat table: row r is 10 + 4r, so a value 10 + 4n is level n.
Rules rules() {
    Rules r;
    r.loaded = true;
    for (uint32_t row = 0; row < r.stat_table.size(); row++) r.stat_table[row].fill(10 + 4 * row);
    return r;
}
uint32_t at(uint32_t level) { return 10 + 4 * level; }

// A fighter with every level `level`, HP 300, TP 100.
Combatant fighter(const char* sp, uint32_t level = 6, Strategy strategy = Strategy::Normal) {
    Combatant c;
    c.species = sp;
    c.hp = c.max_hp = 300;
    c.tp = c.max_tp = 100;
    c.attack = c.defense = c.wisdom = c.speed = at(level);
    c.ap.fill(int32_t(at(level)));
    c.strategy = strategy;
    return c;
}
BattleSetup one_on_one(const Combatant& a, const Combatant& b, uint64_t seed) {
    BattleSetup s;
    s.sides[0] = {a};
    s.sides[1] = {b};
    s.seed = seed;
    return s;
}
std::optional<Battle> begin(const BattleSetup& s, const BattleData& d) {
    std::string error;
    auto b = Battle::start(s, d, rules(), error);
    if (!b) std::fprintf(stderr, "start: %s\n", error.c_str());
    return b;
}
size_t count(const std::vector<BattleEvent>& events, Kind kind) {
    return size_t(std::count_if(events.begin(), events.end(), [&](const BattleEvent& e) { return e.kind == kind; }));
}

void test_determinism() {
    const BattleData d = data();
    BattleSetup s;
    s.sides[0] = {fighter("koromon"), fighter("tokomon", 6, Strategy::Special), fighter("pagumon")};
    s.sides[1] = {fighter("numemon"), fighter("monzaemon", 6, Strategy::Support), fighter("andromon")};
    s.sides[1][1].sp = {2, 3};
    s.seed = 7;
    auto a = begin(s, d), b = begin(s, d);
    const auto ea = a->run_to_end(), eb = b->run_to_end();
    CHECK(!ea.empty() && ea == eb && a->over() && ea.back().kind == Kind::End);
    // ticking one by one gives the same events and the same end
    auto c = begin(s, d);
    std::vector<BattleEvent> ec;
    while (!c->over()) {
        const auto t = c->tick();
        ec.insert(ec.end(), t.begin(), t.end());
    }
    CHECK(ec == ea && c->ticks() == a->ticks() && c->tick().empty());
    CHECK(c->result().player_won == a->result().player_won && c->result().ticks == a->ticks());
    // another seed, another battle
    s.seed = 8;
    CHECK(begin(s, d)->run_to_end() != ea);
}

void test_stronger_wins() {
    const BattleData d = data();
    // attack four levels above, the rest equal, over a battle of many hits (with HP 300 the stronger fells in two hits
    // and the weaker in three: who strikes first decides too many)
    Combatant strong = fighter("koromon"), weak = fighter("tokomon");
    strong.attack = at(10);
    strong.hp = strong.max_hp = weak.hp = weak.max_hp = 3000;
    int won = 0;
    for (uint64_t seed = 0; seed < 200; seed++) {
        auto b = begin(one_on_one(strong, weak, seed), d);
        b->run_to_end();
        won += b->result().player_won ? 1 : 0;
    }
    std::fprintf(stderr, "stronger wins %d of 200\n", won);
    CHECK(won >= 190);
}

void test_special_spends_tp() {
    const BattleData d = data();
    // a special-minded koromon with 100 TP: each special costs 30
    int specials_seen = 0;
    for (uint64_t seed = 0; seed < 20; seed++) {
        Combatant a = fighter("koromon", 6, Strategy::Special), b = fighter("tokomon");
        a.hp = a.max_hp = b.hp = b.max_hp = 20000;  // long enough for the phases where the budget allows 30 TP
        auto battle = begin(one_on_one(a, b, seed), d);
        const auto events = battle->run_to_end();
        int specials = 0;
        for (const BattleEvent& e : events)
            if (e.actor == 0 && e.move == "koromon_special" && (e.kind == Kind::Hit || e.kind == Kind::NoDamage))
                specials++;
        specials_seen += specials;
        CHECK(specials <= 3);  // 100 TP: three at 30, and a fourth needs more than the 10 left
        CHECK(battle->result().player[0].tp == 100 - 30 * specials);
    }
    CHECK(specials_seen > 0);
    // no TP at all: never a special
    for (uint64_t seed = 0; seed < 20; seed++) {
        Combatant a = fighter("koromon", 6, Strategy::Special), b = fighter("tokomon");
        a.tp = a.max_tp = 0;
        const auto events = begin(one_on_one(a, b, seed), d)->run_to_end();
        CHECK(std::none_of(events.begin(), events.end(), [](const BattleEvent& e) {
            return e.actor == 0 && e.move == "koromon_special";
        }));
    }
}

void test_heal_stops_at_max() {
    const BattleData d = data();
    int heals = 0;
    for (uint64_t seed = 0; seed < 20; seed++) {
        BattleSetup s;
        s.sides[0] = {fighter("koromon", 6, Strategy::Support), fighter("tokomon")};
        s.sides[0][0].sp = {2, 0};  // Mend All: +100 HP on every ally
        s.sides[0][0].tp = s.sides[0][0].max_tp = 400;
        s.sides[1] = {fighter("pagumon", 8), fighter("numemon", 8)};
        // long enough for the budget's third phase (80 TP of 400), where the 40 of Mend All fits
        for (auto& side : s.sides)
            for (Combatant& c : side) c.hp = c.max_hp = 3000;
        s.seed = seed;
        auto b = begin(s, d);
        while (!b->over()) {
            for (const BattleEvent& e : b->tick())
                if (e.kind == Kind::Support && e.move == "move_2") heals++;
            for (const FighterView& v : b->view()) CHECK(v.hp <= v.max_hp && v.hp >= 0);
        }
    }
    CHECK(heals > 0);
}

void test_area_all() {
    // koromon's special hits every foe
    const std::string layer = replace_once(battle_layer(), R"("tp_cost": 30, "status": 1, "kind": 1, "slot": 1})",
                                           R"("tp_cost": 30, "status": 1, "kind": 1, "slot": 1,
                                              "area": {"kind": "all", "radius": 0}})");
    const BattleData d = data(layer);
    bool all_three = false;
    for (uint64_t seed = 0; seed < 30 && !all_three; seed++) {
        BattleSetup s;
        s.sides[0] = {fighter("koromon", 6, Strategy::Special)};
        s.sides[0][0].tp = s.sides[0][0].max_tp = 400;
        s.sides[0][0].hp = s.sides[0][0].max_hp = 20000;
        s.sides[1] = {fighter("tokomon"), fighter("pagumon"), fighter("numemon")};
        for (Combatant& c : s.sides[1]) c.hp = c.max_hp = 3000;
        s.seed = seed;
        auto b = begin(s, d);
        while (!b->over() && !all_three) {
            std::set<int32_t> targets;
            for (const BattleEvent& e : b->tick())
                if (e.actor == 0 && e.move == "koromon_special" && (e.kind == Kind::Hit || e.kind == Kind::NoDamage))
                    targets.insert(e.target);
            if (targets == std::set<int32_t>{1, 2, 3}) all_three = true;
            CHECK(targets.empty() || targets.size() == 3);
        }
    }
    CHECK(all_three);
}

void test_provoke() {
    const BattleData d = data();
    int provoked = 0;
    for (uint64_t seed = 0; seed < 30; seed++) {
        BattleSetup s;
        s.sides[0] = {fighter("koromon"), fighter("tokomon")};
        s.sides[1] = {fighter("pagumon"), fighter("numemon"), fighter("monzaemon", 6, Strategy::Support)};
        s.sides[1][2].sp = {1, 0};  // Taunt
        for (auto& side : s.sides)
            for (Combatant& c : side) c.hp = c.max_hp = 3000;
        s.seed = seed;
        auto b = begin(s, d);
        int32_t from = -1, until = -1;
        while (!b->over()) {
            // while the taunt holds, every strike of side 0 lands on the taunter (and, a normal, on the foes in its
            // reach): the targets of each actor in a tick include it
            std::set<std::pair<int32_t, int32_t>> struck;  // (actor, target)
            for (const BattleEvent& e : b->tick()) {
                if (e.kind == Kind::Support && e.move == "move_1") {
                    from = int32_t(e.tick) + 16;  // a normal started before the taunt lands 16 ticks later
                    until = int32_t(e.tick) + 900;
                    provoked++;
                }
                if (until >= 0 && int32_t(e.tick) >= from && int32_t(e.tick) < until && e.actor >= 0 && e.actor < 2 &&
                    (e.kind == Kind::Hit || e.kind == Kind::NoDamage))
                    struck.insert({e.actor, e.target});
            }
            for (const auto& [actor, target] : struck) CHECK(struck.count({actor, 4}) == 1);
            if (b->view()[4].down) until = -1;
        }
    }
    CHECK(provoked > 0);
}

void test_time_up() {
    // power 0 for both: nothing can change the HP, no TP, no SP: the battle runs to 7 200
    const std::string layer = replace_once(battle_layer(), R"("power": 100)", R"("power": 0)");
    const BattleData d = data(layer);
    auto fight = [&](uint32_t hp0, uint32_t hp1) {
        Combatant a = fighter("koromon"), b = fighter("koromon");
        a.tp = a.max_tp = b.tp = b.max_tp = 0;
        a.hp = hp0;
        b.hp = hp1;
        auto battle = begin(one_on_one(a, b, 3), d);
        const auto events = battle->run_to_end();
        CHECK(battle->ticks() == kBattleTicks && battle->result().time_up && battle->seconds_left() == 0);
        CHECK(count(events, Kind::TimeUp) == 1 && events.back().kind == Kind::End && count(events, Kind::Fell) == 0);
        return battle->result().player_won;
    };
    CHECK(fight(250, 200));   // the larger HP fraction wins
    CHECK(!fight(200, 250));
    CHECK(!fight(300, 300));  // a tie is the player's loss
    // uneven teams: each side's fraction of its summed HP (the design's "fração de HP somado"), so one Digimon at full
    // HP beats three at 34 % (the sum of their shares, 1.02, would not)
    auto uneven = [&](uint32_t lone_hp, uint32_t each_hp) {
        BattleSetup s;
        Combatant lone = fighter("koromon");
        lone.tp = lone.max_tp = 0;
        lone.hp = lone_hp;
        s.sides[0] = {lone};
        for (int i = 0; i < 3; ++i) {
            Combatant foe = fighter("koromon");
            foe.tp = foe.max_tp = 0;
            foe.hp = each_hp;
            s.sides[1].push_back(foe);
        }
        s.seed = 5;
        auto battle = begin(s, d);
        battle->run_to_end();
        CHECK(battle->result().time_up);
        return battle->result().player_won;
    };
    const uint32_t full = fighter("koromon").max_hp;
    CHECK(uneven(full, full * 34 / 100));
    CHECK(!uneven(full / 2, full * 60 / 100));
}

void test_hp_one_falls() {
    const BattleData d = data();
    for (uint64_t seed = 0; seed < 10; seed++) {
        Combatant a = fighter("koromon"), b = fighter("tokomon", 10);
        a.hp = 1;
        b.hp = b.max_hp = 99999;  // the player strikes first in a tie: it must not win before it is hit
        auto battle = begin(one_on_one(a, b, seed), d);
        const auto events = battle->run_to_end();
        auto first = std::find_if(events.begin(), events.end(), [](const BattleEvent& e) {
            return e.target == 0 && e.kind == Kind::Hit;
        });
        CHECK(first != events.end() && first + 1 != events.end() && (first + 1)->kind == Kind::Fell);
        CHECK(!battle->result().player_won && battle->result().player[0].fell && battle->result().player[0].hp == 0);
    }
}

void test_first_emptied_loses() {
    // everyone at 1 HP; koromon's special hits every foe: after the first side empties nothing else happens
    const std::string layer = replace_once(battle_layer(), R"("tp_cost": 30, "status": 1, "kind": 1, "slot": 1})",
                                           R"("tp_cost": 30, "status": 1, "kind": 1, "slot": 1,
                                              "area": {"kind": "all", "radius": 0}})");
    const BattleData d = data(layer);
    for (uint64_t seed = 0; seed < 40; seed++) {
        BattleSetup s;
        s.sides[0] = {fighter("koromon", 6, Strategy::Special), fighter("tokomon"), fighter("pagumon")};
        s.sides[1] = {fighter("numemon"), fighter("monzaemon"), fighter("andromon")};
        for (auto& side : s.sides)
            for (Combatant& c : side) c.hp = 1;
        s.seed = seed;
        auto b = begin(s, d);
        const auto events = b->run_to_end();
        std::array<int, 2> fallen{};
        int emptied = -1;
        for (size_t k = 0; k < events.size(); k++) {
            const BattleEvent& e = events[k];
            if (e.kind == Kind::Fell) {
                fallen[e.target < 3 ? 0 : 1]++;
                if (emptied < 0 && fallen[e.target < 3 ? 0 : 1] == 3) {
                    emptied = e.target < 3 ? 0 : 1;
                    CHECK(k + 2 == events.size() && events[k + 1].kind == Kind::End);
                }
            }
        }
        CHECK(emptied >= 0 && b->result().player_won == (emptied == 1) && events.back().amount == 1 - emptied);
    }
}

void test_set_strategy() {
    const BattleData d = data();
    BattleSetup s = one_on_one(fighter("koromon"), fighter("tokomon"), 11);
    for (auto& side : s.sides) side[0].hp = side[0].max_hp = 3000;
    auto plain = begin(s, d), changed = begin(s, d);
    std::vector<BattleEvent> ep, ec;
    // run both 1 000 ticks, then switch one to Special
    for (int t = 0; t < 1000; t++) {
        auto a = plain->tick(), b = changed->tick();
        ep.insert(ep.end(), a.begin(), a.end());
        ec.insert(ec.end(), b.begin(), b.end());
    }
    changed->set_strategy(0, Strategy::Special);
    CHECK(changed->view()[0].strategy == Strategy::Normal);  // not yet: at its next choice
    uint32_t switched = 0;
    while (!changed->over() && !plain->over() && !switched) {
        auto a = plain->tick(), b = changed->tick();
        if (changed->view()[0].strategy == Strategy::Special) {
            switched = changed->ticks();
            break;
        }
        ep.insert(ep.end(), a.begin(), a.end());
        ec.insert(ec.end(), b.begin(), b.end());
    }
    // the choices already made stand: the same events up to the switch
    CHECK(switched > 1000 && ep == ec);
}

// The rhythm measured on the port (docs/rom-facts.md, "Ritmo da luta", task 15). A long battle between two fighters
// that cannot fall: the hits of one actor, in order.
std::array<std::vector<uint32_t>, 2> hits_by_side(Combatant a, Combatant b, uint64_t seed, uint32_t ticks) {
    a.hp = a.max_hp = b.hp = b.max_hp = 999999;
    auto battle = begin(one_on_one(a, b, seed), data());
    std::array<std::vector<uint32_t>, 2> out;
    while (battle && battle->ticks() < ticks)
        for (const BattleEvent& e : battle->tick())
            if (e.kind == Kind::Hit && e.actor >= 0) out[size_t(e.actor)].push_back(e.tick);
    return out;
}

void test_attack_cooldown() {
    // ov019:0x0211D494 chooses a move only when the cooldown +0x24 is out; it is 150 − 5/4 × the speed level from the
    // strike's start (measured: 135, 125 and 145 at levels 12, 20 and 4), 40 more for a special. The impacts come 16
    // (normal) or 1 (special) ticks after the strike: two hits of one fighter are at least 150 − 7 − 15 apart.
    for (uint64_t seed = 1; seed <= 6; seed++) {
        const auto hits = hits_by_side(fighter("koromon"), fighter("tokomon"), seed, 4000);
        // the side that strikes first keeps the upper hand (the port's mirror: the player lands 7 hits for 3), so the
        // count is of both sides
        CHECK(hits[0].size() + hits[1].size() >= 10);
        for (size_t side = 0; side < 2; side++) {
            for (size_t k = 1; k < hits[side].size(); k++) CHECK(hits[side][k] - hits[side][k - 1] >= 143 - 15);
        }
    }
}

void test_first_strike() {
    // both close in from the opening and strike together; the normal's impact comes 16 ticks later and side 0 is
    // stepped first, so its hit lands and cuts side 1's (measured: the first hit at 70 frames, by the player, in 17
    // of 20 battles). The approach does not change with the speed level (the same positions at levels 4, 12 and 20).
    int on_time = 0;
    for (uint64_t seed = 1; seed <= 6; seed++) {
        const auto hits = hits_by_side(fighter("koromon"), fighter("koromon"), seed, 400);
        CHECK(!hits[0].empty());
        on_time += !hits[0].empty() && hits[0][0] >= 60 && hits[0][0] <= 80;
        // when side 0 strikes on time, side 1's first attack was cut: its first hit, if any, after the hold (13 ticks
        // after a special, 29 after a normal); a side 0 that walked first may be struck first
        if (!hits[0].empty() && hits[0][0] >= 60 && hits[0][0] <= 80)
            CHECK(hits[1].empty() || hits[1][0] > hits[0][0] + 13);
    }
    CHECK(on_time >= 4);  // a first choice to walk delays it (the port: 3 of 20 later than 70)
    Combatant slow = fighter("koromon"), quick = fighter("koromon");
    slow.speed = at(2);
    quick.speed = at(20);
    const auto a = hits_by_side(slow, slow, 1, 200), b = hits_by_side(quick, quick, 1, 200);
    CHECK(!a[0].empty() && !b[0].empty() && a[0][0] == b[0][0]);
}

void test_larger_models_walk_faster() {
    // the walk follows the model's scale (measured at 0.8, 0.9 and 1.0): two Rookies of the fixture (0.9) meet, and
    // strike, before two of its Baby II (0.8)
    const auto baby = hits_by_side(fighter("koromon"), fighter("koromon"), 1, 200);
    const auto rookie = hits_by_side(fighter("numemon"), fighter("numemon"), 1, 200);
    CHECK(!baby[0].empty() && !rookie[0].empty() && rookie[0][0] + 3 <= baby[0][0]);
}

void test_swing_hits_every_foe_in_reach() {
    // a normal lands on every foe within its reach at the impact, not only the target (measured: 33 of the player's
    // 140 landed strikes in one against three hit two or three foes in the same frame)
    bool several = false;
    for (uint64_t seed = 1; seed <= 8 && !several; seed++) {
        BattleSetup s = one_on_one(fighter("koromon", 10), fighter("tokomon"), seed);
        s.sides[0][0].hp = s.sides[0][0].max_hp = 5000;
        s.sides[1] = {fighter("tokomon"), fighter("tokomon"), fighter("tokomon")};
        auto battle = begin(s, data());
        while (battle && !battle->over() && !several) {
            std::set<int32_t> victims;
            for (const BattleEvent& e : battle->tick())
                if (e.kind == Kind::Hit && e.actor == 0) victims.insert(e.target);
            several = victims.size() >= 2;
        }
    }
    CHECK(several);
}

void test_refusals() {
    const BattleData d = data();
    std::string error;
    BattleSetup s = one_on_one(fighter("koromon"), fighter("tokomon"), 1);
    s.sides[1].clear();
    CHECK(!Battle::start(s, d, rules(), error) && error.find("side 1") != std::string::npos);
    s = one_on_one(fighter("koromon"), fighter("tokomon"), 1);
    s.sides[0] = {fighter("koromon"), fighter("koromon"), fighter("koromon"), fighter("koromon")};
    CHECK(!Battle::start(s, d, rules(), error) && error.find("side 0") != std::string::npos);
    s = one_on_one(fighter("botamon"), fighter("tokomon"), 1);  // a baby: no battle data
    CHECK(!Battle::start(s, d, rules(), error) && error.find("botamon") != std::string::npos);
    s = one_on_one(fighter("ghostmon"), fighter("tokomon"), 1);
    CHECK(!Battle::start(s, d, rules(), error) && error.find("ghostmon") != std::string::npos);
    s = one_on_one(fighter("koromon"), fighter("tokomon"), 1);
    s.sides[0][0].hp = 0;
    CHECK(!Battle::start(s, d, rules(), error) && error.find("HP") != std::string::npos);
    CHECK(!Battle::start(s, data(), Rules{}, error));  // no growth rules
    // a valid battle starts at 120 seconds, on opposite sides of the arena
    s.sides[0][0].hp = 300;
    auto b = Battle::start(s, d, rules(), error);
    CHECK(b && b->seconds_left() == 120 && b->view().size() == 2 && b->view()[0].x < b->view()[1].x);
}

// A fighter that comes in with a status (docs/desenho-remake-loja.md, "Na luta"): the first tick tells it.
void test_starting_status() {
    const BattleData d = data();
    const BattleSetup plain = one_on_one(fighter("koromon"), fighter("tokomon"), 5);
    BattleSetup asleep = plain;
    asleep.sides[1][0].status = 3;
    auto a = begin(plain, d), b = begin(asleep, d);
    CHECK(b->view()[1].status == 3 && b->view()[0].status == 0 && a->view()[1].status == 0);
    CHECK(count(a->tick(), Kind::Status) == 0);
    const auto first = b->tick();
    CHECK(count(first, Kind::Status) == 1 && first[0].kind == Kind::Status && first[0].target == 1 &&
          first[0].amount == 3);
}

// What the scene's sounds need (docs/desenho-remake-som.md): the arena, and the move each one is making.
void test_view_tells_the_move() {
    BattleSetup s = one_on_one(fighter("koromon"), fighter("tokomon"), 5);
    s.field = 3;
    auto b = begin(s, data());
    CHECK(b->field() == 3 && b->view()[0].move.empty());
    bool moved = false;
    for (int i = 0; i < 3000 && !b->over(); i++) {
        b->tick();
        for (const FighterView& v : b->view()) {
            const bool striking = v.anim == Anim::Attack || v.anim == Anim::Special;
            CHECK(striking == !v.move.empty());
            moved = moved || striking;
        }
    }
    CHECK(moved);
}

// Protein eaten before the battle: buff 1 for 60 ticks each (ov019:0x0211BE98).
void test_starting_boost() {
    BattleSetup s = one_on_one(fighter("koromon"), fighter("tokomon"), 5);
    s.sides[0][0].boost = 2;
    auto b = begin(s, data());
    CHECK(b->view()[0].buff == 1 && b->view()[1].buff == 0);
    for (int i = 0; i < 119; i++) b->tick();
    CHECK(b->view()[0].buff == 1);
    b->tick();
    CHECK(b->view()[0].buff == 0);
}

}  // namespace

int main() {
    test_determinism();
    test_stronger_wins();
    test_special_spends_tp();
    test_heal_stops_at_max();
    test_area_all();
    test_provoke();
    test_time_up();
    test_hp_one_falls();
    test_first_emptied_loses();
    test_set_strategy();
    test_attack_cooldown();
    test_first_strike();
    test_larger_models_walk_faster();
    test_swing_hits_every_foe_in_reach();
    test_refusals();
    test_starting_status();
    test_starting_boost();
    test_view_tells_the_move();
    if (failures) std::fprintf(stderr, "%d check(s) failed\n", failures);
    return failures ? 1 : 0;
}
