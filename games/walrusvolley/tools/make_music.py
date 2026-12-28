#!/usr/bin/env python3
"""Walrus Volley music: two 4-channel ProTracker MODs with the house instruments (games/common/tools/house_music.py;
docs/art-direction.md "Audio"): one tune, written for the game, a lazy beach shuffle in D major. tune.mod is the relaxed
one (the title, a match); hurry.mod is the same melody faster, with drums and a running bass, for a match point and the
endless rally.

    make_music.py OUTDIR       -> OUTDIR/tune.mod, OUTDIR/hurry.mod

MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/walrusvolley/LICENSE.
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "..", "common", "tools"))
import house_music as hm  # noqa: E402
from house_music import cell, note  # noqa: E402

D = 2                                       # semitones over C
SCALE = hm.MAJOR
# the melody: 16 steps (2 rows each) a line, one bar of 4; a letter is a degree of D major (a = d ... h = the next d),
# "." holds, "-" is a rest. A: a waddle down and up; B: it climbs to the smash.
PART_A = ["e..g e.c. d..c a.-.", "b..d c.b. a..b c.-.", "e..g h.g. f..d f.-.", "g.f. e.d. b.c. a.-."]
PART_B = ["c.e. g..e f.f. d.-.", "d.f. h..f g.g. e.-.", "h..i h.g. f..g f.d.", "e.d. c.b. e... --.-"]
# the chords, two a line: root (semitone over D) and the off-beat's three notes
CH = {"D": (0, 4, 7, 12), "G": (5, 9, 12, 17), "A": (7, 11, 14, 19), "b": (9, 12, 16, 21), "e": (2, 5, 9, 14)}
BASS_A = ["DG", "AD", "bG", "AD"]
BASS_B = ["DG", "GD", "GA", "AA"]


def pitch(ch, octave):
    d = ord(ch) - ord("a")
    return D + 12 * octave + SCALE[d % 7] + 12 * (d // 7)


def patterns(part, chords, hurry):
    """4 lines of 32 rows -> two 64-row patterns"""
    out = []
    for p in range(2):
        rows = b""
        for r in range(64):
            line, q = p * 2 + r // 32, r % 32
            c = [cell(), cell(), cell(), cell()]
            steps = part[line].replace(" ", "")
            if q % 2 == 0:
                s = steps[q // 2]
                if s.isalpha():
                    c[0] = cell(3, note(pitch(s, 1)), 0xC, 42 if q % 8 == 0 else 34)
                elif s == "-":
                    c[0] = cell(0, 0, 0xC, 0)
            low, t1, t2, t3 = CH[chords[line][q // 16]]
            if q % 16 in (0, 6):                                                # the bass: long, short ... long
                c[1] = cell(2, note(D + low))
            elif q % 16 == 12:
                c[1] = cell(2, note(D + low + (7 if low < 5 else -5)))
            elif hurry and q % 4 == 2:
                c[1] = cell(2, note(D + low), 0xC, 22)
            if q % 8 == 4:                                                      # the little guitar: off the beat, up and down
                c[2] = cell(3, note(D + 12 + t1), 0xC, 16)
            elif q % 8 == 5:
                c[2] = cell(3, note(D + 12 + t2), 0xC, 14)
            elif q % 8 == 6:
                c[2] = cell(3, note(D + 12 + t3), 0xC, 14 if q % 16 == 14 or hurry else 8)
            if hurry:
                c[3] = (cell(5, note(12), 0xC, 44) if q % 16 in (0, 10) else cell(6, note(12), 0xC, 26) if q % 8 == 4 else
                        cell(7, note(24), 0xC, 20) if q % 2 == 0 else cell())
            elif q % 4 == 0:                                                    # a shaker
                c[3] = cell(7, note(24), 0xC, 14 if q % 8 == 4 else 7)
            elif q % 8 == 6:
                c[3] = cell(7, note(24), 0xC, 6)
            rows += b"".join(c)
        out.append(rows)
    return out


def build(hurry):
    smp = hm.instruments(seed=7) + [("kick", hm.kick(), 44, 0, 0), ("snare", hm.snare(), 26, 0, 0),
                                    ("hat", hm.hat(), 20, 0, 0)]
    pats = patterns(PART_A, BASS_A, hurry) + patterns(PART_B, BASS_B, hurry)
    return hm.build_mod("walrus volley", smp, pats, [0, 1, 0, 1, 2, 3, 0, 1], speed=3 if hurry else 4)


def main():
    outdir = sys.argv[1] if len(sys.argv) > 1 else "."
    os.makedirs(outdir, exist_ok=True)
    for name, hurry in (("tune.mod", False), ("hurry.mod", True)):
        with open(os.path.join(outdir, name), "wb") as f:
            f.write(build(hurry))


if __name__ == "__main__":
    main()
