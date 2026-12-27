// The farm's machines (invented: docs/desenho-remake-rotina.md): the feeder and the cleaner, which go round all the
// cages at set times of the day.
#pragma once
#include <array>
#include <cstdint>
#include <vector>

#include "farm.hpp"

namespace remake::core {

enum class Machine { Feeder, Cleaner };
inline constexpr uint32_t kTopMachine = 3;
// The rounds, minutes of the day: a machine of level n does the first n.
inline constexpr std::array<uint32_t, kTopMachine> kRounds = {8 * 60, 18 * 60, 13 * 60};

uint32_t machine_level(const Farm&, Machine);
// What the level after `level` (0..2) costs, and the rank it needs.
uint32_t machine_price(Machine, uint32_t level);
uint32_t machine_rank(uint32_t level);

// Checked in this order.
enum class MachineRefusal { None, TopLevel, RankTooLow, NoMoney };
MachineRefusal can_improve(const Farm&, Machine);
MachineRefusal improve(Farm&, Machine);  // buys it, or its next level

// The round of this minute of the day, if a machine has one: the cleaner first, then the feeder. FeederEmpty, once, when
// there was someone to feed and no food.
void routine_minute(Farm&, std::vector<Event>& events);
// Back from a battle or a hunt that began at the minute `left_at` of the day (`night`: another day began meanwhile): one
// round for those missed, of both days. After the night's pass, so that its mess goes too.
void routine_missed(Farm&, uint32_t left_at, bool night, std::vector<Event>& events);

}  // namespace remake::core
