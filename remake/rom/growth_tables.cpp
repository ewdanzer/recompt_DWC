#include "growth_tables.hpp"

#include <algorithm>
#include <bit>
#include <map>
#include <stdexcept>

#include "arm9_image.hpp"
#include "game_text.hpp"
#include "json.hpp"
#include "species.hpp"

namespace remake::rom {

namespace {

namespace json = remake::core::json;

// docs/rom-facts.md, "Evolução" and "Treino"
constexpr uint32_t kEvolutionTable = 0x020E0620;  // 179 entries of 12 bytes, species 8..186; zero in the image
constexpr uint32_t kEvolutionFirst = 8, kEvolutionCount = 179;
constexpr uint32_t kEvolutionPool = 0x02099AC0;  // __sinit_02098f88's literal pool: (source, entry) pairs
constexpr uint32_t kCandidateSize = 60;
constexpr uint32_t kMaxCandidates = 8;
// The candidate's 11 minimums in its own order (Vaccine, Data, Virus, Dragon, Beast, Aquatic, Bird, InsectPlant,
// Holy, Dark, Machine), as positions of the record's (category) order.
constexpr std::array<uint32_t, 11> kCandidateToCategory = {1, 2, 0, 3, 4, 5, 6, 9, 8, 10, 7};

constexpr uint32_t kFacilityTable = 0x020C9888;  // 4 pointers a kind: three outcomes and the effect list
constexpr uint32_t kFacilityKinds = 37;
constexpr uint32_t kFacilityRecords = 0x020C92C0, kFacilityRecordSize = 0x28;  // +0 size, +0x14 likes, +0x20 name
constexpr uint32_t kFacilityShapes = 0x0209FEA4, kFacilitySizes = 16;  // a byte a size: a bit a cell
constexpr int32_t kMaxListSize = 16;

constexpr uint32_t kStatTable = 0x020CA60C;  // 25 rows of 8 u16: hp tp attack defense wisdom speed ap, unknown
constexpr uint32_t kRankTable = 0x020E3230, kRankStride = 0x24;
// What ov018:0x0211B77C and ov018:0x0211C0EC read (pointers at ov018:0x0211C43C..0x0211C44C): 28 int32 each.
constexpr std::array<uint32_t, 5> kModifierTables = {0x020A0DB8, 0x020A0C68, 0x020A0CD8, 0x020A0D48, 0x020A0BF8};

constexpr const char* kCategoryNames[22] = {
    "virus", "vaccine", "data", "dragon", "beast", "aquatic", "bird", "machine", "holy", "insect_plant", "dark",
    "heat",  "cold",    "thunder", "light", "darkness", "hp", "tp", "attack", "defense", "wisdom", "speed"};
constexpr const char* kStatNames[7] = {"hp", "tp", "attack", "defense", "wisdom", "speed", "ap"};

const char* effect_name(uint32_t kind) {
    switch (kind) {
        case 0: return "satiety";
        case 1: return "hp";
        case 2: return "stress";   // the record's +0x1C
        case 3: return "bond";     // +0x20 (ov018:0x0211DF98)
        case 4: return "battles";
        case 5: return "fatigue";  // +0x48
        default: return nullptr;
    }
}

std::vector<std::string> ids_of(const std::vector<SpeciesEntry>& species) {
    std::vector<std::pair<std::string, uint32_t>> names;
    for (const auto& e : species) names.emplace_back(e.name, e.index);
    return core::base_ids(names);
}

json::Value requirement(const char* kind) {
    json::Value r = json::Value::object();
    r.set("kind", kind);
    return r;
}

json::Value layer(const char* format_key, int64_t format) {
    json::Value v = json::Value::object();
    v.set("layer", "base");
    v.set(format_key, format);
    v.set("extractor", int64_t(kBaseLayerExtractor));
    return v;
}

}  // namespace

std::vector<Candidate> read_evolutions(const ntr::Rom& rom) {
    const Arm9Image image(rom.load_arm9());
    std::map<uint32_t, uint32_t> source_of;  // species -> the 12 bytes __sinit_02098f88 copies into its entry
    for (uint32_t k = 0; k < kEvolutionCount; k++) {
        const uint32_t source = image.u32(kEvolutionPool + 8 * k), entry = image.u32(kEvolutionPool + 8 * k + 4);
        if (entry < kEvolutionTable || (entry - kEvolutionTable) % 12 != 0 ||
            (entry - kEvolutionTable) / 12 >= kEvolutionCount || !image.contains(source, 12))
            throw std::runtime_error("evolutions: the sinit's pairs are not where they should be");
        source_of[kEvolutionFirst + (entry - kEvolutionTable) / 12] = source;
    }
    if (source_of.size() != kEvolutionCount) throw std::runtime_error("evolutions: an entry is filled twice");
    std::vector<Candidate> out;
    for (const auto& [from, source] : source_of) {
        const uint32_t count = image.u32(source), list = image.u32(source + 4);
        if (count == 0) continue;
        if (count > kMaxCandidates || !image.contains(list, count * kCandidateSize))
            throw std::runtime_error("evolutions: species " + std::to_string(from) + " has a bad candidate list");
        for (uint32_t k = 0; k < count; k++) {
            const uint32_t c = list + k * kCandidateSize;
            Candidate e;
            e.from = from;
            e.to = image.u32(c);
            const uint16_t type = image.u16(c + 0x04);
            if (type > 1) throw std::runtime_error("evolutions: unknown candidate type");
            e.is_default = type == 1;
            for (uint32_t i = 0; i < 11; i++) e.affinity_min[kCandidateToCategory[i]] = image.u16(c + 0x06 + 2 * i);
            for (uint32_t i = 0; i < 11; i++)
                if (image.u16(c + 0x1C + 2 * i) != 0)  // stat minimums in %: no candidate of the game uses them
                    throw std::runtime_error("evolutions: a candidate asks for a stat in percent");
            e.battles = image.u16(c + 0x32);
            e.win_rate = image.u16(c + 0x34);
            e.generation = image.u16(c + 0x36);
            e.care_mistakes = image.u16(c + 0x38);
            out.push_back(e);
        }
    }
    return out;
}

std::vector<FacilityKind> read_facilities(const ntr::Rom& rom) {
    const Arm9Image image(rom.load_arm9());
    const std::vector<std::string> text = read_game_text(rom, "ui/txt/txt_list_txt.dat");
    std::vector<FacilityKind> out;
    for (uint32_t index = 0; index < kFacilityKinds; index++) {
        const uint32_t group = kFacilityTable + 16 * index;
        FacilityKind kind;
        kind.index = index;
        const uint32_t record = kFacilityRecords + kFacilityRecordSize * index;
        const uint32_t size = image.u32(record), name = image.u32(record + 0x20);
        if (size >= kFacilitySizes || name >= text.size())
            throw std::runtime_error("facilities: a bad record of kind " + std::to_string(index));
        kind.name = text[name];
        kind.capacity = 2 * uint32_t(std::popcount(image.u32(kFacilityShapes + (size & ~3u)) >> 8 * (size & 3) & 0xFF));
        kind.likes = image.u32(record + 0x14);
        for (uint32_t j = 0; j < 3; j++) {
            const uint32_t list = image.u32(group + 4 * j);
            if (list == 0) continue;
            const int32_t weight = image.s32(list), pairs = image.s32(list + 4);
            if (weight < 0 || weight > 100 || pairs < 0 || pairs > kMaxListSize)
                throw std::runtime_error("facilities: a bad outcome in kind " + std::to_string(index));
            if (weight == 0) continue;
            Outcome o;
            o.weight = uint32_t(weight);
            for (int32_t i = 0; i < pairs; i++) {
                const uint32_t category = image.u32(list + 8 + 8 * uint32_t(i));
                if (category >= 22) throw std::runtime_error("facilities: unknown category");
                o.gains.push_back({category, image.s32(list + 12 + 8 * uint32_t(i))});
            }
            kind.outcomes.push_back(std::move(o));
        }
        uint32_t total = 0;
        for (const auto& o : kind.outcomes) total += o.weight;
        if (total > 100) throw std::runtime_error("facilities: weights past 100 in kind " + std::to_string(index));
        if (const uint32_t list = image.u32(group + 12); list != 0) {
            const int32_t count = image.s32(list);
            if (count < 0 || count > kMaxListSize) throw std::runtime_error("facilities: a bad effect list");
            uint32_t word = 1;
            for (int32_t i = 0; i < count; i++) {
                const uint32_t effect = image.u32(list + 4 * word);
                if (effect > 6) throw std::runtime_error("facilities: unknown effect");
                // ov018:0x0211C0EC takes 4 words for kind 6 (a timed effect, registered when the Digimon's object is
                // built), 2 for the rest
                if (effect == 6) {
                    const uint32_t every = image.u32(list + 4 * word + 4), timed = image.u32(list + 4 * word + 8);
                    if (every == 0 || every > 1440 || timed > 5) throw std::runtime_error("facilities: a bad timed effect");
                    if (effect_name(timed)) kind.timed.push_back({every, timed, image.s32(list + 4 * word + 12)});
                } else if (effect_name(effect)) {
                    kind.effects.push_back({effect, image.s32(list + 4 * word + 4)});
                }
                word += effect == 6 ? 4 : 2;
            }
        }
        out.push_back(std::move(kind));
    }
    return out;
}

Rules read_rules(const ntr::Rom& rom, const std::vector<SpeciesEntry>& species) {
    const Arm9Image image(rom.load_arm9());
    Rules r;
    for (uint32_t row = 0; row < r.stat_table.size(); row++)
        for (uint32_t col = 0; col < 7; col++) r.stat_table[row][col] = image.u16(kStatTable + 16 * row + 2 * col);
    for (uint32_t rank = 0; rank < r.ranks.size(); rank++) {
        const uint32_t at = kRankTable + kRankStride * rank;
        r.ranks[rank] = {image.u32(at + 0x1C), image.u32(at + 0x0C), image.u32(at + 0x10), image.u32(at + 0x14)};
    }
    // As __sinit_ov018_0212f7d4 fills ov018:0x0212FEDC: stage 0 takes species 0's deadline, stages 1..5 the deadline
    // of the first species of the next stage (20, 34, 72, 136 and 187 in this ROM), stage 6 is left at 0.
    if (species.empty()) throw std::runtime_error("rules: no species");
    r.extension_by_stage[0] = species[0].deadline;
    for (uint32_t stage = 1; stage <= 5; stage++) {
        const auto next = std::find_if(species.begin(), species.end(),
                                       [&](const SpeciesEntry& e) { return e.stage == stage + 1; });
        if (next == species.end()) throw std::runtime_error("rules: no species of stage " + std::to_string(stage + 1));
        r.extension_by_stage[stage] = next->deadline;
    }
    for (uint32_t col = 0; col < kModifierTables.size(); col++)
        for (uint32_t row = 0; row < r.modifiers.size(); row++)
            r.modifiers[row][col] = image.s32(kModifierTables[col] + 4 * row);
    return r;
}

std::string evolutions_layer_json(const std::vector<Candidate>& candidates, const std::vector<SpeciesEntry>& species) {
    const std::vector<std::string> ids = ids_of(species);
    auto id = [&](uint32_t index) -> const std::string& {
        if (index >= ids.size()) throw std::runtime_error("evolutions: species " + std::to_string(index) + " unknown");
        return ids[index];
    };
    std::map<uint32_t, uint32_t> count;
    for (const auto& c : candidates) count[c.from]++;
    std::map<uint32_t, uint32_t> seen;
    json::Value list = json::Value::array();
    for (const auto& c : candidates) {
        const uint32_t k = seen[c.from]++;
        json::Value requirements = json::Value::array();
        // The game checks a default candidate's generation and care-mistake floor only (ov018:0x0211A288).
        if (!c.is_default) {
            for (uint32_t i = 0; i < 11; i++)
                if (c.affinity_min[i] != 0) {
                    json::Value r = requirement("affinity");
                    r.set("affinity", kCategoryNames[i]);
                    r.set("min", int64_t(c.affinity_min[i]));
                    requirements.push(r);
                }
            if (c.battles) {
                json::Value r = requirement("battles");
                r.set("min", int64_t(c.battles));
                requirements.push(r);
            }
            if (c.win_rate) {
                json::Value r = requirement("win_rate");
                r.set("min", int64_t(c.win_rate));
                requirements.push(r);
            }
        }
        if (c.generation) {
            json::Value r = requirement("egg_returns");
            r.set("min", int64_t(c.generation));
            requirements.push(r);
        }
        if (c.care_mistakes) {
            json::Value r = requirement("care_mistakes");
            r.set(c.is_default ? "min" : "max", int64_t(c.care_mistakes));
            requirements.push(r);
        }
        json::Value e = json::Value::object();
        e.set("from", id(c.from));
        e.set("to", id(c.to));
        e.set("priority", int64_t(count[c.from] - k) * 10);
        e.set("default", c.is_default);
        e.set("requirements", requirements);
        list.push(e);
    }
    json::Value v = layer("format", 2);
    v.set("evolutions", list);
    return json::write(v);
}

std::string facilities_layer_json(const std::vector<FacilityKind>& kinds) {
    std::vector<std::pair<std::string, uint32_t>> names;
    for (const auto& k : kinds) names.emplace_back(k.name, k.index);
    const std::vector<std::string> ids = core::base_ids(names);
    json::Value list = json::Value::array();
    for (size_t i = 0; i < kinds.size(); i++) {
        const FacilityKind& k = kinds[i];
        json::Value outcomes = json::Value::array();
        for (const auto& o : k.outcomes) {
            json::Value gains = json::Value::array();
            for (const auto& g : o.gains) {
                json::Value v = json::Value::object();
                v.set("category", kCategoryNames[g.category]);
                v.set("amount", int64_t(g.amount));
                gains.push(v);
            }
            json::Value v = json::Value::object();
            v.set("weight", int64_t(o.weight));
            v.set("gains", gains);
            outcomes.push(v);
        }
        json::Value effects = json::Value::array();
        for (const auto& e : k.effects) {
            json::Value v = json::Value::object();
            v.set("kind", effect_name(e.kind));
            v.set("amount", int64_t(e.amount));
            effects.push(v);
        }
        json::Value f = json::Value::object();
        f.set("id", ids[i]);
        f.set("index", int64_t(k.index));
        f.set("name", k.name);
        f.set("capacity", int64_t(k.capacity));
        json::Value likes = json::Value::array();
        for (size_t bit = 0; bit < core::kFamilyIds.size(); bit++)
            if (k.likes >> bit & 1) likes.push(std::string(core::kFamilyIds[bit]));
        f.set("likes", likes);
        f.set("outcomes", outcomes);
        f.set("effects", effects);
        if (!k.timed.empty()) {
            json::Value timed = json::Value::array();
            for (const auto& e : k.timed) {
                json::Value v = json::Value::object();
                v.set("every", int64_t(e.every));
                v.set("kind", effect_name(e.kind));
                v.set("amount", int64_t(e.amount));
                timed.push(v);
            }
            f.set("timed", timed);
        }
        list.push(f);
    }
    json::Value v = layer("format", 1);
    v.set("facilities", list);
    return json::write(v);
}

std::string rules_layer_json(const Rules& r) {
    json::Value table = json::Value::array();
    for (const auto& row : r.stat_table) {
        json::Value v = json::Value::object();
        for (size_t col = 0; col < row.size(); col++) v.set(kStatNames[col], int64_t(row[col]));
        table.push(v);
    }
    json::Value ranks = json::Value::array();
    for (const auto& [stage, capacity, cells, cage_levels] : r.ranks) {
        json::Value v = json::Value::object();
        v.set("max_stage", int64_t(stage));
        v.set("capacity", int64_t(capacity));
        v.set("cells", int64_t(cells));
        v.set("cage_levels", int64_t(cage_levels));
        ranks.push(v);
    }
    json::Value extension = json::Value::array();
    for (uint32_t d : r.extension_by_stage) extension.push(int64_t(d));
    json::Value modifiers = json::Value::object();
    auto modifier = [&](const std::string& name, size_t row) {
        static const char* const kColumns[] = {"summer", "winter", "level1", "level2", "jitter"};
        json::Value v = json::Value::object();
        for (size_t col = 0; col < 5; col++) v.set(kColumns[col], int64_t(r.modifiers[row][col]));
        modifiers.set(name, v);
    };
    for (size_t row = 0; row < 22; row++) modifier(kCategoryNames[row], row);
    for (uint32_t kind : {0u, 1u, 2u, 3u, 4u, 5u}) modifier(std::string("effect_") + effect_name(kind), 22 + kind);
    json::Value v = layer("format", 1);
    v.set("stat_table", table);
    v.set("ranks", ranks);
    v.set("extension_by_stage", extension);
    v.set("modifiers", modifiers);
    return json::write(v);
}

}  // namespace remake::rom
