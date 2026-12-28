#!/usr/bin/env python3
"""Elephant Breeze music: two 4-channel ProTracker MODs with the house instruments (games/common/tools/house_music.py;
docs/art-direction.md "Audio"): one garden waltz, written for the game, G major, 16 bars and a middle part. tune.mod is
the stroll (the title, the first gardens); breeze.mod is the same waltz faster, with a brushed beat and an echo of the
tune, for the later gardens. A bar is 12 rows, a pattern 4 bars (it breaks off at row 48).

    make_music.py OUTDIR       -> OUTDIR/tune.mod, OUTDIR/breeze.mod

MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/elephantbreeze/LICENSE.
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "..", "common", "tools"))
import house_music as hm  # noqa: E402
from house_music import cell, note  # noqa: E402

KEY = 7                                     # G
SCALE = hm.MAJOR
BAR, BARS = 12, 4
# four bars a pattern, six eighths a bar: a digit is a degree of the scale (7 = the octave), "." holds, "-" rests;
# then the bars' chords (root, third, fifth: degrees)
CH = {"G": (0, 2, 4), "D": (4, 6, 8), "e": (5, 7, 9), "C": (3, 5, 7), "a": (1, 3, 5), "b": (2, 4, 6)}
PATTERNS = [
    (("2...4.", "1...4.", "7.6.4.", "5...2."), "GDeC"),
    (("3.4.5.", "4...2.", "1.2.3.", "1....-"), "aGaD"),
    (("3.4.5.", "4.2.0.", "1.2.1.", "0....-"), "aGDG"),
    (("9...7.", "8...6.", "7.6.5.", "4...--"), "ebCG"),
    (("5.6.7.", "8.7.5.", "6...4.", "4....-"), "aDbD"),
]
ORDERS = [0, 1, 0, 2, 3, 4, 0, 2]


def deg(d, octave):
    return hm.deg(d, octave, KEY, SCALE)


def pattern(tune, chords, fast):
    rows, last = b"", None
    for r in range(64):
        c = [cell(), cell(), cell(), cell()]
        bar, q = r // BAR, r % BAR
        if bar < BARS:
            root, third, fifth = CH[chords[bar]]
            s = tune[bar][q // 2] if q % 2 == 0 else "."
            if s.isdigit():
                last = int(s)
                c[0] = cell(3, note(deg(last, 1)), 0xC, 42 if q == 0 else 34)
            elif s == "-":
                c[0] = cell(0, 0, 0xC, 0)
            elif fast and q % 4 == 3 and last is not None:             # the tune's echo
                c[0] = cell(3, note(deg(last, 1)), 0xC, 13)
            if q == 0:                                                  # oom ...
                c[1] = cell(2, note(deg(root if root < 4 else root - 7, 1 if root >= 4 else 0)))
            elif q == 10 and bar % 2:
                c[1] = cell(2, note(deg(root if root < 4 else root - 7, 1 if root >= 4 else 0)), 0xC, 20)
            if q in (4, 8):                                             # ... pah pah
                c[2] = cell(1, note(deg(third if q == 4 else fifth, 1)), 0xC, 20)
            elif q in (6, 10):
                c[2] = cell(0, 0, 0xC, 0)
            if fast:
                c[3] = (cell(5, note(12), 0xC, 36) if q == 0 else cell(6, note(12), 0xC, 15) if q in (4, 8) else
                        cell(7, note(24), 0xC, 9) if q % 2 == 0 else cell())
            elif q in (4, 8):
                c[3] = cell(7, note(24), 0xC, 9)
        if r == BAR * BARS - 1:
            c[3] = cell(0, 0, 0xD, 0)                                   # on to the next pattern
        rows += b"".join(c)
    return rows


def build(fast):
    smp = hm.instruments(seed=5) + [("kick", hm.kick(), 40, 0, 0), ("snare", hm.snare(), 24, 0, 0),
                                    ("hat", hm.hat(), 20, 0, 0)]
    return hm.build_mod("elephant breeze", smp, [pattern(t, c, fast) for t, c in PATTERNS], ORDERS, speed=4 if fast else 5)


def main():
    outdir = sys.argv[1] if len(sys.argv) > 1 else "."
    os.makedirs(outdir, exist_ok=True)
    for name, fast in (("tune.mod", False), ("breeze.mod", True)):
        with open(os.path.join(outdir, name), "wb") as f:
            f.write(build(fast))


if __name__ == "__main__":
    main()
