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

struct DigimonState {
    uint32_t species = 0, stage = 0, satiety = 0, hp = 0, tp = 0, max_hp = 0, max_tp = 0, attack = 0, defense = 0,
             wisdom = 0, speed = 0;
    bool injured = false, sick = false, near_death = false;
    std::string name, sprite_base;  // from the species table: "BOTAMON", "m007_botamon"
};

struct FarmSnapshot {
    uint64_t frame = 0;
    uint32_t scene = 0, minutes = 0, year = 0, money = 0, days = 0;  // minutes since the start of the year
    std::vector<DigimonState> digimon;  // only the first Digimon for now: the stride between records is not known
};

FarmSnapshot read_farm(RamReader& ram, uint64_t frame);

}  // namespace remake::oracle
