#!/usr/bin/env python3
"""The web proof of milestone M0 (docs/notes/remake-web.md): opens the exported web probe in real browsers, served
like GitHub Pages serves files (no cross-origin isolation headers: the export's service worker must add them), and
waits for the line the probe prints when the remake's extension loaded.
    python3 -I remake/web/check_probe.py build/remake-web [--browser chromium|firefox]... [--timeout 60]
Prints one line per browser; the exit code is the number of browsers that did not print "RemakeInfo 0.1.0".
"""
import argparse
import functools
import http.server
import pathlib
import sys
import threading
import time

from playwright.sync_api import sync_playwright

EXPECTED = "RemakeInfo 0.1.0"


class Quiet(http.server.SimpleHTTPRequestHandler):
    extensions_map = {**http.server.SimpleHTTPRequestHandler.extensions_map, ".wasm": "application/wasm",
                      ".mjs": "text/javascript"}

    def log_message(self, *args):
        pass


def probe(playwright, name: str, url: str, timeout: float) -> tuple[bool, str]:
    browser = getattr(playwright, name).launch()
    lines: list[str] = []
    try:
        page = browser.new_context().new_page()
        page.on("console", lambda m: lines.append(m.text))
        page.on("pageerror", lambda e: lines.append(f"pageerror: {e}"))
        page.goto(url)
        end = time.monotonic() + timeout
        while time.monotonic() < end:
            if any(EXPECTED in line for line in lines):
                isolated = page.evaluate("window.crossOriginIsolated")
                return True, f"{EXPECTED} (crossOriginIsolated={isolated})"
            if any("RemakeInfo missing" in line for line in lines):
                break
            page.wait_for_timeout(250)
        relevant = [line for line in lines if line.strip()][-8:]
        return False, "no '" + EXPECTED + "'; last console lines: " + " | ".join(relevant)
    finally:
        browser.close()


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("site", type=pathlib.Path)
    parser.add_argument("--browser", action="append", choices=["chromium", "firefox"])
    parser.add_argument("--timeout", type=float, default=60)
    args = parser.parse_args()

    server = http.server.ThreadingHTTPServer(("127.0.0.1", 0), functools.partial(Quiet, directory=str(args.site)))
    threading.Thread(target=server.serve_forever, daemon=True).start()
    url = f"http://127.0.0.1:{server.server_address[1]}/index.html"
    failures = 0
    with sync_playwright() as p:
        for name in args.browser or ["chromium", "firefox"]:
            ok, message = probe(p, name, url, args.timeout)
            print(f"{'PASS' if ok else 'FAIL'} {name}: {message}", flush=True)
            failures += not ok
    server.shutdown()
    return failures


if __name__ == "__main__":
    sys.exit(main())
