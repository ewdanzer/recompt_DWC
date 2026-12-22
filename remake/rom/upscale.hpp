// xBRZ (third_party/xbrz, GPL-3.0): pixel-art enlargement of the sprites read from the player's ROM.
#pragma once

#include "nitro_sprite.hpp"

namespace remake::rom {

// factor 2..6. Alpha is cut at 128: every pixel ends fully opaque or fully transparent (0, 0, 0, 0).
Rgba8Image upscale_xbrz(const Rgba8Image& image, int factor);

}  // namespace remake::rom
