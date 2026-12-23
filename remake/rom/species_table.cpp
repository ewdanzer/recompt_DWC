#include "species_table.hpp"

#include <cstring>

#include "json.hpp"
#include "species.hpp"

namespace remake::rom {

namespace {

constexpr uint32_t kSpeciesTable = 0x020C1978;  // docs/rom-facts.md, "Ficha do Digimon"
constexpr uint32_t kEntrySize = 0x84;
constexpr size_t kMaxName = 32;

// A word, or a NUL-terminated string, of the ARM9 image at a RAM address; nothing outside it.
class Image {
public:
    explicit Image(ntr::Arm9Image image) : image_(std::move(image)) {}

    bool contains(uint32_t address, uint32_t size = 1) const {
        return address >= image_.ram_addr && uint64_t(address - image_.ram_addr) + size <= image_.static_image.size();
    }

    uint8_t u8(uint32_t address) const { return image_.static_image[address - image_.ram_addr]; }

    uint32_t u32(uint32_t address) const {
        uint32_t v;
        std::memcpy(&v, image_.static_image.data() + (address - image_.ram_addr), 4);
        return v;
    }

    // Empty when it leaves the image, is longer than kMaxName or holds a byte that is not printable.
    std::string name(uint32_t address) const {
        std::string s;
        for (uint32_t a = address; contains(a) && s.size() <= kMaxName; a++) {
            const uint8_t c = image_.static_image[a - image_.ram_addr];
            if (c == 0) return s;
            if (c < 0x20 || c > 0x7E) return {};
            s.push_back(char(c));
        }
        return {};
    }

private:
    ntr::Arm9Image image_;
};

}  // namespace

std::vector<SpeciesEntry> read_species(const ntr::Rom& rom) {
    const Image image(rom.load_arm9());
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
