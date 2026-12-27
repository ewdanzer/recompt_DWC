// The shop's table of the player's ROM (docs/desenho-remake-loja.md, "O que o original faz"): what is sold, its price,
// how it opens and how much of it a new game has, and the base-layer document that carries it. Nothing of it is in the
// repository.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "ntr/rom.hpp"

namespace remake::rom {

// A record of arm9:0x020E1670 (0x38 bytes). group: 0 care, 1 hunt equipment, 2 upgrades, 3 facilities; sub: the kind in
// it; number: the item in the kind. unlock_kind: 0 always, 1 a rank, 2 a title, 3 a password.
struct ShopRecord {
    uint32_t index = 0, group = 0, sub = 0, number = 0, unlock_kind = 0, unlock_value = 0;
    uint32_t start = 0, max = 0, price = 0, upgrade = 0;  // upgrade: +0x30, a facility's first level
    std::string name;
};

// The 118 records in table order.
std::vector<ShopRecord> read_shop(const ntr::Rom&);
// The base layer (remake/data/schema/shop.schema.json): {"layer": "base", "format": 1, "extractor", "records":
// [{"index", "group", "sub", "number", "name", "price", "upgrade"?, "start", "max", "unlock": {"kind", "value", "title"?}}]}.
std::string shop_layer_json(const std::vector<ShopRecord>&);

}  // namespace remake::rom
