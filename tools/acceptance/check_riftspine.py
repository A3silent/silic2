#!/usr/bin/env python3
"""Reconcile a locked Riftspine crossing with actual damage, cancellation and movement."""
import argparse
from collections import Counter
import hashlib
import json
import math
from pathlib import Path
from check_crystal import load
from check_evidence import records, require


def reconcile(run, events):
    """Also accepts an interrupted run or a protected horde observation."""
    by_pass = {}
    counts = Counter()
    damage = last = 0
    for event in events:
        kind, index, when = event["event"], event["pass"], event["seconds"]
        require(event["seed"] == run["seed"] and event["run_index"] == run["run_index"] and
                event["mode"] == run["acceptance_mode"] and last <= when <= run["run_time"] + .002,
                "unexpected Riftspine seed, session or timestamp")
        last = when
        if kind == "warning":
            require(index == len(by_pass) + 1, "missing or repeated Riftspine warning")
            by_pass[index] = [event, set()]
        require(index == len(by_pass) and index in by_pass, "crossings overlap or lack warning")
        first, seen = by_pass[index]
        for key in ("origin", "core", "travel", "side", "speed", "gap", "gap_half_width",
                    "half_width", "launch_at", "finish_at"):
            require(first[key] == event[key], f"{key} changed after lock")
        # An impulse can carry a player back across the same moving front.
        # A crossing is a sample of position. Only the outcome resolves the pass.
        require((kind in ("core_hit", "crossing") or kind not in seen) and "withdraw" not in seen,
                "repeated or expired crossing event")
        if kind == "crossing":
            require("launch" in seen and not seen.intersection(
                {"interrupted", "strike", "jump", "flank", "gap", "clear"}),
                "player crossing without a live wave")
        if kind in ("emerge", "launch", "dive"):
            require(-.0001 <= event["age"] - first[kind+"_at"] <= .035,
                    f"misaligned {kind}")
        if kind == "launch":
            require("interrupted" not in seen and "emerge" in seen, "invalid launch")
        if kind == "interrupted":
            require("core_hit" in seen and event["core_hp"] == 0 and "launch" not in seen,
                    "interruption without a timely core break")
        if kind in ("strike", "jump", "flank", "gap", "clear"):
            require("launch" in seen and not seen.intersection({"strike","jump","flank","gap","clear"}),
                    "multiple or unannounced wave resolutions")
        if kind == "strike":
            require(0 <= event["damage"] <= (8 if index == 1 else 12), "invalid wave damage")
            damage += event["damage"]
        if kind == "withdraw":
            require({"emerge", "dive"} <= seen and seen.intersection(
                {"interrupted","strike","jump","flank","gap","clear"}), "unfinished pass")
        counts[kind] += 1
        seen.add(kind)
    for name, label in (("warning", "warnings"), ("launch", "waves"),
                        ("strike", "strikes"), ("interrupted", "interruptions")):
        require(counts[name] == run["riftspine"][label], f"{label} out of sync")
    require(abs(damage-run["damage_by_source"]["riftspine_wake"]) < .01,
            "wave damage inconsistent with HP ledger")
    return dict(counts)


def check(target, cases, seed):
    exe = target / "Contents/MacOS/Silic2" if target.suffix == ".app" else target
    digest = hashlib.sha256(exe.read_bytes()).hexdigest()
    first = None
    report = {"seed": seed, "binary_sha256": digest, "synthetic_input": True}
    for suffix, result in (("wake", "strike"), ("jump", "jump"), ("break", "interrupted")):
        name = "ascension-" + suffix
        folder = cases / name
        rows, cfg = load(folder, name, digest)
        run, = records(folder / "runs.jsonl")
        end, = [e for e in rows if e["event"] == "rift_end"]
        require(cfg["ascension"] and end["passed"] and run["synthetic_input"]
                and run["seed"] == seed and run["acceptance_mode"] == name,
                "wrong route, rules or seed")
        events = records(folder / "rift-events.jsonl")
        counts = Counter(reconcile(run, events))
        require(end["outcome"] == result and counts[result] == counts["withdraw"] ==
                counts["warning"] == 1, "wrong result")
        warning = events[0]
        lock = {k: warning[k] for k in ("seconds","origin","feet","core","side","travel","gap")}
        if first is None:
            first = lock
        require(first == lock, "comparison did not start from the same crossing")
        poses = {e["pose"]: e for e in rows if e["event"] == "rift_pose"}
        for pose in ("rift-tell", "rift-hero", "rift-dive", "rift-gone", "rift-"+(
                "break" if suffix == "break" else result)):
            require((folder / (poses[pose]["name"]+".ppm")).is_file(), f"{pose} not captured")
        require(poses["rift-hero"]["head"][1] > warning["origin"][1]+6, "head below crest")
        if suffix == "jump":
            require(poses["rift-jump"]["feet"][1] > warning["origin"][1]+warning["height"],
                    "feet did not clear the crest")
        if suffix == "break":
            require(run["shots_hit"] > 0 and not counts["launch"], "ineffective direct hit")
        actual = run["damage_by_source"]["riftspine_wake"]
        require(actual == (8 if suffix == "wake" else 0) and
                math.isclose(100 - run["damage_taken"] + run["healing_received"], end["hp"], abs_tol=.01),
                "HP mismatch")
        report[suffix] = {"events": counts, "damage": actual, "hp": end["hp"],
                          "outcome_s": next(e["seconds"] for e in events if e["event"] == result)}
    return report


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("target", type=Path, help=".app or local executable")
    parser.add_argument("cases", type=Path, help="run_local.py output root")
    parser.add_argument("--seed", default=42, type=int)
    options = parser.parse_args()
    print(json.dumps(check(options.target, options.cases, options.seed), indent=2))
