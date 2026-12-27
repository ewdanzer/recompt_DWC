#include "sequence_player.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <numeric>
#include <stdexcept>

namespace remake::rom {
namespace {

// The player's clock and tables: docs/rom-facts.md, "Som", "Tocador do ARM7".
constexpr double kStepSamples = kMusicRate * (64.0 * 2728) / 33513982;  // output samples a step of the player
constexpr int kTempoUnit = 240;                                         // a tick each time the tempo adds up to this
constexpr int kSilence = -723;                                          // tenths of a decibel: nothing is heard
constexpr std::array<int, 19> kFastAttack = {0,  1,  5,  14,  26,  38,  51,  63,  73, 84,
                                             92, 100, 109, 116, 123, 127, 132, 137, 143};
// invented: docs/desenho-remake-som.md, "O extrator".
constexpr double kTail = 4.0;           // seconds of the second turn before the loop begins
constexpr int kFade = kMusicRate / 50;  // the loop's end fades into what precedes its beginning
// Limits of a sequence that is not broken: the longest of the game's is a few minutes.
constexpr double kLongest = 900.0;
constexpr int kMostCommands = 4096;  // of one track in one tick
constexpr size_t kDeepest = 3;       // calls inside calls (the player's own stack)

int decibels(int v) { return v <= 0 ? -32768 : v == 1 ? -722 : int(std::lround(400 * std::log10(v / 127.0))); }

int fall_rate(int v) {  // of the decay and the release, in 128ths of a tenth of a decibel a step
    if (v >= 127) return 0xFFFF;
    if (v == 126) return 0x3C00;
    return v < 50 ? v * 2 + 1 : 0x1E00 / (126 - v);
}

int attack_rate(int v) { return v < 109 ? 255 - v : kFastAttack[size_t(127 - std::min(v, 127))]; }

struct Channel {
    enum State { Off, Attack, Decay, Sustain, Release } state = Off;
    const Wave* wave = nullptr;
    int track = 0, length = 0, velocity = 0, detune = 0, pan = 0;
    int attack = 0, decay = 0, sustain = 0, release = 0;
    int level = 0;       // 128ths of a tenth of a decibel
    int vibrato = 0;     // the oscillator's place, 128 << 8 a turn
    double at = 0;       // samples into the wave
    float left = 0, right = 0;
    double speed = 0;
};

struct Track {
    bool open = false, held = false;  // held: waits for its last note to end
    size_t at = 0;
    std::vector<size_t> calls;
    int wait = 0, program = 0;
    bool notes_wait = false;
    int volume = 127, expression = 127, pan = 0, bend = 0, bend_range = 2, depth = 0, speed = 16;
    std::map<size_t, int64_t> seen;  // the tick a place was first read at
    std::optional<std::pair<int64_t, int64_t>> loop;  // the tick its turn starts at, and its length
};

class Player {
public:
    Player(const SoundData& data, size_t index) : data_(data), seq_(data.sequence(index)) {
        tracks_[0].open = true;
        volume_ = decibels(seq_.volume);
    }

    Rendered run() {
        Rendered out;
        int tempo_sum = kTempoUnit;  // the first step plays the first tick
        double due = 0;
        std::vector<uint32_t> tick_at;  // the frame each tick plays at
        std::optional<std::pair<int64_t, int64_t>> turn;  // the ticks the loop goes from and to
        for (;;) {
            const uint32_t frame = uint32_t(out.stereo.size() / 2);
            for (; tempo_sum >= kTempoUnit; tempo_sum -= kTempoUnit) {
                tick_at.push_back(frame);
                if (!turn) turn = find_turn(tick_at);
                if (turn && tick_ == turn->second) {
                    out.loop = std::pair(tick_at[size_t(turn->first)], frame);
                    close_loop(out);
                    return out;
                }
                for (int t = 0; t < 16; t++) tick(t);
                tick_++;
            }
            tempo_sum += tempo_;
            if (!playing()) return out;
            if (frame > kLongest * kMusicRate) throw std::runtime_error("sequence: longer than any song");
            for (Channel& c : channels_) step(c);
            due += kStepSamples;
            const int count = int(due);
            due -= count;
            mix(out.stereo, count);
        }
    }

private:
    // Once every track repeats: from a tick kTail after the last of them began its turn, one whole turn of them all.
    std::optional<std::pair<int64_t, int64_t>> find_turn(const std::vector<uint32_t>& tick_at) const {
        int64_t from = 0, length = 0;
        for (const Track& t : tracks_) {
            if (!t.open) continue;
            if (!t.loop) return std::nullopt;
            from = std::max(from, t.loop->first);
            length = length ? std::lcm(length, t.loop->second) : t.loop->second;
        }
        if (!length || from >= int64_t(tick_at.size())) return std::nullopt;
        const double ready = tick_at[size_t(from)] + kTail * kMusicRate;
        if (tick_at.back() < ready) return std::nullopt;
        const int64_t start = std::lower_bound(tick_at.begin(), tick_at.end(), ready) - tick_at.begin();
        // Already past the end of that turn: a later one of the same length does as well.
        const int64_t now = int64_t(tick_at.size()) - 1, end = std::max(now, start + length);
        return std::pair(end - length, end);
    }

    static void close_loop(Rendered& out) {
        const auto [begin, end] = *out.loop;
        const uint32_t n = std::min<uint32_t>(uint32_t(kFade), std::min(begin, end - begin));
        for (uint32_t i = 0; i < n; i++)
            for (uint32_t c = 0; c < 2; c++) {
                int16_t& last = out.stereo[2 * (end - n + i) + c];
                const double part = double(i + 1) / n;
                last = int16_t(std::lround(last * (1 - part) + out.stereo[2 * (begin - n + i) + c] * part));
            }
    }

    bool playing() const {
        return std::any_of(tracks_.begin(), tracks_.end(), [](const Track& t) { return t.open; }) ||
               std::any_of(channels_.begin(), channels_.end(), [](const Channel& c) { return c.state != Channel::Off; });
    }

    uint32_t take(Track& t, int bytes) {
        uint32_t v = 0;
        for (int i = 0; i < bytes; i++) {
            if (t.at >= seq_.commands.size()) throw std::runtime_error("sequence: runs past its end");
            v |= uint32_t(seq_.commands[t.at++]) << (8 * i);
        }
        return v;
    }

    void tick(int number) {
        Track& t = tracks_[size_t(number)];
        bool sounding = false;
        for (Channel& c : channels_) {
            if (c.state == Channel::Off || c.track != number) continue;
            if (c.length > 0 && --c.length == 0) c.state = Channel::Release;
            sounding |= c.state != Channel::Release;
        }
        if (!t.open) return;
        if (t.held && sounding) return;
        t.held = false;
        if (t.wait > 0 && --t.wait > 0) return;
        for (int commands = 0; t.open && t.wait == 0 && !t.held; commands++) {
            if (commands > kMostCommands) throw std::runtime_error("sequence: a track that never waits");
            command(number, t);
        }
    }

    void command(int number, Track& t) {
        t.seen.emplace(t.at, tick_);
        const uint32_t code = take(t, 1);
        if (code < 0x80) {
            const int velocity = int(take(t, 1)), length = int(read_variable(seq_.commands, t.at));
            note(number, t, int(code), velocity, length);
            if (t.notes_wait) {
                t.wait = length;
                t.held = length == 0;
            }
            return;
        }
        switch (code) {
            case 0x80: t.wait = int(std::min<uint32_t>(read_variable(seq_.commands, t.at), 1 << 24)); break;
            case 0x81: t.program = int(read_variable(seq_.commands, t.at)); break;
            case 0x93: {
                Track& other = tracks_[take(t, 1) & 15];
                const size_t at = take(t, 3);
                if (&other == &t) throw std::runtime_error("sequence: a track that opens itself");
                other = Track{};
                other.open = true;
                other.at = at;
                break;
            }
            case 0x94: {
                const size_t from = t.at, to = take(t, 3);
                t.at = to;
                const auto before = t.seen.find(to);
                if (to < from && before != t.seen.end() && !t.loop) {
                    if (before->second == tick_) throw std::runtime_error("sequence: a loop that takes no time");
                    t.loop = std::pair(before->second, tick_ - before->second);
                }
                break;
            }
            case 0x95: {
                const size_t to = take(t, 3);
                if (t.calls.size() >= kDeepest) throw std::runtime_error("sequence: calls without end");
                t.calls.push_back(t.at);
                t.at = to;
                break;
            }
            case 0xC0: t.pan = int(take(t, 1)) - 64; break;
            case 0xC1: t.volume = int(take(t, 1)); break;
            case 0xC4: t.bend = int8_t(take(t, 1)); break;
            case 0xC5: t.bend_range = int(take(t, 1)); break;
            case 0xC7: t.notes_wait = take(t, 1) != 0; break;
            case 0xCA: t.depth = int(take(t, 1)); break;
            case 0xCB: t.speed = int(take(t, 1)); break;
            case 0xD5: t.expression = int(take(t, 1)); break;
            case 0xE1: tempo_ = int(take(t, 2)); break;
            case 0xFD:
                if (t.calls.empty()) break;  // as the player: a return without a call does nothing
                t.at = t.calls.back();
                t.calls.pop_back();
                break;
            case 0xFE: take(t, 2); break;
            case 0xFF: t.open = false; break;
            default: throw std::runtime_error("sequence: a command the game's songs never use: " + std::to_string(code));
        }
    }

    void note(int number, const Track& t, int key, int velocity, int length) {
        const std::optional<Instrument> tone = data_.instrument(seq_.bank, t.program, key);
        if (!tone || tone->wave->samples.empty()) return;
        // A free channel, else the quietest of the ended notes, else the quietest of all.
        Channel* c = &channels_[0];
        const auto rank = [](const Channel& x) {
            return std::pair(x.state == Channel::Off ? 0 : x.state == Channel::Release ? 1 : 2, x.left + x.right);
        };
        for (Channel& x : channels_)
            if (rank(x) < rank(*c)) c = &x;
        *c = Channel{};
        c->state = Channel::Attack;
        c->wave = tone->wave;
        c->track = number;
        c->length = length;  // 0: until the wave ends
        c->velocity = decibels(velocity);
        c->detune = (key - tone->root) * 64;
        c->pan = tone->pan - 64;
        c->attack = attack_rate(tone->attack);
        c->decay = fall_rate(tone->decay);
        c->sustain = decibels(tone->sustain) * 128;
        c->release = fall_rate(tone->release);
        c->level = kSilence * 128;
    }

    // One step of the player: the envelope, then the volume, the pan and the pitch until the next one.
    void step(Channel& c) {
        if (c.state == Channel::Off) return;
        const Track& t = tracks_[size_t(c.track)];
        switch (c.state) {
            case Channel::Attack:
                c.level = -((-c.level * c.attack) >> 8);
                if (c.level == 0) c.state = Channel::Decay;
                break;
            case Channel::Decay:
                c.level -= c.decay;
                if (c.level <= c.sustain) {
                    c.level = c.sustain;
                    c.state = Channel::Sustain;
                }
                break;
            case Channel::Release: c.level -= c.release; break;
            default: break;
        }
        const int volume = (c.level >> 7) + c.velocity + decibels(t.volume) + decibels(t.expression) + volume_;
        if (c.state == Channel::Release && (c.level >> 7) + c.velocity <= kSilence) {
            c.state = Channel::Off;
            return;
        }
        const float gain = volume <= kSilence ? 0.0f : float(std::pow(10.0, volume / 200.0));
        const int pan = std::clamp(64 + c.pan + t.pan, 0, 127);
        c.left = gain * float(128 - pan) / 128;
        c.right = gain * float(pan) / 128;
        int pitch = c.detune + (t.bend * t.bend_range * 64) / 128;
        if (t.depth) {
            const int wave = int(std::lround(127 * std::sin((c.vibrato >> 8) * 2 * M_PI / 128)));
            pitch += (wave * t.depth * 64) >> 14;
        }
        c.vibrato = (c.vibrato + (t.speed << 6)) % (128 << 8);
        c.speed = c.wave->rate * std::exp2(pitch / 768.0) / kMusicRate;
    }

    void mix(std::vector<int16_t>& out, int count) {
        const size_t first = out.size();
        buffer_.assign(size_t(count) * 2, 0.0f);
        for (Channel& c : channels_) {
            if (c.state == Channel::Off) continue;
            const std::vector<int16_t>& s = c.wave->samples;
            const size_t start = c.wave->loop.value_or(0);
            for (int i = 0; i < count; i++) {
                size_t at = size_t(c.at);
                if (at >= s.size()) {
                    if (!c.wave->loop) {
                        c.state = Channel::Off;
                        break;
                    }
                    c.at = double(start) + std::fmod(c.at - double(start), double(s.size() - start));
                    at = size_t(c.at);
                }
                const float a = s[at], b = at + 1 < s.size() ? s[at + 1] : c.wave->loop ? s[start] : 0.0f;
                const float v = a + (b - a) * float(c.at - double(at));
                buffer_[size_t(i) * 2] += v * c.left;
                buffer_[size_t(i) * 2 + 1] += v * c.right;
                c.at += c.speed;
            }
        }
        out.resize(first + buffer_.size());
        for (size_t i = 0; i < buffer_.size(); i++)
            out[first + i] = int16_t(std::lround(std::clamp(buffer_[i], -32768.0f, 32767.0f)));
    }

    const SoundData& data_;
    Sequence seq_;
    std::array<Track, 16> tracks_{};
    std::array<Channel, 16> channels_{};
    std::vector<float> buffer_;
    int64_t tick_ = 0;
    int tempo_ = 120, volume_ = 0;
};

}  // namespace

Rendered render_sequence(const SoundData& data, size_t index) { return Player(data, index).run(); }

}  // namespace remake::rom
