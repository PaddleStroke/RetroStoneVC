#!/usr/bin/env python3
"""Panda Plates music: two 4-channel ProTracker MODs with the house instruments (games/common/tools/house_music.py;
docs/art-direction.md "Audio"): one tune, written for the game, in the five notes of G major pentatonic over a circus
oom-pah. tune.mod is the calm one (the title, the first minute); hurry.mod is the same melody faster, with drums and a
running bass, for when every pole has its plate.

    make_music.py OUTDIR       -> OUTDIR/tune.mod, OUTDIR/hurry.mod

MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/pandaplates/LICENSE.
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "..", "common", "tools"))
import house_music as hm  # noqa: E402
from house_music import cell, note  # noqa: E402

G = 7                                       # semitones over C
PENTA = [0, 2, 4, 7, 9]                     # g a b d e
# the melody: 16 steps (2 rows each) a line, two bars; a digit is a degree of PENTA (5 = the next octave's g),
# "." holds, "-" is a rest. Two parts of 4 lines: the call and answer, then a turn higher up.
PART_A = ["2.12 3.2. 0.12 1.-.", "2.12 3.5. 4.32 3.-.", "5.45 3.2. 0.23 2.1.", "2.10 1.3. 0.0- 0.-."]
PART_B = ["5.67 6.5. 4.56 5.-.", "7.65 4.3. 4.54 3.-.", "5.67 6.5. 4.32 4.5.", "3.21 2.1. 0.1- 0.-."]
# the chords, two a line: root (semitone over G) and the off-beat's two notes
CH = {"G": (0, 4, 7), "C": (5, 9, 12), "D": (7, 11, 14), "e": (9, 12, 16), "a": (2, 5, 9)}
BASS_A = ["GG", "eD", "CG", "DG"]
BASS_B = ["CG", "eD", "Ca", "DG"]


def pitch(d, octave):
    return G + 12 * octave + PENTA[d % 5] + 12 * (d // 5)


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
            if q % 8 == 0:                                                      # oom
                low = root if q % 16 == 0 else root + (7 if root < 5 else -5)
                c[1] = cell(2, note(G + low))
            elif hurry and q % 8 in (2, 6):
                c[1] = cell(2, note(G + root), 0xC, 24)
            if q % 8 == 4:                                                      # pah
                c[2] = cell(1, note(G + 12 + third), 0xC, 30)
            elif q % 8 == 6:
                c[2] = cell(1, note(G + 12 + fifth), 0xC, 18) if hurry else cell(0, 0, 0xC, 0)
            elif q % 8 == 0:
                c[2] = cell(0, 0, 0xC, 0)
            if hurry:
                c[3] = (cell(5, note(12), 0xC, 44) if q % 8 == 0 else cell(6, note(12), 0xC, 26) if q % 8 == 4 else
                        cell(7, note(24), 0xC, 20) if q % 2 == 0 else cell())
            elif q % 8 == 4 or q == 30:
                c[3] = cell(7, note(24), 0xC, 12)
            rows += b"".join(c)
        out.append(rows)
    return out


def build(hurry):
    smp = hm.instruments(seed=5) + [("kick", hm.kick(), 44, 0, 0), ("snare", hm.snare(), 26, 0, 0),
                                    ("hat", hm.hat(), 20, 0, 0)]
    pats = patterns(PART_A, BASS_A, hurry) + patterns(PART_B, BASS_B, hurry)
    # the speed is set in channel 4 of the first row: patterns 0's first cell there keeps its note
    return hm.build_mod("panda plates", smp, pats, [0, 1, 0, 1, 2, 3, 0, 1], speed=3 if hurry else 4)


def main():
    outdir = sys.argv[1] if len(sys.argv) > 1 else "."
    os.makedirs(outdir, exist_ok=True)
    for name, hurry in (("tune.mod", False), ("hurry.mod", True)):
        with open(os.path.join(outdir, name), "wb") as f:
            f.write(build(hurry))


if __name__ == "__main__":
    main()
