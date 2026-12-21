// How many of the DS's frames to run at each refresh of the display. A DS shows 59.83 a second, a display 60, 120, 144...
// Close to a whole number of refreshes per frame, the game follows the display (0.3 % faster at 60 Hz, which the
// sound's queue takes up): every picture is on for as long as the next. Otherwise it follows the clock.
export const DS_FRAME = 1000 / 59.8261;
const MAX_BEHIND = 4;  // after a hitch, frames to catch up with; the rest of the time is lost

export class Pace {
  #last = null; #intervals = []; #due = 0;

  reset() {
    this.#last = null;
    this.#due = 0;
  }

  // `now`: requestAnimationFrame's time.
  frames(now) {
    if (this.#last === null) {
      this.#last = now;
      return 0;
    }
    const elapsed = now - this.#last;
    this.#last = now;
    if (elapsed > 0 && elapsed < 100) {
      this.#intervals.push(elapsed);
      if (this.#intervals.length > 120) this.#intervals.shift();
    }
    this.#due += this.#step(elapsed);
    const frames = Math.floor(this.#due + 1e-6);
    this.#due -= frames;
    return Math.min(frames, MAX_BEHIND);
  }

  #step(elapsed) {
    if (this.#intervals.length >= 30) {
      // Each refresh is reported a little early or late, and some are missed: the time over all of them, by their number.
      const usual = [...this.#intervals].sort((a, b) => a - b)[this.#intervals.length >> 1];
      let time = 0, refreshes = 0;
      for (const interval of this.#intervals) {
        time += interval;
        refreshes += Math.max(Math.round(interval / usual), 1);
      }
      const refresh = time / refreshes;
      const perFrame = DS_FRAME / refresh, whole = Math.round(perFrame);
      if (whole >= 1 && Math.abs(perFrame / whole - 1) < 0.012) return Math.max(Math.round(elapsed / refresh), 1) / whole;
    }
    return elapsed / DS_FRAME;
  }
}
