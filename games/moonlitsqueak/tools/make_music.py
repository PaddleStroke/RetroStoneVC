#!/usr/bin/env python3
"""Moonlit Squeak music: two 4-channel ProTracker MODs with the house instruments (games/common/tools/house_music.py;
docs/art-direction.md "Audio"): one tune, written for the game, a night song in A minor that walks on tiptoe: drops of
water over a bass that leaves room. tune.mod is the title's and the first caves'; deep.mod the same tune faster, with a soft
drum, from the third cave on.

    make_music.py OUTDIR       -> OUTDIR/tune.mod, OUTDIR/deep.mod

MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/moonlitsqueak/LICENSE.
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "..", "common", "tools"))
import house_music as hm  # noqa: E402
from house_music import cell, note  # noqa: E402

A = 9                                       # semitones over C
SCALE = [0, 2, 3, 5, 7, 8, 11]              # a b c d e f g#: harmonic minor
# the melody, 16 steps (2 rows each) a line; a digit is a degree (7 = the next octave's a), "." holds, "-" is a rest
PART_A = ["4..2 0..- 4.5. 4.--", "3..1 6..- 3.4. 3.--", "2.4. 7..6 5.4. 2.--", "1.3. 2.1. 0..- ----"]
PART_B = ["7..4 7.8. 9..7 --4.", "8..6 4..- 6.7. 8.--", "7.5. 3.5. 7..5 4.2.", "3.2. 1.6. 0..- 4-0-"]
# the chords, a line each: root, and the three notes the pad and the drops pass through (degrees)
CH_A = [(0, 2, 4), (4, 6, 8), (5, 7, 9), (4, 6, 8)]
CH_B = [(0, 2, 4), (4, 6, 8), (3, 5, 7), (4, 6, 8)]


def deg(d, octave):
    return A + 12 * octave + SCALE[d % 7] + 12 * (d // 7)


def patterns(part, chords, deep):
    """4 lines of 32 rows -> two 64-row patterns"""
    out = []
    for p in range(2):
        rows = b""
        for r in range(64):
            n, q = p * 2 + r // 32, r % 32
            c = [cell(), cell(), cell(), cell()]
            ch = chords[n]
            if q % 2 == 0:
                s = part[n].replace(" ", "")[q // 2]
                if s.isdigit():
                    c[3] = cell(4, note(deg(int(s), 1)), 0xC, 22 if q % 8 == 0 else 17)
                elif s == "-":
                    c[3] = cell(0, 0, 0xC, 0)
            if q % 4 == 2 or (deep and q % 4 == 0):                             # the drops
                c[0] = cell(3, note(deg(ch[(q // 4 + (q % 4) // 2) % 3], 1 + (q // 16))), 0xC, 24 if q % 8 == 2 else 15)
            if q in (0, 6, 16, 22) or (deep and q in (12, 28)):                  # the bass on tiptoe
                c[1] = cell(2, note(deg(ch[0] if q in (0, 16) else ch[0] - 3 if q in (12, 28) else ch[2], 0) % 24), 0xC, 34 if q in (0, 16) else 24)
            elif q in (4, 10, 20, 26):
                c[1] = cell(0, 0, 0xC, 0)
            if deep:
                c[2] = (cell(5, note(12), 0xC, 34) if q % 16 == 0 else cell(6, note(12), 0xC, 18) if q % 16 == 8 else
                        cell(7, note(24), 0xC, 12) if q % 4 == 2 else cell())
            elif q == 0:
                c[2] = cell(1, note(deg(ch[1], 1)), 0xC, 16)
            elif q == 16:
                c[2] = cell(1, note(deg(ch[2], 1)), 0xC, 13)
            rows += b"".join(c)
        out.append(rows)
    return out


def build(deep):
    smp = hm.instruments(seed=8) + [("kick", hm.kick(), 40, 0, 0), ("snare", hm.snare(), 22, 0, 0), ("hat", hm.hat(), 18, 0, 0)]
    pats = patterns(PART_A, CH_A, deep) + patterns(PART_B, CH_B, deep)
    # the speed is set in channel 4 of the first row: the melody's first note there sounds at its instrument's volume
    return hm.build_mod("moonlit squeak", smp, pats, [0, 1, 0, 1, 2, 3, 0, 1], speed=4 if deep else 5)


def main():
    outdir = sys.argv[1] if len(sys.argv) > 1 else "."
    os.makedirs(outdir, exist_ok=True)
    for name, deep in (("tune.mod", False), ("deep.mod", True)):
        with open(os.path.join(outdir, name), "wb") as f:
            f.write(build(deep))


if __name__ == "__main__":
    main()
