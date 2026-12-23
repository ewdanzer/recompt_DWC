#include "farm_core.hpp"

#include <algorithm>
#include <cmath>

#include <godot_cpp/classes/dir_access.hpp>
#include <godot_cpp/classes/file_access.hpp>
#include <godot_cpp/classes/time.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/array.hpp>

namespace remake {

namespace {

constexpr double kMaxMinutesPerFrame = 60.0;
constexpr uint64_t kMaxSaveBytes = 4u << 20;  // a save over 4 MiB is broken and never read

std::string utf8(const godot::String& s) {
    return s.utf8().get_data();
}

godot::String outcome_name(core::LoadOutcome o) {
    switch (o) {
        case core::LoadOutcome::NewGame: return "new_game";
        case core::LoadOutcome::Loaded: return "loaded";
        case core::LoadOutcome::LoadedEdited: return "loaded_edited";
        case core::LoadOutcome::Migrated: return "migrated";
        case core::LoadOutcome::RestoredBackup: return "restored_backup";
        case core::LoadOutcome::BothBroken: return "both_broken";
    }
    return "unknown";
}

// A save file's bytes: nullopt when there is none; "" (broken) when it is over kMaxSaveBytes, with `too_big` set.
std::optional<std::string> read_save_file(const godot::String& path, bool& too_big) {
    too_big = false;
    if (!godot::FileAccess::file_exists(path)) return std::nullopt;
    const godot::Ref<godot::FileAccess> f = godot::FileAccess::open(path, godot::FileAccess::READ);
    if (f.is_null()) return std::string();
    if (f->get_length() > kMaxSaveBytes) {
        too_big = true;
        return std::string();
    }
    const godot::PackedByteArray bytes = f->get_buffer(int64_t(f->get_length()));
    return std::string(reinterpret_cast<const char*>(bytes.ptr()), size_t(bytes.size()));
}

// Moves `from` to `to`, putting aside whatever `to` was (rename does not replace a file everywhere).
godot::Error replace_file(const godot::String& from, const godot::String& to) {
    if (godot::FileAccess::file_exists(to)) godot::DirAccess::remove_absolute(to);
    return godot::DirAccess::rename_absolute(from, to);
}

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

// The base layer (remake-extract's data/species.json). Missing or refused, the base layer is empty: the farm still
// runs, its Digimon of unknown species, and last_error_ says why.
void FarmCore::set_species_json(const godot::String& path) {
    species_json_ = path;
    std::string text, error;
    if (!path.is_empty() && godot::FileAccess::file_exists(path))
        text = godot::FileAccess::get_file_as_string(path).utf8().get_data();
    else if (!path.is_empty())
        error = "no species layer at " + std::string(path.utf8().get_data());
    table_ = core::SpeciesTable::load(text, error);
    if (!table_) {
        last_error_ = godot::String::utf8(error.c_str());
        table_ = core::SpeciesTable::load("", error);
    } else if (!error.empty()) {
        last_error_ = godot::String::utf8(error.c_str());
    }
}

const core::SpeciesTable& FarmCore::table() {
    if (!table_) {
        std::string error;
        table_ = core::SpeciesTable::load("", error);
    }
    return *table_;
}

void FarmCore::start_new() {
    std::string error;
    std::optional<core::Farm> f = core::new_game(table(), error);
    if (!f) last_error_ = godot::String::utf8(error.c_str());
    farm_ = f ? *f : core::Farm{};
    pending_ = 0.0;
    started_ = true;
}

core::LoadPlan FarmCore::plan(const godot::String& save_dir) {
    bool main_big = false, backup_big = false;
    const std::optional<std::string> main = read_save_file(save_dir.path_join("farm.json"), main_big);
    const std::optional<std::string> backup = read_save_file(save_dir.path_join("farm.bak.json"), backup_big);
    std::optional<std::string_view> m, b;
    if (main) m = *main;
    if (backup) b = *backup;
    core::LoadPlan p = core::plan_load(m, b, table());
    if (main_big && p.keep_main) p.error = "farm.json is over 4 MiB; " + p.error;
    if (backup_big && p.keep_backup) p.error = "farm.bak.json is over 4 MiB; " + p.error;
    return p;
}

void FarmCore::set_aside(const godot::String& from) {
    for (int n = 1;; n++) {
        const godot::String to = from.get_base_dir().path_join("farm.broken-" + godot::String::num_int64(n) + ".json");
        if (godot::FileAccess::file_exists(to) || godot::DirAccess::dir_exists_absolute(to)) continue;
        if (godot::DirAccess::rename_absolute(from, to) != godot::OK)
            last_error_ = "could not set aside " + from + " as " + to;
        return;
    }
}

godot::Dictionary FarmCore::summary(const core::LoadPlan& p) const {
    godot::Dictionary out;
    out["outcome"] = outcome_name(p.outcome);
    out["saved_at"] = godot::String::utf8(p.saved_at.c_str());
    out["day"] = int64_t(p.farm.clock.minutes / 1440 + 1);  // FarmDirector.day_index + 1
    out["minute_of_day"] = int64_t(core::minute_of_day(p.farm.clock));
    return out;
}

godot::Dictionary FarmCore::start(const godot::String& save_dir) {
    const core::LoadPlan p = plan(save_dir);
    if (!p.error.empty()) last_error_ = godot::String::utf8(p.error.c_str());
    // The copies come before anything may write: a broken or newer save is moved aside (so the next save does not
    // push it over a good backup), and a migrated one is copied once as it was.
    if (p.keep_main) set_aside(save_dir.path_join("farm.json"));
    if (p.keep_backup) set_aside(save_dir.path_join("farm.bak.json"));
    if (p.copy_before_migration) {
        const godot::String copy =
            save_dir.path_join("farm.v" + godot::String::num_int64(*p.copy_before_migration) + ".json");
        if (!godot::FileAccess::file_exists(copy)) godot::DirAccess::copy_absolute(save_dir.path_join("farm.json"), copy);
    }
    farm_ = p.farm;
    pending_ = 0.0;
    started_ = true;
    save_dir_ = save_dir;
    return summary(p);
}

godot::Dictionary FarmCore::peek(const godot::String& save_dir) {
    const core::LoadPlan p = plan(save_dir);
    if (p.outcome == core::LoadOutcome::NewGame) {
        godot::Dictionary out;
        out["outcome"] = outcome_name(p.outcome);
        return out;
    }
    return summary(p);
}

bool FarmCore::fail(const std::string& error) {
    last_error_ = godot::String::utf8(error.c_str());
    emit_signal("save_failed", last_error_);
    return false;
}

bool FarmCore::save() {
    if (!started_ || save_dir_.is_empty()) return false;
    godot::DirAccess::make_dir_recursive_absolute(save_dir_);  // a failure shows when the .tmp is written
    const godot::String saved_at = godot::Time::get_singleton()->get_datetime_string_from_system();
    const std::string text = core::write_save(farm_, table().data_version(), utf8(saved_at));
    const godot::String main = save_dir_.path_join("farm.json");
    const godot::String tmp = save_dir_.path_join("farm.json.tmp");
    {
        const godot::Ref<godot::FileAccess> f = godot::FileAccess::open(tmp, godot::FileAccess::WRITE);
        if (f.is_null()) return fail("could not write " + utf8(tmp));
        godot::PackedByteArray bytes;
        bytes.resize(int64_t(text.size()));
        std::copy(text.begin(), text.end(), bytes.ptrw());
        if (!f->store_buffer(bytes) || f->get_error() != godot::OK) return fail("could not write " + utf8(tmp));
    }  // closed here
    if (godot::FileAccess::file_exists(main) && replace_file(main, save_dir_.path_join("farm.bak.json")) != godot::OK)
        return fail("could not make " + utf8(main) + " the backup");
    if (godot::DirAccess::rename_absolute(tmp, main) != godot::OK) return fail("could not rename " + utf8(tmp));
    return true;
}

void FarmCore::start_new_game(const godot::String& save_dir) {
    const godot::String main = save_dir.path_join("farm.json");
    if (godot::FileAccess::file_exists(main) && replace_file(main, save_dir.path_join("farm.bak.json")) != godot::OK)
        last_error_ = "could not make " + main + " the backup";
    start_new();
    save_dir_ = save_dir;
    save();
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
        e["species"] = godot::String::utf8(d.species.c_str());
        e["stage"] = d.stage;
        e["satiety"] = d.satiety;
        e["max_satiety"] = d.care.max_satiety;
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
        e["unknown"] = d.unknown_species;
        const core::Species* known = table_ ? table_->find(d.species) : nullptr;
        e["name"] = known ? godot::String::utf8(known->name.c_str()) : godot::String();
        e["sprite_base"] = known ? godot::String::utf8(known->sprite_base.c_str()) : godot::String();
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
    const std::vector<core::Event> events = farm_.step(uint32_t(whole));
    emit_events(events);
    // The autosave: once a day, at its start.
    if (std::any_of(events.begin(), events.end(), [](const core::Event& e) { return e.kind == core::EventKind::DayStarted; }))
        save();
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
    ClassDB::bind_method(D_METHOD("start", "save_dir"), &FarmCore::start);
    ClassDB::bind_method(D_METHOD("peek", "save_dir"), &FarmCore::peek);
    ClassDB::bind_method(D_METHOD("save"), &FarmCore::save);
    ClassDB::bind_method(D_METHOD("start_new_game", "save_dir"), &FarmCore::start_new_game);
    ClassDB::bind_method(D_METHOD("last_error"), &FarmCore::last_error);
    ClassDB::bind_method(D_METHOD("snapshot"), &FarmCore::snapshot);
    ClassDB::bind_method(D_METHOD("feed", "digimon"), &FarmCore::feed);
    ClassDB::bind_method(D_METHOD("clean", "digimon"), &FarmCore::clean);
    ClassDB::bind_method(D_METHOD("advance", "delta"), &FarmCore::advance);
    ADD_PROPERTY(PropertyInfo(Variant::STRING, "species_json"), "set_species_json", "get_species_json");
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "minutes_per_second"), "set_minutes_per_second", "get_minutes_per_second");
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "paused"), "set_paused", "get_paused");
    ADD_SIGNAL(godot::MethodInfo("snapshot_updated", PropertyInfo(Variant::DICTIONARY, "snapshot")));
    ADD_SIGNAL(godot::MethodInfo("event", PropertyInfo(Variant::STRING, "kind"), PropertyInfo(Variant::INT, "digimon")));
    ADD_SIGNAL(godot::MethodInfo("save_failed", PropertyInfo(Variant::STRING, "error")));
}

}  // namespace remake
