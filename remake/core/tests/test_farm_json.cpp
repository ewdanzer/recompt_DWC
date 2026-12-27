// The farm in JSON, the new game's farm and species applied on load (docs/plano-remake-especies-save.md, task 5).
#include <array>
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
    {"id": "botamon", "name": "BOTAMON", "sprite_base": "m007_botamon", "stage": 1, "care": {"max_satiety": 6},
     "deadline": 1440, "size": 12,
     "stat_levels": {"hp": 1, "tp": 0, "attack": 0, "defense": 0, "wisdom": 0, "speed": 0,
                     "heat": 1, "cold": 0, "thunder": 0, "light": 0, "darkness": 0}},
    {"id": "koromon", "name": "KOROMON", "sprite_base": "m106_koromon", "stage": 2, "care": {"max_satiety": 8},
     "deadline": 5760, "size": 12,
     "stat_levels": {"hp": 2, "tp": 0, "attack": 0, "defense": 0, "wisdom": 0, "speed": 0,
                     "heat": 2, "cold": 0, "thunder": 0, "light": 0, "darkness": 0}}]})";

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
    CHECK(d.stage_clock == 13 && d.next_hunger == 360 && d.since_waste == 13);
    CHECK(d.food_on_floor == 0 && !d.eating && d.meal_timer == 0);
    CHECK(d.hp == 320 && d.max_hp == 320 && d.tp == 11 && d.max_tp == 11);
    CHECK(d.attack == 10 && d.defense == 11 && d.wisdom == 11 && d.speed == 11);
    CHECK(!d.injured && !d.sick && !d.near_death && !d.unknown_species);
    // the growth fields of the slice's record (docs/rom-facts.md, "Evolução"): counters 0, AP 13 11 10 10 10
    CHECK((d.affinity == std::array<int32_t, 11>{}));
    CHECK(d.heat == 13 && d.cold == 11 && d.darkness == 10 && d.light == 10 && d.thunder == 10);
    CHECK(d.generation == 0 && d.care_mistakes == 0 && d.battles == 0 && d.wins == 0 && d.bond == 0 &&
          d.fatigue == 0 && !d.deadline_extended && d.deadline_override == 0 && d.hatch_at == 0);
    // the slice's Botamon: nature 3, no SP (docs/rom-facts.md, "Natureza"); not resting; no title won
    CHECK(d.nature == 3 && (d.sp == std::array<uint32_t, 2>{0, 0}) && !d.resting && f.titles_won.empty());
    const std::vector<Facility> cages = {{"mini_ice", 0}, {"empty_lot", 0}, {"playground", 0}, {"mini_infirmary", 0},
                                         {"mini_mountain", 0}};
    CHECK(f.facilities == cages && f.rank == 0 && f.rng == 0x9E3779B97F4A7C15ull && !f.early_check_day);
    CHECK(f.guide.seen == std::vector<std::string>{"botamon"} && f.guide.paths.empty());
}

void test_round_trip_of_the_growth_fields() {
    Farm f = slice_farm();
    Digimon& d = f.digimon[0];
    d.affinity[8] = 21;
    d.affinity[9] = -7;  // an affinity can go below 0
    d.heat = 30, d.cold = 9, d.thunder = 11, d.light = 12, d.darkness = 13;
    d.generation = 2, d.care_mistakes = 1, d.battles = 4, d.wins = 3, d.bond = 60, d.fatigue = 7;
    d.stress = 41, d.boost = 5, d.protein_bites = 3, d.protein_on_floor = 2, d.food_age = 700, d.since_dirty = 60;
    d.untreated = 1199, d.starving = 8, d.dying = 1440, d.petting = 30;
    d.sp = {11, 19}, d.nature = 6, d.resting = true;
    f.titles_won = {{"title_8", 0}, {"title_2", 1}, {"title_8", 1}};
    d.deadline_extended = true, d.deadline_override = 5760, d.hatch_at = 1234;
    f.facilities[1].level = 2;
    f.rank = 8;  // the championship's (docs/desenho-remake-campeonato.md)
    f.classification = 2;
    f.rng = 0xFFFFFFFFFFFFFFFFull;  // past what a JSON integer of the core holds
    f.early_check_day = 33;
    f.guide.seen = {"botamon", "koromon"};
    f.guide.paths = {{"botamon", "koromon"}};
    std::string error;
    const auto back = farm_from_json(farm_to_json(f), botamon_table(), error);
    if (!back) std::fprintf(stderr, "%s\n", error.c_str());
    CHECK(back && *back == f);
    const json::Value v = farm_to_json(f);
    CHECK(v.find("rng")->as_string() == "ffffffffffffffff");
    CHECK(v.find("classification") && v.find("classification")->as_int() == 2);
    json::Value four = v;
    four.set("classification", int64_t(4));
    CHECK(!farm_from_json(four, botamon_table(), error));  // 0 to 3
    json::Value ten = v;
    ten.set("rank", int64_t(10));
    CHECK(!farm_from_json(ten, botamon_table(), error));  // 0 to 9
    CHECK(v.find("digimon")->items()[0].find("affinity")->find("insect_plant")->as_int() == -7);
    json::Value bad_rng = v;
    bad_rng.set("rng", "xyz");
    CHECK(!farm_from_json(bad_rng, botamon_table(), error));
    json::Value no_day = v;
    no_day.erase("early_check_day");
    const auto without = farm_from_json(no_day, botamon_table(), error);
    CHECK(without && !without->early_check_day);
}

void test_round_trip() {
    Farm f = slice_farm();
    f.feed(0);
    f.digimon[0].since_waste = 189;
    f.digimon[0].hp = 100;  // below the maximum: the ticks toward the next HP step run
    f.step(30);  // eating, and a waste on the floor
    CHECK(f.digimon[0].eating && f.waste.size() == 1);
    std::string error;
    const auto back = farm_from_json(farm_to_json(f), botamon_table(), error);
    if (!back) std::fprintf(stderr, "%s\n", error.c_str());
    // the ticks toward the next HP step are not saved: loading starts them at 0, as the original's base does
    Farm expected = f;
    CHECK(f.digimon[0].regen_ticks != 0);
    expected.digimon[0].regen_ticks = 0;
    CHECK(back && *back == expected);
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
    test_round_trip_of_the_growth_fields();
    test_unknown_species();
    test_alias();
    test_errors();
    if (failures) std::fprintf(stderr, "%d check(s) failed\n", failures);
    else std::printf("farm json: all checks passed\n");
    return failures ? 1 : 0;
}
