// ydie-romcheck <rom.nds>: is this the ROM the port supports? Run before the game code is recompiled from it.
// Exit status: 0 supported, 1 not supported, 2 usage, 3 unreadable.
#include <cstdio>

#include "known_rom.hpp"

int main(int argc, char** argv) {
    if (argc != 2) {
        std::fprintf(stderr, "usage: ydie-romcheck <rom.nds>\n");
        return 2;
    }
    try {
        const ntr::Rom rom = ntr::Rom::open(argv[1]);
        const ydie::RomCheck check = ydie::check_rom(rom);
        std::fprintf(check.ok() ? stdout : stderr, "%s: %s\n", argv[1], check.message.c_str());
        return check.ok() ? 0 : 1;
    } catch (const std::exception& e) {
        std::fprintf(stderr, "%s: %s\n", argv[1], e.what());
        return 3;
    }
}
