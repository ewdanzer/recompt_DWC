#include "known_rom.hpp"

#include <cstdio>
#include <span>

namespace ydie {

namespace {

struct ModuleFact {
    uint32_t rom_offset, entry, ram_address, size;
    const char* sha1;
};

struct OverlayFact {
    uint32_t id, size, bss;
    const char* sha1;
};

#include "ydie_rom_facts.inc"

constexpr uint32_t kOverlaySlot = 0x02112D80;  // every overlay of the game runs here (docs/rom-facts.md)

std::string hex(uint32_t v) {
    char b[16];
    std::snprintf(b, sizeof b, "0x%X", v);
    return b;
}

RomCheck reject(std::string why) { return {RomMatch::Rejected, std::move(why)}; }

// One of the two programs: where the header says it is, and its bytes.
std::string check_program(const char* what, uint32_t off, uint32_t entry, uint32_t ram, uint32_t size,
                          std::span<const uint8_t> file, const ModuleFact& f) {
    if (off != f.rom_offset || entry != f.entry || ram != f.ram_address || size != f.size)
        return std::string(what) + ": the header places it differently (offset " + hex(off) + ", entry " + hex(entry) +
               ", RAM " + hex(ram) + ", size " + hex(size) + ")";
    if (uint64_t(off) + size > file.size()) return std::string(what) + ": past the end of the file (cut-off dump?)";
    if (ntr::to_hex(ntr::sha1(file.subspan(off, size))) != f.sha1) return std::string(what) + ": its code differs";
    return {};
}

}  // namespace

uint32_t rom_used_size() { return kRomUsedSize; }

RomCheck check_rom(const ntr::Rom& rom) {
    const ntr::RomHeader& h = rom.header();
    if (h.game_code != "YDIE")
        return reject("not Digimon World Championship (USA): game code '" + h.game_code + "', YDIE expected");
    if (h.rom_version != 0)
        return reject("YDIE revision " + std::to_string(h.rom_version) + " is not supported (revision 0 expected)");
    if (ntr::to_hex(rom.sha1()) == kRomSha1) return {RomMatch::Exact, "Digimon World Championship (USA), known dump"};

    try {
        const std::span<const uint8_t> file = rom.bytes();
        if (std::string e = check_program("ARM9", h.arm9_rom_offset, h.arm9_entry, h.arm9_ram_addr, h.arm9_size, file,
                                          kArm9);
            !e.empty())
            return reject(e);
        if (std::string e = check_program("ARM7", h.arm7_rom_offset, h.arm7_entry, h.arm7_ram_addr, h.arm7_size, file,
                                          kArm7);
            !e.empty())
            return reject(e);

        const auto& ovs = rom.overlays9();
        constexpr size_t kCount = sizeof kOverlays / sizeof kOverlays[0];
        if (ovs.size() != kCount)
            return reject(std::to_string(ovs.size()) + " ARM9 overlays, " + std::to_string(kCount) + " expected");
        for (size_t i = 0; i < kCount; i++) {
            const ntr::OverlayEntry& e = ovs[i];
            const OverlayFact& f = kOverlays[i];
            char name[16];
            std::snprintf(name, sizeof name, "overlay %u", f.id);
            if (e.id != f.id || e.ram_addr != kOverlaySlot || e.ram_size != f.size || e.bss_size != f.bss ||
                e.compressed())
                return reject(std::string(name) + ": its table entry differs");
            if (ntr::to_hex(ntr::sha1(rom.fat_file(e.file_id))) != f.sha1) return reject(std::string(name) + ": its code differs");
        }
    } catch (const ntr::RomError& e) {
        return reject(std::string("cannot read the ROM's programs: ") + e.what());
    }
    return {RomMatch::SameCode, "Digimon World Championship (USA): not the known dump, but its code is identical"};
}

}  // namespace ydie
