// The game's calendar in the remake's core (docs/rom-facts.md, "Data do jogo" and "Cuidado na base").
#include <cstdio>
#include <initializer_list>

#include "calendar.hpp"

using namespace remake::core;

static int failures = 0;
#define CHECK(cond)                                                                    \
    do {                                                                               \
        if (!(cond)) {                                                                 \
            std::fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond); \
            failures++;                                                                \
        }                                                                              \
    } while (0)

namespace {

bool same(const Clock& a, const Clock& b) {
    return a.minutes == b.minutes && a.year == b.year && a.days == b.days;
}

void test_fields() {
    CHECK(minute_of_day(Clock{530}) == 530);
    CHECK(day_of_year(Clock{530}) == 0);
    const Clock summer{1440 * 8 + 600};
    CHECK(season(summer) == 1 && day_of_season(summer) == 0 && day_of_year(summer) == 8);
    const Clock last{1440 * 31 + 1000};
    CHECK(season(last) == 3 && day_of_season(last) == 7 && day_of_year(last) == 31);
}

void test_within_the_day() {
    Clock c{530, 0, 0};
    const ClockStep s = advance(c, 100);
    CHECK(c.minutes == 630 && c.days == 0 && s.days_started == 0 && s.years_started == 0);
}

// Review Focus 1: a step across 22:00 ends the day once and goes on from 07:00 of the next one.
void test_across_22h() {
    Clock c{1310, 0, 4};
    const ClockStep s = advance(c, 30);
    CHECK(c.minutes == 1440 + 440);
    CHECK(s.days_started == 1 && s.years_started == 0);
    CHECK(c.days == 5);
    Clock exact{1310, 0, 0};
    advance(exact, 10);  // reaching 22:00 is already the next day
    CHECK(exact.minutes == 1440 + 420 && exact.days == 1);
}

// The day that ends a season does not count in the days (seen with days 7 and 31 in the original).
void test_season_and_year() {
    Clock c{1440 * 7 + 1300, 0, 5};
    advance(c, 20);
    CHECK(c.minutes == 1440 * 8 + 420 && c.days == 5 && season(c) == 1);
    Clock y{1440 * 31 + 1300, 0, 5};
    const ClockStep s = advance(y, 30);
    CHECK(y.minutes == 430 && y.year == 1 && y.days == 5 && s.days_started == 1 && s.years_started == 1);
    Clock wrap{1440 * 31 + 1300, 3, 0};
    advance(wrap, 20);
    CHECK(wrap.minutes == 420 && wrap.year == 0);
}

// Before 07:00 nothing is played: the clock starts the day at 07:00 without counting a day.
void test_before_the_day() {
    Clock c{1440 * 2 + 60, 0, 2};
    const ClockStep s = advance(c, 5);
    CHECK(c.minutes == 1440 * 2 + 425 && c.days == 2 && s.days_started == 0);
}

// Review Focus 2: one big step is the same as many small ones.
void test_big_step_equals_small_steps() {
    for (uint32_t total : {600u, 900u, 2000u, 1440u * 40}) {
        Clock big{1250, 1, 3}, small{1250, 1, 3};
        const ClockStep b = advance(big, total);
        ClockStep sum;
        for (uint32_t i = 0; i < total; i++) {
            const ClockStep one = advance(small, 1);
            sum.days_started += one.days_started;
            sum.years_started += one.years_started;
        }
        CHECK(same(big, small));
        CHECK(b.days_started == sum.days_started && b.years_started == sum.years_started);
    }
}

}  // namespace

int main() {
    test_fields();
    test_within_the_day();
    test_across_22h();
    test_season_and_year();
    test_before_the_day();
    test_big_step_equals_small_steps();
    if (failures) {
        std::fprintf(stderr, "%d check(s) failed\n", failures);
        return 1;
    }
    std::printf("calendar: all checks passed\n");
    return 0;
}
