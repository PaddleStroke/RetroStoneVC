#!/usr/bin/env python3
"""Weasel, Again music: one 4-channel ProTracker MOD with the house instruments (games/common/tools/house_music.py;
docs/art-direction.md "Audio"): a tiptoe in A minor, written for the game. The band is the weasels: main.c lets one
channel more be heard with each past self (rs_music_mute): channel 1 the bass on its toes, 4 the brushes, then 2 the
tune, then 3 the answers.

    make_music.py OUTDIR       -> OUTDIR/tune.mod

MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/weaselagain/LICENSE.
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "..", "common", "tools"))
import house_music as hm  # noqa: E402
from house_music import cell, note  # noqa: E402

A = 9                                       # semitones over C
SCALE = [0, 2, 3, 5, 7, 8, 11]              # a harmonic minor: a b c d e f g#
# a bar is 16 rows, a character 2 rows: a digit is a degree over a, "+" before it an octave up, "." holds, "-" is a rest
TUNE = ["0-2-4-3.", "2-1-0-..", "0-2-4-6.", "4.--4-3-", "5-5-4-3.", "4-4-2-0.", "1-3-6-3.", "0.------",
        "+0-6-5-4.", "5-4-3-2.", "4-3-2-1.", "2.--1-0-", "3-3-4-5.", "4-2-0-2.", "1-2-3-6.", "+0.----4-"]
ANSWER = ["-----2-4", "------4-", "-----4-2", "--1-1---", "-----0-0", "-----4-2", "-----1-1", "--4-2-0-",
          "-----2-2", "-----0-0", "-----4-4", "--0-0---", "-----0-3", "-----4-4", "-----3-3", "--2-4---"]
BASS = ["0424", "0424", "0424", "4141", "3030", "0424", "4141", "0400", "0424", "3030", "4141", "0424", "3030", "0424", "4141", "0400"]


def steps(line):
    out, up = [], 0
    for ch in line:
        if ch == "+":
            up = 7
            continue
        out.append((int(ch) + up) if ch.isdigit() else ch)
        up = 0
    return (out + ["-"] * 8)[:8]


def pitch(d, octave):
    return A - 12 + 12 * octave + SCALE[d % 7] + 12 * (d // 7)


def patterns():
    out = []
    for p in range(4):
        rows = b""
        for r in range(64):
            bar, q = p * 4 + r // 16, r % 16
            c = [cell(), cell(), cell(), cell()]
            if q % 4 == 0:                                                  # the bass: one paw after the other
                c[0] = cell(2, note(pitch(int(BASS[bar][q // 4]), 1)), 0xC, 52 if q % 8 == 0 else 40)
            elif q % 4 == 3:
                c[0] = cell(0, 0, 0xC, 0)
            if q % 2 == 0:
                for ch, src, smp, octave, vol in ((1, TUNE, 3, 2, 40), (2, ANSWER, 1, 2, 28)):
                    s = steps(src[bar])[q // 2]
                    if isinstance(s, int):
                        c[ch] = cell(smp, note(pitch(s, octave)), 0xC, vol if q % 8 == 0 else vol - 6)
                    elif s == "-":
                        c[ch] = cell(0, 0, 0xC, 0)
            if q in (4, 12):                                                # the brushes
                c[3] = cell(6, note(24), 0xC, 14)
            elif q % 2 == 0 or q == 15:
                c[3] = cell(7, note(24), 0xC, 16 if q % 8 == 0 else 9)
            rows += b"".join(c)
        out.append(rows)
    return out


def main():
    outdir = sys.argv[1] if len(sys.argv) > 1 else "."
    os.makedirs(outdir, exist_ok=True)
    smp = hm.instruments(seed=7) + [("kick", hm.kick(), 44, 0, 0), ("snare", hm.snare(), 26, 0, 0), ("hat", hm.hat(), 20, 0, 0)]
    with open(os.path.join(outdir, "tune.mod"), "wb") as f:
        f.write(hm.build_mod("weasel again", smp, patterns(), [0, 1, 0, 1, 2, 3], speed=4))


if __name__ == "__main__":
    main()
