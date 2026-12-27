// The Quite OK Audio format (qoaformat.org), which Godot's AudioStreamWAV plays: 16-bit samples at 3.2 bits each.
#pragma once

#include <cstdint>
#include <span>
#include <vector>

namespace remake::rom {

// `samples` is interleaved. The whole file, header included.
std::vector<uint8_t> qoa_encode(std::span<const int16_t> samples, int channels, int rate);
// For the tests: the samples of qoa_encode's output, interleaved.
std::vector<int16_t> qoa_decode(std::span<const uint8_t> file);

}  // namespace remake::rom
