#include "shop.hpp"

#include <algorithm>

#include "data_files.hpp"
#include "json.hpp"
#include "schema.hpp"

namespace remake::core {

namespace {

Unlock unlock_of(const std::string& kind) {
    if (kind == "rank") return Unlock::Rank;
    if (kind == "title") return Unlock::Title;
    if (kind == "password") return Unlock::Password;
    return Unlock::Always;
}

template <size_t N>
uint32_t place_of(const std::array<std::string_view, N>& ids, const std::string& id) {
    return uint32_t(std::find(ids.begin(), ids.end(), id) - ids.begin());  // the schema has checked it is there
}

template <size_t N>
uint32_t bits_of(const json::Value* list, const std::array<std::string_view, N>& ids) {
    uint32_t bits = 0;
    if (list)
        for (const json::Value& v : list->items()) bits |= 1u << place_of(ids, v.as_string());
    return bits;
}

uint32_t number(const json::Value& o, const char* key) {
    const json::Value* v = o.find(key);
    return v ? uint32_t(v->as_int()) : 0;
}

// The care items are the farm's stock (state + 0x10CC); the others are in Farm::items.
constexpr std::pair<std::string_view, uint32_t Stock::*> kStocked[] = {{"food", &Stock::food},
                                                                       {"protein", &Stock::protein},
                                                                       {"bandage", &Stock::bandages},
                                                                       {"medicine", &Stock::medicine}};
uint32_t Stock::* stocked(std::string_view id) {
    for (const auto& [name, field] : kStocked)
        if (name == id) return field;
    return nullptr;
}

}  // namespace

std::optional<ShopData> ShopData::load(std::string_view base, std::string_view items, std::string& error) {
    if (base.empty()) {
        error = "base shop: empty";
        return std::nullopt;
    }
    const auto layer = read_layer(base, "shop", "base shop", error);
    if (!layer) return std::nullopt;
    const auto remake = read_layer(items, "items", "remake items", error);
    if (!remake) return std::nullopt;
    const auto& records = layer->find("records")->items();
    const auto& list = remake->find("items")->items();
    ShopData out;
    for (const json::Value& r : records) {
        if (r.find("group")->as_int() != 3) continue;
        const json::Value& unlock = *r.find("unlock");
        CageGood c;
        c.record = number(r, "index");
        c.kind = number(r, "number");
        c.name = r.find("name")->as_string();
        c.unlock = unlock_of(unlock.find("kind")->as_string());
        c.value = number(unlock, "value");
        if (const json::Value* t = unlock.find("title")) c.title = t->as_string();
        c.price = number(r, "price");
        c.upgrade = number(r, "upgrade");
        out.cages_.push_back(std::move(c));
    }
    for (size_t i = 0; i < list.size(); i++) {
        const json::Value& e = list[i];
        const std::string where = "remake items: items[" + std::to_string(i) + "]";
        ItemDef d;
        d.id = e.find("id")->as_string();
        if (out.find(d.id)) {
            error = where + ".id: " + d.id + " repeats";
            return std::nullopt;
        }
        const int64_t index = e.find("record")->as_int();
        const auto record = std::find_if(records.begin(), records.end(), [&](const json::Value& r) {
            return r.find("index")->as_int() == index;
        });
        if (record == records.end()) {
            error = where + ".record: no record " + std::to_string(index);
            return std::nullopt;
        }
        d.record = uint32_t(index);
        d.name = record->find("name")->as_string();
        d.price = number(*record, "price");
        d.start = number(*record, "start");
        d.max = number(*record, "max");
        const json::Value& unlock = *record->find("unlock");
        d.unlock = unlock_of(unlock.find("kind")->as_string());
        d.value = number(unlock, "value");
        if (const json::Value* t = unlock.find("title")) d.title = t->as_string();
        if (d.unlock == Unlock::Title && d.title.empty()) {
            error = "base shop: record " + std::to_string(index) + ": unlock.title: missing";
            return std::nullopt;
        }
        d.shelf = Shelf(place_of(kShelfIds, e.find("shelf")->as_string()));
        d.hits = number(e, "hits");
        d.power = number(e, "power");
        if (const json::Value* s = e.find("status")) d.status = WildStatus(place_of(kWildStatusIds, s->as_string()));
        if (const json::Value* g = e.find("ground")) d.ground = Ground(place_of(kGroundIds, g->as_string()));
        d.length = number(e, "length");
        d.reach = number(e, "reach");
        d.seconds = number(e, "seconds");
        d.hold = number(e, "hold");
        d.adds = number(e, "adds");
        d.max_stage = number(e, "max_stage");
        d.capacity = number(e, "capacity");
        d.reveals = bits_of(e.find("reveals"), kRevealIds);
        if (const json::Value* stages = e.find("stages"))
            for (const json::Value& s : stages->items()) d.stages |= 1u << s.as_int();
        d.attributes = bits_of(e.find("attributes"), kAttributeIds);
        d.families = bits_of(e.find("families"), kFamilyIds);
        out.items_.push_back(std::move(d));
    }
    return out;
}

std::optional<ShopData> ShopData::load(std::string_view base, std::string& error) {
    return load(base, data_file("remake/items.json"), error);
}

const ItemDef* ShopData::find(std::string_view id) const {
    for (const ItemDef& d : items_)
        if (d.id == id) return &d;
    return nullptr;
}

uint32_t held(const Farm& f, std::string_view id) {
    if (const auto field = stocked(id)) return f.stock.*field;
    const auto it = f.items.find(std::string(id));
    return it != f.items.end() ? it->second : 0;
}

bool on_sale(const Farm& f, const ItemDef& d) { return opened(f, d.unlock, d.value, d.title); }

bool opened(const Farm& f, Unlock unlock, uint32_t value, std::string_view title) {
    // ov008:0x02114968 marks a record of kind 1 when the rank reaches its value and of kind 2 when its title is won,
    // for good; the rank and the titles won never go back, so the marks follow from them
    switch (unlock) {
        case Unlock::Always: return true;
        case Unlock::Rank: return f.rank >= value;
        case Unlock::Title:
            return std::any_of(f.titles_won.begin(), f.titles_won.end(),
                               [&](const TitleWin& w) { return w.id == title; });
        case Unlock::Password: return false;  // kind 3 (arm9:0x0208F804): no record uses it
    }
    return false;
}

uint32_t most_to_buy(const Farm& f, const ItemDef& d) {
    // probed (remake/tools/shop_probe.py): the shop's quantity stops at both
    const uint32_t has = held(f, d.id), room = d.max > has ? d.max - has : 0;
    return d.price ? std::min(room, f.money / d.price) : room;
}

BuyRefusal can_buy(const Farm& f, const ShopData& data, std::string_view id, uint32_t quantity) {
    const ItemDef* d = data.find(id);
    if (!d) return BuyRefusal::NoSuchItem;
    if (!on_sale(f, *d)) return BuyRefusal::NotOnSale;
    if (quantity == 0 || quantity > d->max) return BuyRefusal::BadQuantity;
    if (uint64_t(held(f, id)) + quantity > d->max) return BuyRefusal::Full;
    if (uint64_t(d->price) * quantity > f.money) return BuyRefusal::NoMoney;
    return BuyRefusal::None;
}

BuyRefusal buy(Farm& f, const ShopData& data, std::string_view id, uint32_t quantity) {
    const BuyRefusal why = can_buy(f, data, id, quantity);
    if (why != BuyRefusal::None) return why;
    const ItemDef& d = *data.find(id);
    f.money -= d.price * quantity;
    if (const auto field = stocked(d.id)) {
        f.stock.*field += quantity;
        return why;
    }
    f.items[d.id] += quantity;  // arm9:0x0208BD80
    // invented: docs/desenho-remake-loja.md, "O kit" (what is bought is at hand)
    if (d.in_kit() && f.kit.size() < kKitSlots && std::find(f.kit.begin(), f.kit.end(), d.id) == f.kit.end())
        f.kit.push_back(d.id);
    return why;
}

KitRefusal set_kit(Farm& f, const ShopData& data, const std::vector<std::string>& ids) {
    // invented: docs/desenho-remake-loja.md, "O kit"
    if (ids.size() > kKitSlots) return KitRefusal::TooMany;
    for (size_t i = 0; i < ids.size(); i++)
        if (std::find(ids.begin(), ids.begin() + std::ptrdiff_t(i), ids[i]) != ids.begin() + std::ptrdiff_t(i))
            return KitRefusal::Repeated;
    for (const std::string& id : ids) {
        const ItemDef* d = data.find(id);
        if (!d || !d->in_kit()) return KitRefusal::NoSuchItem;
        if (held(f, id) == 0 && std::find(f.kit.begin(), f.kit.end(), id) == f.kit.end()) return KitRefusal::NotHeld;
    }
    f.kit = ids;
    return KitRefusal::None;
}

bool spend(Farm& f, std::string_view id) {
    if (held(f, id) == 0) return false;
    if (const auto field = stocked(id)) {
        (f.stock.*field)--;
        return true;
    }
    const auto it = f.items.find(std::string(id));
    if (--it->second == 0) f.items.erase(it);
    return true;
}

uint32_t card_capacity(const Farm& f, const ShopData& data) {
    uint32_t g = 32;  // the smallest card (text 440)
    for (const ItemDef& d : data.items())
        if (d.shelf == Shelf::Cards && held(f, d.id)) g = std::max(g, d.capacity);
    return g;
}

uint32_t reveals(const Farm& f, const ShopData& data) {
    uint32_t bits = 0;
    for (const ItemDef& d : data.items())
        if (d.shelf == Shelf::Analyzers && held(f, d.id)) bits |= d.reveals;
    return bits;
}

bool has_radar(const Farm& f, const ShopData& data) {
    return std::any_of(data.items().begin(), data.items().end(),
                       [&](const ItemDef& d) { return d.shelf == Shelf::Radars && held(f, d.id); });
}

bool on_radar(const Farm& f, const ShopData& data, const Species& s) {
    // texts 329 to 343 (docs/desenho-remake-loja.md, "Os radares")
    return std::any_of(data.items().begin(), data.items().end(), [&](const ItemDef& d) {
        return d.shelf == Shelf::Radars && held(f, d.id) &&
               ((d.stages >> s.stage & 1) || (s.attribute && (d.attributes >> uint32_t(*s.attribute) & 1)) ||
                (d.families & s.families));
    });
}

}  // namespace remake::core
