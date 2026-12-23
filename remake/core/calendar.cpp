#include "calendar.hpp"

namespace remake::core {

uint32_t minute_of_day(const Clock& c) {
    return c.minutes % kMinutesPerDay;
}

uint32_t day_of_year(const Clock& c) {
    return (c.minutes / kMinutesPerDay) % kDaysPerYear;
}

uint32_t season(const Clock& c) {
    return day_of_year(c) / kDaysPerSeason;
}

uint32_t day_of_season(const Clock& c) {
    return day_of_year(c) % kDaysPerSeason;
}

namespace {

// 22:00: the next day at 07:00, the next year after the last day of the year.
void next_day(Clock& c, ClockStep& step) {
    const uint32_t day = day_of_year(c);
    if (day % kDaysPerSeason != kDaysPerSeason - 1) c.days++;  // the last day of a season does not count
    if (day + 1 == kDaysPerYear) {
        c.minutes = kDayStart;
        c.year = (c.year + 1) % kYears;
        step.years_started++;
    } else {
        c.minutes = (day + 1) * kMinutesPerDay + kDayStart;
    }
    step.days_started++;
}

}  // namespace

ClockStep advance(Clock& c, uint32_t minutes) {
    ClockStep step;
    if (minute_of_day(c) < kDayStart) c.minutes += kDayStart - minute_of_day(c);
    if (minute_of_day(c) >= kDayEnd) next_day(c, step);
    while (minutes > 0) {
        const uint32_t left = kDayEnd - minute_of_day(c);
        if (minutes < left) {
            c.minutes += minutes;
            break;
        }
        minutes -= left;
        c.minutes += left;
        next_day(c, step);
    }
    return step;
}

}  // namespace remake::core
