#!/usr/bin/env python3
"""Hippo Hose music: two 4-channel ProTracker MODs with the house instruments (games/common/tools/house_music.py;
docs/art-direction.md "Audio"): one tune, written for the game, a little brass-band march in F major that starts on the
two notes of an old fire engine's horn. tune.mod is the calm one (the title, the first houses); hurry.mod is the same
melody faster, with the snare drum and a walking bass, from the fifth house on (main.c, HURRY_HOUSE).

    make_music.py OUTDIR       -> OUTDIR/tune.mod, OUTDIR/hurry.mod

MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/hippohose/LICENSE.
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "..", "common", "tools"))
import house_music as hm  # noqa: E402
from house_music import cell, note  # noqa: E402

F = 5                                       # semitones over C
# the melody: 16 steps (2 rows each) a line, two bars; a digit is a degree of the major scale (7 = the next octave's f),
# "." holds, "-" is a rest. Two parts of 4 lines: the horn's call and its answers, then the trio.
PART_A = ["4.0. 4.0. 1234 5.4.", "4.0. 4.0. 3212 1.-.", "4.0. 4.0. 1234 5.7.", "6.5. 4.1. 2.1. 0.-."]
PART_B = ["5.5. 345. 4.2. 0.2.", "3.3. 123. 2.0. 4.-.", "5.5. 345. 4.2. 0.2.", "6.6. 456. 7.6. 5.4."]
# the chords, two a line: root (semitones over F) and the off-beat's two notes
CH = {"F": (0, 4, 7), "B": (5, 9, 12), "C": (7, 11, 14), "g": (2, 5, 9)}
BASS_A = ["FB", "FC", "FB", "CF"]
BASS_B = ["BF", "gF", "BF", "CC"]


def pitch(d, octave):
    return F + 12 * octave + hm.MAJOR[d % 7] + 12 * (d // 7)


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
                    c[0] = cell(3, note(pitch(int(s), 1)), 0xC, 40 if q % 8 == 0 else 32)
                elif s == "-":
                    c[0] = cell(0, 0, 0xC, 0)
            root, third, fifth = CH[chords[line][q // 16]]
            if q % 8 == 0:                                                      # left
                low = root if q % 16 == 0 else root + (7 if root < 5 else -5)
                c[1] = cell(2, note(F + low))
            elif hurry and q % 8 == 6:                                          # ... walking
                c[1] = cell(2, note(F + root + (4 if root in (0, 5, 7) else 3)), 0xC, 26)
            if q % 8 == 4:                                                      # right
                c[2] = cell(1, note(F + 12 + third), 0xC, 30)
            elif q % 8 == 6:
                c[2] = cell(1, note(F + 12 + fifth), 0xC, 18) if hurry else cell(0, 0, 0xC, 0)
            elif q % 8 == 0:
                c[2] = cell(0, 0, 0xC, 0)
            if hurry:                                                           # the snare: tum, ta ta-ka ta
                c[3] = (cell(5, note(12), 0xC, 44) if q % 16 == 0 else cell(6, note(12), 0xC, 28) if q % 8 == 4 else
                        cell(6, note(12), 0xC, 14) if q % 16 in (10, 11, 14) else cell())
            elif q % 8 == 4 or q in (28, 30):
                c[3] = cell(6, note(12), 0xC, 9)
            rows += b"".join(c)
        out.append(rows)
    return out


def build(hurry):
    smp = hm.instruments(seed=11) + [("kick", hm.kick(), 44, 0, 0), ("snare", hm.snare(), 26, 0, 0)]
    pats = patterns(PART_A, BASS_A, hurry) + patterns(PART_B, BASS_B, hurry)
    return hm.build_mod("hippo hose", smp, pats, [0, 1, 0, 1, 2, 3, 0, 1], speed=3 if hurry else 4)


def main():
    outdir = sys.argv[1] if len(sys.argv) > 1 else "."
    os.makedirs(outdir, exist_ok=True)
    for name, hurry in (("tune.mod", False), ("hurry.mod", True)):
        with open(os.path.join(outdir, name), "wb") as f:
            f.write(build(hurry))


if __name__ == "__main__":
    main()
