#!/usr/bin/env python3
"""Wingcase music: eight small 4-channel MODs, written for the game, with the house kit (games/common/tools/house_music.py;
docs/art-direction.md "Audio") and a few instruments of the game's own: a wooden whistle, a plucked guitar and its strummed
chords, a concertina, a music box, a horn, a plucked string.

    day      the title and the meadow: F major, a walk; I A A' B A" C B' A' (the tune: three-two-three-five, then a sixth up)
    night    the same tune half asleep, in D minor; a music box, a pad, crickets
    room     the station: a slow waltz in B flat
    show     a stump show: C major, a hopping tune, a sneaking one between; bigshow: the same in D, a horn call first
    catch    the close-up: D minor on tiptoe, plucked
    win, lose   one pass each

    make_music.py OUTDIR       -> OUTDIR/<name>.mod

How a tune is written: a bar a string, an eighth a word ("Bb4" a note, "." holds it, "-" is silence), its chords in a list
of the same length ("Gm C": half a bar each). A row is a sixteenth, speed 6, so the MOD tempo is the beats a minute.
Channels: 0 the tune, 1 the bass, 2 the chords, 3 a second voice, an echo or the drums.

MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/wingcase/LICENSE.
"""
import math
import os
import random
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "..", "common", "tools"))
import house_music as hm  # noqa: E402
from house_music import cell, note  # noqa: E402

TAU = 2 * math.pi
PAN = (7, 8, 11, 4)                                             # of 16 (effect E8x): the tune and the bass in the middle


# ---- the instruments: name -> (samples, volume, loop start, loop length, MIDI note of the period C-1) ------------------
def norm(v, peak=112):
    m = max(abs(x) for x in v) or 1
    return [hm.s8(x * peak / m) for x in v]


def whistle():
    """A wooden whistle: a breath, then a round tone that begins to sway."""
    rng, n0, n1 = random.Random(4), 1600, 3200                  # the sway: one wave in the loop
    out, air = [], 0.0
    for i in range(n0 + n1):
        a = min(1.0, i / 180.0)
        sway = 0.30 * math.sin(TAU * (i - n0) / n1) * (1 if i >= n0 else 0)
        ph = TAU * i / 32 + sway * 2
        air += (rng.uniform(-1, 1) - air) * 0.5
        out.append(a * (math.sin(ph) + 0.22 * math.sin(2 * ph + 0.4) + 0.09 * math.sin(3 * ph)) +
                   (0.5 * air * math.exp(-i / 260.0) if i < n0 else 0))
    return norm(out), n0, n1


def concertina():
    """Two reeds a hair apart: they beat once in the loop."""
    n0, n1 = 384, 4096
    amp = [1, 0.5, 0.55, 0.22, 0.26, 0.1, 0.1]
    out = []
    for i in range(n0 + n1):
        a, t = min(1.0, i / 300.0), i - n0
        out.append(a * sum(g * (math.sin(TAU * k * t / 32) + 0.45 * math.sin(TAU * k * t * 129 / 4096 + k))
                           for k, g in enumerate(amp, 1)))
    return norm(out), n0, n1


def horn():
    """A soft horn for the mayor: it opens as it sounds."""
    n0, n1 = 1280, 3200
    out = []
    for i in range(n0 + n1):
        a, b = min(1.0, i / 220.0), min(1.0, 0.35 + i / 1400.0) if i < n0 else 1.0
        ph = TAU * i / 32 + (0.22 * math.sin(TAU * (i - n0) / n1) if i >= n0 else 0)
        out.append(a * sum(math.sin(k * ph) * (0.80 ** (k - 1)) / k ** 0.5 * b ** (k - 1) for k in range(1, 9)))
    return norm(out), n0, n1


def string(n, cyc, decay, bright, pluck=0.21):
    """A plucked string: its overtones die the faster the higher they are. cyc: samples a wave."""
    parts = [(k, math.sin(k * math.pi * pluck) / k ** bright, decay / (0.55 + 0.45 * k)) for k in range(1, 11) if cyc / k > 2.5]
    return [min(1.0, i / 14.0) * min(1.0, (n - i) / 200.0) *
            sum(g * math.sin(TAU * k * i / cyc) * math.exp(-i / d) for k, g, d in parts) for i in range(n)]


def strum(minor):
    """A guitar's open chord: root, fifth, octave, tenth, one string after the other."""
    n = 8800
    out = [0.0] * n
    for s, semi in enumerate((0, 7, 12, 15 if minor else 16)):
        at, g = s * 170, (0.9, 0.8, 0.85, 0.8)[s]
        for i, v in enumerate(string(n - at, 64 / 2 ** (semi / 12), 2900, 1.25)):
            out[at + i] += g * v
    return norm(out)


def musicbox():
    n = 8400
    return norm([min(1.0, i / 6.0) * min(1.0, (n - i) / 400.0) * (math.sin(TAU * i / 16) * math.exp(-i / 2300.0) +
                 0.30 * math.sin(TAU * i / 4 * 0.985) * math.exp(-i / 420.0) + 0.16 * math.sin(TAU * i / 8) * math.exp(-i / 1100.0))
                 for i in range(n)])


def pad(minor):
    """A held chord for one channel (pure thirds and fifths, so that it loops), slowly breathing."""
    base = 640 if minor else 256                                # the root is 64 samples long
    waves = [(5, .5), (10, 1), (12, .8), (15, .75), (20, .3)] if minor else [(2, .5), (4, 1), (5, .8), (6, .75), (8, .3)]
    n0, n1 = 1920 if minor else 1792, 5120
    return norm([min(1.0, i / 1700.0) * sum(g * (1 + 0.25 * math.sin(TAU * (i - n0) / n1 + j)) *
                                            math.sin(TAU * w * i / base + j) for j, (w, g) in enumerate(waves))
                 for i in range(n0 + n1)]), n0, n1


def brush():
    rng, lp, out = random.Random(6), 0.0, []
    for i in range(1500):
        lp += (rng.uniform(-1, 1) - lp) * 0.6
        out.append(lp * min(1.0, i / 40.0) * math.exp(-i / 300.0) + 0.25 * math.sin(i / 5.0) * math.exp(-i / 160.0))
    return norm(out, 100)


def shaker():
    rng, last, out = random.Random(3), 0.0, []
    for i in range(900):
        v = rng.uniform(-1, 1)
        out.append((v - last) * min(1.0, i / 130.0) * math.exp(-i / 170.0))
        last = v
    return norm(out, 90)


def knock():
    """A knuckle on wood."""
    return norm([(math.sin(TAU * i / 15) + 0.5 * math.sin(TAU * i / 9.3)) * math.exp(-i / 75.0) for i in range(500)], 100)


def cricket():
    """Four ticks of a wing on a wing."""
    n, out = 2600, []
    for i in range(n):
        p = (i % 620) / 620.0
        env = math.sin(math.pi * p / 0.62) ** 2 if p < 0.62 else 0.0
        out.append(math.sin(TAU * i / 6) * env * (0.55 + 0.15 * (i // 620)) if i < 2480 else 0.0)
    return norm(out, 90)


HELD = ("whistle", "concertina", "horn")
BANK = {
    "whistle": (whistle, 30, 48), "concertina": (concertina, 22, 48), "horn": (horn, 26, 48),
    "guitar": (lambda: norm(string(6400, 32, 2300, 1.1)), 32, 48), "pizz": (lambda: norm(string(3400, 32, 950, 1.0, 0.3)), 34, 48),
    "major": (lambda: strum(0), 30, 36), "minor": (lambda: strum(1), 30, 36),
    "box": (musicbox, 30, 60), "padmaj": (lambda: pad(0), 18, 36), "padmin": (lambda: pad(1), 18, 36),
    "bass": (lambda: norm(string(5600, 64, 2600, 1.7, 0.4)), 44, 36),
    "kick": (hm.kick, 40, 48), "brush": (brush, 22, 48), "shaker": (shaker, 14, 48), "knock": (knock, 22, 48),
    "cricket": (cricket, 9, 48),
}
_made = {}


def sample(name):
    if name not in _made:
        make, vol, base = BANK[name]
        d = make()
        data, ls, ll = d if isinstance(d, tuple) else (d, 0, 0)
        _made[name] = (name, data, vol, ls, ll)
    return _made[name]


# ---- notes and chords -------------------------------------------------------------------------------------------------
PC = {"C": 0, "D": 2, "E": 4, "F": 5, "G": 7, "A": 9, "B": 11}


def pc(s):
    return (PC[s[0]] + (1 if s[1:2] == "#" else -1 if s[1:2] == "b" else 0)) % 12


def midi(s):
    """"Bb4" -> 70 (C4 = 60)"""
    acc = 1 if s[1:2] == "#" else -1 if s[1:2] == "b" else 0
    return PC[s[0]] + acc + 12 * (int(s[-1]) + 1)


def chord(s):
    """"Dm", "C7", "C/E" -> (root's pitch class, minor, the pitch classes)"""
    s = s.split("/")[0]
    root, rest = pc(s), s[2 if s[1:2] in ("#", "b") else 1:]
    minor = rest.startswith("m")
    return root, minor, [root, (root + (3 if minor else 4)) % 12, (root + 7) % 12] + ([(root + 10) % 12] if "7" in rest else [])


def tones(name, low, count):
    """the chord's notes from MIDI note low up"""
    out, m, pcs = [], low, chord(name)[2]
    while len(out) < count:
        if m % 12 in pcs:
            out.append(m)
        m += 1
    return out


class Tune:
    def __init__(self, title, tempo, bar=16, pat=64, key=0):
        self.title, self.tempo, self.bar, self.pat, self.key = title, tempo, bar, pat, key
        self.at = {}                                            # (row, channel) -> [sample, MIDI note, volume or None]
        self.rows = 0
        self.names = []
        self.harmony, self.lines = [], []                       # for the tests: (row, chord), (row, rows, note, channel, voice)

    def put(self, ch, row, ins, m, vol=None):
        assert row >= 0 and 0 <= m + self.key - BANK[ins][2] < 36, "%s: %s cannot play %d" % (self.title, ins, m + self.key)
        if ins not in self.names:
            self.names.append(ins)
        v = None if vol is None or vol == BANK[ins][1] else max(0, min(64, int(round(vol))))
        self.at[row, ch] = [ins, m + self.key, v]

    def vol(self, ch, row, v):
        c = self.at.setdefault((row, ch), [None, 0, None])
        if c[0] is None:
            c[2] = int(round(v))

    def grow(self, bars):
        """bars more -> the first row of them"""
        r = self.rows
        self.rows += bars * self.bar
        return r

    def chords(self, row, names):
        for b, s in enumerate(names):
            for i, c in enumerate(s.split()):
                self.harmony.append((row + b * self.bar + i * self.bar // len(s.split()), c))

    def line(self, ch, row, bars, ins, vol, gate=1.0, rel=0.4, voice=True, lift=0):
        """a melody. gate: how much of its time a note sounds; the accents: the bar's first beat, then the other beats; a high note
        is louder to the ear, so it is played softer"""
        words = " ".join(bars).split()
        assert len(words) == len(bars) * self.bar // 2, "%s: a bar of a wrong length: %s" % (self.title, bars)
        i, out = 0, []
        while i < len(words):
            n = 1
            while i + n < len(words) and words[i + n] == ".":
                n += 1
            if words[i] not in ".-":
                r, m, q = row + i * 2, midi(words[i]) + lift, (i * 2) % self.bar
                v = vol * (1.0 if q == 0 else 0.94 if q % 4 == 0 else 0.84) * (10 ** (-0.0125 * (m - 74)) if ins in HELD else 1)
                end = max(1, int(round(n * 2 * gate)))
                self.put(ch, r, ins, m, v)
                rest = i + n < len(words) and words[i + n] == "-"
                if gate < 1 or rest or i + n == len(words):
                    if end > 1:
                        self.vol(ch, r + end - 1, v * rel)
                    if end < n * 2 or rest:
                        self.vol(ch, r + end, 0)
                out.append((r, end, m, v))
                self.lines.append((r, n * 2, m, ch, voice))
            i += n
        return out

    def echo(self, ch, notes, ins, late=3, part=0.32):
        for r, n, m, v in notes:
            if r + late < self.rows:
                self.put(ch, r + late, ins, m, v * part)
                if n > 2 and (r + late + n - 1, ch) not in self.at and r + late + n - 1 < self.rows:
                    self.vol(ch, r + late + n - 1, v * part * 0.4)

    def build(self):
        cells = {}
        for (r, ch), (ins, m, v) in self.at.items():
            if r < self.rows:
                cells[r, ch] = [self.names.index(ins) + 1 if ins else 0, note(m - BANK[ins][2]) if ins else 0,
                                0 if v is None else 0xC, v or 0]

        def effect(rows, chs, eff, par):
            for r in rows:
                for ch in chs:
                    c = cells.setdefault((r, ch), [0, 0, 0, 0])
                    if c[2] == 0 and c[3] == 0:
                        c[2:] = [eff, par]
                        return
            raise AssertionError("%s: no room for an effect at row %d" % (self.title, rows[0]))

        for p in range(0, self.rows, self.pat):
            last = min(p + self.pat, self.rows) - 1
            if last - p != 63:                                  # a waltz's or a jingle's pattern is shorter
                effect([last], range(4), 0xD, 0)
            for q in range(p, last - 7, 32):                    # often: a loaded state starts in the middle
                for ch in range(4):
                    effect(range(q, q + 8), [ch], 0xE, 0x80 | PAN[ch])
        effect([0, 1, 2], [3, 2, 1, 0], 0xF, self.tempo)        # the speed is 6, a MOD's own
        pats, orders = [], []
        for p in range(0, self.rows, self.pat):
            rows = b"".join(cell(*cells.get((r, ch), (0, 0, 0, 0))) if r < min(p + self.pat, self.rows) else cell()
                            for r in range(p, p + 64) for ch in range(4))
            if rows not in pats:
                pats.append(rows)
            orders.append(pats.index(rows))
        return hm.build_mod(self.title, [sample(n) for n in self.names], pats, orders)

    def seconds(self):
        return self.rows * 6 * 2.5 / self.tempo


# ---- the accompaniments --------------------------------------------------------------------------------------------------
def half(names, b, r, bar=16):
    """the chord of bar b at row r"""
    c = names[b].split()
    return c[r * len(c) // bar]


def strike(t, ch, row, name, vol, low=46):
    """a strummed chord"""
    root, minor, _p = chord(name)
    m = low + (root - low) % 12
    t.put(ch, row, "minor" if minor else "major", m, vol)


def guitar(t, ch, row, names, kind, vol):
    """a bar's pattern, a letter an eighth: 0-3 a string of the chord, S a strum, . the strings ring"""
    pats = {"walk": "01S.02S1", "roll": "0123S.32", "flow": "0213021S", "soft": "0.2.1.2.", "sway": "0.1.S..."}
    for b in range(len(names)):
        for i, k in enumerate(pats[kind]):
            r = i * 2
            c = half(names, b, r)
            if k == "S":
                strike(t, ch, row + b * 16 + r, c, vol)
            elif k != ".":
                t.put(ch, row + b * 16 + r, "guitar", tones(c, 53, 4)[int(k)], vol * (0.78 if i % 4 else 0.9))


def pads(t, ch, row, names, vol):
    last = None
    for b, n in enumerate(names):
        for i, c in enumerate(n.split()):
            if c != last:
                root, minor, _p = chord(c)
                t.put(ch, row + b * t.bar + i * t.bar // len(n.split()), "padmin" if minor else "padmaj", 48 + root - (12 if root > 9 else 0), vol)
            last = c


def drums(t, ch, row, bars, text, vol=1.0):
    """a bar's 16 rows: k the kick, b the brush, s the shaker, S louder, n a knock"""
    for b in range(bars):
        for r, k in enumerate(text[b % len(text)]):
            if k in "kbsSn":
                ins = {"k": "kick", "b": "brush", "s": "shaker", "S": "shaker", "n": "knock"}[k]
                t.put(ch, row + b * t.bar + r, ins, {"k": 60, "b": 72, "s": 79, "S": 76, "n": 72}[k] - t.key,
                      BANK[ins][1] * vol * (1.35 if k == "S" else 1))


# ---- day: F major, 96 -----------------------------------------------------------------------------------------------------
DAY_A = ["A4 . . G4 A4 . C5 .", "G4 . . . E4 . G4 .", "F4 . . G4 A4 . F5 .", "D5 . . . . . C5 Bb4",
         "A4 . . G4 A4 . C5 .", "D5 . C5 . A4 . F4 .", "Bb4 . A4 G4 E4 . G4 .", "F4 . . . . . - -"]
DAY_A2 = DAY_A[:4] + ["A4 . . G4 A4 . C5 .", "F5 . E5 . D5 . A4 .", "Bb4 . D5 . C5 . G4 E4", "F4 . . . . . - -"]
DAY_AC = ["F", "C/E", "Dm", "Bb", "F", "Dm", "Gm C", "F"]
DAY_AB = ["F2 . . . C3 . . .", "E2 . . . G2 . E2 .", "D2 . . . A2 . . .", "Bb2 . . . F2 . G2 .",
          "F2 . . . C3 . . .", "D2 . . . A2 . . .", "G2 . . . C3 . . .", "F2 . . . C3 . A2 ."]
DAY_B = ["D5 . F5 . . . D5 .", "E5 . . D5 C5 . . .", "C5 . E5 . . . C5 .", "D5 . . C5 A4 . . .",
         "Bb4 . D5 . . . Bb4 .", "C5 . . Bb4 G4 . A4 Bb4", "C5 . A4 . F4 . A4 .", "G4 . . . . . - -"]
DAY_B2 = DAY_B[:4] + ["Bb4 . D5 . . . G5 .", "E5 . . D5 C5 . Bb4 G4", "A4 . C5 . F5 . A4 .", "G4 . . . . . - -"]
DAY_BC = ["Bb", "C", "Am", "Dm", "Gm", "C7", "F", "C"]
DAY_BB = ["Bb2 . . . F2 . . .", "C3 . . . G2 . . .", "A2 . . . E2 . . .", "D3 . . . A2 . . .",
          "G2 . . . D3 . . .", "C3 . . . G2 . . .", "F2 . . . A2 . . .", "C3 . . . C2 . D2 E2"]
DAY_B3 = ["Bb4 . . . . . F4 .", "G4 . . . . . E4 .", "A4 . . . . . E4 .", "F4 . . . . . . .",
          "G4 . . . . . D4 .", "E4 . . . . . . .", "C4 . . . . . . .", "E4 . . . . . - -"]
DAY_A3 = ["F5 . . . . . E5 .", "E5 . . . . . C5 .", "D5 . . . . . . .", "F5 . . . . . . .",
          "F5 . . . . . C5 .", "A5 . . . F5 . . .", "G5 . . . E5 . . .", "F5 . . . . . - -"]
DAY_C = ["A4 . . . F4 . G4 .", "F4 . . . D4 . . .", "A4 . . . C5 . A4 .", "G4 . . . . . . .",
         "A4 . . . D5 . C5 .", "Bb4 . . . G4 . . .", "F4 . G4 . Bb4 . D5 .", "C5 . . . . . Bb4 ."]
DAY_CC = ["Dm", "Bb", "F", "C", "Dm", "Gm", "Bb", "C7"]
DAY_CB = ["D2 . . . . . . .", "Bb2 . . . . . . .", "F2 . . . . . . .", "C3 . . . . . . .",
          "D3 . . . . . . .", "G2 . . . . . . .", "Bb2 . . . . . . .", "C3 . . . . . . ."]


def day():
    t = Tune("wingcase day", 96)

    def part(chords, bass, kind, vol, bv=38):
        r = t.grow(len(chords))
        t.chords(r, chords)
        t.line(1, r, bass, "bass", bv, voice=False)
        if kind:
            guitar(t, 2, r, chords, kind, vol)
        return r

    # the path before the tune: the guitar alone, a bird answers
    r = part(["F", "Bb", "F", "C"], [DAY_AB[0], DAY_BB[0], DAY_AB[0], "C3 . . . G2 . E2 ."], "walk", 37)
    t.echo(3, t.line(0, r, ["- - - - - - - -", "- - - - D5 . F5 .", "- - - - - - - -", "- - - - E5 . G5 ."], "whistle", 15), "whistle")
    r = part(DAY_AC, DAY_AB, "walk", 37)
    t.echo(3, t.line(0, r, DAY_A, "whistle", 21), "whistle")
    r = part(DAY_AC, DAY_AB, "roll", 37)
    t.line(0, r, DAY_A2, "whistle", 21)
    drums(t, 3, r, 8, ["..s.S.s...s.S.ss"])
    r = part(DAY_BC, DAY_BB, "flow", 37)
    t.line(0, r, DAY_B, "whistle", 21)
    t.line(3, r, DAY_B3, "concertina", 18, voice=False)
    r = part(DAY_AC, DAY_AB, "walk", 35)                        # the concertina has the tune, the whistle sings above
    t.line(0, r, DAY_A2, "concertina", 34)
    t.line(3, r, DAY_A3, "whistle", 11, voice=False)
    r = part(DAY_CC, DAY_CB, None, 0, 34)                       # a cloud
    pads(t, 2, r, DAY_CC, 24)
    t.echo(3, t.line(0, r, DAY_C, "box", 54, lift=12), "box", late=6, part=0.35)
    r = part(DAY_BC, DAY_BB, "roll", 36)
    t.line(0, r, DAY_B2, "whistle", 21)
    t.line(3, r, DAY_B3, "concertina", 18, voice=False)
    r = part(DAY_AC, DAY_AB, "flow", 37)
    t.line(0, r, DAY_A2, "whistle", 21)
    drums(t, 3, r, 8, ["..s.S.s...s.S.ss"])
    return t


# ---- night: D minor, 72 ----------------------------------------------------------------------------------------------------
NIGHT = ["A4 . . . . . G4 .", "A4 . . . C5 . . .", "G4 . . . . . E4 .", "G4 . . . . . . .",
         "F4 . . . . . G4 .", "A4 . . . F5 . . .", "D5 . . . . . . .", "C5 . . . A4 . . .",
         "D5 . . . . . A4 .", "Bb4 . . . F4 . . .", "A4 . . . . . C5 .", "G4 . . . . . . .",
         "Bb4 . . . . . D5 .", "A4 . . . F4 . . .", "E4 . . . G4 . . .", "F4 . . . . . . ."]
NIGHT_C = ["Dm", "F", "C", "C", "Bb", "F", "Gm", "Am", "Dm", "Bb", "F", "C", "Gm", "Dm", "C", "Dm"]
NIGHT_B = ["D3", "F2", "C3", "C3", "Bb2", "A2", "G2", "A2", "D3", "Bb2", "A2", "G2", "G2", "A2", "C3", "D3"]
NIGHT_R = ["Bb", "Bb", "F", "F", "Gm", "Gm", "Am", "Am"]            # the rest: single drops, the crickets
NIGHT_RB = ["Bb2", "Bb2", "F2", "F2", "G2", "G2", "A2", "A2"]
NIGHT_D = ["D5 . F5 . . . . .", "- - - - - - - -", "C5 . F5 . . . . .", "- - - - - - A4 .",
           "Bb4 . D5 . . . . .", "- - - - - - - -", "C5 . E5 . . . . .", "- - - - - - - -"]


def night():
    t = Tune("wingcase night", 72)
    hold = " . . . . . . ."
    r = t.grow(16)
    t.chords(r, NIGHT_C)
    t.line(1, r, [n + hold for n in NIGHT_B], "bass", 30, voice=False)
    pads(t, 2, r, NIGHT_C, 21)
    t.line(0, r, NIGHT, "box", 40)
    r2 = t.grow(8)
    t.chords(r2, NIGHT_R)
    t.line(1, r2, [n + hold for n in NIGHT_RB], "bass", 28, voice=False)
    pads(t, 2, r2, NIGHT_R, 21)
    t.line(0, r2, NIGHT_D, "box", 36)
    # two crickets: the near one in threes, the far one now and then; they stop to listen
    near = ["c...c...c.......", "................", "....c...c.......", "............d...", "c...c...c...c...", "................"]
    for b in range(t.rows // 16):
        for i, k in enumerate(near[b % 6]):
            if k != ".":
                t.put(3, b * 16 + i, "cricket", 79 if k == "c" else 77, (16 if k == "c" else 9) - 2 * ((i // 4) % 3))
    return t


# ---- room: B flat, a waltz at 108 -------------------------------------------------------------------------------------------
ROOM_A = ["D5 . . . C5 .", "Bb4 . . . F4 .", "G4 . . . A4 .", "Bb4 . . . . .",
          "G4 . . . Bb4 .", "Eb5 . D5 . C5 .", "A4 . . . C5 .", "F4 . . . . .",
          "D5 . . . C5 .", "A4 . . . F4 .", "G4 . . . A4 .", "Bb4 . . . D5 .",
          "Eb5 . . D5 C5 .", "A4 . . Bb4 C5 .", "Bb4 . . . . .", ". . . . - -"]
ROOM_AC = ["Bb", "Bb", "Gm", "Gm", "Eb", "Cm", "F", "F", "Bb", "Dm", "Gm", "Gm", "Cm", "F", "Bb", "Bb"]
ROOM_AB = ["Bb2", "F2", "G2", "D3", "Eb3", "C3", "F2", "C3", "Bb2", "A2", "G2", "D3", "C3", "F2", "Bb2", "F2"]
ROOM_B = ["Bb4 . Eb5 . G5 .", "F5 . . . D5 .", "G4 . C5 . Eb5 .", "D5 . . . Bb4 .",
          "G4 . Bb4 . Eb5 .", "D5 . . . F4 .", "C5 . . . G4 .", "A4 . . . . ."]
ROOM_BC = ["Eb", "Bb", "Cm", "Gm", "Eb", "Bb", "Cm", "F"]
ROOM_BB = ["Eb3", "D3", "C3", "G2", "Eb3", "Bb2", "C3", "F2"]
ROOM_3 = ["Bb4 . . . . .", "Bb4 . . . . .", "Eb4 . . . . .", "G4 . . . . .", "Eb4 . . . . .", "F4 . . . . .", "Eb4 . . . . .", "F4 . . . . ."]


def room():
    t = Tune("wingcase room", 108, bar=12, pat=48)

    def part(chords, bass, vol=40):
        r = t.grow(len(chords))
        t.chords(r, chords)
        for b, c in enumerate(chords):
            q = r + b * 12
            t.put(1, q, "bass", midi(bass[b]), 36)
            strike(t, 2, q + 4, c, vol)                         # two, three: the second lighter
            strike(t, 2, q + 8, c, vol * 0.72)
        return r

    r = part(ROOM_AC, ROOM_AB)
    t.echo(3, t.line(0, r, ROOM_A, "concertina", 34), "concertina", late=4, part=0.28)
    r = part(ROOM_BC, ROOM_BB)
    t.line(0, r, ROOM_B, "whistle", 21)
    t.line(3, r, ROOM_3, "concertina", 16, voice=False)
    r = part(ROOM_AC[8:], ROOM_AB[8:])
    t.echo(3, t.line(0, r, ROOM_A[8:], "box", 58, lift=12), "box", late=4, part=0.3)
    return t


# ---- the shows: C major, 132; the mayor's: D, 150 -------------------------------------------------------------------------------
SHOW_A = ["G4 - C5 C5 E5 - C5 -", "D5 - B4 B4 G4 . - -", "A4 - C5 C5 E5 - C5 -", "F5 - E5 D5 C5 . A4 .",
          "G4 - C5 C5 E5 - C5 -", "F5 - D5 D5 A4 . - -", "B4 - D5 G5 F5 D5 B4 G4", "C5 - E5 - C5 . - -"]
SHOW_A2 = SHOW_A[:4] + ["G4 - C5 C5 G5 - E5 -", "F5 - D5 D5 A5 . - -", "G5 - F5 D5 B4 - D5 -", "E5 - D5 - C5 . - -"]
SHOW_AC = ["C", "G", "Am", "F", "C", "Dm", "G7", "C"]
SHOW_AB = ["C3 - G2 - C3 - G2 -", "G2 - D3 - G2 - B2 -", "A2 - E3 - A2 - E3 -", "F2 - C3 - F2 - A2 -",
           "C3 - G2 - C3 - G2 -", "D3 - A2 - D3 - A2 -", "G2 - D3 - G2 - B2 -", "C3 - G2 - C3 - B2 -"]
SHOW_B = ["A5 . . G5 F5 . C5 .", "E5 . . F5 G5 . . .", "F5 . . E5 D5 . A4 .", "C5 . . D5 E5 . . .",
          "F5 . . G5 A5 . F5 .", "G5 . . E5 C5 . E5 .", "F#5 . . E5 D5 . A4 .", "G4 - A4 - B4 - D5 -"]
SHOW_BC = ["F", "C", "Dm", "Am", "F", "C", "D", "G"]
SHOW_BB = ["F2 - C3 - F2 - A2 -", "C3 - G2 - C3 - G2 -", "D3 - A2 - D3 - A2 -", "A2 - E3 - A2 - G2 -",
           "F2 - C3 - F2 - C3 -", "E2 - G2 - C3 - G2 -", "D3 - A2 - D3 - A2 -", "G2 - D3 - G2 - B2 -"]
SHOW_S = ["A4 - C5 - E5 - - -", "G#4 - B4 - E5 - - -", "A4 C5 E5 C5 A4 - - -", "B4 - G#4 - E4 - - -",
          "F4 - A4 - C5 - - -", "G4 - C5 - E5 - - -", "F#4 - A4 - D5 - C5 -", "B4 D5 G5 - G4 - - -"]
SHOW_SC = ["Am", "E", "Am", "E", "F", "C", "D7", "G"]
SHOW_SB = ["A2 - - - - - E2 -", "E2 - - - - - B2 -", "A2 - - - - - E2 -", "E2 - - - - - G#2 -",
           "F2 - - - - - C3 -", "C3 - - - - - G2 -", "D3 - - - - - A2 -", "G2 - - - G2 - B2 -"]


def show(big):
    t = Tune("wingcase mayor's show" if big else "wingcase show", 150 if big else 132, key=2 if big else 0)
    beat = ["k.s.b.s.k.k.b.s."] if big else ["k...s...k...s.s."]
    fill = ["k.s.b.s.k.k.b.bb"] if big else ["k...s...k.n.n.n."]

    def part(chords, bass, vol, off=True, rhythm=beat):
        r = t.grow(len(chords))
        t.chords(r, chords)
        t.line(1, r, bass, "bass", 40 if big else 37, voice=False, rel=0.5)
        for b in range(len(chords)):
            for q in ((4, 12) if not big else (4, 10, 12)) if off else (8,):
                strike(t, 2, r + b * 16 + q, half(chords, b, q), vol * (0.8 if q == 10 else 1))
                if off:
                    t.vol(2, r + b * 16 + q + 2, 0) if q != 10 else None
        n = len(chords)
        drums(t, 3, r, n - 1, rhythm)
        drums(t, 3, r + (n - 1) * 16, 1, fill)
        return r

    lead, second = ("horn", 27) if big else ("whistle", 25), ("whistle", 26) if big else ("concertina", 46)
    if big:                                                     # the mayor comes: a call and its answer
        r = part(["C", "F", "C", "G"], [SHOW_AB[0], SHOW_AB[3], SHOW_AB[0], SHOW_AB[1]], 40,
                 rhythm=["k.b.b.b.k.bbb.b."])
        t.line(0, r, ["C5 . G4 C5 E5 . . .", "F5 . C5 F5 A5 . . .", "G5 . E5 G5 E5 . C5 .", "D5 . E5 D5 B4 . G4 ."], "horn", 29)
    r = part(SHOW_AC, SHOW_AB, 40)
    t.line(0, r, SHOW_A, lead[0], lead[1], gate=0.85)
    r = part(SHOW_AC, SHOW_AB, 40)
    t.line(0, r, SHOW_A2, second[0], second[1], gate=0.85)
    r = part(SHOW_BC, SHOW_BB, 40)
    t.line(0, r, SHOW_B, lead[0], lead[1] * 0.85)
    r = part(SHOW_SC, SHOW_SB, 34, off=False, rhythm=["n...n.....n....."])
    t.line(0, r, SHOW_S, "pizz", 64)
    if big:                                                     # and the tune once more, by all
        r = part(SHOW_AC, SHOW_AB, 42)
        t.line(0, r, SHOW_A2, "horn", 34, gate=0.9)
    return t


# ---- catch: D minor, 100, on tiptoe -----------------------------------------------------------------------------------------
CATCH = ["D5 - - A4 - - Bb4 -", "A4 - - F4 - - - -", "G4 - - Bb4 - - D5 -", "C#5 - - - E5 - - -",
         "D5 - - A4 - - F4 -", "Bb4 - - F4 - - D5 -", "G4 - Bb4 - D5 - G5 -", "E5 - - C#5 - - - -",
         "D5 - - Bb4 - - F4 -", "C5 - - A4 - - F4 -", "Bb4 - - G4 - - D4 -", "A4 - - C#5 - - E5 -",
         "F5 - - D5 - - A4 -", "Bb4 - D5 - G4 - - -", "A4 - E4 - C#5 - - -", "D5 - - - - - - -"]
CATCH_C = ["Dm", "Dm", "Gm", "A", "Dm", "Bb", "Gm", "A", "Bb", "F", "Gm", "A", "Dm", "Gm", "A", "Dm"]
CATCH_B = ["D3 - - - - - - -", "D3 - - - A2 - - -", "G2 - - - - - - -", "A2 - - - - - E2 -",
           "D3 - - - - - - -", "Bb2 - - - F2 - - -", "G2 - - - - - - -", "A2 - - - A2 - G2 -",
           "Bb2 - - - - - - -", "F2 - - - C3 - - -", "G2 - - - - - - -", "A2 - - - E2 - A2 -",
           "D3 - - - - - - -", "G2 - - - D3 - - -", "A2 - - - E2 - - -", "D3 - - - - - A2 -"]


def catch():
    t = Tune("wingcase catch", 100)
    r = t.grow(16)
    t.chords(r, CATCH_C)
    n = t.line(0, r, CATCH, "pizz", 58)
    t.line(1, r, CATCH_B, "bass", 40, voice=False)
    pads(t, 2, r, CATCH_C, 18)
    t.echo(3, n, "pizz", late=3, part=0.3)
    return t


# ---- one pass each -------------------------------------------------------------------------------------------------------
def win():
    t = Tune("wingcase win", 126, pat=36)
    t.rows = 36
    t.harmony = [(0, "F"), (8, "Bb"), (16, "C"), (24, "F")]
    for ch, ins, v, s in ((0, "horn", 31, "A4 C5 F5 . D5 F5 Bb5 . G5 E5 C5 E5 F5 . . . . ."),
                          (3, "box", 30, "F5 A5 C6 . F5 Bb5 D6 . E6 C6 G5 C6 A6 . . . . .")):
        words = s.split()
        for i, w in enumerate(words):
            if w != ".":
                t.put(ch, i * 2, ins, midi(w), v)
                n = next((k for k in range(1, len(words) - i) if words[i + k] != "."), len(words) - i)
                t.lines.append((i * 2, n * 2, midi(w), ch, True))
    for r, b, c, v in ((0, "F2", "F", 28), (8, "Bb2", "Bb", 28), (16, "C3", "C", 28), (24, "F2", "F", 32)):
        t.put(1, r, "bass", midi(b), 44)
        strike(t, 2, r, c, v)
    t.vol(0, 30, 22); t.vol(0, 32, 14); t.vol(0, 34, 6); t.vol(0, 35, 0)
    return t


def lose():
    t = Tune("wingcase lose", 100, pat=20)
    t.rows = 20
    t.harmony = [(0, "Gm"), (8, "Dm")]
    for r, n, m, v in ((0, 4, "D5", 28), (4, 4, "Bb4", 26), (8, 3, "A4", 25), (11, 1, "G4", 20), (12, 8, "F4", 23)):
        t.put(0, r, "whistle", midi(m), v)
        t.lines.append((r, n, midi(m), 0, True))
    t.vol(0, 16, 15); t.vol(0, 18, 7); t.vol(0, 19, 0)
    t.put(1, 0, "bass", midi("G2"), 34)
    t.put(1, 8, "bass", midi("D2"), 34)
    strike(t, 2, 0, "Gm", 22)
    strike(t, 2, 8, "Dm", 22)
    t.put(3, 12, "box", midi("A4"), 16)
    t.put(3, 14, "box", midi("D4"), 13)
    return t


TUNES = {"day": day, "night": night, "room": room, "show": lambda: show(0), "bigshow": lambda: show(1), "catch": catch,
         "win": win, "lose": lose}


def main():
    outdir = sys.argv[1] if len(sys.argv) > 1 else "."
    os.makedirs(outdir, exist_ok=True)
    for name, make in TUNES.items():
        with open(os.path.join(outdir, name + ".mod"), "wb") as f:
            f.write(make().build())


if __name__ == "__main__":
    main()
