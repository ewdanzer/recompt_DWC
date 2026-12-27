// The qualifiers and the championship (docs/desenho-remake-campeonato.md): the day they are offered, who enters, and
// (task 5) the run of an event, round by round, on the farm.
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "battle_data.hpp"
#include "farm.hpp"
#include "titles.hpp"

namespace remake::core {

// ov010:0x02119950: autumn (season 2), day 5 (day index 4), from 07:00 to before 15:10 (literal ov010:0x02119D80)
inline constexpr uint32_t kEventSeason = 2, kEventDay = 5;  // the day counted from 1, as Title::day
inline constexpr uint32_t kEventStart = 420, kEventEnd = 910;
// ov010:0x02119950: the year (state + 0x08, 0 to 3) picks the event: the fourth (3) has the championship, which asks
// classification 2; the others the qualifiers, which ask 1. A year past the fourth keeps the championship (invented:
// docs/desenho-remake-campeonato.md; the original's year stops at 3)
inline constexpr uint32_t kChampionshipYear = 3;
inline constexpr uint32_t kQualifiersClass = 1, kChampionshipClass = 2, kChampionClass = 3;
inline constexpr uint32_t kQualifyingRank = 4;  // ov008:0x02114B48: reaching it gives classification 1
inline constexpr uint32_t kChampionRank = 8;    // ov008:0x02114B48: the championship won
inline constexpr uint32_t kAllTitlesRank = 9;   // at rank 8 with every title of the year won (docs/rom-facts.md, "Rank")

// The event offered today (the championship in the fourth year, the qualifiers in the others), or nullptr off autumn
// day 5 or without it in the data.
const EventData* todays_event(const Farm&, const BattleData&);
uint32_t event_class(const EventData&);  // the classification its entry asks

// An event under way (docs/desenho-remake-campeonato.md, "A corrida do evento"): the same team and strategies every
// round, the minutes away from the base kept until the end. Not saved: the save keeps the farm of before the event.
struct EventRun {
    std::string offer;        // the event's id
    uint32_t event = 0;       // EventData::index (the original's +0xCE8)
    uint32_t round = 0;       // the round to fight, from 0
    uint32_t won = 0;         // rounds won
    uint32_t left_at = 0;     // the minute of the day the farm was left at (state + 0xC8)
    std::vector<uint32_t> team;
    std::vector<Strategy> strategies;
    AwayClock away;
    std::optional<uint32_t> opponent;  // the team drawn for `round` (an index into its list), once prepared
    bool over = false;
    bool operator==(const EventRun&) const = default;
};

// HP and TP a won round gives back when rounds are ahead (ov019:0x02115C90): 3 * (max / 10).
uint32_t round_recovery(uint32_t max);
// The run of `offer` for `team`; nullopt and `why` when can_enter refuses it or it is not an event (NoSuchOffer).
std::optional<EventRun> begin_event(const Farm&, const BattleData&, std::string_view offer,
                                    const std::vector<uint32_t>& team, const std::vector<Strategy>& strategies,
                                    EntryRefusal& why);
// The battle of the run's round: its opponent drawn from the round's teams with farm.rng (ov010:0x02118518; once:
// preparing again gives the same), the team as the farm has it now, the seed peeked as prepare does. nullopt once the
// run is over.
std::optional<BattleSetup> prepare_round(Farm&, const BattleData&, EventRun&);
// The round's end: the seed consumed, the rewards (apply_result with kind 0 and the event's index), its minutes away
// (clock_away), and on a win with rounds ahead the recovery; a loss or the last round won ends the event (end_event,
// its events after these). NotEntered, nothing changed, when the run is over.
CommandResult finish_round(Farm&, const BattleData&, const GrowthData&, EventRun&, const BattleSetup&,
                           const BattleResult&, std::vector<Digimon>* after_rewards = nullptr);
// The event's end, once (also giving up between rounds): the injury at home for the team, and with every round won
// the prize, the classification and the rank (ov008:0x02114B48, type 0); then back_at_base and the kMinutesToBase
// minutes at the base. NotEntered when the run is already over. `after_rewards`, here and in finish_round, gets the
// farm's records as the event left them, before the base opens.
CommandResult end_event(Farm&, const BattleData&, const GrowthData&, EventRun&,
                        std::vector<Digimon>* after_rewards = nullptr);

}  // namespace remake::core
