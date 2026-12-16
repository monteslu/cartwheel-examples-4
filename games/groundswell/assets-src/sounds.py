# The sounds, made here (no recordings): the village's tune in three layers that loop together (harp and strings,
# a solo and distant drums), the morning's birds, the sea, the bell, a dog, steel, a horn, earth.
#   python3 games/groundswell/assets-src/sounds.py <out dir>    writes 32 kHz .wav; scripts then make .ogg of them (ffmpeg -q:a 4)
import sys, wave
import numpy as np
OUT = sys.argv[1]; SR = 32000; rng = np.random.default_rng(5)
hz = lambda m: 440 * 2 ** ((m - 69) / 12)
def save(name, x, peak):
    x = np.asarray(x, float); x = x / (np.abs(x).max() + 1e-9) * peak
    if x.ndim == 1: x = np.stack([x, x], 1)
    with wave.open(f'{OUT}/{name}.wav', 'wb') as w:
        w.setnchannels(2); w.setsampwidth(2); w.setframerate(SR); w.writeframes((x * 32767).astype('<i2').tobytes())
    print(name, '%.1f s' % (len(x) / SR))
def low(x, f):
    n = len(x); X = np.fft.rfft(x); k = np.fft.rfftfreq(n, 1 / SR); return np.fft.irfft(X / (1 + (k / f) ** 4), n)
def band(x, a, b):
    n = len(x); X = np.fft.rfft(x); k = np.fft.rfftfreq(n, 1 / SR); return np.fft.irfft(X * np.exp(-((np.log(k + 1) - np.log((a * b) ** .5)) / (np.log(b / a) / 2)) ** 2), n)
def add(buf, x, at, pan=0.0, g=1.0):  # wraps past the end, so a loop has no seam
    i = (int(at * SR) + np.arange(len(x))) % len(buf)
    np.add.at(buf[:, 0], i, x * g * np.sqrt((1 - pan) / 2)); np.add.at(buf[:, 1], i, x * g * np.sqrt((1 + pan) / 2))
def hall(buf, wet=0.28):  # a soft room, looped
    n = len(buf); out = buf.copy()
    for c in (0, 1):
        ir = rng.standard_normal(int(SR * 1.6)) * np.exp(-np.arange(int(SR * 1.6)) / SR * 3.6); ir = low(ir, 3500); ir /= np.sqrt((ir ** 2).sum())
        h = np.zeros(n); h[:len(ir)] = ir
        out[:, c] += wet * np.fft.irfft(np.fft.rfft(buf[:, c]) * np.fft.rfft(h), n)
    return out
# A coastal air in D. Four eight-bar phrases, with room for the village between answers.
Q = 0.625
D, G, A, Bm = (38, 50, 57, 66), (43, 50, 59, 62), (45, 52, 57, 61), (47, 54, 57, 62)
Em, Fsm, Df, Asus = (40, 52, 55, 62), (42, 49, 57, 61), (42, 50, 57, 62), (45, 52, 59, 62)
chords = [D, Df, G, Asus, Bm, G, Em, A,
          D, Fsm, G, Df, Em, Bm, Asus, A,
          Bm, Fsm, G, D, Em, G, Asus, A,
          G, Df, Em, Bm, G, Asus, D, D]
# beat, pitch, length in beats
air = [
    [(1.5,57,.5),(2,62,1.8)], [(0,64,1),(1,66,2.4)], [(0,67,1.5),(1.5,66,.5),(2,62,1.5)], [],
    [(0,59,2),(2,62,1),(3,66,.8)], [(0,64,.8),(1,62,2.6)], [(1,59,1),(2,57,1.6)], [],
    [(0,54,1.5),(1.5,57,.5),(2,62,1.7)], [(0,61,2.8)], [(0,59,2),(2,55,1)], [(0,54,2)],
    [], [(2,57,.8),(3,59,.8)], [(0,62,2),(2,64,1.8)], [(0,61,2.2)],
    [(0,66,2.6),(3,69,.9)], [(0,68,.5),(0.5,66,.5),(1,64,2.5)], [(0,62,1),(1,59,1),(2,55,1.8)], [],
    [(1,55,.8),(2,59,1),(3,62,.8)], [(0,67,2.8)], [(0,64,1.5),(1.5,62,1.5)], [],
    [(0,59,1.6),(2,62,1.6)], [(0,57,2.8)], [(0,55,1.4),(1.5,57,.5),(2,59,1.8)], [(0,54,2.4)],
    [(1,55,1),(2,59,1.7)], [(0,57,1.6),(2,64,1.5)], [(0,62,3)], []
]
def harp(m):
    t = np.arange(3 * SR) / SR
    p = 2 * np.pi * hz(m) * t
    y = sum(a * np.sin(p * k * (1 + .00007*k*k)) * np.exp(-t * (.95 + .38*k))
            for k, a in enumerate((0, 1, .4, .19, .07, .025)) if k)
    return y * (1 - np.exp(-t * 100)) * np.minimum(1, (3 - t) * 6)

def bowed(m, beats, solo=False):
    dur = beats * Q
    t = np.arange(int((dur + .38) * SR)) / SR
    vibrato = np.sin(2*np.pi*4.6*t + m) * np.clip((t - .2)*2, 0, 1)
    p = 2*np.pi*hz(m)*np.cumsum(1 + .0016*vibrato)/SR
    env = np.sin(np.minimum(1, t / (.12 if solo else .48))*np.pi/2)**2
    env *= np.clip((dur + .38 - t)/.48, 0, 1)**2
    return env * (np.sin(p) + .25*np.sin(2*p+.3) + .12*np.sin(3*p) + .04*np.sin(4*p+.7))

patterns = [[(0,0),(1,2),(1.5,3),(3,1)], [(0,1),(.5,2),(2,3)],
            [(0,0),(.75,1),(2,2),(2.5,3),(3.5,2)], [(0,0),(1.5,2)]]
length = int(len(chords)*4*Q*SR)
base, lead, dread = (np.zeros((length, 2)) for _ in range(3))
for b, c in enumerate(chords):
    at = b*4*Q
    for beat, k in patterns[(b + b//8) % 4]:
        add(base, harp(c[k]), at + beat*Q + rng.uniform(0,.018), -.3+.14*k,
            (.55 if k == 0 else .37)*rng.uniform(.8,1))
    add(base, bowed(c[1], 3.6), at, -.23, .13)
    if b % 8 not in (3, 7):
        add(base, bowed(c[2], 3.2), at+.16, .32, .085)
    for beat, m, beats in air[b]:
        add(lead, bowed(m, beats, True), at + beat*Q, .15, .38 if b < 24 else .29)
    # Harmony follows the village layer throughout the crossfade into battle.
    add(dread, bowed(c[0], 3.9), at, -.12, .26)
    add(dread, bowed(c[2]-12, 3.5), at+.1, .25, .14)
    for beat in ([0,2.5,3] if b % 4 == 2 else [0,2] if b % 4 != 3 else [0]):
        t = np.arange(SR) / SR
        drum = np.sin(2*np.pi*(61*t + 2*(1-np.exp(-32*t)))) * np.exp(-6*t)
        add(dread, drum, at + beat*Q, 0, .62 if beat == 0 else .29)
save('tune_base', hall(base, .21), .44)
save('tune_lead', hall(lead, .24), .29)
save('tune_dread', hall(dread, .19), .45)
del base, lead, dread
# the birds: little phrases, each bird its own, over twenty seconds
n = 20 * SR; bd = np.zeros((n, 2))
for _ in range(26):
    at, pan, f0, kind = rng.uniform(0, 20), rng.uniform(-.8, .8), rng.uniform(2300, 4300), rng.integers(3); g = rng.uniform(.15, .6)
    for k in range(rng.integers(2, 7)):
        d = rng.uniform(.05, .13); t = np.arange(int(d * SR)) / SR; u = t / d
        f = f0 * (1 + (0.35 * u if kind == 0 else -0.30 * u if kind == 1 else 0.18 * np.sin(u * 20)))
        add(bd, np.sin(2 * np.pi * np.cumsum(f) / SR) * np.sin(np.pi * u) ** 1.5, at + k * d * rng.uniform(1.15, 1.6), pan, g)
save('birds', hall(bd, 0.5), 0.35)
n = 16 * SR; sea = np.zeros((n, 2)); t = np.arange(n) / SR
for c in (0, 1): sea[:, c] = band(rng.standard_normal(n), 120, 1800) * (0.55 + 0.30 * np.sin(2 * np.pi * t / 8 + c * 0.7) + 0.15 * np.sin(2 * np.pi * t * 3 / 16))
save('sea', sea, 0.4)
n = int(3.2 * SR); t = np.arange(n) / SR
save('bell', sum(a * np.sin(2 * np.pi * 523 * r * t + r) * np.exp(-t * d) for r, a, d in ((.5, .5, .9), (1, 1, 1.2), (1.19, .7, 1.7), (1.5, .4, 2.2), (2, .8, 2.4), (2.51, .4, 3.4), (3.01, .3, 4.5), (4.17, .25, 7), (5.4, .2, 11))) * np.minimum(1, t / 0.002), 0.6)
n = int(.26 * SR); t = np.arange(n) / SR; f = 520 * np.exp(-((t - .05) / .07) ** 2) + 260
bark = np.sign(np.sin(2 * np.pi * np.cumsum(f) / SR)) * .5 + .7 * rng.standard_normal(n)
save('bark', band(bark, 450, 2200) * np.clip(t / .012, 0, 1) * np.exp(-t * 13), 0.5)
for k in range(3):
    n = int(.5 * SR); t = np.arange(n) / SR; b = 900 + 260 * k
    save(f'clash{k}', sum(np.sin(2 * np.pi * b * r * t + r) * np.exp(-t * (14 + 5 * r)) for r in (1, 1.71, 2.43, 3.77, 5.2)) + 1.4 * band(rng.standard_normal(n), 900, 6000) * np.exp(-t * 55), 0.4)
n = int(2.2 * SR); t = np.arange(n) / SR; f = np.where(t < .55, hz(50), hz(57)) * (1 + .004 * np.sin(2 * np.pi * 5 * t)); ph = 2 * np.pi * np.cumsum(f) / SR
save('horn', low(sum(np.sin(k * ph) / k for k in range(1, 14)), 1100) * np.clip(t / .09, 0, 1) * np.clip((2.2 - t) / .6, 0, 1), 0.55)
n = int(.7 * SR); t = np.arange(n) / SR
save('earth', low(rng.standard_normal(n), 220) * np.exp(-t * 5) * np.clip(t / .03, 0, 1) + .25 * band(rng.standard_normal(n), 500, 2500) * np.exp(-t * 14), 0.6)
n = int(.4 * SR); t = np.arange(n) / SR
save('door', low(rng.standard_normal(n), 500) * np.exp(-t * 22) + .8 * np.sin(2 * np.pi * 95 * t) * np.exp(-t * 18), 0.6)
