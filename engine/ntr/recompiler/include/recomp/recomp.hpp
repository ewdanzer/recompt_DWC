// ntr-recomp: static recompiler from DS ARM9 (ARMv5TE, ARM + Thumb) code to C.
#pragma once

#include <cstdint>
#include <filesystem>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace ntr {
class Rom;
}

namespace recomp {

constexpr int kModMain = 0;
constexpr int kModItcm = 1;
constexpr int kModDtcm = 2;
constexpr int kModArm7 = 3;
constexpr int kModOverlayBase = 100;
// Code regions (regions.txt): code carried inside an overlay and copied elsewhere (ITCM) at run time. They are
// overlay-like for the runtime, which tells them apart from what else lives at that address by probe words.
constexpr int kModRegionBase = kModOverlayBase + 500;

inline bool is_overlay(int module) { return module >= kModOverlayBase; }
inline bool is_region(int module) { return module >= kModRegionBase; }

// A contiguous block of guest code/data at a fixed run address.
struct Module {
    int id = 0;
    std::string name;  // "main", "itcm", "ov023", ...
    uint32_t base = 0;
    int parent = -1;   // regions: the module that carries the code and calls into it
    bool interpret = false;  // regions: not recompiled; the runtime interprets it while it is resident
    std::vector<uint8_t> data;

    uint32_t end() const { return base + uint32_t(data.size()); }
    bool contains(uint32_t addr, uint32_t size = 1) const {
        return addr >= base && uint64_t(addr) + size <= uint64_t(base) + data.size();
    }
    uint32_t read32(uint32_t addr) const;
    uint16_t read16(uint32_t addr) const;
};

struct FunctionSeed {
    int module = 0;
    uint32_t addr = 0;
    uint32_t size = 0;
    bool thumb = false;
    std::string name;
    bool dsprot = false;
};

struct Hook {
    int module = 0;
    uint32_t addr = 0;
    std::string replacement;  // C function name taking (NtrCpu*)
    bool before = false;      // call it on entry, then run the recompiled body (instead of replacing the body)
    bool instead = false;     // call it on entry; it returns nonzero if it did the call, 0 to run the recompiled body
};

struct Config {
    std::vector<FunctionSeed> functions;
    std::vector<Hook> hooks;
};

// ydie: hand-written code that does not keep to the call/return conventions (regions.txt, `whole`): a return address
// pushed in one routine and popped in another, calls and jumps through tables of absolute addresses. Its routines
// become C functions that name the guest address to go on at (in R(15)), and a loop runs them until the block returns to
// its caller. Only its known functions can be entered from outside, and they must be called like any other function.
struct WholeBlock {
    int module = 0;  // the module that holds the code, at its run address
    uint32_t base = 0;
    uint32_t size = 0;
    uint32_t cost = 100;  // hundredths of a cycle per instruction (`cost=N`); 100 is what all other code counts

    bool contains(uint32_t addr) const { return addr - base < size; }
};

struct Program {
    std::vector<Module> modules;  // indexed by position; use find_module() for ids
    std::vector<WholeBlock> whole;
    Config config;

    const Module* find_module(int id) const;
    const Module* module_by_name(const std::string& name) const;
    // A region whose parent module already holds the same bytes at the same addresses (regions.txt with source =
    // run address): code that runs where it was loaded, such as hand-written code inside an autoload.
    bool in_place(const Module& region) const;
    // Code at `addr` in `module` that is not recompiled: an `interpret` region, or the parent's own code under an
    // `interpret` region that runs in place. Calls to it reach the runtime, which interprets it.
    bool interpreted(int module, uint32_t addr) const;
    // The `whole` block that holds the code at `addr` in `module`, or null.
    const WholeBlock* whole_block(int module, uint32_t addr) const;
};

// Build the module list from a ROM: ARM9 static ("main"), autoloads ("itcm"/"dtcm") and all ARM9 overlays.
Program load_program(const ntr::Rom& rom);
// Add the code regions listed in regions.txt (optional) as modules.
void load_regions(Program& program, const std::filesystem::path& dir);
// Load functions.txt and hooks.txt from a per-game config directory.
Config load_config(const Program& program, const std::filesystem::path& dir);

// ---- analysis ----

enum class Flow : uint8_t {
    Normal,        // continues to the next instruction
    Jump,          // direct branch (possibly conditional)
    Call,          // direct BL/BLX to `target`
    IndirectJump,  // write to PC from a register/memory
    IndirectCall,  // BLX reg
    JumpTable,     // computed jump with known targets in `table`
    Undefined,     // not decodable; execution must not reach here
};

struct Instr {
    uint32_t addr = 0;
    uint32_t op = 0;  // ARM word; Thumb halfword; Thumb BL pair = prefix | (suffix << 16)
    uint8_t size = 4;
    bool thumb = false;
    Flow flow = Flow::Normal;
    uint8_t cond = 0xE;  // ARM condition (0xE = always). Thumb conditional branches also use it.
    uint32_t target = 0;
    bool target_thumb = false;
    bool link = false;            // Jump that also sets LR (Thumb BL used as a long branch)
    std::vector<uint32_t> table;  // JumpTable targets

    bool falls_through() const {
        if (cond != 0xE) return true;
        return flow == Flow::Normal || flow == Flow::Call || flow == Flow::IndirectCall;
    }
};

// Classify one instruction (no module needed except for the Thumb BL pair suffix).
Instr decode(const Module& m, uint32_t addr, bool thumb);
// Registers an instruction may write (bit n = rN). Conservative: unknown forms return 0xFFFF.
uint32_t regs_written(const Instr& in);

// ydie: a short ARM routine that starts by storing registers, sp and lr among them, through another register, and
// returns (setjmp), or that starts by loading them and goes where they say (longjmp).
enum class ContextRoutine : uint8_t { None, Save, Restore };
ContextRoutine context_routine(const Module& m, uint32_t entry);

struct Function {
    int module = 0;
    uint32_t entry = 0;
    bool thumb = false;
    uint32_t extent = 0;  // size from the config seed (0 = unknown); BL inside it is a long branch
    std::string name;  // optional symbolic name
    std::string hook;  // non-empty: body replaced by a call to this C function
    std::string hook_before;  // non-empty: called on entry, before the recompiled body
    std::string hook_instead;  // non-empty: called on entry; the recompiled body runs if it returns 0
    bool encrypted = false;
    const WholeBlock* block = nullptr;  // an entry of a `whole` block: runs the block's body from `entry`
    std::map<uint32_t, Instr> instrs;
    std::set<uint32_t> labels;
    // ydie: a coroutine, a function that calls both a setjmp and a longjmp (context_routine): the calls to the longjmp,
    // and the places after the calls to the setjmp, where they go on.
    std::set<uint32_t> restores, resumes;
    std::vector<std::string> warnings;

    std::string c_name() const;
};

// The code of a `whole` block, shared by its entries.
struct BlockBody {
    WholeBlock block;
    // One per routine (from an entry or a call target to the next). Not one C function for all of it: with 6000
    // instructions and 700 places to land, clang 18 -O1 read a stack slot that it had never written.
    std::vector<Function> parts;
    // Where the loop may have to go on: entries, return addresses, addresses in the block's tables, jumps to another part.
    std::set<uint32_t> targets;
    std::vector<std::string> warnings;

    std::string c_name() const;
};

struct Analysis {
    std::vector<Function> functions;
    std::vector<BlockBody> blocks;  // one per Program::whole
    std::map<std::pair<int, uint32_t>, size_t> index;  // (module, entry) -> functions[]
    std::vector<std::string> warnings;
    size_t discovered = 0;  // functions found beyond the config seeds

    const Function* find(int module, uint32_t entry) const;
};

Analysis analyze(const Program& program);

// Module that owns code at `addr` when called from `from_module`. Returns nullopt for addresses
// that need runtime resolution (overlay regions seen from outside, or unknown memory).
std::optional<int> static_target_module(const Program& program, int from_module, uint32_t addr);

// Words (address, value) that tell an overlay from every other module at its addresses.
std::vector<std::pair<uint32_t, uint32_t>> overlay_probes(const Program& program, const Module& overlay);

// ---- C emission ----

struct EmitOptions {
    // Fixed shard count so build systems know the output file names (funcs_000.c .. funcs_NNN.c) in advance.
    size_t shards = 64;
};

struct EmitStats {
    size_t files = 0;
    size_t functions = 0;
    size_t instructions = 0;
};

EmitStats emit_c(const Program& program, const Analysis& analysis, const std::filesystem::path& out_dir,
                 const EmitOptions& options = {});

// Generated sources start with this marker; the copyright guard refuses to commit them.
inline constexpr const char* kGeneratedMarker = "@ntr-recomp-generated";

}  // namespace recomp
