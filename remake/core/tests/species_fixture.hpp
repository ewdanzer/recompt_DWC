// For the core's tests: a species table with the slice's Botamon (as the base layer from the ROM gives it:
// docs/rom-facts.md, "Registro da espécie") and the new game's farm on it, which is the slice save at the base.
#pragma once

#include <cstdio>
#include <cstdlib>
#include <string>

#include "farm_json.hpp"
#include "species.hpp"

inline const char* kBotamonLayer = R"({"layer": "base", "format": 1, "extractor": 3, "species": [
    {"id": "botamon", "index": 14, "name": "BOTAMON", "sprite_base": "m007_botamon", "stage": 1,
     "care": {"max_satiety": 6}, "deadline": 1440, "size": 12,
     "stat_levels": {"hp": 1, "tp": 0, "attack": 0, "defense": 0, "wisdom": 0, "speed": 0, "heat": 1, "cold": 0, "thunder": 0, "light": 0, "darkness": 0}}]})";

inline remake::core::SpeciesTable botamon_table() {
    std::string error;
    auto t = remake::core::SpeciesTable::load(kBotamonLayer, error);
    if (!t) {
        std::fprintf(stderr, "botamon_table: %s\n", error.c_str());
        std::abort();
    }
    return *t;
}

inline remake::core::Farm slice_farm() {
    std::string error;
    auto f = remake::core::new_game(botamon_table(), error);
    if (!f) {
        std::fprintf(stderr, "slice_farm: %s\n", error.c_str());
        std::abort();
    }
    return *f;
}
