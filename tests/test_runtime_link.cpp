// The ntr runtime and the melonDS core link into a program: taking Runtime::create's address makes the linker resolve
// the runtime and everything it uses. Nothing is run (that needs the user's ROM and the recompiled game).
#include "ntr/runtime.hpp"

#include <cstdio>
#include <cstring>

int main() {
    auto create = &ntr::Runtime::create;
    const bool ok = create != nullptr && std::strcmp(ntr::last_fatal(), "") == 0;
    std::printf("ntr runtime linked: %s\n", ok ? "ok" : "FAILED");
    return ok ? 0 : 1;
}
