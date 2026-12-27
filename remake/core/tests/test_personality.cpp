// The personality (docs/desenho-remake-personalidade.md): what moves it, where it leans, and what it pulls.
#include "../personality.hpp"

#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "../evolution.hpp"
#include "../farm.hpp"
#include "../farm_json.hpp"
#include "../guide.hpp"
#include "../health.hpp"
#include "../save.hpp"
#include "../titles.hpp"
#include "growth_fixture.hpp"

using namespace remake::core;

static int failures = 0;
#define CHECK(expr)                                                             \
    do {                                                                        \
        if (!(expr)) {                                                          \
            std::fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #expr); \
            failures++;                                                         \
        }                                                                       \
    } while (0)

namespace {

template <typename T>
T or_die(std::optional<T> v, const std::string& error) {
    if (!v) {
        std::fprintf(stderr, "%s\n", error.c_str());
        std::abort();
    }
    return *v;
}

// Tokomon (Holy 20, first) is a vaccine, Pagumon (Dark 20) a virus, Koromon (the default) data, Numemon free.
SpeciesTable table() {
    std::string layer = growth_species_layer();
    for (const auto& [id, kind] : {std::pair<std::string, std::string>{"tokomon", "vaccine"}, {"pagumon", "virus"},
                                   {"koromon", "data"}, {"numemon", "free"}}) {
        const std::string at = "{\"id\": \"" + id + "\"";
        layer.replace(layer.find(at), at.size(), at + ", \"attribute\": \"" + kind + "\"");
    }
    std::string error;
    return or_die(SpeciesTable::load(layer, error), error);
}

GrowthData growth(const SpeciesTable& t, const char* remake = R"({"layer": "remake", "format": 2, "evolutions": []})",
                  int capacity = 64) {
    std::string error;
    return or_die(GrowthData::load(kGrowthEvolutions, remake, kGrowthFacilities, growth_rules(25, 7, capacity), t, error), error);
}

Farm farm_on(const SpeciesTable& t) {
    std::string error;
    return or_die(new_game(t, error), error);
}

int32_t& holy(Farm& f) { return f.digimon[0].affinity[size_t(Category::Holy)]; }
int32_t& dark(Farm& f) { return f.digimon[0].affinity[size_t(Category::Dark)]; }

void test_leaning() {
    const auto of = [](uint32_t fierce, uint32_t gentle) {
        Digimon d;
        d.fierce = fierce;
        d.gentle = gentle;
        return leaning(d);
    };
    CHECK(!of(0, 0) && !of(39, 0) && !of(0, 39) && !of(45, 30) && !of(30, 45));
    CHECK(of(40, 0) == Attribute::Virus && of(40, 20) == Attribute::Virus && of(80, 60) == Attribute::Virus);
    CHECK(of(0, 40) == Attribute::Vaccine && of(20, 40) == Attribute::Vaccine);
    CHECK(of(40, 40) == Attribute::Data && of(59, 40) == Attribute::Data && of(100, 100) == Attribute::Data);
    Digimon d;
    d.fierce = 95;
    d.gentle = 10;
    grow_fierce(d, 8);
    CHECK(d.fierce == 100 && d.gentle == 7);
    grow_fierce(d, 8);
    CHECK(d.fierce == 100 && d.gentle == 0);
    grow_gentle(d, 6);
    CHECK(d.fierce == 100 && d.gentle == 6);
}

void test_what_moves_it() {
    const SpeciesTable t = table();
    const GrowthData g = growth(t);
    std::vector<Event> events;
    Farm f = farm_on(t);
    FighterEnd end;
    end.digimon = 0;
    end.hp = 100;
    apply_side(f, 1, 0, {end}, true, events);
    CHECK(f.digimon[0].fierce == 8 && f.digimon[0].gentle == 0);
    apply_side(f, 1, 0, {end}, false, events);
    CHECK(f.digimon[0].fierce == 12);
    f.digimon[0].hp = f.digimon[0].max_hp;
    f.digimon[0].fatigue = 49;
    CHECK(f.train(0, "empty_lot", g).refusal == Refusal::None && f.digimon[0].fierce == 12);
    f.digimon[0].fatigue = 50;
    f.digimon[0].hp = f.digimon[0].max_hp;
    CHECK(f.train(0, "empty_lot", g).refusal == Refusal::None && f.digimon[0].fierce == 16);
    f.digimon[0].hp = 1;
    CHECK(f.train(0, "empty_lot", g).refusal != Refusal::None && f.digimon[0].fierce == 16);  // refused: nothing

    Farm p = farm_on(t);
    p.digimon[0].eating = false;
    p.digimon[0].food_on_floor = 0;
    CHECK(p.pet(0).refusal == Refusal::None);
    p.digimon[0].petting = 2;
    health_tick(p, 0, events, &g);
    CHECK(p.digimon[0].petting == 1 && p.digimon[0].gentle == 0);
    health_tick(p, 0, events, &g);
    CHECK(p.digimon[0].petting == 0 && p.digimon[0].gentle == 6);
    health_tick(p, 0, events, &g);
    CHECK(p.digimon[0].gentle == 6);
    p.digimon[0].petting = 5;  // cut short by the night
    health_pass(p, 0, 100, true);
    CHECK(p.digimon[0].petting == 0 && p.digimon[0].gentle == 6);
    p.digimon[0].sick = true;  // the medicine as the bandage
    p.stock.medicine = 50;
    while (p.digimon[0].sick) p.cure(0, Cure::Medicine);
    CHECK(p.digimon[0].gentle == 14);
    // cures: only the ones that work
    int worked = 0;
    for (int i = 0; i < 20; i++) {
        p.digimon[0].injured = true;
        p.stock.bandages = 5;
        const uint32_t before = p.digimon[0].gentle;
        p.digimon[0].gentle = 0;
        const CommandResult r = p.cure(0, Cure::Bandage);
        CHECK(p.digimon[0].gentle == (r.events[0].outcome ? 8u : 0u));
        worked += r.events[0].outcome;
        p.digimon[0].gentle = before;
    }
    CHECK(worked > 0);
}

void test_pull() {
    const SpeciesTable t = table();
    const GrowthData g = growth(t);
    Farm f = farm_on(t);
    dark(f) = 15;
    CHECK(decide(f, 0, CheckMode::Early, g).what == Decision::None);
    f.digimon[0].fierce = 40;
    CHECK(decide(f, 0, CheckMode::Early, g).to == "pagumon");  // 15 of 20
    dark(f) = 14;
    CHECK(decide(f, 0, CheckMode::Early, g).what == Decision::None);
    // a path met at its full price comes first, whatever the leaning: nothing the player has reached is taken away
    holy(f) = dark(f) = 20;
    CHECK(decide(f, 0, CheckMode::Early, g).to == "tokomon");
    dark(f) = 15;
    CHECK(decide(f, 0, CheckMode::Early, g).to == "tokomon");
    f.digimon[0].fierce = 0;
    dark(f) = 20;
    // a gentle one: never harder on the others
    f.digimon[0].gentle = 90;
    holy(f) = 0;
    CHECK(decide(f, 0, CheckMode::Early, g).to == "pagumon");
    // balanced: Koromon is data, but the default path is not pulled
    f.digimon[0].fierce = 90;
    dark(f) = 0;
    // a balanced one is pulled to a data path, by the eased battles
    const GrowthData data = growth(t, R"({"layer": "remake", "format": 2, "evolutions": [{"from": "botamon", "to": "koromon",
        "priority": 10, "default": false, "requirements": [{"kind": "battles", "min": 8}]}]})");
    f.digimon[0].battles = 5;
    CHECK(decide(f, 0, CheckMode::Early, data).what == Decision::None);
    f.digimon[0].battles = 6;
    CHECK(decide(f, 0, CheckMode::Early, data).to == "koromon");
    f.digimon[0].battles = 0;
    CHECK(decide(f, 0, CheckMode::Early, g).what == Decision::None &&
          decide(f, 0, CheckMode::Deadline, g).to == "koromon");
}

void test_pull_never_blocks() {
    const SpeciesTable t = table();
    // a way from the Baby I to a virus Champion, past the rank
    std::string layer = R"({"layer": "remake", "format": 2, "evolutions": [{"from": "botamon", "to": "andromon", "priority": 1,
        "default": false, "requirements": []}]})";
    std::string text = growth_species_layer();
    const std::string at = "{\"id\": \"andromon\"";
    text.replace(text.find(at), at.size(), at + ", \"attribute\": \"virus\"");
    std::string error;
    const SpeciesTable far = or_die(SpeciesTable::load(text, error), error);
    const GrowthData g = growth(far, layer.c_str());
    Farm f = farm_on(far);
    f.digimon[0].fierce = 60;
    holy(f) = 20;
    CHECK(decide(f, 0, CheckMode::Early, g).to == "tokomon");
    // the eased path does not fit, the default does not either: told as without the personality
    const GrowthData tight = growth(t, R"({"layer": "remake", "format": 2, "evolutions": []})", 5);
    Farm small = farm_on(t);
    dark(small) = 15;
    const Decision plain = decide(small, 0, CheckMode::Deadline, tight);
    small.digimon[0].fierce = 60;
    const Decision with = decide(small, 0, CheckMode::Deadline, tight);
    CHECK(plain.what == Decision::Blocked && with.what == plain.what && with.to == plain.to);
}

void test_through_life() {
    const SpeciesTable t = table();
    const GrowthData g = growth(t);
    Farm f = farm_on(t);
    f.digimon[0].fierce = 61;
    f.digimon[0].gentle = 20;
    std::vector<Event> events;
    evolve(f, 0, "koromon", g, events);
    CHECK(f.digimon[0].fierce == 30 && f.digimon[0].gentle == 10);
    lose(f, 0, g, events);
    CHECK(f.digimon[0].fierce == 0 && f.digimon[0].gentle == 0);
}

void test_guide() {
    const SpeciesTable t = table();
    const GrowthData g = growth(t);
    Farm f = farm_on(t);
    f.digimon[0].fierce = 50;
    f.guide.paths = {{"botamon", "pagumon"}, {"botamon", "tokomon"}};
    dark(f) = holy(f) = 15;
    const GuideView v = guide_view(f, 0, "botamon", g);
    CHECK(v.paths.size() == 3);
    for (const PathView& p : v.paths) {
        CHECK(p.pulled == (p.to == "pagumon"));
        if (p.to == "pagumon") CHECK(p.requirements[0].value == 15 && p.requirements[0].met);
        if (p.to == "tokomon") CHECK(p.requirements[0].value == 20 && !p.requirements[0].met);
    }
    // an unseen form: the eased number would tell its attribute; met at the full price, the number is the path's own
    f.guide.paths.clear();
    f.guide.seen = {"botamon"};
    const auto number = [&] {
        for (const PathView& p : guide_view(f, 0, "botamon", g).paths)
            if (p.to == "pagumon") return std::pair(p.requirements[0].met, p.requirements[0].value);
        return std::pair(false, std::optional<int32_t>{-1});
    };
    CHECK(number() == std::pair(true, std::optional<int32_t>{}));
    dark(f) = 20;
    CHECK(number() == std::pair(true, std::optional<int32_t>{20}));
    for (const PathView& p : guide_view(f, std::nullopt, "botamon", g).paths) CHECK(!p.pulled);
    Requirement r{Requirement::Affinity, Category::Dark, 10};
    CHECK(eased(r).value == 8);
    r.kind = Requirement::Battles;
    r.value = 1;
    CHECK(eased(r).value == 1);
    for (const auto kind : {Requirement::WinRate, Requirement::EggReturns, Requirement::CareMistakesMax,
                            Requirement::CareMistakesMin}) {
        r.kind = kind;
        r.value = 40;
        CHECK(eased(r).value == 40);
    }
}

}  // namespace

int main() {
    test_leaning();
    test_what_moves_it();
    test_pull();
    test_pull_never_blocks();
    test_through_life();
    test_guide();
    if (failures) std::fprintf(stderr, "%d check(s) failed\n", failures);
    else std::printf("personality: all checks passed\n");
    return failures ? 1 : 0;
}
