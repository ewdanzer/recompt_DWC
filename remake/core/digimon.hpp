// A Digimon of the farm and what the farm keeps (docs/rom-facts.md, "Estado da fazenda para o remake" and
// "Cuidado na base"). Care values are in the original's units: counters go up on odd played minutes.
#pragma once
#include <array>
#include <cstdint>
#include <string>

#include "species.hpp"

namespace remake::core {

struct Digimon {
    std::string species;                    // the species' ID ("botamon"), kept even when the table lacks it
    uint32_t stage = 0;
    uint32_t satiety = 0;                   // record +0x08, at most care.max_satiety
    uint32_t stage_clock = 0;               // +0x194: +1 on odd minutes, +540 over the night; 0 on evolving
    uint32_t next_hunger = 0;               // stage_clock value of the next satiety drop
    uint32_t since_waste = 0;               // +0x198: 0 when a waste comes, +540 over the night
    uint32_t food_on_floor = 0;             // points of food put down for it and not eaten (4 per portion)
    bool eating = false;                    // going to the food or eating it
    uint32_t meal_timer = 0;                // minutes to the next satiety point while eating
    // Carried as they are: no rule of this plan changes them.
    uint32_t hp = 0, tp = 0, max_hp = 0, max_tp = 0, attack = 0, defense = 0, wisdom = 0, speed = 0;
    bool injured = false, sick = false, near_death = false;
    // Growth (docs/desenho-remake-ciclo-treino.md): the 11 affinity counters in Category order (+0x108..+0x130, no
    // bound), the 5 AP (+0x78..+0x88), and what the evolution rules read.
    std::array<int32_t, 11> affinity{};
    int32_t heat = 0, cold = 0, thunder = 0, light = 0, darkness = 0;
    uint32_t generation = 0;     // +0x44: returns to egg, at most 100
    uint32_t care_mistakes = 0;  // +0x45
    uint32_t battles = 0, wins = 0;  // in this stage (+0x24, +0x28)
    uint32_t bond = 0;           // +0x20, at most 100: 50 or more lets the deadline be extended at the deadline
    uint32_t fatigue = 0;        // +0x48, at most 100: training, lost battles and protein raise it, a bandage clears it
    // Health (health.hpp; docs/rom-facts.md, "Saúde e estresse"), in ticks where it counts time.
    uint32_t stress = 0;           // +0x1C, at most 100, where it falls sick
    uint32_t boost = 0;            // +0x4C: whole portions of protein eaten since the last battle, at most 5
    uint32_t protein_bites = 0;    // +0x4E, in points of 4 bites: at 4, one more of boost and of fatigue
    uint32_t protein_on_floor = 0;  // how much of food_on_floor is protein; it is eaten first
    uint32_t food_age = 0;         // ticks since the last food was put on the floor (the item's +0x14)
    uint32_t since_dirty = 0;      // +0x1A8: ticks bothered by the waste
    uint32_t untreated = 0;        // +0x188: ticks sick or injured
    uint32_t starving = 0;         // +0x18C: ticks with satiety below 3
    uint32_t dying = 0;            // +0x190: ticks near death
    uint32_t petting = 0;          // ticks left of the petting under way
    // Where it lives and who with (cages.hpp; docs/rom-facts.md, "Cercados e fazenda"), in ticks where it counts time.
    std::string home = "waiting_room";  // +0x14: a cage on the plot
    uint32_t crowded = 0;          // +0x1AC: with more in the cage than fit
    uint32_t cramped = 0;          // +0x1BC: too big for its cage
    uint32_t lonely = 0;           // +0x1B0: a coward with no mate
    uint32_t company = 0;          // +0x1B4: with a mate
    uint32_t exposed = 0;          // +0x1B8: healthy beside a sick one
    // The battle (docs/rom-facts.md, "Golpes" and "Natureza"): the SP (+0x134, +0x138: SP n, 0 none) and the nature
    // (+0x18, 0..7), kept through evolution and egg returns; in the infirmary (task 13 of the battle plan).
    std::array<uint32_t, 2> sp{};
    uint32_t nature = 0;
    // What the last one left (invented: docs/desenho-remake-heranca.md). An egg's: where each stat will start in its range,
    // in thousandths (HP, TP, attack, defense, wisdom, speed, then the AP). For life: the SP, 0 none.
    std::array<uint32_t, 11> legacy{};
    uint32_t legacy_sp = 0;
    uint32_t fierce = 0, gentle = 0;  // 0 to 100 (personality.hpp)
    std::string plan;  // the cage where the farm's trainer trains it, "" for none (docs/desenho-remake-treinador.md)
    bool resting = false;
    bool deadline_extended = false;  // +0x54
    uint32_t deadline_override = 0;  // the extended deadline (0: the species')
    uint32_t hatch_at = 0;           // core minutes when an egg hatches; eggs only
    // From the species table on load (apply_species), never saved: its species' care parameters, or those of the
    // first species of its stage when the table does not know its species (unknown_species).
    CareParams care;
    bool unknown_species = false;
    // The base object's +0x460 (ov018:0x0211CBD8): ticks toward the next HP step, counted while HP is below the
    // maximum. Never saved: the original builds the object when the base opens, so it is 0 on loading and every morning.
    uint32_t regen_ticks = 0;
    bool operator==(const Digimon&) const = default;
};

struct Stock {
    uint32_t food = 0, protein = 0, bandages = 0, medicine = 0;  // global state + 0x10CC
    bool operator==(const Stock&) const = default;
};

// A waste on the floor: who made it (index in Farm::digimon, and species), when (core minutes) and in which cage.
struct Waste {
    int32_t digimon = 0;
    std::string species;
    uint32_t minutes = 0;
    std::string cage = "waiting_room";
    bool operator==(const Waste&) const = default;
};

}  // namespace remake::core
