"""Makes every sound of Pegz from nothing and writes assets/sound.bin (and WAVs to build/sound to listen to).   python tools/music.py
All tunes are our own. Loops are made on a circle, so their end runs into their beginning."""
import struct, sys, wave
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path
import numpy as np
PROJ = Path(__file__).resolve().parents[1]; OUT = PROJ / "build/sound"; SR = 44100; rng = np.random.default_rng(5)
hz = lambda n: 440 * 2 ** ((n - 69) / 12)
def T(sec): return np.arange(int(sec * SR)) / SR
def fade(x, a=.002, r=.01): n, m = max(1, int(a * SR)), max(1, int(r * SR)); x = x.copy(); x[:n] *= np.linspace(0, 1, n); x[-m:] *= np.linspace(1, 0, m); return x
def band(x, lo, hi): f = np.fft.rfftfreq(len(x), 1 / SR); s = np.fft.rfft(x); return np.fft.irfft(s * (1 / (1 + (lo / np.maximum(f, 1)) ** 4)) / (1 + (f / hi) ** 4), len(x))

def keys(n, d, v=1.0): t = T(d + .5); f = hz(n); e = np.exp(-t * 1.5) * np.where(t > d, np.exp(-(t - d) * 14), 1); return fade(v * e * (np.sin(2 * np.pi * f * t + (1.3 * v) * np.exp(-t * 5) * np.sin(2 * np.pi * f * t)) + .16 * np.exp(-t * 16) * np.sin(2 * np.pi * f * 7 * t)))
def bass(n, d, v=1.0): t = T(d + .08); f = hz(n); return fade(v * np.tanh(1.5 * np.exp(-t * 2.0) * (np.sin(2 * np.pi * f * t) + .35 * np.sin(4 * np.pi * f * t) * np.exp(-t * 7) + .12 * np.sin(6 * np.pi * f * t) * np.exp(-t * 14))), .004, .06)
def marimba(n, v=1.0): t = T(.7); f = hz(n); return fade(v * (np.sin(2 * np.pi * f * t) * np.exp(-t * 7) + .32 * np.sin(2 * np.pi * 3.93 * f * t) * np.exp(-t * 22) + .12 * np.sin(2 * np.pi * 9.5 * f * t) * np.exp(-t * 60)), .001)
def pluck(n, d=.5, v=1.0): t = T(d); f = hz(n); return fade(v * sum(np.sin(2 * np.pi * f * k * t) / k ** 1.3 * np.exp(-t * (4 + 3.5 * k)) for k in range(1, 9)), .001)
def whistle(n, d, v=1.0): t = T(d + .1); f = hz(n) * (1 + .006 * np.sin(2 * np.pi * 5.6 * t) * np.minimum(1, t * 4)); p = 2 * np.pi * np.cumsum(f) / SR; return fade(v * (np.sin(p) + .12 * np.sin(2 * p) + .06 * np.sin(3 * p)) * np.minimum(1, t * 25), .012, .1)
def pad(ns, d, v=1.0): t = T(d + .8); return fade(v * sum(np.sin(2 * np.pi * hz(n) * k * (1 + e) * t + p) / k ** 1.8 for n in ns for k in (1, 2, 3) for e, p in ((-.0018, 0), (.0021, 1.7))) / len(ns), .5, .8)
def kick(v=1.0): t = T(.34); return fade(v * np.tanh(1.8 * np.sin(2 * np.pi * (46 * t + 105 / 34 * (1 - np.exp(-t * 34)))) * np.exp(-t * 11)) + v * .15 * np.exp(-t * 300) * rng.normal(size=len(t)), .0008)
def snare(v=1.0): t = T(.26); return fade(v * (.75 * band(rng.normal(size=len(t)), 900, 7000) * np.exp(-t * 19) + .55 * np.sin(2 * np.pi * (182 * t + 1.6 * (1 - np.exp(-t * 60)))) * np.exp(-t * 24)), .0008)
def hat(v=1.0, d=40): t = T(.22 if d < 30 else .09); return fade(v * .5 * band(rng.normal(size=len(t)), 7500, 14000) * np.exp(-t * d), .0005)
def clap(v=1.0): t = T(.22); e = sum(np.where(t > s, np.exp(-(t - s) * 90), 0) for s in (0, .011, .023)) + .7 * np.where(t > .03, np.exp(-(t - .03) * 24), 0); return fade(v * .8 * band(rng.normal(size=len(t)), 1000, 5200) * e, .0008)
def shaker(v=1.0): t = T(.07); return fade(v * .35 * band(rng.normal(size=len(t)), 5000, 11000) * np.sin(np.pi * t / .07) ** 2)


class Loop:
    def __init__(s, bpm, bars, swing=.5): s.b = 60 / bpm; s.n = round(bars * 4 * s.b * SR); s.dry = np.zeros((s.n, 2)); s.wet = np.zeros((s.n, 2)); s.sw = swing
    def at(s, beat):                                      # sixteenths swing
        k = beat * 4; i = int(np.floor(k + 1e-6)); return (beat + ((s.sw - .5) * .5 if i % 2 else 0)) * s.b
    def put(s, beat, x, g=1.0, pan=0.0, wet=0.0):
        i = (int(s.at(beat) * SR) + np.arange(len(x))) % s.n; q = np.stack([x * np.cos((pan + 1) * np.pi / 4), x * np.sin((pan + 1) * np.pi / 4)], 1) * g * 1.414
        np.add.at(s.dry, i, q); np.add.at(s.wet, i, q * wet) if wet else None
    def done(s, sec=1.6, level=.17):
        t = T(sec); ir = np.stack([band(rng.normal(size=len(t)), 250, 5200) * np.exp(-t * 4.2 / sec) for _ in (0, 1)], 1); ir /= np.sqrt((ir ** 2).sum(0)); m = np.zeros_like(s.dry); k = min(len(ir), s.n); m[:k] = ir[:k]
        x = s.dry + .55 * np.fft.irfft(np.fft.rfft(s.wet, axis=0) * np.fft.rfft(m, axis=0), s.n, axis=0); x *= level / np.sqrt((x ** 2).mean()); return np.tanh(x * 1.1) / 1.1


# Everything is in C major / A minor and leans on C D E G A: whatever note a peg plays, it fits.
def tune_night():                                            # worlds 1, 3, 5: slow and warm
    s = Loop(88, 16, .60); ch = [(45, (55, 60, 64, 67)), (41, (57, 60, 64, 67)), (48, (55, 59, 62, 64)), (43, (57, 59, 62, 67)), (45, (55, 60, 64, 71)), (38, (57, 60, 65, 69)), (41, (57, 60, 64, 67)), (43, (57, 60, 62, 67))] * 2
    for i, (r, c) in enumerate(ch):
        b = i * 4; s.put(b, pad(c, 4 * s.b), .10, 0, .5)
        for k, n in enumerate(c): s.put(b + k * .02, keys(n, 1.4, .6), .19, (k - 1.5) * .3, .35); s.put(b + 2.5 + k * .015, keys(n, .5, .45), .13, (k - 1.5) * .3, .35)
        for q, n, d in ((0, 0, .8), (1.75, 0, .2), (2.5, 7 if i % 2 else 12, .4), (3.5, 0 if i % 4 != 3 else 2, .3)): s.put(b + q, bass(r + n - (12 if r + n > 48 else 0), d * s.b), .40)
        for q in ((0, 1.75, 2.5) if i % 2 == 0 else (0, .75, 2.5)): s.put(b + q, kick(), .66)
        for q in (1, 3): s.put(b + q, snare(.9), .40, .05, .14)
        for q in range(8): s.put(b + q / 2, hat(1 if q % 2 else .6), .28, .25)
        if i % 2: s.put(b + 3.5, hat(.6, 14), .24, .25)
    for q, n in ((2, 76), (3.5, 74), (6, 72), (10, 79), (11.5, 76), (14, 74), (18, 81), (19.5, 79), (22, 76), (26, 74), (27.5, 72), (30, 74)): s.put(32 + q, pluck(n, 1.0, .7), .12, -.2, .8); s.put(32 + q + .75, pluck(n, .8, .3), .10, .45, .8)
    return s.done(1.9, .14)


def tune_day():                                              # worlds 2 and 4: quicker, with a shuffle
    s = Loop(112, 16, .57); ch = [(48, (64, 67, 71)), (45, (64, 67, 72)), (41, (64, 69, 72)), (43, (62, 67, 69)), (40, (62, 67, 71)), (45, (60, 64, 67)), (38, (60, 65, 69)), (43, (60, 65, 67))] * 2
    for i, (r, c) in enumerate(ch):
        b = i * 4
        for q in (.5, 1.75, 2.5, 3.75): [s.put(b + q, keys(n, .16, .75), .15, (k - 1) * .4, .3) for k, n in enumerate(c)]
        for q, n in ((0, 0), (.75, 12), (1.5, 0), (2.25, 7), (3, 12), (3.5, 10 if i % 2 else 7)): s.put(b + q, bass(r - 12 + n if r > 40 else r + n - (12 if n > 7 else 0), .2), .40)
        for q in (0, 1.5, 2): s.put(b + q, kick(.9), .58)
        for q in (1, 3): s.put(b + q, clap(.8), .30, .1, .15); s.put(b + q, snare(.6), .24)
        for p in range(16): s.put(b + p / 4, shaker(1 if p % 4 == 2 else .5), .32, .35)
        if i > 7:
            for k, n in enumerate((0, 1, 2, 1, 0, 2, 1, 2)): s.put(b + k / 2, marimba(c[n] + 12, .6), .14, -.4 + .1 * k, .3)
    return s.done(1.2, .14)


def tune_menu():
    s = Loop(80, 8, .58); ch = [(45, (60, 64, 67, 71)), (41, (60, 64, 67, 72)), (48, (59, 62, 64, 67)), (43, (57, 59, 62, 67))] * 2
    for i, (r, c) in enumerate(ch):
        b = i * 4; s.put(b, pad(c, 4 * s.b), .22, 0, .5); s.put(b, bass(r - 12 if r > 44 else r, 1.6), .32); s.put(b + 2.5, bass(r - 12 if r > 44 else r, .4), .24)
        for k, n in enumerate((0, 1, 2, 3, 2, 1, 3, 2)): s.put(b + k / 2, keys(c[n] + 12, .5, .5), .13, (-.4, .4)[k % 2], .7)
        for p in (0, 2.5): s.put(b + p, kick(.7), .42)
        for p in (1, 3): s.put(b + p, hat(.8, 22), .22, .3, .2)
    for q, n in ((2, 79), (3.5, 76), (6, 74), (10, 76), (11.5, 79), (14, 84), (18, 81), (19.5, 79), (22, 76), (26, 74), (27.5, 72), (30, 74)): s.put(q, pluck(n, 1.0, .8), .12, .2, .9)
    return s.done(2.2, .13)


def tune_party():                                            # after the last target: a big, bright loop
    s = Loop(128, 4, .5); ch = [(41, (60, 65, 69)), (43, (62, 67, 71)), (45, (64, 69, 72)), (48, (64, 67, 72))]
    for i, (r, c) in enumerate(ch):
        b = i * 4; s.put(b, pad(c, 4 * s.b), .30, 0, .5)
        for q in range(4): s.put(b + q, kick(), .62); s.put(b + q + .5, bass(r - 12 if r > 43 else r, .2), .40); s.put(b + q + .5, hat(1, 22), .3, .2)
        for q in (1, 3): s.put(b + q, clap(), .40, 0, .2)
        for k in range(16): s.put(b + k / 4, pluck((c + (c[0] + 12,))[(0, 1, 2, 3, 2, 1, 3, 2)[k % 8]] + 12, .5, .8), .17, (-.5, .5)[k % 2], .5)
        for q, n in ((0, c[2] + 12), (1.5, c[1] + 12), (3, c[2] + 14 if i < 3 else 88)): s.put(b + q, whistle(n, .4, .7), .13, 0, .6)
    return s.done(1.8, .17)


def seq(notes, f, gap, tail=.5):
    x = np.zeros(int((gap * len(notes) + tail + 1.2) * SR))
    for i, n in enumerate(notes): y = f(n); a = int(i * gap * SR); x[a:a + len(y)] += y[:len(x) - a]
    return x
def echo(x, d=.11, g=.3, n=3): o = np.concatenate([x, np.zeros(int(d * n * SR))]); [o.__setitem__(slice(int(d * k * SR), int(d * k * SR) + len(x)), o[int(d * k * SR):int(d * k * SR) + len(x)] + x * g ** k) for k in range(1, n + 1)]; return o
def chime(n, v=1.0): return pluck(n, .7, v) + .4 * marimba(n + 12, v)
def bubble(n): t = T(.16); f = hz(n) * (1 + 1.1 * t / .16); return fade(np.sin(2 * np.pi * np.cumsum(f) / SR) * np.exp(-t * 17), .002)
def effects():
    N = lambda n: rng.normal(size=n); t = T(.5); thud = fade(np.tanh(2 * np.sin(2 * np.pi * (52 * t + 2.2 * (1 - np.exp(-t * 40)))) * np.exp(-t * 13)) + .35 * band(N(len(t)), 200, 2500) * np.exp(-t * 55), .0006)
    tk = lambda n, v: fade(marimba(n, v)[:int(.11 * SR)], .0008, .05); w = T(1.3); down = fade(np.sin(2 * np.pi * np.cumsum(330 * np.exp(-w * 1.5)) / SR) * np.exp(-w * 1.6) * .8, .01, .2)
    w = T(.35); whoosh = band(N(len(w)), 500, 5000) * np.sin(np.pi * np.sqrt(w / .35)) ** 2 * .3; shoot = thud.copy(); shoot[:len(whoosh)] += whoosh; shoot[:int(.11 * SR)] += tk(48, 1.0)
    w = T(1.6); blast = fade(np.tanh(3 * np.sin(2 * np.pi * (38 * w + 3 * (1 - np.exp(-w * 22)))) * np.exp(-w * 4)) + .8 * band(N(len(w)), 80, 2600) * np.exp(-w * 5), .001, .2)
    w = T(2.2); roll = sum(np.where(w > k * .055, np.exp(-(w - k * .055) * 40), 0) for k in range(38)) * band(N(len(w)), 300, 5000) * np.linspace(.12, 1, len(w)) ** 1.5; roll = fade(roll + .12 * np.sin(2 * np.pi * np.cumsum(220 + 220 * w / 2.2) / SR) * w / 2.2, .05, .08)
    w = T(3.0); boom = fade(np.tanh(3 * np.sin(2 * np.pi * (41 * w + 3.4 * (1 - np.exp(-w * 25)))) * np.exp(-w * 2.6)), .001, .3); hitlast = echo(seq([60, 64, 67, 72, 76, 79, 84, 88, 91, 96], lambda n: chime(n, .9), .05, 1.2), .15, .35); hitlast[:len(boom)] += 1.3 * boom[:len(hitlast)]; cr = band(N(len(w)), 3500, 14000) * np.exp(-w * 2.2) * .35; hitlast[:len(cr)] += cr[:len(hitlast)]
    peg = np.pad(marimba(72, 1.0), (0, int(.1 * SR) + 9))[:int(.8 * SR)] + .55 * pluck(84, .8, .7) + .10 * band(N(int(.8 * SR)), 3000, 9000) * np.exp(-T(.8) * 220)
    return {"peg": (fade(peg, .0005, .1), .42), "brick": (fade(np.pad(marimba(60, 1.0), (0, int(.1 * SR) + 9))[:int(.8 * SR)] + .5 * pluck(72, .8, .7), .0005, .1), .46), "wall": (tk(52, .7), .20), "shoot": (shoot, .55), "aim": (fade(tk(96, .4)[:int(.03 * SR)], .0005, .02), .07),
            "catch": (echo(seq([67, 72, 76, 79, 84], lambda n: chime(n, .9), .05), .11), .50), "free": (echo(seq([72, 76, 79, 84, 88], lambda n: chime(n), .08), .14), .52), "power": (echo(seq([60, 67, 72, 79, 84, 91], bubble, .04), .09, .4), .55), "blast": (blast, .75),
            "pop": (bubble(67), .34), "gone": (echo(down[:int(.7 * SR)] * np.linspace(1, 0, int(.7 * SR)), .12, .3), .34), "tense": (roll, .42), "last": (hitlast, .85), "bin": (echo(seq([72, 79, 84, 88, 91, 96], lambda n: chime(n), .06), .13), .62), "times": (echo(seq([79, 84, 91], lambda n: chime(n, .8), .06), .1), .42),
            "star": (echo(seq([84, 91, 96], lambda n: chime(n, .8), .04), .12), .46), "over": (echo(down, .16, .35), .55), "point": (tk(84, .5), .22), "ok": (echo(seq([76, 84], lambda n: tk(n, .8), .06, 0), .1), .36), "back": (seq([84, 76], lambda n: tk(n, .7), .06, 0), .30), "assign": (echo(seq([79, 84, 91], lambda n: chime(n, .7), .06), .1), .40)}


def adpcm(x):
    S = [7,8,9,10,11,12,13,14,16,17,19,21,23,25,28,31,34,37,41,45,50,55,60,66,73,80,88,97,107,118,130,143,157,173,190,209,230,253,279,307,337,371,408,449,494,544,598,658,724,796,876,963,1060,1166,1282,1411,1552,1707,1878,2066,2272,2499,2749,3024,3327,3660,4026,4428,4871,5358,5894,6484,7132,7845,8630,9493,10442,11487,12635,13899,15289,16818,18500,20350,22385,24623,27086,29794,32767]
    M = (-1, -1, -1, -1, 2, 4, 6, 8); v = i = 0; o = bytearray((len(x) + 1) // 2)
    for n, s in enumerate(x.tolist()):
        t = S[i]; d = s - v; q = 8 if d < 0 else 0; d = abs(d); e = t >> 3
        if d >= t: q |= 4; d -= t; e += t
        if d >= t >> 1: q |= 2; d -= t >> 1; e += t >> 1
        if d >= t >> 2: q |= 1; e += t >> 2
        v = v - e if q & 8 else v + e; v = 32767 if v > 32767 else -32768 if v < -32768 else v; i += M[q & 7]; i = 0 if i < 0 else 88 if i > 88 else i; o[n >> 1] |= q << (n & 1) * 4
    return bytes(o)


def one(name): return globals()["tune_" + name]()
def main():
    OUT.mkdir(parents=True, exist_ok=True); names = ["night", "day", "menu", "party"]; made = {}
    with ProcessPoolExecutor(6) as pool:
        for n, x in zip(names, pool.map(one, names)): made["m." + n] = x
        for n, (x, g) in effects().items(): x = x / np.abs(x).max() * g; e = np.nonzero(np.abs(x) > 2e-4)[0][-1] + 1; made[n] = fade(x[:e], .0005, .01)[:, None]
        ints = {n: np.clip(np.round(x * 32000), -32768, 32767).astype(np.int16) for n, x in made.items()}
        coded = list(pool.map(adpcm, [x[:, c] for x in ints.values() for c in range(x.shape[1])]))
    out = [b"PZP1"]; k = 0
    for n, x in ints.items():
        data = b"".join(coded[k:k + x.shape[1]]); k += x.shape[1]; out.append(b"S" + n.encode().ljust(15, b"\0") + struct.pack("<4iI", x.shape[1], len(x), 0, 0, len(data)) + data)
        with wave.open(str(OUT / (n + ".wav")), "wb") as w: w.setnchannels(x.shape[1]); w.setsampwidth(2); w.setframerate(SR); w.writeframes(x.tobytes())
        if n[1] == ".": print("%-10s %5.1f s  peak %.2f  loudness %.1f dB" % (n, len(x) / SR, np.abs(x).max() / 32768, 20 * np.log10(np.sqrt((x / 32768.0) ** 2).mean() + 1e-9)))
    (PROJ / "assets/sound.bin").write_bytes(b"".join(out)); print("sound.bin %.1f MB" % (sum(map(len, out)) / 1e6))


if __name__ == "__main__": main()
