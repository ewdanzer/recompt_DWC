// read_species: the species table of the ARM9 image (docs/rom-facts.md, "Ficha do Digimon").
//   test_species_table <rom>
#include <cstdio>
#include <set>
#include <string>

#include "known_rom.hpp"
#include "ntr/rom.hpp"
#include "species_table.hpp"

static int failures = 0;
#define CHECK(cond)                                                                    \
    do {                                                                               \
        if (!(cond)) {                                                                 \
            std::fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond); \
            failures++;                                                                \
        }                                                                              \
    } while (0)

using remake::rom::SpeciesEntry;

static bool is(const SpeciesEntry& e, uint32_t index, const char* name, const char* sprite, uint32_t stage) {
    return e.index == index && e.name == name && e.sprite_base == sprite && e.stage == stage;
}

int main(int argc, char** argv) {
    if (argc != 2) {
        std::fprintf(stderr, "usage: test_species_table <rom>\n");
        return 2;
    }
    const ntr::Rom rom = ntr::Rom::open(argv[1]);
    CHECK(ydie::check_rom(rom).ok());
    const std::vector<SpeciesEntry> species = remake::rom::read_species(rom);
    std::printf("%zu species\n", species.size());
    // 224 species, one per sprite set, then four OREMON entries that reuse sprites (docs/rom-facts.md).
    CHECK(species.size() == 228);
    if (species.size() == 228) {
        CHECK(is(species[0], 0, "DIGITAMA_0", "e000_digitama", 0));
        CHECK(is(species[14], 14, "BOTAMON", "m007_botamon", 1));
        CHECK(is(species[27], 27, "PYOKOMON", "m108_pyokomon", 2));
        CHECK(is(species[223], 223, "DUKEMON", "m541_dukemon", 6));
        CHECK(is(species[224], 224, "OREMON", "m201_agumon", 6));
        CHECK(is(species[227], 227, "OREMON", "m331_seadramon", 6));
    }
    std::set<std::string> sets;
    for (const SpeciesEntry& e : species) sets.insert(e.sprite_base);
    CHECK(sets.size() == 224);
    int missing = 0;
    for (const SpeciesEntry& e : species) {
        if (!rom.find_file("digimon/" + e.sprite_base + "_main.nanr")) {
            if (missing++ < 5) std::fprintf(stderr, "no sprites for %u %s (%s)\n", e.index, e.name.c_str(), e.sprite_base.c_str());
        }
        CHECK(e.stage <= 6);
    }
    CHECK(missing == 0);
    if (!species.empty()) {
        const SpeciesEntry& last = species.back();
        std::printf("last: %u %s %s stage %u\n", last.index, last.name.c_str(), last.sprite_base.c_str(), last.stage);
    }
    if (failures) {
        std::fprintf(stderr, "%d check(s) failed\n", failures);
        return 1;
    }
    std::printf("species table: all checks passed\n");
    return 0;
}
