#include "farm.hpp"

namespace remake::core {

Farm Farm::slice() {
    Farm f;
    f.clock = Clock{520, 0, 0};
    f.stock = Stock{50, 10, 10, 10};
    f.money = 10000;
    Digimon botamon;
    botamon.species = 14;
    botamon.stage = 1;
    botamon.satiety = 4;
    botamon.max_satiety = 6;
    botamon.hunger_clock = 13;
    botamon.next_hunger = 360;  // 720 minutes after the save's start
    botamon.since_waste = 13;
    botamon.hp = botamon.max_hp = 320;
    botamon.tp = botamon.max_tp = 11;
    botamon.attack = 10;
    botamon.defense = botamon.wisdom = botamon.speed = 11;
    f.digimon.push_back(botamon);
    return f;
}

std::vector<Event> Farm::step(uint32_t minutes) {
    std::vector<Event> events;
    for (uint32_t i = 0; i < minutes; i++) {
        const ClockStep s = advance(clock, 1);
        if (s.days_started > 0) {
            events.push_back(Event{EventKind::DayStarted, -1, clock.minutes});
            for (size_t d = 0; d < digimon.size(); d++) pass_night(*this, int32_t(d), events);
        } else if (minute_of_day(clock) % 2 == 1 && minute_of_day(clock) != kDayStart + 1) {
            // odd minutes tick, but not 07:01: the original counts from when the base comes back (also after
            // loading: 519 did not tick)
            for (size_t d = 0; d < digimon.size(); d++) tick_minute(*this, int32_t(d), events);
        }
        for (size_t d = 0; d < digimon.size(); d++) eat_minute(*this, int32_t(d), events);
    }
    return events;
}

}  // namespace remake::core
