#!/usr/bin/env python3
"""Tortoise Shells music: two 4-channel ProTracker MODs with the house instruments (games/common/tools/house_music.py;
docs/art-direction.md "Audio"): one tune, written for the game, a small march for short legs, in F major. tune.mod is the
walk (the title, the first gardens); hurry.mod is the same melody faster, with drums and a running bass, for the big rival
and the late gardens.

    make_music.py OUTDIR       -> OUTDIR/tune.mod, OUTDIR/hurry.mod

MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/tortoiseshells/LICENSE.
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "..", "common", "tools"))
import house_music as hm  # noqa: E402
from house_music import cell, note, deg  # noqa: E402

F = 5                                       # semitones over C
# the melody: 16 steps (2 rows each) a line; a digit is a degree of the major scale (0 = f, 7 = the f above), "." holds,
# "-" is a rest. Short steps, a rest to look round, then a longer stride.
PART_A = ["0-0- 2-1- 4... --2-", "3-3- 5-4- 2... ----", "0-0- 2-1- 4... 6-5-", "4-3- 1-2- 0... ----"]
PART_B = ["7.6. 5-4- 5... --3-", "6.5. 4-3- 4... --2-", "3-4- 5-3- 2-3- 4-2-", "1-2- 3-1- 4... 4-4-"]
# the chords, two a line: the bass degree and the off-beats' two degrees
CH = {"F": (0, 2, 4), "g": (1, 3, 5), "B": (3, 5, 7), "C": (4, 6, 8), "d": (5, 7, 9), "a": (2, 4, 6)}
BASS_A = ["FC", "BF", "Fd", "CF"]
BASS_B = ["dB", "CF", "Ba", "gC"]


def patterns(part, chords, hurry):
    """4 lines of 32 rows -> two 64-row patterns"""
    out = []
    for p in range(2):
        rows = b""
        for r in range(64):
            line = p * 2 + r // 32
            q = r % 32
            c = [cell(), cell(), cell(), cell()]
            steps = part[line].replace(" ", "")
            if q % 2 == 0:
                s = steps[q // 2]
                if s.isdigit():
                    c[0] = cell(3, note(deg(int(s), 1, F, hm.MAJOR)), 0xC, 42 if q % 8 == 0 else 33)
                elif s == "-":
                    c[0] = cell(0, 0, 0xC, 6)
            root, third, fifth = CH[chords[line][q // 16]]
            if q % 8 == 0:                                                      # left foot, right foot
                c[1] = cell(2, note(deg(root if q % 16 == 0 else root + 4 if root < 3 else root - 3, 0, F, hm.MAJOR)))
            elif hurry and q % 4 == 2:
                c[1] = cell(2, note(deg(root, 0, F, hm.MAJOR)), 0xC, 24)
            elif not hurry and q % 8 == 5:
                c[1] = cell(0, 0, 0xC, 0)
            if q % 8 == 4:
                c[2] = cell(1, note(deg(third, 1, F, hm.MAJOR)), 0xC, 28)
            elif q % 8 == 6:
                c[2] = cell(1, note(deg(fifth, 1, F, hm.MAJOR)), 0xC, 18)
            elif q % 8 == 0:
                c[2] = cell(0, 0, 0xC, 0)
            if hurry:
                c[3] = (cell(5, note(12), 0xC, 44) if q % 8 == 0 else cell(6, note(12), 0xC, 26) if q % 8 == 4 else
                        cell(7, note(24), 0xC, 20) if q % 2 == 0 else cell())
            elif q % 8 == 4 or q % 16 == 14:
                c[3] = cell(7, note(24), 0xC, 12)
            rows += b"".join(c)
        out.append(rows)
    return out


def build(hurry):
    smp = hm.instruments(seed=5) + [("kick", hm.kick(), 44, 0, 0), ("snare", hm.snare(), 26, 0, 0),
                                    ("hat", hm.hat(), 20, 0, 0)]
    pats = patterns(PART_A, BASS_A, hurry) + patterns(PART_B, BASS_B, hurry)
    return hm.build_mod("tortoise shells", smp, pats, [0, 1, 0, 1, 2, 3, 0, 1], speed=4 if hurry else 5)


def main():
    outdir = sys.argv[1] if len(sys.argv) > 1 else "."
    os.makedirs(outdir, exist_ok=True)
    for name, hurry in (("tune.mod", False), ("hurry.mod", True)):
        with open(os.path.join(outdir, name), "wb") as f:
            f.write(build(hurry))


if __name__ == "__main__":
    main()
