// The species table of the ARM9 image (arm9:0x020C1978, 0x84 bytes each; docs/rom-facts.md): name, sprite file base
// name and stage of every Digimon the game knows. Read from the player's ROM; nothing of it is in the repository.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "ntr/rom.hpp"

namespace remake::rom {

struct SpeciesEntry {
    uint32_t index = 0;
    std::string name, sprite_base;  // "BOTAMON", "m007_botamon"
    uint32_t stage = 0;             // 0 Digitama ... 6 Mega
};

// Entries from 0 until one whose name or sprite pointer leaves the ARM9 image.
std::vector<SpeciesEntry> read_species(const ntr::Rom& rom);

}  // namespace remake::rom
