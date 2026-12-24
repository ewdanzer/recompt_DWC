// Following the recompiled game with the remake's core, for the tests that compare them (test_core_oracle,
// care_day_oracle): the original at the base, its played minutes, its waste, and a block-by-block comparison.
#pragma once
#include <cstdint>
#include <cstdio>
#include <deque>
#include <string>
#include <utility>
#include <vector>

#include "calendar.hpp"
#include "farm.hpp"
#include "farm_snapshot.hpp"
#include "oracle_session.hpp"
#include "species_fixture.hpp"

namespace remake::oracle_test {

inline int failures = 0;
#define CHECK(cond)                                                                    \
    do {                                                                               \
        if (!(cond)) {                                                                 \
            std::fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond); \
            remake::oracle_test::failures++;                                           \
        }                                                                              \
    } while (0)

inline constexpr uint32_t kMinutes = 0x02112518, kState = 0x02103468, kScene = 0x0210CEB0;

inline uint32_t u32(oracle::OracleSession& s, uint32_t address) {
    const std::vector<uint8_t> b = s.read(address, 4);
    return b.size() == 4 ? uint32_t(b[0]) | uint32_t(b[1]) << 8 | uint32_t(b[2]) << 16 | uint32_t(b[3]) << 24 : 0;
}

// The original at the base with the slice save; nullptr (and a message) if it cannot start.
inline bool start(oracle::OracleSession& s, const oracle::OracleConfig& config) {
    std::string error;
    if (!s.start(config, error)) {
        std::fprintf(stderr, "start: %s\n", error.c_str());
        return false;
    }
    return s.run_until_base(6000) > 0;
}

// Runs until 22:00, passes the calendar (one touch, docs/rom-facts.md "Cuidado na base") and lets the new day settle
// (the days go up about 2 minutes after the base comes back). False if the calendar never came or never went.
inline bool through_the_night(oracle::OracleSession& s) {
    if (s.run_until_scene(15, s.frame() + 3000) == 0) return false;
    for (int i = 0; i < 20 && u32(s, kScene) == 15; i++) {
        s.touch(128, 96);
        s.run(40);
    }
    if (u32(s, kScene) != 3) return false;
    s.run(100);
    return true;
}

// Played minutes between two clock readings of the original, across at most one night (the minutes jump from 22:00
// to 07:00 of the next day and stay there while the calendar waits).
inline uint32_t played(uint32_t from, uint32_t to) {
    if (to / core::kMinutesPerDay == from / core::kMinutesPerDay) return to >= from ? to - from : 0;
    return (core::kDayEnd - from % core::kMinutesPerDay) + (to % core::kMinutesPerDay - core::kDayStart);
}

// The waste on the original's floor: screen coordinates of the active entries of the table at *(state + 0x9C)
// (41 entries of 24 bytes: kind, x and y in fx32, a word, active, species).
inline std::vector<std::pair<int, int>> floor_waste(oracle::OracleSession& s) {
    std::vector<std::pair<int, int>> out;
    const uint32_t table = u32(s, u32(s, kState) + 0x9C);
    const std::vector<uint8_t> raw = table ? s.read(table, 41 * 24) : std::vector<uint8_t>{};
    for (size_t i = 0; raw.size() == 41 * 24 && i < 41; i++) {
        auto word = [&](size_t offset) {
            const uint8_t* b = raw.data() + i * 24 + offset;
            return uint32_t(b[0]) | uint32_t(b[1]) << 8 | uint32_t(b[2]) << 16 | uint32_t(b[3]) << 24;
        };
        if (word(0x10)) out.emplace_back(int(word(4) >> 12), int(word(8) >> 12));
    }
    return out;
}

// Follows the original with the core: each call reads the original and steps the core by the minutes it played.
struct Follow {
    oracle::OracleSession& s;
    core::Farm& f;
    uint32_t last = 0;
    uint32_t blocks = 0, windowed = 0;  // blocks compared, and of those how many matched only with a time shift
    int shown = 0;                       // differences printed (the first 10)
    uint32_t elapsed = 0;                // played minutes since the first sync
    struct Seen {
        uint32_t at, satiety_o, satiety_c, waste_o, waste_c;
    };
    std::deque<Seen> seen{};  // what each side showed at each compared block, for the time shift
    const core::GrowthData* growth = nullptr;  // passed to Farm::step: the growth rules and the infirmary
    // false: the waste is not compared (a Digimon in the infirmary's bed: the original's waste waits for it to stand on
    // a floor tile, ov018:0x0211DFCC, which the core does not place)
    bool waste = true;

    // Reads the original at the base and catches the core up; false if the original is not at the base.
    bool sync(oracle::FarmSnapshot& o) {
        o = oracle::read_farm(s, s.frame());
        if (o.scene != 3 || o.digimon.empty() || o.minutes % core::kMinutesPerDay >= core::kDayEnd) return false;
        const uint32_t step = played(last, o.minutes);
        f.step(step, growth);
        elapsed += step;
        last = o.minutes;
        return true;
    }

    // Satiety and waste are behaviour-driven in the original (when it walks to the food or the waste comes out): one
    // side's value now must be one the other showed in the last `window` played minutes (now included), so the two
    // curves match up to a time shift of `window`; a value that stays different longer fails. The clock, the hunger clock, the days and the stock are exact.
    // At 07:00 the original applies the night some frames after the base comes back, and the days about 2 minutes
    // later: until then only the clock and the stock are compared.
    void compare(const oracle::FarmSnapshot& o, uint32_t window) {
        if (core::minute_of_day(f.clock) == core::kDayStart) {
            const bool ok = o.minutes == f.clock.minutes && o.stock.food == f.stock.food;
            if (!ok && shown++ < 10)
                std::fprintf(stderr, "frame %llu: original minute %u food %u; core %u %u\n",
                             (unsigned long long)s.frame(), o.minutes, o.stock.food, f.clock.minutes, f.stock.food);
            CHECK(ok);
            blocks++;
            return;
        }
        const uint32_t sat_o = o.digimon[0].satiety, sat_c = f.digimon[0].satiety;
        const uint32_t waste_c = uint32_t(f.waste.size());
        seen.push_back(Seen{elapsed, sat_o, sat_c, o.waste, waste_c});
        while (seen.front().at + window < elapsed) seen.pop_front();
        // One side lags: its value now is one the other showed within the window.
        auto lags = [&](uint32_t Seen::*mine, uint32_t Seen::*theirs) {
            for (const Seen& past : seen)
                if (past.*theirs == seen.back().*mine) return true;
            return false;
        };
        const bool sat_ok = lags(&Seen::satiety_o, &Seen::satiety_c) || lags(&Seen::satiety_c, &Seen::satiety_o);
        const bool waste_ok =
            !waste || lags(&Seen::waste_o, &Seen::waste_c) || lags(&Seen::waste_c, &Seen::waste_o);
        const bool days_settled = core::minute_of_day(f.clock) >= core::kDayStart + 5;
        const bool ok = o.minutes == f.clock.minutes && o.stock.food == f.stock.food &&
                        (!days_settled || o.days == f.clock.days) &&
                        o.digimon[0].care.stage_clock == f.digimon[0].stage_clock && sat_ok && waste_ok;
        blocks++;
        windowed += sat_o != sat_c || o.waste != waste_c;
        if (!ok && shown++ < 10)
            std::fprintf(stderr, "frame %llu: original minute %u food %u satiety %u waste %u clock %u; core %u %u %u %zu %u\n",
                         (unsigned long long)s.frame(), o.minutes, o.stock.food, sat_o, o.waste,
                         o.digimon[0].care.stage_clock, f.clock.minutes, f.stock.food, sat_c, f.waste.size(),
                         f.digimon[0].stage_clock);
        CHECK(ok);
    }

    // Runs the original in blocks of 25 frames for `minutes` minutes of the core, comparing after each block.
    oracle::FarmSnapshot play(uint32_t minutes, uint32_t window) {
        oracle::FarmSnapshot o;
        const uint32_t end = f.clock.minutes + minutes;
        while (f.clock.minutes < end && s.run(25) > 0)
            if (sync(o)) compare(o, window);
        return o;
    }
};

}  // namespace remake::oracle_test
