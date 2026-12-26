// Entering a battle and its end (docs/plano-remake-batalha.md, task 12) with the battle fixture: the rewards and
// their limits, today's offers, every refusal in order, the free battle, the fee, prize, title and rank at the end,
// the battle's minutes through the night and a deadline, the counters the base moves at once when it opens after a
// battle, and the seed peeked from the farm's generator.
#include <algorithm>
#include <cstdio>
#include <string>

#include "battle_fixture.hpp"
#include "farm_json.hpp"
#include "titles.hpp"

static int failures = 0;
#define CHECK(cond)                                                                    \
    do {                                                                               \
        if (!(cond)) {                                                                 \
            std::fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond); \
            failures++;                                                                \
        }                                                                              \
    } while (0)

namespace {

using namespace remake::core;

constexpr uint32_t kDay = 1440;
constexpr uint32_t at_day(uint32_t day_of_year, uint32_t minute) { return day_of_year * kDay + minute; }
// spring day 3 (the Spring Cup), spring day 5 (the Rookie Cup), summer day 1 (the Summer Cup, group 1)
constexpr uint32_t kSpringCupDay = 2, kRookieCupDay = 4, kSummerCupDay = 8;

SpeciesTable table() {
    std::string error;
    auto t = SpeciesTable::load(growth_species_layer(1440, true), error);
    if (!t) std::fprintf(stderr, "species: %s\n", error.c_str());
    return *t;
}
BattleData data(const std::string& titles = titles_layer()) {
    std::string error;
    auto d = BattleData::load(battle_layer(), titles, table(), error);
    if (!d) std::fprintf(stderr, "battle data: %s\n", error.c_str());
    return *d;
}
// Koromon's default evolution needs care mistakes; numemon -> monzaemon has none.
const std::string kEvolutions = std::string(kGrowthEvolutions).replace(
    std::string(kGrowthEvolutions).rfind("]}"), 2,
    R"(, {"from": "numemon", "to": "monzaemon", "priority": 10, "default": true, "requirements": []}]})");
GrowthData growth() {
    std::string error;
    auto g = GrowthData::load(kEvolutions, "", kGrowthFacilities, growth_rules(), table(), error);
    if (!g) {
        std::fprintf(stderr, "growth: %s\n", error.c_str());
        std::abort();
    }
    return *g;
}

// The new game with its Botamon made a Koromon (0) and a Numemon added (1), 10 000 bits, at `minutes`.
Farm farm(uint32_t minutes = at_day(kSpringCupDay, 600)) {
    std::string error;
    const SpeciesTable t = table();
    Farm f = *new_game(t, error);
    Digimon& d = f.digimon[0];
    d.species = "koromon";
    d.stage = 2;
    d.hp = d.max_hp = 500;
    d.tp = d.max_tp = 50;
    d.attack = d.defense = d.wisdom = d.speed = 30;
    d.heat = d.cold = d.thunder = d.light = d.darkness = 30;
    d.sp = {1, 0};
    d.stage_clock = 0;
    apply_species(d, t);
    Digimon n = d;
    n.species = "numemon";
    n.stage = 3;
    apply_species(n, t);
    f.digimon.push_back(n);
    f.money = 10000;
    f.clock.minutes = minutes;
    return f;
}
BattleResult result(bool won, int32_t hp = 200, bool fell = false, uint32_t ticks = 1000, int32_t digimon = 0) {
    BattleResult r;
    r.player_won = won;
    r.ticks = ticks;
    r.player.push_back({digimon, fell ? 0 : hp, 10, fell});
    return r;
}
std::vector<EventKind> kinds(const std::vector<Event>& events) {
    std::vector<EventKind> k;
    for (const Event& e : events) k.push_back(e.kind);
    return k;
}

void test_rewards() {
    Farm f = farm();
    std::vector<Event> events;
    // a win in a title (kind 1): battles +1, wins +1, fame +3; HP and TP as the battle ended
    apply_result(f, 1, -1, result(true, 200), events);
    const Digimon& d = f.digimon[0];
    CHECK(d.battles == 1 && d.wins == 1 && d.renown == 3 && d.stress == 0 && d.hp == 200 && d.tp == 10);
    CHECK(events.size() == 1 && events[0].kind == EventKind::Fought && events[0].digimon == 0 &&
          events[0].outcome == 1);
    // a loss: stress +10, no win, no fame
    apply_result(f, 1, -1, result(false, 150), events);
    CHECK(d.battles == 2 && d.wins == 1 && d.renown == 3 && d.stress == 10 && d.hp == 150 && events[1].outcome == 0);
    // fallen in a loss: HP 1, +10 for the fall and +10 for the loss
    apply_result(f, 1, -1, result(false, 0, true), events);
    CHECK(d.hp == 1 && d.stress == 30 && d.battles == 3);
    // fallen in a win: HP 1, +10, and the win
    apply_result(f, 2, -1, result(true, 0, true), events);
    CHECK(d.hp == 1 && d.stress == 40 && d.wins == 2 && d.renown == 4);  // the free battle's fame is 1
    // Review Focus 5: the limits
    Farm g = farm();
    g.digimon[0].renown = 99;
    g.digimon[0].stress = 95;
    g.digimon[0].battles = g.digimon[0].wins = 999;
    apply_result(g, 1, -1, result(true, 0, true), events);
    CHECK(g.digimon[0].renown == 100 && g.digimon[0].stress == 100 && g.digimon[0].battles == 999 &&
          g.digimon[0].wins == 999);
    // the fame by kind
    CHECK(fame_for(0, 0) == 3 && fame_for(0, 1) == 10 && fame_for(0, -1) == 0 && fame_for(1, -1) == 3 &&
          fame_for(2, -1) == 1 && fame_for(3, 0) == 0 && fame_for(5, 0) == 0);
    // a Digimon index the farm lacks is passed over
    Farm h = farm();
    const Farm before = h;
    std::vector<Event> none;
    apply_result(h, 1, -1, result(true, 200, false, 1000, 7), none);
    CHECK(h == before && none.empty());
}

void test_offers() {
    const BattleData d = data();
    Farm f = farm();
    std::vector<Offer> o = offers(f, d);
    const FreeList today = free_list(f, d);
    const size_t teams = today.singles.size() + today.triples.size();
    CHECK(teams > 0 && o.size() == 1 + teams);
    CHECK(o[0].id == "title_0" && o[0].title && o[0].name == "Spring Cup" && o[0].fee == 100 && o[0].prize == 1000 &&
          o[0].team_size == 3 && o[0].min_stage == 2 && o[0].field == 1 && !o[0].won_this_year);
    CHECK(o[1].id == "free:0" && !o[1].title && o[1].fee == 0 && o[1].opponents == 1 &&
          o[1].prize == d.free_prize({today.singles[0]}) && o[1].min_stage == kFirstBattleStage);
    CHECK(o.back().id == "free:" + std::to_string(teams - 1) && o.back().opponents == 3);
    // the same list all day, another the next day
    Farm later = f;
    later.clock.minutes += 300;
    CHECK(free_list(later, d) == today && offers(later, d) == o);
    // another day: only the free battle
    f.clock.minutes = at_day(kSpringCupDay + 1, 600);
    o = offers(f, d);
    CHECK(!o.empty() && std::none_of(o.begin(), o.end(), [](const Offer& x) { return x.title; }));
    // a group 1 title needs rank 2 (rank / 2 >= group)
    f.clock.minutes = at_day(kSummerCupDay, 600);
    CHECK(!offers(f, d).front().title);
    f.rank = 2;
    CHECK(offers(f, d).front().id == "title_2");
    // won this year
    Farm w = farm();
    w.titles_won = {{"title_0", 0}};
    CHECK(offers(w, d)[0].won_this_year);
    w.titles_won = {{"title_0", 1}};
    CHECK(!offers(w, d)[0].won_this_year);
    // no data: nothing
    std::string error;
    CHECK(offers(farm(), *BattleData::load("", "", table(), error)).empty());
    // the table's index 61 is the tutorial's battle, not a title of the year (rom-facts "Títulos"): on its day it is
    // neither offered nor entered
    std::string with_tutorial = titles_layer();
    const std::string tutorial = R"({"id": "title_61", "index": 61, "name": "Tutorial Match", "group": 0,
        "season": 0, "day": 3, "start_minute": 420, "end_minute": 910, "team_size": 3, "opponents": 1,
        "min_stage": 2, "max_stage": 6, "field": 9, "fee": 0, "prize": 2500, "kind": 1,
        "team": [)" + battle_member("andromon", 9) + "]}, ";
    with_tutorial.insert(with_tutorial.find("\"titles\": [") + 11, tutorial);
    const BattleData td = (data)(with_tutorial);  // (data): not std::data by ADL
    CHECK(td.title("title_61") != nullptr);
    const std::vector<Offer> spring = offers(farm(), td);
    CHECK(std::none_of(spring.begin(), spring.end(), [](const Offer& x) { return x.id == "title_61"; }) &&
          spring.size() == offers(farm(), d).size());
    CHECK(can_enter(farm(), td, "title_61", {0}) == EntryRefusal::NoSuchOffer);
}

void test_refusals() {
    // Review Focus 3: each refusal, in the order given, and the farm unchanged
    const BattleData d = data();
    std::string error;
    const BattleData none = *BattleData::load("", "", table(), error);
    const auto refused = [&](const Farm& f, const BattleData& with, std::string_view offer,
                             const std::vector<uint32_t>& team, EntryRefusal why) {
        const Farm before = f;
        EntryRefusal got = EntryRefusal::None;
        const bool ok = can_enter(f, with, offer, team) == why && !prepare(f, with, offer, team, {}, got) &&
                        got == why && f == before;
        if (!ok) std::fprintf(stderr, "  expected refusal %d for %s\n", int(why), std::string(offer).c_str());
        return ok;
    };
    const Farm f = farm();
    CHECK(refused(f, none, "title_0", {0}, EntryRefusal::NoData));
    CHECK(refused(f, d, "title_99", {0}, EntryRefusal::NoSuchOffer));
    CHECK(refused(f, d, "free:999", {0}, EntryRefusal::NoSuchOffer));
    CHECK(refused(f, d, "free", {0}, EntryRefusal::NoSuchOffer));
    CHECK(refused(f, d, "title_1", {}, EntryRefusal::NotToday));  // before the empty team
    Farm late = f;
    late.clock.minutes = at_day(kSpringCupDay, 910);  // 15:10: closed
    CHECK(refused(late, d, "title_0", {}, EntryRefusal::Closed));
    Farm early = f;
    early.clock.minutes = at_day(kSpringCupDay, 419);
    CHECK(refused(early, d, "title_0", {0}, EntryRefusal::Closed));
    CHECK(can_enter(late, d, "free:0", {0}) == EntryRefusal::None);  // the free battle has no hours
    CHECK(refused(f, d, "title_0", {}, EntryRefusal::NoTeam));
    Farm rookie = farm(at_day(kRookieCupDay, 600));
    CHECK(refused(rookie, d, "title_1", {1, 0}, EntryRefusal::TooMany));
    CHECK(refused(f, d, "title_0", {0, 0}, EntryRefusal::Repeated));
    CHECK(refused(f, d, "title_0", {0, 5}, EntryRefusal::NoSuchDigimon));
    Farm egg = f;
    egg.digimon[0].stage = 0;
    CHECK(refused(egg, d, "title_0", {0}, EntryRefusal::IsEgg));
    for (int k = 0; k < 3; k++) {
        Farm unwell = f;
        (k == 0 ? unwell.digimon[1].injured : k == 1 ? unwell.digimon[1].sick : unwell.digimon[1].near_death) = true;
        CHECK(refused(unwell, d, "title_0", {0, 1}, EntryRefusal::Unwell));
    }
    Farm resting = f;
    resting.digimon[0].resting = true;
    CHECK(refused(resting, d, "title_0", {0}, EntryRefusal::Resting));
    CHECK(refused(rookie, d, "title_1", {0}, EntryRefusal::Stage));  // a Baby II in the Rookie Cup
    Farm baby = f;
    baby.digimon[0].species = "botamon";
    baby.digimon[0].stage = 1;
    CHECK(refused(baby, d, "free:0", {0}, EntryRefusal::Stage));  // stage 1 never fights
    Farm unknown = f;
    unknown.digimon[1].species = "ghostmon";
    apply_species(unknown.digimon[1], table());
    CHECK(refused(unknown, d, "title_0", {0, 1}, EntryRefusal::NoBattleData));
    Farm poor = f;
    poor.money = 99;
    CHECK(refused(poor, d, "title_0", {0}, EntryRefusal::NoMoney));
    poor.digimon[0].injured = true;  // the Digimon before the money
    CHECK(refused(poor, d, "title_0", {0}, EntryRefusal::Unwell));
    // and an entry that passes
    CHECK(can_enter(f, d, "title_0", {0, 1}) == EntryRefusal::None);
    CHECK(can_enter(rookie, d, "title_1", {1}) == EntryRefusal::None);
}

void test_prepare() {
    const BattleData d = data();
    const Farm f = farm();
    EntryRefusal why = EntryRefusal::NoData;
    const auto s = prepare(f, d, "title_0", {1, 0}, {Strategy::Special}, why);
    CHECK(s && why == EntryRefusal::None && f == farm());  // the farm does not change
    CHECK(s->sides[0].size() == 2 && s->sides[0][0].digimon == 1 && s->sides[0][1].digimon == 0);
    CHECK(s->sides[0][0].species == "numemon" && s->sides[0][0].strategy == Strategy::Special &&
          s->sides[0][1].strategy == Strategy::Normal && s->sides[0][1].sp == (std::array<uint32_t, 2>{1, 0}));
    CHECK(s->sides[0][1].hp == 500 && s->sides[0][1].tp == 50 && s->sides[0][1].attack == 30 &&
          s->sides[0][1].ap == (std::array<int32_t, 5>{30, 30, 30, 30, 30}) && s->sides[0][1].nature == 3);
    // the opponents from the table: koromon, tokomon and pagumon with hp 300 + 10k
    CHECK(s->sides[1].size() == 3 && s->sides[1][0].species == "koromon" && s->sides[1][2].species == "pagumon" &&
          s->sides[1][2].hp == 320 && s->sides[1][2].max_hp == 320 && s->sides[1][0].digimon == -1);
    CHECK(s->field == 1 && s->kind == 1);
    // the seed: twice the same, the farm's generator untouched; a Battle starts from it
    const auto again = prepare(f, d, "title_0", {1, 0}, {Strategy::Special}, why);
    CHECK(again && again->seed == s->seed && again->sides[1][0].nature == s->sides[1][0].nature);
    std::string error;
    CHECK(Battle::start(*s, d, growth().rules(), error));
    // the free battle: today's first single
    const auto free = prepare(f, d, "free:0", {0}, {}, why);
    CHECK(free && free->kind == 2 && free->field == 2 && free->sides[1].size() == 1);
}

// Every battle starts with the HP full and the TP as it is (remake/tools/battle_probe.py event and a free battle on the
// port: HP 100 of 320 written at the base became 320 when the battle began, TP 2 stayed 2).
void test_a_battle_starts_with_full_hp() {
    const BattleData d = data();
    Farm f = farm();
    f.digimon[0].hp = 1;
    f.digimon[0].tp = 7;
    EntryRefusal why = EntryRefusal::NoData;
    const auto s = prepare(f, d, "title_0", {0}, {}, why);
    CHECK(s && s->sides[0][0].hp == 500 && s->sides[0][0].max_hp == 500 && s->sides[0][0].tp == 7);
    const auto free = prepare(f, d, "free:0", {0}, {}, why);
    CHECK(free && free->sides[0][0].hp == 500 && free->sides[0][0].tp == 7);
    CHECK(f.digimon[0].hp == 1);  // the farm's record keeps its HP until the battle's end writes it
}

void test_finish_title() {
    const BattleData d = data();
    const GrowthData g = growth();
    EntryRefusal why;
    Farm f = farm();
    const uint64_t rng_before = f.rng;
    const BattleSetup s = *prepare(f, d, "title_0", {0}, {}, why);
    CommandResult r = finish(f, d, g, "title_0", s, result(true, 200, false, 1000));
    CHECK(r.refusal == Refusal::None);
    // the fee and the prize, the title, the events in order, the minutes
    CHECK(f.money == 10000 - 100 + 1000 && f.titles_won == (std::vector<TitleWin>{{"title_0", 0}}));
    CHECK(r.events.size() >= 2 && r.events[0].kind == EventKind::Fought && r.events[0].outcome == 1 &&
          r.events[1].kind == EventKind::TitleWon && r.events[1].id == "title_0");
    CHECK(battle_minutes(1000) == (1000 + 600) / 25 + 19 && f.clock.minutes == at_day(kSpringCupDay, 600) + 83);
    CHECK(f.digimon[0].battles == 1 && f.digimon[0].wins == 1 && f.digimon[0].renown == 3);
    CHECK(f.rng != rng_before && f.rank == 0);  // one title of group 0: the rank needs two
    // the base does not run while they are away: HP comes home as the battle left it (battle_probe.py rewards); the
    // base's new object counts the 10 ticks of 664..683, one short of a step
    CHECK(f.digimon[0].hp == 200 && f.digimon[0].regen_ticks == 10);
    // the stage clock: the battle's 64 units when the base opens (64 + 600 stays under 1320 - 600), then 10 ticks
    CHECK(away_units(600, 64) == 64 && f.digimon[0].stage_clock == 64 + 10);
    // the next battle gets another seed
    const BattleSetup next = *prepare(f, d, "free:0", {0}, {}, why);
    CHECK(next.seed != s.seed);
    // a loss: the fee only, no title
    Farm l = farm();
    const BattleSetup ls = *prepare(l, d, "title_0", {0}, {}, why);
    r = finish(l, d, g, "title_0", ls, result(false, 100));
    CHECK(l.money == 10000 - 100 && l.titles_won.empty() &&
          std::none_of(r.events.begin(), r.events.end(), [](const Event& e) { return e.kind == EventKind::TitleWon; }));
    CHECK(l.digimon[0].stress == 10);
    // the rank rises at the fixture's thresholds: the second title of group 0 makes rank 1, once
    Farm k = farm(at_day(kSpringCupDay, 600));
    k.titles_won = {{"title_1", 0}};
    r = finish(k, d, g, "title_0", *prepare(k, d, "title_0", {0}, {}, why), result(true));
    std::vector<EventKind> rk = kinds(r.events);
    CHECK(k.rank == 1 && std::count(rk.begin(), rk.end(), EventKind::RankUp) == 1);
    const auto up = std::find_if(r.events.begin(), r.events.end(), [](const Event& e) {
        return e.kind == EventKind::RankUp;
    });
    CHECK(up != r.events.end() && up->outcome == 1);
    // winning the same title again does not count twice
    k.clock.minutes = at_day(kSpringCupDay, 700);
    r = finish(k, d, g, "title_0", *prepare(k, d, "title_0", {0}, {}, why), result(true));
    rk = kinds(r.events);
    CHECK(k.rank == 1 && std::find(rk.begin(), rk.end(), EventKind::RankUp) == rk.end());
    // Review Focus 5: rank 7 stays 7
    Farm top = farm();
    top.rank = 7;
    top.titles_won = {{"title_1", 0}};
    r = finish(top, d, g, "title_0", *prepare(top, d, "title_0", {0}, {}, why), result(true));
    CHECK(top.rank == 7);
    // an entry that no longer passes is refused and changes nothing
    Farm gone = farm();
    const BattleSetup gs = *prepare(gone, d, "title_0", {0}, {}, why);
    gone.money = 10;
    const Farm before = gone;
    r = finish(gone, d, g, "title_0", gs, result(true));
    CHECK(r.refusal == Refusal::NotEntered && r.events.empty() && gone == before);
}

// docs/plano-remake-campeonato.md, task 4: reaching rank 4 gives the preliminaries (ov008:0x02114B48). The fixture's
// steps get a fourth one, rank 3 -> 4 at one title of group 1 (the Summer Cup).
void test_rank_four_qualifies() {
    const BattleData d = data(replace_once(titles_layer(), "{\"group\": 1, \"titles\": 1}]",
                                           "{\"group\": 1, \"titles\": 1}, {\"group\": 1, \"titles\": 1}]"));
    const GrowthData g = growth();
    EntryRefusal why;
    Farm f = farm(at_day(kSummerCupDay, 600));
    f.rank = 3;
    CommandResult r = finish(f, d, g, "title_2", *prepare(f, d, "title_2", {0}, {}, why), result(true));
    CHECK(f.rank == 4 && f.classification == 1);
    const auto up = std::find_if(r.events.begin(), r.events.end(), [](const Event& e) {
        return e.kind == EventKind::RankUp;
    });
    CHECK(up != r.events.end() && up + 1 != r.events.end() && (up + 1)->kind == EventKind::Qualified &&
          (up + 1)->outcome == 1);
    // already qualified for the championship: it stays 2, no event
    Farm two = farm(at_day(kSummerCupDay, 600));
    two.rank = 3;
    two.classification = 2;
    r = finish(two, d, g, "title_2", *prepare(two, d, "title_2", {0}, {}, why), result(true));
    CHECK(two.rank == 4 && two.classification == 2 &&
          std::none_of(r.events.begin(), r.events.end(), [](const Event& e) { return e.kind == EventKind::Qualified; }));
}

// At rank 8 the win that completes the year's titles (BattleData's titles below kYearTitles: 61 in the real layer, 3
// in the fixture; each counted once, as ov008:0x02114B48 marks them) raises the rank to 9 (docs/rom-facts.md, "Rank").
void test_rank_nine_with_every_title() {
    const BattleData d = data();
    const GrowthData g = growth();
    EntryRefusal why;
    Farm f = farm();
    f.rank = 8;
    f.titles_won = {{"title_1", 0}, {"title_2", 0}};
    CommandResult r = finish(f, d, g, "title_0", *prepare(f, d, "title_0", {0}, {}, why), result(true));
    const auto up = std::find_if(r.events.begin(), r.events.end(), [](const Event& e) {
        return e.kind == EventKind::RankUp;
    });
    CHECK(f.rank == 9 && up != r.events.end() && up->outcome == 9);
    // one title missing: it stays 8
    Farm missing = farm();
    missing.rank = 8;
    missing.titles_won = {{"title_1", 0}, {"title_1", 1}};
    finish(missing, d, g, "title_0", *prepare(missing, d, "title_0", {0}, {}, why), result(true));
    CHECK(missing.rank == 8);
    // every title, but not at rank 8: no jump to 9
    Farm seven = farm();
    seven.rank = 7;
    seven.titles_won = {{"title_1", 0}, {"title_2", 0}};
    finish(seven, d, g, "title_0", *prepare(seven, d, "title_0", {0}, {}, why), result(true));
    CHECK(seven.rank == 7);
}

void test_free_battle() {
    const BattleData d = data();
    const GrowthData g = growth();
    EntryRefusal why;
    Farm f = farm();
    const FreeList today = free_list(f, d);
    const std::string id = "free:" + std::to_string(today.singles.size());  // the first triple
    const BattleSetup s = *prepare(f, d, id, {0}, {}, why);
    CHECK(s.sides[1].size() == 3 && s.kind == 2);
    std::vector<std::string> team(today.triples[0].begin(), today.triples[0].end());
    const CommandResult r = finish(f, d, g, id, s, result(true));
    CHECK(r.refusal == Refusal::None && f.money == 10000 + d.free_prize(team) && f.titles_won.empty());
    CHECK(f.digimon[0].renown == 1);
}

void test_challenge() {
    // a letter's battle (docs/plano-remake-cartas.md, task 3): only with the letter in the box
    const BattleData d = data();
    const GrowthData g = growth();
    EntryRefusal why;
    Farm f = farm();
    CHECK(!challenge_offer(f, d, "challenge_103") && can_enter(f, d, "challenge_103", {0}) == EntryRefusal::NoSuchOffer);
    f.mail.letters = {Letter{3, 300}, Letter{125, 300}};
    f.mail.letters[1].challenge = "challenge_103";
    f.mail.letters[1].field = 2;
    const auto o = challenge_offer(f, d, "challenge_103");
    CHECK(o && o->challenge && !o->title && o->prize == 300 && o->fee == 0 && o->field == 2 && o->team_size == 3 &&
          o->opponents == 1 && o->name == "Challenge 103");
    CHECK(!challenge_offer(f, d, "title_0") && !challenge_offer(f, d, "free:0") && !challenge_offer(f, d, ""));
    for (const Offer& other : offers(f, d)) CHECK(!other.challenge);
    const BattleSetup s = *prepare(f, d, "challenge_103", {0}, {}, why);
    CHECK(s.field == 2 && s.kind == 2 && s.sides[1].size() == 1 && s.sides[1][0].species == "tokomon");
    // lost: nothing is paid and the letter goes too
    Farm lost = f;
    CHECK(finish(lost, d, g, "challenge_103", s, result(false)).refusal == Refusal::None);
    CHECK(lost.money == f.money && lost.mail.letters.size() == 1 && lost.mail.letters[0].record == 3);
    const uint32_t money = f.money;
    CHECK(finish(f, d, g, "challenge_103", s, result(true)).refusal == Refusal::None);
    CHECK(f.money == money + 300 && f.digimon[0].renown == 1 && f.titles_won.empty() && f.mail.letters.size() == 1);
    // once
    CHECK(finish(f, d, g, "challenge_103", s, result(true)).refusal == Refusal::NotEntered && f.money == money + 300);
}

void test_injury() {
    // stress 100: the draw mod 100 is always below it, so the fighter comes home injured (care mistakes +1)
    const BattleData d = data();
    const GrowthData g = growth();
    EntryRefusal why;
    Farm f = farm();
    f.digimon[0].stress = 90;  // the loss adds 10
    f.digimon[0].care_mistakes = 6;
    finish(f, d, g, "free:0", *prepare(f, d, "free:0", {0}, {}, why), result(false));
    CHECK(f.digimon[0].injured && f.digimon[0].care_mistakes == 7 && !f.digimon[1].injured);
    // stress 0 after a win: never
    Farm w = farm();
    finish(w, d, g, "free:0", *prepare(w, d, "free:0", {0}, {}, why), result(true));
    CHECK(!w.digimon[0].injured && w.digimon[0].care_mistakes == 0);
    // a care mistake count at 7 stays 7
    Farm c = farm();
    c.digimon[0].stress = 100;
    c.digimon[0].care_mistakes = 7;
    finish(c, d, g, "free:0", *prepare(c, d, "free:0", {0}, {}, why), result(true));
    CHECK(c.digimon[0].injured && c.digimon[0].care_mistakes == 7);
}

void test_night_and_deadline() {
    // Review Focus 4: a battle ending at 21:40 runs the night after the result
    const BattleData d = data();
    const GrowthData g = growth();
    EntryRefusal why;
    Farm f = farm(at_day(kSpringCupDay, 1300));
    const CommandResult r = finish(f, d, g, "free:0", *prepare(f, d, "free:0", {0}, {}, why), result(true));
    const auto k = kinds(r.events);
    const auto fought = std::find(k.begin(), k.end(), EventKind::Fought);
    const auto day = std::find(k.begin(), k.end(), EventKind::DayStarted);
    CHECK(fought != k.end() && day != k.end() && fought < day);
    CHECK(day_of_year(f.clock) == kSpringCupDay + 1);
    // a Rookie whose deadline falls in the battle's minutes evolves after the result, at the rank the battle gave:
    // Numemon -> Monzaemon needs stage 4, open at rank 2; winning the Rookie Cup with the Spring Cup won makes rank 2
    const std::string titles = replace_once(titles_layer(), R"({"group": 0, "titles": 3})",
                                            R"({"group": 0, "titles": 2})");
    const BattleData d2 = data(titles);
    Farm e = farm(at_day(kRookieCupDay, 600));
    e.rank = 1;
    e.titles_won = {{"title_0", 0}};
    e.digimon[1].stage_clock = g.species().find("numemon")->deadline - 5;
    const uint32_t battles_before = e.digimon[1].battles;
    std::vector<Digimon> after_rewards;
    const CommandResult won = finish(e, d2, g, "title_1", *prepare(e, d2, "title_1", {1}, {}, why),
                                     result(true, 200, false, 1000, 1), &after_rewards);
    CHECK(e.rank == 2 && e.digimon[1].species == "monzaemon");
    // what the battle did to the fighter, before the evolution started its counters again (the result screen's diffs)
    CHECK(after_rewards.size() == 1 && after_rewards[0].species == "numemon");
    CHECK(after_rewards[0].battles == battles_before + 1 && after_rewards[0].wins >= 1 && e.digimon[1].battles == 0);
    const auto wk = kinds(won.events);
    const auto rank_up = std::find(wk.begin(), wk.end(), EventKind::RankUp);
    const auto evolved = std::find(wk.begin(), wk.end(), EventKind::Evolved);
    CHECK(rank_up != wk.end() && evolved != wk.end() && rank_up < evolved);
    // the same battle lost: rank 1, the evolution does not fit the stage
    Farm lost = farm(at_day(kRookieCupDay, 600));
    lost.rank = 1;
    lost.titles_won = {{"title_0", 0}};
    lost.digimon[1].stage_clock = g.species().find("numemon")->deadline - 5;
    finish(lost, d2, g, "title_1", *prepare(lost, d2, "title_1", {1}, {}, why), result(false, 200, false, 1000, 1));
    CHECK(lost.rank == 1 && lost.digimon[1].species != "monzaemon");
}

// The farm left at `minute` with both Digimon's counters as the probe's Rookie had them when it left: stage clock and
// waste counter 28, satiety 4, `since_meal` units since the last meal (+0x17C) and the hunger's phase (+0x178).
Farm left_at(uint32_t minute, uint32_t since_meal = 28, uint32_t phase = 0) {
    Farm f = farm(at_day(kSpringCupDay, minute));
    for (Digimon& d : f.digimon) {
        d.stage_clock = d.since_waste = 28;
        d.satiety = 4;
        d.next_hunger = since_meal < 240 ? 28 + kHungerAfterMeal - since_meal : 28 + 120 - phase;
    }
    return f;
}
// The battle's ticks whose result comes `minutes` after its start ((ticks + 600) / 25, rom-facts).
constexpr uint32_t ticks_for(uint32_t minutes) { return minutes * 25 - 600; }

void test_battle_stage_clock() {
    // The stage clock (+0x194) does not run in a battle: the base adds the units ov019:0x02118340 kept in one pass when
    // it opens again (arm9:0x020843CC), then the 19 minutes to the base tick at the base (docs/rom-facts.md, "Os
    // minutos da luta"). Measured with battle_probe.py rewards.
    const BattleData d = data();
    const GrowthData g = growth();
    EntryRefusal why;
    // the free battle: left at 09:10, the result 113 minutes later: +113 for each Digimon of the farm, then the ticks
    // of 663..682 (9); the 141 units since the meal stay under 240: the hunger stands still
    Farm f = left_at(550);
    finish(f, d, g, "free:0", *prepare(f, d, "free:0", {1}, {}, why), result(true, 200, false, ticks_for(113), 1));
    CHECK(f.clock.minutes == at_day(kSpringCupDay, 682));
    for (const Digimon& x : f.digimon) {
        CHECK(x.stage_clock == 28 + 113 + 9 && x.since_waste == 28 + 113 + 9 && x.satiety == 4);
        CHECK(x.next_hunger - x.stage_clock == kHungerAfterMeal - 28 - 9);
    }
    CHECK(f.waste.empty());
    // the title: left at 10:32, 279 minutes: 279 + 632 passes 1320 - 632, so the units are 688, the minutes to 22:00
    // (the original adds the minute it left at twice); the waste counter passes the Rookie's 600 and the satiety
    // loses (688 - 240) / 120 = 3
    Farm t = left_at(632);
    finish(t, d, g, "free:0", *prepare(t, d, "free:0", {1}, {}, why), result(true, 200, false, ticks_for(279), 1));
    const Digimon& rookie = t.digimon[1];
    CHECK(rookie.stage_clock == 28 + 688 + 9 && rookie.since_waste == 9 && rookie.satiety == 1);
    CHECK(rookie.next_hunger == 28 + 688 + 120 - 448 % 120);
    CHECK(std::count_if(t.waste.begin(), t.waste.end(), [](const Waste& w) { return w.digimon == 1; }) == 1);
    // the hunger already running (+0x17C at 240, +0x178 at 14): 14 + 113 - 240 is negative, the original divides it
    // without sign and the satiety goes to 0 (battle_probe.py: 4 -> 0, +0x178 -113); the next drop is 120 + 113 away
    Farm h = left_at(550, 240, 14);
    finish(h, d, g, "free:0", *prepare(h, d, "free:0", {1}, {}, why), result(true, 200, false, ticks_for(113), 1));
    CHECK(h.digimon[1].satiety == 0 && h.digimon[1].stage_clock == 28 + 113 + 9);
    CHECK(h.digimon[1].next_hunger == 28 + 113 + 120 + 113);
    // the units alone: the minutes while fought + left_at (+ units kept) stays within 1320 - left_at, else that room
    CHECK(away_units(550, 113) == 113 && away_units(632, 279) == 688 && away_units(550, 220) == 220 &&
          away_units(550, 221) == 770 && away_units(550, 50, 100) == 150 && away_units(550, 100, 150) == 770);
    CHECK(battle_clock(ticks_for(113)) == 113 && battle_minutes(ticks_for(113)) == 113 + kMinutesToBase);
    // a battle at 21:40 that passes 22:00: the 20 minutes to 22:00, then the night (arm9:0x02083064), then the base's
    // minutes from 07:44 (the battle's 44 minutes past 22:00 stay on the clock): 07:45..08:03 tick 10 times
    Farm n = left_at(1300);
    const CommandResult night = finish(n, d, g, "free:0", *prepare(n, d, "free:0", {1}, {}, why),
                                       result(true, 200, false, ticks_for(64), 1));
    CHECK(away_units(1300, 64) == 20 && n.digimon[1].stage_clock == 28 + 20 + 540 + 10);
    CHECK(n.digimon[1].satiety == 3 && minute_of_day(n.clock) == 8 * 60 + 3);
    const auto nk = kinds(night.events);
    CHECK(std::count(nk.begin(), nk.end(), EventKind::DayStarted) == 1);
    // an egg's counters do not move
    Farm e = left_at(550);
    e.digimon[0].stage = 0;
    e.digimon[0].hatch_at = at_day(kSpringCupDay + 5, 0);
    finish(e, d, g, "free:0", *prepare(e, d, "free:0", {1}, {}, why), result(true, 200, false, ticks_for(113), 1));
    CHECK(e.digimon[0].stage_clock == 28 && e.digimon[0].satiety == 4);
}

}  // namespace

int main() {
    test_rewards();
    test_offers();
    test_refusals();
    test_prepare();
    test_a_battle_starts_with_full_hp();
    test_finish_title();
    test_free_battle();
    test_challenge();
    test_injury();
    test_night_and_deadline();
    test_battle_stage_clock();
    test_rank_four_qualifies();
    test_rank_nine_with_every_title();
    if (failures) std::fprintf(stderr, "%d check(s) failed\n", failures);
    return failures ? 1 : 0;
}
