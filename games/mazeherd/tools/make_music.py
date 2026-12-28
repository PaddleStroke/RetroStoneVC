#!/usr/bin/env python3
"""Bunny Bedlam music: two 4-channel ProTracker MODs with the house instruments (games/common/tools/house_music.py;
docs/art-direction.md "Audio"), written for the game. tune: a lullaby that will not lie down, in F major, a plucked bass that
skips, a little music-box tune; late: the small hours, the same key's minor side at a trot, drums.

    make_music.py OUTDIR       -> OUTDIR/tune.mod, OUTDIR/late.mod

MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/mazeherd/LICENSE.
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "..", "common", "tools"))
import house_music as hm  # noqa: E402
from house_music import cell, note  # noqa: E402

NAMES = {"c": 0, "c#": 1, "d": 2, "d#": 3, "e": 4, "f": 5, "f#": 6, "g": 7, "g#": 8, "a": 9, "a#": 10, "b": 11}
PAD, BASS, DROP, LEAD, KICK, SNARE, HAT = 1, 2, 3, 4, 5, 6, 7

# a bar a line: 16 rows, "+" an octave up, "-" one down
TUNE = [
    "f . . . a . c+ . . . a . g . . .", "g . . . a# . d+ . . . a# . a . . .", "a . . f . . d . . . f . a . . .", "g . . . . . c . d . e . . . . .",
    "f . . . a . c+ . . . f+ . e+ . . .", "d+ . . . c+ . a# . . . g . a# . . .", "a . c+ . a . f . g . a . e . . .", "f . . . . . . . c . . . . . . .",
    "d . . . f . a . . . d+ . c+ . . .", "a# . . . a . g . . . . . d . . .", "c . . . e . g . . . a# . a . . .", "a . . . . . f . . . . . c . . .",
    "d . . . f . a . . . d+ . f+ . . .", "e+ . d+ . c+ . a# . . . a . g . . .", "a . . c+ . . a# . . g . . e . . .", "f . . . f+ . . . f . . . . . . ."]
ROOT = ["f c", "g d", "d a-", "c g-", "f c", "a#- f", "f c", "f c", "d a-", "g- d", "c g-", "f a-", "d a-", "a#- c", "c c", "f c"]
CHORD = ["a c+", "a# d+", "f a", "g a#", "a c+", "f a#", "a c+", "a f", "f a", "g a#", "g a#", "a c+", "f a", "f a#", "g a#", "a f"]
LATE = [
    "d+ . a . f . a . d+ . f+ . e+ . d+ .", "c+ . g . e . g . c+ . e+ . d+ . c+ .", "a# . f . d . f . a# . d+ . c+ . a# .", "a . . . c#+ . . . e+ . . . a . . .",
    "d+ . a . f . a . d+ . f+ . g+ . f+ .", "e+ . c+ . g . c+ . e+ . d+ . c+ . d+ .", "a# . d+ . a# . g . a . c#+ . e+ . c#+ .", "d+ . . . a . . . d+ . . . . . . ."]
RUN = ["d d a- d", "c c g- c", "a#- a#- f a#-", "a- a- e a-", "d d a- d", "c c g- c", "g- g- a- a-", "d a- d d"]


def pitch(s, octave):
    n = NAMES[s.rstrip("+-")] + 12 * octave
    return note(n + 12 * s.count("+") - 12 * s.count("-"))


def lullaby():
    out = []
    for p in range(4):
        rows = b""
        for r in range(64):
            bar, q = p * 4 + r // 16, r % 16
            c = [cell(), cell(), cell(), cell()]
            n = TUNE[bar].split()[q]
            if n != ".":
                c[0] = cell(DROP, pitch(n, 1), 0xC, 42 if q % 8 == 0 else 33)
            if q in (0, 6, 8, 14):                                          # the bass skips
                c[1] = cell(BASS, pitch(ROOT[bar].split()[q // 8], 1), 0xC, 44 if q % 8 == 0 else 30)
            elif q in (3, 7, 11, 15):
                c[1] = cell(0, 0, 0xC, 0)
            if q in (4, 12):                                                # a soft chord on the off-beat
                c[2] = cell(LEAD, pitch(CHORD[bar].split()[q // 8], 1), 0xC, 14)
            elif q in (6, 14):
                c[2] = cell(0, 0, 0xC, 0)
            if q in (4, 12):
                c[3] = cell(SNARE, note(30), 0xC, 9)
            elif q % 4 == 2 or q == 0:
                c[3] = cell(HAT, note(26), 0xC, 9)
            rows += b"".join(c)
        out.append(rows)
    return out


def late():
    out = []
    for p in range(2):
        rows = b""
        for r in range(64):
            bar, q = p * 4 + r // 16, r % 16
            c = [cell(), cell(), cell(), cell()]
            n = LATE[bar].split()[q]
            if n != ".":
                c[0] = cell(DROP, pitch(n, 1), 0xC, 42 if q % 4 == 0 else 32)
            if q % 2 == 0:
                c[1] = cell(BASS, pitch(RUN[bar].split()[q // 4], 1), 0xC, 46 if q % 4 == 0 else 32)
            else:
                c[1] = cell(0, 0, 0xC, 8)
            if q == 0:
                c[2] = cell(PAD, pitch(RUN[bar].split()[0], 2), 0xC, 12)
            if q % 8 == 0:
                c[3] = cell(KICK, note(16), 0xC, 42)
            elif q % 8 == 4:
                c[3] = cell(SNARE, note(26), 0xC, 22)
            elif q % 2 == 0:
                c[3] = cell(HAT, note(26), 0xC, 13)
            rows += b"".join(c)
        out.append(rows)
    return out


def main():
    outdir = sys.argv[1] if len(sys.argv) > 1 else "."
    os.makedirs(outdir, exist_ok=True)
    smp = hm.instruments(seed=43) + [("kick", hm.kick(), 44, 0, 0), ("snare", hm.snare(), 26, 0, 0), ("hat", hm.hat(), 20, 0, 0)]
    with open(os.path.join(outdir, "tune.mod"), "wb") as f:
        f.write(hm.build_mod("bunny bedlam", smp, lullaby(), [0, 1, 2, 3], speed=6))
    with open(os.path.join(outdir, "late.mod"), "wb") as f:
        f.write(hm.build_mod("bunny late", smp, late(), [0, 1], speed=5))


if __name__ == "__main__":
    main()
