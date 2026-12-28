#!/usr/bin/env python3
"""Tapir Trail music: nineteen small 4-channel ProTracker MODs with the house kit (games/common/tools/house_music.py;
docs/art-direction.md "Audio"). Channel 0 the accompaniment, 1 the bass, 2 the drums, 3 the tune.

    make_music.py OUTDIR       -> OUTDIR/{meadow,orchard,burrow,ridge,boss,map,clear,river,grotto,forest,hollow,snow,icecave,roots,
                                  crown,boss2,drought,ending,chase}.mod

The first seven tunes are written bar by bar: "degree:rows" one after the other, 16 rows a bar, r = a rest; degree 0 is the root of the
key (not of the chord), 7 the root an octave higher, a minus goes below. No randomness: the same files every build.

  meadow   G major, a trotting tune: short steps, then a long look ahead
  orchard  D mixolydian in a sway of 12 rows a bar (three beats)
  burrow   E minor, plucks falling like drops, much air between them
  ridge    A major pentatonic turns over long basses, wide leaps: the wind
  boss     C minor, a rolling bass that never stops, the tune in short calls
  map      G major, the meadow's first call, slow, without drums
  clear    G major, four bars up to the open tree; then silence

The other twelve are written in note names and named chords (see "the twelve tunes" below), 50 to 77 seconds a loop:

  river    F major in a wide 6/8, rolling plucks; D flat and E flat in the middle, like a bend of the river
  grotto   D minor, three drops up and their echo; the bass goes down D B B flat A; long flute lines between
  forest   B minor with a bright E major in it, an ocarina that walks; a quiet part for the night
  hollow   G minor on a marimba, short and sly, with the raised fourth; low and high answer each other
  snow     C major on bells, quick and light; E flat in the second half
  icecave  F sharp minor, single bells and their echo over long low notes, no drums
  roots    F minor in 7/8, a low tune that winds in steps
  crown    B flat major, high and wide, up into D flat and back
  boss2    A minor against B flat, a bass in threes, one long rising line (bosses of worlds 2 to 4)
  drought  C sharp minor, heavy; the meadow's call turned to minor, a glimpse of major, then the fight again (the last boss)
  ending   G major, slow: the meadow's call comes home
  chase    E minor, fast below, a calm tune in long notes above (the wall of dust)

MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/tapirtrail/LICENSE. The tunes are original (8BCraft).
"""
import math
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "..", "common", "tools"))
import house_music as hm  # noqa: E402
from house_music import cell, note  # noqa: E402

LEAD, BASS, PLUCK, KICK, SNARE, HAT, PAD, FLUTE = 1, 2, 3, 4, 5, 6, 7, 8


def flute():
    """A round, breathy sine, an octave above the lead's sample (16-sample loop): the high tunes stay in range."""
    return [hm.s8(46 * math.sin(2 * math.pi * i / 16) + 7 * math.sin(4 * math.pi * i / 16 + 0.8)) for i in range(16)]


def samples():
    return [("lead", hm.square_lead(0.25), 24, 0, 32), ("bass", hm.bass(), 40, 0, 64), ("pluck", hm.drop(), 30, 0, 0),
            ("kick", hm.kick(), 38, 0, 0), ("snare", hm.snare(), 24, 0, 0), ("hat", hm.hat(), 14, 0, 0),
            ("pad", hm.pad(), 22, 0, 64), ("flute", flute(), 34, 0, 16)]


# acc / bass: rows within a bar -> steps of the chord; drums: row -> k s h
SONGS = {
    "meadow": dict(key=7, scale=hm.MAJOR, speed=6, bar=16, lead=LEAD, octave=1,
                   acc={2: 2, 6: 4, 10: 2, 14: 4}, bass={0: 0, 4: 4, 8: 0, 12: 4},
                   drums={0: "k", 4: "h", 6: "h", 8: "s", 12: "h", 14: "h"},
                   parts=[
                       ([0, 0, 3, 4], ["4:2 r:2 4:2 5:2 4:4 2:4", "0:2 r:2 1:2 2:2 4:8",
                                       "5:2 r:2 5:2 7:2 5:4 3:4", "4:4 1:4 2:2 1:6"]),
                       ([0, 5, 3, 4], ["4:2 r:2 4:2 5:2 4:4 2:4", "0:2 r:2 2:2 4:2 7:8",
                                       "8:2 7:2 5:4 3:2 5:2 7:4", "6:4 4:4 r:8"]),
                       ([5, 2, 3, 0], ["7:6 6:2 5:4 2:4", "4:6 5:2 6:8", "5:4 3:2 5:2 7:4 5:4", "4:10 r:6"]),
                       ([3, 1, 4, 0], ["5:2 5:2 r:2 3:2 5:4 7:4", "8:2 7:2 r:2 5:2 3:8",
                                       "4:2 6:2 8:4 6:4 4:4", "7:8 r:8"])],
                   order=[0, 1, 0, 2, 3]),
    "orchard": dict(key=2, scale=hm.MIXOLYDIAN, speed=6, bar=12, lead=FLUTE, octave=1,
                    acc={4: 2, 6: 4, 8: 2, 10: 4}, bass={0: 0, 8: 4},
                    drums={0: "k", 4: "h", 8: "h", 10: "h"},
                    parts=[
                        ([0, 6, 3, 0, 0], ["0:4 2:4 4:4", "6:8 5:4", "3:4 5:4 4:2 3:2", "2:12", "r:12"]),
                        ([0, 6, 3, 4, 4], ["4:4 2:4 4:4", "6:4 8:8", "7:4 5:4 3:4", "4:12", "1:4 r:8"]),
                        ([3, 3, 0, 6, 0], ["7:6 8:2 7:4", "5:8 3:4", "4:6 5:2 4:4", "1:8 -1:4", "0:12"])],
                    order=[0, 1, 0, 2]),
    "burrow": dict(key=4, scale=hm.MINOR, speed=7, bar=16, lead=PLUCK, octave=1,
                   acc={0: 0, 3: 4}, bass={0: 0, 10: 0}, pad=True,
                   drums={0: "k", 12: "h"},
                   parts=[
                       ([0, 0, 5, 4], ["r:4 7:2 r:2 4:2 r:2 2:4", "r:8 3:2 r:2 2:4", "r:4 7:2 r:2 5:2 r:2 2:4", "1:4 r:12"]),
                       ([0, 3, 5, 4], ["r:4 4:2 r:2 7:2 r:2 9:4", "r:4 8:2 r:2 7:2 r:2 5:4", "r:8 4:2 r:2 2:4", "4:4 r:12"]),
                       ([3, 0, 1, 4], ["5:4 r:2 7:2 5:4 r:4", "4:4 r:2 2:2 0:4 r:4", "3:4 r:2 5:2 3:4 r:4", "1:2 r:2 -1:4 r:8"])],
                   order=[0, 1, 0, 2]),
    "ridge": dict(key=9, scale=hm.MAJOR, speed=5, bar=16, lead=FLUTE, octave=0,
                  acc={0: 7, 2: 4, 4: 2, 6: 4, 8: 7, 10: 4, 12: 2, 14: 4}, bass={0: 0, 14: 4},
                  drums={0: "k", 6: "h", 8: "s", 10: "h", 14: "k"},
                  parts=[
                      ([0, 0, 3, 3], ["0:6 4:10", "8:4 7:4 4:8", "5:6 9:10", "8:4 7:4 5:8"]),
                      ([5, 5, 4, 4], ["4:6 7:10", "9:4 8:4 7:8", "6:6 8:10", "11:8 r:8"]),
                      ([3, 4, 0, 5], ["9:4 9:2 8:2 7:8", "8:4 8:2 7:2 6:8", "7:4 4:4 2:4 4:4", "0:8 2:8"]),
                      ([3, 4, 0, 0], ["5:4 7:4 9:8", "8:4 6:4 11:8", "7:16", "r:16"])],
                  order=[0, 1, 0, 2, 3]),
    "boss": dict(key=0, scale=hm.MINOR, speed=5, bar=16, lead=LEAD, octave=1,
                 acc={2: 4, 6: 2, 10: 4, 14: 2}, bass={0: 0, 2: 0, 4: 7, 6: 0, 8: 0, 10: 0, 12: 7, 14: 4},
                 drums={0: "k", 2: "h", 4: "s", 6: "h", 8: "k", 10: "k", 12: "s", 14: "h"},
                 parts=[
                     ([0, 0, 5, 6], ["7:2 r:2 7:2 r:2 8:2 9:2 r:4", "7:2 r:2 4:2 r:10", "7:2 r:2 7:2 r:2 5:2 7:2 r:4", "8:6 6:4 r:6"]),
                     ([0, 0, 3, 4], ["9:2 r:2 9:2 r:2 8:2 7:2 r:4", "4:2 r:2 7:2 r:10", "10:4 9:4 7:4 5:4", "8:8 r:8"]),
                     ([5, 6, 0, 0], ["2:4 5:4 7:8", "3:4 6:4 8:8", "9:2 8:2 7:2 4:2 9:2 8:2 7:2 4:2", "7:8 r:8"])],
                 order=[0, 1, 0, 2]),
    "map": dict(key=7, scale=hm.MAJOR, speed=8, bar=16, lead=FLUTE, octave=0,
                acc={0: 0, 4: 2, 8: 4, 12: 2}, bass={0: 0}, pad=True, drums={},
                parts=[
                    ([0, 0, 3, 4], ["4:4 4:2 5:2 4:4 2:4", "0:4 1:2 2:2 4:8", "5:4 3:4 5:8", "4:12 r:4"]),
                    ([5, 3, 4, 0], ["7:4 5:4 4:8", "3:4 5:4 7:8", "6:4 4:4 1:8", "0:12 r:4"])],
                order=[0, 1]),
    "clear": dict(key=7, scale=hm.MAJOR, speed=5, bar=16, lead=LEAD, octave=0,
                  acc={0: 2, 4: 4, 8: 2, 12: 4}, bass={0: 0, 8: 4}, drums={0: "k", 8: "s"}, stop=3,
                  parts=[
                      ([3, 4, 0, 0], ["3:2 5:2 7:4 5:2 7:2 10:4", "8:2 6:2 8:4 11:8", "14:16", "r:16"])],
                  order=[0]),
}


def tune(bars, bar):
    """-> {row: degree or None}"""
    out = {}
    for b, text in enumerate(bars):
        r = 0
        for tok in text.split():
            d, n = tok.split(":")
            out[b * bar + r] = None if d == "r" else int(d)
            r += int(n)
        assert r == bar, (text, r, bar)
    return out


def build(name):
    s = SONGS[name]
    bar = s["bar"]
    pats = []
    for chords, bars in s["parts"]:
        t = tune(bars, bar)
        rows = []
        for r in range(64):
            b, k = divmod(r, bar)
            c = [cell(), cell(), cell(), cell()]
            quiet = b >= len(chords) or ("stop" in s and b >= s["stop"] - 1 and k)
            if not quiet:
                ch = chords[b]
                if k in s["acc"]:
                    c[0] = cell(PLUCK, note(hm.deg(ch + s["acc"][k], 1, s["key"], s["scale"])), 0xC, 20 if k % 4 else 26)
                if k in s["bass"]:
                    d = hm.deg((ch if ch < 5 else ch - 7) + s["bass"][k], 0, s["key"], s["scale"])
                    c[1] = cell(BASS, note(d + 12 if d < 0 else d), 0xC, 38)
                elif k == bar - 1:
                    c[1] = cell(0, 0, 0xC, 0)
                if k in s["drums"]:
                    c[2] = {"k": cell(KICK, note(24), 0xC, 38), "s": cell(SNARE, note(24), 0xC, 26),
                            "h": cell(HAT, note(30), 0xC, 16)}[s["drums"][k]]
                elif s.get("pad") and k == 2:
                    c[2] = cell(PAD, note(hm.deg(ch + 2, 1, s["key"], s["scale"])), 0xC, 14)
            elif "stop" in s and b >= s["stop"] and k == 0:
                c[0] = c[1] = cell(0, 0, 0xC, 0)
            if r in t:
                d = t[r]
                vol = 30 if s["lead"] == FLUTE else 28 if s["lead"] == LEAD else 38
                c[3] = cell(0, 0, 0xC, 0) if d is None else cell(s["lead"], note(hm.deg(d, s["octave"], s["key"], s["scale"])), 0xC, vol)
            if bar * len(chords) < 64 and r == bar * len(chords) - 1:
                c[2] = cell(0, 0, 0xD, 0)                               # a short pattern: on to the next one
            rows.append(b"".join(c))
        pats.append(b"".join(rows))
    # the speed: on the accompaniment's channel of the first row would cost a note, so the tune's channel 4 cell keeps
    # its note and takes the speed as its effect (house_music does that)
    return hm.build_mod("tapirtrail " + name, samples(), pats, s["order"], speed=s["speed"])


# ---- the twelve tunes of worlds 2 to 5 and the end ---------------------------------------------------------------------------
# Written in note names as they sound (c4 = the middle c, "bb" = b flat): "note:rows", bars between "|". The chords by name, one a bar
# or two with "~" (the second from the middle of the bar), "/" names another bass note. The other voices are patterns, one
# character a row, bars between "|" (used in turn):
#   acc    0..5 = the chord's notes upwards from acc_at (so the hands move little from chord to chord), a = the whole chord as
#          a fast arpeggio, - = off
#   bass   r root, 5 the chord's note nearest to a fifth above, 8 the octave, a = half a tone below the next root, - = off
#   drums  k kick, s snare, g soft snare, h hat, w wood, b boom (deep), t T toms (the boom, higher)
# The drums' channel also carries a second voice (two=...) or the tune's echo (echo=rows later) wherever it is free.
def wave(n, parts, amp, cycles=1):
    """A loop of n samples: parts = {multiple: share}, scaled to the peak amp."""
    w = [sum(a * math.sin(2 * math.pi * cycles * m * i / n) for m, a in parts.items()) for i in range(n)]
    top = max(abs(v) for v in w)
    return [hm.s8(v * amp / top) for v in w]


def struck(n, parts):
    """A struck bar or bell, 16 samples a cycle: parts = {multiple: (share, samples to fade to a third)}."""
    w = [sum(a * math.sin(2 * math.pi * m * i / 16) * math.exp(-i / t) for m, (a, t) in parts.items()) for i in range(n)]
    top = max(abs(v) for v in w)
    return [hm.s8(v * 100 / top) for v in w]


def bell():
    """The strike, then a loop of 64 (four cycles, the second partial at 11/4: a bell's, and still a clean loop)."""
    ring = [70 * math.sin(2 * math.pi * i / 16) + 12 * math.sin(2 * math.pi * 11 * i / 64) for i in range(1088)]
    hit = [(30 * math.sin(2 * math.pi * 11 * i / 64) + 26 * math.sin(2 * math.pi * 22 * i / 64)) * math.exp(-i / 200.0)
           * min(1, (1024 - i) / 200.0) if i < 1024 else 0 for i in range(1088)]
    return [hm.s8((a + b) * 0.9) for a, b in zip(ring, hit)]


def boom():
    """A deep drum: falls to 1/90 of the rate; higher notes of it are toms."""
    out, ph = [], 0.0
    for i in range(1300):
        ph += 1.0 / 90 * (1 + 2.5 * math.exp(-i / 110.0))
        out.append(hm.s8(115 * math.sin(2 * math.pi * ph) * math.exp(-i / 420.0)))
    return out


# name -> (data, volume, loop start, loop length, the sound of ProTracker's C-1 as a MIDI note, kind)
# kinds: hold = a held tone (vibrato, breath between notes), ring = fades by itself in the pattern, hit = a one-shot
INSTR = {
    "pulse": (lambda: hm.square_lead(0.25), 28, 0, 32, 48, "hold"),
    "reed": (lambda: wave(32, {1: 1, 2: 0.45, 3: 0.22, 4: 0.1}, 62), 34, 0, 32, 48, "hold"),
    "ocarina": (lambda: wave(32, {1: 1, 3: 0.2, 5: 0.06}, 56), 36, 0, 32, 48, "hold"),
    "flute": (flute, 34, 0, 16, 60, "hold"),
    "chip": (lambda: wave(16, {1: 1, 3: 0.33, 5: 0.15}, 44), 14, 0, 16, 60, "hold"),
    "pad": (hm.pad, 22, 0, 64, 36, "hold"),
    "bass": (hm.bass, 40, 0, 64, 36, "hold"),
    "bell": (bell, 38, 1024, 64, 60, "ring"),
    "marimba": (lambda: struck(1400, {1: (1, 330.0), 4: (0.35, 90.0)}), 40, 0, 0, 60, "hit"),
    "drop": (hm.drop, 34, 0, 0, 60, "hit"),
    "kick": (hm.kick, 38, 0, 0, 0, "hit"),
    "boom": (boom, 48, 0, 0, 0, "hit"),
    "snare": (hm.snare, 26, 0, 0, 0, "hit"),
    "hat": (hm.hat, 14, 0, 0, 0, "hit"),
    "wood": (lambda: struck(700, {1: (1, 130.0), 2.7: (0.6, 80.0)}), 40, 0, 0, 0, "hit"),
}
# drum -> (instrument, ProTracker note, volume)
DRUMS = {"k": ("kick", 24, 34), "s": ("snare", 24, 26), "g": ("snare", 27, 11), "h": ("hat", 30, 14), "w": ("wood", 22, 36),
         "b": ("boom", 12, 50), "t": ("boom", 18, 42), "T": ("boom", 23, 38)}
SAMPLE_ROOM = 6076                                                  # samples: what each of the first seven tunes takes
QUALITY = {"": (0, 4, 7), "m": (0, 3, 7), "7": (0, 4, 7, 10), "m7": (0, 3, 7, 10), "maj7": (0, 4, 7, 11), "dim": (0, 3, 6),
           "m7b5": (0, 3, 6, 10), "dim7": (0, 3, 6, 9), "m6": (0, 3, 7, 9)}
STEPS = {"c": 0, "d": 2, "e": 4, "f": 5, "g": 7, "a": 9, "b": 11}


def pitch(s):
    """"c#5" -> 73"""
    return STEPS[s[0]] + s.count("#") - s[1:].count("b") + 12 * int(s[-1]) + 12


def chord(s, up=0):
    """"Dm7/F" -> (the notes 0..11 from the root up, the bass note 0..11)"""
    s, _, low = s.partition("/")
    n = 2 if s[1:2] in ("#", "b") else 1
    root = pitch(s[:n].lower() + "0")
    return [(root + up + q) % 12 for q in QUALITY[s[n:]]], ((pitch(low.lower() + "0") if low else root) + up) % 12


def at_least(pc, low):
    return low + (pc - low) % 12


def notes(text, bar, up=0):
    """-> [(row, MIDI note or None, rows)]"""
    out, r = [], 0
    for b, t in enumerate(text.split("|")):
        for tok in t.split():
            p, n = tok.split(":")
            out.append((r, None if p == "r" else pitch(p) + up, int(n)))
            r += int(n)
        assert r == (b + 1) * bar, (t, r, (b + 1) * bar)
    return out


class Tune:
    def __init__(self, name):
        self.s = SONGS[name]
        self.name = name
        self.kit = self.s["kit"].split()
        self.gain = self.s.get("gain", 1.0)

    def vol(self, v):
        return max(1, min(64, int(round(v * self.gain))))

    def hit(self, ins, midi, v):
        base = INSTR[ins][4]
        n = midi - base
        assert 0 <= n < 36, (self.name, ins, midi)
        return cell(self.kit.index(ins) + 1, note(n), 0xC, self.vol(v))

    def line(self, seq, ins, v, rows, late=0):
        """A voice -> its cells (None = nothing). late: as an echo, so many rows later."""
        out, kind = [None] * rows, INSTR[ins][5]
        for i, (r, p, n) in enumerate(seq):
            r += late
            if r >= rows:
                break
            if p is None:
                out[r] = None if kind == "ring" and not late else cell(0, 0, 0xC, 0)
                if kind == "ring" and not late:                       # a bell rings on through the rest
                    for k in range(r, min(rows, r + n)):
                        out[k] = cell(0, 0, 0xA, 0x01)
                continue
            out[r] = self.hit(ins, p, v * (1 if r % 4 == 0 or late else 0.93))
            if kind == "ring":
                for k in range(r + 1, min(rows, r + n)):
                    out[k] = cell(0, 0, 0xA, 0x01)
            elif kind == "hold":
                if n >= 6 and not late:
                    for k in range(r + 3, min(rows, r + n - 1)):
                        out[k] = cell(0, 0, 0x4, 0x52)
                if n >= 3 and r + n - 1 < rows:                       # a breath before the next note
                    again = i + 1 < len(seq) and seq[i + 1][1] == p
                    out[r + n - 1] = cell(0, 0, 0xC, self.vol(v * (0.25 if again else 0.55)))
        return out

    def pattern(self, part):
        g = dict(self.s)
        g.update(part)
        bar, up, dyn = g["bar"], g.get("up", 0), g.get("dyn", 1.0)
        chords = [[chord(c, up) for c in b.split("~")] for b in g["ch"].split()]
        rows, half = bar * len(chords), 6 if bar == 14 else bar // 2
        assert rows <= 64
        at = lambda r: chords[r // bar][0 if r % bar < half else -1]  # noqa: E731
        pick = lambda key, r: g[key].split("|")[r // bar % len(g[key].split("|"))][r % bar]  # noqa: E731
        ch = [[None] * rows for _ in range(4)]

        melody = notes(g["tune"], bar, up)
        assert sum(n for _, _, n in melody) == rows, (self.name, g["tune"])
        lead = g["lead"]
        ch[3] = self.line(melody, lead, INSTR[lead][1] * g.get("lead_vol", 1.0) * dyn, rows)

        ins, low = g["acc_ins"], pitch(g["acc_at"]) + up
        run = 0
        for r in range(rows):
            k = pick("acc", r)
            tones = sorted(at_least(pc, low) for pc in at(r)[0])
            run -= 1
            if k.isdigit():
                p = tones[int(k) % len(tones)] + 12 * (int(k) // len(tones))
                ch[0][r] = self.hit(ins, p, INSTR[ins][1] * g.get("acc_vol", 0.7) * dyn * (1 if r % 4 == 0 else 0.8))
                run = 0
            elif k == "a":
                fast = (tones[1] - tones[0]) << 4 | (tones[2] - tones[0])
                ch[0][r] = cell(self.kit.index(ins) + 1, note(tones[0] - INSTR[ins][4]), 0, fast)
                run = 2
            elif run == 1:
                ch[0][r] = cell(0, 0, 0, fast)
            elif k == "-" or run == 0 and INSTR[ins][5] == "hold" and "a" in g["acc"]:
                ch[0][r] = cell(0, 0, 0xC, 0)
            elif INSTR[ins][5] == "ring":
                ch[0][r] = cell(0, 0, 0xA, 0x01)

        low = pitch(g.get("bass_at", "e2"))
        for r in range(rows):
            k = pick("bass", r)
            root = at_least(at(r)[1], low)
            nxt = at_least(chords[(r // bar + 1) % len(chords)][0][1] if r % bar >= half or len(chords[r // bar]) == 1
                           else at(r // bar * bar + half)[1], low)
            p = {"r": root, "8": root + 12, "a": nxt - 1,
                 "5": min((root + d for d in range(3, 11) if (root + d) % 12 in at(r)[0]), key=lambda x: abs(x - root - 7))}
            if k in p:
                ch[1][r] = self.hit("bass", p[k], 38 * g.get("bass_vol", 1.0) * dyn * (1 if k == "r" else 0.9))
            elif k == "-":
                ch[1][r] = cell(0, 0, 0xC, 0)

        if g.get("two"):
            ins2 = g.get("two_ins", lead)
            ch[2] = self.line(notes(g["two"], bar, up), ins2, INSTR[ins2][1] * g.get("two_vol", 0.5) * dyn, rows)
        elif g.get("echo"):
            ch[2] = self.line(melody, lead, INSTR[lead][1] * g.get("echo_vol", 0.38) * dyn, rows, late=g["echo"])
        busy = False                                                  # a drum has taken the channel from the second voice
        for r in range(rows):
            k = pick("drums", r) if g["drums"] else "."
            if "fill" in g and r >= rows - len(g["fill"]):
                k = g["fill"][r - rows + len(g["fill"])]
            if k in DRUMS:
                ins, n, v = DRUMS[k]
                ch[2][r] = cell(self.kit.index(ins) + 1, note(n), 0xC, self.vol(v * g.get("drum_vol", 1.0) * dyn))
                busy = True
            elif ch[2][r] is not None:
                if ch[2][r][0] & 0xF0 or ch[2][r][2] & 0xF0:
                    busy = False
                elif busy:                                            # what belongs to the lost note must not touch the drum
                    ch[2][r] = None

        for c in ch:                                                  # nothing hangs over from the part before
            if c[0] is None:
                c[0] = cell(0, 0, 0xC, 0)
        if rows < 64:                                                 # a short pattern: on to the next one
            c = next(c for c in (ch[2], ch[0], ch[1], ch[3]) if c[-1] is None or c[-1][2] & 0x0F != 0xF)
            c[-1] = cell(0, 0, 0xD, 0) if c[-1] is None else c[-1][:2] + bytes([c[-1][2] & 0xF0 | 0xD, 0])
        return b"".join((c[r] if r < rows else None) or cell() for r in range(64) for c in ch)

    def build(self):
        kit = [(n, INSTR[n][0](), self.vol(INSTR[n][1]), INSTR[n][2], INSTR[n][3]) for n in self.kit]
        assert sum(len(k[1]) + len(k[1]) % 2 for k in kit) <= SAMPLE_ROOM, self.name
        names = []
        for n in self.s["order"].split():
            names += [n] if n not in names else []
        pats = [self.pattern(self.s["parts"][n]) for n in names]
        return hm.build_mod("tapirtrail " + self.name, kit, pats, [names.index(n) for n in self.s["order"].split()],
                            speed=self.s["speed"])


SONGS.update({
    "river": dict(
        speed=6, bar=12, kit="reed drop bass kick hat pad", lead="reed", acc_ins="drop", acc_at="f4",
        acc="..1.2.3.2.1.", bass="r.....5.....", drums="k...h...h.h.", order="A A2 B B2 A A2 C A3 A4",
        parts={
            "A": dict(ch="F Bb Gm7 C", tune="a4:6 c5:4 d5:2|f5:10 d5:2|d5:4 bb4:2 g4:4 bb4:2|c5:8 r:4"),
            "A2": dict(ch="F Bb~Gm C7 F", tune="a4:6 c5:4 d5:2|f5:6 g5:4 a5:2|g5:4 e5:2 c5:4 e5:2|f5:8 r:4"),
            "B": dict(ch="Dm Am Bb F/A", acc="0.2.1.3.1.2.", bass="r.....r...5.",
                      tune="a5:6 f5:4 d5:2|e5:6 c5:6|d5:4 f5:2 bb5:6|a5:8 r:4"),
            "B2": dict(ch="Gm F/A Gm7 C7", acc="0.2.1.3.1.2.", bass="r.....r...5.",
                       tune="g5:4 a5:2 bb5:4 g5:2|a5:6 f5:6|d5:4 f5:2 g5:4 f5:2|e5:6 c5:4 r:2"),
            "C": dict(ch="Db Eb Bb/D C", acc="0123210123.1", bass="r.....r.....", drums="", dyn=0.94, two_ins="pad", two_vol=1.0,
                      two="f4:12|g4:12|f4:12|e4:12", tune="ab4:4 db5:2 f5:4 ab5:2|g5:6 eb5:6|f5:4 d5:2 bb4:4 d5:2|c5:4 d5:2 e5:4 g5:2"),
            "A3": dict(ch="F~C/E Bb Gm7 C7", acc="0.123.2.1.2.", tune="a5:6 g5:4 f5:2|d5:4 f5:2 bb5:6|bb5:4 a5:2 g5:4 d5:2|e5:4 g5:2 bb5:4 g5:2"),
            "A4": dict(ch="F/A Bb C7 F", acc="0.123.2.1.2.", tune="a5:6 f5:4 c5:2|d5:4 g5:2 f5:4 d5:2|e5:4 d5:2 c5:4 g4:2|f4:8 r:4"),
        }),
    "grotto": dict(
        speed=7, bar=16, kit="drop flute pad bass hat", lead="drop", acc_ins="pad", acc_at="d3", acc="0.......1.......", acc_vol=0.85,
        bass="r.........5.....", drums="", echo=3, echo_vol=0.45, order="A A2 B B2 C C2",
        parts={
            "A": dict(ch="Dm G/B Bb A", tune="d5:3 a5:3 f5:2 r:8|g5:3 d6:3 b5:2 r:8|bb5:3 f5:3 d5:2 r:4 f5:4|e5:6 r:10"),
            "A2": dict(ch="Dm G/B Gm~A7 Dm", tune="d5:3 a5:3 f5:2 r:8|g5:3 d6:3 b5:2 r:4 d6:4|bb5:3 g5:3 d5:2 e5:3 g5:3 c#5:2|d5:6 r:10"),
            "B": dict(ch="F C/E Bb A", lead="flute", acc="0...1...2...1...", drums="....h.......h.h.",
                      tune="c6:8 a5:4 g5:4|g5:8 e5:4 c5:4|d5:6 f5:6 bb5:4|a5:12 r:4"),
            "B2": dict(ch="F C/E Gm A7", lead="flute", acc="0...1...2...1...", drums="....h.......h.h.",
                       tune="c6:6 d6:2 c6:4 a5:4|g5:6 e5:6 g5:4|bb5:4 a5:2 g5:2 d5:8|e5:4 c#5:4 a4:8"),
            "C": dict(ch="Dm G/B Bb A", bass="r.....r...5.....",
                      tune="d6:3 a5:3 d5:2 r:2 f5:3 a5:3|b5:3 g5:3 d5:2 r:8|bb5:3 f5:3 d5:2 r:2 d5:3 f5:3|c#6:3 a5:3 e5:2 r:8"),
            "C2": dict(ch="Dm G/B Gm~A7 Dm", bass="r.....r...5.....",
                       tune="d5:3 a5:3 f5:2 r:2 a5:3 d6:3|b5:3 d6:3 g5:2 r:8|bb5:3 g5:3 d5:2 a5:3 g5:3 c#5:2|d5:8 r:8"),
        }),
    "forest": dict(
        speed=6, bar=16, lead_vol=0.85, kit="ocarina drop bass wood hat pad", lead="ocarina", acc_ins="drop", acc_at="f#4",
        acc="..1...2...1.3.2.", bass="r.....5.r...5...", drums="h...w.h.h..w..h.", order="A A2 B B2 C A A3",
        parts={
            "A": dict(ch="Bm E Bm F#7", tune="f#4:4 b4:2 c#5:2 d5:6 r:2|e5:2 d5:2 b4:4 g#4:8|f#4:4 b4:2 c#5:2 d5:4 f#5:4|e5:4 c#5:4 a#4:6 r:2"),
            "A2": dict(ch="Bm E G~F#7 Bm", tune="f#4:4 b4:2 c#5:2 d5:6 r:2|e5:2 f#5:2 g#5:4 b5:8|g5:4 d5:4 c#5:4 a#4:4|b4:10 r:6"),
            "B": dict(ch="D A/C# C G~F#7", acc="0.1.2.1.0.1.3.1.",
                      tune="a4:2 d5:2 f#5:4 a5:6 r:2|e5:2 a5:2 e5:4 c#5:8|c5:2 e5:2 g5:4 e5:8|d5:4 b4:4 c#5:4 a#4:2 r:2"),
            "B2": dict(ch="D A/C# Em7 F#7", acc="0.1.2.1.0.1.3.1.",
                       tune="a4:2 d5:2 f#5:4 a5:6 r:2|a5:2 e5:2 c#5:4 e5:8|g5:4 e5:4 d5:4 b4:4|c#5:4 e5:4 a#4:6 r:2"),
            "C": dict(ch="Bm~F#/A# G#m7b5 G F#7", acc="....2.......3...", bass="r.......r.......", drums="", dyn=0.9, two_ins="pad", two_vol=1.0,
                      two="r:4 f#4:12|r:4 d4:12|r:4 d4:12|r:4 c#4:8 e4:4",
                      tune="d5:8 c#5:4 b4:4|g#4:8 b4:8|b4:4 d5:4 g5:6 f#5:2|e5:6 c#5:2 a#4:4 f#4:4"),
            "A3": dict(ch="Bm E G~F#7 Bm", acc="0.1.2.1.0.1.3.1.",
                       tune="f#5:4 b5:2 a5:2 f#5:6 r:2|e5:2 g#5:2 b5:4 g#5:8|g5:2 f#5:2 d5:4 e5:4 c#5:4|b4:10 r:6"),
        }),
    "hollow": dict(
        speed=6, bar=16, gain=1.2, kit="marimba bass wood hat drop", lead="marimba", acc_ins="drop", acc_at="g4", acc_vol=0.55,
        acc="....1.......2...", bass="r.-.5.-.r.-.5.a-", drums="h...w...h.w.w..h", order="A A2 B B2 A A2 C C2",
        parts={
            "A": dict(ch="Gm Gm7 Cm D7", tune="g4:2 r:2 bb4:2 d5:2 r:2 c#5:2 d5:4|f5:2 d5:2 r:2 bb4:2 g4:4 r:4|"
                      "c5:2 r:2 eb5:2 g5:2 r:2 f#5:2 g5:4|a5:2 f#5:2 r:2 c5:2 d5:4 r:4"),
            "A2": dict(ch="Gm Gm7 Eb~D7 Gm", tune="g4:2 r:2 bb4:2 d5:2 r:2 c#5:2 d5:4|f5:2 d5:2 r:2 f5:2 g5:4 r:4|"
                       "bb5:2 g5:2 r:2 eb5:2 d5:2 f#5:2 r:2 a4:2|g4:2 r:6 d5:2 r:2 g5:2 r:2"),
            "B": dict(ch="Cm F7 Bb Eb~D7", acc="..1...2...1...3.", bass="r...5...8...5.a.",
                      tune="eb5:3 d5:3 c5:2 g4:4 r:4|a4:3 c5:3 eb5:2 f5:4 r:4|d5:3 f5:3 a5:2 bb5:4 r:4|g5:3 eb5:3 bb4:2 a4:4 f#4:4"),
            "B2": dict(ch="Cm F7 Eb D7", acc="..1...2...1...3.", bass="r...5...8...5.a.",
                       tune="eb5:3 d5:3 c5:2 g5:4 r:4|a5:3 g5:3 f5:2 eb5:4 r:4|bb5:2 r:2 g5:2 r:2 eb5:2 r:2 bb4:2 r:2|a4:2 c5:2 f#5:2 a5:2 r:2 eb5:2 d5:4"),
            "C": dict(ch="Gm Am7b5 D7 Gm", acc="....0.1.....0.1.", bass="r-r-....r-r-..a-", drums="..h...w...h...w.",
                      tune="d5:2 g5:2 r:4 d5:2 bb5:2 r:4|a5:2 eb5:2 r:4 c5:2 eb5:2 r:4|f#5:2 c5:2 r:4 a4:2 c5:2 r:4|bb4:2 a4:2 g4:4 r:8"),
            "C2": dict(ch="Eb Cm A7 D7", acc="....0.1.....0.1.", bass="r-r-....r-r-..a-", drums="..h...w...h...w.", fill="w.w.wwww",
                       tune="g5:2 bb5:2 r:4 g5:2 eb5:2 r:4|eb5:2 g5:2 r:4 c5:2 eb5:2 r:4|c#5:2 e5:2 g5:2 a5:2 r:2 g5:2 e5:4|f#5:4 r:4 d5:2 eb5:2 e5:2 f#5:2"),
        }),
    "snow": dict(
        speed=6, bar=16, lead_vol=0.75, kit="bell drop bass kick hat", lead="bell", acc_ins="drop", acc_at="g4", acc_vol=0.55,
        acc="..1...2...1...2.", bass="r...5...r...5...", drums="h.h.h.hhh.h.h.h.", order="A A2 B B2 C A3 A2",
        parts={
            "A": dict(ch="C F Dm7 G", tune="g5:2 e5:2 g5:2 c6:2 r:2 b5:2 g5:4|a5:2 f5:2 a5:2 c6:2 r:2 a5:2 f5:4|f5:2 e5:2 d5:4 a5:4 f5:4|g5:6 a5:2 b5:4 r:4"),
            "A2": dict(ch="C F Dm7~G7 C", tune="g5:2 e5:2 g5:2 c6:2 r:2 b5:2 g5:4|a5:2 f5:2 a5:2 c6:2 r:2 d6:2 c6:4|a5:4 f5:2 d5:2 b5:4 g5:2 f5:2|e5:2 g5:2 c6:4 r:8"),
            "B": dict(ch="Am Em F C/E", acc="0.1.2.1.0.1.2.1.", drums="k.h.h.h.k.h.h.hh",
                      tune="e6:4 c6:2 a5:2 e5:4 a5:4|b5:4 g5:2 e5:2 b5:8|c6:4 a5:2 f5:2 c6:4 d6:4|e6:6 d6:2 c6:4 r:4"),
            "B2": dict(ch="Dm C/E F~Fm G7", acc="0.1.2.1.0.1.2.1.", drums="k.h.h.h.k.h.h.hh",
                       tune="f5:2 a5:2 d6:4 f6:4 d6:4|e6:2 c6:2 g5:4 c6:8|c6:2 a5:2 f5:4 ab5:4 c6:4|b5:4 d6:2 f6:2 d6:4 r:4"),
            "C": dict(ch="Eb Ab Fm7 G7", bass="r.......5.......", drums="....h.......h...", acc="0...1...2...1...",
                      tune="g5:2 eb5:2 g5:2 bb5:2 r:2 g5:2 eb5:4|c6:2 ab5:2 c6:2 eb6:2 r:2 c6:2 ab5:4|ab5:4 c6:4 eb6:4 c6:4|d6:4 b5:4 g5:4 r:4"),
            "A3": dict(ch="C F Dm7 G", acc="0.123.210.123.21", drums="k.h.h.hhk.h.h.h.",
                       tune="g5:2 e5:2 g5:2 c6:2 r:2 d6:2 e6:4|f6:2 c6:2 a5:2 c6:2 r:2 a5:2 f5:4|f5:2 a5:2 d6:4 c6:4 a5:4|g5:6 a5:2 b5:4 r:4"),
        }),
    "icecave": dict(
        speed=7, bar=16, lead_vol=0.9, kit="bell flute pad bass", lead="bell", acc_ins="pad", acc_at="c#3", acc="0.....1.....2...", acc_vol=0.8,
        bass="r...............", drums="", echo=5, echo_vol=0.4, order="A A2 B B2 C C2",
        parts={
            "A": dict(ch="F#m Dmaj7 Bm C#", tune="c#6:6 a5:2 f#5:8|a5:6 f#5:2 c#6:8|b5:6 d6:2 f#6:8|g#5:6 f5:2 c#5:8"),
            "A2": dict(ch="F#m Dmaj7 G~C# F#m", tune="c#6:6 a5:2 f#5:8|a5:6 c#6:2 f#6:8|d6:4 b5:4 c#6:4 g#5:4|f#5:12 r:4"),
            "B": dict(ch="A E/G# Bm C#", lead="flute", tune="e6:8 c#6:4 a5:4|b5:8 g#5:8|d6:4 c#6:4 b5:4 f#5:4|g#5:12 r:4"),
            "B2": dict(ch="A B/D# Dmaj7 C#", lead="flute", tune="e6:8 c#6:4 e6:4|f#6:8 d#6:8|c#6:4 d6:4 a5:4 f#5:4|f5:4 g#5:4 c#6:4 r:4"),
            "C": dict(ch="F#m Dmaj7 Bm C#", tune="r:4 f#6:2 c#6:10|r:4 a6:2 f#6:10|r:4 f#6:2 d6:6 b5:4|g#5:8 c#6:8"),
            "C2": dict(ch="F#m G Dmaj7~C# F#m", tune="r:4 f#6:2 a6:6 c#6:4|r:4 d6:2 g6:6 b5:4|a5:4 d6:4 g#5:4 f5:4|f#5:12 r:4"),
        }),
    "roots": dict(
        speed=7, bar=14, kit="reed drop bass boom hat", lead="reed", acc_ins="drop", acc_at="c4", acc_vol=0.55, bass_at="c2",
        acc="....1.....2...", bass="r...r.5...r...", drums="b.....h...h...", order="A A2 B B2 C A A3",
        parts={
            "A": dict(ch="Fm Db Bbm C", tune="c4:4 db4:2 c4:4 ab3:4|f4:4 eb4:2 db4:4 ab3:4|bb3:4 c4:2 db4:4 f4:4|e4:6 c4:4 r:4"),
            "A2": dict(ch="Fm Db Gb C", tune="c4:4 db4:2 c4:4 ab3:4|f4:4 eb4:2 db4:4 f4:4|gb4:4 f4:2 db4:4 bb3:4|c4:6 e4:4 g4:4"),
            "B": dict(ch="Fm Eb Db C", acc="0...1.2...3...", drums="b...h.b...h.h.",
                      tune="ab4:4 g4:2 f4:4 c4:4|g4:4 f4:2 eb4:4 bb3:4|f4:4 eb4:2 db4:4 ab4:4|g4:6 e4:4 c4:4"),
            "B2": dict(ch="Bbm Fm/Ab Gm7b5 C7", acc="0...1.2...3...", drums="b...h.b...h.h.",
                       tune="bb4:4 ab4:2 f4:4 db4:4|c5:4 bb4:2 ab4:4 f4:4|bb4:4 ab4:2 g4:4 db4:4|e4:4 f4:2 g4:4 bb4:4"),
            "C": dict(ch="Fm Gb Fm/C C", acc="0.....1...2...", bass="r.............", drums="b.........b...", dyn=0.94,
                      tune="f3:4 g3:2 ab3:4 c4:4|bb3:4 ab3:2 gb3:4 db4:4|c4:4 ab3:2 f3:4 ab3:4|g3:6 e3:4 r:4"),
            "A3": dict(ch="Fm Db C7 Fm", fill="b.t.T.", tune="c4:4 db4:2 c4:4 f4:4|ab4:4 f4:2 db4:4 f4:4|e4:4 db4:2 c4:4 g3:4|f3:10 r:4"),
        }),
    "crown": dict(
        speed=5, bar=16, kit="flute drop bass kick snare hat pad", lead="flute", acc_ins="drop", acc_at="f4", acc_vol=0.6,
        acc="0.1.2.3.2.1.2.1.", bass="r.....r.5...r...", drums="k...h.k.s...h.h.", order="A A2 B B2 C C2 A3 A2",
        parts={
            "A": dict(ch="Bb Eb F Bb/D", tune="f5:6 bb5:2 d6:8|eb6:4 d6:2 bb5:2 g5:8|a5:6 c6:2 f6:8|d6:4 c6:2 bb5:2 f5:6 r:2"),
            "A2": dict(ch="Bb Gm Cm7~F Bb", tune="f5:6 bb5:2 d6:8|d6:4 eb6:2 d6:2 bb5:8|eb6:4 c6:2 g5:2 a5:4 c6:4|bb5:10 r:6"),
            "B": dict(ch="Gm Dm Eb F", bass="r...5...8...5...",
                      tune="g5:4 bb5:4 d6:6 r:2|f6:4 d6:2 a5:2 d6:8|g6:6 f6:2 eb6:4 bb5:4|c6:8 a5:4 r:4"),
            "B2": dict(ch="Gm C/E F F7", bass="r...5...8...5...", fill="s.s.ssss",
                       tune="g5:4 bb5:4 d6:6 r:2|e6:4 g6:4 e6:4 c6:4|f6:6 c6:2 a5:4 c6:4|eb6:4 c6:4 a5:4 r:4"),
            "C": dict(ch="Bb Eb F Bb/D", up=3, tune="f5:6 bb5:2 d6:8|eb6:4 d6:2 bb5:2 g5:8|a5:6 c6:2 f6:8|d6:4 c6:2 bb5:2 f5:6 r:2"),
            "C2": dict(ch="Gb Ebm F F7", drums="k...h...h...h...", bass="r.......5.......",
                       tune="bb5:4 db6:4 gb6:8|gb6:4 eb6:2 bb5:2 eb6:8|c6:4 f6:4 a6:8|eb6:6 c6:2 a5:4 r:4"),
            "A3": dict(ch="Bb Eb F Bb/D", acc="0123210123212321",
                       tune="f5:6 bb5:2 d6:6 f6:2|g6:4 eb6:2 bb5:2 g5:8|a5:6 c6:2 f6:6 eb6:2|d6:4 c6:2 bb5:2 f5:6 r:2"),
        }),
    "boss2": dict(
        speed=5, bar=16, kit="pulse chip bass boom snare hat", lead="pulse", acc_ins="chip", acc_at="c5",
        acc="..a...a...a..a..", bass="r-.r-.r-r-.r-.5a", drums="b.hbh.b.s.hbh.h.", order="A A2 B B2 C C2 A A2",
        parts={
            "A": dict(ch="Am Bb Am E", tune="a4:3 c5:3 e5:5 d5:1 c5:4|bb4:3 d5:3 f5:5 e5:1 d5:4|e5:3 c5:3 a4:6 r:4|g#4:3 b4:3 e5:6 r:4"),
            "A2": dict(ch="Am Bb Dm~E Am", fill="b.t.T.ss",
                       tune="a4:3 c5:3 e5:5 d5:1 c5:4|bb4:3 d5:3 f5:5 g5:1 f5:4|a5:3 f5:3 d5:2 g#5:3 e5:3 b4:2|a4:6 r:10"),
            "B": dict(ch="F G C E", bass="r-r-8-r-r-r-8-5-", drums="b.h.s.h.b.b.s.h.",
                      tune="c5:2 r:2 c5:2 f5:2 a5:6 r:2|d5:2 r:2 d5:2 g5:2 b5:6 r:2|e5:2 g5:2 e5:2 c5:2 g5:6 r:2|g#5:4 e5:4 b4:4 r:4"),
            "B2": dict(ch="F G D#dim7 E", bass="r-r-8-r-r-r-8-5-", drums="b.h.s.h.b.b.s.h.", fill="s.s.t.T.",
                       tune="c5:2 r:2 c5:2 f5:2 a5:6 r:2|b5:4 a5:2 g5:2 d5:6 r:2|f#5:4 d#5:2 c5:2 a5:6 r:2|g#5:2 b5:2 g#5:2 b4:2 e5:4 r:4"),
            "C": dict(ch="Am Gm F E", acc="....a.......a...", drums="b...t...b.t.T...",
                      tune="a4:2 r:4 bb4:2 a4:2 r:2 e4:4|g4:2 r:4 a4:2 bb4:2 r:2 d5:4|c5:2 r:4 bb4:2 a4:2 r:2 f4:4|e4:4 g#4:4 b4:4 e5:4"),
            "C2": dict(ch="Am Gm F E", up=3, acc="....a.......a...", drums="b...t...b.t.T...", fill="b.b.s.ss",
                       tune="a4:2 r:4 bb4:2 a4:2 r:2 e5:4|d5:2 r:4 c5:2 bb4:2 r:2 g4:4|a4:2 r:4 bb4:2 c5:2 r:2 f5:4|e5:4 g#5:4 e5:4 b4:2 r:2"),
        }),
    "drought": dict(
        speed=5, bar=16, kit="reed pulse chip bass boom snare hat", lead="reed", acc_ins="chip", acc_at="c5", bass_at="c#2",
        acc="a...a...a...a...", bass="r.r.8.r.r.r.8.5.", drums="b...h.b.s...b.h.", order="A A2 B B2 C C2 A A2 D D2 B3 B2",
        parts={
            "A": dict(ch="C#m A F#m G#", tune="e5:6 d#5:2 c#5:4 g#5:4|a5:6 e5:2 c#5:8|a4:4 c#5:4 f#5:6 e5:2|d#5:6 e5:2 c5:6 r:2"),
            "A2": dict(ch="C#m A D G#7", fill="b.t.T.ss", tune="e5:6 d#5:2 c#5:4 g#5:4|a5:6 b5:2 a5:4 e5:4|f#5:4 a5:4 f#5:4 d5:4|d#5:4 f#5:4 c5:6 r:2"),
            "B": dict(ch="C#m C#m F#m G#", lead="pulse", acc="..a...a...a...a.", drums="b.h.s.h.b.b.s.h.",
                      tune="g#5:2 r:2 g#5:2 a5:2 g#5:4 e5:4|c#5:2 r:2 d#5:2 e5:2 g#5:8|a5:2 r:2 a5:2 b5:2 a5:4 f#5:4|g#5:4 d#5:4 c5:6 r:2"),
            "B2": dict(ch="E B A G#", lead="pulse", acc="..a...a...a...a.", drums="b.h.s.h.b.b.s.h.", fill="s.s.t.T.",
                       tune="g#5:4 b5:4 g#5:4 e5:4|f#5:6 d#5:2 b4:8|e5:4 a5:4 e5:4 c#5:4|d#5:4 c5:4 g#4:6 r:2"),
            "C": dict(ch="C#m D/C# A G#", acc="a.......a.......", bass="r.......r.......", drums="b.......b...t...", dyn=0.92,
                      tune="e5:8 c#5:8|d5:8 f#5:8|e5:6 c#5:2 a4:8|g#4:8 c5:6 r:2"),
            "C2": dict(ch="F#m G# A G#7", acc="a.......a...a...", bass="r...r...r...r...", drums="b...b...b...t.T.", fill="s.s.s.s.ssssssss",
                       tune="c#5:4 f#5:4 a5:8|c5:4 d#5:4 g#5:8|c#5:4 e5:4 a5:6 g#5:2|c5:4 d#5:4 f#5:4 g#5:4"),
            "D": dict(ch="A B E C#7", acc="a...a.a.a...a.a.", tune="c#5:4 e5:4 a5:6 g#5:2|f#5:4 d#5:4 b4:6 r:2|e5:4 g#5:4 b5:6 a5:2|g#5:4 f5:4 c#5:6 r:2"),
            "D2": dict(ch="F#m C#m/G# G#7 C#m", acc="a...a.a.a...a.a.", fill="b.t.T.ss",
                       tune="a5:4 f#5:4 c#5:8|g#5:4 e5:4 c#5:8|f#5:4 d#5:4 c5:4 d#5:4|c#5:10 r:6"),
            "B3": dict(ch="C#m A F#m G#", lead="pulse", acc="a.a.a.a.a.a.a.a.", drums="b.h.s.hbb.b.s.hh",
                       tune="g#5:2 r:2 g#5:2 a5:2 g#5:4 e5:4|c#5:2 r:2 d#5:2 e5:2 a5:8|a5:2 r:2 a5:2 b5:2 a5:4 f#5:4|g#5:4 d#5:4 c5:6 r:2"),
        }),
    "ending": dict(
        speed=8, bar=16, kit="reed drop bass pad hat", lead="reed", acc_ins="drop", acc_at="g4", acc_vol=0.6,
        acc="0...1...2...1...", bass="r.......5.......", drums="", two_ins="pad", two_vol=0.9, order="A A2 B B2 C A3",
        parts={
            "A": dict(ch="G G/B C D", two="r:4 b3:12|r:4 d4:12|r:4 c4:12|r:4 a3:12",
                      tune="d5:2 r:2 d5:2 e5:2 d5:4 b4:4|g4:2 r:2 a4:2 b4:2 d5:8|e5:4 g5:4 e5:8|d5:4 a4:4 d5:6 r:2"),
            "A2": dict(ch="G Em C~D G", two="r:4 b3:12|r:4 b3:12|r:4 c4:4 a3:8|r:4 b3:4 d4:8",
                       tune="d5:2 r:2 d5:2 e5:2 d5:4 b4:4|g4:4 b4:4 e5:8|e5:4 g5:4 f#5:4 d5:4|g5:12 r:4"),
            "B": dict(ch="C G/B Am7 D", acc="0.1.2.1.3.2.1.2.", drums="....h.......h...", two="",
                      tune="g5:6 e5:2 c5:8|d5:6 g5:2 b5:8|a5:4 g5:4 e5:4 c5:4|d5:8 f#5:4 a5:4"),
            "B2": dict(ch="C B7/D# Em~A7 D", acc="0.1.2.1.3.2.1.2.", drums="....h.......h...", two="",
                       tune="g5:6 e5:2 c5:4 e5:4|f#5:6 d#5:2 b4:8|g5:4 e5:4 c#5:4 e5:4|f#5:4 a5:4 d5:6 r:2"),
            "C": dict(ch="Em C G/D D7", acc="0.1.2.1.3.2.1.2.", two="r:4 g4:12|r:4 g4:12|r:4 g4:12|r:4 f#4:12",
                      tune="b5:6 a5:2 g5:4 e5:4|e5:4 g5:4 c5:8|d5:4 b4:4 g5:8|f#5:4 a5:4 c5:6 r:2"),
            "A3": dict(ch="G Em7 C~Cm G", two="r:4 b3:12|r:4 g3:12|r:4 e4:4 eb4:8|r:4 d4:12",
                       tune="d5:2 r:2 d5:2 e5:2 d5:4 b4:4|g4:2 r:2 a4:2 b4:2 d5:8|e5:4 g5:4 eb5:4 c5:4|d5:4 b4:4 g4:6 r:2"),
        }),
    "chase": dict(
        speed=4, bar=16, lead_vol=0.78, kit="ocarina chip bass kick snare hat", lead="ocarina", acc_ins="chip", acc_at="b4", acc_vol=0.8,
        acc="0.1.2.1.0.1.2.1.", bass="r-r-8-r-r-r-8-r-", drums="k...h.k.s...h.h.", order="A A2 B B2 C C2 A3 A2 B B2",
        parts={
            "A": dict(ch="Em D C B", tune="g5:6 e5:2 b4:4 e5:4|f#5:6 d5:2 a4:8|e5:4 g5:4 c5:6 d5:2|d#5:8 f#5:4 r:4"),
            "A2": dict(ch="Em G C~D Em", fill="s.sss.s.", tune="g5:6 e5:2 b4:4 e5:4|b5:6 a5:2 g5:4 d5:4|e5:4 g5:4 f#5:4 d5:4|e5:12 r:4"),
            "B": dict(ch="Am D G B7", tune="a4:2 c5:2 e5:4 a5:6 r:2|f#5:4 a5:4 f#5:4 d5:4|g4:2 b4:2 d5:4 g5:6 r:2|d#5:4 f#5:4 a5:4 f#5:4"),
            "B2": dict(ch="Am Em/G F#7 B", fill="s.s.ssss", tune="e5:6 c5:2 a4:4 c5:4|b4:4 e5:4 g5:8|f#5:4 e5:4 c#5:4 a#4:4|b4:4 d#5:4 f#5:4 r:4"),
            "C": dict(ch="C D Em Em/D", bass="r.......r.......", drums="k...h...k...h...", tune="g5:12 e5:4|a5:12 f#5:4|b5:8 g5:8|b5:4 g5:4 e5:6 r:2"),
            "C2": dict(ch="C Am B B7", bass="r.......r.......", drums="k...h...k...h...", fill="s...s...s.s.ssss",
                       tune="e5:6 g5:2 c5:8|c5:6 e5:2 a4:8|b4:4 d#5:4 f#5:8|a5:4 f#5:4 d#5:4 r:4"),
            "A3": dict(ch="Em D C B", acc="0121012101210121", tune="b5:6 g5:2 e5:4 g5:4|a5:6 f#5:2 d5:8|g5:4 e5:4 c5:6 d5:2|d#5:4 f#5:4 b5:4 r:4"),
        }),
})


def main():
    outdir = sys.argv[1] if len(sys.argv) > 1 else "."
    os.makedirs(outdir, exist_ok=True)
    for name in SONGS:
        with open(os.path.join(outdir, name + ".mod"), "wb") as f:
            f.write(Tune(name).build() if "kit" in SONGS[name] else build(name))


if __name__ == "__main__":
    main()
