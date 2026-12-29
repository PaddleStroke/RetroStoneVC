/*
 * Midnight Mackerel (alleycats) in RetroStone Board: two tomcats, one fish market (the rules and the notation:
 * alleycats_rules.c, alleycats.h; the pictures and the voices: alleycats_art.c; the bot: alleycats_bot.c).
 * The market fills the room, seen from the side of whoever holds the device: his doorstep below. By it the table: a
 * card a step for each cat, the paw and the box to plan a shove and a hiding, the tick.
 * Planning: a tap on a sign in the market, one square away a run, two a jump; the ghost goes there, the signs with it. A
 * tap on a card made takes the plan back to it, undo the last step; the tick gives the plan.
 * Secrets: a plan is on the screen only while its player makes it: the tick wipes it (G keeps it, draw() never reads
 * G.plan), the other sees the backs of three cards. Every step planned sounds the same. The second player sees the
 * night with the first, then plans first: the device changes hands once a round (ac_turn). Against the bots nobody
 * waits: they plan while the people do (alleycats_bot.c).
 * The night (show): a step at a time, both cards turned over together, then paws, then feet, then fish: each in its
 * own time (beats), all of it worked out from the clock and the round's log, so it can be shown again (the two
 * arrows). A card whose step came to nothing is crossed out as it happens. A tap goes on to the next step.
 * Until a person has given one plan, a hand shows the next tap of it (ghosthand.h): a sign towards a mackerel, or home
 * with one, three times, then the tick.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "games/alleycats.h"
#include "games/alleycats_art.h"
#include "games/ghosthand.h"
#include "shell.h"

#define CAT 1.18f                               /* a cat's picture, in squares */
#define FISH_D 0.62f
#define TURN_MS 240                             /* a card turned over */
#define READ_MS 640                             /* the cards read, from their turning */
#define HIT_MS 190                              /* a paw on its way */
#define FLY_MS 430                              /* a cat thrown */
#define HOME_MS 560                             /* a fish to its player's bar */

static ac_game G;
static const ac_pos *P = &G.pos;

static struct {                                 /* the plan being made: never drawn once it is given */
    int who, round, n;
    uint8_t act[AC_STEPS];
    ac_pos at[AC_STEPS + 1];                    /* the ghost after each step */
} D = {.who = -1};

static struct {
    Uint32 t0, end;                             /* the round shown from t0 on, over at end */
    ac_pos at[AC_STEPS + 1];                    /* before each step, and after the last */
    uint32_t heard[AC_STEPS];
} S;

static struct {
    float x, y, c;                              /* the squares' corner, a square */
    int fr, bw, bh, bx, by, side;               /* the picture; side: the table beside it, not below */
    float tx, ty;                               /* the table's corner */
} T;
static int me;                                  /* the cat whose doorstep is below */
static SDL_Texture *t_market[2], *t_cat[2][ACA_POSES], *t_pic[ACA_SIGN + AC_ACTS], *t_card[2][2], *t_fish[2], *t_head[2];
static int made_c, made_v = -1, made_small, made_head;
static struct { int on, far; float x0, y0, x, y; } drag;   /* the ghost under the finger; far: on its way */

/* ---- the round's times ---------------------------------------------------------------------------------------------- */
typedef struct { int turn, paws, feet, feed, end; } beats;

static beats beats_of(int k)
{
    beats b = {0};
    for (int i = 0; i <= k; i++) {
        const ac_step *l = &G.log[i];
        int w = l->what[0] | l->what[1], acts = 0;
        b.turn = b.end + 90;
        b.paws = b.turn + READ_MS;
        for (int q = 0; q < 2; q++)
            if (!(l->what[q] & AC_LOST)) acts |= l->act[q] == AC_SHOVE ? 1 : l->act[q] == AC_HIDE ? 2 : 0;
        b.feet = b.paws + (w & (AC_HIT | AC_BOXED) ? HIT_MS + FLY_MS + 130 : acts & 1 ? 430 : acts & 2 ? 300 : 0);
        int moved = 0;
        for (int q = 0; q < 2; q++)
            if (!(l->what[q] & (AC_LOST | AC_SHOVED)) && l->act[q] >= AC_RUN && l->act[q] < AC_SHOVE)
                moved |= AC_IS_JUMP(l->act[q]) ? 2 : 1;
        b.feed = b.feet + (moved & 2 ? 560 : moved ? 430 : 0) + (w & (AC_BUMPED | AC_BLOCKED) ? 120 : 0);
        b.end = b.feed + (w & AC_HOME ? HOME_MS + 200 : w & AC_TOOK ? 260 : 0) + (w & (AC_SHOVED | AC_BOXED | AC_BUMPED) ? 260 : 130);
    }
    return b;
}

static int showing(void) { return ui_ms() < S.end; }
static int busy(void) { return showing(); }

/* the step on the screen (G.steps: the night played out), the time in the round */
static int step_at(int *t)
{
    *t = (int)(ui_ms() - S.t0);
    if (!showing()) return G.steps;
    for (int k = 0; k < G.steps; k++)
        if (*t < beats_of(k).end) return k;
    return G.steps - 1;                         /* (the rest after the last) */
}

static void show(void)                          /* the last round, from its start */
{
    if (!G.round) return;
    S.at[0] = G.was;
    for (int k = 0; k < G.steps; k++) {
        S.at[k + 1] = S.at[k];
        ac_play_step(&G.map, &S.at[k + 1], G.did[0][k], G.did[1][k], NULL);
    }
    memset(S.heard, 0, sizeof S.heard);
    S.t0 = ui_ms();
    S.end = S.t0 + (Uint32)beats_of(G.steps - 1).end + 380;
    ui_animate();
}

static void hurry(void)                         /* a tap: on to the next step */
{
    int t, k = step_at(&t), to = beats_of(k).end;
    if (to <= t) to = (int)(S.end - S.t0);
    S.t0 -= (Uint32)(to - t);
    S.end -= (Uint32)(to - t);
}

/* ---- the plan being made --------------------------------------------------------------------------------------------- */
static int bot_at(int q) { return ui_bot_seats() >> q & 1; }

static int planning(void)                       /* the viewer may plan now */
{
    int q = ui.viewer;
    return !G.over && !showing() && q >= 0 && q < 2 && !G.ready[q] && !bot_at(q) && !ui_handing();
}

static void draft_new(int q)
{
    memset(&D, 0, sizeof D);
    D.who = q;
    D.round = G.round;
    D.at[0] = *P;
    if (P->dizzy[q]) {                          /* his first step is lost: he can't choose it */
        D.at[1] = *P;
        ac_ghost(&G.map, &D.at[1], q, AC_NONE);
        D.n = 1;
    }
}

static void draft_sync(void)                    /* a new round, another player: a new plan */
{
    if (planning() && (D.who != ui.viewer || D.round != G.round)) draft_new(ui.viewer);
}

static int draft_first(void) { return D.who >= 0 && P->dizzy[D.who]; }   /* the first step that can be chosen */

static int draft_add(int act)                   /* 0: not allowed */
{
    if (D.n >= AC_STEPS) return 0;
    D.at[D.n + 1] = D.at[D.n];
    if (!ac_ghost(&G.map, &D.at[D.n + 1], D.who, act)) return 0;
    D.act[D.n++] = (uint8_t)act;
    ui_sound(SND_TAP);                          /* the same for all: the other player may hear it */
    return 1;
}

static void commit(int q, const uint8_t *plan)
{
    int round = G.round;
    if (!ac_commit(&G, q, plan)) { ui_sound(SND_DENY); return; }
    if (D.who == q) memset(&D, 0, sizeof D), D.who = -1, drag.on = 0;
    ui_sound(SND_PLACE);
    if (G.round != round) show();
    int next = ac_turn(&G, ui_bot_seats());
    if (next >= 0 && !bot_at(next)) ui_handoff(next);   /* (once the night has been seen: busy()) */
}

static int undoing;                             /* a step taken back since the last frame: the shell, seeing a bot that still
                                                 * plans, would go on to a person's move: one step is enough */

static int undo(void)
{
    draft_sync();
    if (undoing || !planning() || D.n <= draft_first()) return 0;
    D.n--;
    undoing = 1;
    return 1;
}

/* the bot (alleycats_bot.c) */
const ac_game *alleycats_live(void) { return &G; }

int alleycats_show(const char *move)
{
    int q;
    uint8_t plan[AC_STEPS];
    if (!ac_read(move, (int)strlen(move), &q, plan) || !ac_plan_ok(&G, q, plan)) return 0;
    commit(q, plan);
    return 1;
}

/* ---- the game ---------------------------------------------------------------------------------------------------------- */
static void start(int v)
{
    ac_new(&G, v);
    S.t0 = S.end = 0;
    D.who = -1;
    D.n = 0;
    drag.on = undoing = 0;
}

static int turn(void)
{
    int q = ac_turn(&G, ui_bot_seats());
    return q < 0 ? 0 : q;
}

static int status(void) { return !G.over ? GS_PLAY : G.over == 3 ? GS_DRAW : gs_win(G.over - 1); }

static int script(const char *s)
{
    int round = G.round, ok = ac_script(&G, s);
    D.who = -1;
    S.t0 = S.end = 0;
    if (G.round > round) show();                /* the last night played (--at) */
    if (!G.over && ui_bot_seats() != 3) ui_handoff(turn());
    return ok;
}

static int history(int i, char *move, int cap)
{
    if (move && cap >= AC_STEPS + 2 && i >= 0 && i < G.n) ac_write(G.act[i].seat, G.act[i].act, move);
    return G.n;
}

/* ---- the places -------------------------------------------------------------------------------------------------------- */
static void mid_of(int cell, float *x, float *y)
{
    if (me == 1) cell = AC_CELLS - 1 - cell;
    *x = cell % AC_W + 0.5f;
    *y = cell / AC_W + 0.5f;
}

static int cell_hit(float x, float y)           /* -1: none */
{
    float u = (x - T.x) / T.c, v = (y - T.y) / T.c;
    if (u < 0 || v < 0 || u >= AC_W || v >= AC_H) return -1;
    int c = (int)v * AC_W + (int)u;
    return me == 1 ? AC_CELLS - 1 - c : c;
}

static void way_of(int act, float *dx, float *dy)   /* a run's or a jump's way on the screen */
{
    static const float X[4] = {0, 1, 0, -1}, Y[4] = {-1, 0, 1, 0};
    int w = (AC_WAY(act) + 2 * me) & 3;
    *dx = X[w];
    *dy = Y[w];
}

/* the table's things: a cat's card for a step, his head, the buttons (0 the paw, 1 the box, 2 the tick) */
static void card_at(int q, int k, float *x, float *y)
{
    int mine = q == me;
    if (T.side) *x = T.tx + (mine ? 1.42f : 0.55f) * T.c, *y = T.ty + (1.22f + 0.9f * k) * T.c;
    else *x = T.tx + (1.04f + 0.8f * k) * T.c, *y = T.ty + (mine ? 1.31f : 0.43f) * T.c;
}

static void head_at(int q, float *x, float *y)
{
    int mine = q == me;
    if (T.side) *x = T.tx + (mine ? 1.42f : 0.55f) * T.c, *y = T.ty + 0.4f * T.c;
    else *x = T.tx + 0.32f * T.c, *y = T.ty + (mine ? 1.31f : 0.43f) * T.c;
}

static void button_at(int i, float *x, float *y, float *d)
{
    *d = (i == 2 ? 1.0f : 0.86f) * T.c;
    if (T.side) *x = T.tx + (i == 2 ? 0.985f : i ? 1.44f : 0.53f) * T.c, *y = T.ty + (i == 2 ? 5.1f : 4.07f) * T.c;
    else *x = T.tx + (i == 2 ? 4.72f : 3.68f) * T.c, *y = T.ty + (i == 2 ? 0.87f : i ? 1.32f : 0.42f) * T.c;
}

/* ---- the pictures' making ----------------------------------------------------------------------------------------------- */
static SDL_Texture *cat_tex(int q, int pose)
{
    int d = (int)(CAT * T.c);
    if (!t_cat[q][pose]) {
        aca_cat(q, pose, d, ui_buf(d, d));
        t_cat[q][pose] = ui_tex(d, d, ui_buf(d, d));
    }
    return t_cat[q][pose];
}

static SDL_Texture *pic(int kind)
{
    int d = (int)((kind >= ACA_SIGN ? 0.66f : kind == ACA_FISH ? FISH_D : 0.8f) * T.c);
    if (!t_pic[kind]) {
        aca_paint(kind, d, ui_buf(d, d));
        t_pic[kind] = ui_tex(d, d, ui_buf(d, d));
    }
    return t_pic[kind];
}

static SDL_Texture *card_tex(int q, int down)
{
    int w = (int)(0.72f * T.c), h = (int)(0.8f * T.c);
    if (!t_card[q][down]) {
        aca_card(q, down, w, h, ui_buf(w, h));
        t_card[q][down] = ui_tex(w, h, ui_buf(w, h));
    }
    return t_card[q][down];
}

static SDL_Texture *market(void)                /* the market from this side */
{
    if (!t_market[me]) {
        uint8_t *o = ui_buf(T.bw, T.bh);
        art_plank(T.bw - 2 * T.fr, T.bh - 2 * T.fr, T.fr, o);
        aca_market(&G.map, me, (float)T.fr, (float)T.fr, T.c, T.fr, T.fr, T.bw - T.fr, T.bh - T.fr, T.bw, T.bh, o);
        t_market[me] = ui_tex(T.bw, T.bh, o);
    }
    return t_market[me];
}

static void layout(box b)
{
    const float F = 0.14f;
    float w = AC_W + 2 * F, h = AC_H + 2 * F, below = fminf(b.w / w, b.h / (h + 1.84f)), beside = fminf(b.w / (w + 2.1f), b.h / h);
    me = ui_bottom() == 1;
    T.side = beside > below;
    T.c = floorf(fmaxf(12, T.side ? beside : below));
    T.fr = (int)fmaxf(3, F * T.c);
    T.bw = (int)(AC_W * T.c) + 2 * T.fr;
    T.bh = (int)(AC_H * T.c) + 2 * T.fr;
    float all = T.side ? T.bw + 2.1f * T.c : T.bw, tall = T.side ? T.bh : T.bh + 1.84f * T.c;
    T.bx = (int)(b.x + (b.w - all) / 2);
    T.by = (int)(b.y + (b.h - tall) / 2);
    T.x = (float)(T.bx + T.fr);
    T.y = (float)(T.by + T.fr);
    if (T.side) T.tx = T.bx + T.bw + 0.13f * T.c, T.ty = T.by + (T.bh - 5.65f * T.c) / 2;
    else T.tx = (float)T.bx, T.ty = T.by + T.bh + 0.1f * T.c;
    ui_board_used((float)T.bx, (float)T.by, all, tall);
    if (made_c != (int)T.c) {
        for (int q = 0; q < 2; q++) {
            for (int i = 0; i < ACA_POSES; i++) ui_free(&t_cat[q][i]);
            for (int i = 0; i < 2; i++) ui_free(&t_card[q][i]);
        }
        for (int i = 0; i < ACA_SIGN + AC_ACTS; i++) ui_free(&t_pic[i]);
    }
    if (made_c != (int)T.c || made_v != G.variant) ui_free(&t_market[0]), ui_free(&t_market[1]);
    made_c = (int)T.c;
    made_v = G.variant;
}

/* ---- drawing ------------------------------------------------------------------------------------------------------------- */
/* a picture centred on (x, y) of the market (squares), k times its size, turned, mirrored, faded */
static void put(SDL_Texture *t, float x, float y, float kx, float ky, float deg, int flip, float a)
{
    int w = 0, h = 0;
    if (!t || a <= 0) return;
    SDL_QueryTexture(t, NULL, NULL, &w, &h);
    SDL_SetTextureAlphaMod(t, (Uint8)(255 * clampf(a, 0, 1)));
    SDL_FRect r = {T.x + x * T.c - kx * w / 2, T.y + y * T.c - ky * h / 2, kx * w, ky * h};
    SDL_RenderCopyExF(ui.r, t, NULL, &r, deg, NULL, flip ? SDL_FLIP_HORIZONTAL : SDL_FLIP_NONE);
    SDL_SetTextureAlphaMod(t, 255);
}

typedef struct {
    float x, y, lift, deg, kx, ky, a;           /* his square's middle; how high he is (squares) */
    int pose, flip, dizzy;
} look;

static float swell(float f) { return sinf(ART_PI * clampf(f, 0, 1)); }

static void mouth_of(const look *c, float *x, float *y)
{
    float mx, my;
    aca_mouth(c->pose, &mx, &my);
    if (c->pose == ACA_BACK) mx -= 0.13f, my += 0.1f;
    mx = (mx - 0.5f) * CAT * c->kx * (c->flip ? -1 : 1);
    my = (my - 0.5f) * CAT * c->ky;
    float r = c->deg * ART_PI / 180;
    *x = c->x + mx * cosf(r) - my * sinf(r);
    *y = c->y - 0.12f - c->lift + mx * sinf(r) + my * cosf(r);
}

static void draw_cat(int q, const look *c, int fish)
{
    float s = 0.86f * (1 - 0.45f * clampf(c->lift, 0, 1));
    ui_shadow_flat(T.x + c->x * T.c, T.y + (c->y + 0.36f) * T.c, s * T.c, 0.3f * s * T.c, 0.9f * c->a);
    if (fish && c->pose == ACA_BACK) {          /* past his ears */
        float x, y;
        mouth_of(c, &x, &y);
        put(pic(ACA_FISH), x, y, 0.95f, 0.95f, 0, c->flip, c->a);
    }
    put(cat_tex(q, c->pose), c->x, c->y - 0.12f - c->lift, c->kx, c->ky, c->deg, c->flip, c->a);
    if (fish && c->pose != ACA_BACK && c->pose != ACA_BOX) {
        float x, y;
        mouth_of(c, &x, &y);
        put(pic(ACA_FISH), x, y, 0.95f, 0.95f, c->deg + (c->flip ? 6 : -6), c->flip, c->a);
    }
    if (c->dizzy) {                             /* stars going round his head */
        float t = showing() ? ui_ms() / 260.0f : 0.6f;
        for (int i = 0; i < 3; i++) {
            float a = t + i * 2 * ART_PI / 3;
            put(pic(ACA_STAR), c->x + 0.36f * cosf(a), c->y - 0.6f - c->lift + 0.1f * sinf(a), 0.28f, 0.28f, 0, 0, c->a);
        }
    }
}

static look at_rest(const ac_pos *p, int q)
{
    look c = {.kx = 1, .ky = 1, .a = 1, .pose = p->dizzy[q] ? ACA_DAZED : ACA_SIT, .dizzy = p->dizzy[q], .flip = q};
    mid_of(p->cat[q], &c.x, &c.y);
    return c;
}

/* a cat's feet: the pose that goes a way, and the second one of its gait */
static void gait(look *c, float dx, float dy, int beat)
{
    if (fabsf(dx) > 0.01f) c->pose = beat & 1 ? ACA_SIDE2 : ACA_SIDE, c->flip = dx < 0;
    else c->pose = dy < 0 ? ACA_BACK : ACA_FRONT, c->flip = beat & 1;
}

/* a cat t ms into the round, in step k: all of what he does, from the log */
static look cat_at(int q, int k, int t)
{
    const ac_step *l = &G.log[k];
    beats b = beats_of(k);
    int w = l->what[q], act = l->act[q], o = !q;
    look c = at_rest(&S.at[k], q);
    float x1, y1, ox, oy, dx, dy;
    mid_of(l->to[q], &x1, &y1);
    mid_of(l->from[o], &ox, &oy);
    dx = ox - c.x, dy = oy - c.y;
    if (w & AC_LOST) c.pose = ACA_DAZED, c.dizzy = 1;
    int hit = t - b.paws - HIT_MS;              /* since a paw landed */
    if (!(w & AC_LOST) && act == AC_HIDE && t >= b.paws) {
        float f = clampf((t - b.paws) / 170.0f, 0, 1);
        c.pose = ACA_BOX;
        c.flip = 0;
        c.lift = 0.9f * (1 - f * f);
        if ((l->what[o] & AC_BOXED) && hit >= 0 && hit < 320) c.deg = 9 * sinf(hit / 26.0f) * (1 - hit / 320.0f);
    }
    if (!(w & AC_LOST) && act == AC_SHOVE && t >= b.paws && t < b.feet) {
        int real = w & (AC_HIT | AC_BOXED);
        float f = clampf((t - b.paws) / (float)HIT_MS, 0, 1), g = clampf((hit - 90) / 220.0f, 0, 1), go = f * f * (1 - ui_ease(g));
        if (!real) dx = ox == c.x ? (q ? -1 : 1) : ox > c.x ? 1 : -1, dy = 0;
        c.pose = ACA_SHOVE;
        c.flip = dx < 0 || (dx == 0 && q);
        if (dy != 0) c.deg = (dy < 0) != c.flip ? -48 : 48;
        c.x += dx * go * (real ? 0.36f : 0.2f);
        c.y += dy * go * 0.36f;
        if (hit > 330) c.pose = ACA_SIT, c.deg = 0, c.flip = q;
    }
    if ((w & AC_BOXED) && hit >= 60) {          /* he meant that for a cat: ow */
        float f = clampf((hit - 60) / 300.0f, 0, 1);
        mid_of(l->from[q], &c.x, &c.y);
        c.x += 0.36f * dx * (1 - f), c.y += 0.36f * dy * (1 - f);
        c.lift = 0.3f * swell(f);
        c.pose = ACA_DAZED, c.deg = 0, c.dizzy = 1, c.flip = dx < 0;
    }
    if ((w & AC_SHOVED) && hit >= 0) {
        float f = clampf(hit / (float)FLY_MS, 0, 1);
        mid_of(l->from[q], &c.x, &c.y);
        c.pose = ACA_DAZED;
        c.flip = dx > 0;
        if (w & AC_BRACED) {                    /* flat against the wall */
            float u = swell(hit / 260.0f);
            c.x -= 0.14f * dx * u, c.y -= 0.14f * dy * u;
            c.kx = 1 - 0.24f * u * fabsf(dx), c.ky = 1 - 0.24f * u * fabsf(dy);
            c.deg = 0;
        } else {
            c.x += (x1 - c.x) * (2 - f) * f, c.y += (y1 - c.y) * (2 - f) * f;
            c.lift = (dy < 0 ? 0.12f : 0.5f) * swell(f);   /* (down the screen: low, clear of the other) */
            c.deg = (dx > 0 || (dx == 0 && q) ? -360 : 360) * f;
        }
        return c;
    }
    if (t < b.feet) return c;
    float f = b.feed > b.feet ? clampf((t - b.feet) / (float)(b.feed - b.feet), 0, 1) : 1, e = ui_ease(f);   /* (1: no feet in it) */
    int beat = (t - b.feet) / 105, moves = !(w & AC_LOST) && act >= AC_RUN && act < AC_SHOVE;
    mid_of(l->from[q], &c.x, &c.y);
    if (moves && t < b.feed) {
        int far = AC_IS_JUMP(act) && !(w & AC_HEAVY);
        way_of(act, &dx, &dy);
        gait(&c, dx, dy, beat);
        if (far && dx != 0) c.pose = ACA_LEAP;
        if (w & (AC_BUMPED | AC_BLOCKED)) {     /* there, and back faster than he came */
            float reach = w & AC_BUMPED ? (far ? 1.45f : 0.62f) : far ? 0.7f : 0.36f, g = f < 0.5f ? ui_ease(f * 2) : 1 - ui_ease(f * 2 - 1);
            c.x += dx * reach * g, c.y += dy * reach * g;
            c.lift = far ? 0.75f * swell(f) : f < 0.5f ? 0 : 0.22f * swell(f * 2 - 1);
            if (f >= 0.5f) c.pose = ACA_DAZED, c.deg = 0;
            return c;
        }
        c.x += (x1 - c.x) * e, c.y += (y1 - c.y) * e;
        c.lift = far ? 0.8f * swell(f) : 0.07f * fabsf(sinf(f * 3 * ART_PI));
        if (far) c.kx = c.ky = 1 + 0.14f * swell(f);
    } else {
        c.x += (x1 - c.x) * e, c.y += (y1 - c.y) * e;   /* (still, or run past: pushed over) */
        if (moves) c.pose = ACA_SIT, c.flip = q;
    }
    if (l->to[q] == l->from[o] && l->to[o] == l->from[q]) {   /* they pass each other */
        float sx = x1 - ox, u = 0.26f * swell(f) * (q ? -1 : 1);
        mid_of(l->from[q], &ox, &oy);
        sx = x1 - ox;
        if (fabsf(sx) > 0.01f) c.y += u;
        else c.x += u;
    }
    if (t >= b.feed && (w & AC_HOME)) {
        c.pose = ACA_HAPPY;
        c.lift = 0.16f * fabsf(sinf((t - b.feed) / 130.0f)) * (t < b.end);
    }
    return c;
}

/* a fish going from one place to another, tossed */
static void draw_toss(float x0, float y0, float x1, float y1, float f, float high, float deg)
{
    put(pic(ACA_FISH), x0 + (x1 - x0) * f, y0 + (y1 - y0) * f - high * swell(f), 1, 1, deg * f, 0, 1);
}

static void draw_lying(const ac_pos *p, int i, const ac_pos *cats, int among)   /* the among-th on its square */
{
    float x, y;
    if (p->fish[i] >= AC_CELLS) return;
    mid_of(p->fish[i], &x, &y);
    int under = cats && (cats->cat[0] == p->fish[i] || cats->cat[1] == p->fish[i]);
    put(pic(ACA_FISH), x + 0.1f * among, y + 0.03f + 0.13f * among + (under ? 0.3f : 0), 1, 1, among ? 24 : -8, 0, 1);
}

static int among(const ac_pos *p, int i)
{
    int n = 0;
    for (int j = 0; j < i; j++) n += p->fish[j] == p->fish[i];
    return n;
}

static void play_at(int k, int id, int t, int when, int s, float volume, float pitch)   /* a sound of step k, once */
{
    if (t < when || (S.heard[k] >> id & 1)) return;
    S.heard[k] |= 1u << id;
    if (t < when + 200 && !ui_replaying()) aca_sound(s, volume, pitch, 0);
}

static void sounds(int k, int t)
{
    static const float PITCH[2] = {0.86f, 1.18f};
    const ac_step *l = &G.log[k];
    beats b = beats_of(k);
    play_at(k, 0, t, b.turn, ACS_CARD, 0.7f, 1);
    for (int q = 0; q < 2; q++) {
        int w = l->what[q], a = l->act[q], id = 1 + 8 * q, lost = w & AC_LOST, moves = !(w & (AC_LOST | AC_SHOVED)) && a >= AC_RUN && a < AC_SHOVE;
        if (!lost && a == AC_SHOVE) {
            play_at(k, id, t, b.paws + 60, ACS_SWIPE, 0.6f, PITCH[q]);
            if (w & AC_HIT) play_at(k, id + 1, t, b.paws + HIT_MS, ACS_THWACK, 0.8f, 1);
            if (w & AC_BOXED) play_at(k, id + 1, t, b.paws + HIT_MS, ACS_BOX, 0.9f, 1);
        }
        if (!lost && a == AC_HIDE) play_at(k, id, t, b.paws + 150, ACS_BOX, 0.35f, 1.3f);
        if (w & (AC_SHOVED | AC_BOXED)) play_at(k, id + 2, t, b.paws + HIT_MS + 60, ACS_YOWL, 0.6f, PITCH[q]);
        if (moves) {
            int far = AC_IS_JUMP(a) && !(w & AC_HEAVY), stop = w & (AC_BUMPED | AC_BLOCKED);
            play_at(k, id + 3, t, b.feet, far ? ACS_LEAP : ACS_PATTER, 0.6f, PITCH[q]);
            if (stop) play_at(k, w & AC_BUMPED ? 20 : id + 4, t, (b.feet + b.feed) / 2, ACS_BUMP, 0.8f, 1);
            else if (far) play_at(k, id + 4, t, b.feed - 30, ACS_LAND, 0.6f, PITCH[q]);
        }
        if (w & AC_TOOK) play_at(k, id + 5, t, b.feed, ACS_FISH, 0.7f, 1);
        if (w & AC_HOME) {
            play_at(k, id + 6, t, b.feed, ACS_HOME, 0.7f, 1);
            play_at(k, id + 7, t, b.feed + 180, ACS_MEOW, 0.65f, PITCH[q]);
        }
    }
}

static void draw_night(int k, int t)            /* the round shown: step k, t ms into the round */
{
    const ac_step *l = &G.log[k];
    const ac_pos *p = &S.at[k], *n = &S.at[k + 1];
    beats b = beats_of(k);
    look c[2] = {cat_at(0, k, t), cat_at(1, k, t)};
    int hit = t - b.paws - HIT_MS, fed = t >= b.feed, fish[2] = {0, 0};
    sounds(k, t);
    for (int i = 0; i < AC_FISH; i++) {         /* the fish on the ground, and who holds one */
        int f = fed ? n->fish[i] : p->fish[i];
        for (int q = 0; q < 2; q++)
            if (p->fish[i] == AC_IN_MOUTH0 + q && (l->what[q] & AC_DROPPED) && hit >= 0) f = l->from[q];
        if (f == AC_IN_MOUTH0 || f == AC_IN_MOUTH1) {
            int q = f - AC_IN_MOUTH0;
            if (!fed || p->fish[i] == f || t >= b.feed + 170) fish[q] = 1;
        } else if (f < AC_CELLS && (p->fish[i] < AC_CELLS || hit >= 330)) {
            ac_pos a = *(fed ? n : p);
            a.fish[i] = (uint8_t)f;
            draw_lying(&a, i, NULL, among(&a, i));
        }
    }
    if (l->act[0] == AC_NONE && l->act[1] == AC_NONE) hit = -1;
    int first = c[0].y > c[1].y;                /* the nearer one last */
    draw_cat(first, &c[first], fish[first]);
    draw_cat(!first, &c[!first], fish[!first]);
    for (int i = 0; i < AC_FISH; i++) {         /* those in the air */
        float x, y, x1, y1;
        for (int q = 0; q < 2; q++) {
            if (p->fish[i] == AC_IN_MOUTH0 + q && (l->what[q] & AC_DROPPED) && hit >= 0 && hit < 330) {
                mid_of(l->from[q], &x, &y);
                draw_toss(x, y - 0.1f, x, y + 0.03f, hit / 330.0f, 0.95f, 352);
            }
            if (fed && p->fish[i] < AC_CELLS && n->fish[i] == AC_IN_MOUTH0 + q && t < b.feed + 170) {
                mid_of(p->fish[i], &x, &y);
                mouth_of(&c[q], &x1, &y1);
                draw_toss(x, y, x1, y1, (t - b.feed) / 170.0f, 0.12f, 0);
            }
            if (fed && n->fish[i] == AC_AT_HOME0 + q && p->fish[i] != n->fish[i] && t < b.feed + HOME_MS) {
                box to = ui_bar_box(q, NULL);
                mouth_of(&c[q], &x, &y);
                x1 = (to.x + (p->score[q] + 0.5f) * made_small * 1.02f - T.x) / T.c, y1 = (to.y + to.h / 2 - T.y) / T.c;
                draw_toss(x, y, x1, y1, ui_ease((t - b.feed) / (float)HOME_MS), 0.6f, 360);
            }
        }
    }
    for (int q = 0; q < 2; q++) {               /* the knocks */
        int w = l->what[q], a = l->act[q];
        float x, y, x1, y1, dx, dy;
        mid_of(l->from[q], &x, &y);
        mid_of(l->from[!q], &x1, &y1);
        if ((w & (AC_HIT | AC_BOXED)) && hit >= 0 && hit < 240) {
            float g = hit / 240.0f;
            put(pic(ACA_BURST), x + 0.62f * (x1 - x), y + 0.62f * (y1 - y) - 0.15f, 0.7f + 0.5f * g, 0.7f + 0.5f * g, 20 * g, q, 1 - g * g);
        }
        if (!(w & AC_LOST) && a == AC_SHOVE && hit > -80 && hit < 170) {
            int left = w & AC_MISSED ? c[q].flip : x1 < x;
            float deg = (w & AC_MISSED) || x1 != x ? 0 : y1 < y ? -90 : 90, g = (hit + 80) / 250.0f;
            if (w & AC_MISSED) x1 = x + (left ? -1 : 1), y1 = y;
            put(pic(ACA_SWIPE), x + 0.72f * (x1 - x), y + 0.72f * (y1 - y) - 0.1f, 1, 1, deg, left && deg == 0, 1 - g);
        }
        if (w & (AC_BUMPED | AC_BLOCKED)) {
            int m = t - (b.feet + b.feed) / 2;
            int far = AC_IS_JUMP(a) && !(w & AC_HEAVY);
            way_of(a, &dx, &dy);
            float r = w & AC_BUMPED ? (far ? 1.9f : 0.95f) : far ? 1.1f : 0.7f, g = m / 260.0f;
            if (m >= 0 && m < 260) put(pic(ACA_BURST), x + r * dx, y + r * dy - 0.12f, 0.7f + 0.5f * g, 0.7f + 0.5f * g, 20 * g, q, 1 - g * g);
        }
    }
}

/* ---- the plan's drawing ---------------------------------------------------------------------------------------------------- */
static void put_sign(int act, float x, float y, float kx, float ky, float a)   /* a step's sign, its way as on the screen */
{
    int turned = AC_IS_RUN(act) || AC_IS_JUMP(act) ? (AC_WAY(act) + 2 * me) & 3 : 0;
    act = AC_IS_RUN(act) ? AC_RUN : AC_IS_JUMP(act) ? AC_JUMP : act;
    put(pic(ACA_SIGN + act), x, y, turned & 1 ? ky : kx, turned & 1 ? kx : ky, 90.0f * turned, 0, a);
}

static void draw_targets(void)                  /* where the ghost can go: the step's sign on a light disc */
{
    if (D.n >= AC_STEPS) return;
    for (int a = AC_RUN; a < AC_SHOVE; a++) {
        ac_pos g = D.at[D.n];
        float x, y;
        if (!ac_ghost(&G.map, &g, D.who, a)) continue;
        mid_of(g.cat[D.who], &x, &y);
        put(pic(ACA_DISC), x, y, 0.72f, 0.72f, 0, 0, 0.42f);
        put_sign(a, x, y, 0.62f, 0.62f, 0.95f);
    }
}

static void draw_trail(void)                    /* paw prints for a run, a hop's arc for a jump */
{
    for (int i = 0; i < D.n; i++) {
        float x0, y0, x1, y1;
        int from = D.at[i].cat[D.who], to = D.at[i + 1].cat[D.who], n = AC_IS_JUMP(D.act[i]) ? 6 : 3;
        if (from == to) continue;
        mid_of(from, &x0, &y0);
        mid_of(to, &x1, &y1);
        float deg = atan2f(y1 - y0, x1 - x0) * 180 / ART_PI + 90, hop = AC_IS_JUMP(D.act[i]) ? 0.5f : 0;
        for (int j = 1; j <= n; j++) {
            float f = (j - 0.25f) / (n + 0.5f), s = hop > 0 ? 0 : j & 1 ? 0.07f : -0.07f, r = deg * ART_PI / 180;
            float x = x0 + (x1 - x0) * f + s * cosf(r), y = y0 + (y1 - y0) * f + s * sinf(r) - hop * swell(f) * (x1 != x0);
            if (hop > 0) put(pic(ACA_DISC), x + hop * 0.5f * swell(f) * (x1 == x0), y, 0.13f, 0.13f, 0, 0, 0.9f);
            else put(pic(ACA_PAW), x, y, 0.24f, 0.24f, deg, 0, 0.9f);
        }
    }
}

static void draw_paws(void)                     /* the paw's reach: a swipe on each side of him */
{
    for (int i = 0; i < D.n; i++) {
        float x, y;
        if (D.act[i] != AC_SHOVE) continue;
        mid_of(D.at[i + 1].cat[D.who], &x, &y);
        for (int w = 0; w < 4; w++) {
            float dx = (float)(w == 0) - (w == 2), dy = (float)(w == 1) - (w == 3);
            if (x + dx < 0 || y + dy < 0 || x + dx > AC_W || y + dy > AC_H) continue;
            put(pic(ACA_SWIPE), x + 0.56f * dx, y + 0.56f * dy - 0.08f, 0.8f, 0.8f, 90.0f * w, 0, 0.95f);
        }
    }
}

/* a fish in the mouth (the ghost's too): his own doorstep calls, the fish hovering over it */
static void draw_way_home(const ac_pos *g, int q)
{
    float x, y, beat = 0.5f + 0.5f * sinf(ui_ms() / 280.0f);
    if (ac_mouth(g, q) < 0) return;
    mid_of(G.map.home[q], &x, &y);
    ui_mark_gold_a(T.x + x * T.c, T.y + y * T.c, 1.9f * T.c, 0.55f + 0.45f * beat);
    if (g->cat[q] != G.map.home[q] && P->cat[q] != G.map.home[q])
        put(pic(ACA_FISH), x, y - 0.3f - 0.1f * beat, 0.95f, 0.95f, -8, 0, 0.7f);
    ui_animate();
}

static void draw_market(void)
{
    ui_put(market(), (float)T.bx, (float)T.by, (float)T.bw, (float)T.bh);
    float f = G.map.rounds > 1 ? (G.round - (showing() ? 1 : 0)) / (float)(G.map.rounds - 1) : 0;   /* towards dawn */
    f = clampf(f, 0, 1);
    float iw = (float)(T.bw - 2 * T.fr), ih = (float)(T.bh - 2 * T.fr);
    if (f > 0.35f) ui_fill(T.x, T.y, iw, ih, 255, 176, 112, (Uint8)(74 * (f - 0.35f)));
}

static void draw_still(void)                    /* between two nights: the market as it is, and the plan being made */
{
    int plan = planning() && D.who == ui.viewer;
    for (int i = 0; i < AC_FISH; i++) draw_lying(P, i, P, among(P, i));
    if (plan) draw_way_home(&D.at[D.n], D.who), draw_targets(), draw_trail();
    look c[2] = {at_rest(P, 0), at_rest(P, 1)};
    if (G.over && G.over < 3) c[G.over - 1].pose = ACA_HAPPY, c[G.over - 1].dizzy = 0;
    int first = c[0].y > c[1].y;
    draw_cat(first, &c[first], ac_mouth(P, first) >= 0);
    draw_cat(!first, &c[!first], ac_mouth(P, !first) >= 0);
    int held = plan && drag.on && drag.far;
    if (!plan || (D.n <= draft_first() && !held)) return;
    const ac_pos *g = &D.at[D.n];
    int boxed = D.n && D.act[D.n - 1] == AC_HIDE && !held;
    if (held || boxed || g->cat[D.who] != P->cat[D.who]) {   /* the ghost at the end of the plan so far, or under the finger */
        look h = at_rest(g, D.who);
        if (held) h.x = (drag.x - T.x) / T.c, h.y = (drag.y - T.y) / T.c, h.pose = ACA_FRONT, h.lift = 0.15f;
        if (boxed) h.pose = ACA_BOX, h.flip = 0;
        h.a = boxed ? 0.8f : 0.62f;
        draw_cat(D.who, &h, ac_mouth(g, D.who) >= 0);
    }
    draw_paws();
    for (int i = 0; i < D.n; i++) {             /* each step's number where it ends */
        int cell = D.at[i + 1].cat[D.who], n = 0, of = 0;
        float x, y;
        for (int j = 0; j < D.n; j++)
            if (D.at[j + 1].cat[D.who] == cell) of++, n += j < i;
        mid_of(cell, &x, &y);
        x += 0.3f * (n - (of - 1) / 2.0f), y += 0.4f;
        SDL_SetTextureColorMod(pic(ACA_DISC), 40, 30, 38);
        put(pic(ACA_DISC), x, y, 0.36f, 0.36f, 0, 0, 0.92f);
        SDL_SetTextureColorMod(pic(ACA_DISC), 255, 255, 255);
        ui_number(T.x + x * T.c, T.y + y * T.c, 0.19f * T.c, i + 1, 1);
    }
}

/* ---- the table -------------------------------------------------------------------------------------------------------------- */
/* a card, its middle at (x, y) of the screen; act -1: its back; flat: how far it has turned (1 square on) */
static void draw_card(int q, int act, float x, float y, float flat, float a)
{
    float w = 0.72f * T.c, h = 0.8f * T.c;
    SDL_Texture *t = card_tex(q, act < 0);
    ui_shadow_flat(x, y, w * flat, h, a);
    SDL_SetTextureAlphaMod(t, (Uint8)(255 * a));
    ui_put_c(t, x, y, floorf(w * flat), floorf(h));
    SDL_SetTextureAlphaMod(t, 255);
    if (act < 0) return;
    put_sign(act, (x - T.x) / T.c, (y - T.y) / T.c, flat, 1, a);
}

static void draw_slot(float x, float y, int next)   /* an empty place */
{
    float w = 0.72f * T.c, h = 0.8f * T.c;
    const uint8_t *k = ui_table_ink();
    if (next) ui_mark_gold(x, y, 1.35f * T.c);
    float l = fmaxf(1, 0.03f * T.c);
    Uint8 a = next ? 190 : 90;
    ui_fill(x - w / 2, y - h / 2, w, h, 0, 0, 0, 34);
    ui_fill(x - w / 2, y - h / 2, w, l, k[0], k[1], k[2], a);
    ui_fill(x - w / 2, y + h / 2 - l, w, l, k[0], k[1], k[2], a);
    ui_fill(x - w / 2, y - h / 2 + l, l, h - 2 * l, k[0], k[1], k[2], a);
    ui_fill(x + w / 2 - l, y - h / 2 + l, l, h - 2 * l, k[0], k[1], k[2], a);
}

static void draw_table(int k, int t)            /* k: the step shown (G.steps: none) */
{
    int show_on = showing() || (G.over && G.round), plan = planning() && D.who == ui.viewer;
    for (int q = 0; q < 2; q++) {
        float x, y;
        int d = (int)(0.6f * T.c);
        head_at(q, &x, &y);
        if (made_head != d) {
            made_head = d;
            for (int i = 0; i < 2; i++) {
                ui_free(&t_head[i]);
                aca_cat(i, ACA_HEAD, d, ui_buf(d, d));
                t_head[i] = ui_tex(d, d, ui_buf(d, d));
            }
        }
        ui_put_c(t_head[q], x, y, (float)d, (float)d);
        for (int i = 0; i < AC_STEPS; i++) {
            card_at(q, i, &x, &y);
            if (show_on) {
                if (i >= G.steps) {             /* won before it came: dimmed, but not before that shows */
                    draw_card(q, -1, x, y, 1, t < beats_of(G.steps - 1).end ? 1 : 0.55f);
                    continue;
                }
                beats b = beats_of(i);
                float f = clampf((t - b.turn) / (float)TURN_MS, 0, 1);
                int now = i == k && showing() && t >= b.turn && t < b.end, w = G.log[i].what[q];
                if (now) ui_mark_gold(x, y, 1.4f * T.c);
                draw_card(q, f < 0.5f ? -1 : G.log[i].act[q], x, y, fabsf(cosf(f * ART_PI)), i < k && showing() ? 0.62f : 1);
                int when = w & AC_LOST ? b.paws - 200 : w & (AC_SHOVED | AC_BOXED) ? b.paws + HIT_MS : (b.feet + b.feed) / 2;
                int no = (w & (AC_LOST | AC_BOXED | AC_BUMPED | AC_BLOCKED | AC_MISSED)) || ((w & AC_SHOVED) && !(w & AC_HIT));
                if (w & AC_MISSED) when = b.paws + HIT_MS + 60;
                if (no && t >= when) {
                    float g = clampf((t - when) / 120.0f, 0, 1);
                    put(pic(ACA_CROSS), (x - T.x) / T.c, (y - T.y) / T.c, 1.3f - 0.42f * g, 1.3f - 0.42f * g, 0, 0, 0.9f * g);
                }
            } else if (plan && q == D.who && i < D.n) draw_card(q, D.act[i], x, y, 1, 1);
            else if (!G.over && G.ready[q]) draw_card(q, -1, x, y, 1, 1);
            else if (!G.over) draw_slot(x, y, plan && q == D.who && i == D.n);
        }
    }
    for (int i = 0; i < 3; i++) {
        float x, y, d;
        int full = D.n >= AC_STEPS;
        button_at(i, &x, &y, &d);
        if (G.over && !showing()) continue;
        if (i == 2) ui_button(x, y, d, ICON_TICK, plan && full ? UI_ON | UI_LIT : UI_DIM);
        else ui_button_paint(x, y, d, aca_paint, ACA_SIGN + (i ? AC_HIDE : AC_SHOVE), 0.6f, UI_IVORY | (plan && !full ? 0 : UI_DIM));
    }
}

/* the hand, until a plan has been given */
static ghost_hand hint = {.key = "alleycats/plan"};

static int far_from(const ac_pos *g, int q)     /* how far the ghost is from what he wants: a fish, or home with it */
{
    int c = g->cat[q], home = G.map.home[q], least = 99;
    if (ac_mouth(g, q) >= 0) return abs(c % AC_W - home % AC_W) + abs(c / AC_W - home / AC_W);
    for (int i = 0; i < AC_FISH; i++)
        if (g->fish[i] < AC_CELLS) {
            int d = abs(c % AC_W - g->fish[i] % AC_W) + abs(c / AC_W - g->fish[i] / AC_W);
            if (d < least) least = d;
        }
    return 10 + least;
}

static void show_how(void)
{
    int plan = planning() && D.who == ui.viewer;
    int ms = gh_ms(&hint, plan && !drag.on && !ui_covered() && !ui_replaying()), best = 0, least = 999;
    if (ms < 0) return;
    float x, y, d;
    if (D.n >= AC_STEPS) button_at(2, &x, &y, &d);
    else {
        for (int a = AC_RUN; a < AC_SHOVE; a++) {
            ac_pos g = D.at[D.n];
            if (!ac_ghost(&G.map, &g, D.who, a) || far_from(&g, D.who) >= least) continue;
            least = far_from(&g, D.who), best = a;
            mid_of(g.cat[D.who], &x, &y);
        }
        if (!best) return;
        x = T.x + x * T.c, y = T.y + y * T.c;
    }
    gh_tap(x, y + 0.08f * T.c, 1.1f * T.c, ms % (GH_TAPPED + 500), 0);
}

static void draw(void)
{
    int t, k;
    undoing = 0;
    draft_sync();
    k = step_at(&t);
    draw_market();
    if (showing()) {
        draw_night(k, t);
        ui_animate();
    } else draw_still();
    draw_table(k, t);
    show_how();
    ui_tool_paint(0, aca_paint, ACA_REWIND, 0.5f, UI_TINT | (G.round && !showing() ? 0 : UI_DIM));
}

/* ---- the pointer -------------------------------------------------------------------------------------------------------------- */
static int act_to(int cell)                     /* the run or the jump that takes the ghost there, 0 none */
{
    if (cell >= 0 && D.n < AC_STEPS)
        for (int a = AC_RUN; a < AC_SHOVE; a++) {
            ac_pos g = D.at[D.n];
            if (ac_ghost(&G.map, &g, D.who, a) && g.cat[D.who] == cell) return a;
        }
    return 0;
}

static void press(float x, float y)
{
    drag.on = 0;
    if (ui_tool_hit(x, y) == 0) {
        if (G.round && !showing()) ui_sound(SND_TAP), show();
        else ui_sound(SND_DENY);
        return;
    }
    if (showing()) { hurry(); return; }
    if (!planning()) return;
    draft_sync();
    for (int i = 0; i < 3; i++) {
        float bx, by, d;
        button_at(i, &bx, &by, &d);
        if (!ui_button_hit(bx, by, d, x, y)) continue;
        if (i == 2) {
            if (D.n == AC_STEPS) {
                uint8_t plan[AC_STEPS];
                memcpy(plan, D.act, sizeof plan);
                gh_learnt(&hint);
                commit(D.who, plan);
            } else ui_sound(SND_DENY);
        } else if (!draft_add(i ? AC_HIDE : AC_SHOVE)) ui_sound(SND_DENY);
        return;
    }
    for (int i = 0; i < AC_STEPS; i++) {        /* a card made: back to it */
        float cx, cy;
        card_at(D.who, i, &cx, &cy);
        if (fabsf(x - cx) > 0.4f * T.c || fabsf(y - cy) > 0.44f * T.c) continue;
        if (i < D.n && i >= draft_first()) D.n = i, ui_sound(SND_TAP);
        else ui_sound(SND_DENY);
        return;
    }
    int c = cell_hit(x, y), a = act_to(c);
    if (c < 0) return;
    if (a) { draft_add(a); return; }
    if (c == D.at[D.n].cat[D.who]) drag.on = 1, drag.far = 0, drag.x0 = x, drag.y0 = y;   /* the ghost, or the cat: dragged */
    else ui_sound(SND_DENY);
}

static void motion(float x, float y)
{
    if (!drag.on) return;
    drag.x = x, drag.y = y;
    drag.far |= hypotf(x - drag.x0, y - drag.y0) >= 0.3f * T.c;
}

static void release(float x, float y)
{
    if (!drag.on) return;
    drag.on = 0;
    if (!planning() || !drag.far) return;
    int a = act_to(cell_hit(x, y));
    if (!a || !draft_add(a)) ui_sound(SND_DENY);
}

/* ---- the shell's pictures ------------------------------------------------------------------------------------------------------- */
static void bar(int player, box b)              /* the fish home, and those still wanted; near dawn, the rounds left */
{
    int t, k = step_at(&t), s = P->score[player], left = G.map.rounds - G.round;
    if (showing()) {
        s = S.at[k].score[player] + (S.at[k + 1].score[player] > S.at[k].score[player] && t >= beats_of(k).feed + HOME_MS - 40);
        left++;
    } else if (G.over && !ac_won(&G.map, P)) s += ac_mouth(P, player) >= 0;   /* at dawn the one in the mouth counts */
    if (player == me && !G.over && left <= 5) b = ui_bar_countdown(b, left);
    int n = s > G.map.win ? s : G.map.win, d = (int)fminf(0.72f * ui.unit, b.w / n);
    if (made_small != d && d > 3) {
        made_small = d;
        for (int i = 0; i < 2; i++) {
            ui_free(&t_fish[i]);
            aca_paint(i ? ACA_NOFISH : ACA_FISH, d, ui_buf(d, d));
            t_fish[i] = ui_tex(d, d, ui_buf(d, d));
        }
    }
    for (int i = 0; i < n; i++) ui_put_c(t_fish[i >= s], b.x + (i + 0.5f) * d * 1.02f, b.y + b.h / 2, (float)d, (float)d);
}

static void token(int player, int size, uint8_t *rgba) { aca_cat(player & 1, ACA_HEAD, size, rgba); }

static void piece(uint8_t *o, int W, int H, int cat, int kind, float x, float y, float size, int flip, float deg)
{
    int d = (int)size;
    uint8_t *p = d > 3 ? malloc((size_t)d * d * 4) : NULL;
    if (!p) return;
    if (cat < 0) aca_paint(kind, d, p);
    else aca_cat(cat, kind, d, p);
    if (flip)
        for (int j = 0; j < d; j++)
            for (int i = 0; i < d / 2; i++) {
                uint32_t a, *q = (uint32_t *)(void *)p + j * d;
                a = q[i], q[i] = q[d - 1 - i], q[d - 1 - i] = a;
            }
    art_blend_rot(o, W, H, p, d, d, x, y, deg);
    free(p);
}

/* the picker's cards: each market whole; the menu's: both cats in the air over one mackerel */
static void thumb(int variant, int size, uint8_t *rgba)
{
    ac_map m;
    int menu = variant < 0, f = (int)fmaxf(2, 0.045f * size), H = size, W;
    ac_map_make(&m, menu ? 0 : variant);
    if (menu) m.nfish = 0, memset(m.crate, 0, sizeof m.crate);   /* the bare cobbles */
    float c = menu ? (size - 2 * f) / 3.3f : (size - 2 * f) / (float)AC_H;
    W = menu ? size : (int)(AC_W * c) + 2 * f;
    float x0 = menu ? f - 0.85f * c : (float)f, y0 = menu ? f - 1.85f * c : (float)f;
    uint8_t *o = malloc((size_t)W * H * 4);
    if (!o) return;
    art_plank(W - 2 * f, H - 2 * f, f, o);
    aca_market(&m, 0, x0, y0, c, f, f, W - f, H - f, W, H, o);
    if (menu) {
        piece(o, W, H, 0, ACA_LEAP, 0.27f * W, 0.6f * H, 0.6f * W, 0, -6);
        piece(o, W, H, 1, ACA_LEAP, 0.74f * W, 0.62f * H, 0.6f * W, 1, 6);
        piece(o, W, H, -1, ACA_FISH, 0.5f * W, 0.24f * H, 0.36f * W, 0, -24);
        piece(o, W, H, -1, ACA_STAR, 0.24f * W, 0.17f * H, 0.1f * W, 0, 12);
        piece(o, W, H, -1, ACA_STAR, 0.78f * W, 0.16f * H, 0.13f * W, 0, -10);
        uint8_t *wood = malloc((size_t)W * H * 4);   /* what ran over the frame: the frame again */
        if (wood) {
            art_plank(W - 2 * f, H - 2 * f, f, wood);
            for (int y = 0; y < H; y++)
                for (int x = 0; x < W; x++)
                    if (x < f || y < f || x >= W - f || y >= H - f) memcpy(o + 4 * (y * W + x), wood + 4 * (y * W + x), 4);
        }
        free(wood);
    } else {
        for (int i = 0; i < m.nfish; i++)
            piece(o, W, H, -1, ACA_FISH, x0 + (m.start[i] % AC_W + 0.5f) * c, y0 + (m.start[i] / AC_W + 0.53f) * c, 0.8f * c, 0, -8);
        for (int q = 1; q >= 0; q--)
            piece(o, W, H, q, ACA_SIT, x0 + (m.home[q] % AC_W + 0.5f) * c, y0 + (m.home[q] / AC_W + 0.4f) * c, 1.3f * c, q, 0);
    }
    memset(rgba, 0, (size_t)size * size * 4);
    art_blend(rgba, size, size, o, W, H, (size - W) / 2, 0);
    free(o);
}

static const game alleycats_game = {
    .id = "alleycats", .order = 372, .variants = AC_VARIANTS, .fill = 1, .tools = 1, .view = VIEW_HIDDEN,
    .thumb = thumb, .token = token, .start = start, .layout = layout, .draw = draw,
    .press = press, .motion = motion, .release = release, .undo = undo, .turn = turn, .status = status,
    .bar = bar, .script = script, .busy = busy, .history = history,
};
REGISTER_GAME(alleycats_game)
