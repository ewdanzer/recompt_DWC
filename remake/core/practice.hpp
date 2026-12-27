// The practice battle between the player's own Digimon (docs/desenho-remake-treino.md): the original's battle type 5,
// "Divide Digimon you are training into two teams and battle!" (text 674). Two teams of the farm's Digimon, Blue on
// side 0 and Red on side 1, on a field the player picks; at the end both teams get the rewards of ov019:0x02115C90
// for type 5, without fee, prize, fame, title or rank.
#pragma once

#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

#include "battle.hpp"
#include "battle_data.hpp"
#include "farm.hpp"
#include "growth_data.hpp"
#include "titles.hpp"

namespace remake::core {

// ov019:0x02115C90: battle type 5 (state + 0xCE0) runs the rewards' loop over both teams (*0x02112D5C = 0)
inline constexpr uint32_t kPracticeKind = 5;
// the battle's offer as FarmCore keeps it (invented: docs/desenho-remake-treino.md, "Como fica")
inline constexpr std::string_view kPracticeOffer = "practice";
// three slots on each podium (the screens of the original, docs/desenho-remake-treino.md)
inline constexpr uint32_t kPracticeTeam = 3;
// the free battle's stages (titles.cpp offer_of: from kFirstBattleStage, no top)
inline constexpr uint32_t kPracticeMaxStage = 7;

// Checked in this order (invented: docs/desenho-remake-treino.md, "Escolhas do remake"): data not loaded (NoData);
// the teams: one empty (NoTeam), one over kPracticeTeam (TooMany), an index twice in a team or in both (Repeated);
// each Digimon, Blue's before Red's, by digimon_refusal with the free battle's stages (kFirstBattleStage up); then
// the field: past the table's fields, NoSuchField. No fee, day or hour: any time, as the free battle.
EntryRefusal can_practice(const Farm&, const BattleData&, const std::vector<uint32_t>& blue,
                          const std::vector<uint32_t>& red, uint32_t field);
// The battle as it would start now: Blue on side 0 and Red on side 1, each by player_side (HP full), kind 5, the field
// chosen, the seed peeked from a copy of farm.rng (decision 10 of b1): the farm does not change. nullopt and `why`
// when can_practice refuses.
std::optional<BattleSetup> prepare_practice(const Farm&, const BattleData&, const std::vector<uint32_t>& blue,
                                            const std::vector<uint32_t>& red,
                                            const std::vector<Strategy>& blue_strategies,
                                            const std::vector<Strategy>& red_strategies, uint32_t field,
                                            EntryRefusal& why);
// The end of a practice battle, at once (invented order: docs/desenho-remake-treino.md, "Escolhas do remake"):
// can_practice again with the setup's teams and field (refused: NotEntered, the farm unchanged); farm.rng consumed by
// the seed; the rewards of ov019:0x02115C90 for type 5 to both teams (apply_side: side 0 with player_won, side 1 with
// the other, as +0x5ED4 = 4 is team 0's win and anything else team 1's); the injury at home (arm9:0x0205F3F0) of every
// fighter, Blue's then Red's; then home_after_battle. No fee, prize, fame (type 5's is 0), title, rank or tamer
// counters (ov019 skips +0x4E4 and +0x4E6 for types 3 and 5). `after_rewards`, when given, gets both sides' records
// (side 0's, then side 1's, in setup order) as the battle left them, before its minutes run.
CommandResult finish_practice(Farm&, const BattleData&, const GrowthData&, const BattleSetup&, const BattleResult&,
                              std::vector<Digimon>* after_rewards = nullptr);
// The battle against a friend's team, read from its code (invented: docs/desenho-remake-codigos.md): the practice's
// kind and end, with the rewards to the farm's team only.
inline constexpr std::string_view kFriendOffer = "friend";
// Checked in this order: NoData; the team (NoTeam, TooMany, Repeated, then each Digimon as in can_practice); no rivals
// or more than kPracticeTeam (NoCode); NoSuchField.
EntryRefusal can_friend(const Farm&, const BattleData&, const std::vector<uint32_t>& team,
                        const std::vector<Combatant>& rivals, uint32_t field);
std::optional<BattleSetup> prepare_friend(const Farm&, const BattleData&, const std::vector<uint32_t>& team,
                                          const std::vector<Strategy>& strategies, const std::vector<Combatant>& rivals,
                                          uint32_t field, EntryRefusal& why);
// As finish_practice, with side 0's Digimon alone (`after_rewards` still has a record per fighter, blank for a rival).
CommandResult finish_friend(Farm&, const BattleData&, const GrowthData&, const BattleSetup&, const BattleResult&,
                            std::vector<Digimon>* after_rewards = nullptr);
// How `field` treats `d`'s species (the field table's row of its type, docs/rom-facts.md "Luta", step 5): 1 when it
// favors it (its hits +20 %), -1 when it hinders it (it takes 20 % more), 0 otherwise, for a species without battle
// data and for a field past the table.
int32_t field_mark(const BattleData&, const Digimon&, uint32_t field);

}  // namespace remake::core
