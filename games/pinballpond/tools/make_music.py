#!/usr/bin/env python3
"""Pinball Pond music: three 4-channel ProTracker MODs with the house instruments (games/common/tools/house_music.py;
docs/art-direction.md "Audio"): one tune, written for the game, over a rocking bass in F.
  tune.mod    the day: plucked, unhurried, a little frog of an off-beat
  night.mod   from the heron on: the same melody lower, slower and half as many notes, over held chords
  multi.mod   three balls: the tune fast, with drums and a running bass

    make_music.py OUTDIR       -> OUTDIR/tune.mod, OUTDIR/night.mod, OUTDIR/multi.mod

MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/pinballpond/LICENSE.
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "..", "common", "tools"))
import house_music as hm  # noqa: E402
from house_music import cell, note  # noqa: E402

F = 5                                       # semitones over C
LYDIAN = [0, 2, 4, 6, 7, 9, 11]             # f g a b c d e: the raised fourth is the water in it
# the melody: 16 steps (2 rows each) a line; a letter is a degree (a = f, h = the next octave's f), "." holds, "-" rests
PART_A = ["e..c .d.. e.g. f...", "d..b .c.. d.f. e...", "c.e. g..h .g.f e...", "d.f. e..c b.d. a.-."]
PART_B = ["h.j. i..g .h.. g...", "g.i. h..f .g.. e...", "f.g. h.g. f.e. d...", "e.c. d.b. a..- a.-."]
# two chords a line: the root (semitone over F), then the off-beat's two notes
CH = {"F": (0, 4, 7), "G": (2, 6, 9), "a": (4, 7, 11), "C": (7, 11, 14), "d": (9, 12, 16), "e": (11, 14, 18)}
BASS_A = ["Fd", "GC", "FC", "GF"]
BASS_B = ["dF", "Ca", "dG", "CF"]


def pitch(ch, octave):
    d = ord(ch) - ord("a")
    return F + 12 * octave + LYDIAN[d % 7] + 12 * (d // 7)


def patterns(part, chords, kind):
    """4 lines of 32 rows -> two 64-row patterns; kind: day, night, multi"""
    out = []
    night, multi = kind == "night", kind == "multi"
    for p in range(2):
        rows = b""
        for r in range(64):
            line, q = p * 2 + r // 32, r % 32
            c = [cell(), cell(), cell(), cell()]
            s = part[line].replace(" ", "")[q // 2]
            if q % 2 == 0 and s.isalpha() and (not night or q % 8 in (0, 6)):
                c[0] = cell(4 if night else 3, note(pitch(s, 0 if night else 1)), 0xC, (28 if night else 40) if q % 8 == 0 else (22 if night else 32))
            elif q % 2 == 0 and s == "-":
                c[0] = cell(0, 0, 0xC, 0)
            root, third, fifth = CH[chords[line][q // 16]]
            low = root if root < 8 else root - 12
            if multi:
                if q % 4 == 0:
                    c[1] = cell(2, note(F + low + (12 if q % 8 == 4 else 0)), 0xC, 40)
            elif q % 16 == 0 or (not night and q % 16 == 6):
                c[1] = cell(2, note(F + low))
            elif not night and q % 16 == 10:
                c[1] = cell(2, note(F + low + 7), 0xC, 34)
            if night:
                if q % 16 == 0:
                    c[2] = cell(1, note(F + third + (12 if third < 7 else 0)), 0xC, 22)
                elif q % 16 == 8:
                    c[2] = cell(1, note(F + fifth), 0xC, 16)
            elif q % 8 == 4:
                c[2] = cell(1, note(F + 12 + third), 0xC, 26)
            elif q % 8 == 6:
                c[2] = cell(1, note(F + 12 + fifth), 0xC, 18)
            elif q % 8 == 0:
                c[2] = cell(0, 0, 0xC, 0)
            if multi:
                c[3] = (cell(5, note(12), 0xC, 44) if q % 8 == 0 else cell(6, note(12), 0xC, 26) if q % 8 == 4 else
                        cell(7, note(24), 0xC, 20) if q % 2 == 0 else cell())
            elif not night and q % 16 in (4, 12, 14):
                c[3] = cell(7, note(24), 0xC, 12)
            rows += b"".join(c)
        out.append(rows)
    return out


def build(kind):
    smp = hm.instruments(seed=5) + [("kick", hm.kick(), 44, 0, 0), ("snare", hm.snare(), 26, 0, 0), ("hat", hm.hat(), 20, 0, 0)]
    pats = patterns(PART_A, BASS_A, kind) + patterns(PART_B, BASS_B, kind)
    return hm.build_mod("pinball pond", smp, pats, [0, 1, 0, 1, 2, 3, 0, 1], speed={"day": 4, "night": 6, "multi": 3}[kind])


def main():
    outdir = sys.argv[1] if len(sys.argv) > 1 else "."
    os.makedirs(outdir, exist_ok=True)
    for name, kind in (("tune.mod", "day"), ("night.mod", "night"), ("multi.mod", "multi")):
        with open(os.path.join(outdir, name), "wb") as f:
            f.write(build(kind))


if __name__ == "__main__":
    main()
