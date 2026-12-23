#include "farm_core.hpp"

#include <algorithm>
#include <cmath>

#include <godot_cpp/classes/file_access.hpp>
#include <godot_cpp/classes/json.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/array.hpp>

namespace remake {

namespace {

constexpr double kMaxMinutesPerFrame = 60.0;

godot::String refusal_name(core::Refusal r) {
    switch (r) {
        case core::Refusal::None: return "";
        case core::Refusal::NoSuchDigimon: return "no_such_digimon";
        case core::Refusal::NoFood: return "no_food";
        case core::Refusal::Full: return "full";
        case core::Refusal::NothingToClean: return "nothing_to_clean";
    }
    return "unknown";
}

godot::String event_name(core::EventKind k) {
    switch (k) {
        case core::EventKind::DayStarted: return "day_started";
        case core::EventKind::Hungry: return "hungry";
        case core::EventKind::Soiled: return "soiled";
        case core::EventKind::Ate: return "ate";
        case core::EventKind::Cleaned: return "cleaned";
    }
    return "unknown";
}

}  // namespace

void FarmCore::set_species_json(const godot::String& path) {
    species_json_ = path;
    species_.clear();
    if (path.is_empty() || !godot::FileAccess::file_exists(path)) return;
    const godot::Variant parsed = godot::JSON::parse_string(godot::FileAccess::get_file_as_string(path));
    if (parsed.get_type() != godot::Variant::ARRAY) return;
    const godot::Array list = parsed;
    for (int64_t i = 0; i < list.size(); i++) {
        if (list[i].get_type() != godot::Variant::DICTIONARY) continue;
        const godot::Dictionary e = list[i];
        species_[uint32_t(int64_t(e.get("index", -1)))] = {godot::String(e.get("name", "")),
                                                           godot::String(e.get("sprite_base", ""))};
    }
}

void FarmCore::start_new() {
    farm_ = core::Farm::slice();
    pending_ = 0.0;
    started_ = true;
}

godot::Dictionary FarmCore::snapshot() const {
    godot::Dictionary out;
    if (!started_) return out;
    out["frame"] = -1;
    out["scene"] = 3;  // the base
    out["minutes"] = farm_.clock.minutes;
    out["minute_of_day"] = core::minute_of_day(farm_.clock);
    out["year"] = farm_.clock.year;
    out["days"] = farm_.clock.days;
    out["money"] = farm_.money;
    godot::Dictionary stock;
    stock["food"] = farm_.stock.food;
    stock["protein"] = farm_.stock.protein;
    stock["bandages"] = farm_.stock.bandages;
    stock["medicine"] = farm_.stock.medicine;
    out["stock"] = stock;
    godot::Array list;
    for (size_t i = 0; i < farm_.digimon.size(); i++) {
        const core::Digimon& d = farm_.digimon[i];
        godot::Dictionary e;
        e["species"] = d.species;
        e["stage"] = d.stage;
        e["satiety"] = d.satiety;
        e["max_satiety"] = d.max_satiety;
        e["food_on_floor"] = d.food_on_floor;
        e["eating"] = d.eating;
        e["waste"] = int64_t(std::count_if(farm_.waste.begin(), farm_.waste.end(),
                                           [&](const core::Waste& w) { return w.digimon == int32_t(i); }));
        e["hp"] = d.hp;
        e["tp"] = d.tp;
        e["max_hp"] = d.max_hp;
        e["max_tp"] = d.max_tp;
        e["attack"] = d.attack;
        e["defense"] = d.defense;
        e["wisdom"] = d.wisdom;
        e["speed"] = d.speed;
        e["injured"] = d.injured;
        e["sick"] = d.sick;
        e["near_death"] = d.near_death;
        const auto known = species_.find(d.species);
        e["name"] = known == species_.end() ? godot::String() : known->second.first;
        e["sprite_base"] = known == species_.end() ? godot::String() : known->second.second;
        list.push_back(e);
    }
    out["digimon"] = list;
    return out;
}

godot::String FarmCore::feed(int digimon) {
    if (!started_ || digimon < 0) return refusal_name(core::Refusal::NoSuchDigimon);
    const core::CommandResult r = farm_.feed(uint32_t(digimon));
    emit_events(r.events);
    if (r.refusal == core::Refusal::None) emit_signal("snapshot_updated", snapshot());
    return refusal_name(r.refusal);
}

godot::String FarmCore::clean(int digimon) {
    if (!started_ || digimon < 0) return refusal_name(core::Refusal::NoSuchDigimon);
    const core::CommandResult r = farm_.clean(uint32_t(digimon));
    emit_events(r.events);
    if (r.refusal == core::Refusal::None) emit_signal("snapshot_updated", snapshot());
    return refusal_name(r.refusal);
}

void FarmCore::advance(double delta) {
    if (!started_ || paused_) return;
    // A frame plays at most kMaxMinutesPerFrame; what a long frame (a stall, the computer asleep) brings past that is
    // dropped, so the farm never fast-forwards to catch up.
    if (std::isfinite(delta) && delta > 0.0) pending_ = std::min(pending_ + delta * minutes_per_second_, kMaxMinutesPerFrame);
    const double whole = std::floor(pending_);
    if (whole < 1.0) return;
    pending_ -= whole;
    emit_events(farm_.step(uint32_t(whole)));
    emit_signal("snapshot_updated", snapshot());
}

void FarmCore::_process(double delta) {
    advance(delta);
}

void FarmCore::emit_events(const std::vector<core::Event>& events) {
    for (const core::Event& e : events) emit_signal("event", event_name(e.kind), e.digimon);
}

void FarmCore::_bind_methods() {
    using godot::ClassDB;
    using godot::D_METHOD;
    using godot::PropertyInfo;
    using godot::Variant;
    ClassDB::bind_method(D_METHOD("set_species_json", "path"), &FarmCore::set_species_json);
    ClassDB::bind_method(D_METHOD("get_species_json"), &FarmCore::get_species_json);
    ClassDB::bind_method(D_METHOD("set_minutes_per_second", "value"), &FarmCore::set_minutes_per_second);
    ClassDB::bind_method(D_METHOD("get_minutes_per_second"), &FarmCore::get_minutes_per_second);
    ClassDB::bind_method(D_METHOD("set_paused", "value"), &FarmCore::set_paused);
    ClassDB::bind_method(D_METHOD("get_paused"), &FarmCore::get_paused);
    ClassDB::bind_method(D_METHOD("start_new"), &FarmCore::start_new);
    ClassDB::bind_method(D_METHOD("snapshot"), &FarmCore::snapshot);
    ClassDB::bind_method(D_METHOD("feed", "digimon"), &FarmCore::feed);
    ClassDB::bind_method(D_METHOD("clean", "digimon"), &FarmCore::clean);
    ClassDB::bind_method(D_METHOD("advance", "delta"), &FarmCore::advance);
    ADD_PROPERTY(PropertyInfo(Variant::STRING, "species_json"), "set_species_json", "get_species_json");
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "minutes_per_second"), "set_minutes_per_second", "get_minutes_per_second");
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "paused"), "set_paused", "get_paused");
    ADD_SIGNAL(godot::MethodInfo("snapshot_updated", PropertyInfo(Variant::DICTIONARY, "snapshot")));
    ADD_SIGNAL(godot::MethodInfo("event", PropertyInfo(Variant::STRING, "kind"), PropertyInfo(Variant::INT, "digimon")));
}

}  // namespace remake
