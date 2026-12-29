/*
 * Cut and Join (id cutjoin) in RetroStone Board: a canyon seen from above, a goat on the cliff at either end, a meadow
 * with a cabbage in the middle. Both build their own way over and cut the other's, at the same time (the rules and the
 * notation: cutjoin_rules.c, cutjoin.h; the pictures and the sounds: cutjoin_art.c).
 * The hands: a rope of one's own half tapped: planks (one the goat can walk to: they glow while it waits); a rope of the
 * other's half tapped, or slashed across: cut. Two people on one device: a tap on a half is its own goat's planks, a
 * slash across a rope there is the other's shears. Every finger comes with its id (finger()); the mouse is one too.
 * What a goat does takes time, and is seen: it walks out over its new planks; or its shears snap at the rope, big, and
 * fly home to it. A ring round it fills meanwhile. A rope tapped before that is kept (pale planks, pale shears on it)
 * and done as soon as it can be; another tap takes its place.
 * The time: ui_play_ms() (away: it stops, and both goats are rested when it goes on), counted in `T`; every picture is
 * worked out from it. The match is kept as its moves (game.snapshot). No undo: a real-time game has none.
 * A round won: the goat walks on to the meadow and eats the cabbage; or the gap the shears made glows, the goat left
 * behind it shakes its head. The cabbage flies to the winner's bar; three win the match.
 * No turns, and one sees it: both goats hop and bleat as a round begins, each has a light round it whenever it is
 * rested, the device's too. The first round ever: the device's goat waits for the person's first planks and sets off
 * with it, so that both walk at the same time; then it cuts one rope, then only builds, slowly, and waits a while
 * before its last planks, until they cut one too; a hand shows the one, then the other (ghosthand.h).
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ai.h"
#include "games/cutjoin.h"
#include "games/cutjoin_art.h"
#include "games/ghosthand.h"
#include "games/pzkit.h"
#include "shell.h"

#define FRAME 0.020f                            /* the walnut frame, of the board's longer side */
#define LONG 1.88f                              /* the board as long as this many times its width, at most; at least: */
#define SHORT 1.32f
#define GOAT 0.98f                              /* sizes in the view's q */
#define SHEARS 1.05f
#define BITS 14                                 /* a rope's pieces on the screen */
#define GAP_MS 400                              /* no frame for so long: whatever went on is done */
#define BACK_MS 1800                            /* back from a call, a match taken up again: the device leaves a person so
                                                 * long to look */
#define START_MS 1700                           /* a round's ropes strung, the goats come */
#define HOP_MS 420                              /* "go": both goats hop */
#define WITH_MS 260                             /* the first round ever: the device's goat sets off so long after the person's */
#define SPARE_MS 4500                           /* and there it waits so much longer with one rope to go */
#define LAY_MS 520                              /* the planks laid, one after the other */
#define SNIP_MS 130                             /* the shears closing */
#define FALL_MS 620                             /* the two ends falling back */
#define FLY_MS 520                              /* the shears stay at the rope so long, then fly home */
#define EAT_MS 1000
#define THREAD_MS 1300                          /* the light along the gap */
#define PRIZE_MS 650                            /* the cabbage's flight to the bar */
#define HOLD_MS 650                             /* and the round's end looked at */
#define SHAKE_MS 1500
#define LONG_AGO 1000000

static cj_game G;
static cj_view V;
static int fr;                                  /* the frame, pixels */
static uint32_t made;                           /* the pictures are made for this map, this view */
static SDL_Texture *t_board, *t_strand, *t_slat, *t_light, *t_goat[2], *t_shears[2][2], *t_cabbage[4];

static int T;                                   /* the match's time, ms */
static Uint32 last_ms, last_off;                /* the play clock at the last frame; the time away until then */
static enum { START, PLAY, END } phase;
static int since;                               /* the phase began */
static int rope_t[2][CJ_ROPES];                 /* when a rope was planked or cut */
static struct { float size; int t; } shake[2][CJ_ROPES];
static struct { int kind, rope, t, ready; } did[2];   /* a goat's last move: 0 none, 1 planks, 2 a cut; ready: rested */
static struct { int at, n, t; uint8_t rope[CJ_NODES], back[CJ_NODES]; } goat[2];   /* the node it is at or walks to, over
                                                 * these ropes (back: from its end b), since t */
static int queued[2];                           /* a move tapped too early; -1 */
static int due[2], level[2];                    /* a bot has looked long enough; how good it is (told with its moves) */
static struct { int n; uint8_t rope[CJ_ROPES]; } gap;   /* the cut ropes round a goat left behind */
static ghost_hand hint[2] = {{.key = "cutjoin/planks"}, {.key = "cutjoin/shears"}};

/* ---- who plays --------------------------------------------------------------------------------------------------- */
static int person(int s) { return !(ui_bot_seats() >> s & 1); }
static int people(void) { return person(0) + person(1); }
static int learning(void) { return people() == 1 && !G.p.round && !(gh_known(&hint[0]) && gh_known(&hint[1])); }

static void bot_waits(int s)                    /* it looks at the board, from when it is rested on */
{
    int spare = learning() && !gh_known(&hint[1]) && cj_need(&G.m, G.p.rope[s], NULL) == 1 ? SPARE_MS : 0;
    due[s] = T + G.p.rest[s] + cj_bot_pause(level[s], G.p.won[s] - G.p.won[!s], (uint32_t)ui_random(1 << 20)) + (learning() ? 700 : 0) + spare;
}

/* time went by out of sight since the last frame (the menu, a call) */
static int was_away(void) { return ui_ms() - ui_play_ms() - last_off + 5 > 10; }

int cutjoin_due(void)
{
    int best = -1;
    if (was_away()) return -1;                  /* (asked before the first frame back: advance() gives a moment) */
    if (phase != PLAY || G.p.done || (learning() && !gh_known(&hint[0]) && !G.n)) return -1;
    for (int s = 0; s < 2; s++)
        if (!person(s) && G.p.rest[s] <= 0 && T >= due[s] && (best < 0 || did[s].t < did[best].t)) best = s;
    return best;
}

static int bot_cut(void)                        /* it has cut a rope: seen how that looks */
{
    for (int i = 0; i < G.n; i++)
        if (!person(G.log[i].who) && G.log[i].move & CJ_CUT) return 1;
    return 0;
}

static int bot_built(void)
{
    for (int i = 0; i < G.n; i++)
        if (!person(G.log[i].who) && !(G.log[i].move & CJ_CUT)) return 1;
    return 0;
}

/* the first round ever: it lays planks, cuts a rope, then leaves the shears alone until the person has used theirs */
static void lesson(void) { G.lesson = learning() && !gh_known(&hint[1]) ? !bot_built() || bot_cut() ? 2 : 1 : 0; }

/* the bot's side (bots.h): the match, read-only (a copy torn by a person's move at that instant is at worst a move that
 * can't be made any more) */
const cj_game *cutjoin_live(void) { return &G; }

/* ---- the goats' ways --------------------------------------------------------------------------------------------- */
static void walk(int s, int to)                 /* over its planks, the fewest ropes */
{
    int q[CJ_NODES], head = 0, tail = 0, by[CJ_NODES], from = goat[s].at;
    memset(by, -1, sizeof by);
    by[from] = CJ_ROPES;
    q[tail++] = from;
    while (head < tail) {
        int v = q[head++];
        for (int r = 0; r < G.m.ropes; r++) {
            if (G.p.rope[s][r] != CJ_PLANKS || (G.m.a[r] != v && G.m.b[r] != v)) continue;
            int w = G.m.a[r] == v ? G.m.b[r] : G.m.a[r];
            if (by[w] < 0) { by[w] = r; q[tail++] = w; }
        }
    }
    goat[s].n = 0;
    for (int v = to; v != from && by[v] >= 0 && goat[s].n < CJ_NODES;) {
        int r = by[v];
        memmove(goat[s].rope + 1, goat[s].rope, (size_t)goat[s].n);
        memmove(goat[s].back + 1, goat[s].back, (size_t)goat[s].n);
        goat[s].rope[0] = (uint8_t)r;
        goat[s].back[0] = G.m.a[r] == v;
        goat[s].n++;
        v = G.m.a[r] == v ? G.m.b[r] : G.m.a[r];
    }
    goat[s].at = to;
    goat[s].t = T;
}

static int stands(int s)                        /* the node its last walk of this round led to (a match taken up again) */
{
    uint8_t rope[CJ_ROPES] = {0};
    int i = G.n, at = 0;
    for (int h = 0; h < 2; h++)                 /* a rope is planked or cut once: the round's moves are so many */
        for (int r = 0; r < G.m.ropes; r++) i -= G.p.rope[h][r] != CJ_BARE;
    for (; i < G.n; i++) {
        int r = G.log[i].move;
        if (G.log[i].who != s || r & CJ_CUT) continue;
        at = cj_walk(&G.m, rope) >> G.m.a[r] & 1 ? G.m.b[r] : G.m.a[r];
        rope[r] = CJ_PLANKS;
    }
    return at;
}

static void find_gap(int s)                     /* the ropes cut round what the goat's cliff still holds, or the meadow */
{
    const uint8_t *rope = G.p.rope[s];
    int8_t best[CJ_ROPES];
    int n = 0;
    for (int c = 0; c < 2; c++) {
        uint32_t in = 1u << c;
        for (int again = 1; again;) {
            again = 0;
            for (int r = 0; r < G.m.ropes; r++) {
                uint32_t a = 1u << G.m.a[r], b = 1u << G.m.b[r];
                if (rope[r] == CJ_GONE || !(in & a) == !(in & b)) continue;
                in |= a | b;
                again = 1;
            }
        }
        int8_t t[CJ_ROPES];
        int k = 0;
        for (int r = 0; r < G.m.ropes; r++)
            if (!(in >> G.m.a[r] & 1) != !(in >> G.m.b[r] & 1)) t[k++] = (int8_t)r;
        if (!c || k < n) { memcpy(best, t, sizeof best); n = k; }
    }
    gap.n = 0;
    for (int i = 0; i < n; i++) {               /* from the left side of the map on, each time to the nearest */
        int at = -1, top = 1 << 30;
        for (int j = 0; j < n; j++) {
            if (best[j] < 0) continue;
            int r = best[j], x = G.m.px[r][0] + G.m.px[r][1], y = G.m.py[r][0] + G.m.py[r][1], d = x;
            if (i) {
                int l = gap.rope[i - 1], dx = x - G.m.px[l][0] - G.m.px[l][1], dy = y - G.m.py[l][0] - G.m.py[l][1];
                d = (int)hypotf((float)dx, (float)dy);
            }
            if (d < top) { top = d; at = j; }
        }
        gap.rope[gap.n++] = (uint8_t)best[at];
        best[at] = -1;
    }
}

/* ---- the match --------------------------------------------------------------------------------------------------- */
#define FINGERS 10
static struct { int id, half, rope, slid, spent; float x0, y0, x, y; } fing[FINGERS];
static int nfing;

static void to_phase(int p)
{
    phase = p;
    since = T;
}

static void fresh(void)                         /* a round's pictures: nothing happened yet */
{
    for (int s = 0; s < 2; s++) {
        for (int r = 0; r < CJ_ROPES; r++) rope_t[s][r] = T - LONG_AGO;
        did[s].kind = 0;
        did[s].t = did[s].ready = T - LONG_AGO;
        goat[s].at = goat[s].n = 0;
        goat[s].t = T - LONG_AGO;
        queued[s] = -1;
        bot_waits(s);
    }
    memset(shake, 0, sizeof shake);
    nfing = 0;
}

static void round_begins(void)
{
    fresh();
    to_phase(START);
    for (int i = 0; i < 6; i++) cj_sound(CJ_SND_PLUCK, 0.38f, 0.75f + 0.15f * i, 120 + 200 * i);
}

static void clock_on(void)
{
    last_ms = ui_play_ms();
    last_off = ui_ms() - last_ms;
}

static void start(int variant)
{
    T = LONG_AGO * 2;
    cj_new(&G, variant, (uint32_t)ui_random(1 << 30));
    level[0] = level[1] = AI_EASY;
    round_begins();
    clock_on();
}

static int end_ms(void)                         /* a round's end, up to the cabbage's flight */
{
    return G.p.stuck ? FLY_MS + THREAD_MS : CJ_WALK + EAT_MS;
}

static int status(void)
{
    int r = cj_result(&G.p);
    return r < 0 ? GS_PLAY : gs_win(r);
}

static int turn(void) { return -1; }            /* nobody's: both play */
static int busy(void) { return phase != PLAY && !(phase == END && T - since >= end_ms() + PRIZE_MS + HOLD_MS); }

/* as the moves left it, at rest */
static void settle(void)
{
    fresh();
    for (int s = 0; s < 2; s++) {
        goat[s].at = stands(s);
        G.p.rest[s] = 0;
    }
    if (G.p.done && G.p.stuck) find_gap(!(G.p.done - 1));
}

static int play(int s, int move);
static int script(const char *str)
{
    /* the last word is played as on the screen: its picture runs */
    const char *end = str + strlen(str), *last;
    while (end > str && end[-1] == ' ') end--;
    for (last = end; last > str && last[-1] != ' ';) last--;
    char *all = malloc(strlen(str) + 1);
    if (!all) return 0;
    int n = (int)(last - str), who, ok;
    memcpy(all, str, (size_t)n);
    all[n] = 0;
    ok = cj_script(&G, all);
    free(all);
    const char *w = last;
    int m = ok ? cj_read(&w, &who) : -1;
    if (m < 0) ok = ok && cj_script(&G, last);
    if (ok && G.p.done && m >= 0) cj_next(&G);
    settle();
    to_phase(PLAY);
    if (ok && m >= 0) ok = play(who, m);
    if (people())
        for (int s = 0; s < 2; s++) due[s] = T + BACK_MS;
    clock_on();
    return ok;
}

static int snapshot(char *out, int cap) { return cj_write(&G, out, cap); }

/* ---- a move ------------------------------------------------------------------------------------------------------ */
static void rock(int h, int r, float size)      /* a rope shaken; the ones tied where it is, less */
{
    for (int i = 0; i < G.m.ropes; i++) {
        int a = G.m.a[r], b = G.m.b[r];
        int near = (a > 1 && (G.m.a[i] == a || G.m.b[i] == a)) || (b > 1 && (G.m.a[i] == b || G.m.b[i] == b));
        if (i != r && !near) continue;
        shake[h][i].size = i == r ? size : 0.55f * size;
        shake[h][i].t = T;
    }
}

static float tone(int r)                        /* a long rope hums lower */
{
    float dx = (float)(G.m.px[r][0] - G.m.px[r][1]), dy = (float)(G.m.py[r][0] - G.m.py[r][1]);
    return clampf(300 / (hypotf(dx, dy) + 60), 0.7f, 2.2f);
}

static void round_over(int s)                   /* s has won it */
{
    static const float UP[4] = {1, 1.26f, 1.5f, 2};
    int at = end_ms();
    to_phase(END);
    queued[0] = queued[1] = -1;
    nfing = 0;
    if (G.p.stuck) {
        find_gap(!s);
        for (int i = 0; i < gap.n; i++) cj_sound(CJ_SND_SNIP, 0.25f, 1.35f, FLY_MS + THREAD_MS * i / (gap.n + 1));
        cj_sound(CJ_SND_BLEAT, 0.6f, s ? 0.8f : 0.68f, FLY_MS + THREAD_MS / 2);
    } else {
        cj_sound(CJ_SND_BLEAT, 0.6f, s ? 0.86f : 1.08f, CJ_WALK - 250);
        for (int i = 0; i < 3; i++) cj_sound(CJ_SND_MUNCH, 0.8f, 1 + 0.08f * i, CJ_WALK + 150 + 290 * i);
    }
    for (int i = 0; i < 4; i++) cj_sound(CJ_SND_PLUCK, 0.6f, UP[i], at + 110 * i);
}

static int play(int s, int move)
{
    if (phase != PLAY || !cj_play(&G, s, move)) return 0;
    int r = CJ_ROPE(move), cut = !!(move & CJ_CUT), h = cut ? !s : s;
    rope_t[h][r] = T;
    did[s].kind = 1 + cut;
    did[s].rope = r;
    did[s].t = T;
    did[s].ready = T + G.p.rest[s];
    queued[s] = -1;
    rock(h, r, cut ? 1 : 0.6f);
    if (cut) {
        cj_sound(CJ_SND_SNIP, person(s) ? 0.8f : 0.95f, s ? 0.9f : 1, 20);
        if (person(h) && !G.p.done) cj_sound(CJ_SND_BLEAT, 0.3f, h ? 1.1f : 1.35f, 190);   /* startled */
    } else {
        uint32_t in = 1u << 0;
        cj_sound(CJ_SND_TIE, person(s) ? 0.45f : 0.25f, 1.1f, 0);
        for (int i = 0; i < 5; i++)
            cj_sound(CJ_SND_KNOCK, person(s) ? 0.55f : 0.3f, 0.9f + 0.07f * i, 60 + i * (LAY_MS - 110) / 5);
        G.p.rope[s][r] = CJ_BARE;               /* where it goes: the end of the rope it could not reach before */
        in = cj_walk(&G.m, G.p.rope[s]);
        G.p.rope[s][r] = CJ_PLANKS;
        walk(s, in >> G.m.a[r] & 1 ? G.m.b[r] : G.m.a[r]);
    }
    bot_waits(s);
    if (learning() && person(s) && !bot_built()) due[!s] = T + WITH_MS;   /* both on their way at the same time */
    if (learning() && !person(s) && !bot_cut()) due[s] = T + CJ_WALK + 400;   /* looked at in peace; then its shears */
    lesson();
    if (G.p.done) round_over(s);
    return 1;
}

int cutjoin_show(const char *move)
{
    int who, n = 0, lv = 0;
    char w[16];
    const char *c = w;
    if (sscanf(move, "%15[^/]/%d%n", w, &lv, &n) != 2 || move[n] || lv < AI_EASY || lv > AI_HARD) return 0;
    int m = cj_read(&c, &who);
    if (m < 0 || *c) return 0;
    level[who] = lv;
    if (!play(who, m)) bot_waits(who);          /* too late: it looks again */
    return 1;
}

/* a person's wish: at once, or as soon as the goat can */
static void order(int s, int move)
{
    if (phase == END || !cj_can(&G.p, &G.m, s, move)) return;
    gh_learnt(&hint[!!(move & CJ_CUT)]);
    if (phase == PLAY && G.p.rest[s] <= 0 && play(s, move)) return;
    queued[s] = move;
    cj_sound(CJ_SND_PLUCK, 0.35f, tone(CJ_ROPE(move)), 0);
}

/* ---- the time ---------------------------------------------------------------------------------------------------- */
static void advance(void)
{
    Uint32 now = ui_play_ms(), off = ui_ms() - now, dt = now - last_ms;
    int away = was_away();
    if (ui_replaying()) { clock_on(); return; }
    last_ms = now;
    last_off = off;
    if (away) {                                 /* back from the menu, a call: everything is done, and a moment to look */
        dt += 6000;
        nfing = 0;
    }
    T += (int)dt;
    if (phase == PLAY) cj_time(&G, away || dt > GAP_MS ? CJ_SNIP + CJ_WALK : (int)dt);
    if (away)
        for (int s = 0; s < 2; s++) due[s] = T + BACK_MS;
    if (phase == START && T - since >= START_MS) {
        to_phase(PLAY);
        for (int s = 0; s < 2; s++) {
            did[s].ready = T;
            bot_waits(s);
            cj_sound(CJ_SND_BLEAT, person(s) || !people() ? 0.35f : 0.22f, s ? 0.95f : 1.2f, 0);   /* both: go */
        }
    }
    for (int s = 0; s < 2 && phase == PLAY; s++)
        if (queued[s] >= 0 && G.p.rest[s] <= 0 && !play(s, queued[s])) queued[s] = -1;   /* (gone meanwhile) */
    if (phase == END && !busy() && cj_next(&G)) round_begins();
}

/* ---- the pictures ------------------------------------------------------------------------------------------------ */
static void tex(SDL_Texture **t, int w, int h, const uint8_t *o)
{
    ui_free(t);
    *t = ui_tex(w, h, o);
}

static int strand_w(void) { return (int)fmaxf(5, 0.19f * V.q); }

static void make_pictures(void)
{
    V.flipped = ui.flipped;
    uint32_t key = 2166136261u;
    const uint8_t *b = (const uint8_t *)&G.m;
    for (size_t i = 0; i < sizeof G.m; i++) key = (key ^ b[i]) * 16777619u;
    int k[4] = {(int)V.w, (int)V.h, fr, V.flipped};
    for (int i = 0; i < 4; i++) key = (key ^ (uint32_t)k[i]) * 16777619u;
    if (key == made && t_board) return;
    made = key;
    int W = (int)V.w + 2 * fr, H = (int)V.h + 2 * fr;
    uint8_t *o = ui_buf(W, H);
    art_plank((int)V.w, (int)V.h, fr, o);
    cj_view v = V;
    v.x0 = v.y0 = (float)fr;
    cj_paint_canyon(o, W, H, &v, &G.m);
    for (int i = 0; i < 5; i++) {               /* the frame's shade on what lies under it */
        float d = fr + i * 0.05f * V.q, e = 0.05f * V.q, a = 0.30f * (1 - i / 5.0f);
        static const uint8_t NIGHT[3] = {10, 8, 8};
        art_tint_rect(o, W, H, (float)fr, d, (float)(W - fr), d + e, NIGHT, a);
        art_tint_rect(o, W, H, d, (float)fr, d + e, (float)(H - fr), NIGHT, a);
    }
    tex(&t_board, W, H, o);
    int w = strand_w(), len = (int)(5 * V.q);
    o = ui_buf(len, w);
    cj_paint_strand(len, w, o);
    tex(&t_strand, len, w, o);
    int sw = (int)fmaxf(3, 0.135f * V.q), sh = (int)fmaxf(7, 0.44f * V.q);
    o = ui_buf(sw, sh);
    cj_paint_slat(sw, sh, o);
    tex(&t_slat, sw, sh, o);
    o = ui_buf(4, 32);                          /* a soft light, for a ribbon */
    for (int i = 0; i < 4 * 32; i++) {
        float e = 1 - fabsf((i / 4 + 0.5f) / 16 - 1);
        memset(o + 4 * i, 255, 3);
        o[4 * i + 3] = (uint8_t)(255 * e * e * (3 - 2 * e));
    }
    tex(&t_light, 4, 32, o);
    int d = (int)(GOAT * V.q), s = (int)(1.3f * SHEARS * V.q), c = (int)(1.15f * V.q);
    for (int p = 0; p < 2; p++) {
        o = ui_buf(d, d);
        cj_paint_goat(p, d, o);
        tex(&t_goat[p], d, d, o);
        for (int shut = 0; shut < 2; shut++) {
            o = ui_buf(s, s);
            cj_paint_shears(p, shut, s, o);
            tex(&t_shears[p][shut], s, s, o);
        }
    }
    for (int i = 0; i < 4; i++) {
        o = ui_buf(c, c);
        cj_paint_cabbage(i, c, o);
        tex(&t_cabbage[i], c, c, o);
    }
}

static void layout(box b)
{
    fr = (int)fmaxf(4, FRAME * fmaxf(b.w, b.h));
    float w = b.w - 2 * fr, h = b.h - 2 * fr;
    if (w > h) { w = fminf(w, LONG * h); if (w < SHORT * h) h = w / SHORT; }
    else { h = fminf(h, LONG * w); if (h < SHORT * w) w = h / SHORT; }
    V.w = floorf(w);
    V.h = floorf(h);
    V.x0 = floorf(b.x + (b.w - V.w) / 2);
    V.y0 = floorf(b.y + (b.h - V.h) / 2);
    cj_view_fit(&V);
    ui_board_used(V.x0 - fr, V.y0 - fr, V.w + 2 * fr, V.h + 2 * fr);
    make_pictures();
}

/* ---- the ropes on the screen ------------------------------------------------------------------------------------- */
static int felt(int h, int r)                   /* under a finger */
{
    for (int i = 0; i < nfing; i++)
        if (fing[i].half == h && fing[i].rope == r && !fing[i].spent) return 1;
    return 0;
}

static cj_curve sway(int h, int r)              /* a rope's curve at this instant */
{
    cj_curve c = cj_lie(&V, &G.m, h, r);
    float t = (ui_ms() % 1000000) / 1000.0f, dx = c.x[2] - c.x[0], dy = c.y[2] - c.y[0];
    /* the wind comes over the canyon in slow gusts */
    float k = 0.030f * sinf(1.5f * t + 0.011f * G.m.px[r][0] + 0.007f * G.m.py[r][0] + 2 * h) * (0.7f + 0.3f * sinf(0.37f * t + r));
    if (shake[h][r].size > 0) {
        float e = (float)(T - shake[h][r].t);
        if (e < SHAKE_MS) k += 0.17f * shake[h][r].size * expf(-e / 330) * sinf(0.032f * e);
    }
    if (felt(h, r)) k += 0.035f * sinf(0.05f * (ui_ms() % 100000));
    if (G.p.rope[h][r] == CJ_PLANKS) k *= 0.45f;
    c.x[1] -= 2 * k * dy;
    c.y[1] += 2 * k * dx;
    return c;
}

/* a ribbon along n points, wide pixels across, its picture laid once along it (stretched when longer) */
#define POINTS 200
static void ribbon(const SDL_FPoint *pt, int n, float wide, SDL_Texture *t, SDL_Color col)
{
    SDL_Vertex v[2 * POINTS];
    int ix[6 * POINTS], tw, th, k = 0;
    if (!t || n < 2 || n > POINTS) return;
    SDL_QueryTexture(t, NULL, NULL, &tw, &th);
    float l = 0;
    for (int i = 0; i < n; i++) {
        const SDL_FPoint *a = &pt[i ? i - 1 : 0], *b = &pt[i + 1 < n ? i + 1 : i];
        float dx = b->x - a->x, dy = b->y - a->y, d = hypotf(dx, dy) + 1e-4f;
        if (i) l += hypotf(pt[i].x - pt[i - 1].x, pt[i].y - pt[i - 1].y);
        for (int e = 0; e < 2; e++) {
            float h = (e ? 0.5f : -0.5f) * wide;
            v[2 * i + e] = (SDL_Vertex){{pt[i].x - dy / d * h, pt[i].y + dx / d * h}, col,
                                        {fminf(1, l * th / wide / tw), (float)e}};
        }
        if (i + 1 < n) {
            int c = 2 * i, q[6] = {c, c + 1, c + 2, c + 1, c + 3, c + 2};
            memcpy(ix + k, q, sizeof q);
            k += 6;
        }
    }
    SDL_RenderGeometry(ui.r, t, v, 2 * n, ix, k);
}

/* the part t0..t1 of a rope, moved aside by `off` */
static void strip(const cj_curve *c, float t0, float t1, float wide, float off, SDL_Texture *t, SDL_Color col)
{
    SDL_FPoint pt[BITS + 1];
    if (fabsf(t1 - t0) < 0.002f) return;
    for (int i = 0; i <= BITS; i++) {
        float s = t0 + (t1 - t0) * i / BITS, u = 1 - s;
        float dx = u * (c->x[1] - c->x[0]) + s * (c->x[2] - c->x[1]), dy = u * (c->y[1] - c->y[0]) + s * (c->y[2] - c->y[1]);
        float d = hypotf(dx, dy) + 1e-4f;
        cj_on(c, s, &pt[i].x, &pt[i].y);
        pt[i].x -= dy / d * off;
        pt[i].y += dx / d * off;
    }
    ribbon(pt, BITS + 1, wide, t, col);
}

static void light(const cj_curve *c, float t0, float t1, float wide, SDL_Color col)   /* a soft light along a rope */
{
    strip(c, t0, t1, 1.4f * wide, 0, t_light, col);
}

static const SDL_Color PLAIN = {255, 255, 255, 255};

static float curve_len(const cj_curve *c) { return hypotf(c->x[2] - c->x[0], c->y[2] - c->y[0]); }

static void middle(int h, int r, float *x, float *y)
{
    cj_curve c = sway(h, r);
    cj_on(&c, 0.5f, x, y);
}

/* what a cut leaves: an end hanging at each knot; e 0 (just cut) .. 1 (at rest) */
static void draw_ends(int h, int r, float e, int since)
{
    cj_curve c = cj_lie(&V, &G.m, h, r);
    float len = curve_len(&c), rest = clampf(0.6f * V.q / len, 0, 0.32f), back = 1 - powf(1 - e, 3);
    Uint8 dim = (Uint8)(255 - 70 * back);
    for (int s = 0; s < 2; s++) {
        cj_curve g = c;
        if (s) { g.x[0] = c.x[2]; g.y[0] = c.y[2]; g.x[2] = c.x[0]; g.y[2] = c.y[0]; }
        float far = 0.5f + (rest - 0.5f) * back, tx, ty, dx = g.x[2] - g.x[0], dy = g.y[2] - g.y[0];
        float whip = e < 1 ? 0.5f * (1 - e) * sinf(0.02f * since + s) : 0;
        float curl = (art_hash(r, 11 + s) - 0.5f) * 0.9f * back + whip + 0.05f * sinf(0.0017f * (ui_ms() % 1000000) + r + s);
        cj_on(&g, far, &tx, &ty);
        cj_curve p = {{g.x[0], (g.x[0] + tx) / 2 + 0.6f * curl * dy * far, tx - curl * dy * far},
                      {g.y[0], (g.y[0] + ty) / 2 - 0.6f * curl * dx * far, ty + curl * dx * far}};
        float w = (float)strand_w() * (1 - 0.14f * back);
        strip(&p, 0, 1, w, 0, t_strand, (SDL_Color){dim, dim, dim, 255});
        float ax = p.x[2], ay = p.y[2], ux = p.x[2] - p.x[1], uy = p.y[2] - p.y[1], l = hypotf(ux, uy) + 0.01f;
        for (int k = -1; k <= 1; k++) {         /* frayed */
            float fx = ux / l, fy = uy / l, z = 0.13f * V.q;
            pzk_line(ax, ay, ax + z * (fx - 0.55f * k * fy), ay + z * (fy + 0.55f * k * fx), fmaxf(1.2f, 0.035f * V.q), 0,
                     (pzk_rgba){(Uint8)(dim * 0.86f), (Uint8)(dim * 0.72f), (Uint8)(dim * 0.5f), 255}, 0);
        }
    }
}

/* planks along a rope, from its end `from` on: f 0..1 of them laid; a: paler than 1, only meant */
static void draw_planks(int h, int r, float f, int from, float a)
{
    cj_curve c = sway(h, r);
    float len = curve_len(&c), q = V.q, w = 0.6f * strand_w();
    int n = (int)fmaxf(3, len / (0.19f * q)), tw, th;
    SDL_Color thread = {255, 255, 255, (Uint8)(255 * clampf(a, 0, 1))};
    if (f < 1 && a >= 1) strip(&c, 0, 1, (float)strand_w(), 0, t_strand, PLAIN);
    float t0 = from ? 1 - f : 0, t1 = from ? 1 : f;
    strip(&c, t0, t1, w, -0.16f * q, t_strand, thread);
    strip(&c, t0, t1, w, 0.16f * q, t_strand, thread);
    SDL_QueryTexture(t_slat, NULL, NULL, &tw, &th);
    SDL_SetTextureAlphaMod(t_slat, thread.a);
    for (int i = 1; i < n; i++) {
        float t = i / (float)n, at = from ? 1 - t : t, z = clampf((f * 1.25f - at) * 5, 0, 1), x, y;
        if (z <= 0) continue;
        z = z < 1 ? 1.55f - 0.55f * z : 1;      /* it comes down from above */
        cj_on(&c, t, &x, &y);
        float u = 1 - t, dx = u * (c.x[1] - c.x[0]) + t * (c.x[2] - c.x[1]), dy = u * (c.y[1] - c.y[0]) + t * (c.y[2] - c.y[1]);
        float tilt = 5 * (art_hash(r * 40 + i, 3) - 0.5f);
        ui_put_rot(t_slat, x, y, tw * z, th * z, atan2f(dy, dx) * 180 / ART_PI + tilt);
    }
    SDL_SetTextureAlphaMod(t_slat, 255);
    const uint8_t *s = CJ_SCARF[h];
    for (int e = 0; e < 3; e += 2) {
        pzk_dot(c.x[e], c.y[e], 0.28f * q, 0, (pzk_rgba){44, 28, 20, thread.a}, 0);
        pzk_dot(c.x[e], c.y[e], 0.21f * q, 0, (pzk_rgba){s[0], s[1], s[2], thread.a}, 0);
    }
}

static int near_end(int s, int r) { return !(cj_walk(&G.m, G.p.rope[s]) >> G.m.a[r] & 1); }   /* the goat comes from b */

/* ---- the goats on the screen ------------------------------------------------------------------------------------- */
static void node_at(int s, int v, float *x, float *y)   /* where a goat stands: its cliff's middle, a pillar, the meadow */
{
    if (v == 0) cj_at(&V, s, CJ_W * 0.5f, 55, x, y);
    else if (v == 1) cj_at(&V, s, CJ_W * 0.5f, CJ_H - 34, x, y);
    else cj_at(&V, s, G.m.x[v], G.m.y[v], x, y);
}

/* the goat's place, f 0..1 along its last walk: over the ropes, straight over the grass */
static void goat_place(int s, float f, float *x, float *y)
{
    SDL_FPoint pt[8 * CJ_NODES + 4];
    float len[8 * CJ_NODES + 4], sum = 0;
    int n = 0;
    if (f >= 1 || !goat[s].n) { node_at(s, goat[s].at, x, y); return; }
    int r0 = goat[s].rope[0], from = goat[s].back[0] ? G.m.b[r0] : G.m.a[r0];
    node_at(s, from, &pt[n].x, &pt[n].y);
    n++;
    for (int i = 0; i < goat[s].n; i++) {
        cj_curve c = sway(s, goat[s].rope[i]);
        for (int k = 0; k <= 7; k++, n++) cj_on(&c, goat[s].back[i] ? 1 - k / 7.0f : k / 7.0f, &pt[n].x, &pt[n].y);
    }
    node_at(s, goat[s].at, &pt[n].x, &pt[n].y);
    n++;
    len[0] = 0;
    for (int i = 1; i < n; i++) len[i] = sum += hypotf(pt[i].x - pt[i - 1].x, pt[i].y - pt[i - 1].y);
    float at = clampf(f, 0, 1) * sum;
    int i = 1;
    while (i < n - 1 && len[i] < at) i++;
    float t = len[i] > len[i - 1] ? (at - len[i - 1]) / (len[i] - len[i - 1]) : 0;
    *x = pt[i - 1].x + (pt[i].x - pt[i - 1].x) * t;
    *y = pt[i - 1].y + (pt[i].y - pt[i - 1].y) * t;
}

static void ring(float x, float y, float r, float f, const uint8_t c[3])   /* f 0..1 of it, from the top on */
{
    enum { N = 48 };
    SDL_FPoint pt[N + 1];
    float w = fmaxf(5, 0.24f * V.q);
    for (int pass = 0; pass < 2; pass++) {
        float to = pass ? clampf(f, 0.01f, 1) : 1;
        for (int i = 0; i <= N; i++) {
            float a = 2 * ART_PI * to * i / N - ART_PI / 2;
            pt[i] = (SDL_FPoint){x + r * cosf(a), y + r * sinf(a)};
        }
        SDL_Color dark = {20, 18, 22, 200}, lit = {(Uint8)(c[0] / 2 + 127), (Uint8)(c[1] / 2 + 127), (Uint8)(c[2] / 2 + 127), 255};
        ribbon(pt, N + 1, pass ? w : 1.5f * w, t_light, pass ? lit : dark);
    }
}

static void goat_now(int s, float *x, float *y)
{
    int e = T - goat[s].t;
    float f = clampf((e - 380) / (float)(CJ_WALK - 420), 0, 1);
    goat_place(s, goat[s].n ? f : 1, x, y);
}

static void draw_goat(int s)
{
    float x, y, d = GOAT * V.q, deg = 0, up = 0, side = ui_upside(s) ? -1 : 1, scale = 1;
    int e = T - goat[s].t, idle = ui_ms() % 1000000;
    goat_now(s, &x, &y);
    if (phase == START) {                       /* it comes from off the board, hopping */
        float in = clampf((T - since - 500 - 120 * s) / 550.0f, 0, 1), ox, oy;
        cj_at(&V, s, CJ_W * 0.5f, -120, &ox, &oy);
        x = ox + (x - ox) * in;
        y = oy + (y - oy) * in;
        up = 0.2f * fabsf(sinf(2 * ART_PI * in)) * (in < 1);
    } else if (goat[s].n && e > 380 && e < CJ_WALK - 40) {
        up = 0.12f * fabsf(sinf(0.0165f * (e - 380)));
        deg = 7 * sinf(0.0165f * (e - 380));
    } else deg = 2 * sinf(0.0016f * idle + 2 * s);
    int scared = did[!s].kind == 2 ? T - did[!s].t : LONG_AGO;   /* the other has just cut a rope of its way */
    if (scared < 520) {
        float k = 1 - scared / 520.0f;
        up += 0.32f * fabsf(sinf(0.0121f * scared)) * k;
        deg += 12 * sinf(0.05f * scared) * k;
    }
    int ready = T - did[s].ready;
    if (phase == PLAY && T - since < HOP_MS && !did[s].kind) up += 0.55f * sinf(ART_PI * (T - since) / HOP_MS);   /* go! */
    if (phase == PLAY && ready >= 0 && ready < 260) scale = 1 + 0.16f * sinf(ART_PI * ready / 260.0f);
    if (phase == END) {
        int won = G.p.done == 1 + s, el = T - since - (G.p.stuck ? FLY_MS : CJ_WALK);
        if (won) {
            if (el > 0 && !G.p.stuck && el < EAT_MS) deg = 0, up = 0.05f * fabsf(sinf(0.0215f * el));
            int joy = T - since - end_ms();
            ui_mark_gold_a(x, y, 1.9f * V.q, clampf((T - since - 500) / 400.0f, 0, 1));
            if (joy > 0) up = 0.35f * fabsf(sinf(0.0125f * joy)) * clampf(1 - joy / 1500.0f, 0, 1);
        } else if (el > 0) {                    /* it shakes its head, then hangs it */
            deg = el < 1000 ? 15 * sinf(0.02f * el) * (1 - el / 1000.0f) : 0;
            scale = 1 - 0.08f * clampf(el / 900.0f, 0, 1);
        }
        Uint8 dim = won ? 255 : (Uint8)(255 - 80 * clampf(el / 900.0f, 0, 1));
        SDL_SetTextureColorMod(t_goat[s], dim, dim, dim);
    }
    if (phase == PLAY && ready >= 0) {          /* rested, it can do the next thing: a light round it (both: no turns) */
        float b = 0.5f + 0.5f * sinf(0.006f * idle);
        const uint8_t *c = CJ_SCARF[s];
        pzk_dot(x, y, 1.42f * V.q, 0.5f * V.q, (pzk_rgba){c[0], c[1], c[2], (Uint8)((80 + 70 * b) * (person(s) ? 1 : 0.8f))}, 1);
    }
    ui_shadow_flat(x, y + 0.05f * d, 0.8f * d, 0.7f * d, 0.8f);
    if (phase == PLAY && G.p.rest[s] > 0 && did[s].kind)
        ring(x, y, 0.60f * V.q, 1 - G.p.rest[s] / (float)(did[s].kind == 2 ? CJ_SNIP : CJ_WALK), CJ_SCARF[s]);
    ui_put_rot(t_goat[s], x, y - side * up * V.q, d * scale, d * scale, deg + (side < 0 ? 180 : 0));
    SDL_SetTextureColorMod(t_goat[s], 255, 255, 255);
}

/* a goat's shears: at its side; big at the rope they snap at, then home through the air */
static void draw_shears(int s)
{
    float x, y, side = ui_upside(s) ? -1 : 1, d = 0.52f * V.q, deg = side < 0 ? 180 : 0;
    int e = did[s].kind == 2 ? T - did[s].t : LONG_AGO, shut = 0;
    goat_now(s, &x, &y);
    if (phase == START && T - since < 1050 + 120 * s) return;
    x += side * 0.56f * V.q;
    y += side * 0.30f * V.q;
    if (e < CJ_SNIP) {
        cj_curve c = cj_lie(&V, &G.m, !s, did[s].rope);
        float mx, my, big = 1.3f * SHEARS * V.q, along = atan2f(c.y[2] - c.y[0], c.x[2] - c.x[0]) * 180 / ART_PI;
        cj_on(&c, 0.5f, &mx, &my);
        float f = ui_ease(clampf((e - FLY_MS) / (float)(CJ_SNIP - FLY_MS), 0, 1)), pop = e < 90 ? 1.35f - 0.35f * e / 90 : 1;
        shut = e >= 70 && e < FLY_MS;
        if (e >= FLY_MS) shut = e / 140 & 1;    /* snipping at the air on their way */
        x = mx + (x - mx) * f;
        y = my + (y - my) * f - side * 0.9f * V.q * sinf(ART_PI * f);
        d = (big + (d - big) * f) * pop;
        deg = along + (deg - along) * f + 360 * f * (f < 1);
        if (e < FLY_MS) {                       /* seen by the one it happens to: a flash in the cutter's colour */
            const uint8_t *k = CJ_SCARF[s];
            pzk_dot(mx, my, (1.2f + 1.6f * e / FLY_MS) * V.q, 0.4f * V.q,
                    (pzk_rgba){k[0], k[1], k[2], (Uint8)(210 * (1 - e / (float)FLY_MS))}, 0);
        }
    }
    ui_put_rot(t_shears[s][shut], x, y, d, d, deg);
}

/* ---- the cabbage ------------------------------------------------------------------------------------------------- */
static int pips(int s)                          /* the rounds its bar shows: the last one once the cabbage is there */
{
    return G.p.won[s] - (phase == END && G.p.done == 1 + s && T - since < end_ms() + PRIZE_MS);
}

static void draw_cabbage(void)
{
    float x, y, d = 1.15f * V.q, deg = 0;
    int e = T - since, bites = 0;
    cj_at(&V, 0, CJ_W * 0.5f, CJ_H, &x, &y);
    if (phase == START) {                       /* it drops in last */
        float in = clampf((e - 1000) / 380.0f, 0, 1);
        if (in <= 0) return;
        d *= 1 + 1.2f * (1 - in) * (1 - in);
        deg = 200 * (1 - in);
    }
    if (phase == PLAY)                          /* a goat is one rope away from it: it trembles */
        for (int s = 0; s < 2; s++)
            if (cj_need(&G.m, G.p.rope[s], NULL) == 1) {
                const uint8_t *c = CJ_SCARF[s];
                float b = 0.5f + 0.5f * sinf(0.011f * (T % 100000));
                pzk_dot(x, y, 2.0f * V.q, 0.7f * V.q, (pzk_rgba){c[0], c[1], c[2], (Uint8)(90 + 110 * b)}, 0);
                deg = 8 * sinf(0.045f * (T % 100000));
            }
    if (phase == END) {
        int w = G.p.done - 1, eat = e - CJ_WALK, up;
        if (!G.p.stuck && eat > 150) bites = eat > 730 ? 3 : 1 + (eat - 150) / 290;
        float f = clampf((e - end_ms()) / (float)PRIZE_MS, 0, 1), px, py, pd;
        if (f >= 1) return;
        if (f > 0) {
            box b = ui_bar_box(w, &up), to = ui_bar_win_at(b, CJ_ROUNDS, G.p.won[w] - 1);
            px = to.x, py = to.y, pd = to.w;
            if (up) { px = 2 * b.x + b.w - px; py = 2 * b.y + b.h - py; }
            f = ui_ease(f);
            x += (px - x) * f;
            y += (py - y) * f;
            d = d + (pd - d) * f + 0.9f * V.q * sinf(ART_PI * f);
            deg = 360 * f;
            bites = 0;                          /* (another one) */
        } else if (eat > 0 && !G.p.stuck) {     /* crumbs of leaf */
            for (int i = 0; i < 10; i++) {
                int k = eat - 150 - 290 * (i % 3);
                if (k < 0 || k > 420) continue;
                float a = 6.28f * art_hash(i, 4), g = k / 420.0f, r = (0.35f + 0.8f * g) * V.q;
                pzk_dot(x + r * cosf(a), y + r * sinf(a) + 0.5f * g * g * V.q, 0.13f * V.q, 0, (pzk_rgba){150, 212, 90, (Uint8)(255 * (1 - g))}, 0);
            }
        }
    }
    ui_shadow_flat(x, y + 0.04f * d, 0.85f * d, 0.8f * d, 0.7f);
    ui_put_rot(t_cabbage[bites], x, y, d, d, deg);
}

/* ---- the end of a round ------------------------------------------------------------------------------------------ */
static void draw_gap(int s, int el)             /* a red thread of light through the ropes cut round the goat s */
{
    static const SDL_Color GLOW = {255, 84, 52, 230};
    static const pzk_rgba CORE = {255, 230, 196, 240};
    SDL_FPoint pt[POINTS];
    float bx[CJ_ROPES + 2], by[CJ_ROPES + 2];
    int n = gap.n, np = 0;
    if (el <= 0 || !n) return;
    for (int i = 0; i < n; i++) {
        cj_curve c = cj_lie(&V, &G.m, s, gap.rope[i]);
        cj_on(&c, 0.5f, &bx[i + 1], &by[i + 1]);
    }
    for (int e = 0; e < 2; e++) {               /* it goes on to the sides of the canyon */
        int r = gap.rope[e ? n - 1 : 0];
        cj_at(&V, s, e ? CJ_W - 12 : 12, (G.m.py[r][0] + G.m.py[r][1]) / 2.0f, &bx[e ? n + 1 : 0], &by[e ? n + 1 : 0]);
    }
    int bits = 8 * (n + 1), upto = (int)(clampf(el / (float)THREAD_MS, 0, 1) * bits);
    pt[np++] = (SDL_FPoint){bx[0], by[0]};
    for (int i = 1; i <= upto && np < POINTS; i++) {   /* a smooth line through them (Catmull and Rom's) */
        int k = (i - 1) / 8;
        float t = (i - 8 * k) / 8.0f, t2 = t * t, t3 = t2 * t;
        int a = k ? k - 1 : 0, b = k, c = k + 1, d = k + 2 > n + 1 ? n + 1 : k + 2;
#define ROM(v) (0.5f * (2 * v[b] + (v[c] - v[a]) * t + (2 * v[a] - 5 * v[b] + 4 * v[c] - v[d]) * t2 + \
                        (3 * v[b] - v[a] - 3 * v[c] + v[d]) * t3))
        pt[np++] = (SDL_FPoint){ROM(bx), ROM(by)};
#undef ROM
    }
    ribbon(pt, np, 0.8f * V.q, t_light, GLOW);
    for (int i = 1; i < np; i++)
        pzk_line(pt[i - 1].x, pt[i - 1].y, pt[i].x, pt[i].y, fmaxf(2, 0.055f * V.q), 1, CORE, 0);
}

static void draw_bridge(int s)                  /* the winner's way over, in gold */
{
    int by[CJ_NODES], q[CJ_NODES], head = 0, tail = 0;
    memset(by, -1, sizeof by);
    by[0] = CJ_ROPES;
    q[tail++] = 0;
    while (head < tail) {
        int v = q[head++];
        for (int r = 0; r < G.m.ropes; r++) {
            if (G.p.rope[s][r] != CJ_PLANKS || (G.m.a[r] != v && G.m.b[r] != v)) continue;
            int w = G.m.a[r] == v ? G.m.b[r] : G.m.a[r];
            if (by[w] < 0) { by[w] = r; q[tail++] = w; }
        }
    }
    float a = clampf((T - since - LAY_MS) / 500.0f, 0, 1);
    for (int v = 1; v && by[v] >= 0; v = G.m.a[by[v]] == v ? G.m.b[by[v]] : G.m.a[by[v]]) {
        cj_curve c = sway(s, by[v]);
        light(&c, 0, 1, 0.9f * V.q, (SDL_Color){255, 206, 70, (Uint8)(230 * a)});
    }
}

/* ---- the hand that shows ----------------------------------------------------------------------------------------- */
static int best_rope(int s, int planks)         /* on s's shortest way: the one to plank next; or one to cut, further on */
{
    uint8_t on[CJ_ROPES];
    uint32_t in = cj_walk(&G.m, G.p.rope[s]);
    int best = -1, top = 1 << 30;
    cj_need(&G.m, G.p.rope[s], on);
    for (int r = 0; r < G.m.ropes; r++) {
        int next = (in >> G.m.a[r] & 1) != (in >> G.m.b[r] & 1);
        if (!on[r] || (planks && !next)) continue;
        int off = abs(G.m.px[r][0] + G.m.px[r][1] - CJ_W);
        if (off < top) { top = off; best = r; }
    }
    return best;
}

static void pale_shears(int s, int r, float a, int shut)
{
    float x, y, d = SHEARS * V.q;
    middle(!s, r, &x, &y);
    SDL_SetTextureAlphaMod(t_shears[s][shut], (Uint8)(255 * clampf(a, 0, 1)));
    ui_put_rot(t_shears[s][shut], x, y, d, d, ui_upside(s) ? 180 : 0);
    SDL_SetTextureAlphaMod(t_shears[s][shut], 255);
}

static void show_how(void)
{
    enum { CYCLE = 2900 };
    int can = phase == PLAY && !nfing && people() && queued[0] < 0 && queued[1] < 0, rested = 1, built = 0;
    for (int s = 0; s < 2; s++) {
        if (person(s) && G.p.rest[s] > 0) rested = 0;
        for (int i = 0; i < G.n; i++) built += person(s) && G.log[i].who == s && !(G.log[i].move & CJ_CUT);
    }
    int cutting = built && !gh_known(&hint[1]) && (people() == 2 || bot_cut());   /* (once its shears were seen) */
    int a = gh_ms(&hint[0], can && rested && !cutting), b = gh_ms(&hint[1], can && cutting), ms = cutting ? b : a;
    if (ms < 0) return;
    ms %= CYCLE;
    for (int s = 0; s < 2; s++) {
        if (!person(s)) continue;
        float deg = ui_upside(s) ? 180 : 0, size = 1.9f * V.q, x, y;
        int h = cutting ? !s : s, r = best_rope(h, !cutting);
        if (r < 0) continue;
        float show = 0.7f * (1 - gh_go(ms, 2300, 2700));
        middle(h, r, &x, &y);
        if (cutting && people() == 2) {         /* a slash across it */
            cj_curve c = sway(h, r);
            float dx = c.x[2] - c.x[0], dy = c.y[2] - c.y[0], l = hypotf(dx, dy) + 1, go = 1.6f * (gh_go(ms, GH_TAP, GH_TAP + 420) - 0.5f);
            if (ms > GH_TAP + 210) pale_shears(s, r, show, 1);
            gh_draw(x - dy / l * go * V.q, y + dx / l * go * V.q, size, gh_go(ms, GH_TAP - 100, GH_TAP) * (1 - gh_go(ms, 1200, 1300)),
                    gh_go(ms, 0, 400) * (1 - gh_go(ms, 1600, 2000)), deg);
            continue;
        }
        if (ms > GH_TAP) {
            if (cutting) pale_shears(s, r, show, ms > GH_TAP + 160);
            else draw_planks(s, r, clampf((ms - GH_TAP) / 420.0f, 0, 1), near_end(s, r), show);
        }
        gh_tap(x, y, size, ms, deg);
    }
}

/* ---- the board --------------------------------------------------------------------------------------------------- */
static void draw(void)
{
    advance();
    make_pictures();
    ui_animate();                               /* the wind, the time */
    ui_put(t_board, V.x0 - fr, V.y0 - fr, V.w + 2 * fr, V.h + 2 * fr);
    SDL_Rect clip = {(int)V.x0, (int)V.y0, (int)V.w, (int)V.h};
    SDL_RenderSetClipRect(ui.r, &clip);
    float strung = phase == START ? (T - since - 100) / 1250.0f : 2;
    for (int h = 0; h < 2; h++) {
        uint32_t in = cj_walk(&G.m, G.p.rope[h]);
        for (int r = 0; r < G.m.ropes; r++) {   /* what is gone hangs lowest, the planks lie on top */
            int e = T - rope_t[h][r];
            if (G.p.rope[h][r] != CJ_GONE) continue;
            if (e < SNIP_MS) { cj_curve c = sway(h, r); strip(&c, 0, 1, (float)strand_w(), 0, t_strand, PLAIN); }
            else draw_ends(h, r, clampf((e - SNIP_MS) / (float)FALL_MS, 0, 1), e - SNIP_MS);
        }
        /* the ropes its goat can walk to: lit while it waits for its person */
        float b = 0.5f + 0.5f * sinf(0.006f * (ui_ms() % 1000000));
        int mine = phase == PLAY && person(h) && G.p.rest[h] <= 0;
        for (int r = 0; r < G.m.ropes; r++) {
            if (G.p.rope[h][r] != CJ_BARE) continue;
            float t = strung < 1 ? ui_ease(clampf(3 * strung - 2 * art_hash(r, 21), 0, 1)) : 1;
            if (t <= 0) continue;
            cj_curve c = sway(h, r);
            const uint8_t *k = CJ_SCARF[h];
            if (felt(h, r)) light(&c, 0, 1, 0.95f * V.q, (SDL_Color){255, 220, 90, 235});
            else if (mine && (in >> G.m.a[r] & 1) != (in >> G.m.b[r] & 1))
                light(&c, 0, 1, 0.62f * V.q, (SDL_Color){(Uint8)(k[0] / 2 + 127), (Uint8)(k[1] / 2 + 127), (Uint8)(k[2] / 2 + 100), (Uint8)(105 + 90 * b)});
            strip(&c, 0, t, (float)strand_w() * (felt(h, r) ? 1.3f : 1), 0, t_strand, PLAIN);
        }
    }
    if (phase == END && !G.p.stuck) draw_bridge(G.p.done - 1);
    for (int h = 0; h < 2; h++)
        for (int r = 0; r < G.m.ropes; r++) {
            int e = T - rope_t[h][r], from = did[h].kind == 1 && did[h].rope == r && goat[h].n ? goat[h].back[goat[h].n - 1] : 0;
            if (G.p.rope[h][r] == CJ_PLANKS) draw_planks(h, r, clampf(e / (float)LAY_MS, 0, 1), from, 1);
        }
    for (int s = 0; s < 2; s++)                 /* what is to be done next */
        if (queued[s] >= 0 && !(queued[s] & CJ_CUT)) draw_planks(s, CJ_ROPE(queued[s]), 1, 0, 0.5f);
    if (phase == END && G.p.stuck) draw_gap(!(G.p.done - 1), T - since - FLY_MS);
    int won = phase == END ? G.p.done - 1 : -1;
    if (won >= 0 && T - since < end_ms()) draw_cabbage();
    draw_goat(won == 0);                        /* the winner on top */
    draw_goat(won != 0);
    for (int s = 0; s < 2; s++) {
        draw_shears(s);
        if (queued[s] >= 0 && queued[s] & CJ_CUT) pale_shears(s, CJ_ROPE(queued[s]), 0.6f, 0);
    }
    if (won < 0) draw_cabbage();
    if (phase == PLAY && !ui_over()) show_how();
    SDL_RenderSetClipRect(ui.r, NULL);
    if (won >= 0 && T - since >= end_ms()) draw_cabbage();   /* over the frame, to the bar */
}

/* ---- the fingers ------------------------------------------------------------------------------------------------- */
static int half_at(float x, float y)            /* whose half lies there; -1: off the board */
{
    float a = (x - V.x0) / V.w, b = 1 - (y - V.y0) / V.h, up = V.across ? a : b;
    if (a < 0 || a > 1 || b < 0 || b > 1) return -1;
    return (up > 0.5f) != V.flipped;
}

/* the nearest rope of a half, not too far: one to be planked now, or any bare one; else -1 */
static int rope_near(int h, int planks, float x, float y)
{
    float top = fmaxf(0.85f * V.q, 0.45f * ui.unit);
    int best = -1;
    for (int r = 0; r < G.m.ropes; r++) {
        if (!cj_can(&G.p, &G.m, planks ? h : !h, planks ? r : r | CJ_CUT)) continue;
        cj_curve c = cj_lie(&V, &G.m, h, r);
        float ax = c.x[0], ay = c.y[0], bx, by;
        for (int i = 1; i <= 8; i++) {
            cj_on(&c, i / 8.0f, &bx, &by);
            float d = pzk_seg_dist(x, y, ax, ay, bx, by);
            if (d < top) { top = d; best = r; }
            ax = bx;
            ay = by;
        }
    }
    return best;
}

static float aside(float ax, float ay, float bx, float by, float x, float y) { return (bx - ax) * (y - ay) - (by - ay) * (x - ax); }

static int slashed(int h, float x0, float y0, float x1, float y1)   /* the bare rope this stroke goes across; -1 */
{
    for (int r = 0; r < G.m.ropes; r++) {
        if (G.p.rope[h][r] != CJ_BARE) continue;
        cj_curve c = cj_lie(&V, &G.m, h, r);
        float ax = c.x[0], ay = c.y[0], bx, by;
        for (int i = 1; i <= 8; i++) {
            cj_on(&c, i / 8.0f, &bx, &by);
            if ((aside(x0, y0, x1, y1, ax, ay) > 0) != (aside(x0, y0, x1, y1, bx, by) > 0) &&
                (aside(ax, ay, bx, by, x0, y0) > 0) != (aside(ax, ay, bx, by, x1, y1) > 0)) return r;
            ax = bx;
            ay = by;
        }
    }
    return -1;
}

static void finger(int id, int what, float x, float y)
{
    int i = 0;
    if (ui_replaying()) return;
    while (i < nfing && fing[i].id != id) i++;
    if (what == FINGER_DOWN) {
        int h = half_at(x, y);
        if (i < nfing || nfing >= FINGERS || h < 0 || phase == END || !people()) return;
        nfing++;
        fing[i].id = id;
        fing[i].half = h;
        fing[i].slid = fing[i].spent = 0;
        fing[i].x0 = fing[i].x = x;
        fing[i].y0 = fing[i].y = y;
        fing[i].rope = rope_near(h, person(h), x, y);
        if (fing[i].rope < 0) ui_sound_soft(SND_DENY, 0.5f);
        else cj_sound(CJ_SND_PLUCK, 0.22f, tone(fing[i].rope), 0);
        return;
    }
    if (i >= nfing) return;
    int h = fing[i].half, planks = person(h);
    fing[i].x = x;
    fing[i].y = y;
    if (hypotf(x - fing[i].x0, y - fing[i].y0) > 0.7f * V.q) fing[i].slid = 1;
    if (fing[i].slid && person(!h) && !fing[i].spent) {   /* a slash */
        int r = slashed(h, fing[i].x0, fing[i].y0, x, y);
        if (r >= 0) {
            fing[i].spent = 1;
            order(!h, r | CJ_CUT);
        } else if (planks) fing[i].rope = -1;
    } else if (!fing[i].spent) fing[i].rope = rope_near(h, planks, x, y);   /* it slides to another one */
    if (what != FINGER_UP) return;
    int r = fing[i].spent ? -1 : fing[i].rope;
    fing[i] = fing[--nfing];
    if (r >= 0) order(planks ? h : !h, planks ? r : r | CJ_CUT);
}

static void press(float x, float y) { finger(-1, FINGER_DOWN, x, y); }
static void motion(float x, float y) { finger(-1, FINGER_MOVE, x, y); }
static void release(float x, float y) { finger(-1, FINGER_UP, x, y); }

/* ---- the shell's pictures ---------------------------------------------------------------------------------------- */
static void bar(int player, box b) { ui_bar_wins(b, t_cabbage[0], pips(player), CJ_ROUNDS); }   /* a cabbage a round */

static void token(int player, int size, uint8_t *rgba) { cj_paint_goat(player, size, rgba); }

/* the picker's cards: a map of each size, a round begun; the menu's, from close: both goats nearly there, a rope of the
 * one's way being cut */
static void thumb(int variant, int size, uint8_t *rgba)
{
    int menu = variant < 0, f = (int)fmaxf(2, 0.045f * size), S = size - 2 * f;
    cj_map *m = malloc(sizeof *m);
    uint8_t *in = malloc((size_t)S * S * 4), *pic = malloc((size_t)size * size * 4);
    if (m && in && pic) {
        uint8_t st[2][CJ_ROPES] = {{0}};
        int at[2] = {0, 0}, cut = -1;
        cj_view v = {0, -0.09f * S, (float)S, 1.18f * S, 0, 0, 0};
        cj_deal(m, menu ? 0 : variant, 3);
        if (menu) {                             /* a pillar by the meadow, near the middle: its ropes from below planked */
            v = (cj_view){-0.32f * S, -0.73f * S, 1.64f * S, 2.46f * S, 0, 0, 0};
            int t = 2;
            for (int i = 2; i < m->nodes; i++)
                if (abs(m->x[i] - CJ_W / 2) + 2 * abs(m->y[i] - 530) < abs(m->x[t] - CJ_W / 2) + 2 * abs(m->y[t] - 530)) t = i;
            for (int r = 0; r < m->ropes; r++) {
                int o = m->a[r] == t ? m->b[r] : m->b[r] == t ? m->a[r] : -1;
                if (o < 0) continue;
                if (o == 1) { if (cut < 0) { cut = r; st[1][r] = CJ_GONE; } }
                else if (m->y[o] < m->y[t]) st[0][r] = st[1][r] = CJ_PLANKS;
            }
            at[0] = at[1] = t;
        }
        for (int k = 0; !menu && k < 2; k++) {  /* a rope or two of each way planked */
            uint8_t on[CJ_ROPES];
            for (int s = 0; s < 2 - k; s++) {
                uint32_t reach = cj_walk(m, st[s]);
                cj_need(m, st[s], on);
                for (int r = 0; r < m->ropes; r++)
                    if (on[r] && (reach >> m->a[r] & 1) != (reach >> m->b[r] & 1)) {
                        st[s][r] = CJ_PLANKS;
                        at[s] = reach >> m->a[r] & 1 ? m->b[r] : m->a[r];
                        break;
                    }
            }
        }
        cj_view_fit(&v);
        art_plank(S, S, f, rgba);
        art_plank(S - 2, S - 2, 1, in);
        cj_paint_canyon(in, S, S, &v, m);
        for (int pass = 0; pass < 3; pass++)
            for (int s = 0; s < 2; s++)
                for (int r = 0; r < m->ropes; r++)
                    if (st[s][r] == (pass == 0 ? CJ_GONE : pass == 1 ? CJ_BARE : CJ_PLANKS)) cj_paint_rope(in, S, S, &v, m, s, r, st[s][r]);
        float x, y;
        int d = (int)((menu ? 1.5f : 1.35f) * v.q);
        cj_paint_cabbage(0, d, pic);
        cj_at(&v, 0, CJ_W * 0.5f, CJ_H, &x, &y);
        art_flat_put(in, S, S, pic, d, x, y);
        for (int s = 0; s < 2; s++) {
            d = (int)((menu ? 1.7f : 1.25f) * v.q);
            cj_paint_goat(s, d, pic);
            cj_at(&v, s, at[s] ? m->x[at[s]] : CJ_W * 0.5f, at[s] ? m->y[at[s]] - 25 * menu : 60, &x, &y);
            art_flat_put(in, S, S, pic, d, x, y);
        }
        if (menu && cut >= 0) {
            cj_curve c = cj_lie(&v, m, 1, cut);
            cj_on(&c, 0.55f, &x, &y);
            d = (int)(1.5f * v.q);
            cj_paint_shears(0, 0, d, pic);
            art_flat_put(in, S, S, pic, d, x, y);
        }
        art_blend(rgba, size, size, in, S, S, f, f);
    }
    free(m);
    free(in);
    free(pic);
}

static const game cutjoin_game = {
    .id = "cutjoin", .order = 86, .variants = CJ_SIZES, .fill = 1,
    .thumb = thumb, .token = token, .start = start, .layout = layout, .draw = draw,
    .press = press, .motion = motion, .release = release, .finger = finger, .turn = turn, .status = status,
    .bar = bar, .script = script, .busy = busy, .snapshot = snapshot,
};
REGISTER_GAME(cutjoin_game)
