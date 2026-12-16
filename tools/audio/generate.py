#!/usr/bin/env python3
"""Original Silic2 sounds. Python standard library only; never run during combat."""
import hashlib
import io
import json
import math
from pathlib import Path
import random
import struct
import wave

import ascension_sounds
import riftspine_sounds

RATE = 48000
ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / 'res/audio'
TAU = math.tau
VERSION = 'silic2-audio-v6-riftspine'
DURATIONS = {'player_shot': .18, 'hit': .105, 'kill': .32, 'player_hurt': .32,
             'player_death': 1.5, 'rift_warning': 1.2, 'sentry_charge': 1.0,
             'sentry_fire': .4, 'slide': .7, 'transform': 4., 'ambience': 8.,
             'ui_confirm': .18, 'victory': 1.6, 'hound_brace': .7,
             'ray_fold': .85, 'censer_open': 1.2, 'censer_break': .38,
             'ui_select': .125, 'roll': .32, 'crystal_ambience': 16.,
             'chaser_near': .33, 'hound_dash': .24, 'ray_sweep': .27,
             'censer_burst': .39}
# Keep the base PCM and its original seeds byte-for-byte compatible. The
# ForestCrystal preset selects a separate version of these seven shared cues.
OVERRIDES = {'crystal_'+name: name for name in
             ('player_shot','hit','sentry_charge','sentry_fire','slide','hound_brace','ray_fold')}
DURATIONS.update({override: DURATIONS[name] for override,name in OVERRIDES.items()})
DURATIONS.update({'asc_'+name: duration for name, duration in ascension_sounds.DURATIONS.items()})
DURATIONS.update({'asc_rift_'+name: duration for name, duration in riftspine_sounds.DURATIONS.items()})
LOOPS = {'ambience', 'crystal_ambience', 'asc_eclipse_layer'}


class BandPass:
    """Constant-peak biquad: dry breath/cavity texture without external samples."""
    def __init__(self, hz, q):
        w = TAU * hz / RATE
        alpha = math.sin(w) / (2*q)
        self.b = alpha / (1+alpha)
        self.a1 = -2*math.cos(w) / (1+alpha)
        self.a2 = (1-alpha) / (1+alpha)
        self.x1 = self.x2 = self.y1 = self.y2 = 0.

    def tick(self, x):
        y = self.b*(x-self.x2)-self.a1*self.y1-self.a2*self.y2
        self.x2, self.x1, self.y2, self.y1 = self.x1, x, self.y1, y
        return y


def synth(name, duration, seed):
    if name.startswith('asc_rift_'):
        return riftspine_sounds.synth(name[len('asc_rift_'):], duration, seed, RATE, BandPass)
    if name.startswith('asc_'):
        return ascension_sounds.synth(name[4:], duration, seed, RATE, BandPass)
    crystal = name in OVERRIDES
    if crystal:
        name = OVERRIDES[name]
        seed = 4200 + list(DURATIONS).index(name)
    rng = random.Random(seed)
    samples = []
    low_noise = soft = air = 0.
    cavity = BandPass(440, 1.4)
    rasp = BandPass(1750, .85)
    # Atmospheric partials lie on a 1/8 or 1/16 Hz grid. FM/AM periods divide
    # the bed length, so both value and slope continue across the loop boundary.
    texture_rng = random.Random(seed + 991)
    partials = [(texture_rng.randrange(640, 3200)/8, texture_rng.uniform(0, TAU), texture_rng.uniform(.006, .016))
                for _ in range(14)]
    for i in range(round(duration * RATE)):
        t, u = i / RATE, i / (duration * RATE)
        noise = rng.uniform(-1, 1)
        low_noise = .92 * low_noise + .08 * noise
        # Roll off the white-noise edge on frequently repeated transients.
        soft = .55 * soft + .45 * noise
        air = .55 * air + .45 * soft
        body_noise = cavity.tick(noise)
        rasp_noise = rasp.tick(noise)
        attack = min(1., t / .008)
        release = min(1., (duration-t) / .025)
        env = attack * release
        tone = lambda hz: math.sin(TAU * hz * t)
        if name == 'player_shot':
            edge = .88*air+.42*rasp_noise if crystal else .55*noise
            s = (.55*math.sin(TAU*(160*t-270*t*t)) + edge*math.exp(-45*t))*math.exp(-23*t)
        elif name == 'hit':
            ping = .56*tone(1450)+.19*tone(2180)+.36*air if crystal else .6*tone(1450)+.25*tone(2180)+.2*noise
            s = ping*math.exp(-38*t)
        elif name == 'kill':
            s = (.48*tone(173)+.22*tone(291)+.28*rasp_noise)*math.exp(-16*t)
        elif name == 'player_hurt':
            s = (.65*tone(92)+.35*low_noise*3)*math.exp(-10*t)
        elif name == 'player_death':
            s = (.48*math.sin(TAU*(135*t-29*t*t)+.35*tone(31))+.6*body_noise+.22*rasp_noise*math.exp(-8*t))*math.exp(-2.8*t)
        elif name == 'rift_warning':
            # Uneven double-beat with rough cavity pulses; distinct from charge.
            pulse = ((.5+.5*math.cos(TAU*3.333333*t))**10
                     +.55*(.5+.5*math.cos(TAU*3.333333*t-1.8))**14)
            throat = math.tanh(1.8*math.sin(TAU*147*t+.65*tone(37)))
            edge = math.sin(TAU*720*t+.8*tone(113))
            s = (.30*throat+.32*edge+.65*rasp_noise)*(.30+.65*pulse)*(.65+.35*u)
        elif name == 'sentry_charge':
            # A coarse rising formant, not a clean musical chirp. Keep 700–2000
            # Hz energy for stereo warning readability above the low ambient bed.
            phase = TAU*(570*t+380*t*t)+1.3*tone(93)
            pulse = .45+.55*(.5+.5*math.sin(TAU*(3*t+5*t*t)))**2
            lock = 1.0 if t < .65 else 1.14
            if crystal:
                lock = 1.0 + .14*max(0., min(1., (t-.65)/.004))
            s = (.40*math.tanh(1.7*math.sin(phase))+.19*tone(117)
                 +.75*rasp_noise)*pulse*(.6+.4*u)*lock
        elif name == 'sentry_fire':
            edge = .86*air if crystal else .45*noise
            s = (.5*math.sin(TAU*(260*t-170*t*t))+edge*math.exp(-18*t))*math.exp(-9*t)
        elif name == 'slide':
            grit = .25*air+1.25*low_noise+.34*rasp_noise if crystal else noise*.15+low_noise*1.5
            s = grit*math.sin(math.pi*u)**.7*.65
        elif name == 'roll':
            # Shoulder compression, cloth over stone, then a softer heel plant.
            rush = math.sin(math.pi*u)**.6
            contact = math.exp(-26*t)+.63*math.exp(-((t-.251)/.029)**2)
            shoulder = math.sin(TAU*(144*t-117*t*t)+.21*tone(19))
            s = (.49*shoulder+.15*tone(268))*contact + rush*(1.32*body_noise+.39*air)
        elif name == 'chaser_near':
            # Rasp in a narrow mouth cavity with two uneven, close claw taps.
            claws = math.exp(-34*t)+.62*math.exp(-((t-.083)/.022)**2)
            intake = math.sin(math.pi*u)**.65*(.64+.36*tone(24))
            jaw = math.tanh(1.55*math.sin(TAU*(203*t-107*t*t)+.61*tone(63)))
            s = (.49*tone(506)+.24*rasp_noise)*claws + (.47*jaw+1.54*body_noise)*intake
        elif name == 'hound_brace':
            # Two dry forefoot contacts followed by a coarse, tightening jaw.
            knocks = sum((min(1.,(t-onset)/.002) if crystal else 1.)*math.exp(-52*(t-onset))
                         for onset in (0, .16) if t >= onset)
            s = .65*knocks*(tone(175)+rasp_noise) + (.2+.3*u)*(.74*tone(89)+.26*tone(267))
        elif name == 'hound_dash':
            # Short launch transient; avoid a long tail at the now vacated origin.
            jaw = math.sin(TAU*(225*t-316*t*t)+.63*tone(71))
            s = (.41*jaw+.24*tone(91)+.78*air+.80*body_noise)*math.exp(-10*t)
        elif name == 'ray_fold':
            # An airy descending whistle rises above the horizontal rift pulse.
            whistle = math.sin(TAU*(1750*t-510*t*t)+.28*tone(56))
            vocal = .35*whistle+.42*rasp_noise+.10*tone(356) if crystal else .44*whistle+.35*rasp_noise
            s = vocal*(.35+.65*math.sin(math.pi*u)**.6)
        elif name == 'ray_sweep':
            # First two 1/7-second sweep sections breaking the ground.
            ripple = .33+.67*math.cos(math.pi*7*(t-.022))**4
            rip = math.sin(TAU*(828*t-1104*t*t)+.85*tone(127))
            s = (.35*rip+1.14*rasp_noise+.72*air+.13*tone(287))*ripple*math.exp(-3*t)
        elif name == 'censer_open':
            # Three hollow resonances swell as the underside opens.
            bell = .40*tone(247)+.26*tone(621)+.18*tone(997)
            s = (bell+.22*body_noise)*(.25+.75*abs(math.sin(3*math.pi*u))**.65)
        elif name == 'censer_break':
            s = (.58*math.sin(TAU*(440*t-440*t*t))+.36*rasp_noise)*math.exp(-9*t)
        elif name == 'censer_burst':
            # All three lobes open together. Their resonances diverge in pitch.
            lobes = sum(math.sin(TAU*(hz*t-glide*t*t)) for hz,glide in
                        ((247,165),(374,209),(621,282)))
            s = (.24*lobes+.78*body_noise+.61*air)*math.exp(-7*t)
        elif name == 'transform':
            # Stressed structural ribs and an inward organ contraction, four seconds.
            pressure = math.sin(math.pi*u)**1.3
            scrape = (.5+.5*math.sin(TAU*(.8*t+.14*t*t)))**5
            s = (.30*math.sin(TAU*(48*t-1.7*t*t)+.6*tone(2.3))
                 +.20*math.sin(TAU*(121*t-5*t*t)+.9*tone(31))
                 +.15*tone(207.3)*math.exp(-.7*t)
                 +1.1*body_noise*(.3+.7*scrape)+.14*rasp_noise*scrape)*pressure
        elif name == 'ambience':
            # Inharmonic metal ribs, slow pressure and dry tissue movement.
            # No nonperiodic noise in this eight-second looping asset.
            breath = .57+.15*math.cos(TAU*t/8)+.09*math.sin(TAU*t/4)
            membrane = .19*math.sin(TAU*41.5*t+.65*math.sin(TAU*t/4))
            membrane += .12*math.sin(TAU*57*t+.4*math.sin(TAU*t/8))
            ribs = .065*tone(83.125)+.04*tone(137.375)+.025*tone(213.875)
            grain = sum(a*math.sin(TAU*f*t+phase) for f,phase,a in partials)
            s = (membrane+ribs+grain*(.5+.5*math.sin(TAU*t/8)**6))*breath
            env = 1.
        elif name == 'crystal_ambience':
            # Beneath the open sky, bowed fifths and a slow falling glass figure.
            # The highest pitch in the score stays below 400 Hz, outside the
            # main Sentry charge and Ray warning bands. No sequencer at runtime.
            bass = .13*math.sin(TAU*55*t+.47*tone(.125))
            bass += .073*math.sin(TAU*82.375*t+.31*tone(.0625))
            bow = .065*tone(110.1875)+.042*tone(164.8125)
            glass = 0.
            for hz, onset in ((329.625,2.), (246.9375,5.), (220.,8.), (146.8125,13.)):
                swell = (.5+.5*math.cos(TAU*(t-onset)/16))**15
                glass += (.060*tone(hz)+.026*tone(hz+.3125))*swell
            grain = sum(a*math.sin(TAU*f*t+phase) for f,phase,a in partials)
            s = (bass+bow)*(.73+.12*tone(.125)) + glass + grain*(.55*tone(.0625)**2)
            env = 1.
        elif name == 'ui_select':
            stop = max(0., t-.036)
            s = (.38*tone(391)+.50*rasp_noise)*math.exp(-46*t)
            s += .24*math.sin(TAU*267*stop)*math.exp(-53*stop)
        elif name == 'ui_confirm':
            # Muted mechanical detent, not a bright confirmation note.
            s = (.4*tone(183)+.22*tone(327)+.5*rasp_noise)*math.exp(-29*t)
        elif name == 'victory':
            # A pressure seal closing with one dull secondary latch; no fanfare.
            latch = max(0.,t-.22)
            s = (.30*tone(87)+.24*tone(139)+.55*body_noise)*math.exp(-4*t)
            if t >= .22:
                s += .18*math.sin(TAU*263*latch)*min(1.,latch/.004)*math.exp(-26*latch)
        else:
            raise ValueError(f'No synthesis for {name}')
        samples.append(max(-.95, min(.95, s*env*.75)))
    return samples


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    manifest = {'content_version': VERSION, 'sample_rate': RATE,
                'channels': 1, 'bits': 16, 'origin': 'Original offline mathematical synthesis; no samples or recordings.', 'clips': []}
    for seed, (name,duration) in enumerate(DURATIONS.items(), 4200):
        samples = synth(name,duration,seed)
        path = OUT / (name+'.wav')
        pcm = [round(s*32767) for s in samples]
        delivered = [s/32768 for s in pcm]
        data = io.BytesIO()
        with wave.open(data,'wb') as out:
            out.setparams((1,2,RATE,0,'NONE','not compressed'))
            out.writeframes(b''.join(struct.pack('<h',s) for s in pcm))
        if not path.is_file() or path.read_bytes() != data.getvalue():
            path.write_bytes(data.getvalue())
        manifest['clips'].append({'file':path.name,'seconds':duration,'frames':len(samples),
                                  'peak':round(max(map(abs,delivered)),8),
                                  'rms':round(math.sqrt(sum(s*s for s in delivered)/len(delivered)),8),
                                  'mean':round(sum(delivered)/len(delivered),8),
                                  'loop': name in LOOPS,
                                  'boundary_step_lsb': abs(pcm[0]-pcm[-1]),
                                  'boundary_slope_error_lsb': abs((pcm[0]-pcm[-1])-(pcm[1]-pcm[0])),
                                  'max_adjacent_step_lsb': max(abs(b-a) for a,b in zip(pcm,pcm[1:])),
                                  'sha256':hashlib.sha256(path.read_bytes()).hexdigest()})
    (OUT/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n')
    print(f'Generated {len(DURATIONS)} original mono 48kHz PCM16 WAVs in {OUT}')

if __name__ == '__main__':
    main()
