#!/usr/bin/env python3
"""Sheepdog Dash music: two 4-channel ProTracker MODs with the house instruments (games/common/tools/house_music.py;
docs/art-direction.md "Audio"): one jig in 6/8, written for the game, D major with a flat seventh now and then (the
pipes of the hills). tune.mod is the calm one (the title, the first fields); jig.mod the same tune faster, a drum under
it and a running bass, for when the fields get hard.

    make_music.py OUTDIR       -> OUTDIR/tune.mod, OUTDIR/jig.mod

MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/sheepdogdash/LICENSE.
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "..", "common", "tools"))
import house_music as hm  # noqa: E402
from house_music import cell, note  # noqa: E402

D = 2                                       # semitones over C
MIXO = [0, 2, 4, 5, 7, 9, 10]
# a bar is 6 quavers, a quaver 2 rows; a phrase is 4 bars, a pattern of 48 rows (a break ends it). A digit is a degree
# of MIXO (7: the next octave's d), "." holds, "-" is a rest.
PART_A = [
    ["4.2 023", "4.5 4.2", "3.5 321", "0.2 4.-"],
    ["4.2 023", "4.5 7.5", "4.3 201", "0.. 0.-"],
]
PART_B = [
    ["7.8 9.7", "8.6 5.4", "7.5 4.2", "3.4 5.-"],
    ["7.8 9.7", "8.6 5.4", "4.2 1.3", "2.1 0.-"],
]
# the chords, one a bar: root (degree), and the two notes over it
CH = {"D": (0, 2, 4), "G": (3, 5, 7), "A": (4, 6, 8), "C": (6, 8, 10), "b": (5, 7, 9)}
BASS_A = [["D", "D", "G", "D"], ["D", "b", "A", "D"]]
BASS_B = [["D", "C", "D", "G"], ["D", "C", "A", "D"]]
ROWS = 48


def st(d, octave):
    return D + 12 * octave + MIXO[d % 7] + 12 * (d // 7)


def pattern(bars, chords, fast):
    rows = b""
    for r in range(ROWS):
        c = [cell(), cell(), cell(), cell()]
        bar, q = r // 12, r % 12
        s = bars[bar].replace(" ", "")
        if q % 2 == 0:
            k = s[q // 2]
            if k.isdigit():
                c[0] = cell(3, note(st(int(k), 1)), 0xC, 42 if q in (0, 6) else 33)
            elif k == "-":
                c[0] = cell(0, 0, 0xC, 0)
        root, third, fifth = CH[chords[bar]]
        low = st(root, 0) - (12 if root > 4 else 0) + 12 * (root > 4 and st(root, 0) < 12)
        if q == 0:
            c[1] = cell(2, note(low))
        elif q == 6:
            c[1] = cell(2, note(low + 7 if low < 8 else low - 5), 0xC, 30)
        elif fast and q in (4, 10):
            c[1] = cell(2, note(low), 0xC, 20)
        if q in (2, 8):
            c[2] = cell(1, note(st(third, 1)), 0xC, 24)
        elif q in (4, 10):
            c[2] = cell(1, note(st(fifth, 1)), 0xC, 20) if fast or q == 4 else cell(0, 0, 0xC, 0)
        elif q in (0, 6):
            c[2] = cell(0, 0, 0xC, 0)
        if fast:
            c[3] = (cell(5, note(12), 0xC, 46) if q in (0, 6) else cell(6, note(14), 0xC, 20) if q == 10 else
                    cell(7, note(24), 0xC, 16) if q % 2 == 0 else cell())
        elif q in (0, 6, 10):
            c[3] = cell(5, note(16), 0xC, 14 if q != 10 else 8)         # a soft hand drum
        if r == ROWS - 1:
            c[3] = cell(0, 0, 0xD, 0)                                   # on to the next phrase
        rows += b"".join(c)
    return rows + hm.EMPTY_ROW * (64 - ROWS)


def build(fast):
    smp = hm.instruments(seed=3) + [("kick", hm.kick(), 44 if fast else 14, 0, 0), ("snare", hm.snare(), 24, 0, 0), ("hat", hm.hat(), 18, 0, 0)]
    pats = [pattern(b, c, fast) for b, c in zip(PART_A + PART_B, BASS_A + BASS_B)]
    return hm.build_mod("sheepdog dash", smp, pats, [0, 1, 0, 1, 2, 3, 2, 1], speed=4 if fast else 5)


def main():
    outdir = sys.argv[1] if len(sys.argv) > 1 else "."
    os.makedirs(outdir, exist_ok=True)
    for name, fast in (("tune.mod", False), ("jig.mod", True)):
        with open(os.path.join(outdir, name), "wb") as f:
            f.write(build(fast))


if __name__ == "__main__":
    main()
