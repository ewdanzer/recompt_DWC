// The battle tables in the core (docs/plano-remake-batalha.md, task 8): battle.json and titles.json over the species,
// checked after loading, the free battle's daily draw (arm9:0x0206820C) and the rank's steps (ov008:0x02114B48).
#include <algorithm>
#include <cstdio>
#include <set>
#include <string>

#include "battle_data.hpp"
#include "battle_fixture.hpp"
#include "species.hpp"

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

SpeciesTable species() {
    std::string error;
    auto t = SpeciesTable::load(growth_species_layer(1440, true), error);
    if (!t) std::fprintf(stderr, "species: %s\n", error.c_str());
    return t ? *t : *SpeciesTable::load("", error);
}

std::optional<BattleData> load(const std::string& battle, const std::string& titles, std::string& error) {
    return BattleData::load(battle, titles, species(), error);
}

BattleData fixture() {
    std::string error;
    auto d = load(battle_layer(), titles_layer(), error);
    if (!d) {
        std::fprintf(stderr, "fixture: %s\n", error.c_str());
        std::abort();
    }
    return *d;
}

void test_tables_and_moves() {
    const BattleData d = fixture();
    CHECK(d.loaded());
    const BattleTables& t = d.tables();
    CHECK(t.levels[0].attack == 10 && t.levels[26].attack == 270 && t.levels[26].ap == 135 &&
          t.levels[26].defense == 216);
    CHECK(t.crit[0] == 1 && t.crit[3] == 8);
    CHECK(t.fields == 3 && t.field_by_type.size() == 8 && t.field_by_type[1][2] == 1 && t.field_by_type[0][2] == -1);
    CHECK(t.status_chance[8] == 80 && t.status_chance_alt[4] == 5 && t.status_ticks[14] == 600);
    CHECK(t.strategies[size_t(Strategy::Normal)].weights[0] == 20 &&
          t.strategies[size_t(Strategy::Special)].weights[0] == 40 &&
          t.strategies[size_t(Strategy::Support)].weights[4] == 90 &&
          t.strategies[size_t(Strategy::Normal)].tp_budget[7] == 70 &&
          t.strategies[size_t(Strategy::Normal)].walk[2] == 103);
    CHECK(t.nature_rage[0] == 100u && !t.nature_rage[1] && t.nature_rage[2] == 50u);

    const Move* special = d.move("koromon_special");
    CHECK(special && special->power == 150 && special->cls == MoveClass::Special &&
          special->element == Element::Heat && special->slot == 1 && special->tp_cost == 30 &&
          special->name == "koromon Blast" && special->status == 1 && special->kind == 1);
    const Move* normal = d.move("andromon_normal");
    CHECK(normal && normal->cls == MoveClass::Physical && normal->element == Element::None && normal->name.empty() &&
          normal->slot == 0 && normal->target == Target::Foe && !normal->range);
    CHECK(d.move("ghost_move") == nullptr);

    CHECK(d.support(0) == nullptr && d.support(4) == nullptr && d.support(30) == nullptr);
    const Move* heal = d.support(2);
    CHECK(heal && heal->id == "move_2" && heal->target == Target::Allies &&
          heal->effect.kind == SupportEffect::Heal && heal->effect.amount == 100 && heal->effect.all);
    const Move* buff = d.support(3);
    CHECK(buff && buff->effect.kind == SupportEffect::Buff && buff->effect.buff == 2 && buff->effect.ticks == 600);
    CHECK(d.support(1) && d.support(1)->effect.kind == SupportEffect::Provoke);
    CHECK(d.support_name(3) == "SP 3" && d.support_name(30).empty());

    const Species* koromon = d.species().find("koromon");
    CHECK(koromon && koromon->battle && koromon->battle->type == 0 && koromon->battle->crit_level == 1 &&
          koromon->battle->moves == std::vector<std::string>({"koromon_normal", "koromon_special"}) &&
          koromon->battle->sp_pairs[2][0] == 3 && !koromon->battle->attribute);
    CHECK(d.species().find("botamon") && !d.species().find("botamon")->battle);
}

void test_titles_and_ranks() {
    const BattleData d = fixture();
    CHECK(d.titles().size() == 3);
    const Title* spring = d.title("title_0");
    CHECK(spring && spring->name == "Spring Cup" && spring->season == 0 && spring->day == 3 && spring->rounds == 1 &&
          spring->team.size() == 3 && spring->team[1].species == "tokomon" && spring->team[1].hp == 310 &&
          spring->team[1].ap[0] == 21 && spring->team[0].sp[0] == 1 && !spring->team[0].nature &&
          spring->start_minute == 420 && spring->end_minute == 910 && spring->fee == 100 && spring->prize == 1000 &&
          spring->kind == 1 && spring->field == 1 && spring->rule.empty());
    const Title* rookie = d.title("title_1");
    CHECK(rookie && rookie->rule == "Rookies only" && rookie->team_size == 1 && rookie->min_stage == 3 &&
          rookie->max_stage == 3 && rookie->team[0].strategy == Strategy::Special);
    const Title* summer = d.title("title_2");
    CHECK(summer && summer->rounds == 2 && summer->group == 1 && summer->team[0].strategy == Strategy::Support);
    CHECK(d.title("title_9") == nullptr);

    // a title won at a time: 0, 1, 2 and 3 titles of group 0 give ranks 0, 0, 1 and 2
    uint32_t rank = 0;
    std::array<uint32_t, 5> won{};
    std::vector<uint32_t> seen;
    for (int n = 0; n <= 3; n++) {
        won[0] = uint32_t(n);
        rank = d.next_rank(rank, won);
        seen.push_back(rank);
    }
    CHECK(seen == std::vector<uint32_t>({0, 0, 1, 2}));
    CHECK(d.next_rank(2, won) == 2);                           // the step of rank 2 counts group 1
    CHECK(d.next_rank(2, {3, 1, 0, 0, 0}) == 3);
    CHECK(d.next_rank(3, {9, 9, 9, 9, 9}) == 3);               // past the steps it stays
    CHECK(d.next_rank(0, {9, 0, 0, 0, 0}) == 1);               // one step at a time
    CHECK(d.rank_steps().size() == 3 && d.rank_steps()[2].group == 1);
}

int stars_of(const BattleData& d, const std::string& id) {
    const FreeModel* m = d.free_model(id);
    return m ? int(m->stars) : -1;
}

void test_free_battle() {
    const BattleData d = fixture();
    CHECK(d.free_kind() == 2 && d.free_field() == 2 && d.free_models().size() == 6 && d.free_bands().size() == 3);
    CHECK(d.free_prize({"free_10", "free_12"}) == 300);
    const FreeModel* m = d.free_model("free_15");
    CHECK(m && m->name == "Team 15" && m->stars == 3 && m->member.species == "andromon" && m->member.hp == 330);

    uint64_t a = 7, b = 7;
    Rng ra{a}, rb{b};
    const FreeList one = d.draw_free_list(0, ra), two = d.draw_free_list(0, rb);
    CHECK(one.singles == two.singles && one.triples == two.triples && a == b && a != 7);

    bool singles_ok = true, triples_ok = true, extra_seen = false, twelve_in_winter = false;
    for (uint64_t seed = 0; seed < 300; seed++) {
        for (uint32_t season = 0; season < 4; season++) {
            uint64_t state = seed * 4 + season;
            Rng rng{state};
            const FreeList list = d.draw_free_list(season, rng);
            // bands 0 and 2 always, plus the drawn ones, in band order and without repeating a model
            std::vector<int> bands;
            for (const auto& id : list.singles) bands.push_back(stars_of(d, id) - 1);
            const std::set<std::string> distinct(list.singles.begin(), list.singles.end());
            singles_ok = singles_ok && std::is_sorted(bands.begin(), bands.end()) && bands.size() >= 2 &&
                         bands.size() <= 3 && distinct.size() == list.singles.size() &&
                         std::count(bands.begin(), bands.end(), 0) >= 1 &&
                         std::count(bands.begin(), bands.end(), 2) >= 1;
            extra_seen = extra_seen || bands.size() == 3;
            // a triple: the first of band b, the other two of band b + 1 (b - 1 at the last band)
            std::set<std::string> firsts;
            for (const auto& t : list.triples) {
                const int band = stars_of(d, t[0]) - 1, partner = band == 2 ? 1 : band + 1;
                triples_ok = triples_ok && band >= 0 && stars_of(d, t[1]) - 1 == partner &&
                             stars_of(d, t[2]) - 1 == partner && firsts.insert(t[0]).second;
            }
            triples_ok = triples_ok && list.triples.size() >= 2 && list.triples.size() <= 3;
            for (const auto& id : list.singles) twelve_in_winter = twelve_in_winter || (season >= 2 && id == "free_12");
        }
    }
    CHECK(singles_ok);
    CHECK(triples_ok);
    CHECK(extra_seen);
    CHECK(!twelve_in_winter);  // free_12 is in band 1's spring and summer lists only
}

void test_errors_name_the_path() {
    std::string error;
    const std::string battle = battle_layer(), titles = titles_layer();
    auto fails = [&](const std::string& b, const std::string& t, const std::string& expected) {
        error.clear();
        const bool refused = !load(b, t, error);
        if (!refused || error.find(expected) == std::string::npos)
            std::fprintf(stderr, "expected \"%s\", got \"%s\"\n", expected.c_str(), error.c_str());
        return refused && error.find(expected) != std::string::npos;
    };
    CHECK(fails(replace_once(battle, "\"id\": \"koromon_special\"", "\"id\": \"koromon_x\""), titles,
                "battle: species koromon: unknown move koromon_special"));
    CHECK(fails(battle_layer(26), titles, "battle: levels: minItems 27"));
    CHECK(fails(replace_once(battle, "[1, 0, 0], [0, 0, 0]", "[1, 0], [0, 0, 0]"), titles,
                "battle: fields.by_type[2]: 2 columns, not 3"));
    CHECK(fails(replace_once(battle, "\"move\": \"move_2\"", "\"move\": \"move_9\""), titles,
                "battle: support[2].move: unknown move move_9"));
    CHECK(fails(replace_once(battle, "{\"index\": 4, \"name\": \"SP 4\"", "{\"index\": 5, \"name\": \"SP 4\""), titles,
                "battle: support[4].index: 5"));
    CHECK(load(battle, replace_once(titles, "{\"group\": 1, \"titles\": 1}", "{\"group\": 0, \"titles\": 1}"),
               error));  // the same group again is fine
    CHECK(fails(battle,
                replace_once(titles, "[{\"group\": 0, \"titles\": 2}, {\"group\": 0, \"titles\": 3}",
                             "[{\"group\": 1, \"titles\": 2}, {\"group\": 0, \"titles\": 3}"),
                "titles: ranks.steps[1].group: goes down"));
    CHECK(fails(battle, replace_once(titles, "\"id\": \"title_1\"", "\"id\": \"title_0\""),
                "titles: duplicate id title_0"));
    CHECK(fails(battle, replace_once(titles, "\"species\": \"koromon\"", "\"species\": \"ghostmon\""),
                "titles: titles[0].team[0].species: unknown species ghostmon"));
    CHECK(fails(battle, replace_once(titles, "\"species\": \"koromon\"", "\"species\": \"botamon\""),
                "titles: titles[0].team[0].species: botamon has no battle data"));
    CHECK(fails(battle, replace_once(titles, "\"general\": [\"free_11\"]", "\"general\": [\"free_99\"]"),
                "titles: free_battle.bands[0].general[0]: unknown model free_99"));
    CHECK(fails(battle, replace_once(titles, "\"min_stage\": 3, \"max_stage\": 3", "\"min_stage\": 4, \"max_stage\": 3"),
                "titles: titles[1]: min_stage 4 past max_stage 3"));
    CHECK(fails(battle, "", "titles: empty while battle is not"));
    CHECK(fails("", titles, "battle: empty while titles is not"));
}

// docs/plano-remake-campeonato.md, task 2: the events of the titles layer.
void test_events_load() {
    const BattleData d = fixture();
    CHECK(d.events().size() == 2);
    const EventData* q = d.event("event_qualifiers");
    const EventData* c = d.event("event_championship");
    CHECK(q && c && d.event("nope") == nullptr);
    if (!q || !c) return;
    CHECK(q->index == 0 && q->prize == 5000 && q->field == 1 && q->kind == 0 && q->team_size == 3 &&
          q->name == "Qualifiers" && q->rule == "Invented rule");
    CHECK(q->rounds.size() == 3 && q->rounds[0].size() == 2 && q->rounds[2].size() == 1);
    CHECK(c->rounds.size() == 5 && c->index == 1 && c->prize == 30000);
    CHECK(q->rounds[0][1].name == "Team A2" && q->rounds[0][1].team.size() == 3 &&
          q->rounds[0][1].team[0].species == "tokomon" && q->rounds[0][1].team[0].hp == 310);
    CHECK(c->rounds[4][0].team.size() == 1 && c->rounds[4][0].team[0].species == "andromon");

    std::string error;
    const std::string battle = battle_layer(), titles = titles_layer();
    auto fails = [&](const std::string& t, const std::string& expected) {
        error.clear();
        const bool refused = !load(battle, t, error);
        if (!refused || error.find(expected) == std::string::npos)
            std::fprintf(stderr, "expected \"%s\", got \"%s\"\n", expected.c_str(), error.c_str());
        return refused && error.find(expected) != std::string::npos;
    };
    CHECK(fails(replace_once(titles, "{\"name\": \"Team A1\", \"team\": [{\"species\": \"koromon\"",
                             "{\"name\": \"Team A1\", \"team\": [{\"species\": \"ghostmon\""),
                "titles: events[0].rounds[0].teams[0].team[0].species: unknown species ghostmon"));
    const size_t from = titles.find("\"rounds\": [{\"teams\"", titles.find("event_championship"));
    const size_t to = titles.find("],\n    \"free_battle\"");  // the championship and the events end there
    std::string no_rounds = titles;
    no_rounds.replace(from, to - from, "\"rounds\": []}");
    CHECK(fails(no_rounds, "titles: events[1].rounds: minItems 1"));
    CHECK(fails(replace_once(titles, "\"id\": \"event_championship\"", "\"id\": \"event_qualifiers\""),
                "titles: duplicate id event_qualifiers"));
    CHECK(fails(replace_once(titles, "\"id\": \"event_qualifiers\"", "\"id\": \"title_0\""),
                "titles: duplicate id title_0"));

    // a layer without events (the ones before the b3) has none
    const size_t start = titles.find("\n    \"events\": [");
    const size_t end = titles.find("\n    \"free_battle\"");
    std::string without = titles;
    without.erase(start, end - start);
    const auto old = load(battle, without, error);
    CHECK(old && old->events().empty() && old->event("event_qualifiers") == nullptr);
}

void test_empty_layers() {
    std::string error;
    const auto d = load("", "", error);
    CHECK(d && !d->loaded() && error.empty());
    if (!d) return;
    CHECK(d->move("koromon_normal") == nullptr && d->support(2) == nullptr && d->titles().empty() &&
          d->free_models().empty() && d->next_rank(0, {9, 9, 9, 9, 9}) == 0);
    uint64_t state = 3;
    Rng rng{state};
    const FreeList list = d->draw_free_list(0, rng);
    CHECK(list.singles.empty() && list.triples.empty() && state == 3);
}

}  // namespace

int main() {
    test_tables_and_moves();
    test_titles_and_ranks();
    test_free_battle();
    test_errors_name_the_path();
    test_empty_layers();
    test_events_load();
    if (failures) std::fprintf(stderr, "%d check(s) failed\n", failures);
    else std::printf("battle data: all checks passed\n");
    return failures ? 1 : 0;
}
