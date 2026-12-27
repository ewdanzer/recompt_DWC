// The growth tables from the player's ROM (docs/desenho-remake-ciclo-treino.md, "Camada base"): the evolutions, the
// facility kinds, the rules and the species' new fields, and the base-layer documents that carry them.
//   test_growth_layer <rom>
#include <algorithm>
#include <cstdio>
#include <string>

#include "growth_tables.hpp"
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

// The game's category order (docs/rom-facts.md, "Treino").
enum : uint32_t { Virus, Vaccine, Data, Dragon, Beast, Aquatic, Bird, Machine, Holy, InsectPlant, Dark, Heat, Cold,
                  Thunder, Light, Darkness, Hp, Tp, Attack, Defense, Wisdom, Speed };

bool only(const Candidate& c, uint32_t category, int32_t min) {
    for (uint32_t i = 0; i < 11; i++)
        if (c.affinity_min[i] != (i == category ? min : 0)) return false;
    return c.battles == 0 && c.win_rate == 0 && c.generation == 0 && c.care_mistakes == 0;
}

bool valid(const std::string& schema, const std::string& text) {
    std::string error;
    const auto s = core::Schema::builtin(schema, error);
    const auto doc = core::json::parse(text);
    if (!s || !doc) {
        std::fprintf(stderr, "%s: %s\n", schema.c_str(), s ? "not JSON" : error.c_str());
        return false;
    }
    const auto errors = s->validate(*doc);
    if (!errors.empty()) std::fprintf(stderr, "%s: %s = %s\n", schema.c_str(), errors[0].path.c_str(), errors[0].rule.c_str());
    return errors.empty();
}

}  // namespace

int main(int argc, char** argv) {
    if (argc != 2) {
        std::fprintf(stderr, "usage: test_growth_layer <rom>\n");
        return 2;
    }
    const ntr::Rom rom = ntr::Rom::open(argv[1]);
    CHECK(ydie::check_rom(rom).ok());

    const std::vector<SpeciesEntry> species = read_species(rom);
    CHECK(species.size() == 228);
    const SpeciesEntry& botamon = species.at(14);
    CHECK(botamon.deadline == 1440 && botamon.size > 0);
    CHECK((botamon.stat_levels == std::array<uint32_t, 11>{1, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0}));

    const std::vector<Candidate> evolutions = read_evolutions(rom);
    CHECK(evolutions.size() == 477);
    std::vector<uint32_t> sources;
    for (const auto& c : evolutions) sources.push_back(c.from);
    std::sort(sources.begin(), sources.end());
    // 179 entries; species 160 (an Ultimate) has none (docs/rom-facts.md, "Evolução")
    CHECK(std::unique(sources.begin(), sources.end()) - sources.begin() == 178);
    CHECK(std::none_of(evolutions.begin(), evolutions.end(), [](const Candidate& c) { return c.from == 160; }));
    CHECK(std::all_of(evolutions.begin(), evolutions.end(), [](const Candidate& c) { return c.to < 228; }));
    std::vector<Candidate> from_botamon;
    for (const auto& c : evolutions)
        if (c.from == 14) from_botamon.push_back(c);
    CHECK(from_botamon.size() == 3);
    if (from_botamon.size() == 3) {
        CHECK(from_botamon[0].to == 24 && !from_botamon[0].is_default && only(from_botamon[0], Holy, 20));
        CHECK(from_botamon[1].to == 26 && !from_botamon[1].is_default && only(from_botamon[1], Dark, 20));
        CHECK(from_botamon[2].to == 21 && from_botamon[2].is_default);
    }

    const std::vector<FacilityKind> facilities = read_facilities(rom);
    CHECK(facilities.size() == 37);
    if (facilities.size() == 37) {
        CHECK(facilities[0].name == "Empty Lot" && facilities[1].name == "Playground" &&
              facilities[15].name == "Mini Infirmary" && facilities[35].name == "Waiting Room");
        // the names of arm9:0x020C92C0, not the texts in order; the capacities; who likes it
        CHECK(facilities[27].name == "Mini Playground" && facilities[28].name == "Infirmary" &&
              facilities[36].name == "Lid");
        CHECK(facilities[35].capacity == 8 && facilities[0].capacity == 2 && facilities[2].capacity == 10 &&
              facilities[1].capacity == 6 && facilities[6].capacity == 8 && facilities[28].capacity == 4);
        CHECK(facilities[1].likes == 1 && facilities[34].likes == 0x81 && facilities[35].likes == 0);
        const FacilityKind& lot = facilities[0];
        CHECK(lot.outcomes.size() == 3);
        if (lot.outcomes.size() == 3) {
            CHECK(lot.outcomes[0].weight == 70 && lot.outcomes[1].weight == 20 && lot.outcomes[2].weight == 10);
            CHECK(lot.outcomes[0].gains.size() == 2 && lot.outcomes[0].gains[0].category == Defense &&
                  lot.outcomes[0].gains[0].amount == 5 && lot.outcomes[0].gains[1].category == Attack &&
                  lot.outcomes[0].gains[1].amount == -4);
        }
        CHECK(lot.effects.size() == 3);
        if (lot.effects.size() == 3) {
            CHECK(lot.effects[0].kind == 0 && lot.effects[0].amount == -1);
            CHECK(lot.effects[1].kind == 1 && lot.effects[1].amount == -120);
            CHECK(lot.effects[2].kind == 5 && lot.effects[2].amount == 1);
        }
        CHECK(facilities[35].outcomes.empty() && facilities[35].effects.empty() && facilities[35].timed.empty());
        // the Mini Infirmary: HP +8 every 2 ticks, stress -1 every 6 (docs/rom-facts.md, "Enfermaria")
        CHECK(facilities[15].timed.size() == 2 && facilities[15].timed[1].every == 6 &&
              facilities[15].timed[1].kind == 2 && facilities[15].timed[1].amount == -1 && facilities[15].timed[0].every == 2 &&
              facilities[15].timed[0].kind == 1 && facilities[15].timed[0].amount == 8);
        CHECK(facilities[36].outcomes.empty() && facilities[36].effects.empty());
    }

    const Rules rules = read_rules(rom, species);
    CHECK((rules.stat_table[0] == std::array<uint32_t, 7>{200, 10, 10, 10, 10, 10, 10}));
    CHECK(rules.stat_table[24][0] == 6200);
    CHECK(rules.ranks[0].max_stage == 3 && rules.ranks[0].capacity == 64 && rules.ranks[0].cells == 14 &&
          rules.ranks[0].cage_levels == 1);
    CHECK(rules.ranks[7].max_stage == 6 && rules.ranks[7].capacity == 192 && rules.ranks[7].cage_levels == 2);
    CHECK(rules.ranks[9].capacity == 200 && rules.ranks[9].cells == 20 && rules.ranks[9].cage_levels == 3);
    CHECK(rules.extension_by_stage[1] == 5760 && rules.extension_by_stage[6] == 0);
    // modifier columns: summer, winter, level1, level2, jitter; rows 0..21 categories, 22 + kind the effects
    CHECK(rules.modifiers[Holy][0] == 2 && rules.modifiers[Holy][4] == 4);
    CHECK(rules.modifiers[Hp][0] == 10 && rules.modifiers[Hp][4] == 20);
    CHECK(rules.modifiers[22 + 1][2] == 2 && rules.modifiers[22 + 1][3] == 3 && rules.modifiers[22 + 1][4] == 50);
    CHECK(rules.modifiers[22 + 5][1] == 1);

    CHECK(valid("species", base_layer_json(species)));
    CHECK(valid("evolutions", evolutions_layer_json(evolutions, species)));
    CHECK(valid("facilities", facilities_layer_json(facilities)));
    CHECK(valid("rules", rules_layer_json(rules)));

    if (failures) std::fprintf(stderr, "%d check(s) failed\n", failures);
    else std::printf("growth layer: %zu evolutions, %zu facilities, all checks passed\n", evolutions.size(),
                     facilities.size());
    return failures ? 1 : 0;
}
