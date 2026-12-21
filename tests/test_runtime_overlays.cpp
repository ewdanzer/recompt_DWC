// Overlays that share a slot (all 22 of YDIE's do): a call to an address goes to the overlay that is there now. If that
// one has no recompiled function at the address, but another has one, the code in memory runs (on the interpreter), not
// the other overlay's. No ROM needed: the console boots a made-up one, whose recompiled functions are written below.
#include <cstdint>
#include <cstdio>
#include <vector>

#include "ntr/recomp.h"
#include "ntr/runtime.hpp"

static int failures = 0;
#define CHECK(cond)                                                                \
    do {                                                                           \
        if (!(cond)) {                                                             \
            std::fprintf(stderr, "%s:%d: CHECK(%s)\n", __FILE__, __LINE__, #cond); \
            failures++;                                                            \
        }                                                                          \
    } while (0)

static constexpr uint32_t kEntry = 0x02000800, kSlot = 0x02100000, kFunction = kSlot + 0x20;
static constexpr uint32_t kProbeA = 0xAAAAAAAA, kProbeB = 0xBBBBBBBB;

static int g_calls_a = 0;
static uint32_t g_with_a = 0, g_with_b = 0;

// Overlay A's function, recompiled. Overlay B has other code at the same address, and no function known there.
static void function_a(NtrCpu* c) {
    g_calls_a++;
    c->r[0] = 0xA;
}

static uint32_t call_with(NtrCpu* c, uint32_t probe, uint32_t result) {
    ntr_wr32(c, kSlot, probe);
    ntr_wr32(c, kFunction, 0xE3A00000 | result);  // mov r0, #result
    ntr_wr32(c, kFunction + 4, 0xE12FFF1E);       // bx lr
    c->r[0] = 0;
    c->r[14] = kEntry + 0x40;
    ntr_call(c, kFunction);
    return c->r[0];
}

static void entry(NtrCpu* c) {
    g_with_a = call_with(c, kProbeA, 0xA);
    g_with_b = call_with(c, kProbeB, 0xB);
    for (;;) {  // until the host quits
        c->cycles += 100;
        if (c->cycles >= c->next_event) ntr_poll(c);
    }
}

struct OneFrame : ntr::Host {
    bool on_frame(const ntr::Frame&) override { return false; }
};

static void put32(std::vector<uint8_t>& d, uint32_t off, uint32_t v) {
    for (int i = 0; i < 4; i++) d[off + i] = uint8_t(v >> (8 * i));
}

int main() {
    std::vector<uint8_t> rom(0x20000, 0);
    const uint32_t header[] = {0x8000, kEntry, 0x02000000, 0x1000, 0xA000, 0x02380000, 0x02380000, 0x100};
    for (uint32_t i = 0; i < 8; i++) put32(rom, 0x20 + 4 * i, header[i]);  // ARM9 and ARM7: offset, entry, address, size
    put32(rom, 0x84, 0x4000);                                             // header size
    put32(rom, 0xA000, 0xEAFFFFFE);                                       // the ARM7: b .

    const NtrFuncEntry functions[] = {{kEntry, NTR_MODULE_MAIN, entry}, {kFunction, NTR_MODULE_OVERLAY(0), function_a}};
    const NtrOverlayInfo overlays[] = {{0, kSlot, 0x100, 0, 1, {kSlot}, {kProbeA}}, {1, kSlot, 0x100, 0, 1, {kSlot}, {kProbeB}}};
    OneFrame host;
    auto runtime = ntr::Runtime::create(std::move(rom), {functions, 2, overlays, 2}, host, {});
    CHECK(runtime->run() == 0);
    CHECK(g_with_a == 0xA && g_calls_a == 1);
    CHECK(g_with_b == 0xB);
    std::printf("overlay A there: %x, overlay B there: %x, A's function ran %d time(s)\n", g_with_a, g_with_b, g_calls_a);
    return failures ? 1 : 0;
}
