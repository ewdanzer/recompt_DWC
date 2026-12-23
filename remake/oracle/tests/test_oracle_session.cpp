// OracleSession: the recompiled game driven one command at a time (dwc-native --control), for the tests that compare
// the remake's core with the original (docs/plano-remake-cuidado.md, task 1).
//   test_oracle_session                                   a dwc-native that does not exist
//   test_oracle_session <dwc-native> <rom> <save> <script>  the slice save at the base: the care fields, write, run,
//                                                           stop. Exits 77 without the save.
#include <signal.h>
#include <sys/wait.h>

#include <cerrno>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <string>
#include <vector>

#include "oracle_session.hpp"

using namespace remake::oracle;

static int failures = 0;
#define CHECK(cond)                                                                    \
    do {                                                                               \
        if (!(cond)) {                                                                 \
            std::fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond); \
            failures++;                                                                \
        }                                                                              \
    } while (0)

namespace {

void test_missing_dwc_native() {
    OracleSession session;
    OracleConfig config;
    config.dwc_native = "/nonexistent/dwc-native";
    std::string error;
    CHECK(!session.start(config, error));
    CHECK(error.find("/nonexistent/dwc-native") != std::string::npos);
    CHECK(session.run(10) == 0);       // nothing to run: no crash
    CHECK(session.read(0x02000000, 4).empty());
    session.stop();                    // idempotent, never signals a pid <= 0
}

void test_live(const OracleConfig& config) {
    OracleSession session;
    std::string error;
    const bool started = session.start(config, error);
    if (!started) std::fprintf(stderr, "start: %s\n", error.c_str());
    CHECK(started);
    if (!started) return;
    const pid_t pid = session.pid();
    CHECK(pid > 0);

    CHECK(session.run_until_scene(3, 6000) > 0);
    const uint64_t at_base = session.run_until_base(6000);
    CHECK(at_base > 0);
    FarmSnapshot s = read_farm(session, at_base);
    CHECK(s.scene == 3);
    CHECK(s.digimon.size() == 1);
    if (s.digimon.empty()) return;
    const DigimonState& d = s.digimon[0];
    std::printf("base at frame %llu: minutes %u, satiety %u, hunger ticks %u, life %u, stock %u/%u/%u/%u\n",
                (unsigned long long)at_base, s.minutes, d.satiety, d.care.hunger_ticks, d.care.life, s.stock.food,
                s.stock.protein, s.stock.bandages, s.stock.medicine);
    CHECK(d.species == 14 && d.satiety == 4);
    CHECK(d.care.record_address != 0);
    CHECK(s.stock.food == 50 && s.stock.protein == 10 && s.stock.bandages == 10 && s.stock.medicine == 10);
    CHECK(d.care.life == 374);

    // write, then read it back
    session.write(d.care.record_address + 0x08, 2);
    CHECK(read_farm(session, at_base).digimon.at(0).satiety == 2);

    // the hunger ticks go up by one every 25 frames (2 game minutes, on odd minutes): 9 or 10 in 250 frames,
    // depending on where the 2-minute step falls
    const uint32_t ticks = d.care.hunger_ticks;
    const uint64_t later = session.run(250);
    CHECK(later == at_base + 250);
    const uint32_t ticks_after = read_farm(session, later).digimon.at(0).care.hunger_ticks;
    std::printf("hunger ticks %u -> %u after 250 frames\n", ticks, ticks_after);
    CHECK(ticks_after == ticks + 9 || ticks_after == ticks + 10);

    // a touch is accepted for the next frame
    CHECK(session.touch(128, 96));
    CHECK(session.run(10) == later + 10);

    session.stop();
    CHECK(session.pid() <= 0);
    errno = 0;
    CHECK(waitpid(pid, nullptr, WNOHANG) < 0 && errno == ECHILD);  // reaped: no dwc-native of this session left
    CHECK(session.run(1) == 0);
}

}  // namespace

int main(int argc, char** argv) {
    test_missing_dwc_native();
    if (argc == 5) {
        OracleConfig config;
        config.dwc_native = argv[1];
        config.rom = argv[2];
        config.save = argv[3];
        config.input_script = argv[4];
        if (!std::filesystem::exists(config.save)) {
            std::printf("skipped: no slice save at %s\n", argv[3]);
            return failures ? 1 : 77;
        }
        test_live(config);
    }
    if (failures) {
        std::fprintf(stderr, "%d check(s) failed\n", failures);
        return 1;
    }
    std::printf("oracle session: all checks passed\n");
    return 0;
}
