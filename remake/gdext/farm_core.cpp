#include "farm_core.hpp"

#include <algorithm>
#include <cmath>

#include "evolution.hpp"
#include "guide.hpp"
#include "training.hpp"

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
        case core::Refusal::NoSuchFacility: return "no_such_facility";
        case core::Refusal::NoTraining: return "no_training";
        case core::Refusal::IsEgg: return "is_egg";
        case core::Refusal::Unwell: return "unwell";
        case core::Refusal::TooWeak: return "too_weak";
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
        case core::EventKind::Trained: return "trained";
        case core::EventKind::Evolved: return "evolved";
        case core::EventKind::Blocked: return "blocked";
        case core::EventKind::Extended: return "extended";
        case core::EventKind::Lost: return "lost";
        case core::EventKind::Hatched: return "hatched";
    }
    return "unknown";
}

godot::String str(std::string_view s) {
    return godot::String::utf8(s.data(), int64_t(s.size()));
}

godot::String effect_name(core::EffectKind k) {
    switch (k) {
        case core::EffectKind::Satiety: return "satiety";
        case core::EffectKind::Hp: return "hp";
        case core::EffectKind::Battles: return "battles";
        case core::EffectKind::Fatigue: return "fatigue";
    }
    return "unknown";
}

godot::String requirement_name(core::Requirement::Kind k) {
    switch (k) {
        case core::Requirement::Affinity: return "affinity";
        case core::Requirement::Battles: return "battles";
        case core::Requirement::WinRate: return "win_rate";
        case core::Requirement::EggReturns: return "egg_returns";
        case core::Requirement::CareMistakesMax: return "care_mistakes_max";
        case core::Requirement::CareMistakesMin: return "care_mistakes_min";
        case core::Requirement::Stat: return "stat";
    }
    return "unknown";
}

// {"day" (from 1), "minute_of_day"}, as summary() counts days.
godot::Dictionary when(const core::Clock& c) {
    godot::Dictionary out;
    out["day"] = int64_t(c.minutes / core::kMinutesPerDay + 1);
    out["minute_of_day"] = int64_t(core::minute_of_day(c));
    return out;
}

// What the deadline brings with the Digimon's values now (the decision at the deadline): "evolve", "blocked",
// "extend" or "lose". The values may still change before then.
godot::String deadline_outcome(const core::Farm& farm, uint32_t digimon, const core::GrowthData& growth) {
    switch (core::decide(farm, digimon, core::CheckMode::Deadline, growth).what) {
        case core::Decision::Evolve: return "evolve";
        case core::Decision::Blocked: return "blocked";
        case core::Decision::Extend: return "extend";
        default: return "lose";
    }
}

std::optional<std::string> read_text(const godot::String& path) {
    if (path.is_empty() || !godot::FileAccess::file_exists(path)) return std::nullopt;
    return std::string(godot::FileAccess::get_file_as_string(path).utf8().get_data());
}

constexpr core::Category kRanged[] = {core::Category::Hp,      core::Category::Tp,      core::Category::Attack,
                                      core::Category::Defense, core::Category::Wisdom,  core::Category::Speed,
                                      core::Category::Heat,    core::Category::Cold,    core::Category::Thunder,
                                      core::Category::Light,   core::Category::Darkness};

}  // namespace

void FarmCore::set_growth_json(const godot::String& evolutions, const godot::String& facilities,
                               const godot::String& rules) {
    evolutions_text_ = read_text(evolutions);
    facilities_text_ = read_text(facilities);
    rules_text_ = read_text(rules);
    if (!evolutions_text_ || !facilities_text_ || !rules_text_)
        last_error_ = "no growth layer at " + evolutions.get_base_dir();
    reload_growth();
}

void FarmCore::reload_growth() {
    growth_.reset();
    if (!evolutions_text_ || !facilities_text_ || !rules_text_) return;
    std::string error;
    growth_ = core::GrowthData::load(*evolutions_text_, *facilities_text_, *rules_text_, table(), error);
    if (!growth_) last_error_ = str(error);
}

void FarmCore::entered() {
    if (!growth_ || !started_) return;
    const std::vector<std::string> before = species_now();
    emit_events(farm_.enter(*growth_), before);
}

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
    reload_growth();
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
    entered();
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
    entered();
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
        godot::Dictionary affinity;
        for (size_t k = 0; k < core::kAffinities; k++)
            affinity[str(core::category_id(core::Category(k)))] = d.affinity[k];
        e["affinity"] = affinity;
        e["heat"] = d.heat;
        e["cold"] = d.cold;
        e["thunder"] = d.thunder;
        e["light"] = d.light;
        e["darkness"] = d.darkness;
        godot::Dictionary ranges;  // [min, max] by stat and AP, when the growth data knows the species
        const core::Species* ranged = growth_ ? growth_->species_for(d.species, d.stage) : nullptr;
        if (ranged && growth_->rules().loaded && d.stage != 0)
            for (core::Category c : kRanged) {
                const core::StatRange r = growth_->range(*ranged, c);
                godot::Array pair;
                pair.push_back(r.min);
                pair.push_back(r.max);
                ranges[str(core::category_id(c))] = pair;
            }
        e["ranges"] = ranges;
        e["generation"] = d.generation;
        e["fatigue"] = d.fatigue;
        e["battles"] = d.battles;
        e["wins"] = d.wins;
        e["care_mistakes"] = d.care_mistakes;
        e["is_egg"] = d.stage == 0;
        e["hatch_at"] = d.stage == 0 ? godot::Variant(when(core::Clock{d.hatch_at, farm_.clock.year, 0}))
                                     : godot::Variant();
        // Only the growth data evolves a Digimon: without it there is no deadline to show.
        const std::optional<core::Clock> deadline =
            growth_ ? core::deadline_at(farm_, uint32_t(i), growth_->species()) : std::nullopt;
        e["deadline"] = deadline ? godot::Variant(when(*deadline)) : godot::Variant();
        if (deadline) e["deadline_outcome"] = deadline_outcome(farm_, uint32_t(i), *growth_);
        list.push_back(e);
    }
    out["digimon"] = list;
    out["rank"] = farm_.rank;
    return out;
}

godot::Dictionary FarmCore::train(int digimon, const godot::String& facility) {
    godot::Dictionary out;
    godot::Array gains, effects;
    out["outcome"] = -1;
    out["gains"] = gains;
    out["effects"] = effects;
    if (!started_ || digimon < 0) {
        out["refusal"] = refusal_name(core::Refusal::NoSuchDigimon);
        return out;
    }
    if (!growth_) {
        out["refusal"] = "no_data";
        return out;
    }
    const core::CommandResult r = farm_.train(uint32_t(digimon), utf8(facility), *growth_);
    out["refusal"] = refusal_name(r.refusal);
    if (r.refusal != core::Refusal::None || r.events.empty()) return out;
    const core::Event& e = r.events[0];
    for (const core::AppliedGain& g : e.gains) {
        godot::Dictionary one;
        one["category"] = str(core::category_id(g.category));
        one["amount"] = g.amount;
        gains.push_back(one);
    }
    for (const core::AppliedEffect& x : e.effects) {
        godot::Dictionary one;
        one["kind"] = effect_name(x.kind);
        one["amount"] = x.amount;
        effects.push_back(one);
    }
    out["outcome"] = e.outcome;
    emit_events(r.events);
    emit_signal("snapshot_updated", snapshot());
    return out;
}

godot::Dictionary FarmCore::preview(int digimon, const godot::String& facility) const {
    godot::Dictionary out;
    godot::Array outcomes, effects;
    out["outcomes"] = outcomes;
    out["effects"] = effects;
    out["fail_weight"] = 0;
    if (!started_ || digimon < 0) {
        out["refusal"] = refusal_name(core::Refusal::NoSuchDigimon);
        return out;
    }
    if (!growth_) {
        out["refusal"] = "no_data";
        return out;
    }
    const core::TrainingPreview p = core::preview(farm_, uint32_t(digimon), utf8(facility), *growth_);
    out["refusal"] = refusal_name(p.refusal);
    for (const core::OutcomePreview& o : p.outcomes) {
        godot::Dictionary one;
        godot::Array gains;
        for (const core::GainRange& g : o.gains) {
            godot::Dictionary range;
            range["category"] = str(core::category_id(g.category));
            range["low"] = g.low;
            range["high"] = g.high;
            gains.push_back(range);
        }
        one["weight"] = o.weight;
        one["gains"] = gains;
        outcomes.push_back(one);
    }
    for (const core::EffectRange& x : p.effects) {
        godot::Dictionary range;
        range["kind"] = effect_name(x.kind);
        range["low"] = x.low;
        range["high"] = x.high;
        effects.push_back(range);
    }
    out["fail_weight"] = p.fail_weight;
    return out;
}

godot::Dictionary FarmCore::guide(int digimon, const godot::String& species) const {
    godot::Dictionary out;
    godot::Array paths;
    out["paths"] = paths;
    out["deadline"] = godot::Variant();
    const bool own = started_ && digimon >= 0 && size_t(digimon) < farm_.digimon.size();
    const std::string id = species.is_empty() && own ? farm_.digimon[size_t(digimon)].species : utf8(species);
    out["species"] = str(id);
    out["name"] = str(id);
    if (!growth_) return out;
    if (const core::Species* self = growth_->species().find(id)) out["name"] = str(self->name);
    const core::GuideView v =
        core::guide_view(farm_, own ? std::optional<uint32_t>(uint32_t(digimon)) : std::nullopt, id, *growth_);
    if (v.deadline) {
        out["deadline"] = when(*v.deadline);
        out["deadline_outcome"] = deadline_outcome(farm_, uint32_t(digimon), *growth_);
    }
    for (const core::PathView& p : v.paths) {
        godot::Dictionary card;
        const core::Species* target = growth_->species().find(p.to);
        card["to"] = str(p.to);
        card["name"] = target ? str(target->name) : godot::String();
        card["sprite_base"] = target ? str(target->sprite_base) : godot::String();
        card["seen"] = p.seen;
        card["is_default"] = p.is_default;
        card["taken"] = p.taken;
        card["needs_rank"] = p.needs_rank ? godot::Variant(int64_t(*p.needs_rank)) : godot::Variant();
        godot::Array lines;
        for (const core::RequirementView& r : p.requirements) {
            godot::Dictionary line;
            line["kind"] = requirement_name(r.kind);
            line["what"] = str(core::category_id(r.what));
            line["value"] = r.value ? godot::Variant(int64_t(*r.value)) : godot::Variant();
            line["current"] = r.current;
            line["met"] = r.met;
            lines.push_back(line);
        }
        card["requirements"] = lines;
        paths.push_back(card);
    }
    return out;
}

godot::Array FarmCore::facilities() const {
    godot::Array out;
    for (const core::Facility& f : farm_.facilities) {
        godot::Dictionary one;
        const core::FacilityKind* kind = growth_ ? growth_->facility(f.id) : nullptr;
        one["id"] = str(f.id);
        one["name"] = kind ? str(kind->name) : str(f.id);
        one["level"] = f.level;
        one["trains"] = kind && !kind->outcomes.empty();
        out.push_back(one);
    }
    return out;
}

std::vector<std::string> FarmCore::species_now() const {
    std::vector<std::string> out;
    for (const core::Digimon& d : farm_.digimon) out.push_back(d.species);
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
    const std::vector<std::string> before = species_now();
    const std::vector<core::Event> events = farm_.step(uint32_t(whole), growth_ ? &*growth_ : nullptr);
    emit_events(events, before);
    // The autosave: once a day, at its start.
    if (std::any_of(events.begin(), events.end(), [](const core::Event& e) { return e.kind == core::EventKind::DayStarted; }))
        save();
    emit_signal("snapshot_updated", snapshot());
}

void FarmCore::_process(double delta) {
    advance(delta);
}

void FarmCore::emit_events(const std::vector<core::Event>& events, std::vector<std::string> before) {
    for (const core::Event& e : events) {
        emit_signal("event", event_name(e.kind), e.digimon);
        const size_t i = size_t(std::max(e.digimon, 0));
        if (before.size() <= i) before.resize(i + 1);
        switch (e.kind) {
            case core::EventKind::Trained: {
                godot::Array gains;
                for (const core::AppliedGain& g : e.gains) {
                    godot::Dictionary one;
                    one["category"] = str(core::category_id(g.category));
                    one["amount"] = g.amount;
                    gains.push_back(one);
                }
                emit_signal("trained", e.digimon, e.outcome, gains);
                break;
            }
            case core::EventKind::Evolved:
                emit_signal("evolved", e.digimon, str(before[i]), str(e.species));
                before[i] = e.species;
                break;
            case core::EventKind::Blocked: emit_signal("blocked", e.digimon, str(e.species)); break;
            case core::EventKind::Extended: emit_signal("extended", e.digimon); break;
            case core::EventKind::Lost:
                emit_signal("lost", e.digimon, str(e.species));
                before[i] = e.species;
                break;
            case core::EventKind::Hatched:
                emit_signal("hatched", e.digimon, str(e.species));
                before[i] = e.species;
                break;
            default: break;
        }
    }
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
    ClassDB::bind_method(D_METHOD("set_growth_json", "evolutions", "facilities", "rules"), &FarmCore::set_growth_json);
    ClassDB::bind_method(D_METHOD("train", "digimon", "facility"), &FarmCore::train);
    ClassDB::bind_method(D_METHOD("preview", "digimon", "facility"), &FarmCore::preview);
    ClassDB::bind_method(D_METHOD("guide", "digimon", "species"), &FarmCore::guide);
    ClassDB::bind_method(D_METHOD("facilities"), &FarmCore::facilities);
    ADD_PROPERTY(PropertyInfo(Variant::STRING, "species_json"), "set_species_json", "get_species_json");
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "minutes_per_second"), "set_minutes_per_second", "get_minutes_per_second");
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "paused"), "set_paused", "get_paused");
    ADD_SIGNAL(godot::MethodInfo("snapshot_updated", PropertyInfo(Variant::DICTIONARY, "snapshot")));
    ADD_SIGNAL(godot::MethodInfo("event", PropertyInfo(Variant::STRING, "kind"), PropertyInfo(Variant::INT, "digimon")));
    ADD_SIGNAL(godot::MethodInfo("save_failed", PropertyInfo(Variant::STRING, "error")));
    ADD_SIGNAL(godot::MethodInfo("trained", PropertyInfo(Variant::INT, "digimon"), PropertyInfo(Variant::INT, "outcome"),
                                 PropertyInfo(Variant::ARRAY, "gains")));
    ADD_SIGNAL(godot::MethodInfo("evolved", PropertyInfo(Variant::INT, "digimon"), PropertyInfo(Variant::STRING, "from"),
                                 PropertyInfo(Variant::STRING, "to")));
    ADD_SIGNAL(godot::MethodInfo("blocked", PropertyInfo(Variant::INT, "digimon"), PropertyInfo(Variant::STRING, "to")));
    ADD_SIGNAL(godot::MethodInfo("extended", PropertyInfo(Variant::INT, "digimon")));
    ADD_SIGNAL(godot::MethodInfo("lost", PropertyInfo(Variant::INT, "digimon"), PropertyInfo(Variant::STRING, "egg")));
    ADD_SIGNAL(godot::MethodInfo("hatched", PropertyInfo(Variant::INT, "digimon"),
                                 PropertyInfo(Variant::STRING, "species")));
}

}  // namespace remake
