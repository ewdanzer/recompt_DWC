// Entering a battle and its end on the farm (docs/desenho-remake-batalha.md, "Recompensas", "Títulos", "Luta
// livre", "Rank"): today's offers, the refusals, the battle's setup from the farm, and at the end the fee, the
// rewards of ov019:0x02115C90, the injury at home, the prize, the title, the rank and the farm's minutes.
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "battle.hpp"
#include "battle_data.hpp"
#include "farm.hpp"
#include "growth_data.hpp"

namespace remake::core {

enum class EntryRefusal { None, NoSuchOffer, NotToday, Closed, NoTeam, TooMany, Repeated, NoSuchDigimon, IsEgg,
                          Unwell, Resting, Stage, NoBattleData, NoMoney, NoData };

inline constexpr uint32_t kFirstBattleStage = 2;  // ov010:0x0211798C: a Digimon of stage 2 or more can fight
inline constexpr uint32_t kTopTitleRank = 7;      // ov008:0x02114B48 raises the rank only below 7
// arm9:0x020CD608: the table's indices 0 to 60 are the year's titles; 61 is the tutorial's battle (fee 0, prize 2 500),
// fought once by the tutorial, which the remake does not have: it is never offered nor entered
inline constexpr uint32_t kYearTitles = 61;

struct Offer {
    std::string id;  // a title's id, or "free:<k>": the k-th team of today's free list (singles, then triples)
    bool title = false;
    std::string name;
    uint32_t fee = 0, prize = 0, team_size = 3, opponents = 3, min_stage = 0, max_stage = 7, field = 0;
    bool won_this_year = false;
    bool operator==(const Offer&) const = default;
};

// Today's free list: BattleData::draw_free_list with a generator seeded by the date (year and day), so it is the
// same all day and needs no saving (the original draws it at the day's change and keeps it).
FreeList free_list(const Farm&, const BattleData&);
// Today's titles open to the rank (rank / 2 ≥ group, arm9:0x02088998), in table order, then the free teams; a title
// past kYearTitles is not one of them.
std::vector<Offer> offers(const Farm&, const BattleData&);
// Checked in this order: data not loaded (NoData), offer, today, the time window, empty, over team_size, repeated
// index, then per Digimon (no such, egg, injured/sick/near death, resting, stage, species without battle data),
// then money.
EntryRefusal can_enter(const Farm&, const BattleData&, std::string_view offer, const std::vector<uint32_t>& team);
// The battle as it would start now: the team's values and SP, the opponents from the table, the seed peeked from a
// copy of farm.rng (decision 10): the farm does not change. nullopt and `why` when can_enter refuses.
std::optional<BattleSetup> prepare(const Farm&, const BattleData&, std::string_view offer,
                                   const std::vector<uint32_t>& team, const std::vector<Strategy>& strategies,
                                   EntryRefusal& why);
// The farm's minutes a battle of `ticks` takes (rom-facts "Relógio da fazenda na luta"): one per 25 frames from the
// scene's opening to after the end (the counter's frames and about 600 more), then 19 to the base.
uint32_t battle_minutes(uint32_t ticks);
// The end of a battle, at once: farm.rng consumed by the seed, the fee charged, the rewards (apply_result), the
// injury at home (arm9:0x0205F3F0), prize and title on a win, the rank, then the battle's minutes through
// Farm::step with `growth`. Events in that order. Refused (NotEntered, the farm unchanged) when the entry can no
// longer be made. `after_rewards`, when given, gets the player's fighters' records (one per setup.sides[0], in order)
// as the battle left them, before its minutes run: a deadline there may evolve them or turn them back into eggs.
CommandResult finish(Farm&, const BattleData&, const GrowthData&, std::string_view offer, const BattleSetup&,
                     const BattleResult&, std::vector<Digimon>* after_rewards = nullptr);
// The rewards of ov019:0x02115C90 for each Digimon of the player in the result.
void apply_result(Farm&, uint32_t kind, int32_t round, const BattleResult&, std::vector<Event>&);
// The fame a win gives by the battle's kind (ov019:0x02116180): 0 by the round (3, then 10), 1 a title 3, 2 the free
// battle 1, others nothing.
uint32_t fame_for(uint32_t kind, int32_t round);

}  // namespace remake::core
