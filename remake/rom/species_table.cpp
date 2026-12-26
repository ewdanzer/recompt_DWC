#include "species_table.hpp"

#include <algorithm>
#include <bit>
#include <cmath>

#include "arm9_image.hpp"
#include "json.hpp"
#include "species.hpp"

namespace remake::rom {

namespace {

constexpr uint32_t kSpeciesTable = 0x020C1978;  // docs/rom-facts.md, "Ficha do Digimon"
constexpr uint32_t kEntrySize = 0x84;
constexpr uint32_t kMoveTable = 0x020D13C4, kMoveSize = 0x68, kMoveCount = 596;  // docs/rom-facts.md, "Golpes"
constexpr uint32_t kFirstSpeciesMove = 31;  // records 1..30 are the SP

// The attribute of species +0x10, which docs/rom-facts.md ("Registro da espécie") names; nullptr for 0, none.
const char* attribute_id(uint32_t value) {
    static const char* const kIds[] = {nullptr, "vaccine", "virus", "data", "free"};
    return value < 5 ? kIds[value] : nullptr;
}

}  // namespace

std::vector<SpeciesEntry> read_species(const ntr::Rom& rom) {
    const Arm9Image image(rom.load_arm9());
    std::vector<SpeciesEntry> out;
    for (uint32_t index = 0;; index++) {
        const uint32_t entry = kSpeciesTable + kEntrySize * index;
        if (!image.contains(entry, kEntrySize)) break;
        const uint32_t name = image.u32(entry + 0x00), sprite = image.u32(entry + 0x04);
        if (!image.contains(name) || !image.contains(sprite)) break;
        SpeciesEntry e;
        e.index = index;
        e.name = image.name(name);
        e.sprite_base = image.name(sprite);
        e.stage = image.u32(entry + 0x0C);
        e.attribute = image.u32(entry + 0x10);
        e.families = image.u32(entry + 0x18);
        e.max_satiety = image.u8(entry + 0x1C);
        e.size = image.u8(entry + 0x1D);
        e.deadline = image.u16(entry + 0x28);
        // hp tp attack defense (u16), wisdom speed (u8), then the AP bytes in the record's order: heat cold darkness
        // light thunder (docs/rom-facts.md, "Evolução")
        e.stat_levels = {image.u16(entry + 0x30), image.u16(entry + 0x32), image.u16(entry + 0x34),
                         image.u16(entry + 0x36), image.u8(entry + 0x38),  image.u8(entry + 0x39),
                         image.u8(entry + 0x3C),  image.u8(entry + 0x3D),  image.u8(entry + 0x40),
                         image.u8(entry + 0x3F),  image.u8(entry + 0x3E)};
        if (e.name.empty() || e.sprite_base.empty()) break;
        SpeciesBattle b;
        b.type = image.u8(entry + 0x44);
        b.crit_level = image.u8(entry + 0x3B);
        b.scale = uint32_t(std::lround(std::max(0.0f, std::bit_cast<float>(image.u32(entry + 0x2C))) * 1000.0f));
        for (uint32_t k = 0; k < 6; k++) b.sp_pairs[k / 2][k % 2] = image.u32(entry + 0x50 + 4 * k);
        for (uint32_t r = kFirstSpeciesMove; r < kMoveCount; r++)
            if (image.u32(kMoveTable + kMoveSize * r) == index) b.moves.push_back(r);
        if (!b.moves.empty()) e.battle = std::move(b);
        out.push_back(std::move(e));
    }
    return out;
}

std::string base_layer_json(const std::vector<SpeciesEntry>& species) {
    namespace json = remake::core::json;
    std::vector<std::pair<std::string, uint32_t>> names;
    for (const auto& e : species) names.emplace_back(e.name, e.index);
    const std::vector<std::string> ids = remake::core::base_ids(names);
    json::Value list = json::Value::array();
    for (size_t i = 0; i < species.size(); i++) {
        const SpeciesEntry& e = species[i];
        json::Value care = json::Value::object();
        care.set("max_satiety", int64_t(e.max_satiety));
        json::Value s = json::Value::object();
        s.set("id", ids[i]);
        s.set("index", int64_t(e.index));
        s.set("name", e.name);
        s.set("sprite_base", e.sprite_base);
        s.set("stage", int64_t(e.stage));
        if (const char* const attribute = attribute_id(e.attribute)) s.set("attribute", attribute);
        json::Value families = json::Value::array();
        for (size_t k = 0; k < remake::core::kFamilyIds.size(); k++)
            if (e.families >> k & 1) families.push(std::string(remake::core::kFamilyIds[k]));
        if (!families.items().empty()) s.set("families", families);
        s.set("care", care);
        s.set("deadline", int64_t(e.deadline));
        s.set("size", int64_t(e.size));
        static const char* const kLevelNames[] = {"hp",   "tp",   "attack",  "defense", "wisdom",  "speed",
                                                  "heat", "cold", "thunder", "light",   "darkness"};
        json::Value levels = json::Value::object();
        for (size_t k = 0; k < e.stat_levels.size(); k++) levels.set(kLevelNames[k], int64_t(e.stat_levels[k]));
        s.set("stat_levels", levels);
        if (e.battle) {
            json::Value b = json::Value::object();
            b.set("type", int64_t(e.battle->type));
            b.set("crit_level", int64_t(e.battle->crit_level));
            b.set("scale", int64_t(e.battle->scale));
            json::Value moves = json::Value::array();
            for (uint32_t m : e.battle->moves) moves.push("move_" + std::to_string(m));
            b.set("moves", moves);
            json::Value pairs = json::Value::array();
            for (const auto& p : e.battle->sp_pairs) {
                json::Value pair = json::Value::array();
                pair.push(int64_t(p[0]));
                pair.push(int64_t(p[1]));
                pairs.push(pair);
            }
            b.set("sp_pairs", pairs);
            s.set("battle", b);
        }
        list.push(s);
    }
    json::Value layer = json::Value::object();
    layer.set("layer", "base");
    layer.set("format", int64_t(1));
    layer.set("extractor", int64_t(kBaseLayerExtractor));
    layer.set("species", list);
    return json::write(layer);
}

}  // namespace remake::rom
