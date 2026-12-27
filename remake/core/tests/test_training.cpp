// Training (docs/desenho-remake-ciclo-treino.md, "Treino"): the generator, the gain step, train, its refusals, the
// preview and the HP that comes back with time.
#include <cstdio>
#include <map>
#include <string>

#include "growth_data.hpp"
#include "growth_fixture.hpp"
#include "rng.hpp"
#include "species_fixture.hpp"
#include "training.hpp"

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
    std::string error;
    auto g = GrowthData::load("", "", kGrowthFacilities, growth_rules(), botamon_table(), error);
    if (!g) {
        std::fprintf(stderr, "growth: %s\n", error.c_str());
        std::abort();
    }
    return *g;
}

constexpr uint32_t kSpringMorning = 600, kSummerMorning = 8 * 1440 + 600;

void test_rng() {
    uint64_t state = 0;
    Rng rng{state};
    CHECK(rng.next() == 0xE220A8397B1DCDAFull && rng.next() == 0x6E789E6AA1B965F4ull);
    CHECK(state == 2 * 0x9E3779B97F4A7C15ull);
    uint64_t again = 0;
    Rng other{again};
    CHECK(other.below(100) == uint32_t(0xE220A8397B1DCDAFull % 100));
}

void test_modified_amount() {
    const Modifier m{2, 0, 2, 3, 4};
    CHECK(modified_amount(7, 0, 0, 4, m) == 7);   // the draw 4 is the variation 0
    CHECK(modified_amount(7, 1, 0, 4, m) == 9);   // summer adds 2
    CHECK(modified_amount(-2, 1, 0, 4, m) == -1); // -2 + 2 = 0, which becomes -1
    CHECK(modified_amount(7, 0, 1, 4, m) == 14);  // level 1: x2
    CHECK(modified_amount(7, 0, 2, 4, m) == 21);  // level 2: x3
    CHECK(modified_amount(4, 0, 0, 0, m) == 4);   // the variation -4 would make it 0: not applied
    CHECK(modified_amount(4, 0, 0, 7, m) == 7);   // the variation +3
    CHECK(modified_amount(7, 3, 0, 4, Modifier{2, 1, 2, 3, 4}) == 8);  // winter adds its own
    CHECK(modified_amount(7, 2, 0, 0, Modifier{2, 0, 2, 3, 0}) == 7);  // no jitter: no variation
}

Farm trainable() {
    Farm f = slice_farm();
    f.clock.minutes = kSpringMorning;
    return f;
}

void test_train_on_the_empty_lot() {
    const GrowthData g = growth();
    for (uint64_t seed : {1ull, 2ull, 3ull, 1000ull, 0xDEADBEEFull}) {
        Farm f = trainable();
        f.rng = seed;
        uint64_t copy = seed;
        Rng hand{copy};
        const uint32_t r = hand.below(100);
        const int32_t expected = r < 70 ? 0 : r < 90 ? 1 : 2;
        const Digimon before = f.digimon[0];
        const CommandResult result = f.train(0, "empty_lot", g);
        CHECK(result.refusal == Refusal::None && result.events.size() == 1);
        if (result.events.size() != 1) continue;
        const Event& e = result.events[0];
        CHECK(e.kind == EventKind::Trained && e.digimon == 0 && e.outcome == expected && e.minutes == kSpringMorning);
        const Digimon& d = f.digimon[0];
        if (expected == 0) {  // defense +5, attack -4, both inside 10..21
            CHECK(e.gains.size() == 2 && e.gains[0].category == Category::Defense &&
                  e.gains[1].category == Category::Attack);
            CHECK(d.defense > before.defense && d.defense <= 21 && d.attack == 10);  // attack was already at 10
        }
        CHECK(d.hp < before.hp && d.hp >= before.hp - 170 && d.hp <= before.hp - 71);
        CHECK(d.satiety == before.satiety - 1 && d.fatigue == 1);
        CHECK(f.rng != seed);
    }
}

void test_refusals() {
    const GrowthData g = growth();
    auto refused = [&](Farm f, uint32_t who, const char* facility, Refusal why) {
        const Farm before = f;
        const CommandResult r = f.train(who, facility, g);
        const bool ok = r.refusal == why && r.events.empty() && f == before;
        if (!ok) std::fprintf(stderr, "refusal %d for %s: got %d\n", int(why), facility, int(r.refusal));
        return ok;
    };
    CHECK(refused(trainable(), 3, "empty_lot", Refusal::NoSuchDigimon));
    CHECK(refused(trainable(), 0, "volcano", Refusal::NoSuchFacility));
    Farm egg = trainable();
    egg.digimon[0].stage = 0;
    CHECK(refused(egg, 0, "empty_lot", Refusal::IsEgg));
    for (int which = 0; which < 3; which++) {
        Farm unwell = trainable();
        (which == 0 ? unwell.digimon[0].injured : which == 1 ? unwell.digimon[0].sick : unwell.digimon[0].near_death) =
            true;
        CHECK(refused(unwell, 0, "empty_lot", Refusal::Unwell));
    }
    Farm weak = trainable();
    weak.digimon[0].hp = 32;  // max 320: it must be above 32
    CHECK(refused(weak, 0, "empty_lot", Refusal::TooWeak));
    CHECK(refused(trainable(), 0, "waiting_room", Refusal::NoTraining));
    CHECK(refused(trainable(), 0, "playground", Refusal::NoTraining));  // on the farm, not in the facility layer
    Farm strong = trainable();
    strong.digimon[0].hp = 33;
    CHECK(strong.train(0, "empty_lot", g).refusal == Refusal::None && strong.digimon[0].hp == 1);  // never below 1
    CHECK(strong.train(0, "empty_lot", g).refusal == Refusal::TooWeak);
}

void test_fifty_trainings() {
    const GrowthData g = growth();
    Farm f = trainable();
    f.rng = 42;
    bool negative = false, inside = true;
    for (int i = 0; i < 50; i++) {
        f.digimon[0].hp = f.digimon[0].max_hp;  // rested, so every one trains
        const CommandResult r = f.train(0, "empty_lot", g);
        CHECK(r.refusal == Refusal::None);
        const Digimon& d = f.digimon[0];
        negative = negative || d.affinity[size_t(Category::Machine)] < 0 || d.affinity[size_t(Category::InsectPlant)] < 0;
        for (Category c : {Category::Tp, Category::Attack, Category::Defense, Category::Wisdom, Category::Speed}) {
            const StatRange range = g.range(*botamon_table().find("botamon"), c);
            const uint32_t v = c == Category::Tp       ? d.max_tp
                               : c == Category::Attack  ? d.attack
                               : c == Category::Defense ? d.defense
                               : c == Category::Wisdom  ? d.wisdom
                                                        : d.speed;
            inside = inside && int32_t(v) >= range.min && int32_t(v) <= range.max;
        }
        const StatRange heat = g.range(*botamon_table().find("botamon"), Category::Light);
        inside = inside && d.light >= heat.min && d.light <= heat.max;
    }
    CHECK(f.digimon[0].fatigue == 100 && f.digimon[0].satiety == 0);
    CHECK(negative && inside);
}

void test_season_and_level() {
    const GrowthData g = growth();
    Farm spring = trainable();
    Farm summer = trainable();
    summer.clock.minutes = kSummerMorning;
    Farm level2 = trainable();
    level2.facilities[1].level = 2;  // empty_lot
    spring.rng = summer.rng = level2.rng = 7;
    for (Farm* f : {&spring, &summer, &level2}) f->digimon[0].hp = f->digimon[0].max_hp = 500;  // inside 280..510
    const CommandResult a = spring.train(0, "empty_lot", g);
    const CommandResult b = summer.train(0, "empty_lot", g);
    const CommandResult c = level2.train(0, "empty_lot", g);
    CHECK(a.events.size() == 1 && b.events.size() == 1 && c.events.size() == 1);
    if (a.events.size() != 1 || b.events.size() != 1 || c.events.size() != 1) return;
    CHECK(a.events[0].outcome == b.events[0].outcome && a.events[0].outcome == c.events[0].outcome);
    // the HP effect: level 2 triples the cost (its own jitter of 50 on top)
    const int32_t spring_cost = 500 - int32_t(spring.digimon[0].hp);
    const int32_t level2_cost = 500 - int32_t(level2.digimon[0].hp);
    CHECK(spring_cost >= 71 && spring_cost <= 170 && level2_cost >= 360 - 49 && level2_cost <= 360 + 50);
}

// Every train from this farm lands inside the preview, and every bound of the preview is reached.
void test_preview_covers_train() {
    const GrowthData g = growth();
    const Farm start = trainable();
    const TrainingPreview p = preview(start, 0, "empty_lot", g);
    CHECK(p.refusal == Refusal::None && p.outcomes.size() == 3 && p.fail_weight == 0);
    if (p.outcomes.size() != 3) return;
    CHECK(p.outcomes[0].weight == 70 && p.outcomes[0].gains.size() == 2 && p.effects.size() == 3);
    std::map<std::pair<int, int>, std::pair<int32_t, int32_t>> seen_gain;  // (outcome, gain) -> lowest, highest
    std::map<int, std::pair<int32_t, int32_t>> seen_effect;
    bool inside = true;
    for (uint64_t seed = 0; seed < 20000; seed++) {
        Farm f = start;
        f.rng = seed * 0x2545F4914F6CDD1Dull;
        const CommandResult r = f.train(0, "empty_lot", g);
        if (r.events.size() != 1) {
            inside = false;
            continue;
        }
        const Event& e = r.events[0];
        if (e.outcome < 0) continue;
        const OutcomePreview& o = p.outcomes[size_t(e.outcome)];
        for (size_t k = 0; k < e.gains.size() && k < o.gains.size(); k++) {
            inside = inside && e.gains[k].category == o.gains[k].category && e.gains[k].amount >= o.gains[k].low &&
                     e.gains[k].amount <= o.gains[k].high;
            auto [it, fresh] = seen_gain.try_emplace({e.outcome, int(k)}, e.gains[k].amount, e.gains[k].amount);
            it->second.first = std::min(it->second.first, e.gains[k].amount);
            it->second.second = std::max(it->second.second, e.gains[k].amount);
        }
        for (size_t k = 0; k < e.effects.size() && k < p.effects.size(); k++) {
            inside = inside && e.effects[k].kind == p.effects[k].kind && e.effects[k].amount >= p.effects[k].low &&
                     e.effects[k].amount <= p.effects[k].high;
            auto [it, fresh] = seen_effect.try_emplace(int(k), e.effects[k].amount, e.effects[k].amount);
            it->second.first = std::min(it->second.first, e.effects[k].amount);
            it->second.second = std::max(it->second.second, e.effects[k].amount);
        }
    }
    CHECK(inside);
    bool reached = seen_gain.size() == 6 && seen_effect.size() == 3;
    for (const auto& [key, lowest_highest] : seen_gain) {
        const GainRange& want = p.outcomes[size_t(key.first)].gains[size_t(key.second)];
        reached = reached && lowest_highest.first == want.low && lowest_highest.second == want.high;
    }
    for (const auto& [k, lowest_highest] : seen_effect)
        reached = reached && lowest_highest.first == p.effects[size_t(k)].low &&
                  lowest_highest.second == p.effects[size_t(k)].high;
    CHECK(reached);
    // attack is at its floor: the preview says a loss of 0
    CHECK(p.outcomes[0].gains[1].category == Category::Attack && p.outcomes[0].gains[1].low == 0 &&
          p.outcomes[0].gains[1].high == 0);
    Farm weak = start;
    weak.digimon[0].hp = 10;
    CHECK(preview(weak, 0, "empty_lot", g).refusal == Refusal::TooWeak);
}

void test_hp_comes_back() {
    Farm f = slice_farm();  // 08:40
    f.digimon[0].hp = 100;
    f.step(48);
    CHECK(f.digimon[0].hp == 106);
    Farm night = slice_farm();
    night.digimon[0].hp = 100;
    std::vector<Event> events;
    pass_night(night, 0, events);
    CHECK(night.digimon[0].hp == 110);
    Farm full = slice_farm();  // hp 320 of 320
    full.step(48);
    pass_night(full, 0, events);
    CHECK(full.digimon[0].hp == 320);
    Farm egg = slice_farm();
    egg.digimon[0].stage = 0;
    egg.digimon[0].hp = 100;
    egg.step(48);
    pass_night(egg, 0, events);
    CHECK(egg.digimon[0].hp == 100);
}

}  // namespace

int main() {
    test_rng();
    test_modified_amount();
    test_train_on_the_empty_lot();
    test_refusals();
    test_fifty_trainings();
    test_season_and_level();
    test_preview_covers_train();
    test_hp_comes_back();
    if (failures) std::fprintf(stderr, "%d check(s) failed\n", failures);
    else std::printf("training: all checks passed\n");
    return failures ? 1 : 0;
}
