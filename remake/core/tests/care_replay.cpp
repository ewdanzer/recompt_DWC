// The remake's core alone, on a care script: what FarmCore must end with when Godot plays the same script
// (remake/tests/care_acceptance.py). Prints the farm at the end as one JSON line.
//   remake-care-replay --until <minutes> [<minutes>:feed | <minutes>:clean]...
// Commands are given in the core's minutes (since the start of the year), in order; the farm is the slice's.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#include "farm.hpp"
#include "species_fixture.hpp"

using namespace remake::core;

int main(int argc, char** argv) {
    uint32_t until = 0;
    Farm f = slice_farm();
    for (int i = 1; i < argc; i++) {
        if (std::strcmp(argv[i], "--until") == 0 && i + 1 < argc) {
            until = uint32_t(std::strtoul(argv[++i], nullptr, 10));
            continue;
        }
        const std::string arg = argv[i];
        const size_t colon = arg.find(':');
        if (colon == std::string::npos) {
            std::fprintf(stderr, "bad command: %s\n", argv[i]);
            return 2;
        }
        const uint32_t at = uint32_t(std::strtoul(arg.substr(0, colon).c_str(), nullptr, 10));
        const std::string what = arg.substr(colon + 1);
        while (f.clock.minutes < at) f.step(1);  // the clock jumps at night: "<" also stops at the next day's 07:00
        if (f.clock.minutes != at) {
            std::fprintf(stderr, "the clock never shows minute %u (it went from before it to %u)\n", at, f.clock.minutes);
            return 2;
        }
        if (what == "feed") f.feed(0);
        else if (what == "clean") f.clean(0);
        else {
            std::fprintf(stderr, "bad command: %s\n", argv[i]);
            return 2;
        }
    }
    while (f.clock.minutes < until) f.step(1);
    const Digimon& d = f.digimon.at(0);
    std::printf("{\"minutes\": %u, \"days\": %u, \"satiety\": %u, \"food_on_floor\": %u, \"eating\": %s, "
                "\"waste\": %zu, \"food\": %u}\n",
                f.clock.minutes, f.clock.days, d.satiety, d.food_on_floor, d.eating ? "true" : "false", f.waste.size(),
                f.stock.food);
    return 0;
}
