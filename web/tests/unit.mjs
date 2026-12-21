// The page's parts that need no browser: node --test web/tests/unit.mjs
import assert from "node:assert/strict";
import test from "node:test";
import { deflateRawSync } from "node:zlib";
import { FileError, readRom, readSave } from "../files.mjs";
import { DS_FRAME, Pace } from "../pace.mjs";
import { SoundQueue } from "../sound.mjs";

// ---- pace ----

function paced(refresh, seconds, jitter = 0, every = 1) {
  const pace = new Pace(), counts = [];
  let seed = 1;
  const noise = () => ((seed = (seed * 48271) % 2147483647) / 2147483647 - 0.5) * 2 * jitter;
  for (let i = 0; i * refresh < seconds * 1000; i++) if (i % every === 0) counts.push(pace.frames(i * refresh + noise()));
  return counts;
}
const sum = (list) => list.reduce((a, b) => a + b, 0);

for (const [hz, per] of [[60, 1], [59.94, 1], [120, 2], [240, 4]])
  test(`${hz} Hz: every picture is on for ${per} refreshes`, () => {
    const counts = paced(1000 / hz, 20, hz > 200 ? 0.5 : 1).slice(120);
    for (let i = 0; i + per <= counts.length; i += per) assert.equal(sum(counts.slice(i, i + per)), 1, `at refresh ${i}`);
  });

for (const hz of [30, 50, 75, 144, 165])
  test(`${hz} Hz: the DS's speed`, () => {
    const frames = sum(paced(1000 / hz, 30, 1));
    assert.ok(Math.abs(frames / 30 / (1000 / DS_FRAME) - 1) < 0.01, `${frames / 30} frames/s`);
  });

test("a display that skips every third refresh does not slow the game", () => {
  const pace = new Pace();
  let frames = 0, i = 0;
  for (; i < 1800; i++) if (i % 3 !== 2) frames += pace.frames((i * 1000) / 60);
  assert.ok(Math.abs(frames / i - 1) < 0.02, `${frames} of ${i}`);
});

test("after a long stop it does not rush", () => {
  const pace = new Pace();
  for (let i = 0; i < 100; i++) pace.frames(i * 16.667);
  assert.ok(pace.frames(100 * 16.667 + 60000) <= 4);
  assert.ok(pace.frames(100 * 16.667 + 60016.7) <= 1);
});

// ---- sound ----

// A minute of a 440 Hz tone, made in frames by a clock `skew` off the card's, played in blocks of 128 at `rate`.
function played(rate, skew, late = () => 0) {
  const queue = new SoundQueue(rate), out = [], perFrame = 48000 / 59.8261, seconds = 60;
  let made = 0, frame = 0, longest = 0;
  for (let t = 0; t < seconds; t += 128 / rate) {
    while ((frame + late(frame)) / 59.8261 / (1 + skew) <= t) {
      const n = Math.floor((frame + 1) * perFrame) - Math.floor(frame * perFrame), samples = new Int16Array(n * 2);
      for (let i = 0; i < n; i++, made++) samples[2 * i] = samples[2 * i + 1] = 16000 * Math.sin((2 * Math.PI * 440 * made) / 48000);
      queue.push(samples);
      frame++;
    }
    const left = new Float32Array(128), right = new Float32Array(128);
    queue.pull(left, right);
    out.push(left);
    if (t > 5) longest = Math.max(longest, queue.queued);
  }
  return { queue, out, longest };
}

for (const [rate, skew] of [[48000, 0], [44100, 0], [48000, 0.003], [48000, -0.003], [96000, 0.001]])
  test(`sound at ${rate} Hz, clocks ${skew * 100} % apart: no gaps, no growing delay`, () => {
    const { queue, longest } = played(rate, skew);
    assert.equal(queue.gaps, 0);
    assert.ok(longest < 0.075, `${longest} s waiting`);
  });

test("the tone comes out whole", () => {
  const { out } = played(44100, 0.003);
  const samples = out.slice(5000).flatMap((block) => [...block]);
  let steepest = 0, crossings = 0;
  for (let i = 1; i < samples.length; i++) {
    steepest = Math.max(steepest, Math.abs(samples[i] - samples[i - 1]));
    if (samples[i - 1] < 0 && samples[i] >= 0) crossings++;
  }
  // The steepest a 440 Hz tone gets between two samples; a click would be far above it.
  assert.ok(steepest < 0.489 * 2 * Math.PI * 440 / 44100 * 1.05, `steepest step ${steepest}`);
  const pitch = (crossings * 44100) / samples.length;
  assert.ok(Math.abs(pitch / 440 - 1) < 0.006, `${pitch} Hz`);
});

test("frames that come 15 ms late now and then leave no gap", () => {
  assert.equal(played(48000, 0, (frame) => (frame % 97 === 0 ? 0.9 : 0)).queue.gaps, 0);
});

// ---- files ----

function zip(entries) {
  const parts = [], central = [];
  let at = 0;
  for (const { name, data, method = 8, flags = 0 } of entries) {
    const body = method === 8 ? deflateRawSync(data) : data, n = Buffer.from(name);
    const local = Buffer.alloc(30), entry = Buffer.alloc(46);
    local.writeUInt32LE(0x04034B50, 0), local.writeUInt16LE(n.length, 26);
    entry.writeUInt32LE(0x02014B50, 0), entry.writeUInt16LE(flags, 8), entry.writeUInt16LE(method, 10);
    entry.writeUInt32LE(body.length, 20), entry.writeUInt32LE(data.length, 24), entry.writeUInt16LE(n.length, 28);
    entry.writeUInt32LE(at, 42);
    parts.push(local, n, body);
    central.push(entry, n);
    at += 30 + n.length + body.length;
  }
  const directory = Buffer.concat(central), end = Buffer.alloc(22);
  end.writeUInt32LE(0x06054B50, 0), end.writeUInt16LE(entries.length, 10);
  end.writeUInt32LE(directory.length, 12), end.writeUInt32LE(at, 16);
  return Buffer.concat([...parts, directory, end]);
}
const file = (bytes) => new Blob([bytes]);
const refused = (code) => (error) => error instanceof FileError && error.code === code;
const rom = Buffer.from(Array.from({ length: 5000 }, (_, i) => (i * 7) & 0xFF));

test("a ROM as it is, and from a .zip, packed or not", async () => {
  assert.deepEqual(Buffer.from(await readRom(file(rom))), rom);
  for (const method of [0, 8]) {
    const archive = zip([{ name: "a/readme.txt", data: Buffer.from("x") }, { name: "a/Game (USA).NDS", data: rom, method }]);
    assert.deepEqual(Buffer.from(await readRom(file(archive))), rom);
  }
});

test("files that are none", async () => {
  await assert.rejects(readRom(file(Buffer.alloc(0))), refused("notRom"));
  await assert.rejects(readRom(file(Buffer.from("7z\xBC\xAF\x27\x1C" + "x".repeat(600), "latin1"))), refused("otherArchive"));
  await assert.rejects(readRom(file(zip([{ name: "x.txt", data: rom }]))), refused("noRomInZip"));
  await assert.rejects(readRom(file(zip([{ name: "x.nds", data: rom, flags: 1 }]))), refused("badZip"));
  const cut = zip([{ name: "x.nds", data: rom }]);
  await assert.rejects(readRom(file(cut.subarray(0, cut.length - 40))), refused("badZip"));
});

test("saves", () => {
  const save = Buffer.alloc(8192, 0xFF);
  save.write("DIGICHMP", 0, "latin1");
  assert.deepEqual(Buffer.from(readSave(new Uint8Array(save))), save);
  const footer = Buffer.alloc(122);
  footer.write("|-DESMUME SAVE-|", 106, "latin1");
  assert.deepEqual(Buffer.from(readSave(new Uint8Array(Buffer.concat([save, footer])))), save);
  assert.equal(readSave(new Uint8Array(8192)), null);
  assert.equal(readSave(new Uint8Array(3)), null);
});
