// The farm in JSON, the new game's farm and species applied on load (docs/plano-remake-especies-save.md, task 5).
#include <cstdio>
#include <string>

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

std::optional<SpeciesTable> table(const char* base, const char* data = nullptr) {
    std::string error;
    auto t = data ? SpeciesTable::load(base, R"({"layer": "remake", "format": 1, "species": []})", data, error)
                  : SpeciesTable::load(base, error);
    if (!t) std::fprintf(stderr, "table: %s\n", error.c_str());
    return t;
}

const char* kKoromonLayer = R"({"layer": "base", "format": 1, "species": [
    {"id": "botamon", "name": "BOTAMON", "sprite_base": "m007_botamon", "stage": 1, "care": {"max_satiety": 6}},
    {"id": "koromon", "name": "KOROMON", "sprite_base": "m106_koromon", "stage": 2, "care": {"max_satiety": 8}}]})";

// The farm of slice_farm() as JSON, with the first Digimon's species, stage and satiety changed.
json::Value with_digimon(const std::string& species, int64_t stage, int64_t satiety) {
    json::Value farm = farm_to_json(slice_farm());
    json::Value list = json::Value::array();
    json::Value d = farm.find("digimon")->items()[0];
    d.set("species", species);
    d.set("stage", stage);
    d.set("satiety", satiety);
    list.push(d);
    farm.set("digimon", list);
    return farm;
}

void test_new_game_equals_the_old_slice() {
    const Farm f = slice_farm();
    CHECK(f.clock.minutes == 520 && f.clock.year == 0 && f.clock.days == 0);
    CHECK(f.stock.food == 50 && f.stock.protein == 10 && f.stock.bandages == 10 && f.stock.medicine == 10);
    CHECK(f.money == 10000 && f.waste.empty() && f.digimon.size() == 1);
    if (f.digimon.size() != 1) return;
    const Digimon& d = f.digimon[0];
    CHECK(d.species == "botamon" && d.stage == 1 && d.satiety == 4 && d.care.max_satiety == 6);
    CHECK(d.hunger_clock == 13 && d.next_hunger == 360 && d.since_waste == 13);
    CHECK(d.food_on_floor == 0 && !d.eating && d.meal_timer == 0);
    CHECK(d.hp == 320 && d.max_hp == 320 && d.tp == 11 && d.max_tp == 11);
    CHECK(d.attack == 10 && d.defense == 11 && d.wisdom == 11 && d.speed == 11);
    CHECK(!d.injured && !d.sick && !d.near_death && !d.unknown_species);
}

void test_round_trip() {
    Farm f = slice_farm();
    f.feed(0);
    f.digimon[0].since_waste = 189;
    f.step(30);  // eating, and a waste on the floor
    CHECK(f.digimon[0].eating && f.waste.size() == 1);
    std::string error;
    const auto back = farm_from_json(farm_to_json(f), botamon_table(), error);
    if (!back) std::fprintf(stderr, "%s\n", error.c_str());
    CHECK(back && *back == f);
    const auto again = json::parse(json::write(farm_to_json(f)));
    CHECK(again && *again == farm_to_json(f));
}

void test_unknown_species() {
    const auto koromon = table(kKoromonLayer);
    if (!koromon) return;
    std::string error;
    const auto f = farm_from_json(with_digimon("ghostmon", 2, 5), *koromon, error);
    CHECK(f && f->digimon[0].unknown_species && f->digimon[0].care.max_satiety == 8 && f->digimon[0].satiety == 5);
    const auto full = farm_from_json(with_digimon("ghostmon", 2, 12), *koromon, error);
    CHECK(full && full->digimon[0].satiety == 8);
    const auto alone = farm_from_json(with_digimon("ghostmon", 5, 4), *koromon, error);
    CHECK(alone && alone->digimon[0].care == CareParams{} && alone->digimon[0].unknown_species);
    CHECK(f && farm_to_json(*f).find("digimon")->items()[0].find("species")->as_string() == "ghostmon");
    CHECK(f && farm_to_json(*f).find("digimon")->items()[0].find("care") == nullptr);
}

void test_alias() {
    const auto t = table(kBotamonLayer, R"({"format": 1, "data_version": 1,
        "aliases": [{"from": "oldmon", "to": "botamon"}]})");
    if (!t) return;
    std::string error;
    const auto f = farm_from_json(with_digimon("oldmon", 1, 4), *t, error);
    CHECK(f && f->digimon[0].species == "botamon" && !f->digimon[0].unknown_species);
    CHECK(f && farm_to_json(*f).find("digimon")->items()[0].find("species")->as_string() == "botamon");
}

void test_errors() {
    std::string error;
    json::Value farm = farm_to_json(slice_farm());
    json::Value waste = json::Value::array();
    json::Value w = json::Value::object();
    w.set("digimon", int64_t(3));
    w.set("species", "botamon");
    w.set("minutes", int64_t(600));
    waste.push(w);
    farm.set("waste", waste);
    CHECK(!farm_from_json(farm, botamon_table(), error) && !error.empty());
    error.clear();
    CHECK(!farm_from_json(with_digimon("botamon", 7, 4), botamon_table(), error) && !error.empty());
    error.clear();
    json::Value extra = farm_to_json(slice_farm());
    extra.set("cheat", true);
    CHECK(!farm_from_json(extra, botamon_table(), error) && error.find("cheat") != std::string::npos);
}

}  // namespace

int main() {
    test_new_game_equals_the_old_slice();
    test_round_trip();
    test_unknown_species();
    test_alias();
    test_errors();
    if (failures) std::fprintf(stderr, "%d check(s) failed\n", failures);
    else std::printf("farm json: all checks passed\n");
    return failures ? 1 : 0;
}
