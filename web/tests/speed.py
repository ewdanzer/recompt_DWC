#!/usr/bin/env python3
"""How long the browser version takes per frame in an installed browser, with no debugger attached (one makes Firefox
compile WebAssembly without optimising it). The first 1,500 frames of the game, as fast as they go. Playwright's own
Firefox is no measure: it has no optimising compiler for WebAssembly.

    python3 -I web/tests/speed.py <site folder> <rom> <work folder> <browser command>...
"""
import functools
import http.server
import json
import pathlib
import shutil
import subprocess
import sys
import tempfile
import threading

PAGE = b"""<!doctype html><script type="module">
const worker = new Worker("worker.mjs", { type: "module" }), began = performance.now(), times = [];
const tell = (result) => fetch("result", { method: "POST", body: JSON.stringify(result) });
worker.onerror = (e) => tell({ error: e.message || "the worker did not load" });
let started = 0;
worker.onmessage = ({ data }) => {
  if (data.type === "failed" || data.type === "refused") return tell({ error: data.message });
  if (data.type === "started") started = performance.now() - began;
  if (data.type === "ran") times.push(data.ms);
  if (times.length === 1500) return tell({ started, times, agent: navigator.userAgent });
  if (data.type === "started" || data.type === "ran")
    worker.postMessage({ type: "run", frames: 1, keys: 0, pressed: 0, touch: null });
};
const rom = await (await fetch("rom")).arrayBuffer();
worker.postMessage({ type: "load", rom }, [rom]);
</script><img src="hold">"""  # (the image comes when all is done: until then the page is not loaded, see main)


WAIT = 60


class Handler(http.server.SimpleHTTPRequestHandler):
    extensions_map = {**http.server.SimpleHTTPRequestHandler.extensions_map, ".mjs": "text/javascript"}

    def do_GET(self):
        if self.path == "/hold":
            self.server.done.wait(WAIT)
            return self.send_error(404)
        body = {"/speed": PAGE, "/rom": self.server.rom}.get(self.path)
        if body is None:
            return super().do_GET()
        self.send_response(200)
        self.send_header("Content-Type", "text/html" if self.path == "/speed" else "application/octet-stream")
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def do_POST(self):
        self.server.result = json.loads(self.rfile.read(int(self.headers["Content-Length"])))
        self.send_response(204)
        self.end_headers()
        self.server.done.set()

    def log_message(self, *args):
        pass


def main():
    site, rom, work, browsers = sys.argv[1], pathlib.Path(sys.argv[2]).read_bytes(), sys.argv[3], sys.argv[4:]
    failed = False
    for command in browsers:
        server = http.server.ThreadingHTTPServer(("127.0.0.1", 0), functools.partial(Handler, directory=site))
        server.rom, server.result, server.done = rom, None, threading.Event()
        threading.Thread(target=server.serve_forever, daemon=True).start()
        profile = tempfile.mkdtemp(dir=work)
        # Taking a screenshot, they leave by themselves once the page is loaded: one from a snap cannot be told to.
        picture = str(pathlib.Path(profile, "page.png").resolve())
        own = ["--headless", "--no-remote", "--profile", str(pathlib.Path(profile).resolve()), "--screenshot", picture] \
            if "firefox" in command else \
            ["--headless=new", "--no-first-run", f"--user-data-dir={profile}", f"--screenshot={picture}", f"--timeout={WAIT * 1000}"]
        process = subprocess.Popen([command, *own, f"http://127.0.0.1:{server.server_port}/speed"],
                                   stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        server.done.wait(WAIT)
        server.done.set()
        try:
            process.wait(20)
        except subprocess.TimeoutExpired:
            process.kill()
            process.wait()
        server.shutdown()
        shutil.rmtree(profile, ignore_errors=True)
        r = server.result or {"error": f"no answer in {WAIT} s"}
        if "error" in r:
            failed = True
            print(f"{command}: {r['error']}")
            continue
        parts = [r["times"][i:i + 300] for i in range(0, 1500, 300)]
        print(f"{command}: starts in {r['started'] / 1000:.1f} s; ms per frame, by 300 frames: "
              + ", ".join(f"{sum(p) / len(p):.1f} (worst {max(p):.0f})" for p in parts)
              + f"\n  {r['agent']}")
    sys.exit(failed)


if __name__ == "__main__":
    main()
