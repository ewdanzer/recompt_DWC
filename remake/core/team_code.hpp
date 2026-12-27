// A team as text to give a friend (docs/desenho-remake-codigos.md): "DWC1-" and the bytes in Crockford's base32.
#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "battle.hpp"
#include "battle_data.hpp"

namespace remake::core {

inline constexpr size_t kTeamCodeTop = 2000;  // characters read at most

// In the order they are checked.
enum class CodeRefusal { None, Empty, NotACode, Newer, Damaged, UnknownSpecies };

// The team as it would fight at its best (HP and TP full, no protein); values past the format's bounds are cut to
// them. "" for an empty team, one of more than three or a species ID of more than 64 characters.
std::string write_team_code(const std::vector<Combatant>& team);

struct ReadTeam {
    CodeRefusal refusal = CodeRefusal::None;
    std::vector<Combatant> team;  // digimon -1; empty when refused
};
// Case, spaces, line breaks and '-' do not count. A species must be in `data`, with moves and of a stage that fights.
ReadTeam read_team_code(std::string_view text, const BattleData& data);

}  // namespace remake::core
