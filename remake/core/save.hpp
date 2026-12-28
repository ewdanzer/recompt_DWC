// The save, v15 (docs/desenho-remake-especies-save.md, "Save v1"; v2 adds growth: docs/desenho-remake-ciclo-treino.md;
// v3 the battle: docs/plano-remake-batalha.md, task 9; v4 the classification: docs/desenho-remake-campeonato.md; v5 the
// items and the kit: docs/desenho-remake-loja.md; v6 the letters: docs/desenho-remake-cartas.md; v7 the health:
// docs/desenho-remake-cuidado-completo.md):
// the farm in JSON with a version, a checksum that only warns, a migration chain, and the load table that picks
// between the save, its backup and a new game. No files here: FarmCore reads and writes them and passes the text.
#pragma once

#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>

#include "farm.hpp"
#include "json.hpp"
#include "species.hpp"

namespace remake::core {

inline constexpr int64_t kSaveVersion = 15;

// One step turns a save of version v (the key) into v + 1; false and `error` when it cannot. The chain sets
// "version" after each step.
using Migrations = std::map<int64_t, std::function<bool(json::Value&, std::string&)>>;
// the real chain: 1 -> 2 (the growth fields), 2 -> 3 (the battle's), 3 -> 4 (the classification), 4 -> 5 (the items),
// 5 -> 6 (the letters), 6 -> 7 (the health)
const Migrations& migrations();

// {"version", "checksum", "data_version", "saved_at", "farm", "last_battle"}; checksum = crc32(write_canonical(save without
// "checksum")), as an integer.
// `last_battle` (record.hpp's, or null) goes beside the farm as it is.
std::string write_save(const Farm&, int64_t data_version, std::string_view saved_at,
                       const json::Value* last_battle = nullptr);

enum class SaveStatus { Ok, EditedOutside, Migrated, Invalid, TooNew };

struct SaveRead {
    SaveStatus status = SaveStatus::Invalid;
    std::optional<Farm> farm;
    int64_t version = 0;  // as found in the file
    std::string saved_at;
    std::optional<json::Value> last_battle;  // as found: it never makes a save invalid (record.hpp reads it)
    std::string error;  // why Invalid or TooNew
};

// In order: broken JSON or no integer "version" -> Invalid; a version above kSaveVersion -> TooNew; the checksum is
// taken on the file as it is; a lower version runs the chain (a missing or failing step -> Invalid); the envelope
// (save.schema.json) and the farm are checked (-> Invalid); then Migrated, EditedOutside or Ok.
SaveRead read_save(std::string_view text, const SpeciesTable&, const Migrations& = migrations());

enum class LoadOutcome { NewGame, Loaded, LoadedEdited, Migrated, RestoredBackup, BothBroken };

struct LoadPlan {
    LoadOutcome outcome = LoadOutcome::NewGame;
    Farm farm;             // what to play
    std::string saved_at;  // of the save that was loaded; "" for a new game
    std::optional<json::Value> last_battle;  // the loaded save's, not checked
    bool keep_main = false;    // put the main save aside (farm.broken-<n>.json) before anything writes over it
    bool keep_backup = false;  // the same for the backup
    std::optional<int64_t> copy_before_migration;  // write farm.v<N>.json (once) from the main save's bytes
    std::string error;                             // what was wrong with what was set aside
};

// The design's load table. main/backup: the file's text, or nullopt when there is no file. The backup is only read
// when the main save cannot be played.
LoadPlan plan_load(std::optional<std::string_view> main, std::optional<std::string_view> backup,
                   const SpeciesTable&, const Migrations& = migrations());

}  // namespace remake::core
