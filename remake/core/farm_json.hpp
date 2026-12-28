// The farm as JSON (remake/data/schema/farm.schema.json), for the new game's farm and the save
// (docs/desenho-remake-especies-save.md). Species come in as IDs and are looked up in the species table on load.
#pragma once

#include <optional>
#include <string>

#include "farm.hpp"
#include "json.hpp"
#include "species.hpp"

namespace remake::core {

// Care parameters for a Digimon: its species'; when the table does not know it, those of the first species of its
// stage, else CareParams{}. Sets unknown_species and keeps satiety within care.max_satiety.
void apply_species(Digimon&, const SpeciesTable&);

json::Value farm_to_json(const Farm&);  // species written as they are (never dropped); no care parameters

// Validates against farm.schema.json, takes species IDs through the table's aliases and applies the species.
// nullopt and `error` when the schema fails or a waste names a Digimon index that does not exist.
std::optional<Farm> farm_from_json(const json::Value&, const SpeciesTable&, std::string& error);

// remake/data/remake/new_game.json: the slice save at the base, minute 520 (frame 1827 of continue_to_base.txt:
// docs/rom-facts.md); its next_hunger 360 is 720 minutes after the save's start.
std::optional<Farm> new_game(const SpeciesTable&, std::string& error);

// A 64-bit number (a generator's state, a seed) as the saves hold it: 16 lower-case hex digits, checked by the schema.
std::string hex16(uint64_t v);
uint64_t from_hex16(const std::string& s);

}  // namespace remake::core
