// The save: checksum, migration and the load table (docs/desenho-remake-especies-save.md, "Save v1").
#include <array>
#include <cstdio>
#include <functional>
#include <string>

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
    CHECK(r.status == SaveStatus::Ok && r.version == 2 && r.farm && *r.farm == slice_farm());
    const json::Value v = parsed(good_main());
    CHECK(v.find("version")->as_int() == 2 && v.find("data_version")->as_int() == 1 &&
          v.find("saved_at")->as_string() == kMainAt && v.find("checksum")->type() == json::Value::Type::Int);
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

void test_broken_main() {
    const LoadPlan p = plan(std::string("{\"version\": 1, "), good_backup());
    CHECK(restored(p) && p.keep_main && !p.keep_backup && !p.error.empty());
    const std::string stage = edited(good_main(), [](json::Value& v) { set_digimon_field(v, "stage", "x"); });
    CHECK(restored(plan(stage, good_backup())));
    const std::string newer = sealed(good_main(), [](json::Value& v) { v.set("version", int64_t(3)); });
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
    test_edited_outside();
    test_migration();
    test_v1_to_v2();
    test_broken_main();
    test_both_broken_and_none();
    test_unknown_species_kept();
    if (failures) std::fprintf(stderr, "%d check(s) failed\n", failures);
    else std::printf("save: all checks passed\n");
    return failures ? 1 : 0;
}
