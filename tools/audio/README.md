# Silic2 audio

The current manifest, `silic2-audio-v6-riftspine`, contains **78 original 48 kHz mono PCM16 WAVs**. The 17 base clips, 14 Crystal clips and 41 previous Ascension clips retain their PCM. Six new one-shots belong to the Ascension bank. All sounds come from deterministic mathematical synthesis and filtered noise in [generate.py](generate.py), [ascension_sounds.py](ascension_sounds.py) and [riftspine_sounds.py](riftspine_sounds.py). No external samples, recordings or runtime Python are required.

From the repository root, run `python3 -B tools/audio/generate.py` to regenerate the WAVs and [manifest](../../res/audio/manifest.json). Run `python3 -B tools/audio/verify_assets.py` to compare the delivered PCM with fresh synthesis, check the hashes, format, duration, level, DC offset, one-shot edges and all three loop seams.

The vendored [miniaudio 0.11.25](../../third_party/miniaudio/PROVENANCE.md) uses the MIT-0 license option. The only implementation translation unit is `src/audio/miniaudio_impl.cpp`. macOS links CoreAudio and AudioToolbox. Linux links dl, pthread and m. Windows uses dynamically loaded system APIs. Linux and Windows runtime checks remain pending.

## Playback and transitions

- Call `initialize("res/audio")` before READY to decode the base bank and open stereo playback. Call `setCrystalMix(true)` after reset for ForestCrystal. First selection preloads the additional bank outside the device lock. Subsequent runs reuse resident PCM. Legacy maps can load with just the original 17 WAVs.
- Play the nonspatial `CrystalAmbience` once per reset at gain 0.5. The 16-second loop layers low bowed tones with a descending glass figure below 400 Hz. Other presets retain their original eight-second `Ambience`.
- Use `UiConfirm` on Enter and `UiSelect` on return to READY or an unpaused lens adjustment. Roll lasts 0.32 s. Trigger it and Slide on movement onset. Player shots, hit and kill confirmations, hurt, death and the four-second transformation at 45 s are nonspatial.
- Update the listener from camera position, forward and up. Enemy cues use equal-power stereo pan and inverse-distance attenuation beyond two units. This model provides left/right separation without HRTF processing. Give actors and rifts distinct nonzero source IDs. Source zero is anonymous. Use `setSourcePosition` for moving Crystal threats and `stopSource` on interruption, removal or cancellation. Calling `play` again for a one-shot with the same source restarts it.
- `setPaused(true)` outputs silence and freezes cursors. Crystal focus loss pauses playback. Muting silences output while running cursors continue. On death or completion, call `stopAll()` before the result cue. `reset()` clears voices, pause and statistics while retaining the banks and mute choice. `shutdown()` joins the callback before releasing PCM.
- Device interruption, null output backends and missing required assets must be visible through the HUD. `AUDIO UNAVAILABLE`, `AUDIO MUTED` and `AUDIO OFFLINE TEST` cannot establish audibility. Device initialization can be retried outside combat.

| Spatial event | Timing and cancellation |
| --- | --- |
| Rift warning | Start 1.2 s before materialization. Cancel on withdrawal or spawn. |
| Sentry | Charge for 1 s, accent at 0.65 s. Stop before firing or cancelling. |
| Chaser | One nearby visible threat within 2.5 m, with a shared 0.85 s cooldown. |
| Fork Hound | Brace for 0.70 s, then play the short dash transient on release. |
| Veil Ray | Fold for 0.85 s, then mark the first two sweep sections. |
| Hanging Censer | Open for 1.20 s. Follow with the volley cue on success or a break on interruption. |

## Crystal Ascension

On each reset call `setCrystalMix(crystalSurvival)` then `setAscensionMix(ascensionMode)`. Each optional bank loads once before playback. ENDLESS works with the original 31 clips. If the Ascension bank fails to load, playback in that mode becomes unavailable. Switching back to ENDLESS restores the Crystal bank without requiring the missing files.

For the four new enemy types, call `playAscensionAction(action,actorAudioSource(action.sourceId))` on each Hatch, Windup, Release or Interrupt. Release and Interrupt stop the matching source before starting a new sound. Continue calling `setSourcePosition` on movement and `stopSource` on death. A release sound never asserts a hit. Actual damage still triggers `player_hurt`. Each key below is a WAV stem in `res/audio`.

| Event | Clip keys | Direction, timing and cancellation |
| --- | --- | --- |
| Spawner | `asc_spawner_core`, `asc_spawner_open`, `asc_hatch` | Three breaths over 1.50 s at the parent. Release opens the core. Each actual Hatch has a distinct child ID and a fixed sound at its birth site. Blocked births interrupt the parent without a hatch sound. |
| Anchor | `asc_anchor_cast`, `asc_anchor_lock`, `asc_anchor_pulse` | A 0.24 s tick locates the actor. The tightening 1.35 s countdown and the pulse stay at the locked ground point, even if the actor moves. Both cancel with the actor. |
| Harrier | `asc_harrier_wing`, `asc_harrier_dive` | A double flap rises for 0.85 s. Air rush follows the source for 0.40 s and resolves on landing. |
| Hatchling | `asc_hatchling_tell`, `asc_hatchling_bite` | Two pairs of short claw taps precede the bite. Each 0.40 s windup retains its own position and cancellation ID. |
| Interrupted core or wing | `asc_interrupt` | A short falling fracture replaces the warning immediately. |

Call `consumeAscension(view,lastAscensionCue)` before advancing the application's cue cursor, including on frames with no new cues. The view supplies charge cancellation, cooling and Eclipse status. Only events with a higher ID play. This replaces the generic primary sound in Ascension and both generic menu sounds after drafting. The application retains its normal hit, kill, UI and movement cues.

| Event | Clip keys | Notes |
| --- | --- | --- |
| Needler primary and F | `asc_needler`, `asc_needle_fan` | Short pins and a wide triple attack. Simultaneous emissions merge. |
| Scatter primary and F | `asc_scatter`, `asc_scatter_charge`, `asc_scatter_focus` | Thick low transient. F has a short pressure rise followed by a narrow burst. |
| Rail primary and F | `asc_rail_charge`, `asc_rail_pierce`, `asc_rail_shift` | Use the supplied charge duration. Release, discharge or pausing stops the buildup. A lateral dash can overlap an active charge. |
| Cost or cooldown | `asc_empty` | A muted double detent replaces a false discharge. |
| Recovery | `asc_pickup`, `asc_slide_pickup`, `asc_reload`, `asc_heal` | Play on collection and actual effects. Passive drops and fading shards stay silent. |
| Draft | `asc_reward`, `asc_bank`, `asc_pick` | A rising figure when earned. Open, reroll, focus loss and ordinary pause stay silent. Bank resolves downward, selection upward after resumption. |
| Heat and chamber | `asc_overheat`, `asc_burn`, `asc_cold`, `asc_last` | The warning follows the configured grace period and ends early if cooling. Burn, Cold Start and Last Chamber have distinct accents. Heavy Chamber lowers primary pitch while the gameplay cadence slows. |
| Derived effects | `asc_bounce`, `asc_split`, `asc_shock`, `asc_mark`, `asc_pull` | Position at the actual event. Group repeated effects by cue, keeping room for attack warnings. |
| Airborne Circuit | `asc_air_ready`, `asc_air_jump` | A rising interval marks availability. Filtered air and a rising glide accompany use. |
| Eclipse | `asc_eclipse_in`, `asc_eclipse_out`, `asc_eclipse_layer` | The eight-second sustain shares the Crystal bed's voice and phase. It fades over 0.65 s as the effect activates or ends. The trace records `layer_in` and `layer_out`. |

### Riftspine

Call `consumeRiftspine(current, previous)` after advancing the crossing. Take the previous snapshot before core damage. Include the first inactive frame so withdrawal clears remaining sounds. The six `asc_rift_` clips use the crossing's `passId` in capture logs. Their positions and cancellation are independent of actor and spawn IDs with the same number. The original Crystal bed and Eclipse layer continue under the pass.

| Clip | Behaviour |
| --- | --- |
| `asc_rift_tell` | A 1.10 s rumble starts below the locked opening. |
| `asc_rift_breach` | The initial crack, descending bellow and paired bone knocks follow the head for 3.00 s. |
| `asc_rift_launch` | The unbroken seam releases a 0.63 s snap at its origin. |
| `asc_rift_low` | A rising 0.44 s doublet follows the low arm nearest the listener. For a stationary player it starts about 0.58 s before contact. The second accent falls about 0.37 s before contact. The actual speed, reach, gap and cover determine whether the cue fires. |
| `asc_rift_break` | Breaking the core triggers a 0.69 s glass fracture at the core and prevents launch and LOW. The head continues moving. |
| `asc_rift_dive` | A softer 1.32 s collapse at the exit leaves room for LOW. |

The giant's longer distance falloff preserves the sound of the 40 m arch. Launch and the initial tell have priority 4. LOW has priority 5. Other attack warnings duck the skeleton, break and dive. To check the first crossing in a stereo capture, listen for an opening to the left, a moving skull, a quieter right-hand reentry and a brief centered rise before contact. The interruption route should replace both wave cues with a bright fracture. The source logs record initial pan only.

## Voice budget

There are 24 mixer slots. Eight are reserved for priorities 4 and 5. Critical sounds may use all 24. Ordinary volume falls to 40% during warnings. Ascension preserves 66% for priority 3 cues other than the ambience, groups hits within 64 ms and kills within 130 ms, and limits repetitions of derived effects. Each new enemy's warning retains its own source. Crystal balances simultaneous rifts and repeated shots or impacts, ramps gain changes over up to 2 ms and applies a stereo-linked soft limiter with a 0.96 ceiling. The legacy mixer retains its original settings.

Crystal ambience has priority 3. At capacity, repeated hits and shots replace lower-priority or older transients. If warnings displace the loop, the mixer retains only the playback origin and routing. On the next available ordinary slot it restores the correct unpaused phase and ramps up from zero. The event log labels this automatic return `restore`. Explicit cancellation, death, reset, switching mixes and shutdown discard pending playback.

## Offline checks and preview

Run these commands from the repository root on macOS. They open no audio device.

```sh
export DEVELOPER_DIR=/Library/Developer/CommandLineTools
out=artifacts/acceptance/rc/sound/offline
mkdir -p "$out"
clang++ -std=c++17 -Wall -Wextra -O2 -DNDEBUG -Iinclude -Itests -DSILIC2_AUDIO_TEST_MAIN \
  src/audio/audio_system.cpp src/audio/miniaudio_impl.cpp tests/audio_system_test.cpp \
  -framework CoreAudio -framework AudioToolbox -o "$out/audio-test"
"$out/audio-test"
clang++ -std=c++17 -Wall -Wextra -O2 -DNDEBUG -Iinclude \
  src/audio/audio_system.cpp src/audio/miniaudio_impl.cpp tools/audio/render_preview.cpp \
  -framework CoreAudio -framework AudioToolbox -o "$out/preview"
"$out/preview" "$out"
python3 -B tools/audio/check_capture.py "$out/mix.wav" --expect pause resume roll reset --clips "$out/excerpts"
python3 -B tools/audio/check_capture.py "$out/capped.wav" --allow-truncated --expect victory
clang++ -std=c++17 -Wall -Wextra -O2 -DNDEBUG -Iinclude \
  src/audio/audio_system.cpp src/audio/miniaudio_impl.cpp tools/audio/render_ascension.cpp \
  -framework CoreAudio -framework AudioToolbox -o "$out/asc-preview"
"$out/asc-preview" "$out"
python3 -B tools/audio/check_capture.py "$out/ascension.wav" --expect pause resume reset \
  asc_harrier_wing asc_anchor_lock asc_hatchling_tell asc_spawner_core asc_pick asc_bank \
  layer_in layer_out --clips "$out/asc-excerpts"
```

The common suite also calls `runAudioTests()`. It covers direction, distance, exact cue lengths, source cancellation, overload, pause, failure, mute and repeated audio-only resets. The RC1 regression replays the impact cluster from 200.82–200.99 s and compares the surviving loop with uninterrupted PCM. Another case fills all slots with warnings and checks the restored phase across a pause.

The preview renders a **22-second** synthetic sequence through the shipping mixer. Use `mix.wav.jsonl` for precise event frames. `contrast.csv` compares right and left channel energy for five threats at 15 m during transformation, with and without sustained fire. `capped.wav` tests the one-second recording bound.

| Preview time | What to check |
| --- | --- |
| 0–3.4 s | Selection, confirmation, roll, left rift and slide |
| 3.4–5.7 s | Right charge, nearby left Chaser, silence from 3.90 to 4.30 s, release and hurt |
| 5.7–8.5 s | Death, reset and Crystal ambience |
| 8.5–14.5 s | Transformation, Hound, moving Ray, Censer volley and interruption |
| 14.5–17 s | Sustained fire, impacts, warnings, roll and kill |
| 17–22 s | Victory test cue, reset, mute from 20.50 to 20.80 s, final reset |

The second preview, `ascension.wav`, uses synthetic events in a 30-second listening fixture. It switches builds within the fixture to compare sounds. The actual game selects one build at the start of a run. `ascension-contrast.csv` compares energy in the two channels for left and right warnings during transformation with Eclipse active, both with and without repeated fire and impacts.

| Preview time | What to check |
| --- | --- |
| 0–4.5 s | Needler, Spawner and two births, ordinary and sliding pickup, reward and banking |
| 4.5–7.3 s | Anchor casts from the left with the ground countdown on the right, then selection |
| 7.3–12.1 s | Scatter, interrupted Spawner, close bite, right dive and an interrupted left wing |
| 12.1–15.7 s | Rail charge during dash, charge cancellation on pause, jumps and recovery |
| 15.7–19.15 s | Eclipse enters, overheat and burn, empty action, Eclipse exits |
| 19.15–30 s | Dense transformation with all four threats, death, retry and final reset |

## Device recordings and listening

The acceptance-only `--capture-audio` option accepts 1–240 seconds and defaults to off. `beginCapture` preallocates stereo PCM16 and 128 event records per requested second. The callback captures the final post-limiter output, including paused silence. No file I/O, decoding or allocation occurs during mixing. `endCapture` writes the WAV and JSONL after the run. Timestamps use the 48 kHz output clock, which includes pauses. `truncated` and `dropped_events` report exceeded limits. A recording never extends the mixer budget.

During Ascension, spatial starts also report `initial_pan` from −1 (left) to +1 (right) at trigger time. The capture checker counts values within ±0.25 as center and exports representative excerpts per side with `--clips`. The initial direction can differ from later samples as actors and the camera move. Inspect the actual stereo waveform or listen to the excerpt to assess masking.

With a built executable and a fresh output directory, the local acceptance runner exercises short flow and sustained Crystal combat with isolated settings. Schedule device use through ATLAS.

```sh
out=artifacts/acceptance/rc/audio-device
python3 -B tools/acceptance/run_local.py ./silic2-release "$out" mix mix-crystal
python3 -B tools/audio/check_capture.py "$out/mix/mix.wav" --device --expect pause resume reset
python3 -B tools/audio/check_capture.py "$out/mix-crystal/mix.wav" --device \
  --expect crystal_ambience crystal_player_shot --clips "$out/mix-crystal/excerpts"
```

The zero-gain probe in `tests/audio_device_smoke.cpp` checks callback lifecycle only. The real game recordings measure mixer output before system volume and hardware. Headphone checks still need a listener to judge left/right recognition while turning, overlapping warning clarity, contact and hurt distinction, transformation masking, loop seams, volume comfort and transitions after death, focus loss and retry. Keep human observations separate from automated checks.

## Earlier sample passes

[VALIDATION.md](VALIDATION.md) records the original sample. [HORROR_VALIDATION.md](HORROR_VALIDATION.md) records the 2026-10-08 `silic2-audio-v2-cosmic-horror` pass, its 13-clip bank and its ten-second preview. The older `previews/mix-metrics.json` belongs to that pass. Those measurements apply to their recorded builds and assets.
