// A PNG writer for RGBA images (zlib, level 9, no filters): the same image always gives the same bytes.
#include <zlib.h>

#include <cerrno>
#include <cstdio>
#include <cstring>

#include "nitro_sprite.hpp"

namespace remake::rom {

namespace {

void put32be(std::vector<uint8_t>& b, uint32_t v) {
    for (int shift = 24; shift >= 0; shift -= 8) b.push_back(uint8_t(v >> shift));
}

void chunk(std::vector<uint8_t>& out, const char* type, const std::vector<uint8_t>& data) {
    put32be(out, uint32_t(data.size()));
    const size_t start = out.size();
    out.insert(out.end(), type, type + 4);
    out.insert(out.end(), data.begin(), data.end());
    put32be(out, uint32_t(crc32(0, out.data() + start, uInt(out.size() - start))));
}

}  // namespace

bool write_png_rgba(const std::filesystem::path& path, const Rgba8Image& image, std::string& error) {
    if (image.width <= 0 || image.height <= 0 || image.rgba.size() != size_t(image.width) * image.height * 4) {
        error = "not a whole RGBA image: " + path.string();
        return false;
    }
    std::vector<uint8_t> raw;
    raw.reserve(size_t(image.height) * (1 + size_t(image.width) * 4));
    for (int y = 0; y < image.height; y++) {
        raw.push_back(0);  // filter: none
        const uint8_t* row = &image.rgba[size_t(y) * image.width * 4];
        raw.insert(raw.end(), row, row + size_t(image.width) * 4);
    }
    uLongf packed_size = compressBound(uLong(raw.size()));
    std::vector<uint8_t> packed(packed_size);
    if (compress2(packed.data(), &packed_size, raw.data(), uLong(raw.size()), 9) != Z_OK) {
        error = "zlib could not compress " + path.string();
        return false;
    }
    packed.resize(packed_size);

    std::vector<uint8_t> png = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n'};
    std::vector<uint8_t> header;
    put32be(header, uint32_t(image.width));
    put32be(header, uint32_t(image.height));
    header.insert(header.end(), {8, 6, 0, 0, 0});  // 8 bits, RGBA, deflate, no filter set, no interlace
    chunk(png, "IHDR", header);
    chunk(png, "IDAT", packed);
    chunk(png, "IEND", {});

    std::FILE* f = std::fopen(path.c_str(), "wb");
    if (!f) {
        error = "cannot write " + path.string() + ": " + std::strerror(errno);
        return false;
    }
    const bool ok = std::fwrite(png.data(), 1, png.size(), f) == png.size();
    if (std::fclose(f) != 0 || !ok) {
        error = "cannot write " + path.string();
        return false;
    }
    return true;
}

}  // namespace remake::rom
