#include "growth_data.hpp"

#include <algorithm>
#include <limits>

#include "data_files.hpp"
#include "json.hpp"
#include "schema.hpp"

namespace remake::core {

namespace {

constexpr std::array<std::string_view, kCategories> kCategoryIds = {
    "virus", "vaccine", "data", "dragon", "beast", "aquatic", "bird", "machine", "holy", "insect_plant", "dark",
    "heat",  "cold",    "thunder", "light", "darkness", "hp", "tp", "attack", "defense", "wisdom", "speed"};
constexpr std::array<std::string_view, kEffectKinds> kEffectIds = {"satiety", "hp",     "battles",
                                                                      "stress",  "bond",   "fatigue"};
constexpr std::array<std::string_view, 7> kStatColumns = {"hp", "tp", "attack", "defense", "wisdom", "speed", "ap"};
constexpr size_t kStatRows = 25, kRanks = 10, kExtensionEntries = 7, kMaxOutcomes = 3;

int32_t int_of(const json::Value& object, std::string_view key) { return int32_t(object.find(key)->as_int()); }

Requirement requirement_from(const json::Value& r) {
    Requirement out;
    const std::string& kind = r.find("kind")->as_string();
    if (kind == "affinity") {
        out.kind = Requirement::Affinity;
        out.what = *category_from_id(r.find("affinity")->as_string());
    } else if (kind == "battles") {
        out.kind = Requirement::Battles;
    } else if (kind == "win_rate") {
        out.kind = Requirement::WinRate;
    } else if (kind == "egg_returns") {
        out.kind = Requirement::EggReturns;
    } else if (kind == "care_mistakes") {
        out.kind = r.find("max") ? Requirement::CareMistakesMax : Requirement::CareMistakesMin;
    } else {  // "stat" (the schema allows nothing else)
        out.kind = Requirement::Stat;
        out.what = *category_from_id(r.find("stat")->as_string());
    }
    out.value = int_of(r, r.find("max") ? "max" : "min");
    return out;
}

Evolution evolution_from(const json::Value& e) {
    Evolution out;
    out.from = e.find("from")->as_string();
    out.to = e.find("to")->as_string();
    out.priority = e.find("priority")->as_int();
    out.is_default = e.find("default")->as_bool();
    for (const auto& r : e.find("requirements")->items()) out.requirements.push_back(requirement_from(r));
    return out;
}

Modifier modifier_from(const json::Value& m) {
    return {int_of(m, "summer"), int_of(m, "winter"), int_of(m, "level1"), int_of(m, "level2"), int_of(m, "jitter")};
}

// Adds one evolution layer over `joined`; checks its species. False with `error`.
bool add_evolutions(std::vector<Evolution>& joined, std::string_view text, const char* label,
                    const SpeciesTable& species, std::string& error) {
    if (text.empty()) return true;
    const auto layer = read_layer(text, "evolutions", label, error);
    if (!layer) return false;
    const auto& items = layer->find("evolutions")->items();
    for (size_t i = 0; i < items.size(); i++) {
        Evolution e = evolution_from(items[i]);
        for (const auto& [field, id] : {std::pair<const char*, const std::string&>{"from", e.from}, {"to", e.to}})
            if (!species.find(id)) {
                error = std::string(label) + ": evolutions[" + std::to_string(i) + "]." + field +
                        ": unknown species " + id;
                return false;
            }
        const auto same = std::find_if(joined.begin(), joined.end(),
                                       [&](const Evolution& j) { return j.from == e.from && j.to == e.to; });
        if (same != joined.end()) *same = std::move(e);
        else joined.push_back(std::move(e));
    }
    return true;
}

bool load_facilities(std::vector<FacilityKind>& out, std::string_view text, std::string& error) {
    if (text.empty()) return true;
    const auto layer = read_layer(text, "facilities", "facilities", error);
    if (!layer) return false;
    const auto& items = layer->find("facilities")->items();
    for (size_t i = 0; i < items.size(); i++) {
        const json::Value& f = items[i];
        const std::string where = "facilities: facilities[" + std::to_string(i) + "]";
        FacilityKind k;
        k.id = f.find("id")->as_string();
        k.name = f.find("name")->as_string();
        k.index = uint32_t(f.find("index")->as_int());
        if (const auto* c = f.find("capacity")) k.capacity = uint32_t(c->as_int());
        if (const auto* likes = f.find("likes"))
            for (const auto& family : likes->items())
                k.likes |= 1u << (std::find(kFamilyIds.begin(), kFamilyIds.end(), family.as_string()) - kFamilyIds.begin());
        if (std::any_of(out.begin(), out.end(), [&](const FacilityKind& o) { return o.id == k.id; })) {
            error = "facilities: duplicate id " + k.id;
            return false;
        }
        uint32_t total = 0;
        for (const auto& o : f.find("outcomes")->items()) {
            Outcome outcome;
            outcome.weight = uint32_t(o.find("weight")->as_int());
            total += outcome.weight;
            for (const auto& g : o.find("gains")->items())
                outcome.gains.push_back({*category_from_id(g.find("category")->as_string()), int_of(g, "amount")});
            k.outcomes.push_back(std::move(outcome));
        }
        if (k.outcomes.size() > kMaxOutcomes) {
            error = where + ".outcomes: at most 3";
            return false;
        }
        if (total > 100) {
            error = where + ".outcomes: weights sum to " + std::to_string(total) + ", past 100";
            return false;
        }
        for (const auto& e : f.find("effects")->items()) {
            const std::string& kind = e.find("kind")->as_string();
            const auto at = std::find(kEffectIds.begin(), kEffectIds.end(), kind);
            k.effects.push_back({EffectKind(at - kEffectIds.begin()), int_of(e, "amount")});
        }
        if (const auto* timed = f.find("timed"))
            for (const auto& e : timed->items()) {
                const auto at = std::find(kEffectIds.begin(), kEffectIds.end(), e.find("kind")->as_string());
                k.timed.push_back({uint32_t(e.find("every")->as_int()), EffectKind(at - kEffectIds.begin()),
                                   int_of(e, "amount")});
            }
        out.push_back(std::move(k));
    }
    return true;
}

bool load_rules(Rules& r, std::string_view text, std::string& error) {
    if (text.empty()) return true;
    const auto layer = read_layer(text, "rules", "rules", error);
    if (!layer) return false;
    const auto& table = layer->find("stat_table")->items();
    if (table.size() != kStatRows) {
        error = "rules.stat_table: 25 rows (" + std::to_string(table.size()) + ")";
        return false;
    }
    for (size_t row = 0; row < kStatRows; row++)
        for (size_t col = 0; col < kStatColumns.size(); col++)
            r.stat_table[row][col] = uint32_t(table[row].find(kStatColumns[col])->as_int());
    const auto& ranks = layer->find("ranks")->items();
    if (ranks.size() != kRanks) {
        error = "rules.ranks: 10 ranks (" + std::to_string(ranks.size()) + ")";
        return false;
    }
    for (const auto& rank : ranks) {
        Rank one{uint32_t(int_of(rank, "max_stage")), uint32_t(int_of(rank, "capacity"))};
        if (rank.find("cells")) one.cells = uint32_t(int_of(rank, "cells"));
        if (rank.find("cage_levels")) one.cage_levels = uint32_t(int_of(rank, "cage_levels"));
        r.ranks.push_back(one);
    }
    const auto& extension = layer->find("extension_by_stage")->items();
    if (extension.size() != kExtensionEntries) {
        error = "rules.extension_by_stage: 7 entries (" + std::to_string(extension.size()) + ")";
        return false;
    }
    for (const auto& d : extension) r.extension_by_stage.push_back(uint32_t(d.as_int()));
    const json::Value& modifiers = *layer->find("modifiers");
    for (size_t c = 0; c < kCategories; c++) r.by_category[c] = modifier_from(*modifiers.find(kCategoryIds[c]));
    for (size_t k = 0; k < kEffectKinds; k++)
        r.by_effect[k] = modifier_from(*modifiers.find("effect_" + std::string(kEffectIds[k])));
    r.loaded = true;
    return true;
}

}  // namespace

std::optional<Category> category_from_id(std::string_view id) {
    const auto at = std::find(kCategoryIds.begin(), kCategoryIds.end(), id);
    if (at == kCategoryIds.end()) return std::nullopt;
    return Category(at - kCategoryIds.begin());
}

std::string_view category_id(Category c) { return kCategoryIds[size_t(c)]; }

std::optional<GrowthData> GrowthData::load(std::string_view evolutions, std::string_view remake_evolutions,
                                           std::string_view facilities, std::string_view rules,
                                           const SpeciesTable& species, std::string& error) {
    GrowthData g;
    g.species_ = species;
    if (!add_evolutions(g.evolutions_, evolutions, "base evolutions", species, error) ||
        !add_evolutions(g.evolutions_, remake_evolutions, "remake evolutions", species, error) ||
        !load_facilities(g.facilities_, facilities, error) || !load_rules(g.rules_, rules, error))
        return std::nullopt;
    for (size_t i = 0; i < g.facilities_.size(); i++) g.facility_at_[g.facilities_[i].id] = i;
    return g;
}

std::optional<GrowthData> GrowthData::load(std::string_view evolutions, std::string_view facilities,
                                           std::string_view rules, const SpeciesTable& species, std::string& error) {
    return load(evolutions, data_file("remake/evolutions.json"), facilities, rules, species, error);
}

std::vector<const Evolution*> GrowthData::candidates(std::string_view from) const {
    std::vector<const Evolution*> out;
    for (const Evolution& e : evolutions_)
        if (e.from == from) out.push_back(&e);
    std::stable_sort(out.begin(), out.end(),
                     [](const Evolution* a, const Evolution* b) { return a->priority > b->priority; });
    return out;
}

const FacilityKind* GrowthData::facility(std::string_view id) const {
    const auto it = facility_at_.find(id);
    return it != facility_at_.end() ? &facilities_[it->second] : nullptr;
}

const Species* GrowthData::species_for(std::string_view id, uint32_t stage) const {
    if (const Species* s = species_.find(id)) return s;
    return species_.first_of_stage(stage);
}

StatRange GrowthData::range(const Species& s, Category c) const {
    if (is_affinity(c)) return {std::numeric_limits<int32_t>::min(), std::numeric_limits<int32_t>::max()};
    if (!rules_.loaded) return {};
    // stat_levels: hp tp attack defense wisdom speed heat cold thunder light darkness; Category: ... Heat..Darkness,
    // Hp..Speed, both in the same order inside each group
    const bool ap = is_ap(c);
    const size_t level_at = ap ? 6 + (size_t(c) - size_t(Category::Heat)) : size_t(c) - size_t(Category::Hp);
    const size_t column = ap ? 6 : level_at;
    const uint32_t n = std::min<uint32_t>(s.stat_levels[level_at], uint32_t(kStatRows - 1));
    const uint32_t low = ap ? (n >= 3 ? n - 3 : 0) : n;
    const uint32_t high = std::min<uint32_t>(n + 3, uint32_t(kStatRows - 1));
    const int32_t less = c == Category::Hp ? 10 : 1;
    return {int32_t(rules_.stat_table[low][column]), int32_t(rules_.stat_table[high][column]) - less};
}

}  // namespace remake::core
