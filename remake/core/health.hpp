// Stress, sickness, injury and the edge of death (docs/rom-facts.md, "Saúde e estresse"; docs/desenho-remake-cuidado-
// completo.md). The commands (feed_protein, cure, pet) are Farm's.
#pragma once
#include <string_view>
#include <cstdint>
#include <optional>
#include <vector>

#include "farm.hpp"
#include "growth_data.hpp"

namespace remake::core {

inline constexpr uint32_t kNeglectTop = 1200;    // untreated or starving this long: near death (0x0211C560: 60 x 20)
inline constexpr uint32_t kDyingTop = 1440;      // near death past this: gone (ov018:0x0211E034: 60 x 24)
inline constexpr uint32_t kRotAfter = 1440;      // ov018:0x02113B0C: a portion's life
inline constexpr uint32_t kHungryBelow = 3;      // +0x18C counts below it
inline constexpr uint32_t kBoostTop = 5;         // +0x4C
inline constexpr uint32_t kPettingTicks = 30;    // one petting: an hour (invented: the design, "Carinho")

// The food on its floor has gone bad.
bool rotten(const Digimon&);
// The portions of food on its floor, the one it has begun included.
uint32_t portions_of(const Digimon&);
// Takes the food on its floor away, and the meal it was eating with it.
void drop_food(Digimon&);
// What bothers it at home: the cage's waste and the portions gone bad of all who live there.
uint32_t dirt_of(const Farm&, uint32_t digimon);
uint32_t dirt_in(const Farm&, std::string_view cage);  // the same by the cage's ID
// Out of 100 (ov018:0x0211DE98; tables ov018:0x0212DFF8 and ov018:0x0212DFC0); 0 for an egg.
uint32_t cure_chance(Cure, uint32_t stage);
// Its HP alone keeps it near death: it leaves by itself as the HP comes back.
bool weak_only(const Digimon&);
// The minutes on the clock until its state gets worse if nothing is done: near death (sick, injured, or hungry with
// nothing to eat, when that comes before the night), or gone (from near death). nullopt when nothing runs.
std::optional<uint32_t> minutes_to_worse(const Farm&, uint32_t digimon);

// One tick of the day (care.cpp, tick_minute). With `growth`, one near death for too long goes back to an egg.
void health_tick(Farm&, int32_t index, std::vector<Event>& events, const GrowthData* growth);
// The night's units, or a battle's when the base opens again (arm9:0x020843CC).
void health_pass(Farm&, int32_t index, uint32_t units, bool night);
// A point of satiety eaten (ov018:0x0211FECC): called before the food on the floor goes down.
void health_bite(Digimon&);

}  // namespace remake::core
