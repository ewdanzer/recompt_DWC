#include "training.hpp"

#include <algorithm>
#include <functional>
#include <limits>

#include "rng.hpp"
#include "personality.hpp"

namespace remake::core {

namespace {

constexpr int32_t kAffinityLimit = 1000000;  // the save's bound (farm.schema.json)
constexpr uint32_t kFatigueMax = 100, kStressMax = 100, kBondMax = 100;
constexpr uint32_t kHungryFatigue = 3;  // trained with satiety 0
constexpr uint64_t kMaxPreviewCases = 2000000;

// A draw of 0..n-1 for one variation: the generator in train, every value in turn in preview.
using Draw = std::function<uint32_t(uint32_t n)>;

int32_t season_and_level(int32_t amount, uint32_t season, uint32_t level, const Modifier& m, bool zero_is_loss) {
    if (season == 1) {
        amount += m.summer;
        if (zero_is_loss && amount == 0) amount = -1;
    } else if (season == 3) {
        amount += m.winter;
    }
    if (level == 1) amount *= m.level1;
    else if (level == 2) amount *= m.level2;
    return amount;
}

int32_t draw_for(const Modifier& m, const Draw& draw) { return m.jitter > 0 ? int32_t(draw(uint32_t(2 * m.jitter))) : 0; }

// Moves `value` by `amount` toward a bound and not past it; a value already past the bound on that side stays.
int64_t bounded(int64_t value, int32_t amount, int64_t low, int64_t high) {
    if (amount > 0) return value >= high ? value : std::min<int64_t>(value + amount, high);
    if (amount < 0) return value <= low ? value : std::max<int64_t>(value + amount, low);
    return value;
}

int32_t hp_in_tens(int32_t amount) { return (amount + (amount < 0 ? -5 : 5)) / 10 * 10; }  // ov018:0x0211B77C

// Applies one gain to the Digimon and returns what changed.
int32_t apply_gain(Digimon& d, Category c, int32_t amount, const GrowthData& growth, const Species* species) {
    if (is_affinity(c)) {
        int32_t& v = d.affinity[size_t(c)];
        const int32_t before = v;
        v = int32_t(std::clamp<int64_t>(int64_t(v) + amount, -kAffinityLimit, kAffinityLimit));
        return v - before;
    }
    const StatRange range = species && growth.rules().loaded
                                ? growth.range(*species, c)
                                : StatRange{0, std::numeric_limits<int32_t>::max()};
    if (is_ap(c)) {
        int32_t& v = c == Category::Heat      ? d.heat
                     : c == Category::Cold    ? d.cold
                     : c == Category::Thunder ? d.thunder
                     : c == Category::Light   ? d.light
                                              : d.darkness;
        const int32_t before = v;
        v = int32_t(bounded(v, amount, range.min, range.max));
        return v - before;
    }
    uint32_t& v = c == Category::Hp       ? d.max_hp
                  : c == Category::Tp      ? d.max_tp
                  : c == Category::Attack  ? d.attack
                  : c == Category::Defense ? d.defense
                  : c == Category::Wisdom  ? d.wisdom
                                           : d.speed;
    const uint32_t before = v;
    v = uint32_t(bounded(v, c == Category::Hp ? hp_in_tens(amount) : amount, std::max(range.min, 0), range.max));
    if (c == Category::Hp) d.hp = std::min(d.hp, d.max_hp);
    if (c == Category::Tp) d.tp = std::min(d.tp, d.max_tp);
    return int32_t(int64_t(v) - int64_t(before));
}

// The outcome's gains, then the effects, then the hungry fatigue: what one session does once the roll is known.
void apply_outcome(Digimon& d, const FacilityKind& kind, size_t outcome, uint32_t season, uint32_t level,
                   const GrowthData& growth, const Draw& draw, Event& e) {
    const Species* species = growth.species_for(d.species, d.stage);
    const bool hungry = d.satiety == 0;
    for (const Gain& g : kind.outcomes[outcome].gains) {
        const Modifier& m = growth.rules().by_category[size_t(g.category)];
        const int32_t amount = modified_amount(g.amount, season, level, draw_for(m, draw), m);
        e.gains.push_back({g.category, apply_gain(d, g.category, amount, growth, species)});
    }
    for (const Effect& x : kind.effects) {
        const Modifier& m = growth.rules().by_effect[size_t(x.kind)];
        const int32_t amount = modified_effect(x.amount, season, level, draw_for(m, draw), m);
        e.effects.push_back({x.kind, apply_effect(d, x.kind, amount)});
    }
    if (hungry) e.effects.push_back({EffectKind::Fatigue, apply_effect(d, EffectKind::Fatigue, kHungryFatigue)});
}

struct Checked {
    Refusal refusal = Refusal::None;
    const FacilityKind* kind = nullptr;
    uint32_t level = 0;
};

Checked check(const Farm& farm, uint32_t index, std::string_view facility, const GrowthData& growth) {
    if (index >= farm.digimon.size()) return {Refusal::NoSuchDigimon};
    const auto cage = std::find_if(farm.facilities.begin(), farm.facilities.end(),
                                   [&](const Facility& f) { return f.placed && f.id == facility; });
    if (cage == farm.facilities.end()) return {Refusal::NoSuchFacility};
    const Digimon& d = farm.digimon[index];
    if (d.stage == 0) return {Refusal::IsEgg};
    if (d.injured || d.sick || d.near_death) return {Refusal::Unwell};
    if (d.resting) return {Refusal::Resting};  // in the infirmary (task 13 of the battle plan)
    if (d.hp <= d.max_hp / 10) return {Refusal::TooWeak};  // ov018:0x02120E80
    const FacilityKind* kind = growth.facility(facility);
    if (!kind || kind->outcomes.empty()) return {Refusal::NoTraining};
    return {Refusal::None, kind, cage->level};
}

}  // namespace

int32_t modified_amount(int32_t amount, uint32_t season, uint32_t level, int32_t jitter_draw, const Modifier& m) {
    amount = season_and_level(amount, season, level, m, true);
    const int32_t variation = m.jitter > 0 ? jitter_draw - m.jitter : 0;
    if (variation != 0 && amount + variation != 0) amount += variation;
    return amount;
}

int32_t modified_effect(int32_t amount, uint32_t season, uint32_t level, int32_t jitter_draw, const Modifier& m) {
    amount = season_and_level(amount, season, level, m, false);
    return amount + (m.jitter > 0 ? jitter_draw - m.jitter : 0);
}

int32_t apply_effect(Digimon& d, EffectKind kind, int32_t amount) {
    auto move = [](uint32_t& v, int32_t a, int64_t low, int64_t high) {
        const uint32_t before = v;
        v = uint32_t(std::clamp<int64_t>(int64_t(v) + a, low, high));
        return int32_t(int64_t(v) - int64_t(before));
    };
    switch (kind) {
        case EffectKind::Satiety: return move(d.satiety, amount, 0, d.care.max_satiety);
        case EffectKind::Hp: return move(d.hp, amount, 1, std::max<uint32_t>(d.max_hp, 1));
        case EffectKind::Battles: return move(d.battles, amount, 0, std::numeric_limits<int32_t>::max());
        case EffectKind::Stress: return move(d.stress, amount, 0, kStressMax);
        case EffectKind::Bond: return move(d.bond, amount, 0, kBondMax);
        case EffectKind::Fatigue: return move(d.fatigue, amount, 0, kFatigueMax);
    }
    return 0;
}

Refusal training_refusal(const Farm& farm, uint32_t index, std::string_view facility, const GrowthData& growth) {
    return check(farm, index, facility, growth).refusal;
}

CommandResult Farm::train(uint32_t index, std::string_view facility, const GrowthData& growth) {
    const Checked c = check(*this, index, facility, growth);
    if (c.refusal != Refusal::None) return {c.refusal, {}};
    if (digimon[index].fatigue >= kTiredFrom) grow_fierce(digimon[index], kFierceTired);
    Rng rng{this->rng};
    const uint32_t roll = rng.below(100);
    int32_t outcome = -1;
    uint32_t total = 0;
    for (size_t k = 0; k < c.kind->outcomes.size(); k++) {
        total += c.kind->outcomes[k].weight;
        if (roll < total) {
            outcome = int32_t(k);
            break;
        }
    }
    Event e{EventKind::Trained, int32_t(index), clock.minutes};
    e.outcome = outcome;
    if (outcome >= 0)
        apply_outcome(digimon[index], *c.kind, size_t(outcome), season(clock), c.level, growth,
                      [&](uint32_t n) { return rng.below(n); }, e);
    return {Refusal::None, {e}};
}

TrainingPreview preview(const Farm& farm, uint32_t index, std::string_view facility, const GrowthData& growth) {
    TrainingPreview p;
    const Checked c = check(farm, index, facility, growth);
    p.refusal = c.refusal;
    if (c.refusal != Refusal::None) return p;
    const uint32_t s = season(farm.clock);
    uint32_t total = 0;
    bool any_effect = false;
    for (size_t k = 0; k < c.kind->outcomes.size(); k++) {
        total += c.kind->outcomes[k].weight;
        OutcomePreview o;
        o.weight = c.kind->outcomes[k].weight;
        // The sizes of the draws this outcome makes, in order (they do not depend on the values drawn).
        std::vector<uint32_t> sizes;
        {
            Digimon d = farm.digimon[index];
            Event e{EventKind::Trained, int32_t(index), 0};
            apply_outcome(d, *c.kind, k, s, c.level, growth, [&](uint32_t n) { sizes.push_back(n); return 0u; }, e);
        }
        uint64_t cases = 1;
        for (uint32_t n : sizes) cases = std::min<uint64_t>(cases * n, kMaxPreviewCases + 1);
        // Every combination of draws when there are not too many; past that, each draw at its ends and middle.
        std::vector<uint32_t> at(sizes.size(), 0);
        const bool all = cases <= kMaxPreviewCases;
        std::vector<std::vector<uint32_t>> choices(sizes.size());
        for (size_t i = 0; i < sizes.size(); i++) {
            if (all) for (uint32_t v = 0; v < sizes[i]; v++) choices[i].push_back(v);
            else choices[i] = {0, sizes[i] / 2, sizes[i] - 1};
        }
        bool first = true;
        for (;;) {
            Digimon d = farm.digimon[index];
            Event e{EventKind::Trained, int32_t(index), 0};
            size_t next = 0;
            apply_outcome(d, *c.kind, k, s, c.level, growth,
                          [&](uint32_t) { const uint32_t v = choices[next][at[next]]; next++; return v; }, e);
            if (first) {
                for (const AppliedGain& g : e.gains) o.gains.push_back({g.category, g.amount, g.amount});
                if (!any_effect)
                    for (const AppliedEffect& x : e.effects) p.effects.push_back({x.kind, x.amount, x.amount});
                any_effect = true;
                first = false;
            }
            for (size_t i = 0; i < e.gains.size() && i < o.gains.size(); i++) {
                o.gains[i].low = std::min(o.gains[i].low, e.gains[i].amount);
                o.gains[i].high = std::max(o.gains[i].high, e.gains[i].amount);
            }
            for (size_t i = 0; i < e.effects.size() && i < p.effects.size(); i++) {
                p.effects[i].low = std::min(p.effects[i].low, e.effects[i].amount);
                p.effects[i].high = std::max(p.effects[i].high, e.effects[i].amount);
            }
            size_t i = 0;  // the odometer
            for (; i < at.size(); i++) {
                if (++at[i] < choices[i].size()) break;
                at[i] = 0;
            }
            if (i == at.size()) break;
        }
        p.outcomes.push_back(std::move(o));
    }
    p.fail_weight = total < 100 ? 100 - total : 0;
    return p;
}

}  // namespace remake::core
