// BattleCore: one battle of the remake's core (remake/core/battle.hpp) as a Godot node (docs/plano-remake-batalha.md,
// task 16). FarmCore::begin_battle makes it, set up and ready; the scene plays it with advance (or _process, once in
// the tree) and hands it back to FarmCore::finish_battle or abandon_battle. It is a Node that nobody owns: the scene
// adds it to the tree or frees it.
// Signals: battle_event({"kind": hit/no_damage/support/status/fell/time_up/end, "tick", "actor", "target", "move",
// "move_name", "element" (the move's: none/heat/cold/light/darkness/thunder), "amount", "critical"}) and, once,
// battle_over(result()).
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
    // {"ticks", "seconds_left", "over", "fighters": [{"side", "slot", "species", "sprite_base", "name", "x", "y" (arena
    // units, float), "hp", "tp", "max_hp", "max_tp", "anim", "down", "status", "buff", "strategy"}]}; {} unset.
    godot::Dictionary snapshot() const;
    godot::Dictionary result() const;  // battle_over's dictionary; {} until over
    void _process(double delta) override;

    // FarmCore's side.
    bool setup(std::shared_ptr<const core::BattleData> data, const core::Rules& rules, const core::BattleSetup& setup,
               std::string offer, uint64_t token, std::vector<Label> labels, std::string& error);
    const core::BattleSetup& battle_setup() const { return setup_; }
    const std::string& offer() const { return offer_; }
    uint64_t token() const { return token_; }
    std::optional<core::BattleResult> final_result() const;

protected:
    static void _bind_methods();

private:
    void play(uint32_t ticks);
    void emit(const std::vector<core::BattleEvent>& events);

    std::shared_ptr<const core::BattleData> data_;  // the battle keeps pointers into it
    std::optional<core::Battle> battle_;
    core::BattleSetup setup_;
    std::string offer_;
    uint64_t token_ = 0;
    std::vector<Label> labels_;
    int speed_ = 1;
    double pending_ = 0.0;  // ticks due and not played yet
    bool told_over_ = false;
};

}  // namespace remake
