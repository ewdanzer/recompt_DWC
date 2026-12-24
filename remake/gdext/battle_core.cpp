#include "battle_core.hpp"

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

godot::String strategy_name(core::Strategy s) {
    switch (s) {
        case core::Strategy::Normal: return "normal";
        case core::Strategy::Special: return "special";
        case core::Strategy::Support: return "support";
    }
    return "normal";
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

}  // namespace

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
    return true;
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
    for (uint32_t k = 0; k < ticks && !battle_->over(); k++) emit(battle_->tick());
    if (battle_->over() && !told_over_) {
        told_over_ = true;
        pending_ = 0.0;
        emit_signal("battle_over", result());
    }
}

void BattleCore::emit(const std::vector<core::BattleEvent>& events) {
    for (const core::BattleEvent& e : events) {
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
        emit_signal("battle_event", d);
    }
}

godot::Dictionary BattleCore::snapshot() const {
    godot::Dictionary out;
    if (!battle_) return out;
    out["ticks"] = battle_->ticks();
    out["seconds_left"] = battle_->seconds_left();
    out["over"] = battle_->over();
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
    ADD_PROPERTY(PropertyInfo(Variant::INT, "speed"), "set_speed", "get_speed");
    ADD_SIGNAL(godot::MethodInfo("battle_event", PropertyInfo(Variant::DICTIONARY, "event")));
    ADD_SIGNAL(godot::MethodInfo("battle_over", PropertyInfo(Variant::DICTIONARY, "result")));
}

}  // namespace remake
