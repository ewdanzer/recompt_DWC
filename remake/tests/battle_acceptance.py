#!/usr/bin/env python3
"""The battle end to end (docs/plano-remake-batalha.md, task 19): Godot with a window, twice, from the title screen
(res://tests/battle_acceptance.gd), on the battle fixture's layers, with the save in a folder of this test's own.
  First run: a save with a strong Rookie (the fixture's Numemon), rank 0, on the first title's morning; Continue; the
  Spring Cup, the Rookie Cup and the Bloom Cup, each through Fight, the title, a team of one and the battle at 4x to the
  result; Rest until full after each (the button says why not when nothing is missing); the days pass to the next
  title; rank 1 after the second title, rank 2 after the third; past the deadline the Numemon evolves into the Monzaemon
  (rank 2 allows a Champion) instead of going back to an egg; the window is closed (which saves).
  Second run: Continue opens the same farm: rank, titles and sheet as they were.
This script checks that, that Godot logged no error, and that the player's own user://save was left as it was.
    battle_acceptance.py <godot> <project folder> <work folder>
Exit 77 without a display.
"""
import json
import os
import pathlib
import shutil
import subprocess
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import shots  # noqa: E402
from shots import check  # noqa: E402
from save_acceptance import listing, player_save_dir  # noqa: E402

# (id, name, fee, prize, rank after it) of the fixture's titles (remake/game/tests/battle_layers.gd)
TITLES = [("title_0", "Spring Cup", 100, 1000, 0), ("title_1", "Rookie Cup", 200, 2000, 1),
          ("title_3", "Bloom Cup", 100, 1500, 2)]


def run(godot, project, work, save, which, script="battle_acceptance", engine=()):
    """One run of res://tests/<script>.gd (battle_acceptance by default; event_acceptance.py uses it too); its summary,
    or None (the reason checked)."""
    cmd = [godot, *engine, "--disable-vsync", "--audio-driver", "Dummy", "--path", str(project), "--resolution", "1920x1080",
           "-s", "res://tests/launch.gd", "--", "--script", f"res://tests/{script}.gd",
           "--render-1080p", "--save-dir", str(save), "--run", which, "--out", str(work)]
    log_path = work / f"{which}.log"
    with open(log_path, "w") as log:
        try:
            code = subprocess.run(cmd, stdout=log, stderr=subprocess.STDOUT, timeout=400).returncode
        except subprocess.TimeoutExpired:
            code = "timeout"
    output = log_path.read_text()
    check(code == 0, f"the {which} run ends normally ({code}; log in {log_path})")
    errors = [line for line in output.splitlines() if "ERROR" in line]
    check(not errors, f"the {which} run logged no error ({errors[:3]})")
    path = work / f"{which}.json"
    if not path.is_file():
        check(False, f"the {which} run wrote {path.name}")
        return None
    return json.loads(path.read_text())


def fight_checks(fight, title):
    tid, name, fee, prize, rank = title
    where = f"{name} (day {fight.get('day')})"
    check(fight.get("reached") is True, f"{where}: the days passed to the title's morning")
    offer = next((o for o in fight.get("offers", []) if o.get("id") == tid), {})
    check(fight.get("menu_opened") is True and offer.get("text", "").startswith(name + " · ") and offer.get("refusal") == "",
          f"{where}: X opens the day's battles with the title open ('{offer.get('text')}')")
    check(fight.get("team") == [0] and fight.get("members") == ["Numemon"] and fight.get("fight_disabled") is False,
          f"{where}: the team of one, Fight enabled ({fight.get('team')}, {fight.get('members')})")
    check(fight.get("scene_opened") is True and fight.get("farm_hidden") is True and fight.get("fighters", 0) >= 2,
          f"{where}: the battle opens over the hidden farm ({fight.get('fighters')} fighters; {fight.get('hint', '')})")
    check(fight.get("speed") == 4, f"{where}: the shoulder twice gives 4x ({fight.get('speed')})")
    if "orders_menu" in fight:  # the first battle: b2's orders and Replay
        menu = fight["orders_menu"]
        retreat = next((o for o in menu.get("orders", []) if o.get("kind") == "retreat"), {})
        check(menu.get("visible") is True and menu.get("step") == "order" and retreat.get("enabled") is True,
              f"{where}: Y opens the orders, Retreat enabled ({menu})")
        given = fight.get("order_given", {})
        check(given.get("balloons") == ["Recuar"] and given.get("menu_open") is False and given.get("order") == "retreat"
              and given.get("meter") == 0, f"{where}: A gives Retreat, the balloon shows it ({given})")
        check(fight.get("replay_opened") is True and fight.get("farm_waits") is True and fight.get("replay_speed") == 4,
              f"{where}: left and A on the result replay the battle at 4x, the farm waiting "
              f"({fight.get('replay_opened')}, {fight.get('farm_waits')}, {fight.get('replay_speed')})")
        check(fight.get("replay_log_matches") is True and fight.get("order_line") == [True, True],
              f"{where}: the replay's log is the battle's, the order in both ({fight.get('replay_lines')} lines, "
              f"order {fight.get('order_line')})")
        check(fight.get("replay_screen") == fight.get("screen") and fight.get("farm_after_replay") is True,
              f"{where}: the same result comes back, the farm's clock as before ({fight.get('replay_screen')})")
    screen = fight.get("screen", {})
    check(screen.get("visible") is True and screen.get("title") == "Vitória!",
          f"{where}: the result says Vitória! ('{screen.get('title')}', clock {fight.get('clock')})")
    check(any("Numemon: Batalhas +1 · Vitórias +1" in line for line in screen.get("lines", [])),
          f"{where}: the Numemon's line ({screen.get('lines')})")
    check(screen.get("money") == f"Inscrição −{fee} bits · Prêmio +{prize} bits",
          f"{where}: the fee and the prize ('{screen.get('money')}')")
    honors = f"Título conquistado: {name}" + (f" · Novo rank: {rank}" if tid != "title_0" else "")
    check(screen.get("honors") == honors, f"{where}: '{honors}' ('{screen.get('honors')}')")
    check(bool(fight.get("log")), f"{where}: the log has the battle's lines ({fight.get('log', [])[-1:]})")
    check(fight.get("finished") is True, f"{where}: Continue goes back to the farm")
    money = fight.get("money", [0, 0])
    check(fight.get("rank") == rank and money[1] - money[0] == prize - fee and tid in fight.get("titles_won", []),
          f"{where}: rank {fight.get('rank')}, money {money}, titles {fight.get('titles_won')}")
    button = fight.get("rest_button", {})
    if "rested" in fight:
        rested = fight["rested"]
        check(button.get("text") == "Descansar" and fight.get("resting") is True
              and fight.get("button_while_resting") == "Acordar",
              f"{where}: Rest on the sheet puts it to bed, the button turns into Acordar ({button}, "
              f"{fight.get('button_while_resting')})")
        check(rested.get("resting") is False and rested.get("hp") == rested.get("max_hp")
              and rested.get("tp") == rested.get("max_tp"),
              f"{where}: it woke by itself, full ({rested})")
    else:
        check(button.get("disabled") is True and button.get("hint") == "HP e TP cheios: não precisa descansar",
              f"{where}: nothing to rest for, the button says so ({button}; HP {fight.get('hp')})")


def main():
    godot = sys.argv[1]
    project, work = pathlib.Path(sys.argv[2]).resolve(), pathlib.Path(sys.argv[3]).resolve()
    if not os.environ.get("DISPLAY") and not os.environ.get("WAYLAND_DISPLAY"):
        print("skipped: no display")
        return 77
    shutil.rmtree(work, ignore_errors=True)
    save = work / "save"
    save.mkdir(parents=True)
    player_before = listing(player_save_dir())

    first = run(godot, project, work, save, "first")
    if first is None:
        return 1
    prepared = first.get("prepared", {})
    numemon = (prepared.get("digimon") or [{}])[0]
    check(numemon.get("species") == "numemon" and numemon.get("stage") == 3 and prepared.get("rank") == 0,
          f"the save holds a Rookie, the Numemon, at rank 0 ({numemon.get('species')}, rank {prepared.get('rank')})")
    check(numemon.get("deadline") == {"day": 8, "minute_of_day": 18 * 60 + 1},
          f"its deadline falls on day 8 at 18:01, after the third title ({numemon.get('deadline')})")
    check(first.get("layer_error") == "", f"the fixture's layers load ('{first.get('layer_error')}')")
    check("Dia 1" in first.get("continue_text", ""), f"Continue offers the save ('{first.get('continue_text')}')")
    fights = first.get("fights", [])
    check(len(fights) == len(TITLES), f"three titles fought ({[f.get('id') for f in fights]})")
    for fight, title in zip(fights, TITLES):
        fight_checks(fight, title)
    check(any("rested" in f for f in fights), "at least one battle cost HP, and Rest filled it")
    outcome = first.get("deadline", [])
    check(len(outcome) == 1 and outcome[0].get("evolved") is True and outcome[0].get("from") == "numemon"
          and outcome[0].get("to") == "monzaemon",
          f"past the deadline the Numemon evolves into the Monzaemon, not an egg ({outcome})")
    when = outcome[0].get("when", {}) if outcome else {}
    # the battles add their units when the base opens (core::come_home), so the deadline comes before the 18:01 the
    # save's minutes alone give; after the third title and its rest only minutes at the base are left
    last = fights[-1] if fights else {}
    due, home = last.get("deadline_after") or {}, last.get("home") or {}
    check(home.get("day") == 8 and due.get("day") == 8 and due.get("minute_of_day", 0) >= home.get("minute_of_day", 1440),
          f"after the third title the deadline is still ahead, on day 8 (home {home}, deadline {due})")
    check(when.get("day") == due.get("day") and when.get("minute_of_day", 0) >= due.get("minute_of_day", 1440),
          f"it evolves at that deadline ({when})")
    check(first.get("notice") == "Numemon evoluiu para Monzaemon!", f"the farm says so ('{first.get('notice')}')")
    snap = first.get("snapshot", {})
    check(snap.get("rank") == 2 and [t.get("id") for t in snap.get("titles_won", [])] == [t[0] for t in TITLES],
          f"the farm has rank 2 and the three titles ({snap.get('rank')}, {snap.get('titles_won')})")
    check(first.get("sheet", {}).get("name") == "Monzaemon",
          f"the sheet shows the Monzaemon ({first.get('sheet', {}).get('name')})")

    second = run(godot, project, work, save, "second")
    if second is None:
        return 1
    check(second.get("start") == snap, "Continue opens the farm as it was closed")
    check(second.get("start", {}).get("rank") == 2
          and second.get("start", {}).get("titles_won") == snap.get("titles_won"),
          f"rank and titles kept ({second.get('start', {}).get('rank')}, {second.get('start', {}).get('titles_won')})")
    check(second.get("sheet") == first.get("sheet"), f"the sheet shows the same ({second.get('sheet', {}).get('name')})")
    check(listing(player_save_dir()) == player_before, f"the player's save folder was not touched ({player_save_dir()})")
    rests = [f["rested"]["minutes"] for f in fights if "rested" in f]
    print(f"numbers: rests of {rests} game minutes; evolved on day {when.get('day')} at minute {when.get('minute_of_day')}")
    print("battle: " + ("all checks passed" if not shots.failures else f"{shots.failures} check(s) failed"))
    return 1 if shots.failures else 0


if __name__ == "__main__":
    sys.exit(main())
