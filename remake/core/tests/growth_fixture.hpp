// For the core's tests: growth tables in the format of the schemas, with invented numbers except where the design
// names them (Botamon's branches, the Empty Lot, docs/desenho-remake-ciclo-treino.md). Nothing here comes from the ROM.
#pragma once

#include <string>

// "stat_levels" of a species: hp tp attack defense wisdom speed heat cold thunder light darkness.
inline std::string growth_fields(int deadline, int size, int hp_level, int heat_level, int attack_level = 0) {
    return ", \"deadline\": " + std::to_string(deadline) + ", \"size\": " + std::to_string(size) +
           ", \"stat_levels\": {\"hp\": " + std::to_string(hp_level) + ", \"tp\": 0, \"attack\": " +
           std::to_string(attack_level) + ", \"defense\": 0, \"wisdom\": 0, \"speed\": 0, \"heat\": " +
           std::to_string(heat_level) + ", \"cold\": 0, \"thunder\": 0, \"light\": 0, \"darkness\": 0}";
}

// A species' battle (battle_fixture.hpp): its two moves "<id>_normal" and "<id>_special", type index % 3, the model's
// scale by stage (Baby II 0.8, Rookie 0.9, then 1.0).
inline std::string battle_fields(const char* id, int index, int stage) {
    return std::string(", \"battle\": {\"type\": ") + std::to_string(index % 3) + ", \"crit_level\": " +
           std::to_string(index % 4) + ", \"scale\": " + (stage <= 2 ? "800" : stage == 3 ? "900" : "1000") +
           ", \"moves\": [\"" + id + "_normal\", \"" + id +
           "_special\"], \"sp_pairs\": [[1, 2], [2, 3], [3, 1]]}";
}

// Eggs (indexes 1 and 7), two Baby I, the three Baby II of Botamon's branches, a Rookie, a Champion and an Ultimate.
// With `battle`, every species from Baby II up has battle_fields.
inline std::string growth_species_layer(int botamon_deadline = 1440, bool battle = false) {
    auto one = [battle](const char* id, int index, int stage, int deadline, int hp, int heat, int attack = 0) {
        return std::string("{\"id\": \"") + id + "\", \"index\": " + std::to_string(index) + ", \"name\": \"" + id +
               "\", \"sprite_base\": \"m_" + id + "\", \"stage\": " + std::to_string(stage) +
               ", \"care\": {\"max_satiety\": 6}" + growth_fields(deadline, 12, hp, heat, attack) +
               (battle && stage >= 2 ? battle_fields(id, index, stage) : "") + "}";
    };
    return std::string(R"({"layer": "base", "format": 1, "extractor": 4, "species": [)") +
           one("digitama", 1, 0, 60, 0, 0) + ", " + one("digitama_7", 7, 0, 60, 0, 0) + ", " +
           one("botamon", 14, 1, botamon_deadline, 1, 1) + ", " + one("punimon", 15, 1, 1440, 1, 1) + ", " +
           one("koromon", 21, 2, 5760, 2, 2, 2) + ", " + one("tokomon", 24, 2, 5760, 2, 2, 2) + ", " +
           one("pagumon", 26, 2, 5760, 2, 2, 2) + ", " + one("numemon", 60, 3, 11520, 5, 4, 23) + ", " +
           one("monzaemon", 100, 4, 17280, 8, 6) + ", " + one("andromon", 140, 5, 24480, 12, 9) + "]}";
}

inline const char* kGrowthEvolutions = R"({"layer": "base", "format": 2, "extractor": 4, "evolutions": [
    {"from": "botamon", "to": "tokomon", "priority": 30, "default": false,
     "requirements": [{"kind": "affinity", "affinity": "holy", "min": 20}]},
    {"from": "botamon", "to": "koromon", "priority": 10, "default": true, "requirements": []},
    {"from": "botamon", "to": "pagumon", "priority": 20, "default": false,
     "requirements": [{"kind": "affinity", "affinity": "dark", "min": 20}]},
    {"from": "koromon", "to": "numemon", "priority": 10, "default": true,
     "requirements": [{"kind": "care_mistakes", "min": 3}, {"kind": "egg_returns", "min": 2}]}]})";

inline const char* kGrowthFacilities = R"({"layer": "base", "format": 1, "extractor": 4, "facilities": [
    {"id": "empty_lot", "index": 0, "name": "Empty Lot", "capacity": 2,
     "outcomes": [{"weight": 70, "gains": [{"category": "defense", "amount": 5}, {"category": "attack", "amount": -4}]},
                  {"weight": 20, "gains": [{"category": "insect_plant", "amount": 6}, {"category": "machine", "amount": -6}]},
                  {"weight": 10, "gains": [{"category": "light", "amount": 6}, {"category": "darkness", "amount": -6}]}],
     "effects": [{"kind": "satiety", "amount": -1}, {"kind": "hp", "amount": -120}, {"kind": "fatigue", "amount": 1}]},
    {"id": "waiting_room", "index": 35, "name": "Waiting Room", "capacity": 8, "outcomes": [], "effects": []}]})";

// Row r of the stat table: hp 200 + 80r, the others 10 + 4r (invented, like the table's shape).
inline std::string growth_rules(int rows = 25, int extension_entries = 7, int capacity_at_rank0 = 64) {
    std::string table;
    for (int r = 0; r < rows; r++) {
        const std::string o = std::to_string(10 + 4 * r);
        table += std::string(r ? ", " : "") + "{\"hp\": " + std::to_string(200 + 80 * r) + ", \"tp\": " + o +
                 ", \"attack\": " + o + ", \"defense\": " + o + ", \"wisdom\": " + o + ", \"speed\": " + o +
                 ", \"ap\": " + o + "}";
    }
    std::string ranks;
    for (int r = 0; r < 10; r++)
        ranks += std::string(r ? ", " : "") + "{\"max_stage\": " + std::to_string(r < 8 ? 3 + r / 2 : 6) +
                 ", \"capacity\": " + std::to_string(capacity_at_rank0 + 16 * r) +
                 ", \"cells\": " + std::to_string(8 + r) + ", \"cage_levels\": " + std::to_string(r < 6 ? 1 : r < 8 ? 2 : 3) + "}";
    const int extension[] = {60, 5760, 11520, 17280, 24480, 30240, 0, 0};
    std::string ext;
    for (int i = 0; i < extension_entries; i++) ext += std::string(i ? ", " : "") + std::to_string(extension[i]);
    const char* categories[] = {"virus", "vaccine", "data", "dragon", "beast", "aquatic", "bird", "machine", "holy",
                                "insect_plant", "dark", "heat", "cold", "thunder", "light", "darkness", "hp", "tp",
                                "attack", "defense", "wisdom", "speed"};
    std::string modifiers;
    for (int i = 0; i < 22; i++) {
        const bool affinity = i < 11, hp = i == 16;
        modifiers += std::string(i ? ", " : "") + "\"" + categories[i] + "\": {\"summer\": " + (hp ? "10" : "2") +
                     ", \"winter\": 0, \"level1\": 2, \"level2\": 3, \"jitter\": " +
                     (affinity ? "4" : hp ? "20" : "2") + "}";
    }
    modifiers += R"(, "effect_satiety": {"summer": 0, "winter": 0, "level1": 1, "level2": 1, "jitter": 0},
        "effect_hp": {"summer": 0, "winter": 0, "level1": 2, "level2": 3, "jitter": 50},
        "effect_battles": {"summer": 0, "winter": 0, "level1": 1, "level2": 1, "jitter": 0},
        "effect_stress": {"summer": 0, "winter": 0, "level1": 1, "level2": 1, "jitter": 0},
        "effect_bond": {"summer": 0, "winter": 0, "level1": 1, "level2": 1, "jitter": 0},
        "effect_fatigue": {"summer": 0, "winter": 1, "level1": 1, "level2": 1, "jitter": 0})";
    return R"({"layer": "base", "format": 1, "extractor": 4, "stat_table": [)" + table + "], \"ranks\": [" + ranks +
           "], \"extension_by_stage\": [" + ext + "], \"modifiers\": {" + modifiers + "}}";
}
