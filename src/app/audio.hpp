// Sound: the runtime's 48 kHz stereo samples, queued to the default playback device.
#pragma once
#include <SDL3/SDL.h>

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <string>

namespace app {

// Feeds the game's sound to an SDL stream that a sound device empties on a clock of its own.
class SoundQueue {
public:
    // `block`: how many samples the device takes at a time.
    SoundQueue(SDL_AudioStream* stream, int block) : stream_(stream), block_(block) {}
    void push(const int16_t* samples, size_t frames);

private:
    SDL_AudioStream* stream_;
    int block_;
    double reserve_ = 0;  // seconds in the queue when a frame arrives, smoothed
};

class Audio {
public:
    ~Audio();
    bool open(std::string& error);
    void push(const int16_t* samples, size_t frames);

private:
    SDL_AudioStream* stream_ = nullptr;
    std::unique_ptr<SoundQueue> queue_;
};

// The same samples written to a 48 kHz 16-bit stereo WAV file.
class WavFile {
public:
    ~WavFile();
    bool open(const std::string& path, std::string& error);
    void push(const int16_t* samples, size_t frames);
    bool close();  // fills in the sizes; false if anything could not be written

private:
    FILE* file_ = nullptr;
    uint32_t bytes_ = 0;
};

}  // namespace app
