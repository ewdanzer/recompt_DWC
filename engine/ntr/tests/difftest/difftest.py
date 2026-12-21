#!/usr/bin/env python3
"""Differential test: recompiled C vs. Unicorn's ARM946 model, one random instruction at a time.

  python tests/difftest/difftest.py --recomp build/release/recompiler/ntr-recomp.exe [--count 300] [--seed 1] [--wasm]

Needs: pip install unicorn; clang (or clang-cl) on PATH. Uses no game data.
Each test is "<instr>; bx lr". Unicorn executes only <instr>; the recompiled function runs both and returns.
Registers r0-r14, flags NZCVQ and the sequence of memory writes are compared.

With --wasm the recompiler writes WebAssembly instead of C, and wasm_host.mjs runs it (needs node on PATH).

Three categories run functions instead of instructions, from the call to the return: `whole`, the entries of whole.s, a
block of hand-written code (regions.txt, `whole`); `resume`, a coroutine made with setjmp and longjmp (resume.s); and
`program`, random functions with branches, loops and calls (random_program), where what matters is which values reach
which instruction.
"""
from __future__ import annotations

import argparse
import ctypes
import json
import os
import random
import shutil
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

from unicorn import UC_ARCH_ARM, UC_HOOK_MEM_UNMAPPED, UC_HOOK_MEM_WRITE, UC_MODE_ARM, Uc, UcError
from unicorn import arm_const as A

REPO = Path(__file__).resolve().parents[2]
CODE_BASE = 0x08000000
SLOT = 16
PAGE = 0x1000
MAX_WRITES = 4096  # stub.c
ARM_RET = 0xE12FFF1E
THUMB_RET = 0x4770


def hash_word(a: int) -> int:
    h = (a * 0x9E3779B1) & 0xFFFFFFFF
    h ^= h >> 15
    h = (h * 0x85EBCA77) & 0xFFFFFFFF
    h ^= h >> 13
    return h


def page_bytes(page: int) -> bytes:
    return b"".join(struct.pack("<I", hash_word(page + i)) for i in range(0, PAGE, 4))


# ---------------------------------------------------------------- generators
# Each returns (encoding, thumb, aligned_regs) where aligned_regs asks for 8-aligned register values.

def rnd_cond(r: random.Random) -> int:
    return 0xE if r.random() < 0.6 else r.randrange(0, 15)


def reg(r, exclude=()):  # random register 0-14 not in exclude
    while True:
        x = r.randrange(0, 15)
        if x not in exclude:
            return x


def arm_dp_imm(r):
    opc = r.randrange(16)
    s = 1 if 8 <= opc <= 11 else r.randrange(2)
    rn = 0 if opc in (13, 15) else r.randrange(16)  # MOV/MVN: Rn should-be-zero
    rd = 0 if 8 <= opc <= 11 else reg(r)
    return (rnd_cond(r) << 28) | (1 << 25) | (opc << 21) | (s << 20) | (rn << 16) | (rd << 12) | r.randrange(1 << 12), False, False


def arm_dp_regimm(r):
    opc = r.randrange(16)
    s = 1 if 8 <= opc <= 11 else r.randrange(2)
    rd = 0 if 8 <= opc <= 11 else reg(r)
    rn = 0 if opc in (13, 15) else r.randrange(16)
    return ((rnd_cond(r) << 28) | (opc << 21) | (s << 20) | (rn << 16) | (rd << 12) |
            (r.randrange(32) << 7) | (r.randrange(4) << 5) | r.randrange(16)), False, False


def arm_dp_regreg(r):
    opc = r.randrange(16)
    s = 1 if 8 <= opc <= 11 else r.randrange(2)
    rd = 0 if 8 <= opc <= 11 else reg(r)
    rn = 0 if opc in (13, 15) else reg(r)
    return ((rnd_cond(r) << 28) | (opc << 21) | (s << 20) | (rn << 16) | (rd << 12) | (reg(r) << 8) |
            (r.randrange(4) << 5) | 0x10 | reg(r)), False, False


def arm_mul(r):
    rd = reg(r)
    rm = reg(r, (rd,))
    acc = r.randrange(2)
    rn = reg(r) if acc else 0  # MUL: Rn should-be-zero
    return ((rnd_cond(r) << 28) | (acc << 21) | (r.randrange(2) << 20) | (rd << 16) | (rn << 12) |
            (reg(r) << 8) | 0x90 | rm), False, False


def arm_mull(r):
    hi = reg(r)
    lo = reg(r, (hi,))
    rm = reg(r, (hi, lo))
    return ((rnd_cond(r) << 28) | (1 << 23) | (r.randrange(2) << 22) | (r.randrange(2) << 21) | (r.randrange(2) << 20) |
            (hi << 16) | (lo << 12) | (reg(r) << 8) | 0x90 | rm), False, False


def arm_misc(r):
    k = r.randrange(3)
    c = rnd_cond(r) << 28
    if k == 0:
        return c | 0x016F0F10 | (reg(r) << 12) | reg(r), False, False
    if k == 1:
        return c | 0x01000050 | (r.randrange(4) << 21) | (reg(r) << 16) | (reg(r) << 12) | reg(r), False, False
    op = r.randrange(4)
    d = reg(r)
    x = r.randrange(2)
    acc = reg(r, (d,)) if op == 2 else reg(r)
    if op == 3 or (op == 1 and x):  # SMULxy / SMULWy: Rn should-be-zero
        acc = 0
    return (c | 0x01000080 | (op << 21) | (d << 16) | (acc << 12) | (reg(r) << 8) | (r.randrange(2) << 6) |
            (x << 5) | reg(r)), False, False


def arm_ldr_str(r):
    p, u, b, l, i = r.randrange(2), r.randrange(2), r.randrange(2), r.randrange(2), r.randrange(2)
    w = r.randrange(2) if p else 0
    rn = reg(r)
    rd = reg(r, (rn,) if (w or not p) else ())
    if i:
        off = (r.randrange(32) << 7) | (0 << 5) | reg(r, (rn,))  # LSL only: keeps addresses aligned
        if b == 0:
            off = (r.randrange(0, 29) << 7) | reg(r, (rn,))
    else:
        off = r.randrange(1 << 12) & (~3 if not b else ~0)
    return ((rnd_cond(r) << 28) | (1 << 26) | (i << 25) | (p << 24) | (u << 23) | (b << 22) | (w << 21) | (l << 20) |
            (rn << 16) | (rd << 12) | off), False, True


def arm_ldr_unaligned(r):
    rn = reg(r)
    rd = reg(r)
    off = r.randrange(1, 4) | (r.randrange(1 << 10) << 2)
    return 0xE5900000 | (r.randrange(2) << 23) | (rn << 16) | (rd << 12) | off, False, True


def arm_halfword(r):
    l = r.randrange(2)
    sh = r.randrange(1, 4)
    p, u, imm = r.randrange(2), r.randrange(2), r.randrange(2)
    w = r.randrange(2) if p else 0
    rn = reg(r)
    if not l and sh in (2, 3):  # LDRD/STRD: even rd, not r14
        rd = r.choice([x for x in range(0, 13, 2) if x not in (rn, rn - 1)])
    else:
        rd = reg(r, (rn,))
    if imm:
        off = r.randrange(256) & ~7
        lowf = ((off >> 4) << 8) | (off & 15)
    else:
        lowf = reg(r, (rn, rd, rd + 1))
    return ((rnd_cond(r) << 28) | (p << 24) | (u << 23) | (imm << 22) | (w << 21) | (l << 20) | (rn << 16) |
            (rd << 12) | 0x90 | (sh << 5) | lowf), False, True


def arm_ldm_stm(r):
    p, u, w, l = r.randrange(2), r.randrange(2), r.randrange(2), r.randrange(2)
    rn = reg(r)
    lst = 0
    while lst == 0:
        lst = r.randrange(1, 1 << 15) & r.randrange(1, 1 << 15)
        if w or l:
            lst &= ~(1 << rn)
    return (rnd_cond(r) << 28) | (4 << 25) | (p << 24) | (u << 23) | (w << 21) | (l << 20) | (rn << 16) | lst, False, True


def arm_swp(r):
    rn = reg(r)
    rd = reg(r, (rn,))
    rm = reg(r, (rn,))
    return (rnd_cond(r) << 28) | 0x01000090 | (r.randrange(2) << 22) | (rn << 16) | (rd << 12) | rm, False, True


def thumb_alu(r):
    k = r.randrange(5)
    if k == 0:
        return (r.randrange(3) << 11) | (r.randrange(32) << 6) | r.randrange(64), True, False  # shifts
    if k == 1:
        return 0x1800 | (r.randrange(4) << 9) | r.randrange(1 << 9), True, False  # add/sub
    if k == 2:
        return 0x2000 | r.randrange(1 << 13), True, False  # imm8 ops
    if k == 3:
        return 0x4000 | r.randrange(1 << 10), True, False  # ALU
    while True:  # hi register ADD/CMP/MOV, never writing pc
        op = 0x4400 | (r.randrange(3) << 8) | r.randrange(256)
        rd = (op & 7) | ((op >> 4) & 8)
        if ((op >> 8) & 3) == 1 and rd == 15:
            continue  # cmp pc, x: legal but unusual
        if ((op >> 8) & 3) != 1 and rd == 15:
            continue
        if ((op >> 8) & 3) == 1 and not (op & 0xC0):
            continue  # CMP lo,lo in hi form: unpredictable
        return op, True, False


def thumb_mem(r):
    k = r.randrange(7)
    if k == 0:
        return 0x5000 | r.randrange(1 << 12), True, True  # reg offset
    if k == 1:
        return 0x6000 | r.randrange(1 << 13), True, True  # imm5 word/byte
    if k == 2:
        return 0x8000 | r.randrange(1 << 12), True, True  # halfword
    if k == 3:
        return 0x9000 | r.randrange(1 << 12), True, True  # sp-relative
    if k == 4:
        return 0xA000 | r.randrange(1 << 12), True, True  # add rd, pc/sp
    if k == 5:
        while True:
            op = 0xB400 | r.randrange(1 << 12)
            if (op & 0x0600) != 0x0400 or (op & 0x0900) == 0x0900 or (op & 0x1FF) == 0:
                continue  # not push/pop, pop {pc}, or empty
            return op, True, True
    while True:
        op = 0xC000 | r.randrange(1 << 12)
        rb, lst = (op >> 8) & 7, op & 0xFF
        if lst == 0:
            continue
        if not (op & 0x800) and (lst >> rb) & 1 and (lst & ((1 << rb) - 1)):
            continue  # stmia with rb not first: unpredictable
        return op, True, True


def thumb_ldr_pc(r):
    return 0x4800 | r.randrange(1 << 11), True, False


CATEGORIES = {
    "arm_dp_imm": arm_dp_imm,
    "arm_dp_regimm": arm_dp_regimm,
    "arm_dp_regreg": arm_dp_regreg,
    "arm_mul": arm_mul,
    "arm_mull": arm_mull,
    "arm_misc": arm_misc,
    "arm_ldr_str": arm_ldr_str,
    "arm_ldr_unaligned": arm_ldr_unaligned,
    "arm_halfword": arm_halfword,
    "arm_ldm_stm": arm_ldm_stm,
    "arm_swp": arm_swp,
    "thumb_alu": thumb_alu,
    "thumb_mem": thumb_mem,
    "thumb_ldr_pc": thumb_ldr_pc,
}


# ---------------------------------------------------------------- harness

class NativeCode:
    """The recompiled C, built with the stub runtime as a shared library."""

    def __init__(self, blob: bytes, recomp_args: list[str], work: Path):
        gen = work / "gen"
        subprocess.run([*recomp_args, "--out", str(gen)], check=True, capture_output=True)
        dll = work / ("difftest.dll" if os.name == "nt" else "difftest.so")
        cmd = [find_clang(), "-shared", "-O1", "-w", "-o", str(dll), "-I", str(REPO / "runtime" / "include"),
               "-I", str(gen), str(REPO / "tests" / "difftest" / "stub.c"), str(gen / "funcs_000.c"),
               str(gen / "func_table.c")]
        if os.name != "nt":
            cmd.insert(1, "-fPIC")
        subprocess.run(cmd, check=True)
        self.dll = ctypes.CDLL(str(dll))
        self.code = ctypes.create_string_buffer(blob, len(blob))
        self.dll.dt_set_code(self.code, CODE_BASE, len(blob))

    def run(self, addr: int, regs, flags):
        """Registers r0-r14, flags, memory writes and errors after the function at `addr`; and the number of calls and
        jumps to code that was not recompiled."""
        r, f, wb = (ctypes.c_uint32 * 16)(*regs), (ctypes.c_uint32 * 5)(*flags), (ctypes.c_uint32 * (3 * MAX_WRITES))()
        errors = [] if self.dll.dt_run(addr, r, f) == 0 else ["not recompiled"]
        if self.dll.dt_errors():
            errors.append("runtime error")
        n = self.dll.dt_writes(wb, MAX_WRITES)
        return list(r)[:15], list(f), [tuple(wb[k * 3:k * 3 + 3]) for k in range(n)], errors, self.dll.dt_calls()


class WasmCode:
    """The recompiled WebAssembly, in a node process."""

    def __init__(self, blob: bytes, recomp_args: list[str], work: Path):
        game = work / "game.bin"
        subprocess.run([*recomp_args, "--wasm", str(game)], check=True, capture_output=True)
        host = REPO / "tests" / "difftest" / "wasm_host.mjs"
        self.node = subprocess.Popen(["node", str(host), str(game), str(work / "blob.bin"), f"{CODE_BASE:x}"],
                                     stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)

    def run(self, addr: int, regs, flags):
        self.node.stdin.write(json.dumps({"addr": addr, "regs": list(regs), "flags": list(flags)}) + "\n")
        self.node.stdin.flush()
        line = self.node.stdout.readline()
        if not line:
            raise RuntimeError(f"wasm_host.mjs stopped at {addr:08x}")
        a = json.loads(line)
        errors = [a["error"]] if a["error"] else []
        return a["regs"], a["flags"], [tuple(w) for w in a["writes"]], errors, int(a.get("next") != regs[14])


CODE = NativeCode


def compile_blob(blob: bytes, entries, recomp: Path, work: Path, extra=()):
    """Recompile `blob` (at CODE_BASE) with the functions in `entries`, ready to run."""
    (work / "blob.bin").write_bytes(blob)
    (work / "funcs.txt").write_text("".join(f"{a:08x} {'t' if t else 'a'}\n" for a, t in entries))
    return CODE(blob, [str(recomp), "--raw", str(work / "blob.bin"), "--raw-base", f"{CODE_BASE:x}", "--raw-funcs",
                       str(work / "funcs.txt"), *extra], work)


def find_clang() -> str:
    cc = shutil.which("clang")
    if not cc and os.name == "nt" and Path(r"C:/Program Files/LLVM/bin/clang.exe").exists():
        cc = r"C:/Program Files/LLVM/bin/clang.exe"
    return cc or "clang"


def build(tests, recomp: Path, work: Path):
    blob = bytearray()
    entries = []
    for enc, thumb, _ in tests:
        addr = CODE_BASE + len(blob)
        if thumb:
            blob += struct.pack("<HH", enc, THUMB_RET)
        else:
            blob += struct.pack("<II", enc, ARM_RET)
        blob += b"\0" * (SLOT - 8)
        entries.append((addr, thumb))
    blob += b"\0" * (-len(blob) % PAGE)
    return bytes(blob), entries, compile_blob(bytes(blob), entries, recomp, work)


def run_unicorn(blob, addr, thumb, regs, flags, until=None):
    """One instruction at `addr`, or everything from there until the code at `until` is reached."""
    uc = Uc(UC_ARCH_ARM, UC_MODE_ARM, A.UC_CPU_ARM_946)
    uc.mem_map(CODE_BASE, len(blob))
    uc.mem_write(CODE_BASE, blob)
    writes = []

    mapped = set()

    def on_unmapped(uc_, access, address, size, value, data):
        for page in {address & ~(PAGE - 1), (address + size - 1) & ~(PAGE - 1)}:
            if page in mapped or CODE_BASE <= page < CODE_BASE + len(blob):
                continue
            uc_.mem_map(page, PAGE)
            uc_.mem_write(page, page_bytes(page))
            mapped.add(page)
        return True

    def on_write(uc_, access, address, size, value, data):
        writes.append((address, size, value & ((1 << (size * 8)) - 1)))

    uc.hook_add(UC_HOOK_MEM_UNMAPPED, on_unmapped)
    uc.hook_add(UC_HOOK_MEM_WRITE, on_write)
    n, z, c, v, q = flags
    uc.reg_write(A.UC_ARM_REG_CPSR, (n << 31) | (z << 30) | (c << 29) | (v << 28) | (q << 27) | 0x1F)
    for i in range(13):
        uc.reg_write(A.UC_ARM_REG_R0 + i, regs[i])
    uc.reg_write(A.UC_ARM_REG_SP, regs[13])
    uc.reg_write(A.UC_ARM_REG_LR, regs[14])
    size = 2 if thumb else 4
    if until is None:
        uc.emu_start(addr | (1 if thumb else 0), addr + size, count=1)
    else:
        uc.emu_start(addr | (1 if thumb else 0), until, count=100000)
        if uc.reg_read(A.UC_ARM_REG_PC) != until:
            raise RuntimeError(f"{addr:08x} did not return")
    out = [uc.reg_read(A.UC_ARM_REG_R0 + i) for i in range(13)]
    out += [uc.reg_read(A.UC_ARM_REG_SP), uc.reg_read(A.UC_ARM_REG_LR)]
    cpsr = uc.reg_read(A.UC_ARM_REG_CPSR)
    return out, [(cpsr >> 31) & 1, (cpsr >> 30) & 1, (cpsr >> 29) & 1, (cpsr >> 28) & 1, (cpsr >> 27) & 1], writes


# ---------------------------------------------------------------- whole.s, resume.s

def assemble(source: Path, work: Path) -> tuple[bytes, dict[str, int], set[str]]:
    """An ARM source assembled with clang and placed at CODE_BASE: its .text, the addresses of its symbols and the names
    of the Thumb functions."""
    obj = work / "asm.o"
    subprocess.run([find_clang(), "--target=armv5te-none-eabi", "-c", str(source), "-o", str(obj)], check=True)
    d = obj.read_bytes()
    shoff, = struct.unpack_from("<I", d, 0x20)
    shentsize, shnum, shstrndx = struct.unpack_from("<HHH", d, 0x2E)
    sections = [struct.unpack_from("<10I", d, shoff + i * shentsize) for i in range(shnum)]

    def named(table, off):
        start = sections[table][4] + off
        return d[start:d.index(b"\0", start)].decode()

    def entries(kind, fmt):  # the records of the sections of one type
        for _, k, _, _, off, size, link, _, _, entsize in sections:
            for at in range(off, off + size, entsize) if k == kind else ():
                yield link, struct.unpack_from(fmt, d, at)

    text = next(bytearray(d[off:off + size]) for name, _, _, _, off, size, *_ in sections if named(shstrndx, name) == ".text")
    symbols = [(named(link, name), CODE_BASE + value) for link, (name, value, *_) in entries(2, "<IIIBBH")]  # bit 0: Thumb
    for _, (at, info) in entries(9, "<II"):  # SHT_REL
        word, = struct.unpack_from("<I", text, at)
        target, kind = symbols[info >> 8][1], info & 0xFF
        to_thumb = target & 1
        if kind == 2:  # R_ARM_ABS32
            word = (word + target) & 0xFFFFFFFF
        elif kind in (28, 29):  # R_ARM_CALL, R_ARM_JUMP24
            distance = (target & ~1) - (CODE_BASE + at + 8)
            word = (0xFA000000 | (distance & 2) << 23 if to_thumb else word & 0xFF000000) | (distance >> 2) & 0xFFFFFF
        elif kind == 10:  # R_ARM_THM_CALL
            distance = (target & ~1) - (CODE_BASE + at + 4 & (~0 if to_thumb else ~3))
            word = 0xF000 | distance >> 12 & 0x7FF | (0xF800 if to_thumb else 0xE800) << 16 | (distance >> 1 & 0x7FF) << 16
        else:
            raise RuntimeError(f"{source.name}: relocation type {kind}")
        struct.pack_into("<I", text, at, word)
    return bytes(text), {n: a & ~1 for n, a in symbols}, {n for n, a in symbols if a & 1}


# For each source: the entries to run, the other functions to recompile, and the `whole` block, if there is one.
SOURCES = {
    "whole": (("block_entry", "outside_caller", "block_entry2"), ("outside_fn",), ("block", "block_end")),
    "resume": (("driver",), ("coroutine", "save", "restore"), None),
    "program": None,  # random_program
}


PROGRAM_FUNCTIONS = 60


def random_program(r: random.Random) -> str:
    """Assembly for PROGRAM_FUNCTIONS functions, ARM and Thumb, that call only the ones before them. r0-r7 are for
    random work, r8 points to memory, r9 counts loops; r10-r12 are changed now and then, in ARM code."""
    conds = ["eq", "ne", "cs", "cc", "mi", "pl", "vs", "vc", "hi", "ls", "ge", "lt", "gt", "le"]
    out = [".syntax unified", ".arm", "stop: bx lr"]
    label = iter(range(1 << 30))

    def lo():
        return f"r{r.randrange(8)}"

    def work_arm(cond):
        k = r.randrange(12)
        s = r.choice(["", "s"])
        shift = r.choice(["", f", lsl #{r.randrange(32)}", f", lsr #{r.randrange(1, 33)}", f", asr #{r.randrange(1, 33)}",
                          f", ror #{r.randrange(1, 32)}", ", rrx", f", {r.choice(['lsl', 'lsr', 'asr', 'ror'])} {lo()}"])
        if k < 4:
            op = r.choice(["and", "eor", "sub", "rsb", "add", "adc", "sbc", "rsc", "orr", "bic"])
            return f"{op}{s}{cond} {lo()}, {lo()}, {lo()}{shift}"
        if k == 4:
            return f"{r.choice(['mov', 'mvn'])}{s}{cond} {lo()}, #{r.randrange(256)}"
        if k == 5:
            return f"{r.choice(['tst', 'teq', 'cmp', 'cmn'])}{cond} {lo()}, {lo()}{shift}"
        if k == 6:
            a, b, c, d = r.sample(range(8), 4)
            return r.choice([f"mul{s}{cond} r{a}, r{b}, r{c}", f"mla{s}{cond} r{a}, r{b}, r{c}, r{d}",
                             f"umlal{s}{cond} r{a}, r{b}, r{c}, r{d}", f"smull{s}{cond} r{a}, r{b}, r{c}, r{d}"])
        if k == 7:
            return r.choice([f"qadd{cond} {lo()}, {lo()}, {lo()}", f"qdsub{cond} {lo()}, {lo()}, {lo()}",
                             f"smlabt{cond} {lo()}, {lo()}, {lo()}, {lo()}", f"clz{cond} {lo()}, {lo()}",
                             f"mrs{cond} {lo()}, cpsr", f"msr{cond} cpsr_f, {lo()}"])
        if k == 8:
            return f"{r.choice(['ldr', 'str', 'ldrb', 'strb'])}{cond} {lo()}, [r8, #{r.randrange(64) * 4}]"
        if k == 9:
            regs = ", ".join(f"r{x}" for x in sorted(r.sample(range(8), r.randrange(1, 6))))
            return f"{r.choice(['ldm', 'stm'])}{r.choice(['ia', 'ib', 'da', 'db'])}{cond} r8, {{{regs}}}"
        if k == 10:
            return f"{r.choice(['mov', 'eor'])}{cond} r{r.randrange(10, 13)}, {lo()}, lsr #3"
        return f"add{s}{cond} {lo()}, r{r.randrange(10, 13)}, {lo()}"

    def work_thumb():
        k = r.randrange(6)
        if k == 0:
            return f"{r.choice(['ands', 'eors', 'adcs', 'sbcs', 'orrs', 'bics', 'lsls', 'rors', 'asrs'])} {{0}}, {{0}}, {lo()}".format(lo())
        if k == 1:
            return f"{r.choice(['adds', 'subs'])} {lo()}, {lo()}, {lo()}"
        if k == 2:
            return f"{r.choice(['lsls', 'lsrs', 'asrs'])} {lo()}, {lo()}, #{r.randrange(1, 32)}"
        if k == 3:
            return f"{r.choice(['tst', 'cmp', 'cmn'])} {lo()}, {lo()}"
        if k == 4:
            return f"{r.choice(['movs', 'adds', 'subs', 'cmp'])} {lo()}, #{r.randrange(256)}"
        reg = lo()
        other = r.choice([f"r{x}" for x in range(8) if f"r{x}" != reg])
        return f"mov {other}, r8\n {r.choice(['ldr', 'str', 'ldrh', 'strb'])} {reg}, [{other}, #{r.randrange(8) * 4}]"

    def body(n, thumb, depth=0):
        """Statements; some of them are blocks."""
        for _ in range(r.randrange(2, 9)):
            k = r.randrange(12)
            cond = r.choice(conds) if r.random() < 0.4 else ""
            if k == 0 and depth < 3:  # skip
                end = f"L{next(label)}"
                out.append(f" b{r.choice(conds)} {end}")
                body(n, thumb, depth + 1)
                out.append(f"{end}:")
            elif k == 1 and depth < 3:  # either
                other, end = f"L{next(label)}", f"L{next(label)}"
                out.append(f" b{r.choice(conds)} {other}")
                body(n, thumb, depth + 1)
                out.append(f" b {end}\n{other}:")
                body(n, thumb, depth + 1)
                out.append(f"{end}:")
            elif k == 2 and depth < 1:  # loop
                head = f"L{next(label)}"
                if thumb:
                    out.append(f" push {{r0}}\n movs r0, #{r.randrange(1, 4)}\n mov r9, r0\n pop {{r0}}\n{head}:")
                    body(n, thumb, depth + 1)
                    out.append(f" push {{r0}}\n mov r0, r9\n subs r0, #1\n mov r9, r0\n pop {{r0}}\n bne {head}")
                else:
                    out.append(f" mov r9, #{r.randrange(1, 4)}\n{head}:")
                    body(n, thumb, depth + 1)
                    out.append(f" subs r9, r9, #1\n bne {head}")
            elif k == 3 and n > 0 and depth < 2:  # call
                callee = r.randrange(max(0, n - 12), n)
                if thumb:
                    out.append(f" bl{'' if is_thumb[callee] else 'x'} f{callee}")
                elif r.random() < 0.3:
                    out.append(f" ldr r12, =f{callee}\n blx{cond} r12")
                else:
                    out.append(f" bl{'x' if is_thumb[callee] else cond} f{callee}")
            elif k == 4 and not thumb and depth < 2:  # one of four
                ends = [f"L{next(label)}" for _ in range(5)]
                out.append(f" and r10, {lo()}, #3\n cmp r10, #3\n addls pc, pc, r10, lsl #2\n b {ends[4]}")
                out.extend(f" b {e}" for e in ends[:4])
                for e in ends[:4]:
                    out.append(f"{e}:")
                    out.append(f" {work_arm(cond)}")
                    if r.random() < 0.5:
                        out.append(f" b {ends[4]}")
                out.append(f"{ends[4]}:")
            else:
                out.append(f" {work_thumb() if thumb else work_arm(cond)}")

    is_thumb = [r.random() < 0.4 for _ in range(PROGRAM_FUNCTIONS)]
    for n in range(PROGRAM_FUNCTIONS):
        out.append(f".{'thumb' if is_thumb[n] else 'arm'}\n.balign 4\n.globl f{n}\n"
                   f"{'.thumb_func' if is_thumb[n] else ''}\nf{n}:")
        if is_thumb[n]:
            out.append(" push {r4-r7, lr}\n mov r4, r9\n push {r4}")
            body(n, True)
            out.append(" pop {r4}\n mov r9, r4\n pop {r4-r7, pc}")
        else:
            out.append(" push {r4-r7, r9, r10, r11, lr}")
            body(n, False)
            if r.random() < 0.3:
                out.append(f" popne {{r4-r7, r9, r10, r11, pc}}\n {work_arm('')}")
            if n and r.random() < 0.3:  # ends in a call through a register
                out.append(f" ldr r12, =f{r.randrange(max(0, n - 12), n)}\n pop {{r4-r7, r9, r10, r11, lr}}\n bx r12")
            else:
                out.append(" pop {r4-r7, r9, r10, r11, pc}")
        out.append(" .ltorg")
    return "\n".join(out) + "\n"


def run_source(name: str, count: int, rng: random.Random, recomp: Path) -> tuple[int, list[str]]:
    work = Path(tempfile.mkdtemp(prefix=f"ntr-difftest-{name}-"))
    if name == "program":
        (work / "program.s").write_text(random_program(rng))
        code, sym, thumb = assemble(work / "program.s", work)
        run, others, block = [f"f{n}" for n in range(PROGRAM_FUNCTIONS)], (), None
    else:
        code, sym, thumb = assemble(Path(__file__).resolve().parent / f"{name}.s", work)
        run, others, block = SOURCES[name]
    blob = code + b"\0" * (-len(code) % PAGE)
    entries = [(sym[n], n in thumb) for n in run]
    seeds = [(sym[n], n in thumb) for n in (*run, *others)]
    extra = ("--raw-whole", f"{sym[block[0]]:x}", f"{sym[block[1]] - sym[block[0]]:x}") if block else ()
    recompiled = compile_blob(blob, seeds, recomp, work, extra)
    stop = sym["stop"]
    failures = []
    for i in range(count):
        addr, is_thumb = entries[i % len(entries)]
        regs = [rng.getrandbits(32) for _ in range(13)] + [0x02000000 | (rng.getrandbits(20) & ~7), stop]
        if name == "program":
            regs[8] = 0x03000000 | (rng.getrandbits(20) & ~3)
        flags = [rng.randrange(2) for _ in range(5)]
        expected = run_unicorn(blob, addr, is_thumb, regs, flags, until=stop)
        *got, errs, calls = recompiled.run(addr, [*regs, 0], flags)
        if calls:
            errs.append(f"{calls} calls or jumps to code that was not recompiled")
        errs += [f"r{k} {got[0][k]:08x} != {expected[0][k]:08x}" for k in range(15) if got[0][k] != expected[0][k]]
        if got[1] != expected[1]:
            errs.append(f"flags {got[1]} != {expected[1]}")
        if got[2] != expected[2]:
            errs.append(f"{len(got[2])} writes, expected {len(expected[2])}, or different ones")
        if errs:
            failures.append(f"entry {addr:08x} r0={regs[0]:08x}: " + "; ".join(errs))
    shutil.rmtree(work, ignore_errors=True)
    return count, failures


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--recomp", type=Path, required=True)
    ap.add_argument("--count", type=int, default=300, help="tests per category")
    ap.add_argument("--seed", type=int, default=1)
    ap.add_argument("--only", help="comma-separated categories")
    ap.add_argument("--show", type=int, default=5, help="failures to print per category")
    ap.add_argument("--wasm", action="store_true", help="test the WebAssembly output instead of the C")
    args = ap.parse_args()
    global CODE
    CODE = WasmCode if args.wasm else NativeCode

    rng = random.Random(args.seed)
    cats = args.only.split(",") if args.only else [*CATEGORIES, *SOURCES]
    bad = 0
    for name in [c for c in cats if c in SOURCES]:
        cats.remove(name)
        total, fl = run_source(name, args.count, random.Random(args.seed), args.recomp)
        bad += len(fl)
        print(f"{name:20s} {total - len(fl):5d}/{total} ok")
        for msg in fl[: args.show]:
            print("   ", msg)
    if not cats:
        return 1 if bad else 0
    tests, owner = [], []
    for name in cats:
        for _ in range(args.count):
            tests.append(CATEGORIES[name](rng))
            owner.append(name)

    work = Path(tempfile.mkdtemp(prefix="ntr-difftest-"))
    blob, entries, recompiled = build(tests, args.recomp, work)

    failures: dict[str, list[str]] = {}
    totals: dict[str, int] = {}
    skipped: dict[str, int] = {}
    for (enc, thumb, aligned), (addr, _), cat in zip(tests, entries, owner):
        totals[cat] = totals.get(cat, 0) + 1
        regs = [rng.getrandbits(32) for _ in range(15)]
        if aligned:
            regs = [x & ~7 if rng.random() < 0.8 else 0x02000000 | (x & 0xFF8) for x in regs]
        flags = [rng.randrange(2) for _ in range(5)]
        try:
            u_regs, u_flags, u_writes = run_unicorn(blob, addr, thumb, regs, flags)
            if cat == "arm_ldr_unaligned":
                # Unicorn/QEMU performs a true unaligned load here; ARMv5 (ARM946E-S) rotates the aligned word.
                rn, rd, off = (enc >> 16) & 15, (enc >> 12) & 15, enc & 0xFFF
                ea = (regs[rn] + off if enc & (1 << 23) else regs[rn] - off) & 0xFFFFFFFF
                w, sh = hash_word(ea & ~3), (ea & 3) * 8
                u_regs = list(regs)
                u_regs[rd] = ((w >> sh) | (w << (32 - sh))) & 0xFFFFFFFF
                u_flags, u_writes = flags, []
        except UcError as e:
            if "UC_ERR_MAP" in str(e):  # address range Unicorn cannot map (top of address space): not a recomp issue
                skipped[cat] = skipped.get(cat, 0) + 1
                continue
            failures.setdefault(cat, []).append(f"{enc:08x} unicorn error {e}")
            continue
        o_regs, o_flags, o_writes, errs, calls = recompiled.run(addr, [*regs, 0], flags)
        for i in range(15):
            if i == 14 and calls:
                continue  # instruction changed lr; the trailing bx lr became an ntr_call
            if o_regs[i] != u_regs[i]:
                errs.append(f"r{i} {o_regs[i]:08x} != {u_regs[i]:08x}")
        if o_flags != u_flags:
            errs.append(f"flags {o_flags} != {u_flags}")
        if o_writes != u_writes:
            errs.append(f"writes {[(hex(a), s, hex(v)) for a, s, v in o_writes]} != {[(hex(a), s, hex(v)) for a, s, v in u_writes]}")
        if errs:
            failures.setdefault(cat, []).append(
                f"{'T' if thumb else 'A'} {enc:0{4 if thumb else 8}x} in={[hex(x) for x in regs]} f={flags}: " + "; ".join(errs))

    for cat in cats:
        fl = failures.get(cat, [])
        bad += len(fl)
        sk = skipped.get(cat, 0)
        print(f"{cat:20s} {totals.get(cat, 0) - len(fl) - sk:5d}/{totals.get(cat, 0) - sk} ok" + (f" ({sk} skipped)" if sk else ""))
        for msg in fl[: args.show]:
            print("   ", msg)
    shutil.rmtree(work, ignore_errors=True)
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
