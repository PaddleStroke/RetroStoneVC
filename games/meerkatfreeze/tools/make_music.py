#!/usr/bin/env python3
"""Meerkat Freeze music: two 4-channel ProTracker MODs with the house instruments (games/common/tools/house_music.py;
docs/art-direction.md "Audio"): one tune on tiptoe, written for the game, in D dorian: short plucks, a bass that creeps,
rests to hold your breath in. sneak.mod is the calm one (the title, the first fields), hurry.mod the same faster with
drums. The game turns the music off while a bird looks (main.c): the tune must stop well anywhere.

    make_music.py OUTDIR       -> OUTDIR/sneak.mod, OUTDIR/hurry.mod

MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/meerkatfreeze/LICENSE.
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "..", "common", "tools"))
import house_music as hm  # noqa: E402
from house_music import cell, deg, note  # noqa: E402

# the melody: 16 steps (2 rows each) a line, a line = a bar; a digit is a degree of D dorian (0 = d, 7 = the next d),
# "." holds, "-" is a rest. Part A: the tiptoe, its answer; part B: looking round the corner, and running home.
PART_A = ["0-2- 4--3 2-0- ----", "1-3- 5--4 3-1- ----", "0-2- 4-7- 6-4- 5---", "4-3- 2-1- 0--- 0---"]
PART_B = ["7-6- 7--4 5-3- ----", "6-5- 6--3 4-2- ----", "2-3- 4-5- 6-7- 8---", "7-4- 5-3- 1-0- ----"]
BASS_A = [0, 3, 0, 4]                       # the chords' roots, a bar each
BASS_B = [2, 1, 3, 4]


def patterns(part, roots, hurry):
    """4 bars of 32 rows -> two 64-row patterns"""
    out = []
    for p in range(2):
        rows = b""
        for r in range(64):
            line, q = p * 2 + r // 32, r % 32
            c = [cell(), cell(), cell(), cell()]
            root = roots[line]
            if q % 2 == 0:
                s = part[line].replace(" ", "")[q // 2]
                if s.isdigit():
                    c[0] = cell(3, note(deg(int(s), 1)), 0xC, 42 if q % 8 == 0 else 34)
            if q in (0, 12, 16, 28):                            # the bass creeps: root, fifth
                c[1] = cell(2, note(deg(root + (4 if q in (12, 28) else 0), 0)), 0xC, 36)
            elif q in (3, 15, 19, 31):
                c[1] = cell(0, 0, 0xC, 0)
            elif hurry and q % 8 == 4:
                c[1] = cell(2, note(deg(root, 0)), 0xC, 24)
            if q % 8 == 4:                                      # off the beat, very short
                c[2] = cell(3, note(deg(root + 2, 1)), 0xC, 16)
            elif q % 8 == 6:
                c[2] = cell(3, note(deg(root + 4, 1)), 0xC, 12)
            if hurry:
                c[3] = (cell(5, note(12), 0xC, 42) if q % 8 == 0 else cell(6, note(12), 0xC, 22) if q % 16 == 12 else
                        cell(7, note(24), 0xC, 18) if q % 4 == 2 else cell())
            elif q % 8 == 0:
                c[3] = cell(7, note(24), 0xC, 14)
            elif q % 16 == 12:
                c[3] = cell(7, note(24), 0xC, 9)
            rows += b"".join(c)
        out.append(rows)
    return out


def build(hurry):
    smp = hm.instruments(seed=5) + [("kick", hm.kick(), 44, 0, 0), ("snare", hm.snare(), 26, 0, 0),
                                    ("hat", hm.hat(), 20, 0, 0)]
    pats = patterns(PART_A, BASS_A, hurry) + patterns(PART_B, BASS_B, hurry)
    return hm.build_mod("meerkat freeze", smp, pats, [0, 1, 0, 1, 2, 3, 0, 1], speed=3 if hurry else 4)


def main():
    outdir = sys.argv[1] if len(sys.argv) > 1 else "."
    os.makedirs(outdir, exist_ok=True)
    for name, hurry in (("sneak.mod", False), ("hurry.mod", True)):
        with open(os.path.join(outdir, name), "wb") as f:
            f.write(build(hurry))


if __name__ == "__main__":
    main()
