// The damage of one hit (docs/rom-facts.md, "Luta"): ov019:0x0211C468 for physical and special moves, its status
// draw, and the battle levels of arm9:0x020636A8. Pure functions: the draws come from the caller, in the original's
// order, so the battle (task 11) can skip them where the original does.
#pragma once

#include <array>
#include <cstdint>

#include "battle_data.hpp"
#include "growth_data.hpp"

namespace remake::core {

struct FighterState {
    // the record's levels (+0x8C..+0xAC): attack defense wisdom speed, then AP heat cold darkness light thunder
    std::array<uint32_t, 9> levels{};
    uint32_t buff = 0, buff2 = 0;       // fighter +0x160 (the support buff), +0x158 (the status)
    uint32_t type = 0, crit_level = 0;  // species +0x44, +0x3B
    int32_t hp = 0, max_hp = 0;
};
struct DamageResult {
    int32_t amount = 0;  // what the HP loses (negative heals); with no_damage, the x below 1
    bool no_damage = false, guard = false, critical = false;
};

// Steps 3 to 7 of the damage (rom-facts "Luta", "A conta"), for a physical or special move. `field` is the battle's
// field, `adjust` the battle's general adjustment (100), the draws 0..102 from channel 216. With no_damage the draws
// are not used: the caller does not draw them, as the original. guard: the attacker gets status 2 (the original also
// needs its +0x150 to be 0, a flag not modeled).
DamageResult damage(const BattleTables&, const FighterState& attacker, const FighterState& target, const Move&,
                    uint32_t field, int32_t adjust, uint32_t crit_draw, uint32_t variation_draw);
// Step 9's status: whether the move's status lands with `draw` (0..102), for a hit that did damage on a target still
// standing. The chance is the table's entry at the attack level minus a level of the target, kept within ±4.
bool status_lands(const BattleTables&, const FighterState& attacker, const FighterState& target, const Move&,
                  uint32_t draw);
// The nine levels from the values (rom-facts "Níveis"): the last row of the stat table not past each value, 0 below
// row 0. `ap` in the farm's order (heat cold thunder light darkness); the result in the record's order.
std::array<uint32_t, 9> battle_levels(const Rules&, uint32_t attack, uint32_t defense, uint32_t wisdom,
                                      uint32_t speed, const std::array<int32_t, 5>& ap);

}  // namespace remake::core
