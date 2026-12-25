// The hunt's tables of the player's ROM (docs/desenho-remake-caca.md, "O que o original faz"): the gates and who lives
// in each, by night and season, and the base-layer document that carries them. Nothing of it is in the repository.
#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "ntr/rom.hpp"
#include "species_table.hpp"

namespace remake::rom {

struct HuntEntry {
    std::string species;  // the base layer's id
    uint32_t weight = 0;  // 1..7: the chance and the most copies (ov000:0x021216A4)
};
// One list of arm9:0x020CCB04: how many Digimon to create and the weighted species.
struct HuntList {
    uint32_t count = 0;
    std::vector<HuntEntry> entries;
};
// A record of arm9:0x020C9B68 (0x24 bytes): its texts, fee, globe icon, how it opens and its terrain, with the lists of
// its day and night maps for each season (lists[night][season]).
struct GateEntry {
    uint32_t index = 0, fee = 0, icon = 0, unlock_kind = 0, unlock_value = 0;
    std::string name, description, terrain;
    std::array<std::array<HuntList, 4>, 2> lists;
};

// The 16 gates in table order (the 17th record, the tutorial's, is left out).
std::vector<GateEntry> read_gates(const ntr::Rom&, const std::vector<SpeciesEntry>&);
// The base layer (remake/data/schema/hunt.schema.json): {"layer": "base", "format": 1, "extractor", "gates": [{"id":
// "gate_<k>", "index", "name", "description", "terrain", "fee", "icon", "unlock": {"kind", "value", "title"?}, "lists":
// {"day": [4 lists], "night": [4 lists]}}]}.
std::string hunt_layer_json(const std::vector<GateEntry>&);

}  // namespace remake::rom
