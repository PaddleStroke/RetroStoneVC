#!/usr/bin/env python3
"""Moose Curling music: two 4-channel ProTracker MODs with the house instruments (games/common/tools/house_music.py;
docs/art-direction.md "Audio"): one tune, written for the game, a slow waltz in F major for a frozen lake: a low
hoof-step on the first beat, two light ones after it, a plucked melody that rests as often as it sings (a player aims
under it). tune.mod is the calm one; hurry.mod the same melody faster, with brushes, for the last rivals.

    make_music.py OUTDIR       -> OUTDIR/tune.mod, OUTDIR/hurry.mod

MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/moosecurling/LICENSE.
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "..", "common", "tools"))
import house_music as hm  # noqa: E402
from house_music import cell, note  # noqa: E402

F = 5                                       # semitones over C
SCALE = [0, 2, 4, 5, 7, 9, 11]              # f g a bb c d e
# the melody: a bar is three beats of 4 rows, two steps a beat; a digit is a degree of SCALE (7 = the next octave's f),
# "." holds, "-" is a rest. Three parts of 5 bars and a bit fit 64 rows badly: a pattern is 5 bars of 12 rows, cut at 60.
PART_A = ["4.2.4.", "5.4.2.", "1.2.3.", "4...-.", "-.0.1."]
PART_B = ["2.4.7.", "6.5.4.", "5...3.", "2...-.", "-.4.5."]
PART_C = ["7.6.5.", "4.5.2.", "3.2.1.", "0...-.", "-.-.-."]
CHORDS_A = "FdgCC"
CHORDS_B = "FCBFC"
CHORDS_C = "dFgFF"
CH = {"F": (0, 4, 7), "C": (7, 11, 14), "B": (5, 9, 12), "d": (9, 12, 16), "g": (2, 5, 9)}


def pitch(d, octave):
    return F + 12 * octave + SCALE[d % 7] + 12 * (d // 7)


def pattern(part, chords, hurry):
    rows = b""
    for r in range(64):
        c = [cell(), cell(), cell(), cell()]
        if r < 60:
            bar, q = r // 12, r % 12
            if q % 2 == 0:
                s = part[bar][q // 2]
                if s.isdigit():
                    c[0] = cell(3, note(pitch(int(s), 1)), 0xC, 38 if q == 0 else 30)
                elif s == "-" and q == 0:
                    c[0] = cell(0, 0, 0xC, 0)
            root, third, fifth = CH[chords[bar]]
            low = root if root < 7 else root - 12
            if q == 0:                                                          # the hoof
                c[1] = cell(2, note(F + low + (12 if low < 0 else 0)), 0xC, 38)
            elif hurry and q == 10:
                c[1] = cell(2, note(F + low + (12 if low < 0 else 0)), 0xC, 24)
            if q == 4:                                                          # two light steps
                c[2] = cell(1, note(F + 12 + third), 0xC, 26)
            elif q == 8:
                c[2] = cell(1, note(F + 12 + fifth), 0xC, 20)
            elif q == 0:
                c[2] = cell(0, 0, 0xC, 8)
            if hurry:
                c[3] = (cell(5, note(12), 0xC, 40) if q == 0 else cell(6, note(12), 0xC, 14) if q in (4, 8) else
                        cell(7, note(24), 0xC, 14) if q % 2 == 0 else cell())
            elif q == 4 or q == 8:
                c[3] = cell(7, note(24), 0xC, 8)
        rows += b"".join(c) if r != 59 else b"".join(c[:3]) + cell(0, 0, 0xD, 0)        # row 59: on to the next pattern
    return rows


def build(hurry):
    smp = hm.instruments(seed=5) + [("kick", hm.kick(), 44, 0, 0), ("snare", hm.snare(), 26, 0, 0),
                                    ("hat", hm.hat(), 20, 0, 0)]
    pats = [pattern(p, ch, hurry) for p, ch in ((PART_A, CHORDS_A), (PART_B, CHORDS_B), (PART_C, CHORDS_C))]
    return hm.build_mod("moose curling", smp, pats, [0, 2, 0, 2, 1, 2], speed=4 if hurry else 5)


def main():
    outdir = sys.argv[1] if len(sys.argv) > 1 else "."
    os.makedirs(outdir, exist_ok=True)
    for name, hurry in (("tune.mod", False), ("hurry.mod", True)):
        with open(os.path.join(outdir, name), "wb") as f:
            f.write(build(hurry))


if __name__ == "__main__":
    main()
