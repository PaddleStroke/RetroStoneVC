#!/usr/bin/env python3
"""Hermit Swap music: two 4-channel ProTracker MODs with the house instruments (games/common/tools/house_music.py;
docs/art-direction.md "Audio"): a beach tune written for the game, D major, over a three-three-two bass. tune.mod is the
stroll (the title, the first minute); hurry.mod is the same melody faster, with a beat and a busier bass, for when the tide
means it.

    make_music.py OUTDIR       -> OUTDIR/tune.mod, OUTDIR/hurry.mod

MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/hermitswap/LICENSE.
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "..", "common", "tools"))
import house_music as hm  # noqa: E402
from house_music import cell, note  # noqa: E402

D = 2                                       # semitones over C
SCALE = hm.MAJOR
# the melody: 16 steps (2 rows each) a line, two bars of eighths; a digit is a degree of SCALE (7 = the next d), "." holds,
# "-" is a rest. It walks sideways: a step ahead, a small one back, and a pinch at the end of a line.
PART_A = ["2-21 .32. 4.-4 3.--", "1-10 .21. 3.-3 2.--", "2-21 .32. 4.-6 5.4.", "3.1. -21- 0.-0 0---"]
PART_B = ["5.-5 6.5. 4-34 .---", "4.-4 5.4. 3-23 .---", "5.-5 6.7. 8-76 .5..", "4.3. -1-2 1.-1 1---"]
# the chords, two a line: the root (semitones over D), then the two notes of the off-beats
CH = {"D": (0, 4, 7), "G": (5, 9, 12), "A": (7, 11, 14), "b": (9, 12, 16), "e": (2, 7, 11)}
CH_A = ["DG", "AD", "DG", "AD"]
CH_B = ["GD", "eb", "GD", "eA"]


def pitch(d, octave):
    return D + 12 * octave + SCALE[d % 7] + 12 * (d // 7)


def patterns(part, chords, fast):
    """4 lines of 32 rows -> two 64-row patterns"""
    out = []
    for p in range(2):
        rows = b""
        for r in range(64):
            line, q = p * 2 + r // 32, r % 32
            c = [cell(), cell(), cell(), cell()]
            if q % 2 == 0:
                s = part[line].replace(" ", "")[q // 2]
                if s.isdigit():
                    c[0] = cell(3, note(pitch(int(s), 1)), 0xC, 40 if q % 8 == 0 else 34)
                elif s == "-":
                    c[0] = cell(0, 0, 0xC, 0)
            root, third, high = CH[chords[line][q // 16]]
            h = q % 16
            low = root if root < 7 else root - 12 if root - 12 + D >= 0 else root
            if h in (0, 6, 12):                                                 # the bass: three, three, two
                c[1] = cell(2, note(D + low + (7 if h == 6 and low < 5 else 0)), 0xC, 38 if h == 0 else 30)
            elif fast and h in (3, 9, 14):
                c[1] = cell(2, note(D + low), 0xC, 20)
            if h in (4, 10):                                                    # the chords, off the beat
                c[2] = cell(1, note(D + 12 + third), 0xC, 20)
            elif h in (5, 11):
                c[2] = cell(1, note(D + 12 + high), 0xC, 18)
            elif h in (8, 14):
                c[2] = cell(0, 0, 0xC, 0)
            if fast:
                c[3] = (cell(5, note(12), 0xC, 38) if h in (0, 6) else cell(6, note(12), 0xC, 20) if h in (4, 12) else
                        cell(7, note(24), 0xC, 16 if h % 4 == 2 else 9) if q % 2 == 0 else cell())
            elif h in (3, 7, 11, 15):                                           # a shaker
                c[3] = cell(7, note(24), 0xC, 9 if h % 8 == 3 else 5)
            rows += b"".join(c)
        out.append(rows)
    return out


def build(fast):
    smp = hm.instruments(seed=8) + [("kick", hm.kick(), 44, 0, 0), ("snare", hm.snare(), 26, 0, 0), ("hat", hm.hat(), 20, 0, 0)]
    pats = patterns(PART_A, CH_A, fast) + patterns(PART_B, CH_B, fast)
    return hm.build_mod("hermit swap", smp, pats, [0, 1, 0, 1, 2, 3, 0, 1], speed=4 if fast else 5)


def main():
    outdir = sys.argv[1] if len(sys.argv) > 1 else "."
    os.makedirs(outdir, exist_ok=True)
    for name, fast in (("tune.mod", False), ("hurry.mod", True)):
        with open(os.path.join(outdir, name), "wb") as f:
            f.write(build(fast))


if __name__ == "__main__":
    main()
