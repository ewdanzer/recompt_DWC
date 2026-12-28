// Fusion (docs/desenho-remake-fusao.md): who may, what the new one takes of both, and what is left of the other.
#include <algorithm>
#include <cstdio>
#include <optional>
#include <string>

#include "evolution.hpp"
#include "farm_json.hpp"
#include "fusion.hpp"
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

const char* kPairs = R"({"layer": "remake", "format": 1, "fusions": [
    {"a": "koromon", "b": "tokomon", "to": "numemon"}, {"a": "koromon", "b": "lostmon", "to": "numemon"}]})";

SpeciesTable table() {
    std::string error;
    return SpeciesTable::load(growth_species_layer(1440, true), error).value();
}
GrowthData growth(int capacity = 64) {
    std::string error;
    return GrowthData::load(kGrowthEvolutions, kGrowthFacilities, growth_rules(25, 7, capacity), table(), error).value();
}
std::vector<Fusion> pairs() {
    std::string error;
    return load_fusions(kPairs, table(), error).value_or(std::vector<Fusion>{});
}

// A Botamon, the Koromon that stays and the Tokomon that joins it.
Farm pair_farm() {
    std::string error;
    Farm f = new_game(table(), error).value();
    const GrowthData g = growth();
    f.waste.clear();
    f.digimon.resize(1);
    for (const char* id : {"koromon", "tokomon"}) {
        Digimon d = f.digimon[0];
        d.species = id;
        d.stage = 2;
        d.bond = 60;
        const Species& s = *g.species().find(id);
        d.max_hp = d.hp = g.range(s, Category::Hp).min;
        d.max_tp = d.tp = g.range(s, Category::Tp).min;
        d.attack = g.range(s, Category::Attack).min;
        d.defense = g.range(s, Category::Defense).min;
        d.wisdom = g.range(s, Category::Wisdom).min;
        d.speed = g.range(s, Category::Speed).min;
        f.digimon.push_back(d);
    }
    return f;
}

void test_the_list() {
    std::string error;
    CHECK(pairs().size() == 1);  // the one with an unknown species is left out
    for (const char* bad : {R"([])", R"({"layer": "remake", "format": 1, "fusions": [{"a": "koromon", "b": "koromon", "to": "numemon"}]})",
                            R"({"layer": "remake", "format": 1, "fusions": [{"a": "koromon", "b": "botamon", "to": "numemon"}]})",
                            R"({"layer": "remake", "format": 1, "fusions": [{"a": "koromon", "b": "tokomon", "to": "pagumon"}]})",
                            R"({"layer": "remake", "format": 1, "fusions": [{"a": "koromon", "b": "tokomon", "to": "numemon"},
                                {"a": "tokomon", "b": "koromon", "to": "numemon"}]})"}) {
        error.clear();
        CHECK(!load_fusions(bad, table(), error) && !error.empty());
    }
    CHECK(load_fusions(table(), error).has_value());  // the repository's own
}

// An art pack's recipes, after the game's: the first of a pair stays, and one that is no good is told and left out.
void test_a_packs_recipes() {
    std::vector<Fusion> list = pairs();
    const PackFusions said = add_fusions(list, {{"koromon", "pagumon", "numemon"},   // new
                                                {"tokomon", "koromon", "numemon"},   // the game's own pair
                                                {"koromon", "lostmon", "numemon"},   // unknown
                                                {"koromon", "botamon", "numemon"},   // two stages
                                                {"tokomon", "pagumon", "koromon"}},  // not the next one
                                         table());
    CHECK(list.size() == 2 && list[1].a == "koromon" && list[1].b == "pagumon" && list[1].to == "numemon");
    CHECK(said.repeated == std::vector<std::string>{"tokomon + koromon"});
    CHECK(said.problems == (std::vector<std::string>{"koromon + lostmon: the game has no species lostmon",
                                                     "koromon + botamon: the stages do not follow",
                                                     "tokomon + pagumon: the stages do not follow"}));
    const PackFusions again = add_fusions(list, {{"pagumon", "koromon", "numemon"}}, table());  // the next pack's
    CHECK(list.size() == 2 && again.repeated.size() == 1 && again.problems.empty());
    // Two that fight never become one that cannot: there is no way back.
    std::string error;
    const auto still = SpeciesTable::load(growth_species_layer(1440, false), error);
    std::vector<Fusion> none;
    CHECK(add_fusions(none, {{"koromon", "tokomon", "numemon"}}, *still).problems ==
          std::vector<std::string>{"koromon + tokomon: numemon has no battle data"});
    CHECK(none.empty());
}

// A recipe with an old id (data.json's aliases) is the renamed species'.
void test_an_old_id() {
    std::string error;
    const auto t = SpeciesTable::load(growth_species_layer(1440, true), R"({"layer": "remake", "format": 1, "species": []})",
                                      R"({"format": 1, "data_version": 2, "aliases": [{"from": "oldmon", "to": "koromon"}]})", error);
    CHECK(t.has_value());
    const auto old = load_fusions(R"({"layer": "remake", "format": 1, "fusions": [
        {"a": "oldmon", "b": "tokomon", "to": "numemon"}]})", *t, error);
    CHECK(old && old->size() == 1 && can_fuse(pair_farm(), 1, 2, *old, growth()) == FusionRefusal::None);
    CHECK(!load_fusions(R"({"layer": "remake", "format": 1, "fusions": [{"a": "oldmon", "b": "tokomon", "to": "numemon"},
        {"a": "koromon", "b": "tokomon", "to": "numemon"}]})", *t, error));
}

void test_who_may() {
    const GrowthData g = growth();
    const auto why = [&](auto change, uint32_t keep = 1, uint32_t join = 2) {
        Farm f = pair_farm();
        change(f);
        const Farm before = f;
        const FusionRefusal r = can_fuse(f, keep, join, pairs(), g);
        CHECK(fuse(f, keep, join, pairs(), g).refusal == r);
        CHECK((f == before) == (r != FusionRefusal::None));
        return r;
    };
    const auto as_it_is = [](Farm&) {};
    CHECK(why(as_it_is) == FusionRefusal::None);
    CHECK(why(as_it_is, 2, 1) == FusionRefusal::None);  // either stays
    CHECK(why(as_it_is, 1, 1) == FusionRefusal::NoSuchDigimon);
    CHECK(why(as_it_is, 1, 9) == FusionRefusal::NoSuchDigimon);
    CHECK(why(as_it_is, 0, 1) == FusionRefusal::NoPair);
    CHECK(why([](Farm& f) { f.digimon[2].injured = true; }) == FusionRefusal::Unwell);
    CHECK(why([](Farm& f) { f.digimon[1].sick = true; }) == FusionRefusal::Unwell);
    CHECK(why([](Farm& f) { f.digimon[1].near_death = true; }) == FusionRefusal::Unwell);
    CHECK(why([](Farm& f) { f.digimon[2].resting = true; }) == FusionRefusal::Unwell);
    CHECK(why([](Farm& f) { f.digimon[2].bond = 49; }) == FusionRefusal::LowBond);
    CHECK(why([](Farm& f) { f.digimon[2].bond = 50; }) == FusionRefusal::None);
}

void test_rank_and_room() {
    std::string error;
    const auto champions = load_fusions(R"({"layer": "remake", "format": 1, "fusions": [
        {"a": "numemon", "b": "numemon_b", "to": "monzaemon"}]})", table(), error);
    CHECK(champions && champions->empty());
    // 12 each: 3 on the farm take 36, and 24 once two are one
    CHECK(can_fuse(pair_farm(), 1, 2, pairs(), growth(24)) == FusionRefusal::None);
    CHECK(can_fuse(pair_farm(), 1, 2, pairs(), growth(23)) == FusionRefusal::NoRoom);
    std::string rules = growth_rules();
    const std::string from = "\"max_stage\": 3";
    rules.replace(rules.find(from), from.size(), "\"max_stage\": 2");
    const GrowthData low = GrowthData::load(kGrowthEvolutions, kGrowthFacilities, rules, table(), error).value();
    CHECK(can_fuse(pair_farm(), 1, 2, pairs(), low) == FusionRefusal::RankTooLow);
}

void test_the_best_of_both() {
    const GrowthData g = growth();
    Farm f = pair_farm();
    Digimon &keep = f.digimon[1], &join = f.digimon[2];
    const StatRange attack = g.range(*g.species().find("tokomon"), Category::Attack);
    const StatRange defense = g.range(*g.species().find("koromon"), Category::Defense);
    join.attack = attack.max;
    keep.defense = defense.max;
    keep.hp = 1;
    keep.affinity[size_t(Category::Holy)] = 9;
    join.affinity[size_t(Category::Holy)] = 4;
    join.affinity[size_t(Category::Dark)] = 7;
    keep.bond = 50;
    join.bond = 81;
    keep.generation = 1;
    join.generation = 4;
    keep.fierce = 10;
    join.fierce = 60;
    keep.nature = 3;
    join.nature = 5;
    keep.plan = "empty_lot";
    join.sp = {0, 3};
    const FusionResult r = fuse(f, 1, 2, pairs(), g);
    CHECK(r.refusal == FusionRefusal::None && r.digimon == 1 && f.digimon.size() == 2);
    const Digimon& d = f.digimon[1];
    const Species& form = *g.species().find("numemon");
    CHECK(d.species == "numemon" && d.stage == 3);
    CHECK(d.attack == uint32_t(g.range(form, Category::Attack).max) && d.defense == uint32_t(g.range(form, Category::Defense).max));
    CHECK(d.speed == uint32_t(g.range(form, Category::Speed).min));
    CHECK(d.hp == d.max_hp && d.tp == d.max_tp && d.max_hp > 0);
    CHECK(d.affinity[size_t(Category::Holy)] == 9 && d.affinity[size_t(Category::Dark)] == 7);
    CHECK(d.bond == 65 && d.generation == 4 && d.fierce == 30 && d.nature == 3 && d.plan == "empty_lot");
    CHECK(d.legacy_sp == 3 && (d.sp[0] == 3 || d.sp[1] == 3));
    CHECK(r.events.size() == 1 && r.events[0].kind == EventKind::Evolved && r.events[0].digimon == 1 &&
          r.events[0].species == "numemon");
    CHECK(std::count(f.guide.seen.begin(), f.guide.seen.end(), "numemon") == 1);
    CHECK(f.guide.paths == pair_farm().guide.paths);  // the guide's numbers stay hidden
}

// The one that stays comes after the other in the list: its place moves, and the other's waste and letters go.
void test_the_others_place() {
    Farm f = pair_farm();
    for (const int32_t i : {0, 1, 2}) f.waste.push_back({i, f.digimon[size_t(i)].species, 1, "waiting_room"});
    f.mail.letters.clear();
    for (const int32_t i : {1, 2}) {
        Letter l;
        l.digimon = i;
        f.mail.letters.push_back(l);
    }
    f.digimon[2].legacy_sp = 2;
    f.digimon[1].sp = {1, 3};
    const FusionResult r = fuse(f, 2, 1, pairs(), growth());
    CHECK(r.digimon == 1 && f.digimon.size() == 2 && f.digimon[1].species == "numemon");
    CHECK(r.events.size() == 1 && r.events[0].digimon == 1);
    CHECK(f.waste.size() == 2 && f.waste[0].digimon == 0 && f.waste[1].digimon == 1);
    CHECK(f.mail.letters.size() == 1 && f.mail.letters[0].digimon == 1);
    CHECK(f.digimon[1].legacy_sp == 2);  // it keeps what it inherited
}

// The Database: every species a farm can have, and what this one has seen and walked.
void test_the_album() {
    const GrowthData g = growth();
    Farm f = pair_farm();
    f.guide = {};
    const auto entry = [&](const char* id, const std::vector<Fusion>& fusions) -> std::optional<AlbumEntry> {
        for (const AlbumEntry& e : album(f, fusions, g))
            if (e.species->id == id) return e;
        return std::nullopt;
    };
    CHECK(!entry("digitama", {}) && entry("botamon", {}) && entry("koromon", {}));
    CHECK(!entry("koromon", {})->seen && entry("koromon", {})->taken == 0 && entry("koromon", {})->paths > 0);
    CHECK(entry("koromon", {})->paths == g.candidates("koromon").size());
    f.guide.see("koromon");
    f.guide.take("koromon", g.candidates("koromon")[0]->to);
    f.guide.take("tokomon", "numemon");
    CHECK(entry("koromon", {})->seen && entry("koromon", {})->taken == 1);
    // a species with no way in is there once a fusion makes it, or once it was seen
    std::string alone;
    for (const Species& s : g.species().all())
        if (s.stage > 1 && !entry(s.id.c_str(), {})) alone = s.id;
    CHECK(!alone.empty());
    CHECK(entry(alone.c_str(), {{"koromon", "tokomon", alone}}));
    f.guide.see(alone);
    CHECK(entry(alone.c_str(), {}) && entry(alone.c_str(), {})->seen);
}

}  // namespace

int main() {
    test_the_album();
    test_the_list();
    test_a_packs_recipes();
    test_an_old_id();
    test_who_may();
    test_rank_and_room();
    test_the_best_of_both();
    test_the_others_place();
    if (failures) std::fprintf(stderr, "%d check(s) failed\n", failures);
    else std::puts("fusion: all checks passed");
    return failures ? 1 : 0;
}
