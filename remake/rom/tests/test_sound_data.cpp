// The sound archive's reader (docs/plano-remake-som.md, task 1), over archives with invented sounds.
//   test_sound_data
#include <cstdio>
#include <stdexcept>
#include <string>

#include "sdat_builder.hpp"
#include "sound_data.hpp"

static int failures = 0;
#define CHECK(cond)                                                                    \
    do {                                                                               \
        if (!(cond)) {                                                                 \
            std::fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond); \
            failures++;                                                                \
        }                                                                              \
    } while (0)

using namespace remake::rom;

template <typename F>
static bool throws(F f) {
    try {
        f();
    } catch (const std::runtime_error&) {
        return true;
    }
    return false;
}

static sdat::Archive sample() {
    sdat::Archive a;
    a.waves.push_back(sdat::pcm16({100, -200, 300, -400}, 16000, 2));
    sdat::WaveSpec pcm8;
    pcm8.format = 0;
    pcm8.rate = 8000;
    pcm8.data = {1, 0xFF, 127, 0x80};
    a.waves.push_back(pcm8);
    sdat::WaveSpec adpcm;
    adpcm.format = 2;
    adpcm.rate = 11025;
    // First sample 1000, step index 0 (7); nibbles 0x7, 0xF, 0, 0...
    adpcm.data = {0xE8, 0x03, 0, 0, 0xF7, 0, 0, 0};
    a.waves.push_back(adpcm);
    a.bank = {{1, {{0, 62, 100, 90, 80, 70, 30}}, {}},
              {0, {}, {}},
              {16, {{1, 60}, {2, 61}}, {36, 37}},
              {17, {{0, 50}, {1, 70}}, {59, 127}},
              {2, {{0, 60}}, {}}};
    a.sequences.push_back({"SEQ_FIRST", {0xFF}, 127});
    a.sequences.push_back({"SEQ_SECOND", {0x81, 0x01, 0xFF}, 90});
    // Program 1 does not exist; 0 is the PCM16 wave, whose root is 62.
    a.effects.push_back({"BLIP", {0x81, 0x00, 62, 127, 0, 0xFF}});
    a.effects.push_back({"BEND", {0x81, 0x00, 63, 127, 0, 0xFF}});
    a.effects.push_back({"EMPTY", {0xFF}});
    a.streams.push_back({"STRM_TWO", sdat::strm16(22050, 2, {{{1, 2}, {-1, -2}}, {{3}, {-3}}})});
    return a;
}

int main() {
    const sdat::Bytes bytes = sample().build();
    const SoundData d(bytes);
    CHECK((d.sequence_names() == std::vector<std::string>{"SEQ_FIRST", "SEQ_SECOND"}));
    CHECK((d.stream_names() == std::vector<std::string>{"STRM_TWO"}));
    CHECK(d.effects().size() == 3 && d.effects().contains("BLIP"));
    CHECK(d.effect_name(0x0000) == "BLIP" && d.effect_name(0x0001) == "BEND" && d.effect_name(0xFF00) == "STRM_TWO");
    CHECK(d.effect_name(0x0009).empty() && d.effect_name(0x0500).empty() && d.effect_name(0xFF07).empty());

    const Sequence s = d.sequence(1);
    CHECK(s.volume == 90 && s.bank == 0 && s.commands.size() >= 3 && s.commands[0] == 0x81);
    CHECK(throws([&] { d.sequence(2); }));

    const auto wave = d.instrument(0, 0, 60);
    CHECK(wave && wave->root == 62 && wave->attack == 100 && wave->decay == 90 && wave->sustain == 80 && wave->release == 70 &&
          wave->pan == 30);
    CHECK(wave && (wave->wave->samples == std::vector<int16_t>{100, -200, 300, -400}) && wave->wave->rate == 16000 &&
          wave->wave->loop == 2u);
    CHECK(!d.instrument(0, 1, 60) && !d.instrument(0, 4, 60) && !d.instrument(0, 99, 60));
    const auto drum = d.instrument(0, 2, 37);
    CHECK(drum && drum->root == 61 && !drum->wave->loop);
    CHECK(!d.instrument(0, 2, 35) && !d.instrument(0, 2, 38));
    const auto low = d.instrument(0, 3, 59), high = d.instrument(0, 3, 60);
    CHECK(low && low->root == 50 && high && high->root == 70);
    CHECK(high && (high->wave->samples == std::vector<int16_t>{256, -256, 32512, -32768}));
    // 7/8 of the step 7 + 1/4 + 1/2 + 1 of it: 0 + 1 + 3 + 7 = 11, then the step at index 8 (16): -(2 + 4 + 8 + 16).
    CHECK(drum && drum->wave->samples.size() == 8 && drum->wave->samples[0] == 1011 && drum->wave->samples[1] == 981);

    CHECK((d.effect("BLIP").samples == std::vector<int16_t>{100, -200, 300, -400}));
    CHECK(throws([&] { d.effect("BEND"); }) && throws([&] { d.effect("EMPTY"); }) && throws([&] { d.effect("NOPE"); }));

    const Stream t = d.stream(0);
    CHECK(t.rate == 22050 && t.channels == 2 && (t.samples == std::vector<int16_t>{1, -1, 2, -2, 3, -3}));

    // Cut anywhere, the archive is refused or reads what is left: never past its end (run under the sanitizers too).
    int refused = 0;
    for (size_t size = 0; size < bytes.size(); size += 7) {
        const sdat::Bytes cut(bytes.begin(), bytes.begin() + ptrdiff_t(size));
        refused += throws([&] {
            const SoundData c(cut);
            for (size_t i = 0; i < c.sequence_names().size(); i++) c.sequence(i);
            for (int p = 0; p < 5; p++) c.instrument(0, p, 60);
            c.effect("BLIP");
            c.stream(0);
        });
    }
    CHECK(refused > int(bytes.size() / 7) - 3);
    if (failures) return 1;
    std::printf("sound data OK\n");
    return 0;
}
