// The console: the engine (engine.wasm) and the game's code, which it recompiles from the player's ROM. No page in here:
// worker.mjs runs it for the page, tests/run.mjs in Node.
import createEngine from "./engine.mjs";

export const SCREEN_WIDTH = 256, SCREEN_HEIGHT = 192;
const IMPORTS = 19;  // NTR_WASM_IMPORTS

export class GameError extends Error {}

export class Console {
  static async create(options = {}) {
    return new Console(await createEngine(options));
  }

  constructor(engine) {
    this.engine = engine;
    this.tableBase = 0;  // of the game's functions, once loaded
  }

  message() {
    return this.engine.UTF8ToString(this.engine._web_message());
  }

  #copyIn(pointer, bytes) {
    this.engine.HEAPU8.set(bytes, pointer);
  }

  #copyOut(pointer, size) {
    return this.engine.HEAPU8.slice(pointer, pointer + size);
  }

  // Puts the ROM in the engine: {ok, exact, message}. It stays there until start().
  insertRom(bytes) {
    this.#copyIn(this.engine._web_rom_buffer(bytes.length), bytes);
    const result = this.engine._web_check_rom();
    return { ok: result > 0, exact: result === 1, message: this.message() };
  }

  // The game's code from the ROM that is in, as bytes that can be kept: for this same engine, they do for loadCode()
  // on another visit.
  recompile() {
    if (this.engine._web_recompile(this.engine.wasmTable.length) !== 1) throw new GameError(this.message());
    return this.#copyOut(this.engine._web_blob(), this.engine._web_blob_size());
  }

  async loadCode(code) {
    const e = this.engine;
    if (this.tableBase) return;
    this.#copyIn(e._web_blob_buffer(code.length), code);
    const tableBase = e.wasmTable.length;
    if (e._web_load_code(tableBase) !== 1) throw new GameError(this.message());
    const module = await WebAssembly.compile(this.#copyOut(e._web_module(), e._web_module_size()));
    const functions = e._web_function_count();
    e._web_forget_module();
    const imports = { m: e.wasmMemory, t: e.wasmTable };
    for (let i = 0; i < IMPORTS; i++) imports[i] = e.wasmTable.get(e._web_import(i));
    e.wasmTable.grow(functions);
    await WebAssembly.instantiate(module, { e: imports });
    this.tableBase = tableBase;
  }

  // Takes the ROM. `clock`: a Date, whose local time the console's clock starts at. `testing`: see web_start.
  start({ save = null, clock = new Date(), testing = false } = {}) {
    if (save) this.#copyIn(this.engine._web_save_buffer(save.length), save);
    const year = Math.min(Math.max(clock.getFullYear(), 2000), 2099);
    this.testing = testing;
    this.savesSeen = 0;
    if (this.engine._web_start(year, clock.getMonth() + 1, clock.getDate(), clock.getHours(), clock.getMinutes(),
                               clock.getSeconds(), testing ? 1 : 0) !== 1)
      throw new GameError(this.message());
  }

  stop() {
    this.engine._web_stop();
  }

  // Buttons: bits as in ntr::Key. `touch`: {x, y} on the bottom screen, or null.
  input(keys, pressed, touch) {
    this.engine._web_input(keys, pressed, touch ? touch.x : -1, touch ? touch.y : 0);
  }

  runFrame() {
    if (this.engine._web_run_frame(this.testing ? 0 : 1) !== 1) throw new GameError(this.message());
  }

  // Both screens, RGBA, the top one first. In the engine's memory: only until the next call.
  screens() {
    const p = this.engine._web_screens();
    return this.engine.HEAPU8.subarray(p, p + SCREEN_WIDTH * SCREEN_HEIGHT * 2 * 4);
  }

  // The last frame's sound, 48 kHz stereo, likewise.
  audio() {
    const p = this.engine._web_audio() >> 1;
    return this.engine.HEAP16.subarray(p, p + this.engine._web_audio_frames() * 2);
  }

  // What the game has saved since the last call, or null.
  takeSave() {
    const saves = this.engine._web_saves();
    if (saves === this.savesSeen) return null;
    this.savesSeen = saves;
    return this.#copyOut(this.engine._web_save(), this.engine._web_save_size());
  }
}
