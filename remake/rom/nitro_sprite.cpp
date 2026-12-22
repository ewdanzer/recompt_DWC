#include "nitro_sprite.hpp"

#include <algorithm>
#include <climits>
#include <optional>
#include <cstring>
#include <stdexcept>

namespace remake::rom {

namespace {

[[noreturn]] void fail(const char* format, const std::string& what) {
    throw std::runtime_error(std::string(format) + ": " + what);
}

// The data of the section of a one-section Nitro file (header: magic, BOM, version, size, header size, sections).
struct Section {
    std::span<const uint8_t> data;
    const char* format;

    uint32_t u32(size_t offset) const {
        need(offset, 4);
        uint32_t v;
        std::memcpy(&v, data.data() + offset, 4);
        return v;
    }
    uint16_t u16(size_t offset) const {
        need(offset, 2);
        return uint16_t(data[offset] | (data[offset + 1] << 8));
    }
    void need(size_t offset, size_t size) const {
        if (offset + size > data.size()) fail(format, "data past the end of the section");
    }
};

Section section(std::span<const uint8_t> file, const char* format, const char* magic, const char* section_magic) {
    if (file.size() < 16 || std::memcmp(file.data(), magic, 4) != 0) fail(format, std::string("no ") + magic + " magic");
    const size_t header = size_t(file[12] | (file[13] << 8));
    if (header + 8 > file.size() || std::memcmp(file.data() + header, section_magic, 4) != 0)
        fail(format, std::string("no ") + section_magic + " section");
    return {file.subspan(header + 8), format};
}

std::array<uint8_t, 4> rgba_of(uint16_t bgr555) {
    auto expand = [](unsigned c) { return uint8_t((c << 3) | (c >> 2)); };
    return {expand(bgr555 & 31), expand((bgr555 >> 5) & 31), expand((bgr555 >> 10) & 31), 255};
}

struct Palette {
    std::vector<std::array<uint8_t, 4>> colors;
};

Palette read_palette(std::span<const uint8_t> file) {
    const Section s = section(file, "NCLR", "RLCN", "TTLP");
    const uint32_t size = s.u32(8), offset = s.u32(12);
    s.need(offset, size);
    Palette p;
    for (uint32_t i = 0; i + 1 < size; i += 2) p.colors.push_back(rgba_of(s.u16(offset + i)));
    return p;
}

struct Characters {
    std::span<const uint8_t> bytes;
    bool bitmap = false;  // rows of each object one after another (NCBR), not 8x8 tiles (NCGR)
};

Characters read_characters(std::span<const uint8_t> file) {
    const Section s = section(file, "NCGR", "RGCN", "RAHC");
    const uint32_t depth = s.u32(4), format = s.u32(12), size = s.u32(16), offset = s.u32(20);
    if (depth != 3 && depth != 4) fail("NCGR", "bit depth " + std::to_string(depth) + " (3 or 4 expected)");
    s.need(offset, size);
    return {s.data.subspan(offset, size), (format & 0xFF) == 1};
}

struct Object {
    int x, y, width, height;
    uint32_t tile, palette;
    bool hflip, vflip, color256;
};

constexpr int kSizes[3][4][2] = {{{8, 8}, {16, 16}, {32, 32}, {64, 64}},
                                 {{16, 8}, {32, 8}, {32, 16}, {64, 32}},
                                 {{8, 16}, {8, 32}, {16, 32}, {32, 64}}};

std::optional<Object> object_of(uint16_t a0, uint16_t a1, uint16_t a2) {
    const bool affine = a0 & 0x100;
    if (!affine && (a0 & 0x200)) return std::nullopt;  // hidden
    const unsigned shape = a0 >> 14, size = a1 >> 14;
    if (shape == 3) fail("NCER", "object of shape 3");
    Object o;
    o.y = int(a0 & 0xFF) >= 128 ? int(a0 & 0xFF) - 256 : int(a0 & 0xFF);
    o.x = int(a1 & 0x1FF) >= 256 ? int(a1 & 0x1FF) - 512 : int(a1 & 0x1FF);
    o.width = kSizes[shape][size][0];
    o.height = kSizes[shape][size][1];
    o.tile = a2 & 0x3FF;
    o.palette = a2 >> 12;
    o.hflip = !affine && (a1 & 0x1000);
    o.vflip = !affine && (a1 & 0x2000);
    o.color256 = a0 & 0x2000;
    return o;
}

// Draws one object into `image`, whose top left is at OAM coordinate (left, top). Transparent pixels are skipped.
void draw(Rgba8Image& image, int left, int top, const Object& o, std::span<const uint8_t> chars, size_t base,
          bool bitmap, const Palette& palette) {
    const int tiles_wide = o.width / 8;
    for (int py = 0; py < o.height; py++) {
        for (int px = 0; px < o.width; px++) {
            const size_t index = bitmap ? size_t(py * o.width + px)
                                        : size_t(((py / 8) * tiles_wide + px / 8) * 64 + (py % 8) * 8 + px % 8);
            uint32_t value;
            if (o.color256) {
                const size_t at = base + index;
                if (at >= chars.size()) fail("NCGR", "an object's pixels past the end of the characters");
                value = chars[at];
            } else {
                const size_t at = base + index / 2;
                if (at >= chars.size()) fail("NCGR", "an object's pixels past the end of the characters");
                value = (index & 1) ? chars[at] >> 4 : chars[at] & 15;
            }
            if (value == 0) continue;
            const uint32_t color = o.color256 ? value : o.palette * 16 + value;
            if (color >= palette.colors.size()) fail("NCLR", "color " + std::to_string(color) + " past the palette");
            const int x = (o.x - left) + (o.hflip ? o.width - 1 - px : px);
            const int y = (o.y - top) + (o.vflip ? o.height - 1 - py : py);
            std::memcpy(&image.rgba[size_t(y * image.width + x) * 4], palette.colors[color].data(), 4);
        }
    }
}

void read_cells(std::span<const uint8_t> file, const Characters& chars, const Palette& palette, SpriteSet& out) {
    const Section s = section(file, "NCER", "RECN", "KBEC");
    const uint32_t count = s.u16(0), attributes = s.u16(2), cells_at = s.u32(4), mapping = s.u32(8),
                   transfer_at = s.u32(12);
    if (mapping > 3) fail("NCER", "mapping mode " + std::to_string(mapping) + " (only 1D is read)");
    const uint32_t entry_size = (attributes & 1) ? 16 : 8;
    const uint32_t oams_at = cells_at + count * entry_size;
    const uint32_t tile_unit = 32u << mapping;
    uint32_t transfer_table = 0;
    if (transfer_at) transfer_table = transfer_at + s.u32(transfer_at + 4);

    for (uint32_t i = 0; i < count; i++) {
        const uint32_t entry = cells_at + i * entry_size;
        const uint32_t objects = s.u16(entry), first = s.u32(entry + 4);
        const size_t base_bytes = transfer_at ? s.u32(transfer_table + 8 * i) : 0;
        std::vector<Object> list;
        for (uint32_t j = 0; j < objects; j++) {
            const uint32_t at = oams_at + first + 6 * j;
            if (std::optional<Object> o = object_of(s.u16(at), s.u16(at + 2), s.u16(at + 4))) list.push_back(*o);
        }
        int left = INT_MAX, top = INT_MAX, right = INT_MIN, bottom = INT_MIN;
        for (const Object& o : list) {
            left = std::min(left, o.x);
            top = std::min(top, o.y);
            right = std::max(right, o.x + o.width);
            bottom = std::max(bottom, o.y + o.height);
        }
        Rgba8Image image;
        if (list.empty()) {
            left = top = 0;
            image.width = image.height = 1;
        } else {
            image.width = right - left;
            image.height = bottom - top;
        }
        image.rgba.assign(size_t(image.width) * image.height * 4, 0);
        // The first object of a cell is drawn on top: draw the list backwards.
        for (auto o = list.rbegin(); o != list.rend(); ++o)
            draw(image, left, top, *o, chars.bytes, base_bytes + size_t(o->tile) * tile_unit, chars.bitmap, palette);
        out.cells.push_back(std::move(image));
        out.origins.push_back({-left, -top});
    }
}

void read_animations(std::span<const uint8_t> file, SpriteSet& out) {
    const Section s = section(file, "NANR", "RNAN", "KNBA");
    const uint32_t sequences = s.u16(0), sequences_at = s.u32(4), frames_at = s.u32(8), data_at = s.u32(12);
    for (uint32_t i = 0; i < sequences; i++) {
        const uint32_t seq = sequences_at + 16 * i;
        const uint32_t frames = s.u16(seq), type = s.u16(seq + 4), first = s.u32(seq + 12);
        if (type != 0 && type != 2) fail("NANR", "frame type " + std::to_string(type) + " (only 0 and 2 are read)");
        SpriteAnimation animation;
        for (uint32_t k = 0; k < frames; k++) {
            const uint32_t frame = frames_at + first + 8 * k;
            SpriteFrame f;
            f.cell = s.u16(data_at + s.u32(frame));
            f.duration_frames = s.u16(frame + 4);
            animation.frames.push_back(f);
        }
        out.animations.push_back(std::move(animation));
    }
}

}  // namespace

SpriteSet decode_sprite(std::span<const uint8_t> nclr, std::span<const uint8_t> chars, std::span<const uint8_t> ncer,
                        std::span<const uint8_t> nanr) {
    const Palette palette = read_palette(nclr);
    const Characters characters = read_characters(chars);
    SpriteSet out;
    read_cells(ncer, characters, palette, out);
    read_animations(nanr, out);
    for (const SpriteAnimation& a : out.animations)
        for (const SpriteFrame& f : a.frames)
            if (f.cell < 0 || size_t(f.cell) >= out.cells.size())
                fail("NANR", "a frame shows cell " + std::to_string(f.cell) + " of " + std::to_string(out.cells.size()));
    return out;
}

}  // namespace remake::rom
