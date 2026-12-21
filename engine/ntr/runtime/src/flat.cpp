// ydie: guest threads and calls for a runtime built with NTR_FLAT, where the recompiled code is WebAssembly
// (recomp/wasm.hpp). That code keeps nothing on the host's stack between two places where it can be left, so a guest
// thread is just the place where it goes on, and a frame can end by returning to the browser.
//
// The thread hooks and the BIOS's IRQ entry are the ones of the native runtime (nitro.cpp, runtime.cpp), down to the
// tokens they write to the guest's memory: both runtimes leave the same bytes there.
#include "ntr/flat.hpp"

#include "runtime_internal.hpp"

namespace ntr {

namespace {

alignas(16) unsigned char g_storage[sizeof(RuntimeImpl)];
uint8_t* g_pages[2][1u << 20];

RuntimeImpl& self() { return *reinterpret_cast<RuntimeImpl*>(g_storage); }

bool is_thread_token(u32 pc) { return (pc & kFiberTokenMask) == kFiberTokenBase; }
bool is_code_token(u32 pc) { return pc >= NTR_TOKEN_BASE && pc < NTR_TOKEN_END; }

}  // namespace

std::span<uint8_t*> RuntimeImpl::read_pages_{g_pages[0]};
std::span<uint8_t*> RuntimeImpl::write_pages_{g_pages[1]};

void* RuntimeImpl::operator new(size_t) { return g_storage; }
uint32_t RuntimeImpl::cpu_address() { return u32(uintptr_t(&self().cpu)); }
uint32_t RuntimeImpl::read_pages_address() { return u32(uintptr_t(g_pages[0])); }
uint32_t RuntimeImpl::write_pages_address() { return u32(uintptr_t(g_pages[1])); }

// ---------------------------------------------------------------------------------------------------------------
// Running code

NtrFunc RuntimeImpl::flat_lookup(u32 target) {
    if (options.trace_calls) log("call %08x\n", target);
    const NtrFuncEntry* e = lookup(target);
    return e ? e->fn : nullptr;
}

u32 RuntimeImpl::flat_token(const NtrFuncEntry& e) const {
    return NTR_TOKEN_BASE | (u32(uintptr_t(e.fn)) - flat_table_base_) << 15;
}

// What a guest address means to the dispatcher: where a call returns to, before a function that starts there.
u32 RuntimeImpl::flat_resolve(u32 pc) {
    if (auto it = sites_.find(pc); it != sites_.end())
        if (const NtrSite* s = pick_resident(it->second)) return s->token;
    const NtrFuncEntry* e = lookup(pc);
    return e ? flat_token(*e) : 0;
}

u32 RuntimeImpl::flat_step(u32 pc) {
    if (!is_code_token(pc)) {
        const u32 token = flat_resolve(pc);
        if (!token) return flat_interpret(pc);
        pc = token;
    }
    const auto fn = reinterpret_cast<NtrFunc>(uintptr_t(flat_table_base_ + ((pc - NTR_TOKEN_BASE) >> 15)));
    const u32 next = fn(pc & 0x7FFF);
    return next == NTR_UNWIND ? flat_pc_ : next;
}

void RuntimeImpl::dispatch(u32 pc, u32 stop, bool nested) {
    const u32 thread = current_fiber_;
    while (nested ? pc != stop || current_fiber_ != thread : !flat_yield_) pc = flat_step(pc);
    flat_pc_ = pc;
}

// Runs a guest function from host code (an IRQ handler, a callback of a BIOS call) until it returns. If it switches to
// another guest thread, that one runs in here until this one goes on: with only one host stack, two threads inside such
// calls have to leave them in the opposite order.
void RuntimeImpl::call(u32 target) {
    const NtrFuncEntry* e = lookup(target);
    flat_depth_++;
    dispatch(e ? flat_token(*e) : target, cpu.r[14], true);
    flat_depth_--;
}

bool RuntimeImpl::run_frame() {
    if (quit_) return false;
    if (!flat_pc_) flat_pc_ = fibers_[0].start_pc;
    else if (options.late_input) latch_input();
    flat_yield_ = false;
    if (flat_asleep_) {
        flat_asleep_ = false;
        flat_halt(flat_pc_);
    }
    dispatch(flat_pc_, 0, false);
    return !quit_;
}

int RuntimeImpl::run() {
    while (run_frame()) {
    }
    return exit_code_;
}

// ---------------------------------------------------------------------------------------------------------------
// Services

template <typename Service>
bool RuntimeImpl::flat_service(u32 where, Service service) {
    const u32 outer = flat_where_;
    flat_where_ = where;
    service();
    flat_where_ = outer;
    if (flat_switched_) {
        flat_switched_ = false;
        return true;
    }
    if (!flat_yield_ || flat_depth_) return false;
    flat_pc_ = where;
    return true;
}

bool RuntimeImpl::flat_poll(u32 where) {
    return flat_service(where, [&] { poll(); });
}
bool RuntimeImpl::flat_halt(u32 where) {
    return flat_service(where, [&] { halt(); });
}
bool RuntimeImpl::flat_swi(u32 number, u32 pc, u32 where) {
    return flat_service(where, [&] { swi(number, pc); });
}
u32 RuntimeImpl::flat_hook(void (*hook)(NtrCpu*)) {
    const u32 lr = cpu.r[14];
    return flat_service(lr, [&] { hook(&cpu); }) ? NTR_UNWIND : lr;
}

// ---------------------------------------------------------------------------------------------------------------
// Guest threads

void RuntimeImpl::resume_at(u32 pc) {
    u32 k;
    if (is_thread_token(pc & ~1u)) {
        k = ((pc & ~1u) - kFiberTokenBase) / 4;
        if (k == current_fiber_) {
            fibers_[k].saved = false;
            return;
        }
        if (k >= fibers_.size() || !fibers_[k].alive) fatal("resume of a dead guest thread (token %08x)", pc);
    } else {
        k = u32(fibers_.size());
        fibers_.push_back({nullptr, pc, true, false});
    }
    const u32 prev = current_fiber_;
    if (!fibers_[prev].saved) fibers_[prev].alive = false;  // nothing can resume it any more
    if (options.trace_threads)
        log("switch thread %u -> %u (%s%08x)%s\n", prev, k, is_thread_token(pc & ~1u) ? "resume " : "new at ", pc,
            fibers_[prev].alive ? "" : ", previous one ended");
    fibers_[prev].start_pc = flat_where_;
    current_fiber_ = k;
    fibers_[k].saved = false;
    flat_pc_ = fibers_[k].start_pc;
    flat_switched_ = true;
}

void RuntimeImpl::discard_token(u32 pc) {
    if (!is_thread_token(pc & ~1u)) return;
    const u32 k = ((pc & ~1u) - kFiberTokenBase) / 4;
    if (k < fibers_.size() && k != current_fiber_) fibers_[k].alive = false;
}

// ---------------------------------------------------------------------------------------------------------------
// Code with no recompiled function: melonDS's interpreter, until a jump to something that is known.

u32 RuntimeImpl::flat_interpret(u32 target) {
    if (is_thread_token(target)) fatal("call to suspended-thread token %08x (lr %08x)", target, cpu.r[14]);
    if (target == kBiosIrqReturn || target == kHleCallReturn)
        fatal("unbalanced return to %08x (sp %08x)", target, cpu.r[13]);
    if (!can_interpret(target)) {
        dump_state();
        fatal("no recompiled function at %08x (lr %08x, sp %08x)", target, cpu.r[14], cpu.r[13]);
    }
    melonDS::ARMv5& arm = nds->ARM9;
    const u32 ctrl = cpu.cpsr_ctrl;
    interp_calls_++;
    InterpStat& stat = interp_stats_[target];
    if (stat.calls++ == 0) log("interpreter: first entry at %08x (lr %08x)\n", target, cpu.r[14]);

    const auto load = [&](u32 pc) {
        for (int i = 0; i < 15; i++) arm.R[i] = cpu.r[i];
        // IRQs stay masked inside the interpreter; they are delivered by poll() through the HLE BIOS path.
        arm.CPSR = (cpsr() & ~0x20u) | 0x80;
        nds->ARM9Timestamp = u64(cpu.cycles);
        arm.Cycles = 0;
        arm.JumpTo(pc);
    };
    const auto store = [&] {
        for (int i = 0; i < 15; i++) cpu.r[i] = arm.R[i];
        cpu.n = arm.CPSR >> 31 & 1;
        cpu.z = arm.CPSR >> 30 & 1;
        cpu.c = arm.CPSR >> 29 & 1;
        cpu.v = arm.CPSR >> 28 & 1;
        cpu.q = arm.CPSR >> 27 & 1;
        cpu.cpsr_ctrl = ctrl;
        cpu.cycles = int64_t(nds->ARM9Timestamp);
    };
    // Where it is, with the Thumb bit.
    const auto pc_of = [&] {
        const bool thumb = arm.CPSR & 0x20;
        return (arm.R[15] - (thumb ? 2 : 4)) | (thumb ? 1u : 0u);
    };

    load(target);
    const u32 stall = melonDS::CPUStop_DMA9 | melonDS::CPUStop_GXStall;
    for (;;) {
        const u32 pc = pc_of();
        const u64 saved_target = nds->ARM9Target;
        nds->ARM9Target = nds->ARM9Timestamp + 1;
        const u64 before = nds->ARM9Timestamp;
        arm.Execute<melonDS::CPUExecuteMode::Interpreter>();
        interp_cycles_ += nds->ARM9Timestamp - before;
        nds->ARM9Target = saved_target;
        interp_steps_++;
        stat.steps++;
        if (arm.Halted) fatal("interpreted code halted the CPU at %08x", pc);
        if ((arm.CPSR & 0x1F) != (ctrl & 0x1F)) fatal("interpreted code changed the CPU's mode at %08x", pc);
        const u32 next = pc_of();
        const bool jumped = next != pc + ((pc & 1) ? 2 : 4);
        const bool due = int64_t(nds->ARM9Timestamp) >= cpu.next_event || (nds->CPUStop & stall);
        if (!due && !(jumped && (!can_interpret(next) || flat_resolve(next)))) continue;
        store();
        if (due && flat_poll(next)) return flat_pc_;
        return next;
    }
}

// ---------------------------------------------------------------------------------------------------------------
// What the generated module imports (NTR_WASM_IMPORTS)

namespace {

u32 import_read32(u32 a) { return self().bus_read32(a); }
u32 import_read16(u32 a) { return self().bus_read16(a); }
u32 import_read8(u32 a) { return self().bus_read8(a); }
void import_write32(u32 a, u32 v) { self().bus_write32(a, v); }
void import_write16(u32 a, u32 v) { self().bus_write16(a, v); }
void import_write8(u32 a, u32 v) { self().bus_write8(a, v); }
u32 import_lookup(u32 target) { return u32(uintptr_t(self().flat_lookup(target))); }
u32 import_poll(u32 where) { return self().flat_poll(where); }
u32 import_halt(u32 where) { return self().flat_halt(where); }
u32 import_swi(u32 number, u32 pc, u32 where) { return self().flat_swi(number, pc, where); }
u32 import_hook(u32 hook) { return self().flat_hook(reinterpret_cast<void (*)(NtrCpu*)>(uintptr_t(hook))); }
u32 import_get_spsr() { return *self().spsr_slot(); }
void import_set_spsr(u32 value, u32 mask) {
    u32* s = self().spsr_slot();
    *s = (*s & ~mask) | (value & mask);
}
void import_set_cpsr(u32 value, u32 mask) { self().set_cpsr(value, mask); }
u32 import_get_user_reg(u32 r) { return self().user_reg(r); }
void import_set_user_reg(u32 r, u32 v) { self().set_user_reg(r, v); }
u32 import_mrc(u32 id) { return self().mrc(id >> 16, 0, (id >> 8) & 15, (id >> 4) & 15, id & 15); }
void import_mcr(u32 id, u32 v) { self().mcr(id >> 16, 0, (id >> 8) & 15, (id >> 4) & 15, id & 15, v); }
void import_fault(u32 what, u32 addr, u32 detail) {
    switch (recomp::WasmFault(what)) {
    case recomp::WasmFault::Undefined: fatal("undefined instruction %08x at %08x", detail, addr);
    case recomp::WasmFault::BadJump: fatal("jump table at %08x: unexpected target", addr);
    case recomp::WasmFault::NotRecompiled:
        fatal("function %08x is not recompiled (DS Protect or a missing hook), lr %08x", addr, self().cpu.r[14]);
    case recomp::WasmFault::ExceptionReturn: fatal("exception return at %08x is not supported", addr);
    }
    fatal("fault %u at %08x", what, addr);
}

}  // namespace

uint32_t flat_import(uint32_t i) {
    static const uintptr_t kImports[] = {
#define NTR_IMPORT_ADDRESS(name, params, results) reinterpret_cast<uintptr_t>(&import_##name),
        NTR_WASM_IMPORTS(NTR_IMPORT_ADDRESS)
#undef NTR_IMPORT_ADDRESS
    };
    return i < std::size(kImports) ? u32(kImports[i]) : 0;
}

recomp::WasmEnv flat_env() {
    recomp::WasmEnv env;
    env.cpu = RuntimeImpl::cpu_address();
    env.read_pages = RuntimeImpl::read_pages_address();
    env.write_pages = RuntimeImpl::write_pages_address();
    return env;
}

FlatGame::FlatGame(const recomp::WasmGame& game, uint32_t base) : table_base(base) {
    for (const auto& f : game.functions)
        functions.push_back({f.addr, uint16_t(f.module), reinterpret_cast<NtrFunc>(uintptr_t(base + f.value))});
    for (const auto& s : game.sites) sites.push_back({s.addr, uint32_t(s.module), s.value});
    for (const auto& o : game.overlays) {
        NtrOverlayInfo info{};
        info.id = uint32_t(o.module - recomp::kModOverlayBase);
        info.base = o.base;
        info.size = o.size;
        info.flags = o.interpret ? NTR_OVERLAY_INTERPRET : 0;
        for (const auto& [addr, value] : o.probes) {
            info.probe_addr[info.nprobes] = addr;
            info.probe_val[info.nprobes++] = value;
        }
        overlays.push_back(info);
    }
}

GameCode FlatGame::code() const {
    GameCode c;
    c.functions = functions.data();
    c.function_count = functions.size();
    c.overlays = overlays.data();
    c.overlay_count = overlays.size();
    c.sites = sites.data();
    c.site_count = sites.size();
    c.table_base = table_base;
    return c;
}

}  // namespace ntr
