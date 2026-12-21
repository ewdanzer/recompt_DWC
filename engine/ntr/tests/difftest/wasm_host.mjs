// ydie: runs what `ntr-recomp --wasm` generated, for difftest.py --wasm. The counterpart of stub.c.
//
//   node wasm_host.mjs <game> <code blob> <base, hex>
//
// One request per line on stdin, {addr, regs, flags}, one answer per line on stdout. Every case runs four times: with
// all memory through the slow imports, with all of it through the page tables, and with some of each, twice; and in
// half of the runs every poll unwinds to the dispatcher, as when another guest thread runs. All must agree.
import { readFileSync } from "node:fs";
import { createInterface } from "node:readline";

const CPU = 0x100, READ_PAGES = 0x400000, WRITE_PAGES = 0x800000, TABLE_BASE = 1;  // main.cpp, test_env
const CPU_CYCLES = CPU + 88, CPU_NEXT_EVENT = CPU + 96;                            // recomp.h, NtrCpu
const FIRST_PAGE = 0xC00000, PAGES = 512;
const UNWIND = 0xFFFFFFFF, TOKENS = 0xC0000000;

const [gamePath, blobPath, baseHex] = process.argv.slice(2);
const code = readFileSync(blobPath);
const codeBase = parseInt(baseHex, 16);

const memory = new WebAssembly.Memory({ initial: (FIRST_PAGE + PAGES * 4096) / 65536 });
const u8 = new Uint8Array(memory.buffer), u32 = new Uint32Array(memory.buffer), view = new DataView(memory.buffer);

// WasmGame::save
function parseGame(bytes) {
  const d = new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength);
  let at = 0;
  const get = () => { at += 4; return d.getUint32(at - 4, true); };
  if (get() !== 0x4757544E) throw new Error("not a WasmGame");
  const functionCount = get();
  get();
  const places = () => Array.from({ length: get() }, () => ({ addr: get(), module: get(), value: get() }));
  const functions = places(), sites = places();
  for (let i = get(); i; i--) {
    get(), get(), get(), get();
    for (let p = get(); p; p--) get(), get();
  }
  const size = get();
  return { functionCount, functions, sites, module: bytes.subarray(at, at + size) };
}

const game = parseGame(readFileSync(gamePath));
const table = new WebAssembly.Table({ initial: TABLE_BASE + game.functionCount, element: "anyfunc" });
const functions = new Map(game.functions.map((f) => [f.addr, f.value]));
const sites = new Map(game.sites.map((s) => [s.addr, s.value]));

function hashWord(a) {
  let h = Math.imul(a, 0x9E3779B1);
  h ^= h >>> 15;
  h = Math.imul(h, 0x85EBCA77);
  h ^= h >>> 13;
  return h >>> 0;
}
const initialByte = (a) =>
  a - codeBase >= 0 && a - codeBase < code.length ? code[a - codeBase] : (hashWord((a & ~3) >>> 0) >>> ((a & 3) * 8)) & 0xFF;

let run;  // state of the run in progress

function hostPage(page) {
  if (run.pages.has(page)) return run.pages.get(page);
  if (run.pages.size === PAGES) throw new Error("too many pages");
  const host = FIRST_PAGE + run.pages.size * 4096;
  for (let i = 0; i < 4096; i++) u8[host + i] = initialByte(((page << 12) | i) >>> 0);
  run.pages.set(page, host);
  return host;
}
const byteAt = (a) => { a >>>= 0; return hostPage(a >>> 12) + (a & 0xFFF); };
function read(a, size) {
  let v = 0;
  for (let i = 0; i < size; i++) v |= u8[byteAt(a + i)] << (8 * i);
  return v;
}
function write(a, v, size) {
  for (let i = 0; i < size; i++) u8[byteAt(a + i)] = v >>> (8 * i);
  run.writes.push([a >>> 0, size, v >>> 0]);
}
class Fault extends Error {}

const imports = [
  /* read32 */ (a) => read(a, 4), (a) => read(a, 2), (a) => read(a, 1),
  /* write32 */ (a, v) => write(a, v, 4), (a, v) => write(a, v, 2), (a, v) => write(a, v, 1),
  /* lookup */ (a) => (functions.has(a >>> 0) ? TABLE_BASE + functions.get(a >>> 0) : 0),
  /* poll */ (where) => {
    if (++run.polls > 100000) throw new Fault("runs for ever");
    view.setUint32(CPU + 60, 0xDEADBEE0, true);
    if (!run.unwind) return 0;
    run.pending = where >>> 0;
    return 1;
  },
  /* halt */ () => { throw new Fault("halt"); },
  /* swi */ () => { throw new Fault("swi"); },
  /* hook */ () => { throw new Fault("hook"); },
  /* get_spsr */ () => { throw new Fault("get_spsr"); },
  /* set_spsr */ () => { throw new Fault("set_spsr"); },
  /* set_cpsr */ () => { throw new Fault("set_cpsr"); },
  /* get_user_reg */ (r) => view.getUint32(CPU + 4 * r, true),
  /* set_user_reg */ (r, v) => view.setUint32(CPU + 4 * r, v, true),
  /* mrc */ () => { throw new Fault("mrc"); },
  /* mcr */ () => { throw new Fault("mcr"); },
  /* fault */ (what, addr, detail) => { throw new Fault(`fault ${what} at ${(addr >>> 0).toString(16)}, ${detail >>> 0}`); },
];
await WebAssembly.instantiate(game.module, { e: { ...imports, m: memory, t: table } });

// The dispatcher: until the code goes on at a place that nothing is known about.
function execute(addr) {
  let index = functions.get(addr), label = 0;
  for (let steps = 0; ; steps++) {
    if (steps > 100000) throw new Fault("runs for ever");
    let next = table.get(TABLE_BASE + index)(label) >>> 0;
    if (next === UNWIND && run.pending) {
      next = run.pending;
      run.pending = 0;
    }
    else if (sites.has(next)) next = sites.get(next);
    else if (functions.has(next)) next = (TOKENS | (functions.get(next) << 15)) >>> 0;
    else return next;
    index = (next >>> 15) & 0x7FFF;
    label = next & 0x7FFF;
  }
}

function runOnce(req, mapped, unwind) {
  run = { pages: new Map(), writes: [], polls: 0, unwind, pending: 0 };
  for (const page of mapped) {
    u32[(READ_PAGES >> 2) + page] = u32[(WRITE_PAGES >> 2) + page] = hostPage(page);
  }
  for (let i = 0; i < 16; i++) view.setUint32(CPU + 4 * i, req.regs[i] ?? 0, true);
  for (let i = 0; i < 5; i++) view.setUint32(CPU + 64 + 4 * i, req.flags[i], true);
  view.setUint32(CPU + 84, 0x1F, true);
  view.setBigInt64(CPU_CYCLES, 0n, true);
  view.setBigInt64(CPU_NEXT_EVENT, -(2n ** 63n), true);
  const out = { error: null };
  try {
    out.next = execute((functions.has(req.addr) ? req.addr : req.addr | 1) >>> 0);
  } catch (e) {
    if (!(e instanceof Fault || e instanceof WebAssembly.RuntimeError)) throw e;
    out.error = e.message;
  }
  for (const page of mapped) u32[(READ_PAGES >> 2) + page] = u32[(WRITE_PAGES >> 2) + page] = 0;
  out.regs = Array.from({ length: 15 }, (_, i) => view.getUint32(CPU + 4 * i, true));
  out.flags = Array.from({ length: 5 }, (_, i) => view.getUint32(CPU + 64 + 4 * i, true));
  out.cycles = Number(view.getBigInt64(CPU_CYCLES, true));
  out.writes = run.writes;
  out.pages = new Map([...run.pages].map(([page, host]) => [page, u8.slice(host, host + 4096)]));
  return out;
}

function runCase(req) {
  const first = runOnce(req, [], false);
  const touched = [...first.pages.keys()];
  const kinds = [["mapped", touched, true], ["even pages", touched.filter((p) => p % 2 === 0), false],
                 ["odd pages", touched.filter((p) => p % 2 === 1), true]];
  for (const [name, mapped, unwind] of kinds) {
    const other = runOnce(req, mapped, unwind);
    const same = ["error", "next", "regs", "flags", "cycles"].filter((k) => JSON.stringify(first[k]) !== JSON.stringify(other[k]));
    for (const [page, bytes] of first.pages) {
      const theirs = other.pages.get(page);
      if (theirs && Buffer.compare(bytes, theirs) !== 0) same.push(`page ${page.toString(16)}`);
    }
    if (same.length && !first.error) first.error = `with ${name}: different ${same.join(", ")}`;
  }
  delete first.pages;
  return first;
}

for await (const line of createInterface({ input: process.stdin })) {
  if (line) process.stdout.write(JSON.stringify(runCase(JSON.parse(line))) + "\n");
}
