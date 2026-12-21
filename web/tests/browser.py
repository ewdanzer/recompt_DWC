#!/usr/bin/env python3
"""Plays the browser version in real browsers, with Playwright: the way in, the picture, sound, buttons, stylus, the save
across visits, and what must be refused.

    python3 -I web/tests/browser.py <site folder> <rom> --save FILE.sav [--browser chromium|firefox|webkit]... [--shots DIR]

--save: a save of the game (web/tests/run.mjs --save-out makes one).
"""
import argparse
import functools
import http.server
import io
import pathlib
import sys
import threading
import time
import zipfile

from playwright.sync_api import sync_playwright

# In the page, before its own scripts: counts what the game draws, and keeps the sound's graph within reach.
PROBE = """
  window.probe = { pictures: 0, inputs: [] };
  const post = Worker.prototype.postMessage;
  Worker.prototype.postMessage = function (m, ...a) {
    if (m.type === "run") for (let i = 0; i < m.frames; i++) probe.inputs.push([m.keys, m.touch && [m.touch.x, m.touch.y]]);
    return post.call(this, m, ...a); };
  const put = CanvasRenderingContext2D.prototype.putImageData;
  CanvasRenderingContext2D.prototype.putImageData = function (...a) { probe.pictures++; return put.apply(this, a); };
  const Audio = window.AudioContext;
  if (Audio) window.AudioContext = class extends Audio { constructor(...a) { super(...a); probe.audio = this;
    probe.meter = this.createAnalyser(); } };
  const connect = AudioNode.prototype.connect;
  AudioNode.prototype.connect = function (to, ...a) {
    if (this instanceof GainNode && probe.meter && to === this.context.destination) connect.call(this, probe.meter);
    return connect.call(this, to, ...a); };
"""


class Quiet(http.server.SimpleHTTPRequestHandler):
    extensions_map = {**http.server.SimpleHTTPRequestHandler.extensions_map, ".mjs": "text/javascript"}

    def log_message(self, *args):
        pass


class Checks:
    def __init__(self, browser):
        self.browser, self.failed = browser, 0

    def __call__(self, what, ok, found=""):
        self.failed += not ok
        print(f"  {'ok  ' if ok else 'FAIL'} {what}{f' ({found})' if found != '' else ''}", flush=True)


def wait_for(page, condition, timeout, arg=None):
    """page.wait_for_function, which the page's Content-Security-Policy does not let through."""
    end = time.monotonic() + timeout
    while not page.evaluate(f"(arg) => Boolean({condition})", arg):
        if time.monotonic() > end:
            raise TimeoutError(condition)
        time.sleep(0.03)


def shot(page, args, name):
    if args.shots:
        page.screenshot(path=str(pathlib.Path(args.shots) / f"{name}.png"))


def pictures(page):
    return page.evaluate("probe.pictures") / 2


def screen_hash(page, canvas):
    return page.evaluate("""(id) => { const c = document.getElementById(id);
      const d = c.getContext('2d').getImageData(0, 0, c.width, c.height).data;
      let h = 0; for (let i = 0; i < d.length; i += 16) h = (h * 31 + d[i] + d[i + 1] * 7 + d[i + 2] * 13) >>> 0; return h; }""", canvas)


def wait_playing(page):
    wait_for(page, "!document.getElementById('play').hidden || !document.getElementById('problem').hidden", 60)
    if page.is_visible("#problem"):
        raise RuntimeError(page.inner_text("#problem"))
    wait_for(page, "probe.pictures > 10", 30)


def rate(page, seconds=4):
    a, t = pictures(page), time.monotonic()
    time.sleep(seconds)
    return (pictures(page) - a) / (time.monotonic() - t)


def play_through(browser, name, url, rom, save, args):
    check = Checks(name)
    context = browser.new_context(viewport={"width": 1280, "height": 800}, locale="pt-BR")
    context.add_init_script(PROBE)
    page = context.new_page()
    errors, requests = [], []
    page.on("console", lambda m: m.type == "error" and errors.append(m.text))
    page.on("pageerror", lambda e: errors.append(str(e)))
    page.on("request", lambda r: requests.append((r.method, r.url, r.post_data_buffer)))
    page.goto(url)
    page.wait_for_selector("#choose", state="visible")
    shot(page, args, f"{name}-home")
    check("the page is in the reader's language", page.inner_text("#pick") == "Escolher a ROM", page.inner_text("#pick"))

    # What is not the game.
    data = rom.read_bytes()
    changed = bytearray(data)
    changed[0x5000] ^= 1  # the ARM9 program
    other_game = bytearray(data[:0x400000])
    other_game[0x0C:0x10] = b"ABCD"
    archive = io.BytesIO()
    with zipfile.ZipFile(archive, "w") as z:
        z.writestr("readme.txt", "nothing")
    for what, body, file in (("a file that is no ROM", b"hello" * 1000, "x.nds"), ("an empty file", b"", "x.nds"),
                             ("a changed ROM", bytes(changed), "x.nds"), ("a cut-off ROM", data[:0x200000], "x.nds"),
                             ("another game", bytes(other_game), "x.nds"),
                             ("a .zip without a ROM", archive.getvalue(), "x.zip")):
        path = pathlib.Path(args.work) / file
        path.write_bytes(body)
        page.set_input_files("#rom-file", str(path))
        page.wait_for_selector("#problem", state="visible", timeout=30000)
        said = page.inner_text("#problem").replace("\n", " ")
        check(f"refuses {what}", page.is_visible("#home") and len(said) > 10, said)
        page.evaluate("document.getElementById('problem').hidden = true")

    # The ROM in a .zip.
    path = pathlib.Path(args.work) / "rom.zip"
    if not path.exists():
        with zipfile.ZipFile(path, "w", zipfile.ZIP_DEFLATED, compresslevel=1) as z:
            z.writestr("folder/readme.txt", "x")
            z.write(rom, "folder/game.nds")
    start = time.monotonic()
    page.set_input_files("#rom-file", str(path))
    wait_playing(page)
    check("plays the ROM from a .zip", True, f"{time.monotonic() - start:.1f} s to the first pictures")
    page.mouse.click(5, 400)
    speed = rate(page)
    # Playwright's Firefox has no optimising compiler for WebAssembly: speed.py measures the real one.
    check("runs at the DS's speed", 57 < speed < 63 or name == "firefox", f"{speed:.1f} frames/s")
    time.sleep(8)
    level = page.evaluate("""() => { if (!probe.meter) return -1; const d = new Float32Array(probe.meter.fftSize); let top = 0;
      return new Promise((done) => { let n = 0; const t = setInterval(() => { probe.meter.getFloatTimeDomainData(d);
        for (const v of d) top = Math.max(top, Math.abs(v)); if (++n > 60) { clearInterval(t); done(top); } }, 30); }); }""")
    state = page.evaluate("probe.audio?.state")
    check("the sound plays", state == "running" and level > 0.01, f"{state}, peak {level:.3f}")
    shot(page, args, f"{name}-playing")

    # The menu pauses the game; a save goes in and comes out.
    page.keyboard.press("Escape")
    page.wait_for_selector("#menu", state="visible")
    time.sleep(0.3)
    still = pictures(page)
    time.sleep(0.7)
    check("the menu pauses the game", pictures(page) - still <= 1)
    shot(page, args, f"{name}-menu")
    page.set_input_files("#save-file", {"name": "bad.sav", "mimeType": "", "buffer": b"\x01" * 65536})
    wait_for(page, "document.getElementById('menu-note').textContent", 10)
    check("refuses a file that is no save", True, page.inner_text("#menu-note"))
    page.on("dialog", lambda d: d.accept())
    before = pictures(page)
    page.set_input_files("#save-file", {"name": "x.sav", "mimeType": "", "buffer": save})
    page.wait_for_selector("#menu", state="hidden")
    wait_for(page, "probe.pictures / 2 > arg + 60", 30, before)
    page.keyboard.press("Escape")
    page.wait_for_selector("#menu", state="visible")
    with page.expect_download() as download:
        page.click("#export")
    check("the save comes out as it went in", pathlib.Path(download.value.path()).read_bytes() == save, f"{len(save)} bytes")

    # Another visit: the ROM and the save are still there.
    page.reload()
    page.wait_for_selector("#continue", state="visible", timeout=15000)
    start = time.monotonic()
    page.click("#continue")
    wait_playing(page)
    check("continues on another visit", True, f"{time.monotonic() - start:.1f} s to the first pictures")

    # Through the title into the saved game, and save there (tests/scenarios/continue_and_save.txt, by the clock).
    fps = 59.83
    for line in (pathlib.Path(__file__).parents[2] / "tests/scenarios/continue_and_save.txt").read_text().splitlines():
        words = line.split("#")[0].split()
        if not words:
            continue
        frame, hold = int(words[0]), max(int(words[1]), 6)
        while pictures(page) < frame + 30:
            time.sleep(0.02)
        if words[2] in ("TOUCH", "DRAG"):
            box = page.locator("#bottom").bounding_box()
            page.mouse.move(box["x"] + (int(words[3]) + .5) * box["width"] / 256, box["y"] + (int(words[4]) + .5) * box["height"] / 192)
            page.mouse.down()
            time.sleep(hold / fps)
            page.mouse.up()
        else:
            keys = {"A": "KeyX", "B": "KeyZ", "X": "KeyS", "Y": "KeyA", "START": "Enter", "UP": "ArrowUp", "DOWN": "ArrowDown",
                    "LEFT": "ArrowLeft", "RIGHT": "ArrowRight", "L": "KeyQ", "R": "KeyW", "SELECT": "Backspace"}
            for k in words[2:]:
                page.keyboard.down(keys[k])
            time.sleep(hold / fps)
            for k in words[2:]:
                page.keyboard.up(keys[k])
    try:
        wait_for(page, "!document.getElementById('toast').hidden && document.getElementById('toast').textContent === 'Save gravado'", 15)
        check("the game's own save is kept", True)
    except TimeoutError:
        check("the game's own save is kept", False, "no word of a save")
    time.sleep(2)
    shot(page, args, f"{name}-saved")
    page.keyboard.press("Escape")
    page.wait_for_selector("#menu", state="visible")
    with page.expect_download() as download:
        page.click("#export")
    after = pathlib.Path(download.value.path()).read_bytes()
    check("which is a new one", len(after) == len(save) and after != save and after[:8] == b"DIGICHMP",
          f"{sum(a != b for a, b in zip(after, save))} bytes differ")
    check("speed after all that", True, page.inner_text("#speed"))

    # Kept code that is damaged, or was made by another version of the engine.
    for what, change in (("damaged", "c.bytes = c.bytes.slice(0, 5000)"), ("another engine's", "c.engine = 'old', c.bytes = new Uint8Array(9)")):
        page.reload()
        page.wait_for_selector("#continue", state="visible")
        page.evaluate("""() => new Promise((done, fail) => { const r = indexedDB.open("dwc", 1); r.onerror = fail; r.onsuccess = () => {
          const t = r.result.transaction("files", "readwrite"), s = t.objectStore("files"), g = s.get("code");
          g.onsuccess = () => { const c = g.result; CHANGE; s.put(c, "code"); };
          t.oncomplete = () => { r.result.close(); done(); }; }; })""".replace("CHANGE", change))
        page.click("#continue")
        wait_playing(page)
        check(f"makes the game's code again if the kept one is {what}", True)

    # A second tab must not play at the same time.
    second = context.new_page()
    second.goto(url)
    second.wait_for_selector("#continue", state="visible")
    second.click("#continue")
    second.wait_for_selector("#problem", state="visible", timeout=15000)
    check("refuses to play in two tabs", True, second.inner_text("#problem").strip())
    second.close()

    foreign = [u for _, u, _ in requests if not u.startswith((url, "blob:", "data:"))]
    sent = [(m, u) for m, u, body in requests if m != "GET" or body]
    check("nothing goes anywhere else, and nothing is sent", not foreign and not sent, (foreign + sent) or len(requests))
    check("no errors in the console", not errors, errors[:3] if errors else "")
    context.close()
    return check.failed


def private(browser, name, url, rom, save, args):
    """A browser that keeps nothing: the game plays, and the save can still be taken out."""
    check = Checks(name)
    context = browser.new_context(viewport={"width": 1000, "height": 800}, locale="en-US")
    context.add_init_script(PROBE)
    page = context.new_page()
    # The worker's storage too: both use storage.mjs.
    page.route("**/storage.mjs", lambda route: route.fulfill(
        content_type="text/javascript", body=(args.site / "storage.mjs").read_text().replace("indexedDB.open(NAME, 1)", "null.open()")))
    page.goto(url)
    page.wait_for_selector("#choose", state="visible")
    page.set_input_files("#rom-file", str(rom))
    wait_playing(page)
    said = page.inner_text("#toast")
    check("private: plays, and says that nothing is kept", "export the save" in said, said)
    page.on("dialog", lambda d: d.accept())
    page.keyboard.press("Escape")
    page.wait_for_selector("#menu", state="visible")
    before = pictures(page)
    page.set_input_files("#save-file", {"name": "x.sav", "mimeType": "", "buffer": save})
    page.wait_for_selector("#menu", state="hidden")
    wait_for(page, "probe.pictures / 2 > arg + 60", 30, before)
    page.keyboard.press("Escape")
    page.wait_for_selector("#menu", state="visible")
    with page.expect_download() as download:
        page.click("#export")
    check("private: the save goes in and comes out", pathlib.Path(download.value.path()).read_bytes() == save)
    context.close()
    return check.failed


def phone(browser, name, url, rom, args):
    """The page's own buttons and a finger, on a phone's screen, upright and on its side."""
    check = Checks(name)
    options = {"viewport": {"width": 390, "height": 780}, "device_scale_factor": 3, "locale": "en-US"}
    # Playwright's Firefox has no phones, and with touch its mouse makes no pointer events, as no real one does.
    touch = name != "firefox"
    if touch:
        options.update(is_mobile=True, has_touch=True)
    context = browser.new_context(**options)
    context.add_init_script(PROBE)
    page = context.new_page()
    page.goto(url)
    page.wait_for_selector("#choose", state="visible")
    shot(page, args, f"{name}-phone-home")
    wide = page.evaluate("document.documentElement.scrollWidth <= innerWidth")
    check("phone: the page fits", wide)
    page.set_input_files("#rom-file", str(rom))
    wait_playing(page)
    if not page.is_visible("#pad .left"):
        page.click("#open-menu")
        page.check("#buttons")
        page.click("#resume")
    for turn, size in (("upright", (390, 780)), ("on its side", (780, 390))):
        page.set_viewport_size({"width": size[0], "height": size[1]})
        time.sleep(1.5)
        overlap = page.evaluate("""() => { const box = (e) => e.getBoundingClientRect(); const c = [top_, bottom_].map(box);
          const b = [...document.querySelectorAll('#pad button, #pad i, #open-menu')].map(box);
          const inside = (r) => r.left >= 0 && r.top >= 0 && r.right <= innerWidth && r.bottom <= innerHeight;
          return { hidden: b.filter((r) => c.some((s) => r.left < s.right && r.right > s.left && r.top < s.bottom && r.bottom > s.top)).length,
                   out: [...b, ...c].filter((r) => !inside(r)).length, width: c[1].width }; }"""
                                .replace("top_", "document.getElementById('top')").replace("bottom_", "document.getElementById('bottom')"))
        check(f"phone, {turn}: screens and buttons side by side", not overlap["hidden"] and not overlap["out"], overlap)
        shot(page, args, f"{name}-phone-{turn.split()[-1]}")

    # What the game gets from them: a press, a slide to the next button, a diagonal, and nothing once let go.
    def middle(selector):
        box = page.locator(selector).bounding_box()
        return box["x"] + box["width"] / 2, box["y"] + box["height"] / 2

    def keys():
        time.sleep(0.25)
        return page.evaluate("probe.inputs.at(-1)[0]")
    page.mouse.move(*middle("[data-keys='A']"))
    page.mouse.down()
    got = [keys()]
    page.mouse.move(*middle("[data-keys='B']"))
    got.append(keys())
    page.mouse.up()
    got.append(keys())
    page.mouse.move(*middle("[data-keys='UP RIGHT']"))
    page.mouse.down()
    got.append(keys())
    page.mouse.up()
    got.append(keys())
    check("phone: the buttons reach the game", got == [1, 2, 0, 64 + 16, 0], got)
    page.evaluate("probe.inputs = []")
    (page.touchscreen.tap if touch else page.mouse.click)(*middle("#bottom"))
    time.sleep(0.4)
    touches = page.evaluate("probe.inputs.map((i) => i[1])")
    held = [t for t in touches if t]
    check("phone: a quick tap reaches the game for a few frames, in its place, and ends",
          3 <= len(held) <= 12 and all(abs(x - 128) <= 1 and abs(y - 96) <= 1 for x, y in held) and touches[-1] is None,
          f"{len(held)} frames at {held[0] if held else None}")
    context.close()
    return check.failed


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("site", type=pathlib.Path)
    parser.add_argument("rom", type=pathlib.Path)
    parser.add_argument("--save", type=pathlib.Path, required=True)
    parser.add_argument("--browser", action="append")
    parser.add_argument("--shots")
    parser.add_argument("--work", required=True, help="a folder for files made on the way")
    parser.add_argument("--headed", action="store_true")
    parser.add_argument("--part", choices=("computer", "phone", "private"), help="only this one (they can run at the same time)")
    args = parser.parse_args()
    pathlib.Path(args.work).mkdir(parents=True, exist_ok=True)
    server = http.server.ThreadingHTTPServer(("127.0.0.1", 0), functools.partial(Quiet, directory=str(args.site)))
    threading.Thread(target=server.serve_forever, daemon=True).start()
    url = f"http://127.0.0.1:{server.server_port}/"
    failed = 0
    with sync_playwright() as p:
        for name in args.browser or ["chromium", "firefox", "webkit"]:
            launch = {"headless": not args.headed}
            if name == "chromium":
                launch["args"] = ["--autoplay-policy=user-gesture-required"]
            browser = getattr(p, name).launch(**launch)
            print(f"{name} {browser.version}", flush=True)
            parts = {"computer": lambda: play_through(browser, name, url, args.rom, args.save.read_bytes(), args),
                     "phone": lambda: phone(browser, name, url, args.rom, args),
                     "private": lambda: private(browser, name, url, args.rom, args.save.read_bytes(), args)}
            for part in [parts[args.part]] if args.part else parts.values():
                try:
                    failed += part()
                except Exception as e:
                    failed += 1
                    print(f"  FAIL {type(e).__name__}: {str(e)[:600]}", flush=True)
            browser.close()
    server.shutdown()
    print("failed" if failed else "all passed")
    sys.exit(bool(failed))


if __name__ == "__main__":
    main()
