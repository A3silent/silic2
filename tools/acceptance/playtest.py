#!/usr/bin/env python3
"""Run one ordinary, isolated Crystal session and extract facts for the observer.

No scripted input, recording of people, score assignment or network access.
The observer supplies intent, comprehension and replay decisions separately.
"""
import argparse
from collections import Counter
import hashlib
import json
import os
from pathlib import Path
import subprocess

from check_evidence import records, require

STAGES = ("first_contact", "swarm", "hound_pack", "crossfire", "overrun")


def summarise(logs):
    runs = records(logs / "runs.jsonl")
    by_run = {}
    for run in runs:
        require(run["synthetic_input"] is False and not run["acceptance_mode"] and
                "crystal" in run["content_version"], "expected an ordinary Crystal session")
        index = run["run_index"]
        require(index not in by_run, "use one fresh directory for each launch")
        seconds = run["run_time"]
        row = {key: run[key] for key in ("seed", "content_version", "reason", "run_time",
                                         "distance", "sliding_time", "kills", "accuracy",
                                         "damage_taken", "last_damage_source", "fatal_source")}
        row["damage_by_source"] = {k: v for k, v in run["damage_by_source"].items() if v}
        # N starts a new seed in the game. Keep it, but do not silently include
        # it in the fixed-seed comparison. Play intent still requires observation.
        stage = min(int(seconds // 45), len(STAGES) - 1)
        row.update(default_seed=run["seed"] == 42, pressure_stage=STAGES[stage],
                   reached_180=seconds >= 180, exceeded_210=seconds > 210,
                   windups=Counter(), first_windup_s={}, interrupt_seconds=[], interrupts=[])
        if "ascension" in run:
            row.update(mode="ascension", loadout=run["loadout"],
                       build=run["ascension"], drafts=[], healing=run["healing_received"])
            if "riftspine" in run:
                row.update(riftspine=run["riftspine"], crossings=[])
        else:
            row["mode"] = "endless"
        by_run[index] = row
    combat = logs / "combat-events.jsonl"
    for event in records(combat) if combat.exists() else []:
        require(not event["mode"] and event["run_index"] in by_run and
                event["seed"] == by_run[event["run_index"]]["seed"],
                "unexpected or incomplete combat log")
        row = by_run[event["run_index"]]
        if event["event"] == "windup":
            row["windups"][event["type"]] += 1
            row["first_windup_s"].setdefault(event["type"], event["seconds"])
        elif event["event"] == "interrupt":
            row["interrupt_seconds"].append(event["seconds"])
            # Keep Spawner and Harrier breaks distinct from the original Censer task.
            row["interrupts"].append({k: event[k] for k in ("seconds", "type", "id")})
    crossings = logs / "rift-events.jsonl"
    for event in records(crossings) if crossings.exists() else []:
        row = by_run.get(event["run_index"])
        require(not event["mode"] and row is not None and "riftspine" in row and
                row["seed"] == event["seed"], "unexpected Riftspine record")
        if event["event"] in ("warning", "launch", "interrupted", "jump", "gap", "flank",
                              "clear", "strike"):
            # Actual crossings and their times. A dodge does not prove intent.
            row["crossings"].append({k: event[k] for k in ("pass", "seconds", "event", "damage")})
    choices = logs / "ascension-events.jsonl"
    for event in records(choices) if choices.exists() else []:
        row = by_run.get(event["run_index"])
        require(row is not None and row["mode"] == "ascension" and
                (row["loadout"], row["seed"]) == (event["loadout"], event["seed"]),
                "unexpected or incomplete Ascension log")
        if event["event"] in ("reward", "open", "bank", "reroll", "pick"):
            row["drafts"].append({k: event[k] for k in
                                  ("seconds", "event", "offered", "picked") if k in event})
    for row in by_run.values():
        if row["mode"] == "ascension":
            require([e["picked"] for e in row["drafts"] if e["event"] == "pick"] ==
                    row["build"]["choices"], "missing or inconsistent augment decisions")
            for name in ("reward", "open", "pick"):
                row[f"first_{name}_s"] = next((e["seconds"] for e in row["drafts"]
                                               if e["event"] == name), None)
    return by_run


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("app", type=Path)
    parser.add_argument("output", type=Path, help="new directory for this participant")
    args = parser.parse_args()
    app, out = args.app.resolve(), args.output.resolve()
    binary = app / "Contents/MacOS/Silic2"
    build = json.loads((app / "Contents/Resources/build.json").read_text())
    require(app.suffix == ".app" and build["id"].startswith("Silic2-Crystal-") and
            app not in out.parents, "use a Crystal app and an external session directory")
    digest = hashlib.sha256(binary.read_bytes()).hexdigest()
    out.mkdir(parents=True)
    home = out / "home"
    home.mkdir()
    with (out / "console.log").open("xb") as console:
        subprocess.run([str(binary)], env=dict(os.environ, HOME=str(home)), cwd=out,
                       stdout=console, stderr=subprocess.STDOUT, check=True)
    require(hashlib.sha256(binary.read_bytes()).hexdigest() == digest, "app changed during play")
    data = {"build": build["id"], "binary_sha256": digest, "observations": "not collected",
            "runs": summarise(home / "Library/Application Support/Silic2/runs")}
    (out / "session.json").write_text(json.dumps(data, indent=2) + "\n")
    print(f"Recorded {len(data['runs'])} runs in {out / 'session.json'}")


if __name__ == "__main__":
    main()
