// The farm's generator (docs/desenho-remake-ciclo-treino.md: invented, the original's is not followed): splitmix64
// over a state the farm keeps and the save carries.
#pragma once

#include <cstdint>

namespace remake::core {

struct Rng {
    uint64_t& state;

    uint64_t next() {
        uint64_t z = (state += 0x9E3779B97F4A7C15ull);
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
        return z ^ (z >> 31);
    }
    uint32_t below(uint32_t n) { return uint32_t(next() % n); }  // n > 0
};

}  // namespace remake::core
