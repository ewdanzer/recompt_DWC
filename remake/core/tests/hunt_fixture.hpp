// For the core's hunt tests: a hunt layer in the format of hunt.schema.json, with invented gates, fees and lists over the
// species of growth_fixture.hpp. Nothing here comes from the ROM.
#pragma once

#include <string>

// One list: {"count": n, "entries": [...]} from "species:weight" pairs.
inline std::string hunt_list(int count, std::initializer_list<std::pair<const char*, int>> entries) {
    std::string s = "{\"count\": " + std::to_string(count) + ", \"entries\": [";
    bool first = true;
    for (const auto& [species, weight] : entries) {
        s += std::string(first ? "" : ", ") + "{\"species\": \"" + species + "\", \"weight\": " + std::to_string(weight) +
             "}";
        first = false;
    }
    return s + "]}";
}

// Three gates: gate_0 always open and free (its winter night list empty), gate_1 at rank 2 for 300, gate_2 for title 46
// at 1000.
inline std::string hunt_base_layer() {
    const std::string meadow_day_spring = hunt_list(4, {{"punimon", 2}, {"koromon", 1}, {"numemon", 1}});
    const std::string meadow_day = hunt_list(2, {{"tokomon", 1}, {"pagumon", 1}});
    const std::string meadow_night = hunt_list(3, {{"pagumon", 2}, {"numemon", 1}});
    const std::string empty = hunt_list(0, {});
    const std::string hills = hunt_list(2, {{"numemon", 1}, {"monzaemon", 1}});
    const std::string plant = hunt_list(2, {{"andromon", 1}, {"monzaemon", 1}});
    auto seasons = [](const std::string& a, const std::string& b, const std::string& c, const std::string& d) {
        return "[" + a + ", " + b + ", " + c + ", " + d + "]";
    };
    auto gate = [](int k, const char* name, const char* terrain, int fee, const std::string& unlock,
                   const std::string& day, const std::string& night) {
        return std::string("{\"id\": \"gate_") + std::to_string(k) + "\", \"index\": " + std::to_string(k) +
               ", \"name\": \"" + name + "\", \"description\": \"The " + name + ".\", \"terrain\": \"" + terrain +
               "\", \"fee\": " + std::to_string(fee) + ", \"icon\": " + std::to_string(k) + ", \"unlock\": " + unlock +
               ", \"lists\": {\"day\": " + day + ", \"night\": " + night + "}}";
    };
    return std::string(R"({"layer": "base", "format": 1, "extractor": 6, "gates": [)") +
           gate(0, "Meadow", "Grass", 0, R"({"kind": "always", "value": 0})",
                seasons(meadow_day_spring, meadow_day, meadow_day, meadow_day),
                seasons(meadow_night, meadow_night, meadow_night, empty)) +
           ", " +
           gate(1, "Hills", "Canyon", 300, R"({"kind": "rank", "value": 2})", seasons(hills, hills, hills, hills),
                seasons(hills, hills, hills, hills)) +
           ", " +
           gate(2, "Plant", "Factory", 1000, R"({"kind": "title", "value": 46, "title": "title_46"})",
                seasons(plant, plant, plant, plant), seasons(plant, plant, plant, plant)) +
           "]}";
}
