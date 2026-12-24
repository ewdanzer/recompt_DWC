// The species table of the ARM9 image (arm9:0x020C1978, 0x84 bytes each; docs/rom-facts.md): name, sprite file base
// name and stage of every Digimon the game knows. Read from the player's ROM; nothing of it is in the repository.
#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "ntr/rom.hpp"

namespace remake::rom {

struct SpeciesEntry {
    uint32_t index = 0;
    std::string name, sprite_base;  // "BOTAMON", "m007_botamon"
    uint32_t stage = 0;             // 0 Digitama ... 6 Mega
    uint32_t max_satiety = 0;       // +0x1C (docs/rom-facts.md, "Registro da espécie")
    uint32_t size = 0;              // +0x1D: what it takes of the farm's capacity
    uint32_t deadline = 0;          // +0x28 (u16 as the game reads it): the stage clock's limit
    // +0x30..+0x40 (docs/rom-facts.md, "Evolução"): hp tp attack defense wisdom speed heat cold thunder light darkness
    std::array<uint32_t, 11> stat_levels{};
};

// Entries from 0 until one whose name or sprite pointer leaves the ARM9 image.
std::vector<SpeciesEntry> read_species(const ntr::Rom& rom);

// remake-extract's format of the base layer: 2 since data/species.json (1 was species.json with index, name, sprite
// base and stage). RomCache extracts again when the cache has another.
inline constexpr int kBaseLayerExtractor = 3;

// The base layer (remake/data/schema/species.schema.json): {"layer": "base", "format": 1, "extractor": 2,
// "species": [{id, index, name, sprite_base, stage, care: {max_satiety}}]}, IDs from remake::core::base_ids.
std::string base_layer_json(const std::vector<SpeciesEntry>& species);

}  // namespace remake::rom
