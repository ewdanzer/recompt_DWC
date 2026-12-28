// The shop and the hunt's kit (docs/desenho-remake-loja.md): what is sold, from the base layer remake-extract writes
// from the player's ROM (names, prices, how each opens) joined with what each item does in the remake
// (remake/data/remake/items.json), and the rules of buying, of the kit and of the upgrades.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "farm.hpp"
#include "hunt_data.hpp"
#include "species.hpp"

namespace remake::core {

enum class Shelf : uint8_t { Care, Shots, Bombs, Cards, Analyzers, Radars, Wires, Baits, Mines, Traps };
inline constexpr std::array<std::string_view, 10> kShelfIds = {"care",      "shots",  "bombs", "cards", "analyzers",
                                                               "radars", "wires", "baits", "mines", "traps"};

// A wild Digimon's state in the hunt (invented: docs/desenho-remake-loja.md, "Os estados no campo").
enum class WildStatus : uint8_t { None, Sleep, Stun, Blind, Poison };
inline constexpr std::array<std::string_view, 5> kWildStatusIds = {"", "sleep", "stun", "blind", "poison"};

// What a ground item is in the field (invented: docs/desenho-remake-loja.md, "Os itens de chão (c3b)").
enum class Ground : uint8_t { None, Wire, Meat, Decoy, Light, Mine, Catch };
inline constexpr std::array<std::string_view, 7> kGroundIds = {"", "wire", "meat", "decoy", "light", "mine", "catch"};

// What an analyzer shows of the target: a bit each, in this order.
inline constexpr std::array<std::string_view, 7> kRevealIds = {"stage", "family", "attribute", "hp",
                                                               "nature", "size",  "stats"};

struct ItemDef {
    std::string id, name;
    std::string title;  // the title's id when unlock is Title
    Shelf shelf = Shelf::Care;
    Unlock unlock = Unlock::Always;
    uint32_t record = 0;  // the shop layer's index
    uint32_t value = 0, price = 0, start = 0, max = 0;
    uint32_t hits = 0, power = 0;  // shots and bombs: HP a hit takes
    WildStatus status = WildStatus::None;
    Ground ground = Ground::None;  // put on the ground instead of aimed; its places and times are the scene's
    uint32_t length = 0, reach = 0, seconds = 0, hold = 0;  // metres of wire, metres it draws from, how long it lasts
                                                            // (0: until stepped on) and keeps the one that touches it
    uint32_t adds = 0, max_stage = 0;                       // lights: wild ones brought; catch traps: highest stage
    uint32_t capacity = 0;                             // cards: G
    uint32_t reveals = 0;                              // analyzers: kRevealIds' bits
    uint32_t stages = 0, attributes = 0, families = 0;  // radars: bits of the stage, of Attribute and of kFamilyIds
    // Carried on a hunt and used up there.
    bool in_kit() const { return shelf == Shelf::Shots || shelf == Shelf::Bombs || ground != Ground::None; }
};

// A cage on sale: a record of the shop's group 3 (docs/rom-facts.md, "Cercados e fazenda"). Its rules are cages.hpp's.
struct CageGood {
    uint32_t record = 0;  // the shop layer's index
    uint32_t kind = 0;    // the facility layer's
    std::string name, title;
    Unlock unlock = Unlock::Always;
    uint32_t value = 0, price = 0, upgrade = 0;  // upgrade: the first level's price (record +0x30)
};

class ShopData {
public:
    // The base layer (shop.schema.json) and the remake's items (items.schema.json), joined by the record's index.
    // nullopt and `error` ("base shop: empty", "remake items: items[2].record: no record 99") when anything fails.
    static std::optional<ShopData> load(std::string_view base, std::string_view items, std::string& error);
    // The same with the compiled-in remake/data/remake/items.json.
    static std::optional<ShopData> load(std::string_view base, std::string& error);

    const std::vector<ItemDef>& items() const { return items_; }  // in the shop's order
    const ItemDef* find(std::string_view id) const;
    const std::vector<CageGood>& cages() const { return cages_; }  // in the shop's order

private:
    std::vector<CageGood> cages_;
    std::vector<ItemDef> items_;
};

inline constexpr size_t kKitSlots = 5;  // the original's equipment slots (ov000:0x0211E394)

uint32_t held(const Farm&, std::string_view id);  // how many the farm has; "food" is the stock's
bool on_sale(const Farm&, const ItemDef&);
bool opened(const Farm&, Unlock, uint32_t value, std::string_view title);  // what on_sale asks of an item
// The most that can be bought now: min(max - held, money / price) (probed: docs/desenho-remake-loja.md, "No port").
uint32_t most_to_buy(const Farm&, const ItemDef&);

enum class BuyRefusal { None, NoSuchItem, NotOnSale, BadQuantity, Full, NoMoney };
// Checked in this order. BadQuantity: 0 or more than the item's maximum; Full: more than what still fits.
BuyRefusal can_buy(const Farm&, const ShopData&, std::string_view id, uint32_t quantity);
// Pays and adds. A kit item bought that is not in the kit joins it when a slot is free.
BuyRefusal buy(Farm&, const ShopData&, std::string_view id, uint32_t quantity);

enum class KitRefusal { None, TooMany, Repeated, NoSuchItem, NotHeld };
// The kit becomes `ids`. Checked in this order; NoSuchItem: unknown or not a kit item; NotHeld: the farm has none and it
// was not in the kit already.
KitRefusal set_kit(Farm&, const ShopData&, const std::vector<std::string>& ids);

// Takes one away; false (nothing changes) when there is none.
bool spend(Farm&, std::string_view id);
// The largest memory card the farm has, in G; 32 without one (invented: docs/desenho-remake-loja.md, "O cartão").
uint32_t card_capacity(const Farm&, const ShopData&);
uint32_t reveals(const Farm&, const ShopData&);  // what the farm's analyzers show, together
bool has_radar(const Farm&, const ShopData&);
bool on_radar(const Farm&, const ShopData&, const Species&);  // a radar of the farm covers the species

}  // namespace remake::core
