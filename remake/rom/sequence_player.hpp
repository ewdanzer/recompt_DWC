// Plays a sequence of the sound archive (SSEQ) once into samples, with the points where it repeats: the ARM7's player
// (docs/rom-facts.md, "Som", "Tocador do ARM7"), mixed without the hardware's volume steps (invented:
// docs/desenho-remake-som.md, "O extrator").
#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

#include "sound_data.hpp"

namespace remake::rom {

inline constexpr int kMusicRate = 32768;  // the DS's mixer, in samples a second

struct Rendered {
    std::vector<int16_t> stereo;                          // interleaved, at kMusicRate
    std::optional<std::pair<uint32_t, uint32_t>> loop;    // in frames: the end (excluded) goes back to the beginning
};

// Throws std::runtime_error for a sequence that is broken, never waits or lasts longer than kLongest.
Rendered render_sequence(const SoundData& data, size_t index);

}  // namespace remake::rom
