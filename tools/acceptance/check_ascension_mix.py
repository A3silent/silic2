#!/usr/bin/env python3
"""Compare a real-time Crystal device recording with its game events and inputs."""
import argparse
from collections import Counter
import hashlib
import json
from pathlib import Path
import sys

from check_ascension import check_case
from check_crystal import WARN_CLIPS
from check_evidence import records, require
from run_local import CASES

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from audio.check_capture import inspect


WINDUP = {key: [name] for key, name in WARN_CLIPS.items()}
WINDUP.update(spawner=["asc_spawner_core"], anchor=["asc_anchor_cast", "asc_anchor_lock"],
              harrier=["asc_harrier_wing"], hatchling=["asc_hatchling_tell"])
RELEASE = dict(spawner="asc_spawner_open", anchor="asc_anchor_pulse",
               harrier="asc_harrier_dive", hatchling="asc_hatchling_bite")
ACTORS = ({clip for clips in WINDUP.values() for clip in clips} | set(RELEASE.values()) |
          {"hound_dash", "ray_sweep", "censer_burst", "censer_break", "asc_interrupt", "asc_hatch"})
EMITTERS = {
    "needler": ("asc_needler", "asc_needle_fan"),
    "scatter_cannon": ("asc_scatter", "asc_scatter_focus"),
    "rail_lance": ("asc_rail_pierce", "asc_rail_shift"),
}


def actor_starts(combat):
    for e in combat:
        kind, enemy = e["event"], e["type"]
        if kind == "spawn" and enemy == "hatchling":
            clips = ["asc_hatch"]
        elif kind == "windup":
            clips = WINDUP[enemy]
        elif kind == "release":
            clips = [RELEASE.get(enemy, e["attack"])]
        elif kind == "interrupt":
            clips = ["censer_break" if enemy == "hanging_censer" else "asc_interrupt"]
        else:
            continue
        for clip in clips:
            yield clip, e["id"] | 0x80000000


def match_cues(folder, loadout):
    """Verify identity, order and routing. Short recurring cues can be coalesced."""
    expected = list(actor_starts(records(folder / "combat-events.jsonl")))
    cues = records(folder / "ascension-events.jsonl")
    steps = Counter(e["event"] for e in cues)
    events = records(folder / "mix.wav.jsonl")
    sample_rate = events[0]["sample_rate"]
    spatial, layers = [], []
    clips, omitted, stolen = Counter(), Counter(), Counter()
    heat, burns = [], []
    for row in events[1:]:
        kind = row["event"]
        clip = Path(row.get("clip", "")).stem
        if kind == "drop":
            omitted[clip] += 1
        if kind == "steal":
            stolen[clip] += 1
        if kind in ("layer_in", "layer_out"):
            require(clip == "asc_eclipse_layer", "wrong Eclipse layer")
            layers.append("eclipse_" + kind[6:])
        if kind not in ("play", "retrigger"):
            continue
        clips[clip] += 1
        if clip == "asc_overheat":
            heat.append(row["frame"])
        elif clip == "asc_burn":
            burns.append(row["frame"])
        if clip in ACTORS:
            require(row["spatial"] and -1 <= row["initial_pan"] <= 1, f"bad routing of {clip}")
            spatial.append((clip, row["source"]))
    for i, (want, got) in enumerate(zip(expected, spatial)):
        require(want == got, f"{folder.name} at actor cue {i}: expected {want}, received {got}")
    require(len(expected) == len(spatial), "missing or unexpected actor cue")
    warnings = {clip for clips in WINDUP.values() for clip in clips}
    require(not warnings.intersection(omitted) and not warnings.intersection(stolen),
            "attack warning lost to voice limit")
    require(layers == [e["event"] for e in cues if e["event"] in ("eclipse_in", "eclipse_out")],
            "Eclipse layer diverged from outer ring activation")
    primary, special = EMITTERS[loadout]
    require(0 < clips[primary] <= steps["primary"] and
            clips[special] == steps["special"] > 0, "incorrect first-person sounds")
    if loadout != "needler":
        charge = "asc_rail_charge" if loadout == "rail_lance" else "asc_scatter_charge"
        require(clips[primary] == steps["primary"] and clips[charge] == steps["windup"] > 0,
                "charge/release sequence incomplete")
    for event, sound in (("bank", "asc_bank"), ("pick", "asc_pick"), ("warning", "asc_overheat"),
                         ("burn", "asc_burn")):
        require(steps[event] == clips[sound], f"unexpected count for {sound}")
    require(not (clips["player_shot"] or clips["crystal_player_shot"]), "legacy shot in Ascension")
    require(clips["crystal_ambience"] > 0, "missing Crystal ambience")
    report = {"actor_starts": len(spatial), "matched_by_clip": Counter(k for k, _ in spatial),
              "primary_emissions": steps["primary"], "primary_starts": clips[primary],
              "special_starts": clips[special], "layers": layers, "stolen": stolen, "dropped": omitted}
    if burns:
        require(len(burns) == len(heat) == 1, "expected a single overheat in the control test")
        report["warning_to_burn_s"] = (burns[0]-heat[0])/sample_rate
    return report


def audit(target, folder, seed, clips):
    name = folder.name
    mode, _, _, duration = CASES[name]
    require(mode.startswith("ascension-") and duration, "expected an Ascension mix case")
    bundle = target.suffix == ".app"
    exe = target / "Contents/MacOS/Silic2" if bundle else target
    assets = target / "Contents/Resources" if bundle else exe.parent
    digest = hashlib.sha256(exe.read_bytes()).hexdigest()
    rules = json.loads((assets / "res/gameplay/crystal_ascension.json").read_text())
    result = check_case(folder, mode, digest, seed, rules)
    rows = records(folder / f"{mode}.jsonl")
    require(any(r["event"] == "audio_capture" and r["saved"] for r in rows), "no capture")
    data = inspect(argparse.Namespace(wav=folder / "mix.wav", device=True,
                                     allow_truncated=False, expect=["pause", "resume"], clips=clips))
    pairing = match_cues(folder, result.get("loadout", "needler"))
    if "redline" in result:
        require(abs(pairing["warning_to_burn_s"]-rules["effects"]["warningTime"]) <= .1,
                "overheat sound not in time with the burn")
    if "run_time" in result:
        require(data["seconds"] >= result["run_time"]-.2 and data["played"]["transform"] == 1,
                "incomplete real-time route or missed transformation")
    return {"case": name, "seed": seed, "binary_sha256": digest,
            "device": data, "paired": pairing}


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("target", type=Path, help=".app or executable")
    parser.add_argument("folder", type=Path, help="individual mix-* output from run_local.py")
    parser.add_argument("--seed", type=int, default=42)
    parser.add_argument("--clips", type=Path, help="save excerpts for listening")
    args = parser.parse_args()
    try:
        print(json.dumps(audit(args.target, args.folder, args.seed, args.clips), indent=2))
    except (KeyError, OSError, StopIteration, TypeError, ValueError) as error:
        sys.exit(f"Ascension device check failed: {error}")
