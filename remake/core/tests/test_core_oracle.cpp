// The remake's core against the recompiled game (docs/plano-remake-cuidado.md): the same state in both, the same
// played minutes, the same result.
//   test_core_oracle <dwc-native> <rom> <save> <script>   exits 77 without them
#include <cstdio>
#include <filesystem>
#include <initializer_list>
#include <utility>
#include <string>

#include "calendar.hpp"
#include "farm.hpp"
#include "oracle_follow.hpp"

using namespace remake;
using namespace remake::oracle_test;

namespace {

// The calendar: a day that ends, the end of a season, the end of a year and of the fourth year.
void test_calendar(const oracle::OracleConfig& config) {
    struct Case {
        uint32_t minutes, year, days;
    };
    for (const Case k : {Case{1300, 0, 0}, Case{1440 * 2 + 1300, 0, 9}, Case{1440 * 7 + 1300, 0, 5},
                         Case{1440 * 15 + 1300, 2, 5}, Case{1440 * 31 + 1300, 0, 5}, Case{1440 * 31 + 1300, 3, 7}}) {
        oracle::OracleSession s;
        if (!start(s, config)) {
            CHECK(false);
            return;
        }
        const uint32_t state = u32(s, kState);
        s.write(kMinutes, k.minutes);
        s.write(state + 0x08, k.year);
        s.write(state + 0x1B98, k.days);
        const bool night = through_the_night(s);
        CHECK(night);
        const uint32_t after = u32(s, kMinutes), year = u32(s, state + 0x08), days = u32(s, state + 0x1B98);
        s.stop();

        core::Clock c{k.minutes, k.year, k.days};
        const uint32_t played = (core::kDayEnd - core::minute_of_day(c)) + (after % core::kMinutesPerDay - core::kDayStart);
        const core::ClockStep step = core::advance(c, played);
        std::printf("calendar from day %u, year %u, days %u: original minute %u, year %u, days %u; core %u, %u, %u\n",
                    k.minutes / core::kMinutesPerDay, k.year, k.days, after, year, days, c.minutes, c.year, c.days);
        CHECK(c.minutes == after && c.year == year && c.days == days && step.days_started == 1);
    }
}

// A day with no input, from the slice at the base to 08:00 of the next day: clock, hunger clock and satiety are the
// same block by block; waste is behaviour-driven in the original, so its count may be one apart for up to 40 minutes
// and must be the same at the end.
void test_hunger_day(const oracle::OracleConfig& config) {
    oracle::OracleSession s;
    if (!start(s, config)) {
        CHECK(false);
        return;
    }
    s.run(26);  // minute 520: the counters tick on the next odd minute (new_game.json)
    oracle::FarmSnapshot o = oracle::read_farm(s, s.frame());
    core::Farm f = slice_farm();
    CHECK(o.minutes == f.clock.minutes && !o.digimon.empty());
    if (o.minutes != f.clock.minutes || o.digimon.empty()) return;
    CHECK(o.digimon[0].satiety == f.digimon[0].satiety && o.digimon[0].care.hunger_clock == f.digimon[0].hunger_clock);
    CHECK(o.digimon[0].care.since_waste == f.digimon[0].since_waste && o.waste == f.waste.size());
    CHECK(o.stock.food == f.stock.food && o.stock.protein == f.stock.protein && o.stock.bandages == f.stock.bandages &&
          o.stock.medicine == f.stock.medicine);
    CHECK(o.money == f.money && o.year == f.clock.year && o.days == f.clock.days);
    CHECK(core::species_id(o.digimon[0].name) == f.digimon[0].species && o.digimon[0].stage == f.digimon[0].stage &&
          o.digimon[0].max_hp == f.digimon[0].max_hp && o.digimon[0].attack == f.digimon[0].attack &&
          o.digimon[0].defense == f.digimon[0].defense && o.digimon[0].wisdom == f.digimon[0].wisdom &&
          o.digimon[0].speed == f.digimon[0].speed && o.digimon[0].tp == f.digimon[0].tp);

    uint32_t last = o.minutes, blocks = 0, apart_since = 0, drops = 0;
    int differences_shown = 0;
    while (true) {
        if (s.run(25) == 0) break;
        if (u32(s, kScene) == 15) {
            s.touch(128, 96);
            continue;
        }
        o = oracle::read_farm(s, s.frame());
        // at 22:00 the base still shows for a moment before the calendar: the night has begun
        if (o.scene != 3 || o.digimon.empty() || o.minutes % core::kMinutesPerDay >= core::kDayEnd) continue;
        const std::vector<core::Event> events = f.step(played(last, o.minutes));
        for (const core::Event& e : events) drops += e.kind == core::EventKind::Hungry;
        last = o.minutes;
        blocks++;
        const oracle::DigimonState& od = o.digimon[0];
        const core::Digimon& cd = f.digimon[0];
        // The original applies the night some frames after the base comes back, while the clock still shows 07:00,
        // and the days about 2 minutes later.
        const bool night_applied = core::minute_of_day(f.clock) != core::kDayStart;
        const bool days_settled = core::minute_of_day(f.clock) >= core::kDayStart + 5;
        const bool same = o.minutes == f.clock.minutes && (!days_settled || o.days == f.clock.days) &&
                          (!night_applied || (od.satiety == cd.satiety && od.care.hunger_clock == cd.hunger_clock));
        if (!same && differences_shown++ < 8) {
            std::fprintf(stderr, "frame %llu: original minute %u days %u satiety %u clock %u; core %u %u %u %u\n",
                         (unsigned long long)s.frame(), o.minutes, o.days, od.satiety, od.care.hunger_clock,
                         f.clock.minutes, f.clock.days, cd.satiety, cd.hunger_clock);
        }
        CHECK(same);
        const uint32_t apart = o.waste > f.waste.size() ? o.waste - uint32_t(f.waste.size())
                                                        : uint32_t(f.waste.size()) - o.waste;
        if (apart == 0) apart_since = 0;
        else if (apart_since == 0) apart_since = o.minutes;
        CHECK(apart <= 1 && (apart == 0 || played(apart_since, o.minutes) <= 40));
        if (o.minutes >= core::kMinutesPerDay + 8 * 60) break;
    }
    std::printf("hunger day: %u blocks to minute %u; satiety %u, hunger clock %u, %u waste, %u drop(s) in the core\n",
                blocks, o.minutes, f.digimon[0].satiety, f.digimon[0].hunger_clock, o.waste, drops);
    CHECK(o.waste == f.waste.size());
    CHECK(o.minutes >= core::kMinutesPerDay + 8 * 60);
}

// Feed and clean: in the original with the gestures of docs/rom-facts.md, in the core with feed and clean at the same
// minutes; then satiety, stock and waste compared for 2 hours of the game.
void test_commands(const oracle::OracleConfig& config) {
    oracle::OracleSession s;
    if (!start(s, config)) {
        CHECK(false);
        return;
    }
    core::Farm f = slice_farm();
    s.run(26);
    Follow follow{s, f, 520};
    oracle::FarmSnapshot o;
    CHECK(follow.sync(o) && o.minutes == 520);
    s.run(60);  // as the probe: the base takes the tools a moment after it comes back
    s.touch(65, 183);  // the food tool
    s.run(200);
    s.touch(108, 108);  // a free spot of the floor
    s.run(4);
    if (!follow.sync(o)) {
        CHECK(false);
        return;
    }
    const core::CommandResult fed = f.feed(0);
    const uint32_t fed_at = f.clock.minutes;
    CHECK(fed.refusal == core::Refusal::None && o.stock.food == f.stock.food && f.stock.food == 49);
    o = follow.play(120, 20);
    std::printf("feed at minute %u: after 2 hours, original satiety %u food %u; core %u %u (%u on the floor)\n", fed_at,
                o.digimon.empty() ? 0 : o.digimon[0].satiety, o.stock.food, f.digimon[0].satiety, f.stock.food,
                f.digimon[0].food_on_floor);
    CHECK(!o.digimon.empty() && o.digimon[0].satiety == 6 && f.digimon[0].satiety == 6);

    // A waste: the counter written past 180 in both; the original makes it when the Digimon decides.
    s.write(o.digimon[0].care.record_address + 0x198, 200);
    f.digimon[0].since_waste = 200;
    for (int i = 0; i < 40 && floor_waste(s).empty(); i++) {
        s.run(25);
        if (follow.sync(o)) follow.compare(o, 40);
    }
    const std::vector<std::pair<int, int>> waste = floor_waste(s);
    CHECK(waste.size() == 1 && f.waste.size() == 1);
    s.touch(118, 183);  // the waste tool
    s.run(60);
    for (const auto& [x, y] : waste) {
        s.touch(x, y);
        s.run(90);
    }
    if (!follow.sync(o)) {
        CHECK(false);
        return;
    }
    const core::CommandResult cleaned = f.clean(0);
    CHECK(cleaned.refusal == core::Refusal::None && o.waste == 0 && f.waste.empty());
    o = follow.play(60, 20);
    std::printf("clean at minute %u: original %u waste, core %zu\n", cleaned.events.empty() ? 0 : cleaned.events[0].minutes,
                o.waste, f.waste.size());
    CHECK(o.waste == 0 && f.waste.empty());
}

}  // namespace

int main(int argc, char** argv) {
    if (argc != 5) {
        std::fprintf(stderr, "usage: test_core_oracle <dwc-native> <rom> <save> <script>\n");
        return 2;
    }
    oracle::OracleConfig config;
    config.dwc_native = argv[1];
    config.rom = argv[2];
    config.save = argv[3];
    config.input_script = argv[4];
    for (const char* path : {argv[1], argv[2], argv[3]})
        if (!std::filesystem::exists(path)) {
            std::printf("skipped: %s not found\n", path);
            return 77;
        }
    test_calendar(config);
    test_hunger_day(config);
    test_commands(config);
    if (failures) {
        std::fprintf(stderr, "%d check(s) failed\n", failures);
        return 1;
    }
    std::printf("core against the original: all checks passed\n");
    return 0;
}
