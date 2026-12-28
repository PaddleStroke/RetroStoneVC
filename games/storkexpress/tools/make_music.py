#!/usr/bin/env python3
"""Stork Softly music: two 4-channel ProTracker MODs with the house instruments (games/common/tools/house_music.py;
docs/art-direction.md "Audio"): one lullaby in three-four time, written for the game, F major. tune.mod is the calm one (the
title, the first two lands); hurry.mod the same melody faster with a light kick and hat, from the harbour on.

    make_music.py OUTDIR       -> OUTDIR/tune.mod, OUTDIR/hurry.mod

MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/storkexpress/LICENSE.
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "..", "common", "tools"))
import house_music as hm  # noqa: E402
from house_music import cell, note  # noqa: E402

F = 5                                       # semitones over C
BAR = 12                                    # rows: three beats of four; 5 bars a pattern (it breaks at row 60)
# the melody: 6 steps (2 rows each) a bar; a digit is a degree of F major (7 = the octave), "." holds, "-" is a rest
TUNE_A = ["4..2.4", "6...54", "3..5.3", "1.....", "2..3.4",
          "5..4.2", "3...21", "1..2.6", "4..3.1", "0...-."]
TUNE_B = ["7..8.7", "5...45", "6..5.3", "4.....", "3..4.5",
          "8..7.5", "6...54", "2..4.3", "1..3.1", "0...-."]
# a chord a bar: root, and the two notes of beats two and three (semitones over F)
CH = {"F": (0, 4, 7), "d": (9, 12, 16), "B": (5, 9, 12), "C": (7, 10, 16), "g": (2, 5, 10), "a": (4, 7, 12)}
BASS_A = "FdBCgCaBCF"
BASS_B = "dagdBaBgCF"


def pitch(d, octave):
    return F + 12 * octave + hm.MAJOR[d % 7] + 12 * (d // 7)


def patterns(tune, chords, hurry):
    """10 bars -> two patterns of 5 bars (60 rows, then a break)"""
    out = []
    for p in range(2):
        rows = b""
        for r in range(64):
            c = [cell(), cell(), cell(), cell()]
            if r < 5 * BAR:
                bar, q = p * 5 + r // BAR, r % BAR
                root, third, fifth = CH[chords[bar]]
                if q % 2 == 0:
                    s = tune[bar][q // 2]
                    if s.isdigit():
                        c[0] = cell(3, note(pitch(int(s), 1)), 0xC, 42 if q == 0 else 34)
                    elif s == "-":
                        c[0] = cell(0, 0, 0xC, 0)
                if q == 0:
                    c[1] = cell(2, note(F + root))
                elif hurry and q == 8:
                    c[1] = cell(2, note(F + root + (7 if root < 5 else -5)), 0xC, 26)
                if q == 4:
                    c[2] = cell(1, note(F + 12 + third), 0xC, 24)
                elif q == 8:
                    c[2] = cell(1, note(F + 12 + fifth), 0xC, 20)
                elif q == 0:
                    c[2] = cell(0, 0, 0xC, 0)
                if hurry:
                    c[3] = cell(5, note(12), 0xC, 40) if q == 0 else cell(7, note(24), 0xC, 20) if q in (4, 8) else \
                        cell(7, note(24), 0xC, 10) if q == 10 else cell()
                elif q in (4, 8):
                    c[3] = cell(7, note(24), 0xC, 7)
            if r == 5 * BAR - 1:
                c[3] = cell(0, 0, 0xD, 0)                                       # on to the next pattern
            rows += b"".join(c)
        out.append(rows)
    return out


def build(hurry):
    smp = hm.instruments(seed=5) + [("kick", hm.kick(), 44, 0, 0), ("snare", hm.snare(), 26, 0, 0),
                                    ("hat", hm.hat(), 20, 0, 0)]
    pats = patterns(TUNE_A, BASS_A, hurry) + patterns(TUNE_B, BASS_B, hurry)
    # the speed is set in channel 4 of the first row: patterns 0's first cell there keeps its note
    return hm.build_mod("stork softly", smp, pats, [0, 1, 2, 3], speed=4 if hurry else 5)


def main():
    outdir = sys.argv[1] if len(sys.argv) > 1 else "."
    os.makedirs(outdir, exist_ok=True)
    for name, hurry in (("tune.mod", False), ("hurry.mod", True)):
        with open(os.path.join(outdir, name), "wb") as f:
            f.write(build(hurry))


if __name__ == "__main__":
    main()
