#!/usr/bin/env python3
"""Badger Junction music: two 4-channel ProTracker MODs with the house instruments (games/common/tools/house_music.py;
docs/art-direction.md "Audio"), written for the game. yard: a shuffle in G that rolls like a small train, the tune on a pluck, a
walking bass, wheels over the joints on the drums (two and two). rush: the same line in E minor, quicker, the wheels all through.

    make_music.py OUTDIR       -> OUTDIR/yard.mod, OUTDIR/rush.mod

MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/badgerjunction/LICENSE.
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "..", "common", "tools"))
import house_music as hm  # noqa: E402
from house_music import cell, note  # noqa: E402

NAMES = {"c": 0, "c#": 1, "d": 2, "d#": 3, "e": 4, "f": 5, "f#": 6, "g": 7, "g#": 8, "a": 9, "a#": 10, "b": 11}
BASS, DROP, LEAD, KICK, SNARE, HAT = 2, 3, 4, 5, 6, 7

# a bar a line: 8 half beats of 2 rows, "+" an octave up, "-" one down; "." rests
YARD = [
    "g . b d+ . b . a", "g . e . d . . .", "c+ . b a . f# . a", "b . a . . . d .",
    "g . b d+ . g+ . f#+", "e+ . c+ . a . . .", "d+ . c+ b . a . f#", "g . . b g . . .",
    "e+ . d+ c+ . e+ . .", "d+ . b g . b . .", "c+ . b a . c+ . e+", "d+ . . a+ . f#+ d+ .",
    "g+ . f#+ e+ . d+ . b", "c+ . e+ . a . c+ .", "b . d+ . a . f# .", "g . d . g . . ."]
YCHORD = ["g b d", "e g b", "a c e", "d f# a", "g b d", "c e g", "d f# a", "g b d",
          "c e g", "g b d", "a c e", "d f# a", "e g b", "a c e", "d f# a", "g b d"]
RUSH = [
    "e e g b . a g f#", "e . b . e+ . d+ .", "c+ c+ b a . g a .", "b . f# . b- . d# .",
    "e e g b . d+ c+ b", "a . c+ . e+ . c+ .", "b b a g . f# g a", "e . e . e . . ."]
RCHORD = ["e g b", "e g b", "a c e", "b d# f#", "e g b", "a c e", "b d# f#", "e g b"]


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
            if q % 2 == 0 and tune[bar].split()[q // 2] != ".":
                c[0] = cell(DROP, pitch(tune[bar].split()[q // 2], 1), 0xC, 44 if q % 8 == 0 else 35)
            ch = chords[bar].split()
            if q % 4 == 0:                                                  # the bass walks: root, fifth, third, fifth
                c[1] = cell(BASS, pitch(ch[(0, 2, 1, 2)[q // 4]], 0), 0xC, 44 if q == 0 else 36)
            elif q % 4 == 3:
                c[1] = cell(0, 0, 0xC, 0)
            if q in (4, 6, 12, 14):                                         # a chord off the beat, two short ones
                c[2] = cell(LEAD, pitch(ch[1 if q < 8 else 2], 2), 0xC, 15 if q % 4 == 0 else 10)
            elif q in (5, 7, 13, 15):
                c[2] = cell(0, 0, 0xC, 0)
            d = drums[1 if bar % 4 == 3 else 0][q]
            if d != ".":
                c[3] = {"k": cell(KICK, note(16), 0xC, 30 + loud), "S": cell(SNARE, note(28), 0xC, 14 + loud), "s": cell(SNARE, note(31), 0xC, 7 + loud // 2),
                        "h": cell(HAT, note(26), 0xC, 10 + loud // 2)}[d]
            rows += b"".join(c)
        out.append(rows)
    return out


def main():
    outdir = sys.argv[1] if len(sys.argv) > 1 else "."
    os.makedirs(outdir, exist_ok=True)
    smp = hm.instruments(seed=45) + [("kick", hm.kick(), 44, 0, 0), ("snare", hm.snare(), 26, 0, 0), ("hat", hm.hat(), 20, 0, 0)]
    with open(os.path.join(outdir, "yard.mod"), "wb") as f:
        f.write(hm.build_mod("badger yard", smp, band(YARD, YCHORD, ("ks..hh..ks..hh..", "ks..hh..ks.sSs.s"), 0), [0, 1, 2, 3], speed=6))
    with open(os.path.join(outdir, "rush.mod"), "wb") as f:
        f.write(hm.build_mod("badger rush", smp, band(RUSH, RCHORD, ("ksh.Ssh.ksh.Ssh.", "ksh.Ssh.kshsSsSs"), 4), [0, 1], speed=5))


if __name__ == "__main__":
    main()
