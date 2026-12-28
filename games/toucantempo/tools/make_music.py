#!/usr/bin/env python3
"""Toucan Tempo music: the concert (run.mod) and the title's tune (title.mod), 5-channel MODs with the house instruments
(games/common/tools/house_music.py; docs/art-direction.md "Audio"). Written for the game: a tune of eight bars, C
mixolydian; when the night ends a second one, D dorian, a solo over its chords, and the first tune again, higher. Each channel but the first is one animal of the band: the game mutes those that are not there yet
(rs_music_mute), so the band is heard growing.

    channel 0  the beat: a kick on 1 and 3, a wood block on 2 and 4 (always there: the player's metronome)
    channel 1  the cricket: a shaker off the beat, a chirp
    channel 2  the frog: short croaking chords on 2 and 4
    channel 3  the sloth: the bass, lazy
    channel 4  the macaw: the melody; from the dawn on, the armadillo's marimba too

The run is ONE module that never jumps but to its own loop: the game's clock is the module's row and sample (SDK:
rs_music_clock). A row is a 16th note (speed 6). Order 0 is one row (it sets the first tempo), order 1 two beats of count-in,
then a pattern of 48 rows for each round of the game: two beats of pick-up and a bar for the call, the same for the answer. The
pick-up leads into the phrase (its first note is never a surprise): kick and block before the jaguar, three knocks that rise
and a run of the tune before the toucan. The tempo rises between tiers (TIERS), on the last row of the pattern before, so that
a seek to any order finds its tempo. After the night come three more parts (ACTS), a
day that begins again for ever: the loop goes back to the first of them.
write_song_h() tells the game the same table (build/gen/toucantempo/song.h).

    make_music.py OUTDIR       -> OUTDIR/run.mod, OUTDIR/title.mod

MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/toucantempo/LICENSE.
"""
import math
import os
import random
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "..", "common", "tools"))
import house_music as hm  # noqa: E402
from house_music import cell, note  # noqa: E402

CH = 5
# beats a minute, rounds (a tune is 4), key (semitones over C). Below 150 BPM: a tick is longer than a frame.
TIERS = [(100, 4, 0), (108, 4, 0), (116, 6, 2), (124, 4, 2), (132, 4, 4), (140, 4, 4), (144, 6, 2), (146, 6, 2), (148, 6, 7)]
LOOP_TIER = 6
ACTS = {6: "dawn", 7: "solo", 8: "finale"}                      # the other tiers play the first tune, by the macaw
LEAD = 8                                                        # the pick-up's rows
HALF = LEAD + 16                                                # a call, an answer
INTRO_ROWS = 1 + 8

# a bar a string, a 16th a character: a degree of the scale (7 = the next octave), "." holds, "-" stops
TUNE = ["4...5.4.2...-...", "....2.3.4...7...", "6...5.6.3...-...", "....3.4.5...4.2.",
        "5...7...5.4.3...", "4...2...-.......", "1.2.3...5...4...", "8...7.6.5.4.3.1."]
DAWN = ["0.2.4...7...6.4.", "....5...3.5.....", "7...4.2.4...-...", "....6...8.6.....",
        "9...7.6.4...2...", "....6.4.1...-...", "3.5.7...5.3.....", "....4.6.8...4.1."]
SOLO = ["7.......4.......", "4.5.6.7.8.7.6.4.", "9.......6.......", "6.4.2.4.6.7.8...",
        "7.......9.......", "8.6.4.6.8.6.4.1.", "7...5...3.......", "4.6.8.9.8.6.4.1."]
DORIAN = [0, 2, 3, 5, 7, 9, 10]
DAWN_CHORDS = [(0, 3, 7), (5, 9, 12), (0, 3, 7), (10, 14, 17), (3, 7, 10), (10, 14, 17), (5, 9, 12), (7, 10, 14)]
CHORDS = [(0, 4, 7), (0, 4, 7), (10, 14, 17), (5, 9, 12), (5, 9, 12), (0, 4, 7), (2, 5, 9), (7, 11, 14)]
BASS = ["r.........r.....", "r.....r.f.....o."]                     # the call's bar (it leaves room), the answer's
SMP = dict(kick=1, wood=2, shaker=3, chirp=4, croak=5, bass=6, macaw=7, marimba=8)


def wood():
    """A wood block: a short knock."""
    return [hm.s8((84 * math.sin(2 * math.pi * i / 9.0) + 40 * math.sin(2 * math.pi * i / 5.7)) * math.exp(-i / 70.0))
            for i in range(420)]


def chirp():
    """A cricket: a high tone in three quick pulses."""
    return [hm.s8(60 * math.sin(2 * math.pi * i / 4.3) * max(0.0, math.sin(2 * math.pi * i / 420.0)) * (1 - i / 1300.0))
            for i in range(1300)]


def croak():
    """A frog: a reedy note that rattles."""
    out = []
    for i in range(1500):
        ph = (i / 32.0) % 1.0
        s = (1 if ph < 0.3 else -0.45) * 0.7 + 0.5 * math.sin(2 * math.pi * ph)
        out.append(hm.s8(58 * s * (0.45 + 0.55 * (1 if (i // 88) % 2 == 0 else 0)) * math.exp(-i / 650.0)))
    return out


def shaker():
    rng = random.Random(3)
    return [hm.s8(rng.uniform(-70, 70) * min(1.0, i / 60.0) * math.exp(-i / 160.0)) for i in range(700)]


def whistle():
    """The macaw: a clear whistled tone (32-sample loop)."""
    return [hm.s8(46 * math.sin(2 * math.pi * i / 32) + 12 * math.sin(4 * math.pi * i / 32)) for i in range(32)]


def marimba():
    """The armadillo: a wooden bar, its overtone two octaves up gone at once."""
    return [hm.s8((62 * math.sin(2 * math.pi * i / 32) * math.exp(-i / 900.0) + 40 * math.sin(2 * math.pi * i / 8) * math.exp(-i / 160.0)))
            for i in range(3200)]


def samples():
    return [("kick", hm.kick(), 52, 0, 0), ("wood", wood(), 40, 0, 0), ("shaker", shaker(), 26, 0, 0),
            ("chirp", chirp(), 16, 0, 0), ("croak", croak(), 26, 0, 0), ("bass", hm.bass(), 44, 0, 64),
            ("macaw", whistle(), 20, 0, 32), ("marimba", marimba(), 34, 0, 0)]


def bar_cells(b, r, key, act=None):
    """the five cells of row r (0..15) of bar b (0..7) of the tune (act: one of ACTS)"""
    answer = b % 2
    root, third, fifth = [key + s for s in (DAWN_CHORDS if act in ("dawn", "solo") else CHORDS)[b]]
    c = [cell() for _ in range(CH)]
    if r % 8 == 0:
        c[0] = cell(SMP["kick"], note(12))
    elif r % 8 == 4:
        c[0] = cell(SMP["wood"], note(24))
    if r % 4 == 2:
        c[1] = cell(SMP["shaker"], note(24), 0xC, 26 if r % 8 == 2 else 20)
    elif act in ("solo", "finale") and r % 4 != 0:              # sixteenths: the cricket is wide awake
        c[1] = cell(SMP["shaker"], note(24), 0xC, 12)
    elif answer and r == 15:
        c[1] = cell(SMP["chirp"], note(24))
    if r == 4 or r == 12:
        c[2] = cell(SMP["croak"], note(12 + (third if r == 4 else fifth)))
    elif r == 14 and answer:
        c[2] = cell(SMP["croak"], note(12 + third), 0xC, 16)
    k = BASS[answer][r]
    if k != ".":
        c[3] = cell(SMP["bass"], note({"r": root % 12, "f": (root + 7) % 12, "o": root % 12 + 12}[k]))
    elif r in (5, 13):
        c[3] = cell(0, 0, 0xC, 14)
    tune, scale = {"dawn": (DAWN, DORIAN), "solo": (SOLO, DORIAN)}.get(act, (TUNE, hm.MIXOLYDIAN))
    voice = "marimba" if act in ("dawn", "solo") or (act == "finale" and answer) else "macaw"
    m = tune[b][r]
    if m == "-":
        c[4] = cell(0, 0, 0xC, 0)
    elif m != ".":
        d = int(m)
        c[4] = cell(SMP[voice], note(12 + key + scale[d % 7] + 12 * (d // 7)))
    return c


def pickup_cells(b, r, key, act=None, count=False):
    """the five cells of row r (0..7) of the two beats before bar b (count: the run's first ones, the count-in goes on)"""
    answer = b % 2
    root = key + (DAWN_CHORDS if act in ("dawn", "solo") else CHORDS)[b][0]
    c = [cell() for _ in range(CH)]
    if answer:                                                  # "now you": low, then two high
        if r in (0, 4, 6):
            c[0] = cell(SMP["wood"], note({0: 17, 4: 24, 6: 29}[r]), 0xC, 44)
    elif count:
        if r % 2 == 0 and r != 2:
            c[0] = cell(SMP["wood"], note(24), 0xC, 44 if r % 4 == 0 else 26)
    elif r % 4 == 0:
        c[0] = cell(SMP["wood"], note(24)) if r else cell(SMP["kick"], note(12))
    if count:
        return c
    if r % 4 == 2:
        c[1] = cell(SMP["shaker"], note(24), 0xC, 26 if r == 2 else 20)
    if r == 4:                                                  # the bass walks up to the bar's root
        c[3] = cell(SMP["bass"], note((root + 7) % 12))
    elif r == 7:
        c[3] = cell(0, 0, 0xC, 14)
    tune, scale = {"dawn": (DAWN, DORIAN), "solo": (SOLO, DORIAN)}.get(act, (TUNE, hm.MIXOLYDIAN))
    voice = "marimba" if act in ("dawn", "solo") or (act == "finale" and answer) else "macaw"
    first = tune[b][0]
    if first != "." and r in ((4, 6) if answer else (6,)):      # the tune's own upbeat: up the scale to the bar's first note
        d = int(first) - (8 - r) // 2
        c[4] = cell(SMP[voice], note(12 + key + scale[d % 7] + 12 * (d // 7)))
    elif r == 0:
        c[4] = cell(0, 0, 0xC, 0)
    return c


def effect(rows, r, ch, eff, par):
    """an effect on a cell that has none"""
    o = (r * CH + ch) * 4
    assert rows[o + 2] & 0x0F == 0 and rows[o + 3] == 0, "that cell has an effect"
    rows[o + 2] |= eff
    rows[o + 3] = par


def pattern(quarter, key, act=None, count=False):
    """a round: bars 2 * quarter (the call) and the next (the answer) of the tune, each after its pick-up"""
    rows = bytearray()
    for r in range(2 * HALF):
        b, k = 2 * quarter + r // HALF, r % HALF
        rows += b"".join(pickup_cells(b, k, key, act, count and b == 0) if k < LEAD else bar_cells(b, k - LEAD, key, act))
    return rows + bytearray((64 - 2 * HALF) * CH * 4)


def title_pattern(half):
    return bytearray(b"".join(b"".join(bar_cells(half * 4 + r // 16, r % 16, 0)) for r in range(64)))


def finish(name, pats, orders):
    out = bytearray(hm.build_mod(name, samples(), [bytes(p) for p in pats], orders))
    out[1080:1084] = b"%dCHN" % CH
    return bytes(out)


def run_song():
    """-> the module, and the orders' first rows, the loop's order"""
    pats, orders = [], []

    def add(p):
        if p not in pats:
            pats.append(p)
        orders.append(pats.index(p))

    empty = bytearray(64 * CH * 4)
    start = bytearray(empty)                                    # one row: the first tempo, then the next order
    effect(start, 0, 4, 0xF, TIERS[0][0])
    effect(start, 0, 3, 0xD, 0)
    add(start)
    intro = bytearray(empty)                                    # the count-in: two knocks; the first pick-up has the next two, doubled
    for r in (0, 4):
        intro[r * CH * 4:r * CH * 4 + 4] = cell(SMP["wood"], note(24 if r else 19), 0xC, 44)
    effect(intro, 7, 3, 0xD, 0)
    add(intro)
    first = []
    for t, (bpm, n, key) in enumerate(TIERS):
        first.append(len(orders))
        for i in range(n):
            q = i if i < 4 else 2 + i % 2                       # (six rounds: the tune, its second half again)
            p, last = pattern(q, key, ACTS.get(t), not t and not i), 2 * HALF - 1
            if i == n - 1:
                effect(p, last, 3, 0xF, TIERS[t + 1 if t + 1 < len(TIERS) else LOOP_TIER][0])
            if i == n - 1 and t + 1 == len(TIERS):
                effect(p, last, 4, 0xB, first[LOOP_TIER])
            else:
                effect(p, last, 4, 0xD, 0)
            add(p)
    starts, row = [0, 1], INTRO_ROWS
    for _ in orders[2:]:
        starts.append(row)
        row += 2 * HALF
    return finish("toucan tempo", pats, orders), starts, first


def title_song():
    pats = [title_pattern(0), title_pattern(1)]
    effect(pats[0], 0, 0, 0xF, 112)
    return finish("toucan tempo title", pats, [0, 1])


def write_song_h(path):
    _mod, starts, first = run_song()
    rounds = [o - 2 for o in first]
    total = len(starts) - 2
    t = ["/* Generated by games/toucantempo/tools/make_music.py: run.mod's table. Do not edit. */",
         "#ifndef SONG_H\n#define SONG_H\n#include <stdint.h>",
         "#define SONG_ORDERS %d" % len(starts),
         "#define SONG_ROWS %d         /* to the loop's end */" % (starts[-1] + 2 * HALF),
         "#define SONG_LOOP_ROWS %d    /* the day's three parts, for ever */" % (2 * HALF * sum(x[1] for x in TIERS[LOOP_TIER:])),
         "#define SONG_LOOP_TIER %d    /* the dawn: the first of them */" % LOOP_TIER,
         "#define SONG_LOOP_ROUND %d" % rounds[LOOP_TIER],
         "#define SONG_INTRO %d        /* the rows before the first round */" % INTRO_ROWS,
         "#define SONG_ROUNDS %d       /* rounds to the loop's end */" % total,
         "#define SONG_LEAD %d          /* a round: the pick-up's rows, a bar of call, a pick-up, a bar of answer */" % LEAD,
         "#define SONG_TIERS %d" % len(TIERS),
         "static const uint16_t song_start[SONG_ORDERS] = {%s};    /* the first row of each order */" % ", ".join(map(str, starts)),
         "static const uint8_t song_tier_round[SONG_TIERS] = {%s};    /* the first round of each tier */" % ", ".join(map(str, rounds)),
         "static const uint8_t song_bpm[SONG_TIERS] = {%s};" % ", ".join(str(x[0]) for x in TIERS), "#endif\n"]
    open(path, "w").write("\n".join(t))


def main():
    outdir = sys.argv[1] if len(sys.argv) > 1 else "."
    os.makedirs(outdir, exist_ok=True)
    for name, data in (("run.mod", run_song()[0]), ("title.mod", title_song())):
        with open(os.path.join(outdir, name), "wb") as f:
            f.write(data)


if __name__ == "__main__":
    main()
