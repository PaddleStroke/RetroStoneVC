/*
 * Dot Siege: the rules' test. The fences by hand (one dot, the edge, a trap, nested ones, several at once, the freed,
 * the tightest one), then random games where every dot's fate is compared with two slower ways to find a fence, both
 * straight from its definition: every simple chain of dots drawn on small sheets, and on large ones a walk along the
 * dots that comes back having gone round the point. No SDL.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "games/dotsiege.h"

static int checks, failed;
#define CHECK(c) do { checks++; if (!(c)) { failed++; printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)

static ds_game G;
static ds_fences F;

/* a sheet drawn as text, its top row first: o player 0, x player 1, . free; side to move */
static void sheet(const char *s, int w, int h, int side)
{
    ds_blank(&G.pos[0], w, h);
    G.ply = 0;
    for (int y = h - 1; y >= 0; y--)
        for (int x = 0; x < w; x++, s++) G.pos[0].dot[DS_PT(x, y)] = *s == 'o' ? 1 : *s == 'x' ? 2 : 0;
    G.pos[0].side = (uint8_t)side;
}

static int play(int x, int y) { return ds_play(&G, DS_PT(x, y), &F); }

static void test_hand(void)
{
    /* one dot, its fourth side; the free corners stay free */
    sheet("....." "..o.." ".oxo." "....." ".....", 5, 5, 0);
    CHECK(play(2, 1) && F.n == 1 && F.f[0].n == 4 && F.f[0].who == 0 && F.f[0].took == 1);
    CHECK(ds_now(&G)->took[0] == 1 && ds_now(&G)->took[1] == 0 && ds_now(&G)->side == 1);
    CHECK(ds_free(ds_now(&G), DS_PT(1, 1)) && !ds_now(&G)->over);
    CHECK(ds_undo(&G) && ds_now(&G)->took[0] == 0 && !ds_undo(&G));
    /* nothing left to take, whoever had the free points: the end */
    sheet("oo.oo" "o.oxo" "ooooo" "ooooo" "ooooo", 5, 5, 0);
    CHECK(play(2, 4) && F.n == 1 && ds_now(&G)->took[0] == 1 && ds_now(&G)->left == 1 && ds_now(&G)->over);
    CHECK(ds_winner(ds_now(&G)) == 0 && !play(1, 3) && ds_undo(&G) && !ds_now(&G)->over);
    /* the edge is no fence */
    sheet("....." "....." "....." ".o..." "ox...", 5, 5, 0);
    CHECK(play(2, 0) && F.n == 0 && ds_now(&G)->took[0] == 0);
    /* a trap: nothing taken when it closes; a dot in it is taken at once; its owner's is not */
    sheet("....." "..o.." ".o.o." "....." "x....", 5, 5, 0);
    CHECK(play(2, 1) && F.n == 0 && ds_free(ds_now(&G), DS_PT(2, 2)));
    CHECK(play(2, 2) && F.n == 1 && F.f[0].who == 0 && ds_now(&G)->took[0] == 1 && ds_now(&G)->side == 0);
    CHECK(ds_undo(&G) && ds_script(&G, "e5 c3") && ds_now(&G)->took[0] == 0);
    /* a dot in a trap that closes a fence itself: that one counts */
    sheet("......" "..xo.." ".xo.o." "..xo.." "......" "......", 6, 6, 1);
    CHECK(play(3, 3) && F.n == 1 && F.f[0].who == 1 && F.f[0].took == 1);
    CHECK(ds_now(&G)->took[1] == 1 && ds_now(&G)->took[0] == 0);
    /* two pockets closed by one dot, side by side */
    sheet("......." "..o.o.." ".ox.xo." "..o.o.." "......." ".......", 7, 6, 0);
    CHECK(play(3, 3) && F.n == 2 && ds_now(&G)->took[0] == 2);
    /* four at once: the most one dot can close */
    sheet("......." "...o..." "..oxo.." ".ox.xo." "..oxo.." "...o..." ".......", 7, 7, 0);
    CHECK(play(3, 3) && F.n == 4 && ds_now(&G)->took[0] == 4);
    /* a big fence with free points inside: they are lost to both; the player's own dot in it stays live */
    sheet("......." "..ooo.." ".o...o." ".o.x.o." ".oo..o." "..oo..." ".......", 7, 7, 0);
    CHECK(play(4, 1) && F.n == 1 && F.f[0].took == 1 && !ds_free(ds_now(&G), DS_PT(2, 3)));
    CHECK(!play(2, 3) && ds_now(&G)->land[DS_PT(3, 3)] == 1);
    CHECK(ds_live(ds_now(&G), DS_PT(2, 2), 0) && ds_now(&G)->left == 49 - 14 - 7);
    /* the freed: x has taken an o; o's wide fence takes the x dots, the o is live again */
    sheet("........." "...ooo..." "..o.x.o.." ".o.xox.o." "..o...o.." "...ooo..." ".........", 9, 7, 1);
    G.pos[0].dot[DS_PT(5, 1)] = 0;
    CHECK(play(4, 2) && F.n == 1 && ds_now(&G)->took[1] == 1 && !ds_live(ds_now(&G), DS_PT(4, 3), 0));
    CHECK(play(5, 1) && F.n == 1 && ds_now(&G)->took[0] == 4 && ds_now(&G)->took[1] == 0);
    CHECK(ds_live(ds_now(&G), DS_PT(4, 3), 0));
    /* nested: a trap wholly inside a wider fence is swallowed with it */
    sheet("ooooooo" "o.....o" "o..o..o" "o.o.o.o" "o..o.xo" "o.....o" "ooo.ooo", 7, 7, 0);
    CHECK(!ds_now(&G)->over && play(3, 0) && F.n == 1 && F.f[0].took == 1);
    CHECK(!ds_free(ds_now(&G), DS_PT(3, 3)) && ds_now(&G)->left == 0);
    /* and the other way: only the small one takes, the wide one stays a trap */
    sheet("ooooooo" "o.....o" "o..o..o" "o.oxo.o" "o.....o" "o.....o" "ooooooo", 7, 7, 0);
    CHECK(play(3, 2) && F.n == 1 && F.f[0].n == 4 && ds_free(ds_now(&G), DS_PT(1, 1)));
    CHECK(play(1, 1) && F.n == 1 && F.f[0].who == 0 && ds_now(&G)->took[0] == 2 && ds_now(&G)->left == 0);
}

static void test_game(void)
{
    ds_new(&G, 10, 13);
    CHECK(ds_now(&G)->left == 126 && ds_now(&G)->dot[DS_PT(4, 6)] == 1 && ds_now(&G)->dot[DS_PT(5, 6)] == 2);
    CHECK(!ds_script(&G, "e7") && !ds_script(&G, "k1") && !ds_script(&G, "a14") && !ds_script(&G, "a0") && G.ply == 0);
    CHECK(ds_script(&G, "a1 j13 stop b2") && ds_now(&G)->side == 0 && !ds_now(&G)->stops);
    CHECK(ds_script(&G, "stop stop") && ds_now(&G)->over && ds_winner(ds_now(&G)) == 1 && !ds_script(&G, "c3"));
    while (ds_undo(&G)) {}
    CHECK(ds_now(&G)->left == 126 && !ds_now(&G)->over);
    for (int p = 0; p < DS_PTS; p++) {          /* the notation there and back */
        char s[8];
        int len;
        if (G.pos[0].dot[p] == DS_OFF) continue;
        ds_name(p, s);
        if (ds_point(&G.pos[0], s, &len) != p || len != (int)strlen(s)) { CHECK(0); break; }
    }
}

/* ---- the slow ways ----------------------------------------------------------------------------------------------- */
/* is point t inside the closed chain c of n points? (the even-odd rule: a ray to the right, a quarter step up) */
static int crosses(int a, int b, int t)
{
    if (DS_Y(a) > DS_Y(b)) { int s = a; a = b; b = s; }
    return DS_Y(a) == DS_Y(t) && DS_Y(b) == DS_Y(t) + 1 && DS_X(a) + 0.25 * (DS_X(b) - DS_X(a)) > DS_X(t);
}

static int in_chain(const uint8_t *c, int n, int t)
{
    int in = 0;
    for (int i = 0; i < n; i++) in ^= crosses(c[i], c[(i + 1) % n], t);
    return in;
}

/* the first: every simple chain of live dots (from its lowest number up), each one's inside marked */
static long chains;
static void grow(const ds_pos *p, int who, uint8_t *c, int n, uint8_t *used, uint8_t *in)
{
    for (int d = 0; d < 8; d++) {
        int q = c[n - 1] + DS_STEP[d];
        if (q == c[0] && n > 3) {
            chains++;
            for (int t = 0; t < DS_PTS; t++)
                if (p->dot[t] != DS_OFF && !in[t] && !used[t]) in[t] = (uint8_t)in_chain(c, n, t);
        }
        if (q <= c[0] || used[q] || !ds_live(p, q, who)) continue;
        used[q] = 1;
        c[n] = (uint8_t)q;
        grow(p, who, c, n + 1, used, in);
        used[q] = 0;
    }
}

static void inside_chains(const ds_pos *p, int who, uint8_t *in)
{
    uint8_t c[DS_PTS], used[DS_PTS] = {0};
    memset(in, 0, DS_PTS);
    for (int s = 0; s < DS_PTS; s++) {
        if (!ds_live(p, s, who)) continue;
        used[s] = 1;
        c[0] = (uint8_t)s;
        grow(p, who, c, 1, used, in);
        used[s] = 0;
    }
}

/* the second: from any dot, a walk along live dots that comes back to it having crossed the ray an odd number of
 * times. State: the dot, the parity */
static int inside_walk(const ds_pos *p, int who, int t)
{
    uint8_t seen[DS_PTS][2] = {{0}};
    int16_t queue[2 * DS_PTS];
    for (int s = 0; s < DS_PTS; s++) {
        if (!ds_live(p, s, who) || seen[s][0] || seen[s][1]) continue;
        int n = 0;
        queue[n++] = (int16_t)(2 * s);
        seen[s][0] = 1;
        for (int i = 0; i < n; i++)
            for (int d = 0; d < 8; d++) {
                int a = queue[i] / 2, b = a + DS_STEP[d];
                if (!ds_live(p, b, who)) continue;
                int par = (queue[i] & 1) ^ crosses(a, b, t);
                if (seen[b][par]) continue;
                seen[b][par] = 1;
                queue[n++] = (int16_t)(2 * b + par);
            }
        if (seen[s][1]) return 1;
    }
    return 0;
}

static unsigned rs = 12345;
static int rnd(int n) { rs = rs * 1103515245u + 12345u; return (int)((rs >> 8) % (unsigned)n); }

/* what the rules say after a dot, held against `in` (the points fenced in by who's live dots before anything is
 * taken): exactly the live enemy dots in it are taken, nothing else changes hands */
static int agrees(const ds_pos *was, const ds_pos *now, int pt, int who, const uint8_t *in, int *took)
{
    int ok = 1;
    *took = 0;
    for (int q = 0; q < DS_PTS; q++) {
        int enemy = ds_live(was, q, !who) || (q == pt && was->side == !who), taken = in[q] && enemy;
        *took += taken;
        if (enemy) ok &= ds_live(now, q, !who) == !taken;
        if (now->land[q] != was->land[q]) ok &= in[q];     /* all that is lost lies inside */
    }
    return ok;
}

static void random_games(int games, int small)
{
    long dots = 0, fences = 0, more = 0, traps = 0, freed = 0, both = 0;
    int ok_fate = 1, ok_chain = 1, ok_last = 1, ok_early = 1, wide = 0;
    for (int g = 0; g < games; g++) {
        int w = small ? 5 : 8 + 2 * rnd(3), h = small ? 5 : w + rnd(5);
        ds_new(&G, w, h);
        if (small || rnd(2)) ds_blank(&G.pos[0], w, h);
        while (!ds_now(&G)->over) {
            /* a random free point, near other dots more often: longer chains */
            int pt = 0, tries = rnd(4);
            for (int k = 0; k < 4000; k++) {
                int q = DS_PT(rnd(w), rnd(h));
                if (!ds_free(ds_now(&G), q)) continue;
                pt = q;
                int near = 0;
                for (int d = 0; d < 8; d++) near += ds_live(ds_now(&G), q + DS_STEP[d], ds_now(&G)->side);
                if (near == 2 || !tries--) break;
            }
            if (!pt) break;
            ds_pos was = *ds_now(&G), set = was;
            int me = was.side;
            if (!ds_play(&G, pt, &F)) { CHECK(0); return; }
            const ds_pos *now = ds_now(&G);
            set.dot[pt] = (uint8_t)(1 + me);
            uint8_t in[2][DS_PTS];
            for (int who = 0; who < 2; who++) {
                if (small) inside_chains(&set, who, in[who]);
                else
                    for (int q = 0; q < DS_PTS; q++) in[who][q] = set.dot[q] != DS_OFF && inside_walk(&set, who, q);
            }
            int mine, theirs, a = agrees(&set, now, pt, me, in[me], &mine), b;
            if (mine) {                         /* my fence first; then the other's must take nothing */
                ok_fate &= a;
                for (int q = 0; q < DS_PTS; q++) theirs = now->dot[q] != DS_OFF && ds_live(now, q, me) &&
                                                          (small ? 0 : inside_walk(now, !me, q)), both += theirs;
            } else {
                b = agrees(&set, now, pt, !me, in[!me], &theirs);
                ok_fate &= b && theirs <= 1;    /* only the dot just played can be in a trap */
                traps += theirs;
            }
            dots++;
            fences += F.n;
            more += F.n > 1;
            freed += now->took[!me] < was.took[!me];
            for (int i = 0; i < F.n; i++) {     /* the chain: live dots, each next to the last; its inside is `in` */
                const ds_fence *f = &F.f[i];
                int through = 0, twice = 0;
                if (f->n > wide) wide = f->n;
                for (int k = 0; k < f->n; k++) {
                    int p0 = f->chain[k], p1 = f->chain[(k + 1) % f->n], step = 0;
                    for (int d = 0; d < 8; d++) step |= p0 + DS_STEP[d] == p1;
                    ok_chain &= step && ds_live(&set, p0, f->who);
                    through |= p0 == pt;
                    for (int j = 0; j < k; j++) twice |= f->chain[j] == p0;
                }
                if (f->who == me) ok_last &= through;
                for (int q = 0; q < DS_PTS && !twice; q++) {
                    int on = 0;
                    for (int k = 0; k < f->n; k++) on |= f->chain[k] == q;
                    if (!on && set.dot[q] != DS_OFF) ok_chain &= in_chain(f->chain, f->n, q) == f->in[q];
                }
            }
            if (now->over && now->left && !small) {     /* ended early: the dots there are safe from any that follow */
                ds_pos on = *now;
                on.over = 0;
                for (int q = 0; q < DS_PTS; q++)
                    if (ds_free(&on, q)) {
                        on.over = 0;
                        on.side = (uint8_t)rnd(2);
                        ds_make(&on, q, NULL);
                    }
                for (int q = 0; q < DS_PTS; q++)
                    for (int who = 0; who < 2; who++) ok_early &= ds_live(now, q, who) <= ds_live(&on, q, who);
            }
        }
    }
    printf("%s sheets: %d games, %ld dots, %ld fences (%d dots the longest), %ld times several at once, %ld traps "
           "stepped into, %ld times dots freed", small ? "small" : "large", games, dots, fences, wide, more, traps,
           freed);
    if (small) printf(", %ld chains drawn", chains);
    printf("\n");
    CHECK(ok_fate);
    CHECK(ok_chain);
    CHECK(ok_last);
    CHECK(ok_early);
    CHECK(!both);
    CHECK(fences > games / 10 && more > 0 && traps > 0);
}

int main(void)
{
    test_hand();
    test_game();
    random_games(3000, 1);
    random_games(250, 0);
    printf("dotsiege: %d checks, %d failed\n", checks, failed);
    return failed != 0;
}
