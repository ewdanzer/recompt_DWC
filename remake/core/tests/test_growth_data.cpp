// The growth tables in the core (docs/desenho-remake-ciclo-treino.md, "Como fica"): the base layers joined with the
// remake layer, checked after the join, and the stat ranges.
#include <cstdio>
#include <limits>
#include <string>

#include "growth_data.hpp"
#include "growth_fixture.hpp"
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

const char* kNoRemake = R"({"layer": "remake", "format": 2, "evolutions": []})";

SpeciesTable table() {
    std::string error;
    auto t = SpeciesTable::load(growth_species_layer(), error);
    if (!t) std::fprintf(stderr, "species: %s\n", error.c_str());
    return t ? *t : *SpeciesTable::load("", error);
}

std::optional<GrowthData> load(const std::string& evolutions, const std::string& remake, const std::string& facilities,
                               const std::string& rules, std::string& error) {
    return GrowthData::load(evolutions, remake, facilities, rules, table(), error);
}

bool fails_with(const std::string& evolutions, const std::string& remake, const std::string& facilities,
                const std::string& rules, std::initializer_list<const char*> words) {
    std::string error;
    const bool failed = !load(evolutions, remake, facilities, rules, error);
    bool all = failed;
    for (const char* w : words) all = all && error.find(w) != std::string::npos;
    if (!all) std::fprintf(stderr, "expected an error with those words, got \"%s\"\n", error.c_str());
    return all;
}

void test_candidates_in_priority_order() {
    std::string error;
    const auto g = load(kGrowthEvolutions, kNoRemake, kGrowthFacilities, growth_rules(), error);
    if (!g) std::fprintf(stderr, "%s\n", error.c_str());
    CHECK(g.has_value());
    if (!g) return;
    const auto c = g->candidates("botamon");
    CHECK(c.size() == 3);
    if (c.size() == 3) {
        CHECK(c[0]->to == "tokomon" && !c[0]->is_default && c[0]->requirements.size() == 1 &&
              c[0]->requirements[0].kind == Requirement::Affinity && c[0]->requirements[0].what == Category::Holy &&
              c[0]->requirements[0].value == 20);
        CHECK(c[1]->to == "pagumon" && c[1]->requirements[0].what == Category::Dark);
        CHECK(c[2]->to == "koromon" && c[2]->is_default);
    }
    const auto k = g->candidates("koromon");
    CHECK(k.size() == 1 && k[0]->requirements.size() == 2 && k[0]->requirements[0].kind == Requirement::CareMistakesMin &&
          k[0]->requirements[0].value == 3 && k[0]->requirements[1].kind == Requirement::EggReturns);
    CHECK(g->candidates("numemon").empty() && g->candidates("nothing").empty());
    const FacilityKind* lot = g->facility("empty_lot");
    CHECK(lot && lot->name == "Empty Lot" && lot->index == 0 && lot->outcomes.size() == 3 &&
          lot->outcomes[0].weight == 70 && lot->outcomes[0].gains[0].category == Category::Defense &&
          lot->outcomes[0].gains[1].amount == -4 && lot->effects.size() == 3 &&
          lot->effects[1].kind == EffectKind::Hp && lot->effects[1].amount == -120);
    CHECK(g->facility("waiting_room") && g->facility("waiting_room")->outcomes.empty() && g->facility("nothing") == nullptr);
    CHECK(g->facility("waiting_room")->capacity == 8 && g->facility("empty_lot")->capacity == 2);
    CHECK(g->facilities().size() == 2);
    const Rules& r = g->rules();
    CHECK(r.loaded && r.ranks.size() == 10 && r.ranks[0].max_stage == 3 && r.ranks[0].capacity == 64 &&
          r.ranks[0].cells == 8 && r.ranks[8].cage_levels == 3);
    CHECK(r.extension_by_stage.size() == 7 && r.extension_by_stage[1] == 5760);
    CHECK(r.by_category[size_t(Category::Hp)].summer == 10 && r.by_category[size_t(Category::Holy)].jitter == 4);
    CHECK(r.by_effect[size_t(EffectKind::Hp)].jitter == 50 && r.by_effect[size_t(EffectKind::Fatigue)].winter == 1);
}

void test_remake_layer_replaces_and_adds() {
    std::string error;
    const auto g = load(kGrowthEvolutions, R"({"layer": "remake", "format": 2, "evolutions": [
        {"from": "botamon", "to": "tokomon", "priority": 30, "default": false,
         "requirements": [{"kind": "stat", "stat": "wisdom", "min": 40}]},
        {"from": "botamon", "to": "numemon", "priority": 25, "default": false,
         "requirements": [{"kind": "battles", "min": 2}, {"kind": "win_rate", "min": 50}]}]})",
                        kGrowthFacilities, growth_rules(), error);
    if (!g) std::fprintf(stderr, "%s\n", error.c_str());
    CHECK(g.has_value());
    if (!g) return;
    const auto c = g->candidates("botamon");
    CHECK(c.size() == 4);
    if (c.size() == 4) {
        CHECK(c[0]->to == "tokomon" && c[0]->requirements.size() == 1 &&
              c[0]->requirements[0].kind == Requirement::Stat && c[0]->requirements[0].what == Category::Wisdom &&
              c[0]->requirements[0].value == 40);
        CHECK(c[1]->to == "numemon" && c[1]->requirements[0].kind == Requirement::Battles &&
              c[1]->requirements[1].kind == Requirement::WinRate && c[1]->requirements[1].value == 50);
        CHECK(c[2]->to == "pagumon" && c[3]->to == "koromon");
    }
    // the compiled-in remake layer (empty for now) is what the short form joins
    const auto builtin = GrowthData::load(kGrowthEvolutions, kGrowthFacilities, growth_rules(), table(), error);
    CHECK(builtin && builtin->candidates("botamon").size() == 3);
}

void test_errors_name_the_path() {
    CHECK(fails_with(R"({"layer": "base", "format": 2, "evolutions": [{"from": "botamon", "to": "ghostmon",
        "priority": 0, "default": true, "requirements": []}]})", kNoRemake, kGrowthFacilities, growth_rules(),
                     {"evolutions[0].to: unknown species ghostmon"}));
    CHECK(fails_with(kGrowthEvolutions, R"({"layer": "remake", "format": 2, "evolutions": [{"from": "nobody",
        "to": "koromon", "priority": 0, "default": true, "requirements": []}]})", kGrowthFacilities, growth_rules(),
                     {"remake", "evolutions[0].from: unknown species nobody"}));
    CHECK(fails_with(kGrowthEvolutions, kNoRemake, kGrowthFacilities, growth_rules(24), {"rules.stat_table: 25 rows"}));
    CHECK(fails_with(kGrowthEvolutions, kNoRemake, kGrowthFacilities, growth_rules(25, 8),
                     {"rules.extension_by_stage: 7 entries"}));
    CHECK(fails_with(kGrowthEvolutions, kNoRemake, R"({"layer": "base", "format": 1, "facilities": [{"id": "a",
        "index": 0, "name": "A", "outcomes": [{"weight": 70, "gains": []}, {"weight": 20, "gains": []},
        {"weight": 20, "gains": []}], "effects": []}]})", growth_rules(), {"facilities[0].outcomes", "100"}));
    CHECK(fails_with(kGrowthEvolutions, kNoRemake, R"({"layer": "base", "format": 1, "facilities": [{"id": "a",
        "index": 0, "name": "A", "outcomes": [{"weight": 10, "gains": []}, {"weight": 10, "gains": []},
        {"weight": 10, "gains": []}, {"weight": 10, "gains": []}], "effects": []}]})", growth_rules(),
                     {"facilities[0].outcomes", "3"}));
    CHECK(fails_with(kGrowthEvolutions, kNoRemake, R"({"layer": "base", "format": 1, "facilities": [
        {"id": "a", "index": 0, "name": "A", "outcomes": [], "effects": []},
        {"id": "a", "index": 1, "name": "B", "outcomes": [], "effects": []}]})", growth_rules(),
                     {"facilities", "duplicate id a"}));
    CHECK(fails_with(R"({"layer": "base", "format": 1, "evolutions": []})", kNoRemake, kGrowthFacilities,
                     growth_rules(), {"evolutions", "format"}));
    CHECK(fails_with(kGrowthEvolutions, kNoRemake, kGrowthFacilities, "{\"layer\": ", {"rules", "line"}));
}

void test_ranges() {
    std::string error;
    const auto g = load(kGrowthEvolutions, kNoRemake, kGrowthFacilities, growth_rules(), error);
    const SpeciesTable t = table();
    const Species* botamon = t.find("botamon");
    const Species* numemon = t.find("numemon");
    CHECK(g && botamon && numemon);
    if (!g || !botamon || !numemon) return;
    // level 1: rows 1 and 4; hp 200 + 80r, the others 10 + 4r
    const StatRange hp = g->range(*botamon, Category::Hp);
    CHECK(hp.min == 280 && hp.max == 520 - 10);
    const StatRange tp = g->range(*botamon, Category::Tp);  // level 0
    CHECK(tp.min == 10 && tp.max == 22 - 1);
    // the AP start three rows lower: heat level 1 -> rows 0 and 4
    const StatRange heat = g->range(*botamon, Category::Heat);
    CHECK(heat.min == 10 && heat.max == 26 - 1);
    const StatRange numemon_heat = g->range(*numemon, Category::Heat);  // level 4 -> rows 1 and 7
    CHECK(numemon_heat.min == 14 && numemon_heat.max == 38 - 1);
    // level 23 caps at row 24
    const StatRange attack = g->range(*numemon, Category::Attack);
    CHECK(attack.min == 10 + 4 * 23 && attack.max == 10 + 4 * 24 - 1);
    const StatRange holy = g->range(*botamon, Category::Holy);
    CHECK(holy.min == std::numeric_limits<int32_t>::min() && holy.max == std::numeric_limits<int32_t>::max());
}

void test_categories_and_empty_layers() {
    CHECK(category_from_id("insect_plant") == Category::InsectPlant && category_id(Category::Darkness) == "darkness");
    CHECK(!category_from_id("luck").has_value());
    std::string error;
    const auto empty = GrowthData::load("", "", "", table(), error);
    if (!empty) std::fprintf(stderr, "%s\n", error.c_str());
    CHECK(empty && empty->candidates("botamon").empty() && empty->facilities().empty() && !empty->rules().loaded);
    const SpeciesTable t = table();
    CHECK(empty && t.find("botamon") && empty->range(*t.find("botamon"), Category::Hp).min == 0);
}

// A timed effect (docs/rom-facts.md, "Enfermaria"): it reaches the facility kind as the layer says it.
void test_timed_effects() {
    std::string error;
    const std::string empty = "\"effects\": []";
    const std::string facilities = std::string(kGrowthFacilities).replace(
        std::string(kGrowthFacilities).find(empty), empty.size(),
        "\"effects\": [], \"timed\": [{\"every\": 2, \"kind\": \"hp\", \"amount\": 8}, "
        "{\"every\": 6, \"kind\": \"fatigue\", \"amount\": -1}]");
    const auto g = GrowthData::load(kGrowthEvolutions, kNoRemake, facilities, growth_rules(), table(), error);
    if (!g) std::fprintf(stderr, "%s\n", error.c_str());
    const FacilityKind* ice = g ? g->facility("waiting_room") : nullptr;
    CHECK(ice && ice->timed.size() == 2 && ice->timed[0].every == 2 && ice->timed[0].kind == EffectKind::Hp &&
          ice->timed[0].amount == 8 && ice->timed[1].kind == EffectKind::Fatigue && ice->timed[1].amount == -1);
    const FacilityKind* lot = g ? g->facility("empty_lot") : nullptr;
    CHECK(lot && lot->timed.empty());
}

}  // namespace

int main() {
    test_timed_effects();
    test_candidates_in_priority_order();
    test_remake_layer_replaces_and_adds();
    test_errors_name_the_path();
    test_ranges();
    test_categories_and_empty_layers();
    if (failures) std::fprintf(stderr, "%d check(s) failed\n", failures);
    else std::printf("growth data: all checks passed\n");
    return failures ? 1 : 0;
}
