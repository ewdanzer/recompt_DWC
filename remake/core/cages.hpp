// The cages of the farm: where each Digimon lives, what the plot holds, buying and upgrading, and the rules of who lives
// with whom (docs/desenho-remake-fazenda.md; docs/rom-facts.md, "Cercados e fazenda").
#pragma once
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "farm.hpp"
#include "growth_data.hpp"
#include "shop.hpp"

namespace remake::core {

inline constexpr uint32_t kCageTimer = 180;     // ov018:0x0211C560: past it, a point of stress for the cage
inline constexpr uint32_t kCompanyTimer = 720;  // past it, the bond with the mates
inline constexpr uint32_t kExposedTimer = 240;  // past it, a sick mate may pass it on
inline constexpr uint32_t kTopCageLevel = 2;    // cage byte +0x61

// The cage it is in now: its home, or the farm's infirmary while it rests (with `growth`).
std::string_view cage_of(const Farm&, uint32_t digimon, const GrowthData* growth);

struct CageState {
    uint32_t living = 0;    // all in the cage, itself and eggs too
    uint32_t capacity = 0;  // 0: no limit known
    uint32_t sick_mates = 0;
    bool crowded = false;   // more than fit
    bool cramped = false;   // an Ultimate or a Mega where less than 3 fit
    bool alone = false;     // a coward with no mate
    bool liked = false;     // one of its families likes the cage
    bool kept = false;      // the Zoo and the Ranch feed and clean by themselves
};
CageState cage_state(const Farm&, uint32_t digimon, const GrowthData* growth);
// Whether its kind feeds and cleans by itself (the Zoo and the Ranch).
bool keeps(const FacilityKind&);
// How many live in the cage `id` (cage_of).
uint32_t living_in(const Farm&, std::string_view id, const GrowthData* growth);

// The plot, without the Waiting Room's cells: what the rank gives (no limit when the rules do not say) and what the
// placed cages take.
uint32_t cells_of(const FacilityKind&);  // capacity / 2
uint32_t plot_cells(const Farm&, const GrowthData&);
uint32_t used_cells(const Farm&, const GrowthData&);

// Fixed: the Waiting Room is not bought, upgraded nor stored. RankTooLow: the next level needs a higher rank.
enum class CageRefusal { None, NoSuchCage, NoSuchDigimon, NotOnSale, Owned, NotOwned, NoMoney, RankTooLow, TopLevel,
                         NoSpace, Fixed, Already };

const CageGood* cage_good(const ShopData&, const GrowthData&, std::string_view id);
// To the level after `level`: P, then 2P - P/2 (ov017).
uint32_t upgrade_price(const CageGood&, uint32_t level);
// The first rank that allows the level after `level`; nullopt when none does.
std::optional<uint32_t> upgrade_rank(const GrowthData&, uint32_t level);

CageRefusal can_buy_cage(const Farm&, const ShopData&, const GrowthData&, std::string_view id);
CageRefusal buy_cage(Farm&, const ShopData&, const GrowthData&, std::string_view id);  // on the plot when it fits
CageRefusal can_upgrade_cage(const Farm&, const ShopData&, const GrowthData&, std::string_view id);
CageRefusal upgrade_cage(Farm&, const ShopData&, const GrowthData&, std::string_view id);
CageRefusal can_place_cage(const Farm&, const GrowthData&, std::string_view id);
CageRefusal place_cage(Farm&, const GrowthData&, std::string_view id);
CageRefusal can_store_cage(const Farm&, std::string_view id);
// Who lives there, and the waste, go to the Waiting Room; without an infirmary left, those resting wake.
CageRefusal store_cage(Farm&, const GrowthData&, std::string_view id);
CageRefusal move_home(Farm&, uint32_t digimon, std::string_view id);  // a full cage takes one more, as the original's

// One tick of the day, before the health's (care.cpp), and a night's or a battle's units (arm9:0x020843CC).
void cage_tick(Farm&, int32_t index, const GrowthData* growth);
void cage_pass(Farm&, int32_t index, uint32_t units, const GrowthData* growth);

}  // namespace remake::core
