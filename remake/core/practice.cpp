#include "practice.hpp"

#include <algorithm>

#include "rng.hpp"

namespace remake::core {

namespace {

// The end of a battle of kPracticeKind: apply_side leaves alone whoever is not the farm's (digimon -1).
CommandResult close(Farm& f, const GrowthData& growth, const BattleSetup& setup, const BattleResult& result,
                    std::vector<Digimon>* after_rewards) {
    CommandResult out;
    Rng{f.rng}.next();  // the battle's seed
    apply_side(f, kPracticeKind, setup.round, result.player, result.player_won, out.events);
    apply_side(f, kPracticeKind, setup.round, result.rival, !result.player_won, out.events);
    std::vector<int32_t> fighters;
    for (const FighterEnd& p : result.player) fighters.push_back(p.digimon);
    for (const FighterEnd& p : result.rival) fighters.push_back(p.digimon);
    injury_at_home(f, fighters);
    if (after_rewards) {
        after_rewards->clear();
        for (const auto& side : setup.sides)
            for (const Combatant& c : side)
                after_rewards->push_back(c.digimon >= 0 && size_t(c.digimon) < f.digimon.size()
                                             ? f.digimon[size_t(c.digimon)]
                                             : Digimon{});
    }
    home_after_battle(f, growth, result.ticks, out.events);
    return out;
}

// An index twice (Repeated), then each Digimon's own refusal, in order.
EntryRefusal members_refusal(const Farm& f, const BattleData& data, const std::vector<uint32_t>& team) {
    for (size_t k = 0; k < team.size(); k++)
        if (std::find(team.begin(), team.begin() + k, team[k]) != team.begin() + k) return EntryRefusal::Repeated;
    for (const uint32_t i : team)
        if (const EntryRefusal why = digimon_refusal(f, data, i, kFirstBattleStage, kPracticeMaxStage);
            why != EntryRefusal::None)
            return why;
    return EntryRefusal::None;
}

std::vector<uint32_t> team_of(const std::vector<Combatant>& side) {
    std::vector<uint32_t> out;
    for (const Combatant& c : side)
        if (c.digimon >= 0) out.push_back(uint32_t(c.digimon));
    return out;
}

}  // namespace

EntryRefusal can_practice(const Farm& f, const BattleData& data, const std::vector<uint32_t>& blue,
                          const std::vector<uint32_t>& red, uint32_t field) {
    if (!data.loaded()) return EntryRefusal::NoData;
    if (blue.empty() || red.empty()) return EntryRefusal::NoTeam;
    if (blue.size() > kPracticeTeam || red.size() > kPracticeTeam) return EntryRefusal::TooMany;
    std::vector<uint32_t> both = blue;
    both.insert(both.end(), red.begin(), red.end());
    if (const EntryRefusal why = members_refusal(f, data, both); why != EntryRefusal::None) return why;
    if (field >= data.tables().fields) return EntryRefusal::NoSuchField;
    return EntryRefusal::None;
}

std::optional<BattleSetup> prepare_practice(const Farm& f, const BattleData& data, const std::vector<uint32_t>& blue,
                                            const std::vector<uint32_t>& red,
                                            const std::vector<Strategy>& blue_strategies,
                                            const std::vector<Strategy>& red_strategies, uint32_t field,
                                            EntryRefusal& why) {
    why = can_practice(f, data, blue, red, field);
    if (why != EntryRefusal::None) return std::nullopt;
    BattleSetup s;
    uint64_t peek = f.rng;  // decision 10 of b1: the seed is the farm generator's next draw, taken by the end
    s.seed = Rng{peek}.next();
    s.sides[0] = player_side(f, blue, blue_strategies);
    s.sides[1] = player_side(f, red, red_strategies);
    s.kind = kPracticeKind;
    s.field = field;
    return s;
}

CommandResult finish_practice(Farm& f, const BattleData& data, const GrowthData& growth, const BattleSetup& setup,
                              const BattleResult& result, std::vector<Digimon>* after_rewards) {
    if (can_practice(f, data, team_of(setup.sides[0]), team_of(setup.sides[1]), setup.field) != EntryRefusal::None)
        return {Refusal::NotEntered, {}};
    return close(f, growth, setup, result, after_rewards);
}

EntryRefusal can_friend(const Farm& f, const BattleData& data, const std::vector<uint32_t>& team,
                        const std::vector<Combatant>& rivals, uint32_t field) {
    if (!data.loaded()) return EntryRefusal::NoData;
    if (team.empty()) return EntryRefusal::NoTeam;
    if (team.size() > kPracticeTeam) return EntryRefusal::TooMany;
    if (const EntryRefusal why = members_refusal(f, data, team); why != EntryRefusal::None) return why;
    if (rivals.empty() || rivals.size() > kPracticeTeam) return EntryRefusal::NoCode;
    if (field >= data.tables().fields) return EntryRefusal::NoSuchField;
    return EntryRefusal::None;
}

std::optional<BattleSetup> prepare_friend(const Farm& f, const BattleData& data, const std::vector<uint32_t>& team,
                                          const std::vector<Strategy>& strategies, const std::vector<Combatant>& rivals,
                                          uint32_t field, EntryRefusal& why) {
    why = can_friend(f, data, team, rivals, field);
    if (why != EntryRefusal::None) return std::nullopt;
    BattleSetup s;
    uint64_t peek = f.rng;  // as prepare_practice
    s.seed = Rng{peek}.next();
    s.sides[0] = player_side(f, team, strategies);
    s.sides[1] = rivals;
    for (Combatant& c : s.sides[1]) c.digimon = -1;
    s.kind = kPracticeKind;
    s.field = field;
    return s;
}

CommandResult finish_friend(Farm& f, const BattleData& data, const GrowthData& growth, const BattleSetup& setup,
                            const BattleResult& result, std::vector<Digimon>* after_rewards) {
    if (can_friend(f, data, team_of(setup.sides[0]), setup.sides[1], setup.field) != EntryRefusal::None)
        return {Refusal::NotEntered, {}};
    return close(f, growth, setup, result, after_rewards);
}

int32_t field_mark(const BattleData& data, const Digimon& d, uint32_t field) {
    const Species* s = data.species().find(data.species().resolve(d.species));
    if (!s || !s->battle) return 0;
    const auto& rows = data.tables().field_by_type;
    if (s->battle->type >= rows.size() || field >= rows[s->battle->type].size()) return 0;
    const int32_t v = rows[s->battle->type][field];
    return v > 0 ? 1 : v < 0 ? -1 : 0;
}

}  // namespace remake::core
