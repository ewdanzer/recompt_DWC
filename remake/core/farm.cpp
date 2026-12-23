#include "farm.hpp"

namespace remake::core {

std::vector<Event> Farm::step(uint32_t minutes) {
    std::vector<Event> events;
    for (uint32_t i = 0; i < minutes; i++) {
        const ClockStep s = advance(clock, 1);
        if (s.days_started > 0) {
            events.push_back(Event{EventKind::DayStarted, -1, clock.minutes});
            for (size_t d = 0; d < digimon.size(); d++) pass_night(*this, int32_t(d), events);
        } else if (minute_of_day(clock) % 2 == 1 && minute_of_day(clock) != kDayStart + 1) {
            // odd minutes tick, but not 07:01: the original counts from when the base comes back (also after
            // loading: 519 did not tick)
            for (size_t d = 0; d < digimon.size(); d++) tick_minute(*this, int32_t(d), events);
        }
        for (size_t d = 0; d < digimon.size(); d++) eat_minute(*this, int32_t(d), events);
    }
    return events;
}

}  // namespace remake::core
