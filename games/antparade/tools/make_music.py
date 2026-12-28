#!/usr/bin/env python3
"""Crumb Parade music: two 4-channel ProTracker MODs with the house instruments (games/common/tools/house_music.py;
docs/art-direction.md "Audio"), written for the game. march: a small band's street march in F, the tune on a pluck, an
oom-pah of bass and horns, a side drum that rolls into every fourth bar. hurry: the same band in D minor, at the double.

    make_music.py OUTDIR       -> OUTDIR/march.mod, OUTDIR/hurry.mod

MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/antparade/LICENSE.
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "..", "common", "tools"))
import house_music as hm  # noqa: E402
from house_music import cell, note  # noqa: E402

NAMES = {"c": 0, "c#": 1, "d": 2, "d#": 3, "e": 4, "f": 5, "f#": 6, "g": 7, "g#": 8, "a": 9, "a#": 10, "b": 11}
BASS, DROP, LEAD, KICK, SNARE, HAT = 2, 3, 4, 5, 6, 7

# a bar a line: 8 half beats of 2 rows, "+" an octave up, "-" one down; "." rests, "_" the note before rings on
MARCH = [
    "f . a c+ a . f .", "g g a a# g _ . .", "e . g a# g . e .", "f f g a f _ . c",
    "f . a c+ d+ . c+ .", "a# a g a a# _ . .", "a . f d e . g .", "f . f f f _ . .",
    "d+ . c+ a# a . a# .", "c+ a f a c+ _ . .", "a# . a g f . g .", "a . g . c _ d e",
    "f . a c+ f+ . d+ .", "c+ a# g a# d+ _ . .", "c+ . a f g . e .", "f . a . f _ . ."]
MCHORD = ["f a c", "c e a#", "c e a#", "f a c", "f a d", "a# d g", "c e g", "f a c",
          "a# d f", "f a c", "a# d g", "c e g", "f a c", "a# d g", "c e g", "f a c"]
HURRY = [
    "d d f a d+ . a .", "a# a g f e _ . .", "e e g a# c#+ . a# .", "a g f e d _ . .",
    "f f a c+ f+ . c+ .", "d+ c+ a# a g _ . .", "a . a# a g# . a .", "d+ . a . d _ . ."]
HCHORD = ["d f a", "g a# d", "a c# e", "d f a", "f a c", "g a# d", "a c# e", "d f a"]


def pitch(s, octave):
    n = NAMES[s.rstrip("+-")] + 12 * octave
    return note(n + 12 * s.count("+") - 12 * s.count("-"))


def band(tune, chords, drums, loud):
    out = []
    for p in range(len(tune) // 4):
        rows = b""
        for r in range(64):
            bar, q = p * 4 + r // 16, r % 16
            c = [cell(), cell(), cell(), cell()]
            if q % 2 == 0:
                n = tune[bar].split()[q // 2]
                if n not in "._":
                    c[0] = cell(DROP, pitch(n, 1), 0xC, 44 if q % 8 == 0 else 36)
            ch = chords[bar].split()
            if q % 8 == 0:                                                  # oom ...
                c[1] = cell(BASS, pitch(ch[0 if q == 0 else 2], 0 if ch[0 if q == 0 else 2] > "e" and q else 1) if q else pitch(ch[0], 1), 0xC, 46)
            elif q % 8 == 3:
                c[1] = cell(0, 0, 0xC, 0)
            if q % 8 == 4:                                                  # ... pah
                c[2] = cell(LEAD, pitch(ch[1 if q == 4 else 2], 2), 0xC, 17)
            elif q % 8 == 6:
                c[2] = cell(0, 0, 0xC, 0)
            d = drums[1 if bar % 4 == 3 else 0][q]
            if d != ".":
                c[3] = {"k": cell(KICK, note(16), 0xC, 34 + loud), "S": cell(SNARE, note(28), 0xC, 17 + loud), "s": cell(SNARE, note(30), 0xC, 8 + loud // 2),
                        "h": cell(HAT, note(26), 0xC, 10 + loud // 2)}[d]
            rows += b"".join(c)
        out.append(rows)
    return out


def main():
    outdir = sys.argv[1] if len(sys.argv) > 1 else "."
    os.makedirs(outdir, exist_ok=True)
    smp = hm.instruments(seed=17) + [("kick", hm.kick(), 44, 0, 0), ("snare", hm.snare(), 26, 0, 0), ("hat", hm.hat(), 20, 0, 0)]
    with open(os.path.join(outdir, "march.mod"), "wb") as f:
        f.write(hm.build_mod("crumb parade", smp, band(MARCH, MCHORD, ("k...S.s.k.s.S...", "k...S.s.ssssS.S."), 0), [0, 1, 2, 3], speed=5))
    with open(os.path.join(outdir, "hurry.mod"), "wb") as f:
        f.write(hm.build_mod("crumb hurry", smp, band(HURRY, HCHORD, ("k.h.S.s.k.h.S.ss", "k.h.S.s.ssssSsSs"), 4), [0, 1], speed=4))


if __name__ == "__main__":
    main()
