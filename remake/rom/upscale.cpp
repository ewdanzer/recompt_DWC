#include "upscale.hpp"

#include <stdexcept>

#include "xbrz.h"

namespace remake::rom {

Rgba8Image upscale_xbrz(const Rgba8Image& image, int factor) {
    if (factor < 2 || factor > xbrz::SCALE_FACTOR_MAX) throw std::invalid_argument("xBRZ factor must be 2 to 6");
    const size_t pixels = size_t(image.width) * image.height;
    std::vector<uint32_t> source(pixels), target(pixels * factor * factor);
    for (size_t i = 0; i < pixels; i++) {
        const uint8_t* p = &image.rgba[i * 4];
        source[i] = uint32_t(p[3]) << 24 | uint32_t(p[0]) << 16 | uint32_t(p[1]) << 8 | p[2];
    }
    xbrz::scale(size_t(factor), source.data(), target.data(), image.width, image.height, xbrz::ColorFormat::argb);
    Rgba8Image out;
    out.width = image.width * factor;
    out.height = image.height * factor;
    out.rgba.assign(target.size() * 4, 0);
    for (size_t i = 0; i < target.size(); i++) {
        const uint32_t c = target[i];
        if ((c >> 24) < 128) continue;  // transparent: stays (0, 0, 0, 0)
        out.rgba[i * 4 + 0] = uint8_t(c >> 16);
        out.rgba[i * 4 + 1] = uint8_t(c >> 8);
        out.rgba[i * 4 + 2] = uint8_t(c);
        out.rgba[i * 4 + 3] = 255;
    }
    return out;
}

}  // namespace remake::rom
