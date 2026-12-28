// The hunt (docs/plano-remake-caca.md, tasks 2 to 8 and 15) on the hunt fixture: the layers, the gates, the night, the
// time, the draw, the wild record, the partner, the fight and the scan, and the hunt's end.
#include <algorithm>
#include <cstdio>
#include <string>

#include "battle.hpp"
#include "battle_data.hpp"
#include "battle_fixture.hpp"
#include "growth_fixture.hpp"
#include "hunt.hpp"
#include "hunt_data.hpp"
#include "hunt_fixture.hpp"
#include "calendar.hpp"
#include "evolution.hpp"
#include "shop.hpp"
#include "shop_fixture.hpp"
#include "species.hpp"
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

SpeciesTable species_table() {
    std::string error;
    auto t = SpeciesTable::load(growth_species_layer(1440, true), error);
    if (!t) std::fprintf(stderr, "species: %s\n", error.c_str());
    return *t;
}

std::optional<HuntData> load_hunt(const std::string& base, std::string& error) {
    return HuntData::load(base, species_table(), error);
}

void load_joins_layers() {
    std::string error;
    const auto h = load_hunt(hunt_base_layer(), error);
    CHECK(h.has_value());
    if (!h) {
        std::fprintf(stderr, "%s\n", error.c_str());
        return;
    }
    CHECK(h->gates().size() == 3);
    CHECK(h->gates()[0].longitude == 200 && h->gates()[1].longitude == 818);
    CHECK(h->gates()[2].unlock == Unlock::Title && h->gates()[2].title == "title_46" && h->gates()[2].value == 46);
    CHECK(h->gates()[1].unlock == Unlock::Rank && h->gates()[1].fee == 300);
    CHECK(h->gates()[0].lists[0][0].count == 4 && h->gates()[0].lists[0][0].entries.size() == 3);
    CHECK(h->gates()[0].lists[1][3].count == 0 && h->gates()[0].lists[1][3].entries.empty());
}

void load_refuses_unknown_species() {
    std::string base = hunt_base_layer();
    const std::string from = "{\"species\": \"numemon\", \"weight\": 1}, {\"species\": \"monzaemon\"";
    const size_t at = base.find(from);
    CHECK(at != std::string::npos);
    base.replace(at, std::string("{\"species\": \"numemon\"").size(), "{\"species\": \"ghostmon\"");
    std::string error;
    CHECK(!load_hunt(base, error).has_value());
    CHECK(error.find("gates[1].lists.day[0].entries[0].species: unknown species ghostmon") != std::string::npos);
}

void load_refuses_bad_layer() {
    std::string base = hunt_base_layer();
    const size_t at = base.find("\"weight\": 2");
    base.replace(at, std::string("\"weight\": 2").size(), "\"weight\": 9");
    std::string error;
    CHECK(!load_hunt(base, error).has_value());
    CHECK(error.find("weight: maximum 7") != std::string::npos);
    CHECK(!load_hunt("", error).has_value());
}

HuntData hunt_data() {
    std::string error;
    return *load_hunt(hunt_base_layer(), error);
}

const GateView* view(const std::vector<GateView>& all, const std::string& id) {
    for (const auto& g : all)
        if (g.id == id) return &g;
    return nullptr;
}

void gates_open_by_rank_and_title() {
    const HuntData h = hunt_data();
    Farm f;
    f.clock.minutes = 540;
    auto all = gates(f, h);
    CHECK(all.size() == 3);
    CHECK(view(all, "gate_0")->open && !view(all, "gate_1")->open && !view(all, "gate_2")->open);
    CHECK(view(all, "gate_1")->unlock == Unlock::Rank && view(all, "gate_1")->value == 2);
    f.rank = 2;
    all = gates(f, h);
    CHECK(view(all, "gate_1")->open && !view(all, "gate_2")->open);
    f.titles_won.push_back({"title_46", 0});
    all = gates(f, h);
    CHECK(view(all, "gate_2")->open && view(all, "gate_2")->title == "title_46");
    CHECK(view(all, "gate_1")->fee == 300);
}

void night_by_longitude() {
    Gate g;
    g.longitude = 200;
    CHECK(!is_night(g, 540));   // 9:00
    CHECK(is_night(g, 900));    // 15:00
    CHECK(!is_night(g, 1200));  // 20:00
    CHECK(is_night(g, 690));    // 11:30
    CHECK(!is_night(g, 689));
    CHECK(!is_night(g, 1140));  // 19:00
    CHECK(is_night(g, 1139));
    g.longitude = 0;
    CHECK(!is_night(g, 420) && !is_night(g, 869) && is_night(g, 870) && is_night(g, 1319));
    const HuntData h = hunt_data();
    Farm f;
    f.clock.minutes = 900;
    CHECK(view(gates(f, h), "gate_0")->night);
}

void hunt_minutes_rule() {
    CHECK(hunt_minutes(540) == 480);
    CHECK(hunt_minutes(900) == 420);
    CHECK(hunt_minutes(1200) == 120);
    CHECK(hunt_minutes(1300) == 20);
    CHECK(hunt_minutes(1320) == 0);
    CHECK(hunt_minutes(400) == 0);
}

void can_hunt_refusals() {
    const HuntData h = hunt_data();
    Farm f;
    f.clock.minutes = 540;
    f.money = 299;
    f.rank = 2;
    Digimon partner;  // a Koromon fights (Review Focus: a farm with no fighter, begin_needs_a_partner)
    partner.species = "koromon";
    partner.stage = 2;
    f.digimon.push_back(partner);
    const SpeciesTable t = species_table();
    CHECK(can_hunt(f, nullptr, t, "gate_0", -1) == HuntRefusal::NoData);
    CHECK(can_hunt(f, &h, t, "gate_99", -1) == HuntRefusal::NoSuchGate);
    CHECK(can_hunt(f, &h, t, "gate_2", -1) == HuntRefusal::Closed);
    f.clock.minutes = 1300;
    CHECK(can_hunt(f, &h, t, "gate_1", -1) == HuntRefusal::TooLate);
    f.clock.minutes = 1290;  // 30 minutes left: enough
    CHECK(can_hunt(f, &h, t, "gate_1", -1) == HuntRefusal::NoMoney);
    f.clock.minutes = 540;
    CHECK(can_hunt(f, &h, t, "gate_1", -1) == HuntRefusal::NoMoney);
    f.money = 300;
    CHECK(can_hunt(f, &h, t, "gate_1", -1) == HuntRefusal::None);
    f.money = 0;
    CHECK(can_hunt(f, &h, t, "gate_0", -1) == HuntRefusal::None);  // free
}

// The fixture's table with a Petimon (the original's index 19, kPetimonIndex).
SpeciesTable species_with_petimon() {
    std::string layer = growth_species_layer(1440, true);
    const std::string petimon = R"({"id": "petimon", "index": 19, "name": "petimon", "sprite_base": "m_petimon", )"
                                R"("stage": 1, "care": {"max_satiety": 6})" +
                                growth_fields(1440, 12, 1, 1) + "}";
    layer.insert(layer.size() - 2, ", " + petimon);
    std::string error;
    auto t = SpeciesTable::load(layer, error);
    if (!t) std::fprintf(stderr, "species: %s\n", error.c_str());
    return *t;
}

GrowthData growth_data(const SpeciesTable& t) {
    std::string error;
    auto g = GrowthData::load(kGrowthEvolutions, kGrowthFacilities, growth_rules(), t, error);
    if (!g) std::fprintf(stderr, "growth: %s\n", error.c_str());
    return *g;
}

WildList list_of(uint32_t count, std::initializer_list<std::pair<const char*, uint32_t>> entries) {
    WildList l;
    l.count = count;
    for (const auto& [species, weight] : entries) l.entries.push_back({species, weight});
    return l;
}

// The list without the herds' copies: each run of equal neighbours counted once.
std::vector<std::string> without_neighbours(const std::vector<std::string>& v) {
    std::vector<std::string> out;
    for (const auto& s : v)
        if (out.empty() || out.back() != s) out.push_back(s);
    return out;
}

void weight_caps_copies() {
    const SpeciesTable t = species_with_petimon();
    for (uint64_t seed = 1; seed <= 200; seed++) {
        uint64_t state = seed;
        Rng rng{state};
        auto two = without_neighbours(draw_wild(list_of(2, {{"koromon", 1}, {"tokomon", 1}}), t, rng));
        std::sort(two.begin(), two.end());
        CHECK((two == std::vector<std::string>{"koromon", "tokomon"}));
        const auto three = draw_wild(list_of(3, {{"koromon", 1}, {"tokomon", 1}}), t, rng);
        CHECK(three.size() >= 3);
        CHECK(std::count(three.begin(), three.end(), "koromon") >= 1 &&
              std::count(three.begin(), three.end(), "tokomon") >= 1);
        CHECK(std::all_of(three.begin(), three.end(),
                          [](const std::string& s) { return s == "koromon" || s == "tokomon"; }));
    }
}

void herds_add_one() {
    const SpeciesTable t = species_with_petimon();
    bool saw_herd = false;
    for (uint64_t seed = 1; seed <= 200; seed++) {
        uint64_t state = seed;
        Rng rng{state};
        const WildList l = list_of(3, {{"koromon", 1}, {"tokomon", 1}, {"pagumon", 1}, {"numemon", 1}});
        const auto v = draw_wild(l, t, rng);
        // weight 1 each: a species twice is a herd's copy, right after the one that pulled it
        const auto mains = without_neighbours(v);
        CHECK(mains.size() == l.count);
        CHECK(v.size() >= l.count);
        CHECK(v.size() - mains.size() <= l.count - 1);  // never after the last slot
        saw_herd = saw_herd || v.size() > l.count;
    }
    CHECK(saw_herd);
}

void petimon_rare() {
    const SpeciesTable t = species_with_petimon();
    uint32_t petimon_first = 0;
    for (uint64_t seed = 1; seed <= 1000; seed++) {
        uint64_t state = seed;
        Rng rng{state};
        const auto one = draw_wild(list_of(1, {{"petimon", 1}, {"koromon", 1}}), t, rng);
        CHECK(one.size() == 1);
        petimon_first += !one.empty() && one[0] == "petimon";
        const auto two = draw_wild(list_of(2, {{"petimon", 1}, {"koromon", 1}}), t, rng);
        CHECK(std::count(two.begin(), two.end(), "petimon") <= 1);  // never a herd of Petimon
    }
    CHECK(petimon_first >= 50 && petimon_first <= 150);  // (1/2 * 1/10) / (1/2 * 1/10 + 1/2): about 9%
}

void empty_list() {
    const SpeciesTable t = species_with_petimon();
    uint64_t state = 7;
    Rng rng{state};
    CHECK(draw_wild(list_of(0, {{"koromon", 1}}), t, rng).empty());
    CHECK(draw_wild(list_of(4, {}), t, rng).empty());
}

void wild_record_in_band() {
    const SpeciesTable t = species_with_petimon();
    const GrowthData g = growth_data(t);
    const Species& numemon = *t.find("numemon");  // hp level 5, heat 4, attack 23, the rest 0
    for (uint64_t seed = 1; seed <= 100; seed++) {
        uint64_t state = seed;
        Rng rng{state};
        const Digimon d = wild_record(numemon, g, rng);
        CHECK(d.species == "numemon" && d.stage == 3);
        // rows: hp 200 + 80r, the others 10 + 4r; band (next - row) / 2
        CHECK(d.max_hp >= 600 && d.max_hp < 640 && d.max_hp % 10 == 0 && d.hp == d.max_hp);
        CHECK(d.attack >= 102 && d.attack < 104);
        CHECK(d.max_tp >= 10 && d.max_tp < 12 && d.tp == d.max_tp);
        CHECK(d.defense >= 10 && d.defense < 12 && d.wisdom >= 10 && d.wisdom < 12 && d.speed >= 10 && d.speed < 12);
        CHECK(d.heat == 14 && d.cold == 10 && d.darkness == 10);  // range.min, as a hatching
        CHECK(d.nature < 8);
        CHECK(d.satiety == 0 && d.stage_clock == 0);
    }
}

void wild_draw_deterministic() {
    const SpeciesTable t = species_with_petimon();
    const GrowthData g = growth_data(t);
    uint64_t a = 99, b = 99;
    Rng ra{a}, rb{b};
    const WildList l = list_of(4, {{"koromon", 2}, {"numemon", 3}});
    CHECK(draw_wild(l, t, ra) == draw_wild(l, t, rb));
    CHECK(wild_record(*t.find("numemon"), g, ra) == wild_record(*t.find("numemon"), g, rb));
    CHECK(a == b);
}

struct World {
    SpeciesTable t = species_with_petimon();
    GrowthData g = growth_data(t);
    HuntData h = [this] {
        std::string error;
        auto d = HuntData::load(hunt_base_layer(), t, error);
        if (!d) std::fprintf(stderr, "hunt: %s\n", error.c_str());
        return *d;
    }();
    BattleData b = [this] {
        std::string error;
        auto d = BattleData::load(battle_layer(), titles_layer(), t, error);
        if (!d) std::fprintf(stderr, "battle: %s\n", error.c_str());
        return *d;
    }();
};

// A Digimon of the fixture of `species` and `stage` with every battle stat at `stat`, HP `hp` and TP 50.
Digimon fixture_digimon(const World& w, const char* species, uint32_t stage, uint32_t stat = 30, uint32_t hp = 300) {
    Digimon d;
    d.species = species;
    d.stage = stage;
    d.care = w.t.find(species)->care;
    d.satiety = 6;
    d.max_hp = d.hp = hp;
    d.max_tp = d.tp = 50;
    d.attack = d.defense = d.wisdom = d.speed = stat;
    d.heat = d.cold = d.thunder = d.light = d.darkness = int32_t(stat);
    d.stage_clock = 100;
    d.next_hunger = 400;
    return d;
}

// A farm of the fixture with one Koromon (size 12 of 64 at rank 0, the hunt's partner), at `minutes`.
Farm hunt_farm(uint32_t minutes = 540, uint32_t money = 1000, uint32_t rank = 0) {
    static const World w;
    Farm f;
    f.clock.minutes = minutes;
    f.money = money;
    f.rank = rank;
    f.rng = 12345;
    f.digimon.push_back(fixture_digimon(w, "koromon", 2));
    return f;
}

// A wild Digimon of `species` drawn as a gate draws it.
Wild wild_of(const World& w, const char* species, uint64_t seed = 3) {
    Rng rng{seed};
    return Wild{wild_record(*w.t.find(species), w.g, rng)};
}

// The fight with wild `i` played to its end and told to the session; the result.
BattleResult play_fight(const World& w, HuntSession& s, const Farm& f, uint32_t i) {
    HuntAction why = HuntAction::None;
    const auto setup = s.fight(i, f, w.b, why);
    CHECK(setup.has_value() && why == HuntAction::None);
    if (!setup) return {};
    std::string error;
    auto battle = Battle::start(*setup, w.b, w.g.rules(), error);
    CHECK(battle.has_value());
    if (!battle) {
        std::fprintf(stderr, "fight: %s\n", error.c_str());
        return {};
    }
    battle->run_to_end();
    const BattleResult r = battle->result();
    s.end_fight(i, r, uint32_t(std::max(battle->view()[1].hp, 0)));
    return r;
}

void begin_charges_and_draws() {
    World w;
    Farm f = hunt_farm(540, 1000, 2);
    uint64_t expected = f.rng;
    Rng{expected}.next();
    HuntRefusal why = HuntRefusal::None;
    const auto s = begin_hunt(f, w.h, w.g, "gate_1", -1, why);
    CHECK(s.has_value() && why == HuntRefusal::None);
    if (!s) return;
    CHECK(f.money == 700 && f.rng == expected);
    CHECK(s->minutes_total == 480 && s->minutes_left == 480 && s->left_at == 540);
    CHECK(s->gate == "gate_1" && s->night == is_night(*w.h.gate("gate_1"), 540) && s->season == 0 && s->max_stage == 4);
    CHECK(s->partner == 0 && s->partner_tp == 50 && !s->partner_down);
    CHECK(s->wild.size() >= 2);
    for (const Wild& x : s->wild) CHECK(x.record.species == "numemon" || x.record.species == "monzaemon");
    Farm poor = hunt_farm(540, 299, 2);
    const Farm before = poor;
    CHECK(!begin_hunt(poor, w.h, w.g, "gate_1", -1, why).has_value() && why == HuntRefusal::NoMoney);
    CHECK(poor == before);
    // the night's list at 15:00 on gate_0, and its empty winter night (Review Focus 5)
    Farm night = hunt_farm(900);
    const auto sn = begin_hunt(night, w.h, w.g, "gate_0", -1, why);
    CHECK(sn && sn->night && !sn->wild.empty());
    if (sn)
        for (const Wild& x : sn->wild) CHECK(x.record.species == "pagumon" || x.record.species == "numemon");
    Farm winter = hunt_farm(24 * 1440 + 900);
    auto sw = begin_hunt(winter, w.h, w.g, "gate_0", -1, why);
    CHECK(sw && sw->season == 3 && sw->wild.empty());
    if (sw) {
        CHECK(sw->scan(0, w.t) == HuntAction::NoSuchWild);
        sw->tick(sw->minutes_left);
        CHECK(sw->over());
    }
}

void tick_ends_hunt() {
    World w;
    Farm f = hunt_farm();
    HuntRefusal why;
    auto s = *begin_hunt(f, w.h, w.g, "gate_0", -1, why);
    s.tick(479);
    CHECK(!s.over() && s.minutes_left == 1);
    s.tick(5);
    CHECK(s.over() && s.minutes_left == 0);
    HuntAction why_fight = HuntAction::None;
    CHECK(!s.fight(0, f, w.b, why_fight) && why_fight == HuntAction::Over);
    CHECK(s.scan(0, w.t) == HuntAction::Over);
}

void partners_skip_eggs_and_babies() {
    World w;
    Farm f = hunt_farm();
    f.digimon.insert(f.digimon.begin(), fixture_digimon(w, "botamon", 1));
    f.digimon.insert(f.digimon.begin(), fixture_digimon(w, "digitama", 0));
    CHECK(partners(f, w.t) == std::vector<uint32_t>{2});
    CHECK(!can_fight(f.digimon[0], w.t) && !can_fight(f.digimon[1], w.t) && can_fight(f.digimon[2], w.t));
}

// Only one the farm's own battles would take goes along (titles.cpp can_enter: Unwell, Resting).
void partners_skip_the_unwell_and_resting() {
    World w;
    Farm f = hunt_farm();
    for (int k = 0; k < 4; k++) f.digimon.push_back(fixture_digimon(w, "tokomon", 2));
    f.digimon[0].sick = true;
    f.digimon[1].injured = true;
    f.digimon[2].near_death = true;
    f.digimon[3].resting = true;
    CHECK(partners(f, w.t) == std::vector<uint32_t>{4});
    CHECK(can_fight(f.digimon[0], w.t) && !can_partner(f.digimon[0], w.t) && can_partner(f.digimon[4], w.t));
    HuntRefusal why = HuntRefusal::None;
    CHECK(can_hunt(f, &w.h, w.t, "gate_0", 0) == HuntRefusal::NoPartner);
    CHECK(can_hunt(f, &w.h, w.t, "gate_0", 3) == HuntRefusal::NoPartner);
    const Farm before = f;
    CHECK(!begin_hunt(f, w.h, w.g, "gate_0", 2, why).has_value() && why == HuntRefusal::NoPartner && f == before);
    std::optional<HuntSession> s = begin_hunt(f, w.h, w.g, "gate_0", -1, why);
    CHECK(s.has_value() && s->partner == 4);
    f.digimon[4].sick = true;
    for (auto& wild : s->wild) wild.record.stage = 2;
    CHECK(s->fight_refusal(0, f, w.t) == HuntAction::NoPartner);
}

void begin_needs_a_partner() {
    World w;
    Farm f = hunt_farm();
    f.digimon[0] = fixture_digimon(w, "botamon", 1);
    const Farm before = f;
    HuntRefusal why = HuntRefusal::None;
    CHECK(can_hunt(f, &w.h, w.t, "gate_0", -1) == HuntRefusal::NoPartner);
    CHECK(!begin_hunt(f, w.h, w.g, "gate_0", -1, why).has_value() && why == HuntRefusal::NoPartner && f == before);
    CHECK(can_hunt(f, &w.h, w.t, "gate_1", -1) == HuntRefusal::Closed);  // the others first
    Farm two = hunt_farm();
    two.digimon.push_back(fixture_digimon(w, "tokomon", 2));
    two.digimon[1].tp = 7;
    CHECK(can_hunt(two, &w.h, w.t, "gate_0", 5) == HuntRefusal::NoPartner);
    two.digimon.push_back(fixture_digimon(w, "botamon", 1));
    CHECK(can_hunt(two, &w.h, w.t, "gate_0", 2) == HuntRefusal::NoPartner);
    const auto s = begin_hunt(two, w.h, w.g, "gate_0", 1, why);
    CHECK(s && why == HuntRefusal::None && s->partner == 1 && s->partner_tp == 7);
}

void fight_refusals() {
    World w;
    Farm f = hunt_farm();
    HuntRefusal hr;
    auto s = *begin_hunt(f, w.h, w.g, "gate_0", -1, hr);
    s.wild = {wild_of(w, "koromon"), wild_of(w, "monzaemon"), wild_of(w, "punimon"), wild_of(w, "tokomon")};
    HuntAction why = HuntAction::None;
    CHECK(!s.fight(4, f, w.b, why) && why == HuntAction::NoSuchWild);
    CHECK(!s.fight(1, f, w.b, why) && why == HuntAction::TooStrong);  // stage 4 above rank 0's 3
    CHECK(!s.fight(2, f, w.b, why) && why == HuntAction::NoFight);    // a Baby does not fight
    s.wild[3].record.hp = 0;
    CHECK(!s.fight(3, f, w.b, why) && why == HuntAction::Down);
    s.wild[3].caught = true;
    CHECK(!s.fight(3, f, w.b, why) && why == HuntAction::Caught);
    s.partner = 9;
    CHECK(!s.fight(0, f, w.b, why) && why == HuntAction::NoPartner);
    s.partner = 0;
    s.partner_down = true;
    CHECK(!s.fight(0, f, w.b, why) && why == HuntAction::PartnerDown);
    s.partner_down = false;
    const uint32_t minutes = s.minutes_left;
    CHECK(s.fight(0, f, w.b, why).has_value() && why == HuntAction::None && s.minutes_left == minutes);
}

void fight_setup() {
    World w;
    Farm f = hunt_farm();
    HuntRefusal hr;
    auto s = *begin_hunt(f, w.h, w.g, "gate_0", -1, hr);
    s.wild = {wild_of(w, "tokomon")};
    s.wild[0].record.hp = 123;
    s.partner_tp = 7;
    f.digimon[0].hp = 1;  // a fight starts with the HP full, as every battle (titles.cpp player_side)
    HuntSession copy = s;
    uint64_t expected = s.rng;
    const uint64_t seed = Rng{expected}.next();
    HuntAction why = HuntAction::None;
    const auto setup = s.fight(0, f, w.b, why);
    CHECK(setup.has_value());
    if (!setup) return;
    CHECK(setup->sides[0].size() == 1 && setup->sides[1].size() == 1);
    const Combatant& me = setup->sides[0][0];
    const Combatant& it = setup->sides[1][0];
    CHECK(me.digimon == 0 && me.species == "koromon" && me.hp == 300 && me.max_hp == 300 && me.tp == 7);
    CHECK(it.digimon == -1 && it.species == "tokomon" && it.hp == 123 && it.max_hp == s.wild[0].record.max_hp);
    CHECK(it.attack == s.wild[0].record.attack && it.nature == s.wild[0].record.nature && it.tp == s.wild[0].record.tp);
    CHECK(setup->field == w.b.free_field() && setup->kind == w.b.free_kind());
    CHECK(setup->seed == seed && s.rng == expected);
    const auto again = copy.fight(0, f, w.b, why);
    CHECK(again && again->seed == setup->seed && copy == s);
}

void fight_won_then_scan() {
    World w;
    Farm f = hunt_farm();
    f.digimon[0] = fixture_digimon(w, "koromon", 2, 400, 3000);
    HuntRefusal hr;
    auto s = *begin_hunt(f, w.h, w.g, "gate_0", -1, hr);
    s.wild = {wild_of(w, "tokomon")};
    CHECK(s.scan(0, w.t) == HuntAction::NotDown);
    const uint32_t minutes = s.minutes_left;
    const BattleResult r = play_fight(w, s, f, 0);
    CHECK(r.player_won && !r.player.empty());
    CHECK(s.wild[0].record.hp == 0 && !s.partner_down && s.minutes_left == minutes - kFightMinutes);
    CHECK(!r.player.empty() && s.partner_tp == uint32_t(r.player[0].tp));
    HuntAction why = HuntAction::None;
    CHECK(!s.fight(0, f, w.b, why) && why == HuntAction::Down);
    CHECK(s.scan(0, w.t) == HuntAction::None && s.card == std::vector<uint32_t>{0} && s.wild[0].caught);
    CHECK(s.scan(0, w.t) == HuntAction::Caught);
}

void fight_lost() {
    World w;
    Farm f = hunt_farm();
    f.digimon[0] = fixture_digimon(w, "koromon", 2, 1, 10);
    HuntRefusal hr;
    auto s = *begin_hunt(f, w.h, w.g, "gate_0", -1, hr);
    s.wild = {wild_of(w, "numemon"), wild_of(w, "tokomon")};
    const uint32_t hp = s.wild[0].record.hp;
    const BattleResult r = play_fight(w, s, f, 0);
    CHECK(!r.player_won && !r.player.empty() && r.player[0].fell);
    CHECK(s.partner_down && s.wild[0].record.hp > 0 && s.wild[0].record.hp <= hp);
    HuntAction why = HuntAction::None;
    CHECK(!s.fight(1, f, w.b, why) && why == HuntAction::PartnerDown);
    CHECK(f.digimon[0].hp == 10);  // the farm's record is not the fight's
}

void scan_refusals() {
    World w;
    Farm f = hunt_farm();
    HuntRefusal hr;
    auto s = *begin_hunt(f, w.h, w.g, "gate_0", -1, hr);
    s.wild = {wild_of(w, "koromon"), wild_of(w, "punimon"), wild_of(w, "monzaemon")};
    CHECK(s.scan(3, w.t) == HuntAction::NoSuchWild);
    CHECK(s.scan(0, w.t) == HuntAction::NotDown);
    s.wild[2].record.hp = 0;
    CHECK(s.scan(2, w.t) == HuntAction::TooStrong);
    // a Baby does not fight: it is scanned standing (docs/desenho-remake-caca.md, "Escanear")
    CHECK(s.scan(1, w.t) == HuntAction::None && s.card == std::vector<uint32_t>{1});
}

void card_limits() {
    World w;
    Farm f = hunt_farm();
    HuntRefusal why;
    auto s = *begin_hunt(f, w.h, w.g, "gate_0", -1, why);
    while (s.wild.size() < 8) s.wild.push_back(s.wild[0]);
    auto take = [&](uint32_t i) {
        s.wild[i].record.hp = 0;
        return s.scan(i, w.t);
    };
    CHECK(take(0) == HuntAction::None && take(1) == HuntAction::None);  // 24 G
    CHECK(take(2) == HuntAction::CardFull);                             // 36 > 32
    s.card = {3, 4, 5, 6, 7};
    for (uint32_t k = 3; k < 8; k++) s.wild[k].caught = true;
    s.wild[0].caught = s.wild[1].caught = false;
    CHECK(s.scan(2, w.t) == HuntAction::CardFull);  // five slots taken
}

void session_deterministic() {
    World w;
    Farm a = hunt_farm(), b = hunt_farm();
    HuntRefusal why;
    auto sa = *begin_hunt(a, w.h, w.g, "gate_0", -1, why);
    auto sb = *begin_hunt(b, w.h, w.g, "gate_0", -1, why);
    sa.wild = sb.wild = {wild_of(w, "tokomon")};
    const BattleResult ra = play_fight(w, sa, a, 0), rb = play_fight(w, sb, b, 0);
    CHECK(ra.ticks == rb.ticks && ra.player_won == rb.player_won);
    sa.tick(30);
    sb.tick(30);
    CHECK(sa == sb && a == b);
}

ShopData shop() {
    std::string error;
    auto d = ShopData::load(shop_base_layer(), error);
    if (!d) std::fprintf(stderr, "shop: %s\n", error.c_str());
    return *d;
}

// A hunt with a Tokomon, a Koromon, a Numemon and a Monzaemon (too strong), and a farm with 9 of every aimed item.
struct ItemHunt {
    World w;
    ShopData d = shop();
    Farm f = hunt_farm();
    HuntSession s;
    std::vector<ItemHit> hits;
    ItemHunt() {
        HuntRefusal hr;
        s = *begin_hunt(f, w.h, w.g, "gate_0", -1, hr);
        s.wild = {wild_of(w, "tokomon"), wild_of(w, "koromon"), wild_of(w, "numemon"), wild_of(w, "monzaemon")};
        for (Wild& x : s.wild) x.record.hp = x.record.max_hp = 300;
        for (const ItemDef& i : d.items())
            if (i.in_kit()) f.items[i.id] = 9;
    }
    HuntAction use(const char* id, int32_t wild) {
        hits.clear();
        return s.use_item(f, d, id, wild, hits);
    }
    uint32_t hp(uint32_t i) const { return s.wild[i].record.hp; }
};

void shots_take_hp_and_one_item() {
    ItemHunt h;
    const uint32_t minutes = h.s.minutes_left;
    CHECK(h.use("shot_a", 0) == HuntAction::None && h.hp(0) == 290 && h.f.items.at("shot_a") == 8);
    CHECK(h.hits.size() == 1 && h.hits[0].wild == 0 && h.hits[0].hp == 290 && !h.hits[0].down);
    CHECK(h.use("rapid_shot_b", 0) == HuntAction::None && h.hp(0) == 230 && h.s.minutes_left == minutes);
    h.s.wild[0].record.hp = 5;
    CHECK(h.s.scan(0, h.w.t) == HuntAction::NotDown);
    CHECK(h.use("sleep_shot_a", 0) == HuntAction::None && h.hp(0) == 0 && h.hits[0].down);
    CHECK(h.s.wild[0].status == WildStatus::None);  // one down has no state
    CHECK(h.s.scan(0, h.w.t) == HuntAction::None);
}

void item_statuses() {
    ItemHunt h;
    CHECK(h.use("sleep_shot_a", 0) == HuntAction::None && h.s.wild[0].status == WildStatus::Sleep);
    CHECK(h.hits[0].status == WildStatus::Sleep);
    CHECK(h.use("shot_a", 0) == HuntAction::None && h.s.wild[0].status == WildStatus::None);  // woken
    CHECK(h.use("stun_shot_a", 0) == HuntAction::None && h.use("shot_a", 0) == HuntAction::None);
    CHECK(h.s.wild[0].status == WildStatus::Stun);  // a plain hit does not end it
    CHECK(h.use("sleep_shot_a", 0) == HuntAction::None && h.s.wild[0].status == WildStatus::Sleep);
    h.s.clear_status(0);
    h.s.clear_status(99);
    CHECK(h.s.wild[0].status == WildStatus::None);
}

void item_refusals() {
    ItemHunt h;
    h.s.wild[1].caught = true;
    h.s.wild[2].record.hp = 0;
    h.f.items["memory_card_32"] = 1;
    const Farm before = h.f;
    const HuntSession was = h.s;
    CHECK(h.use("ghost", 9) == HuntAction::NoItem && h.use("memory_card_32", 0) == HuntAction::NoItem &&
          h.use("food", 0) == HuntAction::NoItem);
    CHECK(h.use("shot_a", -1) == HuntAction::NoSuchWild && h.use("shot_a", 4) == HuntAction::NoSuchWild);
    CHECK(h.use("shot_a", 1) == HuntAction::Caught && h.use("shot_a", 3) == HuntAction::TooStrong &&
          h.use("shot_a", 2) == HuntAction::Down);
    h.s.wild[3].record.hp = 0;
    CHECK(h.use("shot_a", 3) == HuntAction::TooStrong);  // before Down
    h.s = was;
    CHECK(h.f == before && h.hits.empty());
    h.f.items.erase("shot_a");
    CHECK(h.use("shot_a", 0) == HuntAction::NoItem);
    CHECK(h.use("normal_bomb", 0) == HuntAction::None && h.use("shot_a", 0) == HuntAction::FuseLit);
    h.s.minutes_left = 0;
    CHECK(h.use("shot_b", 0) == HuntAction::Over);
}

void bombs_wait_for_the_blast() {
    ItemHunt h;
    CHECK(h.s.explode(h.d, {0}).empty() && h.hp(0) == 300);  // none lit
    CHECK(h.use("stun_bomb", 0) == HuntAction::None && h.hits.empty() && h.hp(0) == 300 &&
          h.f.items.at("stun_bomb") == 8 && h.s.bomb == "stun_bomb");
    HuntAction why = HuntAction::None;
    CHECK(!h.s.fight(0, h.f, h.w.b, why) && why == HuntAction::FuseLit);
    h.s.wild[2].record.hp = 0;
    CHECK(h.s.scan(2, h.w.t) == HuntAction::FuseLit);
    h.s.wild.push_back(h.s.wild[0]);
    h.s.wild[4].caught = true;
    const auto hits = h.s.explode(h.d, {0, 1, 1, 2, 3, 4, 77});
    CHECK(hits.size() == 2 && h.hp(0) == 260 && h.hp(1) == 260 && h.hp(3) == 300 && h.hp(4) == 300);
    CHECK(h.s.wild[0].status == WildStatus::Stun && h.s.bomb.empty());
    CHECK(h.use("flash_bomb", 0) == HuntAction::None && h.s.explode(h.d, {}).empty() && h.s.bomb.empty());
    CHECK(h.use("normal_bomb", 0) == HuntAction::None);
    h.s.minutes_left = 0;
    CHECK(h.s.explode(h.d, {0}).empty() && h.hp(0) == 260);  // the hunt's end puts it out
}

void status_into_the_fight() {
    ItemHunt h;
    HuntAction why = HuntAction::None;
    const auto status_of = [&](WildStatus st) {
        h.s.wild[0].status = st;
        const auto setup = h.s.fight(0, h.f, h.w.b, why);
        CHECK(setup && h.s.wild[0].status == WildStatus::None && setup->sides[0][0].status == 0);
        return setup ? setup->sides[1][0].status : 99;
    };
    CHECK(status_of(WildStatus::Sleep) == 3 && status_of(WildStatus::Stun) == 3 && status_of(WildStatus::Blind) == 2 &&
          status_of(WildStatus::None) == 0);
}

void a_larger_card() {
    ItemHunt h;
    Farm f = hunt_farm();
    HuntRefusal hr;
    CHECK(begin_hunt(f, h.w.h, h.w.g, "gate_0", -1, hr)->card_capacity == 32);
    auto s = *begin_hunt(f, h.w.h, h.w.g, "gate_0", -1, hr, 64);
    s.wild.assign(4, wild_of(h.w, "tokomon"));  // 12 G each
    for (uint32_t i = 0; i < 4; i++) {
        s.wild[i].record.hp = 0;
        CHECK(s.scan(i, h.w.t) == HuntAction::None);
    }
    CHECK(s.card_used(h.w.t) == 48);
}

// The ground items (docs/plano-remake-itens-chao.md, task 1).
struct GroundHunt : ItemHunt {
    ItemHit hit;
    std::vector<uint32_t> added;
    HuntAction place(const char* id) {
        added.clear();
        return s.place(f, d, w.h, w.g, id, added);
    }
    // One of `id` put down: its place in the session's list.
    uint32_t put(const char* id) {
        CHECK(place(id) == HuntAction::None);
        return uint32_t(s.ground.size() - 1);
    }
    HuntAction touch(uint32_t item, uint32_t wild) {
        hit = ItemHit{};
        return s.touch(d, w.t, item, wild, hit);
    }
};

void place_spends_or_refuses() {
    GroundHunt h;
    CHECK(h.place("normal_mine") == HuntAction::None && h.f.items.at("normal_mine") == 8 && h.s.ground.size() == 1 &&
          h.s.ground[0].id == "normal_mine" && h.added.empty());
    CHECK(h.use("normal_mine", 0) == HuntAction::NoItem);  // not an aimed item
    const Farm before = h.f;
    const HuntSession was = h.s;
    CHECK(h.place("shot_a") == HuntAction::NoItem && h.place("ghost") == HuntAction::NoItem &&
          h.place("memory_card_32") == HuntAction::NoItem);
    CHECK(h.place("yellow_light") == HuntAction::NotNight);
    CHECK(h.f == before && h.s == was);
    h.f.items.erase("decoy");
    CHECK(h.place("decoy") == HuntAction::NoItem);
    h.s.bomb = "normal_bomb";
    CHECK(h.place("normal_mine") == HuntAction::FuseLit);
    h.s.minutes_left = 0;
    CHECK(h.place("normal_mine") == HuntAction::Over);
}

void wires_act_once_on_each() {
    GroundHunt h;
    const uint32_t spark = h.put("spark_wire_b"), magnet = h.put("magnet_wire_a"), plain = h.put("normal_wire_a");
    CHECK(h.touch(spark, 0) == HuntAction::None && h.hp(0) == 280 && h.hit.wild == 0 && h.hit.hp == 280);
    CHECK(h.touch(spark, 0) == HuntAction::Touched && h.hp(0) == 280);
    CHECK(h.touch(spark, 1) == HuntAction::None && h.hp(1) == 280);
    CHECK(h.touch(magnet, 0) == HuntAction::None && h.touch(magnet, 0) == HuntAction::Touched && h.hp(0) == 280);
    h.s.wild[0].status = WildStatus::Blind;
    CHECK(h.touch(plain, 0) == HuntAction::None && h.s.wild[0].status == WildStatus::Blind);
    CHECK(h.touch(spark, 3) == HuntAction::TooStrong && h.hp(3) == 300);
}

void mines_and_meat_go_once() {
    GroundHunt h;
    const uint32_t mine = h.put("huge_mine");
    CHECK(h.touch(mine, 3) == HuntAction::TooStrong && !h.s.ground[mine].spent);
    h.s.wild[0].record.hp = 60;
    CHECK(h.touch(mine, 0) == HuntAction::None && h.hp(0) == 0 && h.hit.down);
    CHECK(h.touch(mine, 1) == HuntAction::NoItem && h.hp(1) == 300);
    const uint32_t meat = h.put("normal_meat");
    CHECK(h.touch(meat, 0) == HuntAction::Down);
    CHECK(h.touch(meat, 1) == HuntAction::None && h.hp(1) == 300 && h.hit.hp == 300 && !h.hit.down);
    CHECK(h.touch(meat, 2) == HuntAction::NoItem);
    CHECK(h.touch(h.put("paralysis_meat"), 1) == HuntAction::None && h.hit.status == WildStatus::Stun);
    const uint32_t decoy = h.put("decoy");
    CHECK(h.touch(decoy, 1) == HuntAction::NoItem && h.touch(99, 1) == HuntAction::NoItem);
    CHECK(h.touch(h.put("normal_mine"), 77) == HuntAction::NoSuchWild);
    const uint32_t last = h.put("normal_mine");
    h.s.minutes_left = 0;
    CHECK(h.touch(last, 1) == HuntAction::Over && h.hp(1) == 300);
}

void poison_bites_and_can_bring_down() {
    GroundHunt h;
    CHECK(!h.s.poison(0) && !h.s.poison(99));  // not poisoned
    CHECK(h.touch(h.put("poison_meat"), 0) == HuntAction::None && h.hit.status == WildStatus::Poison);
    auto bite = h.s.poison(0);
    CHECK(bite && bite->hp == 291 && h.hp(0) == 291 && bite->status == WildStatus::Poison);  // 3% of 300
    h.s.wild[0].record.hp = 4;
    bite = h.s.poison(0);
    CHECK(bite && bite->down && h.hp(0) == 0 && h.s.wild[0].status == WildStatus::None && !h.s.poison(0));
    h.s.wild[1].status = WildStatus::Poison;
    h.s.wild[1].record.hp = h.s.wild[1].record.max_hp = 20;  // 3% of 20 is none: one at least
    CHECK(h.s.poison(1)->hp == 19);
    HuntAction why = HuntAction::None;
    const auto setup = h.s.fight(1, h.f, h.w.b, why);
    CHECK(setup && setup->sides[1][0].status == 7 && h.s.wild[1].status == WildStatus::None);
    h.s.wild[2].status = WildStatus::Poison;
    h.s.minutes_left = 0;
    CHECK(!h.s.poison(2));
}

void traps_catch_what_the_scan_would() {
    GroundHunt h;
    h.s.max_stage = 6;  // the Monzaemon (above Rookie) is within the rank here
    const uint32_t small = h.put("digicatch"), big = h.put("digiprison");
    CHECK(h.touch(small, 3) == HuntAction::TooBig && !h.s.wild[3].caught && !h.s.ground[small].spent);
    CHECK(h.touch(small, 0) == HuntAction::None && h.s.wild[0].caught && h.s.card == std::vector<uint32_t>{0} &&
          h.s.ground[small].spent && h.hp(0) == 300);
    CHECK(h.touch(big, 0) == HuntAction::Caught && !h.s.ground[big].spent);
    h.s.card_capacity = h.s.card_used(h.w.t);
    CHECK(h.touch(big, 3) == HuntAction::CardFull && !h.s.wild[3].caught && !h.s.ground[big].spent);
    h.s.card_capacity = 96;
    h.s.max_stage = 3;
    CHECK(h.touch(big, 3) == HuntAction::TooStrong && !h.s.ground[big].spent);
    h.s.max_stage = 6;
    CHECK(h.touch(big, 3) == HuntAction::None && h.s.wild[3].caught);
}

void lights_bring_wild_ones_at_night() {
    GroundHunt a, b;
    for (GroundHunt* h : {&a, &b}) {
        h->s.night = true;
        CHECK(h->place("blue_light") == HuntAction::None && h->added == (std::vector<uint32_t>{4, 5}) &&
              h->s.wild.size() == 6);
    }
    CHECK(a.s == b.s);  // drawn from the session's own generator
    for (uint32_t i : a.added) {
        const Digimon& d = a.s.wild[i].record;
        CHECK((d.species == "pagumon" || d.species == "numemon") && d.hp == d.max_hp && d.hp > 0);
    }
    CHECK(a.place("yellow_light") == HuntAction::None && a.added.size() == 1);
    while (a.s.wild.size() < kMostWild) a.s.wild.push_back(a.s.wild[0]);
    const Farm before = a.f;
    CHECK(a.place("yellow_light") == HuntAction::Crowded && a.f == before);
    a.s.wild[0].caught = true;  // one gone makes room for one
    CHECK(a.place("blue_light") == HuntAction::Crowded && a.place("yellow_light") == HuntAction::None);
    b.s.season = 3;  // the fixture's winter night is empty
    CHECK(b.place("yellow_light") == HuntAction::NoOne);
}

// hunt_farm's farm (one Koromon), for the hunt's end.
Farm home_farm(const World&, uint32_t minutes) { return hunt_farm(minutes); }

// A session on gate_0 from `f` with the first `caught` wild Digimon on the card, `played` minutes in.
HuntSession caught_session(const World& w, Farm& f, uint32_t caught, uint32_t played) {
    HuntRefusal why;
    HuntSession s = *begin_hunt(f, w.h, w.g, "gate_0", -1, why);
    while (s.wild.size() < caught) s.wild.push_back(s.wild[0]);
    for (uint32_t i = 0; i < caught; i++) {
        s.wild[i].record.hp = 0;
        s.wild[i].record.stage = 2;  // within the rank's stage
        CHECK(s.scan(i, w.t) == HuntAction::None);
    }
    s.tick(played);
    return s;
}

void finish_passes_minutes_and_adds() {
    World w;
    Farm f = home_farm(w, 540);
    HuntSession s = caught_session(w, f, 1, 120);
    CHECK(s.card.size() == 1);
    Farm alone = f;  // the same minutes on the farm without the hunt's arrival, as a battle's away clock
    AwayClock away;
    clock_away_minutes(alone, 540, 120, away);
    const auto expected = back_at_base(alone, w.g, away);
    std::vector<Event> events;
    CHECK(finish_hunt(f, w.g, s, {0}, events) == FinishRefusal::None);
    CHECK(minute_of_day(f.clock) == 660 && away.units == 120);
    CHECK(f.digimon.size() == 2 && f.digimon[0] == alone.digimon[0]);
    const Digimon& n = f.digimon[1];
    const Digimon& wild = s.wild[s.card[0]].record;
    CHECK(n.species == wild.species && n.max_hp == wild.max_hp && n.hp == n.max_hp && n.tp == n.max_tp);
    CHECK(n.attack == wild.attack && n.nature == wild.nature && n.heat == wild.heat);
    CHECK(n.satiety == n.care.max_satiety && n.next_hunger == kHungerAfterMeal && n.stage_clock == 0);
    CHECK(std::find(f.guide.seen.begin(), f.guide.seen.end(), n.species) != f.guide.seen.end());
    CHECK(events.size() == expected.size() + 1 && events.back().kind == EventKind::Caught &&
          events.back().digimon == 1 && events.back().species == n.species);
}

void finish_at_22() {
    World w;
    Farm f = home_farm(w, 1200);
    HuntSession s = caught_session(w, f, 1, 120);  // to 22:00
    CHECK(s.over());
    std::vector<Event> events;
    CHECK(finish_hunt(f, w.g, s, {0}, events) == FinishRefusal::None);
    CHECK(minute_of_day(f.clock) == 420 && day_of_year(f.clock) == 1);
    const auto day = std::find_if(events.begin(), events.end(), [](const Event& e) { return e.kind == EventKind::DayStarted; });
    const auto caught = std::find_if(events.begin(), events.end(), [](const Event& e) { return e.kind == EventKind::Caught; });
    CHECK(day != events.end() && caught != events.end() && day < caught);
    CHECK(std::count_if(events.begin(), events.end(), [](const Event& e) { return e.kind == EventKind::DayStarted; }) == 1);
    CHECK(f.digimon.size() == 2 && f.digimon[1].satiety == f.digimon[1].care.max_satiety);
}

void finish_refuses() {
    World w;
    Farm f = home_farm(w, 540);
    HuntSession s = caught_session(w, f, 2, 60);
    CHECK(s.card.size() == 2);
    const Farm before = f;
    std::vector<Event> events;
    CHECK(finish_hunt(f, w.g, s, {0, 0}, events) == FinishRefusal::BadKeep && f == before && events.empty());
    CHECK(finish_hunt(f, w.g, s, {2}, events) == FinishRefusal::BadKeep && f == before);
    // 12 on the farm + 12 + 12 fit in 64; a farm already at 48 does not take two more
    Farm full = home_farm(w, 540);
    for (int k = 0; k < 3; k++) full.digimon.push_back(full.digimon[0]);
    const Farm full_before = full;
    CHECK(finish_hunt(full, w.g, s, {0, 1}, events) == FinishRefusal::OverCapacity && full == full_before);
    CHECK(finish_hunt(full, w.g, s, {1}, events) == FinishRefusal::None && full.digimon.size() == 5);
}

void release_all() {
    World w;
    Farm f = home_farm(w, 540);
    HuntSession s = caught_session(w, f, 2, 60);
    std::vector<Event> events;
    CHECK(finish_hunt(f, w.g, s, {}, events) == FinishRefusal::None);
    CHECK(f.digimon.size() == 1 && minute_of_day(f.clock) == 600);
    CHECK(std::none_of(events.begin(), events.end(), [](const Event& e) { return e.kind == EventKind::Caught; }));
}

void capacity_helpers() {
    World w;
    Farm f = home_farm(w, 540);
    CHECK(capacity_taken(f, w.g) == 12 && capacity_of(f, w.g) == 64);
    f.rank = 2;
    CHECK(capacity_of(f, w.g) == 96);
}

}  // namespace

// Where a species lives: the gates in table order, each with the times and the seasons its lists have it in.
void habitats_by_gate() {
    std::string error;
    const auto h = load_hunt(hunt_base_layer(), error);
    if (!h) return;
    const auto numemon = habitats(*h, "numemon");
    CHECK(numemon.size() >= 2 && numemon[0].gate->id == "gate_0" && numemon[1].gate->id == "gate_1");
    // on the Meadow: the days of spring, and the nights but winter's, which has none
    CHECK((numemon[0].seasons == std::array<uint8_t, 2>{0b0001, 0b0111}));
    CHECK((numemon[1].seasons == std::array<uint8_t, 2>{0b1111, 0b1111}));
    const auto punimon = habitats(*h, "punimon");
    CHECK(punimon.size() == 1 && (punimon[0].seasons == std::array<uint8_t, 2>{0b0001, 0}));
    CHECK(habitats(*h, "botamon").empty() && habitats(*h, "nobody").empty());
}

int main() {
    load_joins_layers();
    habitats_by_gate();
    load_refuses_unknown_species();
    load_refuses_bad_layer();
    gates_open_by_rank_and_title();
    night_by_longitude();
    hunt_minutes_rule();
    can_hunt_refusals();
    weight_caps_copies();
    herds_add_one();
    petimon_rare();
    empty_list();
    wild_record_in_band();
    wild_draw_deterministic();
    begin_charges_and_draws();
    tick_ends_hunt();
    partners_skip_eggs_and_babies();
    partners_skip_the_unwell_and_resting();
    begin_needs_a_partner();
    fight_refusals();
    fight_setup();
    fight_won_then_scan();
    fight_lost();
    scan_refusals();
    card_limits();
    session_deterministic();
    shots_take_hp_and_one_item();
    item_statuses();
    item_refusals();
    bombs_wait_for_the_blast();
    status_into_the_fight();
    a_larger_card();
    place_spends_or_refuses();
    wires_act_once_on_each();
    mines_and_meat_go_once();
    poison_bites_and_can_bring_down();
    traps_catch_what_the_scan_would();
    lights_bring_wild_ones_at_night();
    finish_passes_minutes_and_adds();
    finish_at_22();
    finish_refuses();
    release_all();
    capacity_helpers();
    if (failures) std::fprintf(stderr, "%d check(s) failed\n", failures);
    return failures ? 1 : 0;
}
