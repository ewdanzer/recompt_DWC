// The farm: the calendar, the Digimon and their care, minute by minute (docs/plano-remake-cuidado.md).
#pragma once
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "calendar.hpp"
#include "digimon.hpp"
#include "growth_data.hpp"

namespace remake::core {

enum class EventKind { DayStarted, Hungry, Soiled, Ate, Cleaned, Trained, Evolved, Blocked, Extended, Lost, Hatched };

inline constexpr uint32_t kNightCounters = 540;    // what the night adds to the stage clock and the waste counter
inline constexpr uint32_t kHungerAfterMeal = 360;  // the next drop, in stage-clock units after the last point eaten

// What a training changed, as applied (after the modifiers and the limits).
struct AppliedGain {
    Category category = Category::Virus;
    int32_t amount = 0;
    bool operator==(const AppliedGain&) const = default;
};
struct AppliedEffect {
    EffectKind kind = EffectKind::Satiety;
    int32_t amount = 0;
    bool operator==(const AppliedEffect&) const = default;
};

struct Event {
    EventKind kind;
    int32_t digimon;   // index in Farm::digimon; -1: the whole farm
    uint32_t minutes;  // the clock when it happened
    int32_t outcome = 0;  // Trained: the outcome 0..2, or -1 when the roll fell past the weights (nothing changes)
    std::vector<AppliedGain> gains{};
    std::vector<AppliedEffect> effects{};  // the facility's, then +3 fatigue when it trained hungry
    // Evolved, Blocked: the target; Lost: the egg; Hatched: the Baby I; Blocked by no Baby I to hatch: the egg.
    std::string species{};
    bool operator==(const Event&) const = default;
};

enum class Refusal { None, NoSuchDigimon, NoFood, Full, NothingToClean, NoSuchFacility, NoTraining, IsEgg, Unwell,
                     TooWeak };

// A refused command leaves the farm as it was and has no events.
struct CommandResult {
    Refusal refusal = Refusal::None;
    std::vector<Event> events;
};

// A cage of the farm: its kind (an ID of the facility layer) and its upgrade level (cage byte +0x61, 0..2).
struct Facility {
    std::string id;
    uint32_t level = 0;
    bool operator==(const Facility&) const = default;
};

// What the evolution guide reveals (docs/desenho-remake-ciclo-treino.md, "Guia"): the species seen on this farm,
// in the order they came, and the evolutions taken (from, to).
struct Guide {
    std::vector<std::string> seen;
    std::vector<std::pair<std::string, std::string>> paths;
    void see(const std::string& species);                      // once (guide.cpp)
    void take(const std::string& from, const std::string& to);  // once
    bool operator==(const Guide&) const = default;
};

class Farm {
public:
    Clock clock;
    std::vector<Digimon> digimon;
    Stock stock;
    std::vector<Waste> waste;
    uint32_t money = 0;  // carried: no rule of this plan spends or earns it
    std::vector<Facility> facilities;
    uint32_t rank = 0;  // the tamer's rank (state + 4, +0xAF4): it limits the stage and the capacity
    uint64_t rng = 0;   // the state of the farm's generator (splitmix64)
    std::optional<uint32_t> early_check_day;  // day_of_year + 32 * year of the last early evolution check
    Guide guide;

    // One portion of food (4 points) put down for this Digimon, as the original's food tool: the stock loses 1 at
    // once and the Digimon eats it within step.
    CommandResult feed(uint32_t digimon);
    // Takes away every waste this Digimon made, as the original's waste tool does one by one.
    CommandResult clean(uint32_t digimon);
    // One training session in a facility of the farm (docs/desenho-remake-ciclo-treino.md, "Treino"; training.cpp).
    // Refused, in this order: no such Digimon, no such facility on the farm, an egg, injured/sick/near death, HP not
    // above max_hp / 10, a facility kind with no training (or not in `growth`).
    CommandResult train(uint32_t digimon, std::string_view facility, const GrowthData& growth);

    bool operator==(const Farm&) const = default;

    // Plays `minutes` minutes, one at a time; the events come in the order they happened. Care ticks on odd minutes
    // except 07:01; 22:00 is the night (pass_night) and 07:00 of the next day. With `growth`, each minute then runs
    // the growth rules (evolution.hpp: hatching and the early check at 07:00, the deadline check); without it, the
    // care alone.
    std::vector<Event> step(uint32_t minutes, const GrowthData* growth = nullptr);
    // The early evolution check once a day (evolution.hpp), for the bridge to call after loading.
    std::vector<Event> enter(const GrowthData& growth);
};

// Whether the stage clock ticks in this minute: odd minutes, but not 07:01 (the original counts from when the base
// comes back, also after loading: 519 did not tick).
bool is_tick_minute(const Clock&);

// The care rules of one played minute and of the night (care.cpp). None of them acts on an egg.
void tick_minute(Farm&, int32_t index, std::vector<Event>& events);
void pass_night(Farm&, int32_t index, std::vector<Event>& events);
void eat_minute(Farm&, int32_t index, std::vector<Event>& events);
void start_meal(Digimon&);

}  // namespace remake::core
