// The orders in a battle (docs/plano-remake-ordens.md) with the battle fixture: the battle without orders is b1's,
// event for event (task 1, recorded before any change to the core).
#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

#include "battle.hpp"
#include "battle_fixture.hpp"
#include "order_policy.hpp"
#include "orders.hpp"
#include "species.hpp"

static int failures = 0;
#define CHECK(cond)                                                                    \
    do {                                                                               \
        if (!(cond)) {                                                                 \
            std::fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond); \
            failures++;                                                                \
        }                                                                              \
    } while (0)

namespace remake::core {
// Battle's friend for the tests: puts a status on a fighter as a hit would (rage and fear block some orders).
struct BattleTestAccess {
    static void set_status(Battle& b, uint32_t fighter, uint32_t status) {
        std::vector<BattleEvent> out;
        b.set_status(fighter, status, out);
    }
    // one obedience draw for `fighter`, as order() makes for each fighter an order goes to
    static bool obeys(Battle& b, uint32_t fighter, OrderKind kind) { return b.obeys(b.fighters_[fighter], kind); }
};
}  // namespace remake::core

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

// FNV-1a 64 over every event and the result: two battles with the same digest gave the same events and the same end.
uint64_t digest(const std::vector<BattleEvent>& events, const BattleResult& r) {
    uint64_t h = 0xcbf29ce484222325ull;
    const auto mix = [&](uint64_t v) {
        for (int k = 0; k < 8; k++) {
            h ^= (v >> (8 * k)) & 0xFF;
            h *= 0x100000001b3ull;
        }
    };
    for (const BattleEvent& e : events) {
        mix(uint64_t(e.kind));
        mix(e.tick);
        mix(uint64_t(int64_t(e.actor)));
        mix(uint64_t(int64_t(e.target)));
        for (const char c : e.move) mix(uint8_t(c));
        mix(uint64_t(int64_t(e.amount)));
        mix(e.critical ? 1 : 0);
    }
    mix(r.player_won ? 1 : 0);
    mix(r.time_up ? 1 : 0);
    mix(r.ticks);
    for (const FighterEnd& f : r.player) {
        mix(uint64_t(int64_t(f.digimon)));
        mix(uint64_t(int64_t(f.hp)));
        mix(uint64_t(int64_t(f.tp)));
        mix(f.fell ? 1 : 0);
    }
    return h;
}

// The six battles of task 1: 1 v 1, a stronger side, 1 v 3, test_battle's 3 v 3 with SP, the special and support
// strategies with SP, and one to the time-up.
BattleSetup scenario(size_t k) {
    BattleSetup s;
    switch (k) {
    case 0: return one_on_one(fighter("koromon"), fighter("tokomon"), 1);
    case 1: return one_on_one(fighter("koromon", 9), fighter("numemon", 4), 2);
    case 2:
        s.sides[0] = {fighter("pagumon")};
        s.sides[1] = {fighter("numemon", 5), fighter("monzaemon", 5), fighter("andromon", 5)};
        s.seed = 3;
        return s;
    case 3:
        s.sides[0] = {fighter("koromon"), fighter("tokomon", 6, Strategy::Special), fighter("pagumon")};
        s.sides[1] = {fighter("numemon"), fighter("monzaemon", 6, Strategy::Support), fighter("andromon")};
        s.sides[1][1].sp = {2, 3};
        s.seed = 7;
        return s;
    case 4: {
        Combatant support = fighter("tokomon", 6, Strategy::Support);
        support.sp = {1, 3};
        return one_on_one(fighter("koromon", 6, Strategy::Special), support, 11);
    }
    default: {
        Combatant a = fighter("andromon", 3);
        a.hp = a.max_hp = 3000;
        return one_on_one(a, a, 5);
    }
    }
}

void test_without_orders_is_b1() {
    const BattleData d = data();
    const std::array<uint64_t, 6> expected = {0x48bae8cb0298d856, 0x1cd5e120917f54b1, 0x6cc65fd2b982a0a0,
                                             0xa303eece39751088, 0xd8c3c0c631eef99f, 0x32d9fdcda8790a80};  // b1's, recorded before the orders (task 1)
    for (size_t k = 0; k < expected.size(); k++) {
        auto b = begin(scenario(k), d);
        const auto events = b->run_to_end();
        const uint64_t got = digest(events, b->result());
        if (got != expected[k])
            std::fprintf(stderr, "scenario %zu: digest 0x%016llx\n", k + 1, (unsigned long long)got);
        CHECK(got == expected[k]);
        if (k == 5) CHECK(b->result().time_up);
    }
}

// A fighter of `nature` with HP 3000, so the battle lasts long enough to fill the meter.
Combatant natured(const char* sp, uint32_t nature, uint32_t level = 6) {
    Combatant c = fighter(sp, level);
    c.nature = nature;
    c.hp = c.max_hp = 3000;
    return c;
}
// Ticks until the meter reaches `at_least` (or the battle ends); false when it ended first.
bool fill_to(Battle& b, uint32_t at_least) {
    while (!b.over() && b.meter() < at_least) b.tick();
    return !b.over();
}

void test_meter_fills() {
    // invented (docs/desenho-remake-ordens.md): starts at 30; +1 every 30 ticks; a hit taken +6, a hit landed +3, by
    // the Hit and NoDamage events with an actor; at most 100; nothing once the battle is over
    const BattleData d = data();
    auto b = begin(one_on_one(natured("koromon", 0), natured("tokomon", 0), 1), d);
    CHECK(b->meter() == kMeterStart && kMeterStart == 30);
    uint32_t taken = 0, landed = 0, checked = 0;
    for (uint32_t t = 1; t <= 2000 && !b->over(); t++) {
        for (const BattleEvent& e : b->tick())
            if ((e.kind == Kind::Hit || e.kind == Kind::NoDamage) && e.actor >= 0) (e.target == 0 ? taken : landed)++;
        if (b->over()) break;
        const uint32_t want = std::min<uint32_t>(100, 30 + t / 30 + 6 * taken + 3 * landed);
        if (b->meter() != want) {
            std::fprintf(stderr, "tick %u: meter %u, want %u\n", t, b->meter(), want);
            CHECK(false);
            break;
        }
        checked++;
    }
    CHECK(taken > 0 && landed > 0 && checked > 100);
    b->run_to_end();
    const uint32_t at_end = b->meter();
    b->tick();
    CHECK(b->meter() == at_end);
    // the cap: a long battle reaches 100 and stays
    auto c = begin(scenario(5), d);
    for (int k = 0; k < 3000; k++) c->tick();
    CHECK(c->meter() == 100);
}

void test_order_refusals() {
    const BattleData d = data();
    BattleSetup s;
    s.sides[0] = {fighter("koromon"), fighter("tokomon")};
    s.sides[1] = {fighter("numemon"), fighter("pagumon")};
    s.seed = 4;
    auto b = begin(s, d);  // fighters 0, 1 the player's; 2, 3 the foes; meter 30
    const auto refused = [&](OrderKind k, uint32_t f, int32_t t, const char* why) {
        const uint32_t meter = b->meter();
        const size_t given = b->orders().size();
        const OrderAnswer a = b->order(k, f, t);
        const bool ok = !a.accepted && !a.obeyed && a.refusal == why && b->meter() == meter &&
                        b->orders().size() == given && b->refusal(k, f, t) == why;
        if (!ok) std::fprintf(stderr, "order %s(%u, %d): refusal '%s', want '%s'\n", order_name(k), f, t,
                              a.refusal.c_str(), why);
        CHECK(ok);
    };
    refused(OrderKind::Focus, 0, 2, "meter");           // 40 > 30
    refused(OrderKind::Retreat, 2, -1, "fighter");      // a foe
    refused(OrderKind::Retreat, 9, -1, "fighter");      // out of range
    refused(OrderKind::Focus, 0, 1, "target");          // one of the player's
    refused(OrderKind::Focus, 0, 7, "target");          // out of range
    CHECK(b->refusal(OrderKind::Retreat, 0, -1).empty());
    const OrderAnswer r = b->order(OrderKind::Retreat, 0, -1);  // nature 0: obeyed, 30
    CHECK(r.accepted && r.obeyed && r.refusal.empty() && r.cost == 30 && b->meter() == 0);
    CHECK(b->orders().size() == 1 && b->orders()[0] == (Order{0, OrderKind::Retreat, 0, -1}));
    refused(OrderKind::Strong, 0, -1, "pending");       // the retreat runs (pending comes before the meter)
    refused(OrderKind::Cheer, 0, -1, "meter");          // Cheer is never pending: only the meter keeps it out
    // no special: a fighter with TP 0
    Combatant dry = natured("koromon", 0);
    dry.tp = 0;
    auto c = begin(one_on_one(dry, natured("tokomon", 0), 4), d);
    CHECK(fill_to(*c, 60));
    const OrderAnswer n = c->order(OrderKind::Strong, 0, -1);
    CHECK(!n.accepted && n.refusal == "no_special");
    // after the end
    c->run_to_end();
    CHECK(c->order(OrderKind::Retreat, 0, -1).refusal == "over");
    // the names
    CHECK(std::string(order_name(OrderKind::Strong)) == "strong" && order_kind("cheer") == OrderKind::Cheer &&
          !order_kind("dance"));
    CHECK(Battle::cost(OrderKind::Focus) == 40 && Battle::cost(OrderKind::Strong) == 60 &&
          Battle::cost(OrderKind::Retreat) == 30 && Battle::cost(OrderKind::Cheer) == 50);
}

void test_docile_always_obeys() {
    const BattleData d = data();
    for (uint64_t seed = 1; seed <= 50; seed++) {
        auto b = begin(one_on_one(natured("koromon", 0), natured("tokomon", 0), seed), d);
        const OrderAnswer a = b->order(OrderKind::Retreat, 0, -1);
        CHECK(a.accepted && a.obeyed && b->meter() == 0);
        CHECK(fill_to(*b, 100) || b->over());
        if (b->over()) continue;
        for (const OrderKind k : {OrderKind::Focus, OrderKind::Cheer}) {
            if (!b->refusal(k, 0, 1).empty()) continue;
            const uint32_t before = b->meter();
            const OrderAnswer o = b->order(k, 0, 1);
            CHECK(o.accepted && o.obeyed && b->meter() == before - Battle::cost(k));
        }
    }
}

void test_ignored_costs_half() {
    // nature 6 (bold) ignores Retreat 60 % of the time: an ignored one costs 15 and marks nothing
    const BattleData d = data();
    uint32_t ignored = 0;
    const uint32_t n = 2000;
    for (uint64_t seed = 1; seed <= n; seed++) {
        auto b = begin(one_on_one(natured("koromon", 6), fighter("tokomon"), seed), d);
        const OrderAnswer a = b->order(OrderKind::Retreat, 0, -1);
        CHECK(a.accepted);
        if (a.obeyed) {
            CHECK(b->meter() == 0 && b->view()[0].order == int8_t(OrderKind::Retreat));
            continue;
        }
        ignored++;
        CHECK(b->meter() == 15 && b->view()[0].order == -1 && b->refusal(OrderKind::Retreat, 0, -1) == "meter");
        const auto events = b->tick();
        CHECK(!events.empty() && events.front().kind == Kind::Order && events.front().amount == 0);
    }
    std::fprintf(stderr, "bold ignored Retreat %u of %u\n", ignored, n);
    CHECK(ignored * 100 >= n * 55 && ignored * 100 <= n * 65);
}

void test_rage_and_fear_block_orders() {
    // invented: with rage (1) Focus and Retreat are always ignored; with fear (2) Focus and Strong; Cheer always works
    const BattleData d = data();
    for (uint64_t seed = 1; seed <= 20; seed++) {
        for (const uint32_t status : {1u, 2u}) {
            BattleSetup s = one_on_one(natured("koromon", 0), natured("tokomon", 0), seed);
            auto b = begin(s, d);
            CHECK(fill_to(*b, 100));
            BattleTestAccess::set_status(*b, 0, status);
            CHECK(b->view()[0].status == status);
            const OrderKind blocked = status == 1 ? OrderKind::Retreat : OrderKind::Strong;
            const OrderAnswer x = b->order(OrderKind::Focus, 0, 1);
            CHECK(x.accepted && !x.obeyed);
            const OrderAnswer y = b->order(blocked, 0, -1);
            CHECK(y.accepted && !y.obeyed);
            b->tick();
            CHECK(fill_to(*b, 50));
            if (b->view()[0].status != status) BattleTestAccess::set_status(*b, 0, status);
            const OrderAnswer z = b->order(OrderKind::Cheer, 0, -1);
            CHECK(z.accepted && z.obeyed && b->view()[0].status == 0);
        }
    }
}

void test_an_ignored_order_leaves_the_battle_as_it_was() {
    // the orders draw from their own generator: an ignored order leaves every other event as it was
    const BattleData d = data();
    bool found = false;
    for (uint64_t seed = 1; seed <= 50 && !found; seed++) {
        const BattleSetup s = one_on_one(natured("koromon", 6), fighter("tokomon"), seed);
        auto plain = begin(s, d);
        const auto want = plain->run_to_end();
        auto b = begin(s, d);
        std::vector<BattleEvent> got;
        for (int k = 0; k < 100 && !b->over(); k++) {
            const auto t = b->tick();
            got.insert(got.end(), t.begin(), t.end());
        }
        if (b->over() || b->order(OrderKind::Retreat, 0, -1).obeyed) continue;
        found = true;
        for (const BattleEvent& e : b->run_to_end())
            if (e.kind != Kind::Order) got.push_back(e);
        CHECK(got == want);
    }
    CHECK(found);
}

void test_order_event_comes_with_the_next_tick() {
    const BattleData d = data();
    auto b = begin(one_on_one(natured("koromon", 0), fighter("tokomon"), 1), d);
    for (int k = 0; k < 12; k++) b->tick();
    const OrderAnswer a = b->order(OrderKind::Retreat, 0, -1);
    CHECK(a.accepted && a.obeyed);
    const auto events = b->tick();
    CHECK(!events.empty() && events.front() == (BattleEvent{Kind::Order, 12, 0, -1, "retreat", 1, false}));
    CHECK(b->tick().empty() || b->tick().front().kind != Kind::Order);
}

// The fixture with koromon carrying a second, stronger special (andromon's, power 200 against its own 150).
BattleData two_specials_data() {
    std::string error;
    const std::string layer = replace_once(growth_species_layer(1440, true), "\"koromon_special\"]",
                                           "\"koromon_special\", \"andromon_special\"]");
    auto t = SpeciesTable::load(layer, error);
    auto d = BattleData::load(battle_layer(), titles_layer(), *t, error);
    if (!d) std::fprintf(stderr, "two specials: %s\n", error.c_str());
    return *d;
}
int64_t distance2(const FighterView& a, const FighterView& b) {
    const int64_t dx = int64_t(a.x) - b.x, dy = int64_t(a.y) - b.y;
    return dx * dx + dy * dy;
}

void test_focus_picks_the_target() {
    const BattleData d = data();
    int strikes_checked = 0;
    for (uint64_t seed = 1; seed <= 5; seed++) {
        BattleSetup s;
        s.sides[0] = {natured("koromon", 0), natured("tokomon", 0), natured("pagumon", 0)};
        s.sides[1] = {natured("numemon", 0), natured("monzaemon", 0), natured("andromon", 0)};
        s.seed = seed;
        auto b = begin(s, d);
        CHECK(fill_to(*b, 40));
        // the foe farthest from the player's first fighter
        const auto v = b->view();
        int32_t far = 3;
        for (int32_t k = 4; k < 6; k++)
            if (distance2(v[0], v[size_t(k)]) > distance2(v[0], v[size_t(far)])) far = k;
        const uint32_t given = b->ticks();
        CHECK(b->order(OrderKind::Focus, 0, far).accepted);
        for (uint32_t t = 1; t <= 600 && !b->over(); t++) {
            const auto events = b->tick();
            if (b->view()[size_t(far)].down) break;
            if (b->ticks() < given + 60) continue;  // strikes begun before the order land in their first 53 ticks
            // every player strike (its events of one tick) has the focused foe among its victims
            for (size_t k = 0; k < events.size(); k++) {
                const BattleEvent& e = events[k];
                if (e.kind != Kind::Hit || e.actor < 0 || e.actor > 2) continue;
                bool on_far = false;
                for (const BattleEvent& o : events)
                    on_far = on_far || (o.kind == Kind::Hit && o.actor == e.actor && o.target == far);
                CHECK(on_far);
                strikes_checked++;
            }
            CHECK(b->view()[0].focus == (t < 600 ? far : -1));  // 600 ticks, then back to the nearest
        }
    }
    std::fprintf(stderr, "focused strikes checked: %d\n", strikes_checked);
    CHECK(strikes_checked >= 20);
}

void test_focus_target_falls() {
    const BattleData d = data();
    BattleSetup s;
    Combatant weak = natured("numemon", 0);
    weak.hp = 300;  // stands until the meter has 40, falls well before the 3000 of the other
    s.sides[0] = {natured("koromon", 0)};
    s.sides[1] = {natured("tokomon", 0), weak};
    s.seed = 3;
    auto b = begin(s, d);
    CHECK(fill_to(*b, 40));
    CHECK(b->order(OrderKind::Focus, 0, 2).accepted);
    while (!b->over() && !b->view()[2].down) {
        b->tick();
        CHECK(b->view()[0].focus == (b->view()[2].down ? -1 : 2));
    }
    CHECK(!b->over());
    b->tick();
    CHECK(b->view()[0].focus == -1);
    // the next player strike lands on the foe left standing
    bool hit_left = false;
    for (int t = 0; t < 1500 && !b->over() && !hit_left; t++)
        for (const BattleEvent& e : b->tick())
            if (e.kind == Kind::Hit && e.actor == 0) {
                CHECK(e.target == 1);
                hit_left = true;
            }
    CHECK(hit_left);
}

void test_strong_uses_the_strongest_special() {
    // in the first phase the Normal strategy's TP budget is 0: only the order brings a special out
    const BattleData d = two_specials_data();
    int specials = 0;
    for (uint64_t seed = 1; seed <= 10; seed++) {
        auto b = begin(one_on_one(natured("koromon", 0), natured("tokomon", 0), seed), d);
        CHECK(b->order(OrderKind::Strong, 0, -1).refusal == "meter");
        CHECK(fill_to(*b, 60) && b->ticks() < 900);
        CHECK(b->order(OrderKind::Strong, 0, -1).obeyed);
        bool done = false;
        for (int t = 0; t < 400 && !b->over() && !done; t++)
            for (const BattleEvent& e : b->tick())
                if ((e.kind == Kind::Hit || e.kind == Kind::NoDamage) && e.actor == 0 && e.move != "koromon_normal") {
                    CHECK(e.move == "andromon_special");
                    done = true;
                    specials++;
                }
        CHECK(b->view()[0].order == -1);
    }
    CHECK(specials >= 8);
}

void test_strong_waits_for_the_cooldown() {
    const BattleData d = data();
    int seen = 0;
    for (uint64_t seed = 1; seed <= 10; seed++) {
        auto b = begin(one_on_one(natured("koromon", 0), natured("tokomon", 0), seed), d);
        CHECK(fill_to(*b, 60));
        // wait for a normal strike to begin, then order
        while (!b->over() && b->view()[0].anim != Anim::Attack) b->tick();
        if (b->over() || b->meter() < 60) continue;
        const uint32_t given = b->ticks();
        CHECK(b->order(OrderKind::Strong, 0, -1).obeyed);
        uint32_t special_at = 0;
        for (int t = 0; t < 600 && !b->over() && !special_at; t++) {
            if (b->ticks() == given + 30) CHECK(b->view()[0].order == int8_t(OrderKind::Strong));
            for (const BattleEvent& e : b->tick())
                if ((e.kind == Kind::Hit || e.kind == Kind::NoDamage) && e.actor == 0 && e.move == "koromon_special")
                    special_at = e.tick;
        }
        if (!special_at) continue;
        seen++;
        CHECK(special_at > given + 100);  // the cooldown from the strike's start is over 140 ticks
    }
    CHECK(seen >= 5);
}

void test_retreat_walks_away() {
    const BattleData d = data();
    int stepped_away = 0;
    for (uint64_t seed = 1; seed <= 10; seed++) {
        auto b = begin(one_on_one(natured("koromon", 0), natured("tokomon", 0), seed), d);
        CHECK(fill_to(*b, 30));
        while (!b->over() && (b->view()[0].anim == Anim::Attack || b->view()[0].anim == Anim::Special))
            b->tick();  // not in a strike
        if (b->over()) continue;
        CHECK(b->order(OrderKind::Retreat, 0, -1).obeyed);
        for (uint32_t t = 1; t <= 180 && !b->over(); t++) {
            const auto before = b->view();
            for (const BattleEvent& e : b->tick())
                CHECK(!((e.kind == Kind::Hit || e.kind == Kind::NoDamage || e.kind == Kind::Support) && e.actor == 0));
            const auto after = b->view();
            CHECK(distance2(after[0], before[1]) >= distance2(before[0], before[1]));  // never closer by its own steps
            if (t < 180) CHECK(after[0].order == int8_t(OrderKind::Retreat) && after[0].order_ticks == 180 - t);
            if (after[0].anim == Anim::Walk && distance2(after[0], before[1]) > distance2(before[0], before[1]))
                stepped_away++;
        }
        if (!b->over()) CHECK(b->view()[0].order == -1);
    }
    CHECK(stepped_away > 0);
}

// review: a Retreat where the Digimon already stands farther than the farthest walk distance (the start, 192 px
// apart) keeps it there: its own steps never bring it closer
void test_retreat_never_closes_in() {
    const BattleData d = data();
    for (uint64_t seed = 1; seed <= 5; seed++) {
        auto b = begin(one_on_one(natured("koromon", 0), natured("tokomon", 0), seed), d);
        CHECK(b->order(OrderKind::Retreat, 0, -1).obeyed);
        for (uint32_t t = 1; t <= 180 && !b->over(); t++) {
            const auto before = b->view();
            b->tick();
            const auto after = b->view();
            CHECK(distance2(after[0], before[1]) >= distance2(before[0], before[1]));
        }
    }
}

// review: the answer names each fighter the order went to and whether it obeyed, as the order events do: a Focus that
// some fighters ignore and others obey is told fighter by fighter
void test_the_answer_names_who_obeyed() {
    const BattleData d = data();
    int mixed = 0;
    for (uint64_t seed = 1; seed <= 40 && mixed < 3; seed++) {
        BattleSetup s;
        s.sides[0] = {natured("koromon", 1), natured("tokomon", 0), natured("pagumon", 5)};
        s.sides[1] = {natured("numemon", 0), natured("monzaemon", 0)};
        s.seed = seed;
        auto b = begin(s, d);
        CHECK(fill_to(*b, 40));
        const OrderAnswer a = b->order(OrderKind::Focus, 0, 3);
        CHECK(a.accepted);
        std::vector<std::pair<uint32_t, bool>> told;
        for (const BattleEvent& e : b->tick())
            if (e.kind == Kind::Order) told.push_back({uint32_t(e.actor), e.amount == 1});
        CHECK(a.recipients == told && told.size() == 3);
        bool some = false, all = true;
        for (const auto& [fighter, obeyed] : told) some = some || obeyed, all = all && obeyed;
        CHECK(a.obeyed == some);
        if (some && !all) mixed++;
    }
    CHECK(mixed > 0);
}

// review: Cheer is never refused for a pending order (the spec's table: "Recusada quando: —"), so a Strong still
// pending when fear comes does not keep Cheer out
void test_cheer_is_taken_while_a_strong_is_pending() {
    const BattleData d = data();
    auto b = begin(one_on_one(natured("koromon", 0), natured("tokomon", 0), 3), d);
    CHECK(fill_to(*b, 60));
    CHECK(b->order(OrderKind::Strong, 0, -1).obeyed);
    BattleTestAccess::set_status(*b, 0, 2);  // fear before the choice: the Strong stays pending
    while (!b->over() && b->meter() < 50) {
        b->tick();
        if (b->view()[0].status != 2) BattleTestAccess::set_status(*b, 0, 2);
    }
    CHECK(!b->over() && b->view()[0].order == int8_t(OrderKind::Strong) && b->view()[0].status == 2);
    CHECK(b->refusal(OrderKind::Cheer, 0, -1).empty());
    CHECK(b->order(OrderKind::Cheer, 0, -1).obeyed && b->view()[0].status == 0);
    CHECK(b->refusal(OrderKind::Retreat, 0, -1) == "pending");  // Retreat and Strong still wait for the Strong
}

// review: every cell of the nature table (the spec's, written here again) within 5 points over 2 000 draws; a nature
// above 7 counts as 7
void test_every_cell_of_the_nature_table() {
    constexpr int kSpec[8][4] = {{0, 0, 0, 0},   {40, 10, 30, 0}, {10, 0, 50, 0}, {30, 40, 0, 10},
                                 {0, 10, 10, 0}, {20, 20, 20, 30}, {10, 0, 60, 0}, {30, 40, 0, 0}};
    const BattleData d = data();
    for (uint32_t nature = 0; nature <= 9; nature++) {
        auto b = begin(one_on_one(natured("koromon", nature), natured("tokomon", 0), 100 + nature), d);
        for (size_t kind = 0; kind < 4; kind++) {
            int ignored = 0;
            for (int k = 0; k < 2000; k++) ignored += BattleTestAccess::obeys(*b, 0, OrderKind(kind)) ? 0 : 1;
            const int want = kSpec[std::min<uint32_t>(nature, 7)][kind] * 20;
            if (std::abs(ignored - want) > 100)
                std::fprintf(stderr, "nature %u kind %zu: %d of 2000 ignored, want %d\n", nature, kind, ignored, want);
            CHECK(std::abs(ignored - want) <= 100);
        }
    }
}

void test_cheer_clears_the_status() {
    const BattleData d = data();
    auto b = begin(one_on_one(natured("koromon", 0), natured("tokomon", 0), 2), d);
    CHECK(fill_to(*b, 50));
    BattleTestAccess::set_status(*b, 0, 5);  // walks only, 300 ticks
    CHECK(b->view()[0].status == 5);
    CHECK(b->order(OrderKind::Cheer, 0, -1).obeyed);
    CHECK(b->view()[0].status == 0);
    b->tick();
    CHECK(b->view()[0].status == 0);
}

void test_a_strike_in_progress_is_not_cut() {
    const BattleData d = data();
    int found = 0, landed = 0;
    for (uint64_t seed = 1; seed <= 20; seed++) {
        auto b = begin(one_on_one(natured("koromon", 0), natured("tokomon", 0), seed), d);
        CHECK(fill_to(*b, 30));
        while (!b->over() && b->view()[0].anim != Anim::Attack) b->tick();  // the strike's first tick
        if (b->over() || b->meter() < 30) continue;
        found++;
        CHECK(b->order(OrderKind::Retreat, 0, -1).obeyed);
        bool hit = false;
        for (int t = 0; t < 20 && !b->over() && !hit; t++)
            for (const BattleEvent& e : b->tick()) hit = hit || ((e.kind == Kind::Hit || e.kind == Kind::NoDamage) && e.actor == 0);
        landed += hit ? 1 : 0;
    }
    std::fprintf(stderr, "strikes landed after the order: %d of %d\n", landed, found);
    CHECK(found >= 10 && landed * 4 >= found * 3);
}

// Plays `b` to the end giving an order whenever the meter has 60 (a turn of the four kinds over the player's fighters,
// Focus on the first foe standing); the refused ones are simply not given. Returns every event.
std::vector<BattleEvent> play_fixed(Battle& b) {
    std::vector<BattleEvent> all;
    uint32_t turn = 0;
    while (!b.over()) {
        if (b.meter() >= 60) {
            const auto v = b.view();
            uint32_t players = 0;
            int32_t foe = -1;
            for (size_t k = 0; k < v.size(); k++) {
                if (v[k].side == 0) players++;
                if (v[k].side == 1 && !v[k].down && foe < 0) foe = int32_t(k);
            }
            const OrderKind kind = OrderKind(turn % 4);
            b.order(kind, turn % players, kind == OrderKind::Focus ? foe : -1);
            turn++;
        }
        const auto t = b.tick();
        all.insert(all.end(), t.begin(), t.end());
    }
    return all;
}

void test_replay_gives_the_same_battle() {
    const BattleData d = data();
    for (const uint32_t k : {3u, 4u}) {
        BattleSetup s = scenario(k);
        for (auto& side : s.sides)  // long battles; the player's bold: obeys and ignores
            for (Combatant& c : side) c.nature = 6, c.hp = c.max_hp = 3000;
        auto live = begin(s, d);
        const auto want = play_fixed(*live);
        const std::vector<Order> given = live->orders();
        uint32_t obeyed = 0, ignored = 0;
        for (const BattleEvent& e : want)
            if (e.kind == Kind::Order) (e.amount ? obeyed : ignored)++;
        std::fprintf(stderr, "scenario %u: %zu orders, events obeyed %u ignored %u\n", k, given.size(), obeyed, ignored);
        CHECK(given.size() >= 4 && obeyed > 0 && ignored > 0);
        for (int round = 0; round < 2; round++) {  // twice: a replay leaves nothing behind (Review Focus 3)
            auto again = begin(s, d);
            again->schedule(given);
            const auto got = again->run_to_end();
            CHECK(got == want);
            CHECK(again->orders() == given);
            CHECK(digest(got, again->result()) == digest(want, live->result()));
        }
    }
}

void test_replay_without_orders_is_the_battle() {
    const BattleData d = data();
    for (uint32_t k = 0; k < 6; k++) {
        auto plain = begin(scenario(k), d);
        const auto want = plain->run_to_end();
        auto b = begin(scenario(k), d);
        b->schedule({});
        const auto got = b->run_to_end();
        CHECK(got == want && digest(got, b->result()) == digest(want, plain->result()));
    }
}

// The ruler's close match-up (docs/desenho-remake-ordens.md, "A régua"): koromon level 4 against tokomon level 7, both
// at HP 1000 so a battle lasts about as long as the real layer's (the fixture's specials are 1.5 times a normal, the
// real ones 3 to 4 times: shorter battles let the meter fill once). Found by a scan of HP 300 to 1000 and level pairs
// for 40 to 60 % of wins without orders; at HP 1000 it gave 58 % without, 73.5 % with the greedy orders, 2.84 orders.
BattleSetup balanced(uint64_t seed) {
    Combatant a = fighter("koromon", 4), b = fighter("tokomon", 7);
    a.hp = a.max_hp = b.hp = b.max_hp = 1000;
    return one_on_one(a, b, seed);
}
// The ruler's lost match-up: a level 3 alone against three level 8.
BattleSetup lost(uint64_t seed) {
    BattleSetup s;
    s.sides[0] = {fighter("koromon", 3)};
    s.sides[1] = {fighter("andromon", 8), fighter("andromon", 8), fighter("andromon", 8)};
    s.seed = seed;
    return s;
}
struct Ruler {
    uint32_t without = 0, with = 0, orders = 0;  // wins over 200 seeds; orders accepted over them
};
Ruler measure(BattleSetup (*setup)(uint64_t), const BattleData& d) {
    Ruler r;
    for (uint64_t seed = 1; seed <= 200; seed++) {
        auto plain = begin(setup(seed), d);
        plain->run_to_end();
        r.without += plain->result().player_won;
        auto greedy = begin(setup(seed), d);
        r.orders += play_greedy(*greedy);
        r.with += greedy->result().player_won;
    }
    return r;
}

void test_orders_turn_close_battles() {
    const Ruler r = measure(balanced, data());
    std::fprintf(stderr, "balanced: wins without %u/200, with %u/200\n", r.without, r.with);
    CHECK(r.without >= 80 && r.without <= 120);  // the premise: a close match-up
    CHECK(r.with >= r.without + 20 && r.with <= r.without + 60);  // +10 to +30 points
}

void test_orders_do_not_win_lost_battles() {
    const Ruler r = measure(lost, data());
    std::fprintf(stderr, "lost: wins without %u/200, with %u/200\n", r.without, r.with);
    CHECK(r.without <= 10 && r.with <= 20);  // at most 5 % without, at most 10 % with
}

void test_orders_a_battle_affords() {
    const Ruler r = measure(balanced, data());
    std::fprintf(stderr, "balanced: mean orders %.2f\n", r.orders / 200.0);
    CHECK(r.orders >= 2 * 200 && r.orders <= 4 * 200);
}

}  // namespace

int main() {
    test_without_orders_is_b1();
    test_meter_fills();
    test_order_refusals();
    test_docile_always_obeys();
    test_ignored_costs_half();
    test_rage_and_fear_block_orders();
    test_an_ignored_order_leaves_the_battle_as_it_was();
    test_order_event_comes_with_the_next_tick();
    test_focus_picks_the_target();
    test_focus_target_falls();
    test_strong_uses_the_strongest_special();
    test_strong_waits_for_the_cooldown();
    test_retreat_walks_away();
    test_retreat_never_closes_in();
    test_the_answer_names_who_obeyed();
    test_cheer_is_taken_while_a_strong_is_pending();
    test_every_cell_of_the_nature_table();
    test_cheer_clears_the_status();
    test_a_strike_in_progress_is_not_cut();
    test_replay_gives_the_same_battle();
    test_replay_without_orders_is_the_battle();
    test_orders_turn_close_battles();
    test_orders_do_not_win_lost_battles();
    test_orders_a_battle_affords();
    if (failures) std::fprintf(stderr, "%d check(s) failed\n", failures);
    return failures ? 1 : 0;
}
