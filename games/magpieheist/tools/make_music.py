#!/usr/bin/env python3
"""Magpie Heist music: two 4-channel ProTracker MODs with the house instruments (games/common/tools/house_music.py;
docs/art-direction.md "Audio"), written for the game. tune: a burglar's swing in D minor, a walking bass, a plucked tune on
its toes, a finger snap; bars of 12 rows (three a beat), four a pattern. alarm: the same key at a run, a bell that never stops.

    make_music.py OUTDIR       -> OUTDIR/tune.mod, OUTDIR/alarm.mod

MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/magpieheist/LICENSE.
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "..", "common", "tools"))
import house_music as hm  # noqa: E402
from house_music import cell, note  # noqa: E402

NAMES = {"c": 0, "c#": 1, "d": 2, "e": 4, "f": 5, "f#": 6, "g": 7, "g#": 8, "a": 9, "a#": 10, "b": 11}
PAD, BASS, DROP, LEAD, KICK, SNARE, HAT = 1, 2, 3, 4, 5, 6, 7

# the tune, a bar a line: 12 rows, "+" an octave up, "-" one down
TUNE = [
    "d . . f . g . . a . . .", "g . f . . d . . . . . .", "g . . a# . a . . g . f .", "a . . . . c# . . e . . .",
    "d . . f . g . . a . . .", "g . f . . d . . . . . .", "g . a# . . d+ . . c+ . a .", "d+ . . . . . a . g . f .",
    "c+ . . a . . f . . a . .", "a# . a . . g . . . . d .", "a . . f . . d . . f . .", "e . f . . g . . g# . a .",
    "d . . f . g . . a . . .", "g . f . . d . . c . d .", "f . . e . d . . c# . e .", "d . . . . . . . . . . ."]
WALK = ["d f a g", "d c a- c", "g a# a g", "a g e c#", "d f a g", "d c a- c", "g a# c+ c", "d+ c+ a a-",
        "f a c+ a", "a# a g f", "d f a f", "e e a a-", "d f a g", "d c a- a-", "g g a a-", "d a- d a-"]
CHORD = ["f a", "f a", "a# d", "g c#", "f a", "f a", "a# d", "f a", "a c", "d f", "f a", "g c#", "f a", "f a", "a# c#", "f a"]


def pitch(s, octave):
    n = NAMES[s.rstrip("+-")] + 12 * octave
    return note(n + 12 * s.count("+") - 12 * s.count("-"))


def swing():
    out = []
    for p in range(4):
        rows = b""
        for r in range(64):
            c = [cell(), cell(), cell(), cell()]
            if r < 48:
                bar, q = p * 4 + r // 12, r % 12
                n = TUNE[bar].split()[q]
                if n != ".":
                    c[0] = cell(DROP, pitch(n, 1), 0xC, 44 if q % 3 == 0 else 34)
                if q % 3 == 0:                                              # the bass walks, a step a beat
                    c[1] = cell(BASS, pitch(WALK[bar].split()[q // 3], 1), 0xC, 46 if q % 6 == 0 else 38)
                elif q % 3 == 2:
                    c[1] = cell(0, 0, 0xC, 0)
                if q in (5, 11):                                            # two soft chords behind the beat
                    c[2] = cell(LEAD, pitch(CHORD[bar].split()[q // 6], 2), 0xC, 15)
                elif q in (7, 1):
                    c[2] = cell(0, 0, 0xC, 0)
                if q in (3, 9):                                             # the snap
                    c[3] = cell(SNARE, note(30), 0xC, 13)
                elif q in (0, 6, 5, 11):
                    c[3] = cell(HAT, note(26), 0xC, 12 if q % 6 == 0 else 7)
                if r == 47:
                    c[2] = cell(0, 0, 0xD, 0)                               # on to the next pattern
            rows += b"".join(c)
        out.append(rows)
    return out


RUN = ["d d d d c c a# a", "d d d d f f e c#"]
RIFF = [["d+ . a . d+ . a . f+ . d+ . a . g .", "a# . g . a# . g . a . e . c# . e ."],
        ["d+ . d+ . c+ . a . a# . a . g . f .", "e . f . g . a . a# . c#+ . e+ . a ."]]


def chase():
    out = []
    for p in range(2):
        rows = b""
        for r in range(64):
            half, q = r // 16 % 2, r % 16
            c = [cell(), cell(), cell(), cell()]
            n = RIFF[p][half].split()[q]
            if n != ".":
                c[0] = cell(DROP, pitch(n, 1), 0xC, 44 if q % 4 == 0 else 34)
            if q % 2 == 0:
                c[1] = cell(BASS, pitch(RUN[half].split()[q // 2], 1), 0xC, 48 if q % 4 == 0 else 38)
            else:
                c[1] = cell(0, 0, 0xC, 10)
            if q % 8 in (0, 4):                                             # the bell: up, down
                c[2] = cell(LEAD, pitch("a" if q % 8 == 0 else "f", 2), 0xC, 13)
            elif q % 4 == 3:
                c[2] = cell(0, 0, 0xC, 0)
            if q % 8 == 0:
                c[3] = cell(KICK, note(16), 0xC, 44)
            elif q % 8 == 4:
                c[3] = cell(SNARE, note(26), 0xC, 24)
            elif q % 2 == 0:
                c[3] = cell(HAT, note(26), 0xC, 14)
            rows += b"".join(c)
        out.append(rows)
    return out


def main():
    outdir = sys.argv[1] if len(sys.argv) > 1 else "."
    os.makedirs(outdir, exist_ok=True)
    smp = hm.instruments(seed=11) + [("kick", hm.kick(), 44, 0, 0), ("snare", hm.snare(), 26, 0, 0), ("hat", hm.hat(), 20, 0, 0)]
    with open(os.path.join(outdir, "tune.mod"), "wb") as f:
        f.write(hm.build_mod("magpie heist", smp, swing(), [0, 1, 2, 3], speed=7))
    with open(os.path.join(outdir, "alarm.mod"), "wb") as f:
        f.write(hm.build_mod("magpie alarm", smp, chase(), [0, 1], speed=4))


if __name__ == "__main__":
    main()
