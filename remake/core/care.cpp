// Hunger and waste (docs/rom-facts.md, "Cuidado na base"); HP and TP between battles and the infirmary ("HP e TP
// entre lutas", "Enfermaria").
#include <algorithm>
#include <array>

#include "cages.hpp"
#include "farm.hpp"
#include "health.hpp"
#include "training.hpp"

namespace remake::core {

namespace {

constexpr uint32_t kHungerInterval = 120;   // hunger-clock units between drops (240 minutes)
constexpr uint32_t kSinceMealTop = 240;     // +0x17C, the time since the last meal, stops here; then +0x178 counts
constexpr uint32_t kMorningSatiety = 3;     // the night never leaves satiety below this (raised to it if lower)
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
constexpr uint32_t kRegenAfter = 10;   // ov018:0x0211CBD8: an HP step when +0x460 passes *arm9:0x020C905C / 6 = 10
constexpr uint32_t kRegenDivisor = 100;  // the step: max / 100
constexpr uint32_t kNightHpDivisor = 30;  // ov018:0x021245A0: the night gives max / 30
// arm9:0x020843CC moves the counters by its units (the night's 540, a battle's) and, in a cage of kind 15, 18 or 28
// only, acts each timed effect (units / 2) / every times (ov018:0x0211EA08)
constexpr std::array<uint32_t, 3> kNightCages = {15, 18, 28};

uint32_t waste_entry(const Digimon& d) { return kWasteTable[std::min<size_t>(d.stage, kWasteTable.size() - 1)]; }

// The facility kind the Digimon is in (cages.hpp, cage_of), and its level; nullptr without the data.
const FacilityKind* living_kind(const Farm& farm, int32_t index, const GrowthData* growth, uint32_t& level) {
    if (!growth) return nullptr;
    const std::string_view here = cage_of(farm, uint32_t(index), growth);
    for (const Facility& f : farm.facilities)
        if (f.id == here) level = f.level;
    return growth->facility(here);
}

// A timed effect `times` times: the amount takes the season and the cage's level as the other effects, without the
// variation (rom-facts "Enfermaria": the Mini Infirmary gives exactly 8 a step).
void timed_effect(Farm& farm, Digimon& d, const TimedEffect& t, uint32_t level, const GrowthData& growth,
                  uint32_t times) {
    const Modifier& m = growth.rules().by_effect[size_t(t.kind)];
    const int32_t amount = modified_effect(t.amount, season(farm.clock), level, m.jitter, m);
    for (uint32_t k = 0; k < times; k++) apply_effect(d, t.kind, amount);
}

// Whether the farm's infirmary lowers the stress (the Mini Infirmary: -1 every 6 ticks).
bool calms(const Farm& farm, const GrowthData& growth) {
    const Facility* infirmary = infirmary_of(farm, growth);
    const FacilityKind* kind = infirmary ? growth.facility(infirmary->id) : nullptr;
    return kind && std::any_of(kind->timed.begin(), kind->timed.end(), [](const TimedEffect& t) {
               return t.kind == EffectKind::Stress && t.amount < 0;
           });
}

// Nothing left for the infirmary to do. An injury is not its work: the bandage's (ov018:0x0211DE98).
bool rested(const Farm& farm, const Digimon& d, const GrowthData& growth) {
    return d.hp >= d.max_hp && d.tp >= d.max_tp && (d.stress == 0 || !calms(farm, growth));
}

// Rested: the one resting leaves by itself (Woke).
void wake_if_done(Farm& farm, int32_t index, std::vector<Event>& events, const GrowthData& growth) {
    Digimon& d = farm.digimon[size_t(index)];
    if (d.resting && rested(farm, d, growth)) {
        d.resting = false;
        events.push_back(Event{EventKind::Woke, index, farm.clock.minutes});
    }
}

void soil(Farm& farm, int32_t index, std::vector<Event>& events) {
    Digimon& d = farm.digimon[size_t(index)];
    farm.waste.push_back(Waste{index, d.species, farm.clock.minutes, d.home});
    d.since_waste = 0;
    events.push_back(Event{EventKind::Soiled, index, farm.clock.minutes});
}

// arm9:0x020843CC [A] for one Digimon, the counters the core keeps: the night runs it with 540 units (`night`), the
// base with a battle's units when it opens after the battle (pass_away). The original keeps the time since the meal
// (+0x17C, up to 240) and the hunger's phase after it (+0x178); the core keeps the next drop, from which this reads
// them back (a drop leaves 120 to the next, a meal 360).
void pass_counters(Farm& farm, int32_t index, uint32_t units, bool night, std::vector<Event>& events,
                   const GrowthData* growth) {
    Digimon& d = farm.digimon[size_t(index)];
    const uint32_t until = d.next_hunger - d.stage_clock;
    const uint32_t since_meal =
        until < kHungerInterval ? kSinceMealTop : kHungerAfterMeal - std::min(until, kHungerAfterMeal);
    const int32_t phase = until < kHungerInterval ? int32_t(kHungerInterval - until) : 0;
    d.stage_clock += units;
    if (since_meal + units >= kSinceMealTop) {
        // +0x17C goes to 240 and +0x178 takes units - 240 more; the satiety loses +0x178 / 120, a division without
        // sign (arm9:0x0202ABF4), and +0x178 keeps the remainder with its sign (arm9:0x0202A9E8). Fewer units than the
        // phase left to 240 (a battle under 240 units with the hunger running) make it negative: the quotient is
        // then huge and the satiety goes to 0 (battle_probe.py: 4 -> 0, +0x178 at -113). The night's 540 cost the
        // drops due in them, minus 2.
        const int32_t x = phase + int32_t(units) - int32_t(kSinceMealTop);
        const uint32_t drops = uint32_t(x) / kHungerInterval;
        d.satiety = d.satiety > drops ? d.satiety - drops : 0;
        if (night) d.satiety = std::max(d.satiety, kMorningSatiety);
        d.next_hunger = d.stage_clock + uint32_t(int32_t(kHungerInterval) - x % int32_t(kHungerInterval));
    } else {
        d.next_hunger += units;  // +0x17C and +0x178 stand still
    }
    // the base builds its objects again: a meal stops, the food stays on the floor
    d.eating = false;
    d.meal_timer = 0;
    d.since_waste += units;
    cage_pass(farm, index, units, growth);
    if (d.since_waste > waste_entry(d) && !d.resting) soil(farm, index, events);
    d.regen_ticks = 0;  // +0x460 starts again with the object
}

// The timed effects of the cage it is in for a pass of `units` (night cages only); its kind.
const FacilityKind* pass_timed(Farm& farm, int32_t index, uint32_t units, const GrowthData* growth) {
    Digimon& d = farm.digimon[size_t(index)];
    uint32_t level = 0;
    const FacilityKind* kind = living_kind(farm, index, growth, level);
    if (kind && std::find(kNightCages.begin(), kNightCages.end(), kind->index) != kNightCages.end())
        for (const TimedEffect& t : kind->timed)
            if (t.every > 0) timed_effect(farm, d, t, level, *growth, units / 2 / t.every);
    return kind;
}

}  // namespace

void tick_minute(Farm& farm, int32_t index, std::vector<Event>& events, const GrowthData* growth) {
    Digimon& d = farm.digimon[size_t(index)];
    if (d.stage == 0) return;  // an egg: no hunger, no waste, no clock
    d.stage_clock++;
    d.since_waste++;
    // ov018:0x0211CBD8, in its order: the cage's timed effects act when the tick is a multiple of their period
    // (the stage clock stands for the original's tick +0x1A4, which runs with it by day), then HP comes back
    // max / 100 every 11 ticks counted while it is below the maximum; TP not by day (rom-facts "HP e TP entre lutas")
    uint32_t level = 0;
    const FacilityKind* cage = living_kind(farm, index, growth, level);
    if (cage)
        for (const TimedEffect& t : cage->timed)
            if (t.every > 0 && d.stage_clock % t.every == 0) timed_effect(farm, d, t, level, *growth, 1);
    if (d.hp < d.max_hp && ++d.regen_ticks > kRegenAfter) {
        d.regen_ticks = 0;
        d.hp = std::min(d.hp + d.max_hp / kRegenDivisor, d.max_hp);
    }
    if (cage) wake_if_done(farm, index, events, *growth);
    if (d.stage_clock >= d.next_hunger) {
        d.next_hunger += kHungerInterval;
        if (d.satiety > 0) {
            d.satiety--;
            events.push_back(Event{EventKind::Hungry, index, farm.clock.minutes});
        }
    }
    // in the infirmary's bed there is no floor under it: the counter runs on and the waste waits for the wake
    if (cage && cage_state(farm, uint32_t(index), growth).kept) d.since_waste = 0;
    if (d.since_waste >= waste_entry(d) + kWasteDecision && !d.resting) soil(farm, index, events);
    cage_tick(farm, index, growth);
    health_tick(farm, index, events, growth);
}

void pass_night(Farm& farm, int32_t index, std::vector<Event>& events, const GrowthData* growth) {
    Digimon& d = farm.digimon[size_t(index)];
    if (d.stage == 0) return;
    health_pass(farm, index, kNightCounters, true);
    pass_counters(farm, index, kNightCounters, true, events, growth);
    // the night gives max / 30 HP (ov018:0x021245A0) and fills TP
    d.hp = std::min(d.hp + d.max_hp / kNightHpDivisor, d.max_hp);
    d.tp = d.max_tp;
    if (pass_timed(farm, index, kNightCounters, growth)) wake_if_done(farm, index, events, *growth);
}

void pass_away(Farm& farm, int32_t index, uint32_t units, std::vector<Event>& events, const GrowthData* growth) {
    Digimon& d = farm.digimon[size_t(index)];
    if (d.stage == 0) return;
    health_pass(farm, index, units, false);
    pass_counters(farm, index, units, false, events, growth);
    if (pass_timed(farm, index, units, growth)) wake_if_done(farm, index, events, *growth);
}

const Facility* infirmary_of(const Farm& farm, const GrowthData& growth) {
    const Facility* best = nullptr;
    double most = 0;
    for (const Facility& f : farm.facilities) {
        const FacilityKind* kind = f.placed ? growth.facility(f.id) : nullptr;
        double hp = 0;
        if (kind)
            for (const TimedEffect& t : kind->timed)
                if (t.kind == EffectKind::Hp && t.every > 0) hp += double(t.amount) / t.every;
        if (hp > most) best = &f, most = hp;
    }
    return best;
}

Refusal Farm::can_rest(uint32_t index, const GrowthData& growth) const {
    if (index >= digimon.size()) return Refusal::NoSuchDigimon;
    const Digimon& d = digimon[index];
    if (d.stage == 0) return Refusal::IsEgg;
    if (!infirmary_of(*this, growth)) return Refusal::NoInfirmary;
    if (d.resting) return Refusal::Resting;
    if (rested(*this, d, growth)) return Refusal::Full;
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
        health_bite(d);
        if (--d.food_on_floor == 0) d.food_age = d.protein_on_floor = 0;
        d.next_hunger = d.stage_clock + kHungerAfterMeal;
        events.push_back(Event{EventKind::Ate, index, farm.clock.minutes});
        d.eating = d.food_on_floor > 0 && d.satiety < d.care.max_satiety;  // species entry +0x1C
        d.meal_timer = d.eating ? kMinutesPerPoint : 0;
    } else if (!d.eating && d.food_on_floor > 0 && d.satiety < d.care.max_satiety) {
        start_meal(d);  // food on the floor and room for it: it goes back to it
    }
}

}  // namespace remake::core
