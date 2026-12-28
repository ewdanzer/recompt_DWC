// Homes, the plot, buying and upgrading cages, and who lives with whom (docs/desenho-remake-fazenda.md, "Regras").
#include <cstdio>
#include <string>

#include "cages.hpp"
#include "growth_fixture.hpp"
#include "health.hpp"
#include "species_fixture.hpp"

using namespace remake::core;

static int failures = 0;
#define CHECK(cond)                                                                    \
    do {                                                                               \
        if (!(cond)) {                                                                 \
            std::fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond); \
            failures++;                                                                \
        }                                                                              \
    } while (0)

namespace {

GrowthData growth() {
    std::string error, layer = kGrowthFacilities, species = growth_species_layer(100000);
    layer.replace(layer.rfind("]}"), 2, R"(,
    {"id": "playground", "index": 1, "name": "Playground", "capacity": 4, "likes": ["beast"], "outcomes": [], "effects": []},
    {"id": "volcano", "index": 6, "name": "Volcano", "capacity": 6, "likes": ["dragon"], "outcomes": [], "effects": []},
    {"id": "mini_infirmary", "index": 15, "name": "Mini Infirmary", "capacity": 2, "outcomes": [], "effects": [],
     "timed": [{"every": 2, "kind": "hp", "amount": 8}, {"every": 6, "kind": "stress", "amount": -1}]},
    {"id": "infirmary", "index": 28, "name": "Infirmary", "capacity": 4, "outcomes": [], "effects": [],
     "timed": [{"every": 2, "kind": "hp", "amount": 12}]},
    {"id": "zoo", "index": 24, "name": "Zoo", "capacity": 4, "outcomes": [], "effects": []}]})");
    // Koromon and Tokomon are beasts, Pagumon a dragon (invented)
    for (const auto& [id, family] : {std::pair{"koromon", "beast"}, {"tokomon", "beast"}, {"pagumon", "dragon"}}) {
        const std::string key = std::string("\"name\": \"") + id + "\"";
        species.replace(species.find(key), key.size(), key + ", \"families\": [\"" + family + "\"]");
    }
    const auto table = SpeciesTable::load(species, error);
    auto g = table ? GrowthData::load("", "", layer, growth_rules(), *table, error) : std::nullopt;
    if (!g) {
        std::fprintf(stderr, "growth: %s\n", error.c_str());
        std::abort();
    }
    return *g;
}

// A shop of invented prices: the lot (owned, upgrade 100), the Volcano always, the Zoo from rank 2.
ShopData shop() {
    std::string error;
    const auto record = [](int index, int number, const char* name, int price, int upgrade, const char* unlock) {
        return "{\"index\": " + std::to_string(index) + ", \"group\": 3, \"sub\": 0, \"number\": " + std::to_string(number) +
               ", \"name\": \"" + name + "\", \"price\": " + std::to_string(price) + ", \"upgrade\": " +
               std::to_string(upgrade) + ", \"start\": 0, \"max\": 1, \"unlock\": " + unlock + "}";
    };
    const std::string base = "{\"layer\": \"base\", \"format\": 1, \"extractor\": 1, \"records\": [" +
                             record(0, 0, "Empty Lot", 0, 101, R"({"kind": "always", "value": 0})") + "," +
                             record(1, 6, "Volcano", 900, 900, R"({"kind": "always", "value": 0})") + "," +
                             record(2, 24, "Zoo", 500, 500, R"({"kind": "rank", "value": 2})") + "]}";
    auto s = ShopData::load(base, R"({"format": 1, "items": [{"id": "a", "record": 0, "shelf": "care"}]})", error);
    if (!s) {
        std::fprintf(stderr, "shop: %s\n", error.c_str());
        std::abort();
    }
    return *s;
}

// `species` in the Waiting Room, nature 0, fed and clean for days.
Farm farm(std::vector<const char*> species) {
    Farm f = slice_farm();
    const Digimon model = f.digimon[0];
    f.digimon.clear();
    for (const char* id : species) {
        Digimon d = model;
        d.species = id;
        d.stage = 2;
        d.nature = 0;
        d.stage_clock = 1;  // no reaction for a while
        d.next_hunger = 1000000;
        f.digimon.push_back(d);
    }
    return f;
}
void ticks(Farm& f, uint32_t n, const GrowthData* g, int32_t index = 0) {
    for (uint32_t i = 0; i < n; i++) cage_tick(f, index, g);
}

void test_crowding() {
    const GrowthData g = growth();
    Farm f = farm({"koromon", "tokomon", "pagumon", "numemon"});
    for (int i : {0, 1, 2}) CHECK(move_home(f, uint32_t(i), "empty_lot") == CageRefusal::None);  // 3 where 2 fit
    const CageState s = cage_state(f, 0, &g);
    CHECK(s.living == 3 && s.capacity == 2 && s.crowded && !s.cramped && !s.alone && s.sick_mates == 0);
    ticks(f, 180, &g);
    CHECK(f.digimon[0].stress == 0 && f.digimon[0].crowded == 180);
    ticks(f, 1, &g);
    CHECK(f.digimon[0].stress == 1 && f.digimon[0].crowded == 0);
    CHECK(move_home(f, 3, "empty_lot") == CageRefusal::None);  // a full cage takes one more
    ticks(f, 181, &g);
    CHECK(f.digimon[0].stress == 3);  // two too many
    f.digimon[0].crowded = 2;
    CHECK(move_home(f, 0, "waiting_room") == CageRefusal::None);
    ticks(f, 1, &g);
    CHECK(f.digimon[0].crowded == 1);
    ticks(f, 5, &g);
    CHECK(f.digimon[0].crowded == 0);
}

void test_cramped_and_lonely() {
    const GrowthData g = growth();
    Farm f = farm({"andromon"});
    f.digimon[0].stage = 5;
    f.digimon[0].home = "empty_lot";
    ticks(f, 181, &g);
    CHECK(f.digimon[0].stress == 1 && f.digimon[0].cramped == 0);
    f.digimon[0].home = "playground";  // 4 fit
    CHECK(!cage_state(f, 0, &g).cramped);
    Farm c = farm({"koromon", "tokomon"});
    c.digimon[0].nature = 7;
    c.digimon[1].home = "playground";
    CHECK(cage_state(c, 0, &g).alone && !cage_state(c, 1, &g).alone);
    ticks(c, 180, &g);
    CHECK(c.digimon[0].stress == 0 && c.digimon[0].lonely == 180);
    ticks(c, 1, &g);
    CHECK(c.digimon[0].stress == 1);
    c.digimon[0].lonely = 5;
    c.digimon[1].home = "waiting_room";
    ticks(c, 3, &g);
    CHECK(c.digimon[0].lonely == 2);
}

void test_company() {
    const GrowthData g = growth();
    const auto bond = [&](const char* mate, uint32_t nature = 0) {
        Farm f = farm({"koromon", mate});
        f.digimon[1].nature = nature;
        ticks(f, 720, &g);
        CHECK(f.digimon[0].bond == 0 && f.digimon[0].company == 720);
        ticks(f, 1, &g);
        CHECK(f.digimon[0].company == 0);
        return f.digimon[0].bond;
    };
    CHECK(bond("koromon") == 3);       // the same species
    CHECK(bond("tokomon") == 2);       // the same families
    CHECK(bond("numemon") == 1);       // another
    CHECK(bond("numemon", 1) == 0);    // an opposed nature
    CHECK(bond("tokomon", 1) == 2);    // the families come first
    Farm f = farm({"koromon", "koromon", "tokomon"});
    ticks(f, 721, &g);
    CHECK(f.digimon[0].bond == 3 + 5);  // the sum so far for each mate
    // a night is 540 units: the second one passes 720
    Farm n = farm({"koromon", "koromon"});
    cage_pass(n, 0, 540, &g);
    CHECK(n.digimon[0].bond == 0 && n.digimon[0].company == 540);
    cage_pass(n, 0, 540, &g);
    CHECK(n.digimon[0].bond == 3 && n.digimon[0].company == 360);
    n.digimon[0].bond = 99;
    n.digimon[0].company = 700;
    cage_pass(n, 0, 540, &g);
    CHECK(n.digimon[0].bond == 100);
}

void test_contagion() {
    const GrowthData g = growth();
    int caught = 0;
    for (uint64_t seed = 0; seed < 400; seed++) {
        Farm f = farm({"koromon", "tokomon", "numemon"});
        f.rng = seed * 0x9E3779B97F4A7C15ull;
        f.digimon[1].sick = f.digimon[2].sick = true;
        ticks(f, 240, &g);
        CHECK(f.digimon[0].exposed == 240 && f.digimon[0].stress == 0);
        ticks(f, 1, &g);
        CHECK(f.digimon[0].exposed == 0 && (f.digimon[0].stress == 0 || f.digimon[0].stress == 100));
        caught += f.digimon[0].stress == 100;
    }
    CHECK(caught > 120 && caught < 200);  // 40 % with two sick mates
    // a night beside a sick one is certain; apart, nothing; the sick one itself is not exposed
    Farm f = farm({"koromon", "tokomon", "numemon"});
    f.digimon[1].sick = true;
    f.digimon[2].home = "playground";
    for (int i : {0, 1, 2}) cage_pass(f, i, 540, &g);
    CHECK(f.digimon[0].stress == 100 && f.digimon[1].stress == 0 && f.digimon[1].exposed == 0 &&
          f.digimon[2].stress == 0 && f.digimon[2].exposed == 0);
    // a short battle only counts
    Farm b = farm({"koromon", "tokomon"});
    b.digimon[1].sick = true;
    cage_pass(b, 0, 100, &g);
    CHECK(b.digimon[0].exposed == 100 && b.digimon[0].stress == 0);
    b.digimon[1].sick = false;
    ticks(b, 1, &g);
    CHECK(b.digimon[0].exposed == 99);
    // one resting is in the infirmary, away from its home
    Farm r = farm({"koromon", "tokomon"});
    r.digimon[1].sick = r.digimon[1].resting = true;
    CHECK(cage_of(r, 1, &g) == "mini_infirmary" && cage_state(r, 0, &g).sick_mates == 0 && living_in(r, "waiting_room", &g) == 1);
    CHECK(cage_of(r, 1, nullptr) == "waiting_room");
}

void test_reactions() {
    const GrowthData g = growth();
    const auto after = [&](uint32_t nature, const char* home, uint32_t n) {  // stress from 50, the clock running
        Farm f = farm({"koromon", "koromon"});  // company: no loneliness
        f.digimon[0].home = f.digimon[1].home = home;
        f.digimon[0].nature = nature;
        f.digimon[0].stress = 50;
        f.digimon[0].stage_clock = 0;
        for (uint32_t i = 0; i < n; i++) {
            f.digimon[0].stage_clock++;
            cage_tick(f, 0, &g);
        }
        return f.digimon[0].stress;
    };
    CHECK(after(0, "waiting_room", 390) == 50);
    CHECK(after(7, "waiting_room", 390) == 66 && after(7, "waiting_room", 23) == 50 && after(7, "waiting_room", 24) == 51);
    CHECK(after(1, "waiting_room", 390) == 56);
    CHECK(after(3, "waiting_room", 390) == 39);
    CHECK(after(0, "playground", 390) == 45);  // a beast in the cage beasts like
    CHECK(after(0, "volcano", 390) == 50);
}

void test_cage_waste() {
    const GrowthData g = growth();
    Farm f = farm({"koromon", "tokomon", "pagumon"});
    f.digimon[2].home = "playground";
    f.waste = {{0, "koromon", 1, "waiting_room"}, {1, "tokomon", 2, "waiting_room"}, {2, "pagumon", 3, "playground"}};
    CHECK(dirt_of(f, 0) == 2 && dirt_of(f, 1) == 2 && dirt_of(f, 2) == 1);
    CHECK(f.clean(0).refusal == Refusal::None && f.waste.size() == 1 && f.clean(1).refusal == Refusal::NothingToClean);
    // it stays in the cage when its maker moves
    CHECK(move_home(f, 2, "waiting_room") == CageRefusal::None && dirt_of(f, 2) == 0);
    CHECK(f.waste.size() == 1);
    const CommandResult r = f.clean_cage("playground");  // by its ID, also with nobody there
    CHECK(r.refusal == Refusal::None && f.waste.empty() && r.events.size() == 1);
    CHECK(r.events[0].kind == EventKind::Cleaned && r.events[0].digimon == -1);
    CHECK(f.clean_cage("playground").refusal == Refusal::NothingToClean && f.clean_cage("none").refusal == Refusal::NothingToClean);
    f.digimon[1].food_on_floor = 4;  // food gone bad goes, good food stays
    f.digimon[1].food_age = 100000;
    f.digimon[0].food_on_floor = 4;
    CHECK(f.clean_cage("waiting_room").refusal == Refusal::None && f.digimon[1].food_on_floor == 0 && f.digimon[0].food_on_floor == 4);
    // the Zoo feeds from the stock and leaves no waste
    Farm z = farm({"koromon"});
    z.facilities.push_back({"zoo", 0, true});
    z.digimon[0].home = "zoo";
    z.waste = {{0, "koromon", 1, "zoo"}};
    z.digimon[0].satiety = 2;
    z.digimon[0].since_waste = 5000;
    const uint32_t food = z.stock.food;
    z.step(10, &g);
    CHECK(z.waste.empty() && z.stock.food == food - 1 && z.digimon[0].food_on_floor == 4);
    z.step(1440, &g);
    CHECK(z.waste.empty());
    z.stock.food = 0;
    z.digimon[0].satiety = 0;
    z.digimon[0].food_on_floor = 0;
    z.step(10, &g);
    CHECK(z.digimon[0].food_on_floor == 0);
}

// It soils the cage it lives in, not the Waiting Room.
void test_soils_its_home() {
    const GrowthData g = growth();
    Farm f = farm({"koromon", "tokomon"});
    f.digimon[1].home = "playground";
    f.digimon[1].since_waste = 5000;
    f.step(10, &g);
    CHECK(f.waste.size() == 1 && f.waste[0].cage == "playground");
    CHECK(dirt_of(f, 0) == 0 && dirt_of(f, 1) == 1 && f.clean(1).refusal == Refusal::None && f.waste.empty());
}

// The Zoo takes the food gone bad from one eating it: the meal ends there.
void test_kept_stops_the_meal() {
    const GrowthData g = growth();
    Farm f = farm({"koromon"});
    f.facilities.push_back({"zoo", 0, true});
    Digimon& d = f.digimon[0];
    d.home = "zoo";
    d.satiety = 4;
    d.food_on_floor = 8;
    d.food_age = 5000;
    d.eating = true;
    d.meal_timer = 30;
    f.step(60, &g);
    CHECK(d.food_on_floor == 0 && !d.eating && d.satiety == 4);
}

void test_infirmaries() {
    const GrowthData g = growth();
    Farm f = farm({"koromon", "tokomon"});
    f.facilities.push_back({"infirmary", 0, false});
    CHECK(infirmary_of(f, g)->id == "mini_infirmary");  // the other is stored
    f.facilities.back().placed = true;
    CHECK(infirmary_of(f, g)->id == "infirmary");  // the one that gives more HP
    // who lives in one gets its effects without resting
    f.facilities.pop_back();
    f.digimon[0].home = "mini_infirmary";
    f.digimon[0].stress = 30;
    f.digimon[0].hp = 100;
    f.digimon[0].regen_ticks = 0;
    for (int i = 0; i < 12; i++) {
        std::vector<Event> events;
        tick_minute(f, 0, events, &g);
    }
    CHECK(f.digimon[0].stress == 28 && f.digimon[0].hp >= 148);
    // storing the last one wakes those resting and sends home who lives there
    f.digimon[1].resting = true;
    f.waste = {{0, "koromon", 1, "mini_infirmary"}};
    CHECK(store_cage(f, g, "mini_infirmary") == CageRefusal::None);
    CHECK(!f.digimon[1].resting && f.digimon[0].home == "waiting_room" && f.waste[0].cage == "waiting_room");
    CHECK(store_cage(f, g, "mini_infirmary") == CageRefusal::Already && f.can_rest(0, g) == Refusal::NoInfirmary);
}

void test_plot() {
    const GrowthData g = growth();
    const ShopData s = shop();
    Farm f = farm({"koromon"});
    f.money = 2000;
    // rank 0: 8 cells, 4 of the Waiting Room; the lot 1, the playground 2 and the infirmary 1 fill it
    CHECK(plot_cells(f, g) == 4 && used_cells(f, g) == 4);
    CHECK(can_buy_cage(f, s, g, "waiting_room") == CageRefusal::Fixed && can_buy_cage(f, s, g, "nothing") == CageRefusal::NoSuchCage);
    CHECK(can_buy_cage(f, s, g, "empty_lot") == CageRefusal::Owned && can_buy_cage(f, s, g, "zoo") == CageRefusal::NotOnSale);
    CHECK(buy_cage(f, s, g, "volcano") == CageRefusal::None && f.money == 1100 && f.facilities.back().id == "volcano" &&
          !f.facilities.back().placed);
    CHECK(move_home(f, 0, "volcano") == CageRefusal::NoSuchCage && move_home(f, 5, "playground") == CageRefusal::NoSuchDigimon &&
          move_home(f, 0, "waiting_room") == CageRefusal::Already);
    CHECK(place_cage(f, g, "volcano") == CageRefusal::NoSpace && place_cage(f, g, "zoo") == CageRefusal::NotOwned &&
          place_cage(f, g, "playground") == CageRefusal::Already);
    CHECK(store_cage(f, g, "waiting_room") == CageRefusal::Fixed && store_cage(f, g, "playground") == CageRefusal::None);
    CHECK(place_cage(f, g, "volcano") == CageRefusal::NoSpace);  // 2 + 3 > 4
    CHECK(store_cage(f, g, "empty_lot") == CageRefusal::None && place_cage(f, g, "volcano") == CageRefusal::None);
    CHECK(f.facilities.back().id == "volcano" && f.facilities.back().placed && used_cells(f, g) == 4);
    CHECK(f.train(0, "empty_lot", g).refusal == Refusal::NoSuchFacility);  // stored
    f.rank = 2;
    f.money = 499;
    CHECK(buy_cage(f, s, g, "zoo") == CageRefusal::NoMoney);
    f.money = 500;
    CHECK(buy_cage(f, s, g, "zoo") == CageRefusal::None && f.facilities.back().placed && f.money == 0);  // 10 - 4 cells
    // upgrades: level 1 from rank 6, level 2 from rank 8; 101, then 202 - 50
    CHECK(upgrade_rank(g, 0) == 6u && upgrade_rank(g, 1) == 8u && !upgrade_rank(g, 2));
    CHECK(can_upgrade_cage(f, s, g, "empty_lot") == CageRefusal::RankTooLow);
    f.rank = 6;
    CHECK(can_upgrade_cage(f, s, g, "empty_lot") == CageRefusal::NoMoney);
    f.money = 253;
    CHECK(upgrade_cage(f, s, g, "empty_lot") == CageRefusal::None && f.money == 152);
    CHECK(can_upgrade_cage(f, s, g, "empty_lot") == CageRefusal::RankTooLow);
    f.rank = 9;
    CHECK(upgrade_cage(f, s, g, "empty_lot") == CageRefusal::None && f.money == 0);
    CHECK(can_upgrade_cage(f, s, g, "empty_lot") == CageRefusal::TopLevel &&
          can_upgrade_cage(f, s, g, "waiting_room") == CageRefusal::Fixed);
    // more on the plot than the rank gives (a save edited outside): nothing breaks, nothing more fits
    f.rank = 0;
    CHECK(used_cells(f, g) > plot_cells(f, g) && can_place_cage(f, g, "playground") == CageRefusal::NoSpace);
}

// Without the growth data, or in a cage it does not know: no capacity, and the rest goes on.
void test_no_data() {
    Farm f = farm({"koromon", "koromon"});
    f.facilities.push_back({"mystery", 0, true});
    const GrowthData g = growth();
    f.digimon[0].home = f.digimon[1].home = "mystery";
    for (const GrowthData* data : {static_cast<const GrowthData*>(nullptr), &g}) {
        const CageState s = cage_state(f, 0, data);
        CHECK(s.living == 2 && s.capacity == 0 && !s.crowded && !s.kept);
    }
    f.step(2000, nullptr);
    f.step(2000, &g);
    CHECK(f.digimon[0].home == "mystery" && f.digimon[0].bond > 0);
}

}  // namespace

int main() {
    test_crowding();
    test_cramped_and_lonely();
    test_company();
    test_contagion();
    test_reactions();
    test_cage_waste();
    test_soils_its_home();
    test_kept_stops_the_meal();
    test_infirmaries();
    test_plot();
    test_no_data();
    if (failures) std::fprintf(stderr, "%d check(s) failed\n", failures);
    else std::printf("cages: all checks passed\n");
    return failures ? 1 : 0;
}
