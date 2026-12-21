// The window: both DS screens stacked (software renderer output), and what screenshots and picture hashes are taken of.
#pragma once
#include <SDL3/SDL.h>

#include <cstdint>
#include <string>
#include <vector>

#include "ntr/runtime.hpp"

namespace app {

constexpr int kScreenW = 256, kScreenH = 192;

// Both screens, top first, as packed RGB: 256 x 384 x 3 bytes (the layout of tools/capture's golden frames).
std::vector<uint8_t> frame_rgb(const ntr::Frame& frame);
// FNV-1a 64, the picture hash tools/capture writes to golden/hashes.txt.
uint64_t fnv1a(const uint8_t* p, size_t n);
bool write_png(const std::string& path, const std::vector<uint8_t>& rgb, std::string& error);

class Video {
public:
    ~Video();
    bool open(int scale, std::string& error);
    void present(const ntr::Frame& frame);
    // Adds a note to the window's title (empty: none).
    void set_note(const std::string& note);
    // Window coordinates to a point on the bottom screen (0..255, 0..191); false outside it.
    bool to_touch(float wx, float wy, int& x, int& y) const;

private:
    SDL_Window* window_ = nullptr;
    SDL_Renderer* renderer_ = nullptr;
    SDL_Texture* texture_ = nullptr;
};

}  // namespace app
