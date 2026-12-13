"""Synthesized sound effects for the egg's and the baby's juice (standard library only).

Every sound here is generated from scratch by this script (sine partials, filtered noise and
envelopes), so it is the project's own original work, under the project's licence; no
third-party audio is involved. export_device.py imports generate() and mixes in the recorded
clips (egg cracks, puppy) to build the device set.

Designed for the Core2's tiny ~1 W speaker, which is weak below ~300 Hz: energy sits roughly in
400 Hz - 6 kHz, and low "thumps" are given upper harmonics so they still read.

    python3 synth_sfx.py              # (from sounds/) writes preview WAVs of the synth set to a temp dir
    python3 synth_sfx.py --variants   # ...plus the alternative takes (VARIANTS); for loudness-matched
                                      # device copies use export_device.py --variants
"""
import math
import random

RATE = 16000
TAU = 2.0 * math.pi


# ------------------------------------------------------------------------------- helpers
def silence(seconds):
    return [0.0] * int(seconds * RATE)


def mix(dst, src, at=0.0, gain=1.0):
    """Add src into dst starting at `at` seconds, growing dst if needed."""
    start = int(at * RATE)
    need = start + len(src)
    if need > len(dst):
        dst.extend([0.0] * (need - len(dst)))
    for i, v in enumerate(src):
        dst[start + i] += v * gain
    return dst


def env_exp(n, attack, decay):
    """Fast linear attack, exponential decay (time constants in seconds)."""
    a = max(1, int(attack * RATE))
    out = []
    for i in range(n):
        t = i / RATE
        e = (i / a) if i < a else math.exp(-(t - attack) / decay)
        out.append(e)
    return out


def tone(seconds, freq, partials=((1.0, 1.0),), attack=0.003, decay=0.1, phase_mod=None):
    """Sum of sine partials (ratio, amplitude) with an exp envelope. freq may be a function of
    time (seconds) for sweeps; the phase is integrated so sweeps stay smooth."""
    n = int(seconds * RATE)
    env = env_exp(n, attack, decay)
    out = []
    phase = 0.0
    for i in range(n):
        t = i / RATE
        f = freq(t) if callable(freq) else freq
        phase += TAU * f / RATE
        v = 0.0
        for ratio, amp in partials:
            if f * ratio < RATE / 2 - 200:  # stay below Nyquist: no aliasing
                v += amp * math.sin(phase * ratio)
        out.append(v * env[i])
    return out


class Biquad:
    """RBJ cookbook band-pass (constant peak gain) / low-pass filter."""

    def __init__(self, kind, freq, q=0.8):
        w = TAU * freq / RATE
        alpha = math.sin(w) / (2 * q)
        c = math.cos(w)
        if kind == "bp":
            b0, b1, b2 = alpha, 0.0, -alpha
        else:  # low-pass
            b0, b1, b2 = (1 - c) / 2, 1 - c, (1 - c) / 2
        a0, a1, a2 = 1 + alpha, -2 * c, 1 - alpha
        self.b = (b0 / a0, b1 / a0, b2 / a0)
        self.a = (a1 / a0, a2 / a0)
        self.x1 = self.x2 = self.y1 = self.y2 = 0.0

    def __call__(self, x):
        b0, b1, b2 = self.b
        a1, a2 = self.a
        y = b0 * x + b1 * self.x1 + b2 * self.x2 - a1 * self.y1 - a2 * self.y2
        self.x2, self.x1, self.y2, self.y1 = self.x1, x, self.y1, y
        return y


def noise_burst(seconds, rng, center, q=0.8, attack=0.002, decay=0.03, sweep=None):
    """Band-passed noise; `sweep(t)` (Hz) moves the band's centre over time."""
    n = int(seconds * RATE)
    env = env_exp(n, attack, decay)
    out = []
    bq = Biquad("bp", center, q)
    for i in range(n):
        if sweep and i % 32 == 0:  # re-tune the filter every 2 ms (keeps its state: smooth)
            nb = Biquad("bp", sweep(i / RATE), q)
            nb.x1, nb.x2, nb.y1, nb.y2 = bq.x1, bq.x2, bq.y1, bq.y2
            bq = nb
        out.append(bq(rng.uniform(-1, 1)) * env[i])
    return out


# ------------------------------------------------------------------------------- effects
# Each effect's shaping numbers are keyword arguments whose defaults are the shipped take, so
# VARIANTS below can ask for an alternative take without a second copy of the recipe.
def stroke(rng, freq=760, length=0.11, decay=0.028, wood=0.18, thump=0.25):
    """A muted marimba-ish "pup": a soft fundamental, a quiet 4th partial (the woody bar mode),
    a tiny felt-mallet thump. Short and round so 5 a second never grates."""
    s = tone(length, freq, ((1.0, 1.0), (3.9, wood), (2.0, 0.12)), attack=0.004, decay=decay)
    mix(s, noise_burst(0.02, rng, 1800, q=0.7, decay=0.004), gain=thump)
    return s


def sparkle(rng, notes=(1568, 2093, 2637, 3136), step=0.05, decay=0.09, length=0.42):
    """A quick rising twinkle: bell notes (inharmonic partials, like a small chime)."""
    s = silence(0.0)
    for k, f in enumerate(notes):
        bell = tone(0.30, f, ((1.0, 1.0), (2.76, 0.35), (5.4, 0.12)), attack=0.002, decay=decay)
        mix(s, bell, at=k * step, gain=0.8 - 0.1 * k)
    return s[: int(length * RATE)]


def thud(seconds, f_hi, f_lo, decay, rng, click=0.35):
    """A cartoon thud: a falling sine with strong 2nd/3rd harmonics (so a tiny speaker still
    hears it) and a short noise "contact"."""
    def f(t):
        return f_lo + (f_hi - f_lo) * math.exp(-t / 0.03)
    # Fundamental kept light: the ear infers it from the harmonics ("missing fundamental"),
    # which is all a tiny speaker can play anyway.
    s = tone(seconds, f, ((1.0, 0.35), (2.0, 0.85), (3.0, 0.6), (4.0, 0.3)), attack=0.002, decay=decay)
    mix(s, noise_burst(0.05, rng, 900, q=0.6, decay=0.012), gain=click)
    return s


def topple(rng, whoosh=0.34, swing=2600, airy=0.7, thud_at=0.30, thud_hi=480, thud_lo=240,
           thud_decay=0.06):
    """A whoosh (noise whose band sweeps up, then down) into a soft cartoon thud."""
    s = noise_burst(whoosh, rng, 900, q=1.2, attack=0.22 * (whoosh / 0.34), decay=0.05,
                    sweep=lambda t: 700 + swing * math.sin(math.pi * min(t / whoosh, 1.0)))
    s = [v * airy for v in s]
    mix(s, thud(0.18, thud_hi, thud_lo, thud_decay, rng), at=thud_at)
    return s


def bump(rng, f_hi=440, f_lo=250, decay=0.035, click=0.25, length=0.12):
    """A small soft thud for each bounce of a roll."""
    return thud(length, f_hi, f_lo, decay, rng, click=click)


def pop(rng, lo=520, rise=760, wobble=0.05, length=0.26, decay=0.075):
    """A cheerful pop that springs up in pitch with a little boing wobble."""
    def f(t):
        return (lo + rise * (1 - math.exp(-t / 0.025))) * (1 + wobble * math.sin(TAU * 24 * t) * math.exp(-t / 0.08))
    s = tone(length, f, ((1.0, 1.0), (2.0, 0.25)), attack=0.002, decay=decay)
    mix(s, noise_burst(0.015, rng, 2500, q=0.7, decay=0.003), gain=0.4)
    return s


def dizzy(rng, top=1150, drop=450, slide=0.8, length=0.82, wobble_hz=7.5, depth=0.09):
    """A slide-whistle wobble: a pure tone sliding down while wobbling fast, comic."""
    def f(t):
        return (top - drop * (t / slide)) * (1 + depth * math.sin(TAU * wobble_hz * t))
    n = int(length * RATE)
    s = tone(length, f, ((1.0, 1.0), (2.0, 0.12)), attack=0.03, decay=10.0)
    # Swell in, hold, fade out (a breathier whistle than a plain decay).
    for i in range(n):
        t = i / RATE
        s[i] *= min(1.0, t / 0.05) * min(1.0, (length - t) / 0.15)
    return s


def heartbeat(rng, base=210, gap=0.16, dub=0.7, muffle=1400, decay=0.035):
    """A soft lub-dub: two muffled thumps (low sine + harmonics through a low-pass)."""
    s = silence(0.0)
    for at, g in ((0.0, 1.0), (gap, dub)):
        t = tone(0.12, lambda x: base + 70 * math.exp(-x / 0.02), ((1.0, 0.3), (2.0, 0.9), (3.0, 0.6), (4.0, 0.25)),
                 attack=0.006, decay=decay)
        lp = Biquad("lp", muffle, 0.7)
        mix(s, [lp(v) for v in t], at=at, gain=g)
    return s


def shiver(rng, length=0.27, freqs=(2100, 2500), gap=(0.018, 0.028)):
    """Tiny chattering ticks, like teeth: a dozen short wooden clicks, slightly irregular."""
    s = silence(0.0)
    t = 0.0
    k = 0
    while t < length:
        f = freqs[k % 2]
        click = tone(0.02, f * rng.uniform(0.95, 1.05), ((1.0, 1.0), (2.3, 0.3)), attack=0.0008, decay=0.004)
        mix(s, click, at=t, gain=rng.uniform(0.6, 1.0))
        t += rng.uniform(*gap)
        k += 1
    return s


def strain(rng, length=0.36, bands=(1100, 2300), ticks=55, ticks_rise=70):
    """A creak: an irregular train of tiny impulses ringing a resonant (wood-like) filter, its
    pitch wandering up as the strain builds."""
    n = int(length * RATE)
    bq1, bq2 = Biquad("bp", bands[0], 6.0), Biquad("bp", bands[1], 5.0)
    out = []
    next_tick = 0
    for i in range(n):
        t = i / RATE
        x = 0.0
        if i >= next_tick:
            x = 1.0
            rate = ticks + ticks_rise * (t / length)  # impulses per second, rising
            next_tick = i + int(RATE / rate * rng.uniform(0.7, 1.3))
        y = bq1(x) + 0.6 * bq2(x)
        out.append(y * min(1.0, t / 0.04) * min(1.0, (length - t) / 0.06))
    return out


def big_pop(rng, lo=380, rise=620, length=0.32, decay=0.09, burst=0.6):
    """The synth half of the hatch pop: a bigger, lower pop with a noise burst."""
    def f(t):
        return lo + rise * (1 - math.exp(-t / 0.03))
    s = tone(length, f, ((1.0, 1.0), (2.0, 0.4), (3.0, 0.15)), attack=0.002, decay=decay)
    mix(s, noise_burst(0.05, rng, 1600, q=0.6, decay=0.015), gain=burst)
    return s


def fanfare(rng, notes=(523.25, 659.25, 783.99), step=0.11, chord=(1046.5, 1318.5, 1568.0),
            chord_at=0.33, hold=0.85, length=1.22, twinkle=0.35, twinkle_at=0.40):
    """A happy rising arpeggio (C major: C E G C) landing on a held chord, with a twinkle."""
    def note(f, seconds, decay):
        return tone(seconds, f, ((1.0, 1.0), (2.0, 0.22), (3.0, 0.3), (5.0, 0.08)), attack=0.006, decay=decay)
    s = silence(0.0)
    for k, f in enumerate(notes):
        mix(s, note(f, 0.22, 0.09), at=k * step, gain=0.75)
    for f in chord:  # the landing chord, held
        mix(s, note(f, hold, 0.28 * (hold / 0.85)), at=chord_at, gain=0.5)
    mix(s, sparkle(rng), at=twinkle_at, gain=twinkle)
    return s[: int(length * RATE)]


def snap(rng, body=1300, clack=3200, decay=0.014, crunch=0.45, length=0.14):
    """Jaws snapping shut on a caught treat: a hard, bright teeth clack (a ringing knock that
    drops a little in pitch, plus a sharp noise tick), then a quick crumbly crunch of biscuit."""
    s = tone(length, lambda t: body * (1 + 0.25 * math.exp(-t / 0.01)), ((1.0, 1.0), (2.7, 0.4), (4.1, 0.15)),
             attack=0.0008, decay=decay)
    mix(s, noise_burst(0.03, rng, clack, q=1.4, attack=0.0005, decay=0.004), gain=0.9)
    if crunch:
        mix(s, noise_burst(0.08, rng, 2200, q=0.6, attack=0.002, decay=0.02), at=0.012, gain=crunch)
    return s[: int(length * RATE)]


def bonk(rng, hi=820, lo=500, fall=0.04, decay=0.07, wood=0.35, wobble=0.0, length=0.26, click=0.3):
    """A cartoon bonk (a biscuit off a puppy's head): a hollow, coconut-ish knock whose pitch
    drops fast, an inharmonic "wood" partial for the hollowness, and a soft contact tick.
    Comic, not painful: no low thud and no crack."""
    def f(t):
        return (lo + (hi - lo) * math.exp(-t / fall)) * (1 + wobble * math.sin(TAU * 18 * t) * math.exp(-t / 0.1))
    s = tone(length, f, ((1.0, 1.0), (2.0, 0.35), (2.92, wood), (4.1, 0.1)), attack=0.001, decay=decay)
    mix(s, noise_burst(0.03, rng, 1500, q=0.8, decay=0.006), gain=click)
    return s


def gloop(rng, lo=260, hi=620, length=0.14, decay=0.045):
    """A cartoon swallow ("glk"): a short tone springing up in pitch. The fundamental sits
    below what the Core2 can play, so the 2nd and 3rd harmonics carry it. Layered onto the
    sausage dog's gulp by export_device.py."""
    def f(t):
        return lo + (hi - lo) * (1 - math.exp(-t / 0.03))
    return tone(length, f, ((1.0, 0.6), (2.0, 0.9), (3.0, 0.45), (4.0, 0.15)), attack=0.004, decay=decay)


def boop(rng, lo=720, hi=1080, glide=0.03, length=0.16, decay=0.045, wobble=0.0, tick=0.15):
    """A tap on the pet's nose: a tiny round "bwip", a soft sine springing up in pitch (a bit
    like a water drop), with a felt-soft tick for the touch. Sits well inside what the Core2's
    speaker plays, and short enough to tap repeatedly."""
    def f(t):
        return (lo + (hi - lo) * (1 - math.exp(-t / glide))) * (1 + wobble * math.sin(TAU * 30 * t))
    s = tone(length, f, ((1.0, 1.0), (2.0, 0.15), (3.0, 0.04)), attack=0.004, decay=decay)
    mix(s, noise_burst(0.015, rng, 2200, q=0.7, decay=0.003), gain=tick)
    return s


def flop(rng, brush=0.35, f_hi=330, f_lo=170, decay=0.07, muffle=1600, settle=0.0, length=0.34):
    """The pet flopping onto its back on a rug: a soft brush of fur on rug as it rolls, then a
    muffled body thump (a falling tone carried by its harmonics, low-passed like a cushioned
    landing, with a slow 6 ms attack so it never cracks). `settle` adds a smaller second bump
    as the legs come down."""
    s = [v * brush for v in noise_burst(0.12, rng, 1200, q=0.6, attack=0.05, decay=0.03)]

    def body(f_hi, f_lo, gain, at):
        def f(t):
            return f_lo + (f_hi - f_lo) * math.exp(-t / 0.04)
        t = tone(0.24, f, ((1.0, 0.35), (2.0, 0.85), (3.0, 0.5), (4.0, 0.2)), attack=0.006, decay=decay)
        mix(t, noise_burst(0.05, rng, 600, q=0.7, attack=0.004, decay=0.02), gain=0.4)
        lp = Biquad("lp", muffle, 0.7)
        mix(s, [lp(v) for v in t], at=at, gain=gain)

    body(f_hi, f_lo, 1.0, 0.07)
    if settle:
        body(f_hi * 1.2, f_lo * 1.2, settle, 0.2)
    return s[: int(length * RATE)]


def snore_whistle(rng, f0=1500, f1=1850, length=0.46, vib_hz=6.0, vib_depth=0.02, air=0.5):
    """A tiny whistle through the nose on a snore's out-breath: a thin sine that glides up a
    little with a wobble, in a swell of airy noise (layered under the recorded snore by
    export_device.py, never played alone)."""
    n = int(length * RATE)
    s = tone(length, lambda t: (f0 + (f1 - f0) * t / length) * (1 + vib_depth * math.sin(TAU * vib_hz * t)),
             attack=0.001, decay=10.0)
    breath = noise_burst(length, rng, f0 * 1.1, q=1.5, attack=0.001, decay=10.0)
    swell = [math.sin(math.pi * (i / n)) ** 2 for i in range(n)]
    return [(s[i] + air * breath[i]) * swell[i] for i in range(n)]


def cant_afford(rng, notes=(800, 680), note_len=0.11, gap=0.035, decay=0.045, partials=((1.0, 1.0), (2.0, 0.2), (3.0, 0.05)),
                attack=0.008, soft=0.0, length=0.34):
    """The shop's "nope" (not enough coins): two soft round notes a little way down, "bu-bup",
    like a gentle shake of the head. A small step (under a minor third) so it reads as a polite
    no, not a sad trombone; slow-ish 8 ms attack so there is no click, no buzz, no error ping.
    `soft` adds a breath of noise under each note (the muffled, mouth-ish take)."""
    s = []
    for k, f in enumerate(notes):
        n = tone(note_len, f, partials, attack=attack, decay=decay)
        if soft:
            mix(n, noise_burst(note_len, rng, f * 1.2, q=1.2, attack=attack, decay=decay), gain=soft)
        mix(s, n, at=k * (note_len + gap), gain=1.0 - 0.15 * k)
    return s[: int(length * RATE)]


def cant_afford_taps(rng, hi=(900, 700), fall=0.02, decay=0.04, wood=0.5, gap=0.15, length=0.34):
    """Take B: two muffled wood taps, the second lower ("tok-tuk"): hollow knocks with a quick pitch
    drop, rounded by a low-pass so they are soft and woody, not a bonk."""
    s = []
    lp = Biquad("lp", 2200, 0.7)
    for k, f in enumerate(hi):
        def fr(t, f=f):
            return f * 0.85 + f * 0.15 * math.exp(-t / fall)
        t = tone(0.14, fr, ((1.0, 1.0), (2.0, 0.2), (2.92, wood), (4.1, 0.06)), attack=0.002, decay=decay)
        mix(t, noise_burst(0.02, rng, 1400, q=0.8, decay=0.005), gain=0.12)
        mix(s, [lp(v) for v in t], at=k * gap, gain=1.0 - 0.2 * k)
    return s[: int(length * RATE)]


def cant_afford_hum(rng, f0=460, f1=400, pulse=0.13, gap=0.05, nasal=1500, length=0.4):
    """Take C: a closed-mouth "mm-mm": two short hums, a buzzy voice tone (rich harmonics) squeezed
    through a low-pass, the second a little lower. The fundamental stays above the speaker's floor."""
    s = []
    lp = Biquad("lp", nasal, 1.2)
    for k, f in enumerate((f0, f1)):
        n = int(pulse * RATE)
        ph = 0.0
        t = []
        for i in range(n):
            ph += TAU * f * (1 + 0.012 * math.sin(TAU * 6 * i / RATE)) / RATE
            v = sum(math.sin(ph * h) / h for h in range(1, 9))
            e = math.sin(math.pi * i / n) ** 0.8
            t.append(v * e)
        mix(s, [lp(v) for v in t], at=k * (pulse + gap), gain=1.0 - 0.1 * k)
    return s[: int(length * RATE)]


def page_turn(rng, centre=3000, length=0.2, rise=0.07, decay=0.05, flick=0.5, sweep=(1800, 4200), q=0.9):
    """Turning a sticker-book page: a short paper flick. Band-passed noise whose band sweeps up as
    the page lifts (a soft swell, no hard edge), then a tiny dry "tick" as it lands. Quiet."""
    n = int(length * RATE)
    lo, hi = sweep

    def centre_at(t):
        return lo + (hi - lo) * min(1.0, t / (length * 0.8))
    s = noise_burst(length, rng, centre, q=q, attack=rise, decay=decay, sweep=centre_at)
    # reshape: swell in over `rise`, then fall away; noise_burst's env peaks at the end of its attack
    mix(s, noise_burst(0.025, rng, hi * 0.8, q=0.8, attack=0.001, decay=0.008), at=rise + 0.02, gain=flick)
    return s[:n]

# Fetch and the free ball (Stage 7, issue #22): claws on a wooden floor and a light throw whoosh.
def claw_step(rng, tick=3200, tock=1100, decay=0.007, tock_decay=0.014, body=0.0, length=0.05):
    """One paw landing on a wooden floor: a bright claw tick, a short wood "tock" under it and,
    for a heavier dog, a duller pad thump. All of it sits above the speaker's ~400 Hz floor."""
    s = noise_burst(length, rng, tick, q=1.3, attack=0.0008, decay=decay)
    mix(s, tone(length, tock, partials=((1.0, 1.0), (2.3, 0.3)), attack=0.001, decay=tock_decay), gain=0.55)
    if body:
        mix(s, noise_burst(length, rng, 700, q=0.9, attack=0.002, decay=0.012), gain=body)
    return s


def patter(rng, steps=4, spacing=0.07, tick=3600, tock=1250, decay=0.006, tock_decay=0.012, body=0.0,
           wobble=0.12, length=None):
    """A little run of paw steps, one stride of a trot. The steps are evenly spaced (with a small
    seeded wobble in gain and timing) and the clip is steps x spacing long, so repeating it back
    to back keeps the same rhythm across the join. Louder and softer steps alternate, as paws do."""
    n = int((length or steps * spacing) * RATE)
    out = [0.0] * n
    for k in range(steps):
        at = k * spacing + rng.uniform(-wobble, wobble) * spacing
        g = (1.0 if k % 2 == 0 else 0.7) * rng.uniform(0.85, 1.0)
        mix(out, claw_step(rng, tick * rng.uniform(0.92, 1.08), tock * rng.uniform(0.95, 1.05), decay,
                           tock_decay, body), at=max(0.0, at), gain=g)
    return out[:n]


def patter_sausage(rng, **kw):
    """The sausage dog's patter: tiny, quick, light paws (five steps in about a quarter second)."""
    kw = {"steps": 5, "spacing": 0.052, "tick": 3900, "tock": 1350, "decay": 0.005, "tock_decay": 0.01, **kw}
    return patter(rng, **kw)


def patter_husky(rng, **kw):
    """The husky's patter: heavier, slower strides with a duller pad thump under each claw tick."""
    kw = {"steps": 3, "spacing": 0.1, "tick": 2700, "tock": 850, "decay": 0.009, "tock_decay": 0.02,
          "body": 0.5, **kw}
    return patter(rng, **kw)


def skid(rng, length=0.42, top=3400, bottom=1500, scrabble_hz=60.0, ticks=5, thump=0.5):
    """The husky's claws skidding on the boards as it brakes: a rasping scrape (band-passed noise
    chopped at a claw-scrabble rate, its band sliding down as it slows), a few ticks whose gaps
    open up as it loses speed, and a soft pad thump when it stops."""
    n = int(length * RATE)
    out = [0.0] * n
    bq = Biquad("bp", top, 1.0)
    phase = 0.0
    for i in range(n):
        t = i / RATE
        if i % 32 == 0:
            nb = Biquad("bp", top + (bottom - top) * min(1.0, t / (length * 0.85)), 1.0)
            nb.x1, nb.x2, nb.y1, nb.y2 = bq.x1, bq.x2, bq.y1, bq.y2
            bq = nb
        slow = 1.0 - 0.55 * min(1.0, t / length)  # the scrabble slows as the dog does
        phase += scrabble_hz * slow / RATE
        chop = 0.35 + 0.65 * max(0.0, math.sin(TAU * phase)) ** 2
        swell = min(1.0, t / 0.03) * math.exp(-max(0.0, t - 0.1) / (length * 0.55))
        out[i] = bq(rng.uniform(-1, 1)) * chop * swell
    gap, at = 0.045, 0.02
    for k in range(ticks):
        mix(out, claw_step(rng, 2800, 900, 0.008, 0.016, 0.3), at=at, gain=0.9 * (1 - 0.1 * k))
        at += gap
        gap *= 1.3
    mix(out, noise_burst(0.12, rng, 650, q=0.9, attack=0.004, decay=0.03), at=min(length - 0.1, at), gain=thump)
    return out


def throw(rng, length=0.22, sweep=(1400, 3600, 2200), rise=0.07, decay=0.06, q=0.7):
    """A light whoosh for a ball flicked away: soft band-passed noise swelling in and thinning out
    as its band rises and falls. Quiet, round, no sharp edge."""
    a, b, c = sweep

    def centre(t):
        u = t / length
        return a + (b - a) * (u / 0.45) if u < 0.45 else b + (c - b) * ((u - 0.45) / 0.55)
    return noise_burst(length, rng, a, q=q, attack=rise, decay=decay, sweep=centre)


# Growing up (Stage 8, issue #34): the signs, then the moment. All synthesized, all with their energy above
# ~400 Hz: the speaker can't play below that, so the tummy and the stretch read through their mid-frequency
# formants and bubbles rather than any bass, and the soft paws are carried by a 500-900 Hz "pad", not a click.
def pace(rng, steps=7, spacing=0.2, pad=720, pad_q=1.1, wood=520, decay=0.02, soft=0.5, pair=0.05,
         length=1.5, lead=0.12):
    """A restless pad-pad trot on a wooden floor, one trip (about 1.5 s). Each footfall is a SOFT pad: a
    band-passed noise puff with a slowish attack (no claw tick) and a faint wood "tock" under it; paws land in
    near-pairs (front, back) like a walking dog, with a seeded wobble in timing and gain. The pad sits at
    500-900 Hz so the speaker plays it; nothing above ~2 kHz, so it never skitters."""
    n = int(length * RATE)
    out = [0.0] * n
    for k in range(steps):
        base = lead + k * spacing + rng.uniform(-0.12, 0.12) * spacing
        for j, (dt, g) in enumerate(((0.0, 1.0), (pair, 0.7))):
            f = pad * rng.uniform(0.92, 1.08) * (0.9 if j else 1.0)
            step = noise_burst(0.09, rng, f, q=pad_q, attack=0.005, decay=decay)
            mix(step, tone(0.09, wood * rng.uniform(0.95, 1.05), ((1.0, 1.0), (2.1, 0.2)), attack=0.004,
                           decay=decay * 1.2), gain=soft)
            swell = 0.7 + 0.3 * math.sin(math.pi * min(1.0, base / (length - 0.2)))  # a touch louder mid-trip
            mix(out, step, at=max(0.0, base + dt), gain=g * swell * rng.uniform(0.8, 1.0))
    return out[:n]


def pace_sausage(rng, **kw):
    """The sausage dog: light and quick: short legs, eight soft pairs, a higher, drier pad."""
    kw = {"steps": 8, "spacing": 0.2, "pad": 820, "wood": 600, "decay": 0.016, "pair": 0.042, **kw}
    return pace(rng, **kw)


def pace_husky(rng, **kw):
    """The husky: a little heavier: six slower pairs, a rounder, lower pad with more thump."""
    kw = {"steps": 6, "spacing": 0.27, "pad": 680, "wood": 500, "decay": 0.028, "pair": 0.06, "soft": 0.8, **kw}
    return pace(rng, **kw)


def tummy_rumble(rng, length=1.15, flutter=(40.0, 27.0), formants=(640, 1150), bubbles=6, bubble_lo=420,
                 bubble_hi=900, squelch=0.55, surges=2):
    """A real stomach growl, not a bass rumble: an irregular, slowing flutter of resonant pulses (30-40 a second)
    that ring in the 600-1200 Hz formants where the speaker can play them, a wet squelchy hiss that wobbles
    between them, and a scatter of rising "blup" bubbles. The flutter rate drifts down and the whole thing swells
    in `surges` waves, as a gut does."""
    n = int(length * RATE)
    out = [0.0] * n
    filters = [Biquad("bp", f, 3.0) for f in formants]
    wet = Biquad("bp", 950, 1.4)
    phase = 0.0
    lfo = rng.uniform(0, TAU)
    for i in range(n):
        t = i / RATE
        u = t / length
        rate = flutter[0] + (flutter[1] - flutter[0]) * u + 4.0 * math.sin(TAU * 2.3 * t + lfo)
        phase += rate / RATE
        pulse = 0.0
        if phase >= 1.0:
            phase -= 1.0 + rng.uniform(-0.25, 0.25)
            pulse = rng.uniform(0.5, 1.0) * 6.0
        grow = sum(f(pulse) for f in filters)
        slosh = (0.5 + 0.5 * math.sin(TAU * 4.5 * t + lfo * 2)) ** 2
        v = grow + squelch * 0.9 * wet(rng.uniform(-1, 1)) * slosh
        swell = math.sin(math.pi * min(1.0, u * 1.02)) ** 0.8 * (0.65 + 0.35 * math.sin(TAU * surges * u - 1.2))
        out[i] = v * swell
    for k in range(bubbles):
        at = rng.uniform(0.08, length - 0.2)
        f0 = rng.uniform(bubble_lo, bubble_hi)
        dur = rng.uniform(0.05, 0.09)
        blup = tone(dur + 0.05, lambda t, f0=f0, dur=dur: f0 * (1.0 + 0.7 * min(1.0, t / dur)),
                    ((1.0, 1.0), (2.0, 0.3)), attack=0.004, decay=0.022)
        mix(out, blup, at=at, gain=rng.uniform(0.35, 0.7))
    return out


def stretch(rng, f_lo=330.0, f_hi=520.0, f_rel=300.0, length=1.4, rise=0.55, nasal=(450, 1100), open_=(780, 1350),
            breath=0.22, wobble_hz=5.5):
    """A dog's stretching groan: "nnnnngh" rising as it pushes up tall (a voiced buzz through nasal formants,
    straining a little), then a contented "aaah" release as the pitch settles and the mouth opens, ending on a
    breath. Built from harmonics weighted by moving formants, so the energy sits at 450-1500 Hz, well above the
    speaker's floor, and there is nothing percussive in it: no crack, no pop, no creak."""
    n = int(length * RATE)
    out = [0.0] * n
    phase = 0.0
    air = Biquad("bp", 1600, 0.8)
    jit = 0.0
    for i in range(n):
        t = i / RATE
        u = t / length
        if u < rise:  # push: eased climb
            a = u / rise
            f0 = f_lo + (f_hi - f_lo) * (a * a * (3 - 2 * a))
            open_amt = 0.0
            amp = 0.25 + 0.75 * a ** 0.8
        else:  # release: pitch settles, mouth opens, level falls away
            a = (u - rise) / (1 - rise)
            f0 = f_hi + (f_rel - f_hi) * (1 - (1 - a) ** 2)
            open_amt = min(1.0, a * 2.5)
            amp = (1 - a) ** 1.3
        jit += (rng.uniform(-1, 1) - jit) * 0.02  # slow, irregular strain in the voice
        f0 *= 1.0 + 0.012 * math.sin(TAU * wobble_hz * t) * min(1.0, u * 3) + 0.01 * jit
        phase += TAU * f0 / RATE
        f1 = nasal[0] + (open_[0] - nasal[0]) * open_amt
        f2 = nasal[1] + (open_[1] - nasal[1]) * open_amt
        v, h = 0.0, 1
        while f0 * h < 3800:
            fh = f0 * h
            w = (math.exp(-0.5 * ((fh - f1) / 160.0) ** 2) + 0.7 * math.exp(-0.5 * ((fh - f2) / 260.0) ** 2)
                 + 0.12) / h ** 0.7
            v += w * math.sin(phase * h)
            h += 1
        breathy = air(rng.uniform(-1, 1)) * breath * (0.6 + 0.8 * open_amt + 0.4 * (1 - amp))
        out[i] = (v * 0.45 + breathy) * amp
    return out


def stretch_sausage(rng, **kw):
    """The sausage dog's stretch: a smaller, higher, quicker groan."""
    kw = {"f_lo": 400.0, "f_hi": 640.0, "f_rel": 380.0, "length": 1.25, **kw}
    return stretch(rng, **kw)


def stretch_husky(rng, **kw):
    """The husky's stretch: bigger and longer, a deeper groan with more breath in the release."""
    kw = {"f_lo": 340.0, "f_hi": 490.0, "f_rel": 310.0, "length": 1.7, "rise": 0.5, "breath": 0.3, **kw}
    return stretch(rng, **kw)


def grow_ready(rng, notes=(1568.0, 2349.0), step=0.17, tail=(2637.0, 3136.0, 3951.0), tail_at=0.36, tail_step=0.065,
               decay=0.16, length=0.62):
    """A bouncing "!" appears: a curious, bright "ding-ding" (G6, then D7 a fifth up, bell partials slightly
    detuned for a shimmer), then a quick rising twinkle trailing off."""
    s = silence(0.0)
    for k, f in enumerate(notes):
        for det, g in ((1.0, 1.0), (1.004, 0.6)):
            bell = tone(0.45, f * det, ((1.0, 1.0), (2.76, 0.35), (5.4, 0.12)), attack=0.002, decay=decay)
            mix(s, bell, at=k * step, gain=g * (0.8 + 0.25 * k))
    for k, f in enumerate(tail):
        mix(s, tone(0.25, f, ((1.0, 1.0), (2.76, 0.25)), attack=0.002, decay=0.07), at=tail_at + k * tail_step,
            gain=0.5 - 0.1 * k)
    return s[: int(length * RATE)]


def grow_tap(rng, length=0.5, sweep=(900, 6500), swell=0.28, glide=(1100, 3600), shimmer_hz=24.0, ping=3951.0):
    """The tap that starts it: a whoosh-up shimmer. Airy noise whose band sweeps up as it swells, a sine glide
    with a fast tremolo riding it (the shimmer), and a bright ping at the top of the sweep."""
    n = int(length * RATE)
    lo, hi = sweep

    def centre(t):
        return lo * (hi / lo) ** min(1.0, t / (length * 0.85))
    air = noise_burst(length, rng, lo, q=0.9, attack=swell, decay=0.1, sweep=centre)
    glide_f = lambda t: glide[0] * (glide[1] / glide[0]) ** min(1.0, t / (length * 0.85))
    sine = tone(length, glide_f, ((1.0, 1.0), (2.0, 0.3)), attack=swell * 0.8, decay=0.12)
    for i in range(len(sine)):
        sine[i] *= 0.55 + 0.45 * math.sin(TAU * shimmer_hz * i / RATE)
    out = [a * 1.2 + b * 0.5 for a, b in zip(air, sine)]
    mix(out, tone(0.2, ping, ((1.0, 1.0), (2.76, 0.3)), attack=0.002, decay=0.06), at=length * 0.62, gain=0.45)
    return out[:n]


def grow_build(rng, length=3.0, rate0=3.0, rate1=17.0, f0=620.0, f1=2500.0, air_gain=0.35, depth=0.8):
    """About 3 s of glowing: a shimmering riser. A stack of detuned partials climbs from f0 to f1 while its
    loudness pulses, the pulse rate accelerating from rate0 to rate1 a second (the puppy pulses faster and
    faster); a bright airy noise band climbs with it; the level climbs too, ending on its peak. Nothing below
    ~600 Hz, so the speaker plays all of it."""
    n = int(length * RATE)
    out = [0.0] * n
    ph = [0.0, 0.0, 0.0, 0.0]
    ratios = (1.0, 1.5, 2.0, 2.52)
    gains = (1.0, 0.55, 0.45, 0.25)
    pulse = 0.0
    air = Biquad("bp", 2000, 1.0)
    for i in range(n):
        t = i / RATE
        u = t / length
        rate = rate0 + (rate1 - rate0) * u ** 1.4
        pulse += TAU * rate / RATE
        gate = (0.5 + 0.5 * math.cos(pulse)) ** 2  # a pulse peaks at phase 0
        gate = (1 - depth) + depth * gate
        f = f0 * (f1 / f0) ** (u ** 0.9)
        v = 0.0
        for k in range(4):
            ph[k] += TAU * f * ratios[k] * (1.0 + 0.003 * k) / RATE
            if f * ratios[k] < 7000:
                v += gains[k] * math.sin(ph[k])
        if i % 64 == 0:
            nb = Biquad("bp", f * 1.8, 1.0)
            nb.x1, nb.x2, nb.y1, nb.y2 = air.x1, air.x2, air.y1, air.y2
            air = nb
        v += air_gain * 2.0 * air(rng.uniform(-1, 1))
        level = 0.18 + 0.82 * u ** 1.2
        out[i] = v * gate * level
    return out


def grow_pop(rng, length=0.62, burst=0.9, chord=(1046.5, 1318.5, 1568.0, 2093.0), decay=0.22, sparkle_at=0.07):
    """The white flash where the puppy becomes the teen: bigger and brighter than the hatch pop. A hard
    broadband burst of bright air, a sharp sweeping "pop" (500 to 1500 Hz), a ringing major chord of bells that
    blooms and fades, and a showering twinkle on top."""
    out = noise_burst(0.3, rng, 3200, q=0.45, attack=0.001, decay=0.07)
    out = [v * burst for v in out]
    mix(out, tone(0.2, lambda t: 500 + 1000 * min(1.0, t / 0.05), ((1.0, 1.0), (2.0, 0.6), (3.0, 0.3)),
                  attack=0.001, decay=0.05), gain=0.9)
    for f in chord:
        for det in (1.0, 1.005):
            mix(out, tone(0.6, f * det, ((1.0, 1.0), (2.76, 0.3), (5.4, 0.1)), attack=0.004, decay=decay), at=0.02,
                gain=0.4)
    for k, f in enumerate((2637.0, 3136.0, 3951.0, 4186.0, 5274.0)):
        mix(out, tone(0.25, f, ((1.0, 1.0), (2.76, 0.2)), attack=0.002, decay=0.08), at=sparkle_at + k * 0.045,
            gain=0.45 - 0.05 * k)
    return out[: int(length * RATE)]


def generate(seed=7):
    """All synthesized effects: {name: [float samples at RATE]} (unnormalized)."""
    rng = random.Random(seed)
    return {
        "stroke": stroke(rng),
        "sparkle": sparkle(rng),
        "topple": topple(rng),
        "bump": bump(rng),
        "pop": pop(rng),
        "dizzy": dizzy(rng),
        "heartbeat": heartbeat(rng),
        "shiver": shiver(rng),
        "strain": strain(rng),
        "big_pop": big_pop(rng),  # layered into hatch_pop by export_device.py
        "fanfare": fanfare(rng),
        # Added for the baby's meals and treats (Stage 5). Appended after the egg set so the
        # shared generator still gives the egg sounds exactly the noise they had before.
        "snap": snap(rng),
        "bonk": bonk(rng),
        "gloop": gloop(rng),  # layered into gulp by export_device.py
        # Stroking (Stage 5 slice 3), appended last for the same reason.
        "boop": boop(rng),
        "flop": flop(rng),
        # Sleep (Stage 5 slice 4): the snore's whistle layer, appended last for the same reason.
        "snore_whistle": snore_whistle(rng),  # layered into snore_sausage take C by export_device.py
        # Shop and sticker book (Stage 7), appended last for the same reason.
        "cant_afford": cant_afford(rng),
        "page_turn": page_turn(rng),
        # Fetch and the free ball (Stage 7, issue #22), appended last for the same reason.
        "patter_sausage": patter_sausage(rng),
        "patter_husky": patter_husky(rng),
        "skid_husky": skid(rng),
        "ball_throw": throw(rng),
        # Growing up (Stage 8, issue #34), appended last for the same reason.
        "pace_sausage": pace_sausage(rng),
        "pace_husky": pace_husky(rng),
        "tummy_rumble": tummy_rumble(rng),
        "stretch_sausage": stretch_sausage(rng),
        "stretch_husky": stretch_husky(rng),
        "grow_ready": grow_ready(rng),
        "grow_tap": grow_tap(rng),
        "grow_build": grow_build(rng),
        "grow_pop": grow_pop(rng),
    }


# ------------------------------------------------------------------------------ variants
# Two alternative takes per effect (B and C; A is the shipped default above), for judging
# side by side in sfx_review.html. Each is (one-line description, keyword overrides). They are
# only written by `export_device.py --variants`, to sounds/device/variants/; the shipped set
# never uses them until a pick is copied into the defaults above.
VARIANTS = {
    "stroke": {
        "b": ("softer and lower: rounder, less woody, barely any mallet",
              dict(freq=620, decay=0.034, wood=0.08, thump=0.12)),
        "c": ("brighter and shorter: a crisp little tick",
              dict(freq=940, length=0.08, decay=0.018, wood=0.28, thump=0.4)),
    },
    "sparkle": {
        "b": ("three slower, lower bell notes", dict(notes=(1319, 1760, 2349), step=0.07, length=0.44)),
        "c": ("five quick, higher notes: more glitter", dict(notes=(2093, 2637, 3136, 3520, 4186), step=0.035,
                                                             decay=0.07, length=0.38)),
    },
    "topple": {
        "b": ("short whoosh, harder thud", dict(whoosh=0.24, airy=0.55, thud_at=0.2, thud_hi=560, thud_decay=0.07)),
        "c": ("long airy whoosh, softer thud", dict(whoosh=0.46, swing=3200, airy=0.85, thud_at=0.42,
                                                    thud_hi=420, thud_decay=0.045)),
    },
    "bump": {
        "b": ("deeper and a touch longer", dict(f_hi=380, f_lo=210, decay=0.05, length=0.15)),
        "c": ("tighter and clickier", dict(f_hi=560, f_lo=320, decay=0.022, click=0.45, length=0.09)),
    },
    "pop": {
        "b": ("bigger boing: more wobble, longer", dict(wobble=0.12, length=0.34, decay=0.11)),
        "c": ("short clean pop, no wobble, higher", dict(lo=640, rise=900, wobble=0.0, length=0.18, decay=0.05)),
    },
    "dizzy": {
        "b": ("shorter with a faster wobble", dict(slide=0.58, length=0.6, wobble_hz=11.0, depth=0.07)),
        "c": ("slower, wider wobble sliding further down", dict(drop=600, slide=0.98, length=1.0, wobble_hz=5.0,
                                                                 depth=0.14)),
    },
    "heartbeat": {
        "b": ("softer and more muffled, a slower dub", dict(base=190, gap=0.2, dub=0.6, muffle=1000)),
        "c": ("brighter (reads better on a tiny speaker), quicker dub", dict(base=240, gap=0.13, dub=0.8,
                                                                             muffle=2200)),
    },
    "shiver": {
        "b": ("fewer, slower, lower ticks", dict(freqs=(1700, 2000), gap=(0.03, 0.045))),
        "c": ("faster, higher chatter", dict(length=0.3, freqs=(2600, 3100), gap=(0.012, 0.018))),
    },
    "strain": {
        "b": ("lower, slower creak", dict(bands=(800, 1700), ticks=35, ticks_rise=45)),
        "c": ("higher, tighter, faster creak", dict(length=0.3, bands=(1500, 3000), ticks=80, ticks_rise=100)),
    },
    # The hatch pop's synth layer; export_device.py builds hatch_pop_b/_c around these.
    "big_pop": {
        "b": ("a lower, longer, boomier pop", dict(lo=300, rise=520, length=0.4, decay=0.12, burst=0.8)),
        "c": ("a brighter, snappier pop", dict(lo=480, rise=800, length=0.24, decay=0.06, burst=0.45)),
    },
    "fanfare": {
        "b": ("quicker arpeggio, shorter landing", dict(step=0.08, chord_at=0.24, twinkle_at=0.3, hold=0.6,
                                                         length=0.9)),
        "c": ("four-note climb (C E G B) to a longer, bigger landing",
              dict(notes=(523.25, 659.25, 783.99, 987.77), step=0.12, chord_at=0.48, twinkle_at=0.56,
                   hold=1.0, length=1.5, twinkle=0.45)),
    },
    "snap": {
        "b": ("teeth only: a dry clack, no biscuit crunch", dict(crunch=0.0, length=0.09)),
        "c": ("a lower, chunkier chomp", dict(body=800, clack=2400, decay=0.022, crunch=0.65, length=0.18)),
    },
    "bonk": {
        "b": ("springier: a little boing wobble in the tail", dict(wobble=0.06, decay=0.1, length=0.3)),
        "c": ("higher and hollower, like a wood block", dict(hi=1100, lo=760, wood=0.6, decay=0.05, length=0.2)),
    },
    # The shop's "nope" and the sticker book's page flick (Stage 7): synthesized, A/B/C all ours.
    "cant_afford": {
        "b": ("a pair of muffled wood taps, 'tok-tuk', the second lower", dict()),
        "c": ("a closed-mouth 'mm-mm': two short hums, the second lower", dict()),
    },
    "page_turn": {
        "b": ("slower, softer, lower: a page sliding over", dict(length=0.3, rise=0.12, decay=0.08, sweep=(1300, 3000),
                                                                  flick=0.25)),
        "c": ("quick and crisp: a short dry flick", dict(length=0.12, rise=0.03, decay=0.03, sweep=(2400, 5000),
                                                         flick=0.7)),
    },
    # Fetch and the free ball (Stage 7, issue #22): the claws and the whoosh are ours; A/B/C all synthesized.
    "patter_sausage": {
        "b": ("four lighter, brighter steps: a smaller, daintier trot", dict(steps=4, spacing=0.062, tick=4500,
                                                                           tock=1500, decay=0.004)),
        "c": ("six very quick pitter-patters", dict(steps=6, spacing=0.042, tick=3500, tock=1200)),
    },
    "patter_husky": {
        "b": ("softer, rounder pads: less claw, more thump", dict(tick=2200, tock=700, body=0.8, decay=0.012)),
        "c": ("four quicker, lighter strides", dict(steps=4, spacing=0.075, tick=3000, tock=950, body=0.35)),
    },
    "skid_husky": {
        "b": ("shorter, a sharper scrape that stops dead", dict(length=0.3, top=3800, bottom=2000, ticks=3)),
        "c": ("longer, lower slide with a bigger thump at the end", dict(length=0.5, top=3000, bottom=1100,
                                                                           scrabble_hz=45.0, ticks=6, thump=0.8)),
    },
    "ball_throw": {
        "b": ("shorter and airier: a quick 'fft'", dict(length=0.15, sweep=(2000, 4200, 3000), rise=0.04, decay=0.04)),
        "c": ("softer, lower and longer", dict(length=0.3, sweep=(1000, 2600, 1500), rise=0.1, decay=0.08)),
    },
    # Growing up (Stage 8, issue #34): all synthesized; B and C are different characters, not just tweaks.
    "pace_sausage": {
        "b": ("fewer, slower, rounder pads: a calmer, more tired pacing", dict(steps=7, spacing=0.22, pad=700,
                                                                              decay=0.022, soft=0.7)),
        "c": ("quicker and drier: a nervous little scurry, still no claws", dict(steps=10, spacing=0.14, pad=950,
                                                                                decay=0.012, pair=0.035)),
    },
    "pace_husky": {
        "b": ("softer and rounder: a muffled, heavy pad, almost no wood", dict(pad=640, wood=470, soft=1.0,
                                                                              decay=0.034, pair=0.07)),
        "c": ("brisker: seven lighter steps, a touch more wood", dict(steps=7, spacing=0.22, pad=760, wood=540,
                                                                      soft=0.6, decay=0.022)),
    },
    "tummy_rumble": {
        "b": ("squelchier: more wet gurgle, more bubbles, a faster flutter", dict(squelch=1.0, bubbles=10,
                                                                              flutter=(52.0, 36.0), length=1.05)),
        "c": ("one long low growl: slower, deeper flutter, fewer bubbles, higher formants so it carries",
              dict(flutter=(30.0, 20.0), bubbles=3, formants=(560, 900), length=1.3, surges=1)),
    },
    "stretch_sausage": {
        "b": ("a softer, rubbery stretch: a smooth rising squeak-groan, no strain", dict(f_lo=480.0, f_hi=760.0,
                                                                                    breath=0.1, wobble_hz=3.0,
                                                                                    nasal=(520, 1500))),
        "c": ("a longer groan with a bigger contented sigh at the end", dict(length=1.6, rise=0.45, breath=0.35)),
    },
    "stretch_husky": {
        "b": ("a softer, rubbery stretch: smooth and higher, no strain", dict(f_lo=380.0, f_hi=600.0, breath=0.12,
                                                                          wobble_hz=3.0, nasal=(500, 1400))),
        "c": ("a longer, deeper groan that ends in a big airy sigh", dict(length=2.0, f_lo=320.0, f_hi=450.0, f_rel=300.0,
                                                                         breath=0.45)),
    },
    "grow_ready": {
        "b": ("three quick dings climbing, a chime-like 'ding-ding-ding!'", dict(notes=(1568.0, 1976.0, 2637.0),
                                                                          step=0.12, tail=(3136.0, 3951.0),
                                                                          tail_at=0.4, tail_step=0.08)),
        "c": ("a rising twinkle: a quick harp-like run up, ending on a ring", dict(notes=(1319.0,), step=0.0,
                                                                              tail=(1568.0, 1976.0, 2349.0, 2637.0,
                                                                                    3136.0, 3951.0),
                                                                              tail_at=0.08, tail_step=0.055,
                                                                              decay=0.24)),
    },
    "grow_tap": {
        "b": ("shorter and brighter: a quick 'fwip-ting'", dict(length=0.35, swell=0.18, sweep=(1500, 7000),
                                                               shimmer_hz=30.0)),
        "c": ("softer and slower, a lower magical swell", dict(length=0.55, swell=0.35, sweep=(700, 4500),
                                                              glide=(800, 2400), shimmer_hz=16.0)),
    },
    "grow_build": {
        "b": ("a bigger acceleration: a slow beat that ends in a near-continuous trill", dict(rate0=2.0, rate1=26.0,
                                                                                         f1=3000.0)),
        "c": ("lower and warmer, a steadier build with less air", dict(f0=520.0, f1=1700.0, air_gain=0.15,
                                                                    rate0=3.5, rate1=14.0)),
    },
    "grow_pop": {
        "b": ("a shorter, drier pop: a snappier burst and a quick shower", dict(length=0.45, decay=0.14,
                                                                             burst=1.1)),
        "c": ("a longer bloom: the chord rings out, the burst softer", dict(length=0.7, decay=0.32, burst=0.6)),
    },
    # boop and flop have no synthesized takes any more: the builder rejected the synthesized
    # pair on a listen, and their A/B/C are recordings (export_device.py ALT_CUTS). The
    # functions stay, as the fallback before any pick exists.
}

EFFECTS = {"stroke": stroke, "sparkle": sparkle, "topple": topple, "bump": bump, "pop": pop, "dizzy": dizzy,
           "heartbeat": heartbeat, "shiver": shiver, "strain": strain, "big_pop": big_pop, "fanfare": fanfare,
           "snap": snap, "bonk": bonk, "gloop": gloop, "boop": boop, "flop": flop,
           "cant_afford": cant_afford, "page_turn": page_turn,
           "patter_sausage": patter_sausage, "patter_husky": patter_husky, "skid_husky": skid, "ball_throw": throw,
           "pace_sausage": pace_sausage, "pace_husky": pace_husky, "tummy_rumble": tummy_rumble,
           "stretch_sausage": stretch_sausage, "stretch_husky": stretch_husky, "grow_ready": grow_ready,
           "grow_tap": grow_tap, "grow_build": grow_build, "grow_pop": grow_pop}

# Takes built by a different function than the effect's own.
ALT_FUNCS = {("cant_afford", "b"): cant_afford_taps, ("cant_afford", "c"): cant_afford_hum}


def variants(seed=11):
    """The alternative takes: {"<name>_b": samples, ...} (unnormalized). Each take gets its own
    seeded generator, so one take's noise never depends on which others were made."""
    out = {}
    for name, takes in VARIANTS.items():
        for take, (_desc, kw) in takes.items():
            fn = ALT_FUNCS.get((name, take), EFFECTS[name])
            out[f"{name}_{take}"] = fn(random.Random(seed), **kw)
    return out


if __name__ == "__main__":
    import os
    import struct
    import sys
    import tempfile
    import wave

    out = tempfile.mkdtemp(prefix="synth_sfx_")
    sounds = generate()
    if "--variants" in sys.argv:
        sounds.update(variants())
    for name, s in sounds.items():
        peak = max(1e-9, max(abs(v) for v in s))
        with wave.open(os.path.join(out, name + ".wav"), "wb") as w:
            w.setnchannels(1)
            w.setsampwidth(2)
            w.setframerate(RATE)
            w.writeframes(b"".join(struct.pack("<h", int(v / peak * 29000)) for v in s))
    print("wrote", out)
