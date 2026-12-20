// The ROM this port supports: Digimon World Championship (USA), YDIE revision 0 (config/ydie/rom.toml).
#pragma once
#include <cstdint>
#include <string>

#include "ntr/rom.hpp"

namespace ydie {

enum class RomMatch {
    Exact,     // the known dump, byte for byte
    SameCode,  // another dump (a trimmed one, say) whose header code fields, ARM9, ARM7 and 22 overlays are identical
    Rejected,
};

struct RomCheck {
    RomMatch match = RomMatch::Rejected;
    std::string message;  // what was found; for a rejected ROM, the first difference
    bool ok() const { return match != RomMatch::Rejected; }
};

RomCheck check_rom(const ntr::Rom& rom);

// Size of the known dump's used data: a dump trimmed to this size is still the same game.
uint32_t rom_used_size();

}  // namespace ydie
