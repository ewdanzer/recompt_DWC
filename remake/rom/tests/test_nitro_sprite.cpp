// decode_sprite: NitroSystem palettes, characters, cells and animations (NCLR, NCGR/NCBR, NCER, NANR), on files built
// here byte by byte. The check against the real game is sprite_in_screens.py.
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <stdexcept>
#include <string>
#include <vector>

#include "nitro_sprite.hpp"

using namespace remake::rom;

static int failures = 0;
#define CHECK(cond)                                                                    \
    do {                                                                               \
        if (!(cond)) {                                                                 \
            std::fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond); \
            failures++;                                                                \
        }                                                                              \
    } while (0)

namespace {

using Bytes = std::vector<uint8_t>;

void put16(Bytes& b, uint16_t v) { b.push_back(uint8_t(v)); b.push_back(uint8_t(v >> 8)); }
void put32(Bytes& b, uint32_t v) { put16(b, uint16_t(v)); put16(b, uint16_t(v >> 16)); }

// A Nitro file of one section: header (magic, 0xFEFF, version 1.0, size, 16, 1) and section (magic, size, data).
Bytes nitro_file(const char* magic, const char* section, const Bytes& data) {
    Bytes b(magic, magic + 4);
    put16(b, 0xFEFF); put16(b, 0x0100); put32(b, uint32_t(16 + 8 + data.size())); put16(b, 16); put16(b, 1);
    b.insert(b.end(), section, section + 4);
    put32(b, uint32_t(8 + data.size()));
    b.insert(b.end(), data.begin(), data.end());
    return b;
}

// Palette 0: color 1 red, 2 green, 3 blue; palette 1: color 1 white (BGR555).
Bytes palette() {
    Bytes d;
    put16(d, 3); put16(d, 0); put32(d, 0); put32(d, 64); put32(d, 0x10);
    std::vector<uint16_t> colors(32, 0);
    colors[1] = 0x001F; colors[2] = 0x03E0; colors[3] = 0x7C00; colors[17] = 0x7FFF;
    for (uint16_t c : colors) put16(d, c);
    return nitro_file("RLCN", "TTLP", d);
}

// 4 bpp characters, `linear` = bitmap layout (NCBR) instead of 8x8 tiles (NCGR).
Bytes characters(const Bytes& pixels4, bool linear) {
    Bytes d;
    put16(d, 0xFFFF); put16(d, 0xFFFF); put32(d, 3); put32(d, 0x10); put32(d, linear ? 0x0101 : 0x0100);
    put32(d, uint32_t(pixels4.size())); put32(d, 0x18);
    d.insert(d.end(), pixels4.begin(), pixels4.end());
    return nitro_file("RGCN", "RAHC", d);
}

// Packs 4-bit pixel values, two per byte, low nibble first.
Bytes pack4(const std::vector<int>& values) {
    Bytes b;
    for (size_t i = 0; i < values.size(); i += 2) b.push_back(uint8_t(values[i] | (values[i + 1] << 4)));
    return b;
}

struct Obj { int x, y, shape, size, tile, pal; bool hflip; };

// One cell per entry; each cell has its objects. No VRAM transfer table unless `transfer` has one (offset, size) per cell.
Bytes cells(const std::vector<std::vector<Obj>>& list, const std::vector<std::pair<uint32_t, uint32_t>>& transfer = {}) {
    Bytes entries, oams;
    for (const auto& objs : list) {
        put16(entries, uint16_t(objs.size())); put16(entries, 0); put32(entries, uint32_t(oams.size()));
        for (const Obj& o : objs) {
            put16(oams, uint16_t((o.y & 0xFF) | (o.shape << 14)));
            put16(oams, uint16_t((o.x & 0x1FF) | (o.hflip ? 0x1000 : 0) | (o.size << 14)));
            put16(oams, uint16_t(o.tile | (o.pal << 12)));
        }
    }
    Bytes d;
    const uint32_t transfer_at = transfer.empty() ? 0 : uint32_t(0x18 + entries.size() + oams.size());
    put16(d, uint16_t(list.size())); put16(d, 0); put32(d, 0x18); put32(d, 0 /* 1D, 32-byte tiles */);
    put32(d, transfer_at); put32(d, 0); put32(d, 0);
    d.insert(d.end(), entries.begin(), entries.end());
    d.insert(d.end(), oams.begin(), oams.end());
    if (!transfer.empty()) {
        put32(d, 0); put32(d, 8);
        for (auto [offset, size] : transfer) { put32(d, offset); put32(d, size); }
    }
    return nitro_file("RECN", "KBEC", d);
}

// Sequences of (cell, duration) frames of type `frame_type`.
Bytes animations(const std::vector<std::vector<std::pair<int, int>>>& sequences, int frame_type = 0) {
    Bytes seqs, frames, data;
    for (const auto& seq : sequences) {
        put16(seqs, uint16_t(seq.size())); put16(seqs, 0); put16(seqs, uint16_t(frame_type)); put16(seqs, 1);
        put32(seqs, 2); put32(seqs, uint32_t(frames.size()));
        for (auto [cell, duration] : seq) {
            put32(frames, uint32_t(data.size())); put16(frames, uint16_t(duration)); put16(frames, 0xBEEF);
            put16(data, uint16_t(cell));
            if (frame_type == 2) { put16(data, 0); put16(data, 3); put16(data, 4); }
        }
    }
    Bytes d;
    const uint32_t frames_at = uint32_t(0x18 + seqs.size()), data_at = uint32_t(frames_at + frames.size());
    put16(d, uint16_t(sequences.size())); put16(d, 0); put32(d, 0x18); put32(d, frames_at); put32(d, data_at);
    put32(d, 0); put32(d, 0);
    d.insert(d.end(), seqs.begin(), seqs.end());
    d.insert(d.end(), frames.begin(), frames.end());
    d.insert(d.end(), data.begin(), data.end());
    return nitro_file("RNAN", "KNBA", d);
}

std::array<uint8_t, 4> pixel(const Rgba8Image& image, int x, int y) {
    const uint8_t* p = &image.rgba[size_t(y * image.width + x) * 4];
    return {p[0], p[1], p[2], p[3]};
}

constexpr std::array<uint8_t, 4> kClear{0, 0, 0, 0}, kRed{255, 0, 0, 255}, kGreen{0, 255, 0, 255},
    kBlue{0, 0, 255, 255}, kWhite{255, 255, 255, 255};

// One 8x8 object: row 0 is red, green, blue, transparent...; the rest transparent. Placed at (-4, -6).
void test_one_tile() {
    std::vector<int> px(64, 0);
    px[0] = 1; px[1] = 2; px[2] = 3;
    const SpriteSet s = decode_sprite(palette(), characters(pack4(px), false), cells({{{-4, -6, 0, 0, 0, 0, false}}}),
                                      animations({{{0, 5}}}));
    CHECK(s.cells.size() == 1 && s.origins.size() == 1);
    if (s.cells.empty()) return;
    const Rgba8Image& c = s.cells[0];
    CHECK(c.width == 8 && c.height == 8 && c.rgba.size() == 8 * 8 * 4);
    CHECK(pixel(c, 0, 0) == kRed && pixel(c, 1, 0) == kGreen && pixel(c, 2, 0) == kBlue);
    CHECK(pixel(c, 3, 0) == kClear && pixel(c, 0, 1) == kClear);
    CHECK(s.origins[0][0] == 4 && s.origins[0][1] == 6);  // where the cell's anchor is, inside the image
    CHECK(s.animations.size() == 1 && s.animations[0].frames.size() == 1);
    CHECK(!s.animations.empty() && s.animations[0].frames[0].cell == 0 && s.animations[0].frames[0].duration_frames == 5);
}

// A 16x8 object: in 8x8 tiles (NCGR) the second tile is the right half; in bitmap layout (NCBR) rows are 16 wide.
void test_tiled_and_bitmap_layouts() {
    std::vector<int> px(128, 0);
    px[8] = 1;   // tiles: tile 0 row 1, x 0 -> (0, 1); bitmap: row 0, x 8 -> (8, 0)
    px[64] = 2;  // tiles: tile 1 row 0, x 0 -> (8, 0); bitmap: row 4, x 0 -> (0, 4)
    const auto cell16x8 = cells({{{0, 0, 1, 0, 0, 0, false}}});
    const SpriteSet tiled = decode_sprite(palette(), characters(pack4(px), false), cell16x8, animations({{{0, 1}}}));
    const SpriteSet bitmap = decode_sprite(palette(), characters(pack4(px), true), cell16x8, animations({{{0, 1}}}));
    CHECK(!tiled.cells.empty() && tiled.cells[0].width == 16 && tiled.cells[0].height == 8);
    if (!tiled.cells.empty()) CHECK(pixel(tiled.cells[0], 0, 1) == kRed && pixel(tiled.cells[0], 8, 0) == kGreen);
    if (!bitmap.cells.empty()) CHECK(pixel(bitmap.cells[0], 8, 0) == kRed && pixel(bitmap.cells[0], 0, 4) == kGreen);
}

// Two objects side by side, the right one mirrored and on palette 1; a second cell whose graphics come from the VRAM
// transfer table (its tile 0 is 32 bytes into the characters).
void test_flip_palette_and_transfer() {
    std::vector<int> px(128, 0);
    px[0] = 1;       // tile 0, (0, 0)
    px[64 + 7] = 1;  // tile 1, (7, 0)
    const SpriteSet s = decode_sprite(
        palette(), characters(pack4(px), false),
        cells({{{0, 0, 0, 0, 0, 0, false}, {8, 0, 0, 0, 0, 1, true}}, {{0, 0, 0, 0, 0, 0, false}}},
              {{0, 32}, {32, 32}}),
        animations({{{0, 1}, {1, 2}}}));
    CHECK(s.cells.size() == 2);
    if (s.cells.size() != 2) return;
    CHECK(s.cells[0].width == 16 && s.cells[0].height == 8);
    CHECK(pixel(s.cells[0], 0, 0) == kRed);
    CHECK(pixel(s.cells[0], 15, 0) == kWhite);  // mirrored: its (0, 0) lands on its right edge
    CHECK(pixel(s.cells[1], 7, 0) == kRed && pixel(s.cells[1], 0, 0) == kClear);
}

void test_errors() {
    bool threw = false;
    try {
        Bytes bad = palette();
        bad[0] = 'X';
        decode_sprite(bad, characters(pack4(std::vector<int>(64, 0)), false), cells({{{0, 0, 0, 0, 0, 0, false}}}),
                      animations({{{0, 1}}}));
    } catch (const std::runtime_error& e) {
        threw = std::string(e.what()).find("NCLR") != std::string::npos;
    }
    CHECK(threw);
    threw = false;
    try {
        decode_sprite(palette(), characters(pack4(std::vector<int>(64, 0)), false),
                      cells({{{0, 0, 0, 0, 0, 0, false}}}), animations({{{0, 1}}}, 1));
    } catch (const std::runtime_error& e) {
        threw = std::string(e.what()).find("frame type 1") != std::string::npos;
    }
    CHECK(threw);
    // Type 2 (cell and offset) is read.
    const SpriteSet s = decode_sprite(palette(), characters(pack4(std::vector<int>(64, 1)), false),
                                      cells({{{0, 0, 0, 0, 0, 0, false}}}), animations({{{0, 9}}}, 2));
    CHECK(!s.animations.empty() && s.animations[0].frames[0].duration_frames == 9);
}

void test_png() {
    Rgba8Image image{2, 1, {255, 0, 0, 255, 0, 0, 0, 0}};
    const auto path = std::filesystem::temp_directory_path() / "remake_test_sprite.png";
    std::string error;
    CHECK(write_png_rgba(path, image, error));
    std::FILE* f = std::fopen(path.c_str(), "rb");
    unsigned char head[8] = {};
    CHECK(f && std::fread(head, 1, 8, f) == 8);
    if (f) std::fclose(f);
    CHECK(std::memcmp(head, "\x89PNG\r\n\x1a\n", 8) == 0);
    std::filesystem::remove(path);
    CHECK(!write_png_rgba("/nonexistent/dir/x.png", image, error) && !error.empty());
}

}  // namespace

int main() {
    test_one_tile();
    test_tiled_and_bitmap_layouts();
    test_flip_palette_and_transfer();
    test_errors();
    test_png();
    if (failures) {
        std::fprintf(stderr, "%d check(s) failed\n", failures);
        return 1;
    }
    std::printf("nitro sprite: all checks passed\n");
    return 0;
}
