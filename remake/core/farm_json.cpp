#include "farm_json.hpp"

#include <algorithm>
#include <iterator>
#include <utility>

#include "data_files.hpp"
#include "schema.hpp"

namespace remake::core {

namespace {

constexpr const char* kAffinityIds[11] = {"virus", "vaccine", "data",  "dragon",       "beast", "aquatic",
                                          "bird",  "machine", "holy", "insect_plant", "dark"};

// The machines, in Routine::off's order.
constexpr const char* kMachineIds[3] = {"feeder", "cleaner", "trainer"};

// The health's fields (health.hpp), under the names of the struct.
constexpr std::pair<const char*, uint32_t Digimon::*> kHealth[] = {
    {"stress", &Digimon::stress},           {"boost", &Digimon::boost},
    {"protein_bites", &Digimon::protein_bites}, {"protein_on_floor", &Digimon::protein_on_floor},
    {"food_age", &Digimon::food_age},       {"since_dirty", &Digimon::since_dirty},
    {"untreated", &Digimon::untreated},     {"starving", &Digimon::starving},
    {"dying", &Digimon::dying},             {"petting", &Digimon::petting}};

// Who it lives with (cages.hpp), under the names of the struct.
constexpr std::pair<const char*, uint32_t Digimon::*> kCompany[] = {
    {"crowded", &Digimon::crowded}, {"cramped", &Digimon::cramped}, {"lonely", &Digimon::lonely},
    {"company", &Digimon::company}, {"exposed", &Digimon::exposed}};

// A file edited outside the game: the Waiting Room is always on the plot, and nobody lives, nor is a waste, in a cage that
// is not.
void settle(Farm& f) {
    const auto room = std::find_if(f.facilities.begin(), f.facilities.end(),
                                   [](const Facility& c) { return c.id == kWaitingRoom; });
    if (room == f.facilities.end()) f.facilities.insert(f.facilities.begin(), Facility{std::string(kWaitingRoom)});
    else room->placed = true;
    const auto stands = [&](const std::string& id) {
        return std::any_of(f.facilities.begin(), f.facilities.end(),
                           [&](const Facility& c) { return c.placed && c.id == id; });
    };
    for (Digimon& d : f.digimon)
        if (!stands(d.home)) d.home = kWaitingRoom;
    for (Waste& w : f.waste)
        if (!stands(w.cage)) w.cage = kWaitingRoom;
}

}  // namespace

std::string hex16(uint64_t v) {
    static const char* const digits = "0123456789abcdef";
    std::string out(16, '0');
    for (int i = 15; i >= 0; i--, v >>= 4) out[size_t(i)] = digits[v & 0xF];
    return out;
}

uint64_t from_hex16(const std::string& s) {  // the schema has checked 16 lower-case hex digits
    uint64_t v = 0;
    for (const char c : s) v = v << 4 | uint64_t(c <= '9' ? c - '0' : c - 'a' + 10);
    return v;
}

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
        e.set("stage_clock", int64_t(d.stage_clock));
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
        json::Value affinity = json::Value::object();
        for (size_t k = 0; k < d.affinity.size(); k++) affinity.set(kAffinityIds[k], int64_t(d.affinity[k]));
        e.set("affinity", affinity);
        json::Value ap = json::Value::object();
        ap.set("heat", int64_t(d.heat));
        ap.set("cold", int64_t(d.cold));
        ap.set("thunder", int64_t(d.thunder));
        ap.set("light", int64_t(d.light));
        ap.set("darkness", int64_t(d.darkness));
        e.set("ap", ap);
        e.set("generation", int64_t(d.generation));
        e.set("care_mistakes", int64_t(d.care_mistakes));
        e.set("battles", int64_t(d.battles));
        e.set("wins", int64_t(d.wins));
        e.set("bond", int64_t(d.bond));
        e.set("fatigue", int64_t(d.fatigue));
        for (const auto& [key, field] : kHealth) e.set(key, int64_t(d.*field));
        e.set("deadline_extended", d.deadline_extended);
        e.set("deadline_override", int64_t(d.deadline_override));
        e.set("hatch_at", int64_t(d.hatch_at));
        json::Value sp = json::Value::array();
        for (const uint32_t n : d.sp) sp.push(int64_t(n));
        e.set("sp", sp);
        e.set("nature", int64_t(d.nature));
        json::Value legacy = json::Value::array();
        for (const uint32_t n : d.legacy) legacy.push(int64_t(n));
        e.set("legacy", legacy);
        e.set("legacy_sp", int64_t(d.legacy_sp));
        e.set("fierce", int64_t(d.fierce));
        e.set("gentle", int64_t(d.gentle));
        e.set("resting", d.resting);
        e.set("home", d.home);
        e.set("plan", d.plan);
        for (const auto& [key, field] : kCompany) e.set(key, int64_t(d.*field));
        digimon.push(e);
    }
    json::Value waste = json::Value::array();
    for (const Waste& w : f.waste) {
        json::Value e = json::Value::object();
        e.set("digimon", int64_t(w.digimon));
        e.set("species", w.species);
        e.set("minutes", int64_t(w.minutes));
        e.set("cage", w.cage);
        waste.push(e);
    }
    json::Value out = json::Value::object();
    out.set("clock", clock);
    out.set("money", int64_t(f.money));
    out.set("stock", stock);
    out.set("digimon", digimon);
    out.set("waste", waste);
    json::Value facilities = json::Value::array();
    for (const Facility& c : f.facilities) {
        json::Value e = json::Value::object();
        e.set("id", c.id);
        e.set("level", int64_t(c.level));
        e.set("placed", c.placed);
        facilities.push(e);
    }
    out.set("facilities", facilities);
    json::Value routine = json::Value::object();
    routine.set("feeder", int64_t(f.routine.feeder));
    routine.set("cleaner", int64_t(f.routine.cleaner));
    routine.set("trainer", int64_t(f.routine.trainer));
    json::Value off = json::Value::array();
    for (size_t k = 0; k < std::size(kMachineIds); k++)
        if (f.routine.off[k]) off.push(std::string(kMachineIds[k]));
    routine.set("off", off);
    out.set("routine", routine);
    out.set("rank", int64_t(f.rank));
    out.set("classification", int64_t(f.classification));
    out.set("rng", hex16(f.rng));
    if (f.early_check_day) out.set("early_check_day", int64_t(*f.early_check_day));
    json::Value seen = json::Value::array();
    for (const std::string& id : f.guide.seen) seen.push(id);
    json::Value paths = json::Value::array();
    for (const auto& [from, to] : f.guide.paths) {
        json::Value e = json::Value::object();
        e.set("from", from);
        e.set("to", to);
        paths.push(e);
    }
    json::Value guide = json::Value::object();
    guide.set("seen", seen);
    guide.set("paths", paths);
    guide.set("prizes", int64_t(f.guide.prizes));
    out.set("guide", guide);
    json::Value titles = json::Value::array();
    for (const TitleWin& t : f.titles_won) {
        json::Value e = json::Value::object();
        e.set("id", t.id);
        e.set("year", int64_t(t.year));
        titles.push(e);
    }
    out.set("titles_won", titles);
    json::Value items = json::Value::array();
    for (const auto& [id, count] : f.items) {
        json::Value e = json::Value::object();
        e.set("id", id);
        e.set("count", int64_t(count));
        items.push(e);
    }
    out.set("items", items);
    json::Value kit = json::Value::array();
    for (const std::string& id : f.kit) kit.push(id);
    out.set("kit", kit);
    json::Value letters = json::Value::array();
    for (const Letter& l : f.mail.letters) {
        json::Value e = json::Value::object();
        e.set("record", int64_t(l.record));
        e.set("minutes", int64_t(l.minutes));
        e.set("read", l.read);
        if (l.digimon >= 0) e.set("digimon", int64_t(l.digimon));
        if (l.price) e.set("price", int64_t(l.price));
        if (!l.challenge.empty()) {
            e.set("challenge", l.challenge);
            e.set("field", int64_t(l.field));
        }
        if (!l.species.empty()) e.set("species", l.species);
        letters.push(e);
    }
    json::Value told = json::Value::array();
    for (const uint32_t r : f.mail.told) told.push(int64_t(r));
    json::Value mail = json::Value::object();
    mail.set("letters", letters);
    mail.set("told", told);
    mail.set("tip", int64_t(f.mail.tip));
    if (f.mail.day) mail.set("day", int64_t(*f.mail.day));
    if (f.mail.title_day) mail.set("title_day", int64_t(*f.mail.title_day));
    out.set("mail", mail);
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
        d.stage_clock = u(e, "stage_clock");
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
        const json::Value& affinity = *e.find("affinity");
        for (size_t k = 0; k < d.affinity.size(); k++)
            d.affinity[k] = int32_t(affinity.find(kAffinityIds[k])->as_int());
        const json::Value& ap = *e.find("ap");
        d.heat = int32_t(ap.find("heat")->as_int());
        d.cold = int32_t(ap.find("cold")->as_int());
        d.thunder = int32_t(ap.find("thunder")->as_int());
        d.light = int32_t(ap.find("light")->as_int());
        d.darkness = int32_t(ap.find("darkness")->as_int());
        d.generation = u(e, "generation");
        d.care_mistakes = u(e, "care_mistakes");
        d.battles = u(e, "battles");
        d.wins = u(e, "wins");
        d.bond = u(e, "bond");
        d.fatigue = u(e, "fatigue");
        for (const auto& [key, field] : kHealth) d.*field = u(e, key);
        d.deadline_extended = b(e, "deadline_extended");
        d.deadline_override = u(e, "deadline_override");
        d.hatch_at = u(e, "hatch_at");
        const auto& legacy = e.find("legacy")->items();
        for (size_t k = 0; k < d.legacy.size(); k++) d.legacy[k] = uint32_t(legacy[k].as_int());
        d.legacy_sp = u(e, "legacy_sp");
        d.fierce = u(e, "fierce");
        d.gentle = u(e, "gentle");
        const auto& sp = e.find("sp")->items();
        for (size_t k = 0; k < d.sp.size() && k < sp.size(); k++) d.sp[k] = uint32_t(sp[k].as_int());
        d.nature = u(e, "nature");
        d.resting = b(e, "resting");
        d.home = e.find("home")->as_string();
        d.plan = e.find("plan")->as_string();
        for (const auto& [key, field] : kCompany) d.*field = u(e, key);
        apply_species(d, table);
        f.digimon.push_back(std::move(d));
    }
    for (const json::Value& e : v.find("waste")->items()) {
        const uint32_t owner = u(e, "digimon");
        if (owner >= f.digimon.size()) {
            error = "farm: a waste of Digimon " + std::to_string(owner) + ", which does not exist";
            return std::nullopt;
        }
        f.waste.push_back(Waste{int32_t(owner), table.resolve(e.find("species")->as_string()), u(e, "minutes"),
                                e.find("cage")->as_string()});
    }
    for (const json::Value& e : v.find("facilities")->items())
        f.facilities.push_back(Facility{e.find("id")->as_string(), u(e, "level"), b(e, "placed")});
    settle(f);
    f.routine = Routine{u(*v.find("routine"), "feeder"), u(*v.find("routine"), "cleaner"),
                        u(*v.find("routine"), "trainer"), {}};
    for (const json::Value& id : v.find("routine")->find("off")->items())
        for (size_t k = 0; k < std::size(kMachineIds); k++)
            if (id.as_string() == kMachineIds[k]) f.routine.off[k] = true;
    f.rank = u(v, "rank");
    f.classification = u(v, "classification");
    f.rng = from_hex16(v.find("rng")->as_string());
    if (const json::Value* day = v.find("early_check_day")) f.early_check_day = uint32_t(day->as_int());
    const json::Value& guide = *v.find("guide");
    for (const json::Value& id : guide.find("seen")->items()) f.guide.seen.push_back(table.resolve(id.as_string()));
    for (const json::Value& e : guide.find("paths")->items())
        f.guide.paths.emplace_back(table.resolve(e.find("from")->as_string()),
                                   table.resolve(e.find("to")->as_string()));
    f.guide.prizes = u(guide, "prizes");
    for (const json::Value& e : v.find("titles_won")->items())
        f.titles_won.push_back(TitleWin{e.find("id")->as_string(), u(e, "year")});
    for (const json::Value& e : v.find("items")->items())
        if (const uint32_t count = u(e, "count")) f.items[e.find("id")->as_string()] = count;
    for (const json::Value& id : v.find("kit")->items())  // an id repeated in the file is dropped
        if (std::find(f.kit.begin(), f.kit.end(), id.as_string()) == f.kit.end()) f.kit.push_back(id.as_string());
    const json::Value& mail = *v.find("mail");
    for (const json::Value& e : mail.find("letters")->items()) {
        Letter l;
        l.record = u(e, "record");
        l.minutes = u(e, "minutes");
        l.read = b(e, "read");
        if (const json::Value* i = e.find("digimon")) l.digimon = int32_t(i->as_int());
        if (const json::Value* p = e.find("price")) l.price = uint32_t(p->as_int());
        if (const json::Value* c = e.find("challenge")) l.challenge = c->as_string();
        if (const json::Value* c = e.find("field")) l.field = uint32_t(c->as_int());
        if (const json::Value* s = e.find("species")) l.species = table.resolve(s->as_string());
        if (l.digimon >= 0 && size_t(l.digimon) >= f.digimon.size()) continue;  // an offer for nobody
        f.mail.letters.push_back(std::move(l));
    }
    for (const json::Value& r : mail.find("told")->items()) f.mail.told.push_back(uint32_t(r.as_int()));
    f.mail.tip = u(mail, "tip");
    if (const json::Value* day = mail.find("day")) f.mail.day = uint32_t(day->as_int());
    if (const json::Value* day = mail.find("title_day")) f.mail.title_day = uint32_t(day->as_int());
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
