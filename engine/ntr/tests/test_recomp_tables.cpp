// ydie: jump-table bounds found by the recompiler's analysis (recompiler/src/decode.cpp, thumb_jump_table).
// The code below is hand-assembled from the mwcc idioms; it is not taken from any game.
#include <cstdint>
#include <cstdio>
#include <vector>

#include "recomp/recomp.hpp"

static int failures = 0;
#define CHECK(cond)                                                       \
    do {                                                                  \
        if (!(cond)) {                                                    \
            std::fprintf(stderr, "%s:%d: CHECK(%s)\n", __FILE__, __LINE__, #cond); \
            failures++;                                                   \
        }                                                                 \
    } while (0)

static constexpr uint32_t kBase = 0x02000000;

static recomp::Program thumb_program(const std::vector<uint16_t>& code, uint32_t size) {
    recomp::Program p;
    recomp::Module m;
    m.id = recomp::kModMain;
    m.name = "main";
    m.base = kBase;
    m.data.assign(0x4000, 0);  // a module much larger than the function, as in a real overlay
    for (size_t i = 0; i < code.size(); i++) {
        m.data[2 * i] = uint8_t(code[i]);
        m.data[2 * i + 1] = uint8_t(code[i] >> 8);
    }
    p.modules.push_back(std::move(m));
    recomp::FunctionSeed s;
    s.module = recomp::kModMain;
    s.addr = kBase;
    s.size = size;
    s.thumb = true;
    p.config.functions.push_back(s);
    return p;
}

// mwcc switch on a value with a lower bound other than 0: the upper bound is checked on the value itself, then the
// index is rebased into another register (`mov rI, rV; sub rI, #lo; bmi default`). The table is followed by more of
// the comparison chain, not by a case, so the bound cannot be guessed from the nearest target.
static void test_thumb_table_with_rebased_index() {
    const std::vector<uint16_t> code = {
        0xb510,                                  // 00 push {r4, lr}
        0x2815,                                  // 02 cmp r0, #0x15
        0xdc0e,                                  // 04 bgt 0x24
        0x1c01,                                  // 06 mov r1, r0
        0x3910,                                  // 08 sub r1, #0x10
        0xd41d,                                  // 0a bmi 0x48 (default)
        0x1849,                                  // 0c add r1, r1, r1
        0x4479,                                  // 0e add r1, pc
        0x88c9,                                  // 10 ldrh r1, [r1, #6]
        0x0409,                                  // 12 lsl r1, r1, #16
        0x1409,                                  // 14 asr r1, r1, #16
        0x448f,                                  // 16 add pc, r1
        0x0016, 0x001a, 0x001e, 0x0022, 0x0026, 0x002a,  // 18 six entries: cases at 0x30 + 4*i
        0x2820,                                  // 24 cmp r0, #0x20
        0xd003,                                  // 26 beq 0x30
        0xe00e,                                  // 28 b 0x48
        0x46c0, 0x46c0, 0x46c0,                  // 2a nop x3
        0x2000, 0xbd10, 0x2001, 0xbd10, 0x2002, 0xbd10,  // 30 case i: mov r0, #i; pop {r4, pc}
        0x2003, 0xbd10, 0x2004, 0xbd10, 0x2005, 0xbd10,
        0x20ff, 0xbd10,                          // 48 default: mov r0, #0xff; pop {r4, pc}
    };
    recomp::Program p = thumb_program(code, 0x4c);
    recomp::Analysis a = recomp::analyze(p);
    const recomp::Function* f = a.find(recomp::kModMain, kBase);
    CHECK(f != nullptr);
    if (!f) return;
    auto it = f->instrs.find(kBase + 0x16);
    CHECK(it != f->instrs.end());
    if (it == f->instrs.end()) return;
    CHECK(it->second.flow == recomp::Flow::JumpTable);
    std::vector<uint32_t> want;
    for (uint32_t i = 0; i < 6; i++) want.push_back(kBase + 0x30 + 4 * i);
    CHECK(it->second.table == want);
    if (it->second.table != want) {
        std::fprintf(stderr, "  table has %zu entries:", it->second.table.size());
        for (uint32_t t : it->second.table) std::fprintf(stderr, " %08x", t);
        std::fprintf(stderr, "\n");
    }
    CHECK(f->warnings.empty());
    for (const auto& w : f->warnings) std::fprintf(stderr, "  warning: %s\n", w.c_str());
}

int main() {
    test_thumb_table_with_rebased_index();
    if (failures) {
        std::fprintf(stderr, "%d check(s) failed\n", failures);
        return 1;
    }
    std::printf("recomp tables: ok\n");
    return 0;
}
