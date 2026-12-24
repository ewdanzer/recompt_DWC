#include "damage.hpp"

#include <algorithm>

namespace remake::core {

namespace {

constexpr uint32_t kTopLevel = 26;  // the level table's last row (ov019:0x0211C468 clamps at 0x1A)
constexpr uint32_t kNoLevel = 999;  // statuses 6, 11 and 12 compare with the literal 0x3E7 (ov019:0x0211D170)

// The record's AP level an element reads (+0x9C + 4·(e − 1)) and the target buff that raises it ({5, 6, 8, 9, 7}).
constexpr std::array<uint32_t, 6> kElementLevel = {1, 4, 5, 6, 7, 8};
constexpr std::array<uint32_t, 6> kElementBuff = {2, 5, 6, 8, 9, 7};
constexpr uint32_t kAttackBuff = 1, kCritBuff = 4;

// Signed division truncating toward zero, as the original's multiply-and-shift by the reciprocal.
int32_t divide(int32_t x, int32_t by) { return x / by; }
// 32-bit products that wrap, as the ARM's MUL.
int32_t times(int32_t a, int32_t b) { return int32_t(uint32_t(a) * uint32_t(b)); }

uint32_t attack_level(const FighterState& a) {
    return a.levels[0] + ((a.buff == kAttackBuff || a.buff2 == kAttackBuff) ? 1 : 0);
}
// The target's level the move is measured against: the defense, or the element's AP; with its buff, unclamped.
uint32_t defense_level(const FighterState& t, Element e) {
    const auto k = size_t(e) < kElementLevel.size() ? size_t(e) : 0;
    return t.levels[kElementLevel[k]] + (t.buff == kElementBuff[k] ? 1 : 0);
}
bool field_sign(const BattleTables& t, uint32_t type, uint32_t field, int sign) {
    if (type >= t.field_by_type.size() || field >= t.field_by_type[type].size()) return false;
    const int32_t v = t.field_by_type[type][field];
    return sign > 0 ? v > 0 : v < 0;
}

}  // namespace

DamageResult damage(const BattleTables& t, const FighterState& attacker, const FighterState& target, const Move& m,
                    uint32_t field, int32_t adjust, uint32_t crit_draw, uint32_t variation_draw) {
    // step 3: A from the attack column, D from the defense column or, with an element, the AP column
    const uint32_t a = t.levels[std::min(attack_level(attacker), kTopLevel)].attack;
    const uint32_t d_level = std::min(defense_level(target, m.element), kTopLevel);
    const uint32_t d = m.element == Element::None ? t.levels[d_level].defense : t.levels[d_level].ap;
    // step 4: the original computes A·5/2 − D and the product with the power unsigned, then divides signed
    int32_t x = int32_t((a * 5 / 2 - d) * m.power);
    x = divide(times(divide(x, 100), adjust), 100);
    // step 5: the field, for the attacker's type and against the target's
    if (field_sign(t, attacker.type, field, +1)) x = divide(times(x, 120), 100);
    if (field_sign(t, target.type, field, -1)) x = divide(times(x, 120), 100);
    DamageResult r;
    // step 6: below 1 nothing is drawn; the attacker flinches when the defense is well above the attack
    if (x < 1) {
        r.amount = x;
        r.no_damage = true;
        r.guard = d >= a + 3;
        return r;
    }
    // step 7: the critical, by the target's level (+1 with its buff 4, at most 3), then the variation
    const uint32_t crit_level = std::min(target.crit_level + (target.buff == kCritBuff ? 1 : 0), 3u);
    if (crit_draw < t.crit[crit_level]) {
        r.critical = true;
        x = divide(times(x, 15), 10);
    }
    x += divide(times(x, int32_t(variation_draw % 100)), 1000);
    r.amount = x;
    return r;
}

bool status_lands(const BattleTables& t, const FighterState& attacker, const FighterState& target, const Move& m,
                  uint32_t draw) {
    // ov019:0x0211C468 after the HP: the attack level (with its buff, unclamped) against a level chosen by status
    uint32_t level = kNoLevel;
    switch (m.status) {
        case 0: return false;
        case 1: case 4: case 7: case 8: level = defense_level(target, m.element); break;
        case 2: case 9: case 10: level = target.levels[7]; break;  // +0xA8
        case 3: level = target.levels[8]; break;                    // +0xAC
        case 5: case 13: level = target.levels[6]; break;           // +0xA4
        default: break;                                             // 6, 11, 12 and past 13
    }
    const int64_t diff = std::clamp<int64_t>(int64_t(attack_level(attacker)) - int64_t(level), -4, 4);
    const auto& chance = m.status == 13 ? t.status_chance_alt : t.status_chance;
    return draw < chance[size_t(diff + 4)];
}

std::array<uint32_t, 9> battle_levels(const Rules& rules, uint32_t attack, uint32_t defense, uint32_t wisdom,
                                      uint32_t speed, const std::array<int32_t, 5>& ap) {
    // arm9:0x020636A8: the largest row 0..24 of the stat table whose column is not past the value
    const auto level = [&](int64_t value, size_t column) {
        uint32_t n = 0;
        for (uint32_t row = 0; row < rules.stat_table.size(); row++)
            if (int64_t(rules.stat_table[row][column]) <= value) n = row;
        return n;
    };
    constexpr size_t kAttack = 2, kDefense = 3, kWisdom = 4, kSpeed = 5, kAp = 6;  // hp tp attack defense ...
    // the farm's AP order is heat cold thunder light darkness; the record's heat cold darkness light thunder
    return {level(attack, kAttack), level(defense, kDefense), level(wisdom, kWisdom), level(speed, kSpeed),
            level(ap[0], kAp),      level(ap[1], kAp),        level(ap[4], kAp),      level(ap[3], kAp),
            level(ap[2], kAp)};
}

}  // namespace remake::core
