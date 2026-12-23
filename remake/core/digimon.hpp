// A Digimon of the farm and what the farm keeps (docs/rom-facts.md, "Estado da fazenda para o remake" and
// "Cuidado na base"). Care values are in the original's units: counters go up on odd played minutes.
#pragma once
#include <cstdint>

namespace remake::core {

struct Digimon {
    uint32_t species = 0, stage = 0;
    uint32_t satiety = 0, max_satiety = 0;  // record +0x08; 6 for the slice's Botamon (other stages not measured)
    uint32_t hunger_clock = 0;              // +0x194: +1 on odd minutes, +540 over the night
    uint32_t next_hunger = 0;               // hunger_clock value of the next satiety drop
    uint32_t since_waste = 0;               // +0x198: 0 when a waste comes, +540 over the night
    uint32_t food_on_floor = 0;             // points of food put down for it and not eaten (4 per portion)
    bool eating = false;                    // going to the food or eating it
    uint32_t meal_timer = 0;                // minutes to the next satiety point while eating
    // Carried as they are: no rule of this plan changes them.
    uint32_t hp = 0, tp = 0, max_hp = 0, max_tp = 0, attack = 0, defense = 0, wisdom = 0, speed = 0;
    bool injured = false, sick = false, near_death = false;
    bool operator==(const Digimon&) const = default;
};

struct Stock {
    uint32_t food = 0, protein = 0, bandages = 0, medicine = 0;  // global state + 0x10CC
    bool operator==(const Stock&) const = default;
};

// A waste on the floor: who made it (index in Farm::digimon, and species) and when (core minutes).
struct Waste {
    int32_t digimon = 0;
    uint32_t species = 0;
    uint32_t minutes = 0;
    bool operator==(const Waste&) const = default;
};

}  // namespace remake::core
