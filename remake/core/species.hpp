// Species described by data (docs/desenho-remake-especies-save.md): text IDs with a frozen rule, a base layer from
// the player's ROM, the remake layer of this repository over it, and aliases for renamed IDs.
#pragma once

#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace remake::core {

// The care parameters a species sets (docs/rom-facts.md, "Registro da espécie"); the defaults are the core's values
// for the slice's Botamon, used when a Digimon's species is unknown and no species of its stage exists.
struct CareParams {
    uint32_t max_satiety = 6;  // species entry +0x1C
    bool operator==(const CareParams&) const = default;
};

enum class Attribute : uint8_t { Free, Vaccine, Virus, Data };  // species entry +0x10
inline constexpr std::array<std::string_view, 4> kAttributeIds = {"free", "vaccine", "virus", "data"};
// The families, by the bit of species entry +0x18 (texts 444 to 451; docs/rom-facts.md, "Registro da espécie").
inline constexpr std::array<std::string_view, 8> kFamilyIds = {"beast",  "machine", "insect_plant", "bird",
                                                               "dragon", "aquatic", "holy",         "dark"};

// What the battle reads of a species (docs/rom-facts.md, "Golpes" and "Luta"); the base layer has it for the species
// with moves.
struct SpeciesBattle {
    uint32_t type = 0;                    // the row of the field table
    uint32_t crit_level = 0;              // 0..3, the crit table's entry
    // the model's scale in thousandths (species +0x2C, a float): the fighter walks at scale × 1.875 pixels a frame
    // (docs/rom-facts.md, "Ritmo da luta"); invented 1.0 for a battle without it (a species the ROM lacks)
    uint32_t scale = 1000;
    std::vector<std::string> moves;       // move ids, the normal one first
    std::array<std::array<uint32_t, 2>, 3> sp_pairs{};  // the SP an evolution may draw from
    bool operator==(const SpeciesBattle&) const = default;
};

struct Species {
    std::string id;
    std::optional<uint32_t> index;  // the original's, in the base layer only (for the extractor and the tests)
    std::string name, sprite_base;  // sprite_base: the ROM's sprite set; empty for a species the ROM lacks
    uint32_t stage = 0;
    CareParams care;
    uint32_t deadline = 0;  // the stage clock's value past which it evolves or leaves (docs/rom-facts.md, "Evolução")
    uint32_t size = 0;      // what it takes of the farm's capacity
    // the stat table row each range starts at: hp tp attack defense wisdom speed heat cold thunder light darkness
    std::array<uint32_t, 11> stat_levels{};
    std::optional<Attribute> attribute;  // shown by the hunt's analyzers and radars; no rule of the battle reads it
    uint32_t families = 0;               // bits, in kFamilyIds' order
    std::optional<SpeciesBattle> battle;
};

// Frozen: lower case, and every byte outside [a-z0-9_] becomes '_'. Changing it breaks every save.
std::string species_id(std::string_view name);
// The base layer's IDs, in table order: species_id(name), plus "_<index>" on every entry whose name repeats.
std::vector<std::string> base_ids(const std::vector<std::pair<std::string, uint32_t>>& names_and_indexes);

class SpeciesTable {
public:
    // Validates each layer (species.schema.json; data.schema.json for `data`), joins remake over base by id, checks
    // every joined entry has name, stage, care, deadline, size and stat_levels, and checks the aliases (the target exists, is not an alias itself,
    // and the alias does not hide a species). nullopt and `error` ("base: species[0].stage: maximum 6",
    // "joined: newmon lacks name", "remake: duplicate id botamon") when anything fails. An empty base text is an
    // empty base layer. An entry without sprite_base (a species the ROM does not have) gets an empty one: its art
    // comes only from art packs.
    static std::optional<SpeciesTable> load(std::string_view base, std::string_view remake, std::string_view data,
                                            std::string& error);
    // The remake layer and data.json compiled in from remake/data/remake/.
    static std::optional<SpeciesTable> load(std::string_view base, std::string& error);

    std::string resolve(std::string_view id) const;  // the alias target, or the id itself
    const Species* find(std::string_view id) const;  // after resolve; nullptr when unknown
    const Species* first_of_stage(uint32_t stage) const;
    const std::vector<Species>& all() const { return species_; }
    int64_t data_version() const { return data_version_; }

private:
    std::vector<Species> species_;
    std::map<std::string, size_t, std::less<>> by_id_;
    std::map<std::string, std::string, std::less<>> aliases_;
    int64_t data_version_ = 1;
};

}  // namespace remake::core
