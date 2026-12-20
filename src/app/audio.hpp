// Sound: the runtime's 48 kHz stereo samples, queued to the default playback device.
#pragma once
#include <SDL3/SDL.h>

#include <cstddef>
#include <cstdint>
#include <string>

namespace app {

class Audio {
public:
    ~Audio();
    bool open(std::string& error);
    void push(const int16_t* samples, size_t frames);

private:
    SDL_AudioStream* stream_ = nullptr;
};

}  // namespace app
