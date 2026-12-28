#!/usr/bin/env python3
"""Gibbon Gongs music: two 4-channel ProTracker MODs with the house instruments (games/common/tools/house_music.py;
docs/art-direction.md "Audio"), our own tune in five notes, like a village gong orchestra: a slow low gong, a middle
part that goes round, and a quick upper part that answers it on the off-beat.
  tune.mod    on the bough: unhurried
  map.mod     the title and the map: the low half of it alone, half as fast

    make_music.py OUTDIR       -> OUTDIR/tune.mod, OUTDIR/map.mod

MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/towertoss/LICENSE.
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "..", "common", "tools"))
import house_music as hm  # noqa: E402
from house_music import cell, note  # noqa: E402

D = 2                                       # semitones over C
FIVE = [0, 2, 5, 7, 9]                      # d e g a b
# 16 steps (2 rows each) a line; a letter is a degree (a = d ... f = the next octave's d), "." holds
TUNE = ["c..d ..e. d..c b...", "c..e ..f. e.d. c...", "h..g ..e. f..e d...", "c.d. e.d. c..b a..."]
TUNE2 = ["f..e ..d. e..f g...", "h..g ..f. e.f. d...", "c..d ..c. b..c d...", "e.d. c.b. a..b a..."]
ROUND = ["acbd", "bdce", "acbd", "cbab"]    # the middle part, 4 steps a letter
LOW = ["ad", "ec", "ab", "da"]              # the great gong: 8 steps a letter


def pitch(ch, octave):
    d = ord(ch) - ord("a")
    return D + 12 * octave + FIVE[d % 5] + 12 * (d // 5)


def patterns(part, calm):
    out = []
    for p in range(2):
        rows = b""
        for r in range(64):
            line, q = p * 2 + r // 32, r % 32
            c = [cell(), cell(), cell(), cell()]
            s = part[line].replace(" ", "")[q // 2]
            if q % 2 == 0 and s.isalpha() and (not calm or q % 8 == 0):
                c[0] = cell(4 if calm else 3, note(pitch(s, 1)), 0xC, 26 if calm else 38 if q % 8 == 0 else 30)
            if q % 16 == 0:
                c[1] = cell(2, note(pitch(LOW[line][q // 16], 0)), 0xC, 44)
            m = ROUND[line][q // 8]
            if q % 8 == 2 or (q % 8 == 6 and not calm):
                c[2] = cell(1, note(pitch(m, 1)), 0xC, 20 if q % 8 == 2 else 14)
            if not calm and q % 8 == 4:
                c[3] = cell(7, note(24), 0xC, 10)
            elif not calm and q % 16 == 14:
                c[3] = cell(7, note(28), 0xC, 7)
            rows += b"".join(c)
        out.append(rows)
    return out


def build(calm):
    smp = hm.instruments(seed=7) + [("kick", hm.kick(), 44, 0, 0), ("snare", hm.snare(), 26, 0, 0), ("hat", hm.hat(), 20, 0, 0)]
    return hm.build_mod("gibbon gongs", smp, patterns(TUNE, calm) + patterns(TUNE2, calm), [0, 1, 0, 1, 2, 3], speed=7 if calm else 5)


def main():
    outdir = sys.argv[1] if len(sys.argv) > 1 else "."
    os.makedirs(outdir, exist_ok=True)
    for name, calm in (("tune.mod", False), ("map.mod", True)):
        with open(os.path.join(outdir, name), "wb") as f:
            f.write(build(calm))


if __name__ == "__main__":
    main()
