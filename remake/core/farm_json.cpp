#include "farm_json.hpp"

#include "data_files.hpp"
#include "schema.hpp"

namespace remake::core {

void apply_species(Digimon& d, const SpeciesTable& table) {
    if (const Species* s = table.find(d.species)) {
        d.care = s->care;
        d.unknown_species = false;
    } else {
        const Species* same_stage = table.first_of_stage(d.stage);
        d.care = same_stage ? same_stage->care : CareParams{};
        d.unknown_species = true;
    }
    if (d.satiety > d.care.max_satiety) d.satiety = d.care.max_satiety;
}

json::Value farm_to_json(const Farm& f) {
    json::Value clock = json::Value::object();
    clock.set("minutes", int64_t(f.clock.minutes));
    clock.set("year", int64_t(f.clock.year));
    clock.set("days", int64_t(f.clock.days));
    json::Value stock = json::Value::object();
    stock.set("food", int64_t(f.stock.food));
    stock.set("protein", int64_t(f.stock.protein));
    stock.set("bandages", int64_t(f.stock.bandages));
    stock.set("medicine", int64_t(f.stock.medicine));
    json::Value digimon = json::Value::array();
    for (const Digimon& d : f.digimon) {
        json::Value e = json::Value::object();
        e.set("species", d.species);
        e.set("stage", int64_t(d.stage));
        e.set("satiety", int64_t(d.satiety));
        e.set("hunger_clock", int64_t(d.hunger_clock));
        e.set("next_hunger", int64_t(d.next_hunger));
        e.set("since_waste", int64_t(d.since_waste));
        e.set("food_on_floor", int64_t(d.food_on_floor));
        e.set("eating", d.eating);
        e.set("meal_timer", int64_t(d.meal_timer));
        e.set("hp", int64_t(d.hp));
        e.set("tp", int64_t(d.tp));
        e.set("max_hp", int64_t(d.max_hp));
        e.set("max_tp", int64_t(d.max_tp));
        e.set("attack", int64_t(d.attack));
        e.set("defense", int64_t(d.defense));
        e.set("wisdom", int64_t(d.wisdom));
        e.set("speed", int64_t(d.speed));
        e.set("injured", d.injured);
        e.set("sick", d.sick);
        e.set("near_death", d.near_death);
        digimon.push(e);
    }
    json::Value waste = json::Value::array();
    for (const Waste& w : f.waste) {
        json::Value e = json::Value::object();
        e.set("digimon", int64_t(w.digimon));
        e.set("species", w.species);
        e.set("minutes", int64_t(w.minutes));
        waste.push(e);
    }
    json::Value out = json::Value::object();
    out.set("clock", clock);
    out.set("money", int64_t(f.money));
    out.set("stock", stock);
    out.set("digimon", digimon);
    out.set("waste", waste);
    return out;
}

std::optional<Farm> farm_from_json(const json::Value& v, const SpeciesTable& table, std::string& error) {
    const auto schema = Schema::builtin("farm", error);
    if (!schema) return std::nullopt;
    if (const auto errors = schema->validate(v); !errors.empty()) {
        error = "farm: " + describe(errors);
        return std::nullopt;
    }
    const auto u = [](const json::Value& o, const char* key) { return uint32_t(o.find(key)->as_int()); };
    const auto b = [](const json::Value& o, const char* key) { return o.find(key)->as_bool(); };
    Farm f;
    const json::Value& clock = *v.find("clock");
    f.clock = Clock{u(clock, "minutes"), u(clock, "year"), u(clock, "days")};
    f.money = u(v, "money");
    const json::Value& stock = *v.find("stock");
    f.stock = Stock{u(stock, "food"), u(stock, "protein"), u(stock, "bandages"), u(stock, "medicine")};
    for (const json::Value& e : v.find("digimon")->items()) {
        Digimon d;
        d.species = table.resolve(e.find("species")->as_string());
        d.stage = u(e, "stage");
        d.satiety = u(e, "satiety");
        d.hunger_clock = u(e, "hunger_clock");
        d.next_hunger = u(e, "next_hunger");
        d.since_waste = u(e, "since_waste");
        d.food_on_floor = u(e, "food_on_floor");
        d.eating = b(e, "eating");
        d.meal_timer = u(e, "meal_timer");
        d.hp = u(e, "hp");
        d.tp = u(e, "tp");
        d.max_hp = u(e, "max_hp");
        d.max_tp = u(e, "max_tp");
        d.attack = u(e, "attack");
        d.defense = u(e, "defense");
        d.wisdom = u(e, "wisdom");
        d.speed = u(e, "speed");
        d.injured = b(e, "injured");
        d.sick = b(e, "sick");
        d.near_death = b(e, "near_death");
        apply_species(d, table);
        f.digimon.push_back(std::move(d));
    }
    for (const json::Value& e : v.find("waste")->items()) {
        const uint32_t owner = u(e, "digimon");
        if (owner >= f.digimon.size()) {
            error = "farm: a waste of Digimon " + std::to_string(owner) + ", which does not exist";
            return std::nullopt;
        }
        f.waste.push_back(Waste{int32_t(owner), table.resolve(e.find("species")->as_string()), u(e, "minutes")});
    }
    return f;
}

std::optional<Farm> new_game(const SpeciesTable& table, std::string& error) {
    json::ParseError parse_error;
    const auto v = json::parse(data_file("remake/new_game.json"), &parse_error);
    if (!v) {
        error = "new_game.json: line " + std::to_string(parse_error.line) + ": " + parse_error.message;
        return std::nullopt;
    }
    return farm_from_json(*v, table, error);
}

}  // namespace remake::core
