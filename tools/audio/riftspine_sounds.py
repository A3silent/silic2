"""Offline Riftspine voices. One moving skeleton, one destructible seam."""
from math import exp, sin, tanh, tau
import random


DURATIONS = {
    'tell': 1.1, 'breach': 3., 'launch': .63, 'low': .44, 'break': .69, 'dive': 1.32,
}


def synth(name, duration, seed, rate, band_pass):
    rng = random.Random(seed)
    total = round(rate*duration)
    samples = [0.] * total

    # Short inharmonic resonances of individual ribs. Group fractures in
    # pairs as the spine turns over the arch, slowing down near the apex.
    def splinter(onset, fundamental, gain, decay):
        start = round(onset*rate)
        for ratio, level in ((1., 1.), (1.74, .55), (3.16, .31)):
            hz = fundamental * ratio * rng.uniform(.97, 1.03)
            for i in range(start, min(total, start+round(5*rate/decay))):
                t = (i-start)/rate
                ring = sin(tau*hz*t + .49*(1-exp(-120*t)))
                samples[i] += gain*level*ring*min(1., t/.0013)*exp(-decay*ratio*t)

    if name == 'breach':
        for age in (0., .078, .22, .48, .81, 1.22, 1.7, 2.12, 2.45, 2.68, 2.83):
            gain = .14 + .26*exp(-2.4*age)
            splinter(age, rng.uniform(245, 390), gain, 20)
            splinter(age+rng.uniform(.018, .052), rng.uniform(460, 810), gain*.61, 35)
    elif name == 'break':
        # The intact pitch shatters into smaller, brighter falling pieces.
        for i in range(24):
            age = .44*(i/24)**1.8
            splinter(age, rng.uniform(760, 2070), .18*exp(-4*age), rng.uniform(13, 38))
    elif name in ('low', 'launch'):
        # Offset breaks in individual plates. The two larger LOW knocks
        # sit a step apart, with no continuous pitch slide between them.
        knocks = ((.002, 246), (.028, 473), (.131, 343), (.167, 633), (.219, 422)) if name=='low' else (
            (.002, 214), (.032, 392), (.098, 151), (.158, 267), (.181, 501))
        for age, hz in knocks:
            splinter(age, hz, .32, 26)
            splinter(age+.009, hz*1.43, .24, 49)
    else:
        for age in {'tell': (0., .16, .72, .94), 'dive': (0., .05, .33, .56, .95)}[name]:
            splinter(age, rng.uniform(270, 520), .24, 27)

    earth, shell = band_pass(88, .93), band_pass(217, 1.68)
    bone, spray = band_pass(665, 2.23), band_pass(2870, 1.22)
    for i in range(total):
        t, u = i/rate, i/total
        noise = rng.uniform(-1, 1)
        bed = 3.7*earth.tick(noise) + 1.65*shell.tick(noise)
        crack = 1.68*bone.tick(noise) + .55*spray.tick(noise)
        # A low strike with a short pitch drop. Upper partials preserve
        # pressure on speakers that don't reproduce the lowest octave.
        phase = tau*(49*t + 1.92*(1-exp(-36*t))) + .4*sin(tau*7.1*t)
        mass = .52*sin(phase) + .27*sin(2.07*phase) + .14*sin(3.19*phase)
        if name == 'tell':
            heave = .48 + .33*exp(-9*t) + .48*u*u
            throb = (.5+.5*sin(tau*(2.7*t+2.1*t*t)))**3
            s = (mass + 1.62*bed)*heave*(.64+.36*throb)
            s += (.6*crack+.15*sin(tau*(154*t+42*t*t)))*(.14+throb*u)
        elif name == 'breach':
            # Split stone, then a strained hollow bellow which sinks in
            # pitch as the skull crosses. Leave space before the low cue.
            strain = exp(-((t-.71)/.61)**2) + .46*exp(-((t-1.73)/.37)**2)
            throat = tau*(61*t-3.8*t*t)+1.1*sin(tau*4.3*t)+.47*sin(tau*21.3*t)
            rasp = .31*tanh(1.85*sin(throat))+.18*sin(2.95*throat)+.14*sin(4.86*throat)
            s = (mass+.85*bed)*(.98*exp(-2.83*t)+.17)
            s += (rasp+.83*bed+.19*crack)*strain
            s += crack*(1.48*exp(-9*t)+.48*exp(-((t-.17)/.06)**2))
        elif name == 'launch':
            # A wide slab snaps shut, followed by a tearing aftershock.
            s = (.81*mass+1.56*bed+1.12*crack)*exp(-5.8*t)
            rip = tau*(137*t-50*t*t)+.72*sin(tau*31*t)
            s += (.20*tanh(2*sin(rip))+.11*sin(2.76*rip)+.79*crack)*exp(-((t-.18)/.122)**2)
        elif name == 'low':
            # Two dry bursts from the approaching edge. The second crest
            # falls inside the jump window, then dies away before contact.
            first = exp(-((t-.043)/.042)**2)
            second = exp(-((t-.204)/.079)**2)
            fray = .74*sin(tau*41*t)+.4*sin(tau*83*t)
            s = (.30*sin(tau*237*t+fray)+.16*sin(tau*414*t)+.80*crack)*first
            s += (.29*sin(tau*366*t+fray)+.19*sin(tau*599*t+1.2*fray)+crack)*second
            s += (.23*mass+.61*bed)*exp(-((t-.31)/.081)**2)
        elif name == 'break':
            s = (.52*sin(tau*880*t)+.38*sin(tau*1318.5*t)+.18*sin(tau*1762*t))*exp(-6.8*t)
            s += (.44*mass+1.47*crack)*exp(-13*t)+.28*sin(tau*440*t)*exp(-4.6*t)
        elif name == 'dive':
            s = (mass+1.67*bed)*exp(-3.34*t)+1.33*crack*exp(-11*t)
            s += (.27*sin(tau*(175*t-54*t*t))+.9*bed+.25*crack)*exp(-((t-.4)/.31)**2)
        else:
            raise ValueError(name)
        samples[i] += s

    # Short, irregular reflections from the court. Fade after the echoes
    # so a single one-shot can end cleanly without an extra runtime bus.
    dry = samples.copy()
    for delay, gain in ((.039, .16), (.071, -.11), (.117, .086), (.172, .065)):
        offset = round(delay*rate)
        for i in range(offset, total):
            samples[i] += gain*dry[i-offset]
    for i, x in enumerate(samples):
        fade = min(1., i/(rate*.003), (total-1-i)/(rate*.069))
        samples[i] = .89*tanh(1.33*x)*fade
    return samples
