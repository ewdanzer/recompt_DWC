#!/usr/bin/env python3
"""The repository's fusions against the player's own species: every pair exists, both of one stage, the form of the next.
   python3 -I fusions_data.py <remake/data/remake/fusions.json> <extracted species.json>"""
import json
import sys

fusions = json.load(open(sys.argv[1], encoding="utf-8"))["fusions"]
stage = {s["id"]: s["stage"] for s in json.load(open(sys.argv[2], encoding="utf-8"))["species"]}
bad = [f for f in fusions if not (f["a"] in stage and f["b"] in stage and f["to"] in stage
                                  and stage[f["a"]] == stage[f["b"]] == stage[f["to"]] - 1)]
for f in bad:
    print("wrong:", f, [stage.get(f[k]) for k in ("a", "b", "to")])
print(f"{len(fusions) - len(bad)} of {len(fusions)} fusions fit the species")
sys.exit(1 if bad or not fusions else 0)
