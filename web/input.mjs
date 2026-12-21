// Buttons and stylus, from the keyboard, gamepads, the page's own buttons and a mouse or finger on the bottom screen.
export const KEY = { A: 1, B: 2, SELECT: 4, START: 8, RIGHT: 16, LEFT: 32, UP: 64, DOWN: 128, R: 256, L: 512, X: 1024, Y: 2048 };

// The native program's (src/app/input.cpp): by place on the keyboard, whatever its layout.
const KEYBOARD = {
  KeyX: KEY.A, KeyZ: KEY.B, KeyS: KEY.X, KeyA: KEY.Y, KeyQ: KEY.L, KeyW: KEY.R, Enter: KEY.START,
  ShiftRight: KEY.SELECT, Backspace: KEY.SELECT,
  ArrowUp: KEY.UP, ArrowDown: KEY.DOWN, ArrowLeft: KEY.LEFT, ArrowRight: KEY.RIGHT,
};
// "standard" gamepads: the buttons where a DS has them, not by the letters on them.
const GAMEPAD = [KEY.B, KEY.A, KEY.Y, KEY.X, KEY.L, KEY.R, 0, 0, KEY.SELECT, KEY.START, 0, 0, KEY.UP, KEY.DOWN, KEY.LEFT, KEY.RIGHT];
const TAP_FRAMES = 3;  // a tap lasts at least this long: the game looks at the stylus once a frame, and wants it twice

export class Input {
  #keyboard = 0; #pads = new Map(); #pressed = 0; #held = 0;
  #stylus = null; #stylusFrames = 0; #stylusUp = false;

  // `bottom`: the bottom screen's element; `active`: whether the game gets the keyboard now.
  constructor(bottom, active) {
    addEventListener("keydown", (e) => {
      const bit = KEYBOARD[e.code];
      if (!bit || !active() || e.ctrlKey || e.altKey || e.metaKey) return;
      e.preventDefault();
      if (!e.repeat) this.#pressed |= bit;
      this.#keyboard |= bit;
    });
    addEventListener("keyup", (e) => { this.#keyboard &= ~(KEYBOARD[e.code] ?? 0); });
    addEventListener("blur", () => this.release());

    let pointer = null;
    const place = (e) => {
      const box = bottom.getBoundingClientRect();
      const x = Math.floor(((e.clientX - box.left) / box.width) * 256);
      const y = Math.floor(((e.clientY - box.top) / box.height) * 192);
      if (x < 0 || y < 0 || x > 255 || y > 191) return this.#liftStylus();  // as the native program's
      if (!this.#stylus || this.#stylusUp) this.#stylusFrames = 0;
      this.#stylus = { x, y };
      this.#stylusUp = false;
    };
    bottom.addEventListener("pointerdown", (e) => {
      if (pointer !== null || e.button !== 0) return;
      e.preventDefault();
      pointer = e.pointerId;
      bottom.setPointerCapture(pointer);
      place(e);
    });
    bottom.addEventListener("pointermove", (e) => { if (e.pointerId === pointer) place(e); });
    const up = (e) => {
      if (e.pointerId !== pointer) return;
      pointer = null;
      this.#liftStylus();
    };
    bottom.addEventListener("pointerup", up);
    bottom.addEventListener("pointercancel", up);
  }

  #liftStylus() {
    this.#stylusUp = true;
  }

  release() {
    this.#keyboard = 0;
    this.#pads.clear();
    this.#liftStylus();
  }

  // The buttons on the page: a finger slides from one to another, and on the pad between two directions.
  addPad(element) {
    const buttons = [...element.querySelectorAll("[data-keys]")];
    const show = () => {
      const now = [...this.#pads.values()].reduce((all, bits) => all | bits, 0);
      for (const b of buttons) b.classList.toggle("down", bitsOf(b) !== 0 && (bitsOf(b) & ~now) === 0);
    };
    const bitsOf = (button) => button.dataset.keys.split(" ").reduce((all, name) => all | KEY[name], 0);
    const under = (e) => {
      for (const b of buttons) {
        const box = b.getBoundingClientRect(), slack = 6;
        if (e.clientX >= box.left - slack && e.clientX <= box.right + slack && e.clientY >= box.top - slack &&
            e.clientY <= box.bottom + slack) return bitsOf(b);
      }
      return 0;
    };
    const set = (e) => {
      const bits = under(e);
      this.#pressed |= bits & ~(this.#pads.get(e.pointerId) ?? 0);
      this.#pads.set(e.pointerId, bits);
      show();
    };
    element.addEventListener("pointerdown", (e) => {
      if (!under(e)) return;
      e.preventDefault();
      element.setPointerCapture(e.pointerId);
      set(e);
    });
    element.addEventListener("pointermove", (e) => { if (this.#pads.has(e.pointerId)) set(e); });
    for (const type of ["pointerup", "pointercancel"])
      element.addEventListener(type, (e) => { if (this.#pads.delete(e.pointerId)) show(); });
    element.addEventListener("contextmenu", (e) => e.preventDefault());
  }

  #gamepads() {
    let keys = 0;
    for (const pad of navigator.getGamepads?.() ?? []) {
      if (!pad?.connected) continue;
      GAMEPAD.forEach((bit, i) => { if (pad.buttons[i]?.pressed) keys |= bit; });
      const [x = 0, y = 0] = pad.axes;
      if (x > 0.5) keys |= KEY.RIGHT;
      if (x < -0.5) keys |= KEY.LEFT;
      if (y > 0.5) keys |= KEY.DOWN;
      if (y < -0.5) keys |= KEY.UP;
    }
    return keys;
  }

  // What the game gets for its next `frames` frames.
  take(frames) {
    let keys = this.#keyboard | this.#gamepads();
    for (const bits of this.#pads.values()) keys |= bits;
    const pressed = this.#pressed | (keys & ~this.#held);
    this.#held = keys;
    this.#pressed = 0;
    const touch = this.#stylus;
    this.#stylusFrames += frames;
    if (this.#stylusUp && this.#stylusFrames >= TAP_FRAMES) this.#stylus = null;
    return { keys, pressed, touch };
  }
}
