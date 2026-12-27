// The growth tables of the player's ROM (docs/rom-facts.md, "Evolução" and "Treino"; docs/desenho-remake-ciclo-treino.md,
// "Camada base"): the evolution candidates, the facility kinds and the rules, and the base-layer documents that carry
// them. Nothing of it is in the repository.
#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "ntr/rom.hpp"
#include "species_table.hpp"

namespace remake::rom {

// One candidate of arm9:0x020E0620's table, in the game's order. affinity_min in the game's category order (virus,
// vaccine, data, dragon, beast, aquatic, bird, machine, holy, insect_plant, dark); 0 = no requirement.
struct Candidate {
    uint32_t from = 0, to = 0;
    bool is_default = false;
    std::array<int32_t, 11> affinity_min{};
    uint32_t battles = 0, win_rate = 0, generation = 0, care_mistakes = 0;
};
std::vector<Candidate> read_evolutions(const ntr::Rom&);  // species 8..186, each in table order

struct Gain {
    uint32_t category = 0;  // the game's 22 categories
    int32_t amount = 0;
};
struct Outcome {
    uint32_t weight = 0;
    std::vector<Gain> gains;
};
struct Effect {
    uint32_t kind = 0;  // 0 satiety, 1 HP, 4 battles, 5 fatigue (2 and 3 are left out; 6 is a timed effect)
    int32_t amount = 0;
};
// A list entry of kind 6, (6, period, effect, amount): the effect acts every `every` ticks while the Digimon lives
// there (docs/rom-facts.md, "Enfermaria").
struct TimedEffect {
    uint32_t every = 0, kind = 0;
    int32_t amount = 0;
};
struct FacilityKind {
    uint32_t index = 0;
    std::string name;        // ui/txt/txt_list_txt.dat, by the kind's record (arm9:0x020C92C0)
    uint32_t capacity = 0;   // two a cell of its shape (arm9:0x0204F4C0)
    uint32_t likes = 0;      // the families that like it, as species entry +0x18
    std::vector<Outcome> outcomes;  // the ones with a weight
    std::vector<Effect> effects;
    std::vector<TimedEffect> timed;  // with a kind the remake's rules have
};
std::vector<FacilityKind> read_facilities(const ntr::Rom&);  // the 37 kinds of arm9:0x020C9888

struct Rank {
    uint32_t max_stage = 0, capacity = 0, cells = 0, cage_levels = 0;  // arm9:0x020E3230: +0x1C, +0x0C, +0x10, +0x14
};
struct Rules {
    std::array<std::array<uint32_t, 7>, 25> stat_table{};  // hp tp attack defense wisdom speed ap
    std::array<Rank, 10> ranks{};
    std::array<uint32_t, 7> extension_by_stage{};            // as __sinit_ov018_0212f7d4 fills ov018:0x0212FEDC
    std::array<std::array<int32_t, 5>, 28> modifiers{};      // summer winter level1 level2 jitter; 22 + effect kind
};
Rules read_rules(const ntr::Rom&, const std::vector<SpeciesEntry>& species);

// The base-layer documents (remake/data/schema/{evolutions,facilities,rules}.schema.json), IDs by core::base_ids.
std::string evolutions_layer_json(const std::vector<Candidate>&, const std::vector<SpeciesEntry>&);
std::string facilities_layer_json(const std::vector<FacilityKind>&);
std::string rules_layer_json(const Rules&);

}  // namespace remake::rom
