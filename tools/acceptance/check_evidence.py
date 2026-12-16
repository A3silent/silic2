#!/usr/bin/env python3
"""Audit actual runtime JSONL/CSV evidence; never substitutes for human playtests."""
import argparse
import csv
import hashlib
import json
import math
from pathlib import Path
import statistics
import sys


def require(condition, message):
    if not condition:
        raise ValueError(message)


def records(path):
    with path.open(encoding="utf-8") as stream:
        return [json.loads(line) for line in stream if line.strip()]


def configuration(rows, uncapped=False, resolution=(640, 400)):
    found = [r for r in rows if r.get("event") == "configuration"]
    require(len(found) == 1, "exactly one configuration record required")
    config = found[0]
    require(config.get("audio_available") is True, "real audio backend unavailable")
    require(config.get("synthetic_input") is True, "acceptance input must be labelled")
    require((config["internal_width"], config["internal_height"]) == resolution,
            "unexpected internal resolution")
    if uncapped:
        require(config.get("vsync") is False, "performance requires VSync off")
        require((config["logical_width"], config["logical_height"]) == (1280, 720),
                "performance requires 1280x720 logical window")
    return config


def restart_report(directory, resolution=(640, 400)):
    rows = records(directory / "restarts.jsonl")
    config = configuration(rows, resolution=resolution)
    before = [r for r in rows if r.get("event") == "before_reset"]
    reset = [r for r in rows if r.get("event") == "reset"]
    require(len(before) >= 50 and len(reset) == len(before) + 1,
            "need at least 50 runtime restarts plus initial clean state")
    require([r["cycle"] for r in before] == list(range(1, len(before) + 1)),
            "missing restart cycle")
    require(all(row["run_index"] == index for index, row in enumerate(reset, 1)),
            "missing, repeated or out-of-order reset")
    fields = ("entities", "hostile_projectiles", "player_projectiles", "impact_lights",
              "character_effects", "warnings", "voices", "stats_time", "stats_kills",
              "stats_shots", "stats_damage", "stats_hostile_shots", "stats_hostile_hits",
              "director_time", "environment_time")
    for row in reset:
        require(row.get("clean") is True, "runtime reported dirty reset")
        if config.get("ascension"):
            require(row.get("ascension_clean") is True, "leftover Ascension state")
        require(all(row.get(key) == 0 for key in fields), "nonzero/missing reset field")
        require(row.get("hp") == 100 and row.get("fatal_source") == "unknown",
                "player state not reset")
    for row in before:
        require(all(row.get(key, 0) > 0 for key in
                    ("entities", "hostile_projectiles", "player_projectiles", "voices",
                     "damage_taken", "stats_shots", "audio_frames")),
                "restart did not exercise live runtime state")
    require(any(r.get("warnings", 0) > 0 for r in before), "no active warning restart")
    progression = {}
    if config.get("ascension"):
        require(any(r["picks"] > 0 and r["specials"] > 0 for r in before),
                "no active build and special at restart")
        counters = ("picks", "pending", "shards", "cues", "specials", "xp", "progress_seconds")
        require(all(not r["draft"] and all(r[k] == 0 for k in counters) for r in reset)
                and len({r["charge"] for r in reset}) == 1, "upgrade leaked through reset")
        progression.update(start_charge=reset[0]["charge"],
                           with_augment=sum(r["picks"] > 0 for r in before),
                           with_loot=sum(r["shards"] > 0 for r in before))
    rss = [r["rss_bytes"] for r in reset[11:]]
    require(all(x > 0 for x in rss), "resident memory measurements unavailable")
    # Report the trend for inspection; do not invent an acceptance limit absent
    # from the plan or claim a statistical proof of no leaks from one short run.
    mean_x = (len(rss) - 1) / 2
    mean_y = statistics.mean(rss)
    slope = sum((i - mean_x) * (y - mean_y) for i, y in enumerate(rss)) / sum(
        (i - mean_x) ** 2 for i in range(len(rss)))
    return {"configuration": config, "restarts": len(before), "all_resets_clean": True,
            **progression,
            "warning_cycles": sum(r.get("warnings", 0) > 0 for r in before),
            "last_50_resets_rss_min": min(reset_row["rss_bytes"] for reset_row in reset[-50:]),
            "last_50_resets_rss_max": max(reset_row["rss_bytes"] for reset_row in reset[-50:]),
            "post_warmup_rss_min": min(rss), "post_warmup_rss_max": max(rss),
            "post_warmup_rss_last_minus_first": rss[-1] - rss[0],
            "post_warmup_rss_slope_bytes_per_cycle": round(slope, 2)}


def performance_report(directory, mode, resolution=(640, 400), crystal=False):
    rows = records(directory / f"{mode}.jsonl")
    config = configuration(rows, uncapped=True, resolution=resolution)
    reported = [r for r in rows if r.get("event") == "performance"]
    expected = 3 if mode == "performance" else 1
    require(len(reported) == expected, f"need {expected} completed measurement records")
    require([row["run"] for row in reported] == list(range(1, expected + 1)),
            "duplicated or out-of-order performance runs")
    summary = []
    # Source: AudioSystem::SampleRate. This measures callback progress, not
    # audibility. An inactive device can otherwise pass a single >0 check.
    rate = 48000
    resumes = [r for r in rows if r.get("event") == "synthetic_resume"]
    if crystal and mode == "performance" and "ascension" in config:
        for r in resumes:
            require(1 <= r["run"] <= expected and r["paused_wall_seconds"] >= 0 and
                    r["combat_seconds"] >= 0 and r["audio_frames"] >= 0,
                    "invalid pause/resume evidence")
    for result in reported:
        with (directory / f"frames-{mode}-{result['run']}.csv").open() as stream:
            frames = []
            for index, row in enumerate(csv.DictReader(stream)):
                require(int(row["frame"]) == index, "missing, repeated or out-of-order frame")
                frames.append(float(row["wall_clock_ms"]))
        require(len(frames) == result["frames"] and len(frames) > 100,
                "missing or incomplete raw frame evidence")
        require(all(math.isfinite(x) and x >= 0 for x in frames), "invalid frame time")
        ordered = sorted(frames)
        p95, p99 = [ordered[int((len(ordered) - 1) * q)] for q in (.95, .99)]
        streak = longest = 0
        for value in frames:
            streak = streak + 1 if value > 50 else 0
            longest = max(longest, streak)
        require(p95 <= 20 and p99 <= 33.3 and longest < 3, "frame-time gate failed")
        require(result["passed"] and longest == result["longest_over_50ms"],
                "long frames disagree with runtime")
        require(abs(p95 - result["p95_ms"]) < .01 and abs(p99 - result["p99_ms"]) < .01,
                "reported percentiles do not match raw CSV")
        # The runtime writes the CSV at six significant digits.
        require(math.isclose(ordered[-1], result["max_ms"], abs_tol=.001, rel_tol=1e-5),
                "reported maximum does not match raw CSV")
        require(result.get("audio_frames", 0) > 0, "audio callback did not advance")
        minimum = (210 if crystal else 90) if mode == "performance" else 25
        require(result["combat_seconds"] >= minimum,
                "run too short for this acceptance mode")
        elapsed = result["audio_frames"] / rate
        gap = result["combat_seconds"] - elapsed
        if crystal and "ascension" in config:
            # A generous one-second tolerance covers startup and callback buffers.
            # Long focus pauses must stop both clocks in the post-RC4 runtime.
            require(gap < 1, "callback stopped advancing during measured combat")
        summary.append({"run": result["run"], "combat_seconds": result["combat_seconds"],
                        "frames": len(frames), "median_ms": statistics.median(ordered),
                        "p95_ms": p95, "p99_ms": p99, "over_50ms": sum(t > 50 for t in ordered),
                        "rss_bytes": result["rss_bytes"], "audio_frames": result["audio_frames"],
                        "callback_seconds": round(elapsed, 5), "combat_minus_audio_s": round(gap, 5),
                        "max_ms": max(frames), "longest_over_50ms": longest})
    runs = records(directory / "runs.jsonl")
    if crystal:
        require(runs and all("crystal" in r.get("content_version", "") for r in runs),
                "expected a Crystal survival recording")
    if mode == "performance":
        if crystal:
            # This is the director's existing 210-second observation window.
            # Endless sessions never end with the finite room-clear event.
            complete = [r for r in runs if r.get("run_time", 0) >= 210]
            require([r["reason"] for r in complete] == ["restarted", "restarted", "quit"],
                    "three full Crystal observation windows required")
            if config.get("ascension"):
                require(all(r["ascension"]["picks"] and r["ascension"]["specials"]
                            for r in complete), "Ascension load missing from timed runs")
        else:
            complete = [r for r in runs if r.get("reason") == "completed"]
            require(len(complete) == 3, "three complete combat runs required")
        require(all(r.get("synthetic_input") is True and r.get("acceptance_mode") == mode
                    and r.get("seed") == 42 and r.get("content_version") for r in complete),
                "run context missing or incorrect")
    else:
        load = [r for r in rows if r.get("event") == "stress_load"]
        require(len(load) == 1 and all(load[0].get(k) == v for k, v in
                {"chasers": 18, "sentries": 3, "hostile_projectiles": 32,
                 "environment_particles": 2000}.items()), "stress load incomplete")
        if crystal:
            update_count = load[0].get("updated_frames", 0)
            require(load[0].get("passed") is True and load[0].get("extra_chasers", 0) >= 8 and
                    update_count == load[0].get("rendered_frames") and
                    update_count >= summary[0]["frames"], "stress load not sustained per frame")
        return {"configuration": config, "runs": summary, "load": load[0], "resumes": resumes}
    return {"configuration": config, "runs": summary, "resumes": resumes}


def offscreen_report(directory, mode, report):
    """Reconcile hidden-window coverage with the same frame and audio budgets."""
    rows = records(directory / f"{mode}.jsonl")
    config = report["configuration"]
    if (directory / "session.json").is_file():
        session = json.loads((directory / "session.json").read_text())
        require(session["exit_code"] == 0 and not session["issues"] and
                session["binary_sha256"] == (directory / "binary.sha256").read_text().strip() and
                session["records"] == len(rows), "failed or incomplete launcher session")
    require(not any(r.get("event") == "synthetic_resume" for r in rows),
            "unexpected focus transition in hidden window")
    require(config["window_visible"] is False and not config["vsync"] and
            config["framebuffer_width"] > 0 and config["framebuffer_height"] > 0 and
            all(config[k].strip() for k in ("gl_renderer", "gl_vendor", "gl_version")),
            "missing hidden OpenGL context")
    trace = [r for r in rows if r.get("event") == "offscreen_coverage"]
    ids = {"performance": [1, 2, 3], "stress": [1], "restarts": [0]}[mode]
    require([r["run"] for r in trace] == ids, "incomplete offscreen records")
    for row in trace:
        require(row["mode"] == mode and row["passed"] is True and
                row["audio_available"] is True and row["window_visible"] is False and
                row["updated_frames"] == row["rendered_frames"] == row["swapped_frames"] > 0,
                "offscreen run missed simulation, rendering, swap or audio")
        if mode == "restarts":
            require(row["updated_frames"] >= report["restarts"] and
                    row["captured_frames"] == row["measured_frames"] == 0,
                    "incorrect restart frames")
            continue
        run = report["runs"][row["run"] - 1]
        require(row["measured_frames"] == run["frames"] and
                abs(row["audio_frames"] - run["audio_frames"]) < 48000 and
                abs(run["combat_minus_audio_s"]) < 1, "inconsistent frame or callback count")
        if mode == "performance":
            require(row["swapped_frames"] == run["frames"] and row["captured_frames"] == 0,
                    "missing frames or readback during performance run")
        else:
            require(row["swapped_frames"] == report["load"]["rendered_frames"] and
                    row["captured_frames"] == 1 and row["swapped_frames"] == run["frames"] + 1,
                    "missing stress check")
    transitions = [r for r in rows if r.get("event") == "offscreen_transition"]
    chain = [(1, 2), (2, 3), (3, 0)] if mode == "performance" else []
    require([(r["run"], r["next_run"]) for r in transitions] == chain,
            "incomplete transition timing")
    for r in transitions:
        require(all(math.isfinite(r[k]) and r[k] >= 0 for k in
                    ("record_ms", "restart_ms", "wall_clock_ms")) and
                r["record_ms"] + r["restart_ms"] <= r["wall_clock_ms"] + .001,
                "invalid bookkeeping time")
    report["offscreen_coverage"] = trace
    if transitions:
        report["offscreen_transitions"] = transitions


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--restarts", type=Path, required=True)
    parser.add_argument("--performance", type=Path, required=True)
    parser.add_argument("--stress", type=Path, required=True)
    parser.add_argument("--binary", type=Path,
                        default=Path(__file__).resolve().parents[2] / "silic2-release")
    parser.add_argument("--legacy-resolution", action="store_true",
                        help="verify pre-fisheye 320x200 records instead of the 640x400 build")
    parser.add_argument("--crystal", action="store_true",
                        help="check endless Crystal's three 210s windows and the full synthetic load")
    parser.add_argument("--ascension", action="store_true",
                        help="check the same Crystal budgets with Ascension progression enabled")
    parser.add_argument("--offscreen-benchmark", action="store_true",
                        help="require marked, hidden-window Crystal benchmark records")
    args = parser.parse_args()
    try:
        directories = (args.restarts, args.performance, args.stress)
        hashes = [(directory / "binary.sha256").read_text().split()[0]
                  for directory in directories]
        require(len(set(hashes)) == 1, "acceptance modes used different binaries")
        binary = args.binary
        resolution = (320, 200) if args.legacy_resolution else (640, 400)
        require(hashlib.sha256(binary.read_bytes()).hexdigest() == hashes[0],
                "current Release binary differs from acceptance evidence")
        crystal = args.crystal or args.ascension
        report = {"restarts": restart_report(args.restarts, resolution),
                  "performance": performance_report(args.performance, "performance", resolution, crystal),
                  "stress": performance_report(args.stress, "stress", resolution, crystal),
                  "release_sha256": hashes[0],
                  "evidence_directories": [str(path) for path in directories],
                  "human_playtest": "pending; not measured by this tool"}
        for mode, path in zip(("restarts", "performance", "stress"), directories):
            config = report[mode]["configuration"]
            require(config.get("ascension", False) is args.ascension,
                    f"wrong game mode for {mode}")
            require(config.get("offscreen_benchmark", False) is args.offscreen_benchmark,
                    f"wrong benchmark window mode for {mode}")
            if args.offscreen_benchmark:
                require(crystal and not args.legacy_resolution, "expected current Crystal build")
                offscreen_report(path, mode, report[mode])
        if args.offscreen_benchmark:
            variants = {tuple(report[mode]["configuration"][k] for k in
                              ("gl_renderer", "gl_version", "framebuffer_width", "framebuffer_height"))
                        for mode in ("restarts", "performance", "stress")}
            require(len(variants) == 1, "benchmark renderers or framebuffer sizes differ")
    except (ValueError, KeyError, OSError, TypeError) as error:
        print(f"Evidence check failed: {error}", file=sys.stderr)
        return 1
    print(json.dumps(report, indent=2, ensure_ascii=False))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
