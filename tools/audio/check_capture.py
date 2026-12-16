#!/usr/bin/env python3
"""Inspect a Silic2 callback WAV and its event clock without playing device audio."""
import argparse
from array import array
from collections import Counter
import json
import math
from pathlib import Path
import sys
import wave

RATE = 48000


def check(condition, reason):
    if not condition:
        raise ValueError(reason)


def db(ratio):
    return round(10 * math.log10(ratio), 3) if ratio > 0 else None


def inspect(args):
    path = args.wav
    with Path(str(path) + '.jsonl').open() as log:
        meta = json.loads(next(log))
        events = [json.loads(line) for line in log]
    check(meta['event'] == 'capture' and meta['sample_rate'] == RATE, 'wrong capture metadata')
    check(not (args.device and meta['offline']), 'offline render supplied as a device recording')
    check(not meta['dropped_events'], 'event clock overflowed')
    check(args.allow_truncated or not meta['truncated'], 'recording reached its duration limit')
    frames = meta['frames']
    kinds, clips = Counter(), Counter()
    spatial = {}
    last = 0
    paused = muted = False
    quiet_ranges = []
    highlights = {}
    for event in events:
        at, kind = event['frame'], event['event']
        check(last <= at < frames, 'invalid event timestamp')
        last = at
        kinds[kind] += 1
        was_silent = paused or muted
        if kind == 'pause':
            paused = True
        elif kind in ('reset', 'resume'):
            paused = False
        elif kind in ('mute', 'unmute'):
            muted = kind == 'mute'
        elif kind in ('play', 'retrigger'):
            check(not was_silent, 'voice started during pause or mute')
            name = Path(event['clip']).stem
            clips[name] += 1
            if 'initial_pan' in event:
                pan = event['initial_pan']
                check(event['spatial'] and -1 <= pan <= 1, 'invalid initial pan')
                side = 'left' if pan < -.25 else 'right' if pan > .25 else 'center'
                spatial.setdefault(name, Counter())[side] += 1
                if name.startswith('asc_'):
                    highlights.setdefault(name + '_' + side, at)
            elif name.startswith('asc_') or name in ('player_death', 'victory', 'ui_select', 'roll'):
                highlights.setdefault(name, at)
        if not was_silent and (paused or muted):
            quiet_ranges.append([at, frames])
            highlights.setdefault(kind, at)
        if was_silent and not (paused or muted):
            quiet_ranges[-1][1] = at
    missing = set(args.expect) - kinds.keys() - clips.keys()
    check(not missing, f'missing events or cues: {sorted(missing)}')

    with wave.open(str(path)) as wav:
        check((wav.getframerate(), wav.getnchannels(), wav.getsampwidth(), wav.getnframes())
              == (RATE, 2, 2, frames), 'wrong header or PCM length')
        for start, end in quiet_ranges:
            wav.setpos(start)
            for offset in range(start, end, RATE):
                check(not any(wav.readframes(min(end-offset, RATE))), f'leak at paused/muted frame {offset}')
        wav.rewind()
        peak = 0
        energy = [0, 0]
        windows = []
        for at in range(0, frames, RATE):
            pcm = array('h', wav.readframes(RATE))
            if sys.byteorder != 'little':
                pcm.byteswap()
            peak = max(peak, max(map(abs, pcm)))
            total = 0
            for side in range(2):
                square = sum(s*s for s in pcm[side::2])
                energy[side] += square
                total += square
            # Exclude READY/result silence and partial windows from the quiet example.
            if (len(pcm) == RATE*2 and total and pcm.count(0) < len(pcm)//20):
                windows.append((total, at))
        check(peak <= math.ceil(.96*32768), 'mix exceeds limiter ceiling')
        check(peak > 0, 'empty audio output')
        if windows:
            highlights['quiet'] = min(windows)[1] + RATE//2
            highlights['dense'] = max(windows)[1] + RATE//2
        extracts = {}
        if args.clips:
            args.clips.mkdir(parents=True, exist_ok=True)
            for name, frame in highlights.items():
                width = RATE if name == 'quiet' else RATE*3
                start = max(0, min(frame-width//2, frames-width))
                wav.setpos(start)
                samples = wav.readframes(width)
                with wave.open(str(args.clips/(name + '.wav')), 'wb') as output:
                    output.setparams((2, 2, RATE, 0, 'NONE', 'not compressed'))
                    output.writeframes(samples)
                extracts[name] = [round(start/RATE, 5), round(len(samples)/(RATE*4), 5)]

    pan_report = {'spatial_starts': spatial} if spatial else {}
    return {**meta, **pan_report, 'seconds': round(frames/RATE, 5), 'peak': round(peak/32768, 6),
            'channel_rms_dbfs': [db(e / frames / 2**30) for e in energy],
            'events': kinds, 'played': clips, 'silent_frame_ranges': quiet_ranges,
            'excerpt_start_and_duration_seconds': extracts}


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('wav', type=Path)
    parser.add_argument('--device', action='store_true', help='reject offline renders')
    parser.add_argument('--allow-truncated', action='store_true', help='allow intentional duration cap')
    parser.add_argument('--expect', nargs='+', default=[], help='required event names or cue filenames without .wav')
    parser.add_argument('--clips', type=Path, help='write short listening excerpts into this directory')
    print(json.dumps(inspect(parser.parse_args()), indent=2))
