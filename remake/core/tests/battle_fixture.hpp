// For the core's tests: the battle and titles layers in the format of the schemas, with invented numbers. Nothing
// here comes from the ROM. The species are growth_species_layer(1440, true): every one from Baby II up has the moves
// "<id>_normal" and "<id>_special".
#pragma once

#include <string>

#include "growth_fixture.hpp"

inline const char* const kBattleSpecies[] = {"koromon", "tokomon", "pagumon", "numemon", "monzaemon", "andromon"};

// `s` with the one occurrence of `from` replaced; the text unchanged (and the test fails on it) when there is none.
inline std::string replace_once(std::string s, const std::string& from, const std::string& to) {
    const size_t at = s.find(from);
    if (at != std::string::npos) s.replace(at, from.size(), to);
    return s;
}

// Level r: attack 10 + 10r, ap 5 + 5r, defense 8 + 8r. Three fields; type 0 likes field 1, type 1 field 2.
inline std::string battle_layer(int level_rows = 27) {
    std::string levels;
    for (int r = 0; r < level_rows; r++)
        levels += std::string(r ? ", " : "") + "{\"attack\": " + std::to_string(10 + 10 * r) +
                  ", \"ap\": " + std::to_string(5 + 5 * r) + ", \"defense\": " + std::to_string(8 + 8 * r) + "}";
    std::string moves = R"({"id": "move_1", "index": 1, "name": "Taunt", "class": "support", "element": "none",
         "power": 0, "tp_cost": 10, "status": 0, "kind": 0, "target": "self",
         "effect": {"kind": "provoke", "amount": 0, "buff": 0, "all": false, "ticks": 0}},
        {"id": "move_2", "index": 2, "name": "Mend All", "class": "support", "element": "none",
         "power": 0, "tp_cost": 40, "status": 14, "kind": 0, "target": "allies",
         "effect": {"kind": "heal", "amount": 100, "buff": 0, "all": true, "ticks": 0}},
        {"id": "move_3", "index": 3, "name": "Guard Up", "class": "support", "element": "none",
         "power": 0, "tp_cost": 20, "status": 22, "kind": 0, "target": "self",
         "effect": {"kind": "buff", "amount": 0, "buff": 2, "all": false, "ticks": 600}})";
    int index = 40;
    for (int i = 0; i < 6; i++) {
        const std::string id = kBattleSpecies[i];
        moves += ", {\"id\": \"" + id + "_normal\", \"index\": " + std::to_string(index++) +
                 ", \"name\": \"\", \"class\": \"physical\", \"element\": \"none\", \"power\": 100, \"tp_cost\": 0,"
                 " \"status\": 0, \"kind\": 0}";
        moves += ", {\"id\": \"" + id + "_special\", \"index\": " + std::to_string(index++) + ", \"name\": \"" + id +
                 " Blast\", \"class\": \"special\", \"element\": \"heat\", \"power\": " + std::to_string(150 + 10 * i) +
                 ", \"tp_cost\": 30, \"status\": 1, \"kind\": 1, \"slot\": 1}";
    }
    std::string support;
    for (int sp = 0; sp < 30; sp++)
        support += std::string(sp ? ", " : "") + "{\"index\": " + std::to_string(sp) + ", \"name\": \"SP " +
                   std::to_string(sp) + "\", \"move\": " +
                   (sp >= 1 && sp <= 3 ? "\"move_" + std::to_string(sp) + "\"" : std::string("null")) + "}";
    const std::string strategy = R"({"weights": [20, 40, 80, 90, 95, 103], "tp_budget": [0, 10, 20, 30, 40, 50, 60, 70],
        "walk": [50, 90, 103]})";
    return R"({"layer": "base", "format": 1, "extractor": 4, "levels": [)" + levels + R"(],
    "crit": [1, 2, 4, 8],
    "fields": {"count": 3, "by_type": [[0, 1, -1], [0, -1, 1], [1, 0, 0], [0, 0, 0], [0, 0, 0], [0, 0, 0], [0, 0, 0],
               [0, 0, 0]]},
    "status_chance": {"normal": [0, 10, 20, 30, 40, 50, 60, 70, 80], "alt": [0, 0, 0, 0, 5, 10, 15, 20, 25]},
    "status_ticks": [0, 300, 300, 300, 300, 300, 300, 300, 300, 300, 300, 300, 300, 300, 600],
    "strategies": {"normal": )" + strategy + ", \"special\": " +
           replace_once(strategy, "[20, 40, 80", "[40, 70, 85") + ", \"support\": " +
           replace_once(strategy, "[20, 40, 80, 90, 95", "[5, 10, 40, 50, 90") + R"(},
    "nature_rage": [100, null, 50, null, 100, null, 50, null],
    "moves": [)" + moves + "],\n    \"support\": [" + support + "]}";
}

// A member: `species` with hp 300 + 10·k and the rest 20 + k.
inline std::string battle_member(const char* species, int k = 0, const char* strategy = "normal") {
    const std::string v = std::to_string(20 + k);
    return std::string("{\"species\": \"") + species + "\", \"hp\": " + std::to_string(300 + 10 * k) + ", \"tp\": " + v +
           ", \"attack\": " + v + ", \"defense\": " + v + ", \"wisdom\": " + v + ", \"speed\": " + v +
           ", \"ap\": {\"heat\": " + v + ", \"cold\": " + v + ", \"thunder\": " + v + ", \"light\": " + v +
           ", \"darkness\": " + v + "}, \"strategy\": \"" + strategy + "\", \"sp\": [1, 0]}";
}

// The two events, invented and smaller: the qualifiers (rounds of 2, 2 and 1 teams, prize 5000) and the championship
// (2, 1, 1, 1 and 1 teams, prize 30000); the teams grow round by round.
inline std::string events_layer() {
    auto team = [](const char* name, const std::string& members) {
        return std::string("{\"name\": \"") + name + "\", \"team\": [" + members + "]}";
    };
    auto trio = [](const char* a, const char* b, const char* c, int k) {
        return battle_member(a, k) + ", " + battle_member(b, k) + ", " + battle_member(c, k);
    };
    auto round = [](const std::string& teams) { return "{\"teams\": [" + teams + "]}"; };
    auto event = [](const char* id, int index, const char* name, int prize, int field, const std::string& rounds) {
        return std::string("{\"id\": \"") + id + "\", \"index\": " + std::to_string(index) + ", \"name\": \"" +
               name + "\", \"rule\": \"Invented rule\", \"prize\": " + std::to_string(prize) +
               ", \"field\": " + std::to_string(field) + ", \"kind\": 0, \"team_size\": 3, \"rounds\": [" + rounds +
               "]}";
    };
    const std::string qualifiers =
        round(team("Team A1", trio("koromon", "tokomon", "pagumon", 0)) + ", " +
              team("Team A2", trio("tokomon", "koromon", "pagumon", 1))) +
        ", " + round(team("Team B1", trio("pagumon", "koromon", "tokomon", 2)) + ", " +
                     team("Team B2", battle_member("numemon", 2))) +
        ", " + round(team("Team C1", trio("numemon", "pagumon", "koromon", 3)));
    const std::string championship =
        round(team("Team D1", trio("koromon", "tokomon", "pagumon", 4)) + ", " +
              team("Team D2", battle_member("numemon", 4))) +
        ", " + round(team("Team E1", trio("numemon", "tokomon", "koromon", 5))) +
        ", " + round(team("Team F1", trio("pagumon", "numemon", "tokomon", 6))) +
        ", " + round(team("Team G1", trio("monzaemon", "koromon", "pagumon", 6))) +
        ", " + round(team("Team H1", battle_member("andromon", 7)));
    return event("event_qualifiers", 0, "Qualifiers", 5000, 1, qualifiers) + ", " +
           event("event_championship", 1, "Championship", 30000, 2, championship);
}

// The letters' battles: the first challenger's ten (101 to 110: a Tokomon, prize 100 a step), the others' one each
// rank and the last (151: an Andromon, prize 40000).
inline std::string challenges_layer() {
    std::string s;
    for (int n = 101; n <= 151; n++) {
        const std::string k = std::to_string(n);
        s += std::string(n > 101 ? ", " : "") + "{\"id\": \"challenge_" + k + "\", \"index\": " + k +
             ", \"name\": \"Challenge " + k + "\", \"rule\": \"Invented\", \"prize\": " +
             (n == 151 ? "40000" : std::to_string(100 * (n - 100))) + ", \"kind\": 2, \"team\": [" +
             battle_member(n == 151 ? "andromon" : "tokomon", n % 10) + "]}";
    }
    return s;
}

// Three titles (spring day 3, the Rookie cup of spring day 5, summer day 1); the two events; six free models in three
// bands; ranks rise at 2 then 3 titles of group 0, then 1 of group 1.
inline std::string titles_layer() {
    auto title = [](int index, const char* name, int group, int season, int day, int team_size, int stage_min,
                    int stage_max, int fee, int prize, const std::string& team, const char* extra = "") {
        return "{\"id\": \"title_" + std::to_string(index) + "\", \"index\": " + std::to_string(index) +
               ", \"name\": \"" + name + "\"" + extra + ", \"group\": " + std::to_string(group) +
               ", \"season\": " + std::to_string(season) + ", \"day\": " + std::to_string(day) +
               ", \"start_minute\": 420, \"end_minute\": 910, \"team_size\": " + std::to_string(team_size) +
               ", \"opponents\": 3, \"min_stage\": " + std::to_string(stage_min) +
               ", \"max_stage\": " + std::to_string(stage_max) + ", \"field\": 1, \"fee\": " + std::to_string(fee) +
               ", \"prize\": " + std::to_string(prize) + ", \"kind\": 1, \"team\": [" + team + "]}";
    };
    const std::string titles =
        title(0, "Spring Cup", 0, 0, 3, 3, 2, 6, 100, 1000,
              battle_member("koromon") + ", " + battle_member("tokomon", 1) + ", " + battle_member("pagumon", 2)) +
        ", " + title(1, "Rookie Cup", 0, 0, 5, 1, 3, 3, 200, 2000, battle_member("numemon", 3, "special"),
                     ", \"rule\": \"Rookies only\"") +
        ", " + title(2, "Summer Cup", 1, 1, 1, 3, 2, 6, 300, 3000, battle_member("monzaemon", 4, "support"),
                     ", \"rounds\": 2");
    auto model = [](int index, const char* species, int prize, int stars) {
        return "{\"id\": \"free_" + std::to_string(index) + "\", \"index\": " + std::to_string(index) +
               ", \"name\": \"Team " + std::to_string(index) + "\", \"prize\": " + std::to_string(prize) +
               ", \"stars\": " + std::to_string(stars) + ", \"member\": " + battle_member(species, stars) + "}";
    };
    const std::string models = model(10, "koromon", 100, 1) + ", " + model(11, "tokomon", 120, 1) + ", " +
                               model(12, "pagumon", 200, 2) + ", " + model(13, "numemon", 220, 2) + ", " +
                               model(14, "monzaemon", 300, 3) + ", " + model(15, "andromon", 400, 3);
    return R"({"layer": "base", "format": 1, "extractor": 4, "titles": [)" + titles + R"(],
    "events": [)" + events_layer() + R"(],
    "challenges": [)" + challenges_layer() + R"(],
    "free_battle": {"kind": 2, "field": 2, "rotation": "draw", "models": [)" + models + R"(],
        "bands": [{"seasons": [["free_10"], [], [], []], "general": ["free_11"]},
                  {"seasons": [["free_12"], ["free_12"], [], []], "general": ["free_13"]},
                  {"seasons": [[], [], [], []], "general": ["free_14", "free_15"]}]},
    "ranks": {"steps": [{"group": 0, "titles": 2}, {"group": 0, "titles": 3}, {"group": 1, "titles": 1}]}})";
}
