/*
 * Trace Route's rules: the level text both ways (and what is not a level), every reason a move is refused (the edge,
 * keepouts of every layer or of one, another net's copper, the X of two diagonals, the thick nets' clearance, SMD pads
 * on their layer only, vias), strokes laid as far as they go, rip-up (to the nearest pad, via, junction), undo and its
 * history's end, the nets joined over the layers (vias, through-hole pads), the cost and the stars, the airwires; every
 * level parses, reads back the same, and its stored solution plays to a solve at exactly its par and par vias.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "games/pcbroute.h"

static int fails;
#define CHECK(c)                                                                                                    \
    do {                                                                                                            \
        if (!(c)) {                                                                                                 \
            printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c);                                                     \
            fails++;                                                                                                \
        }                                                                                                           \
    } while (0)

static pcb_game g;

static int load(const char *text)
{
    if (!pcb_parse(&g.b, text)) return 0;
    pcb_begin(&g);
    return 1;
}

/* "e5": the cell */
static int C(const char *name) { return name[0] - 'a' + (atoi(name + 1) - 1) * g.b.w; }

static int chk(int net, int layer, const char *cell, int way) { return pcb_check(&g, net, layer, C(cell), way); }

static void text_both_ways(void)
{
    static pcb_board b, b2;
    static char t[PCB_TEXT], t2[PCB_TEXT];
    const char *lv = "L2 Tbc P420 V2 NTwo_layers|a..#..B|.1....2|c.....b|A.....c|S6,0|Udip,1,1,2,2,0,U1|Ures,3,3,3,1,1,R2";
    CHECK(pcb_parse(&b, lv));
    CHECK(b.w == 7 && b.h == 4 && b.layers == 2 && b.nnets == 3 && b.npads == 6 && b.nparts == 2);
    CHECK(b.par == 420 && b.par_vias == 2 && !strcmp(b.name, "Two layers"));
    CHECK(b.width[0] == PCB_THIN && b.width[1] == PCB_THICK && b.width[2] == PCB_THICK);
    CHECK(b.keep[3] == 3 && b.keep[1 + 7] == 1 && b.keep[6 + 7] == 2);
    int p = pcb_pad_at(&b, 6);
    CHECK(p >= 0 && b.pad[p].net == 1 && b.pad[p].kind == PCB_PAD_BOTTOM);
    CHECK(pcb_pad_on(&b, p, 1) && !pcb_pad_on(&b, p, 0));
    p = pcb_pad_at(&b, 0 + 3 * 7);
    CHECK(p >= 0 && b.pad[p].kind == PCB_PAD_TOP && pcb_pad_on(&b, p, 0) && !pcb_pad_on(&b, p, 1));
    p = pcb_pad_at(&b, 0);
    CHECK(p >= 0 && b.pad[p].kind == PCB_PAD_TH && pcb_pad_on(&b, p, 0) && pcb_pad_on(&b, p, 1));
    CHECK(pcb_pad_at(&b, 1) < 0);
    CHECK(b.part[0].kind == PCB_PART_DIP && b.part[0].x == 1 && b.part[0].w == 2 && !strcmp(b.part[0].ref, "U1"));
    CHECK(b.part[1].kind == PCB_PART_RES && b.part[1].rot == 1 && !strcmp(b.part[1].ref, "R2"));
    pcb_text(&b, t);
    CHECK(!strcmp(t, "L2 Tbc P420 V2 NTwo_layers|a..#..B|.1....2|c.....b|A.....c|S6,0|Udip,1,1,2,2,0,U1|"
                     "Ures,3,3,3,1,1,R2"));
    CHECK(pcb_parse(&b2, t) && !memcmp(&b, &b2, sizeof b));
    pcb_text(&b2, t2);
    CHECK(!strcmp(t, t2));
    /* the S line's net letter checks; a part by number; a '|' at the end; newlines before lines */
    CHECK(pcb_parse(&b, "L2|aB|Ba|SB1,0;0,1|U5,0,0,1,1,0,C1|"));
    CHECK(b.pad[1].kind == PCB_PAD_BOTTOM && b.pad[2].kind == PCB_PAD_BOTTOM && b.part[0].kind == PCB_PART_CAP);
    CHECK(pcb_parse(&b, "L1 P20|\n  a.a|\n  ...") && b.w == 3 && b.h == 2);
    /* not levels */
    CHECK(!pcb_parse(&b, NULL));
    CHECK(!pcb_parse(&b, ""));
    CHECK(!pcb_parse(&b, "L0|a.a"));
    CHECK(!pcb_parse(&b, "L5|a.a"));
    CHECK(!pcb_parse(&b, "L1|a.b"));                    /* a net of one pad */
    CHECK(!pcb_parse(&b, "L1|a.a|.."));                 /* rows not as long */
    CHECK(!pcb_parse(&b, "L1|a.a|.z."));                /* not a cell */
    CHECK(!pcb_parse(&b, "L1|a2a"));                    /* a keepout on a layer it has not */
    CHECK(!pcb_parse(&b, "L1|a.c|c.a"));                /* net b has no pad */
    CHECK(!pcb_parse(&b, "L1|aaaaaaa"));                /* a net of 7 pads */
    CHECK(!pcb_parse(&b, "L2|aA|Aa|SB1,0"));            /* the S line's net is not that pad's */
    CHECK(!pcb_parse(&b, "L2|aA|Aa|S0,0"));             /* a through-hole pad to the bottom */
    CHECK(!pcb_parse(&b, "L1|a.a|Ufoo,0,0,1,1,0,X"));   /* no such part */
    CHECK(!pcb_parse(&b, "L1|a.a|Udip,2,0,2,1,0,X"));   /* off the board */
    CHECK(!pcb_parse(&b, "L1 Q3|a.a"));                 /* no such word */
    CHECK(!pcb_parse(&b, "L1 Pten|a.a"));
    CHECK(!pcb_parse(&b, "L1|a........................a")); /* 25 wide */
}

/* one layer: the edge, keepouts, another net's copper, not the net's, the X of two diagonals; strokes */
static void refusals(void)
{
    CHECK(load("L1|a...b|.....|..#..|b...a"));
    CHECK(chk(0, 0, "a1", PCB_W) == PCB_EDGE);
    CHECK(chk(0, 0, "a1", PCB_N) == PCB_EDGE);
    CHECK(chk(0, 0, "c1", PCB_E) == PCB_NOTNET);       /* not net a's copper */
    CHECK(chk(1, 0, "a1", PCB_E) == PCB_NOTNET);       /* net b from a's pad */
    CHECK(chk(5, 0, "a1", PCB_E) == PCB_NOTNET);       /* no such net */
    CHECK(chk(0, 1, "a1", PCB_E) == PCB_NOTNET);       /* no such layer */
    CHECK(chk(0, 0, "a1", PCB_SE) == PCB_OK);
    CHECK(pcb_script(&g, "0:a:a1-b2"));
    CHECK(g.length == 14 && g.cost == 14 && g.moves == 1);
    CHECK(chk(0, 0, "b2", PCB_SE) == PCB_KEEPOUT);
    CHECK(pcb_script(&g, "0:a:a1-a2-a3"));
    CHECK(chk(0, 0, "a3", PCB_S) == PCB_TAKEN);        /* b's pad */
    CHECK(chk(0, 0, "a2", PCB_E) == PCB_OK);           /* b2: its own copper, joined */
    CHECK(chk(0, 0, "a1", PCB_SE) == PCB_OK);          /* a piece already there */
    /* the X: b's diagonal b1-a2 would cross a's a1-b2 */
    CHECK(load("L1|a...b|.....|..#..|b...a"));
    CHECK(pcb_script(&g, "0:a:a1-b2 0:b:e1-d1-c1-b1"));   /* thin beside thin: fine */
    CHECK(chk(1, 0, "b1", PCB_SW) == PCB_CROSS);
    CHECK(chk(1, 0, "c1", PCB_SW) == PCB_TAKEN);       /* b2 is a's */
    CHECK(!pcb_script(&g, "0:b:b1-a2"));
    CHECK(!pcb_script(&g, "0:b:c1-a2"));               /* not a next cell */
    CHECK(!pcb_script(&g, "0:b:c2-c3"));               /* c2 not b's */
    /* a's own diagonals may cross: one net */
    CHECK(load("L1|a...b|.....|..#..|b...a"));
    CHECK(pcb_script(&g, "0:a:a1-b2-b1-a2"));
    /* a stroke laid as far as it goes */
    CHECK(load("L1|a...b|.....|..#..|b...a"));
    int16_t s[4] = {(int16_t)C("a1"), (int16_t)C("b2"), (int16_t)C("c3"), (int16_t)C("d4")};
    int why = -1;
    CHECK(pcb_check_stroke(&g, 0, 0, s, 4, &why) == 1 && why == PCB_KEEPOUT);
    CHECK(g.length == 0 && g.nh == 0);
    CHECK(pcb_route(&g, 0, 0, s, 4) == 1 && g.length == 14 && g.nh == 1);
    CHECK(pcb_route(&g, 0, 0, s, 2) == 0 && g.nh == 1);   /* only along its own: no move */
    CHECK(pcb_check_stroke(&g, 0, 0, s, 2, &why) == 1 && why == PCB_OK);
    s[1] = (int16_t)C("c1");
    CHECK(pcb_check_stroke(&g, 0, 0, s, 2, &why) == 0 && why == PCB_EDGE);
    CHECK(pcb_check_stroke(&g, 1, 0, s, 2, &why) == 0 && why == PCB_NOTNET);
    /* solved: a beside the keepout (a diagonal at its corner: fine), b straight down; 68 for a par of 60: 2 stars */
    CHECK(load("L1 P60|a...b|.....|..#..|a...b"));
    CHECK(pcb_script(&g, "0:a:a1-b2-b3-a4"));
    CHECK(!pcb_solved(&g) && pcb_joined(&g, 0) && !pcb_joined(&g, 1));
    CHECK(pcb_script(&g, "0:b:e1-e2-e3-e4"));
    CHECK(pcb_solved(&g) && g.length == 14 * 2 + 10 * 4 && g.vias == 0);
    CHECK(pcb_stars(&g) == 2);
}

/* thick nets: no other net's copper beside theirs (pads, traces), diagonals checked at their ends */
static void clearance(void)
{
    CHECK(load("L1 Ta|a.....a|.......|b.....b"));
    CHECK(pcb_script(&g, "0:a:a1-b1-c1-d1-e1-f1-g1"));
    CHECK(chk(1, 0, "a3", PCB_N) == PCB_CLEARANCE);    /* a2 beside a's pad a1 */
    CHECK(chk(1, 0, "a3", PCB_NE) == PCB_CLEARANCE);   /* b2 beside a's b1 */
    CHECK(chk(1, 0, "a3", PCB_E) == PCB_OK);
    CHECK(pcb_script(&g, "0:b:a3-b3-c3-d3-e3-f3-g3"));
    CHECK(pcb_solved(&g) && g.cost == 120 && pcb_stars(&g) == 3);
    /* thin beside thick, the other way round: the thick net is refused */
    CHECK(load("L1 Ta|a.....a|.......|b.....b"));
    CHECK(pcb_script(&g, "0:b:a3-b3-c3-d3-e3-f3-g3"));
    CHECK(chk(0, 0, "a1", PCB_SE) == PCB_CLEARANCE);   /* b2 over b's b3 */
    CHECK(chk(0, 0, "a1", PCB_S) == PCB_CLEARANCE);
    CHECK(chk(0, 0, "a1", PCB_E) == PCB_OK);
    /* two thin nets side by side: fine */
    CHECK(load("L1|a.....a|b.....b"));
    CHECK(pcb_script(&g, "0:a:a1-b1-c1-d1-e1-f1-g1 0:b:a2-b2-c2-d2-e2-f2-g2"));
    CHECK(pcb_solved(&g));
    /* a thick diagonal between two thin cells' corner: the clearance at its ends only */
    CHECK(load("L1 Ta|a...|...a|b..b"));
    CHECK(chk(0, 0, "a1", PCB_SE) == PCB_OK);
    CHECK(pcb_script(&g, "0:a:a1-b2-c2-d2"));
    CHECK(!pcb_script(&g, "0:b:a3-b3"));               /* b3 under a's b2 */
    CHECK(load("L1 Tb|a...|...a|b..b"));
    CHECK(pcb_script(&g, "0:a:a1-b2-c2-d2"));
    CHECK(chk(1, 0, "a3", PCB_E) == PCB_CLEARANCE);    /* thick b beside thin a */
    /* two thick nets: the same */
    CHECK(load("L1 Tab|a...|...a|b..b"));
    CHECK(pcb_script(&g, "0:a:a1-b1-c1-d1-d2"));
    CHECK(chk(1, 0, "d3", PCB_W) == PCB_OK && chk(1, 0, "a3", PCB_E) == PCB_OK);
    CHECK(chk(1, 0, "a3", PCB_N) == PCB_CLEARANCE);    /* a2 under a's pad a1 */
    CHECK(chk(1, 0, "a3", PCB_NE) == PCB_CLEARANCE);   /* b2 under a's b1 */
}

/* two layers: through-hole pads join them, vias, SMD pads on their layer only */
static void layers(void)
{
    /* a crossing: a on the top, b underneath; the through-hole pads join the layers */
    CHECK(load("L2 P80 V0|..b..|.....|a...a|.....|..b.."));
    CHECK(pcb_script(&g, "0:a:a3-b3-c3-d3-e3"));
    CHECK(chk(1, 0, "c2", PCB_S) == PCB_NOTNET);
    CHECK(!pcb_script(&g, "0:b:c1-c2-c3"));
    CHECK(pcb_script(&g, "1:b:c1-c2-c3-c4-c5"));
    CHECK(pcb_solved(&g) && g.cost == 80 && g.vias == 0 && pcb_stars(&g) == 3);
    /* vias */
    CHECK(load("L2 P120 V2|..b..|.....|a...a|.....|..b.."));
    CHECK(pcb_script(&g, "0:a:a3-b3-c3-d3-e3 0:b:c1-c2"));
    CHECK(pcb_check_via(&g, 1, C("c2")) == PCB_OK);
    CHECK(pcb_check_via(&g, 1, C("c1")) == PCB_NOVIA);  /* its own pad */
    CHECK(pcb_check_via(&g, 0, C("c1")) == PCB_NOTNET);
    CHECK(pcb_check_via(&g, 0, C("c2")) == PCB_NOTNET); /* a has no copper there */
    CHECK(pcb_check_via(&g, 7, C("c2")) == PCB_NOTNET);
    CHECK(pcb_script(&g, "v0:c2"));
    CHECK(g.vias == 1 && g.cost == 40 + 10 + PCB_VIA_COST && g.c.cu[1][C("c2")] == 2 && g.c.via[C("c2")] == 2);
    CHECK(pcb_check_via(&g, 1, C("c2")) == PCB_NOVIA);  /* a via already */
    CHECK(pcb_script(&g, "1:b:c2-c3-c4"));
    CHECK(pcb_check_via(&g, 1, C("c3")) == PCB_TAKEN);  /* a's trace on the top */
    CHECK(pcb_check_via(&g, 0, C("c3")) == PCB_TAKEN);  /* b's on the bottom */
    CHECK(pcb_script(&g, "v1:c4 0:b:c4-c5"));
    CHECK(pcb_solved(&g) && g.vias == 2 && g.length == 80 && g.cost == 160 && pcb_stars(&g) == 1);
    CHECK(pcb_check_via(&g, 1, C("c3")) == PCB_TAKEN);
    /* a via on a pad of another net; a one-layer board */
    CHECK(pcb_check_via(&g, 1, C("a3")) == PCB_NOTNET);
    CHECK(load("L1|a.a"));
    CHECK(pcb_check_via(&g, 0, C("a1")) == PCB_NOVIA);
    CHECK(pcb_script(&g, "0:a:a1-b1") && pcb_check_via(&g, 0, C("b1")) == PCB_NOVIA && !pcb_script(&g, "v0:b1"));
    /* a keepout of one layer: the top's at b2 */
    CHECK(load("L2|..b..|.1...|a...a|.....|..b.."));
    CHECK(chk(1, 0, "c1", PCB_SW) == PCB_KEEPOUT);
    CHECK(chk(1, 1, "c1", PCB_SW) == PCB_OK);
    CHECK(pcb_script(&g, "1:b:c1-b2"));
    CHECK(pcb_check_via(&g, 1, C("b2")) == PCB_KEEPOUT);
    /* a via's clearance on the other layer */
    CHECK(load("L2 Ta|..b..|.....|a...a|.....|..b.."));
    CHECK(pcb_script(&g, "0:a:a3-b3-c3-d3-e3 1:b:c1-c2"));
    CHECK(pcb_check_via(&g, 1, C("c2")) == PCB_CLEARANCE);
    CHECK(load("L2 Tb|..b..|.....|a...a|.....|..b.."));
    CHECK(pcb_script(&g, "0:a:a3-b3-c3-d3-e3 1:b:c1-c2"));
    CHECK(pcb_check_via(&g, 1, C("c2")) == PCB_CLEARANCE);
    /* SMD pads: the top's (A) and the bottom's (S line) */
    CHECK(load("L2|A...a|....."));
    CHECK(chk(0, 1, "a1", PCB_E) == PCB_NOTNET);
    CHECK(pcb_check_via(&g, 0, C("a1")) == PCB_NOVIA);
    CHECK(pcb_script(&g, "1:a:e1-d1-c1-b1-a1"));      /* under the pad: not joined to it */
    CHECK(!pcb_solved(&g) && g.c.cu[1][C("a1")] == 1);
    CHECK(pcb_script(&g, "u 0:a:a1-b1-c1-d1-e1") && pcb_solved(&g));
    CHECK(load("L2|A...a|.....|S0,0"));
    CHECK(chk(0, 0, "a1", PCB_E) == PCB_NOTNET && chk(0, 1, "a1", PCB_E) == PCB_OK);
    CHECK(pcb_script(&g, "1:a:a1-b1-c1-d1-e1") && pcb_solved(&g));
    /* bottom SMD pads reach the top through a via */
    CHECK(load("L3|A...A|.....|S0,0"));
    CHECK(pcb_script(&g, "2:a:a1-b2-c2 v2:c2 0:a:c2-d2-e1") && pcb_solved(&g) && g.cost == 14 * 2 + 10 * 2 + 40);
    CHECK(g.c.cu[1][C("c2")] == 1 && g.vias == 1);
    /* a via joins every layer: a trace on the middle one reaches it */
    CHECK(load("L3|A...A|.....|S0,0;4,0"));
    CHECK(pcb_script(&g, "2:a:a1-b2 v2:b2 1:a:b2-c2-d2 v1:d2 2:a:d2-e1") && pcb_solved(&g) && g.vias == 2);
}

/* rip-up both ways to the nearest pad, via or junction; the whole net; undo; the airwires */
static void ripup(void)
{
    pcb_airwire w[PCB_AIRWIRES];
    CHECK(load("L1|a...a|.....|..a.."));
    CHECK(pcb_airwires(&g, w) == 2);
    CHECK(pcb_script(&g, "0:a:a1-b1-c1-d1-e1 0:a:c3-c2-c1"));
    CHECK(pcb_solved(&g) && g.length == 60 && pcb_airwires(&g, w) == 0);
    CHECK(pcb_rip(&g, 0, C("b1")));                    /* a1-b1-c1: to the pad and the junction */
    CHECK(g.length == 40 && !pcb_solved(&g) && g.c.cu[0][C("b1")] == 0 && g.c.cu[0][C("a1")] == 1);
    CHECK(g.c.cu[0][C("c1")] == 1 && g.c.link[0][C("a1")] == 0);
    CHECK(pcb_airwires(&g, w) == 1 && w[0].net == 0);
    CHECK((w[0].a == C("a1") && w[0].b == C("c1")) || (w[0].b == C("a1") && w[0].a == C("c1")));
    CHECK(pcb_undo(&g) && pcb_solved(&g) && g.length == 60);
    CHECK(pcb_rip(&g, 0, C("a1")) && g.length == 40);  /* a pad: every trace from it */
    CHECK(pcb_undo(&g));
    CHECK(pcb_rip(&g, 0, C("c1")) && g.length == 0);   /* the junction: all three */
    CHECK(pcb_undo(&g));
    CHECK(pcb_rip(&g, 0, C("d1")) && g.length == 40 && g.c.cu[0][C("d1")] == 0);
    CHECK(!pcb_rip(&g, 0, C("d1")) && !pcb_rip(&g, 0, C("b2")));   /* nothing there */
    CHECK(pcb_undo(&g) && pcb_script(&g, "x0:c2") && g.length == 40);
    CHECK(pcb_script(&g, "u R:a") && g.length == 0 && g.nh == 3);
    CHECK(pcb_script(&g, "u u u") && g.length == 0 && g.nh == 0 && !pcb_undo(&g));
    CHECK(!pcb_script(&g, "x0:b1"));
    /* a dangling end: ripped back to the pad */
    CHECK(pcb_script(&g, "0:a:a1-b1-b2-c2"));
    CHECK(pcb_rip(&g, 0, C("c2")) && g.length == 0);
    /* a via ripped: the via alone; then a whole net with its vias */
    CHECK(load("L2|..b..|.....|a...a|.....|..b.."));
    CHECK(pcb_script(&g, "0:a:a3-b3-c3-d3-e3 0:b:c1-c2 v0:c2 1:b:c2-c3-c4 v1:c4 0:b:c4-c5") && pcb_solved(&g));
    CHECK(pcb_rip(&g, 1, C("c4")) && g.vias == 1 && !pcb_solved(&g) && g.length == 80);
    CHECK(g.c.cu[0][C("c4")] == 2 && g.c.cu[1][C("c4")] == 2);
    CHECK(pcb_airwires(&g, w) == 1 && w[0].net == 1);
    CHECK(pcb_script(&g, "u R:b") && g.vias == 0 && g.length == 40 && pcb_joined(&g, 0) && !pcb_joined(&g, 1));
    CHECK(g.c.cu[0][C("c1")] == 2 && g.c.cu[1][C("c1")] == 2 && g.c.cu[0][C("c2")] == 0 && g.c.cu[1][C("c3")] == 0);
    CHECK(!pcb_rip_net(&g, 1));                        /* nothing left: no move */
    /* the history's end: the oldest moves go */
    CHECK(load("L1|a.a"));
    for (int i = 0; i < 150; i++) pcb_script(&g, "0:a:a1-b1 x0:b1");
    CHECK(g.nh == PCB_HIST && g.moves == 300);
    int n = 0;
    while (pcb_undo(&g)) n++;
    CHECK(n == PCB_HIST && g.length == 0);
}

static void stars(void)
{
    CHECK(pcb_stars_of(100, 100) == 3 && pcb_stars_of(90, 100) == 3);
    CHECK(pcb_stars_of(115, 100) == 2 && pcb_stars_of(116, 100) == 1);
    CHECK(pcb_stars_of(500, 0) == 3);
    CHECK(load("L1 P20|a.a"));
    CHECK(pcb_stars(&g) == 0 && !pcb_solved(&g));
    CHECK(pcb_script(&g, "0:a:a1-b1-c1") && pcb_stars(&g) == 3);
    CHECK(load("L1 P20|a.a|..."));
    CHECK(pcb_script(&g, "0:a:a1-b2-c1") && g.cost == 28 && pcb_stars(&g) == 1);
    CHECK(!pcb_script(&g, "0:a:a1-b2-c1 q"));
    CHECK(!pcb_script(&g, "1:a:a1-b1"));
    CHECK(!pcb_script(&g, "0:a:a1"));
    CHECK(!pcb_script(&g, "0:a:a1-b9"));
    char nm[4];
    pcb_cell_name(&g.b, C("c2"), nm);
    CHECK(!strcmp(nm, "c2"));
    CHECK(pcb_way(&g.b, C("a1"), C("b2")) == PCB_SE && pcb_way(&g.b, C("a1"), C("c1")) == -1);
    CHECK(pcb_next(&g.b, C("c1"), PCB_E) == -1 && pcb_next(&g.b, C("c1"), PCB_SW) == C("b2"));
}

/* along the net's own copper: how far a stroke goes (pcb_check_stroke) is not the pieces it lays (pcb_route) */
static void along(void)
{
    CHECK(load("L1 P40|a...a"));
    CHECK(pcb_script(&g, "0:a:a1-b1-c1"));
    int16_t s[5] = {C("a1"), C("b1"), C("c1"), C("d1"), C("e1")};
    int why;
    CHECK(pcb_check_stroke(&g, 0, 0, s, 5, &why) == 4 && pcb_route(&g, 0, 0, s, 5) == 2 && pcb_solved(&g));
    CHECK(pcb_check_stroke(&g, 0, 0, s, 5, &why) == 4 && pcb_route(&g, 0, 0, s, 5) == 0);
}

/* the solutions' pieces: each one fits the game's buffers (pcbroute.c's hint()) */
static void pieces(void)
{
    for (int i = 0; i < PCB_LEVELS; i++) {
        int n = 0, worst = 0;
        for (const char *s = pcb_solutions[i]; *s; s++) {
            n = *s == ' ' ? 0 : n + 1;
            if (n > worst) worst = n;
        }
        CHECK(worst > 0 && worst < PCB_TOKEN);
    }
}

static void levels(void)
{
    static pcb_board b;
    static char t[PCB_TEXT];
    for (int i = 0; i < PCB_LEVELS; i++) {
        if (!pcb_level(&g, i)) {
            printf("FAIL level %d: not a level\n", i + 1);
            fails++;
            continue;
        }
        pcb_text(&g.b, t);
        if (!pcb_parse(&b, t) || memcmp(&b, &g.b, sizeof b)) {
            printf("FAIL level %d: its text does not read back the same\n", i + 1);
            fails++;
        }
        if (!pcb_script(&g, pcb_solutions[i]) || !pcb_solved(&g)) {
            printf("FAIL level %d: its solution does not solve it\n", i + 1);
            fails++;
        } else if (g.cost != g.b.par || g.vias != g.b.par_vias) {
            printf("FAIL level %d: its solution costs %d with %d vias, par %d with %d\n", i + 1, g.cost, g.vias,
                   g.b.par, g.b.par_vias);
            fails++;
        }
    }
    CHECK(!pcb_level(&g, -1) && !pcb_level(&g, PCB_LEVELS));
}

int main(void)
{
    text_both_ways();
    refusals();
    clearance();
    layers();
    ripup();
    stars();
    along();
    pieces();
    levels();
    printf(fails ? "pcbroute: %d failures\n" : "pcbroute: ok\n", fails);
    return fails != 0;
}
