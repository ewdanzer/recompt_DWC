// The shop's purchases through the core, for remake/tools/shop_probe.py to compare with the original's
// (docs/desenho-remake-loja.md, "No port").
//   shop_oracle <shop.json> <money> <food> <wanted>...
// A farm of rank 0 without titles buys food, once per <wanted>: as many as wanted, up to the most the shop gives. Prints
// one JSON object: "on_sale", the ids of the items on sale, and "after", [money, food] after each purchase. Exits 1 when
// the layer does not load or a purchase is refused though some fit.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <string>

#include "farm.hpp"
#include "shop.hpp"

using namespace remake::core;

int main(int argc, char** argv) {
    if (argc < 4) {
        std::fprintf(stderr, "usage: shop_oracle <shop.json> <money> <food> <wanted>...\n");
        return 1;
    }
    std::ifstream in(argv[1], std::ios::binary);
    const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    std::string error;
    const auto data = ShopData::load(text, error);
    if (!data) {
        std::fprintf(stderr, "%s: %s\n", argv[1], error.c_str());
        return 1;
    }
    Farm f;
    f.money = uint32_t(std::strtoul(argv[2], nullptr, 10));
    f.stock.food = uint32_t(std::strtoul(argv[3], nullptr, 10));
    std::string on, after;
    for (const ItemDef& d : data->items())
        if (on_sale(f, d)) on += (on.empty() ? "\"" : ", \"") + d.id + "\"";
    for (int i = 4; i < argc; i++) {
        const uint32_t n = std::min(uint32_t(std::strtoul(argv[i], nullptr, 10)), most_to_buy(f, *data->find("food")));
        if (n && buy(f, *data, "food", n) != BuyRefusal::None) return 1;
        after += (after.empty() ? "[" : ", [") + std::to_string(f.money) + ", " + std::to_string(f.stock.food) + "]";
    }
    std::printf("{\"on_sale\": [%s], \"after\": [%s]}\n", on.c_str(), after.c_str());
    return 0;
}
