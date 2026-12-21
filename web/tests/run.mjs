// Runs the browser version's engine in Node, without a page, as `dwc-native --headless` runs the native program:
//
//   node web/tests/run.mjs <site folder> <rom> [--input FILE]... [--exit-after-frames N] [--frame-hash FILE]
//                          [--compare FILE] [--rtc YYYY-MM-DDTHH:MM:SS] [--save FILE] [--save-out FILE]
//                          [--picture-at N FILE] [--audio-out FILE] [--code FILE]
//
// --frame-hash writes the same lines as the native program's; --compare checks them against its file instead, and
// stops at the first frame that differs. --code keeps the recompiled game between runs.
import { closeSync, existsSync, openSync, readFileSync, writeFileSync, writeSync } from "node:fs";
import { resolve } from "node:path";
import { pathToFileURL } from "node:url";

const KEYS = { A: 0, B: 1, SELECT: 2, START: 3, RIGHT: 4, LEFT: 5, UP: 6, DOWN: 7, R: 8, L: 9, X: 10, Y: 11 };

function parseScript(path) {
  const events = [];
  for (const raw of readFileSync(path, "utf8").split("\n")) {
    const words = raw.replace(/#.*/, "").trim().split(/\s+/);
    if (words.length < 3) continue;
    const e = { frame: +words[0], hold: +words[1], keys: 0, touch: null };
    if (words[2] === "TOUCH" || words[2] === "DRAG") {
      const [x, y, x1 = x, y1 = y] = words.slice(3).map(Number);
      e.touch = { x, y, x1, y1 };
    } else {
      for (const w of words.slice(2)) {
        if (!(w in KEYS)) throw new Error(`${path}: unknown key ${w}`);
        e.keys |= 1 << KEYS[w];
      }
    }
    events.push(e);
  }
  return events;
}

// As InputScript::at (src/app/input.cpp).
function inputAt(events, frame) {
  let keys = 0, touch = null;
  for (const e of events) {
    if (frame < e.frame || frame >= e.frame + e.hold) continue;
    keys |= e.keys;
    if (e.touch) {
      const { x, y, x1, y1 } = e.touch, t = frame - e.frame, n = Math.max(e.hold - 1, 1);
      touch = { x: x + Math.trunc((x1 - x) * t / n), y: y + Math.trunc((y1 - y) * t / n) };
    }
  }
  return { keys, touch };
}

function wavHeader(frames) {
  const h = Buffer.alloc(44);
  h.write("RIFF", 0), h.writeUInt32LE(36 + frames * 4, 4), h.write("WAVEfmt ", 8), h.writeUInt32LE(16, 16);
  h.writeUInt16LE(1, 20), h.writeUInt16LE(2, 22), h.writeUInt32LE(48000, 24), h.writeUInt32LE(192000, 28);
  h.writeUInt16LE(4, 32), h.writeUInt16LE(16, 34), h.write("data", 36), h.writeUInt32LE(frames * 4, 40);
  return h;
}

const options = { inputs: [], frames: 600, pictures: new Map(), rtc: "2000-01-01T00:00:00" };
const args = process.argv.slice(2), positional = [];
for (let i = 0; i < args.length; i++) {
  const next = () => args[++i];
  switch (args[i]) {
    case "--input": options.inputs.push(next()); break;
    case "--exit-after-frames": options.frames = +next(); break;
    case "--frame-hash": options.hash = next(); break;
    case "--compare": options.compare = next(); break;
    case "--rtc": options.rtc = next(); break;
    case "--save": options.save = next(); break;
    case "--save-out": options.saveOut = next(); break;
    case "--audio-out": options.audioOut = next(); break;
    case "--code": options.code = next(); break;
    case "--picture-at": { const frame = +next(); options.pictures.set(frame, next()); break; }
    default: positional.push(args[i]);
  }
}
const [site, romPath] = positional;
const { Console } = await import(pathToFileURL(resolve(site, "console.mjs")));
const ms = (t) => `${(performance.now() - t).toFixed(0)} ms`;

let t = performance.now();
const game = await Console.create({ print: console.log, printErr: console.error });
const check = game.insertRom(readFileSync(romPath));
if (!check.ok) {
  console.error(`refused: ${check.message}`);
  process.exit(1);
}
console.log(`engine and ROM check: ${ms(t)}`);
t = performance.now();
const kept = options.code && existsSync(options.code);
const code = kept ? readFileSync(options.code) : game.recompile();
if (options.code && !kept) writeFileSync(options.code, code);
console.log(`${kept ? "kept code read" : "recompiled"}: ${ms(t)}, ${code.length} bytes`);
t = performance.now();
await game.loadCode(code);
console.log(`code compiled: ${ms(t)}`);
game.start({ save: options.save ? readFileSync(options.save) : null, clock: new Date(options.rtc), testing: true });

const events = options.inputs.flatMap(parseScript);
const expected = options.compare ? readFileSync(options.compare, "utf8").split("\n") : null;
const hashFile = options.hash ? openSync(options.hash, "w") : null;
const audio = options.audioOut ? [] : null;
const hex = (v) => BigInt.asUintN(64, v).toString(16).padStart(16, "0");
let status = 0, lastKeys = 0, frame = 1, saves = 0, slowest = 0, idle = 0;
t = performance.now();
// `frame`: the next one to finish. More than one may in a call, while a DMA stops the CPU.
while (frame <= options.frames && !status) {
  const { keys, touch } = inputAt(events, frame + 1);
  game.input(keys, keys & ~lastKeys, touch);
  lastKeys = keys;
  const before = performance.now();
  game.runFrame();
  if (frame > 60) slowest = Math.max(slowest, performance.now() - before);
  const first = frame, hashes = game.engine._web_hashes() >> 3;
  frame = game.engine._web_frames() + 1;
  if (frame === first && ++idle > 10) throw new Error("no frame in 10 calls");
  if (frame !== first) idle = 0;
  for (let f = first; f < frame; f++) {
    const at = hashes + 2 * (f - first);
    const line = `${f} ${hex(game.engine.HEAP64[at])} ${hex(game.engine.HEAP64[at + 1])}`;
    if (hashFile) writeSync(hashFile, line + "\n");
    if (expected && line !== expected[f - 1]) {
      console.error(`frame ${f} differs:\n  here   ${line}\n  native ${expected[f - 1]}`);
      status = 1;
      break;
    }
  }
  if (audio) audio.push(Buffer.from(game.audio().slice().buffer));
  for (let f = first; f < frame; f++) {
    if (!options.pictures.has(f)) continue;
    const rgba = game.screens(), rgb = Buffer.alloc((rgba.length / 4) * 3);
    for (let i = 0, o = 0; i < rgba.length; i += 4) for (let c = 0; c < 3; c++) rgb[o++] = rgba[i + c];
    writeFileSync(options.pictures.get(f), Buffer.concat([Buffer.from("P6\n256 384\n255\n"), rgb]));
  }
  const save = game.takeSave();
  if (save) {
    saves++;
    if (options.saveOut) writeFileSync(options.saveOut, save);
  }
}
const seconds = (performance.now() - t) / 1000, done = frame - 1;
if (hashFile) closeSync(hashFile);
if (audio) {
  const samples = Buffer.concat(audio);
  writeFileSync(options.audioOut, Buffer.concat([wavHeader(samples.length / 4), samples]));
}
console.log(`${done} frames in ${seconds.toFixed(1)} s (${(done / seconds).toFixed(0)} frames/s, slowest ${slowest.toFixed(1)} ms), ` +
  `${saves} saves, ${game.engine._web_interpreted()} instructions interpreted, ` +
  `ARM9 ${(100 * game.engine._web_halted() / game.engine._web_cycles()).toFixed(1)}% halted` +
  (expected && !status ? `: every frame as in ${options.compare}` : ""));
process.exit(status);
