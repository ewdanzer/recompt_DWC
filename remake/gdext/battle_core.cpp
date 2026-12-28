#include "battle_core.hpp"

#include "practice.hpp"

#include <algorithm>
#include <cmath>

#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/array.hpp>

namespace remake {

namespace {

constexpr double kTicksPerSecond = double(core::kTicksPerSecond);

godot::String str(std::string_view s) {
    return godot::String::utf8(s.data(), int64_t(s.size()));
}

godot::String anim_name(core::Anim a) {
    switch (a) {
        case core::Anim::Idle: return "idle";
        case core::Anim::Walk: return "walk";
        case core::Anim::Attack: return "attack";
        case core::Anim::Special: return "special";
        case core::Anim::Hurt: return "hurt";
        case core::Anim::Down: return "down";
        case core::Anim::Win: return "win";
    }
    return "idle";
}

godot::String kind_name(core::BattleEventKind k) {
    switch (k) {
        case core::BattleEventKind::Hit: return "hit";
        case core::BattleEventKind::NoDamage: return "no_damage";
        case core::BattleEventKind::Support: return "support";
        case core::BattleEventKind::Status: return "status";
        case core::BattleEventKind::Fell: return "fell";
        case core::BattleEventKind::TimeUp: return "time_up";
        case core::BattleEventKind::End: return "end";
        case core::BattleEventKind::Order: return "order";
    }
    return "unknown";
}

// The move's element as the battle layer writes it (remake/core/battle_data.cpp, kElementIds).
godot::String element_name(core::Element e) {
    switch (e) {
        case core::Element::None: return "none";
        case core::Element::Heat: return "heat";
        case core::Element::Cold: return "cold";
        case core::Element::Light: return "light";
        case core::Element::Darkness: return "darkness";
        case core::Element::Thunder: return "thunder";
    }
    return "none";
}

double arena(int32_t fx) {
    return double(fx) / 4096.0;  // fx32: one arena unit is 4096
}

std::optional<core::OrderKind> kind_of(const godot::String& kind) {
    const godot::CharString s = kind.utf8();
    return core::order_kind(std::string_view(s.get_data(), size_t(s.length())));
}

}  // namespace

godot::String strategy_name(core::Strategy s) {
    switch (s) {
        case core::Strategy::Normal: return "normal";
        case core::Strategy::Special: return "special";
        case core::Strategy::Support: return "support";
    }
    return "normal";
}

bool BattleCore::setup(std::shared_ptr<const core::BattleData> data, const core::Rules& rules,
                       const core::BattleSetup& setup, std::string offer, uint64_t token, std::vector<Label> labels,
                       std::string& error) {
    if (!data) {
        error = "no battle data";
        return false;
    }
    std::optional<core::Battle> b = core::Battle::start(setup, *data, rules, error);
    if (!b) return false;
    data_ = std::move(data);
    battle_ = std::move(b);
    setup_ = setup;
    offer_ = std::move(offer);
    token_ = token;
    labels_ = std::move(labels);
    pending_ = 0.0;
    told_over_ = false;
    replay_ = false;
    replay_start_.reset();
    length_ = 0;
    return true;
}

void BattleCore::make_replay(std::vector<core::Order> orders) {
    if (!battle_) return;
    battle_->schedule(std::move(orders));
    replay_ = true;
    replay_start_ = battle_;
    core::Battle whole = *battle_;
    whole.run_to_end();
    length_ = whole.ticks();
}

godot::Array BattleCore::seek(int tick) {
    godot::Array past;
    if (!replay_start_ || length_ == 0) return past;
    battle_ = replay_start_;  // a battle plays the same from its start: there is no way back but that
    pending_ = 0.0;
    told_over_ = false;
    const uint32_t to = std::min(uint32_t(std::max(tick, 0)), length_ - 1);
    while (battle_->ticks() < to)
        for (const core::BattleEvent& e : battle_->tick()) past.push_back(told(e));
    return past;
}

godot::String BattleCore::order_refusal(const godot::String& kind, int fighter, int target) const {
    const std::optional<core::OrderKind> k = kind_of(kind);
    if (!k) return "kind";  // not one of the four orders (the empty name too)
    if (replay_) return "replay";
    if (!battle_) return "over";
    if (fighter < 0) return "fighter";
    return str(battle_->refusal(*k, uint32_t(fighter), target));
}

godot::Dictionary BattleCore::order(const godot::String& kind, int fighter, int target) {
    godot::Dictionary out;
    const std::optional<core::OrderKind> k = kind_of(kind);
    out["accepted"] = false;
    out["obeyed"] = false;
    out["cost"] = k ? int(core::Battle::cost(*k)) : 0;
    out["recipients"] = godot::Array();
    out["refusal"] = order_refusal(kind, fighter, target);
    if (!k || out["refusal"] != godot::String()) return out;
    const core::OrderAnswer a = battle_->order(*k, uint32_t(fighter), target);
    out["accepted"] = a.accepted;
    out["obeyed"] = a.obeyed;
    out["refusal"] = str(a.refusal);
    godot::Array recipients;
    for (const auto& [to, obeyed] : a.recipients) {
        godot::Dictionary r;
        r["fighter"] = int(to);
        r["obeyed"] = obeyed;
        recipients.push_back(r);
    }
    out["recipients"] = recipients;
    return out;
}

godot::Dictionary BattleCore::costs() const {
    godot::Dictionary out;
    for (const core::OrderKind k :
         {core::OrderKind::Focus, core::OrderKind::Strong, core::OrderKind::Retreat, core::OrderKind::Cheer})
        out[godot::String(core::order_name(k))] = int(core::Battle::cost(k));
    return out;
}

void BattleCore::set_speed(int speed) {
    if (speed == 1 || speed == 2 || speed == 4) speed_ = speed;
}

void BattleCore::advance(double delta) {
    if (!battle_ || battle_->over()) return;
    const double cap = kTicksPerSecond * speed_;
    if (std::isfinite(delta) && delta > 0.0) pending_ = std::min(pending_ + delta * kTicksPerSecond * speed_, cap);
    const double whole = std::floor(pending_);
    if (whole < 1.0) return;
    pending_ -= whole;
    play(uint32_t(whole));
}

void BattleCore::skip() {
    if (!battle_) return;
    play(core::kBattleTicks + 1);  // the battle ends by then: time is up at 7 200
}

void BattleCore::play(uint32_t ticks) {
    for (uint32_t k = 0; k < ticks && !battle_->over(); k++)
        for (const core::BattleEvent& e : battle_->tick()) emit_signal("battle_event", told(e));
    if (battle_->over() && !told_over_) {
        told_over_ = true;
        pending_ = 0.0;
        emit_signal("battle_over", result());
    }
}

godot::Dictionary BattleCore::told(const core::BattleEvent& e) const {
    godot::Dictionary d;
    d["kind"] = kind_name(e.kind);
    d["tick"] = e.tick;
    d["actor"] = e.actor;
    d["target"] = e.target;
    d["move"] = str(e.move);
    const core::Move* m = e.move.empty() ? nullptr : data_->move(e.move);
    d["move_name"] = m ? str(m->name) : godot::String();
    d["element"] = element_name(m ? m->element : core::Element::None);
    d["amount"] = e.amount;
    d["critical"] = e.critical;
    if (e.kind == core::BattleEventKind::Order) {
        d["order"] = str(e.move);
        d["obeyed"] = e.amount != 0;
    }
    return d;
}

godot::Dictionary BattleCore::snapshot() const {
    godot::Dictionary out;
    if (!battle_) return out;
    out["ticks"] = battle_->ticks();
    out["seconds_left"] = battle_->seconds_left();
    out["over"] = battle_->over();
    out["meter"] = battle_->meter();
    out["field"] = battle_->field();
    godot::Array fighters;
    const std::vector<core::FighterView> view = battle_->view();
    for (size_t i = 0; i < view.size(); i++) {
        const core::FighterView& v = view[i];
        godot::Dictionary f;
        f["side"] = v.side;
        f["slot"] = v.slot;
        f["species"] = str(v.species);
        f["name"] = i < labels_.size() ? str(labels_[i].name) : godot::String();
        f["sprite_base"] = i < labels_.size() ? str(labels_[i].sprite_base) : godot::String();
        f["x"] = arena(v.x);
        f["y"] = arena(v.y);
        f["hp"] = v.hp;
        f["tp"] = v.tp;
        f["max_hp"] = v.max_hp;
        f["max_tp"] = v.max_tp;
        f["anim"] = anim_name(v.anim);
        f["down"] = v.down;
        f["status"] = v.status;
        f["buff"] = v.buff;
        f["strategy"] = strategy_name(v.strategy);
        f["order"] = v.order < 0 ? godot::String() : godot::String(core::order_name(core::OrderKind(v.order)));
        f["focus"] = v.focus;
        f["order_ticks"] = v.order_ticks;
        f["move"] = str(v.move);
        fighters.push_back(f);
    }
    out["fighters"] = fighters;
    return out;
}

std::optional<core::BattleResult> BattleCore::final_result() const {
    if (!battle_ || !battle_->over()) return std::nullopt;
    return battle_->result();
}

godot::Dictionary BattleCore::result() const {
    godot::Dictionary out;
    const std::optional<core::BattleResult> r = final_result();
    if (!r) return out;
    out["won"] = r->player_won;
    out["time_up"] = r->time_up;
    out["ticks"] = r->ticks;
    godot::Array fighters;
    for (const core::FighterEnd& p : r->player) {
        godot::Dictionary f;
        f["digimon"] = p.digimon;
        f["hp"] = p.hp;
        f["tp"] = p.tp;
        f["fell"] = p.fell;
        fighters.push_back(f);
    }
    out["fighters"] = fighters;
    return out;
}

void BattleCore::_process(double delta) {
    advance(delta);
}

bool BattleCore::is_practice() const {
    return offer_ == core::kPracticeOffer;
}

void BattleCore::_bind_methods() {
    using godot::ClassDB;
    using godot::D_METHOD;
    using godot::PropertyInfo;
    using godot::Variant;
    ClassDB::bind_method(D_METHOD("set_speed", "speed"), &BattleCore::set_speed);
    ClassDB::bind_method(D_METHOD("get_speed"), &BattleCore::get_speed);
    ClassDB::bind_method(D_METHOD("advance", "delta"), &BattleCore::advance);
    ClassDB::bind_method(D_METHOD("skip"), &BattleCore::skip);
    ClassDB::bind_method(D_METHOD("is_over"), &BattleCore::is_over);
    ClassDB::bind_method(D_METHOD("snapshot"), &BattleCore::snapshot);
    ClassDB::bind_method(D_METHOD("result"), &BattleCore::result);
    ClassDB::bind_method(D_METHOD("order", "kind", "fighter", "target"), &BattleCore::order);
    ClassDB::bind_method(D_METHOD("order_refusal", "kind", "fighter", "target"), &BattleCore::order_refusal);
    ClassDB::bind_method(D_METHOD("meter"), &BattleCore::meter);
    ClassDB::bind_method(D_METHOD("costs"), &BattleCore::costs);
    ClassDB::bind_method(D_METHOD("is_replay"), &BattleCore::is_replay);
    ClassDB::bind_method(D_METHOD("is_practice"), &BattleCore::is_practice);
    ClassDB::bind_method(D_METHOD("length"), &BattleCore::length);
    ClassDB::bind_method(D_METHOD("seek", "tick"), &BattleCore::seek);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "speed"), "set_speed", "get_speed");
    ADD_SIGNAL(godot::MethodInfo("battle_event", PropertyInfo(Variant::DICTIONARY, "event")));
    ADD_SIGNAL(godot::MethodInfo("battle_over", PropertyInfo(Variant::DICTIONARY, "result")));
}

}  // namespace remake
