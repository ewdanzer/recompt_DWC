#include "routine.hpp"

#include <algorithm>

#include "training.hpp"

namespace remake::core {

namespace {

constexpr std::array<std::array<uint32_t, kTopMachine>, 3> kPrices = {
    {{1500, 3000, 6000}, {1000, 2000, 4000}, {2000, 4000, 8000}}};
constexpr std::array<uint32_t, kTopMachine> kRanks = {0, 2, 4};
constexpr uint32_t kRoom = 2;  // the points that must fit for a portion

uint32_t& level_of(Routine& r, Machine m) {
    return m == Machine::Feeder ? r.feeder : m == Machine::Cleaner ? r.cleaner : r.trainer;
}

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

void train_all(Farm& f, const GrowthData& growth, std::vector<Event>& events) {
    bool any = false;
    for (uint32_t i = 0; i < f.digimon.size(); i++) {
        const PlanRefusal why = plan_refusal(f, i, growth);
        if (why == PlanRefusal::Tired) f.digimon[i].fatigue -= std::min(f.digimon[i].fatigue, kTrainerRest);
        if (why != PlanRefusal::None) continue;
        const CommandResult r = f.train(i, std::string(f.digimon[i].plan), growth);
        events.insert(events.end(), r.events.begin(), r.events.end());
        any = true;
    }
    if (any) events.push_back(Event{EventKind::RoutineTrained, -1, f.clock.minutes});
}

// Does the round of each machine that has one after `after` and until `until`; over a night, after the one on the first
// day or until the other on the next.
void rounds(Farm& f, uint32_t after, uint32_t until, bool night, std::vector<Event>& events,
            const GrowthData* growth) {
    const auto due = [&](Machine m) {
        if (!runs(f, m)) return false;
        const Rounds& all = rounds_of(m);
        return std::any_of(all.begin(), all.begin() + std::min(machine_level(f, m), kTopMachine),
                           [&](uint32_t at) { return night ? at > after || at <= until : at > after && at <= until; });
    };
    if (due(Machine::Cleaner)) clean_all(f, events);
    if (due(Machine::Feeder)) feed_all(f, events);
    if (growth && due(Machine::Trainer)) train_all(f, *growth, events);
}

}  // namespace

uint32_t machine_level(const Farm& f, Machine m) {
    Routine r = f.routine;
    return level_of(r, m);
}

bool runs(const Farm& f, Machine m) { return machine_level(f, m) > 0 && !f.routine.off[size_t(m)]; }

bool set_running(Farm& f, Machine m, bool on) {
    if (machine_level(f, m) == 0) return false;
    f.routine.off[size_t(m)] = !on;
    return true;
}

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
    if (level_of(f.routine, m)++ == 0) f.routine.off[size_t(m)] = false;  // a new one works
    return MachineRefusal::None;
}

PlanRefusal plan_refusal(const Farm& f, uint32_t i, const GrowthData& growth) {
    if (i >= f.digimon.size() || f.digimon[i].plan.empty()) return PlanRefusal::NoPlan;
    const Digimon& d = f.digimon[i];
    if (training_refusal(f, i, d.plan, growth) != Refusal::None) return PlanRefusal::CannotTrain;
    if (d.satiety == 0) return PlanRefusal::Starving;
    if (d.stress >= kTrainerStress) return PlanRefusal::Stressed;
    return d.fatigue >= kTrainerTired ? PlanRefusal::Tired : PlanRefusal::None;
}

Refusal set_plan(Farm& f, uint32_t i, std::string_view facility, const GrowthData& growth) {
    if (i >= f.digimon.size()) return Refusal::NoSuchDigimon;
    if (!facility.empty()) {
        const Refusal why = training_refusal(f, i, facility, growth);
        // unwell, resting or weak today: the plan waits
        if (why != Refusal::None && why != Refusal::Unwell && why != Refusal::Resting && why != Refusal::TooWeak) return why;
        const FacilityKind* kind = growth.facility(facility);
        if (!kind || kind->outcomes.empty()) return Refusal::NoTraining;
    }
    f.digimon[i].plan = facility;
    return Refusal::None;
}

void routine_minute(Farm& f, std::vector<Event>& events, const GrowthData* growth) {
    const uint32_t now = minute_of_day(f.clock);
    if (now > 0) rounds(f, now - 1, now, false, events, growth);
}

void routine_missed(Farm& f, uint32_t left_at, bool night, std::vector<Event>& events, const GrowthData& growth) {
    rounds(f, left_at, minute_of_day(f.clock), night, events, &growth);
}

}  // namespace remake::core
