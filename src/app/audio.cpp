#include "audio.hpp"

#include <algorithm>
#include <cerrno>
#include <cstring>
#include <vector>

namespace app {

Audio::~Audio() {
    if (stream_) SDL_DestroyAudioStream(stream_);
}

bool Audio::open(std::string& error) {
    const SDL_AudioSpec spec{SDL_AUDIO_S16, 2, 48000};
    stream_ = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, nullptr, nullptr);
    if (!stream_) {
        error = std::string("cannot open the sound device: ") + SDL_GetError();
        return false;
    }
    SDL_AudioSpec device;
    int block = 0;
    if (!SDL_GetAudioDeviceFormat(SDL_GetAudioStreamDevice(stream_), &device, &block) || block <= 0) block = 1024;
    else block = int(int64_t(block) * 48000 / device.freq);
    queue_ = std::make_unique<SoundQueue>(stream_, block);
    SDL_ResumeAudioStreamDevice(stream_);
    return true;
}

void Audio::push(const int16_t* samples, size_t frames) {
    if (queue_) queue_->push(samples, frames);
}

// The card empties the stream in blocks and on a clock of its own, never exactly the game's. So the queue keeps a
// reserve, and plays a hair faster or slower to hold it: a difference of 0.02 % already costs a gap every second without
// it. The correction settles at the difference between the clocks, far below what can be heard as pitch.
void SoundQueue::push(const int16_t* samples, size_t frames) {
    // Seconds left in the queue, on average, when the next frame arrives: what the card takes at once, and 20 ms for
    // frames that come late.
    const double kept = 0.02 + block_ / 48000.0;
    constexpr double kMaxCorrection = 0.02;
    constexpr double kSmoothing = 0.05;     // weight of one frame's reading: the card's blocks make them jump
    constexpr int kBytes = 4;               // a sample: 16-bit stereo

    const double queued = double(SDL_GetAudioStreamQueued(stream_)) / kBytes / 48000;
    if (queued > kept + 0.15) return;  // not paced, or far ahead of the card: skip instead of letting the delay grow
    if (queued < 0.001) {  // the start, or the game stopped for longer than the reserve: one gap, not many. (Never quite
                           // 0 then: SDL holds back a few samples for its resampler.)
        const std::vector<int16_t> silence(size_t(kept * 48000) * 2);
        SDL_PutAudioStreamData(stream_, silence.data(), int(silence.size() * sizeof(int16_t)));
        reserve_ = kept;
    } else {
        reserve_ += (queued - reserve_) * kSmoothing;
    }
    const double off = std::clamp((reserve_ - kept) / kept, -1.0, 1.0);
    SDL_SetAudioStreamFrequencyRatio(stream_, float(1 + off * kMaxCorrection));
    SDL_PutAudioStreamData(stream_, samples, int(frames * kBytes));
}

static bool write_header(FILE* f, uint32_t bytes) {
    uint8_t h[44];
    const auto put = [&h](size_t at, uint32_t v, size_t size) {
        for (size_t i = 0; i < size; i++) h[at + i] = uint8_t(v >> (8 * i));
    };
    std::memcpy(h, "RIFF", 4), put(4, 36 + bytes, 4), std::memcpy(h + 8, "WAVEfmt ", 8);
    put(16, 16, 4);  // size of the PCM format block
    put(20, 1, 2), put(22, 2, 2), put(24, 48000, 4), put(28, 48000 * 4, 4), put(32, 4, 2), put(34, 16, 2);
    std::memcpy(h + 36, "data", 4), put(40, bytes, 4);
    return std::fwrite(h, sizeof h, 1, f) == 1;
}

WavFile::~WavFile() { close(); }

bool WavFile::open(const std::string& path, std::string& error) {
    file_ = std::fopen(path.c_str(), "wb");
    if (file_ && write_header(file_, 0)) return true;
    error = "cannot write " + path + ": " + std::strerror(errno);
    return false;
}

void WavFile::push(const int16_t* samples, size_t frames) {
    bytes_ += uint32_t(std::fwrite(samples, 4, frames, file_) * 4);
}

bool WavFile::close() {
    if (!file_) return true;
    bool ok = !std::ferror(file_) && std::fseek(file_, 0, SEEK_SET) == 0 && write_header(file_, bytes_);
    ok = std::fclose(file_) == 0 && ok;
    file_ = nullptr;
    return ok;
}

}  // namespace app
