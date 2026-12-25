// The calibration's greedy player (docs/plano-remake-ordens.md, task 5): the orders a player who spends the meter at
// once would give. A test and report tool, not the game's: the opponents never order.
#pragma once

#include <cstdint>
#include <optional>

#include "battle.hpp"

namespace remake::core {

// The order to give now, or none: Cheer for a fighter with rage (1) or fear (2); else Strong for a fighter with an
// affordable special and nothing pending; else, with two foes standing or more, Focus on the one with the least HP
// when no fighter has a Focus (on a lone foe it changes nothing and only empties the meter); never Retreat. Each only
// when Battle::refusal accepts it.
inline std::optional<Order> greedy_order(const Battle& b) {
    if (b.over()) return std::nullopt;
    const auto v = b.view();
    const auto accepted = [&](OrderKind k, uint32_t fighter, int32_t target) {
        return b.refusal(k, fighter, target).empty();
    };
    for (uint32_t k = 0; k < v.size(); k++)
        if (v[k].side == 0 && !v[k].down && (v[k].status == 1 || v[k].status == 2) &&
            accepted(OrderKind::Cheer, k, -1))
            return Order{b.ticks(), OrderKind::Cheer, k, -1};
    for (uint32_t k = 0; k < v.size(); k++)
        if (v[k].side == 0 && !v[k].down && accepted(OrderKind::Strong, k, -1))
            return Order{b.ticks(), OrderKind::Strong, k, -1};
    int32_t weakest = -1;
    uint32_t first = uint32_t(v.size()), foes = 0;
    for (uint32_t k = 0; k < v.size(); k++) {
        if (v[k].side == 0 && !v[k].down) {
            if (v[k].focus >= 0) return std::nullopt;
            first = std::min(first, k);
        }
        if (v[k].side == 1 && !v[k].down) {
            foes++;
            if (weakest < 0 || v[k].hp < v[size_t(weakest)].hp) weakest = int32_t(k);
        }
    }
    if (foes >= 2 && first < v.size() && accepted(OrderKind::Focus, first, weakest))
        return Order{b.ticks(), OrderKind::Focus, first, weakest};
    return std::nullopt;
}

// Plays `b` to the end with greedy_order before every tick; returns how many orders were accepted.
inline uint32_t play_greedy(Battle& b) {
    uint32_t given = 0;
    while (!b.over()) {
        if (const auto o = greedy_order(b); o && b.order(o->kind, o->fighter, o->target).accepted) given++;
        b.tick();
    }
    return given;
}

}  // namespace remake::core
