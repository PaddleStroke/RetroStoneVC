#!/usr/bin/env python3
"""Capybara Ferry music: two 4-channel ProTracker MODs with the house instruments (games/common/tools/house_music.py;
docs/art-direction.md "Audio"): one lazy river tune, written for the game, F major with a few blue corners, over a slow
syncopated bass. tune.mod is the calm one (the title, the first minute); rapids.mod is the same melody a little faster,
with a brushed beat and a busier bass, for when the river wakes up.

    make_music.py OUTDIR       -> OUTDIR/tune.mod, OUTDIR/rapids.mod

MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/capybaraferry/LICENSE.
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "..", "common", "tools"))
import house_music as hm  # noqa: E402
from house_music import cell, note  # noqa: E402

F = 5                                       # semitones over C
SCALE = [0, 2, 4, 5, 7, 9, 11]              # f g a b flat c d e
# the melody: 16 steps (2 rows each) a line, two bars of eighths; a digit is a degree of SCALE (7 = the next f), "."
# holds, "-" is a rest. It comes in late and leaves early, as the capybara does.
PART_A = ["--4. 5.4. 2... ..--", "--1. 2.3. 1... ..--", "--4. 5.4. 7..5 4...", "2.3. 1.0. 0... ----"]
PART_B = ["7... 6.5. 4.5. 2...", "--3. 4.5. 6... 5...", "7... 6.5. 4.2. 5...", "4.3. 2.1. 0... ----"]
# the chords, two a line: root (semitones over F), then the two notes of the off-beats
CH = {"F": (0, 4, 9), "d": (9, 12, 16), "g": (2, 5, 10), "C": (7, 10, 16), "B": (5, 9, 12), "a": (4, 7, 12)}
CH_A = ["Fd", "gC", "Fd", "gF"]
CH_B = ["da", "BC", "da", "gC"]


def pitch(d, octave):
    return F + 12 * octave + SCALE[d % 7] + 12 * (d // 7)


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
            if h in (0, 10):                                                    # the bass: one, and before four
                c[1] = cell(2, note(F + root))
            elif h == 6:
                c[1] = cell(2, note(F + root + (7 if root < 5 else -5)), 0xC, 30)
            elif fast and h == 14:
                c[1] = cell(2, note(F + root), 0xC, 22)
            if h in (4, 12):                                                    # the off-beats, soft
                c[2] = cell(1, note(F + 12 + third), 0xC, 20)
            elif h == 7:
                c[2] = cell(1, note(F + 12 + high), 0xC, 18)
            elif h in (6, 10):
                c[2] = cell(0, 0, 0xC, 0)
            if fast:
                c[3] = (cell(5, note(12), 0xC, 38) if h in (0, 10) else cell(6, note(12), 0xC, 18) if h in (4, 12) else
                        cell(7, note(24), 0xC, 16 if h % 4 == 2 else 9) if q % 2 == 0 else cell())
            elif h in (4, 12):
                c[3] = cell(7, note(24), 0xC, 10)
            elif h == 7:
                c[3] = cell(7, note(24), 0xC, 6)
            rows += b"".join(c)
        out.append(rows)
    return out


def build(fast):
    smp = hm.instruments(seed=5) + [("kick", hm.kick(), 44, 0, 0), ("snare", hm.snare(), 26, 0, 0),
                                    ("hat", hm.hat(), 20, 0, 0)]
    pats = patterns(PART_A, CH_A, fast) + patterns(PART_B, CH_B, fast)
    return hm.build_mod("capybara ferry", smp, pats, [0, 1, 0, 1, 2, 3, 0, 1], speed=4 if fast else 5)


def main():
    outdir = sys.argv[1] if len(sys.argv) > 1 else "."
    os.makedirs(outdir, exist_ok=True)
    for name, fast in (("tune.mod", False), ("rapids.mod", True)):
        with open(os.path.join(outdir, name), "wb") as f:
            f.write(build(fast))


if __name__ == "__main__":
    main()
