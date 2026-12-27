// The sequence player (docs/plano-remake-som.md, task 2), over sequences and waves invented here.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <stdexcept>

#include "sdat_builder.hpp"
#include "sequence_player.hpp"

static int failures = 0;
#define CHECK(cond)                                                                    \
    do {                                                                               \
        if (!(cond)) {                                                                 \
            std::fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond); \
            failures++;                                                                \
        }                                                                              \
    } while (0)

using namespace remake::rom;
using sdat::Bytes;

// A sine of 32 samples a turn at 16384 Hz: 512 Hz at its root key, 60, at a quarter of the full scale.
static Rendered play(const Bytes& commands, int volume = 127, sdat::Tone tone = {}) {
    std::vector<int16_t> sine;
    for (int i = 0; i < 32; i++) sine.push_back(int16_t(std::lround(8192 * std::sin(i * M_PI / 16))));
    sdat::Archive a;
    a.waves.push_back(sdat::pcm16(sine, 16384, 0));
    a.bank = {{1, {tone}, {}}};
    a.sequences.push_back({"SEQ", commands, volume});
    const Bytes bytes = a.build();
    return render_sequence(SoundData(bytes), 0);
}

static bool refused(const Bytes& commands) {
    try {
        play(commands);
    } catch (const std::runtime_error&) {
        return true;
    }
    return false;
}

static double side(const Rendered& r, int c, double from, double to) {  // loudness of a side between two seconds
    double sum = 0;
    const size_t a = size_t(from * kMusicRate), b = std::min(size_t(to * kMusicRate), r.stereo.size() / 2);
    for (size_t i = a; i < b; i++) sum += double(r.stereo[2 * i + size_t(c)]) * r.stereo[2 * i + size_t(c)];
    return b > a ? std::sqrt(sum / double(b - a)) : 0;
}

static double pitch(const Rendered& r, double from, double to) {  // rising zero crossings a second, on the left
    int n = 0;
    const size_t a = size_t(from * kMusicRate), b = size_t(to * kMusicRate);
    for (size_t i = a + 1; i < b && 2 * i < r.stereo.size(); i++) n += r.stereo[2 * i - 2] < 0 && r.stereo[2 * i] >= 0;
    return n / (to - from);
}

static bool near(double value, double wanted, double part = 0.02) { return std::abs(value - wanted) <= std::abs(wanted) * part; }

int main() {
    // At the tempo 120 a beat is 48 ticks, so 96 ticks are one second (docs/rom-facts.md, "Tocador do ARM7").
    const Bytes one = {0xC7, 1, 60, 127, 96, 0xFF};
    const Rendered r = play(one);
    CHECK(!r.loop);
    CHECK(near(double(r.stereo.size()) / 2 / kMusicRate, 1.0, 0.03));
    CHECK(near(pitch(r, 0.1, 0.9), 512));
    CHECK(near(side(r, 0, 0.1, 0.9), 8192 * M_SQRT1_2 / 2) && near(side(r, 1, 0.1, 0.9), 8192 * M_SQRT1_2 / 2));

    CHECK(near(pitch(play({0xC7, 1, 72, 127, 96, 0xFF}), 0.1, 0.9), 1024));            // an octave
    CHECK(near(pitch(play({0xC4, 127, 0xC5, 12, 0xC7, 1, 60, 127, 96, 0xFF}), 0.1, 0.9), 1018));  // bend, 12 semitones
    CHECK(near(pitch(play({0xC4, 0x80, 0xC5, 12, 0xC7, 1, 60, 127, 96, 0xFF}), 0.1, 0.9), 256));
    CHECK(near(double(play({0xE1, 240, 0, 0xC7, 1, 60, 127, 96, 0xFF}).stereo.size()) / 2 / kMusicRate, 0.5, 0.05));

    // Volumes are squares: 64 of 127 is 25.4%; the velocity, the track, the expression and the sequence each count.
    const double full = side(r, 0, 0.1, 0.9), quarter = 64.0 * 64 / 127 / 127;
    CHECK(near(side(play({0xC7, 1, 60, 64, 96, 0xFF}), 0, 0.1, 0.9), full * quarter, 0.03));
    CHECK(near(side(play({0xC1, 64, 0xC7, 1, 60, 127, 96, 0xFF}), 0, 0.1, 0.9), full * quarter, 0.03));
    CHECK(near(side(play({0xD5, 64, 0xC7, 1, 60, 127, 96, 0xFF}), 0, 0.1, 0.9), full * quarter, 0.03));
    CHECK(near(side(play(one, 64), 0, 0.1, 0.9), full * quarter, 0.03));
    CHECK(side(play({0xC1, 0, 0xC7, 1, 60, 127, 96, 0xFF}), 0, 0.1, 0.9) == 0);
    const Rendered left = play({0xC0, 0, 0xC7, 1, 60, 127, 96, 0xFF});
    CHECK(near(side(left, 0, 0.1, 0.9), 2 * full) && side(left, 1, 0.1, 0.9) == 0);

    // A slow attack rises; a slow release goes on after the note ends.
    sdat::Tone slow;
    slow.attack = 20;
    const Rendered rising = play(one, 127, slow);
    CHECK(side(rising, 0, 0, 0.05) < side(rising, 0, 0.2, 0.4) && side(rising, 0, 0.2, 0.4) < 1.01 * full);
    slow = {};
    slow.release = 40;
    const Rendered fading = play(one, 127, slow);
    CHECK(side(fading, 0, 1.1, 1.2) > 0 && side(fading, 0, 1.1, 1.2) < 0.9 * full);
    // Vibrato at its depth of a semitone moves the pitch, and back.
    CHECK(near(pitch(play({0xCA, 127, 0xCB, 16, 0xC7, 1, 60, 127, 96, 0xFF}), 0, 1), 512, 0.03));

    // Two tracks at once: the second is opened by 93, at its offset; `fe` says which exist.
    const Rendered two = play({0xFE, 3, 0, 0x93, 1, 14, 0, 0, 0xC7, 1, 60, 127, 48, 0xFF, 0xC7, 1, 60, 127, 48, 0xFF});
    CHECK(near(side(two, 0, 0.1, 0.4), 2 * full, 0.05));
    // Without C7 the notes do not wait: a chord. 80 waits. Then a call (95) and its return (FD).
    CHECK(near(side(play({60, 127, 96, 60, 127, 96, 0x80, 96, 0xFF}), 0, 0.1, 0.9), 2 * full, 0.05));
    CHECK(near(double(play({0xC7, 1, 0x95, 7, 0, 0, 0xFF, 60, 127, 96, 0xFD}).stereo.size()) / 2 / kMusicRate, 1.0, 0.03));

    // A loop: half a second of introduction, then a second (60 then 72) for ever.
    const Rendered loop = play({0xC7, 1, 48, 127, 48, 60, 127, 48, 72, 127, 48, 0x94, 5, 0, 0});
    CHECK(loop.loop.has_value());
    if (loop.loop) {
        const auto [begin, end] = *loop.loop;
        CHECK(near(end - begin, kMusicRate, 0.01) && begin >= 4 * kMusicRate && size_t(end) * 2 == loop.stereo.size());
        // Going back is no jump: what follows `begin` sounds like what would follow `end`, in the same place of the turn.
        const double b = double(begin) / kMusicRate, e = double(end) / kMusicRate;
        CHECK(near(pitch(loop, b + 0.05, b + 0.2), pitch(loop, b + 0.05 + 0, b + 0.2)) && near(side(loop, 0, b - 0.3, b), side(loop, 0, e - 0.3, e), 0.05));
        const int step = std::abs(loop.stereo[2 * size_t(end) - 2] - loop.stereo[2 * size_t(begin) - 2]);
        CHECK(step <= 200);  // the last frame meets the one before the beginning
    }
    // Two tracks with loops of half a second and a third: the shortest that holds both, one second.
    const Rendered both = play({0xFE, 3, 0, 0x93, 1, 17, 0, 0, 0xC7, 1, 60, 127, 48, 0x94, 8, 0, 0,
                                0xC7, 1, 72, 127, 32, 0x94, 17, 0, 0});
    CHECK(both.loop && near(both.loop->second - both.loop->first, kMusicRate, 0.01));

    // Broken ones end in an error, not in a hang.
    CHECK(refused({0x94, 0, 0, 0}));                           // a turn that takes no time
    CHECK(refused({0x95, 0, 0, 0}));                           // calls without end
    CHECK(refused({0xC7, 1, 60, 127}) && refused({0x94, 0xFF, 0xFF, 0}) && refused({0xB0, 0, 0, 0}));
    CHECK(refused({0x80, 0xFF, 0xFF, 0xFF, 0x7F, 0xFF}));      // hours of silence
    // Notes of an instrument that is not there, and more at once than the 16 channels.
    Bytes many = {0x81, 9, 60, 127, 48, 0x81, 0};
    for (uint8_t k = 40; k < 70; k++) many.insert(many.end(), {k, 100, 96});
    many.insert(many.end(), {0x80, 96, 0xFF});
    CHECK(side(play(many), 0, 0.1, 0.9) > 0);
    if (failures) return 1;
    std::printf("sequence player OK\n");
    return 0;
}
