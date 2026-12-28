// The save: checksum, migration and the load table (docs/desenho-remake-especies-save.md, "Save v1").
#include <algorithm>
#include <array>
#include <cstdio>
#include <functional>
#include <string>

#include "farm_json.hpp"
#include "growth_data.hpp"
#include "growth_fixture.hpp"
#include "save.hpp"
#include "species_fixture.hpp"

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

const char* kMainAt = "2026-12-23T10:00:00";
const char* kBackupAt = "2026-12-22T09:00:00";

std::string good_main() { return write_save(slice_farm(), 1, kMainAt); }

// A save of version 1 as the game wrote it before this version (Review Focus 1): the Botamon eating, food on the
// floor and a waste.
const char* kV1Farm = R"({"clock": {"minutes": 700, "year": 0, "days": 0}, "money": 10000,
    "stock": {"food": 48, "protein": 10, "bandages": 10, "medicine": 10},
    "digimon": [{"species": "botamon", "stage": 1, "satiety": 4, "hunger_clock": 103, "next_hunger": 360,
                 "since_waste": 2, "food_on_floor": 6, "eating": true, "meal_timer": 3, "hp": 320, "tp": 11,
                 "max_hp": 320, "max_tp": 11, "attack": 10, "defense": 11, "wisdom": 11, "speed": 11,
                 "injured": false, "sick": false, "near_death": false}],
    "waste": [{"digimon": 0, "species": "botamon", "minutes": 690}]})";

std::string v1_save() {
    json::Value save = json::Value::object();
    save.set("version", int64_t(1));
    save.set("data_version", int64_t(1));
    save.set("saved_at", std::string(kMainAt));
    save.set("farm", *json::parse(kV1Farm));
    const auto sum = int64_t(json::crc32(json::write_canonical(save)));
    save.set("checksum", sum);
    return json::write(save);
}

// The farm of kV1Farm, written by hand as this version holds it.
Farm v1_farm_by_hand() {
    Farm f = slice_farm();
    f.clock.minutes = 700;
    f.stock.food = 48;
    Digimon& d = f.digimon[0];
    d.stage_clock = 103, d.since_waste = 2, d.food_on_floor = 6, d.eating = true, d.meal_timer = 3;
    f.waste = {Waste{0, "botamon", 690}};
    return f;
}

// A save of version 2 as the game wrote it before this version (Review Focus 1 of the battle plan): a Rookie with
// fatigue 37 near its deadline, food on the floor, the new game's facilities, a waste. The same farm as this version
// holds it: bond for renown, the new game's SP and nature, not resting, no title won.
const std::string kRookieFields = R"("species": "numemon", "stage": 3, "satiety": 4, "stage_clock": 11500,
    "next_hunger": 11800, "since_waste": 10, "food_on_floor": 4, "eating": false, "meal_timer": 0, "hp": 500,
    "tp": 30, "max_hp": 500, "max_tp": 30, "attack": 40, "defense": 30, "wisdom": 30, "speed": 30, "injured": false,
    "sick": false, "near_death": false,
    "affinity": {"virus": 0, "vaccine": 0, "data": 0, "dragon": 0, "beast": 0, "aquatic": 0, "bird": 0, "machine": 0,
                 "holy": 5, "insect_plant": 0, "dark": -2},
    "ap": {"heat": 20, "cold": 11, "thunder": 10, "light": 10, "darkness": 10}, "generation": 1, "care_mistakes": 2,
    "battles": 3, "wins": 1, "renown": 10, "deadline_extended": false, "deadline_override": 0, "hatch_at": 0)";
const std::string kFarmFields = R"("clock": {"minutes": 1200, "year": 0, "days": 0}, "money": 8000,
    "stock": {"food": 40, "protein": 10, "bandages": 10, "medicine": 10},
    "waste": [{"digimon": 0, "species": "numemon", "minutes": 1190}],
    "facilities": [{"id": "mini_ice", "level": 0}, {"id": "empty_lot", "level": 1}], "rank": 0,
    "rng": "00000000000004d2", "early_check_day": 0, "guide": {"seen": ["botamon", "numemon"], "paths": []})";
const std::string kV2Rookie = "{" + kFarmFields + ", \"digimon\": [{" + kRookieFields + ", \"fatigue\": 37}]}";
// the health's fields, at 0 for a farm of before them
const std::string kHealthFields = R"(, "stress": 0, "boost": 0, "protein_bites": 0, "protein_on_floor": 0,
    "food_age": 0, "since_dirty": 0, "untreated": 0, "starving": 0, "dying": 0, "petting": 0)";
std::string with_bond(std::string fields) {  // v7 calls the renown the bond
    return fields.replace(fields.find("renown"), 6, "bond");
}
// v8 (docs/desenho-remake-fazenda.md, "Dados e save") and v9 (nobody has a legacy): the Mini Ice was the Waiting Room; homes, cages, counters.
std::string with_cages(std::string farm) {
    for (const auto& [from, to] : {std::pair<std::string, std::string>{"mini_ice\", \"level\": 0", "waiting_room\", \"level\": 0, \"placed\": true"},
                                   {"empty_lot\", \"level\": 1", "empty_lot\", \"level\": 1, \"placed\": true"},
                                   {"\"minutes\": 1190", "\"minutes\": 1190, \"cage\": \"waiting_room\""},
                                   {"\"petting\": 0", "\"petting\": 0, \"home\": \"waiting_room\", \"crowded\": 0, \"cramped\": 0, "
                                                       "\"lonely\": 0, \"company\": 0, \"exposed\": 0, "
                                                       "\"legacy\": [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0], \"legacy_sp\": 0, \"fierce\": 0, \"gentle\": 0, \"plan\": \"\""}})
        farm.replace(farm.find(from), from.size(), to);
    farm.insert(1, "\"routine\": {\"feeder\": 0, \"cleaner\": 0, \"trainer\": 0, \"off\": []}, ");  // v11, v12, v13
    farm.replace(farm.find("\"paths\": []}"), 12, "\"paths\": [], \"prizes\": 0}");  // v14
    return farm;
}
const std::string kV7Rookie = "{" + kFarmFields + ", \"titles_won\": [], \"classification\": 0, \"items\": [{\"id\": \"shot_a\", \"count\": 20}, "
                              "{\"id\": \"memory_card_32\", \"count\": 1}, {\"id\": \"normal_meat\", \"count\": 10}], \"kit\": [\"shot_a\"], "
                              "\"mail\": {\"letters\": [], \"told\": [], \"tip\": 0}, \"digimon\": [{" +
                              with_bond(kRookieFields) +
                              ", \"fatigue\": 37, \"sp\": [0, 0], \"nature\": 3, \"resting\": false" + kHealthFields + "}]}";

std::string v2_save() {
    json::Value save = json::Value::object();
    save.set("version", int64_t(2));
    save.set("data_version", int64_t(1));
    save.set("saved_at", std::string(kMainAt));
    save.set("farm", *json::parse(kV2Rookie));
    const auto sum = int64_t(json::crc32(json::write_canonical(save)));
    save.set("checksum", sum);
    return json::write(save);
}

Farm backup_farm() {
    Farm f = slice_farm();
    f.money = 9000;  // tells the backup's farm from the main save's
    return f;
}
std::string good_backup() { return write_save(backup_farm(), 1, kBackupAt); }

json::Value parsed(const std::string& text) {
    auto v = json::parse(text);
    if (!v) std::abort();
    return *v;
}

// The save with `change` applied, the checksum left as it was (an edit outside the game).
std::string edited(const std::string& text, const std::function<void(json::Value&)>& change) {
    json::Value v = parsed(text);
    change(v);
    return json::write(v);
}

// The same, with the checksum made right for the new content.
std::string sealed(const std::string& text, const std::function<void(json::Value&)>& change) {
    json::Value v = parsed(text);
    change(v);
    v.erase("checksum");
    const auto sum = int64_t(json::crc32(json::write_canonical(v)));
    v.set("checksum", sum);
    return json::write(v);
}

void set_digimon_field(json::Value& save, const char* key, json::Value value) {
    json::Value farm = *save.find("farm");
    json::Value list = json::Value::array();
    json::Value d = farm.find("digimon")->items()[0];
    d.set(key, std::move(value));
    list.push(d);
    farm.set("digimon", list);
    save.set("farm", farm);
}

json::Value reversed(const json::Value& v) {
    if (v.type() == json::Value::Type::Array) {
        json::Value out = json::Value::array();
        for (const auto& item : v.items()) out.push(reversed(item));
        return out;
    }
    if (v.type() != json::Value::Type::Object) return v;
    json::Value out = json::Value::object();
    for (auto it = v.members().rbegin(); it != v.members().rend(); ++it) out.set(it->first, reversed(it->second));
    return out;
}

LoadPlan plan(std::optional<std::string> main, std::optional<std::string> backup,
              const Migrations& chain = migrations()) {
    std::optional<std::string_view> m, b;
    if (main) m = *main;
    if (backup) b = *backup;
    return plan_load(m, b, botamon_table(), chain);
}

bool restored(const LoadPlan& p) {
    return p.outcome == LoadOutcome::RestoredBackup && p.farm == backup_farm() && p.saved_at == kBackupAt;
}

void test_good_main() {
    const LoadPlan p = plan(good_main(), good_backup());
    CHECK(p.outcome == LoadOutcome::Loaded && p.farm == slice_farm() && p.saved_at == kMainAt);
    CHECK(!p.keep_main && !p.keep_backup && !p.copy_before_migration);
    const SaveRead r = read_save(good_main(), botamon_table());
    CHECK(r.status == SaveStatus::Ok && r.version == kSaveVersion && r.farm && *r.farm == slice_farm());
    const json::Value v = parsed(good_main());
    CHECK(v.find("version")->as_int() == kSaveVersion && v.find("data_version")->as_int() == 1 &&
          v.find("saved_at")->as_string() == kMainAt && v.find("checksum")->type() == json::Value::Type::Int);
}

// The last battle rides beside the farm: whatever it is, the farm is read (record.hpp reads it).
void test_last_battle_beside_the_farm() {
    json::Value battle = json::Value::object();
    battle.set("offer", "title_0");
    const std::string text = write_save(slice_farm(), 1, kMainAt, &battle);
    const LoadPlan p = plan(text, good_backup());
    CHECK(p.outcome == LoadOutcome::Loaded && p.farm == slice_farm() && p.last_battle && *p.last_battle == battle);
    CHECK(!plan(good_main(), good_backup()).last_battle);
    CHECK(plan(std::string("{"), text).last_battle);  // the backup's, with its farm
    const LoadPlan odd = plan(edited(text, [](json::Value& v) { v.set("last_battle", int64_t(3)); }), good_backup());
    CHECK(odd.outcome == LoadOutcome::LoadedEdited && odd.farm == slice_farm());
    const LoadPlan old = plan(edited(good_main(), [](json::Value& v) { v.set("version", int64_t(14)); }), good_backup());
    CHECK(old.outcome == LoadOutcome::Migrated && old.farm == slice_farm() && !old.last_battle);
}

void test_edited_outside() {
    const std::string hand = edited(good_main(), [](json::Value& v) { set_digimon_field(v, "satiety", int64_t(2)); });
    const LoadPlan p = plan(hand, good_backup());
    CHECK(p.outcome == LoadOutcome::LoadedEdited && p.farm.digimon[0].satiety == 2 && !p.keep_main);
    const std::string reordered = json::write_canonical(reversed(parsed(good_main())));
    CHECK(reordered != good_main());
    CHECK(plan(reordered, good_backup()).outcome == LoadOutcome::Loaded);
}

void test_migration() {
    const std::string v0 = sealed(v1_save(), [](json::Value& v) {
        v.set("version", int64_t(0));
        json::Value farm = *v.find("farm");
        v.erase("farm");
        v.set("fazenda", farm);
    });
    Migrations chain = migrations();
    chain[0] = [](json::Value& v, std::string&) {
        json::Value farm = *v.find("fazenda");
        v.erase("fazenda");
        v.set("farm", farm);
        return true;
    };
    const LoadPlan p = plan(v0, good_backup(), chain);
    CHECK(p.outcome == LoadOutcome::Migrated && p.copy_before_migration == 0);
    CHECK(!p.keep_main);
    const LoadPlan real = plan(v0, good_backup());
    CHECK(restored(real) && real.keep_main && !real.error.empty());
    Migrations failing = migrations();
    failing[0] = [](json::Value&, std::string& error) {
        error = "cannot";
        return false;
    };
    CHECK(restored(plan(v0, good_backup(), failing)));
}

void test_v1_to_v2() {
    const SaveRead r = read_save(v1_save(), botamon_table());
    if (!r.farm) std::fprintf(stderr, "%s\n", r.error.c_str());
    CHECK(r.status == SaveStatus::Migrated && r.version == 1 && r.farm.has_value());
    const LoadPlan p = plan(v1_save(), good_backup());
    CHECK(p.outcome == LoadOutcome::Migrated && p.copy_before_migration == 1 && !p.keep_main);
    if (!r.farm) return;
    Farm migrated = *r.farm;
    const Digimon& d = migrated.digimon[0];
    // hunger_clock is stage_clock; the new fields start at 0 (no clamp into the species' ranges)
    CHECK(d.stage_clock == 103 && d.eating && d.food_on_floor == 6 && migrated.waste.size() == 1);
    CHECK((d.affinity == std::array<int32_t, 11>{}) && d.heat == 0 && d.generation == 0 && d.deadline_override == 0 &&
          !d.deadline_extended && d.hatch_at == 0);
    CHECK(migrated.facilities == slice_farm().facilities && migrated.rank == 0 && migrated.rng == slice_farm().rng);
    CHECK(!migrated.early_check_day && migrated.guide.seen == std::vector<std::string>{"botamon"} &&
          migrated.guide.paths.empty());
    CHECK(d.fatigue == 0 && d.stress == 0 && d.nature == 3 && !d.resting && migrated.titles_won.empty());  // and on to v3
    // the same care, minute by minute, as the farm written by hand in this version
    Farm by_hand = v1_farm_by_hand();
    const auto events_migrated = migrated.step(600);
    const auto events_by_hand = by_hand.step(600);
    CHECK(events_migrated == events_by_hand && !events_migrated.empty());
    const Digimon& a = migrated.digimon[0];
    const Digimon& b = by_hand.digimon[0];
    CHECK(a.satiety == b.satiety && a.stage_clock == b.stage_clock && a.next_hunger == b.next_hunger &&
          a.since_waste == b.since_waste && a.food_on_floor == b.food_on_floor && a.eating == b.eating &&
          a.meal_timer == b.meal_timer && a.hp == b.hp);
    CHECK(migrated.waste == by_hand.waste && migrated.stock == by_hand.stock && migrated.clock == by_hand.clock);
    // two Digimon of the same species are seen once
    const std::string two = sealed(v1_save(), [](json::Value& v) {
        json::Value farm = *v.find("farm");
        json::Value list = *farm.find("digimon");
        list.push(farm.find("digimon")->items()[0]);
        farm.set("digimon", list);
        v.set("farm", farm);
    });
    const SaveRead r2 = read_save(two, botamon_table());
    CHECK(r2.farm && r2.farm->digimon.size() == 2 && r2.farm->guide.seen == std::vector<std::string>{"botamon"});
}

void test_v2_to_v3() {
    std::string error;
    const auto table = SpeciesTable::load(growth_species_layer(), error);
    if (!table) std::fprintf(stderr, "%s\n", error.c_str());
    if (!table) return;
    const SaveRead r = read_save(v2_save(), *table);
    if (!r.farm) std::fprintf(stderr, "%s\n", r.error.c_str());
    CHECK(r.status == SaveStatus::Migrated && r.version == 2 && r.farm.has_value());
    const auto by_hand = farm_from_json(*json::parse(with_cages(kV7Rookie)), *table, error);
    if (!by_hand) std::fprintf(stderr, "%s\n", error.c_str());
    CHECK(by_hand.has_value());
    if (!r.farm || !by_hand) return;
    Farm migrated = *r.farm, hand = *by_hand;
    CHECK(migrated.digimon[0].fatigue == 37 && migrated.digimon[0].bond == 10 && migrated.digimon[0].stress == 0 && migrated.digimon[0].nature == 3 &&
          (migrated.digimon[0].sp == std::array<uint32_t, 2>{0, 0}) && !migrated.digimon[0].resting &&
          migrated.titles_won.empty());
    CHECK(migrated == hand);  // every other field as it was
    // the same 600 minutes over the night and the deadline
    const auto g = GrowthData::load(kGrowthEvolutions, R"({"layer": "remake", "format": 2, "evolutions": []})",
                                    kGrowthFacilities, growth_rules(), *table, error);
    if (!g) std::fprintf(stderr, "%s\n", error.c_str());
    if (!g) return;
    const auto a = migrated.step(600, &*g), b = hand.step(600, &*g);
    CHECK(a == b && !a.empty() && migrated == hand);
    const auto lost = std::count_if(a.begin(), a.end(), [](const Event& e) { return e.kind == EventKind::Lost; });
    // lost at 20:41, hatched at 07:00: the baby keeps the nature
    CHECK(lost == 1 && migrated.digimon[0].stage == 1 && migrated.digimon[0].nature == 3);
    // through the load table: the copy before the migration is of version 2
    const LoadPlan p = plan_load(std::string_view(v2_save()), std::nullopt, *table);
    CHECK(p.outcome == LoadOutcome::Migrated && p.copy_before_migration == 2 && p.farm == *r.farm);
}

// v3 -> v4 (docs/desenho-remake-campeonato.md, "Save v4"): the classification, 1 for a farm already at rank 4 or past.
std::string v3_with_rank(int64_t rank) {
    return sealed(good_main(), [rank](json::Value& v) {
        v.set("version", int64_t(3));
        json::Value farm = *v.find("farm");
        farm.erase("classification");
        farm.set("rank", rank);
        v.set("farm", farm);
    });
}
void test_v3_to_v4() {
    const SaveRead five = read_save(v3_with_rank(5), botamon_table());
    if (!five.farm) std::fprintf(stderr, "%s\n", five.error.c_str());
    CHECK(five.status == SaveStatus::Migrated && five.version == 3 && five.farm && five.farm->classification == 1 &&
          five.farm->rank == 5);
    const SaveRead four = read_save(v3_with_rank(4), botamon_table());
    CHECK(four.farm && four.farm->classification == 1);
    const SaveRead three = read_save(v3_with_rank(3), botamon_table());
    CHECK(three.status == SaveStatus::Migrated && three.farm && three.farm->classification == 0);
    // a v4 with a classification past 3 is a broken save
    const std::string past = sealed(good_main(), [](json::Value& v) {
        json::Value farm = *v.find("farm");
        farm.set("classification", int64_t(4));
        v.set("farm", farm);
    });
    CHECK(read_save(past, botamon_table()).status == SaveStatus::Invalid);
}

// v4 -> v5 (docs/desenho-remake-loja.md, "Save"): the new game's items and kit.
void test_v4_to_v5() {
    const std::string v4 = sealed(good_main(), [](json::Value& v) {
        v.set("version", int64_t(4));
        json::Value farm = *v.find("farm");
        farm.erase("items");
        farm.erase("kit");
        v.set("farm", farm);
    });
    const LoadPlan p = plan_load(std::string_view(v4), std::nullopt, botamon_table());
    CHECK(p.outcome == LoadOutcome::Migrated && p.copy_before_migration == 4);
    CHECK(p.farm.items == (std::map<std::string, uint32_t>{{"shot_a", 20}, {"memory_card_32", 1}, {"normal_meat", 10}}));
    CHECK(p.farm.kit == std::vector<std::string>{"shot_a"});
    CHECK(kSaveVersion == 15);
}

// v6 -> v7 (docs/desenho-remake-cuidado-completo.md, "Dados e save"): the renown is the bond, the stress the fatigue.
void test_v6_to_v7() {
    const std::string v6 = sealed(good_main(), [](json::Value& v) {
        v.set("version", int64_t(6));
        json::Value farm = *v.find("farm");
        json::Value d = farm.find("digimon")->items()[0];
        for (const char* key : {"bond", "fatigue", "stress", "boost", "protein_bites", "protein_on_floor", "food_age",
                                "since_dirty", "untreated", "starving", "dying", "petting"})
            d.erase(key);
        d.set("renown", int64_t(7));
        d.set("stress", int64_t(40));
        json::Value list = json::Value::array();
        list.push(d);
        farm.set("digimon", list);
        v.set("farm", farm);
    });
    const LoadPlan p = plan(v6, good_backup());
    CHECK(p.outcome == LoadOutcome::Migrated && p.copy_before_migration == 6 && !p.keep_main);
    Farm expected = slice_farm();
    expected.digimon[0].bond = 7;
    expected.digimon[0].fatigue = 40;
    CHECK(p.farm == expected && p.farm.digimon[0].stress == 0);  // and nothing else changed
}

// v10 -> v11 (docs/desenho-remake-rotina.md, "Onde"), and the machines through the file.
void test_v10_to_v11() {
    const std::string v10 = sealed(good_main(), [](json::Value& v) {
        v.set("version", int64_t(10));
        json::Value farm = *v.find("farm");
        farm.erase("routine");
        v.set("farm", farm);
    });
    const LoadPlan p = plan(v10, good_backup());
    CHECK(p.outcome == LoadOutcome::Migrated && p.copy_before_migration == 10 && p.farm == slice_farm());
    Farm kept = slice_farm();
    kept.routine = {3, 1};
    const LoadPlan again = plan(write_save(kept, 1, kMainAt), good_backup());
    CHECK(again.outcome == LoadOutcome::Loaded && again.farm == kept);
}

// v11 -> v12 (docs/desenho-remake-treinador.md, "Onde"), and a plan through the file.
void test_v11_to_v12() {
    const std::string v11 = sealed(good_main(), [](json::Value& v) {
        v.set("version", int64_t(11));
        json::Value farm = *v.find("farm");
        json::Value routine = *farm.find("routine");
        routine.erase("trainer");
        routine.erase("off");
        routine.set("feeder", int64_t(2));
        farm.set("routine", routine);
        json::Value d = farm.find("digimon")->items()[0];
        d.erase("plan");
        json::Value list = json::Value::array();
        list.push(d);
        farm.set("digimon", list);
        v.set("farm", farm);
    });
    const LoadPlan p = plan(v11, good_backup());
    Farm expected = slice_farm();
    expected.routine.feeder = 2;
    CHECK(p.outcome == LoadOutcome::Migrated && p.copy_before_migration == 11 && p.farm == expected);
    Farm kept = slice_farm();
    kept.routine = {3, 1, 2};
    kept.digimon[0].plan = "empty_lot";
    const LoadPlan again = plan(write_save(kept, 1, kMainAt), good_backup());
    CHECK(again.outcome == LoadOutcome::Loaded && again.farm == kept);
}

// v12 -> v13 (docs/desenho-remake-rotina.md, "Ligar e desligar"), and a machine turned off through the file.
void test_v12_to_v13() {
    const std::string v12 = sealed(good_main(), [](json::Value& v) {
        v.set("version", int64_t(12));
        json::Value farm = *v.find("farm");
        json::Value routine = *farm.find("routine");
        routine.erase("off");
        routine.set("cleaner", int64_t(2));
        farm.set("routine", routine);
        v.set("farm", farm);
    });
    const LoadPlan p = plan(v12, good_backup());
    Farm expected = slice_farm();
    expected.routine.cleaner = 2;
    CHECK(p.outcome == LoadOutcome::Migrated && p.copy_before_migration == 12 && p.farm == expected);
    Farm kept = slice_farm();
    kept.routine = {3, 1, 2, {true, false, true}};
    const LoadPlan again = plan(write_save(kept, 1, kMainAt), good_backup());
    CHECK(again.outcome == LoadOutcome::Loaded && again.farm == kept);
}

// v13 -> v14 (docs/desenho-remake-database.md, "Prêmios"), and the prizes taken through the file.
void test_v13_to_v14() {
    const std::string v13 = sealed(good_main(), [](json::Value& v) {
        v.set("version", int64_t(13));
        json::Value farm = *v.find("farm");
        json::Value guide = *farm.find("guide");
        guide.erase("prizes");
        farm.set("guide", guide);
        v.set("farm", farm);
    });
    const LoadPlan p = plan(v13, good_backup());
    CHECK(p.outcome == LoadOutcome::Migrated && p.copy_before_migration == 13 && p.farm == slice_farm());
    Farm kept = slice_farm();
    kept.guide.prizes = 4;
    const LoadPlan again = plan(write_save(kept, 1, kMainAt), good_backup());
    CHECK(again.outcome == LoadOutcome::Loaded && again.farm == kept);
}

// v9 -> v10 (docs/desenho-remake-personalidade.md, "Save v10"), and a personality through the file.
void test_v9_to_v10() {
    const std::string v9 = sealed(good_main(), [](json::Value& v) {
        v.set("version", int64_t(9));
        json::Value farm = *v.find("farm");
        json::Value d = farm.find("digimon")->items()[0];
        d.erase("fierce");
        d.erase("gentle");
        json::Value list = json::Value::array();
        list.push(d);
        farm.set("digimon", list);
        v.set("farm", farm);
    });
    const LoadPlan p = plan(v9, good_backup());
    CHECK(p.outcome == LoadOutcome::Migrated && p.copy_before_migration == 9 && p.farm == slice_farm());
    Farm moody = slice_farm();
    moody.digimon[0].fierce = 100;
    moody.digimon[0].gentle = 41;
    const LoadPlan again = plan(write_save(moody, 1, kMainAt), good_backup());
    CHECK(again.outcome == LoadOutcome::Loaded && again.farm == moody);
}

// v8 -> v9 (docs/desenho-remake-heranca.md, "Save v9"), and an egg's legacy through the file.
void test_v8_to_v9() {
    const std::string v8 = sealed(good_main(), [](json::Value& v) {
        v.set("version", int64_t(8));
        json::Value farm = *v.find("farm");
        json::Value d = farm.find("digimon")->items()[0];
        d.erase("legacy");
        d.erase("legacy_sp");
        json::Value list = json::Value::array();
        list.push(d);
        farm.set("digimon", list);
        v.set("farm", farm);
    });
    const LoadPlan p = plan(v8, good_backup());
    CHECK(p.outcome == LoadOutcome::Migrated && p.copy_before_migration == 8 && p.farm == slice_farm());
    Farm left = slice_farm();
    left.digimon[0].legacy = {250, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10};
    left.digimon[0].legacy_sp = 29;
    const LoadPlan again = plan(write_save(left, 1, kMainAt), good_backup());
    CHECK(again.outcome == LoadOutcome::Loaded && again.farm == left);
}

// v7 -> v8 (docs/desenho-remake-fazenda.md, "Dados e save"): two in the field, one resting, a waste; the Mini Ice was the
// Waiting Room and the Mini Mountain its lid.
void test_v7_to_v8() {
    Farm before = slice_farm();
    before.digimon.push_back(before.digimon[0]);
    before.digimon[1].resting = true;
    before.waste = {Waste{1, "botamon", 500}};
    const std::string v7 = sealed(write_save(before, 1, kMainAt), [](json::Value& v) {
        v.set("version", int64_t(7));
        json::Value farm = *v.find("farm");
        json::Value list = json::Value::array(), waste = json::Value::array(), cages = json::Value::array();
        for (json::Value d : farm.find("digimon")->items()) {
            for (const char* key : {"home", "crowded", "cramped", "lonely", "company", "exposed"}) d.erase(key);
            list.push(d);
        }
        for (json::Value w : farm.find("waste")->items()) {
            w.erase("cage");
            waste.push(w);
        }
        for (const char* id : {"mini_ice", "empty_lot", "playground", "mini_infirmary", "mini_mountain"}) {
            json::Value c = json::Value::object();
            c.set("id", std::string(id));
            c.set("level", int64_t(0));
            cages.push(c);
        }
        farm.set("digimon", list);
        farm.set("waste", waste);
        farm.set("facilities", cages);
        v.set("farm", farm);
    });
    const LoadPlan p = plan(v7, good_backup());
    CHECK(p.outcome == LoadOutcome::Migrated && p.copy_before_migration == 7 && !p.keep_main);
    CHECK(p.farm == before);
    CHECK(p.farm.digimon[1].home == "waiting_room" && p.farm.waste[0].cage == "waiting_room" &&
          p.farm.facilities.size() == 4 && p.farm.facilities[1].placed);
    // a home the farm does not have, and a farm without its Waiting Room (edited outside): both are put right
    const std::string odd = sealed(good_main(), [](json::Value& v) {
        set_digimon_field(v, "home", "volcano");
        json::Value farm = *v.find("farm");
        farm.set("facilities", json::Value::array());
        v.set("farm", farm);
    });
    const SaveRead r = read_save(odd, botamon_table());
    CHECK(r.farm && r.farm->digimon[0].home == "waiting_room" && r.farm->facilities.size() == 1 &&
          r.farm->facilities[0].id == "waiting_room" && r.farm->facilities[0].placed);
}

void test_items_and_kit() {
    Farm f = slice_farm();
    f.items = {{"normal_bomb", 3}, {"digianalyzer_o", 1}};
    f.kit = {"normal_bomb", "shot_a"};  // one used up stays
    const SaveRead r = read_save(write_save(f, 1, kMainAt), botamon_table());
    CHECK(r.status == SaveStatus::Ok && r.farm && *r.farm == f);
    const std::string twice = sealed(good_main(), [](json::Value& v) {
        json::Value farm = *v.find("farm");
        json::Value kit = json::Value::array();
        for (const char* id : {"shot_a", "normal_bomb", "shot_a"}) kit.push(std::string(id));
        farm.set("kit", kit);
        v.set("farm", farm);
    });
    const SaveRead t = read_save(twice, botamon_table());
    CHECK(t.farm && t.farm->kit == (std::vector<std::string>{"shot_a", "normal_bomb"}));
}

void test_v3_fields() {
    Farm f = slice_farm();
    f.digimon[0].sp = {11, 19};
    f.digimon[0].nature = 7;
    f.digimon[0].fatigue = 100;
    f.digimon[0].resting = true;
    f.titles_won = {{"title_8", 0}};
    const SaveRead r = read_save(write_save(f, 1, kMainAt), botamon_table());
    CHECK(r.status == SaveStatus::Ok && r.version == kSaveVersion && r.farm && *r.farm == f);
    const std::string sp30 = sealed(good_main(), [](json::Value& v) {
        json::Value sp = json::Value::array();
        sp.push(int64_t(0));
        sp.push(int64_t(30));
        set_digimon_field(v, "sp", sp);
    });
    const SaveRead bad = read_save(sp30, botamon_table());
    CHECK(bad.status == SaveStatus::Invalid && bad.error.find("sp") != std::string::npos);
    const std::string stress = sealed(good_main(), [](json::Value& v) { set_digimon_field(v, "stress", int64_t(101)); });
    CHECK(read_save(stress, botamon_table()).status == SaveStatus::Invalid);
    const std::string renown = sealed(good_main(), [](json::Value& v) { set_digimon_field(v, "renown", int64_t(1)); });
    CHECK(read_save(renown, botamon_table()).status == SaveStatus::Invalid);  // v7 has a bond instead
}

void test_broken_main() {
    const LoadPlan p = plan(std::string("{\"version\": 1, "), good_backup());
    CHECK(restored(p) && p.keep_main && !p.keep_backup && !p.error.empty());
    const std::string stage = edited(good_main(), [](json::Value& v) { set_digimon_field(v, "stage", "x"); });
    CHECK(restored(plan(stage, good_backup())));
    const std::string newer = sealed(good_main(), [](json::Value& v) { v.set("version", kSaveVersion + 1); });
    const LoadPlan n = plan(newer, good_backup());
    CHECK(restored(n) && n.keep_main);
    CHECK(read_save(newer, botamon_table()).status == SaveStatus::TooNew);
    const std::string text = good_main();
    CHECK(restored(plan(text.substr(0, text.size() / 2), good_backup())));
    CHECK(restored(plan(std::string(), good_backup())));
    const std::string huge = edited(good_main(), [](json::Value& v) {
        set_digimon_field(v, "satiety", int64_t(1000000000000));
    });
    CHECK(restored(plan(huge, good_backup())));
}

void test_both_broken_and_none() {
    const LoadPlan p = plan(std::string("nonsense"), std::string("{}"));
    CHECK(p.outcome == LoadOutcome::BothBroken && p.farm == slice_farm() && p.keep_main && p.keep_backup);
    CHECK(p.saved_at.empty() && !p.error.empty());
    const LoadPlan none = plan(std::nullopt, std::nullopt);
    CHECK(none.outcome == LoadOutcome::NewGame && none.farm == slice_farm() && !none.keep_main && !none.keep_backup);
    const LoadPlan only_backup = plan(std::nullopt, good_backup());
    CHECK(restored(only_backup) && !only_backup.keep_main);
    const LoadPlan broken_alone = plan(std::string("nonsense"), std::nullopt);
    CHECK(broken_alone.outcome == LoadOutcome::BothBroken && broken_alone.keep_main && !broken_alone.keep_backup);
}

void test_unknown_species_kept() {
    const std::string ghost = sealed(good_main(), [](json::Value& v) {
        set_digimon_field(v, "species", "ghostmon");
    });
    const LoadPlan p = plan(ghost, good_backup());
    CHECK(p.outcome == LoadOutcome::Loaded && p.farm.digimon[0].species == "ghostmon" &&
          p.farm.digimon[0].unknown_species && p.farm.digimon[0].care.max_satiety == 6);
    CHECK(write_save(p.farm, 1, kMainAt).find("ghostmon") != std::string::npos);
}

}  // namespace

int main() {
    test_good_main();
    test_last_battle_beside_the_farm();
    test_edited_outside();
    test_migration();
    test_v1_to_v2();
    test_v2_to_v3();
    test_v3_to_v4();
    test_v4_to_v5();
    test_v6_to_v7();
    test_v7_to_v8();
    test_v8_to_v9();
    test_v9_to_v10();
    test_v10_to_v11();
    test_v11_to_v12();
    test_v12_to_v13();
    test_v13_to_v14();
    test_items_and_kit();
    test_v3_fields();
    test_broken_main();
    test_both_broken_and_none();
    test_unknown_species_kept();
    if (failures) std::fprintf(stderr, "%d check(s) failed\n", failures);
    else std::printf("save: all checks passed\n");
    return failures ? 1 : 0;
}
