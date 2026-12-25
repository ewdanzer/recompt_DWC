#include "hunt_data.hpp"

#include <algorithm>
#include <cstdlib>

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

bool read_list(const json::Value& v, WildList& out, const std::string& where, const SpeciesTable& species,
               std::string& error) {
    out.count = uint32_t(v.find("count")->as_int());
    const auto& items = v.find("entries")->items();
    for (size_t i = 0; i < items.size(); i++) {
        WildEntry e{items[i].find("species")->as_string(), uint32_t(items[i].find("weight")->as_int())};
        if (!species.find(e.species)) {
            error = where + ".entries[" + std::to_string(i) + "].species: unknown species " + e.species;
            return false;
        }
        e.species = species.resolve(e.species);
        out.entries.push_back(std::move(e));
    }
    return true;
}

}  // namespace

std::optional<HuntData> HuntData::load(std::string_view base, std::string_view rules, const SpeciesTable& species,
                                       std::string& error) {
    if (base.empty()) {
        error = "base hunt: empty";
        return std::nullopt;
    }
    const auto layer = read_layer(base, "hunt", "base hunt", error);
    if (!layer) return std::nullopt;
    const auto numbers = read_layer(rules, "hunt_rules", "remake hunt", error);
    if (!numbers) return std::nullopt;
    const auto& longitudes = numbers->find("longitudes")->items();
    HuntData h;
    const auto& items = layer->find("gates")->items();
    for (size_t i = 0; i < items.size(); i++) {
        const json::Value& g = items[i];
        const std::string where = "base hunt: gates[" + std::to_string(i) + "]";
        Gate gate;
        gate.id = g.find("id")->as_string();
        gate.index = uint32_t(g.find("index")->as_int());
        gate.name = g.find("name")->as_string();
        gate.description = g.find("description")->as_string();
        gate.terrain = g.find("terrain")->as_string();
        gate.fee = uint32_t(g.find("fee")->as_int());
        gate.icon = uint32_t(g.find("icon")->as_int());
        const json::Value& unlock = *g.find("unlock");
        gate.unlock = unlock_of(unlock.find("kind")->as_string());
        gate.value = uint32_t(unlock.find("value")->as_int());
        if (const json::Value* t = unlock.find("title")) gate.title = t->as_string();
        if (gate.unlock == Unlock::Title && gate.title.empty()) {
            error = where + ".unlock.title: missing";
            return std::nullopt;
        }
        if (gate.id != "gate_" + std::to_string(gate.index) ||
            std::any_of(h.gates_.begin(), h.gates_.end(), [&](const Gate& o) { return o.index == gate.index; })) {
            error = where + ".id: " + gate.id + " is not gate_<index> or repeats";
            return std::nullopt;
        }
        if (gate.index >= longitudes.size()) {
            error = "remake hunt: longitudes: no longitude for " + gate.id;
            return std::nullopt;
        }
        gate.longitude = uint32_t(longitudes[gate.index].as_int());
        const json::Value& lists = *g.find("lists");
        for (uint32_t night = 0; night < 2; night++) {
            const char* key = night ? "night" : "day";
            const auto& seasons = lists.find(key)->items();
            for (uint32_t s = 0; s < 4; s++)
                if (!read_list(seasons[s], gate.lists[night][s],
                               where + ".lists." + key + "[" + std::to_string(s) + "]", species, error))
                    return std::nullopt;
        }
        h.gates_.push_back(std::move(gate));
    }
    return h;
}

std::optional<HuntData> HuntData::load(std::string_view base, const SpeciesTable& species, std::string& error) {
    return load(base, data_file("remake/hunt.json"), species, error);
}

const Gate* HuntData::gate(std::string_view id) const {
    for (const Gate& g : gates_)
        if (g.id == id) return &g;
    return nullptr;
}

}  // namespace remake::core
