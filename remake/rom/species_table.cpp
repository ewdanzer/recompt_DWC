#include "species_table.hpp"

#include "arm9_image.hpp"
#include "json.hpp"
#include "species.hpp"

namespace remake::rom {

namespace {

constexpr uint32_t kSpeciesTable = 0x020C1978;  // docs/rom-facts.md, "Ficha do Digimon"
constexpr uint32_t kEntrySize = 0x84;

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
        s.set("care", care);
        s.set("deadline", int64_t(e.deadline));
        s.set("size", int64_t(e.size));
        static const char* const kLevelNames[] = {"hp",   "tp",   "attack",  "defense", "wisdom",  "speed",
                                                  "heat", "cold", "thunder", "light",   "darkness"};
        json::Value levels = json::Value::object();
        for (size_t k = 0; k < e.stat_levels.size(); k++) levels.set(kLevelNames[k], int64_t(e.stat_levels[k]));
        s.set("stat_levels", levels);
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
