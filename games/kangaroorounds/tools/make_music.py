#!/usr/bin/env python3
"""Kangaroo Rounds music: two 4-channel ProTracker MODs with the house instruments (games/common/tools/house_music.py;
docs/art-direction.md "Audio"): one tune, written for the game, a bouncing two-step in G mixolydian for a country fair.
tune.mod is the relaxed one (the title, a bout); hurry.mod is the same melody faster, with drums and a walking bass, for the
rival's last blow, the champion and the lap of honour.

    make_music.py OUTDIR       -> OUTDIR/tune.mod, OUTDIR/hurry.mod

MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/kangaroorounds/LICENSE.
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "..", "common", "tools"))
import house_music as hm  # noqa: E402
from house_music import cell, note  # noqa: E402

G = 7                                       # semitones over C
SCALE = (0, 2, 4, 5, 7, 9, 10)              # mixolydian
# the melody: 16 steps (2 rows each) a line, two bars; a letter is a degree (a = g ... h = the next g), "." holds, "-" is a
# rest. A: hop, hop, a look around. B: it leans back low, then comes up with a run.
PART_A = ["a-e- ef.d c.-c d.-.", "b-f- fg.e d.-d e.-.", "a-e- eg.h g.-f e.-.", "d.c- bc.d a.-a a.-."]
PART_B = ["g.gf e.-e f.fd b.-.", "e.ed c.-c d.dc a.-.", "c-d- e-f. g-gf e-c.", "b.d. f.e. d.b. a.--"]
# the chords, two a line: root (semitone over G) and the off-beat's three notes
CH = {"G": (0, 7, 12, 16), "F": (-2, 5, 10, 14), "C": (5, 9, 12, 17), "D": (7, 9, 14, 18), "e": (-3, 7, 9, 16)}
CHORDS_A = ["GC", "FG", "eC", "FG"]
CHORDS_B = ["CF", "CG", "CC", "FG"]


def pitch(ch, octave):
    d = ord(ch) - ord("a")
    return G + 12 * octave + SCALE[d % 7] + 12 * (d // 7)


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
                    c[0] = cell(3, note(pitch(s, 1)), 0xC, 40 if q % 8 == 0 else 32)
                elif s == "-":
                    c[0] = cell(0, 0, 0xC, 0)
            low, t1, t2, t3 = CH[chords[line][q // 16]]
            if q % 8 == 0:                                                      # the bass: down, up, a two-step
                c[1] = cell(2, note(G + low + (0 if q % 16 == 0 else 7 if low <= 0 else -5)))
            elif q % 16 == 14:
                c[1] = cell(2, note(G + low + 2), 0xC, 26)
            elif hurry and q % 4 == 2:
                c[1] = cell(2, note(G + low + 12), 0xC, 20)
            if q % 8 == 4:                                                      # the squeeze box: off the beat
                c[2] = cell(3, note(G + t1), 0xC, 15)
            elif q % 8 == 5:
                c[2] = cell(3, note(G + t2), 0xC, 14)
            elif q % 8 == 6 and (hurry or q % 16 == 6):
                c[2] = cell(3, note(G + t3), 0xC, 13)
            if hurry:
                c[3] = (cell(5, note(12), 0xC, 44) if q % 8 == 0 else cell(6, note(12), 0xC, 28) if q % 8 == 4 else
                        cell(7, note(24), 0xC, 20) if q % 2 == 0 else cell())
            elif q % 8 == 0:                                                    # a foot on the boards, a shaker
                c[3] = cell(5, note(12), 0xC, 18)
            elif q % 8 in (4, 7):
                c[3] = cell(7, note(24), 0xC, 13 if q % 8 == 4 else 6)
            rows += b"".join(c)
        out.append(rows)
    return out


def build(hurry):
    smp = hm.instruments(seed=11) + [("kick", hm.kick(), 44, 0, 0), ("snare", hm.snare(), 26, 0, 0),
                                     ("hat", hm.hat(), 20, 0, 0)]
    pats = patterns(PART_A, CHORDS_A, hurry) + patterns(PART_B, CHORDS_B, hurry)
    return hm.build_mod("kangaroo rounds", smp, pats, [0, 1, 0, 1, 2, 3, 0, 1], speed=3 if hurry else 4)


def main():
    outdir = sys.argv[1] if len(sys.argv) > 1 else "."
    os.makedirs(outdir, exist_ok=True)
    for name, hurry in (("tune.mod", False), ("hurry.mod", True)):
        with open(os.path.join(outdir, name), "wb") as f:
            f.write(build(hurry))


if __name__ == "__main__":
    main()
