// HuntCore: one hunt of the remake's core (remake/core/hunt.hpp) as a Godot node (docs/plano-remake-caca.md, tasks 9 and
// 16). FarmCore::begin_hunt makes it, the farm paused; the scene tells it what happens (advance or tick for the hunt's
// clock, fight and finish_fight, scan) and hands it back to FarmCore::finish_hunt. It is a Node that nobody owns: the
// scene adds it to the tree or frees it, and so with the BattleCore of each fight. The refusals are the core's enums in
// lower case.
#pragma once

#include <memory>
#include <optional>
#include <string>
#include <vector>

#include <godot_cpp/classes/node.hpp>
#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/packed_int32_array.hpp>

#include "battle_core.hpp"
#include "battle_data.hpp"
#include "farm.hpp"
#include "growth_data.hpp"
#include "hunt.hpp"
#include "hunt_data.hpp"
#include "shop.hpp"
#include "species.hpp"

namespace remake {

class HuntCore : public godot::Node {
    GDCLASS(HuntCore, godot::Node)

public:
    // {"gate", "night", "season", "minutes_left", "minutes_total", "over", "capacity", "capacity_used" (the farm's,
    // as the hunt began), "card_slots", "card_capacity", "card_used", "card": [wild index], "wild": [{"index",
    // "species", "name", "sprite_base", "stage", "size", "hp", "max_hp", "nature", "caught", "too_strong", "down",
    // "can_fight", "status" (core::kWildStatusIds)}], "bomb" (the lit one's id, "" none), "partner": {"index", "species", "name", "sprite_base", "tp", "max_tp", "down"}, "fighting"};
    // {} unset.
    godot::Dictionary snapshot() const;
    // The hunt's clock on the frame's delta, at the farm's speed (minutes_per_second when it began), keeping the
    // fraction; at most 60 minutes a call, as FarmCore. Nothing while a fight is open: the hunt waits for it.
    void advance(double delta);
    void tick(int minutes);
    // The fight with `wild` (HuntSession::fight) as a BattleCore of offer "hunt"; null and last_refusal() ("busy" with a
    // fight open, "no_data" without battle data, else the core's) when refused.
    BattleCore* fight(int wild);
    // The open fight's end, once it is over: {"refusal" ("" or "no_fight" for a battle that is not the open fight,
    // "not_over"), "won", "time_up", "wild", "wild_hp", "down" (the wild one at 0), "partner_down"}; the clock then
    // moves kFightMinutes. The battle stays the caller's to free.
    godot::Dictionary finish_fight(BattleCore* battle);
    godot::String scan(int wild);  // the refusal, "" when scanned; "busy" with a fight open
    // What A would do at `wild` now, without doing it: {"fight": refusal, "scan": refusal}, "" where it would.
    godot::Dictionary action(int wild) const;
    // The lit bomb goes off on `near` (HuntSession::explode): [{"wild", "hp", "down", "status"}]. FarmCore::use_item
    // throws it.
    godot::Array explode(const godot::PackedInt32Array& near);
    void clear_status(int wild);
    // `wild` runs into the ground item `item` (FarmCore::place_item's index; HuntSession::touch): {"refusal", "caught" (a
    // trap took it to the card), "hit": {"wild", "hp", "down", "status"}, or {} when refused}; "busy" with a fight open.
    godot::Dictionary touch(int item, int wild);
    // The poison's bite on `wild` (HuntSession::poison): its hit, {} when it is not poisoned.
    godot::Dictionary poison(int wild);
    // The species a night light can bring here now, each once: [{"species", "name", "sprite_base"}]; [] by day.
    godot::Array lurable() const;
    // What the farm's analyzers show of `wild`, only the keys they reveal: "stage", "families" ([id], empty when not
    // known), "attribute" ("" when not known), "hp" and "max_hp", "nature", "size", "attack", "defense", "wisdom" and
    // "speed". {} with no analyzer or no such wild.
    godot::Dictionary wild_info(int wild) const;
    // {"on" (the farm has a radar), "wild": [index of each one a radar covers and that is not scanned]}.
    godot::Dictionary radar() const;
    static godot::Dictionary hit_row(const core::ItemHit& hit);
    static godot::Array hits_of(const std::vector<core::ItemHit>& hits);
    static godot::String refusal_name(core::HuntAction);
    godot::String last_refusal() const { return last_refusal_; }
    bool is_over() const { return session_ && session_->over(); }

    // FarmCore's side. `farm` is the farm as the hunt began: paused until finish_hunt, it gives the partner's record.
    void setup(core::HuntSession session, std::shared_ptr<const core::HuntData> data,
               std::shared_ptr<const core::SpeciesTable> species, std::shared_ptr<const core::BattleData> battle_data,
               core::Rules rules, core::Farm farm, uint64_t token, double minutes_per_second, uint32_t capacity,
               uint64_t capacity_used, std::shared_ptr<const core::ShopData> shop);
    uint64_t token() const { return token_; }
    const core::HuntSession* session() const { return session_ ? &*session_ : nullptr; }
    core::HuntSession* session() { return session_ ? &*session_ : nullptr; }
    bool fighting() const { return fight_token_ != 0; }

protected:
    static void _bind_methods();

private:
    godot::String fight_refusal(int wild) const;
    godot::String scan_refusal(int wild) const;

    std::optional<core::HuntSession> session_;
    std::shared_ptr<const core::HuntData> data_;
    std::shared_ptr<const core::SpeciesTable> species_;
    std::shared_ptr<const core::BattleData> battle_data_;
    std::shared_ptr<const core::ShopData> shop_;  // null without a shop layer
    core::Rules rules_;
    core::Farm farm_;
    uint64_t token_ = 0;
    double minutes_per_second_ = 0.0;
    double pending_ = 0.0;  // minutes due and not played yet
    uint32_t capacity_ = 0;
    uint64_t capacity_used_ = 0;
    uint64_t fight_token_ = 0;  // the open fight's BattleCore token (0: none)
    int32_t fight_wild_ = -1;
    godot::String last_refusal_;
};

}  // namespace remake
