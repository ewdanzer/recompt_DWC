#include "audio.hpp"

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
    SDL_ResumeAudioStreamDevice(stream_);
    return true;
}

void Audio::push(const int16_t* samples, size_t frames) {
    if (!stream_) return;
    // More than 0.2 s queued means the emulation runs ahead of the sound card (or is not paced): drop this frame's
    // samples rather than letting the delay grow.
    constexpr int kMaxQueued = 48000 * 4 / 5;  // bytes: 0.2 s of 16-bit stereo
    if (SDL_GetAudioStreamQueued(stream_) > kMaxQueued) return;
    SDL_PutAudioStreamData(stream_, samples, int(frames * 4));
}

}  // namespace app
