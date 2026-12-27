#!/usr/bin/env python3
"""The packaged remake as who unpacks it has it (docs/desenho-remake-pacote-linux.md): makes the package, copies it to a
folder of its own with an empty home and the ROM beside it, and plays it with a window. This script checks:
  without a ROM it asks and does not start; with it beside the game, everything is extracted and the farm is drawn; the
  second time the ROM is not needed; the guard refuses a package with something else in it.
    package_acceptance.py <repository> <rom> <work folder>
Exit 77 without a display, the editor or the export templates."""
import os
import pathlib
import shutil
import subprocess
import sys
import time

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import shots  # noqa: E402
from shots import check, luminance, read_png  # noqa: E402

NAME = "DWC-Remake-linux-x86_64"


def main():
    repo, rom, work = pathlib.Path(sys.argv[1]).resolve(), pathlib.Path(sys.argv[2]).resolve(), pathlib.Path(sys.argv[3]).resolve()
    template = pathlib.Path.home() / ".local/share/godot/export_templates/4.8.stable/linux_release.x86_64"
    if not os.environ.get("DISPLAY") and not os.environ.get("WAYLAND_DISPLAY"):
        print("skipped: no display")
        return 77
    if not (repo / "build/godot/godot").exists() or not template.exists():
        print("skipped: no editor or export templates (tools/setup_godot.sh templates)")
        return 77
    r = subprocess.run(["bash", str(repo / "tools/package_remake.sh")], capture_output=True, text=True)
    shutil.rmtree(work, ignore_errors=True)
    (work / "home").mkdir(parents=True)
    (work / "package.log").write_text(r.stdout + r.stderr)
    check(r.returncode == 0, f"the package is made and clean ({r.returncode}; log in {work / 'package.log'})")

    game = work / "a pasta do jogo"
    shutil.copytree(repo / "build/remake-release" / NAME, game)
    env = {k: v for k, v in os.environ.items() if not k.startswith("DWC_")}
    env.update(XDG_DATA_HOME=str(work / "home/data"), XDG_CONFIG_HOME=str(work / "home/config"),
               XDG_CACHE_HOME=str(work / "home/cache"))
    user = work / "home/data/godot/app_userdata/DWC Remake"

    def play(name, seconds):
        """Plays for these seconds of the game (20 frames each); its last picture."""
        frames = work / name
        frames.mkdir()
        cmd = [str(game / "dwc-remake.x86_64"), "--resolution", "1280x720", "--write-movie", str(frames / "f.png"),
               "--fixed-fps", "20", "--quit-after", str(20 * seconds), "--", "--play"]
        r = subprocess.run(cmd, capture_output=True, text=True, timeout=400, env=env, cwd=work)
        (work / f"{name}.log").write_text(r.stdout + r.stderr)
        check(r.returncode == 0, f"{name}: ends normally ({r.returncode})")
        errors = [line for line in (r.stdout + r.stderr).splitlines() if "ERROR" in line]
        check(not errors, f"{name}: no error ({errors[:3]})")
        pictures = sorted(frames.glob("*.png"))
        check(bool(pictures), f"{name}: {len(pictures)} pictures")
        for p in pictures[:-1]:
            p.unlink()
        return luminance(read_png(pictures[-1]))

    play("no_rom", 3)
    check(not (user / "rom_cache/data").exists(), "without a ROM it waits for one")
    os.symlink(rom, game / "jogo.nds")
    sprites = user / "rom_cache/sprites"
    with open(work / "first.log", "w") as log:
        p = subprocess.Popen([str(game / "dwc-remake.x86_64"), "--headless", "--", "--play"], stdout=log, stderr=log,
                             env=env, cwd=work)
        try:
            end = time.monotonic() + 300
            sets = 0
            while sets < 224 and p.poll() is None and time.monotonic() < end:
                time.sleep(0.5)
                sets = len(list(sprites.glob("*/anim.json")))
            time.sleep(3)  # the farm opens
            check(p.poll() is None, "first: the game goes on after the extraction")
        finally:
            p.terminate()
            p.wait(30)
    check(sets == 224, f"every sprite set was extracted ({sets})")
    check("ERROR" not in (work / "first.log").read_text(), "first: no error")
    check((user / "rom_cache/audio/index.json").exists(), "and the sounds")
    (game / "jogo.nds").unlink()
    farm = play("second", 6)
    check(farm > 80, f"the farm is drawn, also without the ROM ({farm:.0f}; the title is almost black)")

    papers = (game / "LEIA-ME.txt").read_text() + (game / "THIRD-PARTY.txt").read_text()
    commit = subprocess.run(["git", "-C", str(repo), "rev-parse", "HEAD"], capture_output=True, text=True).stdout.strip()
    check(all(w in papers for w in ("https://github.com/", commit, "FFCCEOT-Recomp", "Zenju", "godot-cpp", "zlib")),
          "the source and the licences are told")
    (game / "extra.sav").write_bytes(b"x")
    with open(game / "LEIA-ME.txt", "a") as f:
        f.write(str(repo))
    r = subprocess.run([sys.executable, "-I", str(repo / "tools/check_no_game_data.py"), "--package", str(game),
                        "--engine", str(template)], capture_output=True, text=True)
    check(r.returncode == 1 and "extra.sav" in r.stderr and "LEIA-ME.txt: a path" in r.stderr,
          "the guard refuses a file the package does not have, and a path of this computer")
    return 1 if shots.failures else 0


if __name__ == "__main__":
    sys.exit(main())
