#include "hunt_tables.hpp"

#include <stdexcept>

#include "arm9_image.hpp"
#include "game_text.hpp"
#include "json.hpp"
#include "species.hpp"

namespace remake::rom {

namespace json = remake::core::json;

namespace {

// arm9:0x020C9B68: 17 gate records of 0x24 bytes, the 17th the tutorial's (docs/desenho-remake-caca.md, "Portões")
constexpr uint32_t kGates = 0x020C9B68, kGateSize = 0x24, kGateCount = 16;
// arm9:0x020CCB04: a pointer per season + 4 * map, map = 2 * gate + night (docs/desenho-remake-caca.md, "Quem vive em
// cada portão")
constexpr uint32_t kLists = 0x020CCB04;
constexpr uint32_t kSeasons = 4;

HuntList read_list(const Arm9Image& image, uint32_t address, const std::vector<std::string>& ids) {
    // [count, n, n entries of species | weight << 12], u16 each
    HuntList l;
    l.count = image.u16(address);
    const uint32_t n = image.u16(address + 2);
    for (uint32_t k = 0; k < n; k++) {
        const uint16_t e = image.u16(address + 4 + 2 * k);
        const uint32_t species = e & 0xFFF, weight = e >> 12;
        if (species >= ids.size()) throw std::runtime_error("hunt: a list names an unknown species");
        if (weight == 0) continue;  // never drawn
        l.entries.push_back({ids[species], weight});
    }
    return l;
}

const char* unlock_kind(uint32_t kind) {
    switch (kind) {
        case 0: return "always";
        case 1: return "rank";
        case 2: return "title";
        default: return "password";
    }
}

}  // namespace

std::vector<GateEntry> read_gates(const ntr::Rom& rom, const std::vector<SpeciesEntry>& species) {
    const Arm9Image image(rom.load_arm9());
    const std::vector<std::string> text = read_game_text(rom, "ui/txt/txt_list_txt.dat");
    std::vector<std::pair<std::string, uint32_t>> names;
    for (const auto& e : species) names.emplace_back(e.name, e.index);
    const std::vector<std::string> ids = core::base_ids(names);
    std::vector<GateEntry> gates;
    for (uint32_t k = 0; k < kGateCount; k++) {
        const uint32_t a = kGates + kGateSize * k;
        GateEntry g;
        g.index = k;
        g.name = text.at(image.u32(a + 0x00));
        g.description = text.at(image.u32(a + 0x08));
        g.fee = image.u16(a + 0x0C);
        g.icon = image.u16(a + 0x0E);
        g.unlock_kind = image.u32(a + 0x10);
        g.unlock_value = image.u32(a + 0x14);
        // ov012:0x02114444 reads the terrain's name at 0x020C9B64 + 0x24 * gate: the word just before the record
        g.terrain = image.name(image.u32(a - 4));
        if (g.terrain.empty()) throw std::runtime_error("hunt: a gate without its terrain");
        for (uint32_t night = 0; night < 2; night++)
            for (uint32_t season = 0; season < kSeasons; season++) {
                const uint32_t map = 2 * k + night;
                g.lists[night][season] = read_list(image, image.u32(kLists + 4 * (season + kSeasons * map)), ids);
            }
        gates.push_back(std::move(g));
    }
    return gates;
}

std::string hunt_layer_json(const std::vector<GateEntry>& gates) {
    json::Value v = json::Value::object();
    v.set("layer", "base");
    v.set("format", int64_t(1));
    v.set("extractor", int64_t(kBaseLayerExtractor));
    json::Value all = json::Value::array();
    for (const auto& g : gates) {
        json::Value o = json::Value::object();
        o.set("id", "gate_" + std::to_string(g.index));
        o.set("index", int64_t(g.index));
        o.set("name", g.name);
        o.set("description", g.description);
        o.set("terrain", g.terrain);
        o.set("fee", int64_t(g.fee));
        o.set("icon", int64_t(g.icon));
        json::Value unlock = json::Value::object();
        unlock.set("kind", unlock_kind(g.unlock_kind));
        unlock.set("value", int64_t(g.unlock_value));
        if (g.unlock_kind == 2) unlock.set("title", "title_" + std::to_string(g.unlock_value));
        o.set("unlock", unlock);
        json::Value lists = json::Value::object();
        for (uint32_t night = 0; night < 2; night++) {
            json::Value by_season = json::Value::array();
            for (const HuntList& l : g.lists[night]) {
                json::Value lo = json::Value::object();
                lo.set("count", int64_t(l.count));
                json::Value entries = json::Value::array();
                for (const HuntEntry& e : l.entries) {
                    json::Value eo = json::Value::object();
                    eo.set("species", e.species);
                    eo.set("weight", int64_t(e.weight));
                    entries.push(eo);
                }
                lo.set("entries", entries);
                by_season.push(lo);
            }
            lists.set(night ? "night" : "day", by_season);
        }
        o.set("lists", lists);
        all.push(o);
    }
    v.set("gates", all);
    return json::write(v);
}

}  // namespace remake::rom
