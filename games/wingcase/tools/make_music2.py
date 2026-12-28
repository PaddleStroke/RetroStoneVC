#!/usr/bin/env python3
"""Wingcase music, the second part: the tunes of the four new habitats, the tour and the ending. Written with make_music.py's
kit (its instruments, its way to write a tune down); every place has one or two colours of its own.

    wood     the old wood by day: G dorian, a slow walk; a hollow log, a deep reed, spots of light from the music box
    stream   the mill stream: D major in 6/8; a harp, somebody hums at work; an eddy in B minor
    heath    the red heath: E minor, wide and dry; a shepherd's pipe over an open fifth, a cricket keeps the time
    town     Thistlebridge by night: C minor, a slow swing; a clarinet, a vibraphone, a brush
    tour     the show tour: G major, 148, cheeky; a tuba and hands that clap
    end      the ending, ONE pass: F major, the stars, then the tune of day.mod, full and calm

    make_music2.py OUTDIR      -> OUTDIR/<name>.mod

The tunes' words are those of make_music.py; a bar's words stand on a grid of rows: straight eighths, or swung ones (a beat is
three rows, the words stand on the first and the third). The low voices are written an octave higher than they are played (lift).

MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/wingcase/LICENSE.
"""
import math
import os
import random
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import make_music as mm  # noqa: E402
from make_music import TAU, chord, midi, norm, strike, string, tones  # noqa: E402

SWING = (0, 2, 3, 5, 6, 8, 9, 11)


# ---- the new instruments --------------------------------------------------------------------------------------------------
def held(amp, n0, n1, cyc, attack, sway, air=0.0, seed=1):
    """a blown or hummed tone: its overtones, a soft start, a sway that goes round once in the loop"""
    rng, out, a1 = random.Random(seed), [], 0.0
    for i in range(n0 + n1):
        a = 0.5 - 0.5 * math.cos(math.pi * min(1.0, i / attack))
        ph = TAU * i / cyc + (sway * math.sin(TAU * (i - n0) / n1) if i >= n0 else 0)
        a1 += (rng.uniform(-1, 1) - a1) * 0.4
        out.append(a * sum(g * math.sin(k * ph + 0.3 * k) for k, g in enumerate(amp, 1)) +
                   (air * a1 * math.exp(-i / 400.0) if i < n0 else 0))
    return norm(out), n0, n1


def log():
    """A hollow log, struck with a soft stick: the tone, its double octave, the wood's own knock."""
    n, rng, lp, out = 5600, random.Random(8), 0.0, []
    for i in range(n):
        lp += (rng.uniform(-1, 1) - lp) * 0.3
        out.append(min(1.0, i / 12.0) * min(1.0, (n - i) / 400.0) *
                   (math.sin(TAU * i / 128) * math.exp(-i / 2100.0) + 0.42 * math.sin(TAU * i / 64) * math.exp(-i / 1300.0) +
                    0.34 * math.sin(TAU * i / 32) * math.exp(-i / 520.0) + 0.5 * lp * math.exp(-i / 60.0)))
    return norm(out)


def vibes():
    """A vibraphone: a soft bar of metal, its fan turning."""
    n = 9000
    return norm([min(1.0, i / 10.0) * min(1.0, (n - i) / 600.0) * (1 + 0.18 * math.sin(TAU * i / 2600)) *
                 (math.sin(TAU * i / 32) * math.exp(-i / 3600.0) + 0.24 * math.sin(TAU * i / 8) * math.exp(-i / 700.0) +
                  0.10 * math.sin(TAU * i / 16) * math.exp(-i / 1800.0)) for i in range(n)])


def drone():
    """An open fifth and its octaves, slowly breathing: neither major nor minor."""
    n0, n1 = 1792, 5120
    return norm([min(1.0, i / 1700.0) * sum(g * (1 + 0.25 * math.sin(TAU * (i - n0) / n1 + 2 * j)) * math.sin(TAU * w * i / 128 + j)
                                            for j, (w, g) in enumerate([(2, .8), (3, .7), (4, .7), (6, .45), (8, .25)]))
                 for i in range(n0 + n1)]), n0, n1


def tuba():
    """A short puff of a tuba."""
    n = 2900
    return norm([min(1.0, i / 90.0) * min(1.0, (n - i) / 700.0) * (0.55 + 0.45 * math.exp(-i / 900.0)) *
                 sum(math.sin(k * TAU * i / 64) * 0.62 ** (k - 1) * (1 if k < 3 else math.exp(-i / 1500.0)) for k in range(1, 8))
                 for i in range(n)])


def clap():
    """Three hands, not quite together."""
    rng, lp, out = random.Random(12), 0.0, []
    for i in range(1500):
        v = rng.uniform(-1, 1)
        lp += (v - lp) * 0.55
        out.append((v * 0.4 + lp) * sum(math.exp(-(i - s) / 140.0) for s in (0, 95, 210) if i >= s))
    return norm(out, 100)


MINE = {                                                        # as BANK: (samples, volume, MIDI note of the period C-1)
    "log": (log, 46, 24), "deepreed": (lambda: held([1, .62, .5, .34, .2, .13, .07], 1280, 6400, 64, 420, 0.35, 0.25), 30, 36),
    "harp": (lambda: norm(string(6000, 32, 2700, 1.35, 0.42)), 34, 48),
    "hum": (lambda: held([1, .46, .16, .10, .04], 1920, 6400, 64, 900, 0.55, 0.10), 36, 36),
    "pipe": (lambda: held([.75, .8, 1, .6, .5, .28, .16, .08], 1280, 7680, 64, 160, 0.5, 0.35), 26, 36), "drone": (drone, 18, 36),
    "clarinet": (lambda: held([1, .07, .55, .06, .30, .05, .13], 1280, 6400, 64, 340, 0.30, 0.18), 30, 36),
    "vibes": (vibes, 34, 48), "tuba": (tuba, 44, 36), "clap": (clap, 20, 48),
}
mm.BANK.update(MINE)
HELD = mm.HELD + ("deepreed", "hum", "pipe", "clarinet", "drone", "padmaj", "padmin")


class Air(mm.Tune):
    """a Tune whose bars may have another grid; gain: the whole tune's loudness; nothing sounds on over the end of a part"""

    def __init__(self, title, tempo, bar=16, pat=64, grid=None, beat=4, gain=1.0):
        super().__init__(title, tempo, bar, pat)
        self.grid, self.beat, self.gain = tuple(grid or range(0, bar, 2)), beat, gain

    def put(self, ch, row, ins, m, vol=None):
        super().put(ch, row, ins, m, (mm.BANK[ins][1] if vol is None else vol) * self.gain)

    def vol(self, ch, row, v):
        super().vol(ch, row, v * self.gain)

    def line(self, ch, row, bars, ins, vol, gate=1.0, rel=0.4, voice=True, lift=0):
        words, g = " ".join(bars).split(), len(self.grid)
        assert all(len(b.split()) == g for b in bars), "%s: a bar of a wrong length: %s" % (self.title, bars)
        at = [k // g * self.bar + self.grid[k % g] for k in range(len(words))] + [len(bars) * self.bar]
        i, out = 0, []
        while i < len(words):
            n = 1
            while i + n < len(words) and words[i + n] == ".":
                n += 1
            if words[i] not in ".-":
                r, m, q, rows = row + at[i], midi(words[i]) + lift, at[i] % self.bar, at[i + n] - at[i]
                v = vol * (1.0 if q == 0 else 0.94 if q % self.beat == 0 else 0.84)
                if ins in HELD:
                    v *= 10 ** (-0.0125 * (m - lift - 74))
                end = max(1, int(round(rows * gate)))
                self.put(ch, r, ins, m, v)
                rest = i + n == len(words) or words[i + n] == "-"
                if gate < 1 or rest:
                    if end > 1:
                        self.vol(ch, r + end - 1, v * rel)
                    self.vol(ch, r + end, 0)
                out.append((r, end, m, v))
                self.lines.append((r, rows, m, ch, voice))
            i += n
        return out

    def echo(self, ch, notes, ins, late=3, part=0.32):
        """as the kit's, but an echo keeps quiet where the harmony has gone on and does not hold its tone"""
        super().echo(ch, notes, ins, late, part)
        for r, n, m, _v in notes:
            for q in range(r + late, min(r + late + n, self.rows)):
                now = [c for at, c in self.harmony if at <= q][-1]
                was = [c for at, c in self.harmony if at <= r][-1]
                if now != was and m % 12 not in chord(now)[2]:
                    if (q, ch) not in self.at or q == r + late or self.at[q, ch][0] is None:
                        self.at[q, ch] = [None, 0, 0]
                    for k in range(q + 1, r + late + n):        # its fading, too
                        if (k, ch) in self.at:
                            if self.at[k, ch][0] is None:
                                del self.at[k, ch]
                            break
                    break

    def build(self):
        """the MOD. The loop: what would sound on into the first row stops in the last one. The tempo stands in row 0 (a player starts
        every pass at 125): it takes the place of a silent channel's panning there, which goes to the next row"""
        for ch in range(4):
            if (0, ch) not in self.at and (self.rows, ch) in self.at:
                super().vol(ch, self.rows - 1, 0)
        d = bytearray(super().build())
        first = 1084 + d[952] * 1024
        cells = [first + r * 16 + ch * 4 for r in range(8) for ch in range(4)]
        speed = next(c for c in cells if d[c + 2] & 15 == 15)
        if speed >= first + 16:
            pan = next(c for c in cells[:4] if d[c + 2] & 15 == 14)
            free = next(c for c in range(pan + 16, first + 128, 16) if not d[c + 2] & 15 and not d[c + 3] or c == speed)
            tempo, side = d[speed + 3], d[pan + 3]
            d[speed + 2], d[speed + 3] = d[speed + 2] & 0xF0, 0
            d[pan + 2], d[pan + 3] = d[pan + 2] & 0xF0 | 15, tempo
            d[free + 2], d[free + 3] = d[free + 2] & 0xF0 | 14, side
        return bytes(d)


# ---- the accompaniments ---------------------------------------------------------------------------------------------------
def carpet(t, ch, row, names, vol, ins=None):
    """held chords (or the open fifth); they fade at the end of the part"""
    last = None
    for b, n in enumerate(names):
        if n != last:
            root, minor, _p = chord(n)
            t.put(ch, row + b * t.bar, ins or ("padmin" if minor else "padmaj"), 48 + root - (12 if root > 9 else 0), vol)
        last = n
    end = row + len(names) * t.bar
    t.vol(ch, end - 2, vol * 0.5)
    t.vol(ch, end, 0)


def walk(t, row, names, ins, low, vol, steps, scale, then=None):
    """the bass, a letter a beat: R the root, r the same lighter, 5 the fifth, 3 the third, a a step of the scale towards the next
    root, . nothing. low: the lowest root; then: the chord after the last bar"""
    pcs = [mm.pc(s) for s in scale.split()]
    roots = [low + (chord(n)[0] - low) % 12 for n in list(names) + [then or names[0]]]
    for b, n in enumerate(names):
        base, _m, pc = roots[b], None, chord(n)[2]
        up = base < low + 6
        for i, k in enumerate(steps[b % len(steps)]):
            if k == ".":
                continue
            m, v = base, 1.0
            if k == "r":
                v = 0.5
            elif k == "5":
                m, v = (base + 7 if up else base - 5), 0.82
            elif k == "3":
                m, v = base + (pc[1] - pc[0]) % 12, 0.7
            elif k == "a":
                goal, d = roots[b + 1], 1 if roots[b + 1] < base or roots[b + 1] == mm.BANK[ins][2] else -1
                m, v = goal + d, 0.62
                while m % 12 not in pcs:
                    m += d
            q = row + b * t.bar + i * t.beat
            t.put(1, q, ins, m, vol * v)
            t.lines.append((q, t.beat, m, 1, False))


def broken(t, ch, row, names, kinds, vol, low, ins="harp"):
    """broken chords, a figure a word of the grid (0-5 a note of the chord from low up)"""
    for b, n in enumerate(names):
        notes = tones(n, low, 6)
        for i, k in enumerate(kinds[b % len(kinds)]):
            if k != ".":
                q = t.grid[i]
                t.put(ch, row + b * t.bar + q, ins, notes[int(k)], vol * (1.0 if q == 0 else 0.9 if q % t.beat == 0 else 0.76))


def ripple(t, ch, row, name, low, vol, order="012345432101", ins="harp"):
    """a run of sixteenths through the chord"""
    notes = tones(name, low, 6)
    for i, k in enumerate(order):
        t.put(ch, row + i, ins, notes[int(k)], vol * (0.6 + 0.4 * math.sin(math.pi * (i + 1) / (len(order) + 1))))
    t.vol(ch, row + len(order), 0)


def comp(t, ch, row, names, hits, vol, low=46):
    """struck chords: hits: (row in the bar, loudness, rows until it is damped or 0)"""
    for b, n in enumerate(names):
        for q, v, off in hits:
            strike(t, ch, row + b * t.bar + q, n, vol * v, low)
            if off:
                t.vol(ch, row + b * t.bar + q + off, 0)


# ---- wood: G dorian, 72 -----------------------------------------------------------------------------------------------------
WOOD_A = ["D4 . . . F4 . G4 .", "E4 . . . G4 . E4 .", "D4 . . . G4 . A4 .", "A4 . . . . . F4 .",
          "D5 . . . Bb4 . F4 .", "A4 . . . C5 . A4 .", "G4 . . . E4 . F4 .", "D4 . . . . . - -"]
WOOD_AC = ["Gm", "C", "Gm", "Dm", "Bb", "F", "C", "Dm"]
WOOD_A2 = ["D4 . . . F4 . G4 .", "E4 . . . G4 . C5 .", "D5 . . . C5 . Bb4 .", "A4 . . . F4 . . .",
           "Bb4 . A4 . G4 . D4 .", "E4 . F4 . G4 . E4 .", "F4 . . . D4 . F4 .", "G4 . . . . . - -"]
WOOD_A2C = ["Gm", "C", "Bb", "F", "Gm", "C", "Dm", "Gm"]
WOOD_S = ["- - - - - - - -", "- - - - - G5 C6 .", "- - - - - - - -", "- - - A5 D6 . - -",       # spots of light
          "- - - - - - - -", "- - - - - - C6 F5", "- - - - - - - -", "- - A5 . F5 . D6 ."]
WOOD_B = ["G5 . . F5 G5 . Bb5 .", "F5 . . . D5 . . .", "C5 . . D5 F5 . A5 .", "G5 . . . D5 . . .",       # a clearing
          "G5 . . F5 G5 . Bb5 .", "D6 . . . Bb5 . F5 .", "E5 . . G5 C6 . Bb5 .", "A5 . . . F5 . . ."]
WOOD_BC = ["Eb", "Bb", "F", "Gm", "Eb", "Bb", "C", "Dm"]
WOOD_B3 = ["Bb4 . . . . . . .", "D4 . . . . . . .", "A4 . . . . . . .", "Bb4 . . . . . . .",
           "Bb4 . . . . . . .", "F4 . . . . . . .", "G4 . . . . . . .", "F4 . . . . . - -"]
WOOD_C = ["G3 . . . Bb3 . D4 .", "C4 . Bb3 . G3 . . .", "A3 . . . C4 . F4 .", "C4 . D4 . A3 . . .",      # under the roots
          "Bb3 . . . Eb4 . G4 .", "F4 . . . D4 . . .", "E4 . . . G4 . Bb4 .", "A4 . . . . . - -"]
WOOD_CC = ["Gm", "Gm", "F", "F", "Eb", "Bb", "C", "Dm"]
WOOD_CS = ["- - - - - - - -", "- - - - - - D6 Bb5", "- - - - - - - -", "- - - - - - C6 A5",
           "- - - - - - - -", "- - - - - F5 Bb5 .", "- - - - - - - -", "- - D6 . A5 . F5 ."]
WOOD_A3 = ["- - - - - - - -", "G4 . . . . . . .", "F4 . . . . . . .", "C5 . . . A4 . . .",
           "D5 . . . . . . .", "C5 . . . . . . .", "A4 . . . . . . .", "Bb4 . . . . . - -"]
G_DOR, B_FLAT = "G A Bb C D E F", "Bb C D Eb F G A"


def wood():
    t = Air("wingcase wood", 72, gain=GAIN["wood"])

    def part(names, then, steps=("Rr5a",), scale=G_DOR, vol=54, pad=26):
        r = t.grow(len(names))
        t.chords(r, names)
        walk(t, r, names, "log", 29, vol, steps, scale, then)
        if pad:
            carpet(t, 2, r, names, pad)
        return r

    r = part(["Gm", "Gm", "C", "Dm"], "Gm", pad=23)             # steps, and the first light
    t.line(3, r, ["- - - - - - - -", "- - - D6 Bb5 . - -", "- - - - - - - -", "- - A5 . F5 . D5 ."], "box", 22, voice=False)
    r = part(WOOD_AC, "Gm")
    t.line(0, r, WOOD_A, "deepreed", 25, lift=-12)
    t.line(3, r, WOOD_S, "box", 20, voice=False)
    r = part(WOOD_A2C, "Gm")
    t.line(0, r, WOOD_A2, "deepreed", 25, lift=-12)
    mm.drums(t, 3, r, 8, ["....s.......s...", "....s.......s.s."], 0.8)
    r = part(WOOD_CC, "Eb", ("R..a", "R.5a"), B_FLAT + " E", vol=56, pad=0)
    broken(t, 2, r, WOOD_CC, ("..1.2.1.", "..1.2.3."), 28, 53, "guitar")
    t.line(0, r, WOOD_C, "deepreed", 22, lift=-12)
    t.line(3, r, WOOD_CS, "box", 21, voice=False)
    r = part(WOOD_BC, "Gm", ("R.5.",), B_FLAT, vol=48, pad=26)
    t.line(0, r, WOOD_B, "box", 57)
    t.line(3, r, WOOD_B3, "whistle", 9, voice=False)
    r = part(WOOD_A2C, "Gm")
    t.line(0, r, WOOD_A2, "deepreed", 25, lift=-12)
    t.line(3, r, WOOD_A3, "whistle", 10, voice=False)
    return t


# ---- stream: D major, 6/8, 104 -----------------------------------------------------------------------------------------------
STREAM_A = ["F#4 . G4 A4 . F#4", "D5 . . A4 . F#4", "G4 . B4 D5 . B4", "A4 . . F#4 . .",
            "F#4 . G4 F#4 . D4", "E4 . F#4 G4 . B4", "A4 . . C#5 . B4", "A4 . . - - -"]
STREAM_AC = ["D", "D", "G", "D", "Bm", "Em", "A", "A"]
STREAM_A2 = ["F#4 . G4 A4 . F#4", "D5 . . E5 . D5", "B4 . D5 B4 . G4", "A4 . . F#4 . .",
             "G4 . F#4 E4 . G4", "C#5 . B4 A4 . E4", "F#4 . E4 D4 . .", "D4 . . - - -"]
STREAM_A2C = ["D", "D", "G", "D", "Em", "A", "D", "D"]
STREAM_B = ["D5 . . . . B4", "C#5 . . . . A4", "A4 . . C#5 . .", "B4 . . F#4 . .",
            "G4 . A4 B4 . D5", "E5 . . C#5 . A4", "D5 . . . . A4", "F#4 . . - - -"]
STREAM_BC = ["G", "A", "F#m", "Bm", "G", "A", "D", "D"]
STREAM_B2 = ["D5 . . . . B4", "C#5 . . . . E5", "F#5 . . C#5 . .", "D5 . . B4 . .",
             "G4 . B4 E5 . D5", "B4 . . D5 . B4", "A4 . B4 C#5 . E5", "E5 . . C#5 . -"]
STREAM_B2C = ["G", "A", "F#m", "Bm", "Em", "G", "A", "A"]
STREAM_B3 = ["G4 . . . . .", "E4 . . . . .", "A4 . . . . .", "F#4 . . . . .",
             "B4 . . . . .", "D5 . . . . .", "E5 . . . . .", "A4 . . . . -"]
STREAM_C = ["F#5 . . D5 . B4", "C#5 . . A4 . .", "B4 . . D5 . G5", "F#5 . . . . .",              # an eddy
            "E5 . . G5 . E5", "D5 . . B4 . .", "B4 . A4 G4 . B4", "C#5 . . E5 . ."]
STREAM_CC = ["Bm", "F#m", "G", "D", "Em", "Bm", "G", "A"]
STREAM_A3 = ["D4 . . F#4 . D4", "F#4 . . F#4 . D4", "D4 . G4 B4 . G4", "F#4 . . D4 . .",
             "D4 . . D4 . B3", "B3 . D4 E4 . G4", "E4 . . A4 . G4", "E4 . . - - -"]
D_MAJ = "D E F# G A B C#"


def stream():
    t = Air("wingcase stream", 104, bar=12, pat=48, beat=6, gain=GAIN["stream"])

    def part(names, then="D", kinds=("012321", "021321"), vol=33, bass=38):
        r = t.grow(len(names))
        t.chords(r, names)
        walk(t, r, names, "bass", 38, bass, ("R5", "R5", "R5", "R3"), D_MAJ, then)
        broken(t, 2, r, names, kinds, vol, 57)
        return r

    r = part(["D", "G", "D", "A"])
    for b, c in ((1, "G"), (3, "A")):
        ripple(t, 3, r + b * 12, c, 60, 17)
    r = part(STREAM_AC)
    t.line(0, r, STREAM_A, "hum", 22, lift=-12)
    ripple(t, 3, r + 3 * 12 + 6, "D", 60, 14, "123454")
    ripple(t, 3, r + 7 * 12, "A", 60, 16)
    r = part(STREAM_A2C, "G")
    t.line(0, r, STREAM_A2, "hum", 22, lift=-12)
    ripple(t, 3, r + 3 * 12 + 6, "D", 60, 14, "543212")
    ripple(t, 3, r + 7 * 12, "D", 60, 16)
    r = part(STREAM_BC, "G", ("012343", "013421"))
    t.echo(3, t.line(0, r, STREAM_B, "whistle", 20), "whistle", late=4, part=0.3)
    r = part(STREAM_B2C, "D", ("012343", "013421"))
    t.line(0, r, STREAM_B2, "whistle", 20)
    t.line(3, r, STREAM_B3, "hum", 13, voice=False, lift=-12)
    r = part(STREAM_AC, "Bm")                                   # two hum now
    t.line(0, r, STREAM_A, "hum", 21, lift=-12)
    t.line(3, r, STREAM_A3, "concertina", 11, voice=False)
    r = part(STREAM_CC, "D", ("0.2.1.", "0.1.2."), 30, 34)
    t.echo(3, t.line(0, r, STREAM_C, "box", 58, lift=12), "box", late=4, part=0.35)
    r = part(STREAM_A2C, "D")
    t.line(0, r, STREAM_A2, "hum", 22, lift=-12)
    ripple(t, 3, r + 3 * 12 + 6, "D", 60, 14, "123454")
    ripple(t, 3, r + 7 * 12, "D", 60, 16)
    return t


# ---- heath: E minor, 80 -------------------------------------------------------------------------------------------------------
HEATH_A = ["E4 . . . B4 . . .", "B4 . . . . . A4 G4", "F#4 . . . A4 . . .", "D4 . . . . . - -",
           "G4 . . A4 B4 . . .", "D5 . . . A4 . . .", "B4 . . A4 G4 . E4 .", "F#4 . . . . . - -"]
HEATH_AC = ["Em", "Em", "D", "D", "G", "D", "Em", "Bm"]
HEATH_A2 = ["E4 . . . B4 . . .", "E5 . . . . . D5 B4", "A4 . . . D5 . . .", "F#5 . . E5 D5 . . .",
            "E5 . . . C#5 . A4 .", "B4 . . . D5 . . .", "A4 . . G4 F#4 . D4 .", "E4 . . . . . - -"]
HEATH_A2C = ["Em", "Em", "D", "D", "A", "G", "D", "Em"]
HEATH_B = ["D5 . . . B4 . . .", "A4 . . . . . F#4 A4", "G4 . . . C5 . . .", "B4 . . . . . . .",
           "C5 . . . E5 . . .", "B4 . . . G4 . . .", "E4 . . G4 C5 . E5 .", "D5 . . . . . - -"]
HEATH_BC = ["G", "D", "C", "G", "Am", "Em", "C", "D"]
HEATH_C = ["E4 . . B4 . . G4 .", "E4 . . B4 . . D5 .", "D4 . . A4 . . F#4 .", "A4 . . F#4 . . . .",      # the sand: plucked, alone
           "C4 . . G4 . . E4 .", "G4 . . C5 . . E5 .", "D5 . . B4 . . F#4 .", "B4 . . . . . - -"]
HEATH_CC = ["Em", "Em", "D", "D", "C", "C", "Bm", "Bm"]
E_MIN = "E F# G A B C D"
CHIRP = ["c...c...c.......", "c...c...c.......", "c...c...c.......", "c...c.....c.c..."]


def crickets(t, row, bars, vol):
    """the time, very softly: the near one, and at the end of a line a second one"""
    for b in range(bars):
        for i, k in enumerate(CHIRP[b % 4]):
            if k == "c":
                t.put(3, row + b * 16 + i, "cricket", 77 if b % 4 == 3 and i > 8 else 75, vol * (1.0 if i == 0 else 0.75))


def heath():
    t = Air("wingcase heath", 80, gain=GAIN["heath"])

    def part(names, then="Em", steps=("R.5.", "R..."), bass=40, dr=23):
        r = t.grow(len(names))
        t.chords(r, names)
        walk(t, r, names, "bass", 38, bass, steps, E_MIN, then)
        if dr:
            carpet(t, 2, r, names, dr, "drone")
        return r

    r = part(["Em", "Em", "D", "Em"], steps=("R...",))
    crickets(t, r, 4, 14)
    r = part(HEATH_AC)
    t.line(0, r, HEATH_A, "pipe", 33, lift=-12)
    crickets(t, r, 8, 12)
    r = part(HEATH_A2C, "G")
    t.line(0, r, HEATH_A2, "pipe", 33, lift=-12)
    crickets(t, r, 8, 12)
    r = part(HEATH_BC, "Em", ("R.5.", "R.5a"), 40, 0)           # one sees far
    broken(t, 2, r, HEATH_BC, ("0.123.21", "0.132.1."), 33, 53, "guitar")
    t.echo(3, t.line(0, r, HEATH_B, "whistle", 21), "whistle", late=6, part=0.3)
    r = part(HEATH_CC, "Em", ("R...",), 38, 20)
    t.line(0, r, HEATH_C, "guitar", 63)
    crickets(t, r, 8, 14)
    r = part(HEATH_A2C, "Em", ("R.5.", "R.5a"))
    t.line(0, r, HEATH_A2, "pipe", 33, lift=-12)
    crickets(t, r, 8, 12)
    return t


# ---- town: C minor, a slow swing: 84 beats a minute of three rows ------------------------------------------------------------------
TOWN_A = ["G4 . . Eb4 G4 . C5 .", "B4 . . C5 D5 . . .", "C5 . . Bb4 G4 . Eb4 .", "E4 . G4 . Bb4 . . .",
          "Ab4 . . G4 Ab4 . C5 .", "G4 . . F4 Eb4 . C4 .", "D4 . . F#4 A4 . C5 .", "B4 . . . G4 . - -"]
TOWN_AC = ["Cm", "G7", "Cm", "C7", "Fm", "Cm", "D7", "G7"]
TOWN_A2 = ["G4 . . Eb4 G4 . C5 .", "D5 . . C5 B4 . G4 .", "C5 . . . Eb5 . C5 .", "G4 . . . Bb4 . E4 .",
           "F4 . . G4 Ab4 . C5 .", "Eb5 . . D5 C5 . G4 .", "B4 . . D5 F5 . B4 .", "C5 . . . . . - -"]
TOWN_A2C = ["Cm", "G7", "Ab", "C7", "Fm", "Cm", "G7", "Cm"]
TOWN_B = ["Bb4 . . C5 Bb4 . G4 .", "F4 . . G4 Ab4 . F4 .", "G4 . . Ab4 Bb4 . D5 .", "Eb5 . . D5 Bb4 . . .",      # warm windows
          "C5 . . Bb4 C5 . Eb5 .", "Bb4 . . . G4 . . .", "A4 . . Bb4 A4 . F#4 .", "G4 . B4 . D5 . - -"]
TOWN_BC = ["Eb", "Bb7", "Eb", "Eb", "Ab", "Eb", "D7", "G7"]
TOWN_C = ["- - Eb5 . C5 . . .", "- - D5 . B4 . . .", "- - C5 . Eb5 . Ab5 .", "G5 . . . . . - -",              # round the corner
          "- - C5 . Ab4 . . .", "- - Eb5 . C5 . G4 .", "F#4 . A4 . C5 . Eb5 .", "D5 . . . B4 . . ."]
TOWN_CC = ["Ab", "G", "Ab", "G", "Fm", "Cm", "D7", "G7"]
C_MIN, E_FLAT = "C D Eb F G Ab B", "Eb F G Ab Bb C D"


def town():
    t = Air("wingcase town", 63, bar=12, pat=48, grid=SWING, beat=3, gain=GAIN["town"])
    soft, more = ["...b.s...b.s"], ["s..b.ss..b.s", "s..b.ss..b.s", "s..b.ss..b.s", "s..b.ss..bsb"]

    def part(names, then="Cm", steps=("R.5a",), scale=C_MIN, bass=40, vol=43, beat=soft):
        r = t.grow(len(names))
        t.chords(r, names)
        walk(t, r, names, "bass", 36, bass, steps, scale, then)
        comp(t, 2, r, names, ((3, 1.0, 2), (9, 0.85, 2)), vol)
        if beat:
            mm.drums(t, 3, r, len(names), beat, 1.3)
        return r

    r = part(["Cm", "G7", "Cm", "G7"])
    t.line(0, r, ["- - - - - - - -", "- - - - - - - -", "- - G5 . Eb5 . C5 .", "D5 . . . B4 . - -"], "vibes", 26)
    r = part(TOWN_AC)
    t.line(0, r, TOWN_A, "clarinet", 21, lift=-12)
    r = part(TOWN_A2C, "Eb")
    t.line(0, r, TOWN_A2, "clarinet", 21, lift=-12)
    r = part(TOWN_BC, "Ab", ("R35a",), E_FLAT, beat=more)
    t.line(0, r, TOWN_B, "concertina", 32)
    r = part(TOWN_CC, "Cm", ("R...", "R.5."), vol=35, beat=None)
    t.echo(3, t.line(0, r, TOWN_C, "vibes", 54), "vibes", late=3, part=0.35)
    r = part(TOWN_AC, beat=more)
    t.line(0, r, TOWN_A, "vibes", 50)
    r = part(TOWN_A2C, "Cm", ("R35a",), beat=more)
    t.line(0, r, TOWN_A2, "clarinet", 22, lift=-12)
    return t


# ---- tour: G major, 148 ----------------------------------------------------------------------------------------------------------
TOUR_A = ["G4 - D5 E5 D5 - A#4 B4", "- G4 - E4 D4 . - -", "F#4 - C5 D5 C5 - G#4 A4", "- F#4 - E4 D4 . - -",
          "E4 - C5 D5 C5 - B4 C5", "- B4 - D5 G5 . - -", "E5 - C#5 A4 G4 - E4 -", "F#4 A4 D5 - C5 - A4 -"]
TOUR_AC = ["G", "G", "D7", "D7", "C", "G", "A7", "D7"]
TOUR_A2 = TOUR_A[:5] + ["- B4 - D5 G5 . E5 -", "D5 - C5 A4 F#4 - A4 -", "G4 - D5 - G4 . - -"]
TOUR_A2C = ["G", "G", "D7", "D7", "C", "G", "D7", "G"]
TOUR_B = ["G4 . E4 G4 C5 . . -", "B4 . A4 B4 D5 . . -", "E5 . D5 C5 G4 . E4 -", "G4 . A4 B4 D5 . - -",      # on the road
          "C5 . B4 A4 E5 . . -", "B4 . A4 G4 E4 . . -", "E4 - A4 - C#5 - E5 -", "F#5 . . E5 D5 - - -"]
TOUR_BC = ["C", "G", "C", "G", "Am", "Em", "A7", "D7"]
TOUR_C = ["E4 - G4 - B4 - - -", "E5 - - - B4 A#4 B4 -", "D#4 - F#4 - B4 - - -", "D#5 - - - B4 A#4 B4 -",      # who is behind the curtain?
          "G4 - B4 - E5 - - -", "G4 - - - C5 - E5 -", "E4 - G4 - A4 - C#5 -", "D5 - - F#5 A5 - D5 -"]
TOUR_CC = ["Em", "Em", "B7", "B7", "Em", "C", "A7", "D7"]
G_MAJ = "G A B C D E F#"


def tour():
    t = Air("wingcase tour", 148, gain=GAIN["tour"])
    beat, sneak = ["k.s.p.s.k.ssp.s."], ["n.....n.....n..."]

    def part(names, then="G", steps=("R.5.", "R.5a"), hits=((4, 1.0, 2), (12, 0.9, 2)), vol=40, rhythm=beat, bass=39):
        r = t.grow(len(names))
        t.chords(r, names)
        walk(t, r, names, "tuba", 38, bass, steps, G_MAJ, then)
        comp(t, 2, r, names, hits, vol)
        mm.drums(t, 3, r, len(names), rhythm)
        for b in range(len(names)):
            for i, k in enumerate(rhythm[b % len(rhythm)]):
                if k == "p":
                    t.put(3, r + b * 16 + i, "clap", 72)
        return r

    r = part(["G", "C", "G", "D7"])
    t.line(0, r, ["- - - - - - - -", "- - - - G4 G#4 A4 A#4", "B4 - - - - - - -", "- D5 - C5 A4 - F#4 -"], "pizz", 50)
    r = part(TOUR_AC)
    t.line(0, r, TOUR_A, "whistle", 33, gate=0.85)
    r = part(TOUR_A2C, "C")
    t.line(0, r, TOUR_A2, "concertina", 55, gate=0.85)
    r = part(TOUR_BC, "Em", hits=((4, 1.0, 2), (10, 0.7, 2), (12, 0.9, 2)))
    t.line(0, r, TOUR_B, "horn", 31, gate=0.95)
    r = part(TOUR_CC, "G", ("R...", "R.5."), hits=((8, 0.8, 2),), rhythm=sneak)
    t.line(0, r, TOUR_C, "pizz", 64)
    r = part(TOUR_AC)
    t.line(0, r, TOUR_A, "horn", 35, gate=0.8)
    r = part(TOUR_A2C, "G", hits=((4, 1.0, 2), (10, 0.7, 2), (12, 0.9, 2)))
    t.line(0, r, TOUR_A2, "whistle", 34, gate=0.85)
    return t


# ---- end: F major, 80, one pass ----------------------------------------------------------------------------------------------------
END_STARS = ["C6 . . . . . A5 .", "F5 . . . . . . .", "A5 . . G5 A5 . C6 .", "G5 . . . . . - -"]     # the stars; the tune, from far
END_SC = ["F", "Bb", "F", "C"]
END_A = [mm.DAY_A[0], mm.DAY_A[1], mm.DAY_A[2], mm.DAY_A[3],                                          # the first half of day's tune
         "A4 . . G4 A4 . C5 .", "F5 . . . D5 . A4 .", "Bb4 . . C5 D5 . G5 .", "E5 . . D5 C5 . . ."]
END_AC = ["F", "C/E", "Dm", "Bb", "F", "Dm", "Gm", "C7"]
END_A3 = ["C5 . . . . . A4 .", "F4 . . . A4 . . .", "D4 . . . G4 . Bb4 .", "G4 . . . E4 . - -"]
END_F = ["D5 . . . F5 . . .", "E5 . . . G5 . E5 .", "F5 . . . A5 . . .", "G5 . . F5 E5 . . .", "F5 . . . . . . .", ". . . . . . - -"]
END_FC = ["Bb", "C", "Dm", "C7", "F", "F"]
END_F3 = ["F4 . . . D5 . . .", "G4 . . . C5 . . .", "A4 . . . F5 . . .", "E5 . . . Bb4 . . .", "A4 . . . . . . .", ". . . . . . - -"]
F_MAJ = "F G A Bb C D E"


def end():
    t = Air("wingcase end", 80, gain=GAIN["end"])
    r = t.grow(4)
    t.chords(r, END_SC)
    walk(t, r, END_SC, "bass", 36, 26, ("R...",), F_MAJ, "F")
    carpet(t, 2, r, END_SC, 17)
    t.echo(3, t.line(0, r, END_STARS, "box", 30), "box", late=6, part=0.35)
    r = t.grow(8)
    t.chords(r, END_AC)
    t.line(1, r, mm.DAY_AB[:4] + ["F2 . . . C3 . . .", "D2 . . . A2 . . .", "G2 . . . D3 . . .", "C3 . . . G2 . A2 ."], "bass", 36, voice=False)
    broken(t, 2, r, END_AC[:4], ("0.2.1.2.",), 33, 53, "guitar")
    broken(t, 2, r + 64, END_AC[4:], ("0123.132",), 37, 53, "guitar")
    n = t.line(0, r, END_A, "whistle", 21)
    t.echo(3, [x for x in n if x[0] + x[1] < r + 60], "whistle")
    t.line(3, r + 64, END_A3, "concertina", 17, voice=False)
    r = t.grow(7)                                               # all together; the last bar is for the strings to ring out
    t.chords(r, END_FC)
    t.line(1, r, ["Bb2 . . . F2 . . .", "C3 . . . G2 . . .", "D3 . . . A2 . . .", "C3 . . . C2 . . ."], "bass", 42, voice=False)
    t.put(1, r + 64, "bass", midi("F2"), 44)
    t.lines.append((r + 64, 32, midi("F2"), 1, False))
    broken(t, 2, r, END_FC[:4], ("01232132",), 38, 53, "guitar")
    strike(t, 2, r, "Bb", 34)
    strike(t, 2, r + 32, "Dm", 34)
    strike(t, 2, r + 64, "F", 36)
    t.line(0, r, END_F, "whistle", 26)
    t.line(3, r, END_F3, "horn", 17, voice=False)
    for ch in (0, 3):                                           # the last tone, softer and softer
        for k in range(8):
            t.vol(ch, r + 64 + 6 + k * 3, 19 * (7 - k) / 8)
    t.put(1, r + 80, "bass", midi("F2"), 28)
    for k, i in enumerate((1, 2, 3, 4, 3, 2)):                  # the strings once more, and the stars
        t.put(2, r + 68 + k * 2, "guitar", tones("F", 53, 5)[i], 32 - k * 2)
    for k, m in enumerate(("F5", "A5", "C6", "F6")):
        t.put(2, r + 82 + k * 4 + (k == 3) * 2, "box", midi(m), 26 - k * 3)
    return t


GAIN = {"wood": 1.1, "stream": 1.03, "heath": 1.18, "town": 1.17, "tour": 1.12, "end": 1.03}      # measured: as loud as day.mod
TUNES = {"wood": wood, "stream": stream, "heath": heath, "town": town, "tour": tour, "end": end}


def main():
    outdir = sys.argv[1] if len(sys.argv) > 1 else "."
    os.makedirs(outdir, exist_ok=True)
    for name, make in TUNES.items():
        with open(os.path.join(outdir, name + ".mod"), "wb") as f:
            f.write(make().build())


if __name__ == "__main__":
    main()
