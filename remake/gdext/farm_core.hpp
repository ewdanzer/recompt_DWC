// FarmCore: the remake's own farm (remake/core/) as a Godot node, in place of OracleBridge
// (docs/plano-remake-cuidado.md, task 6). The clock runs on the frame's delta, at most 60 minutes a frame.
// It keeps the save's files (docs/desenho-remake-especies-save.md, "Save v1"): farm.json, its backup farm.bak.json,
// the broken ones set aside as farm.broken-<n>.json and the copy farm.v<N>.json made before a migration.
#pragma once

#include <memory>
#include <optional>
#include <string>

#include <godot_cpp/classes/node.hpp>
#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/packed_int32_array.hpp>
#include <godot_cpp/variant/packed_string_array.hpp>
#include <godot_cpp/variant/string.hpp>

#include "battle_core.hpp"
#include "battle_data.hpp"
#include "events.hpp"
#include "farm.hpp"
#include "farm_json.hpp"
#include "fusion.hpp"
#include "growth_data.hpp"
#include "hunt_core.hpp"
#include "hunt_data.hpp"
#include "mail.hpp"
#include "record.hpp"
#include "save.hpp"
#include "shop.hpp"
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
    // The player's speed over minutes_per_second (0 to 8; 0 stops the farm). The hunt's own clock does not follow it.
    void set_time_scale(double value);
    double get_time_scale() const { return time_scale_; }
    // Runs fast, whatever time_scale says, to the exact minute of the next thing worth a look (stops_skip), and tells
    // it in skip_ended(kind, digimon). Pausing the farm or stop_skip() ends it with the kind "". False when it cannot.
    bool skip();
    void stop_skip();
    bool skipping() const { return skipping_; }
    void set_paused(bool value) { paused_ = value; }
    bool get_paused() const { return paused_; }

    void start_new();                    // the new game's farm (remake/data/remake/new_game.json), no save
    // The load table over save_dir's farm.json and farm.bak.json; sets aside what it is told to, then plays. Returns
    // {"outcome": "new_game"|"loaded"|"loaded_edited"|"migrated"|"restored_backup"|"both_broken", "saved_at",
    // "day" (from 1), "minute_of_day", "money", "species" (the Digimon's IDs)}. From then on save() and the autosave write to save_dir.
    godot::Dictionary start(const godot::String& save_dir);
    godot::Dictionary peek(const godot::String& save_dir);  // start's summary, touching nothing; {"outcome": "new_game"}
    bool save();  // farm.json.tmp, then farm.json -> farm.bak.json, then .tmp -> farm.json; false without a save_dir
    // farm.json becomes the backup, and a copy waits (recover_save); the new game; save(). false, with nothing done, when
    // the save there could not be kept.
    bool start_new_game(const godot::String& save_dir);
    // The care of a save's files (invented: docs/desenho-remake-conforto.md, "Apagar, copiar e recuperar"). A save a new
    // game replaces, or a deleted one, waits in farm.replaced.json (the last; older ones in farm.replaced-<n>.json). Each answers whether it was done;
    // when it was not, last_error says why.
    bool delete_save(const godot::String& save_dir);
    bool copy_save(const godot::String& from, const godot::String& to);  // only to a folder with no save, broken or not
    bool recover_save(const godot::String& save_dir);  // the waiting one and the save, if any, change places
    godot::String last_error() const { return last_error_; }
    godot::Dictionary snapshot() const;  // OracleBridge's keys ("frame" is -1), the stock and the care fields
    godot::String feed(int digimon);     // "" or the refusal: "no_food", "full", "rotten", "no_such_digimon"
    godot::String clean(int digimon);    // "" or "nothing_to_clean", "no_such_digimon"
    godot::String clean_cage(const godot::String& cage);  // the same by the cage's ID, also with nobody there
    // It leaves the farm for good, for nothing (docs/desenho-remake-fazenda.md, "Despedir-se"): saved at once, and
    // left(digimon). "busy" in a battle, an event or a hunt; "last_digimon"; "no_such_digimon".
    godot::String let_go(int digimon);
    godot::String let_go_refusal(int digimon) const;
    // The care items (docs/desenho-remake-cuidado-completo.md). feed_protein: "" or "no_item", "full", "rotten",
    // "no_such_digimon"; pet: "" or "is_egg", "resting", "busy", "no_such_digimon"; cure with "bandage" or "medicine":
    // {"refusal": "" or "is_egg", "not_needed", "no_item", "no_such_digimon"; "worked"}.
    godot::String feed_protein(int digimon);
    godot::String pet(int digimon);
    godot::Dictionary cure(int digimon, const godot::String& item);
    // What the care panel offers: {"bandage", "medicine", "protein", "pet"}, each {"count", "refusal", "chance"}.
    godot::Dictionary care_options(int digimon) const;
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
    // The farm's facilities on the plot in its order: [{"id", "name" (the id when the base layer does not know it), "level",
    // "trains"}].
    godot::Array facilities() const;

    // The base layer's battle files (remake-extract's data/battle.json, titles.json; docs/plano-remake-batalha.md,
    // task 16), over the species table. Missing or refused, offers() is empty and last_error says why.
    void set_battle_json(const godot::String& battle, const godot::String& titles);
    // Today's offers (titles.hpp): [{"id", "title", "name", "fee", "prize", "team_size", "opponents", "min_stage",
    // "max_stage", "field", "won_this_year", "team" (the Digimon that may go now, in farm order, up to team_size),
    // "refusal" (that team's, "" when it can enter), "rivals": [{"species", "name", "sprite_base"}]}].
    godot::Array offers();
    // "" or the refusal in lower case: "no_data", "no_such_offer", "not_today", "closed", "no_team", "too_many",
    // "repeated", "no_such_digimon", "is_egg", "unwell", "resting", "stage", "no_battle_data", "no_money",
    // "not_qualified" (an event: docs/desenho-remake-campeonato.md).
    godot::String can_enter(const godot::String& offer, const godot::PackedInt32Array& team) const;
    // The battle as it starts now, with the strategies ("normal", "special", "support"; missing ones normal), and the
    // farm paused. null and last_error (the refusal's name, "busy" while another battle is under way, or why the
    // battle cannot start) when it cannot. The farm does not change until finish_battle.
    BattleCore* begin_battle(const godot::String& offer, const godot::PackedInt32Array& team,
                             const godot::PackedStringArray& strategies);
    // The battle's end on the farm (titles.hpp finish), played to the end first when it is not over: {"refusal" (""
    // or "no_battle", "not_entered"), "won", "time_up", "fighters": [{"digimon", "battles", "wins", "bond",
    // "fatigue", "hp", "tp", "fell"}], "fee", "prize", "title" ("" or the id won), "rank", "rank_up", "events":
    // [{"kind", "digimon", "id"}]}. Emits the events, saves and lets the farm go on.
    godot::Dictionary finish_battle(BattleCore* battle);
    // Lets the farm go on; nothing changes. An event's round: giving up the event (give_up).
    void abandon_battle(BattleCore* battle);

    // The practice battle between the farm's own Digimon (docs/plano-remake-treino.md, task 3; core: practice.hpp).
    // offers() ends with its entry: {"id": "practice", "practice": true, "name": "", "fields" (the field table's
    // count), "min_stage" and "max_stage" (the free battle's: core::kPracticeMaxStage), "blue": [the first Digimon that may fight], "red": [the second], "refusal" (can_practice's for them on
    // field 0)}. finish_battle ends it: {"refusal", "practice": true, "won" (Blue won), "time_up", "fighters":
    // [{"digimon", "team" (0 Blue, 1 Red), "battles", "wins", "bond", "fatigue", "hp", "tp", "fell"}], "fee": 0,
    // "prize": 0, "title": "", "rank", "rank_up": false, "qualified": "", "events"}.
    // "" or the refusal in lower case: can_enter's, and "no_such_field" (a negative field too).
    godot::String can_practice(const godot::PackedInt32Array& blue, const godot::PackedInt32Array& red,
                               int field) const;
    // A team as text and the battle against a friend's (docs/desenho-remake-codigos.md; core: team_code.hpp, practice.hpp).
    // offers() has its entry before the practice's: {"id": "friend", "friend": true, "fields", "team": [the first that
    // may fight], ...}. team_code: "" when a Digimon of the team could not fight. read_team_code: {"refusal": "",
    // "empty", "not_a_code", "newer", "damaged", "unknown_species" or "no_data", "rivals": as an offer's}.
    // finish_battle ends it as a practice, with "practice": false and the farm's fighters only.
    godot::String team_code(const godot::PackedInt32Array& team, const godot::PackedStringArray& strategies) const;
    godot::Dictionary read_team_code(const godot::String& code);
    godot::String can_friend(const godot::PackedInt32Array& team, const godot::String& code, int field) const;
    BattleCore* begin_friend(const godot::PackedInt32Array& team, const godot::PackedStringArray& strategies,
                             const godot::String& code, int field);
    // The practice as it starts now, as begin_battle starts a battle (busy, the farm paused, the offer "practice").
    BattleCore* begin_practice(const godot::PackedInt32Array& blue, const godot::PackedInt32Array& red,
                               const godot::PackedStringArray& blue_strategies,
                               const godot::PackedStringArray& red_strategies, int field);
    // core::field_mark of each farm Digimon, by index: 1 favored, -1 hindered, 0 neither.
    godot::PackedInt32Array field_marks(int field) const;

    // The qualifiers and the championship (docs/plano-remake-campeonato.md, task 6; core: events.hpp). While an event
    // is under way the farm is paused and save() writes the farm of before the event; its end saves the new one.
    // The event's first round, as begin_battle starts a battle. null and last_error (the refusal's name, "busy" while a
    // battle or an event is under way, "no_data") when it cannot.
    BattleCore* begin_event(const godot::String& offer, const godot::PackedInt32Array& team,
                            const godot::PackedStringArray& strategies);
    // The round's end (played to the end first): {"refusal" ("" or "no_battle"), "won", "time_up", "round" (the one
    // fought, from 0), "rounds", "over", "fighters": [{"digimon", "battles", "wins", "bond", "fatigue", "hp", "tp",
    // "fell"}] (HP and TP after the recovery between rounds)} and, once over, the end: "prize", "champion",
    // "qualified" ("", "preliminaries" or "championship": the classification it gave), "rank", "rank_up", "events".
    godot::Dictionary finish_round(BattleCore* battle);
    // The next round's battle (its opponent already drawn: event_state's "next"). null and last_error: "no_event"
    // without a round to fight, "busy" while the round is under way.
    BattleCore* next_round();
    // Gives the event up between rounds (or in one): the same dictionary as finish_round's end; {"refusal":
    // "no_event"} without an event.
    godot::Dictionary give_up();
    // {} without an event, or {"offer", "name", "round" (the one to fight), "rounds", "won", "beaten": [the names of
    // the teams beaten, by round], "next": {"name", "species": [ids]}, "team": [{"digimon", "species", "hp", "max_hp",
    // "tp", "max_tp"}]}. The team's numbers are the ones the next round starts with (its prepared battle: the HP full,
    // core::player_side), or the records' while a round is under way.
    godot::Dictionary event_state() const;
    // The last battle that went through finish_battle, or the save's (docs/desenho-remake-ordens.md, "Rever depois de fechar"):
    // {} or {"offer", "name", "won", "orders" (how many were given)}.
    godot::Dictionary last_battle() const;
    // That battle again, with its orders, as a replay: token 0, so finish_battle refuses it ("no_battle") and
    // abandon_battle does nothing; the farm is not paused by it. null without a last battle.
    BattleCore* replay_battle();
    // That battle once more, for real: the same offer and team with the same strategies, from the farm as it is now
    // (invented: docs/desenho-remake-conforto.md, "Revanche"). rematch_refusal: can_enter's or can_practice's answer, and
    // "not_today" for another day's battle; "" when rematch would begin it.
    godot::String rematch_refusal() const;
    BattleCore* rematch();
    // "" or "no_such_digimon", "is_egg", "no_infirmary", "resting", "full", "no_data"
    godot::String rest(int digimon);
    godot::String rest_refusal(int digimon) const;  // what rest would answer, without resting (the sheet's button)
    godot::String wake(int digimon);  // "" or "no_such_digimon", "not_resting"

    // The hunt (docs/plano-remake-caca.md, task 9; core: hunt.hpp). The base layer's hunt file (remake-extract's
    // data/hunt.json) over the species table, with the remake's compiled-in hunt.json. Missing or refused, gates() is
    // empty and can_hunt answers "no_data".
    void set_hunt_json(const godot::String& path);
    // The gates in table order: [{"id", "name", "description", "terrain", "fee", "open", "night", "unlock" ("always",
    // "rank", "title", "password"), "value", "title_name" (the title's name, "" when none), "minutes" (the hunt's
    // minutes from now: hunt_minutes)}].
    godot::Array gates() const;
    // The Digimon that can go along on a hunt (hunt.hpp partners), in order: [{"index", "name", "species",
    // "sprite_base"}].
    godot::Array partners() const;
    // "" or the refusal in lower case: "no_data", "no_such_gate", "closed", "too_late", "no_money", "no_partner",
    // "busy" (a battle, an event or a hunt under way). `partner`: the farm's index of the one along, -1 the first.
    godot::String can_hunt(const godot::String& gate, int partner = -1) const;
    // The hunt as it starts now: the fee charged, the farm paused and saved (the fee stays paid when the game closes
    // in the hunt, which is not saved: docs/desenho-remake-caca.md). null and last_error (can_hunt's refusal) when it
    // cannot.
    HuntCore* begin_hunt(const godot::String& gate, int partner = -1);

    // The shop and the kit (docs/desenho-remake-loja.md; core: shop.hpp). The base layer's shop file (remake-extract's
    // data/shop.json) with the remake's compiled-in items.json. Missing or refused, shop() is empty, buy and set_kit
    // answer "no_data" and a hunt has no items.
    void set_shop_json(const godot::String& path);
    // In the shop's order: [{"id", "name", "shelf" ("care", "shots", "bombs", "cards", "analyzers", "radars"), "price",
    // "held", "max", "most" (that can be bought now), "on_sale", "unlock", "value", "title_name"}] (gates()'s last
    // three).
    godot::Array shop() const;
    int item_record(const godot::String& id) const;  // the shop record of an item (its icon's); -1 for none
    // The cages (docs/desenho-remake-fazenda.md; core: cages.hpp): {"cells" (of the plot, the Waiting Room's left out; -1
    // no limit), "used", "list": [{"id", "name", "owned", "level", "placed", "price", "upgrade" (the next level's price),
    // "upgrade_rank" (-1: none), "buy_refusal", "upgrade_refusal", "place_refusal", "unlock", "value", "title_name",
    // "cells", "capacity", "likes" and "trains" (category ids), "timed": [{"kind", "amount", "every"}], "keeper" (feeds
    // and cleans), "living"}]}: the farm's in its order, then the ones it lacks in the shop's.
    godot::Dictionary cages() const;
    // The refusal: "no_data", "busy", "no_such_cage", "no_such_digimon", "not_on_sale", "owned", "not_owned", "no_money",
    // "rank_too_low", "top_level", "no_space", "fixed", "already"; "" when done, and then the farm is saved. A cage bought
    // goes on the plot when it fits.
    godot::String buy_cage(const godot::String& id);
    godot::String upgrade_cage(const godot::String& id);
    // The machines (core/routine.hpp): each as {id: "feeder", "cleaner" or "trainer", level, max, price and rank of the next level,
    // refusal, rounds: the minutes of the day of the next level's rounds (the top level's own)}; empty without the shop's
    // data. improve_routine buys the next level: "", "no_data", "busy", "no_such_machine", or the refusal.
    godot::Array routine() const;
    // The Database (core/guide.hpp, album), each {species, name, sprite_base, stage, seen, attribute: "" when the layer
    // lacks it, families, paths, taken, lives, gift: the names of the famous team whose letter brings it}; of a species not seen, only the id, the stage and "seen".
    godot::Array album() const;
    // The Database's next prize: {seen: how many it asks for, money, ready}; {} when all were taken. Taking it: the bits
    // it gave, 0 when it is not ready or there is no farm.
    godot::Dictionary album_prize() const;
    int64_t claim_album_prize();
    // The fusions (core/fusion.hpp), each {a, b: species ids, a_name, b_name, to, name, sprite_base, seen: whether the
    // farm has seen the form}. can_fuse: "", "no_data", "busy", "no_such_digimon", "no_pair", "unwell", "low_bond",
    // "rank_too_low", "no_room". fuse: {"refusal", "digimon": where the one that stays is now}; done, the farm is saved.
    void set_fusions_json(const godot::String& path);
    // The recipes of the art packs that are on, in their order ([{"folder", "fusions": [{"a", "b", "to"}]}], as
    // ArtPacks.packs has them), after the game's: {"problems", "repeated"}, each a line, "<folder>: fusions: ..." (core/fusion.hpp,
    // add_fusions). The growth layers come first.
    godot::Dictionary set_pack_fusions(const godot::Array& packs);
    godot::Array fusions() const;
    godot::String can_fuse(int keep, int join) const;
    godot::Dictionary fuse(int keep, int join);
    // The trainer's plan of a Digimon (docs/desenho-remake-treinador.md): {"facility": the cage's id or "", "refusal":
    // why the next session would pass over it ("", "no_plan", "starving", "stressed", "tired", "cannot_train"), "rounds": the
    // sessions' minutes of the day, none without the trainer}. set_training_plan: "" takes the plan away.
    godot::Dictionary training_plan(int digimon) const;
    godot::String set_training_plan(int digimon, const godot::String& facility);
    godot::String improve_routine(const godot::String& id);
    // Turns a machine on or off: "", "no_data", "busy", "no_such_machine" or "not_owned" (routine() says "on").
    godot::String turn_routine(const godot::String& id, bool on);
    godot::String place_cage(const godot::String& id);
    godot::String store_cage(const godot::String& id);
    godot::String move_home(int digimon, const godot::String& id);
    int64_t money() const { return int64_t(farm_.money); }
    // The refusal: "no_data", "busy" (a battle, an event or a hunt under way), "no_such_item", "not_on_sale",
    // "bad_quantity", "full", "no_money"; "" when bought, and then the farm is saved.
    godot::String buy(const godot::String& id, int quantity);
    godot::Array kit() const;          // [{"id", "name", "held", "ground", "length" (a wire's), "in_kit"}] in the kit's order
    godot::Array kit_choices() const;  // the same of every kit item the farm has or carries, in the shop's order
    // The refusal: "no_data", "busy", "too_many", "repeated", "no_such_item", "not_held"; "" when set (and saved).
    godot::String set_kit(const godot::PackedStringArray& ids);
    // One of the kit's items used on `wild` (HuntSession::use_item), spent from the farm, which is saved: closing the
    // game does not give it back. {"refusal" ("no_hunt" for a hunt that is not the one under way, "no_data", "busy"
    // with a fight open, else the core's), "bomb" (the id when one was thrown), "status" (the item's), "times" (its
    // hits on each one), "hits": [{"wild",
    // "hp", "down", "status"}]}.
    godot::Dictionary use_item(HuntCore* hunt, const godot::String& id, int wild);
    godot::String can_use_item(HuntCore* hunt, const godot::String& id, int wild) const;  // its refusal, without using
    // A ground item of the kit put down (HuntSession::place), spent and saved as use_item: {"refusal" (as use_item's),
    // "index" (for HuntCore::touch; -1 refused), "ground" (core::kGroundIds), "length", "reach" (metres), "seconds" (0:
    // until stepped on), "hold" (seconds), "status" (what it gives), "added": [indexes of the wild ones a
    // light brought]}. The room for it, and where it lies, are the scene's.
    godot::Dictionary place_item(HuntCore* hunt, const godot::String& id);
    godot::String can_place_item(HuntCore* hunt, const godot::String& id) const;
    // The hunt's end on the farm (hunt.hpp finish_hunt), the card's positions in `keep` joining the farm: {"refusal"
    // ("" or "no_hunt", "bad_keep", "over_capacity"; the hunt goes on after the last two), "events": [{"kind",
    // "digimon", "id", "species"}], "arrived": [the new Digimon's indexes]}. Emits the events, saves and lets the farm
    // go on.
    godot::Dictionary finish_hunt(HuntCore* hunt, const godot::PackedInt32Array& keep);

    // The letters (docs/desenho-remake-cartas.md; core: mail.hpp). The base layer's letters (remake-extract's
    // data/letters.json) with the remake's compiled-in list of the ones left out. Missing or refused, none comes.
    void set_letters_json(const godot::String& path);
    // The box, oldest first: [{"index", "record", "sender", "text" (its amount filled in; "[5]" stands for "name"), "read", "minutes"
    // (left), "forced" (it waits for ever), "kind" ("", "money", "buy", "battle"), "amount" (bits: the gift, the price
    // or the prize), "digimon" (the one asked for, or -1), "name" (the Digimon's in the letter), "offer" (offers()'s
    // row of a battle, else {})}].
    godot::Array mail();
    int mail_due() const;         // the letter that opens by itself, or -1
    void read_letter(int index);  // shown to the player
    // Takes the money or sells the Digimon: "" (and saved) or "no_data", "busy", "no_such_letter", "nothing",
    // "last_digimon", "battle" (it is accepted by fighting: begin_battle with its offer).
    godot::String accept_letter(int index);
    godot::String drop_letter(int index);  // refused, or done with: "" (and saved), "busy", "no_such_letter"

    void _process(double delta) override;

protected:
    static void _bind_methods();

private:
    // The generic event signal for every event, and the growth signals (evolved, blocked, extended, lost, hatched,
    // trained). `before` is each Digimon's species before the events, for evolved's "from".
    void emit_events(const std::vector<core::Event>& events, std::vector<std::string> before = {});
    std::vector<std::string> species_now() const;
    godot::Dictionary offer_row(const core::Offer&);  // offers()'s
    void mail_home(std::vector<core::Event>&);        // core::back_home, with the letters' data
    godot::String species_label(const std::string& id) const;  // its name in the layer, or the id
    const core::BattleData& battle_or_none() const;
    godot::Dictionary rival_row(const std::string& species);
    // Starts a battle that costs and pays nothing (busy, the farm paused), under `offer`.
    BattleCore* start_unpaid(const core::BattleSetup& setup, std::string_view offer);
    godot::Dictionary finish_practice(BattleCore* battle, godot::Dictionary out);  // finish_battle's practice end
    void reload_growth();  // over the current table, from the growth texts
    void reload_battle();  // over the current table, from the battle texts
    void reload_hunt();    // over the current table, from the hunt text
    bool busy() const { return battle_token_ || event_ || hunt_token_; }
    void entered();        // Farm::enter after a farm comes in, with its events
    core::LoadPlan plan(const godot::String& save_dir);  // reads the two files (over 4 MiB: broken, unread)
    godot::String good_file(const godot::String& save_dir);  // the file start would read; "" for none
    bool keep_replaced(const godot::String& save_dir);      // a copy of good_file to farm.replaced.json
    godot::String set_aside(const godot::String& from, const godot::String& name = "broken");  // to farm.<name>-<n>.json, the lowest free n from 1; the new path, "" when it failed
    godot::Dictionary summary(const core::LoadPlan&) const;
    bool fail(const std::string& error);  // last_error_, the save_failed signal; false

    const core::SpeciesTable& table();  // the base layer at species_json over the compiled-in remake layer

    godot::String species_json_;
    std::optional<core::SpeciesTable> table_;
    std::optional<std::string> evolutions_text_, facilities_text_, rules_text_;  // nullopt: not given or missing
    std::optional<core::GrowthData> growth_;
    std::optional<std::string> fusions_text_;  // a test's; else the compiled-in ones
    std::vector<core::Fusion> fusions_;        // with growth_: the game's, then the packs'
    std::vector<std::pair<std::string, std::vector<core::Fusion>>> pack_fusions_;  // by folder
    core::PackFusions pack_said_;                                                  // of the last reload_growth
    std::optional<std::string> battle_text_, titles_text_;
    std::shared_ptr<const core::BattleData> battle_data_;  // shared with the battles under way
    std::string battle_error_;      // why there is no battle data
    uint64_t battle_token_ = 0;      // the battle under way (0: none)
    uint64_t next_battle_token_ = 1;
    std::optional<std::string> hunt_text_;
    std::shared_ptr<const core::HuntData> hunt_data_;  // shared with the hunt under way
    std::optional<std::string> shop_text_;
    std::shared_ptr<const core::ShopData> shop_data_;  // shared with the hunt under way
    std::optional<core::MailData> mail_data_;
    godot::Dictionary kit_row(const core::ItemDef&) const;
    godot::Dictionary cage_row(const core::FacilityKind*, const std::string& id) const;
    template <typename Command>
    godot::String cage_command(bool with_shop, const Command&);
    uint64_t hunt_token_ = 0;  // the hunt under way (0: none)
    uint64_t next_hunt_token_ = 1;
    struct LastBattle : core::BattleRecord {
        std::shared_ptr<const core::BattleData> data;  // the data it was fought on, even after a reload
        std::vector<BattleCore::Label> labels;
    };
    std::optional<LastBattle> last_battle_;
    // The save's, while the data to play it is not here or plays another battle: it is not offered, and the next saves
    // keep it as it is.
    std::optional<core::json::Value> kept_battle_;
    std::optional<core::json::Value> battle_to_keep() const;  // what a save holds of the last battle
    void recall_battle();  // kept_battle_ into last_battle_, when it can be played again as it was
    void remember(BattleCore*, const core::BattleResult&, std::string name, std::pair<uint32_t, uint32_t> day);
    void gone_from_battle(int digimon);  // it left the farm: the last battle names the others by their new places
    struct EventUnderWay {
        core::EventRun run;
        core::Farm before;                       // the farm of before the entry: what save() writes meanwhile
        std::optional<core::json::Value> battle_before;  // and its last battle
        std::optional<core::BattleSetup> next;   // the round to fight, prepared (its opponent drawn)
        std::vector<std::string> foes;           // the team drawn for each round so far
        std::shared_ptr<const core::BattleData> data;
    };
    std::optional<EventUnderWay> event_;
    // The round's battle on the setup, with a new token, the farm paused; null and last_error when it cannot.
    BattleCore* start_round(const core::BattleSetup&);
    std::vector<BattleCore::Label> labels_of(const core::BattleSetup&);
    godot::Dictionary event_end(const core::CommandResult&, godot::Dictionary out);  // the end's fields; saves
    void note_foe();  // after prepare_round: the drawn team's name into foes
    godot::String last_error_;
    godot::String save_dir_;  // "" when the farm does not save (tests, --offline)
    double minutes_per_second_ = 4.8;  // 12.5 frames a minute at 60 frames a second, as the original
    double time_scale_ = 1.0;
    bool skipping_ = false;
    bool paused_ = false;
    bool started_ = false;
    double pending_ = 0.0;  // minutes due and not played yet (the fraction); at most 60
    core::Farm farm_;
};

}  // namespace remake
