// The battle tables of the player's ROM (docs/rom-facts.md, "Luta", "Golpes" and "Títulos e campeonato";
// docs/desenho-remake-batalha.md, "Camada base"): the battle numbers, the moves and SP, the titles, the free battle and
// the rank, and the base-layer documents that carry them. Nothing of it is in the repository.
#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "ntr/rom.hpp"
#include "species_table.hpp"

namespace remake::rom {

struct LevelRow {
    uint32_t attack = 0, ap = 0, defense = 0;
};

// A record of the move table (arm9:0x020D13C4): the SP 1..29 and the species' moves.
struct MoveEntry {
    enum Effect : uint8_t { None, Heal, Revive, Buff, Provoke, Refresh };
    uint32_t index = 0, species = 0, kind = 0;
    uint32_t cls = 0;      // 0 physical, 1 special, 2 support, 3 none
    uint32_t element = 0;  // 0 none, 1 heat, 2 cold, 3 light, 4 darkness, 5 thunder
    uint32_t power = 0, tp_cost = 0, status = 0;
    uint32_t slot = 0;    // a special's slot, 1 or 2
    uint32_t target = 0;  // an SP's: 0 itself, 1 an ally, 2 all allies
    std::string name;     // "" for a species' first move
    Effect effect = None;  // the SP's
    int32_t effect_amount = 0;
    uint32_t effect_buff = 0, effect_ticks = 0;
    bool effect_all = false;
};

struct Strategy {
    std::array<uint32_t, 6> weights{};
    std::array<uint32_t, 8> tp_budget{};
    std::array<uint32_t, 3> walk{};
};

struct BattleTables {
    std::vector<LevelRow> levels;  // 27
    std::array<int32_t, 4> crit{};
    uint32_t field_count = 0;
    std::vector<std::vector<int32_t>> field_by_type;  // a row per species type
    std::array<uint32_t, 9> status{}, status_alt{};
    std::array<uint32_t, 15> status_ticks{};
    std::array<Strategy, 3> strategies{};  // by the original's index: 0 more specials, 1 more normals, 2 more SP
    std::array<int32_t, 8> nature_rage{};  // -1: never
    std::vector<MoveEntry> moves;
    std::vector<int32_t> support_move;  // 30: the SP's move record, -1 for none
    std::vector<std::string> support_names;
};
BattleTables read_battle_tables(const ntr::Rom&);

// A Digimon of the original's model table (arm9:0x020E5564), as values.
struct Member {
    uint32_t species = 0, hp = 0, tp = 0, attack = 0, defense = 0, wisdom = 0, speed = 0;
    std::array<uint32_t, 5> ap{};  // heat, cold, thunder, light, darkness
    std::array<uint32_t, 2> sp{};
};
struct TitleEntry {
    uint32_t index = 0, group = 0, season = 0, day = 1, start_minute = 0, end_minute = 0, team_size = 3;
    uint32_t min_stage = 2, max_stage = 6, field = 0, fee = 0, prize = 0;
    std::string name, rule;
    std::vector<Member> team;
};
struct FreeModel {
    uint32_t index = 0, prize = 0, stars = 1;
    std::string name;
    Member member;
};
struct Band {
    std::array<std::vector<uint32_t>, 4> seasons;  // model indices
    std::vector<uint32_t> general;
};
// A team of the qualifiers or the championship: a record of the opponent table (arm9:0x020EEE64), 71 to 98.
struct EventTeamEntry {
    uint32_t record = 0;
    std::string name;
    std::vector<Member> team;
};
// The qualifiers (index 0) or the championship (1): arm9:0x020AA210 and arm9:0x020AA200.
struct EventEntry {
    uint32_t index = 0, prize = 0, field = 0;
    std::string name, rule;
    std::vector<std::vector<EventTeamEntry>> rounds;  // the teams a round's opponent is drawn from
};
// A letter's battle: records 101 to 151 of the same table (docs/rom-facts.md, "Cartas (`ov018`)").
struct ChallengeEntry {
    uint32_t index = 0, prize = 0;
    std::string name, rule;
    std::vector<Member> team;
};
struct TitleTables {
    std::vector<TitleEntry> titles;
    std::vector<EventEntry> events;
    std::vector<ChallengeEntry> challenges;
    std::vector<FreeModel> models;
    std::vector<Band> bands;
    std::vector<std::pair<uint32_t, uint32_t>> rank_steps;  // (group, titles)
};
TitleTables read_titles(const ntr::Rom&, const std::vector<SpeciesEntry>&);

std::string battle_layer_json(const BattleTables&);
std::string titles_layer_json(const TitleTables&, const std::vector<SpeciesEntry>&);

// The battle animations of a species' _main bank (docs/rom-facts.md, "Sprites dos Digimon", "Na luta"): the same for
// every species.
struct BattleAnims {
    uint32_t idle = 0, walk = 2, attack = 3, special = 8, hurt = 5, down = 15, win = 30;
};

}  // namespace remake::rom
