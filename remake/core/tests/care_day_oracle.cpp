// One day of care, the recompiled game and the remake's core side by side (docs/plano-remake-cuidado.md, task 8).
// From the slice at the base: feed at 09:00, 13:00 and 18:00 when the core accepts it (a full Digimon is not fed: the
// sheet's button is disabled), clean whenever both have waste and it is not eating, and play on without feeding to
// 09:00 of the next day, to see the hunger, the night and the leftover eaten in the morning. After each block of 25
// frames: clock, days, hunger clock and stock exact; satiety and waste equal up to a time shift of 40 minutes (when
// the original walks to the food or the waste comes out is behaviour; oracle_follow.hpp, Follow::compare).
//   care_day_oracle <dwc-native> <rom> <save> <script>   exits 77 without them
#include <cstdio>
#include <filesystem>
#include <iterator>

#include "oracle_follow.hpp"

using namespace remake;
using namespace remake::oracle_test;

namespace {

constexpr uint32_t kFeeds[] = {9 * 60, 13 * 60, 18 * 60};
constexpr uint32_t kEnd = core::kMinutesPerDay + 9 * 60;
constexpr uint32_t kWindow = 40;
constexpr uint32_t kWasteAge = 10;  // the Digimon stands on a fresh waste: a touch there would pick the Digimon

}  // namespace

int main(int argc, char** argv) {
    if (argc != 5) {
        std::fprintf(stderr, "usage: care_day_oracle <dwc-native> <rom> <save> <script>\n");
        return 2;
    }
    for (const char* path : {argv[1], argv[2], argv[3]})
        if (!std::filesystem::exists(path)) {
            std::printf("skipped: %s not found\n", path);
            return 77;
        }
    oracle::OracleConfig config;
    config.dwc_native = argv[1];
    config.rom = argv[2];
    config.save = argv[3];
    config.input_script = argv[4];
    oracle::OracleSession s;
    if (!start(s, config)) return 1;
    core::Farm f = core::Farm::slice();
    s.run(26);
    Follow follow{s, f, 520};
    oracle::FarmSnapshot o;
    CHECK(follow.sync(o) && o.minutes == 520);
    size_t next_feed = 0;
    uint32_t fed = 0, refused = 0, cleaned = 0, retries = 0;
    uint32_t waste_since = 0;  // the original's clock when its floor last went from clean to soiled
    while (f.clock.minutes < kEnd && s.run(25) > 0) {
        if (u32(s, kScene) == 15) {  // the calendar waits for a touch
            s.touch(128, 96);
            continue;
        }
        if (!follow.sync(o)) continue;
        follow.compare(o, kWindow);
        if (o.waste == 0) waste_since = 0;
        else if (waste_since == 0) waste_since = o.minutes;
        if (next_feed < std::size(kFeeds) && o.minutes >= kFeeds[next_feed]) {
            next_feed++;
            core::Farm probe = f;
            if (probe.feed(0).refusal != core::Refusal::None) {
                refused++;
                std::printf("minute %u: no feeding (the core refuses: satiety %u)\n", o.minutes, f.digimon[0].satiety);
                continue;
            }
            s.touch(65, 183);  // the food tool, then a free spot of the floor
            s.run(200);
            s.touch(108, 108);
            s.run(4);
            if (!follow.sync(o)) {
                CHECK(false);
                break;
            }
            CHECK(f.feed(0).refusal == core::Refusal::None && o.stock.food == f.stock.food);
            std::printf("minute %u: fed (food %u)\n", o.minutes, f.stock.food);
            fed++;
            continue;
        }
        // Not while it eats (the core's meal, or +0x17C at 0 in the original): the tools interrupt the original's meal.
        const bool eating = f.digimon[0].eating || o.digimon[0].care.since_meal == 0;
        if (o.waste > 0 && !f.waste.empty() && !eating && played(waste_since, o.minutes) >= kWasteAge) {
            const std::vector<std::pair<int, int>> waste = floor_waste(s);
            s.touch(118, 183);  // the waste tool, then each waste
            s.run(60);
            for (const auto& [x, y] : waste) {
                s.touch(x, y);
                s.run(90);
            }
            if (!follow.sync(o)) continue;  // the night came: cleaned in the morning
            if (o.waste != 0) {  // the touch missed (the Digimon was in the way): both keep it, and it is tried again
                std::printf("minute %u: the waste tool missed (%u left), again later\n", o.minutes, o.waste);
                CHECK(++retries <= 5);
                waste_since = o.minutes;
                continue;
            }
            CHECK(f.clean(0).refusal == core::Refusal::None);
            std::printf("minute %u: cleaned %zu waste\n", o.minutes, waste.size());
            cleaned++;
        }
    }
    const bool end_same = !o.digimon.empty() && o.minutes == f.clock.minutes && o.days == f.clock.days &&
                          o.digimon[0].satiety == f.digimon[0].satiety && o.stock.food == f.stock.food &&
                          o.waste == f.waste.size() && o.digimon[0].care.hunger_clock == f.digimon[0].hunger_clock;
    std::printf("end at minute %u, day %u: original satiety %u, food %u, waste %u, hunger clock %u; core %u %u %zu %u\n",
                o.minutes, o.days, o.digimon.empty() ? 0 : o.digimon[0].satiety, o.stock.food, o.waste,
                o.digimon.empty() ? 0 : o.digimon[0].care.hunger_clock, f.digimon[0].satiety, f.stock.food,
                f.waste.size(), f.digimon[0].hunger_clock);
    CHECK(end_same && f.clock.minutes >= kEnd);
    CHECK(fed >= 1 && cleaned >= 2);
    if (failures) {
        std::fprintf(stderr, "%d check(s) failed\n", failures);
        return 1;
    }
    std::printf("care day: matched (%u blocks, %u matched with a shift of at most %u minutes; fed %u, refused %u, cleaned %u, "
                "missed %u)\n", follow.blocks, follow.windowed, kWindow, fed, refused, cleaned, retries);
    return 0;
}
