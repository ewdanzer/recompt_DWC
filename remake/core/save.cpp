#include "save.hpp"

#include <algorithm>
#include <set>

#include "data_files.hpp"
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

// v1 -> v2 (docs/desenho-remake-ciclo-treino.md, "Save v2"): hunger_clock is stage_clock, the growth fields start at
// 0 (no clamp into the species' ranges), the farm gets the new game's facilities, rank and generator, no early check
// yet, and the guide has seen the species on the farm.
bool v1_to_v2(json::Value& save, std::string& error) {
    const json::Value* old_farm = save.find("farm");
    const json::Value* old_list = old_farm ? old_farm->find("digimon") : nullptr;
    if (!old_list || old_list->type() != json::Value::Type::Array) {
        error = "no farm.digimon list";
        return false;
    }
    const auto fresh = json::parse(data_file("remake/new_game.json"));
    if (!fresh) {
        error = "new_game.json does not parse";
        return false;
    }
    json::Value farm = *old_farm;
    json::Value list = json::Value::array();
    json::Value seen = json::Value::array();
    std::set<std::string> seen_ids;
    for (const json::Value& old : old_list->items()) {
        if (old.type() != json::Value::Type::Object) {
            error = "a Digimon that is not an object";
            return false;
        }
        json::Value d = json::Value::object();
        for (const auto& [key, value] : old.members()) d.set(key == "hunger_clock" ? "stage_clock" : key, value);
        json::Value affinity = json::Value::object();
        for (const char* id : {"virus", "vaccine", "data", "dragon", "beast", "aquatic", "bird", "machine", "holy",
                               "insect_plant", "dark"})
            affinity.set(id, int64_t(0));
        d.set("affinity", affinity);
        json::Value ap = json::Value::object();
        for (const char* id : {"heat", "cold", "thunder", "light", "darkness"}) ap.set(id, int64_t(0));
        d.set("ap", ap);
        for (const char* key : {"generation", "care_mistakes", "battles", "wins", "renown", "fatigue"})
            d.set(key, int64_t(0));
        d.set("deadline_extended", false);
        d.set("deadline_override", int64_t(0));
        d.set("hatch_at", int64_t(0));
        if (const json::Value* species = old.find("species");
            species && species->type() == json::Value::Type::String && seen_ids.insert(species->as_string()).second)
            seen.push(species->as_string());
        list.push(d);
    }
    farm.set("digimon", list);
    for (const char* key : {"facilities", "rank", "rng"}) farm.set(key, *fresh->find(key));
    json::Value guide = json::Value::object();
    guide.set("seen", seen);
    guide.set("paths", json::Value::array());
    farm.set("guide", guide);
    save.set("farm", farm);
    return true;
}

// v2 -> v3 (docs/plano-remake-batalha.md, task 9): fatigue is stress (at most 100), every Digimon gets the SP and the
// nature of the new game's first one (decision 5: a migration sees only the JSON, not the species), none rests, and
// no title has been won.
bool v2_to_v3(json::Value& save, std::string& error) {
    const json::Value* old_farm = save.find("farm");
    const json::Value* old_list = old_farm ? old_farm->find("digimon") : nullptr;
    if (!old_list || old_list->type() != json::Value::Type::Array) {
        error = "no farm.digimon list";
        return false;
    }
    const auto fresh = json::parse(data_file("remake/new_game.json"));
    const json::Value* first = fresh ? fresh->find("digimon") : nullptr;
    if (!first || first->items().empty()) {
        error = "new_game.json has no Digimon";
        return false;
    }
    const json::Value& model = first->items()[0];
    json::Value farm = *old_farm;
    json::Value list = json::Value::array();
    for (const json::Value& old : old_list->items()) {
        if (old.type() != json::Value::Type::Object) {
            error = "a Digimon that is not an object";
            return false;
        }
        json::Value d = json::Value::object();
        for (const auto& [key, value] : old.members()) {
            if (key != "fatigue") d.set(key, value);
            else d.set("stress", value.type() == json::Value::Type::Int
                                     ? json::Value(std::clamp<int64_t>(value.as_int(), 0, 100))
                                     : value);
        }
        for (const char* key : {"sp", "nature"}) d.set(key, *model.find(key));
        d.set("resting", false);
        list.push(d);
    }
    farm.set("digimon", list);
    farm.set("titles_won", json::Value::array());
    save.set("farm", farm);
    return true;
}

// v3 -> v4 (invented: docs/desenho-remake-campeonato.md, "Save v4"): the classification; a farm already at rank 4 or
// past has the preliminaries' (ov008:0x02114B48 gives it on reaching rank 4).
bool v3_to_v4(json::Value& save, std::string& error) {
    const json::Value* old_farm = save.find("farm");
    const json::Value* rank = old_farm ? old_farm->find("rank") : nullptr;
    if (!rank || rank->type() != json::Value::Type::Int) {
        error = "no farm.rank";
        return false;
    }
    json::Value farm = *old_farm;
    farm.set("classification", int64_t(rank->as_int() >= 4 ? 1 : 0));
    save.set("farm", farm);
    return true;
}

// v4 -> v5 (invented: docs/desenho-remake-loja.md, "Save"): the new game's items and kit.
bool v4_to_v5(json::Value& save, std::string& error) {
    const json::Value* old_farm = save.find("farm");
    if (!old_farm || old_farm->type() != json::Value::Type::Object) {
        error = "no farm";
        return false;
    }
    const auto fresh = json::parse(data_file("remake/new_game.json"));
    if (!fresh) {
        error = "new_game.json does not parse";
        return false;
    }
    json::Value farm = *old_farm;
    for (const char* key : {"items", "kit"}) farm.set(key, *fresh->find(key));
    save.set("farm", farm);
    return true;
}

// v5 -> v6 (invented: docs/desenho-remake-cartas.md, "Save"): the new game's letters.
bool v5_to_v6(json::Value& save, std::string& error) {
    const json::Value* old_farm = save.find("farm");
    if (!old_farm || old_farm->type() != json::Value::Type::Object) {
        error = "no farm";
        return false;
    }
    const auto fresh = json::parse(data_file("remake/new_game.json"));
    if (!fresh) {
        error = "new_game.json does not parse";
        return false;
    }
    json::Value farm = *old_farm;
    farm.set("mail", *fresh->find("mail"));
    save.set("farm", farm);
    return true;
}

// v6 -> v7 (docs/desenho-remake-cuidado-completo.md, "Dados e save"): the renown is the bond and the stress the fatigue
// (the record's +0x20 and +0x48); the health's fields start at 0.
bool v6_to_v7(json::Value& save, std::string& error) {
    const json::Value* old_farm = save.find("farm");
    const json::Value* old_list = old_farm ? old_farm->find("digimon") : nullptr;
    if (!old_list || old_list->type() != json::Value::Type::Array) {
        error = "no farm.digimon list";
        return false;
    }
    json::Value farm = *old_farm;
    json::Value list = json::Value::array();
    for (const json::Value& old : old_list->items()) {
        if (old.type() != json::Value::Type::Object) {
            error = "a Digimon that is not an object";
            return false;
        }
        if (!old.find("renown")) {  // not a v6 Digimon: the farm's schema says what is wrong with it
            list.push(old);
            continue;
        }
        json::Value d = json::Value::object();
        for (const auto& [key, value] : old.members())
            d.set(key == "renown" ? "bond" : key == "stress" ? "fatigue" : key, value);
        for (const char* key : {"stress", "boost", "protein_bites", "protein_on_floor", "food_age", "since_dirty",
                                "untreated", "starving", "dying", "petting"})
            d.set(key, int64_t(0));
        list.push(d);
    }
    farm.set("digimon", list);
    save.set("farm", farm);
    return true;
}

// v7 -> v8 (docs/desenho-remake-fazenda.md, "Dados e save"): the kinds 35 and 36 had the wrong names (the Waiting Room and
// the lid, which is no cage); every cage is on the plot and every Digimon in the Waiting Room.
bool v7_to_v8(json::Value& save, std::string& error) {
    const json::Value* old_farm = save.find("farm");
    if (!old_farm || old_farm->type() != json::Value::Type::Object) {
        error = "no farm";
        return false;
    }
    json::Value farm = *old_farm;
    const auto each = [&](const char* key, const auto& change) {
        const json::Value* old = farm.find(key);
        if (!old || old->type() != json::Value::Type::Array) return;  // the farm's schema says what is wrong
        json::Value list = json::Value::array();
        for (json::Value v : old->items())
            if (v.type() != json::Value::Type::Object || change(v)) list.push(v);
        farm.set(key, list);
    };
    const auto add = [](json::Value& v, const char* key, json::Value value) {
        if (!v.find(key)) v.set(key, std::move(value));
    };
    const std::string room(kWaitingRoom);
    each("facilities", [&](json::Value& v) {
        const json::Value* id = v.find("id");
        const std::string name = id && id->type() == json::Value::Type::String ? id->as_string() : "";
        if (name == "mini_mountain") return false;
        if (name == "mini_ice") v.set("id", room);
        add(v, "placed", true);
        return true;
    });
    each("waste", [&](json::Value& v) {
        add(v, "cage", room);
        return true;
    });
    each("digimon", [&](json::Value& v) {
        add(v, "home", room);
        for (const char* key : {"crowded", "cramped", "lonely", "company", "exposed"}) add(v, key, int64_t(0));
        return true;
    });
    save.set("farm", farm);
    return true;
}

// v8 -> v9 (docs/desenho-remake-heranca.md, "Save v9"): nobody has a legacy yet.
bool v8_to_v9(json::Value& save, std::string& error) {
    const json::Value* old_farm = save.find("farm");
    const json::Value* old_list = old_farm ? old_farm->find("digimon") : nullptr;
    if (!old_list || old_list->type() != json::Value::Type::Array) {
        error = "no farm.digimon list";
        return false;
    }
    json::Value farm = *old_farm;
    json::Value list = json::Value::array();
    for (json::Value d : old_list->items()) {
        if (d.type() == json::Value::Type::Object) {  // else the farm's schema says what is wrong
            json::Value legacy = json::Value::array();
            for (size_t k = 0; k < Digimon{}.legacy.size(); k++) legacy.push(int64_t(0));
            d.set("legacy", legacy);
            d.set("legacy_sp", int64_t(0));
        }
        list.push(d);
    }
    farm.set("digimon", list);
    save.set("farm", farm);
    return true;
}

// v9 -> v10 (docs/desenho-remake-personalidade.md, "Save v10"): nobody has a personality yet.
bool v9_to_v10(json::Value& save, std::string& error) {
    const json::Value* old_farm = save.find("farm");
    const json::Value* old_list = old_farm ? old_farm->find("digimon") : nullptr;
    if (!old_list || old_list->type() != json::Value::Type::Array) {
        error = "no farm.digimon list";
        return false;
    }
    json::Value farm = *old_farm;
    json::Value list = json::Value::array();
    for (json::Value d : old_list->items()) {
        if (d.type() == json::Value::Type::Object)  // else the farm's schema says what is wrong
            for (const char* key : {"fierce", "gentle"}) d.set(key, int64_t(0));
        list.push(d);
    }
    farm.set("digimon", list);
    save.set("farm", farm);
    return true;
}

// v10 -> v11 (docs/desenho-remake-rotina.md, "Onde"): no machines yet.
bool v10_to_v11(json::Value& save, std::string& error) {
    const json::Value* old_farm = save.find("farm");
    if (!old_farm || old_farm->type() != json::Value::Type::Object) {
        error = "no farm";
        return false;
    }
    json::Value farm = *old_farm;
    json::Value routine = json::Value::object();
    for (const char* key : {"feeder", "cleaner"}) routine.set(key, int64_t(0));
    farm.set("routine", routine);
    save.set("farm", farm);
    return true;
}

// v11 -> v12 (docs/desenho-remake-treinador.md, "Onde"): no trainer and no plans yet.
bool v11_to_v12(json::Value& save, std::string& error) {
    const json::Value* old_farm = save.find("farm");
    const json::Value* old_list = old_farm ? old_farm->find("digimon") : nullptr;
    const json::Value* old_routine = old_farm ? old_farm->find("routine") : nullptr;
    if (!old_list || old_list->type() != json::Value::Type::Array || !old_routine ||
        old_routine->type() != json::Value::Type::Object) {
        error = "no farm.digimon list or no farm.routine";
        return false;
    }
    json::Value farm = *old_farm;
    json::Value list = json::Value::array();
    for (json::Value d : old_list->items()) {
        if (d.type() == json::Value::Type::Object) d.set("plan", std::string());  // else the farm's schema tells
        list.push(d);
    }
    json::Value routine = *old_routine;
    routine.set("trainer", int64_t(0));
    farm.set("digimon", list);
    farm.set("routine", routine);
    save.set("farm", farm);
    return true;
}

// v12 -> v13 (docs/desenho-remake-rotina.md, "Ligar e desligar"): every machine is on.
bool v12_to_v13(json::Value& save, std::string& error) {
    const json::Value* old_farm = save.find("farm");
    const json::Value* old_routine = old_farm ? old_farm->find("routine") : nullptr;
    if (!old_routine || old_routine->type() != json::Value::Type::Object) {
        error = "no farm.routine";
        return false;
    }
    json::Value farm = *old_farm;
    json::Value routine = *old_routine;
    routine.set("off", json::Value::array());
    farm.set("routine", routine);
    save.set("farm", farm);
    return true;
}

bool v13_to_v14(json::Value& save, std::string& error) {
    const json::Value* old_farm = save.find("farm");
    const json::Value* old_guide = old_farm ? old_farm->find("guide") : nullptr;
    if (!old_guide || old_guide->type() != json::Value::Type::Object) {
        error = "no farm.guide";
        return false;
    }
    json::Value farm = *old_farm;
    json::Value guide = *old_guide;
    guide.set("prizes", int64_t(0));  // a farm that is far already takes them now
    farm.set("guide", guide);
    save.set("farm", farm);
    return true;
}

// v14 -> v15 (docs/desenho-remake-ordens.md, "Rever depois de fechar"): the last battle may ride beside the farm; a
// farm of before has none.
bool v14_to_v15(json::Value&, std::string&) { return true; }

}  // namespace

const Migrations& migrations() {
    static const Migrations chain = {{1, v1_to_v2}, {2, v2_to_v3}, {3, v3_to_v4}, {4, v4_to_v5}, {5, v5_to_v6},
                                     {6, v6_to_v7}, {7, v7_to_v8}, {8, v8_to_v9}, {9, v9_to_v10},
                                     {10, v10_to_v11}, {11, v11_to_v12}, {12, v12_to_v13}, {13, v13_to_v14},
                                     {14, v14_to_v15}};
    return chain;
}

std::string write_save(const Farm& farm, int64_t data_version, std::string_view saved_at,
                       const json::Value* last_battle) {
    json::Value save = json::Value::object();
    save.set("version", kSaveVersion);
    save.set("data_version", data_version);
    save.set("saved_at", std::string(saved_at));
    save.set("farm", farm_to_json(farm));
    if (last_battle) save.set("last_battle", *last_battle);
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
    if (const json::Value* battle = save->find("last_battle")) r.last_battle = *battle;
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
            plan.last_battle = r.last_battle;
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
            plan.last_battle = r.last_battle;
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
