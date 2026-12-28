// The hunt on the farm (docs/desenho-remake-caca.md): the gates as the farm sees them now, the night at each, the hunt's
// time, the partner, entering, the wild Digimon, the session with its fights and scans, and the hunt's end.
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "farm.hpp"
#include "growth_data.hpp"
#include "hunt_data.hpp"
#include "battle.hpp"
#include "battle_data.hpp"
#include "rng.hpp"
#include "shop.hpp"

namespace remake::core {

// The hunt lasts min(480, 1320 - now) minutes (desenho, "O tempo": probed); the remake refuses fewer than 30 (invented:
// docs/desenho-remake-caca.md, "Pouco tempo").
inline constexpr uint32_t kHuntMinMinutes = 30, kHuntMaxMinutes = 480;

struct GateView {
    std::string id;
    uint32_t index = 0, fee = 0;
    bool open = false, night = false;
    Unlock unlock = Unlock::Always;
    uint32_t value = 0;
    std::string title;
};

// The gates in table order, open or not and day or night now.
std::vector<GateView> gates(const Farm&, const HuntData&);
// Where a species lives: a gate and, for its days [0] and its nights [1], the seasons whose list has it (bit 0 spring).
struct Habitat {
    const Gate* gate = nullptr;  // of the HuntData
    std::array<uint8_t, 2> seasons{};
};
// In table order, open or not; the odds do not count.
std::vector<Habitat> habitats(const HuntData&, std::string_view species);
// Night at the gate in this minute of the day: the world turns once in the played day (07:00 to 22:00) and the gate is on
// its dark half (invented, after the globe of ov012:0x02114C10: docs/desenho-remake-caca.md, "A noite").
bool is_night(const Gate&, uint32_t minute_of_day);
// The hunt's minutes from this minute of the day: 0 outside 07:00..22:00.
uint32_t hunt_minutes(uint32_t minute_of_day);

// A Digimon that can fight (docs/desenho-remake-caca.md, "Revisão de 2026-12-25"): its species has battle data, which
// no egg and no Baby has. A wild one that cannot is scanned without a fight.
bool can_fight(const Digimon&, const SpeciesTable&);
// One of the farm's that can go along as the partner: it can fight and the farm's own battles would take it, so not
// injured, sick, near death nor resting (as titles.cpp can_enter's Unwell and Resting).
bool can_partner(const Digimon&, const SpeciesTable&);
// The farm's Digimon that can be the partner, by index, in order.
std::vector<uint32_t> partners(const Farm&, const SpeciesTable&);

enum class HuntRefusal { None, NoData, NoSuchGate, Closed, TooLate, NoMoney, NoPartner };
// Checked in this order; the fee is only charged by begin_hunt, after them all. `partner` is the farm's index of the
// Digimon that goes along, -1 for the first that can; NoPartner when it cannot be the partner or there is none.
HuntRefusal can_hunt(const Farm&, const HuntData*, const SpeciesTable&, std::string_view gate, int32_t partner);

// The original's Petimon (species 0x13), which a gate creates only one time in ten (ov000:0x021216A4).
inline constexpr uint32_t kPetimonIndex = 19;
// The species a gate's list creates, in order, with the herds' copies right after the one that pulled them
// (ov000:0x021216A4); empty for an empty list.
std::vector<std::string> draw_wild(const WildList&, const SpeciesTable&, Rng&);
// A wild Digimon's record (arm9:0x020618E8): each stat from its level's row and a draw below half the step to the next
// row, the AP at their range's low end as a hatching, HP and TP full, a drawn nature; the farm's counters at zero.
Digimon wild_record(const Species&, const GrowthData&, Rng&);

// The hunt's memory card: 5 slots, and 32 G at least, the smallest card of the original (texts 440-442); the farm's
// largest gives the hunt its own (shop.hpp card_capacity: docs/desenho-remake-loja.md, "O cartão").
inline constexpr uint32_t kCardSlots = 5, kCardCapacity = 32;

struct Wild {
    Digimon record;
    bool caught = false;
    WildStatus status = WildStatus::None;  // the scene ends it when its time passes (clear_status)
    bool operator==(const Wild&) const = default;
};

// What a fight takes of the hunt's clock (invented: docs/desenho-remake-caca.md, "Revisão de 2026-12-25").
inline constexpr uint32_t kFightMinutes = 10;

enum class HuntAction { None, Over, NoSuchWild, Caught, TooStrong, Down, NoFight, NoPartner, PartnerDown, NotDown, CardFull,
                        FuseLit, NoItem, NotNight, NoOne, Crowded, Touched, TooBig };

// What an item did to a wild Digimon: its HP and status after it.
struct ItemHit {
    uint32_t wild = 0, hp = 0;
    bool down = false;
    WildStatus status = WildStatus::None;
    bool operator==(const ItemHit&) const = default;
};

// An item put on the ground; where it is and for how long is the scene's.
struct GroundItem {
    std::string id;
    bool spent = false;             // gone off, eaten or sprung
    std::vector<uint32_t> touched;  // wires: the wild ones it has acted on
    bool operator==(const GroundItem&) const = default;
};

// The most wild Digimon on the field a light can bring it to (invented: docs/plano-remake-itens-chao.md).
inline constexpr uint32_t kMostWild = 30;

// One hunt under way (docs/desenho-remake-caca.md, "Caminhos considerados", 1, and "Revisão de 2026-12-25"): the gate's
// wild Digimon, the hunt's clock, the card and the partner; the scene tells it what happened. Its own generator (rng)
// draws everything, from the seed begin_hunt took of the farm's. A wild Digimon at HP 0 is down.
class HuntSession {
public:
    std::string gate;
    bool night = false;
    uint32_t season = 0, left_at = 0, minutes_total = 0, minutes_left = 0;
    uint32_t max_stage = 0;  // the rank's: a wild above it is too strong to fight or scan (invented)
    std::vector<Wild> wild;
    std::vector<uint32_t> card;  // indexes into wild, in capture order
    int32_t partner = -1;        // the farm's index of the Digimon along
    uint32_t partner_tp = 0;     // its TP, from fight to fight (the farm's record does not change)
    bool partner_down = false;   // it fell in a fight and fights no more in this hunt
    uint64_t rng = 0;
    uint32_t card_capacity = kCardCapacity;  // G
    std::string bomb;  // the bomb thrown and not gone off yet: no fight, scan or item until then

    bool over() const { return minutes_left == 0; }
    uint32_t card_used(const SpeciesTable&) const;  // G
    // The hunt's minutes; at 0 the hunt is over.
    void tick(uint32_t minutes);
    // The fight with `wild`, 1 against 1: refused (nullopt and `why`) Over, FuseLit, NoSuchWild, Caught, TooStrong, Down, NoFight
    // (a species without battle data), NoPartner (the partner is not on `farm` or cannot fight), PartnerDown. Side 0 is
    // the partner as player_side makes it (the HP full), with partner_tp; side 1 the wild one with the HP it has; the free
    // battles' field and kind; the seed one next() of the session's generator. The clock does not move until end_fight.
    // Its status goes into the fight (asleep or stunned: 3, it loses its first action; blind: 2, fear) and ends here.
    std::optional<BattleSetup> fight(uint32_t wild, const Farm&, const BattleData&, HuntAction& why);
    HuntAction fight_refusal(uint32_t wild, const Farm&, const SpeciesTable&) const;  // fight()'s, without fighting
    // The fight's end: the wild one keeps `wild_hp` (0: down), the partner's TP comes from the result and a fallen
    // partner is down; then kFightMinutes pass. Nothing for an index out of the list.
    void end_fight(uint32_t wild, const BattleResult&, uint32_t wild_hp);
    // `wild` to the card: refused Over, FuseLit, NoSuchWild, Caught, TooStrong, NotDown (standing and able to fight: a Baby is
    // scanned standing), CardFull (5 slots, or past card_capacity with the species' size).
    HuntAction scan(uint32_t wild, const SpeciesTable&);
    HuntAction scan_refusal(uint32_t wild, const SpeciesTable&) const;  // scan()'s, without scanning
    // An aimed item of the kit (docs/desenho-remake-loja.md, "Tiros e bombas"): one is spent from `farm`; a shot hits
    // `wild` at once (`hits`), a bomb stays lit (`bomb`) until explode. Refused, nothing spent: Over, FuseLit, NoItem
    // (none left, or not a kit item), NoSuchWild, Caught, TooStrong, Down. The reach is the scene's.
    HuntAction use_item(Farm&, const ShopData&, std::string_view id, int32_t wild, std::vector<ItemHit>& hits);
    HuntAction use_refusal(const Farm&, const ShopData&, std::string_view id, int32_t wild) const;
    // The lit bomb goes off on those of `near` that it can hurt (standing, not caught, not too strong), each once;
    // nothing without a lit one or once the hunt is over, which puts it out.
    std::vector<ItemHit> explode(const ShopData&, const std::vector<uint32_t>& near);
    void clear_status(uint32_t wild);
    std::vector<GroundItem> ground;  // in the order they were put down
    // A ground item of the kit (docs/plano-remake-itens-chao.md, "Regras fechadas aqui"): one is spent from `farm` and
    // joins `ground`; a light also brings its wild ones, drawn from the gate's list for this night and season (`added`:
    // their indexes). Refused, nothing spent: Over, FuseLit, NoItem (none left, or not a ground item), NotNight, NoOne
    // (a light at a gate whose list is empty now), Crowded (past kMostWild). The room for it is the scene's.
    HuntAction place(Farm&, const ShopData&, const HuntData&, const GrowthData&, std::string_view id,
                     std::vector<uint32_t>& added);
    HuntAction place_refusal(const Farm&, const ShopData&, const HuntData&, std::string_view id) const;
    // `wild` runs into ground[item] (`hit`: its HP and status after it). A wire acts once on each and stays; a mine and a
    // meat are spent; a catch trap is spent and the wild one goes to the card. Refused, nothing changes: Over, NoItem
    // (spent, or a decoy or a light), NoSuchWild, Caught, TooStrong, Down, Touched (a wire again), TooBig (above the
    // trap's stage), CardFull (as scan).
    HuntAction touch(const ShopData&, const SpeciesTable&, uint32_t item, uint32_t wild, ItemHit& hit);
    // The poison's bite, every 3 s of the scene: 3% of the max HP as in battle, one at least (the bite is the scene's to
    // time; it can bring one down). nullopt when the wild one is not poisoned or the hunt is over.
    std::optional<ItemHit> poison(uint32_t wild);
    bool operator==(const HuntSession&) const = default;

private:
    bool card_full(uint32_t wild, const SpeciesTable&) const;
};

// can_hunt, then the fee charged (ov012:0x02117290), the session's seed taken from the farm's generator (one next()),
// the partner (the first that can fight for -1) with its TP, and the wild Digimon of the gate's list for the night and
// the season now, with their records. nullopt and `why` when refused; the farm does not change then.
std::optional<HuntSession> begin_hunt(Farm&, const HuntData&, const GrowthData&, std::string_view gate,
                                      int32_t partner, HuntRefusal& why, uint32_t card_capacity = kCardCapacity);

// A caught Digimon arriving at the farm (docs/desenho-remake-caca.md, "O resto da ficha de quem chega"), as a hatching
// makes a record: the wild one's species, stage, stats, AP and nature, its species' care, HP and TP full, satiety full,
// next_hunger kHungerAfterMeal, everything else 0.
Digimon arrival(const Digimon& wild, const Species&);

enum class FinishRefusal { None, BadKeep, OverCapacity };
// The hunt's end: the minutes it took pass (clock_away_minutes from left_at, then back_at_base: the units and, past
// 22:00, the night), then the card's Digimon at the positions `keep` join the farm (arrival), each with a Caught event,
// after the night. The others are released. BadKeep (a position out of the card or repeated) and OverCapacity (the
// farm after the minutes plus those kept above capacity_of) leave the farm and `events` as they were.
FinishRefusal finish_hunt(Farm&, const GrowthData&, const HuntSession&, const std::vector<uint32_t>& keep,
                          std::vector<Event>& events);

}  // namespace remake::core
