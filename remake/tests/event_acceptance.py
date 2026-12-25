#!/usr/bin/env python3
"""The championship end to end (docs/plano-remake-campeonato.md, task 10): Godot with a window, twice, from the title
screen (res://tests/event_acceptance.gd), on the battle fixture's layers, with the save in a folder of this test's own.
  First run: a save with three strong Rookies (the fixture's Numemon), the fourth year, autumn's fifth day at 8:00,
  classification 2; Continue; Fight, the championship, the team of three; the five rounds at 4x, "Next round" between
  them; the finale (congratulations, credits) with A twice; the result with the prize, "Campeão Digimon!" and rank 8;
  Continue; the window is closed.
  Second run: Continue opens the same farm: classification 3, rank 8, the money with the prize.
This script checks that, that Godot logged no error, and that the player's own user://save was left as it was.
    event_acceptance.py <godot> <project folder> <work folder>
Exit 77 without a display.
"""
import os
import pathlib
import shutil
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import shots  # noqa: E402
from shots import check  # noqa: E402
from save_acceptance import listing, player_save_dir  # noqa: E402
import battle_acceptance  # noqa: E402

EVENT, NAME, ROUNDS, PRIZE = "event_championship", "Championship", 5, 30000  # remake/game/tests/battle_layers.gd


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
    run = lambda which: battle_acceptance.run(godot, project, work, save, which, "event_acceptance")  # noqa: E731

    first = run("first")
    if first is None:
        return 1
    prepared = first.get("prepared", {})
    team = prepared.get("digimon") or []
    check(len(team) == 3 and all(d.get("species") == "numemon" for d in team) and prepared.get("classification") == 2
          and prepared.get("year") == 3, f"the save holds three Numemon, classified for the championship in year 3 "
          f"({[d.get('species') for d in team]}, classification {prepared.get('classification')}, "
          f"year {prepared.get('year')})")
    check(first.get("layer_error") == "", f"the fixture's layers load ('{first.get('layer_error')}')")
    event = first.get("event", {})
    offer = next((o for o in event.get("offers", []) if o.get("id") == EVENT), {})
    check(event.get("menu_opened") is True and offer.get("text", "").startswith(NAME + " · ")
          and "5 lutas" in offer.get("text", "") and offer.get("refusal") == "",
          f"X opens the day's battles with the championship open, its rounds shown ('{offer.get('text')}')")
    check(event.get("team") == [0, 1, 2] and event.get("members") == ["Numemon"] * 3
          and event.get("fight_disabled") is False,
          f"the team of three, Fight enabled ({event.get('team')}, {event.get('members')})")
    check(event.get("scene_opened") is True and event.get("farm_hidden") is True,
          f"the battle opens over the hidden farm ({event.get('hint', '')})")
    check(event.get("rounds_announced_to_farm") is True,
          "the farm hears of each next round, to extract its opponents' pictures")
    rounds = event.get("rounds", [])
    check(len(rounds) == ROUNDS, f"five rounds fought ({len(rounds)})")
    for k, one in enumerate(rounds):
        where = f"round {k + 1}"
        check(one.get("speed") == 4 and one.get("fighters", 0) >= 4,
              f"{where}: at 4x, the three against the round's team ({one.get('speed')}, {one.get('fighters')})")
        panel = one.get("panel", {})
        if k < ROUNDS - 1:
            check(panel.get("visible") is True and panel.get("title") == f"Rodada {k + 1} de {ROUNDS}"
                  and len(panel.get("bracket", [])) == ROUNDS and panel.get("next", "").startswith("Próximo adversário:"),
                  f"{where}: the panel between the rounds ({panel.get('title')}, {panel.get('next')})")
            check(len(panel.get("lines", [])) == 3 and one.get("next_started") is True,
                  f"{where}: the team's HP and TP, then A starts the next round ({panel.get('lines')})")
        else:
            finale = one.get("finale", {})
            check(not panel.get("visible") and finale.get("page") == "congratulations"
                  and finale.get("names") == ["Numemon"] * 3,
                  f"{where}: the last round won leads to the congratulations, with the team ({finale})")
    check(event.get("after_first_a", {}).get("page") == "credits"
          and len(event.get("after_first_a", {}).get("credits_lines", [])) > 3,
          f"A goes on to the credits ({event.get('after_first_a', {}).get('page')})")
    screen = event.get("screen", {})
    check(event.get("finale_after") == {} and screen.get("visible") is True and screen.get("title") == "Vitória!",
          f"A again: the result says Vitória! ('{screen.get('title')}')")
    check("Campeão Digimon!" in screen.get("honors", "") and "Novo rank: 8" in screen.get("honors", ""),
          f"the result: champion and rank 8 ('{screen.get('honors')}')")
    check(screen.get("money") == f"Prêmio +{PRIZE} bits", f"the prize ('{screen.get('money')}')")
    check(len(screen.get("lines", [])) == 3, f"a line for each of the three ({screen.get('lines')})")
    check(event.get("finished") is True, "Continue goes back to the farm")
    money = event.get("money", [0, 0])
    check(money[1] - money[0] == PRIZE, f"the money grew by the prize ({money})")
    snap = first.get("snapshot", {})
    check(snap.get("classification") == 3 and snap.get("rank") == 8,
          f"the farm: classification 3 and rank 8 ({snap.get('classification')}, {snap.get('rank')})")
    saved = event.get("saved", {})
    check(saved == {"classification": 3, "rank": 8, "money": money[1]},
          f"the event's end saved it ({saved})")

    second = run("second")
    if second is None:
        return 1
    start = second.get("start", {})
    check(start.get("classification") == 3 and start.get("rank") == 8 and start.get("money") == money[1],
          f"Continue opens the champion's farm ({start.get('classification')}, {start.get('rank')}, "
          f"{start.get('money')})")
    check(listing(player_save_dir()) == player_before, f"the player's save folder was not touched ({player_save_dir()})")
    print("event: " + ("all checks passed" if not shots.failures else f"{shots.failures} check(s) failed"))
    return 1 if shots.failures else 0


if __name__ == "__main__":
    sys.exit(main())
