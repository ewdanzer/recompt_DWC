// Runs the console away from the page. The page sends {type, ...}:
//   load {rom, save} checks it, gets the game's code and starts the game: "refused" or "started". `save`: instead of
//                    the one that is kept
//   sound {port}     where the sound goes
//   run {frames, keys, pressed, touch, picture}   answered with "ran" {picture, ms}; `picture`: a buffer to use again
// and hears of "saved" {error, save} (`save`: only if it could not be kept) and "failed" {message, browser} on its own.
import { Console, GameError } from "./console.mjs";
import * as storage from "./storage.mjs";

let game = null, sound = null;
const saves = new storage.LatestWriter("save", (error, save) =>
  postMessage(error ? { type: "saved", error: String(error), save } : { type: "saved" }));

async function kept(key) {
  try {
    return await storage.read(key);
  } catch {
    return undefined;
  }
}

async function load({ rom, save }) {
  const step = (name) => postMessage({ type: "loading", step: name });
  step("engine");
  const binary = await (await fetch(new URL("engine.wasm", import.meta.url))).arrayBuffer();
  const digest = new Uint8Array(await crypto.subtle.digest("SHA-256", binary));
  const engine = Array.from(digest, (b) => b.toString(16).padStart(2, "0")).join("");
  const log = { print() {}, printErr: console.warn };
  const newConsole = await Console.create({ wasmBinary: binary, ...log });

  step("rom");
  const check = newConsole.insertRom(new Uint8Array(rom));
  if (!check.ok) return postMessage({ type: "refused", message: check.message });

  // The kept code only fits the engine it was made by (console.mjs).
  step("code");
  const code = await kept("code");
  let ready = false;
  if (code?.engine === engine) {
    try {
      await newConsole.loadCode(code.bytes);
      ready = true;
    } catch (error) {
      console.warn("the kept game code does not load:", error);
    }
  }
  if (!ready) {
    const bytes = newConsole.recompile();
    storage.write("code", { engine, bytes }).catch(() => {});  // it will be made again the next time
    await newConsole.loadCode(bytes);
  }
  newConsole.start({ save: save ?? (await kept("save")) ?? null });
  game = newConsole;
  postMessage({ type: "started" });
}

function run({ frames, keys, pressed, touch, picture }) {
  const start = performance.now();
  for (let i = 0; i < frames; i++) {
    game.input(keys, i ? 0 : pressed, touch);
    game.runFrame();
    const samples = game.audio();
    if (sound && samples.length) {
      const copy = samples.slice();
      sound.postMessage(copy, [copy.buffer]);
    }
    const saved = game.takeSave();
    if (saved) saves.put(saved);
  }
  const screens = game.screens();
  const out = picture ?? new ArrayBuffer(screens.length);
  new Uint8Array(out).set(screens);
  postMessage({ type: "ran", picture: out, ms: performance.now() - start }, [out]);
}

onmessage = async ({ data }) => {
  try {
    if (data.type === "load") await load(data);
    else if (data.type === "sound") sound = data.port;
    else if (data.type === "run" && game) run(data);
  } catch (error) {
    game = null;
    console.error(error);
    postMessage({
      type: "failed",
      message: error instanceof GameError ? error.message : String(error),
      browser: error instanceof WebAssembly.CompileError,  // too old for the engine
    });
  }
};
