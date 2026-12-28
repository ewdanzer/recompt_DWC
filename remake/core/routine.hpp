// The farm's machines (invented: docs/desenho-remake-rotina.md and docs/desenho-remake-treinador.md): the feeder and the
// cleaner, which go round all the cages at set times of the day, and the trainer, which trains whoever has a plan.
#pragma once
#include <array>
#include <cstdint>
#include <string_view>
#include <vector>

#include "farm.hpp"
#include "growth_data.hpp"

namespace remake::core {

enum class Machine { Feeder, Cleaner, Trainer };
inline constexpr uint32_t kTopMachine = 3;
// The rounds, minutes of the day: a machine of level n does the first n.
using Rounds = std::array<uint32_t, kTopMachine>;
inline constexpr Rounds kRounds = {8 * 60, 18 * 60, 13 * 60}, kTrainerRounds = {10 * 60, 16 * 60, 20 * 60};
constexpr const Rounds& rounds_of(Machine m) { return m == Machine::Trainer ? kTrainerRounds : kRounds; }

uint32_t machine_level(const Farm&, Machine);
// Bought and not turned off: what does its rounds.
bool runs(const Farm&, Machine);
// Turns it on or off; false for one not bought. The level stays, and a round missed while off is not made up for.
bool set_running(Farm&, Machine, bool on);
// What the level after `level` (0..2) costs, and the rank it needs.
uint32_t machine_price(Machine, uint32_t level);
uint32_t machine_rank(uint32_t level);

// Checked in this order.
enum class MachineRefusal { None, TopLevel, RankTooLow, NoMoney };
MachineRefusal can_improve(const Farm&, Machine);
MachineRefusal improve(Farm&, Machine);  // buys it, or its next level

// Why the trainer does not train a Digimon now, in this order: NoPlan, CannotTrain (train() would refuse), Starving
// (satiety 0), Stressed or Tired. A tired one rests in the session's place: kTrainerRest less fatigue.
inline constexpr uint32_t kTrainerStress = 50, kTrainerTired = 30, kTrainerRest = 5;
enum class PlanRefusal { None, NoPlan, CannotTrain, Starving, Stressed, Tired };
PlanRefusal plan_refusal(const Farm&, uint32_t digimon, const GrowthData&);
// Sets the cage where the trainer trains it, or takes it away (""). Refused as train() would for who or where:
// NoSuchDigimon, NoSuchFacility, IsEgg, NoTraining.
Refusal set_plan(Farm&, uint32_t digimon, std::string_view facility, const GrowthData&);

// The round of this minute of the day, if a machine has one: the cleaner first, then the feeder, then the trainer (which
// needs `growth`). FeederEmpty, once, when there was someone to feed and no food; RoutineTrained, once, when it trained.
void routine_minute(Farm&, std::vector<Event>& events, const GrowthData* growth);
// Back from a battle or a hunt that began at the minute `left_at` of the day (`night`: another day began meanwhile): one
// round for those missed, of both days. After the night's pass, so that its mess goes too.
void routine_missed(Farm&, uint32_t left_at, bool night, std::vector<Event>& events, const GrowthData& growth);

}  // namespace remake::core
