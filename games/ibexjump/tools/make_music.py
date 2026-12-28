#!/usr/bin/env python3
"""Ibex Ski Jump music: two 4-channel ProTracker MODs with the house instruments (games/common/tools/house_music.py;
docs/art-direction.md "Audio"): a slow mountain waltz written for the game, C major with a raised fourth here and there, as
the long horns of the valleys play it, over an oom-pah-pah with a cow bell. tune.mod is the title's and the first round's;
summit.mod is the same melody a tone higher, faster and with a drum, from the second round on. (While the ibex flies the
music steps back and the wind sings: main.c.)

    make_music.py OUTDIR       -> OUTDIR/tune.mod, OUTDIR/summit.mod

MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/ibexjump/LICENSE.
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "..", "common", "tools"))
import house_music as hm  # noqa: E402
from house_music import cell, note  # noqa: E402

SCALE = [0, 2, 4, 6, 7, 9, 11]              # c d e f# g a b: the horn's own scale
# the melody: bars of three beats, two steps a beat; a digit is a degree of SCALE (7 = the next c), "." holds, "-" rests
PART_A = ["0.2.4.", "7...6.", "4...2.", "4.....", "0.2.4.", "8...7.", "6.4.5.", "4...--"]
PART_B = ["9.8.7.", "6...4.", "5.6.7.", "4...2.", "9.8.7.", "6.7.8.", "4.6.8.", "7...--"]
# a chord a bar: the bass, then the two notes of the "pah"
CH = {"C": (0, 4, 7), "G": (-5, 2, 7), "D": (2, 6, 9), "a": (-3, 4, 9), "e": (4, 7, 11)}
CH_A = ["C", "C", "G", "G", "C", "D", "D", "G"]
CH_B = ["a", "e", "D", "G", "a", "e", "D", "C"]
BAR = 12                                    # rows: 4 a beat


def pitch(d, octave):
    return 12 * octave + SCALE[d % 7] + 12 * (d // 7)


def patterns(part, chords, fast):
    """8 bars of 12 rows -> two patterns of 4 bars (48 rows, then a break to the next pattern)"""
    key = 2 if fast else 0
    out = []
    for p in range(2):
        rows = b""
        for r in range(64):
            c = [cell(), cell(), cell(), cell()]
            bar, q = p * 4 + r // BAR, r % BAR
            if r < BAR * 4:
                root, third, high = CH[chords[bar]]
                if q % 2 == 0:
                    s = part[bar][q // 2]
                    if s.isdigit():
                        c[0] = cell(3, note(key + pitch(int(s), 1)), 0xC, 42 if q == 0 else 34)
                    elif s == "-":
                        c[0] = cell(0, 0, 0xC, 0)
                if q == 0:
                    c[1] = cell(2, note(key + 12 + root))
                elif q == 10 and fast:
                    c[1] = cell(2, note(key + 12 + root + (7 if root < 1 else -5)), 0xC, 24)
                if q in (4, 8):                                                 # pah, pah
                    c[2] = cell(1, note(key + 12 + (third if q == 4 else high)), 0xC, 20)
                elif q in (6, 10):
                    c[2] = cell(0, 0, 0xC, 0)
                if fast:
                    c[3] = (cell(5, note(12), 0xC, 36) if q == 0 else cell(6, note(12), 0xC, 14) if q in (4, 8) else
                            cell(7, note(24), 0xC, 8) if q % 2 == 0 else cell())
                elif q == 0 and bar % 2 == 0:
                    c[3] = cell(8, note(24 + 7), 0xC, 16)                       # the cow bell
                elif q in (4, 8):
                    c[3] = cell(7, note(24), 0xC, 6)
            if r == BAR * 4 - 1:
                c[3] = cell(0, 0, 0xD, 0)                                       # on to the next pattern
            rows += b"".join(c)
        out.append(rows)
    return out


def cowbell():
    """Two clashing tones that die quickly."""
    n = 1400
    import math
    return [int(70 * math.exp(-i / 260.0) * (0.6 * math.sin(i * 0.52) + 0.4 * math.sin(i * 0.785 + 0.4))) for i in range(n)]


def build(fast):
    bell = cowbell()
    kick = hm.kick()
    if isinstance(kick, (bytes, bytearray)):
        bell = bytes((v & 255) for v in bell)
    smp = hm.instruments(seed=5) + [("kick", kick, 40, 0, 0), ("snare", hm.snare(), 24, 0, 0), ("hat", hm.hat(), 18, 0, 0),
                                    ("bell", bell, 30, 0, 0)]
    pats = patterns(PART_A, CH_A, fast) + patterns(PART_B, CH_B, fast)
    return hm.build_mod("ibex ski jump", smp, pats, [0, 1, 0, 1, 2, 3, 0, 1], speed=4 if fast else 5)


def main():
    outdir = sys.argv[1] if len(sys.argv) > 1 else "."
    os.makedirs(outdir, exist_ok=True)
    for name, fast in (("tune.mod", False), ("summit.mod", True)):
        with open(os.path.join(outdir, name), "wb") as f:
            f.write(build(fast))


if __name__ == "__main__":
    main()
