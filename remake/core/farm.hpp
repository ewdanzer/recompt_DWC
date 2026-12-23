// The farm: the calendar, the Digimon and their care, minute by minute (docs/plano-remake-cuidado.md).
#pragma once
#include <cstdint>
#include <vector>

#include "calendar.hpp"
#include "digimon.hpp"

namespace remake::core {

enum class EventKind { DayStarted, Hungry, Soiled, Ate, Cleaned };

struct Event {
    EventKind kind;
    int32_t digimon;   // index in Farm::digimon; -1: the whole farm
    uint32_t minutes;  // the clock when it happened
    bool operator==(const Event&) const = default;
};

enum class Refusal { None, NoSuchDigimon, NoFood, Full, NothingToClean };

// A refused command leaves the farm as it was and has no events.
struct CommandResult {
    Refusal refusal = Refusal::None;
    std::vector<Event> events;
};

class Farm {
public:
    Clock clock;
    std::vector<Digimon> digimon;
    Stock stock;
    std::vector<Waste> waste;
    uint32_t money = 0;  // carried: no rule of this plan spends or earns it

    // The slice save at the base, minute 520 (frame 1827 of continue_to_base.txt): docs/rom-facts.md.
    static Farm slice();

    // One portion of food (4 points) put down for this Digimon, as the original's food tool: the stock loses 1 at
    // once and the Digimon eats it within step.
    CommandResult feed(uint32_t digimon);
    // Takes away every waste this Digimon made, as the original's waste tool does one by one.
    CommandResult clean(uint32_t digimon);

    bool operator==(const Farm&) const = default;

    // Plays `minutes` minutes, one at a time; the events come in the order they happened. Care ticks on odd minutes
    // except 07:01; 22:00 is the night (pass_night) and 07:00 of the next day.
    std::vector<Event> step(uint32_t minutes);
};

// The care rules of one played minute and of the night (care.cpp).
void tick_minute(Farm&, int32_t index, std::vector<Event>& events);
void pass_night(Farm&, int32_t index, std::vector<Event>& events);
void eat_minute(Farm&, int32_t index, std::vector<Event>& events);
void start_meal(Digimon&);

}  // namespace remake::core
