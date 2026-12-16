#!/usr/bin/env python3
"""Run Silic2's own acceptance modes serially in fresh, isolated directories."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys
import time

CRYSTAL = "starry_crystal_arena"
ASCENSION_TIMING = {f"ascension-{mode}": mode for mode in ("performance", "restarts", "stress")}

# mode, map (empty = default), optional window size, real-time audio seconds
CASES = {
    "crystal": ("screenshots", CRYSTAL, (), 0),
    "small-crystal": ("screenshots", CRYSTAL, (800, 600), 0),
    "wide": ("screenshots", CRYSTAL, (1260, 540), 0),
    "compact": ("screenshots", CRYSTAL, (640, 480), 0),
    "portrait": ("screenshots", CRYSTAL, (540, 720), 0),
    "minimum": ("screenshots", CRYSTAL, (320, 320), 0),
    "mix": ("flow", CRYSTAL, (), 12),
    "mix-crystal": ("crystal-ads", CRYSTAL, (960, 600), 240),
    "journey": ("rc-flow", CRYSTAL, (), 180),
    **{mode: (mode, CRYSTAL, (), 0) for mode in ("performance", "restarts", "stress",
       "camera-lean", "rifle-ads", "spatial-combat", "flow", "rc-flow")},
    **{f"crystal-{route}": (f"crystal-{route}", CRYSTAL, (960, 600), 0)
       for route in ("center", "outer", "ads", "horde")},
    "ascension-flow": ("ascension-flow", CRYSTAL, (), 0),
    **{f"ascension-{layout}": ("ascension-flow", CRYSTAL, size, 0) for layout, size in
       (("small", (800, 600)), ("wide", (1260, 540)), ("compact", (640, 480)),
        ("portrait", (540, 720)), ("minimum", (320, 320)))},
    **{f"ascension-{route}": (f"ascension-{route}", CRYSTAL, (960, 600), 0)
       for route in ("needler", "scatter", "rail", "horde")},
    **{f"ascension-{route}": (f"ascension-{route}", CRYSTAL, (), 0)
       for route in ("wake", "break", "jump")},
    **{f"mix-{route}": (f"ascension-{route}", CRYSTAL, (), 18)
       for route in ("wake", "break", "jump")},
    **{f"alternate-{route}": (f"ascension-{route}", CRYSTAL, (960, 600), 0)
       for route in ("needler", "scatter", "rail")},
    "mix-offers": ("ascension-flow", CRYSTAL, (), 180),
    **{f"mix-{route}": (f"ascension-{route}", CRYSTAL, (960, 600), 240)
       for route in ("needler", "scatter", "rail")},
    **{f"mix-alternate-{route}": (f"ascension-{route}", CRYSTAL, (960, 600), 240)
       for route in ("needler", "scatter", "rail")},
    **{name: (mode, CRYSTAL, (), 0) for name, mode in ASCENSION_TIMING.items()},
}


def execute(target, root, name, seed, restart_cycles=50, offscreen_benchmark=False):
    mode, scene, size, recording = CASES[name]
    out = root / name
    out.mkdir(parents=True)
    bundle = target.suffix == ".app"
    exe = target / "Contents/MacOS/Silic2" if bundle else target
    assets = target / "Contents/Resources" if bundle else target.parent
    # Bundles start away from both their assets and the source tree.
    cwd = out / "empty cwd" if bundle else assets
    if bundle:
        cwd.mkdir()
    home = out / "home"
    home.mkdir()
    command = [str(exe)]
    if scene and not bundle:
        command.append(str(assets / f"res/maps/{scene}.json"))
    command += ["--seed", str(seed), "--acceptance", mode, "--output", str(out),
                "--vsync", "on" if recording else "off"]
    ascension = name in ASCENSION_TIMING or mode.startswith("ascension-")
    if name in ASCENSION_TIMING:
        command.append("--ascension")
    if offscreen_benchmark:
        command.append("--offscreen-benchmark")
    if name.startswith(("alternate-", "mix-alternate-")):
        command.append("--alternate-build")
    if size:
        command += ["--width", str(size[0]), "--height", str(size[1])]
    if recording:
        command += ["--capture-audio", str(recording)]
    if mode == "restarts":
        command += ["--restart-cycles", str(restart_cycles)]
    identity = hashlib.sha256(exe.read_bytes()).hexdigest()
    (out / "binary.sha256").write_text(identity + "\n")
    timeout = max(1050, restart_cycles * 2) if mode == "restarts" else 1050
    start = time.monotonic()
    print(f"Starting {name} ({identity[:12]})", flush=True)
    with (out / "console.log").open("wb") as log:
        launched = time.time_ns()
        try:
            rc = subprocess.run(command, cwd=cwd, env=dict(os.environ, HOME=str(home)),
                                stdout=log, stderr=subprocess.STDOUT, timeout=timeout).returncode
        except subprocess.TimeoutExpired:
            rc = 124
    elapsed = round(time.monotonic() - start, 3)
    issues = []
    if rc:
        issues.append(f"process exited {rc}")
    lines = []
    events = out / f"{mode}.jsonl"
    if events.is_file():
        try:
            for line in events.read_text().splitlines():
                if line:
                    lines.append(json.loads(line))
        except (UnicodeDecodeError, json.JSONDecodeError):
            issues.append("unreadable or incomplete benchmark log")
    if not lines or lines[0].get("audio_available") is not True:
        issues.append("missing configuration or audio backend")
    elif lines[0].get("ascension", False) is not ascension:
        issues.append("unexpected Crystal rule set")
    elif lines[0].get("offscreen_benchmark", False) is not offscreen_benchmark:
        issues.append("unexpected benchmark window mode")
    console = (out / "console.log").read_text(errors="replace")
    if "ERROR::SHADER" in console or "ERROR::PROGRAM" in console:
        issues.append("shader compilation or link error")
    if any(event.get("passed") is False for event in lines):
        issues.append("failed runtime assertion")
    if mode == "restarts":
        resets = [row for row in lines if row.get("event") == "reset"]
        if len(resets) != restart_cycles + 1 or not all(r.get("clean") for r in resets):
            issues.append("incomplete or dirty full restart")
    if recording and (not (out / "mix.wav").exists() or not (out / "mix.wav.jsonl").exists()):
        issues.append("missing audio recording or event timeline")
    if hashlib.sha256(exe.read_bytes()).hexdigest() != identity:
        issues.append("binary changed during validation")
    report = {"case": name, "synthetic_input": True, "wall_seconds": elapsed,
              "binary_sha256": identity, "arguments": command[1:], "issues": issues,
              "exit_code": rc, "records": len(lines)}
    if mode in ("rc-flow", "ascension-flow"):
        # The script requests its first post-HUD capture on frame zero. This
        # estimate includes process launch, GPU readback and writing the PPM.
        ready = out / ("asc-ready.ppm" if ascension else "rc-ready-crystal.ppm")
        if ready.is_file():
            report["first_ready_capture_ms"] = round((ready.stat().st_mtime_ns - launched) / 1e6, 2)
        else:
            issues.append("no first-frame Crystal capture")
    if bundle:
        report["bundle_id"] = json.loads((assets / "build.json").read_text())["id"]
        if any(cwd.iterdir()):
            issues.append("wrote files in empty launch directory")
        if mode in ("rc-flow", "ascension-flow"):
            paths = {shader for line in console.splitlines()
                     if line.startswith("Successfully loaded shaders: ")
                     for shader in line.split(": ", 1)[1].split(", ")}
            if paths != {str(p.relative_to(assets)) for p in (assets / "res/shaders").iterdir()}:
                issues.append("Crystal did not load exactly the bundled shaders")
    (out / "session.json").write_text(json.dumps(report, indent=2) + "\n")
    print(name, f"{elapsed}s", f"{len(lines)} records", issues or "OK", flush=True)
    return not issues


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("target", type=Path, help=".app or local development executable")
    parser.add_argument("output", type=Path, help="parent folder for fresh case directories")
    parser.add_argument("cases", choices=CASES, nargs="+")
    parser.add_argument("--seed", default=42, type=int)
    parser.add_argument("--restart-cycles", default=50, type=int,
                        help="number of full restart cycles, 50 to 1000")
    parser.add_argument("--offscreen-benchmark", action="store_true",
                        help="hidden real-time Crystal benchmarks only, no desktop presentation")
    args = parser.parse_args()
    if args.offscreen_benchmark and any(CASES[c][0] not in ASCENSION_TIMING.values()
                                        for c in args.cases):
        parser.error("--offscreen-benchmark only supports performance, stress and restarts")
    if not 50 <= args.restart_cycles <= 1000:
        parser.error("restart cycles must be in 50..1000")
    if not 0 <= args.seed < 2**64:
        parser.error("seed must be an unsigned 64-bit integer")
    root = args.output.resolve()
    if len(set(args.cases)) != len(args.cases) or any((root / c).exists() for c in args.cases):
        parser.error("choose unique, unused case directories to preserve previous evidence")
    results = [execute(args.target.resolve(), root, name, args.seed, args.restart_cycles,
                       args.offscreen_benchmark)
               for name in args.cases]
    return 0 if all(results) else 1


if __name__ == "__main__":
    sys.exit(main())
