#include "routine.hpp"

#include <algorithm>

namespace remake::core {

namespace {

constexpr std::array<std::array<uint32_t, kTopMachine>, 2> kPrices = {{{1500, 3000, 6000}, {1000, 2000, 4000}}};
constexpr std::array<uint32_t, kTopMachine> kRanks = {0, 2, 4};
constexpr uint32_t kRoom = 2;  // the points that must fit for a portion

uint32_t& level_of(Farm& f, Machine m) { return m == Machine::Feeder ? f.routine.feeder : f.routine.cleaner; }

void clean_all(Farm& f, std::vector<Event>& events) {
    for (uint32_t i = 0; i < f.digimon.size(); i++) {
        const CommandResult r = f.clean(i);  // its whole cage: the mates find nothing more
        events.insert(events.end(), r.events.begin(), r.events.end());
    }
    if (f.waste.empty()) return;
    f.waste.clear();  // in the cages where nobody lives now
    events.push_back(Event{EventKind::Cleaned, -1, f.clock.minutes});
}

void feed_all(Farm& f, std::vector<Event>& events) {
    for (uint32_t i = 0; i < f.digimon.size(); i++) {
        const Digimon& d = f.digimon[i];
        if (d.stage == 0 || d.food_on_floor > 0 || d.satiety + kRoom > d.care.max_satiety) continue;
        if (f.feed(i).refusal != Refusal::NoFood) continue;
        events.push_back(Event{EventKind::FeederEmpty, -1, f.clock.minutes});
        return;
    }
}

// Does the round of each machine that has one after `after` and until `until`; over a night, after the one on the first
// day or until the other on the next.
void rounds(Farm& f, uint32_t after, uint32_t until, bool night, std::vector<Event>& events) {
    const auto due = [&](uint32_t level) {
        return std::any_of(kRounds.begin(), kRounds.begin() + std::min(level, kTopMachine),
                           [&](uint32_t at) { return night ? at > after || at <= until : at > after && at <= until; });
    };
    if (due(f.routine.cleaner)) clean_all(f, events);
    if (due(f.routine.feeder)) feed_all(f, events);
}

}  // namespace

uint32_t machine_level(const Farm& f, Machine m) { return m == Machine::Feeder ? f.routine.feeder : f.routine.cleaner; }

uint32_t machine_price(Machine m, uint32_t level) { return kPrices[size_t(m)][std::min(level, kTopMachine - 1)]; }

uint32_t machine_rank(uint32_t level) { return kRanks[std::min(level, kTopMachine - 1)]; }

MachineRefusal can_improve(const Farm& f, Machine m) {
    const uint32_t level = machine_level(f, m);
    if (level >= kTopMachine) return MachineRefusal::TopLevel;
    if (f.rank < machine_rank(level)) return MachineRefusal::RankTooLow;
    return f.money < machine_price(m, level) ? MachineRefusal::NoMoney : MachineRefusal::None;
}

MachineRefusal improve(Farm& f, Machine m) {
    if (const MachineRefusal why = can_improve(f, m); why != MachineRefusal::None) return why;
    f.money -= machine_price(m, machine_level(f, m));
    level_of(f, m)++;
    return MachineRefusal::None;
}

void routine_minute(Farm& f, std::vector<Event>& events) {
    const uint32_t now = minute_of_day(f.clock);
    if (now > 0) rounds(f, now - 1, now, false, events);
}

void routine_missed(Farm& f, uint32_t left_at, bool night, std::vector<Event>& events) {
    rounds(f, left_at, minute_of_day(f.clock), night, events);
}

}  // namespace remake::core
