// Hunger and waste (docs/rom-facts.md, "Cuidado na base").
#include "farm.hpp"

namespace remake::core {

namespace {

constexpr uint32_t kHungerInterval = 120;   // hunger-clock units between drops (240 minutes)
constexpr uint32_t kNightCounters = 540;    // what the night adds to the hunger clock and the waste counter
constexpr uint32_t kMorningSatiety = 3;     // the night never leaves satiety below this (raised to it if lower)
constexpr uint32_t kNightRest = 2;          // hunger drops the night spares: it costs the drops due in it, minus 2
constexpr uint32_t kWasteAt = 190;          // the original: 184..197, when the Digimon decides
constexpr uint32_t kMorningWasteAt = 180;   // a waste at the day's start once the counter is past this
constexpr uint32_t kHungerAfterMeal = 360;  // the next drop, in hunger-clock units after the last point eaten
constexpr uint32_t kGoHungry = 24;          // minutes to the first point when satiety is 0..2 (it goes at once)
constexpr uint32_t kGoNotHungry = 40;       // and when it is 3 or more (seen: 21..40, when the Digimon decides)
constexpr uint32_t kMinutesPerPoint = 18;   // 4 bites of 4.5 minutes
constexpr uint32_t kHungryBelow = 3;

void soil(Farm& farm, int32_t index, std::vector<Event>& events) {
    Digimon& d = farm.digimon[size_t(index)];
    farm.waste.push_back(Waste{index, d.species, farm.clock.minutes});
    d.since_waste = 0;
    events.push_back(Event{EventKind::Soiled, index, farm.clock.minutes});
}

}  // namespace

void tick_minute(Farm& farm, int32_t index, std::vector<Event>& events) {
    Digimon& d = farm.digimon[size_t(index)];
    d.hunger_clock++;
    d.since_waste++;
    if (d.hunger_clock >= d.next_hunger) {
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
    // The hunger phase (+0x178): time since the last drop, 0 while the first 240 after a meal run (+0x17C). The night
    // moves it by 540 and costs the drops that adds, minus kNightRest; the time since the meal comes out over (240).
    const uint32_t until = d.next_hunger - d.hunger_clock;
    const uint32_t phase = until < kHungerInterval ? kHungerInterval - until : 0;
    const uint32_t cost = (phase + kNightCounters) / kHungerInterval - kNightRest;
    d.satiety = d.satiety > kMorningSatiety + cost ? d.satiety - cost : kMorningSatiety;
    d.hunger_clock += kNightCounters;
    d.next_hunger = d.hunger_clock + kHungerInterval - (phase + kNightCounters) % kHungerInterval;
    d.eating = false;  // the night stops a meal; the food stays on the floor
    d.meal_timer = 0;
    d.since_waste += kNightCounters;
    if (d.since_waste >= kMorningWasteAt) soil(farm, index, events);
}

void start_meal(Digimon& d) {
    d.eating = true;
    d.meal_timer = d.satiety < kHungryBelow ? kGoHungry : kGoNotHungry;
}

void eat_minute(Farm& farm, int32_t index, std::vector<Event>& events) {
    Digimon& d = farm.digimon[size_t(index)];
    if (d.eating && --d.meal_timer == 0) {
        d.satiety++;
        d.food_on_floor--;
        d.next_hunger = d.hunger_clock + kHungerAfterMeal;
        events.push_back(Event{EventKind::Ate, index, farm.clock.minutes});
        d.eating = d.food_on_floor > 0 && d.satiety < d.care.max_satiety;  // species entry +0x1C
        d.meal_timer = d.eating ? kMinutesPerPoint : 0;
    } else if (!d.eating && d.food_on_floor > 0 && d.satiety < d.care.max_satiety) {
        start_meal(d);  // food on the floor and room for it: it goes back to it
    }
}

}  // namespace remake::core
