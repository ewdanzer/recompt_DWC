#include "farm.hpp"

#include "evolution.hpp"
#include "routine.hpp"

namespace remake::core {

bool is_tick_minute(const Clock& c) {
    return minute_of_day(c) % 2 == 1 && minute_of_day(c) != kDayStart + 1;
}

std::vector<Event> Farm::step(uint32_t minutes, const GrowthData* growth) {
    std::vector<Event> events;
    for (uint32_t i = 0; i < minutes; i++) {
        const ClockStep s = advance(clock, 1);
        if (s.days_started > 0) {
            events.push_back(Event{EventKind::DayStarted, -1, clock.minutes});
            for (size_t d = 0; d < digimon.size(); d++) pass_night(*this, int32_t(d), events, growth);
        } else if (is_tick_minute(clock)) {
            for (size_t d = 0; d < digimon.size(); d++) tick_minute(*this, int32_t(d), events, growth);
        }
        routine_minute(*this, events, growth);
        for (size_t d = 0; d < digimon.size(); d++) eat_minute(*this, int32_t(d), events);
        if (growth) grow_minute(*this, *growth, s.days_started > 0, events);
    }
    return events;
}

std::vector<Event> Farm::enter(const GrowthData& growth) {
    std::vector<Event> events;
    early_check(*this, growth, events);
    return events;
}

}  // namespace remake::core
