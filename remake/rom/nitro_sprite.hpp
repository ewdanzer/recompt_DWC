// NitroSystem 2D sprite formats (docs/rom-facts.md; layouts as GBATEK and NitroSystem write them):
//   NCLR (RLCN/TTLP) palettes in BGR555; NCGR/NCBR (RGCN/RAHC) characters, 4 or 8 bpp, in 8x8 tiles or in bitmap
//   layout (one row after another per object); NCER (RECN/KBEC) cells made of OAM objects, with an optional VRAM
//   transfer table (each cell's own graphics); NANR (RNAN/KNBA) animations, sequences of (cell, duration) frames.
// Malformed files throw std::runtime_error naming the format.
#pragma once

#include <array>
#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <vector>

namespace remake::rom {

struct Rgba8Image {
    int width = 0, height = 0;
    std::vector<uint8_t> rgba;  // row after row, 4 bytes a pixel; color 0 of a palette is transparent (0, 0, 0, 0)
};

struct SpriteFrame {
    int cell = 0;
    int duration_frames = 0;  // in 60 Hz frames
};

struct SpriteAnimation {
    std::vector<SpriteFrame> frames;
};

struct SpriteSet {
    std::vector<Rgba8Image> cells;
    std::vector<std::array<int, 2>> origins;  // per cell: where its anchor (OAM coordinate 0, 0) is inside the image
    std::vector<SpriteAnimation> animations;
};

SpriteSet decode_sprite(std::span<const uint8_t> nclr, std::span<const uint8_t> chars, std::span<const uint8_t> ncer,
                        std::span<const uint8_t> nanr);

bool write_png_rgba(const std::filesystem::path& path, const Rgba8Image& image, std::string& error);

}  // namespace remake::rom
