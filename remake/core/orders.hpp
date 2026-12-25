// The orders' numbers (docs/desenho-remake-ordens.md): the original has no orders (an auto-battle: docs/rom-facts.md
// and the route's pictures), so every number here is the remake's.
#pragma once

#include <array>
#include <cstdint>

namespace remake::core {

// The team's meter: invented: docs/desenho-remake-ordens.md, "O medidor"
inline constexpr uint32_t kMeterMax = 100, kMeterStart = 30;
inline constexpr uint32_t kMeterTicksPerPoint = 30;  // +2 a second
inline constexpr uint32_t kMeterHitTaken = 6, kMeterHitLanded = 3;
// The orders, in OrderKind's order (focus, strong, retreat, cheer): invented: docs/desenho-remake-ordens.md, "As ordens"
inline constexpr std::array<uint32_t, 4> kOrderCost = {40, 60, 30, 50};
inline constexpr uint32_t kFocusTicks = 600, kRetreatTicks = 180;
// The chance in 100 that a nature ignores each order (the record's +0x18, 0 to 7, text 452 + n): invented, after the
// original's names: docs/desenho-remake-ordens.md, "A obediência pela natureza"
inline constexpr std::array<std::array<uint32_t, 4>, 8> kIgnoreChance = {{
    {0, 0, 0, 0},     // docile
    {40, 10, 30, 0},  // selfish
    {10, 0, 50, 0},   // hasty
    {30, 40, 0, 10},  // lazy
    {0, 10, 10, 0},   // zealous
    {20, 20, 20, 30}, // cool
    {10, 0, 60, 0},   // bold
    {30, 40, 0, 0},   // cowardly
}};
// The orders' own generator: splitmix64 from the battle's seed with this salt ("orders"), so the battle's own draws are
// the same whatever the orders do (invented: docs/plano-remake-ordens.md)
inline constexpr uint64_t kOrderSeedSalt = 0x6F72646572730000ull;

}  // namespace remake::core
