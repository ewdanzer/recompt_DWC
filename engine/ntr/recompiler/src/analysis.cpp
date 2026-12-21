// Function body discovery by reachability from each entry point.
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <deque>

#include "recomp/recomp.hpp"

namespace recomp {

std::string Function::c_name() const {
    char buf[64];
    const char* mod = module == kModMain ? "main" : module == kModItcm ? "itcm" : module == kModDtcm ? "dtcm" : nullptr;
    if (mod)
        std::snprintf(buf, sizeof buf, "fn_%s_%08x", mod, entry);
    else if (is_region(module))
        std::snprintf(buf, sizeof buf, "fn_rg%d_%08x", module - kModRegionBase, entry);
    else
        std::snprintf(buf, sizeof buf, "fn_ov%03d_%08x", module - kModOverlayBase, entry);
    return buf;
}

std::string BlockBody::c_name() const {
    Function f;
    f.module = block.module;
    f.entry = block.base;
    return f.c_name() + "_whole";
}

const Function* Analysis::find(int module, uint32_t entry) const {
    auto it = index.find({module, entry});
    return it == index.end() ? nullptr : &functions[it->second];
}

std::optional<int> static_target_module(const Program& program, int from_module, uint32_t addr) {
    // Same overlay: always resident together with the caller.
    if (is_overlay(from_module)) {
        const Module* self = program.find_module(from_module);
        if (self && self->contains(addr)) return from_module;
    }
    // A code region called from the module that carries it (or from a sibling region).
    const Module* from = program.find_module(from_module);
    const int family = from && from->parent >= 0 ? from->parent : from_module;
    for (const Module& m : program.modules)
        if (is_region(m.id) && m.parent == family && m.contains(addr)) return m.id;
    // A region's calls back into its parent overlay.
    if (from && from->parent >= 0) {
        const Module* p = program.find_module(from->parent);
        if (p && p->contains(addr)) return p->id;
    }
    for (const Module& m : program.modules) {
        if (is_overlay(m.id) || !m.contains(addr)) continue;
        return m.id;
    }
    return std::nullopt;
}

ContextRoutine context_routine(const Module& m, uint32_t entry) {
    if (!m.contains(entry, 4)) return ContextRoutine::None;
    const uint32_t first = m.read32(entry);
    // stm/ldm rN, {.., sp, lr}: always executed, no user-bank transfer (that is a thread switch), no pc, rN is not sp.
    if ((first & 0xFE40E000) != 0xE8006000 || ((first >> 16) & 15) == 13) return ContextRoutine::None;
    for (uint32_t a = entry + 4; a < entry + 32 && m.contains(a, 4); a += 4) {
        const uint32_t op = m.read32(a);
        if (op == 0xE12FFF1E) return first & (1u << 20) ? ContextRoutine::Restore : ContextRoutine::Save;
        // Up to the return, only what sets the result: data processing whose destination is not sp, lr or pc.
        const bool immediate = (op & 0x0E000000) == 0x02000000, shifted = (op & 0x0E000000) == 0 && (op & 0x90) != 0x90;
        if ((!immediate && !shifted) || ((op >> 12) & 15) >= 13) break;
    }
    return ContextRoutine::None;
}

namespace {

std::string hex(uint32_t v) {
    char b[16];
    std::snprintf(b, sizeof b, "%08x", v);
    return b;
}

struct Builder {
    const Program& program;
    Analysis& out;
    std::deque<size_t> queue;

    size_t add_function(int module, uint32_t entry, bool thumb, std::string name = {}) {
        if (program.interpreted(module, entry)) return SIZE_MAX;
        auto key = std::make_pair(module, entry);
        auto it = out.index.find(key);
        if (it != out.index.end()) {
            Function& f = out.functions[it->second];
            if (f.thumb != thumb)
                out.warnings.push_back("mode conflict for " + f.c_name() + ": called as " + (thumb ? "Thumb" : "ARM"));
            return it->second;
        }
        Function f;
        f.module = module;
        f.entry = entry;
        f.thumb = thumb;
        f.name = std::move(name);
        f.block = program.whole_block(module, entry);
        if (f.block && thumb) out.warnings.push_back("Thumb entry into a `whole` block (ARM only): " + f.c_name());
        out.functions.push_back(std::move(f));
        out.index[key] = out.functions.size() - 1;
        queue.push_back(out.functions.size() - 1);
        return out.functions.size() - 1;
    }

    bool is_entry(int module, uint32_t addr) const { return out.index.count({module, addr}) != 0; }

    // The function a direct call (or a jump out of a `whole` block) goes to.
    void add_callee(int module, const Instr& in) {
        auto tm = static_target_module(program, module, in.target);
        if (tm && program.find_module(*tm)->contains(in.target, in.target_thumb ? 2 : 4))
            add_function(*tm, in.target, in.target_thumb);
    }

    // What the function a direct call goes to does with the registers, if it is one that is recompiled as it is.
    ContextRoutine callee_context(int module, const Instr& in) const {
        auto tm = static_target_module(program, module, in.target);
        const Function* f = tm && !in.target_thumb ? out.find(*tm, in.target) : nullptr;
        if (!f || !f->hook.empty() || !f->hook_before.empty() || !f->hook_instead.empty() || f->encrypted || f->block)
            return ContextRoutine::None;
        return context_routine(*program.find_module(*tm), in.target);
    }

    // The code of a `whole` block: everything reachable inside it from its entries, from the return addresses it makes
    // and from the addresses in its tables (any word of the block that is an address in the block).
    BlockBody explore_block(const WholeBlock& w) {
        const Module& m = *program.find_module(w.module);
        BlockBody b;
        b.block = w;
        std::map<uint32_t, Instr> instrs;
        std::set<uint32_t> labels, starts;  // starts: where a routine begins
        std::vector<uint32_t> work;
        auto target = [&](uint32_t t) {
            if (!w.contains(t) || (t & 3)) return;
            b.targets.insert(t);
            work.push_back(t);
        };
        for (const Function& f : out.functions) {
            if (f.module != w.module || !w.contains(f.entry)) continue;
            target(f.entry);
            starts.insert(f.entry);
        }
        for (uint32_t a = w.base; w.contains(a + 3); a += 4) target(m.read32(a));

        while (!work.empty()) {
            const uint32_t a = work.back();
            work.pop_back();
            if (instrs.count(a)) continue;
            const Instr in = decode(m, a, false);
            instrs[a] = in;
            if (in.flow == Flow::Undefined) {
                b.warnings.push_back("undefined instruction at " + hex(a));
                continue;
            }
            if (in.flow == Flow::Jump || in.flow == Flow::Call) {
                if (w.contains(in.target) && !in.target_thumb) {
                    labels.insert(in.target);
                    if (in.flow == Flow::Call) starts.insert(in.target);
                    work.push_back(in.target);
                } else {
                    add_callee(w.module, in);
                }
            }
            for (uint32_t t : in.table) {
                labels.insert(t);
                work.push_back(t);
            }
            if (in.flow == Flow::Call || in.flow == Flow::IndirectCall) target(a + 4);
            const uint32_t op = in.op & 0x0FFFFFFF, imm = rotated_imm(op);
            // mov pc / bx / blx to the register of a nearby `adr`: a computed jump to a known place.
            if ((op & ~0xFu) == 0x01A0F000 || (op & ~0xFu) == 0x012FFF10 || (op & ~0xFu) == 0x012FFF30)
                for (uint32_t t : adr_before(m, a, op & 0xF)) target(t);
            // mov lr, pc; add/sub lr, pc, #imm: the return address of a computed call.
            if (op == 0x01A0E00F) target(a + 8);
            if ((op & 0x0FFFF000) == 0x028FE000) target(a + 8 + imm);
            if ((op & 0x0FFFF000) == 0x024FE000) target(a + 8 - imm);
            if (in.falls_through()) {
                if (w.contains(a + 4)) work.push_back(a + 4);
                else b.warnings.push_back("runs past the end of the block at " + hex(a));
            }
        }

        for (auto& [a, in] : instrs) {
            if (b.parts.empty() || starts.count(a)) {
                b.parts.emplace_back();
                b.parts.back().module = w.module;
                b.parts.back().entry = a;
            }
            b.parts.back().instrs[a] = in;
        }
        // Every way from one part into another goes through the loop.
        for (const Function& part : b.parts) {
            auto leave = [&](uint32_t t) {
                if (instrs.count(t) && !part.instrs.count(t)) b.targets.insert(t);
            };
            for (auto& [a, in] : part.instrs) {
                if ((in.flow == Flow::Jump || in.flow == Flow::Call) && !in.target_thumb) leave(in.target);
                for (uint32_t t : in.table) leave(t);
                if (in.falls_through()) leave(a + 4);
                // Fallthrough to an instruction that is not the next one emitted.
                auto next = part.instrs.upper_bound(a);
                if (in.falls_through() && next != part.instrs.end() && next->first != a + 4) labels.insert(a + 4);
            }
        }
        labels.insert(b.targets.begin(), b.targets.end());
        for (Function& part : b.parts)
            for (uint32_t l : labels)
                if (part.instrs.count(l)) part.labels.insert(l);
        return b;
    }

    static uint32_t rotated_imm(uint32_t op) {
        const uint32_t rot = ((op >> 8) & 0xF) * 2, imm = op & 0xFF;
        return rot ? (imm >> rot) | (imm << (32 - rot)) : imm;
    }

    // Addresses that `add rx, pc, #imm` (adr) puts in `rx` in the seven instructions before `a`.
    static std::vector<uint32_t> adr_before(const Module& m, uint32_t a, uint32_t rx) {
        std::vector<uint32_t> r;
        for (uint32_t b = a - 4; b >= m.base && b + 28 >= a; b -= 4) {
            const uint32_t op = m.read32(b);
            if ((op & 0x0FFFF000) != (0x028F0000u | (rx << 12))) continue;
            const uint32_t t = b + 8 + rotated_imm(op);
            if (m.contains(t, 4)) r.push_back(t);
        }
        return r;
    }

    void explore(size_t fi) {
        // Copy what we need: add_function() may reallocate out.functions.
        const int module = out.functions[fi].module;
        const uint32_t entry = out.functions[fi].entry;
        const bool thumb = out.functions[fi].thumb;
        const uint32_t extent = out.functions[fi].extent;
        if (!out.functions[fi].hook.empty() || out.functions[fi].encrypted || out.functions[fi].block) return;

        const Module* m = program.find_module(module);
        std::map<uint32_t, Instr> instrs;
        std::set<uint32_t> labels, restores, resumes;
        std::vector<std::string> warnings;
        std::vector<uint32_t> work{entry};

        auto enqueue_local = [&](uint32_t target) {
            // Branches to another function's entry are tail calls, not part of this body.
            if (target != entry && is_entry(module, target)) return;
            if (!m->contains(target, thumb ? 2 : 4)) {
                warnings.push_back("branch outside module to " + hex(target));
                return;
            }
            labels.insert(target);
            work.push_back(target);
        };

        while (!work.empty()) {
            uint32_t a = work.back();
            work.pop_back();
            if (instrs.count(a)) continue;
            if (a != entry && is_entry(module, a)) continue;  // fell into the next function: tail call
            Instr in = decode(*m, a, thumb);
            // mwcc emits Thumb BL to a label of the same function as a long-range branch.
            if (in.flow == Flow::Call && in.target_thumb == thumb && in.target > entry && in.target < entry + extent) {
                in.flow = Flow::Jump;
                in.link = true;
            }
            // ARMv4-style indirect call: `mov lr, pc` or `add lr, pc, #0` followed by `bx rX` (NitroSDK IRQ thread
            // switch, hand-written ITCM code). Targets loaded just before with `adr rX` become functions.
            if (!thumb && in.flow == Flow::IndirectJump && (in.op & 0x0FFFFFF0) == 0x012FFF10 && a >= m->base + 4 &&
                (m->read32(a - 4) == ((in.op & 0xF0000000) | 0x01A0E00F) ||
                 m->read32(a - 4) == ((in.op & 0xF0000000) | 0x028FE000))) {
                in.flow = Flow::IndirectCall;
                for (uint32_t t : adr_before(*m, a - 4, in.op & 0xF)) add_function(module, t, false);
            }
            // Unbounded `add pc, pc, rX, lsl #2`: a computed jump into straight-line code (the unrolled loops of
            // the mwcc division helpers). Any later word of the function is a possible target.
            if (!thumb && in.flow == Flow::IndirectJump && (in.op & 0x0FFFFFF0) == 0x008FF100) {
                // A secondary entry inside a seeded function (no size of its own) ends where that one ends.
                uint32_t end = extent ? entry + extent : 0;
                for (const FunctionSeed& sd : program.config.functions)
                    if (!end && sd.module == module && sd.size && sd.addr < entry && entry < sd.addr + sd.size)
                        end = sd.addr + sd.size;
                for (uint32_t t = a + 8; t < end; t += 4) in.table.push_back(t);
                if (!in.table.empty()) in.flow = Flow::JumpTable;
            }
            instrs[a] = in;
            if (in.flow == Flow::Undefined) {
                warnings.push_back("undefined instruction at " + hex(a));
                continue;
            }
            switch (in.flow) {
            case Flow::Jump:
                if (in.target_thumb == thumb) enqueue_local(in.target);
                break;
            case Flow::Call:
                add_callee(module, in);
                if (!thumb) {
                    const ContextRoutine routine = callee_context(module, in);
                    if (routine == ContextRoutine::Save) resumes.insert(a + 4);
                    if (routine == ContextRoutine::Restore) restores.insert(a);
                }
                break;
            case Flow::JumpTable:
                for (uint32_t t : in.table) enqueue_local(t);
                break;
            default:
                break;
            }
            if (in.falls_through()) work.push_back(a + in.size);
        }

        // A fallthrough that is not the next emitted instruction needs a label.
        uint32_t prev_end = 0;
        bool prev_falls = false;
        for (auto& [a, in] : instrs) {
            if (prev_falls && prev_end != a && instrs.count(prev_end)) labels.insert(prev_end);
            prev_end = a + in.size;
            prev_falls = in.falls_through();
        }
        if (restores.empty() || resumes.empty()) {  // not a coroutine: a longjmp to another function, or none
            restores.clear();
            resumes.clear();
        }
        labels.insert(resumes.begin(), resumes.end());
        for (auto it = labels.begin(); it != labels.end();)
            it = instrs.count(*it) ? std::next(it) : labels.erase(it);
        // Code shared with a lower-addressed function (mwcc's 64-bit division helpers) puts the body
        // before the entry; the emitter then starts with a jump to the entry label.
        if (!instrs.empty() && instrs.begin()->first != entry) labels.insert(entry);

        Function& f = out.functions[fi];
        f.instrs = std::move(instrs);
        f.labels = std::move(labels);
        f.restores = std::move(restores);
        f.resumes = std::move(resumes);
        f.warnings = std::move(warnings);
    }
};

}  // namespace

Analysis analyze(const Program& program) {
    Analysis out;
    Builder b{program, out, {}};

    // Seeds first so every known entry is registered before bodies are explored.
    for (const FunctionSeed& s : program.config.functions) {
        size_t i = b.add_function(s.module, s.addr, s.thumb, s.name);
        if (i == SIZE_MAX) continue;
        out.functions[i].encrypted = s.dsprot;
        out.functions[i].extent = s.size;
    }
    for (const Hook& h : program.config.hooks) {
        auto it = out.index.find({h.module, h.addr});
        if (it == out.index.end()) {
            out.warnings.push_back("hook target is not a known function: " + hex(h.addr));
            continue;
        }
        Function& f = out.functions[it->second];
        (h.instead ? f.hook_instead : h.before ? f.hook_before : f.hook) = h.replacement;
    }
    size_t seeds = out.functions.size();

    auto drain = [&] {
        // The blocks after the queue; again as long as they call functions not known yet, which may in turn enter them.
        for (size_t before = SIZE_MAX; before != out.functions.size();) {
            while (!b.queue.empty()) {
                size_t fi = b.queue.front();
                b.queue.pop_front();
                b.explore(fi);
            }
            before = out.functions.size();
            out.blocks.clear();
            for (const WholeBlock& w : program.whole) out.blocks.push_back(b.explore_block(w));
        }
    };
    drain();
    // Functions explored early did not know entries discovered later; redo them so their bodies
    // end at every known entry (tail call) instead of duplicating the following function.
    size_t known = out.functions.size();
    for (size_t i = 0; i < known; i++) b.explore(i);
    drain();
    out.discovered = out.functions.size() - seeds;
    return out;
}

}  // namespace recomp
