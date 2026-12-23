#include "species.hpp"

#include "data_files.hpp"
#include "json.hpp"
#include "schema.hpp"

namespace remake::core {

std::string species_id(std::string_view name) {
    std::string id;
    for (const char c : name) {
        const char lower = c >= 'A' && c <= 'Z' ? char(c - 'A' + 'a') : c;
        id.push_back((lower >= 'a' && lower <= 'z') || (lower >= '0' && lower <= '9') || lower == '_' ? lower : '_');
    }
    return id;
}

std::vector<std::string> base_ids(const std::vector<std::pair<std::string, uint32_t>>& names_and_indexes) {
    std::map<std::string, int> count;
    for (const auto& [name, index] : names_and_indexes) count[name]++;
    std::vector<std::string> ids;
    for (const auto& [name, index] : names_and_indexes)
        ids.push_back(count[name] > 1 ? species_id(name) + "_" + std::to_string(index) : species_id(name));
    return ids;
}

namespace {

// Parses and validates one layer; nullopt with "<label>: ..." in `error`.
std::optional<json::Value> read_layer(std::string_view text, const char* schema_name, const char* label,
                                      std::string& error) {
    json::ParseError parse_error;
    const auto value = json::parse(text, &parse_error);
    if (!value) {
        error = std::string(label) + ": line " + std::to_string(parse_error.line) + " column " +
                std::to_string(parse_error.column) + ": " + parse_error.message;
        return std::nullopt;
    }
    std::string schema_error;
    const auto schema = Schema::builtin(schema_name, schema_error);
    if (!schema) {
        error = std::string(label) + ": " + schema_error;
        return std::nullopt;
    }
    const auto errors = schema->validate(*value);
    if (!errors.empty()) {
        error = std::string(label) + ": " + describe(errors);
        return std::nullopt;
    }
    return value;
}

// A partly filled species: what one layer's entry brings.
struct Entry {
    std::string id;
    std::optional<uint32_t> index;
    std::optional<std::string> name, sprite_base;
    std::optional<uint32_t> stage, max_satiety;
};

Entry entry_from(const json::Value& e) {
    Entry out;
    out.id = e.find("id")->as_string();
    if (const auto* v = e.find("index")) out.index = uint32_t(v->as_int());
    if (const auto* v = e.find("name")) out.name = v->as_string();
    if (const auto* v = e.find("sprite_base")) out.sprite_base = v->as_string();
    if (const auto* v = e.find("stage")) out.stage = uint32_t(v->as_int());
    if (const auto* care = e.find("care"))
        if (const auto* v = care->find("max_satiety")) out.max_satiety = uint32_t(v->as_int());
    return out;
}

void merge(Entry& into, const Entry& over) {
    if (over.index) into.index = over.index;
    if (over.name) into.name = over.name;
    if (over.sprite_base) into.sprite_base = over.sprite_base;
    if (over.stage) into.stage = over.stage;
    if (over.max_satiety) into.max_satiety = over.max_satiety;
}

}  // namespace

std::optional<SpeciesTable> SpeciesTable::load(std::string_view base, std::string_view remake, std::string_view data,
                                               std::string& error) {
    std::vector<Entry> joined;
    std::map<std::string, size_t, std::less<>> at;
    const auto add_layer = [&](std::string_view text, const char* label) {
        if (text.empty()) return true;  // an empty layer (no ROM yet)
        const auto layer = read_layer(text, "species", label, error);
        if (!layer) return false;
        std::map<std::string, bool, std::less<>> seen;
        for (const auto& e : layer->find("species")->items()) {
            Entry entry = entry_from(e);
            if (seen[entry.id]) {
                error = std::string(label) + ": duplicate id " + entry.id;
                return false;
            }
            seen[entry.id] = true;
            if (const auto it = at.find(entry.id); it != at.end()) {
                merge(joined[it->second], entry);
            } else {
                at[entry.id] = joined.size();
                joined.push_back(std::move(entry));
            }
        }
        return true;
    };
    if (!add_layer(base, "base") || !add_layer(remake, "remake")) return std::nullopt;
    const auto data_layer = read_layer(data, "data", "data", error);
    if (!data_layer) return std::nullopt;

    SpeciesTable t;
    t.data_version_ = data_layer->find("data_version")->as_int();
    for (const Entry& e : joined) {
        const char* missing = !e.name ? "name" : !e.sprite_base ? "sprite_base" : !e.stage ? "stage"
                                                                              : !e.max_satiety ? "care.max_satiety"
                                                                                               : nullptr;
        if (missing) {
            error = "joined: " + e.id + " lacks " + missing;
            return std::nullopt;
        }
        Species s;
        s.id = e.id;
        s.index = e.index;
        s.name = *e.name;
        s.sprite_base = *e.sprite_base;
        s.stage = *e.stage;
        s.care.max_satiety = *e.max_satiety;
        t.by_id_[s.id] = t.species_.size();
        t.species_.push_back(std::move(s));
    }
    for (const auto& a : data_layer->find("aliases")->items()) {
        const std::string& from = a.find("from")->as_string();
        const std::string& to = a.find("to")->as_string();
        if (t.by_id_.count(from)) {
            error = "data: the alias from " + from + " would hide that species";
            return std::nullopt;
        }
        t.aliases_[from] = to;
    }
    for (const auto& [from, to] : t.aliases_) {
        if (t.aliases_.count(to)) {
            error = "data: the alias " + from + " -> " + to + " leads to another alias";
            return std::nullopt;
        }
        if (!t.by_id_.count(to)) {
            error = "data: the alias " + from + " -> " + to + " names no species";
            return std::nullopt;
        }
    }
    return t;
}

std::optional<SpeciesTable> SpeciesTable::load(std::string_view base, std::string& error) {
    return load(base, data_file("remake/species.json"), data_file("remake/data.json"), error);
}

std::string SpeciesTable::resolve(std::string_view id) const {
    const auto it = aliases_.find(id);
    return it != aliases_.end() ? it->second : std::string(id);
}

const Species* SpeciesTable::find(std::string_view id) const {
    const auto it = by_id_.find(resolve(id));
    return it != by_id_.end() ? &species_[it->second] : nullptr;
}

const Species* SpeciesTable::first_of_stage(uint32_t stage) const {
    for (const Species& s : species_)
        if (s.stage == stage) return &s;
    return nullptr;
}

}  // namespace remake::core
