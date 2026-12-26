// The base layer from the player's ROM (remake-extract's data/species.json) loads into the core's species table.
//   test_species_layer <rom>
#include <cstdio>
#include <set>
#include <string>

#include "known_rom.hpp"
#include "ntr/rom.hpp"
#include "species.hpp"
#include "species_table.hpp"

static int failures = 0;
#define CHECK(cond)                                                                    \
    do {                                                                               \
        if (!(cond)) {                                                                 \
            std::fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond); \
            failures++;                                                                \
        }                                                                              \
    } while (0)

int main(int argc, char** argv) {
    if (argc != 2) {
        std::fprintf(stderr, "usage: test_species_layer <rom>\n");
        return 2;
    }
    const ntr::Rom rom = ntr::Rom::open(argv[1]);
    CHECK(ydie::check_rom(rom).ok());
    const std::string layer = remake::rom::base_layer_json(remake::rom::read_species(rom));
    std::string error;
    const auto table = remake::core::SpeciesTable::load(layer, error);
    if (!table) std::fprintf(stderr, "load: %s\n", error.c_str());
    CHECK(table.has_value());
    if (!table) return 1;
    std::set<std::string> ids;
    for (const auto& s : table->all()) ids.insert(s.id);
    CHECK(table->all().size() == 228 && ids.size() == 228);
    for (const char* id : {"oremon_224", "oremon_225", "oremon_226", "oremon_227", "digitama_0"})
        CHECK(table->find(id) != nullptr);
    CHECK(table->find("oremon") == nullptr);
    const auto* b = table->find("botamon");
    CHECK(b && b->index == 14u && b->stage == 1 && b->care.max_satiety == 6 && b->sprite_base == "m007_botamon");
    const auto* k = table->find("koromon");
    CHECK(k && k->stage == 2 && k->care.max_satiety == 8);
    // +0x10 and +0x18 (docs/rom-facts.md, "Registro da espécie")
    using remake::core::Attribute;
    const auto* a = table->find("agumon");
    CHECK(a && a->attribute == Attribute::Vaccine && a->families == 1u << 4);
    const auto* d = table->find("devimon");
    CHECK(d && d->attribute == Attribute::Virus && (d->families & 1u << 7));
    if (failures) std::fprintf(stderr, "%d check(s) failed\n", failures);
    else std::printf("species layer: %zu species, all checks passed\n", table->all().size());
    return failures ? 1 : 0;
}
