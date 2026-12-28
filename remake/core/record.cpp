#include "record.hpp"

#include <algorithm>
#include <iterator>

#include "farm_json.hpp"
#include "schema.hpp"

namespace remake::core {

namespace {

constexpr const char* kStrategyIds[kStrategies] = {"normal", "special", "support"};  // in Strategy's order

// The combatant's plain numbers, under the names of the struct.
constexpr std::pair<const char*, uint32_t Combatant::*> kValues[] = {
    {"hp", &Combatant::hp},           {"tp", &Combatant::tp},           {"max_hp", &Combatant::max_hp},
    {"max_tp", &Combatant::max_tp},   {"attack", &Combatant::attack},   {"defense", &Combatant::defense},
    {"wisdom", &Combatant::wisdom},   {"speed", &Combatant::speed},     {"nature", &Combatant::nature},
    {"status", &Combatant::status},   {"boost", &Combatant::boost}};

json::Value combatant_to_json(const Combatant& c) {
    json::Value v = json::Value::object();
    v.set("species", c.species);
    v.set("digimon", int64_t(c.digimon));
    v.set("strategy", kStrategyIds[size_t(c.strategy)]);
    for (const auto& [key, field] : kValues) v.set(key, int64_t(c.*field));
    json::Value ap = json::Value::array(), sp = json::Value::array();
    for (const int32_t n : c.ap) ap.push(int64_t(n));
    for (const uint32_t n : c.sp) sp.push(int64_t(n));
    v.set("ap", ap);
    v.set("sp", sp);
    return v;
}

// The schema has checked it.
Combatant combatant_from(const json::Value& v) {
    Combatant c;
    c.species = v.find("species")->as_string();
    c.digimon = int32_t(v.find("digimon")->as_int());
    const std::string& strategy = v.find("strategy")->as_string();
    c.strategy = Strategy(std::find(std::begin(kStrategyIds), std::end(kStrategyIds), strategy) - kStrategyIds);
    for (const auto& [key, field] : kValues) c.*field = uint32_t(v.find(key)->as_int());
    for (size_t i = 0; i < c.ap.size(); i++) c.ap[i] = int32_t(v.find("ap")->items()[i].as_int());
    for (size_t i = 0; i < c.sp.size(); i++) c.sp[i] = uint32_t(v.find("sp")->items()[i].as_int());
    return c;
}

json::Value end_to_json(const BattleResult& r) {
    json::Value v = json::Value::object();
    v.set("won", r.player_won);
    v.set("time_up", r.time_up);
    v.set("ticks", int64_t(r.ticks));
    json::Value fighters = json::Value::array();
    for (const auto* side : {&r.player, &r.rival})
        for (const FighterEnd& f : *side) {
            json::Value one = json::Value::array();
            one.push(int64_t(f.hp));
            one.push(int64_t(f.tp));
            fighters.push(one);
        }
    v.set("fighters", fighters);
    return v;
}

}  // namespace

json::Value record_to_json(const BattleRecord& r) {
    json::Value v = json::Value::object();
    v.set("offer", r.offer);
    v.set("name", r.name);
    v.set("year", int64_t(r.day.first));
    v.set("day", int64_t(r.day.second));
    v.set("field", int64_t(r.setup.field));
    v.set("kind", int64_t(r.setup.kind));
    v.set("adjust", int64_t(r.setup.adjust));
    v.set("round", int64_t(r.setup.round));
    v.set("seed", hex16(r.setup.seed));
    json::Value sides = json::Value::array();
    for (const auto& side : r.setup.sides) {
        json::Value list = json::Value::array();
        for (const Combatant& c : side) list.push(combatant_to_json(c));
        sides.push(list);
    }
    v.set("sides", sides);
    json::Value orders = json::Value::array();
    for (const Order& o : r.orders) {
        json::Value one = json::Value::object();
        one.set("tick", int64_t(o.tick));
        one.set("kind", order_name(o.kind));
        one.set("fighter", int64_t(o.fighter));
        one.set("target", int64_t(o.target));
        orders.push(one);
    }
    v.set("orders", orders);
    v.set("end", end_to_json(r.result));
    return v;
}

std::optional<BattleRecord> record_from_json(const json::Value& v, std::string& error) {
    const auto schema = Schema::builtin("battle_record", error);
    if (!schema) return std::nullopt;
    if (const auto errors = schema->validate(v); !errors.empty()) {
        error = "last_battle: " + describe(errors);
        return std::nullopt;
    }
    BattleRecord r;
    r.offer = v.find("offer")->as_string();
    r.name = v.find("name")->as_string();
    r.day = {uint32_t(v.find("year")->as_int()), uint32_t(v.find("day")->as_int())};
    r.setup.field = uint32_t(v.find("field")->as_int());
    r.setup.kind = uint32_t(v.find("kind")->as_int());
    r.setup.adjust = int32_t(v.find("adjust")->as_int());
    r.setup.round = int32_t(v.find("round")->as_int());
    r.setup.seed = from_hex16(v.find("seed")->as_string());
    for (size_t s = 0; s < 2; s++)
        for (const json::Value& c : v.find("sides")->items()[s].items()) r.setup.sides[s].push_back(combatant_from(c));
    for (const json::Value& o : v.find("orders")->items())
        r.orders.push_back({uint32_t(o.find("tick")->as_int()), *order_kind(o.find("kind")->as_string()),
                            uint32_t(o.find("fighter")->as_int()), int32_t(o.find("target")->as_int())});
    const json::Value& end = *v.find("end");
    const std::vector<json::Value>& ends = end.find("fighters")->items();
    if (ends.size() != r.setup.sides[0].size() + r.setup.sides[1].size()) {
        error = "last_battle: end.fighters is not the sides'";
        return std::nullopt;
    }
    r.result.player_won = end.find("won")->as_bool();
    r.result.time_up = end.find("time_up")->as_bool();
    r.result.ticks = uint32_t(end.find("ticks")->as_int());
    size_t at = 0;
    for (size_t s = 0; s < 2; s++)
        for (const Combatant& c : r.setup.sides[s]) {
            const auto& one = ends[at++].items();
            const int32_t hp = int32_t(one[0].as_int());
            (s == 0 ? r.result.player : r.result.rival).push_back({c.digimon, hp, int32_t(one[1].as_int()), hp <= 0});
        }
    return r;
}

bool plays_the_same(const BattleRecord& r, const BattleData& data, const Rules& rules) {
    std::string error;
    std::optional<Battle> b = Battle::start(r.setup, data, rules, error);
    if (!b) return false;
    b->schedule(r.orders);
    b->run_to_end();
    return b->orders() == r.orders && end_to_json(b->result()) == end_to_json(r.result);
}

void left_the_farm(BattleRecord& r, int32_t index) {
    for (auto& side : r.setup.sides)
        for (Combatant& c : side) {
            if (c.digimon == index) c.digimon = -1;
            else if (c.digimon > index) c.digimon--;
        }
}

}  // namespace remake::core
