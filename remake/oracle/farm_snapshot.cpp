#include "farm_snapshot.hpp"

#include <cstring>

namespace remake::oracle {

namespace {

constexpr uint32_t kRamBase = 0x02000000;
constexpr uint32_t kRamSize = 4 * 1024 * 1024;

// Addresses and offsets of the farm's state (docs/rom-facts.md, "Farm state").
constexpr uint32_t kScene = 0x0210CEB0;          // 3 = the base
constexpr uint32_t kMinutes = 0x02112518;        // minutes since the start of the year
constexpr uint32_t kGameState = 0x02103468;      // -> +0x08 year, +0x1574 money, +0x1B98 days
constexpr uint32_t kDigimonList = 0x0211247C;    // -> +0x04 count, +0x0C first record
constexpr uint32_t kSpeciesTable = 0x020C1978;   // 0x84 bytes each: +0x00 name, +0x04 sprite base, +0x0C stage
constexpr uint32_t kSpeciesEntrySize = 0x84;
constexpr uint32_t kMaxSpecies = 512;            // far above the real count; guards a garbage species number
constexpr uint32_t kMaxName = 32;
constexpr uint32_t kRecordSize = 0x1C4;         // the record's fields read here end at +0x1C0
constexpr uint32_t kWasteSlots = 41, kWasteSlotSize = 24;  // the waste table: kind, x, y, -, active, species

uint32_t u32(RamReader& ram, uint32_t address) {
    std::vector<uint8_t> b = ram.read(address, 4);
    if (b.size() != 4) return 0;
    uint32_t v;
    std::memcpy(&v, b.data(), 4);
    return v;
}

std::string c_string(RamReader& ram, uint32_t address) {
    std::vector<uint8_t> b = ram.read(address, kMaxName);
    std::string s;
    for (uint8_t c : b) {
        if (c == 0) break;
        s.push_back(static_cast<char>(c));
    }
    return s;
}

}  // namespace

DumpReader::DumpReader(std::vector<uint8_t> main_ram) : ram_(std::move(main_ram)) {}

std::vector<uint8_t> DumpReader::read(uint32_t address, uint32_t size) {
    if (address < kRamBase) return {};
    const uint64_t offset = address - kRamBase;
    if (offset + size > ram_.size() || offset + size > kRamSize) return {};
    return {ram_.begin() + offset, ram_.begin() + offset + size};
}

FarmSnapshot read_farm(RamReader& ram, uint64_t frame) {
    FarmSnapshot s;
    s.frame = frame;
    s.scene = u32(ram, kScene);
    s.minutes = u32(ram, kMinutes);
    if (uint32_t state = u32(ram, kGameState)) {
        s.year = u32(ram, state + 0x08);
        s.money = u32(ram, state + 0x1574);
        s.days = u32(ram, state + 0x1B98);
        if (std::vector<uint8_t> b = ram.read(state + 0x10CC, 8); b.size() == 8) {
            auto u16 = [&b](int i) { return uint32_t(b[2 * i]) | uint32_t(b[2 * i + 1]) << 8; };
            s.stock = Stock{u16(0), u16(1), u16(2), u16(3)};
        }
        if (uint32_t table = u32(ram, state + 0x9C)) {
            std::vector<uint8_t> w = ram.read(table, kWasteSlots * kWasteSlotSize);
            for (uint32_t i = 0; w.size() == kWasteSlots * kWasteSlotSize && i < kWasteSlots; i++) {
                uint32_t active;
                std::memcpy(&active, w.data() + i * kWasteSlotSize + 0x10, 4);
                s.waste += active != 0;
            }
        }
    }
    const uint32_t list = u32(ram, kDigimonList);
    if (list == 0 || u32(ram, list + 0x04) == 0) return s;
    const uint32_t record = u32(ram, list + 0x0C);
    std::vector<uint8_t> r = ram.read(record, kRecordSize);
    if (r.size() != kRecordSize) return s;
    auto field = [&r](uint32_t offset) {
        uint32_t v;
        std::memcpy(&v, r.data() + offset, 4);
        return v;
    };
    DigimonState d;
    d.species = field(0x00);
    d.satiety = field(0x08);
    d.hp = field(0x58);
    d.tp = field(0x5C);
    d.max_hp = field(0x60);
    d.max_tp = field(0x64);
    d.attack = field(0x68);
    d.defense = field(0x6C);
    d.wisdom = field(0x70);
    d.speed = field(0x74);
    d.injured = field(0x13C) != 0;
    d.sick = field(0x140) != 0;
    d.near_death = field(0x144) != 0;
    d.care.hunger_ticks = field(0x0C);
    d.care.hunger_clock = field(0x194);
    d.care.since_meal = field(0x17C);
    d.care.since_waste = field(0x198);
    d.care.bites = field(0x19C);
    d.care.life = field(0x180);
    d.care.record_address = record;
    if (d.species < kMaxSpecies) {
        const uint32_t entry = kSpeciesTable + kSpeciesEntrySize * d.species;
        d.name = c_string(ram, u32(ram, entry + 0x00));
        d.sprite_base = c_string(ram, u32(ram, entry + 0x04));
        d.stage = u32(ram, entry + 0x0C);
    }
    s.digimon.push_back(std::move(d));
    return s;
}

}  // namespace remake::oracle
