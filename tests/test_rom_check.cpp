// test_rom_check <rom.nds>: the port accepts the known dump and copies with the same code, and refuses any other ROM.
// Every altered ROM is built in memory from the user's own dump; nothing is written.
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "known_rom.hpp"

static int failures = 0;

static void expect(const char* what, std::vector<uint8_t> bytes, ydie::RomMatch want, const char* needle = nullptr) {
    std::string got;
    bool ok;
    try {
        const ntr::Rom rom = ntr::Rom::from_bytes(std::move(bytes));
        const ydie::RomCheck c = ydie::check_rom(rom);
        got = c.message;
        ok = c.match == want && (!needle || c.message.find(needle) != std::string::npos);
    } catch (const ntr::RomError& e) {
        got = std::string("unreadable: ") + e.what();
        ok = want == ydie::RomMatch::Rejected;  // a ROM too damaged to read is refused as well
    }
    std::printf("%-4s %-34s %s\n", ok ? "ok" : "FAIL", what, got.c_str());
    if (!ok) failures++;
}

static void flip(std::vector<uint8_t>& b, size_t at) { b.at(at) ^= 0xFF; }

int main(int argc, char** argv) {
    if (argc != 2) {
        std::fprintf(stderr, "usage: test_rom_check <rom.nds>\n");
        return 2;
    }
    std::ifstream f(argv[1], std::ios::binary);
    const std::vector<uint8_t> clean{std::istreambuf_iterator<char>(f), {}};
    const ntr::Rom rom = ntr::Rom::from_bytes(clean);
    const ntr::RomHeader& h = rom.header();
    using M = ydie::RomMatch;

    expect("known dump", clean, M::Exact);
    expect("trimmed dump", {clean.begin(), clean.begin() + ydie::rom_used_size()}, M::SameCode);

    {
        auto b = clean;
        flip(b, h.arm9_rom_offset + 0x100);
        expect("1 byte changed in ARM9", b, M::Rejected, "ARM9");
    }
    {
        auto b = clean;
        flip(b, h.arm7_rom_offset + 0x100);
        expect("1 byte changed in ARM7", b, M::Rejected, "ARM7");
    }
    {
        auto b = clean;
        const ntr::OverlayEntry& ov9 = rom.overlays9().at(9);
        const size_t at = size_t(rom.fat_file(ov9.file_id).data() - rom.bytes().data()) + 0x100;
        flip(b, at);
        expect("1 byte changed in overlay 9", b, M::Rejected, "overlay 9");
    }
    {
        auto b = clean;
        std::memcpy(&b[0x0C], "YDIP", 4);
        expect("another game code", b, M::Rejected, "game code");
    }
    {
        auto b = clean;
        b[0x1E] = 1;
        expect("another revision", b, M::Rejected, "revision");
    }
    {
        auto b = clean;
        // A data file of NitroFS (not code): the port's rules accept it, its code is the known one.
        const ntr::NitroFile* file = nullptr;
        for (const ntr::NitroFile& nf : rom.files())
            if (nf.size > 0 && nf.id >= rom.overlays9().size()) { file = &nf; break; }
        if (!file) {
            std::fprintf(stderr, "no NitroFS data file\n");
            return 1;
        }
        flip(b, file->offset);
        expect("1 byte changed in a data file", b, M::SameCode);
    }
    expect("dump cut off inside ARM7", {clean.begin(), clean.begin() + h.arm7_rom_offset + 0x100}, M::Rejected);

    if (failures) {
        std::fprintf(stderr, "%d case(s) failed\n", failures);
        return 1;
    }
    return 0;
}
