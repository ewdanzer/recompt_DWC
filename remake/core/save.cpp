#include "save.hpp"

#include "farm_json.hpp"
#include "schema.hpp"

namespace remake::core {

namespace {

uint32_t checksum_of(json::Value save) {
    save.erase("checksum");
    return json::crc32(json::write_canonical(save));
}

SaveRead invalid(SaveRead r, std::string error) {
    r.status = SaveStatus::Invalid;
    r.farm.reset();
    r.error = std::move(error);
    return r;
}

}  // namespace

const Migrations& migrations() {
    static const Migrations chain;  // v1 is the first version
    return chain;
}

std::string write_save(const Farm& farm, int64_t data_version, std::string_view saved_at) {
    json::Value save = json::Value::object();
    save.set("version", kSaveVersion);
    save.set("data_version", data_version);
    save.set("saved_at", std::string(saved_at));
    save.set("farm", farm_to_json(farm));
    json::Value out = json::Value::object();  // the checksum second, after the version, for whoever opens the file
    out.set("version", kSaveVersion);
    out.set("checksum", int64_t(checksum_of(save)));
    for (const auto& [key, value] : save.members()) out.set(key, value);
    return json::write(out);
}

SaveRead read_save(std::string_view text, const SpeciesTable& table, const Migrations& chain) {
    SaveRead r;
    json::ParseError parse_error;
    std::optional<json::Value> save = json::parse(text, &parse_error);
    if (!save)
        return invalid(r, "line " + std::to_string(parse_error.line) + " column " +
                              std::to_string(parse_error.column) + ": " + parse_error.message);
    const json::Value* version = save->find("version");
    if (!version || version->type() != json::Value::Type::Int || version->as_int() < 0)
        return invalid(r, "no version");
    r.version = version->as_int();
    if (r.version > kSaveVersion) {
        r.status = SaveStatus::TooNew;
        r.error = "version " + std::to_string(r.version) + " is newer than this game's " +
                  std::to_string(kSaveVersion);
        return r;
    }
    const json::Value* sum = save->find("checksum");
    const bool sum_ok = sum && sum->type() == json::Value::Type::Int && sum->as_int() == int64_t(checksum_of(*save));

    bool migrated = false;
    for (int64_t v = r.version; v < kSaveVersion; v++) {
        const auto step = chain.find(v);
        if (step == chain.end()) return invalid(r, "no migration from version " + std::to_string(v));
        std::string error;
        if (!step->second(*save, error))
            return invalid(r, "migration from version " + std::to_string(v) + ": " + error);
        save->set("version", v + 1);
        migrated = true;
    }

    std::string error;
    const auto schema = Schema::builtin("save", error);
    if (!schema) return invalid(r, error);
    if (const auto errors = schema->validate(*save); !errors.empty()) return invalid(r, "save: " + describe(errors));
    r.saved_at = save->find("saved_at")->as_string();
    r.farm = farm_from_json(*save->find("farm"), table, error);
    if (!r.farm) return invalid(r, error);
    r.status = migrated ? SaveStatus::Migrated : sum_ok ? SaveStatus::Ok : SaveStatus::EditedOutside;
    return r;
}

LoadPlan plan_load(std::optional<std::string_view> main, std::optional<std::string_view> backup,
                   const SpeciesTable& table, const Migrations& chain) {
    LoadPlan plan;
    if (main) {
        const SaveRead r = read_save(*main, table, chain);
        if (r.farm) {
            plan.farm = *r.farm;
            plan.saved_at = r.saved_at;
            switch (r.status) {
                case SaveStatus::Ok: plan.outcome = LoadOutcome::Loaded; break;
                case SaveStatus::EditedOutside: plan.outcome = LoadOutcome::LoadedEdited; break;
                default:
                    plan.outcome = LoadOutcome::Migrated;
                    plan.copy_before_migration = r.version;
                    break;
            }
            return plan;
        }
        plan.keep_main = true;
        plan.error = "farm.json: " + r.error;
    }
    if (backup) {
        const SaveRead r = read_save(*backup, table, chain);
        if (r.farm) {
            plan.outcome = LoadOutcome::RestoredBackup;
            plan.farm = *r.farm;
            plan.saved_at = r.saved_at;
            return plan;
        }
        plan.keep_backup = true;
        plan.error += (plan.error.empty() ? "" : "; ") + std::string("farm.bak.json: ") + r.error;
    }
    std::string error;
    const std::optional<Farm> fresh = new_game(table, error);
    if (fresh) plan.farm = *fresh;
    else plan.error += (plan.error.empty() ? "" : "; ") + error;
    plan.outcome = plan.keep_main || plan.keep_backup ? LoadOutcome::BothBroken : LoadOutcome::NewGame;
    return plan;
}

}  // namespace remake::core
