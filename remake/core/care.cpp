// Hunger and waste (docs/rom-facts.md, "Cuidado na base"); HP and TP between battles and the infirmary ("HP e TP
// entre lutas", "Enfermaria").
#include <algorithm>
#include <array>

#include "farm.hpp"
#include "training.hpp"

namespace remake::core {

namespace {

constexpr uint32_t kHungerInterval = 120;   // hunger-clock units between drops (240 minutes)
constexpr uint32_t kMorningSatiety = 3;     // the night never leaves satiety below this (raised to it if lower)
constexpr uint32_t kNightRest = 2;          // hunger drops the night spares: it costs the drops due in it, minus 2
// ov018:0x0211F080 [A], which picks the Digimon's next action, makes a waste when +0x198 passes the stage's entry of
// the table at ov018:0x0212FEF4 (filled at the start: 60 x (0, 3, 6, 10, 12, 14, 14)) and the tile under the Digimon is
// floor (ov018:0x0211DFCC). By day that comes some ticks after the entry, when the Digimon decides (184..197 for the
// Botamon's 180, about 610 for a Rookie's 600): the core takes entry + kWasteDecision. On the morning the night's 540
// are already in the counter, and the first decision makes it (rom-facts "Cuidado na base").
constexpr std::array<uint32_t, 7> kWasteTable = {0, 180, 360, 600, 720, 840, 840};
constexpr uint32_t kWasteDecision = 10;
constexpr uint32_t kGoHungry = 24;          // minutes to the first point when satiety is 0..2 (it goes at once)
constexpr uint32_t kGoNotHungry = 40;       // and when it is 3 or more (seen: 21..40, when the Digimon decides)
constexpr uint32_t kMinutesPerPoint = 18;   // 4 bites of 4.5 minutes
constexpr uint32_t kHungryBelow = 3;
constexpr uint32_t kRegenAfter = 10;   // ov018:0x0211CBD8: an HP step when +0x460 passes *arm9:0x020C905C / 6 = 10
constexpr uint32_t kRegenDivisor = 100;  // the step: max / 100
constexpr uint32_t kNightHpDivisor = 30;  // ov018:0x021245A0: the night gives max / 30
// arm9:0x020843CC: the night moves the counters by kNightCounters and, in a cage of kind 15, 18 or 28 only, acts each
// timed effect (kNightCounters / 2) / every times (ov018:0x0211EA08)
constexpr uint32_t kNightTicks = kNightCounters / 2;
constexpr std::array<uint32_t, 3> kNightCages = {15, 18, 28};

uint32_t waste_entry(const Digimon& d) { return kWasteTable[std::min<size_t>(d.stage, kWasteTable.size() - 1)]; }

// The facility kind a resting Digimon lives in, and its level; nullptr when it is not resting there.
const FacilityKind* resting_in(const Farm& farm, const Digimon& d, const GrowthData* growth, uint32_t& level) {
    if (!d.resting || !growth) return nullptr;
    const Facility* infirmary = infirmary_of(farm, *growth);
    if (!infirmary) return nullptr;
    level = infirmary->level;
    return growth->facility(infirmary->id);
}

// A timed effect `times` times: the amount takes the season and the cage's level as the other effects, without the
// variation (rom-facts "Enfermaria": the Mini Infirmary gives exactly 8 a step).
void timed_effect(Farm& farm, Digimon& d, const TimedEffect& t, uint32_t level, const GrowthData& growth,
                  uint32_t times) {
    const Modifier& m = growth.rules().by_effect[size_t(t.kind)];
    const int32_t amount = modified_effect(t.amount, season(farm.clock), level, m.jitter, m);
    for (uint32_t k = 0; k < times; k++) apply_effect(d, t.kind, amount);
}

// Full and not injured: the one resting leaves by itself (Woke).
void wake_if_done(Farm& farm, int32_t index, std::vector<Event>& events) {
    Digimon& d = farm.digimon[size_t(index)];
    if (d.resting && d.hp >= d.max_hp && d.tp >= d.max_tp && !d.injured) {
        d.resting = false;
        events.push_back(Event{EventKind::Woke, index, farm.clock.minutes});
    }
}

void soil(Farm& farm, int32_t index, std::vector<Event>& events) {
    Digimon& d = farm.digimon[size_t(index)];
    farm.waste.push_back(Waste{index, d.species, farm.clock.minutes});
    d.since_waste = 0;
    events.push_back(Event{EventKind::Soiled, index, farm.clock.minutes});
}

}  // namespace

void tick_minute(Farm& farm, int32_t index, std::vector<Event>& events, const GrowthData* growth, bool at_base) {
    Digimon& d = farm.digimon[size_t(index)];
    if (d.stage == 0) return;  // an egg: no hunger, no waste, no clock
    d.stage_clock++;
    d.since_waste++;
    // ov018:0x0211CBD8, in its order: the infirmary's timed effects act when the tick is a multiple of their period
    // (the stage clock stands for the original's tick +0x1A4, which runs with it by day), then HP comes back
    // max / 100 every 11 ticks counted while it is below the maximum; TP not by day (rom-facts "HP e TP entre lutas")
    // Away in a battle (at_base false) the base's object, which does this, does not exist; the care goes on.
    if (at_base) {
        uint32_t level = 0;
        const FacilityKind* infirmary = resting_in(farm, d, growth, level);
        if (infirmary)
            for (const TimedEffect& t : infirmary->timed)
                if (t.every > 0 && d.stage_clock % t.every == 0) timed_effect(farm, d, t, level, *growth, 1);
        if (d.hp < d.max_hp && ++d.regen_ticks > kRegenAfter) {
            d.regen_ticks = 0;
            d.hp = std::min(d.hp + d.max_hp / kRegenDivisor, d.max_hp);
        }
        if (infirmary) wake_if_done(farm, index, events);
    }
    if (d.stage_clock >= d.next_hunger) {
        d.next_hunger += kHungerInterval;
        if (d.satiety > 0) {
            d.satiety--;
            events.push_back(Event{EventKind::Hungry, index, farm.clock.minutes});
        }
    }
    // in the infirmary's bed there is no floor under it: the counter runs on and the waste waits for the wake
    if (d.since_waste >= waste_entry(d) + kWasteDecision && !d.resting) soil(farm, index, events);
}

void pass_night(Farm& farm, int32_t index, std::vector<Event>& events, const GrowthData* growth) {
    Digimon& d = farm.digimon[size_t(index)];
    if (d.stage == 0) return;
    // The hunger phase (+0x178): time since the last drop, 0 while the first 240 after a meal run (+0x17C). The night
    // moves it by 540 and costs the drops that adds, minus kNightRest; the time since the meal comes out over (240).
    const uint32_t until = d.next_hunger - d.stage_clock;
    const uint32_t phase = until < kHungerInterval ? kHungerInterval - until : 0;
    const uint32_t cost = (phase + kNightCounters) / kHungerInterval - kNightRest;
    d.satiety = d.satiety > kMorningSatiety + cost ? d.satiety - cost : kMorningSatiety;
    d.stage_clock += kNightCounters;
    d.next_hunger = d.stage_clock + kHungerInterval - (phase + kNightCounters) % kHungerInterval;
    d.eating = false;  // the night stops a meal; the food stays on the floor
    d.meal_timer = 0;
    d.since_waste += kNightCounters;
    if (d.since_waste > waste_entry(d) && !d.resting) soil(farm, index, events);
    // the night gives max / 30 HP and fills TP; the morning rebuilds the base's objects (+0x460 back to 0)
    d.hp = std::min(d.hp + d.max_hp / kNightHpDivisor, d.max_hp);
    d.tp = d.max_tp;
    d.regen_ticks = 0;
    uint32_t level = 0;
    if (const FacilityKind* kind = resting_in(farm, d, growth, level)) {
        for (const TimedEffect& t : kind->timed)
            if (t.every > 0 && std::find(kNightCages.begin(), kNightCages.end(), kind->index) != kNightCages.end())
                timed_effect(farm, d, t, level, *growth, kNightTicks / t.every);
        // the original heals injury only with items, which b1 leaves out: a night in the infirmary heals it
        // (task 5's ruling of the battle plan)
        d.injured = false;
        wake_if_done(farm, index, events);
    }
}

const Facility* infirmary_of(const Farm& farm, const GrowthData& growth) {
    for (const Facility& f : farm.facilities)
        if (const FacilityKind* kind = growth.facility(f.id))
            if (std::any_of(kind->timed.begin(), kind->timed.end(), [](const TimedEffect& t) {
                    return t.kind == EffectKind::Hp && t.amount > 0;
                }))
                return &f;
    return nullptr;
}

Refusal Farm::can_rest(uint32_t index, const GrowthData& growth) const {
    if (index >= digimon.size()) return Refusal::NoSuchDigimon;
    const Digimon& d = digimon[index];
    if (d.stage == 0) return Refusal::IsEgg;
    if (!infirmary_of(*this, growth)) return Refusal::NoInfirmary;
    if (d.resting) return Refusal::Resting;
    if (d.hp >= d.max_hp && d.tp >= d.max_tp && !d.injured) return Refusal::Full;
    return Refusal::None;
}

CommandResult Farm::rest(uint32_t index, const GrowthData& growth) {
    if (const Refusal why = can_rest(index, growth); why != Refusal::None) return {why, {}};
    digimon[index].resting = true;
    return {Refusal::None, {Event{EventKind::Rested, int32_t(index), clock.minutes}}};
}

CommandResult Farm::wake(uint32_t index) {
    if (index >= digimon.size()) return {Refusal::NoSuchDigimon, {}};
    Digimon& d = digimon[index];
    if (!d.resting) return {Refusal::NotResting, {}};
    d.resting = false;
    return {Refusal::None, {Event{EventKind::Woke, int32_t(index), clock.minutes}}};
}

void start_meal(Digimon& d) {
    d.eating = true;
    d.meal_timer = d.satiety < kHungryBelow ? kGoHungry : kGoNotHungry;
}

void eat_minute(Farm& farm, int32_t index, std::vector<Event>& events) {
    Digimon& d = farm.digimon[size_t(index)];
    if (d.stage == 0) return;
    if (d.eating && --d.meal_timer == 0) {
        d.satiety++;
        d.food_on_floor--;
        d.next_hunger = d.stage_clock + kHungerAfterMeal;
        events.push_back(Event{EventKind::Ate, index, farm.clock.minutes});
        d.eating = d.food_on_floor > 0 && d.satiety < d.care.max_satiety;  // species entry +0x1C
        d.meal_timer = d.eating ? kMinutesPerPoint : 0;
    } else if (!d.eating && d.food_on_floor > 0 && d.satiety < d.care.max_satiety) {
        start_meal(d);  // food on the floor and room for it: it goes back to it
    }
}

}  // namespace remake::core
