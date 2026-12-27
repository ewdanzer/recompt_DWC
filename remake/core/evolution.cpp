#include "evolution.hpp"

#include <algorithm>
#include <iterator>
#include <limits>

#include "personality.hpp"
#include "rng.hpp"

namespace remake::core {

namespace {

constexpr uint32_t kMaxDays = 4000;  // deadline_at gives up past this (a deadline is at most 1 000 000 counters)

uint32_t today(const Clock& c) { return day_of_year(c) + kDaysPerYear * c.year; }

// The species' own deadline, or the extended one; 0 for an egg or a species the table lacks.
uint32_t deadline_of(const Digimon& d, const SpeciesTable& table) {
    if (d.stage == 0) return 0;
    const Species* s = table.find(d.species);
    if (!s) return 0;
    return d.deadline_override ? d.deadline_override : s->deadline;
}

uint32_t extension(const GrowthData& g, uint32_t stage) {
    const auto& by_stage = g.rules().extension_by_stage;
    return stage < by_stage.size() ? by_stage[stage] : 0;
}

constexpr Category kStats[] = {Category::Hp,     Category::Tp,   Category::Attack,  Category::Defense,
                               Category::Wisdom, Category::Speed, Category::Heat,   Category::Cold,
                               Category::Thunder, Category::Light, Category::Darkness};

int64_t stat(const Digimon& d, Category c) {
    switch (c) {
        case Category::Hp: return d.max_hp;
        case Category::Tp: return d.max_tp;
        case Category::Attack: return d.attack;
        case Category::Defense: return d.defense;
        case Category::Wisdom: return d.wisdom;
        case Category::Speed: return d.speed;
        case Category::Heat: return d.heat;
        case Category::Cold: return d.cold;
        case Category::Thunder: return d.thunder;
        case Category::Light: return d.light;
        case Category::Darkness: return d.darkness;
        default: return d.affinity[size_t(c)];
    }
}

void set_stat(Digimon& d, Category c, int64_t v) {
    const uint32_t u = uint32_t(std::max<int64_t>(v, 0));
    switch (c) {
        case Category::Hp: d.max_hp = u; break;
        case Category::Tp: d.max_tp = u; break;
        case Category::Attack: d.attack = u; break;
        case Category::Defense: d.defense = u; break;
        case Category::Wisdom: d.wisdom = u; break;
        case Category::Speed: d.speed = u; break;
        case Category::Heat: d.heat = int32_t(v); break;
        case Category::Cold: d.cold = int32_t(v); break;
        case Category::Thunder: d.thunder = int32_t(v); break;
        case Category::Light: d.light = int32_t(v); break;
        case Category::Darkness: d.darkness = int32_t(v); break;
        default: break;
    }
}

// The part of its range the stat is at, of kLegacyTop.
uint32_t legacy_of(int64_t v, const StatRange& r) {
    return r.max > r.min ? uint32_t((std::clamp<int64_t>(v, r.min, r.max) - r.min) * kLegacyTop / (int64_t(r.max) - r.min)) : 0;
}

void hatch(Farm& f, uint32_t index, const GrowthData& g, std::vector<Event>& events) {
    Digimon& d = f.digimon[index];
    std::vector<const Species*> babies;  // the Baby I that have somewhere to go, in table order
    for (const Species& s : g.species().all())
        if (s.stage == 1 && !g.candidates(s.id).empty()) babies.push_back(&s);
    if (babies.empty()) {
        Event e{EventKind::Blocked, int32_t(index), f.clock.minutes};
        e.species = d.species;
        events.push_back(e);
        return;
    }
    Rng rng{f.rng};
    const Species& born = *babies[rng.below(uint32_t(babies.size()))];
    Digimon baby;
    baby.species = born.id;
    baby.stage = born.stage;
    baby.care = born.care;
    baby.generation = d.generation;
    baby.nature = d.nature;  // kept, as on an egg return
    baby.legacy_sp = d.legacy_sp;
    if (g.rules().loaded)
        for (size_t k = 0; k < std::size(kStats); k++) {
            const StatRange r = g.range(born, kStats[k]);
            int64_t v = r.min + ((int64_t(r.max) - r.min) * d.legacy[k] + 500) / 1000;  // to the nearest
            if (kStats[k] == Category::Hp) v = std::max<int64_t>(r.min, v - v % 10);
            set_stat(baby, kStats[k], v);
        }
    baby.hp = baby.max_hp;
    baby.tp = baby.max_tp;
    baby.satiety = born.care.max_satiety;
    baby.next_hunger = kHungerAfterMeal;
    d = baby;
    f.guide.see(born.id);
    Event e{EventKind::Hatched, int32_t(index), f.clock.minutes};
    e.species = born.id;
    events.push_back(e);
}

void apply(Farm& f, uint32_t index, const Decision& decision, const GrowthData& g, bool tell_blocked,
           std::vector<Event>& events) {
    Digimon& d = f.digimon[index];
    switch (decision.what) {
        case Decision::None: return;
        case Decision::Evolve: evolve(f, index, decision.to, g, events); return;
        case Decision::Blocked:
            if (tell_blocked) {
                Event e{EventKind::Blocked, int32_t(index), f.clock.minutes};
                e.species = decision.to;
                events.push_back(e);
            }
            return;
        case Decision::Extend:
            d.deadline_extended = true;
            d.deadline_override = extension(g, d.stage);
            events.push_back(Event{EventKind::Extended, int32_t(index), f.clock.minutes});
            return;
        case Decision::Lose: lose(f, index, g, events); return;
    }
}

}  // namespace

bool meets(const Digimon& d, const Requirement& r) {
    switch (r.kind) {
        case Requirement::Affinity: return d.affinity[size_t(r.what)] >= r.value;
        case Requirement::Battles: return int64_t(d.battles) >= r.value;
        case Requirement::WinRate: return (d.battles ? int64_t(d.wins) * 100 / d.battles : 0) >= r.value;
        case Requirement::EggReturns: return int64_t(d.generation) >= r.value;
        case Requirement::CareMistakesMax: return int64_t(d.care_mistakes) <= r.value;
        case Requirement::CareMistakesMin: return int64_t(d.care_mistakes) >= r.value;
        case Requirement::Stat: return stat(d, r.what) >= r.value;
    }
    return false;
}

Decision decide(const Farm& f, uint32_t index, CheckMode mode, const GrowthData& g) {
    if (index >= f.digimon.size()) return {};
    const Digimon& d = f.digimon[index];
    if (d.stage == 0) return {};
    const Rules& rules = g.rules();
    const Rank* rank = rules.loaded && !rules.ranks.empty()
                           ? &rules.ranks[std::min<size_t>(f.rank, rules.ranks.size() - 1)] : nullptr;
    const auto fits = [&](const Species& to) {
        const Species* own = g.species_for(d.species, d.stage);
        return !rank || capacity_taken(f, g) - (own ? own->size : 0) + to.size <= rank->capacity;
    };
    const Evolution* winner = nullptr;
    const Species* target = nullptr;
    for (const Evolution* e : g.candidates(d.species)) {
        if (e->is_default && mode == CheckMode::Early) continue;
        const Species* s = g.species().find(e->to);
        if (!s) continue;
        if (std::all_of(e->requirements.begin(), e->requirements.end(),
                        [&](const Requirement& r) { return meets(d, r); })) {
            winner = e;
            target = s;
            break;
        }
    }
    const auto reachable = [&](const Species& to) { return (!rank || to.stage <= rank->max_stage) && fits(to); };
    // no path met at its full price that it can take now: where its personality pulls it, for less (personality.hpp)
    if (leaning(d) && !(winner && !winner->is_default && reachable(*target)))
        for (const Evolution* e : g.candidates(d.species)) {
            const Species* s = g.species().find(e->to);
            if (s && pulled(d, *e, *s) && reachable(*s) &&
                std::all_of(e->requirements.begin(), e->requirements.end(),
                            [&](const Requirement& r) { return meets(d, eased(r)); }))
                return {Decision::Evolve, s->id};
        }
    const bool can_extend = !d.deadline_extended && extension(g, d.stage) > deadline_of(d, g.species());
    if (winner) {
        if (rank) {
            if (target->stage > rank->max_stage) {
                if (can_extend && (mode == CheckMode::Early || d.bond >= kBondToExtend)) return {Decision::Extend, ""};
                return {mode == CheckMode::Deadline ? Decision::Lose : Decision::None, ""};
            }
            if (!fits(*target)) return {Decision::Blocked, target->id};
        }
        return {Decision::Evolve, target->id};
    }
    if (mode == CheckMode::Early) return {};
    if (can_extend && d.bond >= kBondToExtend) return {Decision::Extend, ""};
    return {Decision::Lose, ""};
}

void take_best(Digimon& d, const Digimon& other, const GrowthData& g) {
    const Species* mine = g.species_for(d.species, d.stage);
    const Species* theirs = g.species_for(other.species, other.stage);
    if (g.rules().loaded && mine && theirs)
        for (Category c : kStats) {
            const StatRange a = g.range(*theirs, c), b = g.range(*mine, c);
            if (a.max <= a.min) continue;
            const int64_t place = std::clamp<int64_t>(stat(other, c), a.min, a.max) - a.min;
            const int64_t v = b.min + place * (int64_t(b.max) - b.min) / (int64_t(a.max) - a.min);
            if (v > stat(d, c)) set_stat(d, c, v);
        }
    d.hp = d.max_hp;
    d.tp = d.max_tp;
}

void evolve(Farm& f, uint32_t index, const std::string& to, const GrowthData& g, std::vector<Event>& events, bool fused) {
    Digimon& d = f.digimon[index];
    const Species* target = g.species().find(to);
    if (!target) return;
    const Species* old = g.species_for(d.species, d.stage);
    if (g.rules().loaded && old) {
        const uint32_t old_max_hp = d.max_hp, old_max_tp = d.max_tp;
        for (Category c : kStats) {
            const StatRange a = g.range(*old, c), b = g.range(*target, c);
            const int64_t place = std::clamp<int64_t>(stat(d, c), a.min, a.max) - a.min;
            int64_t v = b.min + (a.max > a.min ? place * (int64_t(b.max) - b.min) / (int64_t(a.max) - a.min) : 0);
            if (c == Category::Hp) v = std::max<int64_t>(b.min, v - v % 10);
            set_stat(d, c, v);
        }
        d.hp = old_max_hp ? uint32_t(uint64_t(d.max_hp) * d.hp / old_max_hp) : d.max_hp;
        d.tp = old_max_tp ? uint32_t(uint64_t(d.max_tp) * d.tp / old_max_tp) : d.max_tp;
    }
    const std::string from = d.species;
    d.species = target->id;
    d.stage = target->stage;
    d.care = target->care;
    d.unknown_species = false;
    d.satiety = std::min(d.satiety, target->care.max_satiety);
    d.stage_clock = d.since_waste = d.battles = d.wins = d.care_mistakes = 0;
    d.fierce /= 2;
    d.gentle /= 2;
    d.deadline_extended = false;
    d.deadline_override = 0;
    d.next_hunger = kHungerAfterMeal;
    // the game makes the record again (docs/rom-facts.md, "Evolução"): it comes out well, and keeps the bond
    d.injured = d.sick = d.near_death = false;
    d.stress = d.fatigue = d.boost = d.protein_bites = 0;
    d.since_dirty = d.untreated = d.starving = d.dying = d.petting = 0;
    // the SP: one of the new species' three pairs, drawn after the evolution's other draws; a species without
    // battle data leaves them (invented: docs/desenho-remake-batalha.md, decision 9; the original's rule was not
    // found, docs/rom-facts.md "Natureza")
    if (target->battle) {
        Rng rng{f.rng};
        d.sp = target->battle->sp_pairs[rng.below(3)];
        if (d.legacy_sp && d.sp[0] != d.legacy_sp && d.sp[1] != d.legacy_sp) d.sp[d.sp[0] ? 1 : 0] = d.legacy_sp;
    }
    f.guide.see(target->id);
    if (!fused) f.guide.take(from, target->id);
    Event e{EventKind::Evolved, int32_t(index), f.clock.minutes};
    e.species = target->id;
    events.push_back(e);
}

void lose(Farm& f, uint32_t index, const GrowthData& g, std::vector<Event>& events) {
    const SpeciesTable& table = g.species();
    Digimon& d = f.digimon[index];
    const uint32_t generation = std::min(d.generation + 1, kMaxGeneration);
    const uint32_t want = std::min(generation, kLastEgg);
    const Species* egg = nullptr;
    for (const Species& s : table.all())
        if (s.stage == 0 && s.index == want) {
            egg = &s;
            break;
        }
    if (!egg) egg = table.first_of_stage(0);
    Digimon fresh;
    fresh.species = egg ? egg->id : d.species;
    fresh.care = egg ? egg->care : d.care;
    fresh.generation = generation;
    fresh.nature = d.nature;  // ov018 makes the new record with the old +0x18 (arm9:0x020618E8's nature argument)
    const Species* old = table.find(d.species);
    if (d.stage == 0) fresh.legacy = d.legacy;
    else if (old && g.rules().loaded)
        for (size_t k = 0; k < std::size(kStats); k++) fresh.legacy[k] = legacy_of(stat(d, kStats[k]), g.range(*old, kStats[k]));
    fresh.legacy_sp = d.legacy_sp;
    for (size_t k = d.sp.size(); k-- > 0;)
        if (d.sp[k] && d.sp[k] != d.legacy_sp) fresh.legacy_sp = d.sp[k];  // its own first
    const uint32_t day = day_of_year(f.clock);
    fresh.hatch_at = day + 1 == kDaysPerYear ? kDayStart : (day + 1) * kMinutesPerDay + kDayStart;
    d = fresh;
    Event e{EventKind::Lost, int32_t(index), f.clock.minutes};
    e.species = d.species;
    events.push_back(e);
}

std::optional<Clock> deadline_at(const Farm& f, uint32_t index, const SpeciesTable& table) {
    if (index >= f.digimon.size()) return std::nullopt;
    const uint32_t deadline = deadline_of(f.digimon[index], table);
    if (deadline == 0) return std::nullopt;
    Clock c = f.clock;
    uint64_t clock = f.digimon[index].stage_clock;
    auto checked = [&] { return clock > deadline && minute_of_day(c) >= kDayStart && minute_of_day(c) <= kLastCheck; };
    if (checked()) return c;
    // Ticks a day gives from 07:00 up to 21:30 (07:01 does not tick), and up to 22:00.
    constexpr uint32_t kTicksToLastCheck = (kLastCheck - 1 - (kDayStart + 3)) / 2 + 1;
    constexpr uint32_t kTicksInADay = (kDayEnd - kDayStart) / 2 - 1;
    for (uint32_t days = 0; days < kMaxDays;) {
        if (minute_of_day(c) == kDayStart && clock + kTicksToLastCheck <= deadline) {
            days += advance(c, kDayEnd - kDayStart).days_started;  // a whole day that cannot reach it
            clock += kTicksInADay + kNightCounters;
        } else {
            const ClockStep s = advance(c, 1);
            days += s.days_started;
            if (s.days_started) clock += kNightCounters;
            else if (is_tick_minute(c)) clock++;
        }
        if (checked()) return c;
    }
    return std::nullopt;
}

void early_check(Farm& f, const GrowthData& g, std::vector<Event>& events) {
    const uint32_t minute = minute_of_day(f.clock);
    if (minute < kDayStart || minute > kLastCheck || f.early_check_day == today(f.clock)) return;
    f.early_check_day = today(f.clock);
    for (size_t i = 0; i < f.digimon.size(); i++)
        apply(f, uint32_t(i), decide(f, uint32_t(i), CheckMode::Early, g), g, true, events);
}

void grow_minute(Farm& f, const GrowthData& g, bool day_started, std::vector<Event>& events) {
    if (day_started) {
        for (size_t i = 0; i < f.digimon.size(); i++)
            if (f.digimon[i].stage == 0 && f.digimon[i].hatch_at <= f.clock.minutes) hatch(f, uint32_t(i), g, events);
        early_check(f, g, events);
    }
    const uint32_t minute = minute_of_day(f.clock);
    if (minute > kLastCheck) return;
    for (size_t i = 0; i < f.digimon.size(); i++) {
        const Digimon& d = f.digimon[i];
        const uint32_t deadline = deadline_of(d, g.species());
        if (deadline == 0 || d.stage_clock <= deadline) continue;
        apply(f, uint32_t(i), decide(f, uint32_t(i), CheckMode::Deadline, g), g, minute % 60 == 0, events);
    }
}

uint64_t capacity_taken(const Farm& f, const GrowthData& g) {
    uint64_t taken = 0;
    for (const Digimon& d : f.digimon)
        if (const Species* s = g.species_for(d.species, d.stage)) taken += s->size;
    return taken;
}

uint32_t capacity_of(const Farm& f, const GrowthData& g) {
    const Rules& rules = g.rules();
    if (!rules.loaded || rules.ranks.empty()) return std::numeric_limits<uint32_t>::max();
    return rules.ranks[std::min<size_t>(f.rank, rules.ranks.size() - 1)].capacity;
}

}  // namespace remake::core
