// The damage (docs/plano-remake-batalha.md, task 10): ov019:0x0211C468's steps 3 to 7 and its status draw, and the
// battle levels of arm9:0x020636A8. Invented tables: level n is attack 10 + 10n, AP 5n, defense 8n; the critical
// chances are {10, 20, 30, 40}. Every expected number is worked out by hand beside its check.
#include <cstdio>

#include "battle_data.hpp"
#include "damage.hpp"
#include "growth_data.hpp"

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

constexpr uint32_t kNoCrit = 102, kNoVariation = 100;  // 102 is past every chance; 100 mod 100 adds nothing

BattleTables tables() {
    BattleTables t;
    for (uint32_t n = 0; n < t.levels.size(); n++) t.levels[n] = {10 + 10 * n, 5 * n, 8 * n};
    t.crit = {10, 20, 30, 40};
    // two types, three fields: type 0 likes field 1, type 1 dislikes it
    t.fields = 3;
    t.field_by_type = {{0, 1, 0}, {0, -1, 0}, {0, 0, 0}};
    t.status_chance = {3, 6, 9, 12, 15, 18, 21, 24, 27};
    t.status_chance_alt = {50, 51, 52, 53, 54, 55, 56, 57, 58};
    return t;
}

// Attack level 4 (A = 50) against defense level 5 (D = 40), type 2 on both (no field), crit level 0.
FighterState attacker() {
    FighterState f;
    f.levels[0] = 4;
    f.type = 2;
    return f;
}
FighterState target() {
    FighterState f;
    f.levels[1] = 5;
    f.type = 2;
    return f;
}
Move move(uint32_t power, Element element = Element::None, uint32_t status = 0) {
    Move m;
    m.power = power;
    m.element = element;
    m.status = status;
    return m;
}

void test_base() {
    const BattleTables t = tables();
    // (50·5/2 − 40)·120/100 = 85·120/100 = 102, then ·100/100 = 102
    const DamageResult r = damage(t, attacker(), target(), move(120), 0, 100, kNoCrit, kNoVariation);
    CHECK(r.amount == 102 && !r.no_damage && !r.guard && !r.critical);
    // adjust 150: 102·150/100 = 153
    CHECK(damage(t, attacker(), target(), move(120), 0, 150, kNoCrit, kNoVariation).amount == 153);
}

void test_rounding() {
    const BattleTables t = tables();
    // attack level 0 (A = 10) against defense level 4 (D = 32), power 7: (25 − 32)·7 = −49, /100 truncates to 0
    // (a floor would give −1): no damage, amount 0
    FighterState a = attacker(), d = target();
    a.levels[0] = 0;
    d.levels[1] = 4;
    const DamageResult r = damage(t, a, d, move(7), 0, 100, kNoCrit, kNoVariation);
    CHECK(r.no_damage && r.amount == 0 && !r.critical);
}

void test_fields() {
    const BattleTables t = tables();
    FighterState a = attacker(), d = target();
    a.type = 0;  // field 1 helps type 0: 102·120/100 = 122
    CHECK(damage(t, a, d, move(120), 1, 100, kNoCrit, kNoVariation).amount == 122);
    d.type = 1;  // and hurts type 1: 122·120/100 = 146
    CHECK(damage(t, a, d, move(120), 1, 100, kNoCrit, kNoVariation).amount == 146);
    // field 0 is neutral for both: 102
    CHECK(damage(t, a, d, move(120), 0, 100, kNoCrit, kNoVariation).amount == 102);
    // the target's liking does not count, nor the attacker's dislike
    FighterState a1 = attacker(), d0 = target();
    a1.type = 1;
    d0.type = 0;
    CHECK(damage(t, a1, d0, move(120), 1, 100, kNoCrit, kNoVariation).amount == 102);
}

void test_elements() {
    const BattleTables t = tables();
    FighterState d = target();
    d.levels[1] = 26;  // the defense does not count for an element
    d.levels[5] = 4;   // cold's AP level, in the record's order: AP column 5·4 = 20
    // (125 − 20)·120/100 = 126
    CHECK(damage(t, attacker(), d, move(120, Element::Cold), 0, 100, kNoCrit, kNoVariation).amount == 126);
    d.buff = 6;  // the cold buff: level 5, D = 25, (125 − 25)·120/100 = 120
    CHECK(damage(t, attacker(), d, move(120, Element::Cold), 0, 100, kNoCrit, kNoVariation).amount == 120);
    // light reads the record's third AP (levels[6]), darkness the fourth (levels[7]), each with its own buff
    FighterState l = target();
    l.levels[6] = 4;
    CHECK(damage(t, attacker(), l, move(120, Element::Light), 0, 100, kNoCrit, kNoVariation).amount == 126);
    l.buff = 8;
    CHECK(damage(t, attacker(), l, move(120, Element::Light), 0, 100, kNoCrit, kNoVariation).amount == 120);
    FighterState k = target();
    k.levels[7] = 4;
    k.buff = 9;
    CHECK(damage(t, attacker(), k, move(120, Element::Darkness), 0, 100, kNoCrit, kNoVariation).amount == 120);
    FighterState h = target(), c = target(), th = target();
    h.levels[4] = 4, h.buff = 5;
    c.levels[5] = 4, c.buff = 5;  // heat's buff does not help against cold: 126
    th.levels[8] = 4, th.buff = 7;
    CHECK(damage(t, attacker(), h, move(120, Element::Heat), 0, 100, kNoCrit, kNoVariation).amount == 120);
    CHECK(damage(t, attacker(), c, move(120, Element::Cold), 0, 100, kNoCrit, kNoVariation).amount == 126);
    CHECK(damage(t, attacker(), th, move(120, Element::Thunder), 0, 100, kNoCrit, kNoVariation).amount == 120);
}

void test_buffs_and_cap() {
    const BattleTables t = tables();
    // attack buff 1 (+0x160) or status 1 (+0x158): level 5, A = 60, (150 − 40)·100/100 = 110
    FighterState a = attacker();
    a.buff = 1;
    CHECK(damage(t, a, target(), move(100), 0, 100, kNoCrit, kNoVariation).amount == 110);
    a.buff = 0, a.buff2 = 1;
    CHECK(damage(t, a, target(), move(100), 0, 100, kNoCrit, kNoVariation).amount == 110);
    // defense buff 2: level 6, D = 48, (125 − 48)·100/100 = 77; the defense buff on the attacker does nothing
    FighterState d = target();
    d.buff = 2;
    CHECK(damage(t, attacker(), d, move(100), 0, 100, kNoCrit, kNoVariation).amount == 77);
    // level 26 + buff stays 26: A = 270, D = 208, (675 − 208)·100/100 = 467
    FighterState a26 = attacker(), d26 = target();
    a26.levels[0] = 26, a26.buff = 1;
    d26.levels[1] = 26, d26.buff = 2;
    CHECK(damage(t, a26, d26, move(100), 0, 100, kNoCrit, kNoVariation).amount == 467);
}

void test_no_damage_and_guard() {
    BattleTables t = tables();
    // A = 50, D = 128 (level 16): (125 − 128)·100/100 = −3, no damage, amount −3; D ≥ A + 3: guard
    FighterState d = target();
    d.levels[1] = 16;
    DamageResult r = damage(t, attacker(), d, move(100), 0, 100, 0, 0);
    CHECK(r.no_damage && r.amount == -3 && r.guard && !r.critical);
    // power 0 against D = A + 2 (level 1 at 12, A = 10): no damage, no guard; D = A + 3: guard
    FighterState a = attacker();
    a.levels[0] = 0;
    d.levels[1] = 1;
    t.levels[1].defense = 12;
    r = damage(t, a, d, move(0), 0, 100, 0, 0);
    CHECK(r.no_damage && r.amount == 0 && !r.guard);
    t.levels[1].defense = 13;
    r = damage(t, a, d, move(0), 0, 100, 0, 0);
    CHECK(r.no_damage && r.guard);
}

void test_critical() {
    const BattleTables t = tables();
    FighterState d = target();
    d.crit_level = 3;  // 40 in 103: draw 39 is critical, 102·15/10 = 153; 40 is not
    DamageResult r = damage(t, attacker(), d, move(120), 0, 100, 39, kNoVariation);
    CHECK(r.critical && r.amount == 153);
    r = damage(t, attacker(), d, move(120), 0, 100, 40, kNoVariation);
    CHECK(!r.critical && r.amount == 102);
    // the target's buff 4 adds a level: crit level 2 (30) becomes 3 (40); 3 + 1 stays 3
    d.crit_level = 2;
    CHECK(!damage(t, attacker(), d, move(120), 0, 100, 39, kNoVariation).critical);
    d.buff = 4;
    CHECK(damage(t, attacker(), d, move(120), 0, 100, 39, kNoVariation).critical);
    d.crit_level = 3;
    CHECK(!damage(t, attacker(), d, move(120), 0, 100, 40, kNoVariation).critical);
    // the attacker's crit level does not count
    FighterState a = attacker();
    a.crit_level = 3;
    CHECK(!damage(t, a, target(), move(120), 0, 100, 10, kNoVariation).critical);
}

void test_variation() {
    const BattleTables t = tables();
    // A = 270 (level 26), D = 0 (level 0), power 200: 675·200/100 = 1350
    FighterState a = attacker(), d = target();
    a.levels[0] = 26;
    d.levels[1] = 0;
    CHECK(damage(t, a, d, move(200), 0, 100, kNoCrit, 100).amount == 1350);       // 100 mod 100 = 0
    CHECK(damage(t, a, d, move(200), 0, 100, kNoCrit, 99).amount == 1350 + 133);  // 1350·99/1000 = 133
    CHECK(damage(t, a, d, move(200), 0, 100, kNoCrit, 102).amount == 1350 + 2);   // 1350·2/1000 = 2
    // after the critical: 1350·15/10 = 2025, + 2025·99/1000 = 200
    CHECK(damage(t, a, d, move(200), 0, 100, 0, 99).amount == 2025 + 200);
}

void test_status_lands() {
    const BattleTables t = tables();
    // status 1 compares the attack level with the target's defense side: 6 − 4 = 2, chance[6] = 21
    FighterState a = attacker(), d = target();
    a.levels[0] = 6;
    d.levels[1] = 4;
    CHECK(status_lands(t, a, d, move(100, Element::None, 1), 20));
    CHECK(!status_lands(t, a, d, move(100, Element::None, 1), 21));
    // with an element, the side is that AP (and its buff): cold level 7 + buff 6 = 8, 6 − 8 = −2, chance[2] = 9
    d.levels[5] = 7, d.buff = 6;
    CHECK(status_lands(t, a, d, move(100, Element::Cold, 1), 8));
    CHECK(!status_lands(t, a, d, move(100, Element::Cold, 1), 9));
    // the difference stops at ±4 (the unclamped levels: 30 − 0), chance[8] = 27; status 6 is against 999: chance[0]
    FighterState strong = attacker(), bare = target();
    strong.levels[0] = 26, strong.buff = 1;  // 27 unclamped
    bare.levels[1] = 0;
    CHECK(status_lands(t, strong, bare, move(100, Element::None, 1), 26));
    CHECK(!status_lands(t, strong, bare, move(100, Element::None, 1), 27));
    CHECK(status_lands(t, strong, bare, move(100, Element::None, 6), 2));
    CHECK(!status_lands(t, strong, bare, move(100, Element::None, 6), 3));
    // status 3 reads the thunder AP (levels[8]), 2 the light one (levels[7]), 13 the darkness one (levels[6]) and
    // the other table: 6 − 6 = 0 → chance[4] = 15, status 13 → 54
    FighterState e = target();
    e.levels[8] = 6, e.levels[7] = 6, e.levels[6] = 6;
    CHECK(status_lands(t, a, e, move(100, Element::None, 3), 14) && !status_lands(t, a, e, move(100, Element::None, 3), 15));
    CHECK(status_lands(t, a, e, move(100, Element::None, 2), 14) && !status_lands(t, a, e, move(100, Element::None, 2), 15));
    CHECK(status_lands(t, a, e, move(100, Element::None, 13), 53) &&
          !status_lands(t, a, e, move(100, Element::None, 13), 54));
    // no status: never
    CHECK(!status_lands(t, a, e, move(100), 0));
}

void test_battle_levels() {
    // the growth fixture's table: row r is 10 + 4r in every column; the level is the last row not past the value
    Rules rules;
    rules.loaded = true;
    for (uint32_t r = 0; r < rules.stat_table.size(); r++) rules.stat_table[r].fill(10 + 4 * r);
    // attack 9 is below row 0 (0), defense 13 → 0, wisdom 14 → 1, speed 999 → 24
    // AP in the farm's order heat 14, cold 18, thunder 999, light 9, darkness 30 → heat 1, cold 2, thunder 24,
    // light 0, darkness 5, written in the record's order heat cold darkness light thunder
    const std::array<uint32_t, 9> l = battle_levels(rules, 9, 13, 14, 999, {14, 18, 999, 9, 30});
    CHECK((l == std::array<uint32_t, 9>{0, 0, 1, 24, 1, 2, 5, 0, 24}));
    // a negative AP is level 0; 106 is row 24
    CHECK((battle_levels(rules, 106, 106, 106, 106, {-5, 106, 0, 0, 0}) ==
           std::array<uint32_t, 9>{24, 24, 24, 24, 0, 24, 0, 0, 0}));
}

}  // namespace

int main() {
    test_base();
    test_rounding();
    test_fields();
    test_elements();
    test_buffs_and_cap();
    test_no_damage_and_guard();
    test_critical();
    test_variation();
    test_status_lands();
    test_battle_levels();
    if (failures) std::fprintf(stderr, "%d check(s) failed\n", failures);
    return failures ? 1 : 0;
}
