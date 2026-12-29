/*
 * Ember Puck: the rules' and the physics' test: the puck never goes through a mallet, a wall or a post however fast the
 * hands; it never stays out of reach; goals, the face-off, the heat, the puck kept too long; the match kept word for
 * word; the two ends alike; garbage refused. No SDL.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "games/puckduel.h"

static int checks, failed;
#define CHECK(c) do { checks++; if (!(c)) { failed++; printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)

static pd_game G;

static void run(int ms) { for (int i = ms * PD_HZ / 1000; i > 0; i--) { G.nev = 0; pd_step(&G); } }

static int kinds(int kind)                      /* how many of that kind wait to be shown */
{
    int n = 0;
    for (int i = 0; i < G.nev; i++) n += G.ev[i].kind == kind;
    return n;
}

/* where everything may be: on the table, apart, each mallet on its half */
static int sound(void)
{
    const pd_pos *p = &G.p;
    if (!(p->px >= PD_PUCK - 1 && p->px <= PD_W - PD_PUCK + 1) || !(p->py > -40 && p->py < PD_H + 40)) return 0;
    if (hypotf(p->pvx, p->pvy) > pd_vmax(p) + 600) return 0;
    for (int s = 0; s < 2; s++) {
        const pd_mallet *m = &p->m[s];
        if (!(m->x >= PD_MALLET - 1 && m->x <= PD_W - PD_MALLET + 1)) return 0;
        if (s ? m->y < PD_MALLET - 1 || m->y > PD_H / 2 - PD_MALLET + 1
              : m->y > PD_H - PD_MALLET + 1 || m->y < PD_H / 2 + PD_MALLET - 1) return 0;
        if (p->phase == PD_PLAY && hypotf(p->px - m->x, p->py - m->y) < PD_MALLET + PD_PUCK - 2) return 0;
    }
    return 1;
}

static void test_match(void)
{
    pd_new(&G, PD_PLAIN, 5, 0);
    run(3000);
    CHECK(G.p.phase == PD_READY);               /* nobody's hand is there: it waits */
    pd_hand(&G, 0, 300, 1400);
    run(1000);
    CHECK(G.p.phase == PD_READY);
    pd_hand(&G, 1, 700, 200);
    run(500);
    CHECK(G.p.phase == PD_COUNT);
    run(1000);
    CHECK(G.p.phase == PD_PLAY && fabsf(G.p.m[0].x - 300) < 1 && fabsf(G.p.m[1].x - 700) < 1);
    CHECK(G.p.pvx == 0 && G.p.pvy == 0 && G.p.heat == 0);
    /* a goal at the top: seat 0's, seat 1 serves */
    CHECK(pd_script(&G, "k500,300,0,-2000 p1:850,300"));
    G.nev = 0;
    for (int i = 0; i < 100; i++) pd_step(&G);
    CHECK(G.p.score[0] == 1 && G.p.score[1] == 0 && G.p.phase == PD_SCORED && kinds(PD_E_GOAL) == 1);
    run(2500);
    CHECK(G.p.phase == PD_PLAY && G.p.py < PD_H / 2 && G.p.side == 1);
    /* its own goal counts for the other */
    CHECK(pd_script(&G, "k500,1300,0,2000 p0:150,1300"));
    run(300);
    CHECK(G.p.score[1] == 1);
    run(2500);
    CHECK(G.p.py > PD_H / 2);
    /* the seventh ends it */
    CHECK(pd_script(&G, "s6-6 k500,300,0,-2000 p1:850,300 r1000"));
    CHECK(G.p.phase == PD_OVER && pd_winner(&G.p) == 0 && G.p.score[0] == 7);
    run(5000);
    CHECK(G.p.score[0] == 7 && G.p.phase == PD_OVER);
    /* a pause: the same puck, waiting for the hands */
    pd_new(&G, PD_PLAIN, 5, 0);
    CHECK(pd_script(&G, "p0:500,1400 p1:500,200 go k300,900,400,-300 r200"));
    float x = G.p.px, vx = G.p.pvx;
    pd_pause(&G);
    run(3000);
    CHECK(G.p.phase == PD_READY && G.p.px == x && G.p.pvx == vx && !G.p.m[0].held);
}

static void test_heat(void)
{
    pd_new(&G, PD_PLAIN, 1, 0);                 /* two mallets face to face, the puck between them */
    CHECK(pd_script(&G, "p0:500,1100 p1:500,500 go r300 k500,900,0,-1500"));
    int most = 0;
    for (int i = 0; i < 4 * PD_HZ; i++) {
        pd_step(&G);
        if (G.p.heat > most) most = G.p.heat;
    }
    CHECK(most >= 3 && G.p.best == most);
    float cool = pd_vmax(&G.p);
    G.p.heat = PD_HEAT;
    CHECK(pd_vmax(&G.p) > cool && pd_vmax(&G.p) < 6100);
    /* kept too long on one half: over to the other */
    pd_new(&G, PD_PLAIN, 1, 0);
    CHECK(pd_script(&G, "p0:150,1450 p1:150,150 go k700,1200,0,0 r7900") && G.p.phase == PD_PLAY && G.p.side == 0);
    CHECK(pd_script(&G, "r300") && G.p.phase == PD_HOP);
    CHECK(pd_script(&G, "r600") && G.p.phase == PD_PLAY && G.p.side == 1);
}

/* hands thrown about as no hand could, the puck at its fastest: nothing through anything */
static void test_solid(void)
{
    for (int t = 0; t < PD_TABLES; t++) {
        int bad = 0, crossed = 0, still = 0, longest = 0;
        pd_new(&G, t, 9u + (uint32_t)t, 0);
        pd_script(&G, "p0:500,1400 p1:500,200 go");
        uint32_t r = 12345u + (uint32_t)t;
        for (int i = 0; i < 400000; i++) {
            if (i % 5 == 0)
                for (int s = 0; s < 2; s++) {
                    r = r * 1664525u + 1013904223u;
                    if (i / 2000 % 3 == 0 && r >> 30) continue;   /* (calmer spells) */
                    float x = (float)(r >> 8 & 1023), y = (float)(r >> 18 & 1023) * 0.8f;
                    if (i / 2000 % 3 == 1) x = G.p.px, y = s ? G.p.py : G.p.py - 800;   /* straight at the puck */
                    pd_hand(&G, s, x, s ? y : 800 + y);
                }
            if (G.p.phase == PD_PLAY) {
                G.p.heat = PD_HEAT;
                float ax = G.p.px, ay = G.p.py;
                float side[2];
                for (int s = 0; s < 2; s++) side[s] = (G.p.py - G.p.m[s].y);
                pd_step(&G);
                if (G.p.phase == PD_PLAY) {
                    bad += !sound();
                    /* never from one side of a mallet to the other when both were in line */
                    for (int s = 0; s < 2; s++)
                        crossed += side[s] * (G.p.py - G.p.m[s].y) < 0 && fabsf(G.p.px - G.p.m[s].x) < 60 &&
                                   fabsf(ax - G.p.m[s].x) < 60;
                    still = hypotf(G.p.px - ax, G.p.py - ay) < 0.02f ? still + 1 : 0;
                    if (still > longest) longest = still;
                }
            } else pd_step(&G);
            G.nev = 0;
            if (G.p.phase == PD_OVER) {
                pd_new(&G, t, (uint32_t)i, 0);
                pd_script(&G, "p0:500,1400 p1:500,200 go");
            }
        }
        if (bad || crossed) printf("table %d: %d unsound, %d crossed\n", t, bad, crossed);
        CHECK(bad == 0);
        CHECK(crossed == 0);
    }
    /* the fastest puck against a still mallet, all the ways it can come */
    int through = 0;
    for (int k = -110; k <= 110; k++) {
        pd_new(&G, PD_PLAIN, 3, 0);
        char s[120];
        snprintf(s, sizeof s, "p0:500,1420 p1:100,100 h20 go r500 k%d,900,0,6000", 500 + k);
        pd_script(&G, s);
        for (int i = 0; i < 60 && G.p.phase == PD_PLAY && !kinds(PD_E_WALL); i++) {   /* (glanced off, then off a side
                                                                                      * into the goal: fair) */
            G.nev = 0;
            pd_step(&G);
            through += G.p.score[1] > 0 || !sound();
        }
    }
    CHECK(through == 0);
    /* a mallet thrown across its half at a puck at rest: it is hit, not jumped over */
    for (int k = -60; k <= 60; k += 5) {
        pd_new(&G, PD_PLAIN, 3, 0);
        char s[160];
        snprintf(s, sizeof s, "p0:%d,1520 p1:100,100 go r500 k500,1200,0,0 p0:%d,700 r30", 500 + k, 500 + k);
        CHECK(pd_script(&G, s) && G.p.pvy < -800);
    }
}

/* a puck left anywhere, slow: it comes off the walls, so that a mallet can get behind it */
static void test_reach(void)
{
    for (int t = 0; t < PD_TABLES; t++)
        for (int x = 46; x < 1000; x += 53)
            for (int y = 860; y < 1600; y += 49) {
                pd_new(&G, t, 1, 0);
                char s[120];
                snprintf(s, sizeof s, "p0:%d,1000 p1:150,150 go r200 k%d,%d,0,0", x < 500 ? 900 : 100, x, y);
                if (!pd_script(&G, s)) continue;
                int ok = 0;
                for (int i = 0; i < 4 * PD_HZ && !ok; i++) {
                    pd_step(&G);
                    float cx = fminf(G.p.px, PD_W - G.p.px), cy = PD_H - G.p.py;
                    ok = G.p.phase != PD_PLAY || (cx >= PD_MALLET - 5 && cy >= PD_MALLET - 5) || G.p.side == 1;
                }
                if (!ok) printf("table %d, %d,%d: ends at %.0f,%.0f\n", t, x, y, G.p.px, G.p.py);
                CHECK(ok);
            }
}

static void test_turned(void)                   /* the two ends are the same: the same game turned round */
{
    for (int t = 0; t < PD_TABLES; t++) {
        pd_game a, b;
        a.brain = b.brain = NULL;
        pd_new(&a, t, 1, 0);
        pd_new(&b, t, 1, 0);
        pd_script(&a, "p0:300,1300 p1:600,300 go k400,1000,700,-900 p0:450,900 r800");
        pd_script(&b, "p1:700,300 p0:400,1300 go k600,600,-700,900 p1:550,700 r800");
        float off = hypotf(a.p.px + b.p.px - PD_W, a.p.py + b.p.py - PD_H);
        if (off > 6) printf("table %d: %.2f off\n", t, off);
        CHECK(a.p.score[0] == b.p.score[1] && off <= 6);
    }
}

static void test_kept(void)
{
    char s[2048], w[2048];
    pd_game h;
    h.brain = NULL;
    pd_new(&G, PD_SLIDING, 42, 0);
    pd_script(&G, "s3-5 p0:400,1300 p1:600,300 go k400,1000,1700,-900 p0:450,900 r777");
    int n = pd_write(&G.p, s, sizeof s);
    CHECK(n > 0 && n == (int)strlen(s) && n < 1500 && !pd_write(&G.p, w, 100));
    pd_new(&h, 0, 1, 0);
    CHECK(pd_script(&h, s) && !memcmp(&h.p, &G.p, sizeof h.p));
    for (int i = 0; i < 2000; i++) {
        pd_hand(&G, i / 100 & 1, (float)(i % 997), (float)(i * 7 % 1601));
        pd_hand(&h, i / 100 & 1, (float)(i % 997), (float)(i * 7 % 1601));
        pd_step(&G), pd_step(&h);
    }
    CHECK(!memcmp(&h.p, &G.p, sizeof h.p));
    for (int i = 0; i < n; i++) {               /* one letter changed, cut short: refused, nothing touched */
        memcpy(w, s, sizeof w);
        w[i] = w[i] == '0' ? '1' : '0';
        pd_pos was = h.p;
        CHECK(!pd_read(&h.p, w) && !memcmp(&was, &h.p, sizeof was));
        w[i] = 0;
        CHECK(!pd_read(&h.p, w));
    }
    static const char *const bad[] = {"x", "b2m", "b1x", "k1,2", "k-5,2,3,4", "p2:1,1", "s7-0", "h21", "r-5", "=12", "knan,1,1,1"};
    for (unsigned i = 0; i < sizeof bad / sizeof bad[0]; i++) CHECK(!pd_script(&h, bad[i]));
}

int main(void)
{
    test_match();
    test_heat();
    test_solid();
    test_reach();
    test_turned();
    test_kept();
    printf("puckduel: %d checks, %d failed\n", checks, failed);
    return failed != 0;
}
