/*
 * Firefly Lasso: the rules alone (src/play.c, src/bot.c), no screen. The promises of DESIGN.md: a loop closes where the
 * player thinks it does (crossed, nearly closed, started by a finger that stopped short), whatever its shape; an empty one
 * is none; what is outside stays outside; the pests, the light, the last glimmer; then the bots' runs, by D-pad and by
 * finger: how long they last, what they score (the medals are set on them).
 *   fireflylasso_rules [runs]     runs: the seeds of the balance table (40)
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/fireflylasso/LICENSE.
 */
#include "game.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* the SDK's RNG is not linked: the same xorshift32 */
void rs_rng_seed(rs_rng *r, uint32_t seed) { r->s = seed ? seed : 0x2545F491u; }
uint32_t rs_rng_next(rs_rng *r) { r->s ^= r->s << 13; r->s ^= r->s >> 17; r->s ^= r->s << 5; return r->s; }
int rs_rng_range(rs_rng *r, int n) { return n > 0 ? (int)(((uint64_t)rs_rng_next(r) * (uint32_t)n) >> 32) : 0; }

static int fails;
static void check(int ok, const char *what)
{
    printf("  %s %s\n", ok ? "ok  " : "FAIL", what);
    fails += !ok;
}
#define PX(v) ((int)((v) / Q8_ONE))

/* a glade with nothing in it but these fireflies (they stay where they are: hint) */
static void quiet(world *w, int tall)
{
    world_init(w, 1, 5, tall);
    memset(w->f, 0, sizeof w->f);
    memset(w->s, 0, sizeof w->s);
}
static void fly_at(world *w, int i, int x, int y)
{
    w->f[i].state = FF_FREE, w->f[i].swarm = i % MAX_SWARMS;
    w->s[i % MAX_SWARMS].n++, w->s[i % MAX_SWARMS].x = w->f[i].x = Q8(x), w->s[i % MAX_SWARMS].y = w->f[i].y = Q8(y);
}
static void hero_at(world *w, int x, int y, int a) { w->p[0].x = Q8(x), w->p[0].y = Q8(y), w->p[0].a = a; }

/* a finger draws from angle a0 on, `turn` (65536: once round), radius r, then goes up; frames to draw it */
static void draw(world *w, int cx, int cy, int r, int a0, int turn, int frames, int after)
{
    input in[MAX_PLAYERS] = {{0}};
    for (int k = 0; k <= frames; k++) {
        int a = a0 + (int)((int64_t)turn * k / frames);
        in[0].go = 1, in[0].tx = cx + r * icos(a) / 16384, in[0].ty = cy + r * isin(a) / 16384;
        world_step(w, in);
    }
    in[0].go = 0;
    while (after-- > 0) world_step(w, in);
}

static void test_shapes(void)
{
    static const pt sq[4] = {{0, 0}, {160, 0}, {160, 160}, {0, 160}};
    static const pt eight[4] = {{0, 0}, {160, 160}, {160, 0}, {0, 160}};            /* two triangles, left and right */
    static const pt twice[8] = {{0, 0}, {160, 0}, {160, 160}, {0, 160}, {0, 0}, {160, 0}, {160, 160}, {0, 160}};
    static const pt cee[8] = {{0, 0}, {160, 0}, {160, 40}, {40, 40}, {40, 120}, {160, 120}, {160, 160}, {0, 160}};
    check(loop_inside(sq, 4, 80, 80) && !loop_inside(sq, 4, 170, 80) && !loop_inside(sq, 4, -1, 80), "inside a square");
    check(loop_inside(eight, 4, 20, 80) && loop_inside(eight, 4, 140, 80) && !loop_inside(eight, 4, 80, 20), "both halves of a figure of eight");
    check(loop_inside(twice, 8, 80, 80), "a loop flown twice round is still full");
    check(loop_inside(cee, 8, 20, 80) && !loop_inside(cee, 8, 100, 80), "the mouth of a C is outside");
}

static void test_finger(void)
{
    world w;
    int n = 0, all = 0, out = 0;
    /* circles of every size, from every side, quick and slow, closed or not quite: a gap of up to 1/8 of the way round */
    for (int r = 24; r <= 72; r += 12)
        for (int a = 0; a < 8; a++)
            for (int way = -1; way <= 1; way += 2)
                for (int gap = 0; gap <= 8; gap += 4) {
                    int turn = 65536 - gap * 1024;
                    if (gap && r * gap * 6 / 64 > SNAP_R - 4) continue;
                    quiet(&w, 0);
                    hero_at(&w, 30, 30, 0);
                    fly_at(&w, 0, 160, 95), fly_at(&w, 1, 160 + r - 12, 95), fly_at(&w, 2, 160, 95 - r + 12);
                    fly_at(&w, 3, 160 + r + 16, 95);                                    /* outside */
                    draw(&w, 160, 95, r, a * 8192, way * turn, 20 + r, 260);
                    all++, n += w.loops == 1 && w.p[0].caught == 3;
                    out += w.f[3].state == FF_FREE;
                }
    printf("       (%d circles: %d right, %d left the one outside alone)\n", all, n, out);
    check(n >= all * 97 / 100, "a circle drawn by a finger, closed or not quite, catches all that is in it, once");
    check(out == all, "... and nothing that is well outside");

    quiet(&w, 0);
    hero_at(&w, 60, 95, 0);
    fly_at(&w, 0, 160, 95);
    draw(&w, 160, 95, 40, 32768, 65536 / 2, 40, 0);
    input in[MAX_PLAYERS] = {{0}};
    for (int k = 0; k < 20; k++) world_step(&w, in);
    check(w.loops == 0, "half a circle is none");

    quiet(&w, 0);
    hero_at(&w, 100, 95, 0);
    fly_at(&w, 0, 250, 40);
    draw(&w, 100, 100, 30, 0, 65536, 60, 60);
    check(w.loops == 0 && w.p[0].head - w.p[0].tail > 40, "an empty loop is no loop: the trail stays");

    quiet(&w, 0);                               /* there and back on the same line: a firefly beside it is not caught */
    hero_at(&w, 60, 100, 0);
    fly_at(&w, 0, 150, 92);
    in[0].go = 1, in[0].ty = 100;
    for (int k = 0; k < 260; k++) {
        in[0].tx = k < 100 ? 60 + k * 2 : k < 190 ? 260 - (k - 100) * 2 : 80;
        world_step(&w, in);
    }
    check(w.loops == 0, "flying back along one's own line catches nothing beside it");
}

/* a person's finger in a living glade: circles round a swarm where it is now, drawn faster than the hero flies; the next one
 * `gap` frames after the last went up (0: once it has closed). The light stays full, no pests: what is caught of what was
 * meant, per cent */
static int person(int tall, int age, int gap)
{
    int meant = 0, got = 0;
    rs_rng q;
    rs_rng_seed(&q, 5u + (uint32_t)age);
    for (int s = 0; s < 12; s++) {
        world w;
        input in[MAX_PLAYERS] = {{0}};
        int last = -1;
        world_init(&w, 1, 1000u + (uint32_t)s * 37u, tall);
        for (int k = 0, left = 0, wait = 0, up = 0, loops = 0, cx = 0, cy = 0, r = 0, a0 = 0, n = 0; k < 200 + 12 * 200; k++) {
            w.clock = k < 200 && k * 60 < age * SEC ? k * 60 : age * SEC;
            w.p[0].light = LIGHT_MAX;
            for (int i = 0; i < MAX_WASPS; i++) w.ws[i].state = WS_OFF, w.ws[i].wait = 9;
            w.mo.state = MO_OFF, w.mo.wait = 9;
            w.td.state = TD_SIT, w.td.t = w.td.near_t = 0, w.td.hungry = 9;
            if (!left && k > 200 && k < 200 + 11 * 200 && (gap ? !wait : w.loops > loops || k - up > 240)) {
                int x0 = 999, x1 = 0, y0 = 999, y1 = 0, to = -1;
                for (int i = 0; i < MAX_SWARMS; i++)
                    if (w.s[i].n > 1 && i != last && (to < 0 || rs_rng_range(&q, 2))) to = i;
                n = 0;
                for (int i = 0; i < MAX_FLIES && to >= 0; i++) {
                    if (w.f[i].state != FF_FREE || w.f[i].rose || w.f[i].swarm != to) continue;
                    int x = PX(w.f[i].x), y = PX(w.f[i].y);
                    x0 = x < x0 ? x : x0, x1 = x > x1 ? x : x1, y0 = y < y0 ? y : y0, y1 = y > y1 ? y : y1, n++;
                }
                if (n) {
                    cx = (x0 + x1) / 2, cy = (y0 + y1) / 2, r = (x1 - x0 > y1 - y0 ? x1 - x0 : y1 - y0) / 2 + 16;
                    a0 = rs_rng_range(&q, 65536), left = 41, last = to, loops = w.loops, meant += n;
                }
            }
            in[0].go = left > 0;
            if (left) {
                int a = a0 + (41 - left) * 1550;
                in[0].tx = cx + r * icos(a) / 16384, in[0].ty = cy + r * isin(a) / 16384;
                if (!--left) wait = gap, up = k;
            } else if (wait) wait--;
            world_step(&w, in);
        }
        got += w.p[0].caught;
    }
    return got * 100 / (meant ? meant : 1);
}

static void test_person(void)
{
    int least = 1000, quick = 1000;
    for (int tall = 0; tall < 2; tall++)
        for (int age = 5; age <= 185; age += 60) {
            int a = person(tall, age, 0), b = person(tall, age, 45);
            if (a < least) least = a;
            if (b < quick) quick = b;
        }
    printf("       (at least %d and %d of 100)\n", least, quick);
    check(least >= 90, "what a finger has circled stays there until the hero has been round it, at any age of the run");
    check(quick >= 85, "a loop drawn while the hero still flies the last one waits its turn: neither is lost");
}

static void test_pad(void)
{
    static const int8_t dx[8] = {1, 1, 0, -1, -1, -1, 0, 1}, dy[8] = {0, 1, 1, 1, 0, -1, -1, -1};
    int ok = 0, all = 0, t_max = 0;
    /* a player who presses the eight ways one after the other, or only four of them, at any pace */
    for (int hold = 9; hold <= 34; hold++)
        for (int four = 0; four < 2; four++)
            for (int way = -1; way <= 1; way += 2) {
                world w;
                input in[MAX_PLAYERS] = {{0}};
                int t = 0, k = 0, r = hold * (four ? 4 : 8) * 19 / 10 * 10 / 63;
                if (r > 74 || r < 20) continue;
                int mx = 0, my = 0, m = 0;
                for (int pass = 0; pass < 2; pass++) {          /* where its middle is; then with a firefly there */
                    quiet(&w, 0);
                    hero_at(&w, 152, way > 0 ? 94 - r : 94 + r, 0);
                    if (pass) { fly_at(&w, 0, mx / m, my / m); break; }
                    for (int u = 0, q = 0; u < hold * (four ? 4 : 8); u++, m++) {
                        if (u % hold == 0) q += four ? 2 : 1;
                        int d = (way * (q - (four ? 2 : 1))) & 7;
                        in[0].dx = dx[d], in[0].dy = dy[d];
                        world_step(&w, in);
                        mx += PX(w.p[0].x), my += PX(w.p[0].y);
                    }
                }
                for (; t < 700 && !w.loops; t++) {
                    if (t % hold == 0) k += four ? 2 : 1;
                    int d = (way * (k - (four ? 2 : 1))) & 7;
                    in[0].dx = dx[d], in[0].dy = dy[d];
                    world_step(&w, in);
                }
                all++, ok += w.loops == 1;
                if (w.loops && t > t_max) t_max = t;
            }
    printf("       (%d of %d)\n", ok, all);
    check(ok == all, "a D-pad pressed round and round closes its circle, at any pace");

    world w;
    quiet(&w, 0);
    input in[MAX_PLAYERS] = {{0}};
    int still = 0, slow = 0, out = 0;
    for (int k = 0; k < 4000; k++) {            /* into the walls and corners: it never stops, never leaves */
        int32_t x = w.p[0].x, y = w.p[0].y;
        in[0].dx = dx[k / 90 & 7], in[0].dy = dy[k / 90 & 7];
        if (k > 2500) in[0].dx = in[0].dy = 0;
        w.p[0].light = LIGHT_MAX;
        world_step(&w, in);
        slow = labs((long)(w.p[0].x - x)) + labs((long)(w.p[0].y - y)) < 90 ? slow + 1 : 0;
        if (slow > still) still = slow;
        out += PX(w.p[0].x) < HERO_M || PX(w.p[0].x) > w.w - HERO_M || PX(w.p[0].y) < HERO_M || PX(w.p[0].y) > w.h - HERO_M;
    }
    printf("       (slow for %d frames at most)\n", still);
    check(still < 9 && !out, "at the glade's edge it flies along it");
}

static void test_worth(void)
{
    world w;
    int right = 1;
    for (int n = 1; n <= 12; n++) {
        quiet(&w, 0);
        hero_at(&w, 60, 95, 0);
        for (int i = 0; i < n; i++) fly_at(&w, i, 130 + i * 6, 95);
        draw(&w, 160, 95, 60, 32768, 65536, 80, 200);
        right &= w.p[0].score == n * (n + 1) / 2 && w.p[0].caught == n;
    }
    check(right, "a loop is worth 1 + 2 + 3 + ...");
    quiet(&w, 0);
    hero_at(&w, 60, 95, 0);
    for (int i = 0; i < 4; i++) fly_at(&w, i, 130 + i * 6, 95);
    w.f[3].rose = 1;
    draw(&w, 160, 95, 60, 32768, 65536, 80, 200);
    check(w.p[0].score == 20, "... twice that with the rose one in it");
}

static void test_pests(void)
{
    world w;
    input in[MAX_PLAYERS] = {{0}};
    quiet(&w, 0);
    hero_at(&w, 30, 60, 0);
    in[0].dx = 1;
    for (int k = 0; k < 100; k++) world_step(&w, in);
    w.ws[0].state = WS_FLY, w.ws[0].x = Q8(120), w.ws[0].y = Q8(40), w.ws[0].tx = 120, w.ws[0].ty = 150, w.ws[0].a = 16384;
    int before = (int)(w.p[0].head - w.p[0].tail);
    in[0].dx = 0;
    for (int k = 0; k < 30; k++) world_step(&w, in);
    check(w.cuts == 1 && w.p[0].head - w.p[0].tail < (uint32_t)before, "a wasp cuts the trail it crosses");

    quiet(&w, 0);
    hero_at(&w, 60, 95, 0);
    memset(in, 0, sizeof in);
    for (int k = 0; k < 220; k++) {
        int a = 32768 + (k > 70 ? 70 : k) * 65536 / 70;
        if (w.ws[0].state != WS_SPUN) w.ws[0].state = WS_FLY, w.ws[0].x = Q8(160), w.ws[0].y = Q8(95);
        in[0].go = k <= 70, in[0].tx = 160 + 52 * icos(a) / 16384, in[0].ty = 95 + 52 * isin(a) / 16384;
        world_step(&w, in);
        if (w.ws[0].state == WS_SPUN) break;
    }
    check(w.lassoed == 1 && w.p[0].score == WASP_PAYS && w.ws[0].state == WS_SPUN, "a wasp in the loop is caught too");

    quiet(&w, 0);
    hero_at(&w, 60, 95, 0);
    w.ws[0].state = WS_FLY, w.ws[0].x = Q8(90), w.ws[0].y = Q8(95), w.ws[0].tx = 20, w.ws[0].ty = 95, w.ws[0].a = 32768;
    int l = w.p[0].light;
    memset(in, 0, sizeof in);
    for (int k = 0; k < 20; k++) world_step(&w, in);
    check(w.stings == 1 && w.p[0].light < l && w.p[0].safe, "a wasp that meets the hero stings, once");

    quiet(&w, 0);                               /* the moth */
    hero_at(&w, 30, 60, 0);
    in[0].dx = 1;
    for (int k = 0; k < 130; k++) world_step(&w, in);
    w.mo.state = MO_COME, w.mo.x = Q8(30), w.mo.y = Q8(40);
    in[0].dx = 0;
    for (int k = 0; k < 90; k++) world_step(&w, in);
    check(w.bites > 5, "a moth eats the trail from its end");

    int still = 0, quick = 0;                   /* the toad */
    for (int fast = 0; fast < 2; fast++) {
        quiet(&w, 0);
        w.td.state = TD_SIT, w.td.x = 150, w.td.rest = 1 << 20, w.td.hungry = 1 << 20;
        hero_at(&w, 150, w.h - 50, 0);
        for (int k = 0; k < 200; k++) {
            memset(in, 0, sizeof in);
            if (fast) in[0].dx = k / 44 & 1 ? -1 : 1;
            else in[0].go = 1, in[0].tx = 150, in[0].ty = w.h - 50;
            w.p[0].light = LIGHT_MAX;
            w.clock = 1;
            world_step(&w, in);
            *(fast ? &quick : &still) += (w.events & EV_STING) != 0;
        }
    }
    check(still >= 1 && w.snaps >= 1, "the toad gets who stays near it");
    check(quick == 0, "... not who flies on");
}

static void test_light(void)
{
    world w;
    input in[MAX_PLAYERS] = {{0}};
    int f = 0;
    world_init(&w, 1, 9, 0);
    for (; w.phase == PH_PLAY && f < 9000; f++) world_step(&w, in);
    printf("       (%d s)\n", f / SEC);
    check(f > 25 * SEC && f < 45 * SEC && w.p[0].score == 0, "without a catch the light is out after half a minute");
    quiet(&w, 0);
    world_age(&w, 30);
    hero_at(&w, 60, 95, 0);
    w.p[0].light = 900;
    w.swarm_wait = 9999;
    int saved = 0;
    fly_at(&w, 0, 160, 95);
    for (int k = 0; k < 200; k++) {
        int a = 32768 + (k > 80 ? 80 : k) * 820;
        in[0].go = 1, in[0].tx = 160 + 36 * icos(a) / 16384, in[0].ty = 95 + 36 * isin(a) / 16384;
        world_step(&w, in);
        saved |= w.events & EV_SAVED;
    }
    check(saved && !w.p[0].out, "the last glimmer: a loop closed without any light left saves the run");
}

static int cmp(const void *a, const void *b) { return *(const int *)a - *(const int *)b; }
static int score_med[BOT_LEVELS][2][2], time_med[BOT_LEVELS][2][2], score_sum[BOT_LEVELS][2], time_sum[BOT_LEVELS][2];
static void balance(int runs, int players, int level, int tall, int finger)
{
    static int sc[1000], tm[1000];
    int loops = 0, most = 0, caught = 0, cuts = 0, stings = 0, lassoed = 0;
    for (int r = 0; r < runs; r++) {
        world w;
        bot_mem m[MAX_PLAYERS] = {{0}};
        world_init(&w, players, 1000u + (uint32_t)r * 37u, tall);
        while (w.phase == PH_PLAY && w.t < 60000) {
            input in[MAX_PLAYERS] = {{0}};
            for (int p = 0; p < players; p++) bot_decide(&w, p, level, finger, &m[p], &in[p]);
            world_step(&w, in);
        }
        sc[r] = w.p[0].score, tm[r] = w.t / SEC;
        if (players == 1) score_sum[level][tall] += sc[r], time_sum[level][tall] += tm[r];
        loops += w.loops, caught += w.p[0].caught + w.p[1].caught, cuts += w.cuts, stings += w.stings, lassoed += w.lassoed;
        if (w.p[0].most > most) most = w.p[0].most;
    }
    qsort(sc, (size_t)runs, sizeof *sc, cmp), qsort(tm, (size_t)runs, sizeof *tm, cmp);
    printf("       %s, %s, level %d, %d player%s: %d s (%d .. %d), %d points (%d .. %d); a run: %d loops, %d.%d in one (%d at most), "
           "%d cuts, %d stings, %d pests\n", tall ? "tall" : "wide", finger ? "finger" : "pad   ", level, players, players > 1 ? "s" : "",
           tm[runs / 2], tm[runs / 10], tm[runs * 9 / 10], sc[runs / 2], sc[runs / 10], sc[runs * 9 / 10], loops / runs,
           loops ? caught / loops : 0, loops ? caught * 10 / loops % 10 : 0, most, cuts / runs, stings / runs, lassoed / runs);
    if (players == 1) score_med[level][tall][finger] = sc[runs / 2], time_med[level][tall][finger] = tm[runs / 2];
}

int main(int argc, char **argv)
{
    int runs = argc > 1 ? atoi(argv[1]) : 40;
    if (runs < 1 || runs > 1000) runs = 40;
    test_shapes();
    test_finger();
    test_person();
    test_pad();
    test_worth();
    test_pests();
    test_light();
    for (int tall = 0; tall < 2; tall++)
        for (int finger = 0; finger < 2; finger++)
            for (int l = 0; l < BOT_LEVELS; l++) balance(runs, 1, l, tall, finger);
    balance(runs, 2, 1, 0, 0);
    static const int medals[4] = MEDAL_SCORES;
    int first = 1, silver = 1, order = 1, len_ok = 1, rate[BOT_LEVELS][2];
    for (int k = 0; k < 4; k++) {
        first &= score_med[0][k >> 1][k & 1] >= medals[0];
        silver &= score_med[0][k >> 1][k & 1] < medals[1] && score_med[1][k >> 1][k & 1] >= medals[1];
        order &= score_med[1][k >> 1][k & 1] > score_med[0][k >> 1][k & 1];
        for (int l = 0; l < BOT_LEVELS; l++) len_ok &= time_med[l][k >> 1][k & 1] >= 45 && time_med[l][k >> 1][k & 1] <= 300;
    }
    check(first, "a first-time player gets the bronze medal more often than not");
    check(silver, "... and the silver one is for a good player");
    check(order, "a good player scores more than a first-time one");
    /* all the runs of a shape together: the medians of a few runs are too rough for this */
    for (int l = 0; l < BOT_LEVELS; l++)
        for (int tall = 0; tall < 2; tall++) rate[l][tall] = score_sum[l][tall] * 100 / time_sum[l][tall];
    printf("       points in 100 s, careful and greedy: wide %d, %d; tall %d, %d\n", rate[1][0], rate[2][0], rate[1][1], rate[2][1]);
    check(rate[2][0] > rate[1][0], "large loops pay in the wide glade: the greedy player scores faster (and is out sooner)");
    check(len_ok, "a run lasts from three quarters of a minute to five minutes");
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
