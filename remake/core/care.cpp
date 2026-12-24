// Hunger and waste (docs/rom-facts.md, "Cuidado na base").
#include <algorithm>

#include "farm.hpp"

namespace remake::core {

namespace {

constexpr uint32_t kHungerInterval = 120;   // hunger-clock units between drops (240 minutes)
constexpr uint32_t kMorningSatiety = 3;     // the night never leaves satiety below this (raised to it if lower)
constexpr uint32_t kNightRest = 2;          // hunger drops the night spares: it costs the drops due in it, minus 2
constexpr uint32_t kWasteAt = 190;          // the original: 184..197, when the Digimon decides
constexpr uint32_t kMorningWasteAt = 180;   // a waste at the day's start once the counter is past this
constexpr uint32_t kGoHungry = 24;          // minutes to the first point when satiety is 0..2 (it goes at once)
constexpr uint32_t kGoNotHungry = 40;       // and when it is 3 or more (seen: 21..40, when the Digimon decides)
constexpr uint32_t kMinutesPerPoint = 18;   // 4 bites of 4.5 minutes
constexpr uint32_t kHungryBelow = 3;
constexpr uint32_t kHpEvery = 4;   // counters per HP point (a counter is 2 minutes: 1 HP per 8 minutes played)
constexpr uint32_t kNightHp = 10;  // what the night gives back

void soil(Farm& farm, int32_t index, std::vector<Event>& events) {
    Digimon& d = farm.digimon[size_t(index)];
    farm.waste.push_back(Waste{index, d.species, farm.clock.minutes});
    d.since_waste = 0;
    events.push_back(Event{EventKind::Soiled, index, farm.clock.minutes});
}

}  // namespace

void tick_minute(Farm& farm, int32_t index, std::vector<Event>& events) {
    Digimon& d = farm.digimon[size_t(index)];
    if (d.stage == 0) return;  // an egg: no hunger, no waste, no clock
    d.stage_clock++;
    d.since_waste++;
    // HP comes back 1 per kHpEvery counters (docs/desenho-remake-ciclo-treino.md: invented, 1 per 8 minutes played)
    if (d.stage != 0 && d.stage_clock % kHpEvery == 0) d.hp = std::min(d.hp + 1, d.max_hp);
    if (d.stage_clock >= d.next_hunger) {
        d.next_hunger += kHungerInterval;
        if (d.satiety > 0) {
            d.satiety--;
            events.push_back(Event{EventKind::Hungry, index, farm.clock.minutes});
        }
    }
    if (d.since_waste >= kWasteAt) soil(farm, index, events);
}

void pass_night(Farm& farm, int32_t index, std::vector<Event>& events) {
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
    if (d.since_waste >= kMorningWasteAt) soil(farm, index, events);
    if (d.stage != 0) d.hp = std::min(d.hp + kNightHp, d.max_hp);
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
