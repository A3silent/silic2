#!/usr/bin/env python3
"""Reconcile Crystal Ascension's fixed-step route, reward, combat and result records.

Use run_local.py for actual playback. A protected crowd observation is always
separate from a normal-damage route. This tool cannot assess player intent.
"""
import argparse
from collections import Counter, defaultdict
import hashlib
import json
from pathlib import Path
import sys

from check_crystal import DAMAGE_SOURCES, WARN_SECONDS, load
from check_evidence import records, require
from check_riftspine import reconcile as check_crossings
from run_local import CASES

LOADOUTS = {"needler": "needler", "scatter": "scatter_cannon", "rail": "rail_lance"}
INTRO = {"spawner": 12, "anchor": 34, "harrier": 76}
WARN = dict(WARN_SECONDS, spawner=1.5, anchor=1.35, harrier=.85, hatchling=.4)
SOURCE = dict(DAMAGE_SOURCES, anchor="anchor_pulse", harrier="harrier_dive",
              hatchling="hatchling_bite")
LOOT = dict(chaser=1, hatchling=1, sentry=2, fork_hound=2, harrier=2, anchor=3,
            veil_ray=3, hanging_censer=4, spawner=4)


def audit_offers(cards, weapon, picks, offers):
    require(len(offers) == len(set(offers)) == 3, "need three distinct offers")
    tags = set(weapon["tags"])
    active = set(picks) | set(offers)
    for key in offers:
        item = cards[key]
        require(picks.count(key) < item["maxLevel"], "offered a max-level card")
        require(not item["requiresAny"] or tags.intersection(item["requiresAny"]),
                "loadout cannot use this augment")
    for key in active:
        require(not active.intersection(cards[key]["conflicts"]), "incompatible cards")
    require(any(tags.intersection(cards[key]["tags"]) and
                (len(picks) >= 2 or cards[key]["core"]) for key in offers),
            "no matching build option")


def progression(run, cues, rules, *, detailed):
    cards = {item["id"]: item for item in rules["cards"]}
    weapon = next(w for w in rules["emitters"] if w["id"] == run["loadout"])
    summary = run["ascension"]
    picks, earned, hand = [], [], []
    last_id = last_t = redraws = 0
    opened_at = None
    uses = Counter()
    counts = Counter()
    charge = rules["startCharge"]
    xp = 0
    due = []
    healed = burned = 0
    warning = None
    for i, event in enumerate(cues):
        kind, t = event["event"], event["seconds"]
        require(last_id < event["id"] and last_t <= t < run["run_time"] + .002 and
                event["seed"] == run["seed"] and event["loadout"] == run["loadout"],
                "mixed, repeated or out-of-order ability events")
        if detailed:
            require(event["id"] == last_id + 1, "missing ability event")
            if kind == "special":
                require(event["value"] == weapon["cost"] and charge >= weapon["cost"],
                        "incorrect cost or unavailable special")
                charge -= weapon["cost"]
            elif kind in ("pickup", "slide_pickup"):
                require(event["value"] in (1, 2, 3, 4), "bad pickup quantity")
                charge = min(rules["maxCharge"], charge + event["value"])
                xp += rules["shardXp"] * event["value"]
            elif kind == "drop":
                require(event["value"] in LOOT.values(), "bad drop quantity")
                xp += rules["killXp"]
            elif kind == "primary":
                require(event["value"] == weapon["primary"]["count"], "wrong primary pattern")
            elif kind == "heal":
                require(0 < event["value"] <= rules["effects"]["heal"] * picks.count("blood_pickup"),
                        "impossible recovery")
                healed += event["value"]
            elif kind == "warning":
                require("redline" in picks and event["value"] == rules["effects"]["warningTime"],
                        "invalid heat warning")
                warning = t
            elif kind == "burn":
                require(warning is not None and
                        abs(t-warning-rules["effects"]["warningTime"]) <= .036 and
                        event["value"] == rules["effects"]["burnDamage"], "burn without warning")
                burned += event["value"]
                warning = t
            if event["augment"] and kind != "pick":
                require(event["augment"] in picks, "effect before selecting its augment")
            # Cue fields reflect the state at dispatch. A kill can issue a reward
            # immediately before its drop in the same frame, and several pickups
            # can share a timestamp. Reconcile only at the end of the frame.
            while len(due) < len(rules["xp"]) and xp >= rules["xp"][len(due)]:
                due.append(t)
            if i + 1 == len(cues) or cues[i+1]["seconds"] != t:
                require(event["charge"] == charge, "charge disagrees with the action log")
        last_id, last_t = event["id"], t
        uses[kind] += 1
        if opened_at is not None:
            require(t == opened_at and kind in ("bank", "pick", "reroll"),
                    "simulation advanced during draft")
        if kind == "reward":
            require(len(earned) < len(rules["seconds"]) and
                    t <= rules["seconds"][len(earned)] + .05 and
                    event["value"] == len(earned) + 1 - len(picks),
                    "late, duplicate or miscounted reward")
            earned.append(t)
        if kind in ("open", "reroll", "bank", "pick"):
            require(len(earned) > len(picks), "draft without a reward")
            new_hand = event["offered"]
            audit_offers(cards, weapon, picks, new_hand)
            if kind == "open":
                require(opened_at is None and (not hand or hand == new_hand), "changed banked hand")
                opened_at, hand = t, new_hand
            else:
                require(opened_at is not None, "draft action outside draft")
                if kind == "reroll":
                    require(not redraws and not set(hand).intersection(new_hand), "invalid redraw")
                    redraws, hand = 1, new_hand
                else:
                    require(hand == new_hand, "wrong draft resolved")
                    if kind == "pick":
                        require(event["picked"] in hand and event["augment"] == event["picked"] and
                                event["value"] == picks.count(event["picked"]) + 1,
                                "selected card not offered or wrong level")
                        picks.append(event["picked"])
                        hand = []
                    opened_at = None
            require(event["picks"] == len(picks) and event["pending"] == len(earned)-len(picks)
                    and event["rerolls"] == redraws, "incorrect draft counters")
        if kind in ("drop", "pickup", "slide_pickup"):
            counts[kind] += event["value"]
    require(0 <= summary["charge"] <= rules["maxCharge"] and
            summary["rerolls"] == redraws and len(picks) == summary["picks"] and
            picks == summary["choices"] and summary["pending"] == len(earned)-len(picks),
            "selected build does not match run end")
    effects = summary["effects"]
    require(set(effects) == set(cards) and all(e["level"] == picks.count(k)
            for k, e in effects.items()), "effect levels disagree with chosen cards")
    for key, e in effects.items():
        for stat in ("triggers", "damage", "kills"):
            require(e[stat] >= 0 and (key in picks or not e[stat]), "unowned or negative effect")
    shards = summary["shards"]
    require(0 <= shards["slide_collected"] <= shards["collected"] and
            min(shards.values()) >= 0 and shards["dropped"] ==
            shards["collected"] + shards["expired"] + shards["live"], "lost or copied shards")
    if detailed:
        require(xp == summary["xp"], "incorrect XP from drops or pickups")
        for index, when in enumerate(earned):
            deadline = rules["seconds"][index]
            if index < len(due) and due[index] < deadline:
                require(when == due[index], "reward did not coincide with its XP threshold")
            else:
                require(abs(when - deadline) <= .035, "reward did not coincide with its timer")
        special_shots = uses["special"] if weapon["special"]["count"] else 0
        require(charge == summary["charge"] and
                uses["primary"] + special_shots == run["shots_fired"], "unbalanced charge or shots")
        require(abs(healed-summary["healed"]) < .01 and
                abs(summary["healed"]-run["healing_received"]) < .01,
                "healing not reflected in HP")
        # The last burn can be clamped to the few HP still available.
        require((abs(burned-summary["self_damage"]) < .01 or
                 (run["fatal_source"] == "self_damage" and
                  0 < burned-summary["self_damage"] < rules["effects"]["burnDamage"])) and
                abs(summary["self_damage"]-run["damage_by_source"]["self_damage"]) < .01,
                "wrong self-damage total")
        require(uses["drop"] == run["kills"] and shards["dropped"] ==
                sum(run["kills_by_type"][enemy] * count for enemy, count in LOOT.items()),
                "incorrect loot for enemies defeated")
        require(uses["special"] == summary["specials"] and counts["drop"] == shards["dropped"] and
                counts["slide_pickup"] == shards["slide_collected"] and
                counts["pickup"] + counts["slide_pickup"] == shards["collected"],
                "action receipts disagree with summary")
    require(summary["xp"] == run["kills"] * rules["killXp"] +
            shards["collected"] * rules["shardXp"], "incorrect XP")
    for index, (xp, seconds) in enumerate(zip(rules["xp"], rules["seconds"])):
        # The simulation uses double time. The HUD clock is a float rounded
        # to milliseconds in run_end, so allow one frame at a threshold.
        if summary["xp"] >= xp or run["run_time"] > seconds + .05:
            require(index < len(earned), "missing earned reward")
        elif run["run_time"] < seconds - .05:
            require(index >= len(earned), "unearned reward")
    return {"earned_at_s": earned, "choices": picks, "redraws": redraws,
            "banked": uses["bank"], "shards": shards, "specials": summary["specials"],
            "effects": {k: v for k, v in effects.items() if k in picks}}


def threats(run, events):
    actors, winding, released, first = {}, {}, {}, {}
    created, first_tell, seen = {}, {}, set()
    born, kills, hits, breaks = Counter(), Counter(), Counter(), Counter()
    warnings = defaultdict(list)
    last_t = 0
    last_hit = None
    for event in events:
        kind, actor, enemy, t = (event[k] for k in ("event", "id", "type", "seconds"))
        require(event["seed"] == run["seed"] and event["mode"] == run["acceptance_mode"]
                and last_t <= t < run["run_time"] + .002, "mixed combat events")
        last_t = t
        if kind == "spawn":
            require(actor not in actors and enemy in set(WARN) | {"chaser", "sentry"},
                    "repeated actor or unknown type")
            if enemy in INTRO:
                require(t >= INTRO[enemy] - .04, "new enemy appeared early")
            if enemy == "chaser":
                require(t < 180, "new pursuit in overrun")
            first.setdefault(enemy, t)
            actors[actor] = enemy
            created[actor] = t
            born[enemy] += 1
            continue
        require(actors.get(actor) == enemy, "unknown actor or changed type")
        if kind == "first_threat":
            require(actor not in first_tell and abs(event["value"] - (t-created[actor])) < .003,
                    "incorrect or repeated first tell")
            first_tell[actor] = t
        elif kind == "windup":
            require(actor not in winding and enemy in WARN, "unresolved warning")
            require(actor in seen or first_tell.get(actor) == t, "missing first warning")
            seen.add(actor)
            winding[actor] = t
        elif kind == "release":
            require(actor in winding, "release without warning")
            delta = t - winding.pop(actor)
            require(abs(WARN[enemy] - delta) <= 1/30 + .002, f"wrong {enemy} warning {delta}")
            warnings[enemy].append(round(delta * 30))
            released[actor] = t
        elif kind == "interrupt":
            require(enemy in ("spawner", "harrier", "hanging_censer") and actor in winding,
                    "invalid interrupt")
            del winding[actor]
            breaks[enemy] += 1
        elif kind in ("killed", "killed_during_windup"):
            if kind == "killed_during_windup":
                require(actor in winding, "windup kill without a warning")
            kills[enemy] += 1
            winding.pop(actor, None)
        elif kind == "damage":
            require(enemy in SOURCE and event["value"] >= 0, "unattributed damage")
            if enemy in WARN:
                require(actor in released, "damage before release")
                if enemy in ("anchor", "harrier", "hatchling"):
                    wait = .4 if enemy == "harrier" else 0
                    require(abs(t - released.pop(actor) - wait) <= .036, "strike off cue")
            source = SOURCE[enemy]
            hits[source] += event["value"]
            if event["value"] > 0:
                last_hit = source
    require(seen == set(first_tell), "announced first threat without a warning")
    require(all(kills[k] == run["kills_by_type"][k] for k in WARN) and
            born["hatchling"] == run["hatchlings_spawned"] and born["hatchling"] % 2 == 0,
            "death or hatch totals disagree")
    for source in SOURCE.values():
        require(abs(hits[source] - run["damage_by_source"][source]) < .01,
                f"mismatched {source} damage total")
    if run["fatal_source"] in SOURCE.values():
        require(last_hit == run["fatal_source"], "fatal source disagrees with final hit")
    return {"spawned": born, "first_at_s": first, "interrupts": breaks,
            "warning_steps_30hz": {k: [min(v), max(v)] for k, v in warnings.items()}}


def check_case(folder, name, digest, seed, rules, repeat=None):
    flow = name == "ascension-flow"
    rows, config = load(folder, name, digest, (640, 400) if flow else (960, 600))
    require(config.get("ascension") is True, "did not launch Ascension")
    runs = records(folder / "runs.jsonl")
    progress = records(folder / "ascension-events.jsonl")
    combat = records(folder / "combat-events.jsonl")
    crossings = records(folder / "rift-events.jsonl") if any("riftspine" in r for r in runs) else []
    indexes = [r["run_index"] for r in runs]
    require(runs and len(set(indexes)) == len(indexes) and
            all(e["run_index"] in indexes for e in progress + combat + crossings), "orphaned or repeated run")
    rifts = {}
    for r in runs:
        require(r["synthetic_input"] and r["acceptance_mode"] == name and
                "crystal" in r["content_version"], "incorrect context")
        group = [e for e in crossings if e["run_index"] == r["run_index"]]
        if "riftspine" in r:
            rifts[r["run_index"]] = check_crossings(r, group)
        else:
            require(not group, "Riftspine leaked into a different rule set")
    if repeat:
        other = repeat / name
        load(other, name, digest, (640, 400) if flow else (960, 600))
        files = lambda d: {p.name: hashlib.sha256(p.read_bytes()).hexdigest()
                           for ext in ("*.jsonl", "*.ppm") for p in d.glob(ext)}
        require(files(other) == files(folder), f"{name}: replay timeline or framebuffer differs")
    if flow:
        checks = [r["check"] for r in rows if r["event"] == "ascension_flow_check" and r["passed"]]
        required = (
            "default_ascension loadout_scatter loadout_rail loadout_needler tab_endless "
            "tab_ascension enter_without_unearned_draft e_pauses_with_three_offers "
            "draft_freezes_combat reroll_replaces_three second_reroll_blocked "
            "unfocused_draft_frozen refocus_click_ignored escape_banks reopen_same_offers "
            "mouse_picks_once selection_does_not_fire pause_outside_draft pause_after_pick_frozen "
            "resume_keeps_pick natural_death held_retry_blocked retry_clean_same_seed "
            "retry_repeats_offers keyboard_picks_once focus_loss_in_combat_pauses result_new_seed "
            "fresh_click_retry pause_before_menu m_resets_to_title ready_new_seed_without_run "
            "mouse_loadout").split()
        require(all(checks.count(k) == 1 for k in required) and checks.count("earned_by_play") == 2,
                "incomplete or repeated interaction checks")
        require(indexes == [1, 2, 3, 4] and runs[0]["seed"] == runs[1]["seed"] == seed and
                seed != runs[2]["seed"] == runs[3]["seed"], "menu advanced seed or run number")
        require([r["reason"] for r in runs] == ["player_died"] * 3 + ["quit"] and
                all(r["fatal_source"] == r["last_damage_source"] != "unknown" and
                    abs(r["damage_taken"] - r["healing_received"] - 100) < .01
                    for r in runs[:3]), "incorrect menu route outcome")
        frames = ("asc-ready asc-ready-rail asc-ready-scatter asc-ready-endless asc-start "
                  "asc-combat asc-offers asc-reroll asc-unfocused asc-banked asc-offers-return "
                  "asc-picked asc-paused asc-dead asc-retry asc-menu").split()
        require(all((folder / f"{f}.ppm").is_file() for f in frames), "missing interaction captures")
        steps = Counter(e["event"] for e in progress)
        require(all(steps[k] for k in ("bank", "open", "pick", "reroll")), "incomplete draft path")
        for r in runs:
            cues = [e for e in progress if e["run_index"] == r["run_index"]]
            if "ascension" in r:
                progression(r, cues, rules, detailed=True)
            else:
                require(not cues, "Ascension leaked into Endless")
        report = {"checks": checks, "seeds": [r["seed"] for r in runs],
                  "endings": [r["reason"] for r in runs],
                  "drafts": {k: steps[k] for k in ("open", "bank", "reroll", "pick")}}
        if seed == 42:
            extra = ("retry_repeats_reroll", "redline_warning", "redline_burn", "redline_release")
            require(all(checks.count(k) == 1 for k in extra), "missing Redline controls")
            heat, = [r for r in rows if r["event"] == "ascension_redline"]
            risk = rules["effects"]
            require(heat["passed"] and heat["seed"] == seed and heat["run"] == 2
                    and abs(heat["warning_after"] - risk["heatTime"]) <= .036
                    and abs(heat["burn_after"] - heat["warning_after"] - risk["warningTime"]) <= .036
                    and heat["released_for"] >= risk["warningTime"] and heat["heat"] == 0
                    and heat["self_damage"] == risk["burnDamage"], "unexpected Redline timing")
            retry = runs[1]
            redraws = [e["offered"] for e in progress if e["event"] == "reroll"]
            require(len(redraws) == 2 and redraws[0] == redraws[1] and
                    retry["ascension"]["choices"] == ["redline"] and
                    retry["damage_by_source"]["self_damage"] == risk["burnDamage"] and
                    steps["burn"] == steps["warning"] == 1, "unrepeatable risk selection or burn")
            require(all((folder / f"asc-{f}.ppm").is_file() for f in ("heat", "burn")),
                    "missing heat/burn captures")
            report["redline"] = heat
        return report

    observer = name == "ascension-horde"
    ends = [r for r in rows if r["event"] == "ascension_route_end"]
    require(len(ends) == 1 and ends[0]["passed"] and ends[0]["observer"] == observer,
            "wrong route or missing result")
    end, run = ends[0], runs[-1]
    require(end["alternate_build"] == folder.name.startswith(("alternate-", "mix-alternate-")),
            "wrong selection strategy")
    time = run["run_time"]
    if not observer:
        require(LOADOUTS[name.split("-")[-1]] == run["loadout"], "wrong loadout")
    require(seed == run["seed"] == end["seed"] and abs(time-end["seconds"]) < .04 and
            run["loadout"] == end["loadout"] and run["kills"] == end["kills"] and
            run["fatal_source"] == end["fatal_source"] and
            abs(run["damage_taken"] - end["damage"]) < .01, "incorrect result")
    require(sum(run["kills_by_type"].values()) == run["kills"] and
            run["shots_fired"] == end["shots"] and abs(run["distance"] - end["distance"]) < .01 and
            abs(sum(run["damage_by_source"].values()) - run["damage_taken"]) < .01 and
            0 < run["shots_hit"] <= run["shots_fired"], "invalid combat record")
    build = run["ascension"]
    require(end["balanced"] and abs(build["healed"] - run["healing_received"]) < .01 and
            abs(build["self_damage"] - run["damage_by_source"]["self_damage"]) < .01 and
            end["collected"] == build["shards"]["collected"] and
            end["picks"] == build["picks"] and end["specials"] == build["specials"],
            "incorrect health or ability totals")
    remaining = 100 + run["healing_received"] - run["damage_taken"]
    if observer:
        require(time >= 210 and run["damage_taken"] == 0 and not end["natural_death"],
                "incomplete protected crowd observation")
    elif end["natural_death"]:
        require(run["reason"] == "player_died" and abs(remaining) < .01 and
                run["fatal_source"] == run["last_damage_source"] != "unknown",
                "mismatched natural death")
    else:
        require(time >= 210 and end["survived_window"] and remaining > 0 and
                run["fatal_source"] == "unknown", "did not survive the observation window")
    samples = [r for r in rows if r["event"] == "pressure_sample"]
    require(samples and all(sum(r["by_type"].values()) == r["live"] and
            all(r["by_type"][k] <= cap for k, cap in
                (("chaser", 10), ("sentry", 3), ("spawner", 1), ("anchor", 2),
                 ("harrier", 3), ("hatchling", 6))) for r in samples), "bad pressure sample")
    outcome = {k: run[k] for k in ("loadout", "run_time", "reason", "kills", "accuracy",
                                    "fatal_source", "distance", "damage_by_source", "healing_received")}
    if rifts:
        outcome["riftspine"] = rifts[run["run_index"]]
    outcome.update(observer=observer, peak_living=end["peak_living"],
                   build=progression(run, [e for e in progress if e["run_index"] == indexes[-1]],
                                     rules, detailed=True),
                   combat=threats(run, [e for e in combat if e["run_index"] == indexes[-1]]))
    return outcome


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("target", type=Path, help=".app or executable")
    parser.add_argument("cases", type=Path, help="folder from run_local.py")
    parser.add_argument("--seed", type=int, default=42)
    parser.add_argument("--repeat", type=Path, help="independent replay of the same binary")
    parser.add_argument("--routes-only", action="store_true")
    parser.add_argument("--compare", action="store_true",
                        help="also check alternate-* runs using different selection priorities")
    parser.add_argument("--layouts", action="store_true",
                        help="audit the additional five window sizes and the same input decisions")
    args = parser.parse_args()
    bundle = args.target.suffix == ".app"
    exe = args.target / "Contents/MacOS/Silic2" if bundle else args.target
    assets = args.target / "Contents/Resources" if bundle else exe.parent
    cases = (["flow"] if not args.routes_only else []) + list(LOADOUTS) + ["horde"]
    try:
        digest = hashlib.sha256(exe.read_bytes()).hexdigest()
        rules = json.loads((assets / "res/gameplay/crystal_ascension.json").read_text())
        out = {"binary_sha256": digest, "synthetic_input": True, "seed": args.seed,
               "repeat_identical": True if args.repeat else None}
        for case in cases:
            mode = "ascension-" + case
            out[case] = check_case(args.cases / mode, mode, digest, args.seed, rules, args.repeat)
            if args.compare and case in LOADOUTS:
                other = "alternate-" + case
                alt = check_case(args.cases / other, mode, digest, args.seed, rules)
                original = out[case]
                require(alt["build"]["choices"] != original["build"]["choices"],
                        f"no build contrast for {case}")
                require(alt["build"]["earned_at_s"][0] == original["build"]["earned_at_s"][0],
                        "gameplay diverged before the first choice")
                out[other] = alt
        require(all(out[k]["build"]["choices"] and out[k]["build"]["specials"] for k in LOADOUTS),
                "missing a loadout's augment or special attack")
        require(set(out["horde"]["combat"]["warning_steps_30hz"]) == set(WARN),
                "missing warning and release coverage in crowd run")
        if args.layouts:
            require(not args.routes_only, "layouts need the base flow")
            out["windows"] = {}
            for name, (mode, _, size, _) in CASES.items():
                if mode != "ascension-flow" or not size:
                    continue
                folder = args.cases / name
                actual = check_case(folder, mode, digest, args.seed, rules)
                require(actual == out["flow"], f"{name}: window size changed the outcome")
                _, cfg = load(folder, mode, digest)
                require((cfg["logical_width"], cfg["logical_height"]) == size, "wrong window size")
                out["windows"][name] = cfg
        print(json.dumps(out, indent=2))
    except (KeyError, OSError, StopIteration, TypeError, ValueError) as error:
        print(f"Ascension evidence check failed: {error}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
