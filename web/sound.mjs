// The sound's queue, in the browser's audio thread. The card plays on a clock of its own, never exactly the game's, so
// the queue keeps a reserve and plays a hair faster or slower to hold it (as SoundQueue in src/app/audio.cpp does).
const RATE = 48000;       // of the game's sound
const LATE = 0.03;        // seconds in reserve: frames come late, more so than in a native program
const MAX_DELAY = 0.15;   // further ahead than this over the reserve, sound is skipped
const MAX_CORRECTION = 0.02;

export class SoundQueue {
  #samples = new Int16Array(RATE * 2);  // a second, stereo, as a ring
  #size = RATE;
  #read = 0; #written = 0;  // in samples since the start; `#read` has a fraction
  #reserve = LATE;
  #playing = false;
  #step;
  gaps = 0;

  constructor(outputRate) {
    this.#step = RATE / outputRate;
  }

  get queued() {
    return (this.#written - this.#read) / RATE;
  }

  push(samples) {
    if (this.queued > LATE + MAX_DELAY) return;
    for (let i = 0; i < samples.length; i += 2) {
      const at = (this.#written++ % this.#size) * 2;
      this.#samples[at] = samples[i];
      this.#samples[at + 1] = samples[i + 1];
    }
  }

  // Fills two channels of floats.
  pull(left, right) {
    const need = left.length * this.#step * (1 + MAX_CORRECTION) + 4;
    if (!this.#playing) {
      if (this.queued < LATE) return;  // silence, until there is a reserve
      this.#playing = true;
      this.#reserve = this.queued;
    } else if (this.#written - this.#read < need) {
      this.#playing = false;  // one gap to fill the reserve again, not many
      this.gaps++;
      return;
    }
    this.#reserve += (this.queued - this.#reserve) * 0.01;
    const off = Math.min(Math.max((this.#reserve - LATE) / LATE, -1), 1);
    const step = this.#step * (1 + off * MAX_CORRECTION);
    const s = this.#samples, size = this.#size;
    for (let i = 0; i < left.length; i++) {
      // Between two samples: a cubic through the four around the place (Catmull-Rom).
      const whole = Math.floor(this.#read), t = this.#read - whole;
      const a = ((whole + size - 1) % size) * 2, b = (whole % size) * 2;
      const c = ((whole + 1) % size) * 2, d = ((whole + 2) % size) * 2;
      for (let ch = 0; ch < 2; ch++) {
        const p0 = s[a + ch], p1 = s[b + ch], p2 = s[c + ch], p3 = s[d + ch];
        const v = p1 + 0.5 * t * (p2 - p0 + t * (2 * p0 - 5 * p1 + 4 * p2 - p3 + t * (3 * (p1 - p2) + p3 - p0)));
        (ch ? right : left)[i] = v / 32768;
      }
      this.#read += step;
    }
  }
}

if (typeof registerProcessor === "function") {
  registerProcessor("dwc-sound", class extends AudioWorkletProcessor {
    #queue = new SoundQueue(sampleRate);
    constructor() {
      super();
      this.port.onmessage = ({ data }) => {  // the worker's end of the line, so that sound does not pass by the page
        data.onmessage = ({ data }) => this.#queue.push(data);
      };
    }
    process(inputs, [[left, right = left]]) {
      this.#queue.pull(left, right);
      return true;
    }
  });
}
