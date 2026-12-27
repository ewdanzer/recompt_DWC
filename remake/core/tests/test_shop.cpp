// The shop, the kit and the upgrades (docs/plano-remake-loja.md, task 2) on the shop fixture.
#include <cstdio>
#include <string>

#include "shop.hpp"
#include "shop_fixture.hpp"

static int failures = 0;
#define CHECK(cond)                                                                    \
    do {                                                                               \
        if (!(cond)) {                                                                 \
            std::fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond); \
            failures++;                                                                \
        }                                                                              \
    } while (0)

namespace {

using namespace remake::core;

ShopData shop() {
    std::string error;
    auto d = ShopData::load(shop_base_layer(), error);
    if (!d) std::fprintf(stderr, "shop: %s\n", error.c_str());
    return d ? *d : ShopData{};
}

Farm farm(uint32_t money = 1000) {
    Farm f;
    f.money = money;
    f.stock.food = 50;
    return f;
}

void test_load() {
    const ShopData d = shop();
    CHECK(d.items().size() == 65 && d.items()[0].id == "food");
    const ItemDef* s = d.find("sleep_shot_b");
    CHECK(s && s->name == "Item 21" && s->price == 31 && s->max == 99 && s->shelf == Shelf::Shots && s->hits == 1 &&
          s->power == 20 && s->status == WildStatus::Sleep && s->in_kit());
    const ItemDef* o = d.find("digianalyzer_o");
    CHECK(o && o->reveals == 0x7F && !o->in_kit());
    const ItemDef* r = d.find("data_search");
    CHECK(r && r->attributes == (1u << uint32_t(Attribute::Data) | 1u << uint32_t(Attribute::Free)));
    CHECK(d.find("gen_radar_a")->stages == (1u << 1 | 1u << 2) && d.find("dragon_radar")->families == 1u << 4);
    CHECK(d.find("memory_card_64")->capacity == 64 && d.find("shot_burst_a")->title == "title_0");
    const ItemDef* m = d.find("poison_meat");
    CHECK(m && m->shelf == Shelf::Baits && m->ground == Ground::Meat && m->reach == 6 && m->seconds == 60 && m->hold == 5 &&
          m->status == WildStatus::Poison && m->in_kit());
    CHECK(d.find("normal_wire_b")->length == 4 && d.find("blue_light")->adds == 2 &&
          d.find("digicatch")->max_stage == 3 && d.find("huge_mine")->power == 70 && s->ground == Ground::None);
    CHECK(d.find("ghost") == nullptr);
    std::string error;
    CHECK(!ShopData::load("", error) && error == "base shop: empty");
    CHECK(!ShopData::load(shop_base_layer(60), error) && error.find("no record 60") != std::string::npos);
    CHECK(!ShopData::load(shop_base_layer(), R"({"format": 1, "items": [{"id": "food", "record": 0, "shelf": "care"},
        {"id": "food", "record": 1, "shelf": "care"}]})", error) && error.find("items[1].id") != std::string::npos);
}

void test_on_sale() {
    const ShopData d = shop();
    Farm f = farm();
    CHECK(on_sale(f, *d.find("shot_a")) && !on_sale(f, *d.find("shot_b")));
    f.rank = 1;
    CHECK(!on_sale(f, *d.find("shot_b")));
    f.rank = 2;
    CHECK(on_sale(f, *d.find("shot_b")));
    f.rank = 3;
    CHECK(on_sale(f, *d.find("shot_b")) && !on_sale(f, *d.find("shot_burst_a")));
    f.titles_won = {{"title_0", 0}};  // in another year too
    f.clock.year = 2;
    CHECK(on_sale(f, *d.find("shot_burst_a")) && !on_sale(f, *d.find("rapid_shot_b")));
}

void test_most_to_buy() {
    const ShopData d = shop();
    Farm f = farm();
    CHECK(most_to_buy(f, *d.find("food")) == 49);  // 99 - 50
    f.money = 25;
    CHECK(most_to_buy(f, *d.find("food")) == 2);  // 25 / 10
    f.stock.food = 99;
    CHECK(most_to_buy(f, *d.find("food")) == 0);
    f.stock.food = 120;  // more than the shop would let: nothing to buy, no wrap-around
    CHECK(most_to_buy(f, *d.find("food")) == 0);
}

void test_refusals() {
    const ShopData d = shop();
    Farm f = farm(100);
    f.items["shot_a"] = 90;
    const Farm before = f;
    CHECK(buy(f, d, "ghost", 0) == BuyRefusal::NoSuchItem);
    CHECK(buy(f, d, "shot_b", 0) == BuyRefusal::NotOnSale);
    CHECK(buy(f, d, "shot_a", 0) == BuyRefusal::BadQuantity);
    CHECK(buy(f, d, "shot_a", 100) == BuyRefusal::BadQuantity);
    CHECK(buy(f, d, "shot_a", 10) == BuyRefusal::Full);  // 9 fit; before the money
    CHECK(buy(f, d, "shot_a", 9) == BuyRefusal::NoMoney);
    CHECK(f == before);
    CHECK(can_buy(f, d, "shot_a", 3) == BuyRefusal::None && f == before);
}

void test_buy() {
    const ShopData d = shop();
    Farm f = farm();
    CHECK(buy(f, d, "food", 5) == BuyRefusal::None && f.stock.food == 55 && f.money == 950 && f.items.empty());
    CHECK(buy(f, d, "memory_card_64", 1) == BuyRefusal::None && f.items.at("memory_card_64") == 1 && f.kit.empty());
    CHECK(buy(f, d, "memory_card_64", 1) == BuyRefusal::Full);
    CHECK(buy(f, d, "shot_a", 2) == BuyRefusal::None && f.items.at("shot_a") == 2);
    CHECK(f.kit == std::vector<std::string>{"shot_a"});  // a kit item joins the kit
    CHECK(buy(f, d, "shot_a", 1) == BuyRefusal::None && f.kit.size() == 1);
    f.kit = {"a", "b", "c", "d", "e"};
    CHECK(buy(f, d, "normal_bomb", 1) == BuyRefusal::None && f.kit.size() == 5);  // no slot free
}

void test_kit() {
    const ShopData d = shop();
    Farm f = farm();
    f.items = {{"shot_a", 1}, {"normal_bomb", 1}, {"memory_card_32", 1}};
    CHECK(set_kit(f, d, {"a", "b", "c", "d", "e", "f"}) == KitRefusal::TooMany);
    CHECK(set_kit(f, d, {"shot_a", "shot_a"}) == KitRefusal::Repeated);
    CHECK(set_kit(f, d, {"ghost"}) == KitRefusal::NoSuchItem && set_kit(f, d, {"memory_card_32"}) == KitRefusal::NoSuchItem);
    CHECK(set_kit(f, d, {"stun_bomb"}) == KitRefusal::NotHeld && f.kit.empty());
    CHECK(set_kit(f, d, {"normal_bomb", "shot_a"}) == KitRefusal::None);
    CHECK(f.kit == (std::vector<std::string>{"normal_bomb", "shot_a"}));
    CHECK(spend(f, "shot_a") && !f.items.count("shot_a") && !spend(f, "shot_a"));
    CHECK(set_kit(f, d, {"shot_a"}) == KitRefusal::None);  // used up, but it was there
    CHECK(set_kit(f, d, {}) == KitRefusal::None && f.kit.empty());
    // the farm's care items live in its stock (docs/desenho-remake-cuidado-completo.md)
    Farm care = f;
    care.money = 1000;
    care.stock.protein = 10, care.stock.bandages = 97, care.stock.medicine = 0;
    CHECK(held(care, "protein") == 10 && most_to_buy(care, *d.find("bandage")) == 2 &&
          buy(care, d, "bandage", 3) == BuyRefusal::Full && buy(care, d, "bandage", 2) == BuyRefusal::None &&
          buy(care, d, "medicine", 1) == BuyRefusal::None && buy(care, d, "protein", 4) == BuyRefusal::None);
    CHECK(care.stock.protein == 14 && care.stock.bandages == 99 && care.stock.medicine == 1 && care.items == f.items);
    CHECK(d.find("medicine")->price == 13 && d.find("bandage")->price == 12);
    CHECK(held(f, "food") == 50 && spend(f, "food") && held(f, "food") == 49);
}

void test_upgrades() {
    const ShopData d = shop();
    Farm f = farm();
    CHECK(card_capacity(f, d) == 32);
    f.items = {{"memory_card_96", 1}, {"memory_card_32", 1}};
    CHECK(card_capacity(f, d) == 96);
    CHECK(reveals(f, d) == 0 && !has_radar(f, d));
    f.items["gen_analyzer"] = 1;
    f.items["hp_analyzer"] = 1;
    CHECK(reveals(f, d) == (1u << 0 | 1u << 3));
    Species s;
    s.stage = 3;
    s.families = 1u << 4;
    f.items["gen_radar_g"] = 1;
    CHECK(has_radar(f, d) && !on_radar(f, d, s));
    s.stage = 4;
    CHECK(on_radar(f, d, s));
    s.stage = 3;
    f.items["data_search"] = 1;
    CHECK(!on_radar(f, d, s));  // no attribute
    s.attribute = Attribute::Free;
    CHECK(on_radar(f, d, s));
    s.attribute = Attribute::Virus;
    CHECK(!on_radar(f, d, s));
    f.items["dragon_radar"] = 1;
    CHECK(on_radar(f, d, s));
}

}  // namespace

int main() {
    test_load();
    test_on_sale();
    test_most_to_buy();
    test_refusals();
    test_buy();
    test_kit();
    test_upgrades();
    if (failures) std::fprintf(stderr, "%d check(s) failed\n", failures);
    else std::printf("shop: all checks passed\n");
    return failures ? 1 : 0;
}
