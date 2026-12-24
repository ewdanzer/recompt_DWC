// HP and TP between battles, the recompiled game and the remake's core side by side (docs/plano-remake-batalha.md,
// task 14; docs/rom-facts.md, "HP e TP entre lutas" and "Enfermaria"). The same values are written on both sides and
// compared after every block of 25 frames of the day, and the morning after the night:
//   1. outside: max HP 3 000, HP 100, max TP 200, TP 0 at the slice's 08:40, played to 22:00 and through the night;
//   2. in the infirmary: the cage type written as the Mini Infirmary (15) on the first day, so that the base builds
//      the Digimon in it the next morning, when the core rests it; the same values written, the day played, HP
//      written low again before the night (the day fills it), and the night. On that morning both stage clocks go
//      back 600 ticks (an even number, so the tick's parity, which the infirmary's period reads, stays as played):
//      the slice's Botamon would otherwise evolve on the morning compared.
// The care (clock, stock, hunger clock, satiety and waste) is followed as in care_day_oracle; the waste not while the
// Digimon rests in the infirmary: the original's comes out only when it stands on a floor tile (ov018:0x0211DFCC; it
// came at +0x198 = 330 instead of 190), the core's waits for the wake.
//   recovery_oracle <dwc-native> <rom> <save> <script> <base layer dir>   exits 77 without them
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>

#include "farm_json.hpp"
#include "growth_data.hpp"
#include "oracle_follow.hpp"

using namespace remake;
using namespace remake::oracle_test;

namespace {

constexpr uint32_t kList = 0x0211247C;  // the farm's Digimon list (remake/tools/care_probe.py)
// record offsets (docs/rom-facts.md, "Ficha do Digimon", "Enfermaria")
constexpr uint32_t kHp = 0x58, kTp = 0x5C, kHpMax = 0x60, kTpMax = 0x64, kCage = 0x14, kStageClock = 0x194;
constexpr uint32_t kMiniInfirmary = 15;
constexpr uint32_t kWindow = 40;
constexpr uint32_t kShift = 600;

std::string read_text(const std::filesystem::path& p) {
    std::ifstream in(p, std::ios::binary);
    std::stringstream s;
    s << in.rdbuf();
    return s.str();
}

uint32_t record(oracle::OracleSession& s) {
    const uint32_t list = u32(s, kList);
    return list && u32(s, list + 4) ? u32(s, list + 0x0C) : 0;
}

struct Side {
    oracle::OracleSession& s;
    core::Farm& f;
    Follow& follow;
    uint32_t compared = 0, wrong = 0;

    void write_hp(uint32_t hp, uint32_t tp) {
        const uint32_t r = record(s);
        s.write(r + kHpMax, 3000);
        s.write(r + kTpMax, 200);
        s.write(r + kHp, hp);
        s.write(r + kTp, tp);
        core::Digimon& d = f.digimon[0];
        d.max_hp = 3000;
        d.max_tp = 200;
        d.hp = hp;
        d.tp = tp;
    }
    // HP and TP of both now; false (and printed, the first 10) when they differ
    bool same(const char* what) {
        const uint32_t r = record(s), hp = u32(s, r + kHp), tp = u32(s, r + kTp);
        compared++;
        const bool ok = hp == f.digimon[0].hp && tp == f.digimon[0].tp;
        if (!ok && wrong++ < 10)
            std::fprintf(stderr, "%s, minute %u: original HP %u TP %u; core %u %u\n", what,
                         core::minute_of_day(f.clock), hp, tp, f.digimon[0].hp, f.digimon[0].tp);
        return ok;
    }
    // Plays to 22:00 (or to `stop`, a minute of the day), comparing the care and, with `hp`, HP and TP each block.
    void day(bool hp, uint32_t stop = core::kDayEnd) {
        oracle::FarmSnapshot o;
        while (core::minute_of_day(f.clock) < stop && s.run(25) > 0) {
            if (u32(s, kScene) == 15) return;  // the calendar: the night came
            if (!follow.sync(o)) continue;
            follow.compare(o, kWindow);
            if (hp && core::minute_of_day(f.clock) >= core::kDayStart + 5) CHECK(same("day"));
        }
    }
    // The night and the morning, to 07:05 (the original applies the night some frames after the base comes back),
    // then to the original's next tick. Its counters tick every 2 minutes counted from the frames of the base's
    // return, so on a morning they may tick on even minutes (07:04, 07:06...) while the core ticks on odd ones; a
    // block of 25 frames is 2 minutes, so reading both sides right after the original's tick keeps every following
    // block after the same tick on both sides (rom-facts "HP e TP entre lutas").
    bool night() {
        if (!through_the_night(s)) return false;
        oracle::FarmSnapshot o;
        while (s.run(25) > 0)
            if (follow.sync(o) && core::minute_of_day(f.clock) >= core::kDayStart + 5) {
                const uint32_t tick = u32(s, record(s) + kStageClock);
                for (int i = 0; i < 60 && u32(s, record(s) + kStageClock) == tick; i++) s.run(1);
                return follow.sync(o);
            }
        return false;
    }
};

bool outside(const oracle::OracleConfig& config, const core::SpeciesTable& t, const core::GrowthData& g) {
    oracle::OracleSession s;
    if (!start(s, config)) return false;
    std::string error;
    core::Farm f = *core::new_game(t, error);
    s.run(26);
    Follow follow{s, f, 520};
    follow.growth = &g;
    Side side{s, f, follow};
    oracle::FarmSnapshot o;
    CHECK(follow.sync(o) && o.minutes == 520);
    side.write_hp(100, 0);
    side.day(true);
    CHECK(side.night());
    CHECK(side.same("the morning"));
    std::printf("outside: %u comparisons, %u different; the morning: HP %u, TP %u\n", side.compared, side.wrong,
                f.digimon[0].hp, f.digimon[0].tp);
    CHECK(side.compared > 350 && f.digimon[0].tp == 200);  // 08:40 to 22:00 is 400 blocks of 2 minutes
    return true;
}

bool infirmary(const oracle::OracleConfig& config, const core::SpeciesTable& t, const core::GrowthData& g) {
    oracle::OracleSession s;
    if (!start(s, config)) return false;
    std::string error;
    core::Farm f = *core::new_game(t, error);
    s.run(26);
    Follow follow{s, f, 520};
    follow.growth = &g;
    Side side{s, f, follow};
    oracle::FarmSnapshot o;
    CHECK(follow.sync(o) && o.minutes == 520);
    s.write(record(s) + kCage, kMiniInfirmary);
    side.day(false);
    CHECK(side.night());
    CHECK(u32(s, record(s) + kCage) == kMiniInfirmary);
    const uint32_t clock = u32(s, record(s) + kStageClock);
    s.write(record(s) + kStageClock, clock - kShift);
    CHECK(f.digimon[0].stage_clock == clock);
    f.digimon[0].stage_clock -= kShift;
    f.digimon[0].next_hunger -= kShift;
    side.write_hp(100, 0);
    CHECK(f.rest(0, g).refusal == core::Refusal::None);
    follow.waste = false;
    side.day(true, 21 * 60 + 30);
    side.write_hp(318, 0);
    side.day(true);
    CHECK(side.night());
    CHECK(side.same("the morning in the infirmary"));
    std::printf("infirmary: %u comparisons, %u different; the morning: HP %u, TP %u, resting %d, cage %u; waste %u "
                "in the original, %zu in the core\n",
                side.compared, side.wrong, f.digimon[0].hp, f.digimon[0].tp, int(f.digimon[0].resting),
                u32(s, record(s) + kCage), oracle::read_farm(s, s.frame()).waste, f.waste.size());
    CHECK(side.compared > 350 && f.digimon[0].hp > 318 + 1000);
    return true;
}

}  // namespace

int main(int argc, char** argv) {
    if (argc != 6) {
        std::fprintf(stderr, "usage: recovery_oracle <dwc-native> <rom> <save> <script> <base layer dir>\n");
        return 2;
    }
    const std::filesystem::path base = std::filesystem::path(argv[5]) / "data";
    for (const std::filesystem::path& p : {std::filesystem::path(argv[1]), std::filesystem::path(argv[2]),
                                           std::filesystem::path(argv[3]), base / "species.json"})
        if (!std::filesystem::exists(p)) {
            std::printf("skipped: %s not found\n", p.c_str());
            return 77;
        }
    oracle::OracleConfig config;
    config.dwc_native = argv[1];
    config.rom = argv[2];
    config.save = argv[3];
    config.input_script = argv[4];
    std::string error;
    const auto t = core::SpeciesTable::load(read_text(base / "species.json"), error);
    if (!t) {
        std::fprintf(stderr, "species: %s\n", error.c_str());
        return 1;
    }
    const auto g = core::GrowthData::load(read_text(base / "evolutions.json"), read_text(base / "facilities.json"),
                                          read_text(base / "rules.json"), *t, error);
    if (!g) {
        std::fprintf(stderr, "growth: %s\n", error.c_str());
        return 1;
    }
    CHECK(outside(config, *t, *g));
    CHECK(infirmary(config, *t, *g));
    if (failures) {
        std::fprintf(stderr, "%d check(s) failed\n", failures);
        return 1;
    }
    std::printf("recovery: matched\n");
    return 0;
}
