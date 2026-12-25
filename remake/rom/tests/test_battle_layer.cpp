// The battle tables from the player's ROM (docs/desenho-remake-batalha.md, "Camada base"): the battle numbers, the
// moves and SP, the species' battle fields, the titles, the free battle and the rank, and the base-layer documents
// that carry them.
//   test_battle_layer <rom>
#include <algorithm>
#include <cstdio>
#include <string>

#include "battle_data.hpp"
#include "battle_tables.hpp"
#include "game_text.hpp"
#include "json.hpp"
#include "known_rom.hpp"
#include "ntr/rom.hpp"
#include "schema.hpp"
#include "species_table.hpp"

static int failures = 0;
#define CHECK(cond)                                                                    \
    do {                                                                               \
        if (!(cond)) {                                                                 \
            std::fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond); \
            failures++;                                                                \
        }                                                                              \
    } while (0)

namespace {

using namespace remake::rom;
namespace core = remake::core;

bool valid(const std::string& schema, const std::string& text) {
    std::string error;
    const auto s = core::Schema::builtin(schema, error);
    const auto doc = core::json::parse(text);
    if (!s || !doc) {
        std::fprintf(stderr, "%s: %s\n", schema.c_str(), s ? "not JSON" : error.c_str());
        return false;
    }
    const auto errors = s->validate(*doc);
    if (!errors.empty()) std::fprintf(stderr, "%s: %s\n", schema.c_str(), core::describe(errors).c_str());
    return errors.empty();
}

const MoveEntry* move(const BattleTables& t, uint32_t index) {
    for (const auto& m : t.moves)
        if (m.index == index) return &m;
    return nullptr;
}

}  // namespace

int main(int argc, char** argv) {
    if (argc != 2) {
        std::fprintf(stderr, "usage: test_battle_layer <rom>\n");
        return 2;
    }
    const ntr::Rom rom = ntr::Rom::open(argv[1]);
    CHECK(ydie::check_rom(rom).ok());
    const std::vector<std::string> text = read_game_text(rom, "ui/txt/txt_list_txt.dat");

    const BattleTables t = read_battle_tables(rom);
    CHECK(t.levels.size() == 27 && t.levels[0].attack == 10 && t.levels[24].attack == 310 &&
          t.levels[24].ap == 310 && t.levels[24].defense == 310);
    CHECK((t.crit == std::array<int32_t, 4>{2, 3, 5, 7}));
    // docs/rom-facts.md, "Luta": 11 fields for 8 types; field 2 favours type 2 and hinders types 1, 3 and 4
    CHECK(t.field_count == 11 && t.field_by_type.size() == 8);
    if (t.field_by_type.size() == 8) {
        CHECK(t.field_by_type[2][2] == 1 && t.field_by_type[1][2] == -1 && t.field_by_type[3][2] == -1 &&
              t.field_by_type[4][2] == -1 && t.field_by_type[0][2] == 0);
        CHECK(std::all_of(t.field_by_type.begin(), t.field_by_type.end(),
                          [](const std::vector<int32_t>& row) { return row.size() == 11 && row[0] == 0; }));
    }
    CHECK(t.status_ticks[1] == 600 && t.status_ticks[14] == 900);
    CHECK(t.strategies[0].weights[4] == 103 && t.strategies[2].tp_budget[7] == 80);  // index 0 = more specials
    CHECK(t.nature_rage[0] == 100 && t.nature_rage[3] < 0);

    // the SP: 29 with a name besides "none"
    CHECK(t.support_names.size() == 30);
    if (t.support_names.size() == 30) {
        CHECK(t.support_names[11] == text.at(1287) && t.support_names[19] == text.at(1295));
        CHECK(std::count_if(t.support_names.begin() + 1, t.support_names.end(),
                            [](const std::string& s) { return !s.empty(); }) == 29);
    }
    CHECK(t.support_move.size() == 30 && t.support_move[0] == -1 && t.support_move[2] == 2);
    // the heal SP and what they give (docs/rom-facts.md, "Luta", step 2)
    const int32_t heals[6] = {300, 900, 2100, 200, 600, 1400};
    for (uint32_t sp = 2; sp <= 7; sp++) {
        const MoveEntry* m = move(t, sp);
        CHECK(m && m->cls == 2 && m->effect == MoveEntry::Heal && m->effect_amount == heals[sp - 2] &&
              m->effect_all == (sp >= 5));
    }
    const MoveEntry* buff = move(t, 11);  // Powerful All
    CHECK(buff && buff->effect == MoveEntry::Buff && buff->effect_buff == 1 && buff->effect_all && buff->effect_ticks == 900);
    const MoveEntry* revive = move(t, 29);
    CHECK(revive && revive->effect == MoveEntry::Revive && revive->effect_amount == 30);

    // elements by the moves (docs/rom-facts.md, "Golpes"): 3 light (Angemon), 4 darkness (LadyDevimon), 5 thunder
    const MoveEntry* light = move(t, 170);
    const MoveEntry* dark = move(t, 441);
    const MoveEntry* thunder = move(t, 66);
    CHECK(light && light->element == 3 && dark && dark->element == 4 && thunder && thunder->element == 5);
    // the names: the encyclopedia's (ov016:0x02116AF0), none for a species' first move
    const MoveEntry* named = move(t, 331);
    CHECK(named && named->name == "Celestial Arrow" && named->cls == 1);
    const MoveEntry* normal = move(t, 483);
    CHECK(normal && normal->name.empty() && normal->cls == 0 && normal->power == 100);
    CHECK(!move(t, 0) && !move(t, 30));

    // the species' battle fields: WarGreymon's three moves, the route's specials (task 2)
    const std::vector<SpeciesEntry> species = read_species(rom);
    CHECK(species.size() == 228);
    if (species.size() == 228) {
        CHECK(species[189].battle && species[189].battle->moves == std::vector<uint32_t>({483, 484, 485}));
        const auto& b210 = species[210].battle;
        CHECK(b210 && std::count(b210->moves.begin(), b210->moves.end(), 549) == 1 &&
              std::count(b210->moves.begin(), b210->moves.end(), 550) == 1);
        CHECK(!species[14].battle);  // Botamon has no moves
        CHECK(species[189].battle && species[189].battle->type < 8 && species[189].battle->crit_level <= 3);
        // the model's scale, which sets the walk: ToyAgumon 0.9, Tunomon 0.8 (task 15)
        CHECK(species[50].battle && species[50].battle->scale == 900 && species[23].battle &&
              species[23].battle->scale == 800);
    }

    // titles, free battle and rank (docs/rom-facts.md, "Títulos e campeonato")
    const TitleTables titles = read_titles(rom, species);
    CHECK(titles.titles.size() == 62);
    if (titles.titles.size() == 62) {
        const TitleEntry& ace = titles.titles[8];
        CHECK(ace.name == text.at(683) && ace.season == 0 && ace.day == 3 && ace.fee == 100 && ace.prize == 5300 &&
              ace.group == 0 && !ace.team.empty());
        CHECK(std::all_of(titles.titles.begin(), titles.titles.end(), [](const TitleEntry& e) {
            return e.team_size >= 1 && e.team_size <= 3 && !e.team.empty() && e.team.size() <= 3 &&
                   e.start_minute == 420 && e.end_minute == 910;
        }));
    }
    // the qualifiers and the championship (docs/desenho-remake-campeonato.md, "Os eventos")
    CHECK(titles.events.size() == 2);
    if (titles.events.size() == 2) {
        const EventEntry& q = titles.events[0];
        const EventEntry& c = titles.events[1];
        const auto sizes = [](const EventEntry& e) {
            std::vector<size_t> n;
            for (const auto& r : e.rounds) n.push_back(r.size());
            return n;
        };
        CHECK(q.index == 0 && q.prize == 50000 && sizes(q) == (std::vector<size_t>{6, 6, 4}) && q.field == 10);
        CHECK(c.index == 1 && c.prize == 300000 && sizes(c) == (std::vector<size_t>{4, 3, 2, 2, 1}) && c.field == 10);
        CHECK(q.name == text.at(799) && c.name == text.at(800) && q.rule == text.at(801));
        if (sizes(q).size() == 3 && sizes(c).size() == 5)
            CHECK(q.rounds[0][0].record == 71 && c.rounds[4][0].record == 98 && c.rounds[4][0].name == text.at(901));
        CHECK(std::all_of(q.rounds.begin(), q.rounds.end(), [](const auto& r) {
            return std::all_of(r.begin(), r.end(), [](const EventTeamEntry& t) { return t.team.size() == 3; });
        }));
    }
    CHECK(titles.models.size() == 120 && titles.bands.size() == 10);
    if (!titles.models.empty()) CHECK(titles.models[0].index == 456 && titles.models[0].stars >= 1);
    CHECK(titles.rank_steps.size() == 7 && titles.rank_steps[0] == std::make_pair(0u, 2u));

    // the documents
    CHECK(valid("battle", battle_layer_json(t)));
    CHECK(valid("titles", titles_layer_json(titles, species)));
    const auto tdoc = core::json::parse(titles_layer_json(titles, species));
    const core::json::Value* events = tdoc ? tdoc->find("events") : nullptr;
    CHECK(events && events->items().size() == 2);
    if (events && events->items().size() == 2) {
        const core::json::Value& c = events->items()[1];
        CHECK(c.find("id") && c.find("id")->as_string() == "event_championship" && c.find("rounds") &&
              c.find("rounds")->items().size() == 5 && c.find("field") && c.find("field")->as_int() == 10);
    }
    CHECK(valid("species", base_layer_json(species)));
    const auto doc = core::json::parse(base_layer_json(species));
    CHECK(doc && doc->find("species") && (*doc->find("species")).items().at(189).find("battle"));

    // the core loads them: every move, team species and band model resolves
    std::string error;
    const auto table = core::SpeciesTable::load(base_layer_json(species), error);
    if (!table) std::fprintf(stderr, "species: %s\n", error.c_str());
    CHECK(table.has_value());
    if (table) {
        const auto data = core::BattleData::load(battle_layer_json(t), titles_layer_json(titles, species), *table, error);
        if (!data) std::fprintf(stderr, "battle data: %s\n", error.c_str());
        CHECK(data && data->loaded() && data->titles().size() == 62 && data->free_models().size() == 120);
        if (data) {
            uint64_t state = 1;
            core::Rng rng{state};
            const core::FreeList list = data->draw_free_list(0, rng);
            CHECK(list.singles.size() >= 5 && list.singles.size() <= 9 && list.triples.size() >= 5 &&
                  list.triples.size() <= 9);
            CHECK(data->next_rank(0, {2, 0, 0, 0, 0}) == 1 && data->next_rank(0, {1, 0, 0, 0, 0}) == 0);
        }
    }

    if (failures) std::fprintf(stderr, "%d check(s) failed\n", failures);
    else std::printf("battle layer: all checks passed\n");
    return failures ? 1 : 0;
}
