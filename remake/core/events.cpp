#include "events.hpp"

#include <algorithm>

#include "calendar.hpp"

namespace remake::core {

const EventData* todays_event(const Farm& f, const BattleData& data) {
    if (season(f.clock) != kEventSeason || day_of_season(f.clock) + 1 != kEventDay) return nullptr;
    const uint32_t index = f.clock.year >= kChampionshipYear ? 1 : 0;
    for (const EventData& e : data.events())
        if (e.index == index) return &e;
    return nullptr;
}

uint32_t event_class(const EventData& e) {
    return e.index == 1 ? kChampionshipClass : kQualifiersClass;
}

uint32_t round_recovery(uint32_t max) {
    return 3 * (max / 10);
}

std::optional<EventRun> begin_event(const Farm& f, const BattleData& data, std::string_view offer,
                                    const std::vector<uint32_t>& team, const std::vector<Strategy>& strategies,
                                    EntryRefusal& why) {
    why = can_enter(f, data, offer, team);
    if (why != EntryRefusal::None) return std::nullopt;
    const EventData* e = data.event(offer);
    if (!e) {
        why = EntryRefusal::NoSuchOffer;
        return std::nullopt;
    }
    EventRun run;
    run.offer = e->id;
    run.event = e->index;
    run.team = team;
    run.strategies = strategies;
    run.away.left_at = run.left_at = minute_of_day(f.clock);  // ov018:0x021175D8 keeps it as the farm is left
    return run;
}

std::optional<BattleSetup> prepare_round(Farm& f, const BattleData& data, EventRun& run) {
    const EventData* e = data.event(run.offer);
    if (run.over || !e || run.round >= e->rounds.size() || e->rounds[run.round].empty()) return std::nullopt;
    const std::vector<EventTeam>& teams = e->rounds[run.round];
    // ov010:0x02118518: the round's team, the generator's draw mod the count (channel 0)
    if (!run.opponent) run.opponent = Rng{f.rng}.below(uint32_t(teams.size()));
    BattleSetup s;
    uint64_t peek = f.rng;  // as prepare: the seed is the generator's next draw, taken by finish_round
    s.seed = Rng{peek}.next();
    s.sides[0] = player_side(f, run.team, run.strategies);
    add_opponents(s, teams[*run.opponent].team);
    s.field = e->field;
    s.kind = e->kind;
    s.round = int32_t(e->index);  // +0xCE8: the fame of a won round (fame_for)
    return s;
}

CommandResult finish_round(Farm& f, const BattleData& data, const GrowthData& growth, EventRun& run,
                           const BattleSetup& setup, const BattleResult& result, std::vector<Digimon>* after_rewards) {
    const EventData* e = data.event(run.offer);
    if (run.over || !e) return {Refusal::NotEntered, {}};
    CommandResult out;
    Rng{f.rng}.next();  // the battle's seed
    apply_result(f, setup.kind, setup.round, result, out.events);  // ov019:0x02115C90
    clock_away(f, run.left_at, result.ticks, run.away);
    run.opponent.reset();
    if (result.player_won) {
        run.won++;
        run.round++;
        if (run.round < e->rounds.size()) {
            // ov019:0x02115C90: a round won with rounds ahead gives HP and TP back, up to the max
            for (const uint32_t i : run.team) {
                if (i >= f.digimon.size()) continue;
                Digimon& d = f.digimon[i];
                d.hp = std::min(d.max_hp, d.hp + round_recovery(d.max_hp));
                d.tp = std::min(d.max_tp, d.tp + round_recovery(d.max_tp));
            }
            if (after_rewards) *after_rewards = f.digimon;
            return out;
        }
    }
    const CommandResult end = end_event(f, data, growth, run, after_rewards);
    out.events.insert(out.events.end(), end.events.begin(), end.events.end());
    return out;
}

CommandResult end_event(Farm& f, const BattleData& data, const GrowthData& growth, EventRun& run,
                        std::vector<Digimon>* after_rewards) {
    const EventData* e = data.event(run.offer);
    if (run.over || !e) return {Refusal::NotEntered, {}};
    CommandResult out;
    std::vector<int32_t> team(run.team.begin(), run.team.end());
    injury_at_home(f, team);  // arm9:0x0205F3F0
    if (run.won == e->rounds.size()) {
        // ov008:0x02114B48, type 0 (the events' case at ov008 offset 0x20EC): the prize; the qualifiers give
        // classification 2, the championship classification 3 and rank 8; neither is lowered
        f.money += e->prize;
        const uint32_t classification = e->index == 1 ? kChampionClass : kChampionshipClass;
        if (f.classification < classification) {
            f.classification = classification;
            out.events.push_back({EventKind::Qualified, -1, f.clock.minutes, int32_t(classification)});
        }
        if (e->index == 1 && f.rank < kChampionRank) {
            f.rank = kChampionRank;
            out.events.push_back({EventKind::RankUp, -1, f.clock.minutes, int32_t(kChampionRank)});
        }
    }
    if (after_rewards) *after_rewards = f.digimon;
    const auto home = back_at_base(f, growth, run.away);
    out.events.insert(out.events.end(), home.begin(), home.end());
    const auto later = f.step(kMinutesToBase, &growth);
    out.events.insert(out.events.end(), later.begin(), later.end());
    run.over = true;
    return out;
}

}  // namespace remake::core
