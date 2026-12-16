#!/usr/bin/env python3
"""Cross-check Crystal's fixed-input combat and menu logs against actual outcomes.

Performance and audio checks remain in check_evidence.py and check_capture.py.
This does not grade a human player's understanding of the cues.
"""
import argparse
from collections import Counter, defaultdict
import hashlib
import json
from pathlib import Path
import sys

from check_evidence import configuration, records, require


ROUTES = ("crystal-center", "crystal-outer", "crystal-ads", "crystal-horde")
WARN_SECONDS = {"fork_hound": .7, "veil_ray": .85, "hanging_censer": 1.2}
WARN_CLIPS = {"fork_hound": "crystal_hound_brace", "veil_ray": "crystal_ray_fold",
              "hanging_censer": "censer_open"}
DAMAGE_SOURCES = {"fork_hound": "hound_dash", "veil_ray": "ray_sweep",
                  "hanging_censer": "censer_burst", "sentry": "enemy_projectile"}


def load(directory, mode, digest, resolution=(640, 400)):
    session = json.loads((directory / "session.json").read_text())
    require(session["exit_code"] == 0 and not session["issues"], f"{mode} failed at runtime")
    require(session["binary_sha256"] == digest and
            (directory / "binary.sha256").read_text().strip() == digest, "mixed builds")
    rows = records(directory / (mode + ".jsonl"))
    config = configuration(rows, resolution=resolution)
    require(len(rows) == session["records"] and all(row.get("passed", True) for row in rows),
            f"{mode}: failed or incomplete runtime records")
    return rows, config


def check_flow(directory, digest):
    rows, _ = load(directory, "rc-flow", digest)
    counts = Counter(row.get("check", row["event"]) for row in rows if row.get("passed"))
    for key in ("fresh_crystal_ready", "lens_menu_persists", "short_roll_and_fire_pulses",
                "escape_pauses", "pause_freezes_simulation_and_mixer", "escape_resumes",
                "focus_return_stays_paused", "resume_releases_stale_buttons",
                "pause_menu_returns_to_same_arena", "fresh_r_restarts",
                "fresh_click_restarts_without_shooting", "result_menu_returns_to_crystal_ready",
                "ready_escape_exits"):
        require(counts[key] == 1, f"missing or duplicate interactive check: {key}")
    sizes = []
    for r in rows:
        if r["event"] != "window_size":
            continue
        require((r["framebuffer_width"], r["framebuffer_height"]) ==
                (r["viewport_width"], r["viewport_height"]), "stale viewport")
        sizes.append((r["logical_width"], r["logical_height"]))
    require(len(sizes) >= 4 and set(sizes) >= {(1280, 720), (800, 600)}, "resize missing")
    ends = [r for r in records(directory / "runs.jsonl") if r["reason"] == "player_died"]
    displayed = [r for r in rows if r["event"] == "crystal_death"]
    require(len(ends) == len(displayed) == counts["held_actions_remain_locked_until_release"] == 3,
            "missing result or held-input lock")
    for run, death in zip(ends, displayed):
        require(run["fatal_source"] == death["fatal_source"] != "unknown" and
                run["damage_taken"] == death["hp_lost"] == 100 and death["retry_lock"] == 1 and
                abs(run["run_time"] - death["seconds"]) < .002, "result disagrees with run")
    return {"checks": sum(counts.values()), "resize_sequence": sizes,
            "deaths": [d["fatal_source"] for d in displayed]}


def check_cues(directory, digest, seed):
    """Match device-callback events to their actors, including the RC1 lost loop."""
    rows, _ = load(directory, "crystal-ads", digest, (960, 600))
    require(any(r["event"] == "audio_capture" and r["saved"] for r in rows),
            "no real-time capture")
    expected = []
    for event in records(directory / "combat-events.jsonl"):
        require(event["seed"] == seed and event["mode"] == "crystal-ads", "wrong audio route")
        if event["event"] == "windup":
            clip = WARN_CLIPS[event["type"]]
        elif event["event"] == "interrupt":
            clip = "censer_break"
        elif event["event"] == "release":
            clip = event["attack"]
        else:
            continue
        expected.append((clip, event["id"] | 0x80000000))
    track = records(directory / "mix.wav.jsonl")
    meta = track[0]
    require(not meta["offline"] and not meta["truncated"] and not meta["dropped_events"],
            "need an uninterrupted device recording")
    names = set(WARN_CLIPS.values()) | {"hound_dash", "ray_sweep", "censer_burst", "censer_break"}
    routed = []
    missing_since = None
    gaps = []
    bed_active = False
    for event in track[1:]:
        name, kind = Path(event.get("clip", "")).stem, event["event"]
        if name in names and kind in ("play", "retrigger"):
            require(event["spatial"], f"{name} lost spatial routing")
            routed.append((name, event["source"]))
        if name == "crystal_ambience":
            if kind in ("play", "restore"):
                if missing_since is not None:
                    gaps.append((event["frame"] - missing_since) / meta["sample_rate"])
                missing_since = None
                bed_active = True
            elif kind in ("stop", "steal"):
                missing_since = event["frame"]
                bed_active = False
        if kind == "stop_all":
            require(bed_active, "lost Crystal ambience before end of combat")
    require(bed_active and missing_since is None, "missing Crystal ambience or unclosed gap")
    require(routed == expected and set(name for name, _ in routed) == names,
            "actor, cue order or coverage mismatch in device playback")
    return {"matched_spatial_events": len(routed), "clips": Counter(x for x, _ in routed),
            "ambience_recovery_seconds": gaps}


def check_route(directory, route, digest, seed, repeat=None):
    rows, _ = load(directory, route, digest, (960, 600))
    ends = [r for r in rows if r["event"] == "crystal_route_end"]
    require(len(ends) == 1 and ends[0]["passed"], "missing route end")
    end = ends[0]
    observer = route == "crystal-horde"
    runs = records(directory / "runs.jsonl")
    require(len(runs) == (2 if observer else 1) and end["observer"] == observer,
            "wrong route or run count")
    run = runs[-1]
    require(run["seed"] == seed and run["synthetic_input"] and run["acceptance_mode"] == route and
            run["damage_taken"] == end["damage"] and run["fatal_source"] == end["fatal_source"],
            "incorrect seed, test context or outcome")
    require(abs(run["run_time"] - end["seconds"]) < .04, "outcome time mismatch")
    require(abs(sum(run["damage_by_source"].values()) - run["damage_taken"]) < .01 and
            sum(run["kills_by_type"].values()) == run["kills"] and
            0 < run["shots_hit"] <= run["shots_fired"], "invalid combat totals")
    if observer:
        require(runs[0]["reason"] == "restarted" and run["reason"] == "quit" and
                run["damage_taken"] == 0 and end["peak_overrun"] >= 35 and
                any(r["event"] == "paused_and_restarted" for r in rows), "crowd observation failed")
    else:
        require(end["natural_death"] and run["reason"] == "player_died" and
                run["damage_taken"] == 100 and run["fatal_source"] != "unknown", "no natural death")
    samples = [r for r in rows if r["event"] == "pressure_sample"]
    require({s["stage"] for s in samples} == {1, 2, 3, 4, 5}, "missing wave")
    require(all(s["by_type"]["chaser"] <= 10 and sum(s["by_type"].values()) == s["live"]
                for s in samples), "bad population sample")
    events = [e for e in records(directory / "combat-events.jsonl") if e["run_index"] == run["run_index"]]
    spawned, damage = Counter(), Counter()
    actors = {}
    last_hit = None
    windup, released, durations = {}, set(), defaultdict(list)
    interrupts = 0
    for event in events:
        kind, enemy, t, actor = (event[k] for k in ("event", "type", "seconds", "id"))
        require(event["seed"] == seed and event["mode"] == route, "mixed event streams")
        if kind == "spawn":
            require(actor not in actors, "duplicate actor ID")
            actors[actor] = enemy
            spawned[enemy] += 1
            require(enemy != "chaser" or t < 180, "new chaser during overrun")
            continue
        require(actors.get(actor) == enemy, f"unknown {enemy} actor {actor}")
        if kind == "windup":
            require(actor not in windup, "second warning without resolution")
            windup[actor] = t
        elif kind == "interrupt":
            require(enemy == "hanging_censer" and actor in windup, "invalid interrupt")
            del windup[actor]
            interrupts += 1
        elif kind == "release":
            require(actor in windup, "release without a warning")
            delay = t - windup.pop(actor)
            # The 30 Hz route logs once per frame. Enemy simulation advances
            # twice per frame. A 51-step ray cue spans 25 or 26 frame labels,
            # while 42 and 72 steps must be exactly 21 and 36 labels.
            frames = round(delay * 30)
            substeps = round(WARN_SECONDS[enemy] * 60)
            require(abs(2 * frames - substeps) <= 1 and abs(delay - frames / 30) < .002,
                    f"wrong {enemy} warning interval: {delay}")
            durations[enemy].append(delay)
            released.add(actor)
        elif kind == "damage":
            if enemy in WARN_SECONDS:
                require(actor in released, f"{enemy} hit before release")
            source = DAMAGE_SOURCES[enemy]
            require(event["value"] >= 0, "negative damage")
            damage[source] += event["value"]
            if event["value"] > 0:
                last_hit = source
    # Continuous chaser contact has no per-tick log. Its total and result
    # banner are checked separately by the ordinary contact deaths in rc-flow.
    for source in DAMAGE_SOURCES.values():
        require(abs(run["damage_by_source"][source] - damage[source]) < .01,
                f"{source} damage disagrees with individual hits")
    if run["fatal_source"] in DAMAGE_SOURCES.values():
        require(run["fatal_source"] == last_hit, "fatal source disagrees with last hit")
    require(set(spawned) == set(WARN_SECONDS) | {"chaser", "sentry"} and
            interrupts == end["interrupts"], "incomplete encounter or interrupt count")
    if repeat:
        load(repeat, route, digest, (960, 600))
        for filename in ("runs.jsonl", "combat-events.jsonl", route + ".jsonl"):
            require((repeat / filename).read_bytes() == (directory / filename).read_bytes(),
                    f"{route}: fixed-seed replay differs in {filename}")
    result = {key: run[key] for key in ("run_time", "kills", "shots_fired", "shots_hit", "reason",
                                         "fatal_source", "damage_by_source")}
    result.update(observer=observer, peak_overrun=end["peak_overrun"], spawned=spawned,
                  interrupts=interrupts, warning_frames_30hz={
                      k: [round(min(v) * 30), round(max(v) * 30)] for k, v in durations.items()})
    if observer:
        near = next(r for r in samples if 210 <= r["seconds"] < 211)
        result["at_210s"] = {k: near[k] for k in ("live", "within_24m", "occupied_octants", "by_type")}
    return result


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("binary", type=Path, help=".app or executable")
    parser.add_argument("cases", type=Path, help="root of run_local.py results")
    parser.add_argument("--seed", type=int, default=42)
    parser.add_argument("--repeat", type=Path, help="second set of the same four routes")
    parser.add_argument("--routes-only", action="store_true", help="for additional seed checks")
    parser.add_argument("--audio", action="store_true", help="also audit mix-crystal actor cues")
    args = parser.parse_args()
    try:
        binary = (args.binary / "Contents/MacOS/Silic2" if args.binary.suffix == ".app"
                  else args.binary)
        sha = hashlib.sha256(binary.read_bytes()).hexdigest()
        report = {"binary_sha256": sha, "seed": args.seed, "synthetic_input": True,
                  "repeat_identical": True if args.repeat else None}
        if not args.routes_only:
            report["flow"] = check_flow(args.cases / "rc-flow", sha)
        if args.audio:
            report["device_timeline"] = check_cues(args.cases / "mix-crystal", sha, args.seed)
        for name in ROUTES:
            report[name] = check_route(args.cases / name, name, sha, args.seed,
                                       args.repeat / name if args.repeat else None)
        print(json.dumps(report, indent=2))
    except (KeyError, OSError, StopIteration, TypeError, ValueError) as error:
        print(f"Crystal evidence check failed: {error}", file=sys.stderr)
        sys.exit(1)
