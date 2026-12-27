#include "cages.hpp"

#include <algorithm>
#include <limits>

#include "health.hpp"
#include "rng.hpp"

namespace remake::core {

namespace {

constexpr uint32_t kTop = 100;           // stress and bond
constexpr uint32_t kCoward = 7, kSelfish = 1, kLazy = 3;  // natures (record +0x18)
constexpr uint32_t kBigStage = 5, kBigNeeds = 3;          // ov018:0x0211C560: an Ultimate or a Mega, and what it needs
constexpr uint32_t kZoo = 24, kRanch = 25;                // kinds that feed and clean (their texts; arm9:0x020843CC)
constexpr uint32_t kContagion = 20;                       // percent for each sick mate
// The idle reactions (ov018:0x0211F080 draws one; tables at ov018:0x0212FF10), at the rhythm measured in the original
// over 390 ticks (invented: docs/desenho-remake-fazenda.md, "Regras").
constexpr uint32_t kCowardEvery = 24, kSelfishEvery = 56, kLazyEvery = 35, kLikedEvery = 78;

void raise(uint32_t& v, uint32_t by) { v = std::min(v + by, kTop); }
void lower(uint32_t& v) { v = v ? v - 1 : 0; }

const Facility* owned(const Farm& f, std::string_view id) {
    const auto it = std::find_if(f.facilities.begin(), f.facilities.end(), [&](const Facility& c) { return c.id == id; });
    return it != f.facilities.end() ? &*it : nullptr;
}
Facility* owned(Farm& f, std::string_view id) { return const_cast<Facility*>(owned(std::as_const(f), id)); }

// A timer that runs while `on` and falls while not; true (and back to 0) when it passes `top`.
bool timer(uint32_t& v, bool on, uint32_t top) {
    if (!on) {
        lower(v);
        return false;
    }
    if (++v <= top) return false;
    v = 0;
    return true;
}

// What a mate is worth to the bond (ov018:0x0211C560): the same species 3, the same families 2, an opposed nature
// (ov018:0x0211E100) or family (ov018:0x0211E150) 0, any other 1.
uint32_t mate_worth(const Digimon& a, const Digimon& b, const GrowthData* growth) {
    if (a.species == b.species) return 3;
    const Species* sa = growth ? growth->species_for(a.species, a.stage) : nullptr;
    const Species* sb = growth ? growth->species_for(b.species, b.stage) : nullptr;
    const uint32_t fa = sa ? sa->families : 0, fb = sb ? sb->families : 0;
    if (sa && sb && fa == fb) return 2;
    if (a.nature == (b.nature ^ 1)) return 0;
    for (const auto& [one, other] : {std::pair{0x01u, 0x10u}, {0x02u, 0x04u}, {0x08u, 0x20u}, {0x40u, 0x80u}})
        if (((fa & one) && (fb & other)) || ((fa & other) && (fb & one))) return 0;
    return 1;
}

// What a stretch of company gives: for each mate, the sum so far.
uint32_t company_bond(const Farm& f, uint32_t index, const GrowthData* growth) {
    const std::string_view here = cage_of(f, index, growth);
    uint32_t sum = 0, bond = 0;
    for (uint32_t i = 0; i < f.digimon.size(); i++) {
        if (i == index || cage_of(f, i, growth) != here) continue;
        sum += mate_worth(f.digimon[index], f.digimon[i], growth);
        bond += sum;
    }
    return bond;
}

}  // namespace

std::string_view cage_of(const Farm& f, uint32_t index, const GrowthData* growth) {
    const Digimon& d = f.digimon[index];
    if (d.resting && growth)
        if (const Facility* bed = infirmary_of(f, *growth)) return bed->id;
    return d.home;
}

bool keeps(const FacilityKind& kind) { return kind.index == kZoo || kind.index == kRanch; }

uint32_t living_in(const Farm& f, std::string_view id, const GrowthData* growth) {
    uint32_t n = 0;
    for (uint32_t i = 0; i < f.digimon.size(); i++) n += cage_of(f, i, growth) == id;
    return n;
}

CageState cage_state(const Farm& f, uint32_t index, const GrowthData* growth) {
    CageState s;
    const Digimon& d = f.digimon[index];
    const std::string_view here = cage_of(f, index, growth);
    for (uint32_t i = 0; i < f.digimon.size(); i++) {
        if (i != index && cage_of(f, i, growth) != here) continue;
        s.living++;
        s.sick_mates += i != index && f.digimon[i].sick;
    }
    s.alone = d.nature == kCoward && s.living < 2;
    const FacilityKind* kind = growth ? growth->facility(here) : nullptr;
    if (!kind) return s;
    s.capacity = kind->capacity;
    s.crowded = s.capacity && s.living > s.capacity;
    s.cramped = s.capacity && d.stage >= kBigStage && s.capacity < kBigNeeds;
    const Species* species = growth->species().find(d.species);
    s.liked = species && (species->families & kind->likes);
    s.kept = keeps(*kind);
    return s;
}

uint32_t cells_of(const FacilityKind& kind) { return (kind.capacity + 1) / 2; }  // arm9:0x0204F4C0

uint32_t plot_cells(const Farm& f, const GrowthData& growth) {
    const auto& ranks = growth.rules().ranks;
    const uint32_t cells = ranks.empty() ? 0 : ranks[std::min<size_t>(f.rank, ranks.size() - 1)].cells;
    if (cells == 0) return std::numeric_limits<uint32_t>::max();
    const FacilityKind* room = growth.facility(kWaitingRoom);
    const uint32_t taken = room ? cells_of(*room) : 0;
    return cells > taken ? cells - taken : 0;
}

uint32_t used_cells(const Farm& f, const GrowthData& growth) {
    uint32_t used = 0;
    for (const Facility& c : f.facilities)
        if (c.placed && c.id != kWaitingRoom)
            if (const FacilityKind* kind = growth.facility(c.id)) used += cells_of(*kind);
    return used;
}

const CageGood* cage_good(const ShopData& shop, const GrowthData& growth, std::string_view id) {
    const FacilityKind* kind = growth.facility(id);
    if (!kind) return nullptr;
    const auto it = std::find_if(shop.cages().begin(), shop.cages().end(),
                                 [&](const CageGood& c) { return c.kind == kind->index; });
    return it != shop.cages().end() ? &*it : nullptr;
}

uint32_t upgrade_price(const CageGood& good, uint32_t level) {
    return level == 0 ? good.upgrade : 2 * good.upgrade - good.upgrade / 2;
}

std::optional<uint32_t> upgrade_rank(const GrowthData& growth, uint32_t level) {
    const auto& ranks = growth.rules().ranks;
    for (uint32_t r = 0; r < ranks.size(); r++)
        if (level + 1 < ranks[r].cage_levels) return r;  // arm9:0x0208AC78
    return std::nullopt;
}

CageRefusal can_buy_cage(const Farm& f, const ShopData& shop, const GrowthData& growth, std::string_view id) {
    if (id == kWaitingRoom) return CageRefusal::Fixed;
    const CageGood* good = cage_good(shop, growth, id);
    if (!good) return CageRefusal::NoSuchCage;
    if (owned(f, id)) return CageRefusal::Owned;
    if (!opened(f, good->unlock, good->value, good->title)) return CageRefusal::NotOnSale;
    return good->price > f.money ? CageRefusal::NoMoney : CageRefusal::None;
}

CageRefusal buy_cage(Farm& f, const ShopData& shop, const GrowthData& growth, std::string_view id) {
    if (const CageRefusal why = can_buy_cage(f, shop, growth, id); why != CageRefusal::None) return why;
    f.money -= cage_good(shop, growth, id)->price;
    f.facilities.push_back(Facility{std::string(id), 0, false});
    place_cage(f, growth, id);  // stored when it does not fit
    return CageRefusal::None;
}

CageRefusal can_upgrade_cage(const Farm& f, const ShopData& shop, const GrowthData& growth, std::string_view id) {
    if (id == kWaitingRoom) return CageRefusal::Fixed;
    const CageGood* good = cage_good(shop, growth, id);
    if (!good) return CageRefusal::NoSuchCage;
    const Facility* cage = owned(f, id);
    if (!cage) return CageRefusal::NotOwned;
    if (cage->level >= kTopCageLevel) return CageRefusal::TopLevel;
    const std::optional<uint32_t> rank = upgrade_rank(growth, cage->level);
    if (!rank || f.rank < *rank) return CageRefusal::RankTooLow;
    return upgrade_price(*good, cage->level) > f.money ? CageRefusal::NoMoney : CageRefusal::None;
}

CageRefusal upgrade_cage(Farm& f, const ShopData& shop, const GrowthData& growth, std::string_view id) {
    if (const CageRefusal why = can_upgrade_cage(f, shop, growth, id); why != CageRefusal::None) return why;
    Facility* cage = owned(f, id);
    f.money -= upgrade_price(*cage_good(shop, growth, id), cage->level);
    cage->level++;
    return CageRefusal::None;
}

CageRefusal can_place_cage(const Farm& f, const GrowthData& growth, std::string_view id) {
    const Facility* cage = owned(f, id);
    if (!cage) return CageRefusal::NotOwned;
    if (cage->placed) return CageRefusal::Already;
    const FacilityKind* kind = growth.facility(id);
    const uint64_t needs = uint64_t(used_cells(f, growth)) + (kind ? cells_of(*kind) : 0);
    return needs > plot_cells(f, growth) ? CageRefusal::NoSpace : CageRefusal::None;
}

CageRefusal place_cage(Farm& f, const GrowthData& growth, std::string_view id) {
    if (const CageRefusal why = can_place_cage(f, growth, id); why != CageRefusal::None) return why;
    const auto at = f.facilities.begin() + (owned(f, id) - f.facilities.data());
    at->placed = true;
    std::rotate(at, at + 1, f.facilities.end());  // after those already there: they stay where they are in the field
    return CageRefusal::None;
}

CageRefusal can_store_cage(const Farm& f, std::string_view id) {
    if (id == kWaitingRoom) return CageRefusal::Fixed;
    const Facility* cage = owned(f, id);
    if (!cage) return CageRefusal::NotOwned;
    return cage->placed ? CageRefusal::None : CageRefusal::Already;
}

CageRefusal store_cage(Farm& f, const GrowthData& growth, std::string_view id) {
    if (const CageRefusal why = can_store_cage(f, id); why != CageRefusal::None) return why;
    owned(f, id)->placed = false;
    // ov015: a Digimon whose cage is not on the plot goes to the kind 35; the waste with it is the remake's
    for (Digimon& d : f.digimon)
        if (d.home == id) d.home = kWaitingRoom;
    for (Waste& w : f.waste)
        if (w.cage == id) w.cage = kWaitingRoom;
    if (!infirmary_of(f, growth))
        for (Digimon& d : f.digimon) d.resting = false;
    return CageRefusal::None;
}

CageRefusal move_home(Farm& f, uint32_t index, std::string_view id) {
    if (index >= f.digimon.size()) return CageRefusal::NoSuchDigimon;
    const Facility* cage = owned(f, id);
    if (!cage || !cage->placed) return CageRefusal::NoSuchCage;
    if (f.digimon[index].home == id) return CageRefusal::Already;
    f.digimon[index].home = cage->id;
    return CageRefusal::None;
}

void cage_tick(Farm& f, int32_t index, const GrowthData* growth) {
    Digimon& d = f.digimon[size_t(index)];
    if (d.stage == 0) return;
    const CageState s = cage_state(f, uint32_t(index), growth);
    if (s.kept) {
        const std::string_view here = cage_of(f, uint32_t(index), growth);
        std::erase_if(f.waste, [&](const Waste& w) { return w.cage == here; });
        if (rotten(d)) drop_food(d);
        // when, and from the stock: invented, docs/desenho-remake-fazenda.md, "Regras"
        if (d.satiety < kHungryBelow && d.food_on_floor == 0) f.feed(uint32_t(index));
    }
    if (timer(d.crowded, s.crowded, kCageTimer)) raise(d.stress, s.living - s.capacity);
    if (timer(d.cramped, s.cramped, kCageTimer)) raise(d.stress, 1);
    if (timer(d.lonely, s.alone, kCageTimer)) raise(d.stress, 1);
    if (timer(d.company, s.living > 1, kCompanyTimer)) raise(d.bond, company_bond(f, uint32_t(index), growth));
    if (!d.sick && timer(d.exposed, s.sick_mates > 0, kExposedTimer) &&
        Rng{f.rng}.below(100) < kContagion * s.sick_mates)
        d.stress = kTop;  // and the health's tick makes it sick
    if (d.resting) return;  // in the infirmary's bed it does not idle
    if (d.nature == kCoward && d.stage_clock % kCowardEvery == 0) raise(d.stress, 1);
    if (d.nature == kSelfish && d.stage_clock % kSelfishEvery == 0) raise(d.stress, 1);
    if (d.nature == kLazy && d.stage_clock % kLazyEvery == 0) lower(d.stress);
    if (s.liked && d.stage_clock % kLikedEvery == 0) lower(d.stress);
}

void cage_pass(Farm& f, int32_t index, uint32_t units, const GrowthData* growth) {
    Digimon& d = f.digimon[size_t(index)];
    if (d.stage == 0) return;
    const CageState s = cage_state(f, uint32_t(index), growth);
    if (s.kept) d.since_waste = 0;
    if (s.living > 1) {
        d.company += units;
        const uint32_t times = d.company / kCompanyTimer;  // the original's x 12 is left out (the design, "Regras")
        d.company %= kCompanyTimer;
        if (times) raise(d.bond, company_bond(f, uint32_t(index), growth) * times);
    }
    if (d.sick || s.sick_mates == 0) return;
    d.exposed += units;
    if (d.exposed <= kExposedTimer) return;
    const uint32_t chance = kContagion * (s.sick_mates + 4 * (d.exposed / kExposedTimer) - 1);
    d.exposed %= kExposedTimer;
    if (Rng{f.rng}.below(100) < chance) d.stress = kTop;
}

}  // namespace remake::core
