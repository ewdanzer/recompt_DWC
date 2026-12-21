// The DS's clock at power-on (src/app/clock.cpp): the --rtc format and the PC's local time.
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <string>

#include "clock.hpp"

static int failures = 0;
#define CHECK(cond)                                                                \
    do {                                                                           \
        if (!(cond)) {                                                             \
            std::fprintf(stderr, "%s:%d: CHECK(%s)\n", __FILE__, __LINE__, #cond); \
            failures++;                                                            \
        }                                                                          \
    } while (0)

static std::string parsed(const char* text) {
    ntr::ClockTime t;
    return app::parse_clock(text, t) ? app::clock_text(t) : "rejected";
}

static std::string local(const char* zone, std::time_t now) {
    setenv("TZ", zone, 1);
    tzset();
    return app::clock_text(app::local_clock(now));
}

int main() {
    CHECK(app::clock_text({}) == "2000-01-01T00:00:00");
    CHECK(parsed("2024-02-29T23:58:50") == "2024-02-29T23:58:50");
    CHECK(parsed("2099-12-31T23:59:59") == "2099-12-31T23:59:59");
    // The DS's clock only counts 2000 to 2099.
    CHECK(parsed("1999-12-31T23:59:59") == "rejected");
    CHECK(parsed("2100-01-01T00:00:00") == "rejected");
    // Dates and times that do not exist: the emulated clock would quietly take another one.
    CHECK(parsed("2023-02-29T00:00:00") == "rejected");
    CHECK(parsed("2024-04-31T00:00:00") == "rejected");
    CHECK(parsed("2024-00-10T00:00:00") == "rejected");
    CHECK(parsed("2024-13-10T00:00:00") == "rejected");
    CHECK(parsed("2024-01-00T00:00:00") == "rejected");
    CHECK(parsed("2024-01-01T24:00:00") == "rejected");
    CHECK(parsed("2024-01-01T00:60:00") == "rejected");
    CHECK(parsed("2024-01-01T00:00:60") == "rejected");
    CHECK(parsed("") == "rejected");
    CHECK(parsed("2024-01-01") == "rejected");
    CHECK(parsed("2024-01-01T00:00:00Z") == "rejected");
    CHECK(parsed("2024-01-01T00:00:-1") == "rejected");

    // 2024-02-29 02:30:05 UTC. In a POSIX zone, "<-03>3" is three hours behind UTC: still the day before there.
    const std::time_t now = 1709173805;
    CHECK(local("UTC0", now) == "2024-02-29T02:30:05");
    CHECK(local("<-03>3", now) == "2024-02-28T23:30:05");
    CHECK(local("<+0530>-5:30", now) == "2024-02-29T08:00:05");
    // A PC whose clock was never set (1970) or is past the DS's range.
    CHECK(local("UTC0", 0) == "2000-01-01T00:00:00");
    CHECK(local("UTC0", 4102444800) == "2099-12-31T23:59:59");

    if (failures) return 1;
    std::printf("clock ok\n");
    return 0;
}
