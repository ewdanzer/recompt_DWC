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
                          Unwell, Resting, Stage, NoBattleData, NoMoney, NoData, NotQualified, NoSuchField, NoCode };

inline constexpr uint32_t kFirstBattleStage = 2;  // ov010:0x0211798C: a Digimon of stage 2 or more can fight
inline constexpr uint32_t kTopTitleRank = 7;      // ov008:0x02114B48 raises the rank only below 7
// arm9:0x020CD608: the table's indices 0 to 60 are the year's titles; 61 is the tutorial's battle (fee 0, prize 2 500),
// fought once by the tutorial, which the remake does not have: it is never offered nor entered
inline constexpr uint32_t kYearTitles = 61;

struct Offer {
    // a title's id, an event's (docs/desenho-remake-campeonato.md), or "free:<k>": the k-th team of today's free list
    // (singles, then triples)
    std::string id;
    bool title = false;
    bool event = false;
    bool challenge = false;  // a letter's (mail.hpp): "challenge_<n>"
    uint32_t rounds = 1;
    std::string name;
    uint32_t fee = 0, prize = 0, team_size = 3, opponents = 3, min_stage = 0, max_stage = 7, field = 0;
    bool won_this_year = false;
    bool operator==(const Offer&) const = default;
};

// Today's free list: BattleData::draw_free_list with a generator seeded by the date (year and day), so it is the
// same all day and needs no saving (the original draws it at the day's change and keeps it).
FreeList free_list(const Farm&, const BattleData&);
// Today's titles open to the rank (rank / 2 ≥ group, arm9:0x02088998), in table order, then today's event
// (todays_event), then the free teams; a title past kYearTitles is not one of them.
std::vector<Offer> offers(const Farm&, const BattleData&);
// The battle of a letter in the box; nullopt when no letter there brings it. It is not one of offers().
std::optional<Offer> challenge_offer(const Farm&, const BattleData&, std::string_view id);
bool title_today(const Farm&, const Title&);    // its day, and open to the rank
bool won_this_year(const Farm&, const Title&);
// Checked in this order: data not loaded (NoData), offer, today, the time window, an event's classification
// (NotQualified), empty, over team_size, repeated index, then per Digimon (no such, egg, injured/sick/near death,
// resting, stage, species without battle data), then money.
EntryRefusal can_enter(const Farm&, const BattleData&, std::string_view offer, const std::vector<uint32_t>& team);
// One Digimon's refusals, in can_enter's order: no such, egg, injured/sick/near death, resting, a stage outside
// [min_stage, max_stage], species without battle data. None when it may fight.
EntryRefusal digimon_refusal(const Farm&, const BattleData&, uint32_t digimon, uint32_t min_stage, uint32_t max_stage);
// The battle as it would start now: the team's values and SP, the opponents from the table, the seed peeked from a
// copy of farm.rng (decision 10): the farm does not change. nullopt and `why` when can_enter refuses; an event is
// fought through its run (events.hpp), so its offer is NoSuchOffer here and NotEntered in finish.
std::optional<BattleSetup> prepare(const Farm&, const BattleData&, std::string_view offer,
                                   const std::vector<uint32_t>& team, const std::vector<Strategy>& strategies,
                                   EntryRefusal& why);
// The parts of prepare, finish and come_home an event's run uses too (docs/plano-remake-campeonato.md, task 5).
// The player's side as the farm has it now: the team's values, SP and nature, with `strategies` (Normal past them).
std::vector<Combatant> player_side(const Farm&, const std::vector<uint32_t>& team, const std::vector<Strategy>&);
// `team` on side 1; a nature the table does not give is drawn (as arm9:0x020620E8 with -1, without the species' pull,
// which the remake's table does not carry) from setup.seed, so the farm does not change.
void add_opponents(BattleSetup&, const std::vector<TeamMember>&);
// The injury at home (arm9:0x0205F3F0): one draw of farm.rng per Digimon in order, injured when it falls below the
// fatigue, with a care mistake below 7.
void injury_at_home(Farm&, const std::vector<int32_t>& digimon);
// Away from the base: the units its counters get when it opens again (away_units, kept across an event's rounds) and
// the days the clock started meanwhile.
struct AwayClock {
    uint32_t units = 0, days_started = 0;
    uint32_t left_at = 0;  // the minute of the day it left the base
    bool operator==(const AwayClock&) const = default;
};
// A battle of `ticks` away from the base, left at minute `left_at` of the day: its minutes on the clock while nothing
// on the farm runs (the base's overlay is not loaded), and the units it adds.
void clock_away(Farm&, uint32_t left_at, uint32_t ticks, AwayClock&);
// A hunt of `minutes` away from the base, left at minute `left_at`: its minutes on the clock while nothing on the farm
// runs, and as many units, up to 22:00 - left_at. The original's hunt adds the minutes away and not the battle's
// rule (away_units): from 13:00, 83 units for 83 minutes (remake/tools/hunt_probe.py noon, docs/notes/caca.md).
void clock_away_minutes(Farm&, uint32_t left_at, uint32_t minutes, AwayClock&);
// The base opening again: each Digimon's pass_away with the units, and the night when a day started meanwhile
// (arm9:0x02083064 runs it after the units when the base opens at 07:00), one even when more started (invented:
// docs/desenho-remake-campeonato.md, "O tempo"), with the growth rules of the day's start. Events in that order.
std::vector<Event> back_at_base(Farm&, const GrowthData&, const AwayClock&);
// The farm's minutes from a battle's start to its result (rom-facts "Relógio da fazenda na luta"): one per 25 frames
// from the scene's opening to after the end, the counter's frames and about 600 more.
uint32_t battle_clock(uint32_t ticks);
// The farm's minutes finish passes for a battle of `ticks`: battle_clock, then the 19 to the base (kMinutesToBase).
inline constexpr uint32_t kMinutesToBase = 19;
uint32_t battle_minutes(uint32_t ticks);
// The units the base adds to the counters when it opens after a battle (state + 0xC4, rom-facts "Os minutos da
// luta"): ov018:0x021175D8 keeps the minute of the day the farm is left at (`left_at`, state + 0xC8) and stops the
// clock; ov019:0x02118340, as the battle's state 5 ends, adds the `fought` minutes since the start unless fought +
// left_at + the units kept pass kDayEnd - left_at (the minute counted twice), and then keeps kDayEnd - left_at.
uint32_t away_units(uint32_t left_at, uint32_t fought, uint32_t kept = 0);
// A battle of `ticks` from now to the base opening again: clock_away from the minute of now, then back_at_base.
std::vector<Event> come_home(Farm&, const GrowthData&, uint32_t ticks);
// The end of a battle, at once: farm.rng consumed by the seed, the fee charged, the rewards (apply_result), the
// injury at home (arm9:0x0205F3F0), prize and title on a win, the rank, then come_home and the kMinutesToBase minutes
// at the base through Farm::step with `growth`. Events in that order. Refused (NotEntered, the farm unchanged) when the
// entry can no longer be made. `after_rewards`, when given, gets the player's fighters' records (one per
// setup.sides[0], in order) as the battle left them, before its minutes run: a deadline there may evolve them or turn
// them back into eggs.
// A letter's battle takes its letter with it, won or lost.
CommandResult finish(Farm&, const BattleData&, const GrowthData&, std::string_view offer, const BattleSetup&,
                     const BattleResult&, std::vector<Digimon>* after_rewards = nullptr);
// The rewards of ov019:0x02115C90 for each Digimon of the player in the result: apply_side with side 0's ends.
void apply_result(Farm&, uint32_t kind, int32_t round, const BattleResult&, std::vector<Event>&);
// The rewards of ov019:0x02115C90 for one team's ends (the loop runs once per team the player owns: both in a practice
// battle), `won` when that team won: battles +1, a fallen one back at HP 1 with fatigue +10, then a win (+1 and the
// kind's fame) or a loss (fatigue +10); a Fought event each.
void apply_side(Farm&, uint32_t kind, int32_t round, const std::vector<FighterEnd>& ends, bool won,
                std::vector<Event>&);
// A battle of `ticks` from its result to the base: come_home, then the kMinutesToBase minutes at the base through
// Farm::step with `growth`. Events in that order.
void home_after_battle(Farm&, const GrowthData&, uint32_t ticks, std::vector<Event>&);
// The fame a win gives by the battle's kind (ov019:0x02116180): 0 by the round (3, then 10), 1 a title 3, 2 the free
// battle 1, others nothing.
uint32_t fame_for(uint32_t kind, int32_t round);

}  // namespace remake::core
