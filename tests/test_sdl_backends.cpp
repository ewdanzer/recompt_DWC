// The fetched SDL3 must have been built with a video backend (X11 or Wayland) and an audio backend (PulseAudio,
// PipeWire or ALSA): otherwise it builds fine and fails only when the frontend opens its window. No window is opened.
#include <SDL3/SDL.h>

#include <cstdio>
#include <cstring>

static bool has(int count, const char* (*name)(int), const char* const* wanted, const char* kind) {
    bool found = false;
    std::printf("%s drivers:", kind);
    for (int i = 0; i < count; i++) {
        const char* n = name(i);
        std::printf(" %s", n);
        for (const char* const* w = wanted; *w; w++)
            if (std::strcmp(n, *w) == 0) found = true;
    }
    std::printf("\n");
    return found;
}

int main() {
    static const char* const video[] = {"x11", "wayland", nullptr};
    static const char* const audio[] = {"pulseaudio", "pipewire", "alsa", nullptr};
    bool ok = has(SDL_GetNumVideoDrivers(), SDL_GetVideoDriver, video, "video");
    ok &= has(SDL_GetNumAudioDrivers(), SDL_GetAudioDriver, audio, "audio");
    if (!ok) std::fprintf(stderr, "SDL3 was built without a desktop video or audio backend: install the -dev packages\n");
    return ok ? 0 : 1;
}
