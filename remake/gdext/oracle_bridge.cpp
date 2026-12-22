#include "oracle_bridge.hpp"

#include <algorithm>
#include <cstdlib>
#include <filesystem>

#include <godot_cpp/classes/project_settings.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/array.hpp>

namespace remake {

namespace {

std::filesystem::path repository() {
    // The Godot project is remake/game: the repository is two folders up.
    const godot::String project = godot::ProjectSettings::get_singleton()->globalize_path("res://");
    return std::filesystem::weakly_canonical(std::filesystem::path(project.utf8().get_data()) / ".." / "..");
}

std::filesystem::path pick(const godot::String& property, const char* variable, const char* fallback) {
    if (!property.is_empty()) return property.utf8().get_data();
    if (const char* value = std::getenv(variable); value && *value) return value;
    return repository() / fallback;
}

godot::Dictionary to_dictionary(const oracle::DigimonState& d) {
    godot::Dictionary out;
    out["species"] = d.species;
    out["stage"] = d.stage;
    out["satiety"] = d.satiety;
    out["hp"] = d.hp;
    out["tp"] = d.tp;
    out["max_hp"] = d.max_hp;
    out["max_tp"] = d.max_tp;
    out["attack"] = d.attack;
    out["defense"] = d.defense;
    out["wisdom"] = d.wisdom;
    out["speed"] = d.speed;
    out["injured"] = d.injured;
    out["sick"] = d.sick;
    out["near_death"] = d.near_death;
    out["name"] = godot::String(d.name.c_str());
    out["sprite_base"] = godot::String(d.sprite_base.c_str());
    return out;
}

}  // namespace

OracleBridge::OracleBridge() = default;

OracleBridge::~OracleBridge() {
    client_.stop();
}

void OracleBridge::set_speed(int speed) {
    speed_ = std::clamp(speed, 1, 16);
    client_.set_speed(speed_);
}

bool OracleBridge::start() {
    oracle::OracleConfig config;
    config.dwc_native = pick(dwc_native_path_, "DWC_NATIVE", "build/dev/dwc-native");
    config.rom = pick(rom_path_, "DWC_ROM", "rom/YDIE.nds");
    config.save = pick(save_path_, "DWC_SLICE_SAVE", "build/dev/remake/slice.sav");
    config.input_script = pick(input_script_, "DWC_INPUT_SCRIPT", "tests/scenarios/continue_to_base.txt");
    config.speed = speed_;
    std::string error;
    emitted_frame_ = UINT64_MAX;
    if (!client_.start(config, error)) {
        error_ = error.c_str();
        return false;
    }
    error_ = "";
    return true;
}

void OracleBridge::stop() {
    client_.stop();
}

godot::Dictionary OracleBridge::snapshot() const {
    godot::Dictionary out;
    const std::optional<oracle::FarmSnapshot> s = client_.latest();
    if (!s) return out;
    out["frame"] = int64_t(s->frame);
    out["scene"] = s->scene;
    out["minutes"] = s->minutes;
    out["minute_of_day"] = s->minutes % 1440;
    out["year"] = s->year;
    out["money"] = s->money;
    out["days"] = s->days;
    godot::Array digimon;
    for (const oracle::DigimonState& d : s->digimon) digimon.push_back(to_dictionary(d));
    out["digimon"] = digimon;
    return out;
}

godot::String OracleBridge::last_error() const {
    if (!error_.is_empty()) return error_;
    return client_.error().c_str();
}

void OracleBridge::_process(double) {
    const std::optional<oracle::FarmSnapshot> s = client_.latest();
    if (s && s->frame != emitted_frame_) {
        emitted_frame_ = s->frame;
        emit_signal("snapshot_updated", snapshot());
    }
}

void OracleBridge::_exit_tree() {
    client_.stop();
}

void OracleBridge::_bind_methods() {
    using godot::ClassDB;
    using godot::D_METHOD;
    using godot::PropertyInfo;
    using godot::Variant;
    ClassDB::bind_method(D_METHOD("set_dwc_native_path", "path"), &OracleBridge::set_dwc_native_path);
    ClassDB::bind_method(D_METHOD("get_dwc_native_path"), &OracleBridge::get_dwc_native_path);
    ClassDB::bind_method(D_METHOD("set_rom_path", "path"), &OracleBridge::set_rom_path);
    ClassDB::bind_method(D_METHOD("get_rom_path"), &OracleBridge::get_rom_path);
    ClassDB::bind_method(D_METHOD("set_save_path", "path"), &OracleBridge::set_save_path);
    ClassDB::bind_method(D_METHOD("get_save_path"), &OracleBridge::get_save_path);
    ClassDB::bind_method(D_METHOD("set_input_script", "path"), &OracleBridge::set_input_script);
    ClassDB::bind_method(D_METHOD("get_input_script"), &OracleBridge::get_input_script);
    ClassDB::bind_method(D_METHOD("set_speed", "speed"), &OracleBridge::set_speed);
    ClassDB::bind_method(D_METHOD("get_speed"), &OracleBridge::get_speed);
    ClassDB::bind_method(D_METHOD("start"), &OracleBridge::start);
    ClassDB::bind_method(D_METHOD("stop"), &OracleBridge::stop);
    ClassDB::bind_method(D_METHOD("snapshot"), &OracleBridge::snapshot);
    ClassDB::bind_method(D_METHOD("last_error"), &OracleBridge::last_error);
    ADD_PROPERTY(PropertyInfo(Variant::STRING, "dwc_native_path"), "set_dwc_native_path", "get_dwc_native_path");
    ADD_PROPERTY(PropertyInfo(Variant::STRING, "rom_path"), "set_rom_path", "get_rom_path");
    ADD_PROPERTY(PropertyInfo(Variant::STRING, "save_path"), "set_save_path", "get_save_path");
    ADD_PROPERTY(PropertyInfo(Variant::STRING, "input_script"), "set_input_script", "get_input_script");
    ADD_PROPERTY(PropertyInfo(Variant::INT, "speed", godot::PROPERTY_HINT_RANGE, "1,16"), "set_speed", "get_speed");
    ADD_SIGNAL(godot::MethodInfo("snapshot_updated", PropertyInfo(Variant::DICTIONARY, "snapshot")));
}

}  // namespace remake
