// Evolution, the recompiled game and the remake's core side by side (docs/plano-remake-ciclo-treino.md, task 9). From
// the slice at the base, for each case: an affinity written in the record, the Botamon's deadline at 30 when the case
// says so, the clock at 21:40, the night, and the morning to 07:30. The core plays the same minutes from new_game.json
// on the base layer remake-extract wrote, with the deadline from a remake layer of this test. The species each side
// becomes must be the same, and at the minute it changes the stage clock and the waste counter are 0 in both.
//   growth_oracle <dwc-native> <rom> <save> <script> <base layer dir>   exits 77 without them
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>

#include "data_files.hpp"
#include "evolution.hpp"
#include "farm_json.hpp"
#include "growth_data.hpp"
#include "oracle_follow.hpp"

using namespace remake;
using namespace remake::oracle_test;

namespace {

constexpr uint32_t kList = 0x0211247C;                            // the Digimon list (docs/rom-facts.md)
constexpr uint32_t kSpeciesTable = 0x020C1978, kSpeciesSize = 0x84;  // arm9: the species table
constexpr uint32_t kHoly = 0x128, kDark = 0x130, kStageClock = 0x194, kSinceWaste = 0x198;
constexpr uint32_t kNight = 21 * 60 + 40, kMorning = 7 * 60 + 30;

struct Case {
    const char* label;
    uint32_t holy, dark;
    bool short_deadline;  // 30
};
constexpr Case kCases[] = {{"Holy 20, deadline 30", 20, 0, true},
                           {"Dark 20, deadline 30", 0, 20, true},
                           {"Holy 19, deadline 30", 19, 0, true},
                           {"Holy 20, deadline as it is", 20, 0, false}};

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

struct Result {
    std::string species;
    uint32_t stage_clock = ~0u, since_waste = ~0u;  // at the minute the species changed
};

const core::Species* by_index(const core::SpeciesTable& t, uint32_t index) {
    for (const core::Species& sp : t.all())
        if (sp.index == index) return &sp;
    return nullptr;
}

Result original(const oracle::OracleConfig& config, const Case& c, const core::SpeciesTable& t) {
    Result r;
    oracle::OracleSession s;
    if (!start(s, config)) return r;
    const uint32_t rec = record(s);
    const uint32_t start_species = rec ? u32(s, rec) : 0;
    if (!rec) return r;
    s.write(rec + kHoly, c.holy);
    s.write(rec + kDark, c.dark);
    if (c.short_deadline) s.write(kSpeciesTable + kSpeciesSize * start_species + 0x28, 30);  // +0x28 u16, +0x2A 0
    s.write(kMinutes, kNight);
    if (!through_the_night(s)) {
        std::fprintf(stderr, "%s: the night did not pass\n", c.label);
        return r;
    }
    // Two frames at a time, so the clocks are read at the frame the species changes.
    uint32_t now = record(s) ? u32(s, record(s)) : 0;
    while (now == start_species && u32(s, kMinutes) % core::kMinutesPerDay < kMorning && s.run(2) > 0)
        now = record(s) ? u32(s, record(s)) : 0;
    if (const core::Species* sp = by_index(t, now)) r.species = sp->id;
    else r.species = "index " + std::to_string(now);
    if (now != start_species && record(s)) {
        r.stage_clock = u32(s, record(s) + kStageClock);
        r.since_waste = u32(s, record(s) + kSinceWaste);
    }
    return r;
}

Result core_side(const Case& c, const core::SpeciesTable& t, const core::GrowthData& g) {
    Result r;
    std::string error;
    auto farm = core::new_game(t, error);
    if (!farm) {
        std::fprintf(stderr, "new game: %s\n", error.c_str());
        return r;
    }
    core::Farm& f = *farm;
    f.enter(g);  // the base entry's check, before the affinity is written (as in the original)
    f.digimon[0].affinity[size_t(core::Category::Holy)] = int32_t(c.holy);
    f.digimon[0].affinity[size_t(core::Category::Dark)] = int32_t(c.dark);
    f.clock.minutes = kNight;
    const std::string start = f.digimon[0].species;
    while (f.digimon[0].species == start &&
           !(core::day_of_year(f.clock) == 1 && core::minute_of_day(f.clock) >= kMorning))
        f.step(1, &g);
    r.species = f.digimon[0].species;
    if (r.species != start) {
        r.stage_clock = f.digimon[0].stage_clock;
        r.since_waste = f.digimon[0].since_waste;
    }
    return r;
}

}  // namespace

int main(int argc, char** argv) {
    if (argc != 6) {
        std::fprintf(stderr, "usage: growth_oracle <dwc-native> <rom> <save> <script> <base layer dir>\n");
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
    const std::string species = read_text(base / "species.json");
    const auto normal = core::SpeciesTable::load(species, error);
    const auto short_deadline = core::SpeciesTable::load(
        species, R"({"layer": "remake", "format": 1, "species": [{"id": "botamon", "deadline": 30}]})",
        core::data_file("remake/data.json"), error);
    if (!normal || !short_deadline) {
        std::fprintf(stderr, "species: %s\n", error.c_str());
        return 1;
    }
    const std::string evolutions = read_text(base / "evolutions.json"), facilities = read_text(base / "facilities.json"),
                      rules = read_text(base / "rules.json");
    for (const Case& c : kCases) {
        const core::SpeciesTable& t = c.short_deadline ? *short_deadline : *normal;
        const auto g = core::GrowthData::load(evolutions, facilities, rules, t, error);
        if (!g) {
            std::fprintf(stderr, "growth: %s\n", error.c_str());
            return 1;
        }
        const Result o = original(config, c, *normal);
        const Result k = core_side(c, t, *g);
        const bool same = !o.species.empty() && o.species == k.species && o.species != "botamon";
        const bool clocks = o.stage_clock == 0 && o.since_waste == 0 && k.stage_clock == 0 && k.since_waste == 0;
        std::printf("%s: original %s (clocks %u, %u), core %s (clocks %u, %u)\n", c.label, o.species.c_str(),
                    o.stage_clock, o.since_waste, k.species.c_str(), k.stage_clock, k.since_waste);
        CHECK(same && clocks);
    }
    if (failures) {
        std::fprintf(stderr, "%d check(s) failed\n", failures);
        return 1;
    }
    std::printf("growth oracle: the four cases matched\n");
    return 0;
}
