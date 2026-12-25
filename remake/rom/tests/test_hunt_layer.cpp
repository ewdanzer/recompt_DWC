// The hunt's tables of the player's ROM (docs/desenho-remake-caca.md, "O que o original faz"; docs/plano-remake-caca.md,
// task 1): the 16 gates and who lives in each, by night and season, and the base-layer document that carries them.
//   test_hunt_layer <rom>
#include <cstdio>
#include <string>

#include "hunt_tables.hpp"
#include "json.hpp"
#include "known_rom.hpp"
#include "ntr/rom.hpp"
#include "schema.hpp"
#include "species_table.hpp"

static int failures = 0;
#define CHECK(cond)                                                                    \
    do {                                                                               \
        if (!(cond)) {                                                                 \
            std::fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond); \
            failures++;                                                                \
        }                                                                              \
    } while (0)

namespace {

using namespace remake::rom;
namespace core = remake::core;

bool valid(const std::string& schema, const std::string& text) {
    std::string error;
    const auto s = core::Schema::builtin(schema, error);
    const auto doc = core::json::parse(text);
    if (!s || !doc) {
        std::fprintf(stderr, "%s: %s\n", schema.c_str(), s ? "not JSON" : error.c_str());
        return false;
    }
    const auto errors = s->validate(*doc);
    if (!errors.empty()) std::fprintf(stderr, "%s: %s\n", schema.c_str(), core::describe(errors).c_str());
    return errors.empty();
}

}  // namespace

int main(int argc, char** argv) {
    if (argc != 2) {
        std::fprintf(stderr, "usage: test_hunt_layer <rom>\n");
        return 2;
    }
    const ntr::Rom rom = ntr::Rom::open(argv[1]);
    CHECK(ydie::check_rom(rom).ok());
    const std::vector<SpeciesEntry> species = read_species(rom);

    const std::vector<GateEntry> gates = read_gates(rom, species);
    CHECK(gates.size() == 16);
    if (gates.size() == 16) {
        // the numbers of docs/desenho-remake-caca.md, read in the table
        CHECK(gates[0].fee == 0 && gates[0].unlock_kind == 0);                                     // Dina Plains
        CHECK(gates[15].fee == 4000 && gates[15].unlock_kind == 1 && gates[15].unlock_value == 8);  // Linka Ruins
        CHECK(gates[3].unlock_kind == 2 && gates[3].unlock_value == 46);                           // Boot Jungle
        CHECK(gates[8].unlock_kind == 2 && gates[8].unlock_value == 45);                           // Mecha Plant
        CHECK(gates[1].fee == 300 && gates[1].unlock_kind == 1 && gates[1].unlock_value == 3);     // Drive Savanna
        CHECK(gates[0].terrain == "Grass" && gates[15].terrain == "Ruins");
        CHECK(!gates[0].name.empty() && !gates[0].description.empty());
        // Dina Plains, day, spring: 12 Digimon from 8 entries, the first of weight 4
        const HuntList& dina = gates[0].lists[0][0];
        CHECK(dina.count == 12 && dina.entries.size() == 8);
        if (!dina.entries.empty()) CHECK(dina.entries[0].weight == 4);
        for (uint32_t k = 0; k < 16; k++) CHECK(gates[k].index == k);
    }
    for (const auto& g : gates)
        for (const auto& by_season : g.lists)
            for (const auto& l : by_season)
                for (const auto& e : l.entries) CHECK(e.weight >= 1 && e.weight <= 7 && !e.species.empty());
    CHECK(valid("hunt", hunt_layer_json(gates)));

    if (failures) std::fprintf(stderr, "%d check(s) failed\n", failures);
    return failures ? 1 : 0;
}
