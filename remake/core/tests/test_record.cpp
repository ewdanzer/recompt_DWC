// The last battle as the save keeps it (docs/desenho-remake-ordens.md, "Rever depois de fechar"): what is written is
// read back whole, a text edited or broken is refused, and a battle that would not be the same is told apart.
#include <cstdio>
#include <functional>
#include <string>
#include <vector>

#include "battle.hpp"
#include "battle_fixture.hpp"
#include "record.hpp"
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

BattleData data() {
    std::string error;
    auto t = SpeciesTable::load(growth_species_layer(1440, true), error);
    auto d = BattleData::load(battle_layer(), titles_layer(), *t, error);
    if (!d) std::fprintf(stderr, "battle data: %s\n", error.c_str());
    return *d;
}
// The growth fixture's stat table: row r is 10 + 4r.
Rules rules(uint32_t step = 4) {
    Rules r;
    r.loaded = true;
    for (uint32_t row = 0; row < r.stat_table.size(); row++)
        for (auto& v : r.stat_table[row]) v = 10 + step * row;
    return r;
}
Combatant fighter(const char* species, int32_t digimon, uint32_t hp) {
    Combatant c;
    c.species = species;
    c.digimon = digimon;
    c.hp = c.max_hp = hp;
    c.tp = 90, c.max_tp = 100;
    c.attack = 34, c.defense = 35, c.wisdom = 36, c.speed = 37;
    c.ap = {31, 32, 33, 34, 35};
    c.sp = {1, 2};
    c.strategy = Strategy::Special;
    c.nature = 6, c.status = 3, c.boost = 2;
    return c;
}

// A battle fought with orders, as FarmCore would keep it.
BattleRecord fought() {
    BattleRecord r;
    r.setup.sides[0] = {fighter("koromon", 1, 900), fighter("tokomon", 0, 800)};
    r.setup.sides[1] = {fighter("tokomon", -1, 1000)};
    r.setup.field = 7, r.setup.kind = 2, r.setup.adjust = 90, r.setup.round = 1;
    r.setup.seed = 0xfedcba9876543210ull;  // past int64
    r.offer = "title_0", r.name = "Spring \"Cup\"";
    r.day = {3, 17};
    std::string error;
    const BattleData d = data();
    auto b = Battle::start(r.setup, d, rules(), error);
    if (!b) std::fprintf(stderr, "start: %s\n", error.c_str());
    while (!b->over()) {
        if (b->ticks() % 240 == 200) b->order(OrderKind::Retreat, 1);
        if (b->ticks() % 240 == 220) b->order(OrderKind::Focus, 0, 2);
        b->tick();
    }
    r.orders = b->orders();
    r.result = b->result();
    return r;
}

json::Value through_text(const json::Value& v) { return *json::parse(json::write(v)); }

void test_read_back_whole() {
    const BattleRecord r = fought();
    CHECK(r.orders.size() >= 2);
    std::string error;
    const auto back = record_from_json(through_text(record_to_json(r)), error);
    CHECK(back && error.empty());
    if (!back) {
        std::fprintf(stderr, "%s\n", error.c_str());
        return;
    }
    CHECK(record_to_json(*back) == record_to_json(r));
    const Combatant& a = back->setup.sides[0][0];
    CHECK(a.species == "koromon" && a.digimon == 1 && a.hp == 900 && a.tp == 90 && a.max_tp == 100 && a.attack == 34 &&
          a.defense == 35 && a.wisdom == 36 && a.speed == 37 && a.ap == r.setup.sides[0][0].ap && a.sp[1] == 2 &&
          a.strategy == Strategy::Special && a.nature == 6 && a.status == 3 && a.boost == 2);
    CHECK(back->setup.sides[1][0].digimon == -1 && back->setup.sides[0].size() == 2);
    CHECK(back->setup.seed == r.setup.seed && back->setup.field == 7 && back->setup.kind == 2 &&
          back->setup.adjust == 90 && back->setup.round == 1);
    CHECK(back->orders == r.orders && back->offer == "title_0" && back->name == r.name && back->day == r.day);
    CHECK(back->result.player_won == r.result.player_won && back->result.ticks == r.result.ticks);
}

void test_the_same_battle_or_not() {
    const BattleRecord r = fought();
    const BattleData d = data();
    std::string error;
    const auto back = record_from_json(through_text(record_to_json(r)), error);
    CHECK(back && plays_the_same(*back, d, rules()));
    CHECK(back && !plays_the_same(*back, d, rules(5)));  // other rules: another battle
    BattleRecord other = r;
    other.setup.seed++;
    CHECK(!plays_the_same(other, d, rules()));
    other = r;
    other.setup.sides[1][0].species = "nobody";  // a pack that left
    CHECK(!plays_the_same(other, d, rules()));
}

void test_broken_ones_are_refused() {
    const json::Value good = record_to_json(fought());
    const auto refused = [&](const std::function<void(json::Value&)>& edit) {
        json::Value v = good;
        edit(v);
        std::string error;
        return !record_from_json(v, error) && !error.empty();
    };
    const auto in_first = [](const char* key, json::Value to) {
        return [key, to](json::Value& v) {
            json::Value sides = json::Value::array();
            bool first = true;
            for (const json::Value& side : v.find("sides")->items()) {
                json::Value list = json::Value::array();
                for (json::Value c : side.items()) {
                    if (first) c.set(key, to);
                    first = false;
                    list.push(c);
                }
                sides.push(list);
            }
            v.set("sides", sides);
        };
    };
    CHECK(!refused([](json::Value&) {}));
    CHECK(refused([](json::Value& v) { v = json::Value("text"); }));
    CHECK(refused([](json::Value& v) { v.erase("seed"); }));
    CHECK(refused([](json::Value& v) { v.set("sides", json::Value::array()); }));
    CHECK(refused([](json::Value& v) { v.set("field", int64_t(32)); }));
    CHECK(refused(in_first("status", int64_t(15))));
    CHECK(refused(in_first("hp", int64_t(0))));
    CHECK(refused(in_first("strategy", "mighty")));
    CHECK(refused(in_first("digimon", int64_t(-2))));
}

void test_one_who_left() {
    BattleRecord r = fought();  // who fought: 1 and 0
    left_the_farm(r, 0);
    CHECK(r.setup.sides[0][0].digimon == 0 && r.setup.sides[0][1].digimon == -1);
    CHECK(r.setup.sides[1][0].digimon == -1);
    left_the_farm(r, 4);
    CHECK(r.setup.sides[0][0].digimon == 0);
}

}  // namespace

int main() {
    test_read_back_whole();
    test_the_same_battle_or_not();
    test_broken_ones_are_refused();
    test_one_who_left();
    if (failures) std::fprintf(stderr, "%d failure(s)\n", failures);
    return failures ? 1 : 0;
}
