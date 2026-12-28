#!/usr/bin/env python3
"""Firefly Lasso music: two 4-channel ProTracker MODs with the house instruments (games/common/tools/house_music.py;
docs/art-direction.md "Audio"): one night tune, written for the game, C major on five notes (c d e g a: the notes a catch
rings are the same five, so they always fit). tune.mod is the calm one (the title, the first minute): a lullaby over slow
broken chords; hurry.mod the same tune faster, a soft drum and a walking bass under it, for a run that got old.

    make_music.py OUTDIR       -> OUTDIR/tune.mod, OUTDIR/hurry.mod

MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/fireflylasso/LICENSE.
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "..", "common", "tools"))
import house_music as hm  # noqa: E402
from house_music import cell, note  # noqa: E402

FIVE = [0, 2, 4, 7, 9]
# a pattern is 4 bars of 4 beats, a beat 4 rows; a character is half a beat. A digit is a degree of FIVE (5: the next
# octave's c), "." holds, "-" is a rest.
TUNE = [
    ["3..42...", "3..21.--", "2..34.5.", "3......-"],
    ["3..42...", "5..43.--", "2..31.2.", "0......-"],
    ["5..67...", "6..54.--", "4..56.4.", "3......-"],
    ["5..67...", "6..43.--", "2.3.1.2.", "0......-"],
]
# the chords, one a bar: the bass (a semitone over C-1) and the broken chord over it
CH = {"C": (0, [12, 16, 19, 24, 19, 16]), "a": (9, [9, 12, 16, 21, 16, 12]), "F": (5, [9, 12, 17, 21, 17, 12]),
      "G": (7, [11, 14, 19, 23, 19, 14]), "e": (4, [11, 16, 19, 23, 19, 16])}
CHORDS = [["C", "a", "F", "G"], ["C", "e", "F", "C"], ["a", "F", "C", "G"], ["a", "F", "G", "C"]]


def st(d, octave):
    return 12 * octave + FIVE[d % 5] + 12 * (d // 5)


def pattern(bars, chords, fast):
    rows = b""
    for r in range(64):
        c = [cell(), cell(), cell(), cell()]
        bar, q = r // 16, r % 16
        root, arp = CH[chords[bar]]
        if q % 2 == 0:
            k = bars[bar][q // 2]
            if k.isdigit():
                c[0] = cell(4 if not fast else 3, note(st(int(k), 1)), 0xC, (30 if q in (0, 8) else 24) if not fast else (40 if q in (0, 8) else 32))
            elif k == "-":
                c[0] = cell(0, 0, 0xC, 0)
            a = arp[(q // 2) % 6]
            c[2] = cell(3, note(a), 0xC, 20 if q == 0 else 13 if q % 4 == 0 else 9)
        if q == 0:
            c[1] = cell(2, note(root), 0xC, 30)
        elif q == 8:
            c[1] = cell(2, note(root + 7 if root < 5 else root - 5), 0xC, 24)
        elif fast and q in (6, 14):
            c[1] = cell(2, note(root + 12), 0xC, 16)
        elif not fast and q == 6:
            c[1] = cell(0, 0, 0xC, 10)
        if fast:
            c[3] = (cell(5, note(12), 0xC, 42) if q in (0, 8) else cell(6, note(16), 0xC, 14) if q in (4, 12) else
                    cell(7, note(24), 0xC, 13) if q % 2 == 0 else cell())
        elif q in (4, 12):
            c[3] = cell(7, note(28), 0xC, 9)                            # a cricket
        elif q in (5, 13):
            c[3] = cell(7, note(28), 0xC, 6)
        rows += b"".join(c)
    return rows


def build(fast):
    smp = hm.instruments(seed=4) + [("kick", hm.kick(), 42, 0, 0), ("snare", hm.snare(), 16, 0, 0), ("hat", hm.hat(), 14, 0, 0)]
    pats = [pattern(b, c, fast) for b, c in zip(TUNE, CHORDS)]
    return hm.build_mod("firefly lasso", smp, pats, [0, 1, 0, 1, 2, 3], speed=5 if fast else 7)


def main():
    outdir = sys.argv[1] if len(sys.argv) > 1 else "."
    os.makedirs(outdir, exist_ok=True)
    for name, fast in (("tune.mod", False), ("hurry.mod", True)):
        with open(os.path.join(outdir, name), "wb") as f:
            f.write(build(fast))


if __name__ == "__main__":
    main()
