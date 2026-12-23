// The farm's state, read out of the recompiled game's main RAM (addresses: docs/rom-facts.md, "Farm state").
// The vertical slice draws the farm from it (docs/plano-remake-hd2d.md, M1); later, the remake's core is checked
// against it.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace remake::oracle {

// Reads the DS's main RAM (0x02000000-0x023FFFFF). An address range outside it reads as empty.
struct RamReader {
    virtual ~RamReader() = default;
    virtual std::vector<uint8_t> read(uint32_t address, uint32_t size) = 0;
};

// A 4 MB copy of the main RAM (dwc-native --ram-dump N FILE).
class DumpReader : public RamReader {
public:
    explicit DumpReader(std::vector<uint8_t> main_ram);
    std::vector<uint8_t> read(uint32_t address, uint32_t size) override;

private:
    std::vector<uint8_t> ram_;
};

// The record's care counters (docs/rom-facts.md, "Cuidado na base"): all +1 on odd played minutes.
struct CareFields {
    uint32_t hunger_ticks = 0;    // +0x0C: back to 0 at 22:00, but not a clock after a meal
    uint32_t hunger_clock = 0;    // +0x194: +539 over the night; satiety drops follow it
    uint32_t since_meal = 0;      // +0x17C: stops at 240, 0 while eating
    uint32_t since_waste = 0;     // +0x198: 0 when a waste comes
    uint32_t bites = 0;           // +0x19C: bites of the meal under way, 0..3
    uint32_t life = 0;            // +0x180: not the life span (meaning not found)
    uint32_t record_address = 0;  // where the record is, for writes
};

struct DigimonState {
    uint32_t species = 0, stage = 0, satiety = 0, hp = 0, tp = 0, max_hp = 0, max_tp = 0, attack = 0, defense = 0,
             wisdom = 0, speed = 0;
    bool injured = false, sick = false, near_death = false;
    std::string name, sprite_base;  // from the species table: "BOTAMON", "m007_botamon"
    CareFields care;
};

// The care items in stock: four 16-bit counts at the global state + 0x10CC (arm9:0x02066AF8, category 3).
struct Stock {
    uint32_t food = 0, protein = 0, bandages = 0, medicine = 0;
};

struct FarmSnapshot {
    uint64_t frame = 0;
    uint32_t scene = 0, minutes = 0, year = 0, money = 0, days = 0;  // minutes since the start of the year
    std::vector<DigimonState> digimon;  // only the first Digimon for now: the stride between records is not known
    Stock stock;
    uint32_t waste = 0;  // active entries of the waste table (*(state + 0x9C), 41 of 24 bytes)
};

FarmSnapshot read_farm(RamReader& ram, uint64_t frame);

}  // namespace remake::oracle
