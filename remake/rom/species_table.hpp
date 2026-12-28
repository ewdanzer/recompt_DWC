// The species table of the ARM9 image (arm9:0x020C1978, 0x84 bytes each; docs/rom-facts.md): name, sprite file base
// name and stage of every Digimon the game knows. Read from the player's ROM; nothing of it is in the repository.
#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "ntr/rom.hpp"

namespace remake::rom {

// What the battle reads of a species (docs/rom-facts.md, "Luta" and "Golpes").
struct SpeciesBattle {
    uint32_t type = 0;        // +0x44: the row of the field table
    uint32_t crit_level = 0;  // +0x3B
    // +0x2C, a float, in thousandths: the model's scale; the fighter keeps twice it (+0x40) and walks at its 15/16
    // pixels a frame (docs/rom-facts.md, "Ritmo da luta")
    uint32_t scale = 0;
    std::vector<uint32_t> moves;  // the move table's records with this species, in order
    std::array<std::array<uint32_t, 2>, 3> sp_pairs{};  // +0x50..+0x64
};

struct SpeciesEntry {
    uint32_t index = 0;
    std::string name, sprite_base;  // "BOTAMON", "m007_botamon"
    uint32_t stage = 0;             // 0 Digitama ... 6 Mega
    // +0x10: 0 none, 1 vaccine, 2 virus, 3 data, 4 free; +0x18: a bit a family (docs/rom-facts.md, "Registro da
    // espécie")
    uint32_t attribute = 0, families = 0;
    uint32_t max_satiety = 0;       // +0x1C (docs/rom-facts.md, "Registro da espécie")
    uint32_t size = 0;              // +0x1D: what it takes of the farm's capacity
    uint32_t deadline = 0;          // +0x28 (u16 as the game reads it): the stage clock's limit
    // +0x30..+0x40 (docs/rom-facts.md, "Evolução"): hp tp attack defense wisdom speed heat cold thunder light darkness
    std::array<uint32_t, 11> stat_levels{};
    std::optional<SpeciesBattle> battle;  // for a species with moves
};

// Entries from 0 until one whose name or sprite pointer leaves the ARM9 image.
std::vector<SpeciesEntry> read_species(const ntr::Rom& rom);

// remake-extract's format of the base layer: 2 since data/species.json (1 was species.json with index, name, sprite
// base and stage); 4 with the battle (battle.json, titles.json, the species' battle); 6 with the hunt (hunt.json); 7 with
// the shop (shop.json) and the species' attribute and families; 8 with the letters (letters.json, titles.json's challenges);
// 10 with the cages (the right names of the facilities, their capacity and likes, the ranks' cells and the upgrades).
// RomCache extracts again when the cache has another.
inline constexpr int kBaseLayerExtractor = 12;

// The base layer (remake/data/schema/species.schema.json): {"layer": "base", "format": 1, "extractor": 2,
// "species": [{id, index, name, sprite_base, stage, care: {max_satiety}, ..., battle}]}, IDs from
// remake::core::base_ids; the battle's moves as "move_<record>".
std::string base_layer_json(const std::vector<SpeciesEntry>& species);

}  // namespace remake::rom
