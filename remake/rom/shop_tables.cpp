#include "shop_tables.hpp"

#include "arm9_image.hpp"
#include "game_text.hpp"
#include "json.hpp"
#include "species_table.hpp"

namespace remake::rom {

namespace json = remake::core::json;

namespace {

// arm9:0x020E1670: 118 records of 0x38 bytes (docs/desenho-remake-loja.md, "A tabela da loja")
constexpr uint32_t kShop = 0x020E1670, kRecordSize = 0x38, kRecordCount = 118;

const char* unlock_kind(uint32_t kind) {
    switch (kind) {
        case 0: return "always";
        case 1: return "rank";
        case 2: return "title";
        default: return "password";
    }
}

}  // namespace

std::vector<ShopRecord> read_shop(const ntr::Rom& rom) {
    const Arm9Image image(rom.load_arm9());
    const std::vector<std::string> text = read_game_text(rom, "ui/txt/txt_list_txt.dat");
    std::vector<ShopRecord> out;
    for (uint32_t k = 0; k < kRecordCount; k++) {
        const uint32_t a = kShop + kRecordSize * k;
        ShopRecord r;
        r.index = k;
        r.group = image.u32(a + 0x00);
        r.sub = image.u32(a + 0x04);
        r.number = image.u32(a + 0x08);
        r.unlock_kind = image.u32(a + 0x10);
        r.unlock_value = image.u32(a + 0x14);
        r.start = image.u32(a + 0x18);
        r.max = image.u32(a + 0x20);
        r.name = text.at(image.u32(a + 0x24));
        r.price = image.u32(a + 0x2C);
        r.upgrade = image.u32(a + 0x30);
        out.push_back(std::move(r));
    }
    return out;
}

std::string shop_layer_json(const std::vector<ShopRecord>& records) {
    json::Value v = json::Value::object();
    v.set("layer", "base");
    v.set("format", int64_t(1));
    v.set("extractor", int64_t(kBaseLayerExtractor));
    json::Value all = json::Value::array();
    for (const ShopRecord& r : records) {
        json::Value o = json::Value::object();
        o.set("index", int64_t(r.index));
        o.set("group", int64_t(r.group));
        o.set("sub", int64_t(r.sub));
        o.set("number", int64_t(r.number));
        o.set("name", r.name);
        o.set("price", int64_t(r.price));
        if (r.group == 3) o.set("upgrade", int64_t(r.upgrade));
        o.set("start", int64_t(r.start));
        o.set("max", int64_t(r.max));
        json::Value unlock = json::Value::object();
        unlock.set("kind", unlock_kind(r.unlock_kind));
        unlock.set("value", int64_t(r.unlock_value));
        if (r.unlock_kind == 2) unlock.set("title", "title_" + std::to_string(r.unlock_value));
        o.set("unlock", unlock);
        all.push(o);
    }
    v.set("records", all);
    return json::write(v);
}

}  // namespace remake::rom
