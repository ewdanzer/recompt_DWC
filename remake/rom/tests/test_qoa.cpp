// The QOA encoder (docs/plano-remake-som.md, task 2).
#include <cmath>
#include <cstdio>
#include <vector>

#include "qoa.hpp"

static int failures = 0;
#define CHECK(cond)                                                                    \
    do {                                                                               \
        if (!(cond)) {                                                                 \
            std::fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond); \
            failures++;                                                                \
        }                                                                              \
    } while (0)

using namespace remake::rom;

int main() {
    // Two tones, a different one a side, across three frames of 5120 samples, the last one short.
    const int frames = 11003;
    std::vector<int16_t> in;
    for (int i = 0; i < frames; i++) {
        in.push_back(int16_t(12000 * std::sin(i * 0.05)));
        in.push_back(int16_t(9000 * std::sin(i * 0.02) + 4000 * std::sin(i * 0.31)));
    }
    const std::vector<uint8_t> file = qoa_encode(in, 2, 32768);
    CHECK(file.size() == 8 + 2 * (8 + 2 * 16 + 2 * 256 * 8) + (8 + 2 * 16 + 2 * 39 * 8));  // 763 samples: 39 slices
    CHECK(file[0] == 'q' && file[1] == 'o' && file[2] == 'a' && file[3] == 'f');
    CHECK((file[4] << 24 | file[5] << 16 | file[6] << 8 | file[7]) == frames);
    CHECK(file[8] == 2 && (file[9] << 16 | file[10] << 8 | file[11]) == 32768 && (file[12] << 8 | file[13]) == 5120);
    const std::vector<int16_t> out = qoa_decode(file);
    CHECK(out.size() == in.size());
    double noise = 0, signal = 0;
    for (size_t i = 0; i < in.size() && i < out.size(); i++) {
        noise += std::pow(double(in[i]) - out[i], 2);
        signal += std::pow(double(in[i]), 2);
    }
    const double snr = 10 * std::log10(signal / noise);
    CHECK(snr > 35);
    // Full-scale noise may not overflow, and one channel of silence stays silent.
    std::vector<int16_t> loud;
    uint32_t r = 1;
    for (int i = 0; i < 6000; i++) loud.push_back((r = r * 1664525 + 1013904223) & 0x10000 ? 32767 : -32768);
    CHECK(qoa_decode(qoa_encode(loud, 1, 11025)).size() == loud.size());
    for (int16_t s : qoa_decode(qoa_encode(std::vector<int16_t>(100, 0), 1, 8000))) CHECK(std::abs(s) <= 8);
    if (failures) return 1;
    std::printf("qoa OK (%.1f dB)\n", snr);
    return 0;
}
