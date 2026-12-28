/*
 * Gibbon Gongs: the tumbling boxes (phys.c): a small rigid-body solver of our own, integers only, so that the same throw
 * gives the same fall on every machine. Boxes that turn and balls, contacts with friction; ropes, which pull and never
 * push; bodies that only turn about their middle (a seesaw, a paddle).
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/towertoss/LICENSE.
 */
#ifndef TOWERTOSS_PHYS_H
#define TOWERTOSS_PHYS_H

#include <stdint.h>

#define TT_ONE     65536                /* one pixel (Q16) */
#define TT_BODIES  44                   /* the ground, the building, the thrown thing */
#define TT_PAIRS   160                  /* bodies that touch, at once */
#define TT_ROPES   10
#define TT_VONE    (1 << 20)            /* a speed of one pixel a frame (Q20) */
#define TT_WONE    (1 << 28)            /* a turning speed of one radian a frame (Q28) */

enum { TT_NONE, TT_BOX, TT_BALL };
typedef struct tt_body {
    uint8_t shape, fixed, asleep;
    uint8_t hinged;                     /* it only turns about its middle */
    uint8_t hung;                       /* ropes that hold it (kept by the solver) */
    uint8_t kind, look;                 /* the game's: material, picture */
    uint8_t mark;                       /* the game's: rung, broken ... */
    int16_t hw, hh;                     /* half its size, px (a ball: its radius in hw) */
    int32_t x, y;                       /* its middle, Q16 px */
    uint32_t a;                         /* its angle: 2^32 to a turn, clockwise on the screen */
    int32_t vx, vy, w;                  /* Q20 px, Q28 rad a frame */
    int32_t im, ii;                     /* 1 / mass (Q20; a mass of 1 is 256 px of water), 1 / inertia (Q28) */
    int16_t fric, bounce;               /* Q8 */
    int16_t quiet;                      /* frames it has been slow */
    int32_t cs, sn;                     /* of its angle, Q14 (kept by the solver) */
    int32_t knock;                      /* the hardest push it got in the last frame (Q20: mass x speed) */
    int16_t knocker;                    /* ... and from whom */
} tt_body;

typedef struct tt_point {
    int32_t r1x, r1y, r2x, r2y;         /* from each body's middle, Q8 */
    int32_t rn1, rn2, rt1, rt2;         /* crossed with the normal and with the tangent, Q8 */
    int32_t sep, jn, jt, peak;          /* the gap (Q16), the pushes (Q20) */
    int32_t mn, mt;                     /* 1 / the mass they feel (Q16) */
    int32_t vn0;
    int16_t id;
} tt_point;
typedef struct tt_pair {
    int16_t a, b, n, fric, bounce;      /* n: 1 or 2 points */
    int32_t nx, ny;                     /* from a to b, Q14 */
    tt_point p[2];
} tt_pair;

typedef struct tt_rope {
    int16_t a, b;                       /* from body to body; a fixed one: from a place */
    int32_t ax, ay, bx, by;             /* its ends, from each body's middle, turned with it, Q8 px */
    int32_t len;                        /* Q16 px */
} tt_rope;

typedef struct tt_phys {
    tt_body b[TT_BODIES];
    int n;                              /* slots in use (some may be TT_NONE) */
    tt_pair c[TT_PAIRS];
    int nc;
    tt_rope r[TT_ROPES];
    tt_pair rc[TT_ROPES];               /* what each rope pulls: a contact the other way round */
    int nr;
    int32_t gravity;                    /* Q20 */
    int lost;                           /* pairs that did not fit (tests: never) */
} tt_phys;

void tt_phys_init(tt_phys *p, int32_t gravity);
int  tt_add_box(tt_phys *p, int32_t x, int32_t y, uint32_t angle, int w, int h, int density_q8);        /* 0: fixed */
int  tt_add_ball(tt_phys *p, int32_t x, int32_t y, int r, int mass_q8);
void tt_hinge(tt_phys *p, int i);       /* from now on it only turns */
int  tt_add_rope(tt_phys *p, int a, int32_t ax, int32_t ay, int b, int32_t bx, int32_t by);     /* its ends, Q16 px on the stage: taut */
void tt_rope_ends(const tt_phys *p, int i, int32_t e[4]);       /* x, y, x, y, Q16 */
void tt_cut(tt_phys *p, int i);
void tt_remove(tt_phys *p, int i);      /* what leant on it wakes up; its ropes go too */
void tt_wake(tt_phys *p, int i);        /* it, and everything that touches it, and so on */
void tt_push(tt_phys *p, int i, int32_t dvx, int32_t dvy, int32_t dw);          /* (a hinged one: dw alone) */
void tt_step(tt_phys *p);               /* one frame */
int  tt_awake(const tt_phys *p);        /* bodies that still move */
int32_t tt_sin(uint32_t angle), tt_cos(uint32_t angle);         /* Q14 */
#define TT_DEG(d) ((uint32_t)((int64_t)((d) * 256) * 4294967296ll / (360 * 256)))

#endif
