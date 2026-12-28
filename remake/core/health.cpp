#include "health.hpp"

#include <algorithm>
#include <array>

#include "evolution.hpp"
#include "personality.hpp"
#include "rng.hpp"

namespace remake::core {

namespace {

constexpr uint32_t kTop = 100;            // stress, bond and fatigue
constexpr uint32_t kDirtyTicks = 60;      // +0x1A8 past it: the stress goes up by what is on the floor
constexpr uint32_t kRottenPoint = 100;    // a bad bite is +50 (ov018:0x0211FECC) and a point is four; it stops at 100
constexpr uint32_t kFullRelief = 10;      // ov018:0x0211FECC: reaching the top of the satiety
constexpr uint32_t kPetEvery = 6;         // ov018:0x0211C560: +0x1A0 past 5
constexpr uint32_t kSickBond = 5, kNearDeathBond = 1, kCureBond = 2;  // ov018:0x0211DF98
constexpr uint32_t kSickMistakes = 2, kMistakesTop = 7;               // ov018:0x0211C560
constexpr uint32_t kPortion = 4;          // points in a portion
constexpr uint32_t kWeakDivisor = 10;     // HP up to a tenth of the top is near death
constexpr std::array<uint32_t, 7> kBandageChance = {0, 100, 100, 90, 80, 60, 50};
constexpr std::array<uint32_t, 7> kMedicineChance = {0, 50, 50, 60, 80, 90, 100};

void raise(uint32_t& v, uint32_t by) { v = std::min(v + by, kTop); }
void lower(uint32_t& v, uint32_t by) { v = v > by ? v - by : 0; }

bool neglected(const Digimon& d) { return d.untreated >= kNeglectTop || d.starving >= kNeglectTop; }
bool weak(const Digimon& d) { return d.hp <= d.max_hp / kWeakDivisor; }

// Near death or not, from the three causes (ov018:0x0211C560).
void judge(Farm& f, int32_t index, std::vector<Event>& events) {
    Digimon& d = f.digimon[size_t(index)];
    const bool now = neglected(d) || weak(d);
    if (now == d.near_death) return;
    d.near_death = now;
    d.dying = 0;
    if (now) lower(d.bond, kNearDeathBond);
    events.push_back(Event{now ? EventKind::NearDeath : EventKind::Recovered, index, f.clock.minutes});
}

}  // namespace

uint32_t portions_of(const Digimon& d) { return (d.food_on_floor + kPortion - 1) / kPortion; }

bool rotten(const Digimon& d) { return d.food_on_floor > 0 && d.food_age >= kRotAfter; }

void drop_food(Digimon& d) {
    d.food_on_floor = d.protein_on_floor = d.food_age = d.meal_timer = 0;
    d.eating = false;
}

uint32_t dirt_of(const Farm& f, uint32_t index) {
    return dirt_in(f, f.digimon[index].home);
}

uint32_t dirt_in(const Farm& f, std::string_view cage) {
    uint32_t dirt = uint32_t(std::count_if(f.waste.begin(), f.waste.end(), [&](const Waste& w) { return w.cage == cage; }));
    for (const Digimon& d : f.digimon)
        if (d.home == cage && rotten(d)) dirt += portions_of(d);
    return dirt;
}

uint32_t cure_chance(Cure what, uint32_t stage) {
    const auto& table = what == Cure::Bandage ? kBandageChance : kMedicineChance;
    return table[std::min<size_t>(stage, table.size() - 1)];
}

bool weak_only(const Digimon& d) { return weak(d) && !neglected(d); }

std::optional<uint32_t> minutes_to_worse(const Farm& f, uint32_t index) {
    if (index >= f.digimon.size()) return std::nullopt;
    const Digimon& d = f.digimon[index];
    const bool untreated = d.near_death || d.sick || d.injured;
    bool hungry = !d.near_death && d.satiety < kHungryBelow && d.food_on_floor == 0;
    if (d.stage == 0 || (!untreated && !hungry)) return std::nullopt;
    int64_t left = d.near_death ? int64_t(kDyingTop) + 1 - d.dying : int64_t(kNeglectTop) - d.untreated;
    int64_t starving = int64_t(kNeglectTop) - d.starving;
    Clock c = f.clock;
    for (uint32_t minutes = 1;; minutes++) {  // at most three days
        if (advance(c, 1).days_started) {
            if (!untreated) return std::nullopt;
            left -= kNightCounters;
            hungry = false;  // the night leaves the satiety at 3 at least (care.cpp, pass_counters)
        } else if (is_tick_minute(c)) {
            left--;
            starving--;
            if ((untreated && left <= 0) || (hungry && starving <= 0)) return minutes;
        }
    }
}

void health_tick(Farm& f, int32_t index, std::vector<Event>& events, const GrowthData* growth) {
    Digimon& d = f.digimon[size_t(index)];
    if (d.stage == 0) return;
    if (d.food_on_floor > 0) d.food_age++;
    const uint32_t dirt = d.resting ? 0 : dirt_of(f, uint32_t(index));  // the infirmary's floor is not its own
    if (dirt == 0) {
        lower(d.since_dirty, 1);
    } else if (++d.since_dirty > kDirtyTicks) {
        d.since_dirty = 0;
        raise(d.stress, dirt);
    }
    if (d.petting > 0 && --d.petting % kPetEvery == 0) {
        lower(d.stress, 1);
        raise(d.bond, 1);
        if (d.petting == 0) grow_gentle(d, kGentlePet);
    }
    if (d.stress >= kTop && !d.sick) {
        d.sick = true;
        lower(d.bond, kSickBond);
        d.care_mistakes = std::max(d.care_mistakes, std::min(d.care_mistakes + kSickMistakes, kMistakesTop));
        events.push_back(Event{EventKind::Sick, index, f.clock.minutes});
    }
    if (d.near_death) {
        d.dying++;
    } else {
        if (d.sick || d.injured) d.untreated++;
        if (d.satiety < kHungryBelow) d.starving++;
    }
    judge(f, index, events);
    if (d.near_death && d.dying > kDyingTop && growth) {
        // always an egg: docs/desenho-remake-ciclo-treino.md, "Prazo" (the original loses the young for good)
        lose(f, uint32_t(index), *growth, events);
        events.back().outcome = 1;
    }
}

void health_pass(Farm& f, int32_t index, uint32_t units, bool night) {
    Digimon& d = f.digimon[size_t(index)];
    if (d.stage == 0) return;
    if (d.near_death) d.dying += units;
    else if (d.sick || d.injured) d.untreated += units;
    if (!night && !d.resting) raise(d.stress, dirt_of(f, uint32_t(index)));
    if (d.food_on_floor > 0) d.food_age += units / 2;
    if (night) d.boost = 0;  // ov018:0x021161FC
    d.petting = 0;           // the base builds its objects again
}

void health_bite(Digimon& d) {
    if (rotten(d)) raise(d.stress, kRottenPoint);
    if (d.protein_on_floor > 0) {
        d.protein_on_floor--;
        if (++d.protein_bites >= kPortion) {
            d.protein_bites = 0;
            d.boost = std::min(d.boost + 1, kBoostTop);
            raise(d.fatigue, 1);
        }
    }
    d.hp = std::max(d.hp, std::min(d.hp + d.max_hp / 100, d.max_hp));
    if (d.satiety >= kHungryBelow) d.starving = 0;
    if (d.satiety >= d.care.max_satiety && !rotten(d)) lower(d.stress, kFullRelief);
}

Refusal Farm::can_cure(uint32_t index, Cure what) const {
    if (index >= digimon.size()) return Refusal::NoSuchDigimon;
    const Digimon& d = digimon[index];
    if (d.stage == 0) return Refusal::IsEgg;
    if (!(what == Cure::Bandage ? d.injured : d.sick)) return Refusal::NotNeeded;
    return (what == Cure::Bandage ? stock.bandages : stock.medicine) ? Refusal::None : Refusal::NoItem;
}

CommandResult Farm::cure(uint32_t index, Cure what) {
    if (const Refusal why = can_cure(index, what); why != Refusal::None) return {why, {}};
    const bool bandage = what == Cure::Bandage;
    Digimon& d = digimon[index];
    (bandage ? stock.bandages : stock.medicine)--;
    Event e{EventKind::Cured, int32_t(index), clock.minutes};
    e.id = bandage ? "bandage" : "medicine";
    e.outcome = Rng{rng}.below(100) < cure_chance(what, d.stage) ? 1 : 0;
    CommandResult out{Refusal::None, {e}};
    if (!e.outcome) {
        raise(d.stress, 1);
        return out;
    }
    (bandage ? d.injured : d.sick) = false;
    (bandage ? d.fatigue : d.stress) = 0;
    d.untreated = 0;
    raise(d.bond, kCureBond);
    grow_gentle(d, kGentleCure);
    judge(*this, int32_t(index), out.events);
    return out;
}

Refusal Farm::can_pet(uint32_t index) const {
    if (index >= digimon.size()) return Refusal::NoSuchDigimon;
    const Digimon& d = digimon[index];
    if (d.stage == 0) return Refusal::IsEgg;
    if (d.resting) return Refusal::Resting;
    return d.eating || d.petting > 0 ? Refusal::Busy : Refusal::None;
}

CommandResult Farm::pet(uint32_t index) {
    if (const Refusal why = can_pet(index); why != Refusal::None) return {why, {}};
    digimon[index].petting = kPettingTicks;
    return {};
}

}  // namespace remake::core
