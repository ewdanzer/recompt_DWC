// The sound queue between the game and the sound card (SoundQueue), on a simulated clock: a "game" that hands over a
// steady tone frame by frame and a "card" that takes blocks of samples at its own speed. What the card gets must be
// that tone, without gaps or clicks, and not much later than the game made it. Also the WAV file's header.
#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <string>
#include <vector>

#include "audio.hpp"

static int failures = 0;
#define CHECK(cond)                                                       \
    do {                                                                  \
        if (!(cond)) {                                                    \
            std::fprintf(stderr, "%s:%d: CHECK(%s)\n", __FILE__, __LINE__, #cond); \
            failures++;                                                   \
        }                                                                 \
    } while (0)

static constexpr double kFps = 33513982.0 / 560190.0, kTone = 440.0, kPi = 3.14159265358979;
static constexpr int kLevel = 10000;

struct Heard {
    int gaps = 0;           // blocks the queue could not fill, after the sound began
    double last_gap = 0;    // when the last one was, in seconds
    int clicks = 0;         // steps larger than the tone has, away from gaps
    double last_click = 0;
    double max_delay = 0;   // of the queue, in seconds, over the last half
    double min_pitch = 9, max_pitch = 0;  // of the tone, over any half second after the first
};

// `card_speed`: the card's clock against the game's. `frame_at(n)`: when frame n is handed over, in seconds.
static Heard play(double seconds, double card_speed, const std::function<double(int)>& frame_at, int kBlock = 1024) {
    const SDL_AudioSpec spec{SDL_AUDIO_S16, 2, 48000};
    SDL_AudioStream* stream = SDL_CreateAudioStream(&spec, &spec);
    CHECK(stream != nullptr);
    if (!stream) return {};
    app::SoundQueue queue(stream, kBlock);
    Heard h;
    std::vector<int16_t> frame, block(size_t(kBlock) * 2);
    std::vector<double> crossings;  // when the tone rises through zero, on the card's clock
    double phase = 0, owed = 0, card = 0;
    int last = 0;
    bool begun = false, whole = false;
    for (int n = 0; frame_at(n) < seconds; n++) {
        for (; card < frame_at(n); card += kBlock / (48000.0 * card_speed)) {
            const int got = SDL_GetAudioStreamData(stream, block.data(), kBlock * 4) / 4;
            if (begun && got < kBlock) h.gaps++, h.last_gap = card;
            for (int i = 0; i < got; i++) {
                const int v = block[size_t(i) * 2];
                begun = begun || v != 0;
                // The tone rises by 576 a sample at most; a little more when it is played faster.
                if (whole && std::abs(v - last) > 700) h.clicks++, h.last_click = card;
                if (last < 0 && v >= 0) crossings.push_back(card + (i - double(v) / (v - last)) / 48000.0 / card_speed);
                last = v, whole = begun;
            }
            if (got < kBlock) whole = false, last = 0;
        }
        owed += 48000.0 / kFps;
        frame.clear();
        for (; owed >= 1; owed--, phase += 2 * kPi * kTone / 48000) {
            const int16_t v = int16_t(std::lround(kLevel * std::sin(phase)));
            frame.insert(frame.end(), {v, v});
        }
        queue.push(frame.data(), frame.size() / 2);
        if (frame_at(n) > seconds / 2) h.max_delay = std::max(h.max_delay, SDL_GetAudioStreamQueued(stream) / 4 / 48000.0);
    }
    for (size_t i = size_t(kTone), step = size_t(kTone / 2); i + step < crossings.size(); i += step) {
        const double pitch = double(step) / (crossings[i + step] - crossings[i]) / kTone;
        h.min_pitch = std::min(h.min_pitch, pitch), h.max_pitch = std::max(h.max_pitch, pitch);
    }
    SDL_DestroyAudioStream(stream);
    return h;
}

static double steady(int n) { return n / kFps; }

static void show(const char* what, const Heard& h) {
    std::printf("%-34s %3d gaps, %3d clicks, delay up to %3.0f ms, pitch %.4f to %.4f\n", what, h.gaps, h.clicks,
                h.max_delay * 1000, h.min_pitch, h.max_pitch);
}

// No sound card runs at exactly the game's speed. The difference must not become a gap every so often.
static void test_card_clock() {
    for (double speed : {1.0, 1.0002, 0.9998, 1.01, 0.99}) {
        const Heard h = play(60, speed, steady);
        show(("card at " + std::to_string(speed) + " of the speed").c_str(), h);
        CHECK(h.gaps == 0);
        CHECK(h.clicks == 0);
        CHECK(h.max_delay < 0.1);
        // Heard on the card's clock, the tone may be off by what the clocks differ, and by a hair more on the way.
        const double off = std::abs(speed - 1) + 0.004;
        CHECK(h.min_pitch > 1 - off && h.max_pitch < 1 + off);
    }
}

// SDL asks for blocks of 1024 samples, and the system may insist on others.
static void test_card_blocks() {
    for (int block : {256, 512, 2048, 4096}) {
        const Heard h = play(60, 1.0002, steady, block);
        show(("card with blocks of " + std::to_string(block)).c_str(), h);
        CHECK(h.gaps == 0);
        CHECK(h.clicks == 0);
        CHECK(h.max_delay < 0.06 + 1.5 * block / 48000.0);
    }
}

// A computer that is late with a frame now and then: up to 15 ms.
static void test_uneven_frames() {
    const Heard h = play(60, 1.0002, [](int n) { return n / kFps + (n * 7919 % 100 < 10 ? 0.015 : 0.0); });
    show("frames up to 15 ms late", h);
    CHECK(h.gaps == 0);
    CHECK(h.clicks == 0);
}

// The program stops for 0.3 s (a window dragged, a busy disk): one gap, then the sound is whole again at once.
static void test_stall() {
    const Heard h = play(20, 1.0, [](int n) { return n / kFps + (n >= 300 ? 0.3 : 0.0); });
    show("stopped for 0.3 s at 5 s", h);
    CHECK(h.gaps > 0);
    CHECK(h.last_gap < 300 / kFps + 0.35);
    CHECK(h.last_click < 300 / kFps + 0.4);
    CHECK(h.max_delay < 0.1);
}

// Without pacing the game makes far more sound than can be played: the queue must not grow with it.
static void test_unpaced() {
    const Heard h = play(10, 1.0, [](int n) { return n / kFps / 5; });
    show("five times too fast", h);
    CHECK(h.max_delay < 0.25);
}

static void test_wav() {
    const auto path = std::filesystem::temp_directory_path() / "test_app_audio.wav";
    std::string error;
    app::WavFile wav;
    CHECK(wav.open(path.string(), error));
    const int16_t samples[] = {1, -2, 3, -4, 5, -6};
    wav.push(samples, 2), wav.push(samples + 4, 1);
    CHECK(wav.close());
    std::ifstream f(path, std::ios::binary);
    const std::string got((std::istreambuf_iterator<char>(f)), {});
    const uint8_t want[44] = {'R', 'I', 'F', 'F', 48,   0, 0, 0, 'W', 'A', 'V', 'E', 'f',  'm',  't', ' ',
                              16,  0,   0,   0,   1,    0, 2, 0, 0x80, 0xBB, 0, 0,   0x00, 0xEE, 2,   0,
                              4,   0,   16,  0,   'd', 'a', 't', 'a', 12, 0, 0, 0};
    CHECK(got.size() == sizeof want + sizeof samples);
    CHECK(got.size() >= sizeof want && !std::memcmp(got.data(), want, sizeof want));
    CHECK(got.size() == sizeof want + sizeof samples && !std::memcmp(got.data() + sizeof want, samples, sizeof samples));
    std::filesystem::remove(path);
    CHECK(!app::WavFile().open("/nonexistent/x.wav", error) && error.find("/nonexistent/x.wav") != std::string::npos);
}

int main() {
    test_card_clock();
    test_card_blocks();
    test_uneven_frames();
    test_stall();
    test_unpaced();
    test_wav();
    if (failures) {
        std::fprintf(stderr, "%d check(s) failed\n", failures);
        return 1;
    }
    std::printf("app audio: ok\n");
    return 0;
}
