#include "hunt_core.hpp"

#include <algorithm>
#include <cmath>

#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/memory.hpp>
#include <godot_cpp/variant/array.hpp>

namespace remake {

namespace {

godot::String str(std::string_view s) {
    return godot::String::utf8(s.data(), int64_t(s.size()));
}

godot::String action_name(core::HuntAction a) {
    switch (a) {
        case core::HuntAction::None: return "";
        case core::HuntAction::Over: return "over";
        case core::HuntAction::NoSuchWild: return "no_such_wild";
        case core::HuntAction::Caught: return "caught";
        case core::HuntAction::TooStrong: return "too_strong";
        case core::HuntAction::Down: return "down";
        case core::HuntAction::NoFight: return "no_fight";
        case core::HuntAction::NoPartner: return "no_partner";
        case core::HuntAction::PartnerDown: return "partner_down";
        case core::HuntAction::NotDown: return "not_down";
        case core::HuntAction::CardFull: return "card_full";
    }
    return "unknown";
}

// The fights' BattleCore tokens, apart from FarmCore's (which count up from 1): a hunt's fight is never the farm's battle.
uint64_t next_fight_token = uint64_t(1) << 48;

}  // namespace

void HuntCore::setup(core::HuntSession session, std::shared_ptr<const core::HuntData> data,
                     std::shared_ptr<const core::SpeciesTable> species,
                     std::shared_ptr<const core::BattleData> battle_data, core::Rules rules, core::Farm farm,
                     uint64_t token, double minutes_per_second, uint32_t capacity, uint64_t capacity_used) {
    session_ = std::move(session);
    data_ = std::move(data);
    species_ = std::move(species);
    battle_data_ = std::move(battle_data);
    rules_ = std::move(rules);
    farm_ = std::move(farm);
    token_ = token;
    minutes_per_second_ = minutes_per_second;
    capacity_ = capacity;
    capacity_used_ = capacity_used;
}

godot::Dictionary HuntCore::snapshot() const {
    godot::Dictionary out;
    if (!session_) return out;
    const core::HuntSession& s = *session_;
    out["gate"] = str(s.gate);
    out["night"] = s.night;
    out["season"] = s.season;
    out["minutes_left"] = s.minutes_left;
    out["minutes_total"] = s.minutes_total;
    out["over"] = s.over();
    out["capacity"] = capacity_;
    out["capacity_used"] = capacity_used_;
    out["card_slots"] = core::kCardSlots;
    out["card_capacity"] = core::kCardCapacity;
    out["card_used"] = s.card_used(*species_);
    godot::Array card, wild;
    for (uint32_t i : s.card) card.push_back(i);
    for (size_t i = 0; i < s.wild.size(); i++) {
        const core::Digimon& d = s.wild[i].record;
        const core::Species* sp = species_->find(d.species);
        godot::Dictionary w;
        w["index"] = int64_t(i);
        w["species"] = str(d.species);
        w["name"] = sp ? str(sp->name) : str(d.species);
        w["sprite_base"] = sp ? str(sp->sprite_base) : godot::String();
        w["stage"] = d.stage;
        w["size"] = sp ? sp->size : 0u;
        w["hp"] = d.hp;
        w["max_hp"] = d.max_hp;
        w["nature"] = d.nature;
        w["caught"] = s.wild[i].caught;
        w["too_strong"] = d.stage > s.max_stage;
        w["down"] = d.hp == 0;
        w["can_fight"] = core::can_fight(d, *species_);
        wild.push_back(w);
    }
    out["card"] = card;
    out["wild"] = wild;
    godot::Dictionary partner;
    partner["index"] = s.partner;
    const bool known = s.partner >= 0 && size_t(s.partner) < farm_.digimon.size();
    const core::Digimon* d = known ? &farm_.digimon[size_t(s.partner)] : nullptr;
    const core::Species* sp = d ? species_->find(d->species) : nullptr;
    partner["species"] = d ? str(d->species) : godot::String();
    partner["name"] = sp ? str(sp->name) : d ? str(d->species) : godot::String();
    partner["sprite_base"] = sp ? str(sp->sprite_base) : godot::String();
    partner["tp"] = s.partner_tp;
    partner["max_tp"] = d ? d->max_tp : 0u;
    partner["down"] = s.partner_down;
    out["partner"] = partner;
    out["fighting"] = fight_token_ != 0;
    return out;
}

void HuntCore::advance(double delta) {
    if (!session_ || session_->over() || fight_token_) return;
    // at most 60 minutes a call, as FarmCore: a stall does not fast-forward the hunt
    if (std::isfinite(delta) && delta > 0.0) pending_ = std::min(pending_ + delta * minutes_per_second_, 60.0);
    const double whole = std::floor(pending_);
    if (whole < 1.0) return;
    pending_ -= whole;
    session_->tick(uint32_t(whole));
}

void HuntCore::tick(int minutes) {
    if (session_ && minutes > 0) session_->tick(uint32_t(minutes));
}

godot::String HuntCore::fight_refusal(int wild) const {
    if (!session_) return "over";
    if (fight_token_) return "busy";
    if (wild < 0) return action_name(core::HuntAction::NoSuchWild);
    return action_name(session_->fight_refusal(uint32_t(wild), farm_, *species_));
}

godot::String HuntCore::scan_refusal(int wild) const {
    if (!session_) return "over";
    if (fight_token_) return "busy";
    if (wild < 0) return action_name(core::HuntAction::NoSuchWild);
    return action_name(session_->scan_refusal(uint32_t(wild), *species_));
}

godot::Dictionary HuntCore::action(int wild) const {
    godot::Dictionary out;
    out["fight"] = fight_refusal(wild);
    out["scan"] = scan_refusal(wild);
    return out;
}

BattleCore* HuntCore::fight(int wild) {
    last_refusal_ = fight_refusal(wild);
    if (!last_refusal_.is_empty()) return nullptr;
    if (!battle_data_ || !battle_data_->loaded()) {
        last_refusal_ = "no_data";
        return nullptr;
    }
    core::HuntAction why = core::HuntAction::None;
    std::optional<core::BattleSetup> setup = session_->fight(uint32_t(wild), farm_, *battle_data_, why);
    if (!setup) {
        last_refusal_ = action_name(why);
        return nullptr;
    }
    std::vector<BattleCore::Label> labels;
    for (const auto& side : setup->sides)
        for (const core::Combatant& c : side) {
            const core::Species* sp = species_->find(species_->resolve(c.species));
            labels.push_back(sp ? BattleCore::Label{sp->name, sp->sprite_base} : BattleCore::Label{c.species, ""});
        }
    BattleCore* battle = memnew(BattleCore);
    std::string error;
    const uint64_t token = next_fight_token++;
    if (!battle->setup(battle_data_, rules_, *setup, "hunt", token, std::move(labels), error)) {
        memdelete(battle);
        last_refusal_ = str(error);
        return nullptr;
    }
    fight_token_ = token;
    fight_wild_ = wild;
    return battle;
}

godot::Dictionary HuntCore::finish_fight(BattleCore* battle) {
    godot::Dictionary out;
    out["refusal"] = "no_fight";
    out["won"] = false;
    out["time_up"] = false;
    out["wild"] = -1;
    out["wild_hp"] = 0;
    out["down"] = false;
    out["partner_down"] = false;
    out["over"] = false;
    if (!session_ || !fight_token_ || !battle || battle->token() != fight_token_) return out;
    const std::optional<core::BattleResult> result = battle->final_result();
    if (!result) {
        out["refusal"] = "not_over";
        return out;
    }
    const std::vector<core::FighterView> view = battle->fighter_views();
    const uint32_t wild_hp = view.size() > 1 ? uint32_t(std::max(view[1].hp, 0)) : 0u;
    session_->end_fight(uint32_t(fight_wild_), *result, wild_hp);
    out["refusal"] = "";
    out["won"] = result->player_won;
    out["time_up"] = result->time_up;
    out["wild"] = fight_wild_;
    out["wild_hp"] = session_->wild[size_t(fight_wild_)].record.hp;
    out["down"] = session_->wild[size_t(fight_wild_)].record.hp == 0;
    out["partner_down"] = session_->partner_down;
    out["over"] = session_->over();  // the fight's minutes ended the hunt: nothing left to scan
    fight_token_ = 0;
    fight_wild_ = -1;
    return out;
}

godot::String HuntCore::scan(int wild) {
    const godot::String refusal = scan_refusal(wild);
    if (!refusal.is_empty()) return refusal;
    return action_name(session_->scan(uint32_t(wild), *species_));
}

void HuntCore::_bind_methods() {
    using godot::ClassDB;
    using godot::D_METHOD;
    ClassDB::bind_method(D_METHOD("snapshot"), &HuntCore::snapshot);
    ClassDB::bind_method(D_METHOD("advance", "delta"), &HuntCore::advance);
    ClassDB::bind_method(D_METHOD("tick", "minutes"), &HuntCore::tick);
    ClassDB::bind_method(D_METHOD("fight", "wild"), &HuntCore::fight);
    ClassDB::bind_method(D_METHOD("finish_fight", "battle"), &HuntCore::finish_fight);
    ClassDB::bind_method(D_METHOD("scan", "wild"), &HuntCore::scan);
    ClassDB::bind_method(D_METHOD("action", "wild"), &HuntCore::action);
    ClassDB::bind_method(D_METHOD("last_refusal"), &HuntCore::last_refusal);
    ClassDB::bind_method(D_METHOD("is_over"), &HuntCore::is_over);
}

}  // namespace remake
