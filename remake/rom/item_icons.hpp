// The icons of the shop's records in the player's ROM (docs/rom-facts.md, "Loja"): record +0x0C names a sprite of ui/,
// whose sequence is the record's kind and whose frame is its number.
#pragma once

#include <vector>

#include "nitro_sprite.hpp"
#include "shop_tables.hpp"

namespace remake::rom {

// One per record, in their order, in 1x: cut to what is drawn and centred on a canvas that is the same for the whole
// group, so that a list of them lines up.
std::vector<Rgba8Image> read_item_icons(const ntr::Rom&, const std::vector<ShopRecord>&);

}  // namespace remake::rom
