// The evolution guide's view (docs/desenho-remake-ciclo-treino.md, "Guia"): what each card shows and hides.
#include <cstdio>
#include <cstdlib>
#include <string>

#include "evolution.hpp"
#include "farm_json.hpp"
#include "growth_fixture.hpp"
#include "guide.hpp"

using namespace remake::core;

static int failures = 0;
#define CHECK(cond)                                                                       \
    do {                                                                                  \
        if (!(cond)) {                                                                    \
            std::fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond); \
            failures++;                                                                   \
        }                                                                                 \
    } while (0)

namespace {

constexpr const char* kRemakeEvolutions = R"({"layer": "remake", "format": 2, "evolutions": [
    {"from": "numemon", "to": "monzaemon", "priority": 10, "default": false,
     "requirements": [{"kind": "battles", "min": 5}]}]})";

template <typename T>
T or_die(std::optional<T> v, const std::string& error, const char* what) {
    if (!v) {
        std::fprintf(stderr, "%s: %s\n", what, error.c_str());
        std::abort();
    }
    return *v;
}

struct World {
    SpeciesTable table;
    GrowthData growth;
};

World world() {
    std::string error;
    SpeciesTable t = or_die(SpeciesTable::load(growth_species_layer(), error), error, "table");
    GrowthData g =
        or_die(GrowthData::load(kGrowthEvolutions, kRemakeEvolutions, kGrowthFacilities, growth_rules(), t, error),
               error, "growth");
    return {t, g};
}

Farm farm_on(const World& w) {
    std::string error;
    return or_die(new_game(w.table, error), error, "farm");
}

const RequirementView* line(const PathView& p, Category what) {
    for (const RequirementView& r : p.requirements)
        if (r.kind == Requirement::Affinity && r.what == what) return &r;
    return nullptr;
}

void test_new_botamon() {
    const World w = world();
    const Farm f = farm_on(w);
    const GuideView v = guide_view(f, 0u, "botamon", w.growth);
    CHECK(v.species == "botamon" && v.paths.size() == 3);
    if (v.paths.size() != 3) return;
    CHECK(v.paths[0].to == "tokomon" && v.paths[1].to == "pagumon" && v.paths[2].to == "koromon");
    CHECK(v.paths[2].is_default && !v.paths[0].is_default && !v.paths[1].is_default);
    for (const PathView& p : v.paths) CHECK(!p.seen && !p.taken && !p.needs_rank);
    const RequirementView* h = line(v.paths[0], Category::Holy);
    const RequirementView* k = line(v.paths[1], Category::Dark);
    CHECK(h && k && !h->value && h->current == 0 && !h->met && !k->value && k->current == 0);
    CHECK(v.deadline == deadline_at(f, 0, w.table));
}

void test_met_requirement_shows_its_value() {
    const World w = world();
    Farm f = farm_on(w);
    f.digimon[0].affinity[size_t(Category::Holy)] = 20;
    f.digimon[0].affinity[size_t(Category::Dark)] = 7;
    const GuideView v = guide_view(f, 0u, "botamon", w.growth);
    const RequirementView* h = v.paths.empty() ? nullptr : line(v.paths[0], Category::Holy);
    const RequirementView* k = v.paths.size() < 2 ? nullptr : line(v.paths[1], Category::Dark);
    CHECK(h && h->value == 20 && h->current == 20 && h->met);
    CHECK(k && !k->value && k->current == 7 && !k->met);  // not met yet: still "??"
}

void test_taken_path_shows_every_value() {
    const World w = world();
    Farm f = farm_on(w);
    f.digimon.push_back(f.digimon[0]);  // another Digimon of the farm takes the Tokomon path
    f.digimon[1].affinity[size_t(Category::Holy)] = 20;
    std::vector<Event> events;
    evolve(f, 1, "tokomon", w.growth, events);
    const GuideView v = guide_view(f, 0u, "botamon", w.growth);
    CHECK(!v.paths.empty() && v.paths[0].to == "tokomon" && v.paths[0].taken && v.paths[0].seen);
    const RequirementView* h = v.paths.empty() ? nullptr : line(v.paths[0], Category::Holy);
    CHECK(h && h->value == 20 && h->current == 0 && !h->met);
    CHECK(v.paths.size() == 3 && !v.paths[1].taken && !v.paths[1].seen);
    Guide g;
    g.see("a");
    g.see("a");
    g.take("a", "b");
    g.take("a", "b");
    CHECK(g.seen.size() == 1 && g.paths.size() == 1);
}

void test_rank_and_other_species() {
    const World w = world();
    Farm f = farm_on(w);
    f.guide.see("numemon");
    // A seen Rookie, looked at without a Digimon: rank 0 does not reach the Champion.
    GuideView v = guide_view(f, std::nullopt, "numemon", w.growth);
    CHECK(v.species == "numemon" && v.paths.size() == 1 && !v.deadline);
    if (v.paths.size() == 1) {
        CHECK(v.paths[0].to == "monzaemon" && v.paths[0].needs_rank == 2u);
        CHECK(v.paths[0].requirements.size() == 1 && v.paths[0].requirements[0].kind == Requirement::Battles &&
              !v.paths[0].requirements[0].value && v.paths[0].requirements[0].current == 0);
    }
    f.rank = 2;
    v = guide_view(f, std::nullopt, "numemon", w.growth);
    CHECK(v.paths.size() == 1 && !v.paths[0].needs_rank);
    // The Digimon's values on another species' cards; no deadline there.
    f.digimon[0].battles = 5;
    v = guide_view(f, 0u, "numemon", w.growth);
    CHECK(v.paths.size() == 1 && v.paths[0].requirements[0].value == 5 && v.paths[0].requirements[0].met && !v.deadline);
    CHECK(guide_view(f, std::nullopt, "nothing", w.growth).paths.empty());
}

// The Database's prizes (docs/desenho-remake-database.md, "Prêmios"): one after the other, each once.
void test_album_prizes() {
    Farm f = farm_on(world());
    f.money = 100;
    CHECK(f.guide.prizes == 0);
    CHECK(!next_prize(f, 0) && claim_prize(f, 0, 0) == 0);  // a Database with nothing in it
    std::optional<AlbumPrize> p = next_prize(f, 216);
    CHECK(p && p->seen == 10 && p->money == 2000);
    CHECK(claim_prize(f, 9, 216) == 0 && f.money == 100 && f.guide.prizes == 0);
    CHECK(claim_prize(f, 10, 216) == 2000 && f.money == 2100 && f.guide.prizes == 1);
    CHECK(claim_prize(f, 10, 216) == 0 && f.money == 2100);
    // a farm that is far already takes them one at a time
    CHECK(claim_prize(f, 160, 216) == 5000 && claim_prize(f, 160, 216) == 15000 && claim_prize(f, 160, 216) == 50000 &&
          claim_prize(f, 160, 216) == 100000);
    p = next_prize(f, 216);
    CHECK(p && p->seen == 216 && p->money == 300000);
    CHECK(claim_prize(f, 215, 216) == 0 && claim_prize(f, 216, 216) == 300000);
    CHECK(!next_prize(f, 216) && claim_prize(f, 216, 216) == 0 && f.guide.prizes == 6);
    // fewer species than a step asks for: those above are skipped, the last one stays
    Farm small = farm_on(world());
    small.guide.prizes = 1;
    p = next_prize(small, 20);
    CHECK(p && p->seen == 20 && p->money == 300000);
    CHECK(claim_prize(small, 20, 20) == 300000 && small.guide.prizes == 6 && !next_prize(small, 20));
    Farm rich = farm_on(world());
    rich.money = 2147483647 - 5;
    CHECK(claim_prize(rich, 10, 216) == 2000 && rich.money == 2147483647);
}

}  // namespace

int main() {
    test_album_prizes();
    test_new_botamon();
    test_met_requirement_shows_its_value();
    test_taken_path_shows_every_value();
    test_rank_and_other_species();
    if (failures) std::fprintf(stderr, "%d check(s) failed\n", failures);
    else std::printf("guide: all checks passed\n");
    return failures ? 1 : 0;
}
