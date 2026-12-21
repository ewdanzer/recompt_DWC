// ydie: WebAssembly emission, for the runtime in a browser. Same analysis, cycle counts and polls as the C emitter.
//
// A browser has no portable way to switch between host stacks, so the generated code keeps no guest state on one. Every
// guest function becomes `fn(label) -> next`:
//   label   0 to call the function, k to go on inside it (see tokens)
//   next    the guest address to go on at. A caller that gets back the return address it gave goes on; any other
//           value it hands to its own caller, down to the dispatcher (Runtime), which can go on at any address that a
//           call may return to. kWasmUnwind: the runtime knows where to go on (another guest thread, the next frame).
// Guest registers and flags live in NtrCpu; wasm locals hold them only between two places where others may look.
//
// A token (NTR_TOKEN_BASE) names a place inside a function: a function index and a label.
#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "ntr/recomp.h"
#include "recomp/recomp.hpp"

namespace recomp {

constexpr uint32_t kWasmUnwind = NTR_UNWIND;
constexpr uint32_t wasm_token(uint32_t function, uint32_t label) { return NTR_TOKEN_BASE | (function << 15) | label; }
constexpr uint32_t kWasmMaxFunctions = (NTR_TOKEN_END - NTR_TOKEN_BASE) >> 15;

// The functions the generated module imports from the runtime, in this order, as "e"."0", "e"."1", ...
// X(name, parameters, results): counts of i32.
#define NTR_WASM_IMPORTS(X)                                                                                   \
    X(read32, 1, 1)     /* (address) memory that the page tables do not cover */                              \
    X(read16, 1, 1)                                                                                           \
    X(read8, 1, 1)                                                                                            \
    X(write32, 2, 0)    /* (address, value) */                                                                \
    X(write16, 2, 0)                                                                                          \
    X(write8, 2, 0)                                                                                           \
    X(lookup, 1, 1)     /* (address | Thumb bit) the table index of the function there, 0 if there is none */ \
    X(poll, 1, 1)       /* (where to go on) scheduler events and IRQs; not 0: return kWasmUnwind */           \
    X(halt, 1, 1)       /* (where to go on) wait for interrupt; likewise */                                   \
    X(swi, 3, 1)        /* (number, address, where to go on) likewise */                                      \
    X(hook, 1, 1)       /* (table index of a host function) runs it; the guest address to go on at */         \
    X(get_spsr, 0, 1)                                                                                         \
    X(set_spsr, 2, 0)   /* (value, mask) */                                                                   \
    X(set_cpsr, 2, 0)   /* (value, mask) */                                                                   \
    X(get_user_reg, 1, 1)                                                                                     \
    X(set_user_reg, 2, 0)                                                                                     \
    X(mrc, 1, 1)        /* (cp << 16 | crn << 8 | crm << 4 | op2) */                                          \
    X(mcr, 2, 0)        /* (the same, value) */                                                               \
    X(fault, 3, 0)      /* (WasmFault, address, detail) does not return */

enum class WasmFault : uint32_t { Undefined, BadJump, NotRecompiled, ExceptionReturn };

// Where things are in the memory and the table that the module shares with the runtime.
struct WasmEnv {
    uint32_t cpu = 0;                       // the NtrCpu
    uint32_t read_pages = 0, write_pages = 0;  // the page tables themselves (1 << 20 pointers)
    uint32_t table_base = 0;                // where the module's functions go in the table
    std::map<std::string, uint32_t> hooks;  // table index of each host function named by hooks.txt
    bool names = false;                     // with a name section, for profilers
};

struct WasmGame {
    struct Place {
        uint32_t addr;   // bit 0: Thumb
        int module;
        uint32_t value;  // functions: function index. sites: token
    };
    struct Overlay {
        int module;
        uint32_t base, size;
        bool interpret;
        std::vector<std::pair<uint32_t, uint32_t>> probes;  // address, value: resident when all match
    };
    std::vector<uint8_t> module;    // the binary
    uint32_t function_count = 0;    // table entries it fills
    std::vector<Place> functions;   // what can be called
    std::vector<Place> sites;       // where a call may return to
    std::vector<Overlay> overlays;
    size_t instructions = 0;

    // One blob, to keep between visits.
    std::vector<uint8_t> save() const;
    static bool load(const uint8_t* data, size_t size, WasmGame& out);
};

WasmGame emit_wasm(const Program& program, const Analysis& analysis, const WasmEnv& env);

}  // namespace recomp
