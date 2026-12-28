#!/usr/bin/env python3
"""Wingcase: the people of the wood, the stream, the heath and the town, drawn with the kit of art_world.py.

  PEOPLE2                 habitat -> the ids of its people
  PAL_PEOPLE2             habitat -> letter -> colour: one palette of 15 for the sprites of one habitat
  person2(id, frame)      16x24, the feet on row 22: down 0 1, up 0 1, side 0 1 (facing right), 1 special
  portrait2(id)           48x48, a palette of 15 each
  SCENES, scene(name)     176x96, 15 colours: the turning points of the story
  WEATHER                 name -> function: 16x16 in the props' palette (sun wind rain moon pin way star ribbon,
                          and bubbles0 bubbles1: two frames for the water of the stream)
  write_all(dir), preview(file)

    python3 games/wingcase/tools/art_people2.py [--out DIR] [--preview FILE] [--check]

MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/wingcase/LICENSE.
"""
import argparse
import collections
import math
import os
import random
import sys

from PIL import Image

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import art_world as A  # noqa: E402

hs, Canvas = A.hs, A.Canvas
stamp, line, curve, poly, disc = A.stamp, A.line, A.curve, A.poly, A.disc
INK, PAPER, SKIN = A.P_INK, A.P_PAPER, A.SKIN

PEOPLE2 = collections.OrderedDict([
    ("wood", ["bryony", "burdock", "linden"]),
    ("stream", ["cress", "sedge", "rye"]),
    ("heath", ["broom", "heather", "thrift"]),
    ("town", ["ivy", "basil", "rue", "saffron"]),
])

PAL_PEOPLE2 = collections.OrderedDict([
    ("wood", dict(o=(36, 28, 44), S=(255, 224, 192), s=(236, 180, 144), D=(192, 128, 88), d=(116, 68, 60), W=(255, 252, 240), K=(64, 46, 72),
                  k=(152, 100, 64), G=(104, 168, 92), g=(48, 104, 80), R=(228, 76, 64), Y=(255, 200, 64), B=(92, 172, 212), b=(48, 104, 160),
                  T=(224, 180, 116))),
    ("stream", dict(o=(32, 30, 50), S=(255, 224, 192), s=(232, 172, 140), D=(224, 164, 116), d=(168, 108, 80), W=(255, 252, 240), w=(200, 212, 220),
                    K=(76, 54, 66), k=(160, 104, 64), Y=(255, 208, 72), R=(232, 84, 72), B=(112, 196, 224), b=(56, 104, 164), G=(148, 156, 92),
                    g=(84, 96, 76))),
    ("heath", dict(o=(42, 28, 48), S=(255, 224, 192), s=(236, 176, 140), D=(200, 136, 96), d=(136, 86, 70), W=(255, 252, 240), w=(204, 204, 212),
                   K=(72, 50, 72), k=(164, 104, 64), O=(252, 148, 60), q=(196, 92, 48), Y=(255, 216, 72), V=(172, 120, 192), v=(112, 76, 148),
                   B=(88, 152, 204))),
    ("town", dict(o=(34, 26, 50), S=(255, 226, 200), s=(232, 180, 148), D=(196, 132, 92), d=(142, 90, 72), K=(70, 48, 70), W=(255, 252, 240), w=(192, 204, 228),
                  G=(112, 180, 96), g=(52, 112, 84), Y=(255, 216, 88), y=(216, 144, 48), N=(64, 88, 156), V=(156, 116, 192), R=(232, 80, 84))),
])
for _p in PAL_PEOPLE2.values():
    _p["E"] = _p["o"]

# ---- the sprites -------------------------------------------------------------------------------------------------------------------------
# A figure is written as it stands: d, u, s = 22 rows from row 1 (down, up, side facing right), 16 columns, the first and the last
# one kept for the outline. d1, u1, s1 = the step: these rows end on row 22, all that is above them comes one pixel lower.
# x = the special frame: row -> what replaces that row of d.
FIG = {}


def _txt(t):
    r = t.split("\n")[1:-1]
    assert all(len(x) <= 16 for x in r), [x for x in r if len(x) > 16]
    return r


def fig(name, d, d1, u, u1, s, s1, x):
    F = dict(d=_txt(d), u=_txt(u), s=_txt(s), d1=_txt(d1), u1=_txt(u1), s1=_txt(s1), x=x)
    for k in "dus":
        assert len(F[k]) == 22, (name, k, len(F[k]))
    FIG[name] = F


def habitat_of(name):
    return next(h for h, ids in PEOPLE2.items() if name in ids)


def person2(name, frame):
    """down 0 1, up 0 1, side 0 1, special."""
    F, P = FIG[name], PAL_PEOPLE2[habitat_of(name)]
    cv = Canvas(16, 24)
    if frame == 6:
        rows = list(F["d"])
        for y, t in F["x"].items():
            assert len(t) <= 16, (name, y, t)
            rows[y - 1] = t
        stamp(cv, 0, 1, rows, P)
    else:
        rows = F["dus"[frame // 2]]
        if frame % 2 == 0:
            stamp(cv, 0, 1, rows, P)
        else:
            low = F["dus"[frame // 2] + "1"]
            stamp(cv, 0, 2, rows[:21 - len(low)], P), stamp(cv, 0, 23 - len(low), low, P)
    cv.outline(P["o"])
    return cv


# the wood: Bryony, who climbs trees
fig("bryony", """
.....YYYYYT
....YWYYYYYT
...YWYYYYYYYT
...YYYTYYTYYT
...YYYYYYYYTT
..TTTTTTTTTTTT
...KKKDKKKKKK
...KKDDDDDDKK
...DDEDDDDEDk
...DDEDDDDEDk
...RDkDDDDkDR
....DDWWWDDk
.....DRRRRk
....BBBBBBBb
...WTBBBBBBbb
..BBWTBBBBBbBb
..DDbWTBBBBbDk
..DDRRWTRRRRDk
....kkkWTkkd
....kkkkkkkd
....kkk..kkd
....KKK..KKK
""", """
....BBBBBBBb
...WTBBBBBBbb
..DDWTBBBBBbBb
..DDbWTBBBBbDk
....RRWTRRRRDk
....kkkWTkkd
....kkk.KKK
....KKK
""", """
.....YYYYYT
....YWYYYYYT
...YWYYYYYYYT
...YYYTYYTYYT
...YYYYYYYYTT
..TTTTTTTTTTTT
...KKKKKKKKKK
...KKKKKKKKKK
...kKKKKKKKKk
...kKKKKKKKKk
....KKKKKKKK
.....DDDDkk
......DDkk
....BBWTWTBb
...BBTBBBBWbb
..BBWBBBBBBTBb
..DDTBBBBBBWDk
..DDRWRRRRTRDk
....kkTWTWkd
....kkkkkkkd
....kkk..kkd
....KKK..KKK
""", """
....BBWTWTBb
...BBTBBBBWbb
..BBWBBBBBBTDk
..DDTBBBBBBWDk
..DDRWRRRRTR
....kkTWTWkd
....KKK.kkd
........KKK
""", """
....YYYYYT
...YWYYYYYT
...WYYYYYYYT
...YYYTTYYYT
...YYYYYYYYTT
...TTTTTTTTTTT
...KKKKKDDDD
...KKKKDDDDDD
...KKKRDDDEDD
...KKDRDDDEDDD
....DkRDkDDDD
.....kDRDDWW
......DRRR
.....BWBBb
.....BTWBb
.....BDDTb
.....bDDWb
....WRDDRR
....WTkkkd
....TWkkkd
.....kkkd
.....KKKKK
""", """
.....BWBBb
.....BTWBDDD
.....BbDDDDD
....WRRRRR
....WTkkkd
...kkkkkkd
..KKkk..kkd
..KK....KKKK
""", {9: ".DDDDEDDDDEDkDk", 10: ".DDDEDEDDEDEkDk", 11: ".DDRDDDWWDDDRDk", 12: ".DD.DDDRRDDk.Dk", 13: ".BB..DRRRRk..bb",
      14: "..BBBBBBBBBBbb", 15: "...WTBBBBBBb", 16: "....WTBBBBBb", 17: "....BWTBBBBb", 18: "....RRWTRRRR"})

# Burdock, who picks mushrooms: bent, a basket on his back
fig("burdock", """

......GGGk
.....GGgGGk
....kGkkgGkd
....kkkkkkkd
.kkkkkkkkkkkkd
..dddddddddddd
...WSSSSSSSSW
..RWSSSSSSSSWR
..RWSESSSSESWR
.TWWSESRRSESWWT
.TWWSSSRRSSSWWT
.TdWWSkkkkSWWdT
.TkkWWssssWWkdT
.TkkkkkkkkkkkdT
.dkkTTkkkkGGkdd
..kkTTkkkkGGkd
..SSkkkTkkkkSs
...kkkkkkBBkd
...kkkkTkBBkd
...dkkkkkdkdd
....KKK..KKK
""", """
..SSkkkTkkkkSs
...kkkkkkBBkd
...dkkkTkKKKd
....KKK
""", """

......GGGk
.....GGgGGk
....kGkkgGkd
....kkkkkkkd
.kkkkkkkkkkkkd
..dddddddddddd
...WWWWWWWWWW
...WWRRWWWWWW
..RRWRRRkkkRR
.RWRRWWkkTkWRR
.TTTTTTTTTTTTT
.dddddddddddddd
.TdTTdTTdTTdTd
.TTdTTdTTdTTdd
.TdTTdTTdTTdTd
.dTTdTTdTTdTTd
..TdTTdTTdTTd
..dddddddddddd
...kkkkkkkkkd
...dkkkkkdkkd
....KKK..KKK
""", """
...kkkkkkkkkd
...dKKKkkdkkd
.........KKK
""", """

.....GGGk
....GGgGGk
....kGkkkd
....kkkkkd
..kkkkkkkkkkkd
...ddddddddddd
....WWSSSSSS
....WWWSSSSS
.RR.WWSSSESS
.WRRWWSSSERRR
.TTTTWWSSSSRR
.dddddWWSkkk
.TdTTdWWWWWW
.dTTdTkkkkkk
.TdTTdkkSkkd
.dTTdTkkkkkd
.TdTTdkSSTTd
..ddddkSSTTd
.....kkkkkd
.....dkkkdd
.....KKKKK
""", """
.TdTTdkkkSSd
..ddddkkkSSd
....kkkkkkkd
...KKkkddkdd
...KK...KKKK
""", {10: ".SSWSESSSSESWSS", 11: ".SSWESERRESEWSS", 12: ".kkWSSSssSSSWkk", 13: ".kkWWSkRRkSWWkd", 14: ".TkkWWSkkSWWkkT",
      18: "...kkkkTkkkkd"})

# Linden, the forester: tall, a long braid, the pot of red paint
fig("linden", """
.....GGGGg..W
....GGGGGgg.W
....RRRRRRRW
..GGGGGGGGGGgg
...kkkkSSSkkk
...kkSSSSSSSk
...kkkSSSSkkk
...SSESSSSESs
...SSESSSSESs
...kSSSssSSSk
...kkSSkkSSk
..kkd.SSSs
..dkGGWYWGGg
..kkGGGYGGGgg
..kdGGGGGGGgGg
..kkGGGYGGGgGg
..RRGGGGGGGgGg
..SSKKKYKKKgSs
....gggggggoWo
....ggg.gggRRR
....ggg.gggWWb
....KKK.KKKWWb
""", """
..dkGGWYWGGg
..kkGGGYGGGgg
..kdGGGGGGGgGg
..RRGGGYGGGgGg
..SSKKKYKKKgSs
....gggggggoWo
....ggg.gggRRR
....ggg.KKKWWb
....KKK....WWb
""", """
...W.GGGGg
...WGGGGGgg
....WRRRRRRR
..GGGGGGGGGGgg
...kkkkkkkkkk
...kkkkkkkkkk
...kkkkdkkkkk
...kkkkkdkkkk
...Skkkdkkkks
...Skkkkdkkks
....kkkdkkkk
.....skkkks
....GGkkdGGg
...GGGdkkGGgg
..GgGGkkdGGgGg
..GgGGdkkGGgGg
..GgGGkkdGGgGg
..SSKKdkkKKgSs
..WogggRRggg
.RRRggg.gggg
.WWbggg..ggg
.WWbKKK..KKK
""", """
....GGkkdGGg
...GGGdkkGGgg
..GgGGkkdGGgGg
..GgGGdkkGGgGg
..SSKKkkdKKgSs
..Wogdkkgggg
.RRRggRRgggg
.WWbKKK..ggg
.WWb.....KKK
""", """
...W.GGGg
...WGGGGgg
....WRRRRR
..GGGGGGGGGGgg
....kkkkSSS
...kkkkSSSSS
...kkkkSSSkk
...kkkSSSESS
...kkkSSSESSS
...kkkkSSSSS
...kkkdSSSk
...dkk.SSS
...kkGGWWg
...dkGGGGg
...kkGgGGg
...RRGgGGg
.....GgGGg
.....KSSKK
.....ggWgg
.....gRRRg
.....gWWbg
.....KWWbKK
""", """
...kkGGWWg
...dkGGGGg
...kkGgGGGG
...RRGGggGSS
.....KKKKKoWo
....gggggoRRR
...ggg.ggoWWb
..KKg...gggWb
..KK....KKKK
""", {5: "...kkkkSSSkkk.R", 6: "...kkSSSSSSSk.R", 7: "...kkkSSSSkkk.T", 9: "...SESESSESEs.T", 10: "...kSSSssSSSkSS",
      11: "...kkSRRRSSk.SS", 12: "..kkd.SSSs..Ggg", 13: "..dkGGWYWGGGGg", 14: "..kkGGGYGGGGg", 15: "..kdGGGGGGGg", 16: "..kkGGGYGGGg",
      17: "..RRGGGGGGGg", 18: "..SSKKKYKKKg", 19: "....ggggggg", 20: "....ggg.gggRRR"})


# the stream: Cress, seven years old, in somebody else's boots, his jar on a string
fig("cress", """




....K..KK..K
...KKKKKKKKKK
..KKRRRKKRRRKK
..RRWBBRRWBBRR
..KKBBBKKBBBKK
...KDDKDDKDDK
...DDDDDDDDDd
...DDEDDDDEDd
...DDEDDDDEDd
...DRDDDDDDRd
....DDDWWDDd
.....DDRRdd
....RRRRRRRk
..DDRRWWWRRkDd
...bbbbbbbbb.W
...YYYkbYYYkoWW
...YYYkoYYYkoGB
..YYYYkoYYYYoBB
""", """
...DRRWWWRRk
...DbbbbbbbbDd
...YYYkbYYYk.W
...YYYkoYYYkoWW
..YYYYkYYYYkoGB
............oBB
""", """




....K..KK..K
...KKKKKKKKKK
..KKKKKKKKKKKK
..RRRRRRRRRRRR
..KKKKKKKKKKKK
...KKKKKKKKKK
...KKKKKKKKKK
...DKKKKKKKKd
...DKKKKKKKKd
....KKKKKKKK
.....KKKKKK
......dddd
....RRRRRRRk
..DDRRRRRRRkDd
..Wbbbbbbbbb
.WWoYYYkbYYYk
.GBoYYYkoYYYk
.BBoYYYkoYYYk
""", """
..DDRRRRRRRkd
...Wbbbbbbbbd
.WWoYYYkbYYYk
.GBoYYYkoYYYk
.BBoYYYkYYYYk
....YYYk
""", """




...K..KK.K
...KKKKKKKKK
..KKKKKKRRRK
..RRRRRRWBBR
..KKKKKKBBBK
..KKKKDDKDDK
..KKKDDDDDDD
...KDdDDDEDD
...KDdDDDEDDD
....DDDDDDRd
....dDDDDWW
.....dDDDD
....RRRRRk
....RRDDDDDD
....bbbbbb.W
....YYYYYkoWWW
....YYYYYkoGBB
....YYYYYYoBBB
""", """
....RRRRRDDD
....RRDDDD.W
...bbbbbbb.W
..YYYk.YYYoWWW
.YYYYk.YYYYGBB
..YYY..YYYYYBB
""", {5: "....K..KK..KWWW", 6: "...KKKKKKKKKWGB", 7: "..KKRRRKKRRRWBB", 8: "..RRWBBRRWBBRWo", 10: ".DDKDDKDDKDDKDd", 11: ".DDDDDDDDDDDdDd",
      13: ".RRDEDEDDEDEdRk", 14: ".RRRDDDDDDDRdRk", 15: "..RRDDWWWWDdRk", 16: "...R.DRRRRd.R", 17: "....RRRRRRRk", 18: "....RRWWWRRk",
      19: "...bbbbbbbbb", 20: "...YYYkbYYYk", 21: "...YYYkoYYYk", 22: "..YYYYkoYYYYk"})

# Sedge, who fishes and mostly looks
fig("sedge", """
....GGGGGGg...k
...GGRGGYGGg..k
...GWGGBGGRg..k
...GGYGRGWGg..k
..GGGGGGGGGGg.k
.GGGGGGGGGGGGgk
..gggggggggggg.
...wwSSSSSSww.k
..wwSESSSSESwwk
..wwSESSSSESwwk
..wwRSSssSSRwwk
...wSSkkkkSSw.k
....wSSSSSSw..k
....bGbbbbGb..k
...bbGbbbbGbb.k
..bBbGGGGGGbBbk
..bBbGGYGGgbBSS
..SSbGGGGGgb.Ss
....GGGGGGGg..k
....GGGg.GGg..k
....GGGg.GGg
....KKKK.KKK
""", """
...bbGbbbbGbb.k
..bBbGGGGGGbBSS
..SSbGGYGGgb.Ss
....GGGGGGgb..k
....GGGGGGGg..k
....GGGg.GGg..k
....GGGgKKKK
....KKKK
""", """
.k..GGGGGGg
.k.GGYGGBGGg
.k.GGGRGGGWg
.k.GWGGGYGGg
.kGGGGGGGGGGg
.GGGGGGGGGGGGgg
..gggggggggggg
.k.wwwwwwwwww
.kwwwwwwwwwwww
.kwwwwwwwwwwww
.kwwwwwwwwwwww
.k.wwwwwwwwww
.k..wwwwwwww
.k..bGbbbbGb
.k.bbbGbbGbbb
.kbBbbbGGbbbBb
.SSBbGGGGGgbBb
.sS.bGGGGGgbSs
.k..GGGGGGGg
.k..GGGg.GGg
....GGGg.GGg
....KKKK.KKK
""", """
.k.bbbGbbGbbb
.SSBbbbGGbbbBb
.sS.bGGGGGgbSs
.k..bGGGGGgb
.k..GGGGGGGg
.k..GGGg.GGg
....KKKK.GGg
.........KKK
""", """
....GGGGGg
...GGRGGYGg
.k.GWGBGGRg
.k.GGYGRGGg
.kGGGGGGGGGg
.GGGGGGGGGGGGg
..gggggggggggg
..kwwwSSSSS
..kwwwSSSESS
..kwwwSSSESSS
..kwwwSSSSRS
..kwwwSSSkk
...kwwSSSS
...k.bGbbb
...k.bGbbb
...k.bBbGg
....kbBbGg
....kSSGGg
....kGGGGg
.....GGGGg
.....GGGg
.....KKKKK
""", """
...k.bGbbb
...k.bBbbbb
....kbbBBSS
....kGGGGSS
....kGGGGg
....GGGgGGg
..KGGg..GGg
..KK....KKKK
""", {9: ".SSSSESSSSESSSk", 10: ".SSSESESSESESSk", 11: ".bbwRSSssSSRwSS", 12: ".bbwSSkRRkSSwSs", 13: ".bb.wSSRRSSw.bk", 14: ".bbbbGbbbbGbbbk",
      15: "..bbbGbbbbGbb.k", 16: "....bGGGGGGb..k", 17: "....bGGYGGgb..k", 18: "....bGGGGGgb..k"})

# Rye, the miller: broad, white, his chin forward
fig("rye", """
.....bbbbbb
....bBWbbbbb
....bbbbbbbb
...KKSSSSSSKK
..KKSSSSSSSSKK
..KSSSSSSSSSSK
..KSKKKSSKKKSK
..SSSESSSSESSs
..SSSESSSSESSs
..KWSSSssSSSSK
..KKWSSssSSWKK
..KKKSKKKKSKKK
...KKSSSSSSKK
..WWWWSSSSWWWw
.WWWWWWWWWWWWww
.WWwWWWWWWWWwWw
.WwwWWWWWWWWwww
.SSsbbbbbbbbsSs
.SSsWWWWWWWwSSs
...bWWWWWWWwb
...bbbb..bbbb
...KKKK..KKKK
""", """
.WWWWWWWWWWWWww
.WwwWWWWWWWWwWw
.SSsWWWWWWWWwww
.SSsbbbbbbbbsSs
...bWWWWWWWwSSs
...bbbb.bKKKK
...KKKK
""", """
.....bbbbbb
....bBWbbbbb
....bbbbbbbb
...KKKKKKKKKK
..KKKKKKKKKKKK
..KKKKKKKKKKKK
..KKKKKKKKKKKK
..SKKKKKKKKKKs
..SKKKKKKKKKKs
..KKKKKKKKKKKK
...KSSSSSSSSK
...sSSSSSSSSs
....ssssssss
..WWWWWWWWWWWw
.WWWWWWWWWWWWww
.WWwWWWWWWWWwWw
.WwwWWWWWWWWwww
.SSsbbbbbbbbsSs
.SSsbbbWWbbbSSs
...bbbWbbWbbb
...bbbb..bbbb
...KKKK..KKKK
""", """
.WWWWWWWWWWWWww
.WwwWWWWWWWWwWw
.SSsWWWWWWWWwww
.SSsbbbbbbbbsSs
...bbbbWWbbbSSs
...KKKKWbbbbb
.........KKKK
""", """
....bbbbbb
...bBWbbbbb
...bbbbbbbb
...KKKSSSSS
..KKKSSSSSSS
..KKKSSSSSSS
..KKKSSSSKKK
..KKSSSSSESS
..KsSSSSSESSS
..KKsKSSWSSSS
..KKKKSSWSSS
...KKKKSSSKK
....KKKSSSS
....WWWSSWw
...WWWWWWWw
...WWwWWWWWw
...WwwWWWWWw
...bwwwbbbbb
...bSSsWWWWw
...bSSsWWWw
....bbbbbb
....KKKKKK
""", """
...WWWWWWWw
...WWWWWWWWw
...WWwwwWWWWSS
...bbbwwwSSSSS
...bWWWWWWWw
..bbbbWWbbbb
.KKbb...bbbb
.KK.....KKKKK
""", {8: "..SSSSSSSSSSSs", 9: "..SSKKKSSKKKSs", 10: "..KRSSSssSSSRK", 11: "..KKWSSssSSWKK", 12: "..KKSKSSSSKSKK", 13: "...KKSKKKKSKK",
      16: ".WWWWWWWWWWWWww", 17: ".WWSSSSSSwWWWww", 18: ".wwwwwWSSSSSSww", 19: "...WWWWWWWWw"})


# the heath: Broom, the helmet under the arm
fig("broom", """
......kk.k
....kkkkkkk
...kkkkkkkkk
..kkkkkkkkkkk
..kkkkkkkkkkkk
..kkkkkkkkSkkk
...kkkkSkSSSk
...kkSSSSSSSk
...SSESSSSESs
...SSESSSSESs
...sSSSSSSSSs
....SSSSkkSs
......ssss
....OWWssWWq
...OOOOWOOqWBw
..OOqOOWOOWWBww
..OOqWWWWWoKKKw
..SSqOOWOOWKKKw
....BBBBBvoWWww
....BBB..BBv
....BBB..BBv
....www..www
""", """
...OOOOWOOqWBw
..OOqOOWOOWWBww
..SSqWWWWWoKKKw
....OOOWOOWKKKw
....BBBBBvoWWww
....BBB..BBv
....BBB..www
....www
""", """
.....k.kk
.....kkkkkkk
....kkkkkkkkk
...kkkkkkkkkkk
..kkkkkkkkkkkk
..kkkkkkkkkkkk
...kkkkkkkkkk
...kkkkkkkkkk
...skkkkkkkks
...skkkkkkkks
....kkkkkkkk
.....kkkkkk
......ssss
....OOOOOOOq
..wBWOOOOOOqq
.wwBWWOOOOOqOq
.wwWWWoWWWWqOq
.wWWWWoOOOOqSs
..wwwwoBBBBv
....BBB..BBv
....BBB..BBv
....www..www
""", """
..wBWOOOOOOqq
.wwBWWOOOOOqOq
.wwWWWoWWWWqSs
.wWWWWoOOOOq
..wwwwoBBBBv
....BBB..BBv
....www..BBv
.........www
""", """
....kk.k
...kkkkkkk
..kkkkkkkkk
..kkkkkkkkkk
.kkkkkkkkkkkk
..kkkkkkkkSkk
...kkkkSSSSk
...kkkSSSSSS
...kkSSSSESS
...kkSSSSESSS
....sSSSSSSS
....sSSSSSkk
......ssss
.....OOOWWq
.....OOqOWq
....WWSSBWq
....WWWBKKK
....WWWBKKK
....wWWWWWw
.....BBBBv
.....BBBv
.....wwwww
""", """
.....OOqOWq
....WWSSBWq
....WWWBKKK
....WWWBKKK
....wWWWWWw
....BBBBBBv
..wBBv..BBv
..ww....wwww
""", {8: ".SSkkSSSSSSSk", 9: ".SSSSESSSSESs", 10: ".OOSESESSESEs", 11: ".OOsSSWWWWSSs", 12: ".OO.SSkkkkSs", 13: ".OOO..ssss", 14: "..OOOWWssWWq", 15: "...OOOOWOOqWBw",
      16: "....OOOWOOWWBww", 17: "....WWWWWWoKKKw", 18: "....OOOWOOWKKKw"})

# Heather, the shepherdess: cloak, crook, and the lamb that would not walk
fig("heather", """
.kkk...VV
.k.k..VVVV
.k...VVVVVv
.k..VVVVVVVv
.k.VVWWWWWWVv
.k.VWWWWWWWwv
.k.VWSSSSSSwv
.k.VSSSSSSSSv
.k.VSESSSSESv
.k.VSESSSSESv
.k.vsSSSSSSsv
.k..vSSqqSSv
.k..vvssssvv
.k.VVVVYYVVVv
.kVVVVVVVVVVVv
.kVVVvVWWWWVKKv
.SSVVvWWWWWKKKK
.SVVVvWWWWwWKKv
.kVVVvSSSSwVvvv
.kVVVVvVKVKVVvv
.kVVVVvVVVVVVvv
.k..KKK..KKK
""", """
.kVVVVVVVVVVVv
.kVVVvVWWWWVKKv
.SSVVvWWWWWKKKK
.SVVVvWWWWwWKKv
.kVVVvSSSSwVvvv
.kVVVVvVKVKVVvv
.kVVVVvVVKKKvvv
.k..KKK
""", """
.......VV..kkk
......VVVV.k.k
.....VVVVVv..k
....VVVVVVVv.k
...VVVVVVVVVvk
...VVVVVVVVVvk
...VVVVVVVVVvk
...VVVVVVVVVvk
...VVVVVVVVVvk
...VVVVVVVVVvk
...vVVVVVVVvvk
....vVVVVVvv.k
....vvvvvvvv.k
...VVVVVVVVVvk
..VVVVVVVVVVvk
..VVVvVVVVvVvk
.VVVVvVVVVvVVSS
.VVVVvVVVVvVvvS
.VVVVvVVVVvVvvk
.VVVVvVVVVvVvvk
.VVVVvVVVVvVvvk
....KKK..KKK.k
""", """
..VVVVVVVVVVvk
..VVVvVVVVvVvk
.VVVVvVVVVvVVSS
.VVVVvVVVVvVvvS
.VVVVvVVVVvVvvk
.VVVVvVVVVvVvvk
.VVVKKKVVVvVvvk
.........KKK.k
""", """
...VV......kkk
..VVVVVV...k.k
..VVVVVVV....k
..VVVVVVVVv..k
..VVVVVVWWv..k
..VVVVvWWWW..k
..VVVvWWSSS..k
..VVVvWSSSS..k
..VVVvSSSES..k
..VVVvSSSESS.k
..VVvvsSSSSs.k
...VVvSSSSq..k
...VVvvsss...k
...VVVVVYV...k
...VVVvVVVVKKk
...VVVvWWWWKKKk
..VVVVvWWWWKKSS
..VVVVvSSSwWVSk
..VVVVVvKVKV.k
..VVVVVvVVVv.k
.VVVVVVvVVVv.k
....KKKKKK...k
""", """
...VVVvVVVVKKk
...VVVvWWWWKKKk
..VVVVvWWWWKKSS
..VVVVvSSSwWVSk
..VVVVVvKVKV.k
.VVVVVVvVVVvvk
.VVVVVvVVVVv.k
..KKK....KKKKk
""", {9: ".k.VSESSSSESv", 10: ".k.VESESSESEv", 11: ".k.vsSSSSSSsv", 12: ".k..vSqWWqSv", 13: ".k..vvssssvv.KK", 14: ".k.VVVVYYVVWKKK", 15: ".kVVVVVVVVWWWKK",
      16: ".kVVVvVWWWWWWw", 17: ".SSVVvWWWWWWWv"})

# Thrift, who runs the sand pit and is late already
fig("thrift", """
......YYY
....YYYYYYq
...YWYYYYYYq
...YYYYYYYYq
...YYYYYYYYq
..qqqqqqqqqqqq
...KKKDDDDKK
...KDDDDDDDDK
...DDEDDDDEDdK
...DDEDDDDEDdKK
...dDDDDDDDDdKK
....DDWWWDDd.K
......dddd
....BOWDDWOB
...BBOOWWOOkwwk
..BBBOOOOOOkWWk
..BBdWWWWWWkKWk
..DD.OOOOOODWKk
....OOOOOOOkkkk
....KKK..KKK
....KKK..KKK
....kkk..kkk
""", """
...BBOOWWOOkwwk
..BBBOOOOOOkWWk
..DDdWWWWWWkKWk
....OOOOOOODWKk
....OOOOOOOkkkk
....KKK..KKK
....KKK..kkk
....kkk
""", """
......YYY
....YYYYYYq
...YWYYYYYYq
...YYYYYYYYq
...YYYYYYYYq
..qqqqqqqqqqqq
...KKKKKKKKKK
...KKKKKKKKKK
...dKKKKKKKKd
...dKKKYYKKKd
....dKKKKKKd
.....dKKKKd
......KKKK
....BOOKKOOB
...BBOOKKOOOBB
..BBBOWKKWOOBBB
..BBdWWWWWWWdBB
..DD.OOOOOOO.DD
....OOOOOOOO
....KKK..KKK
....KKK..KKK
....kkk..kkk
""", """
...BBOOOKKOOBB
..BBBOWOKKWOBBB
..DDdWWWWWWWdBB
....OOOOOOOO.DD
....OOOOOOOO
....KKK..KKK
....kkk..KKK
.........kkk
""", """
.....YYY
...YYYYYYq
...YWYYYYYq
...YYYYYYYYq
...YYYYYYYYq
..qqqqqqqqqqqq
...KKKKDDDD
..KKKKDDDDDD
.KKKKdDDDEDD
.KK.KdDDDEDDD
.KK..DDDDDDD
.K...dDDDDWW
......dddd
.....BOOWO
.....OBOWOkww
.....OBBOOkWWk
.....WWBBDkKWk
.....OOOODkWKk
.....OOOOOkkkk
.....KKKK
.....KKKK
.....kkkkk
""", """
.....BBOWOkww
...BBBOOWOkWWk
..DD.WWWBBkKWk
.....OOOODkWKk
....KKKKKKkkkk
...KKKK.KKK
.kKKK....KKk
.kk.......kkk
""", {9: ".DDDDEDDDDEDdDD", 10: ".DDDEDEDDEDEdDD", 11: ".BBdDDWWWWDDdBB",
      12: ".BB.DDDkkDDd.BB", 13: ".BBB..dddd..BBB", 14: "..BBBOWDDWOBBB", 15: "....BOOWWOOB", 16: "....OOOOOOOO", 17: "....WWWWWWWW", 18: "....OOOOOOOO", 19: "....OOOOOOOO"})


# the town: Ivy, whose garden is on the roof
fig("ivy", """
....K.KK.K..K
...KKdKKdKK.K
..KKKKdKKdKKK
..KdKKKKKKdKK
...KKdKKdKKK
....YYYYYYYY
...KKdKKdKKdK
...KDDDDDDDDK
...DDEDDDDEDd
..KDDEDDDDEDdK
..KdDDDDDDDddK
..K.DDDWWDDd.K
......dddd
....RGRRRRGR
...RRGRRRRGRG.G
..RRRGGGGGGRgGg
..DDdGGWWGGYYYY
..DD.GGWWGGDyyy
....GGGGGGGoyy
....GGG..GGg
....GGG..GGg
....KKK..KKK
""", """
...RRGRRRRGRG.G
..RRRGGGGGGRgGg
..DDdGGWWGGYYYY
....GGGWWGGDyyy
....GGGGGGGoyy
....GGG..GGg
....GGG..KKK
....KKK
""", """
...K..K.KK.K
...K.KKdKKdKK
...KKKdKKdKKKK
...KKdKKKKKKdK
....KKKdKKdKK
....YYYYYYYY
...KdKKdKKdKK
...KKdKKdKKdK
...DKdKKdKKKd
..KDKKdKKdKKdK
..K.KKdKKdKK.K
..K..KKdKKK..K
......dddd
....RGRRRRGR
.G.RRRGRRGRRR
.gGgRRRGGRRRRR
.YYYYGGGGGGdDD
.yyyDGGGGGG.DD
..yyoGGGGGGg
....GGG..GGg
....GGG..GGg
....KKK..KKK
""", """
.G.RRRGRRGRRR
.gGgRRRGGRRRRR
.YYYYGGGGGGdDD
.yyyDGGGGGGg
..yyoGGGGGGg
....GGG..GGg
....KKK..GGg
.........KKK
""", """
..K.KK.K
.KKdKKdKK
.KKKdKKdKKK
.KdKKKKdKKK
..KKdKKKKK
...YYYYYYYY
...KKdKDDDD
...KdKDDDDDD
...KKDDDDEDD
...KdDDDDEDDD
...KKdDDDDDD
....K.DDDDWW
......dddd
.....RRGRR
.....RRGRRoG.G
.....RRRGGogGg
.....GRRDDYYYY
.....GGGGGoyyy
.....GGGGGoyy
.....GGGg
.....GGGg
.....KKKKK
""", """
.....RRGRRoG.G
.....RRRRGogGg
.....GGRDDYYYY
.....GGGGGoyyy
....GGGGGGgyy
...GGGg.GGg
..KKg...GGg
..KK....KKKK
""", {9: ".DDDDEDDDDEDdDD", 10: ".DDDEDEDDEDEdDD", 11: ".RKdDDWWWWDDdRR", 12: ".RR.DDDRRDDd.RR", 13: ".RRR..dddd..RRR", 14: "..RRRGRRRRGRRR", 15: "....RGRRRRGR",
      16: "....RGGGGGGR", 17: "....GGGWWGGG", 18: "....GGGWWGGg", 19: "....GGGGGGGg"})

# Basil, who cooks while the town sleeps
fig("basil", """
.....WWWWWw
...WWWWWWWWw
...WWWWWWWWWw
...wwwwwwwwww
...KKddddddKK
...KddddddddK
...dKKddddKKd
...dddddddddd
...ddEddddEdd
..KddEddddEddK
..KKddKKKKddKK
...KKKKddKKKK
....dddWWddd
....WWRRRRWw
...WWWWRRWWww
..WWwWWWWWWWdWW
..WWwNNNNNNwdWw
..ddNNNNNNNN.ww
....NNNWWNNN
....NNNNNNNN
....KKK..KKK
....KKK..KKK
""", """
...WWWWRRWWww
..WWwWWWWWWWdWW
..ddwNNNNNNwdWw
...NNNNNNNNN.ww
....NNNWWNNN
....NNNNNNNN
....KKK..KKK
....KKK
""", """
.....WWWWWw
...WWWWWWWWw
...WWWWWWWWWw
...wwwwwwwwww
...KKKKKKKKKK
...KKKKKKKKKK
...KKKKKKKKKK
...KKKKKKKKKK
...dKKKKKKKKd
...ddKKKKKKdd
....dddddddd
.....dddddd
......dddd
....WWRRRRWw
...WWWWWWWWww
..WWWWWWWWWwWw
..WWwWWWWWWwWw
..ddNNNNNNNNdd
....WWNWWNWw
....NNNWWNNN
....KKK..KKK
....KKK..KKK
""", """
...WWWWWWWWww
..WWWWWWWWWwWw
..ddwWWWWWWwWw
....NNNNNNNNdd
....WWNWWNWw
....NNNWWNNN
....KKK..KKK
.........KKK
""", """
....WWWWWw
..WWWWWWWWw
..WWWWWWWWWw
...wwwwwwwww
...KKKKdddd
...KKKdddddd
...KKKddddKK
...KKddddddd
...KdddddEdd
...ddKdddEdddK
....ddddKKddKK
....dddddKKKK
.....ddddWWd
.....WRRRR
.....WWwWW
.....WWwWW.WW
.....WWwwddWW
.....NNNNNoww
.....NNNNN
.....NNNNN
.....KKKK
.....KKKKK
""", """
.....WWwWW
.....WWwWWoWW
.....WWWwwddWW
....NNNNNNoww
....NNNNNN
...KKKN.KKK
..KKK....KKK
..KK.....KKKK
""", {9: ".ddddEddddEdddd", 10: ".dddEdEddEdEddd", 11: ".WWKddKKKKddKww", 12: ".WWKKKKddKKKKww", 13: ".WW.ddWWWWdd.ww", 14: "..WWWWRRRRWWww", 15: "....WWWRRWWw",
      16: "....WWWWWWWw", 17: "....NNNNNNNN", 18: "....NNNNNNNN"})

# Rue, the astronomer: bent, small, the scarf nearly as long as the winter
fig("rue", """


.....SSSSSs
....SSSSSSSs
..W.SSSSSSSs.W
.WWWSSSSSSSsWWw
.WWWSSSSSSSsWWw
.WWKKKKSSKKKKWw
.WWKWEKKKKWEKWw
.WWKWWKSSKWWKWw
..WKKKKssKKKKw
....SSSddSSs
...NNNNNNNNNN
..NNYNNNNYNNNN
..VVNNNVVVVVN
.VVVNYNVVVVVNV
.VVNNNNVVYVVNV
.SS.NNYVVVVN.Ss
...VNNNVVYVVN
...VWNWVVVVVN
...VVVVVVVVNN
....KKK..KKK
""", """
.VVVNNNVVVVVNV
.VVNNYNVVVVVNV
.SSNNNNVVYVVNSs
...VNNYVVVVN
...VNNNVVYVVN
...VWNWVVVVVN
...VVVVVVKKKN
....KKK
""", """


.....SSSSSs
....SSSSSSSs
.W..SSSSSSSs.W
.WWWWSSSSSsWWWw
.WWWwWSSSSWwWWw
.WWwWWwWWwWWwWw
.WWwWWwWWwWWwWw
.WWWwWWwWWwWwWw
..WWwWWwWWwWww
....sWWwWWws
...NNNNNNNNNN
..NNNYNNNNYNNN
..VVVVVNNNVVN
.VVVVVVNYNVVNV
.VNVVVVNNNVVNV
.SSVVVVYNN.NVSs
...VVVVNNNVVN
...VVVVWNWVVN
...VVVVVVVVNN
....KKK..KKK
""", """
.VVVVVVNNNVVNV
.VNVVVVNYNVVNV
.SSVVVVNNNVVNSs
...VVVVYNNVVN
...VVVVNNNVVN
...VVVVWNWVVN
...KKKVVVVVNN
.........KKK
""", """


.....SSSSs
....SSSSSSS
.W.WSSSSSSSS
.WWWWSSSSSSS
.WWWWWSSSSSS
.WWWWWSSKKKK
.WWWWWKKKWEK
..WWWSSSKWWKS
..WWwSSSKKKKS
.....sSSSSdd
....NNNNNNN
...NNYNNNYNN
...NNNNVVVV
..NNYNVVVVVN
..NNN.VVNVVN
..NYN.VVSSVN
..NNN.VVVVVN
..W.W.VVVVVN
.....VVVVVVN
.....KKKKKK
""", """
...NNNNVVVV
.NNNYNVVVVVN
.NYN..VVNVVVN
.NN...VVVSSVN
.W....VVVVVN
.....VVVVVVN
....KKVVVVNN
....KK...KKKK
""", {9: ".WWKWEKKKKWEKWw", 10: ".WWKWWKSSKWWKWw", 11: "..WKKKKssKKKKw", 12: "....SRRRRSSs", 14: ".SNNYNNNNYNNNSs", 15: ".SVVNNNVVVVVVSs", 16: ".VVVNYNVVVVVVV",
      17: "..VVNNNVVYVVN", 18: "...VNNYVVVVN"})

# Saffron, director of the lamp works
fig("saffron", """
.....WWWWWW
...WWWWWWWWWw
..WWWwWWWWWWWw
..WWwWWWWwwWWww
..WWWWWWwWWwWWw
...WWWSSSSSwWWw
...WWSSSSSSSWWw
...KKKKKKKKKKWw
...KWKKSSKWKKw
...KKKKSSKKKKw
...SSSSSSSSSs
....SSRRRSSs
......SSss
...YYYSSSSYYy
..YYWYYSSYYYYy
..YyYYYYYYYYyYy
..YyYYYyYYWYyYy
..SSyYYyYYYYySs
...YWYYyYYYYy
...YYYYyYYWYyy
..YYYYYyYYYYYy
....RR...RR
""", """
..YYWYYSSYYYYy
..YyYYYYYYYYyYy
..SSYYYyYYWYyYy
...yYYYyYYYYySs
...YWYYyYYYYy
...YYYYyYYWYyy
..YYYYYyYRRYYy
....RR
""", """
.....WWWWWW
...WWWWWWWWWw
..WWWWWwWWWWWw
.WWWWWwWWWwWWw
.WWWWwWWWwWWWw
.WWWWwWWWwWWw
..WWWwWWWwWWw
..WWWWwWWWwWw
...wWWWwWWWww
....wWWWwWww
.....wwwwww
......ssss
....YYYYYYYY
...YYyyyyyyYYy
..YYYYYYYYYYYy
..YyYWYYYYYYyYy
..YyYYYyYYYYyYy
..SSyYYyYYWYySs
...YYYYyYYYYy
...YWYYyYYYYyy
..YYYYYyYYYYYy
....RR...RR
""", """
..YYYYYYYYYYYy
..YyYWYYYYYYyYy
..SSYYYyYYYYyYy
...yYYYyYYWYySs
...YYYYyYYYYy
...YWYYyYYYYyy
..YYRRYyYYYYYy
.........RR
""", """
....WWWWWW
..WWWWWWWWWw
.WWWwWWWWWWWw
.WWwWWWWWwwWWw
.WWWWWWWWSSwWw
.WWWWWWSSSSSw
.wWWWWSSSSSS
..wWWWKKKKKKK
..wWWSSSSKWKK
...wWSSSSKKKSS
...wwsSSSSSSS
.....sSSSSRR
......ssSS
....YYYYSSY
....YYyYYSY
....YYyYYYY
....YYyYWYy
....YySSYYy
....YYYYYYy
...YWYYYYYyy
...YYYYYYYYy
.....RRRRR
""", """
....YYyYYSY
....YYyyYYYY
....YYYYyySS
....YYYYYYy
...YYYWYYYy
..YYYYYYYYyy
..YYYYYYYYYy
..RR.....RRR
""", {8: "...KKKKKKKKKKWw", 9: "...WKWKSSWKWKoS", 10: "...KKKKSSKKKKSS", 11: "...SSSSSSSSSsYy", 12: "....SRWWRSSs.Yy", 13: "......SSss..YYy", 14: "...YYYSSSSYYYy",
      15: "..YYWYYSSYYYy", 16: ".YYyYYYYYYYYy", 17: ".Yy.YYYyYYWYy", 18: "..SSYYYyYYYYy"})


# ---- the portraits -------------------------------------------------------------------------------------------------------------------------
BROWN2 = [(236, 184, 136), (204, 140, 96), (160, 100, 76), (104, 60, 60)]


def _swap(cv, a, b):
    """One colour less."""
    for row in cv.p:
        for x in range(cv.w):
            if row[x] == a:
                row[x] = b


def _dome(c, cx, cy, rx, ry, r3, y1, p=2.2):
    """A cap or a hat's crown: round above, cut off below row y1."""
    for y in range(int(cy - ry) - 1, y1 + 1):
        for x in range(int(cx - rx) - 1, int(cx + rx) + 2):
            dx, dy = (x + .5 - cx) / rx, min(0, (y + .5 - cy) / ry)
            if abs(dx) ** p + abs(dy) ** p <= 1:
                nd = -(dx * .75 + dy * .65)
                c.set(x, y, r3[0] if nd > .62 else r3[1] if nd > -.28 else r3[2])


def _q_bryony():
    y3 = [(255, 232, 120), (248, 184, 56), (196, 120, 48)]
    h, b, red = (72, 48, 72), [(108, 184, 220), (56, 120, 176)], (216, 72, 72)
    cv = A._page((160, 200, 152), (196, 224, 172))

    def body(c):
        A._shoulders(c, 38, [b[0], b[0], b[1]], 16)
        c.rect(21, 34, 26, 39, BROWN2[2]), poly(c, [(19, 38), (29, 38), (24, 42)], BROWN2[1])
        for i in range(30):                               # the rope over her shoulder, two strands
            for k in range(4):
                x, y = 9 + i, 37 + k + i // 2
                if c.get(x, y) and y < 46:
                    c.set(x, y, INK if k == 3 else y3[2] if (i + k) % 4 == 0 else PAPER)
    A._layer(cv, body)

    def head(c):
        for s in (-1, 1):                                 # short hair, its ends turned out
            for i, (dx, y, r) in enumerate(((11.6, 21, 3.6), (12.2, 25, 3.4), (11, 29, 2.8))):
                disc(c, 24 + s * dx, y, r, r, h)
            c.set(24 + s * 15 - (s > 0), 29, h), c.set(24 + s * 14 - (s > 0), 30, h)
        A._face(c, 24, 25, 11, 12, BROWN2, .84)
        for x in range(13, 36):
            for y in range(15, 20 + (x * 5 % 3) + (3 if x < 16 or x > 32 else 0)):
                c.set(x, y, h)
    A._layer(cv, head)

    def helmet(c):
        _dome(c, 24, 16, 14, 13, y3, 16, 2.4)
        for x in (18, 24, 30):                            # the slots for the air
            c.rect(x - 1, 7 + abs(x - 24) // 4, x, 11, y3[2]), c.set(x - 1, 7 + abs(x - 24) // 4, INK), c.rect(x - 1, 8 + abs(x - 24) // 4, x - 1, 10, INK)
        c.rect(10, 15, 37, 17, y3[1]), c.rect(30, 15, 37, 17, y3[2]), c.rect(10, 15, 24, 15, y3[0])
        c.rect(33, 11, 35, 13, PAPER)
    A._layer(cv, helmet)
    for s in (-1, 1):                                     # the straps meet under her chin
        curve(cv, [(24 + s * 10.6 - (s > 0), 18), (24 + s * 11.4 - (s > 0), 31), (24 + s * 4 - (s > 0), 36)], b[1])
    cv.rect(21, 36, 26, 37, b[1]), cv.rect(23, 36, 24, 37, y3[0])
    A._brows(cv, 24, 21, 5.6, h, 5, 1), cv.rect(27, 20, 31, 21, BROWN2[1]), cv.rect(28, 19, 31, 19, h), cv.set(27, 20, h)
    A._eyes(cv, 24, 24, 5.6, 3, 4, 0, True)
    A._nose(cv, 24, 27, BROWN2)
    for i, y in enumerate((31, 32, 33, 33, 33, 33, 32, 31, 30)):                                               # a daring grin, up on one side
        cv.set(20 + i, y, BROWN2[3])
        if 0 < i < 8:
            cv.rect(20 + i, 31, 20 + i, y - 1, PAPER)
    cv.rect(20, 30, 27, 30, BROWN2[3])
    cv.rect(15, 29, 19, 30, PAPER), cv.rect(17, 29, 17, 30, y3[0]), cv.rect(15, 31, 19, 31, BROWN2[2])          # a plaster
    return A._frame(cv)


def _q_burdock():
    k, m = [(188, 140, 96), (136, 92, 68), (92, 60, 60)], [(168, 204, 96), (92, 144, 76)]
    red, w = [(248, 132, 108), (212, 72, 72)], (208, 212, 212)
    sk = [SKIN[0], SKIN[1], SKIN[2], k[1]]
    cv = A._page((224, 200, 152), (244, 224, 180))

    def basket(c):                                        # behind his shoulders, full
        for x, y, r in ((6, 30, 4), (42, 29, 4.4), (38, 26, 3)):
            hs.ellipse(c, x, y, r, r * .8, [red[0], red[1], red[1], red[1]]), c.rect(int(x) - 1, int(y) + 2, int(x), int(y) + 6, PAPER), c.set(int(x) - 2, int(y) - 1, PAPER)
        for y in range(33, 46):
            for x in range(3, 45):
                c.set(x, y, k[0] if y < 35 or (x // 3 + y // 2) % 2 else k[1])
    A._layer(cv, basket)

    def body(c):
        A._shoulders(c, 38, k, 17)
        for x0, y0, c1, c2 in ((10, 41, m[0], m[1]), (33, 42, red[0], red[1])):                                  # patches, sewn on
            c.rect(x0, y0, x0 + 5, y0 + 5, c1)
            for i in range(0, 6, 2):
                c.set(x0 + i, y0, c2), c.set(x0, y0 + i, c2), c.set(x0 + 5, y0 + i, c2)
    A._layer(cv, body)

    def head(c):
        A._ears(c, 24, 25, 11.4, sk), A._face(c, 24, 25, 11.6, 12, sk, .94)
    A._layer(cv, head)

    def whiskers(c):                                      # white, all round his face, the chin too
        for y in range(18, 43):
            for x in range(8, 41):
                dx, dy = (x + .5 - 24) / 14.0, (y + .5 - 28) / 13.0
                if dx * dx + dy * dy > 1 + (.14 if (x // 2 + y // 3) % 2 else 0):
                    continue
                if ((x + .5 - 24) / 9.6) ** 2 + ((y + .5 - 25.5) / 9.6) ** 2 < 1 or y < 21 and abs(x - 23.5) < 9.6:
                    continue
                f = (x * 2 + y + int(2 * math.sin(y * .7))) % 6
                c.set(x, y, w if f == 0 or dx > .66 or dy > .82 else PAPER)
    A._layer(cv, whiskers)

    def hat(c):
        _dome(c, 24, 16, 11.6, 9.6, k, 16, 2.6)
        for y in range(12, 20):                           # a brim which has hung in the rain
            for x in range(4, 44):
                yy = 14.2 + ((x + .5 - 24) / 20.0) ** 2 * 3.4
                if yy <= y + .5 < yy + 3.6:
                    c.set(x, y, k[0] if y < yy + .6 and x < 27 else k[1] if y < yy + 2.4 else k[2])
        for x, y, r in ((17, 11, 3.4), (22, 9, 3.6), (28, 10, 3.4), (32, 13, 2.4), (13.4, 14.6, 2.2)):                   # moss
            hs.ellipse(c, x, y, r, r * .8, [m[0], m[0], m[0], m[1]])
            c.set(int(x), int(y), m[1]), c.set(int(x) + 2, int(y) - 1, m[1])
        c.rect(29, 6, 30, 9, PAPER), c.rect(27, 4, 32, 5, red[1]), c.rect(28, 3, 31, 3, red[1]), c.set(28, 4, red[0]), c.set(30, 4, PAPER)         # and a mushroom on it
    A._layer(cv, hat)
    for s in (-1, 1):
        x = int(24 + s * 5.4)
        cv.rect(x - 3, 21, x + 2, 21, PAPER), cv.rect(x - 2, 20, x + 1, 20, PAPER), cv.rect(x - 2, 22, x + 1, 22, w)
        cv.rect(x - 1, 27, x + 1, 27, sk[2])              # the skin under his eyes hangs a little
    A._eyes(cv, 24, 23, 5.4, 2, 3)

    def nose(c):
        hs.ellipse(c, 24, 28.4, 3.6, 3.2, [red[0], red[0], red[1], red[1]]), c.set(22, 27, PAPER)
    A._layer(cv, nose, red[1])
    A._cheeks(cv, 24, 29, 7.4, red[0])
    for s in (-1, 1):
        poly(cv, [(24, 32), (24 + s * 4, 32), (24 + s * 8, 34.6), (24 + s * 3, 35)], PAPER), curve(cv, [(24 + s * 2, 35), (24 + s * 5, 35.4), (24 + s * 8, 34.4)], w)
    cv.rect(22, 35, 25, 35, k[2]), cv.rect(22, 36, 25, 36, red[1])
    return A._frame(cv)


def _q_linden():
    h, g = [(196, 132, 80), (148, 92, 64), (100, 60, 56)], [(136, 188, 108), (76, 136, 84), (44, 92, 76)]
    red, gold = (224, 72, 64), (252, 208, 88)
    cv = A._page((168, 196, 188), (204, 224, 204))

    def back(c):
        disc(c, 24, 20, 12.6, 9.6, h[2])
    A._layer(cv, back)

    def body(c):
        A._shoulders(c, 37, g, 18)
        c.rect(21, 34, 26, 39, SKIN[2])
        poly(c, [(18, 36), (30, 36), (24, 43)], PAPER), poly(c, [(22.6, 39), (25.6, 39), (26, 46), (22, 46)], g[2])
        poly(c, [(14, 37), (19, 35), (24, 43), (20, 46)], g[0]), poly(c, [(34, 37), (29, 35), (24.6, 43), (28, 46)], g[2])
        c.rect(34, 41, 36, 43, gold), c.set(35, 42, g[2])
    A._layer(cv, body)

    def head(c):
        A._face(c, 24, 25, 10.4, 12.6, SKIN, .84)
        for x in range(12, 36):                           # parted, drawn back tightly
            for y in range(14, 30):
                dx = abs(x + .5 - 24)
                if y < 15 + dx * .55 + max(0, dx - 8.4) * 7:
                    c.set(x, y, h[2] if x > 32 or (x + y) % 5 == 0 else h[0] if x + y < 32 else h[1])
    A._layer(cv, head)

    def braid(c):
        for i in range(6):
            hs.ellipse(c, 10.6 + (.8 if i % 2 else -.6) + abs(i - 1) * .3, 27.4 + i * 3.2, 3.4 - i * .12, 2.4, [h[0], h[0], h[1], h[2]])
        for i in range(5):
            line(c, 8 + i * .3, 28.4 + i * 3.2, 13 + i * .3, 29.8 + i * 3.2, h[2])
        c.rect(10, 43, 14, 44, red), c.rect(10, 45, 14, 46, h[1])
    A._layer(cv, braid)

    def hat(c):
        _dome(c, 24, 14, 11, 10.6, g, 12, 2.6)
        curve(c, [(20, 4), (25, 7), (30, 5)], g[2])
        c.rect(13, 11, 34, 13, red), c.rect(30, 11, 34, 13, h[2])
        for x in range(7, 42):
            yy = 13.6 + ((x + .5 - 24) / 18.0) ** 2 * -1.2
            for y in range(10, 18):
                if yy <= y + .5 < yy + 3:
                    c.set(x, y, g[0] if y + .5 < yy + 1 and x < 28 else g[1] if x < 32 and y + .5 < yy + 2.2 else g[2])
    A._layer(cv, hat)

    def feather(c):
        poly(c, [(31, 13), (33, 5), (38, 2), (38, 6), (34, 12)], PAPER), line(c, 32, 12, 37, 3, SKIN[2])
    A._layer(cv, feather)
    A._brows(cv, 24, 21, 5.2, h[2], 5, -1, 1), cv.rect(17, 21, 20, 21, h[2]), cv.rect(27, 21, 30, 21, h[2])       # strict...
    A._eyes(cv, 24, 24, 5.2, 3, 4, 0, True)
    A._nose(cv, 24, 28, SKIN)
    A._smile(cv, 24, 32, 3, h[2]), cv.rect(23, 36, 24, 36, SKIN[2])                                               # ...but kind
    for x, y in ((30, 29), (31, 29), (30, 30), (31, 30), (32, 30), (31, 31), (28, 28)):
        cv.set(x, y, red)                                 # paint on her cheek
    _swap(cv, SKIN[3], h[2])
    return A._frame(cv)


def _q_cress():
    tan = [(248, 212, 164), (232, 176, 124), (196, 128, 92), (136, 80, 72)]
    h, red, b, y = [(92, 68, 92), (56, 40, 64)], [(244, 104, 84), (180, 52, 68)], [(136, 212, 232), (68, 140, 196)], (255, 212, 84)
    cv = A._page((168, 212, 216), (204, 232, 228))

    def body(c):
        A._shoulders(c, 41, [red[0], red[0], red[1]], 12, slope=3)
        c.rect(21, 37, 26, 41, tan[2])
        c.rect(18, 41, 28, 42, PAPER), c.rect(20, 41, 27, 41, tan[2]), c.rect(18, 45, 28, 45, PAPER)
    A._layer(cv, body)

    def hair(c):                                          # it stands up, wet, in all directions
        disc(c, 23.5, 21, 14, 13, h[1])
        for x0, y0, x1, y1 in ((12, 13, 7, 9), (16, 9, 13, 3), (21, 8, 21, 2), (27, 8, 30, 2), (32, 10, 37, 5), (35, 15, 41, 13), (10, 20, 6, 18), (37, 21, 41, 21)):
            poly(c, [(x0 - 3, y0 + 3), (x1, y1), (x0 + 4, y0 + 2)], h[1])
        for x0, y0, x1, y1 in ((14, 10, 13, 5), (21, 8, 21, 4), (11, 14, 9, 11), (27, 8, 29, 4)):
            line(c, x0, y0, x1, y1, h[0], 2)
    A._layer(cv, hair)

    def head(c):
        A._ears(c, 24, 28, 12.6, tan), A._face(c, 24, 27.6, 12.8, 11.8, tan, .92)
        for x in range(11, 37):
            for y in range(14, 20 + (3 if x < 13 or x > 34 else 0) + (2 if x % 5 == 1 else 1 if x % 5 == 2 else 0)):
                if abs(x + .5 - 24) < 13:
                    c.set(x, y, h[1])
    A._layer(cv, head)

    def goggles(c):
        c.rect(10, 14, 37, 16, red[1])
        for s in (-1, 1):
            hs.ellipse(c, 24 + s * 6.4, 15, 5.8, 4.6, [red[0], red[0], red[0], red[1]])
            hs.ellipse(c, 24 + s * 6.4, 15, 4.2, 3.2, [b[0], b[0], b[1], b[1]])
            line(c, 24 + s * 6.4 - 2, 15, 24 + s * 6.4, 13, PAPER)
    A._layer(cv, goggles)
    A._brows(cv, 24, 22, 6.2, h[1], 4, 1)
    A._eyes(cv, 24, 25, 6.2, 4, 5)
    for s in (-1, 1):
        cv.set(int(24 + s * 6.2) + (0 if s < 0 else 0), 28, PAPER)                                              # they shine
    A._nose(cv, 24, 30, tan), A._cheeks(cv, 24, 32, 9, red[0])
    A._smile(cv, 24, 33, 4, tan[3], red[1], PAPER)
    cv.set(25, 33, red[1])                                # a gap between his teeth

    def jar(c):                                           # and look what is in it
        c.rect(33, 32, 43, 45, b[0]), c.rect(34, 30, 42, 31, PAPER), c.rect(33, 32, 43, 33, PAPER), c.rect(42, 34, 43, 45, b[1]), c.rect(34, 35, 34, 37, PAPER)
        for x, yy in ((37, 36), (38, 35), (39, 35), (40, 36)):
            c.rect(x, yy, x, 38 if x in (38, 39) else 37, h[1])
        c.set(38, 36, y), c.rect(39, 39, 39, 40, h[1]), c.rect(40, 40, 40, 42, h[1]), c.set(39, 43, h[1])         # a tadpole
    A._layer(cv, jar)

    def hand(c):
        for i in range(2):
            c.rect(31, 40 + i * 3, 35, 41 + i * 3, tan[1]), c.rect(31, 41 + i * 3, 35, 41 + i * 3, tan[2])
    A._layer(cv, hand)
    _swap(cv, tan[3], h[0])
    return A._frame(cv)


def _q_sedge():
    g, b = [(184, 188, 116), (132, 140, 88), (84, 96, 80)], [(108, 152, 200), (64, 100, 152)]
    w, red, y = (208, 212, 216), (224, 80, 72), (252, 208, 88)
    sk = [(255, 224, 192), (240, 184, 144), (208, 136, 108), (148, 88, 80)]
    cv = A._page((168, 204, 196), w)
    curve(cv, [(41, 46), (40, 20), (35, 3)], sk[3]), curve(cv, [(42, 46), (41, 20), (36, 3)], INK)                # the rod

    def body(c):
        A._shoulders(c, 38, [b[0], b[0], b[1]], 18)
        for y0 in (40, 43):
            for x in range(6, 42):
                if c.get(x, y0) and x % 5 < 4:
                    c.set(x, y0, b[1])
        c.rect(21, 34, 26, 40, sk[2]), poly(c, [(17, 38), (21, 37), (24, 42), (20, 43)], b[0]), poly(c, [(31, 38), (27, 37), (24, 42), (28, 43)], b[1])
        c.rect(14, 38, 17, 46, g[1]), c.rect(30, 38, 33, 46, g[2]), c.rect(14, 44, 33, 46, g[1]), c.rect(15, 43, 16, 44, y), c.rect(31, 43, 32, 44, y)
    A._layer(cv, body)

    def hair(c):                                          # grey, cut by herself
        for x in range(10, 38):
            e = 33 + (x * 7 % 4) - (abs(x - 23.5) < 9) * 6
            for yy in range(17, e):
                c.set(x, yy, w if (x * 3 + yy // 5) % 4 else g[2] if x > 34 else PAPER)
    A._layer(cv, hair)

    def head(c):
        A._face(c, 24, 25.6, 10.4, 11.8, sk, .9)
        for x in range(13, 35):
            for yy in range(15, 20 + (x * 5 % 3)):
                if x < 18 or x > 29 or yy < 19:
                    c.set(x, yy, w if x % 3 else PAPER)
    A._layer(cv, head)

    def hat(c):
        _dome(c, 24, 14, 12, 10.6, g, 14, 3)
        for x in range(4, 44):
            yy = 13 + ((x + .5 - 24) / 20.0) ** 2 * 5
            for q in range(11, 22):
                if yy <= q + .5 < yy + 4:
                    c.set(x, q, g[0] if q + .5 < yy + 1 and x < 30 else g[1] if q + .5 < yy + 2.8 else g[2])
        c.rect(13, 11, 34, 12, g[2])
    A._layer(cv, hat)

    def fly(x, yy, c1, c2, s):                            # her flies: feather, body, a glint
        cv.rect(x, yy, x + 1, yy + 1, c1), cv.set(x + 2 * s, yy - 1, c2), cv.set(x + s * 2, yy - 2, c2), cv.set(x + s * 3, yy - 2, c2), cv.set(x - s, yy + 1, INK), cv.set(x - s, yy + 2, INK)
    fly(15, 9, red, PAPER, -1), fly(20, 6, y, red, 1), fly(26, 9, b[1], y, 1), fly(31, 7, red, PAPER, 1), fly(20, 11, PAPER, b[0], -1), fly(32, 11, y, b[0], 1)
    A._brows(cv, 24, 21, 5.2, g[2], 5, 1)
    A._eyes(cv, 24, 24, 5.2, 3, 3)
    for s in (-1, 1):                                     # years of looking at water
        x = int(24 + s * 8.4) - (s > 0)
        cv.set(x, 24, sk[2]), cv.set(x + s, 23, sk[2]), cv.set(x, 26, sk[2]), cv.set(x + s, 27, sk[2])
    A._nose(cv, 24, 28, sk, True), A._cheeks(cv, 24, 29, 7, (232, 140, 116))
    for i, yy in enumerate((32, 33, 34, 34, 34, 33, 32, 31)):                                                    # a quiet smile, a little on one side
        cv.set(20 + i, yy, sk[3])
    cv.rect(22, 36, 25, 36, sk[2])
    _swap(cv, (232, 140, 116), sk[2])
    return A._frame(cv)


def _q_rye():
    w, h, b = [PAPER, (224, 228, 228), (172, 184, 200)], [(140, 96, 80), (88, 56, 64)], [(120, 172, 212), (72, 116, 172), (48, 76, 128)]
    sk = [(255, 236, 216), (248, 208, 176), (220, 156, 128), h[0]]
    cv = A._page((216, 200, 168), (240, 228, 196))
    for x, y in ((6, 9), (10, 5), (40, 7), (43, 14), (38, 12), (5, 20), (8, 28), (42, 25)):                       # flour in the air
        cv.set(x, y, PAPER)

    def body(c):
        A._shoulders(c, 37, w, 22, slope=4)
        c.rect(19, 34, 28, 39, sk[2]), poly(c, [(15, 37), (19, 36), (24, 42), (18, 43)], w[0]), poly(c, [(33, 37), (29, 36), (24, 42), (30, 43)], w[1])
        c.rect(13, 40, 15, 46, b[1]), c.rect(32, 40, 34, 46, b[2]), c.rect(13, 44, 34, 46, b[1]), c.rect(24, 43, 24, 43, w[2])
    A._layer(cv, body)

    def head(c):                                          # a jaw like a millstone
        A._ears(c, 24, 24, 13, sk), A._face(c, 24, 24.6, 13, 13.4, sk, 1.0)
        for y in range(24, 39):
            for x in range(11, 37):
                if abs(x + .5 - 24) < 12.4 - max(0, y - 33) * .9 and y > 31:
                    c.set(x, y, sk[1] if x < 32 else sk[2])
        for s in (-1, 1):                                 # side whiskers
            for y in range(15, 35):
                for x in range(9, 39):
                    q = abs(x + .5 - 24)
                    if q > 11.4 - max(0, y - 24) * .42 + (.6 if y % 3 else 0) and c.get(x, y) and (x - 24) * s > 0 and not (22 < y < 26 and q > 13):
                        c.set(x, y, h[0] if s < 0 and (x + y) % 3 else h[1])
    A._layer(cv, head)

    def cap(c):                                           # small, round, on the very top
        _dome(c, 24, 13, 10.4, 8.4, b, 13, 2.6), c.rect(14, 12, 33, 14, b[2]), c.rect(14, 12, 24, 12, b[1])
        for x, y in ((19, 7), (20, 7), (18, 8), (26, 6), (28, 9), (22, 9), (29, 10)):
            c.set(x, y, w[1])
    A._layer(cv, cap)
    for s in (-1, 1):                                     # brows like two sacks laid down
        x = int(24 + s * 6)
        cv.rect(x - 4, 19, x + 3, 20, h[1]), cv.rect(x - 4 if s > 0 else x - 1, 21, x if s > 0 else x + 3, 21, h[1]), cv.rect(x - 2, 18, x + 1, 18, h[0])
    A._eyes(cv, 24, 23, 6, 3, 3)
    A._nose(cv, 24, 26, sk, True), cv.rect(21, 27, 26, 28, sk[2]), cv.rect(22, 26, 23, 27, sk[0])
    for i in range(10):                                   # the mouth shut, its corners firm; a hint of pride
        cv.set(19 + i, 32 + (1 if i in (0,) else 0) - (1 if i == 9 else 0), h[1])
    cv.rect(21, 34, 26, 34, sk[2]), cv.rect(23, 36, 24, 37, sk[2])
    for x, y in ((14, 29), (15, 28), (16, 29), (15, 30), (17, 30), (30, 17), (31, 16), (32, 17), (31, 28), (32, 29), (33, 28)):         # and flour, though he would deny it
        cv.set(x, y, PAPER)
    return A._frame(cv)


def _q_broom():
    h, j = [(216, 148, 92), (168, 100, 68), (112, 64, 60)], [(255, 184, 96), (240, 128, 56), (180, 80, 52)]
    b, w = (84, 148, 204), (212, 212, 216)
    sk = [SKIN[0], SKIN[1], SKIN[2], h[1]]
    cv = A._page((216, 192, 204), (240, 220, 216))

    def body(c):
        A._shoulders(c, 38, j, 17)
        c.rect(21, 34, 26, 40, sk[2])
        poly(c, [(15, 38), (20, 34), (24, 42), (18, 45)], j[0]), poly(c, [(33, 38), (28, 34), (24, 42), (30, 45)], j[2])                       # the collar stands
        c.rect(24, 42, 24, 46, INK), c.rect(6, 42, 13, 43, PAPER)
        for x, y in ((9, 45), (12, 40), (16, 45), (19, 43), (21, 45)):
            c.set(x, y, h[0])                             # dust
    A._layer(cv, body)

    def head(c):
        A._ears(c, 24, 25, 10.8, sk), A._face(c, 24, 25, 11, 12.2, sk, .8)
    A._layer(cv, head)

    def hair(c):                                          # squashed by the helmet, sprung up again
        for pts, k in (([(10, 24), (8, 14), (13, 7), (21, 4), (30, 4), (37, 9), (39, 16), (37, 24), (35, 17), (30, 15), (27, 19), (24, 15), (20, 20), (17, 16), (13, 18), (12, 24)], 1),
                       ([(14, 9), (10, 5), (18, 6)], 1), ([(24, 5), (27, 1.6), (29, 5)], 1), ([(33, 7), (39, 5), (37, 11)], 1),
                       ([(10, 18), (11, 12), (17, 7), (23, 6), (15, 12), (13, 17)], 0), ([(25, 7), (28, 7), (24, 14), (21, 17)], 0),
                       ([(36, 10), (38, 16), (37, 22), (35, 16), (31, 13)], 2)):
            poly(c, pts, h[k])
        curve(c, [(19, 7), (15, 11), (16, 15)], h[2]), curve(c, [(30, 6), (31, 10), (28, 16)], h[2])
    A._layer(cv, hair)
    A._brows(cv, 24, 21, 5.4, h[2], 5, 1, 2)
    A._eyes(cv, 24, 24, 5.4, 3, 4)
    A._nose(cv, 24, 28, sk)
    for x, y in ((16, 29), (18, 30), (20, 29), (28, 30), (30, 29), (32, 30)):
        cv.set(x, y, sk[2])
    for i, y in enumerate((31, 32, 33, 33, 33, 32, 31, 30)):                                                    # a grin on one side
        cv.set(19 + i, y, h[2])
        if i > 1:
            cv.rect(19 + i, 31, 19 + i, y - 1, PAPER)
    line(cv, 14, 25, 16, 27, h[0]), line(cv, 14, 26, 15, 27, h[0])                                               # dust on the cheek

    def helmet(c):
        for y in range(29, 46):
            for x in range(29, 46):
                dx, dy = (x + .5 - 41) / 9.0, (y + .5 - 41.5) / 8.0
                if dx * dx + dy * dy <= 1:
                    c.set(x, y, PAPER if dx + dy < .1 else w)
        poly(c, [(39, 33), (43, 33), (44, 38), (39, 38)], b)
        poly(c, [(33, 40), (45, 39), (46, 44), (34, 44)], INK), line(c, 36, 41, 39, 41, b)
        poly(c, [(30, 38), (37, 36), (45, 37), (45, 39), (37, 38.6), (31, 41)], j[1])                            # its peak
    A._layer(cv, helmet)
    return A._frame(cv)


def _q_heather():
    v, w = [(204, 156, 216), (156, 104, 180), (104, 68, 132)], (208, 208, 220)
    pink, gold, dark = (244, 148, 136), (252, 208, 96), (92, 68, 88)
    sk = [(255, 228, 204), (244, 196, 164), (216, 148, 124), (152, 92, 88)]
    cv = A._page((188, 208, 172), (216, 228, 192))
    A._layer(cv, lambda c: (curve(c, [(6, 46), (6, 14), (6, 9)], sk[3], 2), curve(c, [(6, 10), (5, 3), (11, 4)], sk[3], 2), curve(c, [(10, 4), (13, 6), (11, 10)], sk[3], 2)))

    def body(c):
        A._shoulders(c, 36, v, 21, slope=7)
        for x0, x1 in ((14, 9), (19, 17), (31, 34)):
            line(c, x0, 39, x1, 46, v[2])
    A._layer(cv, body)

    def hood(c):
        for y in range(3, 40):
            for x in range(7, 42):
                dx, dy = (x + .5 - 24) / (15.4 if y > 18 else 15.4 * math.sqrt(max(0, (y - 1) / 18.0)) ** 1.1), (y + .5 - 24) / 15.0
                if abs(dx) < 1 and dy < 1 and (y < 30 or abs(dx) ** 2 + max(0, (y - 30) / 10.0) ** 2 < 1):
                    nd = -(dx * .8 + dy * .3)
                    c.set(x, y, v[0] if nd > .55 else v[1] if nd > -.45 else v[2])
        curve(c, [(24, 4), (15, 12), (11, 26)], v[0]), curve(c, [(27, 5), (36, 14), (36, 28)], v[2])
        disc(c, 24, 25.6, 11.8, 13.4, v[2])
    A._layer(cv, hood)

    def head(c):
        A._face(c, 24, 26, 10.2, 11.8, sk, .9)
        for y in range(13, 30):                           # white hair, parted in the middle
            for x in range(13, 36):
                dx = abs(x + .5 - 24)
                if dx < 10.8 and y < 16.4 + dx * .55 + max(0, dx - 8) * 3.4 and y > 12.4 + dx * dx * .035:
                    c.set(x, y, w if (x + (y // 2) * (1 if x < 24 else -1)) % 4 == 0 or x > 32 else PAPER)
    A._layer(cv, head)
    A._brows(cv, 24, 22, 5.2, w, 4, 1)
    A._eyes(cv, 24, 25, 5.2, 3, 3)
    for s in (-1, 1):                                     # seventy years of wind and laughter
        x = int(24 + s * 8.2) - (s > 0)
        cv.set(x, 25, sk[2]), cv.set(x, 27, sk[2]), cv.set(x + s, 28, sk[2]), cv.set(int(24 + s * 4.4) - (s > 0), 31, sk[2]), cv.set(int(24 + s * 5.2) - (s > 0), 32, sk[2])
    A._nose(cv, 24, 28, sk, True), A._cheeks(cv, 24, 30, 7.4, pink), A._smile(cv, 24, 32, 3, sk[3])
    cv.rect(22, 36, 25, 36, sk[2])
    A._layer(cv, lambda c: disc(c, 20, 41.6, 2, 2, gold))

    def lamb(c):
        for x, y, r in ((30, 43, 5), (36, 42, 5.4), (42, 43, 5), (34, 39, 4), (39, 38, 4)):
            disc(c, x, y, r, r, PAPER)
        for x, y in ((29, 43), (32, 41), (31, 45), (34, 44), (43, 41), (44, 44), (41, 45), (37, 45)):
            c.rect(x, y, x + 1, y, w)
        for x, y, rx, ry in ((37, 35.4, 3.6, 4.4), (31.6, 33.6, 2.8, 1.5), (42.4, 33.6, 2.8, 1.5)):
            disc(c, x, y, rx, ry, dark)
        for x, y in ((35, 31), (37, 30), (39, 31)):
            disc(c, x, y, 1.7, 1.6, PAPER)
        c.rect(35, 34, 35, 35, PAPER), c.rect(38, 34, 38, 35, PAPER), c.set(35, 35, INK), c.set(38, 35, INK), c.rect(36, 38, 37, 38, pink)
    A._layer(cv, lamb)
    return A._frame(cv)


def _q_thrift():
    y3, o2, b = [(255, 236, 128), (252, 200, 64), (208, 136, 48)], [(252, 144, 64), (208, 92, 52)], (92, 156, 208)
    sk, h = [(228, 168, 124), (196, 128, 92), (152, 92, 72), (100, 56, 56)], (64, 44, 68)
    cv = A._page((232, 212, 176), (248, 232, 200))

    def tail(c):                                          # her hair has not caught up with her
        poly(c, [(33, 22), (40, 18), (46, 20), (42, 23), (46, 26), (41, 28), (44, 32), (36, 30)], h)
    A._layer(cv, tail)

    def body(c):
        A._shoulders(c, 38, [b, b, b], 18)
        c.rect(21, 34, 26, 40, sk[2])
        poly(c, [(12, 38), (19, 37), (24, 45), (24, 46), (10, 46)], o2[0]), poly(c, [(36, 38), (29, 37), (24, 45), (24, 46), (38, 46)], o2[1])
        poly(c, [(14, 38), (17, 37.6), (19, 46), (15, 46)], PAPER), poly(c, [(34, 38), (31, 37.6), (29, 46), (33, 46)], y3[0])
    A._layer(cv, body)

    def head(c):
        A._ears(c, 24, 25, 10.6, sk), A._face(c, 24, 25, 10.8, 12.4, sk, .82)
        for x in range(12, 36):
            for y in range(14, 19 + max(0, int(abs(x + .5 - 24) - 8) * 2)):
                c.set(x, y, h)
    A._layer(cv, head)

    def hat(c):
        _dome(c, 24, 14, 12.6, 11.4, y3, 14, 2.5)
        for y in range(2, 14):                            # the ridge over the middle
            c.rect(22, y, 25, y, y3[0]), c.set(26, y, y3[2]), c.set(21, y, y3[1])
        for x in range(8, 41):
            c.rect(x, 14, x, 16 if 10 < x < 38 else 15, y3[0] if x < 24 else y3[1] if x < 34 else y3[2])
        c.rect(11, 16, 37, 16, y3[2])
    A._layer(cv, hat)

    def pencil(c):
        for i in range(8):
            c.rect(6 + i, 19 + i // 2, 6 + i, 20 + i // 2, y3[1] if i > 1 else o2[0])
    A._layer(cv, pencil)
    A._brows(cv, 24, 20, 5.2, h, 5, 1)
    A._eyes(cv, 24, 23, 5.2, 3, 4, 0, True)
    for s in (-1, 1):                                     # she looks at what comes next
        x = int(24 + s * 5.2 - 1)
        cv.rect(x, 23, x, 25, PAPER), cv.set(x + 1, 23, INK)
    A._nose(cv, 24, 27, sk)
    cv.rect(21, 31, 27, 34, sk[3]), cv.rect(22, 31, 26, 31, PAPER), cv.rect(23, 34, 26, 34, o2[1]), cv.set(21, 34, sk[1]), cv.set(27, 34, sk[2])     # talking already
    A._layer(cv, lambda c: (c.rect(12, 30, 13, 32, b), c.set(12, 29, b), c.set(12, 31, PAPER)))                 # a drop

    def board(c):                                         # the list
        poly(c, [(31, 33), (44, 31), (46, 47), (33, 47)], o2[1]), poly(c, [(33, 35), (43, 33.6), (45, 47), (35, 47)], PAPER)
        c.rect(36, 31, 40, 34, y3[1])
        for i, y in enumerate((37, 40, 43)):
            c.rect(38, y - 1, 42, y - 1, h if i < 2 else sk[2]), c.set(35, y - 1, sk[3]), c.set(36, y, sk[3]), c.set(37, y - 2, sk[3])
    A._layer(cv, board)
    A._layer(cv, lambda c: [c.rect(29, 39 + i * 3, 33, 40 + i * 3, sk[1]) for i in range(2)])
    return A._frame(cv)


def _q_ivy():
    sk, h = [(240, 192, 144), (212, 152, 108), (168, 108, 80), (112, 68, 64)], [(148, 104, 100), (88, 60, 76)]
    g, y, red = [(148, 204, 108), (76, 144, 92)], (252, 204, 84), (232, 100, 92)
    cv = A._page((172, 172, 212), (208, 204, 232))

    def lock(c, x0, y0, x1, y1, r=2.0):                   # one lock, twisted
        hs.capsule(c, x0, y0, x1, y1, r, [h[1]] * 4, flat=h[1])
        n = int(math.hypot(x1 - x0, y1 - y0) / 2.6)
        for i in range(1, n + 1):
            t = i / float(n + 1)
            x, yy = x0 + (x1 - x0) * t, y0 + (y1 - y0) * t
            c.set(int(x - .6), int(yy), h[0]), c.set(int(x + .4), int(yy - .6), h[0])

    for x0, x1, y1 in ((22, 18, 4), (26, 31, 4), (20, 11, 6), (28, 37, 7), (24, 24.6, 4.4), (18, 8, 12), (30, 40, 14)):                      # tied up, falling to all sides
        A._layer(cv, lambda c: lock(c, x0, 13, x1, y1, 2.4))

    def body(c):
        A._shoulders(c, 38, [red, red, red], 15)
        c.rect(21, 34, 26, 39, sk[2]), poly(c, [(18, 38), (30, 38), (24, 42)], sk[1])
        for x in (15, 30):
            c.rect(x, 38, x + 3, 46, g[0] if x < 20 else g[1])
        c.rect(15, 43, 33, 46, g[0]), c.rect(28, 43, 33, 46, g[1]), c.rect(16, 42, 17, 43, y), c.rect(31, 42, 32, 43, y)
    A._layer(cv, body)

    def head(c):
        for s in (-1, 1):
            lock(c, 24 + s * 11, 20, 24 + s * 13, 34, 1.9)
        A._face(c, 24, 25, 10.6, 12, sk, .84)
        for x in range(12, 36):                           # drawn back from the brow
            for yy in range(12, 18 + int(max(0, abs(x + .5 - 24) - 6) * 1.1)):
                c.set(x, yy, h[1] if (x + (yy if x < 24 else -yy) // 3) % 4 else h[0])
        c.rect(13, 11, 34, 13, y), c.rect(14, 10, 33, 10, y), c.rect(28, 12, 34, 13, red)
    A._layer(cv, head)
    A._layer(cv, lambda c: (poly(c, [(33, 12), (36, 7), (41, 7), (41, 12), (37, 14)], g[0]), line(c, 34, 12, 39, 9, g[1])))                     # a leaf of ivy
    A._brows(cv, 24, 21, 5.4, h[1], 5, 1)
    A._eyes(cv, 24, 24, 5.4, 3, 4, 0, True)
    A._nose(cv, 24, 28, sk), A._cheeks(cv, 24, 30, 7.6, red)
    A._smile(cv, 24, 32, 4, sk[3], PAPER)
    cv.rect(21, 35, 26, 35, sk[2]), cv.rect(17, 27, 18, 27, sk[3]), cv.set(16, 28, sk[3])                       # some earth
    for x, yy in ((10, 31), (37, 31)):
        cv.rect(x, yy, x + 1, yy, y)                      # beads
    return A._frame(cv)


def _q_basil():
    sk, h, h1 = [(192, 132, 96), (156, 100, 76), (116, 72, 64), (72, 44, 56)], (56, 36, 52), (116, 84, 104)
    w, n, red = [(220, 224, 232), (164, 176, 204)], [(92, 120, 184), (56, 76, 136)], (228, 76, 76)
    cv = A._page((96, 88, 144), (244, 196, 112))

    def body(c):
        A._shoulders(c, 38, [PAPER, w[0], w[1]], 20)
        c.rect(14, 42, 34, 46, n[0]), c.rect(28, 42, 34, 46, n[1]), c.rect(14, 38, 16, 46, n[0]), c.rect(32, 38, 34, 46, n[1])
        poly(c, [(16, 36), (32, 36), (27, 42), (21, 42)], red)
    A._layer(cv, body)

    def head(c):
        A._ears(c, 24, 25, 11.6, sk), A._face(c, 24, 25.6, 12, 12, sk, .94)
        c.rect(12, 16, 13, 23, h), c.rect(34, 16, 35, 23, h)
    A._layer(cv, head)

    def cap(c):                                           # a folded cap, on one ear
        poly(c, [(10, 17), (12, 7), (24, 3), (36, 5), (38, 15)], lambda x, y: PAPER if x + y * .6 < 31 else w[0] if x < 34 else w[1])
        poly(c, [(9, 18), (10, 12), (38, 9), (39, 16)], lambda x, y: PAPER if x < 26 else w[0]), line(c, 11, 12, 37, 9, w[1])
    A._layer(cv, cap)
    A._brows(cv, 24, 20, 5.8, h, 6, 1, 2)
    for s in (-1, 1):
        x = int(24 + s * 5.8 - 2)
        cv.rect(x, 24, x + 3, 26, PAPER), cv.rect(x, 23, x + 3, 23, INK), cv.rect(x + 1, 24, x + 2, 27, INK), cv.set(x + 1, 24, PAPER), cv.rect(x, 27, x + 3, 27, INK), cv.set(x, 27, sk[1]), cv.set(x + 3, 27, sk[1])
    A._nose(cv, 24, 27, sk, True)
    for i, x0, row in ((0, 11, "..hh"), (1, 11, ".h..h"), (2, 11, "hh...."), (3, 11, "hh....hhhhhhh"), (4, 11, "hhh.hhHHHhhhh"), (5, 11, ".hhhhHHhhhhh"), (6, 11, "..hhhhhhh")):
        for k, ch in enumerate(row):
            if ch != ".":
                cv.set(x0 + k, 27 + i, h1 if ch == "H" else h), cv.set(47 - x0 - k, 27 + i, h if ch == "h" or k > 6 else h1)
    for i in range(8):                                    # the smile under it
        cv.rect(20 + i, 33, 20 + i, 34 + (0 if i in (0, 7) else 1), PAPER), cv.set(20 + i, 35 + (0 if i in (0, 7) else 1), sk[3])
    cv.rect(22, 32, 25, 32, h)
    return A._frame(cv)


def _q_rue():
    v, n, gold = [(172, 132, 204), (112, 80, 156)], [(80, 108, 180), (48, 64, 128)], (255, 216, 96)
    rim, lens = (136, 84, 84), (204, 224, 240)
    sk = [(255, 236, 220), (244, 208, 184), (220, 164, 144), rim]
    cv = A._page((44, 48, 96), (68, 76, 132))
    for x, y in ((6, 6), (12, 3), (36, 3), (41, 8), (5, 14), (43, 17), (8, 30), (42, 30)):
        cv.set(x, y, gold if (x + y) % 3 else PAPER)
    for x, y in ((40, 4), (8, 10)):
        cv.rect(x - 1, y, x + 1, y, gold), cv.rect(x, y - 1, x, y + 1, gold)

    def body(c):
        A._shoulders(c, 40, [v[0], v[0], v[1]], 17)
    A._layer(cv, body)

    def tufts(c):                                         # what is left of the hair, like two clouds
        for x, y, r in ((9.6, 21, 4), (8, 25, 4), (11, 28, 3.6), (38.4, 21, 4), (40, 25, 4), (37, 28, 3.6), (11, 17.6, 2.6), (37, 17.6, 2.6)):
            disc(c, x, y, r, r - .2, PAPER)
        for x, y in ((7, 26), (10, 23), (10, 29), (38, 23), (40, 27), (38, 30), (41, 24), (39, 20)):
            c.rect(x, y, x + 1, y, lens)
    A._layer(cv, tufts)

    def head(c):
        A._face(c, 24, 23, 11.6, 14.4, sk, .8)
        c.set(17, 14, sk[2]), c.rect(20, 14, 27, 14, sk[2]), c.rect(19, 11, 25, 11, sk[2])                       # the lines on the brow
    A._layer(cv, head)
    A._brows(cv, 24, 16, 6, PAPER, 6, 1), A._brows(cv, 24, 17, 6, lens, 4, 1)

    def glasses(c):                                       # as thick as the bottoms of bottles
        for s in (-1, 1):
            cx = 24 + s * 6.4
            disc(c, cx, 24, 6, 6, rim), disc(c, cx, 24, 4.8, 4.8, lens), disc(c, cx, 24, 3.6, 3.8, PAPER)
            disc(c, cx + .2, 22.8, 2.3, 2.5, INK)         # the eyes, very big, look up
            c.set(int(cx) - 1, 21, gold), c.rect(int(cx), 23, int(cx), 23, PAPER)
    A._layer(cv, glasses)
    A._nose(cv, 24, 29, sk, True)
    for i, y in enumerate((33, 34, 34, 34, 34, 33)):
        cv.set(21 + i, y, rim)
    cv.set(18, 32, sk[2]), cv.set(29, 32, sk[2])

    def scarf(c):
        for y in range(36, 43):
            for x in range(9, 40):
                if abs(x + .5 - 24) < 11.4 + (y - 36) * .5 and y > 36 + (abs(x - 24) < 7) * 1.4:
                    c.set(x, y, n[1] if y == 39 + (x > 28) or x > 34 else n[0])
        poly(c, [(28, 40), (37, 40), (39, 47), (29, 47)], n[1]), poly(c, [(28, 40), (31, 40), (32, 47), (29, 47)], n[0])
        for x, y in ((14, 38), (22, 41), (29, 38), (34, 43)):
            c.rect(x - 1, y, x + 1, y, gold), c.rect(x, y - 1, x, y + 1, gold)
    A._layer(cv, scarf)
    return A._frame(cv)


def _q_saffron():
    sk = [(255, 224, 188), (240, 188, 144), (208, 140, 108), (144, 84, 76)]
    w, g3 = [(212, 220, 236), (160, 172, 208)], [(255, 236, 136), (248, 192, 60), (196, 124, 48)]
    red, shine = (220, 56, 80), (112, 88, 156)
    cv = A._page((92, 72, 128), (132, 104, 160))

    def body(c):
        A._shoulders(c, 38, g3, 20)
        c.rect(21, 34, 26, 40, sk[2]), poly(c, [(19, 38), (29, 38), (24, 46)], sk[1])
        poly(c, [(8, 40), (13, 33), (18, 34), (24, 46), (16, 46)], g3[0]), poly(c, [(40, 40), (35, 33), (30, 34), (24, 46), (32, 46)], g3[1])
        line(c, 18, 35, 24, 45, g3[2]), line(c, 34, 35, 36, 40, g3[2])
        for x, y in ((12, 38), (16, 42), (8, 44), (34, 42), (39, 43)):
            c.set(x, y, PAPER)
    A._layer(cv, body)

    def back(c):
        hs.ellipse(c, 25, 19, 15, 14, [PAPER, PAPER, w[0], w[1]]), hs.ellipse(c, 37, 27, 4.6, 5.4, [PAPER, w[0], w[0], w[1]])
    A._layer(cv, back)

    def head(c):
        A._face(c, 24, 25, 10.6, 12.4, sk, .8)
    A._layer(cv, head)

    def wave(c):                                          # one great wave, about to break
        poly(c, [(11, 25), (9, 17), (11, 9), (18, 4), (28, 3), (37, 5), (42, 11), (42, 18), (38, 23), (36, 22), (38, 17), (34, 13), (27, 15), (19, 19), (14, 20)],
             lambda x, y: PAPER if x + y < 40 else w[0] if x + y < 54 else w[1])
        curve(c, [(12, 18), (19, 9), (34, 9)], w[0]), curve(c, [(13, 21), (22, 12), (36, 12)], w[0]), curve(c, [(18, 7), (28, 5), (38, 9)], w[0]), curve(c, [(34, 10), (40, 13), (39, 20)], w[1])
    A._layer(cv, wave)
    A._brows(cv, 24, 20, 5.6, w[1], 5, 1)

    def glasses(c):                                       # at night, of course
        for s in (-1, 1):
            poly(c, [(24 + s * 1, 22), (24 + s * 12, 21), (24 + s * 11, 27), (24 + s * 8, 29), (24 + s * 4, 29), (24 + s * 2, 27)], INK)
            x = int(24 + s * 6)
            c.rect(x - 3, 24, x + 2, 24, shine), line(c, x - 3, 27, x, 24, shine), c.rect(x - 2, 24, x - 1, 24, g3[1]), c.set(x - 3, 25, g3[1]), c.set(x + 2, 26, shine)
        c.rect(22, 22, 25, 23, g3[1]), c.set(12, 21, g3[1]), c.set(35, 21, g3[1])
    A._layer(cv, glasses, None)
    A._nose(cv, 24, 29, sk)
    cv.rect(21, 33, 27, 33, red), cv.rect(22, 34, 26, 34, red), cv.rect(22, 32, 23, 32, red), cv.rect(25, 32, 26, 32, red), cv.set(28, 32, red), cv.set(29, 31, sk[3]), cv.set(20, 33, sk[3])
    cv.rect(22, 35, 25, 35, sk[2]), cv.set(23, 34, PAPER)
    A._layer(cv, lambda c: (disc(c, 13.4, 31.6, 1.8, 2, g3[1]), c.set(12, 31, PAPER)))                          # an ear-ring like a lamp
    return A._frame(cv)


def portrait2(name):
    return globals()["_q_" + name]()


# ---- the turning points of the story: 176x96, 15 colours each ------------------------------------------------------------------------------
SCENES = ["wood", "stream", "heath", "town", "end"]
SW, SH = 176, 96


def _bands(cv, stops, y1=SH, soft=3):
    """A sky: stops (y, colour) from the top; the seams a few dithered lines."""
    for y in range(y1):
        for x in range(cv.w):
            c = stops[0][1]
            for y0, k in stops:
                if y >= y0 + soft or y > y0 - soft and hs.dither_ok(x, y, int((y - y0 + soft) * 16 / (2.0 * soft))):
                    c = k
            cv.set(x, y, c)


def _recolour(cv, table, inside):
    """Light or shade: where inside(x, y) holds, each colour becomes what the table says."""
    for y in range(cv.h):
        for x in range(cv.w):
            c = cv.p[y][x]
            if c in table and inside(x, y):
                cv.p[y][x] = table[c]


def _onto(cv, draw, ink):
    c = Canvas(cv.w, cv.h)
    draw(c)
    if ink:
        c.outline(ink)
    cv.paste(c, 0, 0)


def _fit(sp, pal, tint=(1, 1, 1), keep=None):
    """A sprite in the colours of a scene: each colour the nearest one of pal, after the tint."""
    memo = dict(keep or {})
    out = Canvas(sp.w, sp.h)
    for y in range(sp.h):
        for x in range(sp.w):
            c = sp.p[y][x]
            if c is None:
                continue
            if c not in memo:
                t = [v * k for v, k in zip(c, tint)]
                memo[c] = min(pal, key=lambda q: 3 * (q[0] - t[0]) ** 2 + 4 * (q[1] - t[1]) ** 2 + 2 * (q[2] - t[2]) ** 2)
            out.p[y][x] = memo[c]
    return out


def _fern(cv, x, y, h, lean, c, c2):
    """A frond: a bent stem, leaflets shorter and shorter."""
    for i in range(h):
        t = i / float(h)
        px, py = x + lean * t * t, y - i * (1 - .28 * t)
        w = int((1 - t) * h * .30) + 1
        for k in range(w + 1):
            if i % 3 != 2:
                cv.set(int(px - k), int(py + k * .5), c if k < w else c2), cv.set(int(px + k), int(py + k * .5), c2)
        cv.set(int(px), int(py), c)


def _s_wood():
    ink, g = (30, 30, 46), [(212, 228, 144), (140, 184, 100), (84, 136, 88), (48, 96, 80), (30, 62, 64)]
    t = [(224, 208, 180), (172, 148, 132), (120, 96, 100), (76, 62, 78)]
    skin, hair, red, ring = (252, 212, 176), (176, 112, 76), (228, 76, 64), (120, 232, 88)
    rnd = random.Random(5)
    cv = Canvas(SW, SH)
    _bands(cv, [(0, g[2]), (46, g[1])], SH, 16)
    for x, w in ((6, 5), (24, 4), (43, 6), (134, 5), (149, 4), (166, 6)):                                         # far trunks, pale
        cv.rect(x, 0, x + w, 78, g[2]), cv.rect(x + w - 1, 0, x + w, 78, g[3])
    for x, w in ((14, 9), (150 + 5, 10)):
        cv.rect(x, 0, x + w, 82, g[3]), cv.rect(x + w - 3, 0, x + w, 82, g[4]), cv.rect(x, 0, x, 82, g[2])
    A.foliage(cv, [(8, 2, 22, 12), (34, -2, 20, 12), (56, 0, 16, 9), (112, -3, 20, 10), (138, 1, 20, 11), (166, 2, 20, 14)], [g[1], g[2], g[3], g[4]], amp=.5)
    A.foliage(cv, [(2, 78, 14, 9), (30, 80, 16, 7), (140, 80, 16, 8), (170, 78, 16, 10)], [g[1], g[2], g[3], g[4]], amp=.5)
    up = {g[4]: g[3], g[3]: g[2], g[2]: g[1], g[1]: g[0]}
    _recolour(cv, up, lambda x, y: any(a < x - (86 - y) * -.0 - y * .55 < b for a, b in ((14, 26), (34, 40), (92, 104))) and y < 84)              # shafts of sun
    for y in range(80, SH):                               # the ground: old leaves
        for x in range(SW):
            q = 80 + 1.6 * math.sin(x * .09)
            if y >= q:
                cv.set(x, y, g[1] if y < q + 1 else g[2] if y < q + 5 else g[3])
    for _ in range(70):
        x, y = rnd.randrange(SW), rnd.randrange(84, SH)
        cv.rect(x, y, x + 1, y, rnd.choice([hair, t[2], g[2], g[4]]))

    def tree(c):                                          # dead for thirty years, and never so much alive
        L = [(66, -1), (64, 14), (61, 34), (60, 60), (57, 76), (47, 86), (56, 87), (64, 84), (70, 88), (80, 85), (90, 88), (106, 87), (98, 78), (95, 62), (95, 40), (98, 18), (104, 6), (99, 3), (93, 12), (91, 6), (88, 14), (82, 2), (77, 11), (74, 3)]

        def bark(x, y):
            f = (x - 60) / 36.0 + .05 * math.sin(y * .35 + x)
            r = (x * 3 + int(2.4 * math.sin(y * .13 + x * .6))) % 11
            k = 0 if f < .2 else 1 if f < .56 else 2 if f < .86 else 3
            return t[min(3, k + (1 if r < 2 else 0))]
        poly(c, L, bark)
        poly(c, [(62, 26), (50, 18), (42, 19), (41, 16), (51, 14), (63, 19)], t[1]), poly(c, [(42, 17), (37, 10), (39, 9), (46, 16)], t[1]), line(c, 44, 19, 62, 26, t[3])        # a broken bough
        line(c, 43, 16, 60, 18, t[0])
    _onto(cv, tree, ink)
    disc(cv, 80, 30, 5, 7, ink), disc(cv, 81, 31, 4, 6, t[3]), disc(cv, 81.4, 32, 3, 5, ink), curve(cv, [(75, 27), (79, 21), (84, 24)], t[0])                                 # the woodpecker's hole
    for x, y in ((68, 38), (72, 42), (69, 46), (88, 44), (86, 66), (72, 70), (76, 66), (70, 64), (89, 18), (74, 17)):                        # beetles' holes
        cv.set(x, y, ink), cv.set(x + 1, y + 1, t[0])
    for x, y, w in ((60, 66, 7), (59, 71, 9), (61, 76, 7)):                                                      # a stair of brackets
        _onto(cv, lambda c: (disc(c, x - 1, y + .5, w * .62, 2.6, hair), c.rect(x - w, y + 1, x + w, y + 4, None), c.rect(x - w + 4, y + 1, x + 2, y + 1, t[0]), c.rect(x - 3, y - 2, x - 1, y - 2, skin)), ink)

    def band(c):                                          # the green ring
        for x in range(60, 97):
            y = 52 + int(2.2 * math.sin((x - 60) / 36.0 * math.pi))
            c.rect(x, y, x, y + 5, ring if x < 86 else g[1]), c.set(x, y, g[0] if x < 78 else ring)
    _onto(cv, band, ink)

    def linden(c):
        for x0, x1 in ((121, 124), (113, 111)):           # legs, boots
            hs.capsule(c, x0, 68, x1, 82, 3.6, [g[3], g[3], g[3], g[4]]), c.rect(x1 - 4, 82, x1 + 3, 86, t[3]), c.rect(x1 - 7, 84, x1 - 4, 86, t[3]), c.rect(x1 - 4, 82, x1 + 3, 82, t[2])
        poly(c, [(108, 45), (113, 43), (121, 43), (126, 49), (128, 73), (107, 73), (109, 60)], lambda x, y: g[1] if x < 112 else g[2] if x < 121 else g[3])
        c.rect(108, 60, 126, 62, t[3]), c.rect(110, 60, 111, 62, g[0])
        c.rect(112, 40, 118, 45, skin), poly(c, [(108, 45), (113, 42), (119, 43), (113, 48)], PAPER)
        disc(c, 118, 33, 7.6, 8.4, hair), disc(c, 112.6, 34, 7, 8, skin), c.rect(105, 34, 106, 36, skin), c.set(104, 35, skin)
        poly(c, [(112, 25), (122, 25), (124, 40), (119, 41), (117, 33), (112, 29)], hair)
        poly(c, [(108, 25), (110, 16), (120, 15), (123, 25)], lambda x, y: g[1] if x < 114 else g[2] if x < 120 else g[3])
        c.rect(108, 23, 123, 24, red), poly(c, [(102, 25), (127, 24), (129, 27), (101, 28)], lambda x, y: g[1] if y < 26 and x < 118 else g[3])
        poly(c, [(119, 23), (123, 11), (126, 10), (125, 15), (122, 23)], PAPER)
    _onto(cv, linden, ink)
    cv.rect(108, 33, 108, 35, ink), cv.set(107, 31, hair), cv.rect(108, 31, 110, 31, hair), cv.rect(107, 39, 110, 39, hair), cv.set(111, 38, hair), cv.rect(112, 36, 113, 36, red)

    def braid(c):
        for i in range(6):
            hs.ellipse(c, 124.6 + (1 if i % 2 else 0), 40 + i * 4, 2.8, 2.4, [hair] * 4)
        c.rect(123, 62, 127, 63, red), c.rect(124, 64, 126, 66, hair)
    _onto(cv, braid, ink)
    for i in range(5):
        cv.set(124, 42 + i * 4, t[3]), cv.set(125, 42 + i * 4, t[3])

    def arms(c):
        hs.capsule(c, 116, 49, 107, 58, 3.2, [g[1], g[1], g[2], g[3]]), hs.capsule(c, 107, 58, 101, 55, 2.6, [g[1], g[1], g[2], g[2]])
        disc(c, 98.6, 54, 2.6, 2.4, skin)
    _onto(cv, arms, ink)
    _onto(cv, lambda c: (poly(c, [(96, 54), (91, 48), (89, 52), (91, 56)], ring), poly(c, [(96, 57), (99, 66), (96, 68), (93, 60)], ring), poly(c, [(94, 57), (90, 66), (87, 65), (91, 57)], g[1]),
                          c.rect(93, 53, 96, 57, g[0])), ink)                                                    # the knot
    # the red paint is no longer needed
    _onto(cv, lambda c: (c.rect(139, 78, 150, 88, t[1]), c.rect(139, 78, 141, 88, t[0]), c.rect(148, 78, 150, 88, t[2]), c.rect(138, 76, 151, 78, t[0]), c.rect(140, 81, 149, 84, red)), ink)
    curve(cv, [(139, 77), (145, 68), (150, 77)], ink)
    for x, h, l in ((4, 26, 8), (12, 22, -6), (22, 18, 7), (34, 15, -5), (168, 28, -8), (158, 20, 6), (174, 22, -4)):
        _fern(cv, x, 95, h, l, g[2] if h > 18 else g[1], g[4])
    return cv


def _s_stream():
    ink, skin = (38, 38, 62), (244, 196, 152)
    sky, g = (200, 232, 240), [(184, 216, 132), (124, 180, 104), (72, 128, 92), (44, 84, 80)]
    w, s, wood = [(255, 255, 246), (172, 224, 236), (100, 180, 216), (56, 120, 176)], [(212, 204, 196), (156, 152, 164), (100, 98, 124)], (156, 104, 76)
    pal = [ink, skin, sky, wood] + g + w + s
    rnd = random.Random(8)
    cv = Canvas(SW, SH)
    cv.rect(0, 0, SW, SH, sky)
    for x, y, r in ((60, 9, 7), (69, 7, 9), (79, 10, 7), (150, 6, 6), (158, 5, 8), (167, 8, 6)):
        disc(cv, x, y, r, r * .55, w[0])
    A.foliage(cv, [(48 + i * 13, 34 - (i * 7) % 5, 12, 10) for i in range(11)], [g[0], g[1], g[1], g[2]], amp=.4)
    for x0, r in ((119, 13), (161, 15)):                  # willows on the far bank
        cv.rect(x0 - 1, 28, x0 + 1, 41, wood)
        for i in range(-r, r + 1):
            q = 1 - (i / (r + .6)) ** 2
            top, low = 29 - 17 * math.sqrt(q), 33 + (i * 7) % 5 + 3 * math.cos(i * 1.1) - 3 * q
            for y in range(int(top), int(low)):
                v = (i + int(1.4 * math.sin(y * .3))) % 4
                cv.set(x0 + i, y, g[0] if v == 0 and i < 0 and y < 25 else g[1] if v < 2 and i < r * .4 else g[3] if v == 3 or i > r * .75 else g[2])
    cv.rect(0, 40, SW, SH, g[1])
    for y in range(40, SH):
        for x in range(SW):
            cv.set(x, y, g[0] if y < 43 else g[1])
    for y in range(40, 51):                               # the mill pond, still
        for x in range(0, 78):
            cv.set(x, y, w[2] if y > 41 else w[1])
    for x, y, n in ((44, 43, 9), (58, 46, 12), (40, 48, 8), (62, 42, 6)):
        cv.rect(x, y, x + n, y, w[1])

    def mill(c):
        c.rect(-1, 16, 32, 41, s[0]), c.rect(24, 16, 32, 41, s[1])
        for x, y in ((2, 22), (12, 20), (20, 26), (6, 32), (16, 36), (27, 21), (28, 33), (3, 38)):
            c.rect(x, y, x + 4, y, s[1] if x < 24 else s[2])
        poly(c, [(-1, 17), (-1, 1), (24, 1), (37, 17)], lambda x, y: s[2] if (x + (y // 3) * 2) % 6 == 0 or y % 4 == 0 else wood)
        c.rect(6, 23, 12, 31, ink), c.rect(7, 24, 11, 30, w[1]), c.rect(9, 24, 9, 30, ink)
    _onto(cv, mill, ink)

    def wheel(c):
        for y in range(20, 54):
            for x in range(16, 52):
                d = math.hypot(x + .5 - 33, y + .5 - 37)
                a = math.atan2(y + .5 - 37, x + .5 - 33) * 8 / (2 * math.pi)
                if 11.4 < d < 14 or d < 3 or (d < 12 and abs(a - round(a)) * d < 1.2) or (14 <= d < 16.4 and abs(a * 2 - round(a * 2)) * d < 2.6):
                    c.set(x, y, wood)
    _onto(cv, wheel, ink)
    for x in range(12, 54):
        for y in range(47, 55):
            cv.set(x, y, g[2] if y == 51 else g[1] if y > 51 else w[2] if (x + y) % 7 else w[1])
    for x in range(0, 74):
        cv.set(x, 51, g[2])

    def left(y):                                          # the ramp: where the water runs, line by line
        return 74 + (y - 44) * .10 + ((y - 44) / 52.0) ** 2 * -34

    def right(y):
        return 98 + (y - 44) * .9 + ((y - 44) / 52.0) ** 2 * 34
    for y in range(44, SH):
        a, b = left(y), right(y)
        for x in range(int(a), min(SW, int(b))):
            u = (x - a) / (b - a)
            step = (y - 44 + 3 * math.sin(u * 9 + y * .05)) % 12
            k = int((u * 34 + 2 * math.sin(y * .22)) % 5)
            c = w[0] if step < 1.6 + (k < 2) or (step < 6 and k == 0) else w[1] if step < 4 or k == 1 else w[2] if step < 9.6 else w[3]
            cv.set(x, y, c)
    stones = []
    for y in range(50, SH + 4, 9):                        # the stones: at both sides, and in it
        a, b = left(y), right(y)
        r = 3 + (y - 44) * .075
        stones += [(a - r * .4, y, r * 1.5, r), (b + r * .4, y + 2, r * 1.6, r * 1.05)]
        n = 2 if y < 70 else 3
        for i in range(n):
            u = (i + .5 + (.28 if (y // 9) % 2 else -.2)) / n
            stones.append((a + (b - a) * u, y + rnd.uniform(-2, 2), r * 1.15, r * .72))

    def stone(c, q):
        hs.ellipse(c, q[0], q[1], q[2], q[3], [w[0], s[0], s[1], s[2]])
        for x in range(int(q[0] - q[2]), int(q[0] + q[2]) + 1, 1):                                              # moss, on some
            if int(q[0]) % 3 == 0 and c.get(x, int(q[1] - q[3] * .6)):
                c.set(x, int(q[1] - q[3] * .6), g[1])
    for q in sorted(stones, key=lambda q: q[1]):
        _onto(cv, lambda c: stone(c, q), ink)
        for x in range(int(q[0] - q[2]), int(q[0] + q[2]) + 1):                                                 # foam at its foot
            if left(q[1]) + 3 < x < right(q[1]) - 3 and (x + int(q[1])) % 4:
                cv.set(x, int(q[1] + q[3]) + 1, w[0])

    def weir(c):                                          # its gate is up, and stays up
        for x in (68, 99):
            c.rect(x, 24, x + 4, 56, wood), c.rect(x, 24, x + 1, 56, skin), c.rect(x - 1, 22, x + 5, 23, wood)
        c.rect(66, 27, 106, 30, wood), c.rect(66, 27, 106, 27, skin)
        for x in range(74, 98, 5):
            c.rect(x, 33, x + 3, 41, wood), c.rect(x, 33, x, 41, skin)
        c.rect(73, 36, 98, 37, s[2]), c.rect(85, 19, 87, 33, s[1])
    _onto(cv, weir, ink)
    for x in range(73, 99):                               # the first of the water, smooth over the sill
        for y in range(43, 49):
            cv.set(x, y, w[0] if y == 43 or (x * 7 + y) % 11 == 0 else w[1] if y < 46 else w[2])
    for x in (68, 99):
        cv.rect(x - 1, 49, x + 5, 56, s[1]), cv.rect(x - 1, 49, x + 5, 49, s[0]), cv.rect(x + 5, 49, x + 5, 56, s[2])
    # the miller and the boy
    q = PAL_PEOPLE2["stream"]
    cv.paste(_fit(person2("rye", 4), pal), 34, 55), cv.paste(_fit(person2("cress", 6), pal, keep={q["R"]: w[3], q["Y"]: wood, q["D"]: skin}), 17, 60)
    for _ in range(60):
        x, y = rnd.randrange(SW), rnd.randrange(54, SH)
        if cv.get(x, y) == g[1]:
            cv.set(x, y, g[0]), cv.set(x + 1, y - 1, g[0] if cv.get(x + 1, y - 1) == g[1] else cv.get(x + 1, y - 1)), cv.set(x, y + 1, g[2] if cv.get(x, y + 1) == g[1] else cv.get(x, y + 1))
    for x, y in ((8, 88), (14, 92), (5, 94), (160, 62), (168, 58), (172, 66), (154, 56)):                        # meadowsweet
        line(cv, x, y, x, y - 7, g[3]), cv.rect(x - 1, y - 9, x + 1, y - 8, w[0]), cv.set(x, y - 10, w[0]), cv.set(x + 2, y - 7, w[0])

    def mayfly(c):                                        # it has one evening, and it takes it
        for i, (x, y) in enumerate(((168, 41), (171, 34), (164, 47))):
            curve(c, [(146, 34), (157, 33), (x, y)], ink)
        for i in range(9):
            t = i / 8.0
            disc(c, 128 + 19 * t, 29 + 5.4 * t * t, 2.6 - 1.2 * t, 2.4 - 1.1 * t, skin if i % 2 else wood)
        hs.ellipse(c, 125, 28, 4.4, 3.4, [skin, skin, wood, wood]), disc(c, 120, 28, 2.2, 2.2, wood), c.set(119, 27, ink), c.set(119, 28, ink)
    _onto(cv, mayfly, ink)
    line(cv, 120, 31, 115, 31, ink), line(cv, 115, 31, 110, 25, ink), line(cv, 122, 32, 118, 36, ink), line(cv, 118, 36, 112, 37, ink), line(cv, 127, 32, 126, 38, ink)

    def wings(c):
        poly(c, [(125, 26), (121, 14), (125, 3), (134, 1), (140, 6), (137, 16), (129, 26)], w[0])
        poly(c, [(129, 27), (134, 19), (141, 17), (144, 21), (139, 26), (132, 29)], w[1])
    _onto(cv, wings, ink)
    for x0, y0, x1, y1 in ((126, 24, 125, 6), (127, 24, 130, 4), (128, 24, 135, 5), (128, 24, 138, 9), (131, 27, 141, 20)):
        line(cv, x0, y0, x1, y1, w[2])
    for x, y in ((127, 9), (131, 12), (126, 15), (134, 9), (130, 18)):
        cv.rect(x, y, x + 1, y, wood)
    return cv


def _s_heath():
    ink = (48, 34, 64)
    k = [(255, 250, 228), (255, 230, 160), (255, 190, 120), (244, 140, 116), (196, 104, 132), (124, 80, 136)]
    s = [(252, 214, 148), (228, 166, 108), (180, 112, 92), (116, 72, 92)]
    h, green, hat = [(216, 112, 168), (144, 66, 128)], (72, 82, 84), (255, 208, 56)
    rnd = random.Random(3)
    cv = Canvas(SW, SH)
    _bands(cv, [(0, k[5]), (7, k[4]), (17, k[3]), (28, k[2]), (38, k[1])], 60, 3)
    disc(cv, 34, 36, 12, 12, k[1]), disc(cv, 34, 36, 9, 9, k[0])                                                 # the last of the sun
    for x0, x1, y in ((52, 92, 13), (62, 80, 15), (118, 160, 22), (130, 150, 24), (0, 20, 20), (4, 34, 26), (150, 175, 10)):                  # long clouds
        cv.rect(x0, y, x1, y, k[3] if y < 18 else k[1]), cv.rect(x0 + 4, y + 1, x1 - 5, y + 1, k[2])

    def rim(x):
        return 45 + 2.4 * math.sin(x * .05 + 1) + (4 if 20 < x < 52 else 0) * math.sin((x - 20) / 32.0 * math.pi)
    for x0, hh, lean in ((84, 24, 2), (98, 18, -2), (152, 25, -2), (168, 19, 2), (5, 17, 1)):                    # pines on the edge
        y0 = int(rim(x0)) + 1
        curve(cv, [(x0, y0), (x0 + lean, y0 - hh * .5), (x0 - lean * .5, y0 - hh)], ink, 2)
        for dx, dy, rx in ((-1, 0, 5.4), (3, 3.4, 5), (-5, 6, 4.4), (5.4, 8.6, 4)):
            if dy < hh * .45:
                hs.ellipse(cv, x0 + dx, y0 - hh + dy, rx, 2.3, [ink] * 4)
                cv.rect(int(x0 + dx - rx * .6), int(y0 - hh + dy - 2), int(x0 + dx), int(y0 - hh + dy - 2), k[5])
                line(cv, x0 + dx, y0 - hh + dy + 1, x0 + 1, y0 - hh + dy + 5, ink)
    for x in range(SW):                                   # the pit's wall, layer upon layer
        y0, y1 = int(rim(x)), int(70 + 3 * math.sin(x * .07) - 3 * math.cos(x * .021))
        for y in range(y0, y1):
            f = math.sin(x * .13 + 1.2 * math.sin(x * .05)) + .25 * math.sin(y * .6 + x)                         # ribs which the rain has cut
            lay = (y - y0 + int(1.6 * math.sin(x * .06))) % 9
            c = s[0] if f > .82 and x < 128 else s[2] if f < -.72 else s[1]
            if lay == 0 and (x // 5) % 4:
                c = s[2] if c != s[2] else s[3]
            if y - y0 < 5:
                c = s[2]
            cv.set(x, y, c)
        cv.rect(x, y0 - 1, x, y0 + 1, h[1]), cv.set(x, y0 - 2, h[0] if (x * 7) % 5 < 3 else h[1]), cv.set(x, y0 + 2, s[3])
        if (x * 11) % 7 < 2:
            cv.set(x, y0 - 3, h[0])
        for y in range(y1, SH):                           # its floor
            cv.set(x, y, s[2] if y == y1 else s[0] if (y - y1 > 2 and (x + y * 3) % 23) else s[1])
    for x, y in ((62, 52), (69, 54), (75, 51), (82, 54), (90, 52), (97, 55), (104, 52), (111, 54), (66, 58), (73, 60), (80, 58), (88, 60), (95, 58), (102, 60), (118, 57), (125, 54)):
        disc(cv, x + .5, y + .5, 2, 1.6, ink), cv.rect(x - 1, y + 2, x + 1, y + 2, s[0])                         # the swallows' doors
    for x, y, rx in ((20, 74, 13), (142, 73, 16)):        # sand that has run down
        for yy in range(y - 9, y + 3):
            for xx in range(x - rx - 3, x + rx + 4):
                q = (yy - (y - 9)) / 11.0
                if abs(xx - x) < rx * q:
                    cv.set(xx, yy, s[0] if xx - x < rx * q * .2 else s[1])

    birds = [["...........aa", ".........aaa", ".......aaaa", ".....aaaaa", ".aaaaaaaa.....a", "aaccaaaaaaaaaa", "..cwwwwaaaaa", "....aaaaa..aaaa", ".....aaaa.....a", "......aaaa", "........aaa", "..........aa"],
             ["......aa", "....aaa", "..aaa...a", "aaaaaaaa", ".caaa..aa", "...aaa", ".....aa"],
             ["aa...aa", "..aaa..", "...a..."], ["a...a", ".aaa.", "..a.."]]

    def swallow(x, y, size, right=False):
        rows = birds[size]
        wd = max(len(q) for q in rows)
        rows = [q.ljust(wd, ".") for q in rows]
        stamp(cv, x, y, [q[::-1] for q in rows] if right else rows, dict(a=ink, c=s[2], w=k[0]))
    for q in ((108, 7, 0, False), (60, 15, 0, True), (134, 31, 1, True), (30, 9, 1, False), (90, 5, 1, True), (143, 12, 2), (12, 24, 2), (52, 7, 3), (84, 22, 3), (128, 5, 3), (112, 32, 2), (160, 6, 3)):
        swallow(*q)

    def fence(c):                                         # nobody drives in here again
        for y0 in (74, 81):
            for x in range(SW):
                c.rect(x, y0, x, y0 + 2, s[2] if (x * 3 + y0) % 41 > 33 else s[1]), c.set(x, y0, s[0])
        for x in range(8, SW, 32):
            y = 0
            c.rect(x, 68 + y, x + 5, 95, s[2]), c.rect(x, 68 + y, x + 1, 95, s[1]), c.rect(x + 5, 69 + y, x + 5, 95, s[3]), c.rect(x, 68 + y, x + 5, 68 + y, s[0])
    _onto(cv, fence, ink)

    def helmet(c):                                        # hers: she has hung it up
        _dome(c, 75, 67, 7, 6.4, [k[0], hat, k[2]], 67, 2.4), c.rect(66, 67, 84, 68, hat), c.rect(79, 67, 84, 68, k[2]), c.rect(74, 61, 75, 66, k[1])
    _onto(cv, helmet, ink)

    def board(c):                                         # who lives here now
        c.rect(110, 70, 129, 84, k[1]), c.rect(110, 83, 129, 84, k[2])
    _onto(cv, board, ink)
    swallow(115, 74, 1)
    A.foliage(cv, [(6, 96, 18, 8), (30, 98, 16, 8), (52, 99, 14, 7), (92, 99, 18, 6), (120, 99, 14, 7), (148, 97, 18, 8), (172, 95, 16, 10)], [h[0], h[1], green, ink], amp=.6)
    for _ in range(40):
        x, y = rnd.randrange(SW), rnd.randrange(84, SH)
        if cv.get(x, y) in (h[1], green):
            cv.set(x, y, h[0]), cv.set(x, y - 1, k[3] if x % 3 == 0 else h[0])
    return cv


def _s_town():
    ink = (22, 20, 46)
    n = [(28, 32, 78), (42, 48, 104), (70, 70, 136), (118, 92, 144)]
    r = [(56, 50, 92), (38, 34, 70)]
    warm = [(255, 246, 196), (255, 204, 100), (224, 136, 92), (152, 84, 100)]
    star, star2, wall, dim = (255, 252, 240), (152, 176, 232), (92, 80, 128), (204, 176, 200)
    rnd = random.Random(12)
    cv = Canvas(SW, SH)

    def glow(x, y):                                       # the town's own light in the sky: gone on the right
        return max(0, 1.15 - x / 92.0) * (y + 8) / 60.0
    for y in range(SH):
        for x in range(SW):
            v = glow(x, y) * 3.4 + y / 70.0
            i = int(v)
            if hs.dither_ok(x, y, int((v - i) * 16) if (v - i) > .6 else 0):
                i += 1
            cv.set(x, y, n[min(3, i)])
    for i in range(420):                                  # the stars, and the long pale road of them
        x = rnd.randrange(58, SW)
        y = rnd.randrange(0, 58)
        on = abs((x - 96) * .62 - (52 - y) * .95) < 9 + rnd.random() * 5
        if rnd.random() > (x - 50) / 90.0 or not on and rnd.random() < .72:
            continue
        cv.set(x, y, star if rnd.random() < .34 else star2)
    for x, y in ((104, 12), (127, 30), (148, 8), (164, 24), (86, 20), (138, 17), (118, 5)):
        cv.set(x, y, star), [cv.set(x + a, y + b, star2) for a, b in ((-1, 0), (1, 0), (0, -1), (0, 1))]
    lit = []

    def house(x0, x1, y0, kind, tone, win):
        def d(c):
            c.rect(x0, y0, x1, 86, wall if tone else r[0])
            m = (x0 + x1) / 2.0
            if kind == "gable":
                hh = (x1 - x0) * .62
                poly(c, [(x0 - 2, y0 + 1), (m + .5, y0 - hh), (x1 + 3, y0 + 1)], lambda x, y: r[1] if x > m or (y % 3 == 0 and (x + y) % 4) else r[0])
            elif kind == "hip":
                poly(c, [(x0 - 2, y0 + 1), (x0 + 5, y0 - 10), (x1 - 4, y0 - 10), (x1 + 3, y0 + 1)], lambda x, y: r[1] if y % 3 == 0 and (x + y) % 5 or x > x1 - 5 else r[0])
            elif kind == "step":
                for i in range(4):
                    c.rect(x0 + i * 3, y0 - 3 - i * 4, x1 - i * 3, y0, wall if tone else r[0])
            elif kind == "flat":
                c.rect(x0 - 1, y0 - 2, x1 + 1, y0, r[1])
            elif kind == "tower":
                poly(c, [(x0 - 1, y0 + 1), (m + .5, y0 - 26), (x1 + 2, y0 + 1)], lambda x, y: r[1] if x > m else r[0])
        _onto(cv, d, ink)
        for wx, wy, on in win:
            cv.rect(wx - 1, wy - 1, wx + 4, wy + 6, ink), cv.rect(wx, wy, wx + 3, wy + 5, warm[1] if on else n[1])
            if on:
                cv.rect(wx, wy, wx + 1, wy + 2, warm[0])
            else:
                cv.set(wx, wy, star2)
            cv.rect(wx, wy + 3, wx + 3, wy + 3, ink) if on else None
    house(60, 72, 34, "tower", 0, [(64, 40, 0)])
    house(-4, 20, 46, "gable", 1, [(2, 50, 1), (12, 50, 1), (2, 63, 1), (12, 63, 0)])
    house(22, 42, 52, "step", 1, [(26, 56, 1), (34, 56, 0), (30, 44, 1)])
    house(44, 68, 56, "hip", 1, [(48, 60, 0), (59, 60, 1)])
    house(70, 90, 50, "gable", 1, [(74, 56, 0), (82, 56, 0)])
    house(92, 116, 58, "hip", 0, [(96, 63, 0), (107, 63, 0)])
    house(118, 148, 50, "flat", 0, [(122, 56, 0), (131, 56, 0), (140, 56, 0)])
    house(150, 180, 54, "gable", 0, [(155, 60, 0), (167, 60, 0)])
    for x, y in ((12, 28), (50, 42), (108, 44), (160, 36)):
        _onto(cv, lambda c: (c.rect(x, y, x + 3, y + 8, r[0]), c.rect(x - 1, y - 1, x + 4, y, r[1])), ink)
    disc(cv, 66.5, 30, 2.6, 2.6, dim), line(cv, 66, 30, 66, 28, ink), line(cv, 66, 30, 67, 30, ink)              # the clock: late
    for y in range(84, SH):                               # wet cobbles
        for x in range(SW):
            o = (x + (4 if (y - 84) // 3 % 2 else 0)) % 8
            cv.set(x, y, ink if (y - 84) % 3 == 0 or o == 0 else r[0] if (x // 8 * 5 + y // 3 * 3) % 4 else r[1])
    # the lamps: two still burn, the third is going out
    pos = [(16, 2), (45, 2), (74, 1), (103, 0), (132, 0), (161, 0)]
    up = {n[0]: n[2], n[1]: n[2], n[2]: n[3], n[3]: warm[3], r[0]: warm[3], r[1]: wall, wall: warm[2]}
    up1 = {n[0]: n[1], n[1]: n[2], n[2]: n[3], r[0]: wall, r[1]: r[0], wall: warm[3]}
    for x, on in pos:
        if on == 2:
            _recolour(cv, up1, lambda a, b: 9.5 <= math.hypot(a - x - .5, (b - 64) * .9) < 15)
            _recolour(cv, up, lambda a, b: math.hypot(a - x - .5, (b - 64) * .9) < 9.5 or abs(a - x) < 13 - abs(b - 89) * 1.6 and b > 84)
            for a, b in ((-5, 88), (3, 91), (-3, 94), (6, 86), (0, 88)):
                cv.rect(x + a, b, x + a + 3, b, warm[1])
        elif on == 1:
            _recolour(cv, up1, lambda a, b: math.hypot(a - x - .5, (b - 64) * .9) < 8)

        def lamp(c):
            c.rect(x, 69, x, 88, dim if on == 2 else star2 if on == 0 else dim), c.rect(x - 1, 86, x + 1, 89, r[0]), c.rect(x - 1, 74, x + 1, 74, r[0])
            poly(c, [(x - 2, 60), (x + 3.4, 60), (x + 2.6, 69), (x - 1.2, 69)], (warm[0], warm[3], n[1])[2 - on]), c.rect(x - 3, 59, x + 3, 59, r[0]), c.rect(x - 1, 57, x + 1, 58, r[0])
            if on == 2:
                c.rect(x - 1, 66, x + 1, 68, warm[1])
            elif on == 1:
                c.rect(x, 64, x, 66, warm[1])
            else:
                c.set(x - 1, 61, star2), c.set(x - 1, 62, star2)
        _onto(cv, lamp, ink)
    pal = [ink, star, star2, dim, wall] + n[2:] + r + warm
    cv.paste(_fit(person2("saffron", 2), pal, (.8, .76, .86)), 84, 72)                                            # she did it herself

    def telescope(c):
        line(c, 131, 41, 142, 33, dim, 2), line(c, 131, 42, 142, 34, star2, 2), line(c, 135, 41, 132, 47, wall), line(c, 136, 41, 139, 47, wall), c.rect(142, 32, 143, 34, star)
    _onto(cv, telescope, ink)
    rue = _fit(person2("rue", 4), pal, (.8, .8, .95))
    cv.paste(crop_rows(rue, 0, 23), 115, 24)

    def moth(x, y, c1, c2):                               # the first of them
        stamp(cv, x, y, ["a...a", "aabaa", ".aba.", "..b.."], dict(a=c1, b=c2))
    moth(56, 74, star, dim), moth(92, 60, dim, wall), moth(112, 52, star, dim), moth(26, 74, warm[0], warm[2])
    return cv


def crop_rows(cv, y0, y1):
    return A.crop(cv, 0, y0, cv.w, y1 - y0 + 1)


def _s_end():
    ink = (24, 20, 44)
    n = [(28, 32, 80), (46, 54, 116), (84, 80, 148)]
    star, warm, grey, skin = (255, 252, 236), (255, 224, 148), (156, 168, 208), (212, 152, 124)
    yel, red, green, vio, ora, br, blue = (224, 180, 76), (184, 64, 80), (76, 132, 100), (128, 88, 164), (212, 120, 68), (100, 62, 74), (68, 108, 176)
    pal = [ink, star, warm, grey, skin, yel, red, green, vio, ora, br, blue, n[1], n[2]]
    rnd = random.Random(21)
    cv = Canvas(SW, SH)
    _bands(cv, [(0, n[0]), (30, n[1]), (56, n[2])], 66, 5)
    for y in range(0, 60):                                # the long pale road across it
        for x in range(SW):
            d = abs(y - 46 + x * .34 + 5 * math.sin(x * .045)) / (9 + 3 * math.sin(x * .09))
            if d < 1 and hs.dither_ok(x, y, int(10 * (1 - d))):
                cv.set(x, y, n[1] if cv.get(x, y) == n[0] else n[2])
    for i in range(1500):                                 # a sky full of them
        x, y = rnd.randrange(SW), rnd.randrange(0, 58)
        on = abs(y - 46 + x * .34 + 5 * math.sin(x * .045)) < 6 + rnd.random() * 5
        if rnd.random() < (.5 if on else .24) * (1 - y / 80.0):
            cv.set(x, y, star if rnd.random() < .3 else grey if rnd.random() < .7 else n[2])
    for x, y in ((14, 8), (42, 20), (63, 6), (110, 7), (132, 19), (150, 6), (165, 26), (28, 32)):
        cv.set(x, y, star), [cv.set(x + a, y + b, grey) for a, b in ((-1, 0), (1, 0), (0, -1), (0, 1))]
    line(cv, 118, 4, 130, 10, grey), line(cv, 126, 8, 131, 10, star), cv.set(132, 11, star)                      # one falls
    for pts in ([(-1, 66), (-1, 38), (8, 28), (19, 40), (19, 66)], [(19, 66), (19, 46), (23, 40), (38, 40), (42, 46), (42, 66)],
                [(134, 66), (134, 45), (138, 39), (152, 39), (156, 45), (156, 66)], [(156, 66), (156, 38), (167, 26), (178, 38), (178, 66)]):   # the houses round the square, dark
        _onto(cv, lambda c: poly(c, pts, lambda x, y: n[0] if y > 46 or (x + y) % 5 else n[1]), ink)
    for x, y in ((4, 48), (11, 48), (27, 50), (146, 50), (162, 47), (170, 47)):
        cv.rect(x, y, x + 3, y + 4, ink), cv.set(x, y, grey), cv.set(x + 1, y, n[2])
    for y in range(62, SH):
        for x in range(SW):
            o = (x + (4 if (y - 62) // 3 % 2 else 0)) % 8
            cv.set(x, y, n[0] if (y - 62) % 3 == 0 or o == 0 else n[1])
    lit = {n[0]: n[1], n[1]: n[2], n[2]: vio, ink: n[0]}
    _recolour(cv, lit, lambda x, y: math.hypot((x - 87.5) * .82, y - 38) < 34)                                   # what the cloth gives back
    _recolour(cv, {n[1]: n[2], n[2]: vio, vio: vio}, lambda x, y: math.hypot((x - 87.5) * .82, y - 38) < 27)

    def cloth(c):
        c.rect(56, 14, 57, 76, br), c.rect(118, 14, 119, 76, br), c.rect(56, 14, 56, 76, ora), c.rect(118, 14, 118, 76, ora)
        for x in range(60, 116):
            top = 17 + int(2.4 * math.sin((x - 60) / 55.0 * math.pi))
            low = 70 + (1 if (x // 6) % 2 else 0)
            for y in range(top, low):
                d = math.hypot((x - 87.5) * .9, y - 38)
                f = (x + int(1.5 * math.sin(y * .12))) % 11
                c.set(x, y, star if d < 23 and f != 5 or d < 15 else warm if d < 30 else grey if f == 5 else warm)
        line(c, 57, 15, 61, 17, grey), line(c, 118, 15, 114, 17, grey)
    _onto(cv, cloth, ink)

    def bug(x, y, kind):                                  # who has come
        P = dict(a=br, b=ora, c=ink, d=red, e=green, f=vio, g=grey, y=yel, w=star, n=n[2])
        art = dict(big=["aa.....aa", "abaa.aaba", "aabbcbbaa", ".aaacaaa.", "..ddcdd..", ".dcdcdcd.", "..dd.dd.."], gre=["e...e", "eeeee", ".ece.", "..e.."], pal=["g.g", "ggg", ".n."],
                   gol=["y...y", "ybcby", ".yby.", "..b.."], vio=["f...f", "ffcff", ".faf."], dot=["aca"], br=["a...a", "abcba", ".aba.", "..a.."], lac=["e.g", ".e.", "g.e"])[kind]
        stamp(cv, x, y, art, P)
    for q in ((83, 27, "big"), (68, 24, "gre"), (102, 26, "gol"), (74, 38, "br"), (98, 40, "vio"), (64, 47, "gol"), (107, 47, "br"), (92, 21, "pal"), (77, 21, "dot"), (109, 34, "gre"),
              (66, 34, "dot"), (90, 45, "dot"), (96, 33, "dot"), (70, 54, "vio"), (103, 55, "gre"), (79, 46, "lac"), (50, 30, "gol"), (123, 36, "pal"), (46, 18, "pal"), (127, 26, "br")):
        bug(*q)

    keep = {}
    tint = (.86, .80, .96)

    def back(name, frame=2):
        return _fit(A.sprite(name, frame) if name in A.PEOPLE else person2(name, frame), pal, tint, keep)
    far = [("linden", 5), ("rye", 19), ("rusk", 33), ("bryony", 46), ("sedge", 116), ("broom", 130), ("basil", 144), ("thrift", 158)]
    mid = [("moss", -1), ("burdock", 13), ("clover", 28), ("heather", 42), ("ivy", 118), ("reed", 132), ("teasel", 146), ("saffron", 160)]

    for row, y in ((far, 49), (mid, 58)):
        for name, x in row:
            cv.paste(back(name), x, y)
    for name, x, y in (("cress", 28, 68), ("sorrel", 58, 67), ("fern", 102, 67), ("dot", 46, 69), ("rue", 142, 69)):
        cv.paste(back(name), x, y)
    girl = _fit(A.sprite("tansy", 2), pal, (1, 1, 1), keep={A.HERO["Y"]: warm, A.HERO["y"]: warm, A.HERO["W"]: star, A.HERO["D"]: yel, A.HERO["R"]: red, A.HERO["C"]: br, A.HERO["c"]: ink, A.HERO["u"]: ora})
    for x in range(72, 104):                              # her shadow falls towards us
        for y in range(88, SH):
            if abs(x - 87.5) < 6 + (y - 88) * .5 and cv.get(x, y) in (n[1], n[2], vio):
                cv.set(x, y, n[0])
    cv.paste(girl, 80, 66)
    return cv


def scene(name):
    return globals()["_s_" + name]()


# ---- small pictures, 16x16, in the props' colours (PP of art_world.py) -------------------------------------------------------------------------
def _icon(txt):
    return A._art(16, 16, txt)


def w_sun():
    """A round face of light, eight rays."""
    return _icon("""

.......OO
..O....OO....O
...O........O
......YYYY
.....YWYYYY
....YWWYYYYO
.OO.YWYYYYYO.OO
.OO.YYYYYYYO.OO
....YYYYYYOO
.....YYYYOO
......OOOO
...O........O
..O....OO....O
.......OO

""")


def w_wind():
    """Two breaths of air, curled at their ends."""
    return _icon("""

........WWWW
.......WWssWW
.......ss..WWs
...........WWs
.WWWWWWWWWWWs
.sssssssssss

.WWWWWWWWWWW
.ssssssssssWW
...........WWs
......WW..WWWs
......sWWWWWs
.......sssss


""")


def w_rain():
    """A cloud and what falls out of it."""
    return _icon("""

.....WWWW
....WWWWWW.WW
..WWWWWWWWWWWW
.WWWWWWWWWWWWss
.WWWWWWWWWWWsss
.sWWWWWWWsssss
..ssssssssss


...B...B...B
..WB..WB..WB
..Bb..Bb..Bb
..bb..bb..bb


""")


def w_moon():
    """A thin moon and two stars."""
    return _icon("""

.....cccc
...cccc.....W
..cccc.....WYW
.cccc.......W
.cccY
.cccY
.cccY.....W
.cccYY
.ccccYY.....Y
..cccccYYYYYY
...cccccccYY
....cccccc
......ccc

""")


def w_pin():
    """Here."""
    return _icon("""

.....RRRRr
....RPRRRRr
...RPRRRRRRr
...RRRWWWRRr
...RRWWWWWRr
...RRWWWWWRr
...RRRWWWRRr
....RRRRRRr
....RRRRRrr
.....RRRRr
.....RRRr
......RRr
......Rr
.......r
""")


def w_way():
    """A finger-post: this way."""
    return _icon("""

......kk
.cccccccccc
.cWWWWWWWWcc
.cWWWWWWgWWcc
.cWgggggggWWcc
.cWgggggggWWcc
.cWWWWWWgWWcc
.cccccccccOO
.OOOOOOOOOO
......kk
......kk
......kk
...GgGkkGg
..gggggggggg
""")


def w_star():
    cv = Canvas(16, 16)
    P = A.PP
    pts = []
    for i in range(10):
        a, r = -math.pi / 2 + i * math.pi / 5, 7.4 if i % 2 == 0 else 3.6
        pts.append((8 + r * math.cos(a), 8.6 + r * math.sin(a)))
    poly(cv, pts, P["Y"])
    for y in range(16):                                   # symmetrical, whatever the rounding did
        for x in range(8):
            if cv.p[y][x] is None:
                cv.p[y][x] = cv.p[y][15 - x]
            cv.p[y][15 - x] = cv.p[y][x]
    for y in range(16):
        for x in range(16):
            if cv.p[y][x] and (x + y > 19 or x > 9 and y > 6 and x + y > 17):
                cv.p[y][x] = P["O"]
    for x, y in ((7, 4), (7, 5), (6, 6), (6, 7), (5, 7)):
        cv.set(x, y, P["W"])
    cv.outline(P["o"])
    return cv


def w_ribbon():
    """A rosette, two tails."""
    return _icon("""

.....RRRRRr
....RPRrRRrr
...RPccccccrr
...RcWWcccccr
...rcWYYYYccr
...RccYYYYccr
...RccYYYYccr
...rcccccccrr
....RrccccRrr
.....RRrRrrr
...RRo.oo.orr
...RRRo..orrr
..RRRo....orrr
.RR.R......r.rr

""")


def w_bubbles0():
    """Three bubbles that rise in the water: rings of light, no dark outline."""
    return A._art(16, 16, """

.........WWs
........W...s
........W.W.s
........s...B
.........ssB
...WWs
..W...s
.W.WW..s
.W.W...s
.W.....s....WW
.s.....B...W..s
..s...B....s..B
...ssB......sB


""", False)


def w_bubbles1():
    """The same a moment later: higher, and swayed."""
    return A._art(16, 16, """
..........WWs
.........W...s
.........W.W.s
.........s...B
..WWs.....ssB
.W...s
W.WW..s
W.W...s
W.....s....WW
s.....B...W..s
.s...B....s..B
..ssB......sB




""", False)


def w_glow():
    """A lamp that burns, seen over the night: a white heart, a warm rim."""
    cv = A.Canvas(16, 16)
    for y in range(16):
        for x in range(16):
            d = (x - 7.5) ** 2 + (y - 7.5) ** 2
            c = "W" if d < 7 else "Y" if d < 19 else "O" if d < 34 and (x + y) % 2 else "Y" if d < 58 and x % 4 == 1 and y % 4 == (1 if x % 8 == 1 else 3) else None
            if c:
                cv.set(x, y, A.PP[c])
    return cv


def w_halfheart():
    """The left half red, the right half grey: 8x8, top left."""
    a, b, cv = A.heart(0), A.heart(1), A.Canvas(16, 16)
    for y in range(8):
        for x in range(8):
            c = (a if x < 4 else b).get(x, y)
            if c is not None:
                cv.set(x, y, c)
    return cv


WEATHER = collections.OrderedDict([("sun", w_sun), ("wind", w_wind), ("rain", w_rain), ("moon", w_moon),
                                   ("pin", w_pin), ("way", w_way), ("star", w_star), ("ribbon", w_ribbon),
                                   ("bubbles0", w_bubbles0), ("bubbles1", w_bubbles1), ("glow", w_glow), ("halfheart", w_halfheart)])


# ---- writing, counting, looking -------------------------------------------------------------------------------------------------------------
def everybody():
    return [n for ids in PEOPLE2.values() for n in ids]


def sheets():
    out = collections.OrderedDict()
    for hab, ids in PEOPLE2.items():
        out["people_" + hab] = A._shelves([(n, person2(n, f)) for n in ids for f in range(7)], 112)
    if PEOPLE2:
        out["portraits2"] = A._shelves([(n, portrait2(n)) for n in everybody()], 192)
    for n in SCENES:
        out["scene_" + n] = scene(n)
    out["weather"] = A._shelves([(n, f()) for n, f in WEATHER.items()], 128)
    return out


def write_all(out):
    """Every sheet, as <out>/world/<name>.png."""
    d = os.path.join(out, "world")
    os.makedirs(d, exist_ok=True)
    for n, cv in sheets().items():
        cv.image().save(os.path.join(d, n + ".png"), optimize=True)


def check(verbose=True):
    ok, res = True, []

    def rep(name, cvs, size):
        n = len(A._colours(cvs))
        good = n <= 15 and all((c.w, c.h) == size for c in cvs)
        res.append("%-22s %3d colours%s" % (name, n, "" if good else "   WRONG"))
        return good
    for hab, ids in PEOPLE2.items():
        cvs = [person2(n, f) for n in ids for f in range(7)]
        ok &= rep("people " + hab, cvs, (16, 24))
        for n in ids:                                     # the feet on row 22, the outline inside the picture
            for f in range(7):
                rows = [y for y, r in enumerate(person2(n, f).p) if any(c is not None and c != PAL_PEOPLE2[hab]["o"] for c in r)]
                edge = any(r[x] is not None and r[x] != PAL_PEOPLE2[hab]["o"] for r in person2(n, f).p for x in (0, 15))
                if rows[-1] != 22 or rows[0] < 1 or edge:
                    ok = False
                    res.append("  %s %d: rows %d to %d, edge %s   WRONG" % (n, f, rows[0], rows[-1], edge))
    for n in everybody():
        ok &= rep("portrait " + n, [portrait2(n)], (48, 48))
    for n in SCENES:
        cv = scene(n)
        ok &= rep("scene " + n, [cv], (SW, SH)) and all(c is not None for r in cv.p for c in r)
    cvs = [f() for f in WEATHER.values()]
    ok &= rep("weather", cvs, (16, 16)) and A._colours(cvs) <= set(A.PP.values())
    if verbose:
        print("\n".join(res))
    return ok


def _rgba(cv, k):
    im = Image.new("RGBA", (cv.w, cv.h))
    im.putdata([(tuple(c) + (255,)) if c else (0, 0, 0, 0) for r in cv.p for c in r])
    return im.resize((cv.w * k, cv.h * k), 0)


def preview(path, only=None):
    """The new people beside old ones: the sprites 4 times enlarged on the meadow's green, the portraits 5 times, all sprites at 2x."""
    ids = [n for h, l in PEOPLE2.items() for n in l if only in (None, h, n)]
    old = [A.sprite(n, 0) for n in A.PEOPLE]
    cols = max(1, min(4, len(ids)))
    W = max(1000, cols * 250 + 10)
    H = 60 + 104 * len(ids) + 250 * ((len(ids) + cols - 1) // cols)
    im = Image.new("RGB", (W, H), A.GR["g2"])
    for i, cv in enumerate(old + [person2(n, 0) for n in ids]):
        p = _rgba(cv, 2)
        im.paste(p, (6 + i * 36, 6), p)
    for j, n in enumerate(ids):
        for f in range(7):
            p = _rgba(person2(n, f), 4)
            im.paste(p, (10 + f * 78, 62 + j * 104), p)
        for i, m in enumerate((A.PEOPLE * 3)[j * 3:j * 3 + 3]):
            p = _rgba(A.sprite(m, 0), 4)
            im.paste(p, (640 + i * 78, 62 + j * 104), p)
    for i, n in enumerate(ids):
        p = _rgba(portrait2(n), 5)
        im.paste(p, (5 + (i % cols) * 250, 62 + 104 * len(ids) + (i // cols) * 250), p)
    im.save(path)


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--out", default=os.path.join(A.GAME, "art"))
    ap.add_argument("--preview", metavar="FILE")
    ap.add_argument("--only", metavar="HABITAT")
    ap.add_argument("--check", action="store_true")
    a = ap.parse_args(argv)
    if a.check:
        return 0 if check() else 1
    if a.preview:
        preview(a.preview, a.only)
        return 0
    write_all(a.out)
    return 0


if __name__ == "__main__":
    sys.exit(main())
