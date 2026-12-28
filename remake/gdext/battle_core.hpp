// BattleCore: one battle of the remake's core (remake/core/battle.hpp) as a Godot node (docs/plano-remake-batalha.md,
// task 16). FarmCore::begin_battle makes it, set up and ready; the scene plays it with advance (or _process, once in
// the tree) and hands it back to FarmCore::finish_battle or abandon_battle. It is a Node that nobody owns: the scene
// adds it to the tree or frees it.
// Signals: battle_event({"kind": hit/no_damage/support/status/fell/time_up/end/order, "tick", "actor", "target",
// "move", "move_name", "element" (the move's: none/heat/cold/light/darkness/thunder), "amount", "critical"}; an order
// also has "order" (focus/strong/retreat/cheer) and "obeyed") and, once, battle_over(result()).
// The orders (docs/desenho-remake-ordens.md) are given between advances; a replay (FarmCore::replay_battle) gives its
// recorded ones itself and refuses any other.
#pragma once

#include <memory>
#include <optional>
#include <string>
#include <vector>

#include <godot_cpp/classes/node.hpp>
#include <godot_cpp/variant/dictionary.hpp>

#include "battle.hpp"
#include "battle_data.hpp"

namespace remake {

godot::String strategy_name(core::Strategy);  // normal, special, support: begin_battle's names

class BattleCore : public godot::Node {
    GDCLASS(BattleCore, godot::Node)

public:
    // What a fighter shows that the battle does not keep: its species' name and sprite set, in view() order.
    struct Label {
        std::string name, sprite_base;
    };

    void set_speed(int speed);  // 1, 2 or 4; anything else leaves it as it was
    int get_speed() const { return speed_; }
    // Plays delta · 60 · speed ticks, keeping the fraction; at most a second of play a call (what a stall brings past
    // it is dropped, as the farm's clock does). Emits battle_event for each event, then battle_over once.
    void advance(double delta);
    void skip();  // to the end, with every event and battle_over
    bool is_over() const { return battle_ && battle_->over(); }
    // {"ticks", "seconds_left", "over", "meter", "fighters": [{"side", "slot", "species", "sprite_base", "name", "x",
    // "y" (arena units, float), "hp", "tp", "max_hp", "max_tp", "anim", "down", "status", "buff", "strategy", "order"
    // ("", "strong" or "retreat": the one running), "focus" (the foe of a Focus, -1), "order_ticks"}]}; {} unset.
    godot::Dictionary snapshot() const;
    // An order to the battle: {"accepted", "obeyed", "refusal" ("" or the core's: over, fighter, target, pending,
    // no_special, meter; "kind" when it is not one of the four; "replay" in a replay), "cost", "recipients" ([{"fighter",
    // "obeyed"}], each fighter it went to, as their order events will say)}.
    godot::Dictionary order(const godot::String& kind, int fighter, int target);
    godot::String order_refusal(const godot::String& kind, int fighter, int target) const;  // order's, not given
    int meter() const { return battle_ ? int(battle_->meter()) : 0; }
    godot::Dictionary costs() const;  // {"focus": 40, ...}
    bool is_replay() const { return replay_; }
    // A replay's time (docs/desenho-remake-ordens.md, "Voltar no tempo"). length: its ticks, start to end; 0 when it is
    // not a replay. seek: puts it at `tick`, back or forth, from 0 to the last one before its end, without a signal;
    // the events from the start to there, as battle_event tells them ([] when it is not a replay).
    int length() const { return int(length_); }
    godot::Array seek(int tick);
    godot::Dictionary result() const;  // battle_over's dictionary; {} until over
    void _process(double delta) override;

    // FarmCore's side.
    bool setup(std::shared_ptr<const core::BattleData> data, const core::Rules& rules, const core::BattleSetup& setup,
               std::string offer, uint64_t token, std::vector<Label> labels, std::string& error);
    const core::BattleSetup& battle_setup() const { return setup_; }
    const std::string& offer() const { return offer_; }
    bool is_practice() const;  // a fight between the farm's own, its replay too
    uint64_t token() const { return token_; }
    std::optional<core::BattleResult> final_result() const;
    std::vector<core::FighterView> fighter_views() const { return battle_ ? battle_->view() : std::vector<core::FighterView>{}; }
    const std::vector<Label>& labels() const { return labels_; }
    std::vector<core::Order> given_orders() const { return battle_ ? battle_->orders() : std::vector<core::Order>{}; }
    const std::shared_ptr<const core::BattleData>& data() const { return data_; }
    void make_replay(std::vector<core::Order> orders);  // after setup: plays these and refuses any other

protected:
    static void _bind_methods();

private:
    void play(uint32_t ticks);
    godot::Dictionary told(const core::BattleEvent&) const;  // battle_event's dictionary

    std::shared_ptr<const core::BattleData> data_;  // the battle keeps pointers into it
    std::optional<core::Battle> battle_;
    core::BattleSetup setup_;
    std::string offer_;
    uint64_t token_ = 0;
    std::vector<Label> labels_;
    int speed_ = 1;
    double pending_ = 0.0;  // ticks due and not played yet
    bool told_over_ = false;
    bool replay_ = false;
    std::optional<core::Battle> replay_start_;  // a replay at its start, with its orders
    uint32_t length_ = 0;
};

}  // namespace remake
