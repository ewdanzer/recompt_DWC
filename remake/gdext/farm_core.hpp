// FarmCore: the remake's own farm (remake/core/) as a Godot node, in place of OracleBridge
// (docs/plano-remake-cuidado.md, task 6). The clock runs on the frame's delta, at most 60 minutes a frame.
// It keeps the save's files (docs/desenho-remake-especies-save.md, "Save v1"): farm.json, its backup farm.bak.json,
// the broken ones set aside as farm.broken-<n>.json and the copy farm.v<N>.json made before a migration.
#pragma once

#include <optional>
#include <string>

#include <godot_cpp/classes/node.hpp>
#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/string.hpp>

#include "farm.hpp"
#include "farm_json.hpp"
#include "growth_data.hpp"
#include "save.hpp"
#include "species.hpp"

namespace remake {

class FarmCore : public godot::Node {
    GDCLASS(FarmCore, godot::Node)

public:
    void set_species_json(const godot::String& path);
    // The base layer's growth files (remake-extract's data/evolutions.json, facilities.json, rules.json), loaded over
    // the species table. Missing or refused (no ROM yet), training and evolution are off: train and preview answer
    // "no_data", the guide has no paths, and the care goes on.
    void set_growth_json(const godot::String& evolutions, const godot::String& facilities, const godot::String& rules);
    godot::String get_species_json() const { return species_json_; }
    void set_minutes_per_second(double value) { minutes_per_second_ = value > 0.0 ? value : 0.0; }
    double get_minutes_per_second() const { return minutes_per_second_; }
    void set_paused(bool value) { paused_ = value; }
    bool get_paused() const { return paused_; }

    void start_new();                    // the new game's farm (remake/data/remake/new_game.json), no save
    // The load table over save_dir's farm.json and farm.bak.json; sets aside what it is told to, then plays. Returns
    // {"outcome": "new_game"|"loaded"|"loaded_edited"|"migrated"|"restored_backup"|"both_broken", "saved_at",
    // "day" (from 1), "minute_of_day"}. From then on save() and the autosave write to save_dir.
    godot::Dictionary start(const godot::String& save_dir);
    godot::Dictionary peek(const godot::String& save_dir);  // start's summary, touching nothing; {"outcome": "new_game"}
    bool save();  // farm.json.tmp, then farm.json -> farm.bak.json, then .tmp -> farm.json; false without a save_dir
    void start_new_game(const godot::String& save_dir);  // farm.json becomes the backup; the new game; save()
    godot::String last_error() const { return last_error_; }
    godot::Dictionary snapshot() const;  // OracleBridge's keys ("frame" is -1), the stock and the care fields
    godot::String feed(int digimon);     // "" or the refusal: "no_food", "full", "no_such_digimon"
    godot::String clean(int digimon);    // "" or "nothing_to_clean", "no_such_digimon"
    void advance(double delta);          // what _process does with the frame's delta
    // A training session (docs/desenho-remake-ciclo-treino.md, "Treino"): {"refusal": "" or "no_such_digimon",
    // "no_such_facility", "no_training", "is_egg", "unwell", "too_weak", "no_data"; "outcome": 0..2 or -1 (failed);
    // "gains": [{"category", "amount"}]; "effects": [{"kind", "amount"}]}. Emits trained.
    godot::Dictionary train(int digimon, const godot::String& facility);
    // What train can do, changing nothing: {"refusal", "outcomes": [{"weight", "gains": [{"category", "low",
    // "high"}]}], "fail_weight", "effects": [{"kind", "low", "high"}]}.
    godot::Dictionary preview(int digimon, const godot::String& facility) const;
    // The evolution guide's cards of `species` ("" = the Digimon's own) with the Digimon's values: {"species",
    // "deadline": {"day" (from 1), "minute_of_day"} or null, "paths": [{"to", "name", "sprite_base", "seen",
    // "is_default", "taken", "needs_rank" (or null), "requirements": [{"kind", "what", "value" (or null), "current",
    // "met"}]}]}.
    godot::Dictionary guide(int digimon, const godot::String& species) const;
    // The farm's facilities in its order: [{"id", "name" (the id when the base layer does not know it), "level",
    // "trains"}].
    godot::Array facilities() const;

    void _process(double delta) override;

protected:
    static void _bind_methods();

private:
    // The generic event signal for every event, and the growth signals (evolved, blocked, extended, lost, hatched,
    // trained). `before` is each Digimon's species before the events, for evolved's "from".
    void emit_events(const std::vector<core::Event>& events, std::vector<std::string> before = {});
    std::vector<std::string> species_now() const;
    void reload_growth();  // over the current table, from the growth texts
    void entered();        // Farm::enter after a farm comes in, with its events
    core::LoadPlan plan(const godot::String& save_dir);  // reads the two files (over 4 MiB: broken, unread)
    void set_aside(const godot::String& from);           // to farm.broken-<n>.json, the lowest free n from 1
    godot::Dictionary summary(const core::LoadPlan&) const;
    bool fail(const std::string& error);  // last_error_, the save_failed signal; false

    const core::SpeciesTable& table();  // the base layer at species_json over the compiled-in remake layer

    godot::String species_json_;
    std::optional<core::SpeciesTable> table_;
    std::optional<std::string> evolutions_text_, facilities_text_, rules_text_;  // nullopt: not given or missing
    std::optional<core::GrowthData> growth_;
    godot::String last_error_;
    godot::String save_dir_;  // "" when the farm does not save (tests, --offline)
    double minutes_per_second_ = 4.8;  // 12.5 frames a minute at 60 frames a second, as the original
    bool paused_ = false;
    bool started_ = false;
    double pending_ = 0.0;  // minutes due and not played yet (the fraction); at most 60
    core::Farm farm_;
};

}  // namespace remake
