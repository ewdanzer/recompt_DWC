// The game's calendar (docs/rom-facts.md, "Data do jogo" and "Cuidado na base"). The core counts played minutes:
// the day is played from 07:00 to 22:00, and 22:00 is already 07:00 of the next day.
#pragma once
#include <cstdint>

namespace remake::core {

inline constexpr uint32_t kMinutesPerDay = 1440, kDaysPerSeason = 8, kSeasonsPerYear = 4;  // arm9:0x020C9050
inline constexpr uint32_t kDaysPerYear = kDaysPerSeason * kSeasonsPerYear;
inline constexpr uint32_t kDayStart = 7 * 60, kDayEnd = 22 * 60;  // the played day
inline constexpr uint32_t kYears = 4;                             // the year goes 0..3 and back to 0

// As the original keeps it: minutes since the start of the year (0x02112518), the year (state + 0x08) and the days
// counter (state + 0x1B98: +1 at each day that ends, except the last day of a season). `minutes` stays below
// 32 days; the original goes past it only inside the calendar scene at the end of a year.
struct Clock {
    uint32_t minutes = 0;
    uint32_t year = 0;
    uint32_t days = 0;
    bool operator==(const Clock&) const = default;
};

uint32_t minute_of_day(const Clock&);
uint32_t day_of_year(const Clock&);    // 0..31
uint32_t season(const Clock&);         // 0 spring, 1 summer, 2 autumn, 3 winter
uint32_t day_of_season(const Clock&);  // 0..7

struct ClockStep {
    uint32_t days_started = 0, years_started = 0;
};

// Advances `minutes` played minutes. Reaching 22:00 starts the next day at 07:00; a clock before 07:00 first moves
// to 07:00 of its day, without starting a day.
ClockStep advance(Clock&, uint32_t minutes);

}  // namespace remake::core
