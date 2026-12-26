// Species IDs and the layered species table (docs/plano-remake-especies-save.md, task 4).
#include <cstdio>
#include <string>

#include "species.hpp"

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

const char* kBase = R"({"layer": "base", "format": 1, "extractor": 4, "species": [
    {"id": "botamon", "index": 14, "name": "BOTAMON", "sprite_base": "m007_botamon", "stage": 1, "care": {"max_satiety": 6},
     "deadline": 1440, "size": 12,
     "stat_levels": {"hp": 1, "tp": 0, "attack": 0, "defense": 0, "wisdom": 0, "speed": 0,
                     "heat": 1, "cold": 0, "thunder": 0, "light": 0, "darkness": 0}},
    {"id": "koromon", "index": 21, "name": "KOROMON", "sprite_base": "m106_koromon", "stage": 2, "care": {"max_satiety": 8},
     "deadline": 5760, "size": 12,
     "stat_levels": {"hp": 2, "tp": 0, "attack": 0, "defense": 0, "wisdom": 0, "speed": 0,
                     "heat": 2, "cold": 0, "thunder": 0, "light": 0, "darkness": 0}},
    {"id": "pyokomon", "index": 27, "name": "PYOKOMON", "sprite_base": "m108_pyokomon", "stage": 2, "care": {"max_satiety": 8},
     "deadline": 5760, "size": 12,
     "stat_levels": {"hp": 2, "tp": 0, "attack": 0, "defense": 0, "wisdom": 0, "speed": 0,
                     "heat": 2, "cold": 0, "thunder": 0, "light": 0, "darkness": 0}}]})";
const char* kNoRemake = R"({"layer": "remake", "format": 1, "species": []})";
const char* kNoAliases = R"({"format": 1, "data_version": 3, "aliases": []})";

std::optional<SpeciesTable> load(const std::string& base, const std::string& remake, const std::string& data,
                                 std::string& error) {
    return SpeciesTable::load(base, remake, data, error);
}

bool fails_with(const std::string& base, const std::string& remake, const std::string& data,
                std::initializer_list<const char*> words) {
    std::string error;
    const bool failed = !load(base, remake, data, error);
    bool all = failed;
    for (const char* w : words) all = all && error.find(w) != std::string::npos;
    if (!all) std::fprintf(stderr, "expected an error with those words, got \"%s\"\n", error.c_str());
    return all;
}

void test_ids() {
    CHECK(species_id("BOTAMON") == "botamon");
    CHECK(species_id("DIGITAMA_0") == "digitama_0");
    CHECK(species_id("WAR-GREYMON") == "war_greymon");
    CHECK(base_ids({{"BOTAMON", 14}, {"OREMON", 224}, {"OREMON", 225}}) ==
          std::vector<std::string>({"botamon", "oremon_224", "oremon_225"}));
}

void test_layers_join() {
    std::string error;
    const auto t = load(kBase, R"({"layer": "remake", "format": 1, "species": [{"id": "botamon", "name": "Botamon"},
        {"id": "newmon", "name": "NEWMON", "sprite_base": "x001_newmon", "stage": 3, "care": {"max_satiety": 10},
     "deadline": 11520, "size": 12,
     "stat_levels": {"hp": 4, "tp": 0, "attack": 0, "defense": 0, "wisdom": 0, "speed": 0,
                     "heat": 4, "cold": 0, "thunder": 0, "light": 0, "darkness": 0}}]})",
                        kNoAliases, error);
    CHECK(t.has_value());
    if (!t) {
        std::fprintf(stderr, "%s\n", error.c_str());
        return;
    }
    const Species* b = t->find("botamon");
    CHECK(b && b->name == "Botamon" && b->stage == 1 && b->care.max_satiety == 6 && b->index == 14u &&
          b->sprite_base == "m007_botamon");
    const Species* n = t->find("newmon");
    CHECK(n && n->stage == 3 && n->care.max_satiety == 10 && !n->index.has_value());
    CHECK(t->all().size() == 4 && t->data_version() == 3);
    CHECK(t->find("nothing") == nullptr);
    // A species without a sprite set in the ROM: its art comes only from art packs (remake/packs/README.md).
    const auto no_sprite = load(kBase, R"({"layer": "remake", "format": 1, "species": [{"id": "newmon",
        "name": "NEWMON", "stage": 3, "care": {"max_satiety": 10},
     "deadline": 11520, "size": 12,
     "stat_levels": {"hp": 4, "tp": 0, "attack": 0, "defense": 0, "wisdom": 0, "speed": 0,
                     "heat": 4, "cold": 0, "thunder": 0, "light": 0, "darkness": 0}}]})", kNoAliases, error);
    CHECK(no_sprite && no_sprite->find("newmon") && no_sprite->find("newmon")->sprite_base.empty());
    CHECK(fails_with(kBase, R"({"layer": "remake", "format": 1, "species": [{"id": "newmon", "sprite_base": "x",
        "stage": 3, "care": {"max_satiety": 10}}]})", kNoAliases, {"joined", "newmon", "name"}));
}

// The battle a species brings (docs/plano-remake-batalha.md, task 8): optional, and a remake layer's replaces the
// base layer's whole.
void test_battle() {
    std::string error;
    const std::string base = std::string(kBase).replace(std::string(kBase).find("\"deadline\": 5760"), 0,
        "\"battle\": {\"type\": 4, \"crit_level\": 2, \"scale\": 850, \"moves\": "
        "[\"move_40\", \"move_41\"], \"sp_pairs\": [[1, 2], [3, 4], [5, 6]]}, ");
    const auto t = load(base, kNoRemake, kNoAliases, error);
    if (!t) std::fprintf(stderr, "%s\n", error.c_str());
    const Species* k = t ? t->find("koromon") : nullptr;
    CHECK(k && k->battle && k->battle->type == 4 &&
          k->battle->crit_level == 2 && k->battle->moves == std::vector<std::string>({"move_40", "move_41"}) &&
          k->battle->sp_pairs[1][1] == 4 && k->battle->scale == 850);
    CHECK(t && t->find("botamon") && !t->find("botamon")->battle);
    const auto over = load(base, R"({"layer": "remake", "format": 1, "species": [{"id": "koromon", "battle":
        {"type": 1, "crit_level": 0, "moves": ["move_42"], "sp_pairs": [[0, 0], [0, 0], [0, 0]]}}]})",
                           kNoAliases, error);
    const Species* o = over ? over->find("koromon") : nullptr;
    CHECK(o && o->battle && o->battle->type == 1 &&
          o->battle->moves == std::vector<std::string>({"move_42"}));
    CHECK(o && o->battle && o->battle->scale == 1000);  // a battle without the model's scale: 1.0
}

// The attribute and the families are the species' own, with or without a battle (docs/plano-remake-loja.md, task 1).
void test_attribute_and_families() {
    std::string error;
    const std::string plain(kBase);
    const size_t at = plain.find("\"deadline\": 5760");
    const auto t = load(std::string(plain).insert(at, "\"attribute\": \"vaccine\", \"families\": [\"dragon\", \"holy\"], "),
                        kNoRemake, kNoAliases, error);
    if (!t) std::fprintf(stderr, "%s\n", error.c_str());
    const Species* k = t ? t->find("koromon") : nullptr;
    CHECK(k && k->attribute == Attribute::Vaccine && k->families == (1u << 4 | 1u << 6) && !k->battle);
    const Species* b = t ? t->find("botamon") : nullptr;
    CHECK(b && !b->attribute && b->families == 0);
    CHECK(fails_with(std::string(plain).insert(at, "\"battle\": {\"type\": 4, \"attribute\": \"vaccine\", "
                     "\"crit_level\": 2, \"moves\": [], \"sp_pairs\": [[1, 2], [3, 4], [5, 6]]}, ").c_str(),
                     kNoRemake, kNoAliases, {"attribute"}));
}

void test_new_fields_are_required() {
    std::string error;
    const auto t = load(kBase, kNoRemake, kNoAliases, error);
    const Species* b = t ? t->find("botamon") : nullptr;
    CHECK(b && b->deadline == 1440 && b->size == 12 && b->stat_levels[0] == 1 && b->stat_levels[6] == 1 &&
          b->stat_levels[2] == 0);
    // a base layer of the old extractor (2) lacks them: the Godot side extracts again
    CHECK(fails_with(R"({"layer": "base", "format": 1, "extractor": 2, "species": [{"id": "botamon", "name": "B",
        "stage": 1, "care": {"max_satiety": 6}}]})", kNoRemake, kNoAliases, {"joined: botamon lacks deadline"}));
    CHECK(fails_with(R"({"layer": "base", "format": 1, "species": [{"id": "botamon", "name": "B", "stage": 1,
        "care": {"max_satiety": 6},
     "deadline": 1440}]})", kNoRemake, kNoAliases, {"joined: botamon lacks size"}));
    CHECK(fails_with(R"({"layer": "base", "format": 1, "species": [{"id": "botamon", "name": "B", "stage": 1,
        "care": {"max_satiety": 6},
     "deadline": 1440, "size": 12}]})", kNoRemake, kNoAliases,
                     {"joined: botamon lacks stat_levels"}));
}

void test_bad_layers() {
    CHECK(fails_with(R"({"layer": "base", "format": 1, "species": [{"id": "botamon", "name": "B", "sprite_base": "b",
        "stage": 9, "care": {"max_satiety": 6}}]})", kNoRemake, kNoAliases, {"base", "species[0].stage", "maximum 6"}));
    CHECK(fails_with(kBase, R"({"layer": "remake", "format": 1, "species": [{"id": "botamon"}, {"id": "botamon"}]})",
                     kNoAliases, {"remake", "duplicate", "botamon"}));
    CHECK(fails_with("{\"layer\": ", kNoRemake, kNoAliases, {"base"}));
    CHECK(fails_with(kBase, kNoRemake, R"({"format": 1, "aliases": []})", {"data", "data_version"}));
}

void test_aliases() {
    std::string error;
    const auto t = load(kBase, kNoRemake, R"({"format": 1, "data_version": 1,
        "aliases": [{"from": "oldmon", "to": "botamon"}]})", error);
    CHECK(t && t->find("oldmon") == t->find("botamon") && t->find("oldmon") != nullptr);
    CHECK(t && t->resolve("oldmon") == "botamon" && t->resolve("koromon") == "koromon");
    CHECK(fails_with(kBase, kNoRemake, R"({"format": 1, "data_version": 1,
        "aliases": [{"from": "oldmon", "to": "nothing"}]})", {"oldmon", "nothing"}));
    CHECK(fails_with(kBase, kNoRemake, R"({"format": 1, "data_version": 1,
        "aliases": [{"from": "a", "to": "b"}, {"from": "b", "to": "botamon"}]})", {"alias"}));
    CHECK(fails_with(kBase, kNoRemake, R"({"format": 1, "data_version": 1,
        "aliases": [{"from": "koromon", "to": "botamon"}]})", {"koromon"}));
}

void test_first_of_stage_and_empty_base() {
    std::string error;
    const auto t = load(kBase, kNoRemake, kNoAliases, error);
    CHECK(t && t->first_of_stage(2) && t->first_of_stage(2)->id == "koromon" && t->first_of_stage(5) == nullptr);
    const auto empty = SpeciesTable::load("", error);
    CHECK(empty.has_value() && empty->all().empty() && empty->data_version() >= 1);
    if (!empty) std::fprintf(stderr, "%s\n", error.c_str());
}

}  // namespace

int main() {
    test_ids();
    test_layers_join();
    test_battle();
    test_attribute_and_families();
    test_new_fields_are_required();
    test_bad_layers();
    test_aliases();
    test_first_of_stage_and_empty_base();
    if (failures) std::fprintf(stderr, "%d check(s) failed\n", failures);
    else std::printf("species: all checks passed\n");
    return failures ? 1 : 0;
}
