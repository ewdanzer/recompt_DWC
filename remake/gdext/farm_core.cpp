#include "farm_core.hpp"

#include <algorithm>
#include <cmath>

#include "battle_core.hpp"
#include "cages.hpp"
#include "evolution.hpp"
#include "guide.hpp"
#include "health.hpp"
#include "hunt.hpp"
#include "personality.hpp"
#include "practice.hpp"
#include "team_code.hpp"
#include "routine.hpp"
#include "titles.hpp"
#include "training.hpp"

#include <godot_cpp/classes/dir_access.hpp>
#include <godot_cpp/classes/file_access.hpp>
#include <godot_cpp/classes/time.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/array.hpp>

namespace remake {

namespace {

constexpr double kMaxMinutesPerFrame = 60.0;
constexpr uint32_t kSkipSatiety = 2;  // below 3 it starves (record +0x18C): Skip stops for this or less
constexpr double kSkipMinutesPerSecond = 240.0;  // a day in under 4 s (invented: docs/desenho-remake-conforto.md)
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

constexpr const char* kReplaced = "farm.replaced.json";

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
        case core::Refusal::NotEntered: return "not_entered";
        case core::Refusal::Resting: return "resting";
        case core::Refusal::NotResting: return "not_resting";
        case core::Refusal::NoInfirmary: return "no_infirmary";
        case core::Refusal::Rotten: return "rotten";
        case core::Refusal::NotNeeded: return "not_needed";
        case core::Refusal::NoItem: return "no_item";
        case core::Refusal::Busy: return "busy";
        case core::Refusal::LastDigimon: return "last_digimon";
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
        case core::EventKind::Fought: return "fought";
        case core::EventKind::TitleWon: return "title_won";
        case core::EventKind::RankUp: return "rank_up";
        case core::EventKind::Rested: return "rested";
        case core::EventKind::Woke: return "woke";
        case core::EventKind::Qualified: return "qualified";
        case core::EventKind::Caught: return "caught";
        case core::EventKind::Letter: return "letter";
        case core::EventKind::Sick: return "sick";
        case core::EventKind::NearDeath: return "near_death";
        case core::EventKind::Recovered: return "recovered";
        case core::EventKind::Cured: return "cured";
        case core::EventKind::FeederEmpty: return "feeder_empty";
        case core::EventKind::RoutineTrained: return "routine_trained";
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
        case core::EffectKind::Stress: return "stress";
        case core::EffectKind::Bond: return "bond";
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

godot::String entry_refusal_name(core::EntryRefusal r) {
    switch (r) {
        case core::EntryRefusal::None: return "";
        case core::EntryRefusal::NoSuchOffer: return "no_such_offer";
        case core::EntryRefusal::NotToday: return "not_today";
        case core::EntryRefusal::Closed: return "closed";
        case core::EntryRefusal::NoTeam: return "no_team";
        case core::EntryRefusal::TooMany: return "too_many";
        case core::EntryRefusal::Repeated: return "repeated";
        case core::EntryRefusal::NoSuchDigimon: return "no_such_digimon";
        case core::EntryRefusal::IsEgg: return "is_egg";
        case core::EntryRefusal::Unwell: return "unwell";
        case core::EntryRefusal::Resting: return "resting";
        case core::EntryRefusal::Stage: return "stage";
        case core::EntryRefusal::NoBattleData: return "no_battle_data";
        case core::EntryRefusal::NoMoney: return "no_money";
        case core::EntryRefusal::NoData: return "no_data";
        case core::EntryRefusal::NotQualified: return "not_qualified";
        case core::EntryRefusal::NoSuchField: return "no_such_field";
        case core::EntryRefusal::NoCode: return "no_code";
    }
    return "unknown";
}

// The team's indices; nullopt when one is negative (no such Digimon).
// "preliminaries" (classification 1) or "championship" (2) when the events hold a Qualified, else "".
godot::String qualified_name(const std::vector<core::Event>& events) {
    for (const core::Event& e : events)
        if (e.kind == core::EventKind::Qualified) {
            if (e.outcome == int32_t(core::kQualifiersClass)) return "preliminaries";
            if (e.outcome == int32_t(core::kChampionshipClass)) return "championship";
        }
    return "";
}

// "normal", "special", "support"; nullopt for another.
std::optional<std::vector<core::Strategy>> strategies_of(const godot::PackedStringArray& strategies) {
    std::vector<core::Strategy> chosen;
    for (int64_t k = 0; k < strategies.size(); k++) {
        const godot::String s = strategies[k];
        if (s == "normal") chosen.push_back(core::Strategy::Normal);
        else if (s == "special") chosen.push_back(core::Strategy::Special);
        else if (s == "support") chosen.push_back(core::Strategy::Support);
        else return std::nullopt;
    }
    return chosen;
}

std::optional<std::vector<uint32_t>> members(const godot::PackedInt32Array& team) {
    std::vector<uint32_t> out;
    for (int64_t k = 0; k < team.size(); k++) {
        if (team[k] < 0) return std::nullopt;
        out.push_back(uint32_t(team[k]));
    }
    return out;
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
    const auto fusions = fusions_text_ ? core::load_fusions(*fusions_text_, table(), error) : core::load_fusions(table(), error);
    if (!fusions) last_error_ = str(error);
    fusions_ = fusions.value_or(std::vector<core::Fusion>{});
    recall_battle();
    pack_said_ = {};
    for (const auto& [folder, list] : pack_fusions_) {
        const core::PackFusions said = core::add_fusions(fusions_, list, table());
        for (const std::string& line : said.problems) pack_said_.problems.push_back(folder + ": fusions: " + line);
        for (const std::string& line : said.repeated) pack_said_.repeated.push_back(folder + ": fusions: " + line);
    }
}

godot::Dictionary FarmCore::set_pack_fusions(const godot::Array& packs) {
    const auto text = [](const godot::Variant& v) { return std::string(godot::String(v).utf8().get_data()); };
    pack_fusions_.clear();
    for (int64_t i = 0; i < packs.size(); i++) {
        const godot::Dictionary pack = packs[i];
        const godot::Array list = pack.get("fusions", godot::Array());
        std::vector<core::Fusion> fusions;
        for (int64_t k = 0; k < list.size(); k++) {
            const godot::Dictionary f = list[k];
            fusions.push_back({text(f.get("a", "")), text(f.get("b", "")), text(f.get("to", ""))});
        }
        if (!fusions.empty()) pack_fusions_.emplace_back(text(pack.get("folder", "")), std::move(fusions));
    }
    pack_said_ = {};
    reload_growth();
    godot::Dictionary out;
    for (const auto& [key, lines] : {std::pair<const char*, const std::vector<std::string>*>{"problems", &pack_said_.problems},
                                     {"repeated", &pack_said_.repeated}}) {
        godot::PackedStringArray told;
        for (const std::string& line : *lines) told.push_back(str(line));
        out[key] = told;
    }
    return out;
}

void FarmCore::set_fusions_json(const godot::String& path) {
    fusions_text_ = read_text(path);
    reload_growth();
}

void FarmCore::entered() {
    if (!growth_ || !started_) return;
    const std::vector<std::string> before = species_now();
    std::vector<core::Event> events = farm_.enter(*growth_);
    if (!events.empty()) mail_home(events);
    emit_events(events, before);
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
    reload_battle();
    reload_hunt();
}

void FarmCore::set_battle_json(const godot::String& battle, const godot::String& titles) {
    battle_text_ = read_text(battle);
    titles_text_ = read_text(titles);
    reload_battle();
}

void FarmCore::reload_battle() {
    battle_data_.reset();
    battle_error_.clear();
    if (!battle_text_ || !titles_text_) {
        battle_error_ = "no battle layer";
        return;
    }
    std::string error;
    std::optional<core::BattleData> data = core::BattleData::load(*battle_text_, *titles_text_, table(), error);
    if (!data) {
        battle_error_ = error;
        last_error_ = str(error);
        return;
    }
    // a battle under way keeps the data it started with
    battle_data_ = std::make_shared<const core::BattleData>(std::move(*data));
    recall_battle();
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
    last_battle_.reset();
    kept_battle_.reset();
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

godot::String FarmCore::set_aside(const godot::String& from, const godot::String& name) {
    for (int n = 1;; n++) {
        const godot::String to = from.get_base_dir().path_join("farm." + name + "-" + godot::String::num_int64(n) + ".json");
        if (godot::FileAccess::file_exists(to) || godot::DirAccess::dir_exists_absolute(to)) continue;
        if (godot::DirAccess::rename_absolute(from, to) == godot::OK) return to;
        last_error_ = "could not set aside " + from + " as " + to;
        return "";
    }
}

godot::Dictionary FarmCore::summary(const core::LoadPlan& p) const {
    godot::Dictionary out;
    out["outcome"] = outcome_name(p.outcome);
    out["saved_at"] = godot::String::utf8(p.saved_at.c_str());
    out["day"] = int64_t(p.farm.clock.minutes / 1440 + 1);  // FarmDirector.day_index + 1
    out["minute_of_day"] = int64_t(core::minute_of_day(p.farm.clock));
    out["money"] = int64_t(p.farm.money);
    out["year"] = p.farm.clock.year;  // with "minutes", the season and the weather
    out["minutes"] = p.farm.clock.minutes;
    godot::PackedStringArray species;
    for (const core::Digimon& d : p.farm.digimon) species.push_back(str(d.species));
    out["species"] = species;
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
    last_battle_.reset();
    kept_battle_ = p.last_battle;
    pending_ = 0.0;
    started_ = true;
    save_dir_ = save_dir;
    recall_battle();  // before entered(), which may save
    entered();
    return summary(p);
}

godot::Dictionary FarmCore::peek(const godot::String& save_dir) {
    const core::LoadPlan p = plan(save_dir);
    const bool replaced = godot::FileAccess::file_exists(save_dir.path_join(kReplaced));
    if (p.outcome == core::LoadOutcome::NewGame) {
        godot::Dictionary out;
        out["outcome"] = outcome_name(p.outcome);
        out["replaced"] = replaced;
        return out;
    }
    godot::Dictionary out = summary(p);
    out["replaced"] = replaced;
    return out;
}

bool FarmCore::fail(const std::string& error) {
    last_error_ = godot::String::utf8(error.c_str());
    emit_signal("save_failed", last_error_);
    return false;
}

std::optional<core::json::Value> FarmCore::battle_to_keep() const {
    return last_battle_ ? std::optional(core::record_to_json(*last_battle_)) : kept_battle_;
}

bool FarmCore::save() {
    if (!started_ || save_dir_.is_empty()) return false;
    godot::DirAccess::make_dir_recursive_absolute(save_dir_);  // a failure shows when the .tmp is written
    const godot::String saved_at = godot::Time::get_singleton()->get_datetime_string_from_system(true);  // UTC
    // an event under way is not saved: the farm of before it (invented: docs/desenho-remake-campeonato.md)
    const core::Farm& farm = event_ ? event_->before : farm_;
    const std::optional<core::json::Value> battle = event_ ? event_->battle_before : battle_to_keep();
    const std::string text =
        core::write_save(farm, table().data_version(), utf8(saved_at), battle ? &*battle : nullptr);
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

godot::String FarmCore::good_file(const godot::String& save_dir) {
    const core::LoadPlan p = plan(save_dir);
    if (p.outcome == core::LoadOutcome::NewGame || p.outcome == core::LoadOutcome::BothBroken) return "";
    return save_dir.path_join(p.outcome == core::LoadOutcome::RestoredBackup ? "farm.bak.json" : "farm.json");
}

// A copy of `from` as `to` + ".tmp", read back: a full disk may show only there (DirAccess.copy does not say). "" when it
// is not whole.
static godot::String copy_beside(const godot::String& from, const godot::String& to) {
    const godot::String tmp = to + godot::String(".tmp");
    const godot::PackedByteArray bytes = godot::FileAccess::get_file_as_bytes(from);
    bool stored = false;
    if (const godot::Ref<godot::FileAccess> f = godot::FileAccess::open(tmp, godot::FileAccess::WRITE); f.is_valid()) {
        stored = f->store_buffer(bytes);
        f->flush();
        stored = stored && f->get_error() == godot::OK;
    }  // closed here
    if (stored && !bytes.is_empty() && godot::FileAccess::get_file_as_bytes(tmp) == bytes) return tmp;
    godot::DirAccess::remove_absolute(tmp);
    return "";
}

static bool copy_over(const godot::String& from, const godot::String& to) {
    const godot::String tmp = copy_beside(from, to);
    return !tmp.is_empty() && replace_file(tmp, to) == godot::OK;
}

bool FarmCore::keep_replaced(const godot::String& save_dir) {
    const godot::String good = good_file(save_dir);
    if (good.is_empty()) {
        last_error_ = "no save in " + save_dir;
        return false;
    }
    const godot::String waiting = save_dir.path_join(kReplaced);
    const godot::String copy = copy_beside(good, waiting);
    if (copy.is_empty()) {
        last_error_ = "could not copy " + good;
        return false;
    }
    if (godot::FileAccess::file_exists(waiting) && set_aside(waiting, "replaced").is_empty()) return false;  // never lost
    if (godot::DirAccess::rename_absolute(copy, waiting) == godot::OK) return true;
    last_error_ = "could not rename " + copy;
    return false;
}

bool FarmCore::delete_save(const godot::String& save_dir) {
    if (!keep_replaced(save_dir)) return false;
    if (plan(save_dir).keep_main) set_aside(save_dir.path_join("farm.json"));
    for (const char* name : {"farm.bak.json", "farm.json"}) {  // the save last: a failure before it leaves it
        const godot::String file = save_dir.path_join(name);
        if (godot::FileAccess::file_exists(file) && godot::DirAccess::remove_absolute(file) != godot::OK) {
            last_error_ = "could not remove " + file;
            return false;
        }
    }
    return true;
}

bool FarmCore::copy_save(const godot::String& from, const godot::String& to) {
    const godot::String good = good_file(from);
    if (good.is_empty() || plan(to).outcome != core::LoadOutcome::NewGame) {
        last_error_ = good.is_empty() ? "no save in " + from : "there is a save in " + to;
        return false;
    }
    godot::DirAccess::make_dir_recursive_absolute(to);
    if (copy_over(good, to.path_join("farm.json"))) return true;
    last_error_ = "could not copy " + good;
    return false;
}

// At every step each save is whole in some file of the folder, so that whatever stops it loses neither.
bool FarmCore::recover_save(const godot::String& save_dir) {
    const godot::String waiting = save_dir.path_join(kReplaced);
    const godot::String main = save_dir.path_join("farm.json");
    if (!godot::FileAccess::file_exists(waiting)) {
        last_error_ = "nothing to recover in " + save_dir;
        return false;
    }
    const godot::String good = good_file(save_dir);
    const godot::String back = copy_beside(waiting, main);
    const godot::String kept = good.is_empty() || back.is_empty() ? godot::String() : copy_beside(good, waiting);
    if (back.is_empty() || (!good.is_empty() && kept.is_empty())) {
        if (!back.is_empty()) godot::DirAccess::remove_absolute(back);
        last_error_ = "could not copy the saves in " + save_dir;
        return false;
    }
    godot::String older = waiting;  // the one that comes back, until it is in its place
    if (!good.is_empty()) {
        older = set_aside(waiting, "replaced");
        if (older.is_empty()) return false;
        if (godot::DirAccess::rename_absolute(kept, waiting) != godot::OK) {
            godot::DirAccess::rename_absolute(older, waiting);
            last_error_ = "could not rename " + kept;
            return false;
        }
    }
    if (plan(save_dir).keep_main) set_aside(main);
    if (replace_file(back, main) != godot::OK) {
        last_error_ = "could not rename " + back;
        return false;
    }
    godot::DirAccess::remove_absolute(older);
    const godot::String backup = save_dir.path_join("farm.bak.json");  // the other save's
    if (!good.is_empty() && godot::FileAccess::file_exists(backup)) godot::DirAccess::remove_absolute(backup);
    return true;
}

bool FarmCore::start_new_game(const godot::String& save_dir) {
    const godot::String main = save_dir.path_join("farm.json");
    if (!good_file(save_dir).is_empty() && !keep_replaced(save_dir)) return false;  // the saves to come would push it out of the backup
    if (plan(save_dir).keep_main)
        set_aside(main);  // broken: it must not take the place of a good backup
    else if (godot::FileAccess::file_exists(main) && replace_file(main, save_dir.path_join("farm.bak.json")) != godot::OK)
        last_error_ = "could not make " + main + " the backup";
    start_new();
    save_dir_ = save_dir;
    save();
    return true;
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
        e["portions"] = core::portions_of(d);
        e["eating"] = d.eating;
        // its home's, whoever made them
        e["waste"] = int64_t(std::count_if(farm_.waste.begin(), farm_.waste.end(),
                                           [&](const core::Waste& w) { return w.cage == d.home; }));
        e["dirt"] = core::dirt_of(farm_, uint32_t(i));  // and the portions gone bad
        e["home"] = str(d.home);
        const core::FacilityKind* home = growth_ ? growth_->facility(d.home) : nullptr;
        e["home_name"] = str(home ? home->name : d.home);
        const core::CageState at = core::cage_state(farm_, uint32_t(i), (growth_ ? &*growth_ : nullptr));
        godot::Dictionary cage;  // where it is now: the infirmary while it rests
        cage["id"] = str(core::cage_of(farm_, uint32_t(i), growth_ ? &*growth_ : nullptr));
        cage["living"] = at.living;
        cage["capacity"] = at.capacity;
        cage["sick_mates"] = at.sick_mates;
        cage["crowded"] = at.crowded;
        cage["cramped"] = at.cramped;
        cage["alone"] = at.alone;
        cage["liked"] = at.liked;
        e["cage"] = cage;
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
        e["stress"] = d.stress;
        e["bond"] = d.bond;
        e["boost"] = d.boost;
        e["petting"] = d.petting > 0;
        e["rotten"] = core::rotten(d);
        e["weak_only"] = core::weak_only(d);
        // when it gets worse if nothing is done: near death, or an egg again from there
        const std::optional<uint32_t> worse = core::minutes_to_worse(farm_, uint32_t(i));
        core::Clock then = farm_.clock;
        if (worse) core::advance(then, *worse);
        e["worse_at"] = worse ? godot::Variant(when(then)) : godot::Variant();
        godot::Array sp;
        for (const uint32_t n : d.sp) sp.push_back(n);
        e["sp"] = sp;
        godot::Array sp_names;  // "" for no SP and without the battle data
        for (const uint32_t n : d.sp) sp_names.push_back(n && battle_data_ ? str(battle_data_->support_name(n)) : godot::String());
        e["sp_names"] = sp_names;
        godot::Dictionary legacy;  // an egg's: how far into each range the newborn starts, in %, those of 1 or more
        for (size_t k = 0; k < d.legacy.size(); k++)
            if (d.legacy[k] >= 5) legacy[str(core::category_id(kRanged[k]))] = int64_t((d.legacy[k] + 5) / 10);
        e["legacy"] = legacy;
        e["legacy_move"] = d.legacy_sp && battle_data_ ? str(battle_data_->support_name(d.legacy_sp)) : godot::String();
        e["nature"] = d.nature;
        e["fierce"] = d.fierce;
        e["gentle"] = d.gentle;
        const std::optional<core::Attribute> lean = core::leaning(d);  // the attribute it is pulled to, "" for none
        e["leaning"] = lean ? str(core::kAttributeIds[size_t(*lean)]) : godot::String();
        e["resting"] = d.resting;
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
    godot::Array cages;  // on the plot, in the farm's order
    for (const core::Facility& f : farm_.facilities) {
        if (!f.placed) continue;
        const core::FacilityKind* kind = growth_ ? growth_->facility(f.id) : nullptr;
        godot::Dictionary one;
        one["id"] = str(f.id);
        one["name"] = str(kind ? kind->name : f.id);
        one["cells"] = kind ? core::cells_of(*kind) : 1u;
        one["waste"] = int64_t(std::count_if(farm_.waste.begin(), farm_.waste.end(),
                                             [&](const core::Waste& w) { return w.cage == f.id; }));  // also with nobody there
        cages.push_back(one);
    }
    out["cages"] = cages;
    out["rank"] = farm_.rank;
    out["classification"] = farm_.classification;
    godot::Array titles;
    for (const core::TitleWin& w : farm_.titles_won) {
        godot::Dictionary one;
        one["id"] = str(w.id);
        one["year"] = w.year;
        const core::Title* t = battle_data_ ? battle_data_->title(w.id) : nullptr;
        one["name"] = t ? str(t->name) : str(w.id);
        titles.push_back(one);
    }
    out["titles_won"] = titles;
    godot::Dictionary mail;
    mail["count"] = int64_t(farm_.mail.letters.size());
    mail["unread"] = int64_t(std::count_if(farm_.mail.letters.begin(), farm_.mail.letters.end(),
                                           [](const core::Letter& l) { return !l.read; }));
    out["mail"] = mail;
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
        card["pulled"] = p.pulled && p.seen;  // an unseen form keeps its attribute to itself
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
        if (!f.placed) continue;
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

godot::Dictionary FarmCore::offer_row(const core::Offer& o) {
    // the opponents' species: a title's team, a letter's, or the models of today's free team "free:<k>"
    std::vector<std::string> species;
    if (o.challenge) {
        if (const core::Challenge* c = battle_data_->challenge(o.id))
            for (const core::TeamMember& m : c->team) species.push_back(m.species);
    } else if (o.title) {
        if (const core::Title* t = battle_data_->title(o.id))
            for (const core::TeamMember& m : t->team) species.push_back(m.species);
    } else if (!o.event) {  // an event's are drawn round by round (event_state's "next")
        const core::FreeList free = core::free_list(farm_, *battle_data_);
        const size_t k = size_t(std::stoul(o.id.substr(o.id.find(':') + 1)));
        std::vector<std::string> models;
        if (k < free.singles.size()) models = {free.singles[k]};
        else if (k - free.singles.size() < free.triples.size())
            models.assign(free.triples[k - free.singles.size()].begin(), free.triples[k - free.singles.size()].end());
        for (const std::string& id : models)
            if (const core::FreeModel* m = battle_data_->free_model(id)) species.push_back(m->member.species);
    }
    godot::Dictionary one;
    one["id"] = str(o.id);
    one["title"] = o.title;
    one["event"] = o.event;
    one["challenge"] = o.challenge;
    one["rounds"] = o.rounds;
    one["name"] = str(o.name);
    one["fee"] = o.fee;
    one["prize"] = o.prize;
    one["team_size"] = o.team_size;
    one["opponents"] = o.opponents;
    one["min_stage"] = o.min_stage;
    one["max_stage"] = o.max_stage;
    one["field"] = o.field;
    one["won_this_year"] = o.won_this_year;
    // the team that may go now: each Digimon that could enter alone (money aside), in farm order
    std::vector<uint32_t> team;
    for (uint32_t i = 0; i < farm_.digimon.size() && team.size() < o.team_size; i++) {
        const core::EntryRefusal alone = core::can_enter(farm_, *battle_data_, o.id, {i});
        if (alone == core::EntryRefusal::None || alone == core::EntryRefusal::NoMoney) team.push_back(i);
    }
    godot::PackedInt32Array packed;
    for (const uint32_t i : team) packed.push_back(int32_t(i));
    one["team"] = packed;
    // with nobody able to go, the first Digimon's refusal says why
    const core::EntryRefusal why = !team.empty()            ? core::can_enter(farm_, *battle_data_, o.id, team)
                                   : farm_.digimon.empty() ? core::EntryRefusal::NoTeam
                                                           : core::can_enter(farm_, *battle_data_, o.id, {0});
    one["refusal"] = entry_refusal_name(why);
    godot::Array rivals;
    for (const std::string& id : species) rivals.push_back(rival_row(id));
    one["rivals"] = rivals;
    return one;
}

godot::Dictionary FarmCore::rival_row(const std::string& id) {
    godot::Dictionary r;
    const core::Species* s = table().find(table().resolve(id));
    r["species"] = str(id);
    r["name"] = s ? str(s->name) : str(id);
    r["sprite_base"] = s ? str(s->sprite_base) : godot::String();
    return r;
}

godot::Array FarmCore::offers() {
    godot::Array out;
    if (!battle_data_ || !battle_data_->loaded()) {
        last_error_ = str(battle_error_.empty() ? std::string("no battle data") : battle_error_);
        return out;
    }
    if (!started_) return out;
    for (const core::Offer& o : core::offers(farm_, *battle_data_)) out.push_back(offer_row(o));
    // the practice battle, after today's offers (invented: docs/desenho-remake-treino.md, "Escolhas do remake"): the
    // first Digimon that may fight in Blue, the second in Red
    std::vector<uint32_t> able;
    for (uint32_t i = 0; i < farm_.digimon.size() && able.size() < 2; i++)
        if (core::digimon_refusal(farm_, *battle_data_, i, core::kFirstBattleStage, core::kPracticeMaxStage) ==
            core::EntryRefusal::None)
            able.push_back(i);
    // the friend's battle (docs/desenho-remake-codigos.md): the first one that may fight, or why the first cannot
    godot::Dictionary with_friend;
    with_friend["id"] = str(std::string(core::kFriendOffer));
    with_friend["friend"] = true;
    with_friend["name"] = "";
    with_friend["fields"] = battle_data_->tables().fields;
    with_friend["min_stage"] = core::kFirstBattleStage;
    with_friend["max_stage"] = core::kPracticeMaxStage;
    godot::PackedInt32Array team;
    if (!able.empty()) team.push_back(int32_t(able[0]));
    with_friend["team"] = team;
    with_friend["refusal"] = entry_refusal_name(
        !able.empty()            ? core::EntryRefusal::None
        : farm_.digimon.empty() ? core::EntryRefusal::NoTeam
                                : core::digimon_refusal(farm_, *battle_data_, 0, core::kFirstBattleStage,
                                                        core::kPracticeMaxStage));
    out.push_back(with_friend);
    godot::Dictionary practice;
    practice["id"] = str(std::string(core::kPracticeOffer));
    practice["practice"] = true;
    practice["name"] = "";
    practice["fields"] = battle_data_->tables().fields;
    practice["min_stage"] = core::kFirstBattleStage;  // a Stage refusal reads them, as a free battle's
    practice["max_stage"] = core::kPracticeMaxStage;
    godot::PackedInt32Array blue, red;
    if (able.size() > 0) blue.push_back(int32_t(able[0]));
    if (able.size() > 1) red.push_back(int32_t(able[1]));
    practice["blue"] = blue;
    practice["red"] = red;
    practice["refusal"] = can_practice(blue, red, 0);
    out.push_back(practice);
    return out;
}

godot::String FarmCore::can_practice(const godot::PackedInt32Array& blue, const godot::PackedInt32Array& red,
                                     int field) const {
    if (!battle_data_ || !battle_data_->loaded()) return entry_refusal_name(core::EntryRefusal::NoData);
    const std::optional<std::vector<uint32_t>> b = members(blue), r = members(red);
    if (!b || !r) return entry_refusal_name(core::EntryRefusal::NoSuchDigimon);
    if (field < 0) return entry_refusal_name(core::EntryRefusal::NoSuchField);
    return entry_refusal_name(core::can_practice(farm_, *battle_data_, *b, *r, uint32_t(field)));
}

BattleCore* FarmCore::begin_practice(const godot::PackedInt32Array& blue, const godot::PackedInt32Array& red,
                                     const godot::PackedStringArray& blue_strategies,
                                     const godot::PackedStringArray& red_strategies, int field) {
    if (busy()) {
        last_error_ = "busy";
        return nullptr;
    }
    if (!started_ || !battle_data_ || !battle_data_->loaded() || !growth_) {
        last_error_ = entry_refusal_name(core::EntryRefusal::NoData);
        return nullptr;
    }
    const godot::String refusal = can_practice(blue, red, field);
    if (!refusal.is_empty()) {
        last_error_ = refusal;
        return nullptr;
    }
    const std::optional<std::vector<core::Strategy>> bs = strategies_of(blue_strategies), rs = strategies_of(red_strategies);
    if (!bs || !rs) {
        last_error_ = "unknown strategy";
        return nullptr;
    }
    core::EntryRefusal why = core::EntryRefusal::None;
    const std::optional<core::BattleSetup> setup =
        core::prepare_practice(farm_, *battle_data_, *members(blue), *members(red), *bs, *rs, uint32_t(field), why);
    if (!setup) {
        last_error_ = entry_refusal_name(why);
        return nullptr;
    }
    return start_unpaid(*setup, core::kPracticeOffer);
}

BattleCore* FarmCore::start_unpaid(const core::BattleSetup& setup, std::string_view offer) {
    BattleCore* battle = memnew(BattleCore);
    std::string error;
    if (!battle->setup(battle_data_, growth_->rules(), setup, std::string(offer), next_battle_token_, labels_of(setup),
                       error)) {
        memdelete(battle);
        last_error_ = str(error);
        return nullptr;
    }
    battle_token_ = next_battle_token_++;
    paused_ = true;
    return battle;
}

namespace {
const char* code_refusal_name(core::CodeRefusal r) {
    switch (r) {
        case core::CodeRefusal::None: return "";
        case core::CodeRefusal::Empty: return "empty";
        case core::CodeRefusal::NotACode: return "not_a_code";
        case core::CodeRefusal::Newer: return "newer";
        case core::CodeRefusal::Damaged: return "damaged";
        case core::CodeRefusal::UnknownSpecies: return "unknown_species";
    }
    return "damaged";
}
}  // namespace

godot::String FarmCore::team_code(const godot::PackedInt32Array& team, const godot::PackedStringArray& strategies) const {
    const std::optional<std::vector<uint32_t>> m = members(team);
    const std::optional<std::vector<core::Strategy>> s = strategies_of(strategies);
    if (!started_ || !battle_data_ || !battle_data_->loaded() || !m || !s) return "";
    for (const uint32_t i : *m)  // a code the friend's game would refuse is not given
        if (core::digimon_refusal(farm_, *battle_data_, i, core::kFirstBattleStage, core::kPracticeMaxStage) !=
            core::EntryRefusal::None)
            return "";
    return str(core::write_team_code(core::player_side(farm_, *m, *s)));
}

godot::Dictionary FarmCore::read_team_code(const godot::String& code) {
    godot::Dictionary out;
    godot::Array rivals;
    out["rivals"] = rivals;
    out["gift"] = godot::String();
    if (!battle_data_ || !battle_data_->loaded()) {
        out["refusal"] = "no_data";
        return out;
    }
    const core::ReadTeam read = core::read_team_code(utf8(code), *battle_data_);
    out["refusal"] = code_refusal_name(read.refusal);
    std::vector<std::string> team;
    for (const core::Combatant& c : read.team) {
        rivals.push_back(rival_row(c.species));
        team.push_back(c.species);
    }
    const core::Gift* gift = mail_data_ ? mail_data_->gift_for(team) : nullptr;
    out["gift"] = gift && !core::owns(farm_, gift->digimon) ? species_label(gift->digimon) : godot::String();
    return out;
}

godot::String FarmCore::can_friend(const godot::PackedInt32Array& team, const godot::String& code, int field) const {
    if (!battle_data_ || !battle_data_->loaded()) return entry_refusal_name(core::EntryRefusal::NoData);
    const std::optional<std::vector<uint32_t>> m = members(team);
    if (!m) return entry_refusal_name(core::EntryRefusal::NoSuchDigimon);
    if (field < 0) return entry_refusal_name(core::EntryRefusal::NoSuchField);
    return entry_refusal_name(core::can_friend(farm_, *battle_data_, *m,
                                               core::read_team_code(utf8(code), *battle_data_).team, uint32_t(field)));
}

BattleCore* FarmCore::begin_friend(const godot::PackedInt32Array& team, const godot::PackedStringArray& strategies,
                                   const godot::String& code, int field) {
    if (busy()) {
        last_error_ = "busy";
        return nullptr;
    }
    if (!started_ || !battle_data_ || !battle_data_->loaded() || !growth_) {
        last_error_ = entry_refusal_name(core::EntryRefusal::NoData);
        return nullptr;
    }
    const godot::String refusal = can_friend(team, code, field);
    if (!refusal.is_empty()) {
        last_error_ = refusal;
        return nullptr;
    }
    const std::optional<std::vector<core::Strategy>> chosen = strategies_of(strategies);
    if (!chosen) {
        last_error_ = "unknown strategy";
        return nullptr;
    }
    core::EntryRefusal why = core::EntryRefusal::None;
    const std::optional<core::BattleSetup> setup =
        core::prepare_friend(farm_, *battle_data_, *members(team), *chosen,
                             core::read_team_code(utf8(code), *battle_data_).team, uint32_t(field), why);
    if (!setup) {
        last_error_ = entry_refusal_name(why);
        return nullptr;
    }
    return start_unpaid(*setup, core::kFriendOffer);
}

godot::PackedInt32Array FarmCore::field_marks(int field) const {
    godot::PackedInt32Array out;
    for (const core::Digimon& d : farm_.digimon)
        out.push_back(battle_data_ && battle_data_->loaded() && field >= 0
                          ? core::field_mark(*battle_data_, d, uint32_t(field))
                          : 0);
    return out;
}

godot::Dictionary FarmCore::finish_practice(BattleCore* battle, godot::Dictionary out) {
    const core::BattleResult result = *battle->final_result();
    const std::vector<std::string> before = species_now();
    std::vector<core::Digimon> after_rewards;  // what the battle did, before a deadline in its minutes changes it
    const bool with_friend = battle->offer() == core::kFriendOffer;
    core::CommandResult r = (with_friend ? core::finish_friend : core::finish_practice)(
        farm_, *battle_data_, *growth_, battle->battle_setup(), result, &after_rewards);
    if (r.refusal == core::Refusal::None) {
        if (with_friend && result.player_won && mail_data_) {  // before the letters of coming home, or the box could be full
            std::vector<std::string> beaten;
            for (const core::Combatant& c : battle->battle_setup().sides[1]) beaten.push_back(c.species);
            core::send_gift(farm_, *mail_data_, beaten, r.events);
        }
        mail_home(r.events);
    }
    battle_token_ = 0;
    paused_ = false;
    out["refusal"] = refusal_name(r.refusal);
    out["practice"] = !with_friend;
    out["won"] = result.player_won;
    out["time_up"] = result.time_up;
    if (r.refusal != core::Refusal::None) return out;
    godot::Array fighters, events;
    const core::BattleSetup& setup = battle->battle_setup();
    size_t k = 0;
    for (size_t side = 0; side < setup.sides.size(); side++) {
        const std::vector<core::FighterEnd>& ends = side == 0 ? result.player : result.rival;
        for (size_t slot = 0; slot < setup.sides[side].size(); slot++, k++) {
            const int32_t i = setup.sides[side][slot].digimon;
            if (i < 0 || size_t(i) >= farm_.digimon.size() || k >= after_rewards.size()) continue;
            const core::Digimon& d = after_rewards[k];
            godot::Dictionary f;
            f["digimon"] = i;
            f["team"] = int32_t(side);
            f["battles"] = d.battles;
            f["wins"] = d.wins;
            f["bond"] = d.bond;
            f["fatigue"] = d.fatigue;
            f["hp"] = d.hp;
            f["tp"] = d.tp;
            f["fell"] = slot < ends.size() && ends[slot].fell;
            fighters.push_back(f);
        }
    }
    out["fighters"] = fighters;
    out["rank"] = farm_.rank;
    // rever: kept as any battle's (invented: docs/desenho-remake-ordens.md, "Rever"); the menu names it
    remember(battle, result, "", {});
    for (const core::Event& e : r.events) {
        godot::Dictionary one;
        one["kind"] = event_name(e.kind);
        one["digimon"] = e.digimon;
        one["id"] = str(e.id);
        events.push_back(one);
    }
    out["events"] = events;
    emit_events(r.events, before);
    save();
    emit_signal("snapshot_updated", snapshot());
    return out;
}

godot::String FarmCore::can_enter(const godot::String& offer, const godot::PackedInt32Array& team) const {
    if (!battle_data_ || !battle_data_->loaded()) return entry_refusal_name(core::EntryRefusal::NoData);
    const std::optional<std::vector<uint32_t>> m = members(team);
    if (!m) return entry_refusal_name(core::EntryRefusal::NoSuchDigimon);
    return entry_refusal_name(core::can_enter(farm_, *battle_data_, utf8(offer), *m));
}

BattleCore* FarmCore::begin_battle(const godot::String& offer, const godot::PackedInt32Array& team,
                                   const godot::PackedStringArray& strategies) {
    if (busy()) {
        last_error_ = "busy";
        return nullptr;
    }
    if (!started_ || !battle_data_ || !battle_data_->loaded() || !growth_) {
        last_error_ = entry_refusal_name(core::EntryRefusal::NoData);
        return nullptr;
    }
    const std::optional<std::vector<uint32_t>> m = members(team);
    if (!m) {
        last_error_ = entry_refusal_name(core::EntryRefusal::NoSuchDigimon);
        return nullptr;
    }
    std::vector<core::Strategy> chosen;
    for (int64_t k = 0; k < strategies.size(); k++) {
        const godot::String s = strategies[k];
        if (s == "normal") chosen.push_back(core::Strategy::Normal);
        else if (s == "special") chosen.push_back(core::Strategy::Special);
        else if (s == "support") chosen.push_back(core::Strategy::Support);
        else {
            last_error_ = "unknown strategy " + s;
            return nullptr;
        }
    }
    core::EntryRefusal why = core::EntryRefusal::None;
    const std::optional<core::BattleSetup> setup = core::prepare(farm_, *battle_data_, utf8(offer), *m, chosen, why);
    if (!setup) {
        last_error_ = entry_refusal_name(why);
        return nullptr;
    }
    BattleCore* battle = memnew(BattleCore);
    std::string error;
    if (!battle->setup(battle_data_, growth_->rules(), *setup, utf8(offer), next_battle_token_, labels_of(*setup),
                       error)) {
        memdelete(battle);
        last_error_ = str(error);
        return nullptr;
    }
    battle_token_ = next_battle_token_++;
    paused_ = true;
    return battle;
}

godot::Dictionary FarmCore::finish_battle(BattleCore* battle) {
    godot::Dictionary out;
    godot::Array fighters, events;
    out["refusal"] = "no_battle";
    out["won"] = false;
    out["time_up"] = false;
    out["fighters"] = fighters;
    out["fee"] = 0;
    out["prize"] = 0;
    out["title"] = "";
    out["rank"] = farm_.rank;
    out["rank_up"] = false;
    out["events"] = events;
    out["qualified"] = "";
    if (!battle || !battle_token_ || battle->token() != battle_token_ || event_) return out;
    if (!battle->is_over()) battle->skip();
    if (battle->offer() == core::kPracticeOffer || battle->offer() == core::kFriendOffer) return growth_ ? finish_practice(battle, out) : out;
    const core::BattleResult result = *battle->final_result();
    // the offer as it stands before the end changes the farm: its fee, prize and whether it is a title
    std::optional<core::Offer> offer = core::challenge_offer(farm_, *battle_data_, battle->offer());
    for (const core::Offer& o : core::offers(farm_, *battle_data_))
        if (o.id == battle->offer()) offer = o;
    const std::vector<std::string> before = species_now();
    const std::pair<uint32_t, uint32_t> day{farm_.clock.year, farm_.clock.days};
    std::vector<core::Digimon> after_rewards;  // what the battle did, before a deadline in its minutes changes it
    core::CommandResult r =
        growth_ ? core::finish(farm_, *battle_data_, *growth_, battle->offer(), battle->battle_setup(), result,
                               &after_rewards)
                : core::CommandResult{core::Refusal::NotEntered, {}};
    if (r.refusal == core::Refusal::None) mail_home(r.events);
    battle_token_ = 0;
    paused_ = false;
    out["refusal"] = refusal_name(r.refusal);
    out["won"] = result.player_won;
    out["time_up"] = result.time_up;
    if (r.refusal != core::Refusal::None) return out;
    const auto& team = battle->battle_setup().sides[0];
    for (size_t k = 0; k < team.size() && k < after_rewards.size(); k++) {
        const int32_t i = team[k].digimon;
        if (i < 0 || size_t(i) >= farm_.digimon.size()) continue;
        const core::Digimon& d = after_rewards[k];
        godot::Dictionary f;
        f["digimon"] = i;
        f["battles"] = d.battles;
        f["wins"] = d.wins;
        f["bond"] = d.bond;
        f["fatigue"] = d.fatigue;
        f["hp"] = d.hp;
        f["tp"] = d.tp;
        f["fell"] = k < result.player.size() && result.player[k].fell;
        fighters.push_back(f);
    }
    out["fee"] = offer && offer->title ? offer->fee : 0u;
    out["prize"] = offer && result.player_won ? offer->prize : 0u;
    out["title"] = offer && offer->title && result.player_won ? str(offer->id) : godot::String();
    out["rank"] = farm_.rank;
    out["rank_up"] = std::any_of(r.events.begin(), r.events.end(),
                                 [](const core::Event& e) { return e.kind == core::EventKind::RankUp; });
    out["qualified"] = qualified_name(r.events);
    // rever: the last battle finished, kept in the save (invented: docs/desenho-remake-ordens.md, "Rever")
    remember(battle, result, offer ? offer->name : battle->offer(), day);
    for (const core::Event& e : r.events) {
        godot::Dictionary one;
        one["kind"] = event_name(e.kind);
        one["digimon"] = e.digimon;
        one["id"] = str(e.id);
        events.push_back(one);
    }
    emit_events(r.events, before);
    save();
    emit_signal("snapshot_updated", snapshot());
    return out;
}

void FarmCore::abandon_battle(BattleCore* battle) {
    if (!battle || !battle_token_ || battle->token() != battle_token_) return;
    if (event_) {
        give_up();
        return;
    }
    battle_token_ = 0;
    paused_ = false;
}

std::vector<BattleCore::Label> FarmCore::labels_of(const core::BattleSetup& setup) {
    std::vector<BattleCore::Label> labels;
    for (const auto& side : setup.sides)
        for (const core::Combatant& c : side) {
            const core::Species* s = table().find(table().resolve(c.species));
            labels.push_back(s ? BattleCore::Label{s->name, s->sprite_base} : BattleCore::Label{c.species, ""});
        }
    return labels;
}

BattleCore* FarmCore::start_round(const core::BattleSetup& setup) {
    BattleCore* battle = memnew(BattleCore);
    std::string error;
    if (!battle->setup(event_->data, growth_->rules(), setup, event_->run.offer, next_battle_token_, labels_of(setup),
                       error)) {
        memdelete(battle);
        last_error_ = str(error);
        return nullptr;
    }
    battle_token_ = next_battle_token_++;
    paused_ = true;
    return battle;
}

BattleCore* FarmCore::begin_event(const godot::String& offer, const godot::PackedInt32Array& team,
                                  const godot::PackedStringArray& strategies) {
    if (busy()) {
        last_error_ = "busy";
        return nullptr;
    }
    if (!started_ || !battle_data_ || !battle_data_->loaded() || !growth_) {
        last_error_ = entry_refusal_name(core::EntryRefusal::NoData);
        return nullptr;
    }
    const std::optional<std::vector<uint32_t>> m = members(team);
    if (!m) {
        last_error_ = entry_refusal_name(core::EntryRefusal::NoSuchDigimon);
        return nullptr;
    }
    const std::optional<std::vector<core::Strategy>> chosen = strategies_of(strategies);
    if (!chosen) {
        last_error_ = "unknown strategy";
        return nullptr;
    }
    core::EntryRefusal why = core::EntryRefusal::None;
    std::optional<core::EventRun> run = core::begin_event(farm_, *battle_data_, utf8(offer), *m, *chosen, why);
    if (!run) {
        last_error_ = entry_refusal_name(why);
        return nullptr;
    }
    EventUnderWay e{*run, farm_, battle_to_keep(), std::nullopt, {}, battle_data_};
    e.next = core::prepare_round(farm_, *battle_data_, e.run);
    if (!e.next) {
        farm_ = e.before;
        last_error_ = "no_event";
        return nullptr;
    }
    event_ = std::move(e);
    note_foe();
    BattleCore* battle = start_round(*event_->next);
    if (!battle) {
        farm_ = event_->before;
        event_.reset();
    }
    return battle;
}

godot::Dictionary FarmCore::finish_round(BattleCore* battle) {
    godot::Dictionary out;
    out["refusal"] = "no_battle";
    out["won"] = false;
    out["time_up"] = false;
    out["round"] = event_ ? int64_t(event_->run.round) : int64_t(0);
    out["rounds"] = 0;
    out["over"] = false;
    out["fighters"] = godot::Array();
    if (!event_ || !battle || !battle_token_ || battle->token() != battle_token_ || !growth_) return out;
    if (!battle->is_over()) battle->skip();
    const core::BattleResult result = *battle->final_result();
    const core::EventData* data = event_->data->event(event_->run.offer);
    out["rounds"] = data ? int64_t(data->rounds.size()) : int64_t(0);
    const std::vector<std::string> before = species_now();
    std::vector<core::Digimon> after_rewards;  // before the base's own rounds change them
    core::CommandResult r = core::finish_round(farm_, *event_->data, *growth_, event_->run, battle->battle_setup(),
                                               result, &after_rewards);
    if (r.refusal == core::Refusal::None && event_->run.over) mail_home(r.events);
    battle_token_ = 0;
    out["refusal"] = refusal_name(r.refusal);
    out["won"] = result.player_won;
    out["time_up"] = result.time_up;
    if (r.refusal != core::Refusal::None) return out;
    godot::Array fighters;
    const auto& side = battle->battle_setup().sides[0];
    for (size_t k = 0; k < side.size(); k++) {
        const int32_t i = side[k].digimon;
        if (i < 0 || size_t(i) >= after_rewards.size()) continue;
        const core::Digimon& d = after_rewards[size_t(i)];
        godot::Dictionary f;
        f["digimon"] = i;
        f["battles"] = d.battles;
        f["wins"] = d.wins;
        f["bond"] = d.bond;
        f["fatigue"] = d.fatigue;
        f["hp"] = d.hp;
        f["tp"] = d.tp;
        f["fell"] = k < result.player.size() && result.player[k].fell;
        fighters.push_back(f);
    }
    out["fighters"] = fighters;
    // rever: each round is the last battle (invented: docs/desenho-remake-campeonato.md)
    remember(battle, result, data ? data->name : battle->offer(), {});
    emit_events(r.events, before);
    if (!event_->run.over) {
        event_->next = core::prepare_round(farm_, *event_->data, event_->run);  // the next opponent, drawn now
        note_foe();
        return out;
    }
    return event_end(r, out);
}

godot::Dictionary FarmCore::event_end(const core::CommandResult& r, godot::Dictionary out) {
    const core::EventData* data = event_->data->event(event_->run.offer);
    const bool all = data && event_->run.won == data->rounds.size();
    out["over"] = true;
    out["prize"] = all ? data->prize : 0u;
    out["champion"] = all && data->index == 1;
    out["qualified"] = qualified_name(r.events);
    out["rank"] = farm_.rank;
    out["rank_up"] = std::any_of(r.events.begin(), r.events.end(),
                                 [](const core::Event& e) { return e.kind == core::EventKind::RankUp; });
    godot::Array events;
    for (const core::Event& e : r.events) {
        godot::Dictionary one;
        one["kind"] = event_name(e.kind);
        one["digimon"] = e.digimon;
        one["id"] = str(e.id);
        one["outcome"] = e.outcome;
        events.push_back(one);
    }
    out["events"] = events;
    event_.reset();
    paused_ = false;
    save();
    emit_signal("snapshot_updated", snapshot());
    return out;
}

void FarmCore::note_foe() {
    const core::EventData* data = event_->data->event(event_->run.offer);
    const uint32_t round = event_->run.round;
    if (!data || !event_->run.opponent || round >= data->rounds.size() ||
        *event_->run.opponent >= data->rounds[round].size())
        return;
    event_->foes.resize(round);
    event_->foes.push_back(data->rounds[round][*event_->run.opponent].name);
}

BattleCore* FarmCore::next_round() {
    if (!event_ || event_->run.over || !event_->next) {
        last_error_ = "no_event";
        return nullptr;
    }
    if (battle_token_) {
        last_error_ = "busy";
        return nullptr;
    }
    return start_round(*event_->next);
}

godot::Dictionary FarmCore::give_up() {
    godot::Dictionary out;
    if (!event_ || !growth_) {
        out["refusal"] = "no_event";
        return out;
    }
    battle_token_ = 0;  // a round under way is given up with the event
    const std::vector<std::string> before = species_now();
    std::vector<core::Digimon> after_rewards;
    core::CommandResult r = core::end_event(farm_, *event_->data, *growth_, event_->run, &after_rewards);
    if (r.refusal == core::Refusal::None) mail_home(r.events);
    const core::EventData* data = event_->data->event(event_->run.offer);
    out["refusal"] = refusal_name(r.refusal);
    out["won"] = false;
    out["time_up"] = false;
    out["round"] = int64_t(event_->run.round);  // the round given up
    out["rounds"] = data ? int64_t(data->rounds.size()) : int64_t(0);
    godot::Array fighters;  // the team's records, for the result's lines (nobody fell: the event ended between rounds)
    for (const uint32_t i : event_->run.team) {
        if (i >= after_rewards.size()) continue;
        const core::Digimon& d = after_rewards[i];
        godot::Dictionary f;
        f["digimon"] = int64_t(i);
        f["battles"] = d.battles;
        f["wins"] = d.wins;
        f["bond"] = d.bond;
        f["fatigue"] = d.fatigue;
        f["hp"] = d.hp;
        f["tp"] = d.tp;
        f["fell"] = false;
        fighters.push_back(f);
    }
    out["fighters"] = fighters;
    emit_events(r.events, before);
    return event_end(r, out);
}

godot::Dictionary FarmCore::event_state() const {
    godot::Dictionary out;
    if (!event_) return out;
    const core::EventData* data = event_->data->event(event_->run.offer);
    out["offer"] = str(event_->run.offer);
    out["name"] = data ? str(data->name) : str(event_->run.offer);
    out["round"] = int64_t(event_->run.round);
    out["rounds"] = data ? int64_t(data->rounds.size()) : int64_t(0);
    out["won"] = int64_t(event_->run.won);
    godot::PackedStringArray beaten;
    for (size_t k = 0; k < event_->run.round && k < event_->foes.size(); k++) beaten.push_back(str(event_->foes[k]));
    out["beaten"] = beaten;
    godot::Dictionary next;
    if (data && event_->run.opponent && event_->run.round < data->rounds.size() &&
        *event_->run.opponent < data->rounds[event_->run.round].size()) {
        const core::EventTeam& t = data->rounds[event_->run.round][*event_->run.opponent];
        next["name"] = str(t.name);
        godot::PackedStringArray species;
        for (const core::TeamMember& m : t.team) species.push_back(str(m.species));
        next["species"] = species;
    }
    out["next"] = next;
    godot::Array team;
    for (const uint32_t i : event_->run.team) {
        if (i >= farm_.digimon.size()) continue;
        const core::Digimon& d = farm_.digimon[i];
        godot::Dictionary one;
        one["digimon"] = int64_t(i);
        one["species"] = str(d.species);
        one["hp"] = d.hp;
        one["max_hp"] = d.max_hp;
        one["tp"] = d.tp;
        one["max_tp"] = d.max_tp;
        // between the rounds: as the next round starts it (the battle fills the HP: remake/tools/battle_probe.py event)
        if (event_->next) {
            for (const core::Combatant& c : event_->next->sides[0]) {
                if (c.digimon != int32_t(i)) continue;
                one["hp"] = c.hp;
                one["max_hp"] = c.max_hp;
                one["tp"] = c.tp;
                one["max_tp"] = c.max_tp;
            }
        }
        team.push_back(one);
    }
    out["team"] = team;
    return out;
}

void FarmCore::remember(BattleCore* battle, const core::BattleResult& result, std::string name,
                        std::pair<uint32_t, uint32_t> day) {
    LastBattle b;
    b.setup = battle->battle_setup();
    b.orders = battle->given_orders();
    b.offer = battle->offer();
    b.name = std::move(name);
    b.day = day;
    b.result = result;
    b.data = battle->data();
    b.labels = battle->labels();
    last_battle_ = std::move(b);
    kept_battle_.reset();
}

void FarmCore::recall_battle() {
    if (!kept_battle_ || !started_ || !growth_ || !battle_data_ || !battle_data_->loaded()) return;
    std::string error;
    std::optional<core::BattleRecord> r = core::record_from_json(*kept_battle_, error);
    if (!r) {
        last_error_ = str(error);
        kept_battle_.reset();
        return;
    }
    if (!core::plays_the_same(*r, *battle_data_, growth_->rules())) return;
    std::vector<BattleCore::Label> labels = labels_of(r->setup);
    last_battle_ = LastBattle{std::move(*r), battle_data_, std::move(labels)};
    kept_battle_.reset();
}

void FarmCore::gone_from_battle(int digimon) {
    if (last_battle_) core::left_the_farm(*last_battle_, digimon);
    if (!kept_battle_) return;
    std::string error;
    std::optional<core::BattleRecord> r = core::record_from_json(*kept_battle_, error);
    kept_battle_.reset();
    if (!r) return;
    core::left_the_farm(*r, digimon);
    kept_battle_ = core::record_to_json(*r);
}

godot::Dictionary FarmCore::last_battle() const {
    godot::Dictionary out;
    if (!last_battle_) return out;
    out["offer"] = str(last_battle_->offer);
    out["name"] = str(last_battle_->name);
    out["won"] = last_battle_->result.player_won;
    out["orders"] = int64_t(last_battle_->orders.size());
    return out;
}

BattleCore* FarmCore::replay_battle() {
    if (!last_battle_ || !growth_) return nullptr;
    BattleCore* battle = memnew(BattleCore);
    std::string error;
    if (!battle->setup(last_battle_->data, growth_->rules(), last_battle_->setup, last_battle_->offer, 0,
                       last_battle_->labels, error)) {
        memdelete(battle);
        last_error_ = str(error);
        return nullptr;
    }
    battle->make_replay(last_battle_->orders);
    return battle;
}

// The player's side of the last battle or both of a practice's, as the commands that begin one take them.
static godot::PackedInt32Array team_of(const std::vector<core::Combatant>& side) {
    godot::PackedInt32Array out;
    for (const core::Combatant& c : side) out.push_back(c.digimon);
    return out;
}
static godot::PackedStringArray strategies_in(const std::vector<core::Combatant>& side) {
    godot::PackedStringArray out;
    for (const core::Combatant& c : side) out.push_back(strategy_name(c.strategy));
    return out;
}

godot::String FarmCore::rematch_refusal() const {
    if (!last_battle_) return entry_refusal_name(core::EntryRefusal::NoSuchOffer);
    const core::BattleSetup& s = last_battle_->setup;
    if (last_battle_->offer == core::kPracticeOffer) return can_practice(team_of(s.sides[0]), team_of(s.sides[1]), int(s.field));
    if (last_battle_->offer == core::kFriendOffer)
        return can_friend(team_of(s.sides[0]), str(core::write_team_code(s.sides[1])), int(s.field));
    // the free teams keep their ids from one day to the next, with others in them
    if (last_battle_->day != std::pair<uint32_t, uint32_t>{farm_.clock.year, farm_.clock.days})
        return entry_refusal_name(core::EntryRefusal::NotToday);
    return can_enter(str(last_battle_->offer), team_of(s.sides[0]));
}

BattleCore* FarmCore::rematch() {
    const godot::String refusal = rematch_refusal();
    if (!refusal.is_empty()) {
        last_error_ = refusal;
        return nullptr;
    }
    const core::BattleSetup& s = last_battle_->setup;
    if (last_battle_->offer == core::kPracticeOffer)
        return begin_practice(team_of(s.sides[0]), team_of(s.sides[1]), strategies_in(s.sides[0]), strategies_in(s.sides[1]),
                              int(s.field));
    if (last_battle_->offer == core::kFriendOffer)
        return begin_friend(team_of(s.sides[0]), strategies_in(s.sides[0]), str(core::write_team_code(s.sides[1])),
                            int(s.field));
    return begin_battle(str(last_battle_->offer), team_of(s.sides[0]), strategies_in(s.sides[0]));
}

godot::String FarmCore::rest_refusal(int digimon) const {
    if (!started_ || digimon < 0) return refusal_name(core::Refusal::NoSuchDigimon);
    if (!growth_) return "no_data";
    return refusal_name(farm_.can_rest(uint32_t(digimon), *growth_));
}

godot::String FarmCore::rest(int digimon) {
    if (!started_ || digimon < 0) return refusal_name(core::Refusal::NoSuchDigimon);
    if (!growth_) return "no_data";
    const core::CommandResult r = farm_.rest(uint32_t(digimon), *growth_);
    emit_events(r.events);
    if (r.refusal == core::Refusal::None) emit_signal("snapshot_updated", snapshot());
    return refusal_name(r.refusal);
}

godot::String FarmCore::wake(int digimon) {
    if (!started_ || digimon < 0) return refusal_name(core::Refusal::NoSuchDigimon);
    const core::CommandResult r = farm_.wake(uint32_t(digimon));
    emit_events(r.events);
    if (r.refusal == core::Refusal::None) emit_signal("snapshot_updated", snapshot());
    return refusal_name(r.refusal);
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

godot::String FarmCore::clean_cage(const godot::String& cage) {
    if (!started_) return refusal_name(core::Refusal::NothingToClean);
    const core::CommandResult r = farm_.clean_cage(utf8(cage));
    emit_events(r.events);
    if (r.refusal == core::Refusal::None) emit_signal("snapshot_updated", snapshot());
    return refusal_name(r.refusal);
}

godot::String FarmCore::let_go_refusal(int digimon) const {
    if (!started_ || digimon < 0) return refusal_name(core::Refusal::NoSuchDigimon);
    return busy() ? "busy" : refusal_name(core::let_go_refusal(farm_, uint32_t(digimon)));
}

godot::String FarmCore::let_go(int digimon) {
    const godot::String refusal = let_go_refusal(digimon);
    if (!refusal.is_empty()) return refusal;
    core::let_go(farm_, uint32_t(digimon));
    gone_from_battle(digimon);
    save();
    emit_signal("left", digimon);
    emit_signal("snapshot_updated", snapshot());
    return "";
}

godot::String FarmCore::feed_protein(int digimon) {
    if (!started_ || digimon < 0) return refusal_name(core::Refusal::NoSuchDigimon);
    const core::CommandResult r = farm_.feed_protein(uint32_t(digimon));
    if (r.refusal == core::Refusal::None) emit_signal("snapshot_updated", snapshot());
    return refusal_name(r.refusal);
}

godot::String FarmCore::pet(int digimon) {
    if (!started_ || digimon < 0) return refusal_name(core::Refusal::NoSuchDigimon);
    const core::CommandResult r = farm_.pet(uint32_t(digimon));
    if (r.refusal == core::Refusal::None) emit_signal("snapshot_updated", snapshot());
    return refusal_name(r.refusal);
}

godot::Dictionary FarmCore::cure(int digimon, const godot::String& item) {
    godot::Dictionary out;
    out["worked"] = false;
    if (item != "bandage" && item != "medicine") {
        out["refusal"] = refusal_name(core::Refusal::NoItem);
        return out;
    }
    if (!started_ || digimon < 0) {
        out["refusal"] = refusal_name(core::Refusal::NoSuchDigimon);
        return out;
    }
    const core::CommandResult r =
        farm_.cure(uint32_t(digimon), item == "bandage" ? core::Cure::Bandage : core::Cure::Medicine);
    out["refusal"] = refusal_name(r.refusal);
    if (r.refusal != core::Refusal::None) return out;
    out["worked"] = r.events[0].outcome == 1;
    emit_events(r.events);
    emit_signal("snapshot_updated", snapshot());
    return out;
}

godot::Dictionary FarmCore::care_options(int digimon) const {
    godot::Dictionary out;
    if (!started_ || digimon < 0 || size_t(digimon) >= farm_.digimon.size()) return out;
    const uint32_t i = uint32_t(digimon), stage = farm_.digimon[i].stage;
    const auto option = [&](const char* id, uint32_t count, core::Refusal why, uint32_t chance) {
        godot::Dictionary one;
        one["count"] = count;
        one["refusal"] = refusal_name(why);
        one["chance"] = chance;
        out[id] = one;
    };
    option("bandage", farm_.stock.bandages, farm_.can_cure(i, core::Cure::Bandage),
           core::cure_chance(core::Cure::Bandage, stage));
    option("medicine", farm_.stock.medicine, farm_.can_cure(i, core::Cure::Medicine),
           core::cure_chance(core::Cure::Medicine, stage));
    core::Farm probe = farm_;
    option("protein", farm_.stock.protein, probe.feed_protein(i).refusal, 100);
    option("pet", 0, farm_.can_pet(i), 100);
    return out;
}

// What Skip stops at (invented: docs/desenho-remake-conforto.md): all but what the player has just asked for, a
// Digimon that still has food in it, and one more mess on a farm that already has some.
static bool stops_skip(const core::Event& e, const core::Farm& farm, bool clean_before) {
    switch (e.kind) {
        case core::EventKind::Ate:
        case core::EventKind::Trained:  // the trainer's: by hand it does not come through here
        case core::EventKind::RoutineTrained:
        case core::EventKind::Cleaned: return false;
        case core::EventKind::Hungry: return farm.digimon.at(size_t(e.digimon)).satiety <= kSkipSatiety;
        case core::EventKind::Soiled: return clean_before && !core::runs(farm, core::Machine::Cleaner);  // else the machine sees to it
        default: return true;
    }
}

void FarmCore::set_time_scale(double value) {
    time_scale_ = std::isfinite(value) ? std::clamp(value, 0.0, 8.0) : 0.0;
}

bool FarmCore::skip() {
    if (!started_ || paused_) return false;
    skipping_ = true;
    return true;
}

void FarmCore::stop_skip() {
    if (!skipping_) return;
    skipping_ = false;
    pending_ = 0.0;
    emit_signal("skip_ended", "", -1);
}

void FarmCore::advance(double delta) {
    if (!started_ || paused_) {
        stop_skip();
        return;
    }
    // A frame plays at most kMaxMinutesPerFrame; what a long frame (a stall, the computer asleep) brings past that is
    // dropped, so the farm never fast-forwards to catch up.
    if (std::isfinite(delta) && delta > 0.0) pending_ = std::min(pending_ + delta * (skipping_ ? kSkipMinutesPerSecond : minutes_per_second_ * time_scale_),
                            kMaxMinutesPerFrame);
    const double whole = std::floor(pending_);
    if (whole < 1.0) return;
    pending_ -= whole;
    const std::vector<std::string> before = species_now();
    const core::GrowthData* growth = growth_ ? &*growth_ : nullptr;
    const auto play = [&](uint32_t minutes) {
        return mail_data_ ? core::play(farm_, minutes, growth, *mail_data_, battle_or_none()) : farm_.step(minutes, growth);
    };
    std::vector<core::Event> events;
    const core::Event* stop = nullptr;
    if (skipping_) {
        for (uint32_t i = 0; i < uint32_t(whole) && !stop; i++) {
            const bool clean_before = farm_.waste.empty();
            events = play(1);
            const auto it = std::find_if(events.begin(), events.end(), [&](const core::Event& e) { return stops_skip(e, farm_, clean_before); });
            if (it != events.end()) stop = &*it;
            else if (!events.empty()) emit_events(events, before);
        }
        if (!stop) events.clear();
    } else {
        events = play(uint32_t(whole));
    }
    if (stop) {
        skipping_ = false;
        pending_ = 0.0;
    }
    emit_events(events, before);
    // The autosave: once a day, at its start.
    if (std::any_of(events.begin(), events.end(), [](const core::Event& e) { return e.kind == core::EventKind::DayStarted; }))
        save();
    emit_signal("snapshot_updated", snapshot());
    if (stop) emit_signal("skip_ended", event_name(stop->kind), stop->digimon);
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
                emit_signal("lost", e.digimon, str(e.species), e.outcome == 1);
                before[i] = e.species;
                break;
            case core::EventKind::Hatched:
                emit_signal("hatched", e.digimon, str(e.species));
                before[i] = e.species;
                break;
            case core::EventKind::Letter: {
                const core::LetterDef* l = mail_data_ ? mail_data_->letter(uint32_t(e.outcome)) : nullptr;
                emit_signal("letter", l ? str(mail_data_->sender(l->sender)) : godot::String());
                break;
            }
            default: break;
        }
    }
}

void FarmCore::set_letters_json(const godot::String& path) {
    mail_data_.reset();
    const std::optional<std::string> text = read_text(path);
    if (!text) return;
    std::string error;
    mail_data_ = core::MailData::load(*text, error);
    if (!mail_data_) last_error_ = str(error);
}

const core::BattleData& FarmCore::battle_or_none() const {
    static const core::BattleData none;
    return battle_data_ ? *battle_data_ : none;
}

void FarmCore::mail_home(std::vector<core::Event>& events) {
    if (mail_data_) core::back_home(farm_, *mail_data_, battle_or_none(), events);
}

godot::String FarmCore::species_label(const std::string& id) const {
    const core::Species* s = table_ ? table_->find(table_->resolve(id)) : nullptr;
    return s ? str(s->name) : str(id);
}

godot::Array FarmCore::mail() {
    godot::Array out;
    if (!mail_data_ || !started_) return out;
    for (size_t i = 0; i < farm_.mail.letters.size(); i++) {
        const core::Letter& l = farm_.mail.letters[i];
        const core::LetterDef* def = mail_data_->letter(l.record);
        if (!def) continue;  // gone at the next minute (core::play)
        godot::Dictionary one, offer;
        std::string species = l.species;
        if (l.digimon >= 0 && size_t(l.digimon) < farm_.digimon.size()) species = farm_.digimon[size_t(l.digimon)].species;
        const core::Species* s = species.empty() ? nullptr : table().find(table().resolve(species));
        const godot::String name = s ? str(s->name) : str(species);
        uint32_t amount = 0;
        godot::String kind;
        switch (def->attached) {
            case core::Attached::Money:
                kind = "money";
                amount = def->value;
                break;
            case core::Attached::Buy:
                kind = "buy";
                amount = l.price;
                break;
            case core::Attached::Gift:
                kind = "gift";
                break;
            case core::Attached::Battle:
                kind = "battle";
                if (battle_data_)
                    if (const auto o = core::challenge_offer(farm_, *battle_data_, l.challenge)) {
                        offer = offer_row(*o);
                        amount = o->prize;
                    }
                break;
            default: break;
        }
        one["index"] = int64_t(i);
        one["record"] = l.record;
        one["sender"] = str(mail_data_->sender(def->sender));
        one["text"] = str(def->text).replace("[4]", godot::String::num_int64(amount));
        one["read"] = l.read;
        one["minutes"] = l.minutes;
        one["forced"] = def->forced;
        one["kind"] = kind;
        one["amount"] = amount;
        one["digimon"] = l.digimon;
        one["name"] = name;
        one["offer"] = offer;
        out.push_back(one);
    }
    return out;
}

int FarmCore::mail_due() const {
    return mail_data_ && started_ && !busy() ? core::due(farm_, *mail_data_) : -1;
}

void FarmCore::read_letter(int index) {
    if (!mail_data_ || busy() || index < 0) return;
    core::read_letter(farm_, *mail_data_, size_t(index));
    emit_signal("snapshot_updated", snapshot());
}

godot::String FarmCore::accept_letter(int index) {
    if (!mail_data_ || !started_) return "no_data";
    if (busy()) return "busy";
    const size_t had = farm_.digimon.size();
    const int sold = index >= 0 && size_t(index) < farm_.mail.letters.size() ? farm_.mail.letters[size_t(index)].digimon : -1;
    switch (index < 0 ? core::LetterRefusal::NoSuchLetter : core::accept_letter(farm_, *mail_data_, size_t(index),
                                                                                              growth_ ? &*growth_ : nullptr)) {
        case core::LetterRefusal::None: break;
        case core::LetterRefusal::NoSuchLetter: return "no_such_letter";
        case core::LetterRefusal::Nothing: return "nothing";
        case core::LetterRefusal::LastDigimon: return "last_digimon";
        case core::LetterRefusal::Battle: return "battle";
        case core::LetterRefusal::NoRoom: return "no_room";
        case core::LetterRefusal::NoData: return "no_data";
    }
    if (farm_.digimon.size() < had) gone_from_battle(sold);
    save();
    if (farm_.digimon.size() < had) emit_signal("left", sold);
    emit_signal("snapshot_updated", snapshot());
    return "";
}

godot::String FarmCore::drop_letter(int index) {
    if (busy()) return "busy";
    if (index < 0 || !core::drop_letter(farm_, size_t(index))) return "no_such_letter";
    save();
    emit_signal("snapshot_updated", snapshot());
    return "";
}

namespace {

godot::String hunt_refusal_name(core::HuntRefusal r) {
    switch (r) {
        case core::HuntRefusal::None: return "";
        case core::HuntRefusal::NoData: return "no_data";
        case core::HuntRefusal::NoSuchGate: return "no_such_gate";
        case core::HuntRefusal::Closed: return "closed";
        case core::HuntRefusal::TooLate: return "too_late";
        case core::HuntRefusal::NoMoney: return "no_money";
        case core::HuntRefusal::NoPartner: return "no_partner";
    }
    return "unknown";
}

godot::String unlock_name(core::Unlock u) {
    switch (u) {
        case core::Unlock::Always: return "always";
        case core::Unlock::Rank: return "rank";
        case core::Unlock::Title: return "title";
        case core::Unlock::Password: return "password";
    }
    return "unknown";
}

}  // namespace

void FarmCore::set_hunt_json(const godot::String& path) {
    hunt_text_ = read_text(path);
    reload_hunt();
}

void FarmCore::reload_hunt() {
    hunt_data_.reset();
    if (!hunt_text_) return;
    std::string error;
    std::optional<core::HuntData> data = core::HuntData::load(*hunt_text_, table(), error);
    if (!data) {
        last_error_ = str(error);
        return;
    }
    // a hunt under way keeps the data it started with
    hunt_data_ = std::make_shared<const core::HuntData>(std::move(*data));
}

godot::Array FarmCore::gates() const {
    godot::Array out;
    if (!hunt_data_) return out;
    const uint32_t minutes = core::hunt_minutes(core::minute_of_day(farm_.clock));
    for (const core::GateView& v : core::gates(farm_, *hunt_data_)) {
        const core::Gate& g = *hunt_data_->gate(v.id);
        godot::Dictionary one;
        one["id"] = str(v.id);
        one["name"] = str(g.name);
        one["description"] = str(g.description);
        one["terrain"] = str(g.terrain);
        one["fee"] = v.fee;
        one["open"] = v.open;
        one["night"] = v.night;
        one["unlock"] = unlock_name(v.unlock);
        one["value"] = v.value;
        const core::Title* title = battle_data_ && !v.title.empty() ? battle_data_->title(v.title) : nullptr;
        one["title_name"] = title ? str(title->name) : str(v.title);
        one["minutes"] = minutes;
        out.push_back(one);
    }
    return out;
}

godot::Array FarmCore::partners() const {
    godot::Array out;
    if (!started_ || !growth_) return out;
    for (uint32_t i : core::partners(farm_, growth_->species())) {
        const core::Digimon& d = farm_.digimon[i];
        const core::Species* s = growth_->species().find(d.species);
        godot::Dictionary one;
        one["index"] = i;
        one["name"] = s ? str(s->name) : str(d.species);
        one["species"] = str(d.species);
        one["sprite_base"] = s ? str(s->sprite_base) : godot::String();
        out.push_back(one);
    }
    return out;
}

godot::String FarmCore::can_hunt(const godot::String& gate, int partner) const {
    if (busy()) return "busy";
    if (!started_ || !growth_) return hunt_refusal_name(core::HuntRefusal::NoData);
    return hunt_refusal_name(core::can_hunt(farm_, hunt_data_.get(), growth_->species(), utf8(gate), partner));
}

HuntCore* FarmCore::begin_hunt(const godot::String& gate, int partner) {
    last_error_ = can_hunt(gate, partner);
    if (!last_error_.is_empty()) return nullptr;
    core::HuntRefusal why = core::HuntRefusal::None;
    std::optional<core::HuntSession> session =
        core::begin_hunt(farm_, *hunt_data_, *growth_, utf8(gate), partner, why,
                         shop_data_ ? core::card_capacity(farm_, *shop_data_) : core::kCardCapacity);
    if (!session) {
        last_error_ = hunt_refusal_name(why);
        return nullptr;
    }
    HuntCore* hunt = memnew(HuntCore);
    hunt->setup(std::move(*session), hunt_data_, std::make_shared<const core::SpeciesTable>(growth_->species()),
                battle_data_, growth_->rules(), farm_, next_hunt_token_, minutes_per_second_,
                core::capacity_of(farm_, *growth_), core::capacity_taken(farm_, *growth_),
                shop_data_);
    hunt_token_ = next_hunt_token_++;
    paused_ = true;
    save();  // the fee paid stays paid (docs/desenho-remake-caca.md, "O save não muda de versão")
    emit_signal("snapshot_updated", snapshot());
    return hunt;
}

namespace {

godot::String buy_refusal_name(core::BuyRefusal r) {
    switch (r) {
        case core::BuyRefusal::None: return "";
        case core::BuyRefusal::NoSuchItem: return "no_such_item";
        case core::BuyRefusal::NotOnSale: return "not_on_sale";
        case core::BuyRefusal::BadQuantity: return "bad_quantity";
        case core::BuyRefusal::Full: return "full";
        case core::BuyRefusal::NoMoney: return "no_money";
    }
    return "unknown";
}

godot::String kit_refusal_name(core::KitRefusal r) {
    switch (r) {
        case core::KitRefusal::None: return "";
        case core::KitRefusal::TooMany: return "too_many";
        case core::KitRefusal::Repeated: return "repeated";
        case core::KitRefusal::NoSuchItem: return "no_such_item";
        case core::KitRefusal::NotHeld: return "not_held";
    }
    return "unknown";
}

}  // namespace

void FarmCore::set_shop_json(const godot::String& path) {
    shop_text_ = read_text(path);
    shop_data_.reset();
    if (!shop_text_) return;
    std::string error;
    std::optional<core::ShopData> data = core::ShopData::load(*shop_text_, error);
    if (!data) {
        last_error_ = str(error);
        return;
    }
    shop_data_ = std::make_shared<const core::ShopData>(std::move(*data));
}

godot::Array FarmCore::shop() const {
    godot::Array out;
    if (!shop_data_) return out;
    for (const core::ItemDef& d : shop_data_->items()) {
        godot::Dictionary one;
        one["id"] = str(d.id);
        one["name"] = str(d.name);
        one["shelf"] = str(core::kShelfIds[size_t(d.shelf)]);
        one["price"] = d.price;
        one["held"] = core::held(farm_, d.id);
        one["max"] = d.max;
        one["most"] = core::most_to_buy(farm_, d);
        one["on_sale"] = core::on_sale(farm_, d);
        one["unlock"] = unlock_name(d.unlock);
        one["value"] = d.value;
        const core::Title* title = battle_data_ && !d.title.empty() ? battle_data_->title(d.title) : nullptr;
        one["title_name"] = title ? str(title->name) : str(d.title);
        out.push_back(one);
    }
    return out;
}

int FarmCore::item_record(const godot::String& id) const {
    const core::ItemDef* d = shop_data_ ? shop_data_->find(utf8(id)) : nullptr;
    return d ? int(d->record) : -1;
}

godot::String FarmCore::buy(const godot::String& id, int quantity) {
    if (!shop_data_ || !started_) return "no_data";
    if (busy()) return "busy";
    const core::BuyRefusal r = core::buy(farm_, *shop_data_, utf8(id), quantity > 0 ? uint32_t(quantity) : 0u);
    if (r != core::BuyRefusal::None) return buy_refusal_name(r);
    save();
    emit_signal("snapshot_updated", snapshot());
    return "";
}

namespace {

godot::String cage_refusal_name(core::CageRefusal r) {
    switch (r) {
        case core::CageRefusal::None: return "";
        case core::CageRefusal::NoSuchCage: return "no_such_cage";
        case core::CageRefusal::NoSuchDigimon: return "no_such_digimon";
        case core::CageRefusal::NotOnSale: return "not_on_sale";
        case core::CageRefusal::Owned: return "owned";
        case core::CageRefusal::NotOwned: return "not_owned";
        case core::CageRefusal::NoMoney: return "no_money";
        case core::CageRefusal::RankTooLow: return "rank_too_low";
        case core::CageRefusal::TopLevel: return "top_level";
        case core::CageRefusal::NoSpace: return "no_space";
        case core::CageRefusal::Fixed: return "fixed";
        case core::CageRefusal::Already: return "already";
    }
    return "unknown";
}

}  // namespace

godot::Dictionary FarmCore::cage_row(const core::FacilityKind* kind, const std::string& id) const {
    const auto it = std::find_if(farm_.facilities.begin(), farm_.facilities.end(),
                                 [&](const core::Facility& f) { return f.id == id; });
    const core::Facility* owned = it != farm_.facilities.end() ? &*it : nullptr;
    const core::CageGood* good = shop_data_ && growth_ ? core::cage_good(*shop_data_, *growth_, id) : nullptr;
    godot::Dictionary one;
    one["id"] = str(id);
    one["name"] = str(kind ? kind->name : id);
    one["owned"] = owned != nullptr;
    one["level"] = owned ? owned->level : 0u;
    one["placed"] = owned && owned->placed;
    one["dirt"] = core::dirt_in(farm_, id);  // the waste and the food gone bad in it
    one["record"] = good ? int64_t(good->record) : int64_t(-1);
    one["price"] = good ? good->price : 0u;
    one["upgrade"] = good && owned ? core::upgrade_price(*good, owned->level) : 0u;
    const std::optional<uint32_t> rank = owned && growth_ ? core::upgrade_rank(*growth_, owned->level) : std::nullopt;
    one["upgrade_rank"] = rank ? int64_t(*rank) : int64_t(-1);
    const bool shop = shop_data_ && growth_;
    one["buy_refusal"] = shop ? cage_refusal_name(core::can_buy_cage(farm_, *shop_data_, *growth_, id)) : "no_data";
    one["upgrade_refusal"] = shop ? cage_refusal_name(core::can_upgrade_cage(farm_, *shop_data_, *growth_, id)) : "no_data";
    one["place_refusal"] = growth_ ? cage_refusal_name(core::can_place_cage(farm_, *growth_, id)) : "no_data";
    one["unlock"] = good ? unlock_name(good->unlock) : godot::String("always");
    one["value"] = good ? good->value : 0u;
    const core::Title* title = good && battle_data_ && !good->title.empty() ? battle_data_->title(good->title) : nullptr;
    one["title_name"] = str(title ? title->name : good ? good->title : std::string());
    one["cells"] = kind ? core::cells_of(*kind) : 0u;
    one["capacity"] = kind ? kind->capacity : 0u;
    godot::Array likes, trains, timed;
    if (kind) {
        for (size_t bit = 0; bit < core::kFamilyIds.size(); bit++)
            if (kind->likes >> bit & 1) likes.push_back(str(core::kFamilyIds[bit]));
        for (const core::Outcome& o : kind->outcomes)
            for (const core::Gain& g : o.gains)
                if (g.amount > 0 && !trains.has(str(core::category_id(g.category))))
                    trains.push_back(str(core::category_id(g.category)));
        for (const core::TimedEffect& t : kind->timed) {
            godot::Dictionary effect;
            effect["kind"] = effect_name(t.kind);
            effect["amount"] = t.amount;
            effect["every"] = t.every;
            timed.push_back(effect);
        }
    }
    one["likes"] = likes;
    one["trains"] = trains;
    one["timed"] = timed;
    one["keeper"] = kind && core::keeps(*kind);
    one["living"] = core::living_in(farm_, id, (growth_ ? &*growth_ : nullptr));
    return one;
}

godot::Dictionary FarmCore::cages() const {
    godot::Dictionary out;
    const uint32_t cells = growth_ ? core::plot_cells(farm_, *growth_) : UINT32_MAX;
    out["cells"] = cells == UINT32_MAX ? int64_t(-1) : int64_t(cells);
    out["used"] = growth_ ? int64_t(core::used_cells(farm_, *growth_)) : int64_t(0);
    godot::Array list;
    for (const core::Facility& f : farm_.facilities)
        list.push_back(cage_row(growth_ ? growth_->facility(f.id) : nullptr, f.id));
    if (growth_ && shop_data_)
        for (const core::CageGood& good : shop_data_->cages())
            for (const core::FacilityKind& kind : growth_->facilities())
                if (kind.index == good.kind &&
                    std::none_of(farm_.facilities.begin(), farm_.facilities.end(),
                                 [&](const core::Facility& f) { return f.id == kind.id; }))
                    list.push_back(cage_row(&kind, kind.id));
    out["list"] = list;
    return out;
}

// Runs a command of cages.hpp: the refusals the bridge adds, and the farm saved and told when it is done.
template <typename Command>
godot::String FarmCore::cage_command(bool with_shop, const Command& command) {
    if (!started_ || !growth_ || (with_shop && !shop_data_)) return "no_data";
    if (busy()) return "busy";
    const core::CageRefusal r = command();
    if (r != core::CageRefusal::None) return cage_refusal_name(r);
    save();
    emit_signal("snapshot_updated", snapshot());
    return "";
}

godot::String FarmCore::buy_cage(const godot::String& id) {
    return cage_command(true, [&] { return core::buy_cage(farm_, *shop_data_, *growth_, utf8(id)); });
}
godot::String FarmCore::upgrade_cage(const godot::String& id) {
    return cage_command(true, [&] { return core::upgrade_cage(farm_, *shop_data_, *growth_, utf8(id)); });
}
godot::String FarmCore::place_cage(const godot::String& id) {
    return cage_command(false, [&] { return core::place_cage(farm_, *growth_, utf8(id)); });
}
godot::String FarmCore::store_cage(const godot::String& id) {
    return cage_command(false, [&] { return core::store_cage(farm_, *growth_, utf8(id)); });
}
godot::String FarmCore::move_home(int digimon, const godot::String& id) {
    return cage_command(false, [&] {
        return digimon < 0 ? core::CageRefusal::NoSuchDigimon : core::move_home(farm_, uint32_t(digimon), utf8(id));
    });
}

namespace {

constexpr std::array<std::pair<const char*, core::Machine>, 3> kMachines = {{{"feeder", core::Machine::Feeder},
                                                                             {"cleaner", core::Machine::Cleaner},
                                                                             {"trainer", core::Machine::Trainer}}};

const char* machine_refusal_name(core::MachineRefusal r) {
    switch (r) {
        case core::MachineRefusal::None: return "";
        case core::MachineRefusal::TopLevel: return "top_level";
        case core::MachineRefusal::RankTooLow: return "rank_too_low";
        case core::MachineRefusal::NoMoney: return "no_money";
    }
    return "unknown";
}

}  // namespace

godot::Array FarmCore::routine() const {
    godot::Array out;
    if (!started_ || !shop_data_) return out;
    for (const auto& [id, machine] : kMachines) {
        const uint32_t level = core::machine_level(farm_, machine), next = std::min(level + 1, core::kTopMachine);
        godot::Dictionary one;
        one["id"] = id;
        one["level"] = level;
        one["max"] = core::kTopMachine;
        one["on"] = core::runs(farm_, machine);
        one["price"] = level < core::kTopMachine ? core::machine_price(machine, level) : 0u;
        one["rank"] = core::machine_rank(level);
        one["refusal"] = machine_refusal_name(core::can_improve(farm_, machine));
        godot::PackedInt32Array rounds, now;  // at its next level; at the one it has
        for (uint32_t i = 0; i < next; i++) {
            rounds.push_back(int32_t(core::rounds_of(machine)[i]));
            if (i < level) now.push_back(int32_t(core::rounds_of(machine)[i]));
        }
        rounds.sort();
        now.sort();
        one["now"] = now;
        one["rounds"] = rounds;
        out.push_back(one);
    }
    return out;
}

godot::String FarmCore::improve_routine(const godot::String& id) {
    if (!started_ || !shop_data_) return "no_data";
    if (busy()) return "busy";
    for (const auto& [name, machine] : kMachines) {
        if (id != name) continue;
        if (const core::MachineRefusal r = core::improve(farm_, machine); r != core::MachineRefusal::None)
            return machine_refusal_name(r);
        save();
        emit_signal("snapshot_updated", snapshot());
        return "";
    }
    return "no_such_machine";
}

godot::String FarmCore::turn_routine(const godot::String& id, bool on) {
    if (!started_ || !shop_data_) return "no_data";
    if (busy()) return "busy";
    for (const auto& [name, machine] : kMachines) {
        if (id != name) continue;
        if (core::machine_level(farm_, machine) == 0) return "not_owned";
        if (core::runs(farm_, machine) == on) return "";
        core::set_running(farm_, machine, on);
        save();
        emit_signal("snapshot_updated", snapshot());
        return "";
    }
    return "no_such_machine";
}

namespace {
// {seen, all} of the Database.
std::pair<uint32_t, uint32_t> album_count(const std::vector<core::AlbumEntry>& album) {
    return {uint32_t(std::count_if(album.begin(), album.end(), [](const core::AlbumEntry& e) { return e.seen; })),
            uint32_t(album.size())};
}
}  // namespace

godot::Dictionary FarmCore::album_prize() const {
    godot::Dictionary out;
    if (!growth_) return out;
    const auto [seen, all] = album_count(core::album(farm_, fusions_, *growth_));
    if (const std::optional<core::AlbumPrize> p = core::next_prize(farm_, all)) {
        out["seen"] = int64_t(p->seen);
        out["money"] = int64_t(p->money);
        out["ready"] = seen >= p->seen;
    }
    return out;
}

int64_t FarmCore::claim_album_prize() {
    if (!started_ || !growth_ || busy()) return 0;
    const auto [seen, all] = album_count(core::album(farm_, fusions_, *growth_));
    const uint32_t money = core::claim_prize(farm_, seen, all);
    if (money == 0) return 0;
    save();
    emit_signal("snapshot_updated", snapshot());
    return money;
}

godot::Array FarmCore::album() const {
    godot::Array out;
    if (!growth_) return out;
    for (const core::AlbumEntry& e : core::album(farm_, fusions_, *growth_)) {
        godot::Dictionary one;
        one["species"] = str(e.species->id);
        one["stage"] = int64_t(e.species->stage);
        one["seen"] = e.seen;
        if (e.seen) {
            one["name"] = str(e.species->name);
            one["sprite_base"] = str(e.species->sprite_base);
            one["attribute"] = e.species->attribute ? str(core::kAttributeIds[size_t(*e.species->attribute)]) : godot::String();
            godot::Array families;
            for (size_t k = 0; k < core::kFamilyIds.size(); k++)
                if (e.species->families >> k & 1) families.push_back(str(core::kFamilyIds[k]));
            one["families"] = families;
            one["paths"] = int64_t(e.paths);
            one["taken"] = int64_t(e.taken);
            godot::Array lives;
            if (hunt_data_)
                for (const core::Habitat& h : core::habitats(*hunt_data_, e.species->id)) {
                    godot::Dictionary at;
                    at["gate"] = str(h.gate->name);
                    at["day"] = int64_t(h.seasons[0]);
                    at["night"] = int64_t(h.seasons[1]);
                    lives.push_back(at);
                }
            one["lives"] = lives;
            godot::Array gift;
            if (mail_data_)
                for (const core::Gift& g : mail_data_->gifts())
                    if (g.digimon == e.species->id)
                        for (const std::string& id : g.team) gift.push_back(species_label(id));
            one["gift"] = gift;
        }
        out.push_back(one);
    }
    return out;
}

godot::Array FarmCore::fusions() const {
    godot::Array out;
    const auto name = [&](const std::string& id) {
        const core::Species* s = growth_->species().find(id);
        return s ? str(s->name) : str(id);
    };
    if (!growth_) return out;
    for (const core::Fusion& f : fusions_) {
        godot::Dictionary one;
        const core::Species* to = growth_->species().find(f.to);
        one["a"] = str(f.a);
        one["b"] = str(f.b);
        one["a_name"] = name(f.a);
        one["b_name"] = name(f.b);
        one["to"] = str(f.to);
        one["name"] = name(f.to);
        one["sprite_base"] = to ? str(to->sprite_base) : godot::String();
        one["seen"] = std::find(farm_.guide.seen.begin(), farm_.guide.seen.end(), f.to) != farm_.guide.seen.end();
        out.push_back(one);
    }
    return out;
}

godot::String FarmCore::can_fuse(int keep, int join) const {
    if (!started_ || !growth_) return "no_data";
    if (busy()) return "busy";
    if (keep < 0 || join < 0) return "no_such_digimon";
    switch (core::can_fuse(farm_, uint32_t(keep), uint32_t(join), fusions_, *growth_)) {
        case core::FusionRefusal::None: return "";
        case core::FusionRefusal::NoSuchDigimon: return "no_such_digimon";
        case core::FusionRefusal::NoPair: return "no_pair";
        case core::FusionRefusal::Unwell: return "unwell";
        case core::FusionRefusal::LowBond: return "low_bond";
        case core::FusionRefusal::RankTooLow: return "rank_too_low";
        case core::FusionRefusal::NoRoom: return "no_room";
    }
    return "no_pair";
}

godot::Dictionary FarmCore::fuse(int keep, int join) {
    godot::Dictionary out;
    out["digimon"] = -1;
    out["refusal"] = can_fuse(keep, join);
    if (out["refusal"] != godot::Variant("")) return out;
    std::vector<std::string> before = species_now();
    before.erase(before.begin() + join);
    const core::FusionResult r = core::fuse(farm_, uint32_t(keep), uint32_t(join), fusions_, *growth_);
    out["digimon"] = int64_t(r.digimon);
    gone_from_battle(join);
    save();
    emit_signal("left", join);
    emit_events(r.events, before);
    emit_signal("snapshot_updated", snapshot());
    return out;
}

godot::Dictionary FarmCore::training_plan(int digimon) const {
    godot::Dictionary out;
    const core::PlanRefusal why = started_ && growth_ && digimon >= 0
                                      ? core::plan_refusal(farm_, uint32_t(digimon), *growth_)
                                      : core::PlanRefusal::NoPlan;
    const bool known = started_ && digimon >= 0 && size_t(digimon) < farm_.digimon.size();
    out["facility"] = known ? str(farm_.digimon[size_t(digimon)].plan) : godot::String();
    out["refusal"] = why == core::PlanRefusal::None       ? ""
                     : why == core::PlanRefusal::NoPlan   ? "no_plan"
                     : why == core::PlanRefusal::Starving ? "starving"
                     : why == core::PlanRefusal::Stressed ? "stressed"
                     : why == core::PlanRefusal::Tired    ? "tired"
                                                          : "cannot_train";
    const uint32_t level = started_ ? core::machine_level(farm_, core::Machine::Trainer) : 0;
    godot::PackedInt32Array rounds;
    for (uint32_t i = 0; i < level; i++) rounds.push_back(int32_t(core::rounds_of(core::Machine::Trainer)[i]));
    out["rounds"] = rounds;
    out["off"] = level > 0 && !core::runs(farm_, core::Machine::Trainer);
    return out;
}

godot::String FarmCore::set_training_plan(int digimon, const godot::String& facility) {
    if (!started_ || digimon < 0) return refusal_name(core::Refusal::NoSuchDigimon);
    if (!growth_) return "no_data";
    if (busy()) return "busy";
    const core::Refusal why = core::set_plan(farm_, uint32_t(digimon), utf8(facility), *growth_);
    if (why != core::Refusal::None) return refusal_name(why);
    save();
    emit_signal("snapshot_updated", snapshot());
    return "";
}

godot::Dictionary FarmCore::kit_row(const core::ItemDef& d) const {
    godot::Dictionary one;
    one["id"] = str(d.id);
    one["name"] = str(d.name);
    one["held"] = core::held(farm_, d.id);
    one["ground"] = str(core::kGroundIds[size_t(d.ground)]);
    one["length"] = d.length;
    one["in_kit"] = std::find(farm_.kit.begin(), farm_.kit.end(), d.id) != farm_.kit.end();
    return one;
}

godot::Array FarmCore::kit() const {
    godot::Array out;
    if (!shop_data_) return out;
    for (const std::string& id : farm_.kit)
        if (const core::ItemDef* d = shop_data_->find(id)) out.push_back(kit_row(*d));
    return out;
}

godot::Array FarmCore::kit_choices() const {
    godot::Array out;
    if (!shop_data_) return out;
    for (const core::ItemDef& d : shop_data_->items()) {
        if (!d.in_kit()) continue;
        const godot::Dictionary row = kit_row(d);
        if (core::held(farm_, d.id) || bool(row["in_kit"])) out.push_back(row);
    }
    return out;
}

godot::String FarmCore::set_kit(const godot::PackedStringArray& ids) {
    if (!shop_data_ || !started_) return "no_data";
    if (busy()) return "busy";
    std::vector<std::string> list;
    for (int64_t k = 0; k < ids.size(); k++) list.push_back(utf8(ids[k]));
    const core::KitRefusal r = core::set_kit(farm_, *shop_data_, list);
    if (r == core::KitRefusal::None) save();
    return kit_refusal_name(r);
}

godot::String FarmCore::can_use_item(HuntCore* hunt, const godot::String& id, int wild) const {
    if (!hunt || !hunt_token_ || hunt->token() != hunt_token_ || !hunt->session()) return "no_hunt";
    if (!shop_data_) return "no_data";
    if (hunt->fighting()) return "busy";
    return HuntCore::refusal_name(hunt->session()->use_refusal(farm_, *shop_data_, utf8(id), wild));
}

godot::Dictionary FarmCore::use_item(HuntCore* hunt, const godot::String& id, int wild) {
    godot::Dictionary out;
    const godot::String refusal = can_use_item(hunt, id, wild);
    out["refusal"] = refusal;
    out["bomb"] = "";
    out["status"] = "";
    out["times"] = 0;
    out["hits"] = godot::Array();
    if (!refusal.is_empty()) return out;
    std::vector<core::ItemHit> hits;
    const std::string item = utf8(id);
    hunt->session()->use_item(farm_, *shop_data_, item, wild, hits);
    out["bomb"] = str(hunt->session()->bomb);
    out["status"] = str(core::kWildStatusIds[size_t(shop_data_->find(item)->status)]);
    out["times"] = shop_data_->find(item)->hits;
    out["hits"] = HuntCore::hits_of(hits);
    save();
    return out;
}

godot::String FarmCore::can_place_item(HuntCore* hunt, const godot::String& id) const {
    if (!hunt || !hunt_token_ || hunt->token() != hunt_token_ || !hunt->session()) return "no_hunt";
    if (!shop_data_ || !hunt_data_ || !growth_) return "no_data";
    if (hunt->fighting()) return "busy";
    return HuntCore::refusal_name(hunt->session()->place_refusal(farm_, *shop_data_, *hunt_data_, utf8(id)));
}

godot::Dictionary FarmCore::place_item(HuntCore* hunt, const godot::String& id) {
    godot::Dictionary out;
    const godot::String refusal = can_place_item(hunt, id);
    const std::string item = utf8(id);
    const core::ItemDef* d = refusal.is_empty() ? shop_data_->find(item) : nullptr;
    godot::Array added;
    out["refusal"] = refusal;
    out["index"] = -1;
    out["ground"] = d ? str(core::kGroundIds[size_t(d->ground)]) : godot::String();
    out["length"] = d ? d->length : 0u;
    out["reach"] = d ? d->reach : 0u;
    out["seconds"] = d ? d->seconds : 0u;
    out["hold"] = d ? d->hold : 0u;
    out["status"] = d ? str(core::kWildStatusIds[size_t(d->status)]) : godot::String();
    out["added"] = added;
    if (!d) return out;
    std::vector<uint32_t> more;
    hunt->session()->place(farm_, *shop_data_, *hunt_data_, *growth_, item, more);
    out["index"] = int64_t(hunt->session()->ground.size()) - 1;
    for (uint32_t i : more) added.push_back(i);
    save();
    return out;
}

godot::Dictionary FarmCore::finish_hunt(HuntCore* hunt, const godot::PackedInt32Array& keep) {
    godot::Dictionary out;
    godot::Array events, arrived;
    out["refusal"] = "no_hunt";
    out["events"] = events;
    out["arrived"] = arrived;
    if (!hunt || !hunt_token_ || hunt->token() != hunt_token_ || !hunt->session() || !growth_) return out;
    std::vector<uint32_t> positions;
    for (int64_t k = 0; k < keep.size(); k++) {
        if (keep[k] < 0) {
            out["refusal"] = "bad_keep";
            return out;
        }
        positions.push_back(uint32_t(keep[k]));
    }
    const std::vector<std::string> before = species_now();
    std::vector<core::Event> happened;
    const core::FinishRefusal r = core::finish_hunt(farm_, *growth_, *hunt->session(), positions, happened);
    if (r == core::FinishRefusal::BadKeep) {
        out["refusal"] = "bad_keep";
        return out;
    }
    if (r == core::FinishRefusal::OverCapacity) {
        out["refusal"] = "over_capacity";
        return out;
    }
    hunt_token_ = 0;
    paused_ = false;
    mail_home(happened);
    out["refusal"] = "";
    for (const core::Event& e : happened) {
        godot::Dictionary one;
        one["kind"] = event_name(e.kind);
        one["digimon"] = e.digimon;
        one["id"] = str(e.id);
        one["species"] = str(e.species);
        events.push_back(one);
        if (e.kind == core::EventKind::Caught) arrived.push_back(e.digimon);
    }
    emit_events(happened, before);
    save();
    emit_signal("snapshot_updated", snapshot());
    return out;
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
    ClassDB::bind_method(D_METHOD("set_time_scale", "value"), &FarmCore::set_time_scale);
    ClassDB::bind_method(D_METHOD("get_time_scale"), &FarmCore::get_time_scale);
    ClassDB::bind_method(D_METHOD("skip"), &FarmCore::skip);
    ClassDB::bind_method(D_METHOD("stop_skip"), &FarmCore::stop_skip);
    ClassDB::bind_method(D_METHOD("skipping"), &FarmCore::skipping);
    ClassDB::bind_method(D_METHOD("set_paused", "value"), &FarmCore::set_paused);
    ClassDB::bind_method(D_METHOD("get_paused"), &FarmCore::get_paused);
    ClassDB::bind_method(D_METHOD("start_new"), &FarmCore::start_new);
    ClassDB::bind_method(D_METHOD("start", "save_dir"), &FarmCore::start);
    ClassDB::bind_method(D_METHOD("peek", "save_dir"), &FarmCore::peek);
    ClassDB::bind_method(D_METHOD("save"), &FarmCore::save);
    ClassDB::bind_method(D_METHOD("start_new_game", "save_dir"), &FarmCore::start_new_game);
    ClassDB::bind_method(D_METHOD("delete_save", "save_dir"), &FarmCore::delete_save);
    ClassDB::bind_method(D_METHOD("copy_save", "from", "to"), &FarmCore::copy_save);
    ClassDB::bind_method(D_METHOD("recover_save", "save_dir"), &FarmCore::recover_save);
    ClassDB::bind_method(D_METHOD("last_error"), &FarmCore::last_error);
    ClassDB::bind_method(D_METHOD("snapshot"), &FarmCore::snapshot);
    ClassDB::bind_method(D_METHOD("feed", "digimon"), &FarmCore::feed);
    ClassDB::bind_method(D_METHOD("clean", "digimon"), &FarmCore::clean);
    ClassDB::bind_method(D_METHOD("clean_cage", "cage"), &FarmCore::clean_cage);
    ClassDB::bind_method(D_METHOD("let_go_refusal", "digimon"), &FarmCore::let_go_refusal);
    ClassDB::bind_method(D_METHOD("let_go", "digimon"), &FarmCore::let_go);
    ClassDB::bind_method(D_METHOD("feed_protein", "digimon"), &FarmCore::feed_protein);
    ClassDB::bind_method(D_METHOD("cure", "digimon", "item"), &FarmCore::cure);
    ClassDB::bind_method(D_METHOD("pet", "digimon"), &FarmCore::pet);
    ClassDB::bind_method(D_METHOD("care_options", "digimon"), &FarmCore::care_options);
    ClassDB::bind_method(D_METHOD("advance", "delta"), &FarmCore::advance);
    ClassDB::bind_method(D_METHOD("set_growth_json", "evolutions", "facilities", "rules"), &FarmCore::set_growth_json);
    ClassDB::bind_method(D_METHOD("train", "digimon", "facility"), &FarmCore::train);
    ClassDB::bind_method(D_METHOD("preview", "digimon", "facility"), &FarmCore::preview);
    ClassDB::bind_method(D_METHOD("guide", "digimon", "species"), &FarmCore::guide);
    ClassDB::bind_method(D_METHOD("facilities"), &FarmCore::facilities);
    ClassDB::bind_method(D_METHOD("set_battle_json", "battle", "titles"), &FarmCore::set_battle_json);
    ClassDB::bind_method(D_METHOD("offers"), &FarmCore::offers);
    ClassDB::bind_method(D_METHOD("can_enter", "offer", "team"), &FarmCore::can_enter);
    ClassDB::bind_method(D_METHOD("begin_battle", "offer", "team", "strategies"), &FarmCore::begin_battle);
    ClassDB::bind_method(D_METHOD("finish_battle", "battle"), &FarmCore::finish_battle);
    ClassDB::bind_method(D_METHOD("team_code", "team", "strategies"), &FarmCore::team_code);
    ClassDB::bind_method(D_METHOD("read_team_code", "code"), &FarmCore::read_team_code);
    ClassDB::bind_method(D_METHOD("can_friend", "team", "code", "field"), &FarmCore::can_friend);
    ClassDB::bind_method(D_METHOD("begin_friend", "team", "strategies", "code", "field"), &FarmCore::begin_friend);
    ClassDB::bind_method(D_METHOD("can_practice", "blue", "red", "field"), &FarmCore::can_practice);
    ClassDB::bind_method(D_METHOD("begin_practice", "blue", "red", "blue_strategies", "red_strategies", "field"),
                         &FarmCore::begin_practice);
    ClassDB::bind_method(D_METHOD("field_marks", "field"), &FarmCore::field_marks);
    ClassDB::bind_method(D_METHOD("abandon_battle", "battle"), &FarmCore::abandon_battle);
    ClassDB::bind_method(D_METHOD("last_battle"), &FarmCore::last_battle);
    ClassDB::bind_method(D_METHOD("replay_battle"), &FarmCore::replay_battle);
    ClassDB::bind_method(D_METHOD("rematch_refusal"), &FarmCore::rematch_refusal);
    ClassDB::bind_method(D_METHOD("rematch"), &FarmCore::rematch);
    ClassDB::bind_method(D_METHOD("begin_event", "offer", "team", "strategies"), &FarmCore::begin_event);
    ClassDB::bind_method(D_METHOD("finish_round", "battle"), &FarmCore::finish_round);
    ClassDB::bind_method(D_METHOD("next_round"), &FarmCore::next_round);
    ClassDB::bind_method(D_METHOD("give_up"), &FarmCore::give_up);
    ClassDB::bind_method(D_METHOD("event_state"), &FarmCore::event_state);
    ClassDB::bind_method(D_METHOD("rest", "digimon"), &FarmCore::rest);
    ClassDB::bind_method(D_METHOD("rest_refusal", "digimon"), &FarmCore::rest_refusal);
    ClassDB::bind_method(D_METHOD("wake", "digimon"), &FarmCore::wake);
    ClassDB::bind_method(D_METHOD("set_hunt_json", "path"), &FarmCore::set_hunt_json);
    ClassDB::bind_method(D_METHOD("gates"), &FarmCore::gates);
    ClassDB::bind_method(D_METHOD("partners"), &FarmCore::partners);
    ClassDB::bind_method(D_METHOD("can_hunt", "gate", "partner"), &FarmCore::can_hunt, DEFVAL(-1));
    ClassDB::bind_method(D_METHOD("begin_hunt", "gate", "partner"), &FarmCore::begin_hunt, DEFVAL(-1));
    ClassDB::bind_method(D_METHOD("finish_hunt", "hunt", "keep"), &FarmCore::finish_hunt);
    ClassDB::bind_method(D_METHOD("set_shop_json", "path"), &FarmCore::set_shop_json);
    ClassDB::bind_method(D_METHOD("shop"), &FarmCore::shop);
    ClassDB::bind_method(D_METHOD("item_record", "id"), &FarmCore::item_record);
    ClassDB::bind_method(D_METHOD("money"), &FarmCore::money);
    ClassDB::bind_method(D_METHOD("cages"), &FarmCore::cages);
    ClassDB::bind_method(D_METHOD("buy_cage", "id"), &FarmCore::buy_cage);
    ClassDB::bind_method(D_METHOD("upgrade_cage", "id"), &FarmCore::upgrade_cage);
    ClassDB::bind_method(D_METHOD("routine"), &FarmCore::routine);
    ClassDB::bind_method(D_METHOD("set_fusions_json", "path"), &FarmCore::set_fusions_json);
    ClassDB::bind_method(D_METHOD("set_pack_fusions", "packs"), &FarmCore::set_pack_fusions);
    ClassDB::bind_method(D_METHOD("album"), &FarmCore::album);
    ClassDB::bind_method(D_METHOD("album_prize"), &FarmCore::album_prize);
    ClassDB::bind_method(D_METHOD("claim_album_prize"), &FarmCore::claim_album_prize);
    ClassDB::bind_method(D_METHOD("fusions"), &FarmCore::fusions);
    ClassDB::bind_method(D_METHOD("can_fuse", "keep", "join"), &FarmCore::can_fuse);
    ClassDB::bind_method(D_METHOD("fuse", "keep", "join"), &FarmCore::fuse);
    ClassDB::bind_method(D_METHOD("training_plan", "digimon"), &FarmCore::training_plan);
    ClassDB::bind_method(D_METHOD("set_training_plan", "digimon", "facility"), &FarmCore::set_training_plan);
    ClassDB::bind_method(D_METHOD("improve_routine", "id"), &FarmCore::improve_routine);
    ClassDB::bind_method(D_METHOD("turn_routine", "id", "on"), &FarmCore::turn_routine);
    ClassDB::bind_method(D_METHOD("place_cage", "id"), &FarmCore::place_cage);
    ClassDB::bind_method(D_METHOD("store_cage", "id"), &FarmCore::store_cage);
    ClassDB::bind_method(D_METHOD("move_home", "digimon", "id"), &FarmCore::move_home);
    ClassDB::bind_method(D_METHOD("buy", "id", "quantity"), &FarmCore::buy);
    ClassDB::bind_method(D_METHOD("kit"), &FarmCore::kit);
    ClassDB::bind_method(D_METHOD("kit_choices"), &FarmCore::kit_choices);
    ClassDB::bind_method(D_METHOD("set_kit", "ids"), &FarmCore::set_kit);
    ClassDB::bind_method(D_METHOD("can_use_item", "hunt", "id", "wild"), &FarmCore::can_use_item);
    ClassDB::bind_method(D_METHOD("use_item", "hunt", "id", "wild"), &FarmCore::use_item);
    ClassDB::bind_method(D_METHOD("can_place_item", "hunt", "id"), &FarmCore::can_place_item);
    ClassDB::bind_method(D_METHOD("place_item", "hunt", "id"), &FarmCore::place_item);
    ClassDB::bind_method(D_METHOD("set_letters_json", "path"), &FarmCore::set_letters_json);
    ClassDB::bind_method(D_METHOD("mail"), &FarmCore::mail);
    ClassDB::bind_method(D_METHOD("mail_due"), &FarmCore::mail_due);
    ClassDB::bind_method(D_METHOD("read_letter", "index"), &FarmCore::read_letter);
    ClassDB::bind_method(D_METHOD("accept_letter", "index"), &FarmCore::accept_letter);
    ClassDB::bind_method(D_METHOD("drop_letter", "index"), &FarmCore::drop_letter);
    ADD_PROPERTY(PropertyInfo(Variant::STRING, "species_json"), "set_species_json", "get_species_json");
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "minutes_per_second"), "set_minutes_per_second", "get_minutes_per_second");
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "time_scale"), "set_time_scale", "get_time_scale");
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "paused"), "set_paused", "get_paused");
    ADD_SIGNAL(godot::MethodInfo("skip_ended", PropertyInfo(Variant::STRING, "kind"), PropertyInfo(Variant::INT, "digimon")));
    ADD_SIGNAL(godot::MethodInfo("snapshot_updated", PropertyInfo(Variant::DICTIONARY, "snapshot")));
    ADD_SIGNAL(godot::MethodInfo("event", PropertyInfo(Variant::STRING, "kind"), PropertyInfo(Variant::INT, "digimon")));
    ADD_SIGNAL(godot::MethodInfo("letter", PropertyInfo(Variant::STRING, "sender")));
    // Sold or fused into another: its place in the farm until now. Before that step's events, which tell the new places.
    ADD_SIGNAL(godot::MethodInfo("left", PropertyInfo(Variant::INT, "digimon")));
    ADD_SIGNAL(godot::MethodInfo("save_failed", PropertyInfo(Variant::STRING, "error")));
    ADD_SIGNAL(godot::MethodInfo("trained", PropertyInfo(Variant::INT, "digimon"), PropertyInfo(Variant::INT, "outcome"),
                                 PropertyInfo(Variant::ARRAY, "gains")));
    ADD_SIGNAL(godot::MethodInfo("evolved", PropertyInfo(Variant::INT, "digimon"), PropertyInfo(Variant::STRING, "from"),
                                 PropertyInfo(Variant::STRING, "to")));
    ADD_SIGNAL(godot::MethodInfo("blocked", PropertyInfo(Variant::INT, "digimon"), PropertyInfo(Variant::STRING, "to")));
    ADD_SIGNAL(godot::MethodInfo("extended", PropertyInfo(Variant::INT, "digimon")));
    ADD_SIGNAL(godot::MethodInfo("lost", PropertyInfo(Variant::INT, "digimon"), PropertyInfo(Variant::STRING, "egg"),
                                 PropertyInfo(Variant::BOOL, "neglected")));
    ADD_SIGNAL(godot::MethodInfo("hatched", PropertyInfo(Variant::INT, "digimon"),
                                 PropertyInfo(Variant::STRING, "species")));
}

}  // namespace remake
