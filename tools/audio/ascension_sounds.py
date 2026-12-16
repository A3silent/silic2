"""The Ascension bank. All material is oscillator, resonator or filtered noise."""
import math
import random


DURATIONS = {
    'spawner_core': 1.5, 'spawner_open': .35, 'hatch': .235,
    'anchor_cast': .24, 'anchor_lock': 1.35, 'anchor_pulse': .56,
    'harrier_wing': .85, 'harrier_dive': .4, 'hatchling_tell': .4,
    'hatchling_bite': .16, 'interrupt': .325,
    'needler': .095, 'needle_fan': .39, 'scatter': .42, 'scatter_charge': .26,
    'scatter_focus': .49, 'rail_charge': .48, 'rail_pierce': .56, 'rail_shift': .31,
    'empty': .135, 'pickup': .16, 'slide_pickup': .27, 'reward': .56, 'bank': .285,
    'pick': .57, 'overheat': .7, 'burn': .22,
    'bounce': .19, 'split': .23, 'shock': .39, 'mark': .28, 'pull': .47,
    'reload': .24, 'heal': .37, 'air_ready': .33, 'air_jump': .31, 'cold': .25,
    'last': .24, 'eclipse_in': .62, 'eclipse_out': .52, 'eclipse_layer': 8.
}

# Resonant strikes share the intervals of the original 55 Hz Crystal drone.
# Ordered (time, frequency, amplitude) tuples encode distinct rhythms and
# contours. A second partial detunes only during the first part of each strike.
STRIKES = {
    'empty': [(0,189,.43),(.049,143,.32)],
    'pickup': [(0,739.99,.34),(.035,1108.73,.22)],
    'slide_pickup': [(0,440,.32),(.046,659.25,.37),(.094,1108.73,.26)],
    'reward': [(0,329.63,.37),(.078,493.88,.34),(.193,739.99,.28)],
    'bank': [(0,493.88,.37),(.095,246.94,.41)],
    'pick': [(0,246.94,.32),(.044,369.99,.34),(.129,659.25,.35),(.209,987.77,.22)],
    'heal': [(0,293.66,.35),(.072,369.99,.32),(.139,440,.29)],
    'air_ready': [(0,329.63,.39),(.095,659.25,.35)],
    'reload': [(0,147,.37),(.061,294,.39),(.10,220,.27)],
}


def synth(name, duration, seed, rate, band_pass):
    rng = random.Random(seed)
    tau = math.tau
    sin, cos, exp = math.sin, math.cos, math.exp
    hollow = band_pass(365, 1.6)
    shell = band_pass(1160, 1.7)
    breath = band_pass(2230, .95)
    samples = []
    total = round(rate*duration)
    # Every partial and modulation period divides the 8 s layer. The mixer
    # reads it at the original Crystal bed's phase, even after voice pressure.
    if name == 'eclipse_layer':
        for i in range(total):
            t = i/rate
            swell = (.5-.5*cos(tau*t/8))**3
            ink = .154*sin(tau*73.375*t+.72*sin(tau*t/4))+.097*sin(tau*110*t)
            arc = .11*sin(tau*219.875*t)+.092*sin(tau*220.25*t)+.037*sin(tau*293.625*t)
            samples.append(ink*(.69+.16*cos(tau*t/2))+arc*swell)
        return samples

    for i in range(total):
        t, u = i/rate, i/total
        n = rng.uniform(-1,1)
        body, grit, hiss = hollow.tick(n), shell.tick(n), breath.tick(n)
        def tone(f):
            return sin(tau*f*t)
        def glide(start, end):
            return sin(tau*t*(start+.5*(end-start)*u))
        def knocks(times, decay=39):
            return sum(min(1,(t-a)/.0025)*exp(-decay*(t-a)) for a in times if t>=a)
        def puff(center, width):
            return exp(-((t-center)/width)**2)
        env = min(1, t/.003) * min(1, (total-1-i)/(rate*.018))

        if name == 'spawner_core':
            # Three uneven intakes, with a wet low voice opening in pitch.
            breath_in = .33+.72*(puff(.14,.10)+puff(.71,.15)+puff(1.32,.17))
            throat = sin(tau*(129*t+27*t*t)+1.04*tone(47))
            s = (.38*throat+.29*glide(332,638)+1.05*body+.37*grit)*breath_in
            s += .29*tone(784)*knocks((0,.56,1.13,1.34),18)
        elif name == 'spawner_open':
            s = (.51*glide(182,49)+1.74*body)*exp(-9*t)+.99*grit*knocks((0,.09,.145))
        elif name == 'hatch':
            s = (.44*glide(652,223)+1.18*grit)*knocks((0,.067),22)+1.04*body*exp(-13*t)
        elif name == 'anchor_cast':
            s = (.43*tone(493.88)+.32*tone(737)+1.36*grit)*exp(-18*t)
        elif name == 'anchor_lock':
            # An anchored glass rim and tightening staccato countdown.
            ticks = knocks((0,.42,.74,.98,1.15,1.265),17)
            rim = (.38*tone(493.88)+.25*tone(497.4)+.26*tone(988))*(.33+.42*u)
            s = rim+(.33*tone(247)+.29*tone(1316)+.75*grit)*ticks+.19*glide(118,183)
        elif name == 'anchor_pulse':
            ring = .43*glide(187,49)+.21*tone(493.88)+.22*glide(988,413)
            s = (ring+1.28*body+.61*grit)*exp(-6*t)
        elif name == 'harrier_wing':
            # Scissoring reeds. The double flap and rising line are the inverse
            # contour of a Veil Ray's falling horizontal sweep.
            flap = puff(.086,.053)+puff(.28,.05)+puff(.679,.117)
            reed = sin(tau*t*(625+450*u)+.51*tone(71))
            s = (.45*reed+.22*glide(921,1769)+.86*hiss+.56*grit)*(.43+.58*flap)
        elif name == 'harrier_dive':
            # No false hit at take-off. Air contracts into a landing at 400 ms.
            air = (.34*glide(1410,210)+.83*hiss+1.15*body)*(.34+.58*sin(math.pi*u))
            s = air+(.54*tone(97)+.8*grit)*puff(.38,.021)
        elif name == 'hatchling_tell':
            s = (.38*glide(322,588)+.29*tone(915)+.9*grit)*(.23+.72*knocks((0,.082,.254,.311),16))
        elif name == 'hatchling_bite':
            s = (.47*glide(488,89)+.91*grit+1.03*body)*knocks((0,.046),27)
        elif name == 'interrupt':
            s = (.44*glide(717,93)+.25*glide(544,111)+.89*grit)*exp(-9*t)
            s += (1.11*body+.24*tone(219))*knocks((.08,.132))
        elif name == 'needler':
            # A short rounded pin with a dry plucked edge, no long bright tail.
            s = (.45*glide(239,76)+.21*tone(469)+.56*grit+.41*hiss)*exp(-39*t)
        elif name == 'needle_fan':
            s = (.49*glide(213,65)+1.17*grit+.50*hiss)*knocks((0,.037,.088),20)
            s += .22*glide(491,201)*exp(-6*t)
        elif name in ('scatter','scatter_focus'):
            tight = name == 'scatter_focus'
            slap = knocks((0,.026,.058) if not tight else (0,.016),27)
            s = (.48*glide(132 if tight else 99,51)+.19*tone(183)+1.31*body)*exp(-8*t)
            s += (.44*glide(589,232) if tight else .24*grit)*exp(-11*t)+(.91*grit+.64*hiss)*slap
        elif name == 'scatter_charge':
            s = (.46*glide(127,333)+1.38*body+.57*grit)*(.29+.71*u)
        elif name == 'rail_charge':
            s = (.32*glide(146,488)+.24*glide(218,732)+.53*grit)*(.32+.68*u)
        elif name == 'rail_pierce':
            s = (.39*glide(256,102)+.31*glide(912,341)+.71*hiss)*exp(-7*t)
            s += .28*tone(95)*exp(-4*t)+.96*grit*exp(-25*t)
        elif name == 'rail_shift':
            s = (.38*glide(341,86)+1.12*body+.89*hiss)*puff(.125,.092)+.32*tone(137)*puff(.244,.026)
        elif name in STRIKES:
            s = 0.
            for onset, hz, volume in STRIKES[name]:
                dt = t-onset
                if dt>=0:
                    note = sin(tau*hz*dt)+.29*sin(tau*(hz*1.503)*dt)*exp(-20*dt)
                    s += volume*note*min(1,dt/.002)*exp(-4.8*dt/duration)
            if name in ('empty','reload','bank'):
                s += .85*grit*knocks(tuple(note[0] for note in STRIKES[name]))
            elif name=='slide_pickup':
                s += .56*body*puff(.10,.07)
        elif name == 'overheat':
            s = (.38*glide(348,274)+.27*glide(525,421)+.71*grit)*(.21+.78*knocks((0,.24,.43,.58),11))
        elif name == 'burn':
            s = (.4*glide(192,69)+1.41*grit+.66*hiss)*exp(-13*t)
        elif name == 'bounce':
            s = (.37*glide(1133,558)+.22*glide(791,281)+.81*grit)*exp(-19*t)
        elif name == 'split':
            s = (.29*glide(485,1019)+.32*glide(485,172)+.66*grit)*exp(-14*t)
        elif name == 'shock':
            s = (.47*glide(154,49)+.27*tone(251)+1.42*body)*exp(-8*t)
        elif name == 'mark':
            s = (.31*tone(587.33)+.27*tone(622.25)+.21*glide(1109,377))*exp(-12*t)
        elif name == 'pull':
            s = (.34*glide(83,301)+.32*glide(131,463)+1.14*body)*puff(.29,.14)
        elif name == 'air_jump':
            s = (.38*glide(157,602)+1.17*body+.93*hiss)*puff(.105,.095)
        elif name == 'cold':
            s = (.28*tone(879)+.23*tone(1171)+.47*hiss)*knocks((0,.046,.094),19)
        elif name == 'last':
            s = (.47*glide(247,92)+.41*tone(117)+.85*grit)*knocks((0,.084),22)
        elif name in ('eclipse_in','eclipse_out'):
            phase = u if name=='eclipse_in' else 1-u
            s = (.32*tone(146.83)+.21*tone(220)+.17*tone(293.66)+.97*body)*puff(duration*.5,.186)
            s += .23*sin(tau*duration*(110*phase+91*phase**2))*sin(math.pi*u)
        else:
            raise ValueError(name)
        samples.append(s*env*.72)
    peak = max(map(abs, samples))
    if peak > .9:
        samples = [x*.9/peak for x in samples]
    return samples
