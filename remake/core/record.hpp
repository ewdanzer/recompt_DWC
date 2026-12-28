// The last battle fought, as the save keeps it (docs/desenho-remake-ordens.md, "Rever depois de fechar"): its setup,
// the orders given and how it ended. A battle comes whole from those (battle.hpp), so nothing else is kept; the end
// tells whether this game, with its rules and data, still plays that same battle.
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "battle.hpp"
#include "json.hpp"

namespace remake::core {

struct BattleRecord {
    BattleSetup setup;
    std::vector<Order> orders;
    std::string offer, name;                // the offer's id, and its name as the menu showed it
    std::pair<uint32_t, uint32_t> day{};    // the year and day it began on
    BattleResult result;
};

json::Value record_to_json(const BattleRecord&);
// Refused (nullopt, `error`): what battle_record.schema.json does not take. The result's Digimon are the setup's.
std::optional<BattleRecord> record_from_json(const json::Value&, std::string& error);

// Plays it to the end, without showing it: whether it ends as it did.
bool plays_the_same(const BattleRecord&, const BattleData&, const Rules&);

// Digimon `index` left the farm (sold, or joined to another): those after it are one place back, and it is -1.
void left_the_farm(BattleRecord&, int32_t index);

}  // namespace remake::core
