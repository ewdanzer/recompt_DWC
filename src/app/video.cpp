#include "video.hpp"

#include <cstring>
#include <filesystem>

namespace app {

static const char* const kTitle = "Digimon World Championship";

std::vector<uint8_t> frame_rgb(const ntr::Frame& frame) {
    std::vector<uint8_t> rgb(size_t(kScreenW) * kScreenH * 2 * 3);
    size_t o = 0;
    for (const uint32_t* screen : {frame.top, frame.bottom})
        for (int i = 0; i < kScreenW * kScreenH; i++) {
            const uint32_t p = screen ? screen[i] : 0;  // 0xAARRGGBB
            rgb[o++] = uint8_t(p >> 16);
            rgb[o++] = uint8_t(p >> 8);
            rgb[o++] = uint8_t(p);
        }
    return rgb;
}

uint64_t fnv1a(const uint8_t* p, size_t n) {
    uint64_t h = 0xcbf29ce484222325ULL;
    for (size_t i = 0; i < n; i++) {
        h ^= p[i];
        h *= 0x100000001b3ULL;
    }
    return h;
}

bool write_png(const std::string& path, const std::vector<uint8_t>& rgb, std::string& error) {
    const std::filesystem::path p(path);
    if (p.has_parent_path()) std::filesystem::create_directories(p.parent_path());
    SDL_Surface* s = SDL_CreateSurfaceFrom(kScreenW, kScreenH * 2, SDL_PIXELFORMAT_RGB24,
                                           const_cast<uint8_t*>(rgb.data()), kScreenW * 3);
    const bool ok = s && SDL_SavePNG(s, path.c_str());
    if (!ok) error = "cannot write " + path + ": " + SDL_GetError();
    SDL_DestroySurface(s);
    return ok;
}

Video::~Video() {
    if (texture_) SDL_DestroyTexture(texture_);
    if (renderer_) SDL_DestroyRenderer(renderer_);
    if (window_) SDL_DestroyWindow(window_);
}

bool Video::open(int scale, std::string& error) {
    if (!SDL_CreateWindowAndRenderer(kTitle, kScreenW * scale, kScreenH * 2 * scale,
                                     SDL_WINDOW_RESIZABLE, &window_, &renderer_)) {
        error = std::string("cannot open the window: ") + SDL_GetError();
        return false;
    }
    SDL_SetRenderVSync(renderer_, 0);  // the DS's 59.83 Hz is paced by the frontend, not by the display
    // Whole multiples of the DS's pixels, centred, whatever the window's size.
    SDL_SetRenderLogicalPresentation(renderer_, kScreenW, kScreenH * 2, SDL_LOGICAL_PRESENTATION_INTEGER_SCALE);
    texture_ = SDL_CreateTexture(renderer_, SDL_PIXELFORMAT_XRGB8888, SDL_TEXTUREACCESS_STREAMING, kScreenW,
                                 kScreenH * 2);
    if (!texture_) {
        error = std::string("cannot create the screen texture: ") + SDL_GetError();
        return false;
    }
    SDL_SetTextureScaleMode(texture_, SDL_SCALEMODE_NEAREST);
    return true;
}

void Video::set_note(const std::string& note) {
    SDL_SetWindowTitle(window_, note.empty() ? kTitle : (std::string(kTitle) + " - " + note).c_str());
}

void Video::present(const ntr::Frame& frame) {
    void* pixels = nullptr;
    int pitch = 0;
    if (frame.top && frame.bottom && SDL_LockTexture(texture_, nullptr, &pixels, &pitch)) {
        auto* dst = static_cast<uint8_t*>(pixels);
        for (int y = 0; y < kScreenH * 2; y++) {
            const uint32_t* src = y < kScreenH ? frame.top + y * kScreenW : frame.bottom + (y - kScreenH) * kScreenW;
            std::memcpy(dst + size_t(y) * pitch, src, kScreenW * 4);
        }
        SDL_UnlockTexture(texture_);
    }
    SDL_SetRenderDrawColor(renderer_, 0, 0, 0, 255);
    SDL_RenderClear(renderer_);
    SDL_RenderTexture(renderer_, texture_, nullptr, nullptr);
    SDL_RenderPresent(renderer_);
}

bool Video::to_touch(float wx, float wy, int& x, int& y) const {
    float lx = 0, ly = 0;
    if (!SDL_RenderCoordinatesFromWindow(renderer_, wx, wy, &lx, &ly)) return false;
    ly -= kScreenH;
    if (lx < 0 || ly < 0 || lx >= kScreenW || ly >= kScreenH) return false;
    x = int(lx);
    y = int(ly);
    return true;
}

}  // namespace app
