// The shop's table of the player's ROM (docs/desenho-remake-loja.md, "O que o original faz"; docs/plano-remake-loja.md,
// task 1): the 118 records and the base-layer document that carries them.
//   test_shop_layer <rom>
#include <cstdio>
#include <string>
#include <vector>

#include "json.hpp"
#include "known_rom.hpp"
#include "ntr/rom.hpp"
#include "farm_json.hpp"
#include "schema.hpp"
#include "shop.hpp"
#include "shop_tables.hpp"
#include "species_table.hpp"

static int failures = 0;
#define CHECK(cond)                                                                    \
    do {                                                                               \
        if (!(cond)) {                                                                 \
            std::fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond); \
            failures++;                                                                \
        }                                                                              \
    } while (0)

namespace {

using namespace remake::rom;
namespace core = remake::core;

bool valid(const std::string& schema, const std::string& text) {
    std::string error;
    const auto s = core::Schema::builtin(schema, error);
    const auto doc = core::json::parse(text);
    if (!s || !doc) {
        std::fprintf(stderr, "%s: %s\n", schema.c_str(), s ? "not JSON" : error.c_str());
        return false;
    }
    const auto errors = s->validate(*doc);
    if (!errors.empty()) std::fprintf(stderr, "%s: %s\n", schema.c_str(), core::describe(errors).c_str());
    return errors.empty();
}

}  // namespace

int main(int argc, char** argv) {
    if (argc != 2) {
        std::fprintf(stderr, "usage: test_shop_layer <rom>\n");
        return 2;
    }
    const ntr::Rom rom = ntr::Rom::open(argv[1]);
    CHECK(ydie::check_rom(rom).ok());
    const std::vector<ShopRecord> records = read_shop(rom);
    CHECK(records.size() == 118);
    if (records.size() != 118) return 1;
    const ShopRecord& food = records[0];
    CHECK(food.group == 0 && food.price == 5 && food.start == 50 && food.max == 99 && food.unlock_kind == 0);
    CHECK(food.name == "Food");
    const ShopRecord& card = records[51];  // the 64 G card
    CHECK(card.group == 1 && card.sub == 10 && card.price == 4850 && card.max == 1 && card.unlock_kind == 1 &&
          card.unlock_value == 2);
    const ShopRecord& lot = records[83];  // the Empty Lot: the farm has it, and it can be upgraded
    CHECK(lot.group == 3 && lot.number == 0 && lot.price == 0 && lot.start == 1 && lot.upgrade == 6500);
    std::vector<uint32_t> always;
    for (const ShopRecord& r : records) {
        if (r.unlock_kind == 0) always.push_back(r.index);
        CHECK(!r.name.empty());
    }
    // on sale at the base of a farm at rank 0 (probed in the port: docs/desenho-remake-loja.md)
    CHECK(always == std::vector<uint32_t>({0, 1, 2, 3, 4, 5, 16, 34, 50, 53, 67, 83, 85, 88, 112}));
    CHECK(valid("shop", shop_layer_json(records)));

    // the remake's items over it: a new game has the table's starting quantities, and what the probe saw on sale is
    std::string error;
    const auto shop = core::ShopData::load(shop_layer_json(records), error);
    if (!shop) std::fprintf(stderr, "%s\n", error.c_str());
    CHECK(shop.has_value());
    const auto table = core::SpeciesTable::load(base_layer_json(read_species(rom)), error);
    const auto farm = table ? core::new_game(*table, error) : std::nullopt;
    CHECK(farm.has_value());
    if (shop && farm) {
        std::vector<std::string> open;
        for (const core::ItemDef& d : shop->items()) {
            CHECK(core::held(*farm, d.id) == d.start);
            CHECK(d.max == (d.in_kit() || d.shelf == core::Shelf::Care ? 99u : 1u));
            if (core::on_sale(*farm, d)) open.push_back(d.id);
        }
        CHECK(open == (std::vector<std::string>{"food", "protein", "bandage", "medicine", "shot_a", "normal_meat", "memory_card_32", "gen_analyzer", "gen_radar_a"}));
        CHECK(shop->find("shot_a")->name == "Shot α" && shop->find("metal_radar")->name == "Metal Radar");
    }

    if (failures) std::fprintf(stderr, "%d check(s) failed\n", failures);
    else std::printf("shop layer: all checks passed\n");
    return failures ? 1 : 0;
}
