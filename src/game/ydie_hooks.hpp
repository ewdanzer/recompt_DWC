// The host functions that config/ydie/hooks.txt names, found by name when the game module is loaded.
#pragma once
#include "ntr/recomp.h"

extern "C" void ydie_os_irq_handler(NtrCpu* c);

namespace ydie {

// The hook of that name, or nullptr if this program has none.
void* find_hook(const char* name);

}  // namespace ydie
