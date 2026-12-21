// ydie: WebAssembly emission (see recomp/wasm.hpp for the conventions of the generated code).
//
// It follows emit.cpp instruction by instruction: same meaning, same cycle charges, same polls. What differs is where
// guest registers are. Each function is gone through twice. The first pass only records what every instruction reads and
// writes and where it goes; from that, `dirty` (what the locals may hold that NtrCpu does not) and `need` (what will be
// read from the locals) are known at every point, so the second pass stores and loads just that around calls.
#include <algorithm>
#include <cstddef>
#include <cstring>
#include <stdexcept>
#include <unordered_map>

#include "recomp/wasm.hpp"

namespace recomp {

namespace {

inline uint32_t bits(uint32_t v, int hi, int lo) { return (v >> lo) & ((1u << (hi - lo + 1)) - 1); }
inline uint32_t rotr(uint32_t v, uint32_t s) { s &= 31; return s ? (v >> s) | (v << (32 - s)) : v; }

enum Op : uint8_t {
    kUnreachable = 0x00, kBlock = 0x02, kLoop = 0x03, kIf = 0x04, kElse = 0x05, kEnd = 0x0B, kBr = 0x0C, kBrIf = 0x0D,
    kBrTable = 0x0E, kReturn = 0x0F, kCall = 0x10, kCallIndirect = 0x11, kSelect = 0x1B,
    kGet = 0x20, kSet = 0x21, kTee = 0x22,
    kLoad = 0x28, kLoad64 = 0x29, kLoad8 = 0x2D, kLoad16 = 0x2F, kStore = 0x36, kStore64 = 0x37, kStore8 = 0x3A, kStore16 = 0x3B,
    kConst = 0x41, kConst64 = 0x42,
    kEqz = 0x45, kEq = 0x46, kNe = 0x47, kLtU = 0x49, kGtU = 0x4B, kLeU = 0x4D, kGeU = 0x4F, kEqz64 = 0x50, kLtS64 = 0x53,
    kGtS64 = 0x55, kGeS64 = 0x59,
    kClz = 0x67, kAdd = 0x6A, kSub = 0x6B, kMul = 0x6C, kAnd = 0x71, kOr = 0x72, kXor = 0x73, kShl = 0x74, kShrS = 0x75,
    kShrU = 0x76, kRotr = 0x78,
    kAdd64 = 0x7C, kSub64 = 0x7D, kMul64 = 0x7E, kOr64 = 0x84, kShl64 = 0x86, kShrS64 = 0x87, kShrU64 = 0x88,
    kWrap = 0xA7, kExtendS = 0xAC, kExtendU = 0xAD, kExtend8 = 0xC0, kExtend16 = 0xC1,
    kI32 = 0x7F, kI64 = 0x7E, kVoid = 0x40,
};

struct Code {
    std::vector<uint8_t> b;
    void byte(uint8_t v) { b.push_back(v); }
    void u(uint64_t v) {
        do {
            const uint8_t x = v & 0x7F;
            v >>= 7;
            b.push_back(v ? x | 0x80 : x);
        } while (v);
    }
    void s(int64_t v) {
        for (;;) {
            const uint8_t x = v & 0x7F;
            v >>= 7;
            if ((v == 0 && !(x & 0x40)) || (v == -1 && (x & 0x40))) {
                b.push_back(x);
                return;
            }
            b.push_back(x | 0x80);
        }
    }
    void text(const std::string& t) {
        u(t.size());
        b.insert(b.end(), t.begin(), t.end());
    }
    void raw(const Code& c) { b.insert(b.end(), c.b.begin(), c.b.end()); }
    void section(uint8_t id, const Code& body) {
        byte(id);
        u(body.b.size());
        raw(body);
    }
};

enum Import : uint32_t {
#define NTR_IMPORT_ENUM(name, params, results) kImport_##name,
    NTR_WASM_IMPORTS(NTR_IMPORT_ENUM)
#undef NTR_IMPORT_ENUM
    kImportCount
};

// Guest state kept in locals: r0-r14 and the flags.
enum Var { kLr = 14, kN = 15, kZ, kC, kV, kQ, kVarCount };
constexpr uint32_t kAllVars = (1u << kVarCount) - 1;
constexpr uint32_t bit(int v) { return 1u << v; }

uint32_t cpu_offset(int var) {
    switch (var) {
    case kN: return offsetof(NtrCpu, n);
    case kZ: return offsetof(NtrCpu, z);
    case kC: return offsetof(NtrCpu, c);
    case kV: return offsetof(NtrCpu, v);
    case kQ: return offsetof(NtrCpu, q);
    default: return uint32_t(offsetof(NtrCpu, r) + 4 * var);
    }
}

struct Shared {
    const Program& program;
    const Analysis& analysis;
    const WasmEnv& env;
    std::unordered_map<const Function*, uint32_t> index;  // function -> its index (tokens, table)
    uint32_t type_fn = 0;                                 // type index of guest functions
    uint32_t read_helper = 0, write_helper = 0;           // wasm indices of (addr) -> value and (addr, value)
    std::vector<WasmGame::Place>* sites = nullptr;

    static uint32_t wasm_index(uint32_t function) { return kImportCount + function; }
};

// Shared by the functions of a `whole` block: its loop and the token of a place in it.
struct BlockInfo {
    const BlockBody* body = nullptr;
    uint32_t index = 0;  // of the loop function
    // Label of the loop function: word of the block, whether NtrCpu's lr is the block's caller, whether to skip the poll.
    uint32_t label(uint32_t addr, bool fresh, bool skip) const {
        return ((addr - body->block.base) >> 2) << 2 | (fresh ? 2u : 0u) | (skip ? 1u : 0u);
    }
    uint32_t token(uint32_t addr, bool skip) const { return wasm_token(index, label(addr, false, skip)); }
};

// Code emission common to all the functions of the module.
class Emitter {
protected:
    explicit Emitter(Shared& sh) : sh_(sh) {}

    Shared& sh_;
    Code out_;
    int nest_ = 0;  // `if`s and `block`s open around the current code, on top of the function's own structure

    void op(uint8_t o) { out_.byte(o); }
    void k(uint32_t v) {
        op(kConst);
        out_.s(int32_t(v));
    }
    void lget(uint32_t local) { op(kGet), out_.u(local); }
    void lset(uint32_t local) { op(kSet), out_.u(local); }
    void ltee(uint32_t local) { op(kTee), out_.u(local); }
    void mem(uint8_t o, uint32_t align, uint32_t offset) { op(o), out_.u(align), out_.u(offset); }
    void call(uint32_t wasm_index) { op(kCall), out_.u(wasm_index); }
    void open_if(uint8_t type = kVoid) { op(kIf), op(type), nest_++; }
    void open_block() { op(kBlock), op(kVoid), nest_++; }
    void close() { op(kEnd), nest_--; }
    void ret_unwind() {
        k(kWasmUnwind);
        op(kReturn);
    }

    void charge(uint32_t cycles) {
        const uint32_t at = sh_.env.cpu + uint32_t(offsetof(NtrCpu, cycles));
        k(0);
        k(0);
        mem(kLoad64, 3, at);
        op(kConst64), out_.s(cycles);
        op(kAdd64);
        mem(kStore64, 3, at);
    }
    void push_poll_due() {
        k(0);
        mem(kLoad64, 3, sh_.env.cpu + uint32_t(offsetof(NtrCpu, cycles)));
        k(0);
        mem(kLoad64, 3, sh_.env.cpu + uint32_t(offsetof(NtrCpu, next_event)));
        op(kGeS64);
    }
    // The page of the address on the stack: its host pointer, or 0.
    void page(uint32_t table) {
        k(10);
        op(kShrU);
        k(0x3FFFFC);
        op(kAnd);
        mem(kLoad, 2, table);
    }
};

class FunctionEmitter : Emitter {
public:
    FunctionEmitter(Shared& sh, const Function& f, uint32_t index, const BlockInfo* part_of)
        : Emitter(sh), fn_(f), mod_(*sh.program.find_module(f.module)), index_(index), part_(part_of),
          block_(part_of ? part_of->body : nullptr) {}

    size_t instructions() const { return fn_.instrs.size(); }

    Code run() {
        if (!fn_.hook_before.empty() || !fn_.hook_instead.empty())
            throw std::runtime_error("wasm: only `replace` hooks are supported (" + fn_.c_name() + ")");
        if (!fn_.hook.empty()) {
            auto it = sh_.env.hooks.find(fn_.hook);
            if (it == sh_.env.hooks.end()) throw std::runtime_error("wasm: the host has no hook " + fn_.hook);
            k(it->second);
            call(kImport_hook);
            return finish();
        }
        if (fn_.encrypted || (fn_.instrs.empty() && !fn_.block)) {
            fault(WasmFault::NotRecompiled, fn_.entry, 0);
            return finish();
        }
        build_nodes();
        recording_ = true;
        for (cur_ = 0; cur_ < int(nodes_.size()); cur_++) emit_node();
        solve();
        lay_out();
        recording_ = false;
        known_.clear();
        out_ = {};
        nest_ = 0;
        emit_all();
        return finish();
    }

    // An entry of a `whole` block: the poll of any function, and the block's loop.
    Code run_block_entry(const BlockInfo& info) {
        lget(0);
        op(kEqz);
        open_if();
        push_poll_due();
        open_if();
        k(wasm_token(index_, 1));
        call(kImport_poll);
        open_if();
        ret_unwind();
        close();
        close();
        close();
        k(info.label(fn_.entry, true, false));
        call(Shared::wasm_index(info.index));
        return finish();
    }

    // Parts of a block: the addresses the loop may start them at.
    const std::set<uint32_t>& part_labels() const { return part_labels_; }
    uint32_t part_base() const { return fn_.instrs.begin()->first; }

private:
    // One instruction, or (in == nullptr) a jump to `target` for execution that runs on to code laid out elsewhere.
    struct Node {
        const Instr* in = nullptr;
        uint32_t target = 0;
        uint32_t uses = 0;            // read before the instruction writes them
        uint32_t pre = 0, post = 0;   // written before (or without) and after `sync`
        bool sync = false;            // others use NtrCpu's registers in the middle of it
        bool leaves = false;          // may end the function or poll: NtrCpu must be up to date
        std::vector<int> next;
        uint32_t dirty = 0;           // on entry
        uint32_t need = 0;            // on exit
        int block = -1;               // number of the wasm block that starts here

        bool conditional() const { return in && in->cond != 0xE; }
        bool falls() const { return in && in->falls_through(); }
    };

    enum Temp { tAddr, tPage, tValue, tEa, tX, tY, tR, tBase, tMoved, tRet, tTarget, tWide, tTempCount };

    const Function& fn_;
    const Module& mod_;
    const uint32_t index_;
    const BlockInfo* part_;
    const BlockBody* block_;
    std::vector<Node> nodes_;
    std::unordered_map<uint32_t, int> at_;  // address -> node
    std::set<int> starts_, resumes_;        // nodes that need a label; those that can be gone on at from outside
    std::vector<int> blocks_;               // block number -> node
    std::set<uint32_t> part_labels_;
    std::map<int, uint32_t> known_;
    bool recording_ = true;
    int cur_ = 0;
    int cur_block_ = -1;
    uint32_t defined_ = 0;  // written so far by the current instruction
    bool synced_ = false;
    int var_local_[kVarCount], temp_local_[tTempCount], entry_lr_ = -1;
    std::vector<uint8_t> local_types_;

    // ---- locals ----

    int new_local(uint8_t type) {
        local_types_.push_back(type);
        return int(local_types_.size());  // 0 is the label
    }
    int var(int v) {
        if (var_local_[v] < 0) var_local_[v] = new_local(kI32);
        return var_local_[v];
    }
    int temp(Temp t) {
        if (temp_local_[t] < 0) temp_local_[t] = new_local(t == tWide ? kI64 : kI32);
        return temp_local_[t];
    }
    int entry_lr() {
        if (entry_lr_ < 0) entry_lr_ = new_local(kI32);
        return entry_lr_;
    }
    void tget(Temp t) { lget(temp(t)); }
    void tset(Temp t) { lset(temp(t)); }
    void ttee(Temp t) { ltee(temp(t)); }

    Code finish() {
        Code body;
        std::vector<std::pair<uint32_t, uint8_t>> runs;
        for (uint8_t t : local_types_) {
            if (runs.empty() || runs.back().second != t) runs.push_back({0, t});
            runs.back().first++;
        }
        body.u(runs.size());
        for (auto& [n, t] : runs) body.u(n), body.byte(t);
        body.raw(out_);
        body.byte(kEnd);
        Code sized;
        sized.u(body.b.size());
        sized.raw(body);
        return sized;
    }

    // ---- guest state ----

    Node& node() { return nodes_[cur_]; }

    void get(int v) {
        if (recording_ && !(defined_ & bit(v))) {
            if (synced_) throw std::logic_error("wasm: register read after a sync point in " + fn_.c_name());
            node().uses |= bit(v);
        }
        lget(var(v));
    }
    void set(int v) {  // from the stack
        if (recording_) (synced_ ? node().post : node().pre) |= bit(v);
        defined_ |= bit(v);
        lset(var(v));
    }
    // Whether a flag that the current instruction sets will be read, or stored for others.
    bool wanted(int flag) const {
        const Node& n = nodes_[cur_];
        if (recording_ || n.sync || n.leaves || (n.need & bit(flag))) return true;
        return false;
    }

    void store(uint32_t vars) {
        for (int v = 0; v < kVarCount; v++) {
            if (!(vars & bit(v))) continue;
            k(0);
            lget(var(v));
            mem(kStore, 2, sh_.env.cpu + cpu_offset(v));
        }
    }
    void load(uint32_t vars) {
        for (int v = 0; v < kVarCount; v++) {
            if (!(vars & bit(v))) continue;
            k(0);
            mem(kLoad, 2, sh_.env.cpu + cpu_offset(v));
            lset(var(v));
        }
    }
    uint32_t unsaved() { return synced_ ? node().post : node().dirty | node().pre; }

    // Around something that reads or writes NtrCpu's registers.
    void sync_begin() {
        if (recording_) node().sync = true;
        else store(node().dirty | node().pre);
        synced_ = true;
        defined_ = 0;
    }
    void sync_end() {
        if (!recording_) load(node().need & ~node().post);
    }
    // Before the function is left for good.
    void leave() {
        if (recording_) node().leaves = true;
        else store(unsaved());
    }

    // ---- structure ----

    void build_nodes() {
        std::fill(std::begin(var_local_), std::end(var_local_), -1);
        std::fill(std::begin(temp_local_), std::end(temp_local_), -1);
        for (auto it = fn_.instrs.begin(); it != fn_.instrs.end(); ++it) {
            const Instr& in = it->second;
            at_[in.addr] = int(nodes_.size());
            nodes_.push_back({});
            nodes_.back().in = &in;
            auto next = std::next(it);
            if (in.falls_through() && (next == fn_.instrs.end() || next->first != in.addr + in.size)) {
                nodes_.push_back({});
                nodes_.back().target = in.addr + in.size;
            }
        }
        for (uint32_t l : fn_.labels)
            if (auto it = at_.find(l); it != at_.end()) starts_.insert(it->second);
        if (block_) {
            for (uint32_t t : block_->targets)
                if (auto it = at_.find(t); it != at_.end()) starts_.insert(it->second), resumes_.insert(it->second);
        } else {
            starts_.insert(at_.at(fn_.entry));
            resumes_.insert(at_.at(fn_.entry));
        }
    }

    void solve() {
        const int n = int(nodes_.size());
        for (int i = 0; i < n; i++)
            if (nodes_[i].falls()) nodes_[i].next.push_back(i + 1);
        // dirty: forward
        std::vector<int> work;
        for (int i = n - 1; i >= 0; i--) work.push_back(i);
        while (!work.empty()) {
            const int i = work.back();
            work.pop_back();
            const Node& x = nodes_[i];
            const uint32_t out = x.sync ? (x.conditional() ? x.dirty : 0) | x.post : x.dirty | x.pre;
            for (int s : x.next)
                if (out & ~nodes_[s].dirty) nodes_[s].dirty |= out, work.push_back(s);
        }
        // need: backward
        std::vector<std::vector<int>> previous(n);
        for (int i = 0; i < n; i++)
            for (int s : nodes_[i].next) previous[s].push_back(i);
        for (int i = 0; i < n; i++) work.push_back(i);
        while (!work.empty()) {
            const int i = work.back();
            work.pop_back();
            const uint32_t in = need_in(i);
            for (int p : previous[i])
                if (in & ~nodes_[p].need) nodes_[p].need |= in, work.push_back(p);
        }
    }
    uint32_t need_in(int i) const {
        const Node& x = nodes_[i];
        const uint32_t stay = x.conditional() ? kAllVars : 0;
        uint32_t in = x.uses;
        if (x.sync) in |= (x.need & stay) | x.dirty;
        else in |= x.need & (stay | ~x.pre);
        if (x.leaves) in |= x.dirty & (stay | ~x.pre);
        return in;
    }

    void lay_out() {
        starts_.insert(0);
        starts_.insert(resumes_.begin(), resumes_.end());
        for (int s : starts_) {
            nodes_[s].block = int(blocks_.size());
            blocks_.push_back(s);
        }
        if (block_)
            for (int r : resumes_) part_labels_.insert(node_addr(r));
    }

    uint32_t node_addr(int i) const { return nodes_[i].in ? nodes_[i].in->addr : nodes_[i].target; }
    uint32_t block_label(int block) const {
        if (block_) return (node_addr(blocks_[block]) - fn_.instrs.begin()->first) >> 2;
        return uint32_t(block) + 1;
    }
    // The token to go on at node `i` (one that starts a block).
    uint32_t token(int i) {
        if (recording_) {
            starts_.insert(i);
            resumes_.insert(i);
            return 0;
        }
        if (part_) return part_->token(node_addr(i), true);
        return wasm_token(index_, block_label(nodes_[i].block));
    }

    void goto_node(int i) {
        if (recording_) {
            starts_.insert(i);
            node().next.push_back(i);
            return;
        }
        const int target = nodes_[i].block;
        if (target > cur_block_) {
            op(kBr), out_.u(nest_ + target - cur_block_ - 1);
        } else {
            k(block_label(target));
            lset(0);
            op(kBr), out_.u(nest_ + int(blocks_.size()) - 1 - cur_block_);
        }
    }

    void emit_all() {
        // Coming in anywhere but at the start: everything that may be read from the locals.
        uint32_t resume_need = 0;
        for (int r : resumes_) resume_need |= need_in(r);
        if (block_) {
            load(resume_need);
        } else {
            lget(0);
            op(kEqz);
            if (entry_lr_ >= 0) {
                open_if();
                k(0);
                mem(kLoad, 2, sh_.env.cpu + cpu_offset(kLr));
                lset(entry_lr_);
                op(kElse);
                k(~0u);
                lset(entry_lr_);
            } else {
                op(kEqz);
                open_if();
            }
            load(resume_need);
            close();
        }
        op(kLoop), op(kVoid);
        const int n = int(blocks_.size());
        for (int i = 0; i <= n; i++) op(kBlock), op(kVoid);
        // Innermost block: the start of the function. Then block 0, 1, ...
        lget(0);
        std::vector<uint32_t> table;
        if (block_) {
            for (int b = 0; b < n; b++) {
                const uint32_t l = block_label(b);
                if (table.size() <= l) table.resize(l + 1, 0);
                table[l] = uint32_t(b) + 1;
            }
        } else {
            for (int b = 0; b <= n; b++) table.push_back(uint32_t(b));
        }
        op(kBrTable), out_.u(table.size());
        for (uint32_t t : table) out_.u(t);
        out_.u(0);
        op(kEnd);
        cur_block_ = -1;
        cur_ = 0;
        if (block_) {
            op(kUnreachable);
        } else {
            const int entry = at_.at(fn_.entry);
            push_poll_due();
            open_if();
            k(token(entry));
            call(kImport_poll);
            open_if();
            ret_unwind();
            close();
            close();
            load(need_in(entry));
            goto_node(entry);
        }
        for (cur_ = 0; cur_ < int(nodes_.size()); cur_++) {
            if (nodes_[cur_].block >= 0) {
                op(kEnd);
                cur_block_ = nodes_[cur_].block;
            }
            emit_node();
        }
        op(kEnd);  // the loop
        op(kUnreachable);
    }

    static bool ends_run(const Instr& x, bool block) {
        return x.flow == Flow::Jump || x.flow == Flow::IndirectJump || x.flow == Flow::JumpTable ||
               (block && (x.flow == Flow::Call || x.flow == Flow::IndirectCall));
    }

    // Cycles charged at this instruction, as emit.cpp counts them.
    uint32_t cycles_here() const {
        const Instr& in = *nodes_[cur_].in;
        const Instr* before = nullptr;
        for (int i = cur_ - 1; i >= 0 && !before; i--) before = nodes_[i].in;
        if (before && !fn_.labels.count(in.addr) && !ends_run(*before, block_)) return 0;
        size_t n = 0;
        for (size_t j = size_t(cur_); j < nodes_.size(); j++) {
            const Instr* x = nodes_[j].in;
            if (!x) continue;
            if (int(j) != cur_ && fn_.labels.count(x->addr)) break;
            n++;
            if (ends_run(*x, block_)) break;
        }
        if (block_) n = std::max<size_t>(1, (n * block_->block.cost + 50) / 100);
        return uint32_t(n);
    }

    void emit_node() {
        defined_ = 0;
        synced_ = false;
        const Node& x = nodes_[cur_];
        if (!x.in) {
            tail_call(x.target, fn_.thumb);
            return;
        }
        const Instr& in = *x.in;
        if (!recording_)
            if (const uint32_t n = cycles_here()) charge(n);
        if (fn_.labels.count(in.addr)) known_.clear();
        if (in.thumb) emit_thumb(in);
        else emit_arm(in);
        update_known(in);
    }

    void update_known(const Instr& in) {
        const uint32_t w = regs_written(in);
        for (int r = 0; r < 16; r++)
            if (w & (1u << r)) known_.erase(r);
        if (in.thumb && (in.op & 0xF800) == 0x4800) {  // ldr rd, [pc, #imm]
            const uint32_t ea = ((in.addr + 4) & ~3u) + (in.op & 0xFF) * 4;
            if (mod_.contains(ea, 4)) known_[int((in.op >> 8) & 7)] = mod_.read32(ea);
        }
    }

    // ---- control flow ----

    void fault(WasmFault what, uint32_t addr, uint32_t detail) {
        k(uint32_t(what));
        k(addr);
        k(detail);
        call(kImport_fault);
        op(kUnreachable);
    }

    // Calls the function at the address in tTarget and pushes what it returns, or the address itself if nothing is
    // recompiled there: the dispatcher will know what to do.
    void call_dynamic() {
        tget(tTarget);
        call(kImport_lookup);
        ttee(tRet);
        open_if(kI32);
        k(0);
        tget(tRet);
        op(kCallIndirect), out_.u(sh_.type_fn), out_.u(0);
        op(kElse);
        tget(tTarget);
        close();
    }

    const Function* static_function(uint32_t target, bool thumb) const {
        auto tm = static_target_module(sh_.program, fn_.module, target);
        if (!tm) return nullptr;
        const Function* f = sh_.analysis.find(*tm, target);
        return f && f->thumb == thumb ? f : nullptr;
    }
    void push_call(uint32_t target, bool thumb) {
        if (const Function* f = static_function(target, thumb)) {
            k(0);
            call(Shared::wasm_index(sh_.index.at(f)));
        } else {
            k(target | (thumb ? 1 : 0));
            tset(tTarget);
            call_dynamic();
        }
    }

    // Goes to a static target for good.
    void tail_call(uint32_t target, bool thumb) {
        if (thumb == fn_.thumb)
            if (auto it = at_.find(target); it != at_.end()) {
                goto_node(it->second);
                return;
            }
        leave();
        if (block_) k(target | (thumb ? 1 : 0));  // the block's loop goes there
        else push_call(target, thumb);
        op(kReturn);
    }

    // After a call: goes on here if it returned to `to`.
    void check_return(uint32_t to) {
        ttee(tRet);
        k(to);
        op(kNe);
        open_if();
        tget(tRet);
        op(kReturn);
        close();
        sync_end();
        const uint32_t t = token(cur_ + 1);
        if (!recording_ && !block_) sh_.sites->push_back({to, fn_.module, t});
    }
    void emit_call(uint32_t target, bool thumb, uint32_t to) {
        k(to);
        set(kLr);
        sync_begin();
        push_call(target, thumb);
        check_return(to);
    }
    // To the address in tTarget.
    void emit_call_dynamic(uint32_t to, bool set_lr = true) {
        if (set_lr) k(to), set(kLr);
        sync_begin();
        call_dynamic();
        check_return(to);
    }

    // Jump to the address in tTarget. `interwork`: bit 0 selects Thumb. `returns`: one that ends a function normally.
    void indirect_jump(bool interwork, bool returns) {
        if (!interwork) {
            tget(tTarget);
            k(fn_.thumb ? 1u : ~3u);
            op(fn_.thumb ? kOr : kAnd);
            tset(tTarget);
        }
        leave();
        if (!block_ && !returns) {  // a call through a pointer at the end of a function, most likely
            tget(tTarget);
            lget(entry_lr());
            op(kNe);
            open_if();
            call_dynamic();
            op(kReturn);
            close();
        }
        tget(tTarget);
        op(kReturn);
    }

    void poll_before(int target) {
        if (recording_) node().leaves = true;
        push_poll_due();
        open_if();
        if (!recording_) store(unsaved());
        k(token(target));
        call(kImport_poll);
        open_if();
        ret_unwind();
        close();
        close();
    }

    void branch_to(uint32_t target, bool thumb) {
        if (target <= node().in->addr && thumb == fn_.thumb)
            if (auto it = at_.find(target); it != at_.end()) poll_before(it->second);
        tail_call(target, thumb);
    }

    void emit_jump(const Instr& in) {
        const bool cond = in.cond != 0xE;
        if (cond) push_cond(in.cond), open_if();
        if (in.link) {
            k((in.addr + in.size) | (in.thumb ? 1 : 0));
            set(kLr);
        }
        branch_to(in.target, in.target_thumb);
        if (cond) close();
    }

    // The target's address is on the stack.
    void emit_jump_table(const Instr& in) {
        std::set<uint32_t> targets(in.table.begin(), in.table.end());
        const uint32_t first = *targets.begin(), shift = in.thumb ? 1 : 2;
        const size_t span = ((*targets.rbegin() - first) >> shift) + 1;
        if (span > 8192) throw std::runtime_error("wasm: jump table too wide in " + fn_.c_name());
        tset(tTarget);
        open_block();  // the default
        for (size_t i = 0; i < targets.size(); i++) open_block();
        tget(tTarget);
        k(first);
        op(kSub);
        k(shift);
        op(kShrU);
        std::vector<uint32_t> table(span, uint32_t(targets.size()));
        uint32_t n = 0;
        for (uint32_t t : targets) table[(t - first) >> shift] = n++;
        op(kBrTable), out_.u(table.size());
        for (uint32_t t : table) out_.u(t);
        out_.u(targets.size());
        for (uint32_t t : targets) {
            close();
            tail_call(t, fn_.thumb);
        }
        close();
        fault(WasmFault::BadJump, in.addr, 0);
    }

    // ---- values and flags ----

    void push_cond(uint32_t cond) {
        auto ge = [&] { get(kN), get(kV), op(kEq); };
        switch (cond) {
        case 0x0: get(kZ); break;
        case 0x1: get(kZ), op(kEqz); break;
        case 0x2: get(kC); break;
        case 0x3: get(kC), op(kEqz); break;
        case 0x4: get(kN); break;
        case 0x5: get(kN), op(kEqz); break;
        case 0x6: get(kV); break;
        case 0x7: get(kV), op(kEqz); break;
        case 0x8: get(kC), get(kZ), op(kGtU); break;                 // c && !z
        case 0x9: get(kC), get(kZ), op(kLeU); break;                 // !c || z
        case 0xA: ge(); break;
        case 0xB: get(kN), get(kV), op(kNe); break;
        case 0xC: ge(), get(kZ), op(kGtU); break;                    // n == v && !z
        case 0xD: ge(), get(kZ), op(kLeU); break;
        default: k(1); break;
        }
    }

    void reg(uint32_t r, uint32_t pc_value) {
        if (r == 15) k(pc_value);
        else get(int(r));
    }
    void set_reg(uint32_t r) {
        if (r == 15) tset(tValue);  // (not a register any code reads back)
        else set(int(r));
    }

    // Shifts. The value first, then the carry out of the shifter (which reads the same registers: both before the
    // instruction writes anything). push_carry pushes nothing and returns false if the flag does not change.
    void push_shift_imm(uint32_t rm, uint32_t type, uint32_t amt, uint32_t pc_value) {
        if (type == 1 && amt == 0) {
            k(0);
            return;
        }
        if (type == 3 && amt == 0) {  // RRX
            get(kC);
            k(31);
            op(kShl);
            reg(rm, pc_value);
            k(1);
            op(kShrU);
            op(kOr);
            return;
        }
        reg(rm, pc_value);
        if (type == 0 && amt == 0) return;
        k(type == 2 && amt == 0 ? 31 : amt);
        op(type == 0 ? kShl : type == 1 ? kShrU : type == 2 ? kShrS : kRotr);
    }
    bool push_carry_imm(uint32_t rm, uint32_t type, uint32_t amt, uint32_t pc_value) {
        if (type == 0 && amt == 0) return false;
        const uint32_t at = type == 0 ? 32 - amt : amt == 0 ? (type == 3 ? 0 : 31) : amt - 1;
        reg(rm, pc_value);
        k(at);
        op(kShrU);
        k(1);
        op(kAnd);
        return true;
    }
    void push_low_byte(uint32_t rs) {
        get(int(rs));
        k(0xFF);
        op(kAnd);
    }
    void push_shift_reg(uint32_t rm, uint32_t type, uint32_t rs, uint32_t pc_value) {
        reg(rm, pc_value);
        if (type == 3) {  // (rotr takes the amount mod 32)
            get(int(rs));
            op(kRotr);
            return;
        }
        push_low_byte(rs);
        if (type == 2) {  // 32 or more: 31
            ttee(tValue);
            k(31);
            tget(tValue);
            k(31);
            op(kLtU);
            op(kSelect);
            op(kShrS);
            return;
        }
        op(type == 0 ? kShl : kShrU);
        k(0);
        push_low_byte(rs);
        k(32);
        op(kLtU);
        op(kSelect);
    }
    void push_carry_reg(uint32_t rm, uint32_t type, uint32_t rs, uint32_t pc_value) {
        // Amount 0: unchanged.
        if (type == 0) {  // bit 32 - s; 0 beyond 32
            reg(rm, pc_value);
            k(32);
            push_low_byte(rs);
            op(kSub);
        } else if (type == 1 || type == 2) {  // bit s - 1; beyond 32, 0 or the sign
            reg(rm, pc_value);
            push_low_byte(rs);
            k(1);
            op(kSub);
        } else {  // bit 31 of the result: bit s - 1 mod 32
            reg(rm, pc_value);
            get(int(rs));
            k(1);
            op(kSub);
        }
        if (type == 2) {
            tset(tValue);
            tget(tValue);
            k(31);
            tget(tValue);
            k(31);
            op(kLtU);
            op(kSelect);
        }
        op(kShrU);
        k(1);
        op(kAnd);
        if (type == 0 || type == 1) {
            k(0);
            push_low_byte(rs);
            k(32);
            op(kLeU);
            op(kSelect);
        }
        get(kC);
        push_low_byte(rs);
        op(kSelect);
    }

    // Data-processing operand 2 of the instruction at `a`, and its carry.
    void push_operand(uint32_t o, uint32_t a) {
        if (o & (1u << 25)) k(rotr(o & 0xFF, bits(o, 11, 8) * 2));
        else if (o & 0x10) push_shift_reg(o & 15, bits(o, 6, 5), bits(o, 11, 8), a + 12);
        else push_shift_imm(o & 15, bits(o, 6, 5), bits(o, 11, 7), a + 8);
    }
    bool push_operand_carry(uint32_t o, uint32_t a) {
        if (o & (1u << 25)) {
            const uint32_t rot = bits(o, 11, 8) * 2;
            if (!rot) return false;
            k(rotr(o & 0xFF, rot) >> 31);
            return true;
        }
        if (o & 0x10) {
            push_carry_reg(o & 15, bits(o, 6, 5), bits(o, 11, 8), a + 12);
            return true;
        }
        return push_carry_imm(o & 15, bits(o, 6, 5), bits(o, 11, 7), a + 8);
    }

    // N and Z of tR.
    void flags_nz() {
        if (wanted(kN)) {
            tget(tR);
            k(31);
            op(kShrU);
            set(kN);
        }
        if (wanted(kZ)) {
            tget(tR);
            op(kEqz);
            set(kZ);
        }
    }
    // tR = tX + tY, tX - tY, with C taken in if `carry`; sets the flags.
    void add_flags(bool carry) {
        tget(tX);
        tget(tY);
        op(kAdd);
        if (carry) get(kC), op(kAdd);
        tset(tR);
        flags_nz();
        flag_v(false);
        if (wanted(kC)) {
            tget(tR);
            tget(tX);
            op(kLtU);
            if (carry) {
                tget(tR);
                tget(tX);
                op(kEq);
                get(kC);
                op(kAnd);
                op(kOr);
            }
            set(kC);
        }
    }
    void sub_flags(bool carry) {
        tget(tX);
        tget(tY);
        op(kSub);
        if (carry) {
            get(kC);
            k(1);
            op(kXor);
            op(kSub);
        }
        tset(tR);
        flags_nz();
        flag_v(true);
        if (wanted(kC)) {
            tget(tX);
            tget(tY);
            op(carry ? kGtU : kGeU);
            if (carry) {
                tget(tX);
                tget(tY);
                op(kEq);
                get(kC);
                op(kAnd);
                op(kOr);
            }
            set(kC);
        }
    }
    void flag_v(bool subtract) {
        if (!wanted(kV)) return;
        tget(tX);
        tget(tY);
        op(kXor);
        if (!subtract) k(~0u), op(kXor);
        tget(tX);
        tget(tR);
        op(kXor);
        op(kAnd);
        k(31);
        op(kShrU);
        set(kV);
    }

    void push_cpsr() {
        const int flags[] = {kN, kZ, kC, kV, kQ};
        for (int i = 0; i < 5; i++) {
            get(flags[i]);
            k(31 - i);
            op(kShl);
            if (i) op(kOr);
        }
        k(0);
        mem(kLoad, 2, sh_.env.cpu + uint32_t(offsetof(NtrCpu, cpsr_ctrl)));
        op(kOr);
    }
    void set_flags_from(Temp t, bool q) {
        const int flags[] = {kN, kZ, kC, kV, kQ};
        for (int i = 0; i < (q ? 5 : 4); i++) {
            tget(t);
            k(31 - i);
            op(kShrU);
            k(1);
            op(kAnd);
            set(flags[i]);
        }
    }

    // ---- memory ----

    // The address is on the stack; so is the value then. As ntr_rd32/16/8: the low bits are ignored.
    void push_read(int size) {
        ttee(tAddr);
        page(sh_.env.read_pages);
        ttee(tPage);
        open_if(kI32);
        tget(tPage);
        tget(tAddr);
        k(0x1000u - size);
        op(kAnd);
        op(kAdd);
        mem(size == 4 ? kLoad : size == 2 ? kLoad16 : kLoad8, 0, 0);
        op(kElse);
        tget(tAddr);
        if (size > 1) k(~uint32_t(size - 1)), op(kAnd);
        call(size == 4 ? kImport_read32 : size == 2 ? kImport_read16 : kImport_read8);
        close();
    }
    // LDR: a misaligned address rotates the word.
    void push_ldr() {
        ttee(tEa);
        push_read(4);
        tget(tEa);
        k(3);
        op(kShl);
        op(kRotr);
    }
    // The address, then the value, are on the stack.
    void write(int size) {
        tset(tValue);
        ttee(tAddr);
        page(sh_.env.write_pages);
        ttee(tPage);
        open_if();
        tget(tPage);
        tget(tAddr);
        k(0x1000u - size);
        op(kAnd);
        op(kAdd);
        tget(tValue);
        mem(size == 4 ? kStore : size == 2 ? kStore16 : kStore8, 0, 0);
        op(kElse);
        tget(tAddr);
        if (size > 1) k(~uint32_t(size - 1)), op(kAnd);
        tget(tValue);
        if (size < 4) k(size == 2 ? 0xFFFF : 0xFF), op(kAnd);
        call(size == 4 ? kImport_write32 : size == 2 ? kImport_write16 : kImport_write8);
        close();
    }

    // Consecutive words at tEa: in one page, one look at the page table.
    template <typename Word>
    void words(int n, uint32_t table, Word word) {
        tget(tEa);
        page(table);
        ttee(tPage);
        op(kEqz);
        tget(tEa);
        k(0xFFC);
        op(kAnd);
        ttee(tAddr);
        k(0x1000 - 4 * n);
        op(kGtU);
        op(kOr);
        op(kEqz);
        open_if();
        tget(tPage);
        tget(tAddr);
        op(kAdd);
        tset(tAddr);
        for (int i = 0; i < n; i++) word(i, true);
        op(kElse);
        for (int i = 0; i < n; i++) word(i, false);
        close();
    }
    // Reads word `i` for words(): pushes it.
    void push_word(int i, bool direct) {
        if (direct) {
            tget(tAddr);
            mem(kLoad, 0, 4 * i);
        } else {
            tget(tEa);
            k(4 * i);
            op(kAdd);
            call(sh_.read_helper);
        }
    }
    template <typename Value>
    void put_word(int i, bool direct, Value value) {
        if (direct) {
            tget(tAddr);
            value();
            mem(kStore, 0, 4 * i);
        } else {
            tget(tEa);
            k(4 * i);
            op(kAdd);
            value();
            call(sh_.write_helper);
        }
    }

    // ---- ARM ----

    void emit_arm(const Instr& in) {
        const uint32_t o = in.op, a = in.addr;
        if (in.flow == Flow::Jump) {
            emit_jump(in);
            return;
        }
        const bool cond = in.cond != 0xE;
        if (cond) push_cond(in.cond), open_if();
        if (in.flow == Flow::Call) {
            if (block_ && !in.target_thumb && block_->block.contains(in.target)) {
                k(a + 4);
                set(kLr);
                branch_to(in.target, false);
            } else {
                emit_call(in.target, in.target_thumb, a + 4);
            }
        } else if (in.flow == Flow::Undefined) {
            fault(WasmFault::Undefined, a, o);
        } else if (in.flow == Flow::JumpTable) {
            get(int(o & 15));
            k(2);
            op(kShl);
            k(a + 8);
            op(kAdd);
            emit_jump_table(in);
        } else {
            arm_body(in, o, a);
        }
        if (cond) close();
    }

    void arm_body(const Instr& in, uint32_t o, uint32_t a) {
        if ((o >> 28) == 0xF) return;  // pld
        const uint32_t rd = bits(o, 15, 12), rn = bits(o, 19, 16);
        switch (bits(o, 27, 25)) {
        case 0:
        case 1: {
            if ((o & 0x0FFFFFF0) == 0x012FFF10) {
                get(int(o & 15));
                tset(tTarget);
                if (in.flow == Flow::IndirectCall) emit_call_dynamic(a + 4, false);  // after mov lr, pc
                else indirect_jump(true, (o & 15) == 14);
                return;
            }
            if ((o & 0x0FFFFFF0) == 0x012FFF30) {
                get(int(o & 15));
                tset(tTarget);
                if (block_) {
                    k(a + 4);
                    set(kLr);
                    leave();
                    tget(tTarget);
                    op(kReturn);
                } else {
                    emit_call_dynamic(a + 4);
                }
                return;
            }
            const bool imm = o & (1u << 25);
            if (!imm && (o & 0x90) == 0x90) {
                arm_extra(o, a);
                return;
            }
            const uint32_t opcode = bits(o, 24, 21);
            if (opcode >= 8 && opcode <= 11 && !(o & (1u << 20))) arm_misc(o, a);
            else arm_dp(o, a);
            return;
        }
        case 2:
        case 3: arm_ldr_str(o, a); return;
        case 4: arm_ldm_stm(o, a); return;
        case 7:
            if (o & (1u << 24)) {
                swi(bits(o, 23, 16), a);
                return;
            }
            if (o & 0x10) {
                const uint32_t id = bits(o, 11, 8) << 16 | rn << 8 | (o & 15) << 4 | bits(o, 7, 5);
                if (o & (1u << 20)) {
                    k(id);
                    call(kImport_mrc);
                    if (rd == 15) tset(tX), set_flags_from(tX, false);
                    else set(int(rd));
                } else if (id == 0xF0704 || id == 0xF0782) {
                    wait([&](uint32_t t) {
                        k(t);
                        call(kImport_halt);
                    });
                } else {
                    k(id);
                    reg(rd, a + 12);
                    call(kImport_mcr);
                }
                return;
            }
            break;
        default: break;
        }
        fault(WasmFault::Undefined, a, o);
    }

    // A service after which another guest thread may go on instead; this one then goes on at the next instruction.
    template <typename Call>
    void wait(Call service) {
        const uint32_t t = token(cur_ + 1);
        sync_begin();
        service(t);
        open_if();
        ret_unwind();
        close();
        sync_end();
    }
    void swi(uint32_t number, uint32_t a) {
        wait([&](uint32_t t) {
            k(number);
            k(a);
            k(t);
            call(kImport_swi);
        });
    }

    void arm_dp(uint32_t o, uint32_t a) {
        const uint32_t opcode = bits(o, 24, 21), rn = bits(o, 19, 16), rd = bits(o, 15, 12);
        const bool s = o & (1u << 20), flags = s && rd != 15;
        const uint32_t pc_n = (o & (1u << 25)) || !(o & 0x10) ? a + 8 : a + 12;
        const bool test = opcode >= 8 && opcode <= 11;
        const bool arithmetic = (opcode >= 2 && opcode <= 7) || opcode == 0xA || opcode == 0xB;
        if (arithmetic && (flags || test)) {
            const bool reverse = opcode == 3 || opcode == 7;
            push_operand(o, a);
            tset(reverse ? tX : tY);
            reg(rn, pc_n);
            tset(reverse ? tY : tX);
            if (opcode == 4 || opcode == 5 || opcode == 0xB) add_flags(opcode == 5);
            else sub_flags(opcode == 6 || opcode == 7);
            if (!test) tget(tR), set(int(rd));
            return;
        }
        auto carry_in = [&](bool borrow) {
            get(kC);
            if (borrow) k(1), op(kXor);
        };
        auto n = [&] { reg(rn, pc_n); };
        auto m = [&] { push_operand(o, a); };
        switch (opcode) {
        case 0x0: case 0x8: n(), m(), op(kAnd); break;
        case 0x1: case 0x9: n(), m(), op(kXor); break;
        case 0x2: n(), m(), op(kSub); break;
        case 0x3: m(), n(), op(kSub); break;
        case 0x4: n(), m(), op(kAdd); break;
        case 0x5: n(), m(), op(kAdd), carry_in(false), op(kAdd); break;
        case 0x6: n(), m(), op(kSub), carry_in(true), op(kSub); break;
        case 0x7: m(), n(), op(kSub), carry_in(true), op(kSub); break;
        case 0xC: n(), m(), op(kOr); break;
        case 0xD: m(); break;
        case 0xE: n(), m(), k(~0u), op(kXor), op(kAnd); break;
        default: m(), k(~0u), op(kXor); break;
        }
        if (flags || test) {
            tset(tR);
            flags_nz();
            if (wanted(kC) && push_operand_carry(o, a)) set(kC);
            if (!test) tget(tR), set(int(rd));
            return;
        }
        if (rd != 15) {
            set(int(rd));
        } else if (s) {
            fault(WasmFault::ExceptionReturn, a, 0);
        } else {
            tset(tTarget);
            indirect_jump(false, opcode == 0xD && (o & 0x02000FFF) == 14);  // mov pc, lr
        }
    }

    void push_half(uint32_t r, bool top) {
        get(int(r));
        if (top) k(16), op(kShrS);
        else op(kExtend16);
    }
    void wide(uint32_t r, bool sign) {
        get(int(r));
        op(sign ? kExtendS : kExtendU);
    }
    // tX + tY (accumulate), setting Q on signed overflow; pushes the sum.
    void push_add_q() {
        get(kQ);
        tget(tX);
        tget(tY);
        op(kAdd);
        ttee(tR);
        tget(tX);
        op(kXor);
        tget(tR);
        tget(tY);
        op(kXor);
        op(kAnd);
        k(31);
        op(kShrU);
        op(kOr);
        set(kQ);
        tget(tR);
    }
    // tX +/- tY as signed numbers, saturated, setting Q; leaves it in tR.
    void saturate(bool subtract) {
        tget(tX);
        op(kExtendS);
        tget(tY);
        op(kExtendS);
        op(subtract ? kSub64 : kAdd64);
        tset(tWide);
        tget(tWide);
        op(kWrap);
        tset(tR);
        tget(tWide);
        tget(tR);
        op(kExtendS);
        op(kSub64);
        op(kEqz64);
        op(kEqz);
        open_if();
        k(0x7FFFFFFF);
        k(0x80000000u);
        tget(tWide);
        op(kConst64), out_.s(0);
        op(kGtS64);
        op(kSelect);
        tset(tR);
        close();
        // (Q outside the `if`, so that it is written either way.)
        get(kQ);
        tget(tWide);
        tget(tWide);
        op(kWrap);
        op(kExtendS);
        op(kSub64);
        op(kEqz64);
        op(kEqz);
        op(kOr);
        set(kQ);
    }

    void arm_misc(uint32_t o, uint32_t a) {
        const uint32_t rd = bits(o, 15, 12), rn = bits(o, 19, 16), rm = o & 15, rs = bits(o, 11, 8);
        if ((o & 0x0FBF0FFF) == 0x010F0000) {  // MRS
            if (o & (1u << 22)) call(kImport_get_spsr);
            else push_cpsr();
            set_reg(rd);
            return;
        }
        if ((o & 0x0FB0FFF0) == 0x0120F000 || (o & 0x0FB0F000) == 0x0320F000) {  // MSR
            uint32_t mask = 0;
            for (int i = 0; i < 4; i++)
                if (o & (1u << (16 + i))) mask |= 0xFFu << (8 * i);
            if (o & (1u << 25)) k(rotr(o & 0xFF, bits(o, 11, 8) * 2));
            else get(int(rm));
            tset(tX);
            if (o & (1u << 22)) {
                tget(tX);
                k(mask);
                call(kImport_set_spsr);
            } else if (mask == 0xFF000000) {
                set_flags_from(tX, true);
            } else {
                sync_begin();
                tget(tX);
                k(mask);
                call(kImport_set_cpsr);
                sync_end();
            }
            return;
        }
        if ((o & 0x0FFF0FF0) == 0x016F0F10) {
            get(int(rm));
            op(kClz);
            set_reg(rd);
            return;
        }
        if ((o & 0x0F9000F0) == 0x01000050) {  // QADD/QSUB/QDADD/QDSUB: Rd = Rm op Rn
            const uint32_t kind = bits(o, 22, 21);
            if (kind & 2) {
                get(int(rn));
                ttee(tX);
                tset(tY);
                saturate(false);
                tget(tR);
            } else {
                get(int(rn));
            }
            tset(tY);
            get(int(rm));
            tset(tX);
            saturate(kind & 1);
            tget(tR);
            set_reg(rd);
            return;
        }
        if ((o & 0x0F900090) == 0x01000080) {  // signed halfword multiplies; Rd (RdHi) = 19:16, Rn (RdLo) = 15:12
            const bool x = o & 0x20, y = o & 0x40;
            switch (bits(o, 22, 21)) {
            case 0:  // SMLAxy
                push_half(rm, x);
                push_half(rs, y);
                op(kMul);
                tset(tX);
                get(int(rd));
                tset(tY);
                push_add_q();
                set_reg(rn);
                return;
            case 1:  // SMULWy, SMLAWy
                wide(rm, true);
                push_half(rs, y);
                op(kExtendS);
                op(kMul64);
                op(kConst64), out_.s(16);
                op(kShrS64);
                op(kWrap);
                if (!x) {
                    tset(tX);
                    get(int(rd));
                    tset(tY);
                    push_add_q();
                }
                set_reg(rn);
                return;
            case 2:  // SMLALxy
                push_half(rm, x);
                push_half(rs, y);
                op(kMul);
                op(kExtendS);
                accumulate(rn, rd);
                split(rn, rd);
                return;
            default:  // SMULxy
                push_half(rm, x);
                push_half(rs, y);
                op(kMul);
                set_reg(rn);
                return;
            }
        }
        fault(WasmFault::Undefined, a, o);
    }

    // Adds hi:lo to the i64 on the stack.
    void accumulate(uint32_t hi, uint32_t lo) {
        wide(hi, false);
        op(kConst64), out_.s(32);
        op(kShl64);
        wide(lo, false);
        op(kOr64);
        op(kAdd64);
    }
    // hi:lo = the i64 on the stack, which stays in tWide.
    void split(uint32_t hi, uint32_t lo) {
        ttee(tWide);
        op(kWrap);
        set_reg(lo);
        tget(tWide);
        op(kConst64), out_.s(32);
        op(kShrU64);
        op(kWrap);
        set_reg(hi);
    }

    // Multiplies, SWP and halfword/doubleword transfers.
    void arm_extra(uint32_t o, uint32_t a) {
        const uint32_t rn = bits(o, 19, 16), rd = bits(o, 15, 12), rs = bits(o, 11, 8), rm = o & 15, sh = bits(o, 6, 5);
        const bool s = o & (1u << 20);
        if (sh == 0) {
            if ((o & 0x0FC000F0) == 0x00000090) {  // MUL/MLA: Rd = 19:16, Rn = 15:12
                get(int(rm));
                get(int(rs));
                op(kMul);
                if (o & (1u << 21)) get(int(rd)), op(kAdd);
                if (s) {
                    tset(tR);
                    flags_nz();
                    tget(tR);
                }
                set_reg(rn);
                return;
            }
            if ((o & 0x0F8000F0) == 0x00800090) {  // UMULL/UMLAL/SMULL/SMLAL: RdHi = 19:16, RdLo = 15:12
                const bool sign = o & (1u << 22);
                wide(rm, sign);
                wide(rs, sign);
                op(kMul64);
                if (o & (1u << 21)) accumulate(rn, rd);
                split(rn, rd);
                if (s) {
                    tget(tWide);
                    op(kConst64), out_.s(63);
                    op(kShrU64);
                    op(kWrap);
                    set(kN);
                    tget(tWide);
                    op(kEqz64);
                    set(kZ);
                }
                return;
            }
            if ((o & 0x0FB00FF0) == 0x01000090) {  // SWP/SWPB
                const bool byte = o & (1u << 22);
                get(int(rn));
                tset(tBase);
                tget(tBase);
                if (byte) push_read(1);
                else push_ldr();
                tset(tR);
                tget(tBase);
                get(int(rm));
                write(byte ? 1 : 4);
                tget(tR);
                set_reg(rd);
                return;
            }
            fault(WasmFault::Undefined, a, o);
            return;
        }
        const bool p = o & (1u << 24), u = o & (1u << 23), immediate = o & (1u << 22), w = o & (1u << 21);
        const bool wb = (!p || w) && rn != 15;
        address(rn, a, p, u, wb, [&] {
            if (immediate) k((bits(o, 11, 8) << 4) | (o & 15));
            else get(int(rm));
        });
        auto write_back = [&] {
            if (wb) tget(tMoved), set(int(rn));
        };
        if (s) {
            tget(tBase);
            push_read(sh == 2 ? 1 : 2);
            if (sh == 2) op(kExtend8);
            if (sh == 3) op(kExtend16);
            tset(tR);
            write_back();
            if (rd == 15) tget(tR), tset(tTarget), indirect_jump(true, false);
            else tget(tR), set(int(rd));
        } else if (sh == 1) {  // STRH
            tget(tBase);
            reg(rd, a + 12);
            write(2);
            write_back();
        } else if (sh == 2) {  // LDRD
            tget(tBase);
            push_read(4);
            tset(tX);
            tget(tBase);
            k(4);
            op(kAdd);
            push_read(4);
            tset(tY);
            write_back();
            tget(tX);
            set_reg(rd);
            tget(tY);
            set_reg((rd + 1) & 15);
        } else {  // STRD
            tget(tBase);
            reg(rd, a + 12);
            write(4);
            tget(tBase);
            k(4);
            op(kAdd);
            reg((rd + 1) & 15, a + 12);
            write(4);
            write_back();
        }
    }

    // tBase = the address to access; tMoved = the base register's new value, if it is written back.
    template <typename Offset>
    void address(uint32_t rn, uint32_t a, bool pre, bool up, bool wb, Offset offset) {
        reg(rn, a + 8);
        if (!pre) {
            tset(tBase);
            if (!wb) return;
            tget(tBase);
        }
        offset();
        op(up ? kAdd : kSub);
        if (pre) {
            tset(tBase);
            if (wb) tget(tBase), tset(tMoved);
        } else {
            tset(tMoved);
        }
    }

    void arm_ldr_str(uint32_t o, uint32_t a) {
        const bool regoff = o & (1u << 25), p = o & (1u << 24), u = o & (1u << 23), byte = o & (1u << 22);
        const bool w = o & (1u << 21), l = o & (1u << 20);
        const uint32_t rn = bits(o, 19, 16), rd = bits(o, 15, 12);
        // PC-relative literal load: resolved now.
        if (l && !byte && rn == 15 && p && !w && !regoff) {
            const uint32_t ea = a + 8 + (u ? (o & 0xFFF) : uint32_t(-int32_t(o & 0xFFF)));
            if (mod_.contains(ea, 4) && !(ea & 3)) {
                k(mod_.read32(ea));
                if (rd == 15) tset(tTarget), indirect_jump(true, false);
                else set(int(rd));
                return;
            }
        }
        const bool wb = (!p || w) && rn != 15;
        address(rn, a, p, u, wb, [&] {
            if (regoff) push_shift_imm(o & 15, bits(o, 6, 5), bits(o, 11, 7), a + 8);
            else k(o & 0xFFF);
        });
        tget(tBase);
        if (l) {
            if (byte) push_read(1);
            else push_ldr();
            if (wb) {
                tset(tR);
                tget(tMoved);
                set(int(rn));
                tget(tR);
            }
            if (rd == 15) tset(tTarget), indirect_jump(true, rn == 13);
            else set(int(rd));
        } else {
            reg(rd, a + 12);
            write(byte ? 1 : 4);
            if (wb) tget(tMoved), set(int(rn));
        }
    }

    void arm_ldm_stm(uint32_t o, uint32_t a) {
        const bool p = o & (1u << 24), u = o & (1u << 23), s = o & (1u << 22), w = o & (1u << 21), l = o & (1u << 20);
        const uint32_t rn = bits(o, 19, 16), list = o & 0xFFFF;
        std::vector<int> regs;
        for (int i = 0; i < 16; i++)
            if (list & (1u << i)) regs.push_back(i);
        const int n = int(regs.size());
        if (n == 0) {
            fault(WasmFault::Undefined, a, o);
            return;
        }
        const bool user = s && !(l && (list & 0x8000));
        reg(rn, a + 8);
        tset(tBase);
        tget(tBase);
        k(u ? (p ? 4 : 0) : uint32_t(p ? -4 * n : 4 - 4 * n));
        op(kAdd);
        tset(tEa);
        auto write_back = [&] {
            tget(tBase);
            k(uint32_t(u ? 4 * n : -4 * n));
            op(kAdd);
            set(int(rn));
        };
        if (user) {
            // The registers of user mode, through the runtime.
            if (l) {
                if (w && !(list & (1u << rn))) write_back();
                sync_begin();
                for (int i = 0; i < n; i++) {
                    k(regs[i]);
                    push_word(i, false);
                    call(kImport_set_user_reg);
                }
                sync_end();
            } else {
                for (int i = 0; i < n; i++)
                    if (regs[i] == 15 || regs[i] == int(rn)) {
                    }
                sync_begin();
                for (int i = 0; i < n; i++)
                    put_word(i, false, [&] {
                        if (regs[i] == int(rn)) tget(tBase);
                        else if (regs[i] == 15) k(a + 12);
                        else k(regs[i]), call(kImport_get_user_reg);
                    });
                if (w) write_back();
                sync_end();
            }
            return;
        }
        if (l) {
            if (w && !(list & (1u << rn))) write_back();
            read_list(regs);
            if (list & 0x8000) {
                if (s) fault(WasmFault::ExceptionReturn, a, 0);
                else indirect_jump(true, true);
            }
        } else {
            write_list(regs, int(rn), a + 12);
            if (w) write_back();
        }
    }

    // Loads the registers from the words at tEa; r15 goes to tTarget.
    void read_list(const std::vector<int>& regs) {
        auto to = [&](int r) {
            if (r == 15) tset(tTarget);
            else set(r);
        };
        if (regs.size() == 1) {
            tget(tEa);
            push_read(4);
            to(regs[0]);
            return;
        }
        words(int(regs.size()), sh_.env.read_pages, [&](int i, bool direct) {
            push_word(i, direct);
            to(regs[i]);
        });
    }
    // Stores them; `base` is in tBase (its register may have been written already).
    void write_list(const std::vector<int>& regs, int base, uint32_t pc_value) {
        auto value = [&](int r) {
            if (r == base) tget(tBase);
            else reg(uint32_t(r), pc_value);
        };
        if (regs.size() == 1) {
            tget(tEa);
            value(regs[0]);
            write(4);
            return;
        }
        words(int(regs.size()), sh_.env.write_pages, [&](int i, bool direct) { put_word(i, direct, [&] { value(regs[i]); }); });
    }

    // ---- Thumb ----

    void emit_thumb(const Instr& in) {
        const uint32_t o = in.op & 0xFFFF, a = in.addr;
        if (in.flow == Flow::Jump) emit_jump(in);
        else if (in.flow == Flow::Call) emit_call(in.target, in.target_thumb, (a + 4) | 1);
        else if (in.flow == Flow::Undefined) fault(WasmFault::Undefined, a, in.op);
        else if (in.flow == Flow::JumpTable) {
            get(int((o >> 3) & 15));
            k(a + 4);
            op(kAdd);
            k(~1u);
            op(kAnd);
            emit_jump_table(in);
        } else {
            thumb_body(o, a);
        }
    }

    // rd = rs +/- (what `rhs` pushes), with flags.
    template <typename Rhs>
    void thumb_arith(int rd, int rs, bool subtract, Rhs rhs, bool keep = true) {
        get(rs);
        tset(tX);
        rhs();
        tset(tY);
        if (subtract) sub_flags(false);
        else add_flags(false);
        if (keep) tget(tR), set(rd);
    }
    // rd = the value on the stack, with N and Z.
    void set_nz(int rd) {
        tset(tR);
        flags_nz();
        tget(tR);
        set(rd);
    }

    void thumb_body(uint32_t o, uint32_t a) {
        const int rd = int(o & 7), rs = int((o >> 3) & 7);
        switch (o >> 13) {
        case 0: {
            const uint32_t sub = bits(o, 12, 11), third = bits(o, 8, 6);
            if (sub == 3) {  // add/sub register or imm3
                thumb_arith(rd, rs, o & 0x200, [&] {
                    if (o & 0x400) k(third);
                    else get(int(third));
                });
                return;
            }
            push_shift_imm(uint32_t(rs), sub, bits(o, 10, 6), a + 4);
            tset(tR);
            if (wanted(kC) && push_carry_imm(uint32_t(rs), sub, bits(o, 10, 6), a + 4)) set(kC);
            flags_nz();
            tget(tR);
            set(rd);
            return;
        }
        case 1: {
            const int r = int(bits(o, 10, 8));
            const uint32_t imm = o & 0xFF, sub = bits(o, 12, 11);
            if (sub == 0) k(imm), set_nz(r);
            else thumb_arith(r, r, sub != 2, [&] { k(imm); }, sub != 1);
            return;
        }
        case 2:
            if ((o & 0xFC00) == 0x4000) {
                thumb_alu(o);
                return;
            }
            if ((o & 0xFC00) == 0x4400) {
                thumb_hi(o, a);
                return;
            }
            if ((o & 0xF800) == 0x4800) {
                const uint32_t ea = ((a + 4) & ~3u) + (o & 0xFF) * 4;
                k(mod_.contains(ea, 4) ? mod_.read32(ea) : ea);
                if (!mod_.contains(ea, 4)) push_read(4);
                set(int(bits(o, 10, 8)));
                return;
            }
            {
                const uint32_t kind = bits(o, 11, 9);
                get(rs);
                get(int(bits(o, 8, 6)));
                op(kAdd);
                if (kind < 3) {
                    get(rd);
                    write(kind == 0 ? 4 : kind == 1 ? 2 : 1);
                    return;
                }
                if (kind == 4) push_ldr();
                else push_read(kind == 3 || kind == 6 ? 1 : 2);
                if (kind == 3) op(kExtend8);
                if (kind == 7) op(kExtend16);
                set(rd);
                return;
            }
        case 3: {
            const uint32_t imm = bits(o, 10, 6);
            const bool byte = o & 0x1000;
            thumb_transfer(rs, byte ? imm : imm * 4, rd, byte ? 1 : 4, o & 0x800);
            return;
        }
        case 4:
            if (o & 0x1000) thumb_transfer(13, (o & 0xFF) * 4, int(bits(o, 10, 8)), 4, o & 0x800);
            else thumb_transfer(rs, bits(o, 10, 6) * 2, rd, 2, o & 0x800);
            return;
        case 5:
            if (!(o & 0x1000)) {
                const uint32_t imm = (o & 0xFF) * 4;
                if (o & 0x800) get(13), k(imm), op(kAdd);
                else k(((a + 4) & ~3u) + imm);
                set(int(bits(o, 10, 8)));
                return;
            }
            if ((o & 0xFF00) == 0xB000) {
                get(13);
                k((o & 0x7F) * 4);
                op((o & 0x80) ? kSub : kAdd);
                set(13);
                return;
            }
            if ((o & 0xF600) == 0xB400) {
                thumb_push_pop(o);
                return;
            }
            break;
        case 6:
            if (!(o & 0x1000)) {
                thumb_ldm_stm(o, a);
                return;
            }
            if (bits(o, 11, 8) == 15) {
                swi(o & 0xFF, a);
                return;
            }
            break;
        default: break;
        }
        fault(WasmFault::Undefined, a, o);
    }

    void thumb_transfer(int base, uint32_t offset, int r, int size, bool loads) {
        get(base);
        if (offset) k(offset), op(kAdd);
        if (!loads) {
            get(r);
            write(size);
            return;
        }
        if (size == 4) push_ldr();
        else push_read(size);
        set(r);
    }

    void thumb_alu(uint32_t o) {
        const int rd = int(o & 7), rs = int((o >> 3) & 7);
        const uint32_t kind = bits(o, 9, 6);
        auto two = [&](uint8_t operation) { get(rd), get(rs), op(operation); };
        auto shift = [&](uint32_t type) {
            push_shift_reg(uint32_t(rd), type, uint32_t(rs), 0);
            tset(tR);
            if (wanted(kC)) push_carry_reg(uint32_t(rd), type, uint32_t(rs), 0), set(kC);
            flags_nz();
            tget(tR);
            set(rd);
        };
        auto with_carry = [&](bool subtract) {
            get(rd);
            tset(tX);
            get(rs);
            tset(tY);
            if (subtract) sub_flags(true);
            else add_flags(true);
            tget(tR);
            set(rd);
        };
        switch (kind) {
        case 0x0: two(kAnd), set_nz(rd); return;
        case 0x1: two(kXor), set_nz(rd); return;
        case 0x2: shift(0); return;
        case 0x3: shift(1); return;
        case 0x4: shift(2); return;
        case 0x5: with_carry(false); return;
        case 0x6: with_carry(true); return;
        case 0x7: shift(3); return;
        case 0x8: two(kAnd), tset(tR), flags_nz(); return;
        case 0x9:
            k(0);
            tset(tX);
            get(rs);
            tset(tY);
            sub_flags(false);
            tget(tR);
            set(rd);
            return;
        case 0xA: thumb_arith(rd, rd, true, [&] { get(rs); }, false); return;
        case 0xB: thumb_arith(rd, rd, false, [&] { get(rs); }, false); return;
        case 0xC: two(kOr), set_nz(rd); return;
        case 0xD: two(kMul), set_nz(rd); return;
        case 0xE: get(rd), get(rs), k(~0u), op(kXor), op(kAnd), set_nz(rd); return;
        default: get(rs), k(~0u), op(kXor), set_nz(rd); return;
        }
    }

    void thumb_hi(uint32_t o, uint32_t a) {
        const uint32_t rd = (o & 7) | ((o >> 4) & 8), rm = (o >> 3) & 15;
        switch (bits(o, 9, 8)) {
        case 0:
            reg(rd, a + 4);
            reg(rm, a + 4);
            op(kAdd);
            if (rd == 15) tset(tTarget), indirect_jump(false, false);
            else set(int(rd));
            return;
        case 1:
            reg(rd, a + 4);
            tset(tX);
            reg(rm, a + 4);
            tset(tY);
            sub_flags(false);
            return;
        case 2:
            reg(rm, a + 4);
            if (rd == 15) tset(tTarget), indirect_jump(false, rm == 14);
            else set(int(rd));
            return;
        default: {
            auto known = known_.find(int(rm));
            const bool constant = known != known_.end() && rm != 14;
            if (o & 0x80) {  // BLX reg
                if (constant) {
                    emit_call(known->second & ~1u, known->second & 1, (a + 2) | 1);
                } else {
                    reg(rm, a + 4);
                    tset(tTarget);
                    emit_call_dynamic((a + 2) | 1);
                }
                return;
            }
            // BX: a constant target loaded from a literal pool is a static tail call (thunks).
            if (constant) {
                tail_call(known->second & ~1u, known->second & 1);
                return;
            }
            reg(rm, a + 4);
            tset(tTarget);
            indirect_jump(true, rm == 14);
        }
        }
    }

    void thumb_push_pop(uint32_t o) {
        const bool loads = o & 0x800;
        std::vector<int> regs;
        for (int i = 0; i < 8; i++)
            if (o & (1u << i)) regs.push_back(i);
        if (o & 0x100) regs.push_back(loads ? 15 : 14);
        const uint32_t size = uint32_t(regs.size()) * 4;
        get(13);
        if (!loads) k(size), op(kSub);
        tset(tEa);
        if (!loads) {
            write_list(regs, -1, 0);
            tget(tEa);
            set(13);
            return;
        }
        read_list(regs);
        tget(tEa);
        k(size);
        op(kAdd);
        set(13);
        if (o & 0x100) indirect_jump(true, true);
    }

    void thumb_ldm_stm(uint32_t o, uint32_t a) {
        const int rb = int(bits(o, 10, 8));
        std::vector<int> regs;
        for (int i = 0; i < 8; i++)
            if (o & (1u << i)) regs.push_back(i);
        if (regs.empty()) {
            fault(WasmFault::Undefined, a, o);
            return;
        }
        get(rb);
        ttee(tBase);
        tset(tEa);
        const bool loads = o & 0x800;
        if (loads) read_list(regs);
        else write_list(regs, rb, 0);
        if (!loads || !(o & (1u << rb))) {
            tget(tBase);
            k(uint32_t(regs.size()) * 4);
            op(kAdd);
            set(rb);
        }
    }
};

// The loop that runs the parts of a `whole` block, from the word its label names (emit.cpp, block_loop).
class BlockLoop : Emitter {
public:
    struct Part {
        uint32_t wasm_index, base;
        const std::set<uint32_t>* labels;
    };
    explicit BlockLoop(Shared& sh) : Emitter(sh) {}

    Code run(const BlockInfo& info, const std::vector<Part>& parts) {
        constexpr uint32_t kLabel = 0, kEntryLr = 1, kPc = 2, kFound = 3;
        const uint32_t base = info.body->block.base, words = info.body->block.size / 4;
        // entry_lr = label & 2 ? lr : -1
        k(0);
        mem(kLoad, 2, sh_.env.cpu + cpu_offset(kLr));
        k(~0u);
        lget(kLabel);
        k(2);
        op(kAnd);
        op(kSelect);
        lset(kEntryLr);
        op(kLoop), op(kVoid);  // $again
        lget(kLabel);
        k(1);
        op(kAnd);
        op(kEqz);
        open_if();
        push_poll_due();
        open_if();
        lget(kLabel);
        k(2);
        op(kShrU);
        k(2);
        op(kShl);
        k(wasm_token(info.index, 1));
        op(kOr);
        call(kImport_poll);
        open_if();
        ret_unwind();
        close();
        close();
        close();
        const uint32_t n = uint32_t(parts.size());
        op(kBlock), op(kVoid);  // $ran
        for (uint32_t i = 0; i <= n; i++) op(kBlock), op(kVoid);
        std::vector<uint32_t> table(words, n);
        for (uint32_t i = 0; i < n; i++)
            for (uint32_t a : *parts[i].labels) table[(a - base) >> 2] = i;
        lget(kLabel);
        k(2);
        op(kShrU);
        op(kBrTable), out_.u(table.size());
        for (uint32_t t : table) out_.u(t);
        out_.u(n);
        for (uint32_t i = 0; i < n; i++) {
            op(kEnd);
            lget(kLabel);
            k(2);
            op(kShrU);
            k((parts[i].base - base) >> 2);
            op(kSub);
            call(parts[i].wasm_index);
            lset(kPc);
            op(kBr), out_.u(n - i);  // $ran
        }
        op(kEnd);
        // An address of the block that the analysis did not find: the dispatcher takes it from here.
        lget(kLabel);
        k(2);
        op(kShrU);
        k(2);
        op(kShl);
        k(base);
        op(kAdd);
        op(kReturn);
        op(kEnd);  // $ran
        op(kLoop), op(kVoid);  // $check: where does it go on?
        lget(kPc);
        lget(kEntryLr);
        op(kEq);
        lget(kPc);
        k(kWasmUnwind);
        op(kEq);
        op(kOr);
        open_if();
        lget(kPc);
        op(kReturn);
        close();
        lget(kPc);
        k(base);
        op(kSub);
        k(words * 4);
        op(kLtU);
        open_if();
        lget(kPc);
        k(base);
        op(kSub);
        k(2);
        op(kShrU);
        k(2);
        op(kShl);
        lset(kLabel);
        op(kBr), out_.u(2);  // $again
        close();
        // Out of the block: a tail call by a routine that may have been called from inside it. (When the block's caller
        // is not known, it may as well be the return to it.)
        lget(kEntryLr);
        k(~0u);
        op(kEq);
        open_if();
        lget(kPc);
        op(kReturn);
        close();
        lget(kPc);
        call(kImport_lookup);
        ltee(kFound);
        op(kEqz);
        open_if();
        lget(kPc);
        op(kReturn);
        close();
        k(0);
        lget(kFound);
        op(kCallIndirect), out_.u(sh_.type_fn), out_.u(0);
        lset(kPc);
        op(kBr), out_.u(0);  // $check
        op(kEnd);
        op(kEnd);
        op(kUnreachable);

        Code body;
        body.u(1);
        body.u(3);
        body.byte(kI32);
        body.raw(out_);
        body.byte(kEnd);
        Code sized;
        sized.u(body.b.size());
        sized.raw(body);
        return sized;
    }
};

// (address) -> word and (address, word): ntr_rd32 and ntr_wr32 out of line, where speed does not matter.
class Helper : Emitter {
public:
    explicit Helper(Shared& sh) : Emitter(sh) {}

    Code run(bool writes) {
        const uint32_t page_local = writes ? 2 : 1;
        lget(0);
        page(writes ? sh_.env.write_pages : sh_.env.read_pages);
        ltee(page_local);
        open_if(writes ? uint8_t(kVoid) : uint8_t(kI32));
        lget(page_local);
        lget(0);
        k(0xFFC);
        op(kAnd);
        op(kAdd);
        if (writes) lget(1);
        mem(writes ? kStore : kLoad, 0, 0);
        op(kElse);
        lget(0);
        k(~3u);
        op(kAnd);
        if (writes) lget(1);
        call(writes ? kImport_write32 : kImport_read32);
        close();
        Code body;
        body.u(1);
        body.u(1);
        body.byte(kI32);
        body.raw(out_);
        body.byte(kEnd);
        Code sized;
        sized.u(body.b.size());
        sized.raw(body);
        return sized;
    }
};

}  // namespace

WasmGame emit_wasm(const Program& program, const Analysis& analysis, const WasmEnv& env) {
    WasmGame game;
    Shared sh{program, analysis, env, {}, 0, 0, 0, &game.sites};

    // Order: by module, then address (as emit_c).
    std::vector<const Function*> order;
    for (const Function& f : analysis.functions) order.push_back(&f);
    std::sort(order.begin(), order.end(), [](const Function* x, const Function* y) {
        return x->module != y->module ? x->module < y->module : x->entry < y->entry;
    });
    for (size_t i = 0; i < order.size(); i++) {
        sh.index[order[i]] = uint32_t(i);
        game.functions.push_back({order[i]->entry | (order[i]->thumb ? 1u : 0u), order[i]->module, uint32_t(i)});
    }

    // Functions of the module, in order: the guest's, the loops of the `whole` blocks (these two in the table), the
    // blocks' parts, the helpers.
    uint32_t next = uint32_t(order.size());
    std::vector<BlockInfo> blocks;
    for (const BlockBody& b : analysis.blocks) blocks.push_back({&b, next++});
    game.function_count = next;
    if (next > kWasmMaxFunctions) throw std::runtime_error("wasm: too many functions");
    std::vector<uint32_t> first_part;
    for (const BlockBody& b : analysis.blocks) {
        if (b.block.size / 4 >= 1u << 13) throw std::runtime_error("wasm: `whole` block too large");
        first_part.push_back(next);
        next += uint32_t(b.parts.size());
    }
    sh.read_helper = Shared::wasm_index(next++);
    sh.write_helper = Shared::wasm_index(next++);
    const uint32_t defined = next;

    // Types: one per (parameters, results) in use.
    std::vector<std::pair<uint32_t, uint32_t>> types{{1, 1}};
    auto type = [&](uint32_t params, uint32_t results) {
        const auto t = std::make_pair(params, results);
        auto it = std::find(types.begin(), types.end(), t);
        if (it == types.end()) it = types.insert(types.end(), t);
        return uint32_t(it - types.begin());
    };

    Code imports;
    imports.u(kImportCount + 2);
    uint32_t import_number = 0;
#define NTR_IMPORT(name, params, results)               \
    imports.text("e");                                  \
    imports.text(std::to_string(import_number++));      \
    imports.byte(0);                                    \
    imports.u(type(params, results));
    NTR_WASM_IMPORTS(NTR_IMPORT)
#undef NTR_IMPORT
    imports.text("e"), imports.text("m"), imports.byte(2), imports.byte(0), imports.u(1);
    imports.text("e"), imports.text("t"), imports.byte(1), imports.byte(0x70), imports.byte(0), imports.u(0);

    std::vector<Code> bodies(defined);
    for (size_t i = 0; i < order.size(); i++) {
        FunctionEmitter e(sh, *order[i], uint32_t(i), nullptr);
        const BlockInfo* in_block = nullptr;
        for (const BlockInfo& b : blocks)
            if (order[i]->block && b.body->block.module == order[i]->module && b.body->block.base == order[i]->block->base)
                in_block = &b;
        bodies[i] = in_block && order[i]->hook.empty() ? e.run_block_entry(*in_block) : e.run();
        if (!in_block) game.instructions += e.instructions();
    }
    for (size_t b = 0; b < blocks.size(); b++) {
        const BlockBody& body = *blocks[b].body;
        std::vector<std::set<uint32_t>> labels(body.parts.size());
        std::vector<BlockLoop::Part> parts;
        for (size_t p = 0; p < body.parts.size(); p++) {
            FunctionEmitter e(sh, body.parts[p], 0, &blocks[b]);
            bodies[first_part[b] + p] = e.run();
            labels[p] = e.part_labels();
            parts.push_back({Shared::wasm_index(first_part[b] + uint32_t(p)), e.part_base(), &labels[p]});
            game.instructions += e.instructions();
        }
        bodies[blocks[b].index] = BlockLoop(sh).run(blocks[b], parts);
        for (uint32_t t : body.targets) game.sites.push_back({t, body.block.module, blocks[b].token(t, false)});
    }
    bodies[defined - 2] = Helper(sh).run(false);
    bodies[defined - 1] = Helper(sh).run(true);

    Code functions, elements, code, type_section;
    functions.u(defined);
    for (uint32_t i = 0; i < defined; i++) functions.u(i == defined - 1 ? type(2, 0) : 0);
    elements.u(1);
    elements.u(0);
    elements.byte(kConst), elements.s(int32_t(env.table_base)), elements.byte(kEnd);
    elements.u(game.function_count);
    for (uint32_t i = 0; i < game.function_count; i++) elements.u(Shared::wasm_index(i));
    code.u(defined);
    for (const Code& b : bodies) code.raw(b);
    type_section.u(types.size());
    for (auto& [params, results] : types) {
        type_section.byte(0x60);
        type_section.u(params);
        for (uint32_t i = 0; i < params; i++) type_section.byte(kI32);
        type_section.u(results);
        for (uint32_t i = 0; i < results; i++) type_section.byte(kI32);
    }

    Code m;
    for (uint8_t b : {0x00, 0x61, 0x73, 0x6D, 0x01, 0x00, 0x00, 0x00}) m.byte(b);
    m.section(1, type_section);
    m.section(2, imports);
    m.section(3, functions);
    m.section(9, elements);
    m.section(10, code);
    if (env.names) {
        Code names, sub;
        names.text("name");
        sub.u(defined);
        for (uint32_t i = 0; i < defined; i++) {
            sub.u(Shared::wasm_index(i));
            std::string name = i < order.size() ? order[i]->c_name() + (order[i]->name.empty() ? "" : ":" + order[i]->name)
                                                : "ntr_block_or_helper_" + std::to_string(i);
            for (size_t b = 0; b < blocks.size(); b++) {
                if (i == blocks[b].index) name = blocks[b].body->c_name();
                const uint32_t p = i - first_part[b];
                if (i >= first_part[b] && p < blocks[b].body->parts.size()) name = blocks[b].body->parts[p].c_name() + "_part";
            }
            sub.text(name);
        }
        names.section(1, sub);
        m.section(0, names);
    }
    game.module = std::move(m.b);

    for (const Module& o : program.modules)
        if (is_overlay(o.id))
            game.overlays.push_back({o.id, o.base, uint32_t(o.data.size()), o.interpret, overlay_probes(program, o)});
    return game;
}

// ---- keeping it ----

namespace {
constexpr uint32_t kSavedMagic = 0x4757544Eu;  // "NTWG"
}

std::vector<uint8_t> WasmGame::save() const {
    std::vector<uint8_t> out;
    auto put = [&](uint32_t v) {
        for (int i = 0; i < 4; i++) out.push_back(uint8_t(v >> (8 * i)));
    };
    put(kSavedMagic);
    put(function_count);
    put(uint32_t(instructions));
    for (const auto* places : {&functions, &sites}) {
        put(uint32_t(places->size()));
        for (const Place& p : *places) put(p.addr), put(uint32_t(p.module)), put(p.value);
    }
    put(uint32_t(overlays.size()));
    for (const Overlay& o : overlays) {
        put(uint32_t(o.module)), put(o.base), put(o.size), put(o.interpret), put(uint32_t(o.probes.size()));
        for (auto& [a, v] : o.probes) put(a), put(v);
    }
    put(uint32_t(module.size()));
    out.insert(out.end(), module.begin(), module.end());
    return out;
}

bool WasmGame::load(const uint8_t* data, size_t size, WasmGame& out) {
    size_t at = 0;
    bool ok = true;
    auto get = [&]() -> uint32_t {
        if (size - at < 4) ok = false;
        if (!ok) return 0;
        uint32_t v = 0;
        for (int i = 0; i < 4; i++) v |= uint32_t(data[at++]) << (8 * i);
        return v;
    };
    auto count = [&](size_t each) -> uint32_t {  // of things that take `each` bytes
        const uint32_t n = get();
        if (n > (size - at) / each) ok = false;
        return ok ? n : 0;
    };
    out = {};
    if (get() != kSavedMagic) return false;
    out.function_count = get();
    out.instructions = get();
    for (auto* places : {&out.functions, &out.sites})
        for (uint32_t i = count(12); i && ok; i--) {
            const uint32_t addr = get(), module = get(), value = get();
            places->push_back({addr, int(module), value});
        }
    for (uint32_t i = count(20); i && ok; i--) {
        Overlay o;
        o.module = int(get()), o.base = get(), o.size = get(), o.interpret = get() != 0;
        for (uint32_t p = count(8); p && ok; p--) {
            const uint32_t a = get(), v = get();
            o.probes.push_back({a, v});
        }
        out.overlays.push_back(std::move(o));
    }
    const uint32_t bytes = count(1);
    if (!ok || bytes != size - at) return false;
    out.module.assign(data + at, data + size);
    return true;
}

}  // namespace recomp
