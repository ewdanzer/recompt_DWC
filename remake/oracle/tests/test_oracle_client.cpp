// OracleClient: the recompiled game as a separate process (dwc-native --control), its farm read in the background.
//   test_oracle_client                                   a dwc-native that does not exist
//   test_oracle_client <dwc-native> <rom> <save> <script>  the slice save in the real game: farm, speed, the save
//                                                          left alone, a killed process. Exits 77 without the save.
#include <signal.h>

#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <thread>
#include <vector>

#include "oracle_client.hpp"

using namespace remake::oracle;
using namespace std::chrono_literals;

static int failures = 0;
#define CHECK(cond)                                                                    \
    do {                                                                               \
        if (!(cond)) {                                                                 \
            std::fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond); \
            failures++;                                                                \
        }                                                                              \
    } while (0)

namespace {

std::vector<char> file_bytes(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

// Waits up to `limit` for a snapshot that satisfies `ok`; returns the last one seen.
template <class Ok>
std::optional<FarmSnapshot> wait_for(const OracleClient& client, std::chrono::milliseconds limit, Ok ok) {
    const auto end = std::chrono::steady_clock::now() + limit;
    std::optional<FarmSnapshot> last;
    while (std::chrono::steady_clock::now() < end) {
        last = client.latest();
        if (last && ok(*last)) break;
        std::this_thread::sleep_for(20ms);
    }
    return last;
}

void test_missing_dwc_native() {
    OracleClient client;
    OracleConfig config;
    config.dwc_native = "/nonexistent/dwc-native";
    config.rom = "/nonexistent/rom.nds";
    std::string error;
    CHECK(!client.start(config, error));
    CHECK(error.find("/nonexistent/dwc-native") != std::string::npos);
    CHECK(!client.running());
}

void test_live(const OracleConfig& base) {
    const std::vector<char> save_before = file_bytes(base.save);
    {
        OracleClient client;
        std::string error;
        const bool started = client.start(base, error);
        CHECK(started);
        if (!error.empty()) std::fprintf(stderr, "start: %s\n", error.c_str());
        CHECK(client.running());
        if (!started) return;

        // The farm, within 10 s of starting (the client fast-forwards the boot).
        auto s = wait_for(client, 10s, [](const FarmSnapshot& f) { return f.scene == 3 && !f.digimon.empty(); });
        CHECK(s && s->scene == 3);
        CHECK(s && !s->digimon.empty() && s->digimon[0].species == 14 && s->digimon[0].name == "BOTAMON");
        if (s) std::printf("farm at frame %llu, minute %u\n", (unsigned long long)s->frame, s->minutes);

        // Speed 8: at least 20 game minutes in 3 s.
        client.set_speed(8);
        const uint32_t before = client.latest() ? client.latest()->minutes : 0;
        std::this_thread::sleep_for(3s);
        const uint32_t after = client.latest() ? client.latest()->minutes : 0;
        std::printf("speed 8: minutes %u -> %u\n", before, after);
        CHECK(after >= before + 20);

        // A killed process: noticed within 1 s, the last state kept, the error says so.
        // Never kill(pid <= 0): -1 would signal every process of the user, 0 the whole process group.
        const pid_t pid = client.pid();
        CHECK(pid > 0);
        if (pid <= 0) return;
        CHECK(kill(pid, SIGKILL) == 0);
        const auto end = std::chrono::steady_clock::now() + 1s;
        while (client.running() && std::chrono::steady_clock::now() < end) std::this_thread::sleep_for(10ms);
        CHECK(!client.running());
        CHECK(client.latest() && !client.latest()->digimon.empty() && client.latest()->digimon[0].species == 14);
        std::printf("after kill: %s\n", client.error().c_str());
        CHECK(client.error().find("dwc-native stopped") != std::string::npos);
    }
    CHECK(file_bytes(base.save) == save_before);  // the original save is never written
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
    std::printf("oracle client: all checks passed\n");
    return 0;
}
