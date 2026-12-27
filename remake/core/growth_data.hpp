// The growth tables (docs/desenho-remake-ciclo-treino.md, "Como fica"): evolutions, facility kinds and rules, from the
// base layers remake-extract writes from the player's ROM, with the remake's evolution layer over them.
#pragma once

#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "species.hpp"

namespace remake::core {

// The game's 22 categories, in its order (docs/rom-facts.md, "Treino"): 11 affinity counters, 5 AP, 6 stats.
enum class Category : uint8_t {
    Virus, Vaccine, Data, Dragon, Beast, Aquatic, Bird, Machine, Holy, InsectPlant, Dark,
    Heat, Cold, Thunder, Light, Darkness,
    Hp, Tp, Attack, Defense, Wisdom, Speed
};
inline constexpr size_t kCategories = 22, kAffinities = 11;
inline bool is_affinity(Category c) { return c <= Category::Dark; }
inline bool is_ap(Category c) { return c >= Category::Heat && c <= Category::Darkness; }
std::optional<Category> category_from_id(std::string_view);  // "insect_plant", "hp"...
std::string_view category_id(Category);

struct StatRange {
    int32_t min = 0, max = 0;
};

struct Requirement {
    enum Kind { Affinity, Battles, WinRate, EggReturns, CareMistakesMax, CareMistakesMin, Stat } kind = Affinity;
    Category what = Category::Virus;  // Affinity: the counter; Stat: Hp..Speed
    int32_t value = 0;                // the minimum, or the maximum for CareMistakesMax
};

struct Evolution {
    std::string from, to;
    int64_t priority = 0;
    bool is_default = false;  // only at the deadline, when no other candidate is met
    std::vector<Requirement> requirements;
};

struct Gain {
    Category category = Category::Virus;
    int32_t amount = 0;
};
struct Outcome {
    uint32_t weight = 0;  // out of 100, rolled in order; past the sum the training fails
    std::vector<Gain> gains;
};
// Stress, Bond, Fatigue: the record's +0x1C, +0x20 and +0x48 (docs/rom-facts.md, "Saúde e estresse").
enum class EffectKind : uint8_t { Satiety, Hp, Battles, Stress, Bond, Fatigue };
inline constexpr size_t kEffectKinds = 6;
struct Effect {
    EffectKind kind = EffectKind::Satiety;
    int32_t amount = 0;
};
// An effect that acts every `every` ticks (2 minutes each) while the Digimon lives there: the original's list kind 6
// (docs/rom-facts.md, "Enfermaria").
struct TimedEffect {
    uint32_t every = 1;
    EffectKind kind = EffectKind::Hp;
    int32_t amount = 0;
};
struct FacilityKind {
    std::string id, name;
    uint32_t index = 0;  // the original's kind
    std::vector<Outcome> outcomes;
    std::vector<Effect> effects;
    std::vector<TimedEffect> timed;
    uint32_t capacity = 0;  // how many live in it, two a cell of the plot (0: the layer does not say, no limit)
    uint32_t likes = 0;     // bits of kFamilyIds: the families that like it
};

struct Modifier {
    int32_t summer = 0, winter = 0, level1 = 1, level2 = 1, jitter = 0;
};
struct Rank {
    uint32_t max_stage = 0, capacity = 0;
    uint32_t cells = 0;        // of the plot, the Waiting Room's among them (0: no limit)
    uint32_t cage_levels = 1;  // a cage's level stays below it
};
struct Rules {
    bool loaded = false;  // false with an empty base layer (no ROM yet)
    std::array<std::array<uint32_t, 7>, 25> stat_table{};  // rows of hp tp attack defense wisdom speed ap
    std::vector<Rank> ranks;                              // 10
    std::vector<uint32_t> extension_by_stage;             // 7: the deadline an extension sets, by the current stage
    std::array<Modifier, kCategories> by_category{};
    std::array<Modifier, kEffectKinds> by_effect{};
};

class GrowthData {
public:
    // The three base-layer texts ("" = an empty layer) and the remake's evolution layer, joined by (from, to): a
    // remake entry replaces the base one with the same pair, a new pair adds one. After the join every from/to is a
    // species of `species`, and the counts are checked (25 stat rows, 10 ranks, 7 extension entries, at most 3
    // outcomes whose weights sum to at most 100, unique facility ids). nullopt and `error` with the layer and the
    // path ("base evolutions: evolutions[3].to: unknown species ghostmon", "rules.stat_table: 25 rows") when
    // anything fails.
    static std::optional<GrowthData> load(std::string_view evolutions, std::string_view remake_evolutions,
                                          std::string_view facilities, std::string_view rules,
                                          const SpeciesTable& species, std::string& error);
    // The same with the compiled-in remake/data/remake/evolutions.json.
    static std::optional<GrowthData> load(std::string_view evolutions, std::string_view facilities,
                                          std::string_view rules, const SpeciesTable& species, std::string& error);

    std::vector<const Evolution*> candidates(std::string_view from) const;  // priority high to low, stable
    const FacilityKind* facility(std::string_view id) const;
    const std::vector<FacilityKind>& facilities() const { return facilities_; }
    // Level n of the species: rows n and min(n + 3, 24), less 10 (HP) or 1; the AP start at row max(n − 3, 0).
    // Affinities have no range (the whole int32). {0, 0} without rules.
    StatRange range(const Species&, Category) const;
    const Rules& rules() const { return rules_; }
    // The species the ranges of a Digimon come from: its own, else the first of its stage (as its care parameters).
    const Species* species_for(std::string_view id, uint32_t stage) const;
    const SpeciesTable& species() const { return species_; }

private:
    SpeciesTable species_;
    std::vector<Evolution> evolutions_;
    std::vector<FacilityKind> facilities_;
    std::map<std::string, size_t, std::less<>> facility_at_;
    Rules rules_;
};

}  // namespace remake::core
