#include "titles.hpp"

#include "routine.hpp"

#include <algorithm>
#include <charconv>
#include <set>

#include "events.hpp"
#include "evolution.hpp"
#include "personality.hpp"

namespace remake::core {

namespace {

constexpr std::string_view kFreePrefix = "free:";
constexpr uint64_t kFreeListSalt = 0x6672656562617474ull;  // the date's generator for the free list
constexpr uint64_t kNatureSalt = 0x6e61747572650000ull;    // the opponents' natures, from the battle's seed
constexpr uint32_t kCounterTop = 999;                      // battles and wins (ov019:0x02115C90)
constexpr uint32_t kFatigueTop = 100, kFameTop = 100;
constexpr uint32_t kFatiguePerLoss = 10, kFatiguePerFall = 10;
constexpr uint32_t kCareMistakesTop = 7;  // the injury at home raises +0x45 only below 7 (arm9:0x0205F3F0)
constexpr uint32_t kDraw = 103;
constexpr uint32_t kClockFramesPerMinute = 25, kClockExtraFrames = 600;

// An offer as the tables have it: a title, or the models of a free team.
struct Resolved {
    const Title* title = nullptr;
    const EventData* event = nullptr;
    std::vector<std::string> models;
    const Challenge* challenge = nullptr;
    const Letter* letter = nullptr;  // the challenge's
    bool known() const { return title || event || challenge || !models.empty(); }
};

Resolved resolve(const Farm& f, const BattleData& data, std::string_view offer) {
    Resolved r;
    if (offer.substr(0, kFreePrefix.size()) == kFreePrefix) {
        const std::string_view digits = offer.substr(kFreePrefix.size());
        size_t k = 0;
        const auto [end, ec] = std::from_chars(digits.data(), digits.data() + digits.size(), k);
        if (digits.empty() || ec != std::errc() || end != digits.data() + digits.size()) return r;
        const FreeList list = free_list(f, data);
        if (k < list.singles.size()) r.models = {list.singles[k]};
        else if (k - list.singles.size() < list.triples.size())
            r.models.assign(list.triples[k - list.singles.size()].begin(), list.triples[k - list.singles.size()].end());
        return r;
    }
    r.title = data.title(offer);
    if (r.title && r.title->index >= kYearTitles) r.title = nullptr;  // the tutorial's battle (kYearTitles)
    if (!r.title) r.event = data.event(offer);
    if (r.title || r.event) return r;
    for (const Letter& l : f.mail.letters)
        if (l.challenge == offer && !offer.empty()) r.letter = &l;
    if (r.letter) r.challenge = data.challenge(offer);
    return r;
}

}  // namespace

bool title_today(const Farm& f, const Title& t) {
    return t.season == season(f.clock) && t.day == day_of_season(f.clock) + 1 && f.rank / 2 >= t.group;
}

bool won_this_year(const Farm& f, const Title& t) {
    return std::any_of(f.titles_won.begin(), f.titles_won.end(),
                       [&](const TitleWin& w) { return w.id == t.id && w.year == f.clock.year; });
}

namespace {

Offer offer_of(const Farm& f, const BattleData& data, const std::string& id, const Resolved& r) {
    Offer o;
    o.id = id;
    if (r.event) {
        // ov010:0x02119950: no fee, up to three of stage 2 or more
        const EventData& e = *r.event;
        o.event = true;
        o.name = e.name;
        o.prize = e.prize;
        o.team_size = e.team_size;
        o.opponents = e.team_size;
        o.min_stage = kFirstBattleStage;
        o.max_stage = 6;
        o.field = e.field;
        o.rounds = uint32_t(e.rounds.size());
        return o;
    }
    if (r.title) {
        const Title& t = *r.title;
        o.title = true;
        o.name = t.name;
        o.fee = t.fee;
        o.prize = t.prize;
        o.team_size = t.team_size;
        o.opponents = t.opponents;
        o.min_stage = std::max(kFirstBattleStage, t.min_stage);
        o.max_stage = t.max_stage;
        o.field = t.field;
        o.won_this_year = won_this_year(f, t);
        return o;
    }
    if (r.challenge) {
        // arm9:0x0208BB74: a free battle's kind, one round, the attachment's prize; up to three of stage 2 or more
        o.challenge = true;
        o.name = r.challenge->name;
        o.prize = r.challenge->prize;
        o.opponents = uint32_t(r.challenge->team.size());
        o.min_stage = kFirstBattleStage;
        o.field = r.letter->field;
        return o;
    }
    for (const std::string& m : r.models) {
        const FreeModel* model = data.free_model(m);
        o.name += (o.name.empty() ? "" : " / ") + (model ? model->name : m);
    }
    o.prize = data.free_prize(r.models);
    o.team_size = o.opponents = uint32_t(r.models.size());  // a "3 VS 3" also takes one (rom-facts, "Títulos")
    o.min_stage = kFirstBattleStage;
    o.field = data.free_field();
    return o;
}

Combatant combatant(const TeamMember& m) {
    Combatant c;
    c.species = m.species;
    c.hp = c.max_hp = m.hp;
    c.tp = c.max_tp = m.tp;
    c.attack = m.attack;
    c.defense = m.defense;
    c.wisdom = m.wisdom;
    c.speed = m.speed;
    c.ap = m.ap;
    c.sp = m.sp;
    c.strategy = m.strategy;
    return c;
}

std::array<uint32_t, 5> won_by_group(const Farm& f, const BattleData& data) {
    // ov008:0x02114B48 marks each title won once and counts the marks by group
    std::array<uint32_t, 5> count{};
    std::set<std::string> seen;
    for (const TitleWin& w : f.titles_won) {
        if (!seen.insert(w.id).second) continue;
        if (const Title* t = data.title(w.id); t && t->group < count.size()) count[t->group]++;
    }
    return count;
}

// Every title below kYearTitles that the data has is marked won (each once, any year: ov008:0x02114B48 marks them).
bool every_year_title(const Farm& f, const BattleData& data) {
    return std::all_of(data.titles().begin(), data.titles().end(), [&](const Title& t) {
        return t.index >= kYearTitles || std::any_of(f.titles_won.begin(), f.titles_won.end(), [&](const TitleWin& w) {
                   return w.id == t.id;
               });
    });
}

}  // namespace

FreeList free_list(const Farm& f, const BattleData& data) {
    uint64_t state = kFreeListSalt ^ (uint64_t(f.clock.year) << 32) ^ day_of_year(f.clock);
    Rng rng{state};
    return data.draw_free_list(season(f.clock), rng);
}

std::vector<Offer> offers(const Farm& f, const BattleData& data) {
    std::vector<Offer> out;
    if (!data.loaded()) return out;
    for (const Title& t : data.titles())
        if (t.index < kYearTitles && title_today(f, t)) out.push_back(offer_of(f, data, t.id, Resolved{&t, nullptr, {}}));
    if (const EventData* e = todays_event(f, data)) out.push_back(offer_of(f, data, e->id, Resolved{nullptr, e, {}}));
    const FreeList list = free_list(f, data);
    for (size_t k = 0; k < list.singles.size() + list.triples.size(); k++) {
        const std::string id = std::string(kFreePrefix) + std::to_string(k);
        out.push_back(offer_of(f, data, id, resolve(f, data, id)));
    }
    return out;
}

std::optional<Offer> challenge_offer(const Farm& f, const BattleData& data, std::string_view id) {
    const Resolved r = resolve(f, data, id);
    if (!r.challenge) return std::nullopt;
    return offer_of(f, data, std::string(id), r);
}

EntryRefusal can_enter(const Farm& f, const BattleData& data, std::string_view offer,
                       const std::vector<uint32_t>& team) {
    if (!data.loaded()) return EntryRefusal::NoData;
    const Resolved r = resolve(f, data, offer);
    if (!r.known()) return EntryRefusal::NoSuchOffer;
    const Offer o = offer_of(f, data, std::string(offer), r);
    if (r.title) {
        if (!title_today(f, *r.title)) return EntryRefusal::NotToday;
        // ov010:0x02119E14: from 07:00 to before 15:10; the free battle at any hour of the played day
        const uint32_t minute = minute_of_day(f.clock);
        if (minute < r.title->start_minute || minute >= r.title->end_minute) return EntryRefusal::Closed;
    }
    if (r.event) {
        // ov010:0x02119950: the day, the window, then the classification the year's event asks
        if (todays_event(f, data) != r.event) return EntryRefusal::NotToday;
        const uint32_t minute = minute_of_day(f.clock);
        if (minute < kEventStart || minute >= kEventEnd) return EntryRefusal::Closed;
        if (f.classification < event_class(*r.event))
            return EntryRefusal::NotQualified;
    }
    if (team.empty()) return EntryRefusal::NoTeam;
    if (team.size() > o.team_size) return EntryRefusal::TooMany;
    for (size_t k = 0; k < team.size(); k++)
        if (std::find(team.begin(), team.begin() + k, team[k]) != team.begin() + k) return EntryRefusal::Repeated;
    for (const uint32_t i : team)
        if (const EntryRefusal why = digimon_refusal(f, data, i, o.min_stage, o.max_stage); why != EntryRefusal::None)
            return why;
    if (o.fee > f.money) return EntryRefusal::NoMoney;
    return EntryRefusal::None;
}

EntryRefusal digimon_refusal(const Farm& f, const BattleData& data, uint32_t i, uint32_t min_stage,
                             uint32_t max_stage) {
    if (i >= f.digimon.size()) return EntryRefusal::NoSuchDigimon;
    const Digimon& d = f.digimon[i];
    if (d.stage == 0) return EntryRefusal::IsEgg;
    if (d.injured || d.sick || d.near_death) return EntryRefusal::Unwell;
    if (d.resting) return EntryRefusal::Resting;
    if (d.stage < min_stage || d.stage > max_stage) return EntryRefusal::Stage;
    const Species* s = data.species().find(data.species().resolve(d.species));
    if (!s || !s->battle) return EntryRefusal::NoBattleData;
    return EntryRefusal::None;
}

std::optional<BattleSetup> prepare(const Farm& f, const BattleData& data, std::string_view offer,
                                   const std::vector<uint32_t>& team, const std::vector<Strategy>& strategies,
                                   EntryRefusal& why) {
    why = can_enter(f, data, offer, team);
    if (why != EntryRefusal::None) return std::nullopt;
    const Resolved r = resolve(f, data, offer);
    if (r.event) {  // through the event's run (events.hpp)
        why = EntryRefusal::NoSuchOffer;
        return std::nullopt;
    }
    BattleSetup s;
    uint64_t peek = f.rng;  // decision 10: the seed is the farm generator's next draw, taken by finish
    s.seed = Rng{peek}.next();
    s.sides[0] = player_side(f, team, strategies);
    if (r.title) {
        add_opponents(s, r.title->team);
        s.field = r.title->field;
        s.kind = r.title->kind;
    } else if (r.challenge) {
        add_opponents(s, r.challenge->team);
        s.field = r.letter->field;
        s.kind = r.challenge->kind;
    } else {
        std::vector<TeamMember> members;
        for (const std::string& id : r.models)
            if (const FreeModel* m = data.free_model(id)) members.push_back(m->member);
        add_opponents(s, members);
        s.field = data.free_field();
        s.kind = data.free_kind();
    }
    return s;
}

std::vector<Combatant> player_side(const Farm& f, const std::vector<uint32_t>& team,
                                   const std::vector<Strategy>& strategies) {
    std::vector<Combatant> side;
    for (size_t k = 0; k < team.size(); k++) {
        if (team[k] >= f.digimon.size()) continue;
        const Digimon& d = f.digimon[team[k]];
        Combatant c;
        c.species = d.species;
        c.digimon = int32_t(team[k]);
        // every battle starts with the HP full and the TP as it is (remake/tools/battle_probe.py event, and a free
        // battle on the port: HP 100 of 320 written at the base became 320 when the battle began; TP 2 stayed 2)
        c.hp = d.max_hp;
        c.tp = d.tp;
        c.max_hp = d.max_hp;
        c.max_tp = d.max_tp;
        c.attack = d.attack;
        c.defense = d.defense;
        c.wisdom = d.wisdom;
        c.speed = d.speed;
        c.ap = {d.heat, d.cold, d.thunder, d.light, d.darkness};
        c.sp = d.sp;
        c.strategy = k < strategies.size() ? strategies[k] : Strategy::Normal;
        c.nature = d.nature;
        c.boost = d.boost;
        side.push_back(c);
    }
    return side;
}

void add_opponents(BattleSetup& s, const std::vector<TeamMember>& team) {
    uint64_t natures = s.seed ^ kNatureSalt;
    Rng nature{natures};
    for (const TeamMember& m : team) {
        Combatant c = combatant(m);
        c.nature = m.nature ? *m.nature : nature.below(kDraw) % 8;
        s.sides[1].push_back(c);
    }
}

void injury_at_home(Farm& f, const std::vector<int32_t>& digimon) {
    for (const int32_t i : digimon) {
        if (i < 0 || size_t(i) >= f.digimon.size()) continue;
        Digimon& d = f.digimon[size_t(i)];
        if (Rng{f.rng}.below(kDraw) % 100 < d.fatigue) {
            d.injured = true;
            if (d.care_mistakes < kCareMistakesTop) d.care_mistakes++;
        }
    }
}

void clock_away(Farm& f, uint32_t left_at, uint32_t ticks, AwayClock& away) {
    const uint32_t fought = battle_clock(ticks);
    away.left_at = left_at;
    away.units = away_units(left_at, fought, away.units);
    // nothing writes the records' counters in the battle: no tick, no hunger, no HP back (battle_probe.py rewards)
    away.days_started += advance(f.clock, fought).days_started;
}

void clock_away_minutes(Farm& f, uint32_t left_at, uint32_t minutes, AwayClock& away) {
    const uint32_t room = kDayEnd - std::min(left_at, kDayEnd);
    away.left_at = left_at;
    away.units = uint32_t(std::min<uint64_t>(uint64_t(away.units) + minutes, room));
    away.days_started += advance(f.clock, minutes).days_started;
}

std::vector<Event> back_at_base(Farm& f, const GrowthData& growth, const AwayClock& away) {
    std::vector<Event> events;
    for (size_t d = 0; d < f.digimon.size(); d++) pass_away(f, int32_t(d), away.units, events, &growth);
    if (away.days_started) {
        events.push_back(Event{EventKind::DayStarted, -1, f.clock.minutes});
        for (size_t d = 0; d < f.digimon.size(); d++) pass_night(f, int32_t(d), events, &growth);
        grow_minute(f, growth, true, events);
    }
    routine_missed(f, away.left_at, away.days_started > 0, events, growth);
    return events;
}

uint32_t battle_clock(uint32_t ticks) {
    return (ticks + kClockExtraFrames) / kClockFramesPerMinute;
}

uint32_t battle_minutes(uint32_t ticks) {
    return battle_clock(ticks) + kMinutesToBase;
}

uint32_t away_units(uint32_t left_at, uint32_t fought, uint32_t kept) {
    // ov019:0x02118340 [A]: cmp (fought + left_at + kept), (kDayEnd - left_at); strhi the latter, else kept + fought
    const uint32_t room = kDayEnd - std::min(left_at, kDayEnd);
    return fought + left_at + kept > room ? room : kept + fought;
}

std::vector<Event> come_home(Farm& f, const GrowthData& growth, uint32_t ticks) {
    AwayClock away;
    clock_away(f, minute_of_day(f.clock), ticks, away);
    return back_at_base(f, growth, away);
}

uint32_t fame_for(uint32_t kind, int32_t round) {
    switch (kind) {
        case 0: return round == 0 ? 3 : round == 1 ? 10 : 0;
        case 1: return 3;
        case 2: return 1;
        default: return 0;
    }
}

void apply_result(Farm& f, uint32_t kind, int32_t round, const BattleResult& r, std::vector<Event>& events) {
    apply_side(f, kind, round, r.player, r.player_won, events);
}

void apply_side(Farm& f, uint32_t kind, int32_t round, const std::vector<FighterEnd>& ends, bool won,
                std::vector<Event>& events) {
    for (const FighterEnd& p : ends) {
        if (p.digimon < 0 || size_t(p.digimon) >= f.digimon.size()) continue;
        Digimon& d = f.digimon[size_t(p.digimon)];
        // the HP and TP stay as the battle ended
        d.hp = uint32_t(std::clamp<int64_t>(p.hp, 0, d.max_hp));
        d.tp = uint32_t(std::clamp<int64_t>(p.tp, 0, d.max_tp));
        d.battles = std::min(d.battles + 1, kCounterTop);
        d.boost = d.protein_bites = 0;  // ov019:0x02115C90
        grow_fierce(d, won ? kFierceWin : kFierceLoss);
        if (p.fell || p.hp < 1) {
            d.hp = 1;
            d.fatigue = std::min(d.fatigue + kFatiguePerFall, kFatigueTop);
        }
        if (won) {
            d.wins = std::min(d.wins + 1, kCounterTop);
            d.bond = std::min(d.bond + fame_for(kind, round), kFameTop);
        } else {
            d.fatigue = std::min(d.fatigue + kFatiguePerLoss, kFatigueTop);
        }
        events.push_back({EventKind::Fought, p.digimon, f.clock.minutes, won ? 1 : 0});
    }
}

CommandResult finish(Farm& f, const BattleData& data, const GrowthData& growth, std::string_view offer,
                     const BattleSetup& setup, const BattleResult& result, std::vector<Digimon>* after_rewards) {
    std::vector<uint32_t> team;
    for (const Combatant& c : setup.sides[0])
        if (c.digimon >= 0) team.push_back(uint32_t(c.digimon));
    if (can_enter(f, data, offer, team) != EntryRefusal::None) return {Refusal::NotEntered, {}};
    const Resolved r = resolve(f, data, offer);
    if (r.event) return {Refusal::NotEntered, {}};  // through the event's run (events.hpp)
    CommandResult out;
    Rng{f.rng}.next();  // the battle's seed
    if (r.title) f.money -= r.title->fee;  // decision 5: the fee is saved with the result
    apply_result(f, setup.kind, setup.round, result, out.events);
    // the injury at home: one draw per fighter, injured when it falls below the fatigue (arm9:0x0205F3F0)
    std::vector<int32_t> fighters;
    for (const FighterEnd& p : result.player) fighters.push_back(p.digimon);
    injury_at_home(f, fighters);
    if (result.player_won) {
        f.money += r.title ? r.title->prize : r.challenge ? r.challenge->prize : data.free_prize(r.models);
        if (r.title) {
            f.titles_won.push_back({r.title->id, f.clock.year});
            Event won{EventKind::TitleWon, -1, f.clock.minutes};
            won.id = r.title->id;
            out.events.push_back(won);
            if (f.rank < kTopTitleRank) {
                const uint32_t rank = data.next_rank(f.rank, won_by_group(f, data));
                if (rank != f.rank) {
                    f.rank = rank;
                    out.events.push_back({EventKind::RankUp, -1, f.clock.minutes, int32_t(rank)});
                    // ov008:0x02114B48 (cmp r0, #4 at ov008:0x02114DC4): reaching rank 4 gives the preliminaries
                    if (rank == kQualifyingRank && f.classification < kQualifiersClass) {
                        f.classification = kQualifiersClass;
                        out.events.push_back({EventKind::Qualified, -1, f.clock.minutes, int32_t(kQualifiersClass)});
                    }
                }
            } else if (f.rank == kChampionRank && every_year_title(f, data)) {
                // docs/rom-facts.md, "Rank": at rank 8 with every title of the year won, rank 9
                f.rank = kAllTitlesRank;
                out.events.push_back({EventKind::RankUp, -1, f.clock.minutes, int32_t(kAllTitlesRank)});
            }
        }
    }
    if (r.challenge) std::erase_if(f.mail.letters, [&](const Letter& l) { return l.challenge == offer; });
    if (after_rewards) {
        after_rewards->clear();
        for (const Combatant& c : setup.sides[0])
            after_rewards->push_back(c.digimon >= 0 && size_t(c.digimon) < f.digimon.size() ? f.digimon[size_t(c.digimon)]
                                                                                              : Digimon{});
    }
    home_after_battle(f, growth, result.ticks, out.events);
    return out;
}

void home_after_battle(Farm& f, const GrowthData& growth, uint32_t ticks, std::vector<Event>& events) {
    // the battle's minutes, the base's pass over the counters when it opens, then the minutes at the base (HP comes back
    // only after 11 ticks of the new object: HP at home is HP at the result, battle_probe.py rewards)
    const auto home = come_home(f, growth, ticks);
    events.insert(events.end(), home.begin(), home.end());
    const auto later = f.step(kMinutesToBase, &growth);
    events.insert(events.end(), later.begin(), later.end());
}

}  // namespace remake::core
