// The page: choosing the ROM, the two screens, the menu. The console itself runs in worker.mjs.
import { readRom, readSave, FileError } from "./files.mjs";
import { Input } from "./input.mjs";
import { Pace, DS_FRAME } from "./pace.mjs";
import * as storage from "./storage.mjs";
import { fillPage, text } from "./text.mjs";

const $ = (id) => document.getElementById(id);
const WIDTH = 256, HEIGHT = 192;
const GAP = 8;  // between the screens, as in style.css

// ---- settings ----

const settings = { volume: 80, layout: "auto", buttons: matchMedia("(pointer: coarse)").matches };
try {
  Object.assign(settings, JSON.parse(localStorage.getItem("settings")));
} catch { /* none kept, or not allowed */ }
function keepSettings() {
  try {
    localStorage.setItem("settings", JSON.stringify(settings));
  } catch { /* they last for this visit */ }
}

// ---- messages ----

let toastTimer = 0;
function toast(message, seconds = 3) {
  $("toast").textContent = message;
  $("toast").hidden = false;
  clearTimeout(toastTimer);
  toastTimer = setTimeout(() => { $("toast").hidden = true; }, seconds * 1000);
}

function problem(message, detail = "") {
  $("progress").hidden = true;
  $("problem").hidden = false;
  $("problem").children[0].textContent = message;
  $("problem").children[1].textContent = detail;
}

// ---- the screens ----

const play = $("play"), canvases = [$("top"), $("bottom")];
const contexts = canvases.map((c) => c.getContext("2d", { alpha: false }));
const sources = canvases.map(() => {
  const c = document.createElement("canvas");
  c.width = WIDTH, c.height = HEIGHT;
  return c.getContext("2d", { alpha: false });
});

function arrange() {
  if (play.hidden) return;
  const style = getComputedStyle(play);
  const W = play.clientWidth - parseFloat(style.paddingLeft) - parseFloat(style.paddingRight);
  const H = play.clientHeight - parseFloat(style.paddingTop) - parseFloat(style.paddingBottom);
  const pad = settings.buttons;
  play.classList.toggle("with-pad", pad);
  play.classList.toggle("upright", H > W);
  // Room for the buttons: below the screens on a phone held upright, at both sides otherwise.
  const upright = H > W;
  const w = pad && !upright ? W - 2 * 160 : W, h = pad && upright ? H - 262 : H;
  // The width of a screen, with so many next to and above each other.
  const fits = (across, down) => Math.min((w - (across > 1 ? GAP : 0)) / across, ((h - (down > 1 ? GAP : 0)) * 4) / 3 / down);
  let arrangement = settings.layout, sizes;
  if (arrangement === "auto") arrangement = fits(1, 2) >= fits(2, 1) ? "stacked" : "side";
  if (arrangement === "bottom") {
    // The bottom screen as large as leaves the top one a third of its size.
    const s = upright ? fits(1, 4 / 3) : fits(4 / 3, 1);
    sizes = [s / 3, s];
  } else {
    const s = arrangement === "stacked" ? fits(1, 2) : fits(2, 1);
    sizes = [s, s];
  }
  play.dataset.arrange = arrangement === "side" || (arrangement === "bottom" && !upright) ? "side" : "stacked";
  $("screens").style.marginBottom = pad && upright ? "252px" : "0";
  canvases.forEach((canvas, i) => {
    const width = Math.max(Math.floor(sizes[i]), 64);
    canvas.style.width = `${width}px`;
    canvas.style.height = `${(width * 3) / 4}px`;
    // Drawn at the next whole multiple of the DS's pixels and shrunk by the browser: all pixels look the same size.
    const multiple = Math.min(Math.max(Math.ceil((width * devicePixelRatio) / WIDTH - 0.01), 1), 8);
    if (canvas.width !== WIDTH * multiple) {
      canvas.width = WIDTH * multiple;
      canvas.height = HEIGHT * multiple;
    }
  });
  draw();
}

function show(picture) {
  sources.forEach((source, i) => {
    const size = WIDTH * HEIGHT * 4;
    source.putImageData(new ImageData(new Uint8ClampedArray(picture, i * size, size), WIDTH, HEIGHT), 0, 0);
  });
  draw();
}

function draw() {
  contexts.forEach((context, i) => {
    context.imageSmoothingEnabled = false;
    context.drawImage(sources[i].canvas, 0, 0, canvases[i].width, canvases[i].height);
  });
}

// ---- sound ----

let audio = null, volume = null;
async function openSound(worker) {
  if (!audio) {
    const Context = globalThis.AudioContext;
    if (!Context) return;
    audio = new Context({ sampleRate: 48000, latencyHint: "interactive" });
    volume = audio.createGain();
    volume.connect(audio.destination);
    setVolume();
    await audio.audioWorklet.addModule("sound.mjs");
  }
  volume.queue?.disconnect();
  const node = new AudioWorkletNode(audio, "dwc-sound", { numberOfInputs: 0, outputChannelCount: [2] });
  node.connect(volume);
  volume.queue = node;
  const { port1, port2 } = new MessageChannel();
  node.port.postMessage(port1, [port1]);
  worker.postMessage({ type: "sound", port: port2 }, [port2]);
}
function setVolume() {
  if (volume) volume.gain.value = (settings.volume / 100) ** 2;  // closer to what is heard
}
// Browsers keep sound off until the player does something, and iOS turns it off again after a call.
async function wakeSound() {
  if (audio && audio.state !== "running" && !paused()) await audio.resume().catch(() => {});
}
for (const type of ["pointerup", "keydown", "touchend"]) addEventListener(type, wakeSound, { capture: true, passive: true });

// ---- playing ----

let session = null;  // {rom, worker, asked, ...} while there is a game
let unkept = null;   // the save, if the browser does not keep it
const paused = () => !session?.running || document.hidden || $("menu").open || $("stopped").open;
const input = new Input($("bottom"), () => !paused());
input.addPad($("pad"));
const pace = new Pace();

// Runs the ROM: from the start, with the save that is kept.
function start(rom) {
  session?.worker.terminate();
  const worker = new Worker(new URL("worker.mjs", import.meta.url), { type: "module" });
  session = { rom, worker, running: false, asked: 0, spare: [], times: [] };
  const mine = session;
  const steps = { engine: text.loadingEngine, rom: text.loadingRom, code: text.loadingCode };
  $("problem").hidden = true;
  $("progress").hidden = false;
  $("progress").textContent = text.loading;
  worker.onerror = (e) => {  // the worker itself did not load
    e.preventDefault();
    stop();
    problem(e.message ? text.oldBrowser : text.network, e.message ?? "");
  };
  worker.onmessage = ({ data }) => {
    if (session !== mine) return;
    switch (data.type) {
    case "loading":
      $("progress").textContent = steps[data.step];
      break;
    case "refused":
      stop();
      storage.remove("rom").catch(() => {});
      showStart();
      problem(text.refused, data.message);
      break;
    case "started":
      openSound(worker).catch((e) => console.warn("no sound:", e));
      begin();
      break;
    case "ran":
      session.asked = 0;
      session.times.push(data.ms);
      if (session.times.length > 60) session.times.shift();
      show(data.picture);
      session.spare.push(data.picture);
      break;
    case "saved":
      unkept = data.save ?? null;
      if (data.error) toast(text.saveFailed, 10);
      else if (session.saveNoted !== true) {
        session.saveNoted = true;  // once per save, which is dozens of writes
        toast(text.saved);
        setTimeout(() => { mine.saveNoted = false; }, 4000);
      }
      break;
    case "failed":
      if (!session.running) {
        stop();
        problem(data.browser ? text.oldBrowser : /fetch|network|load failed/i.test(data.message) ? text.network : text.failed, data.message);
        break;
      }
      session.running = false;
      $("menu").close();
      $("stopped-why").textContent = data.message;
      $("stopped").showModal();
      break;
    }
  };
  const bytes = rom.slice();  // the console takes it; ours is for a restart
  worker.postMessage({ type: "load", rom: bytes.buffer, save: unkept }, [bytes.buffer]);
}

function begin() {
  $("home").hidden = true;
  $("progress").hidden = true;
  play.hidden = false;
  session.running = true;
  pace.reset();
  arrange();
  keepAwake();
  navigator.storage?.persist?.().catch(() => {});
  setTimeout(() => { if (audio && audio.state !== "running" && !paused()) toast(text.tapForSound, 5); }, 1500);
}

function stop() {
  session?.worker.terminate();
  session = null;
  releaseTab();
  play.hidden = true;
  $("home").hidden = false;
  $("progress").hidden = true;
  audio?.suspend();
}

let wasPaused = true;
function refresh(now) {
  requestAnimationFrame(refresh);
  const pausedNow = paused();
  if (pausedNow !== wasPaused) {
    wasPaused = pausedNow;
    input.release();
    pace.reset();
    if (pausedNow) audio?.suspend();
    else wakeSound();
  }
  if (pausedNow) return;
  const frames = pace.frames(now);
  countSpeed(now, session.asked ? 0 : frames);
  if (!frames || session.asked) return;  // still at the last ones: this machine is too slow, and the game slows down
  session.asked = frames;
  const picture = session.spare.pop();
  session.worker.postMessage({ type: "run", frames, picture, ...input.take(frames) }, picture ? [picture] : []);
}
requestAnimationFrame(refresh);

let speedFrom = 0, speedFrames = 0;
function countSpeed(now, frames) {
  speedFrames += frames;
  if (now - speedFrom < 2000) return;
  if (now - speedFrom < 3000) {
    const ms = session.times.reduce((a, b) => a + b, 0) / Math.max(session.times.length, 1);
    $("speed").textContent = `${Math.round((100 * speedFrames * DS_FRAME) / (now - speedFrom))} % (${ms.toFixed(1)} ms)`;
  }
  speedFrom = now;
  speedFrames = 0;
}

let wakeLock = null;
async function keepAwake() {
  try {
    wakeLock = await navigator.wakeLock?.request("screen");
  } catch { /* the screen may turn off: the game pauses */ }
}
document.addEventListener("visibilitychange", () => { if (!document.hidden && session?.running) keepAwake(); });

// ---- one tab at a time: two would write over each other's save ----

let releaseTab = () => {};
async function takeTab() {
  if (!navigator.locks) return true;
  releaseTab();
  return new Promise((resolve) => {
    navigator.locks.request("dwc", { ifAvailable: true }, (lock) => {
      resolve(Boolean(lock));
      return lock && new Promise((release) => { releaseTab = release; });
    });
  });
}

// ---- before the game ----

let opening = false;
async function open(getRom) {
  if (opening || session) return;
  opening = true;
  $("problem").hidden = true;
  $("progress").hidden = false;
  $("progress").textContent = text.loading;
  try {
    if (!(await takeTab())) return problem(text.otherTab);
    const rom = await getRom();
    start(rom);
  } catch (error) {
    releaseTab();
    problem(error instanceof FileError ? text[error.code] : text.unreadable, error instanceof FileError ? "" : String(error));
  } finally {
    opening = false;
  }
}

function openFile(file) {
  if (!file) return;
  open(async () => {
    const rom = await readRom(file);
    try {
      await storage.write("rom", new Blob([rom]));
    } catch {
      toast(text.notKept, 10);
    }
    return rom;
  });
}

async function showStart() {
  const rom = await storage.read("rom").catch(() => null);
  $("kept").hidden = !rom;
  $("choose").hidden = Boolean(rom);
}

$("pick").onclick = $("other").onclick = () => $("rom-file").click();
$("rom-file").onchange = (e) => {
  openFile(e.target.files[0]);
  e.target.value = "";
};
$("continue").onclick = () => open(async () => new Uint8Array(await (await storage.read("rom")).arrayBuffer()));
addEventListener("dragover", (e) => {
  e.preventDefault();
  $("start").classList.add("over");
});
addEventListener("dragleave", (e) => { if (!e.relatedTarget) $("start").classList.remove("over"); });
addEventListener("drop", (e) => {
  e.preventDefault();
  $("start").classList.remove("over");
  if (!session) openFile(e.dataTransfer.files[0]);
});

// ---- the menu ----

function openMenu() {
  if (!session?.running || $("menu").open) return;
  $("menu-note").textContent = "";
  $("volume").value = settings.volume;
  $("layout").value = settings.layout;
  $("buttons").checked = settings.buttons;
  $("menu").showModal();
}
$("open-menu").onclick = openMenu;
addEventListener("keydown", (e) => {
  if (e.code !== "Escape" || $("menu").open || !session?.running) return;
  e.preventDefault();
  openMenu();
});
$("resume").onclick = () => $("menu").close();
$("menu").addEventListener("click", (e) => { if (e.target === $("menu")) $("menu").close(); });  // outside of it

$("volume").oninput = (e) => {
  settings.volume = Number(e.target.value);
  setVolume();
  keepSettings();
};
$("layout").onchange = (e) => {
  settings.layout = e.target.value;
  keepSettings();
  arrange();
};
$("buttons").onchange = (e) => {
  settings.buttons = e.target.checked;
  keepSettings();
  arrange();
};
$("fullscreen").hidden = !document.fullscreenEnabled;
$("fullscreen").onclick = () => {
  if (document.fullscreenElement) document.exitFullscreen();
  else document.documentElement.requestFullscreen().catch(() => {});
  $("menu").close();
};
$("export").onclick = async () => {
  const save = unkept ?? (await storage.read("save").catch(() => null));
  if (!save) return void ($("menu-note").textContent = text.noSave);
  const link = document.createElement("a");
  link.href = URL.createObjectURL(new Blob([save], { type: "application/octet-stream" }));
  link.download = "Digimon World Championship.sav";
  link.click();
  setTimeout(() => URL.revokeObjectURL(link.href), 60000);
};
$("import").onclick = () => $("save-file").click();
$("save-file").onchange = async (e) => {
  const file = e.target.files[0];
  if (!file) return;
  const save = file.size < 2 << 20 ? readSave(new Uint8Array(await file.arrayBuffer())) : null;
  e.target.value = "";
  if (!save) return void ($("menu-note").textContent = text.badSave);
  if (!confirm(text.confirmImport)) return;
  session.worker.terminate();  // nothing may write the old save after this
  try {
    await storage.write("save", save);
    unkept = null;
  } catch {
    unkept = save;
    toast(text.saveFailed, 10);
  }
  restart();
};
function restart() {
  $("menu").close();
  $("stopped").close();
  start(session.rom);
}
$("restart").onclick = () => { if (confirm(text.confirmRestart)) restart(); };
$("again").onclick = restart;
$("leave").onclick = () => {
  if (!confirm(text.confirmLeave)) return;
  $("menu").close();
  stop();
  showStart();
};
$("forget").onclick = async () => {
  if (!confirm(text.confirmForget)) return;
  await storage.remove("rom").catch(() => {});
  $("menu").close();
  stop();
  showStart();
};
$("stopped").addEventListener("cancel", (e) => e.preventDefault());

addEventListener("resize", arrange);
screen.orientation?.addEventListener?.("change", arrange);
fillPage();
showStart();
