/*
 * Ebb and Claw (id tidepools) in RetroStone Board: a beach in terraces of sand, the sea coming and going over it one
 * step a move, three crabs a side and the pools they take (the rules and the notation: tidepools_rules.c,
 * tidepools.h; the pictures and the sounds: tidepools_art.c).
 * What the sea will do is on the squares themselves: a blue drop and a wash of water on a dry square the sea comes
 * over in 1, 2 or 3 moves (1: with the very next one), a little sun on a covered one that dries in 1, 2 or 3. The
 * whole tide table lies beside the beach (under it on a phone held upright; a second one over it face to face): its
 * bands are the sand's, the water stands in them, the gold frame is now, the same badges on the next three steps, and
 * over each step a dot in the colour of the player whose move brings it.
 * A tap on a crab, then on a square, or the crab dragged there; a dot on each square it can reach, blue where the sea
 * catches it before its player moves again, a ring round a crab it can shove. A crab afloat waits in its player's
 * bar: a tap on their own edge brings it back.
 * The fill room (game.fill): the beach and its table as big as they go.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "games/ghosthand.h"
#include "games/pzkit.h"
#include "games/tidepools.h"
#include "games/tidepools_art.h"
#include "shell.h"

#define FRAME 0.16f                             /* the walnut frame, in squares */
#define CHART 1.45f                             /* the tide table's depth, its frame included */
#define CHART_MOST 1.9f
#define GAP 0.14f
#define CRAB 0.86f                              /* a crab's picture, in squares */
#define SOON 3                                  /* the steps told ahead */
#define SLIDE_MS 130                            /* a slide: this, and so much a square */
#define SQUARE_MS 55
#define SHOVE_MS 170
#define REST_MS 60                              /* between the slide and the tide's step */
#define TIDE_MS 520
#define FLOAT_MS 560                            /* a crab the sea takes, drifting off to its player's bar */
#define PEARL_MS 620                            /* the pearls on their way to the bar */

static tide_game G;
static int cell, fr;                            /* the pictures' sizes: a square, the frame */
static float ox, oy;                            /* the beach's top left corner on the screen: */
static float oys[2];                            /* its height there, alone with its table; face to face, between two */
static struct { float x, y, w, h; int fr; } chart[2];   /* the table's picture (its frame around): below or beside;
                                                         * [1] over the beach, face to face (w 0: no room) */
static uint32_t made;                           /* the pictures are made for this deal, these sizes */
static SDL_Texture *t_beach, *t_water[4], *t_pool[4][3], *t_crab[2], *t_chart, *t_pearl;
static int sel = -1;                            /* the crab chosen: its square, or TIDE_SEA; -1 */
static struct { int on, was; float x0, y0, x, y; int drag; } hold;   /* the finger on it (was: chosen already) */
static struct { int on, bot, dropped; Uint32 t0; } anim;   /* the last move, played before our eyes */

/* the glove, each until its owner has done it once: a crab slid over pools; one afloat brought back */
static ghost_hand hint[2] = {{.key = "tidepools/slide"}, {.key = "tidepools/back"}};

/* ---- the game ---------------------------------------------------------------------------------------------------- */
static void calm(void)
{
    anim.on = 0;
    hold.on = 0;
    sel = -1;
}

static void start(int variant)
{
    tide_new(&G, variant, (uint32_t)ui_random(1 << 30));
    calm();
}

static int status(void)
{
    const tide_pos *p = tide_now(&G);
    if (!tide_over(&G.b, p)) return GS_PLAY;
    int w = tide_lead(p);
    return w > 1 ? GS_DRAW : gs_win(w);
}

static int turn(void) { return tide_now(&G)->side; }

static int undo(void)
{
    if (!tide_undo(&G)) return 0;
    calm();
    return 1;
}

static int script(const char *s)
{
    int ok = tide_script(&G, s);
    calm();
    return ok;
}

static int history(int i, char *move, int cap)
{
    if (move && cap >= 6 && i >= 0 && i < G.ply) tide_write(G.move[i], move);
    return G.ply;
}

/* ---- the last move's time: the slide, the shove, then the tide's step, the pearls -------------------------------- */
typedef struct { int slide, shove, tide, end; } times;   /* ms after t0: when each is done */

static int drowned(int m)                       /* the crabs the tide's step took with the last move, m */
{
    const tide_pos *q = tide_now(&G), *p = q - 1;
    return q->sea[0] + q->sea[1] - p->sea[0] - p->sea[1] - (tide_shove(&G.b, p, m) == TIDE_SEA) +
           (m != TIDE_PASS && TIDE_FROM(m) == TIDE_SEA);
}

static times move_times(void)
{
    times t = {0};
    if (!G.ply) return t;
    const tide_pos *p = tide_now(&G) - 1;
    int m = G.move[G.ply - 1], s = tide_step(m);
    if (s && !anim.dropped) t.slide = SLIDE_MS + SQUARE_MS * (TIDE_TO(m) - TIDE_FROM(m)) / s;
    else if (m != TIDE_PASS) t.slide = 160;     /* back from the sea; let go by the finger */
    if (anim.bot) t.slide = t.slide * 3 / 2;
    t.shove = t.slide + (tide_shove(&G.b, p, m) >= 0 ? SHOVE_MS : 0);
    int was = tide_level(&G.b, G.ply - 1), now = tide_level(&G.b, G.ply);
    t.tide = t.shove + (was == now ? 0 : REST_MS + TIDE_MS);
    t.end = t.tide;
    if (now > was && (tide_now(&G)->pearls[0] > p->pearls[0] || tide_now(&G)->pearls[1] > p->pearls[1]))
        t.end += PEARL_MS - TIDE_MS / 2;
    int off = t.shove > t.slide && tide_shove(&G.b, p, m) == TIDE_SEA;
    if (off && t.end < t.shove + FLOAT_MS) t.end = t.shove + FLOAT_MS;
    if (drowned(m) && t.end < t.tide + FLOAT_MS) t.end = t.tide + FLOAT_MS;
    return t;
}

static int moving(void) { return anim.on && (Sint32)(ui_ms() - anim.t0) < move_times().end; }
static int busy(void) { return moving(); }

static void anim_start(int bot, int dropped)    /* the move just played; its sounds, each at its time */
{
    anim.on = 1;
    anim.bot = bot;
    anim.dropped = dropped;
    anim.t0 = ui_ms();
    const tide_pos *p = tide_now(&G) - 1, *q = tide_now(&G);
    int m = G.move[G.ply - 1], s = tide_step(m);
    times t = move_times();
    if (m != TIDE_PASS) ui_sound(SND_MOVE);
    if (s)
        for (int c = TIDE_FROM(m) + s, i = 1, n = (TIDE_TO(m) - TIDE_FROM(m)) / s; i <= n; c += s, i++)
            if (G.b.v[c] && p->pool[c] != p->side + 1) tide_sound(TIDE_SND_SPLASH, 0.45f, 1.5f, t.slide * i / n);
    int shoved = tide_shove(&G.b, p, m);
    if (shoved >= 0) ui_sound_later(SND_CAPTURE, t.slide);
    if (shoved == TIDE_SEA) tide_sound(TIDE_SND_SPLASH, 1, 0.8f, t.slide + SHOVE_MS / 2);
    int was = tide_level(&G.b, p->ply), now = tide_level(&G.b, q->ply), at = t.shove + REST_MS;
    int early = at > 120 ? at - 120 : 0;        /* the wave is heard coming */
    if (now > was) tide_sound(TIDE_SND_WAVE, 0.8f, 1, early);
    else if (now < was) tide_sound(TIDE_SND_EBB, 0.45f, 1, early);
    if (drowned(m) > 0) tide_sound(TIDE_SND_SPLASH, 0.9f, 0.7f, t.tide);
    int won[2] = {q->pearls[0] - p->pearls[0], q->pearls[1] - p->pearls[1]}, n = 0;
    for (int w = 0; w < 2; w++)                 /* a bell each, higher and higher */
        for (int i = 0; i < won[w] && n < 8; i++, n++)
            tide_sound(TIDE_SND_PEARL, 0.6f, 1 + 0.12f * i, at + TIDE_MS / 2 + PEARL_MS / 2 + 60 * n);
}

static int play(int m, int bot, int dropped)
{
    if (!tide_play(&G, m)) return 0;
    sel = -1;
    hold.on = 0;
    anim_start(bot, dropped);
    return 1;
}

/* the bot's side (bots.h): the game, read-only; its move in the notation */
const tide_game *tidepools_live(void) { return &G; }

int tidepools_show(const char *move)
{
    const char *s = move;
    int m = tide_read(&s);
    return m >= 0 && !*s && play(m, 1, 0);
}

/* ---- the pictures ------------------------------------------------------------------------------------------------ */
static void tex(SDL_Texture **t, int w, int h, const uint8_t *o)
{
    ui_free(t);
    *t = ui_tex(w, h, o);
}

static uint32_t stamp_of(int lie)               /* the deal and the sizes, in a number */
{
    uint32_t h = 2166136261u;
    const uint8_t *b = (const uint8_t *)&G.b;
    for (size_t i = 0; i < sizeof G.b; i++) h = (h ^ b[i]) * 16777619u;
    int v[6] = {cell, fr, (int)chart[0].w, (int)chart[0].h, lie, 1};
    for (int i = 0; i < 6; i++) h = (h ^ (uint32_t)v[i]) * 16777619u;
    return h ? h : 1;
}

static void make_pictures(void)
{
    uint32_t key = stamp_of(chart[0].w >= chart[0].h);
    if (key == made && t_beach) return;
    made = key;
    int side = TIDE_N * cell, S = side + 2 * fr;
    uint8_t *o = ui_buf(S, S);
    art_plank(side, side, fr, o);
    tide_sheet s = {o, S, S, (float)fr, (float)fr, (float)cell};
    tide_paint_beach(&s, &G.b);
    tex(&t_beach, S, S, o);
    s = (tide_sheet){NULL, side, side, 0, 0, (float)cell};
    for (int l = 1; l <= 3; l++) {
        s.o = ui_buf(side, side);
        memset(s.o, 0, (size_t)side * side * 4);
        tide_paint_water(&s, &G.b, l);
        tex(&t_water[l], side, side, s.o);
    }
    for (int v = 1; v <= 3; v++)
        for (int who = 0; who < 3; who++) {
            o = ui_buf(cell, cell);
            tide_paint_pool(cell, v, who, o);
            tex(&t_pool[v][who], cell, cell, o);
        }
    int d = (int)(CRAB * cell);
    for (int p = 0; p < 2; p++) {
        o = ui_buf(d, d);
        tide_paint_crab(p, d, o);
        tex(&t_crab[p], d, d, o);
    }
    d = (int)fmaxf(8, 0.6f * ui.unit);
    o = ui_buf(d, d);
    tide_paint_pearl(d, o);
    tex(&t_pearl, d, d, o);
    int w = (int)chart[0].w, h = (int)chart[0].h, f = chart[0].fr;
    o = ui_buf(w, h);
    art_plank(w - 2 * f, h - 2 * f, f, o);
    tide_paint_chart(o, w, h, f, f, w - 2 * f, h - 2 * f, &G.b);
    tex(&t_chart, w, h, o);
}

static void layout(box b)
{
    float side = TIDE_N + 2 * FRAME, up = fminf(b.w / side, b.h / (side + GAP + CHART));
    float lie = fminf(b.h / side, b.w / (side + GAP + CHART));
    int beside = lie > up;
    cell = (int)fmaxf(8, floorf(beside ? lie : up));
    fr = (int)fmaxf(3, FRAME * cell);
    float S = (float)(TIDE_N * cell + 2 * fr), gap = floorf(GAP * cell), bx, by;
    float room = (beside ? b.w : b.h) - S;      /* left for the table, or for two */
    int two = !beside && room >= 2 * (CHART * cell + gap);
    float deep = floorf(fminf(CHART_MOST * cell, (two ? room / 2 : room) - gap));
    int f = (int)fmaxf(3, 0.6f * fr);
    memset(chart, 0, sizeof chart);
    if (beside) {
        bx = floorf(b.x + (b.w - S - gap - deep) / 2);
        by = floorf(b.y + (b.h - S) / 2);
        chart[0].x = bx + S + gap;
        chart[0].y = by;
        chart[0].w = deep;
        chart[0].h = S;
        ui_board_used(bx, by, S + gap + deep, S);
    } else {
        bx = floorf(b.x + (b.w - S) / 2);
        by = floorf(b.y + (b.h - S - gap - deep) / 2);
        chart[0].x = bx;
        chart[0].w = S;
        chart[0].h = deep;
        ui_board_used(bx, by, S, S + gap + deep);
        if (two) chart[1] = chart[0];
    }
    chart[0].fr = chart[1].fr = f;
    ox = bx + fr;
    oys[0] = by + fr;
    oys[1] = two ? floorf(b.y + (b.h - S) / 2) + fr : oys[0];
    make_pictures();
}

/* where the beach lies now: with its table under it, or between the two of face to face */
static void place(void)
{
    oy = oys[ui.f2f != 0];
    if (chart[0].w < chart[0].h) return;        /* beside it */
    float S = (float)(TIDE_N * cell + 2 * fr), gap = floorf(GAP * cell);
    chart[0].y = oy - fr + S + gap;
    chart[1].y = oy - fr - gap - chart[1].h;
}

/* ---- the beach on the screen ------------------------------------------------------------------------------------- */
static void at_cell(int c, float *x, float *y)  /* a square's centre */
{
    int cx = TIDE_X(c), cy = TIDE_Y(c);
    if (ui.flipped) { cx = TIDE_N - 1 - cx; cy = TIDE_N - 1 - cy; }
    *x = ox + (cx + 0.5f) * cell;
    *y = oy + (TIDE_N - 1 - cy + 0.5f) * cell;
}

static int hit_cell(float x, float y)
{
    int cx = (int)floorf((x - ox) / cell), cy = TIDE_N - 1 - (int)floorf((y - oy) / cell);
    if (cx < 0 || cy < 0 || cx >= TIDE_N || cy >= TIDE_N) return -1;
    if (ui.flipped) { cx = TIDE_N - 1 - cx; cy = TIDE_N - 1 - cy; }
    return TIDE_AT(cx, cy);
}

static int bots_turn(void) { return ui_bot_seats() >> turn() & 1; }
static double reading(void) { return ui.f2f && ui_upside(turn()) ? 180 : 0; }   /* which way up the digits stand */

/* how many moves away the tide's news is: in a blue drop the sea coming, in a sun (sea 0) the sea going; on a grey disc
 * (-1) a step of the table where it stands still */
static void badge(float x, float y, float d, int n, int sea, float a, double deg)
{
    pzk_rgba rim = {255, 255, 255, (Uint8)(235 * a)}, in = {TIDE_BLUE[0], TIDE_BLUE[1], TIDE_BLUE[2], (Uint8)(255 * a)};
    if (!sea) {
        rim = (pzk_rgba){112, 76, 44, (Uint8)(235 * a)};
        in = (pzk_rgba){252, 230, 178, (Uint8)(255 * a)};
    }
    if (sea < 0) {
        rim = (pzk_rgba){90, 92, 98, 235};
        in = (pzk_rgba){226, 228, 230, 255};
    }
    float r = fmaxf(2, 0.16f * d), up = deg != 0 ? 1 : -1;
    if (sea > 0)                                /* the drop's tip, dots closing up */
        for (int k = 0; k < 2; k++)
            for (int i = 1; i <= 7; i++) {
                float h = i / 7.0f, w = (d - k * r) * (1 - 0.88f * h);
                pzk_dot(x, y + up * 0.66f * (d - k * r) * h, w, 0, k ? in : rim, 0);
            }
    if (!sea)
        for (int i = 0; i < 8; i++) {           /* the sun's rays */
            float c = cosf(i * ART_PI / 4), s = sinf(i * ART_PI / 4);
            pzk_line(x + 0.5f * d * c, y + 0.5f * d * s, x + 0.68f * d * c, y + 0.68f * d * s, r, 0, rim, 0);
        }
    pzk_dot(x, y, d, 0, rim, 0);
    pzk_dot(x, y, d - r, 0, in, 0);
    ui_number_rot(x, y, 0.66f * d, n, sea > 0, deg);
}

static void crab_at(int player, float x, float y, float k, float a, double deg)
{
    float d = CRAB * cell * k;
    if (ui_upside(player)) deg += 180;
    ui_shadow_flat(x, y, 0.86f * d, 0.8f * d, a);
    SDL_SetTextureAlphaMod(t_crab[player], (Uint8)(255 * clampf(a, 0, 1)));
    ui_put_rot(t_crab[player], x, y, d, d, deg);
    SDL_SetTextureAlphaMod(t_crab[player], 255);
}

static void water(int level, float a)           /* the sea at a level, faded */
{
    if (level < 1 || a <= 0) return;
    float side = (float)(TIDE_N * cell);        /* the terraces' edges waver: turned with the beach */
    SDL_SetTextureAlphaMod(t_water[level], (Uint8)(255 * clampf(a, 0, 1)));
    ui_put_rot(t_water[level], ox + side / 2, oy + side / 2, side, side, ui.flipped ? 180 : 0);
    SDL_SetTextureAlphaMod(t_water[level], 255);
}

/* the squares the tide changes within SOON moves: the wash of the water to come (under the pools), or the badges */
static void draw_news(int badges)
{
    float x, y, d = 0.31f * cell;
    double deg = reading();
    float pulse = 0.5f + 0.5f * sinf(ui_ms() / 260.0f);
    int ply = G.ply;
    for (int c = 0; c < TIDE_CELLS; c++) {
        int n = tide_change(&G.b, ply, c), dry = tide_dry(&G.b, ply, c);
        if (n > SOON) continue;
        at_cell(c, &x, &y);
        float k = n == 1 ? 0.54f + 0.14f * pulse : n == 2 ? 0.37f : 0.16f, s = (float)cell;
        if (!badges) {
            if (dry) ui_fill(x - s / 2, y - s / 2, s, s, 6, 122, 246, (Uint8)(255 * k));
            continue;
        }
        float q = 0.5f * s - 0.5f * d - 0.02f * s, e = n == 1 ? 1.12f : n == 2 ? 1 : 0.88f;
        float side = deg != 0 ? -1.0f : 1.0f;
        badge(x - side * q, y - side * q, d * e, n, dry, n == 3 ? 0.85f : 1, deg);
    }
}

/* the tide table: now in a gold frame, what is past dimmed, the next steps' badges, whose move brings each step */
static void draw_chart(int k, float now)
{
    float w = chart[k].w, h = chart[k].h, f = (float)chart[k].fr, x0 = chart[k].x, y0 = chart[k].y;
    if (w <= 0) return;
    int turned = k == 1, lie = w >= h, n = G.b.turns + 1;
    ui_put_rot(t_chart, x0 + w / 2, y0 + h / 2, w, h, turned ? 180 : 0);
    float iw = w - 2 * f, ih = h - 2 * f, step = (lie ? iw : ih) / n, deep = lie ? ih : iw, g = fmaxf(2, 0.035f * cell);
#define PLACE(px, py) float qx = turned ? x0 + w - f - (px) : x0 + f + (px), \
                            qy = turned ? y0 + h - f - (py) : y0 + f + (py)
    float past = step * now;                    /* the steps behind us */
    if (past > 0) {
        if (lie) ui_fill(turned ? x0 + w - f - past : x0 + f, y0 + f, past, ih, 40, 30, 24, 130);
        else ui_fill(x0 + f, y0 + f, iw, past, 40, 30, 24, 130);
    }
    float dot = fminf(0.62f * step, 0.12f * deep);
    for (int i = 1; i < n; i++) {               /* move i - 1 brings column i: player 0's the even ones */
        const uint8_t *c = TIDE_INK[(i - 1) & 1];
        float along = (i + 0.5f) * step, over = 0.085f * deep;
        PLACE(lie ? along : iw - over, lie ? over : along);
        Uint8 a = i > now + 0.5f ? 255 : 90;
        pzk_dot(qx, qy, dot + 2, 0, (pzk_rgba){255, 250, 240, a}, 0);
        pzk_dot(qx, qy, dot, 0, (pzk_rgba){c[0], c[1], c[2], a}, 0);
    }
    {                                           /* now */
        float a = now * step, b = a + step, v[4][2] = {{a, 0}, {b, 0}, {b, deep}, {a, deep}};
        for (int e = 0; e < 4; e++) {
            float p[2][2];
            for (int j = 0; j < 2; j++) {
                const float *u = v[(e + j) & 3];
                PLACE(lie ? u[0] : u[1], lie ? u[1] : u[0]);
                p[j][0] = qx;
                p[j][1] = qy;
            }
            pzk_line(p[0][0], p[0][1], p[1][0], p[1][1], g + 2, 0, (pzk_rgba){70, 40, 10, 200}, 0);
            pzk_line(p[0][0], p[0][1], p[1][0], p[1][1], g, 0, (pzk_rgba){255, 200, 50, 255}, 0);
        }
    }
    for (int i = 1; i <= SOON && !moving(); i++) {   /* the next steps: blue the water comes in, sand it goes */
        if (G.ply + i > G.b.turns) break;
        int by = tide_level(&G.b, G.ply + i) - tide_level(&G.b, G.ply + i - 1), sea = by > 0 ? 1 : by < 0 ? 0 : -1;
        float x, y, d = fminf(0.95f * step, 0.30f * cell);
        tide_chart_at((int)iw, (int)ih, &G.b, G.ply + i, &x, &y);
        PLACE(x, y);
        badge(qx, qy, d, i, sea, 1, turned ? 180 : 0);
    }
#undef PLACE
}

/* a square a crab can go to: a dot, blue where the sea has it before its player's next move */
static void target(int c, int caught)
{
    float x, y, d = 0.30f * cell;
    at_cell(c, &x, &y);
    pzk_dot(x, y, d + fmaxf(3, 0.07f * cell), 0, (pzk_rgba){255, 250, 236, 240}, 0);
    pzk_rgba in = caught ? (pzk_rgba){TIDE_BLUE[0], TIDE_BLUE[1], TIDE_BLUE[2], 255} : (pzk_rgba){58, 42, 34, 255};
    pzk_dot(x, y, d, 0, in, 0);
    if (!caught) return;
    float w = fmaxf(1.5f, 0.032f * cell), q = 0.1f * cell;   /* a little wave */
    pzk_rgba white = {255, 255, 255, 255};
    pzk_line(x - q, y, x - q / 2, y - q / 2, w, 0, white, 0);
    pzk_line(x - q / 2, y - q / 2, x, y, w, 0, white, 0);
    pzk_line(x, y, x + q / 2, y - q / 2, w, 0, white, 0);
    pzk_line(x + q / 2, y - q / 2, x + q, y, w, 0, white, 0);
}

/* the pearls in the pools a move takes for its player (not those that had its colour already) */
static int takes(const tide_pos *p, int m)
{
    tide_pos q = *p;
    int n = 0;
    tide_walk(&G.b, &q, m);
    for (int c = 0; c < TIDE_CELLS; c++)
        if (q.pool[c] == p->side + 1 && p->pool[c] != q.pool[c]) n += G.b.v[c];
    return n;
}

/* what a slide there takes: "+2" in its player's colour, in the corner across from the tide's badge */
static void gain(int c, int player, int n)
{
    float x, y, d = 0.36f * cell, h = 0.7f * d;
    double deg = reading();
    float s = deg != 0 ? -1.0f : 1.0f, w = ui_number_w(n, h), t = fmaxf(1.5f, 0.13f * h), arm = 0.46f * h;
    float full = arm + 0.12f * h + w;
    at_cell(c, &x, &y);
    x += s * 0.31f * cell;
    y += s * 0.31f * cell;
    const uint8_t *k = TIDE_INK[player];
    pzk_dot(x, y, d + fmaxf(2, 0.05f * cell), 0, (pzk_rgba){255, 250, 236, 255}, 0);
    pzk_dot(x, y, d, 0, (pzk_rgba){k[0], k[1], k[2], 255}, 0);
    float px = x - s * (full - arm) / 2;        /* the plus: the same either way up */
    ui_fill(px - arm / 2, y - t / 2, arm, t, 255, 250, 236, 255);
    ui_fill(px - t / 2, y - arm / 2, t, arm, 255, 250, 236, 255);
    ui_number_rot(x + s * (full - w) / 2, y, h, n, 1, deg);
}

/* the squares the chosen crab can go to; shoves 1: the crabs it can shove instead (their ring lies over them) */
static void draw_targets(int shoves)
{
    const tide_pos *p = tide_now(&G);
    int m[TIDE_MOVES], n = tide_moves(&G.b, p, m), from = sel;
    if (from < 0 && p->sea[p->side]) from = TIDE_SEA;   /* a crab afloat: where it can land, before any is chosen */
    for (int i = 0; i < n; i++) {
        if (m[i] == TIDE_PASS || TIDE_FROM(m[i]) != from) continue;
        int c = TIDE_TO(m[i]);
        float x, y;
        at_cell(c, &x, &y);
        if ((p->crab[c] != 0) != shoves) continue;
        if (shoves) {
            ui_mark_ring(x, y, 1.1f * cell);
            pzk_dot(x, y + 0.02f * cell, 0.2f * cell, 0, (pzk_rgba){255, 250, 236, 240}, 0);
            pzk_dot(x, y + 0.02f * cell, 0.13f * cell, 0, (pzk_rgba){200, 40, 30, 255}, 0);
        } else target(c, tide_change(&G.b, p->ply, c) <= 2);
        int won = takes(p, m[i]);
        if (won) gain(c, p->side, won);
    }
}

static void bar_spot(int player, float *x, float *y)   /* where the pearls fly to */
{
    int upside;
    box b = ui_bar_box(player, &upside);
    *x = upside ? b.x + b.w - 1.3f * ui.unit : b.x + 1.3f * ui.unit;
    *y = b.y + b.h / 2;
}

/* a crab the sea has, f 0..1: up and off to its player's bar, where it waits afloat */
static void drift(int player, float x, float y, float f)
{
    int upside;
    box b = ui_bar_box(player, &upside);
    float e = f * f * (3 - 2 * f), tx = upside ? b.x + b.w - 2.7f * ui.unit : b.x + 2.7f * ui.unit, ty = b.y + b.h / 2;
    if (f >= 1) return;
    crab_at(player, x + (tx - x) * e, y + (ty - y) * e - 0.5f * cell * sinf(ART_PI * f), 1 + (0.72f * ui.unit / (CRAB * cell) - 1) * e, 1,
            30 * sinf(3 * ART_PI * f));
}

static void draw_pool(int c, int owner, float k)
{
    float x, y;
    at_cell(c, &x, &y);
    ui_put_c(t_pool[G.b.v[c]][owner], x, y, cell * k, cell * k);
}

/* the end: each one's pearls; level, the crabs still ashore too, which decide */
static void draw_end(void)
{
    const tide_pos *p = tide_now(&G);
    int level = p->pearls[0] == p->pearls[1];
    float d = 0.8f * ui.unit, wide = (level ? 6.4f : 3.2f) * d, tall = 2.5f * d;
    box r = ui_end_room(wide, tall);
    float k = fminf(1, fminf(r.w / wide, r.h / tall));
    d *= k;
    float x0 = r.x + (r.w - wide * k) / 2, y0 = r.y + (r.h - tall * k) / 2;
    for (int i = 0; i < 2; i++) {
        int q = i ? ui_bottom() : !ui_bottom();
        float y = y0 + (0.65f + 1.2f * i) * d;
        ui_put_c(t_crab[q], x0 + 0.5f * d, y, d, d);
        ui_put_c(t_pearl, x0 + 1.5f * d, y, 0.7f * d, 0.7f * d);
        ui_number(x0 + 2.45f * d, y, 0.6f * d, p->pearls[q], 1);
        for (int c = 0; level && c < 3 - p->sea[q]; c++) ui_put_c(t_crab[q], x0 + (3.8f + c) * d, y, 0.8f * d, 0.8f * d);
    }
}

static int can_move(int c);

/* the slide the glove shows: one that ends dry and takes the most pearls; -1 */
static int lesson(void)
{
    const tide_pos *p = tide_now(&G);
    int m[TIDE_MOVES], n = tide_moves(&G.b, p, m), best = -1, most = -1000;
    for (int i = 0; i < n; i++) {
        if (TIDE_FROM(m[i]) >= TIDE_CELLS || p->crab[TIDE_TO(m[i])]) continue;
        if (sel >= 0 && TIDE_FROM(m[i]) != sel) continue;
        int k = 10 * takes(p, m[i]) - (tide_change(&G.b, p->ply, TIDE_TO(m[i])) <= 2 ? 100 : 0);
        if (k > most) most = k, best = m[i];
    }
    return best;
}

static void draw_hint(int mine)
{
    const tide_pos *p = tide_now(&G);
    int me = p->side, afloat = p->sea[me] > 0, m = mine && !hold.on && !afloat ? lesson() : -1;
    int a = gh_ms(&hint[0], m >= 0), b = gh_ms(&hint[1], mine && !hold.on && afloat && (sel < 0 || sel == TIDE_SEA));
    float deg = ui_upside(me) ? 180 : 0, size = 1.1f * ui.unit, x, y, x1, y1;
    if (b >= 0) {                               /* a tap on the edge: the crab is back */
        int way[TIDE_MOVES], n = tide_moves(&G.b, p, way), to = -1;
        for (int i = 0; i < n; i++)
            if (way[i] != TIDE_PASS && TIDE_FROM(way[i]) == TIDE_SEA &&
                (to < 0 || abs(TIDE_X(TIDE_TO(way[i])) - TIDE_N / 2) < abs(TIDE_X(to) - TIDE_N / 2))) to = TIDE_TO(way[i]);
        if (to < 0) return;
        at_cell(to, &x, &y);
        gh_tap(x, y, size, b % (GH_TAPPED + 700), deg);
    }
    if (a < 0) return;
    a %= 3400;                                  /* the finger on a crab, slides it: the pools it crosses take its colour */
    float go = gh_go(a, GH_TAP + 100, 1500), in = gh_go(a, 0, GH_TAP - 120), out = gh_go(a, 2100, 2500);
    float down = gh_go(a, GH_TAP - 100, GH_TAP) * (1 - gh_go(a, 1600, 1720)), away = (1 - in + 0.6f * out) * (deg != 0 ? -0.9f : 0.9f) * size;
    int from = TIDE_FROM(m), to = TIDE_TO(m), s = tide_step(m), n = s ? (to - from) / s : 0;
    at_cell(from, &x, &y);
    at_cell(to, &x1, &y1);
    x += (x1 - x) * go;
    y += (y1 - y) * go;
    if (a >= GH_TAP) {
        for (int i = 1; i <= n; i++) {
            int c = from + i * s;
            float px, py;
            if (!G.b.v[c] || i > n * go + 0.35f) continue;
            SDL_Texture *t = t_pool[G.b.v[c]][me + 1];
            at_cell(c, &px, &py);
            SDL_SetTextureAlphaMod(t, (Uint8)(255 * (1 - out)));
            ui_put_c(t, px, py, (float)cell, (float)cell);
            SDL_SetTextureAlphaMod(t, 255);
        }
        crab_at(me, x, y, 1.08f, 0.8f * (1 - out), 0);
    }
    gh_draw(x + 0.5f * away, y + (deg != 0 ? -0.25f : 0.25f) * cell + away, size, down, in * (1 - out), deg);
}

static void draw(void)
{
    if (moving()) ui_animate();
    else anim.on = 0;
    make_pictures();
    place();
    float x, y, x1, y1, S = (float)(TIDE_N * cell + 2 * fr);
    const tide_pos *now = tide_now(&G);
    tide_pos p = *now;                          /* what lies on the beach at this instant */
    int m = G.ply ? G.move[G.ply - 1] : TIDE_PASS, s = tide_step(m), shoved = -1;
    int el = 0, was = tide_level(&G.b, G.ply), level = was;
    float slide = 1, shove = 1, tide = 1;
    times t = {0};
    if (anim.on) {
        const tide_pos *q = now - 1;
        t = move_times();
        el = (int)(ui_ms() - anim.t0);
        was = tide_level(&G.b, G.ply - 1);
        shoved = tide_shove(&G.b, q, m);
        slide = t.slide ? clampf(el / (float)t.slide, 0, 1) : 1;
        shove = t.shove > t.slide ? clampf((el - t.slide) / (float)SHOVE_MS, 0, 1) : 1;
        tide = was == level ? 1 : clampf((el - t.shove - REST_MS) / (float)TIDE_MS, 0, 1);
        p = *q;
        tide_walk(&G.b, &p, m);
        if (slide < 1)                          /* the pools not reached yet keep their colour */
            for (int c = 0; c < TIDE_CELLS; c++) {
                int n = s ? (TIDE_TO(m) - TIDE_FROM(m)) / s : 0, i = s ? (c - TIDE_FROM(m)) / s : 0;
                if (c == shoved || !s || i > n * ui_ease(slide) + 0.35f) p.pool[c] = q->pool[c];
            }
        if (tide >= 1) p = *now;
    }
    ui_put_rot(t_beach, ox - fr + S / 2, oy - fr + S / 2, S, S, ui.flipped ? 180 : 0);
    int news = !moving() && status() == GS_PLAY;
    if (news) {
        ui_animate();                           /* the next step's squares breathe */
        draw_news(0);
    }
    if (m != TIDE_PASS && status() == GS_PLAY) {   /* the last move, under the pools */
        int from = TIDE_FROM(m);
        if (from < TIDE_CELLS) {
            at_cell(from, &x, &y);
            ui_mark_last(x - cell / 2.0f, y - cell / 2.0f, (float)cell, (float)cell);
        }
        at_cell(TIDE_TO(m), &x, &y);
        ui_mark_last(x - cell / 2.0f, y - cell / 2.0f, (float)cell, (float)cell);
    }
    if (sel >= 0 && sel < TIDE_CELLS && !anim.on) {
        at_cell(sel, &x, &y);
        ui_mark_select(x - cell / 2.0f, y - cell / 2.0f, (float)cell, (float)cell);
    }
    for (int c = 0; c < TIDE_CELLS; c++) {
        if (!G.b.v[c]) continue;
        int fresh = anim.on && tide <= 0 && p.pool[c] && p.pool[c] != (now - 1)->pool[c];
        draw_pool(c, p.pool[c], fresh ? 1 + 0.16f * (1 - slide) : 1);
    }
    if (tide < 1) {                             /* one level into the next */
        float e = ui_ease(tide);
        int low = was < level ? was : level, high = was < level ? level : was;
        water(low, 1);
        water(high, was < level ? e : 1 - e);
    } else water(level, 1);

    int mine = !anim.on && status() == GS_PLAY && !bots_turn();
    if (mine) draw_targets(0);
    if (mine && G.ply < 2 && sel < 0)           /* the first move: the crabs to choose from, in gold light */
        for (int c = 0; c < TIDE_CELLS; c++) {
            if (p.crab[c] != p.side + 1 || !can_move(c)) continue;
            at_cell(c, &x, &y);
            float beat = 0.5f + 0.5f * sinf(ui_ms() / 260.0f), d = (1.02f + 0.08f * beat) * cell;
            pzk_dot(x, y, d, 0, (pzk_rgba){255, 176, 20, (Uint8)(110 + 90 * beat)}, 0);
            pzk_dot(x, y, d - 0.12f * cell, 0, (pzk_rgba){255, 236, 170, 255}, 0);
        }
    int over = anim.on ? TIDE_TO(m) : -1;       /* the one that moves: last, over the others */
    for (int c = 0; c < TIDE_CELLS; c++) {
        if (!p.crab[c] || (anim.on && (c == over || c == shoved)) || (hold.on && hold.drag && c == sel)) continue;
        at_cell(c, &x, &y);
        crab_at(p.crab[c] - 1, x, y, 1, 1, 0);
    }
    if (anim.on && m != TIDE_PASS) {
        int me = (now - 1)->side, to = TIDE_TO(m);
        at_cell(to, &x1, &y1);
        if (shoved >= 0) {                      /* pushed a square on, or into the water: it sinks and floats off */
            float e = ui_ease(shove), ax, ay;
            at_cell(to - s, &ax, &ay);
            float dx = x1 - ax, dy = y1 - ay;
            if (shoved == TIDE_SEA && el < t.shove) crab_at(!me, x1 + dx * e, y1 + dy * e, 1, 1, 14 * sinf(ART_PI * e));
            else if (shoved == TIDE_SEA) drift(!me, x1 + dx, y1 + dy, (el - t.shove) / (float)FLOAT_MS);
            else if (p.crab[shoved]) crab_at(!me, x1 + dx * e, y1 + dy * e, 1, 1, 14 * sinf(ART_PI * e));
        }
        if (p.crab[to]) {
            float e = ui_ease(slide), a = 1;
            if (TIDE_FROM(m) < TIDE_CELLS && !anim.dropped) at_cell(TIDE_FROM(m), &x, &y);
            else { x = x1; y = y1; a = anim.dropped ? 1 : e; }
            crab_at(me, x + (x1 - x) * e, y + (y1 - y) * e, a < 1 ? 1.3f - 0.3f * e : 1, a,
                    slide < 1 && s ? 7 * sinf(el / 28.0f) : 0);
        }
    }
    if (anim.on && level > was && tide > 0) {   /* the crabs the sea takes, the pearls it pays */
        const tide_pos before = *(now - 1);
        tide_pos w = before;
        tide_walk(&G.b, &w, m);
        int since = el - t.shove - REST_MS - TIDE_MS / 2, k = 0;
        for (int c = 0; c < TIDE_CELLS; c++) {
            if (G.b.h[c] <= was || G.b.h[c] > level) continue;
            at_cell(c, &x, &y);
            if (w.crab[c] && tide >= 1) drift(w.crab[c] - 1, x, y, (el - t.tide) / (float)FLOAT_MS);
            if (!w.pool[c] || since < 0) continue;
            bar_spot(w.pool[c] - 1, &x1, &y1);
            for (int i = 0; i < G.b.v[c]; i++, k++) {
                float f = clampf((since - 14 * (k % 6)) / (PEARL_MS - 90.0f), 0, 1), e = f * f * (3 - 2 * f);
                if (f >= 1) continue;
                float d = 0.3f * cell * (1 + 0.5f * sinf(ART_PI * f));
                float sx = x + (i - (G.b.v[c] - 1) / 2.0f) * 0.22f * cell;
                ui_put_c(t_pearl, sx + (x1 - sx) * e, y + (y1 - y) * e - 0.6f * cell * sinf(ART_PI * f), d, d);
            }
        }
    }
    if (mine) draw_targets(1);
    if (news) draw_news(1);
    if (hold.on && hold.drag && sel >= 0) {     /* the square it would go to, then the crab under the finger */
        int c = hit_cell(hold.x, hold.y);
        if (c >= 0 && c != sel && tide_legal(&G.b, now, TIDE_MOVE(sel, c))) {
            at_cell(c, &x, &y);
            ui_mark_select(x - cell / 2.0f, y - cell / 2.0f, (float)cell, (float)cell);
        }
    }
    if (hold.on && hold.drag && sel >= 0) crab_at(turn(), hold.x, hold.y, 1.15f, 1, 0);
    float step = anim.on ? G.ply - 1 + ui_ease(tide >= 1 && was == level ? slide : tide) : (float)G.ply;
    draw_chart(0, step);
    if (ui.f2f) draw_chart(1, step);
    draw_hint(mine);
    if (status() != GS_PLAY && ui_over()) draw_end();
}

/* ---- the pointer ------------------------------------------------------------------------------------------------- */
static int can_move(int c)                      /* a crab that has somewhere to go */
{
    int m[TIDE_MOVES], n = tide_moves(&G.b, tide_now(&G), m);
    for (int i = 0; i < n; i++)
        if (m[i] != TIDE_PASS && TIDE_FROM(m[i]) == c) return 1;
    return 0;
}

static int played(int m, int dropped)           /* a person's move, by a finger */
{
    int afloat = tide_now(&G)->sea[turn()];
    if (!play(m, 0, dropped)) return 0;
    if (TIDE_FROM(m) < TIDE_CELLS) gh_learnt(&hint[0]);
    if (afloat) gh_learnt(&hint[1]);            /* (seen, and another move liked better: enough) */
    return 1;
}

static void press(float x, float y)
{
    if (status() != GS_PLAY || moving()) return;
    place();
    const tide_pos *p = tide_now(&G);
    int c = hit_cell(x, y);
    if (c < 0) { sel = -1; return; }
    if (sel >= 0 && played(TIDE_MOVE(sel, c), 0)) return;
    if (p->crab[c] == p->side + 1) {
        if (!can_move(c)) { sel = -1; ui_sound(SND_DENY); return; }
        hold.on = 1;
        hold.was = sel == c;
        hold.drag = 0;
        hold.x0 = hold.x = x;
        hold.y0 = hold.y = y;
        sel = c;
        ui_sound(SND_TAP);
        return;
    }
    if (p->sea[p->side] && played(TIDE_MOVE(TIDE_SEA, c), 0)) return;
    sel = -1;
    ui_sound(SND_DENY);
}

static void motion(float x, float y)
{
    if (!hold.on) return;
    hold.x = x;
    hold.y = y;
    if (hypotf(x - hold.x0, y - hold.y0) > 0.3f * cell) hold.drag = 1;
    ui_animate();
}

static void release(float x, float y)
{
    if (!hold.on) return;
    int c = hit_cell(x, y), drag = hold.drag;
    hold.on = hold.drag = 0;
    if (status() != GS_PLAY || sel < 0) return;
    if (drag && c != sel) {
        if (c < 0 || !played(TIDE_MOVE(sel, c), 1)) ui_sound(SND_DENY);   /* it goes back, still chosen */
    } else if (hold.was) sel = -1;              /* a second tap: let go */
}

/* a tap on the crabs afloat in the bar: the squares they can land on */
static int bar_press(int player, float x, float y)
{
    const tide_pos *p = tide_now(&G);
    (void)x;
    (void)y;
    if (status() != GS_PLAY || moving() || player != p->side || !p->sea[player]) return 0;
    sel = sel == TIDE_SEA ? -1 : TIDE_SEA;
    ui_sound(SND_TAP);
    return 1;
}

static int can_pass(void)
{
    int m[TIDE_MOVES];
    return status() == GS_PLAY && !moving() && tide_moves(&G.b, tide_now(&G), m) == 1 && m[0] == TIDE_PASS;
}

static void pass(void) { play(TIDE_PASS, 0, 0); }

/* ---- the shell's pictures ---------------------------------------------------------------------------------------- */
/* the pearls (the new ones once they have flown in), then the crabs afloat on a little water */
static void bar(int player, box b)
{
    const tide_pos *p = tide_now(&G);
    int pearls = p->pearls[player], sea = p->sea[player];
    if (moving()) {
        const tide_pos *q = p - 1;
        times t = move_times();
        int el = (int)(ui_ms() - anim.t0);
        if (el < t.end - 80) pearls = q->pearls[player];
        if (el < t.end - 60 && sea > q->sea[player]) sea = q->sea[player];   /* (one on its way there) */
    }
    float x = ui_bar_number(b, t_pearl, pearls), d = 0.72f * ui.unit, gap = 0.14f * ui.unit;
    float room = b.x + b.w - x - 0.35f * ui.unit;
    if (sea > 1) gap = fminf(gap, (room - d * sea) / (sea - 1));
    for (int i = 0; i < sea; i++) {
        float cx = x + 0.35f * ui.unit + d / 2 + i * (d + gap), cy = b.y + b.h / 2, k = d / 2;
        if (cx + k > b.x + b.w + 1) break;
        ui_put_c(t_crab[player], cx, cy - 0.06f * d, d, d);
        ui_fill(cx - k, cy + 0.2f * d, d, 0.26f * d, 40, 140, 200, 190);
        ui_fill(cx - k, cy + 0.2f * d, d, fmaxf(1.5f, 0.05f * d), 240, 252, 255, 230);
    }
}

static void token(int player, int size, uint8_t *rgba) { tide_paint_crab(player, size, rgba); }

static void put_centred(uint8_t *o, int W, int H, const uint8_t *pic, int d, float x, float y)
{
    art_blend(o, W, H, pic, d, d, (int)lroundf(x - d / 2.0f), (int)lroundf(y - d / 2.0f));
}

/* the picker's cards: each beach whole, the tide half in, the crabs at their places; the menu's: a game going on, seen
 * from close */
static void thumb(int variant, int size, uint8_t *rgba)
{
    int menu = variant < 0;
    tide_game *g = malloc(sizeof *g);
    if (!g) return;
    tide_new(g, menu ? 2 : variant, menu ? 8 : 4);
    tide_pos p = *tide_now(g);
    int f = (int)fmaxf(2, 0.045f * size);
    float c = (size - 2 * f) / (menu ? 3.9f : (float)TIDE_N), x0 = (float)f, y0 = (float)f;
    uint8_t *o = malloc((size_t)size * size * 4), *pic = malloc((size_t)((int)c + 2) * ((int)c + 2) * 4);
    if (o && pic) {
        art_plank(size - 2 * f, size - 2 * f, f, o);
        uint8_t *in = malloc((size_t)(size - 2 * f) * (size - 2 * f) * 4);   /* the beach's part inside the frame */
        int S = size - 2 * f;
        if (in) {
            if (menu) {                         /* a staged moment, the middle of the rocks */
                memset(p.crab, 0, sizeof p.crab);
                memset(p.pool, 0, sizeof p.pool);
                x0 = -1.55f * c;
                y0 = -1.55f * c;
            } else x0 = y0 = 0;
            tide_sheet s = {in, S, S, x0, y0, c};
            tide_paint_beach(&s, &g->b);
            if (menu) {
                static const struct { int8_t x, y, who; } CRABS[] = {{3, 4, 1}, {4, 3, 2}, {3, 1, 2}};
                for (int i = 0; i < 3; i++) p.crab[TIDE_AT(CRABS[i].x, CRABS[i].y)] = (uint8_t)CRABS[i].who;
            }
            for (int k = 0; k < TIDE_CELLS; k++)
                if (g->b.v[k]) {
                    if (menu) p.pool[k] = (uint8_t)(k == TIDE_CELLS / 2 ? 1 : k % 3);
                    tide_paint_pool((int)c, g->b.v[k], p.pool[k], pic);
                    put_centred(in, S, S, pic, (int)c, x0 + (TIDE_X(k) + 0.5f) * c,
                                y0 + (TIDE_N - 0.5f - TIDE_Y(k)) * c);
                }
            tide_paint_water(&s, &g->b, 1);
            for (int k = 0; k < TIDE_CELLS; k++)
                if (p.crab[k]) {
                    int d = (int)((menu ? 0.95f : CRAB) * c);
                    tide_paint_crab(p.crab[k] - 1, d, pic);
                    art_flat_put(in, S, S, pic, d, x0 + (TIDE_X(k) + 0.5f) * c, y0 + (TIDE_N - 0.5f - TIDE_Y(k)) * c);
                }
            art_blend(o, size, size, in, S, S, f, f);
        }
        free(in);
        memcpy(rgba, o, (size_t)size * size * 4);
    }
    free(o);
    free(pic);
    free(g);
}

static const game tidepools_game = {
    .id = "tidepools", .order = 85, .variants = TIDE_BEACHES, .fill = 1,
    .thumb = thumb, .token = token, .start = start, .layout = layout, .draw = draw,
    .press = press, .motion = motion, .release = release, .undo = undo, .turn = turn, .status = status,
    .bar = bar, .bar_press = bar_press, .can_pass = can_pass, .pass = pass, .script = script, .busy = busy,
    .history = history,
};
REGISTER_GAME(tidepools_game)
