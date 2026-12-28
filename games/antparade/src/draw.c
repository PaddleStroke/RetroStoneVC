/*
 * Crumb Parade: video. A lawn seen from above (DESIGN.md "Screen and layers"):
 *   BG1 the UI (the house kit); BG2 the scent, BG3 the ground, both painted by ground.c; sprites: the drum major (OBJ 0),
 *   the ants (OBJ 1, the other nest's OBJ 6), the props (OBJ 2), the kit's (OBJ 3), the picnic (OBJ 4), the shoe, the robin
 *   and the can (OBJ 5).
 * Widescreen: more tall grass, the same garden. A phone held upright: a zoomed screen of 440 lines, and the garden turned
 * a quarter: the nest below, the picnic above, not a pixel of it different for the rules.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/antparade/LICENSE.
 */
#include "game.h"
#include "assets.h"
#include "house_ui.h"
#define HT_PIN_SLIDES 1          /* the panel slides in once and whole on an upright phone */
#include "house_tall.h"
#include <stdio.h>
#include <string.h>

/* the title logo: one 3-shade ramp per word (light, mid, dark) */
static const rs_color title_ramps[2][3] = {
    {RS_RGB8(255, 244, 176), RS_RGB8(252, 200, 84), RS_RGB8(214, 128, 52)},
    {RS_RGB8(255, 206, 196), RS_RGB8(244, 100, 96), RS_RGB8(176, 44, 80)}};
static const char TITLE[] = "CRUMB PARADE";
#define HUD_END   44            /* a wide screen: the score and the basket end here */
#define PAL_OTHER 6             /* OBJ: the other nest's ants */

static int shown_state = -1, shown_best = -1, shown_sign, shown_win;
static int shown_garden = -1;                   /* stage * 64 + garden: the ground that is painted; -2 the title's lawn */
static int shown_food = -1;
static int behind;                              /* the results are there: the garden's sprites stay behind the panel */
static int iris_r, iris_x, iris_y;              /* the picture is black out of this circle; r < 0: no iris (for the raster) */
static int reload;                              /* the next frame paints the scent again */
static int pen_x, pen_side, pen_moved;          /* the drum major: where he was, the side he looks to, frames since he moved */

static void raster(int line, void *user)
{
    (void)user;
    if (ht_narrow() && shown_state == ST_OVER) rs_bg_enable(RS_BG1, ht_pin_line(HT_PIN_PANEL, line));   /* (the panel slides in: once, not twice) */
    if (iris_r < 0) return;
    int dy = line - iris_y, w = dy * dy < iris_r * iris_r ? isqrt(iris_r * iris_r - dy * dy) : 0;
    rs_window(0, iris_x - w, iris_x + w);
}

static int map_w(void) { return rs_screen_width() > 512 ? 128 : 64; }

static void maps_setup(void)
{
    rs_bg_setup(RS_BG1, map_w(), 64, VR_BG1);           /* (64 rows: the panels slide in from under the screen) */
    ground_init();
    rs_bg_enable(RS_BG4, 0);
    rs_bg_enable(RS_BG3, 1);
}

void draw_init(void)
{
    rs_screen_origin(rs_screen_margin());               /* widescreen: the 320-px stage centred */
    hu_config hc = hu_defaults();       /* BG1 at VRAM 0, the kit at 0 on palette 0, the logo at 320 on palette 5 */
    hc.obj_tile = KIT_OBJ_TILE;         /* the kit sprites after the game's */
    hc.obj_vram = VR_OBJ;
    hc.obj_pal = 3;
    hu_init(&hc);
    maps_setup();
    rs_obj_base(VR_OBJ);
    rs_tiles_load(VR_OBJ, gm_obj_tiles, gm_obj_tile_count);
    rs_pal_load(RS_PAL_OBJ(0), gm_obj_pals, 48);        /* (the kit loaded OBJ 3) */
    rs_pal_load(RS_PAL_OBJ(4), gm_obj_pals + 64, 48);
    iris_r = -1;
    pen_side = 1;
    rs_raster(raster, NULL);
}

/* ---- sprites -------------------------------------------------------------------------------------------------------- */
static void spr_tile(int tile, int x, int y, int w, int h, int pal, int prio, int flags)
{
    if (x <= rs_screen_left() - w || x >= rs_screen_right() || y <= rs_screen_top() - h || y >= rs_screen_bottom()) return;
    rs_spr(x, y, tile, w, h, pal, behind && prio > 2 ? 2 : prio, flags);
}
static void spr(int id, int x, int y, int prio, int pal, int flags)
{
    const gm_sprite_def *d = &gm_spr[id];
    spr_tile(d->tile, x, y, d->w, d->h, pal >= 0 ? pal : d->pal, prio, flags);
}

/* an ant at x, y (its middle) that looks to ang (on the stage), its legs at step k */
static void draw_ant(int x, int y, int ang, int k, int pal, int prio)
{
    static const uint8_t pic[8] = {0, 1, 2, 1, 0, 3, 4, 3}, step[4] = {0, 1, 0, 2};
    int o = ((ang + 16) & 255) >> 5;
    spr(SPR_ANT + pic[o] * 3 + step[k & 3], x - 8, y - 8, prio, pal, o >= 3 && o <= 5 ? RS_SPR_HFLIP : 0);
}

/* eight dots round x, y, r px from it: red ones turn */
static void ring(int x, int y, int r, int red, int t)
{
    for (int i = 0; i < 8; i++) {
        int a = i * 32 + (red ? t * 2 : 0);
        spr(SPR_PING + red, x - 4 + isin(a + 64) * r / 4096, y - 4 + isin(a) * r / 4096, 3, -1, 0);
    }
}

/* where an ant is seen: one that falls in, or is lost in the tall grass, goes a last step the way it looked */
static void ant_xy(const ant *a, int *x, int *y)
{
    int far = a->st == AS_WET || a->st == AS_GONE ? (a->t < 13 ? a->t : 13) : 0, ang = sang_of(a->ang), u = (int)(a->u / Q8), v = (int)(a->v / Q8);
    *x = sx_of(u, v) + isin(ang + 64) * far / 4096, *y = sy_of(u, v) + isin(ang) * far / 4096;
}

/* the ant that has stood at the water or the tall grass the longest, NULL: none */
static const ant *waiting(const world *w)
{
    const ant *a = NULL;
    for (int i = 0; i < ANTS; i++) if (w->a[i].st == AS_WALK && w->a[i].wait == 1 && (!a || w->a[i].edge > a->edge)) a = &w->a[i];
    return a;
}

/* the ants in danger and the one that was lost, over everything else in the garden: a "!" each, and round the
 * one that has the least time a ring that closes in while a line can still fetch it; then the ring bursts, and a red cross stays on it until the panel comes */
static void draw_danger(const world *w)
{
    const ant *next = waiting(w);
    int lo = rs_screen_left() + 10, hi = rs_screen_right() - 10;
    for (int i = 0; i < ANTS; i++) {
        const ant *a = &w->a[i];
        int x, y;
        ant_xy(a, &x, &y);
        if (a->st >= AS_WET && w->phase == PH_LOST) {
            if (a->t < 24) ring(x, y, 8 + a->t * 2, 1, a->t);
            if (a->t >= 10) spr(SPR_CROSS, (x > hi ? hi : x < lo ? lo : x) - 8, y - (a->t < 14 ? 30 : 24), 3, -1, 0);
        }
        if (a->st != AS_WALK || a->wait != 1 || w->phase != PH_PLAY) continue;
        int left = edge_left(w, a), red = left < EDGE_RED, bx = x, by = y - 26 - (red ? (a->age / 4) % 2 * 2 : 0);
        if (!tall() && by < HUD_END && x > RS_SCREEN_W / 2 - 38 && x < RS_SCREEN_W / 2 + 38)     /* not under the score */
            bx = RS_SCREEN_W / 2 + (x < RS_SCREEN_W / 2 ? -38 : 38);
        spr(SPR_BANG + red, bx - 8, by, 3, -1, 0);
        if (a == next) ring(x, y, 10 + (left > 300 ? 300 : left) / 18, red, a->age);
    }
}

/* a line drawn through deep water is broken there: a red cross on the near shore, for a moment */
static void draw_breaks(const world *w)
{
    if (w->phase != PH_PLAY) return;
    for (int32_t i = w->tail; i + 1 < w->head; i++) {
        const dot *p = &w->d[i & (DOT_RING - 1)], *q = &w->d[(i + 1) & (DOT_RING - 1)];
        int du = q->u - p->u, dv = q->v - p->v, age = w->t - q->born;
        if (q->stroke == p->stroke || q->born - p->born > 40 || age > BREAK_T || du * du + dv * dv > 130 * 130) continue;
        if (water_depth(&w->g, p->u + du / 2, p->v + dv / 2) <= 0) continue;
        int fu = p->u - w->g.food_u, fv = p->v - w->g.food_v;
        if (fu * fu + fv * fv < (FOOD_R + 12) * (FOOD_R + 12)) continue;       /* (it had arrived; the next one is another nest's) */
        int d = isqrt(du * du + dv * dv);
        if (age < 16 || (age / 8) % 4) spr(SPR_CROSS, sx_of(p->u + du * 10 / d, p->v + dv * 10 / d) - 8, sy_of(p->u + du * 10 / d, p->v + dv * 10 / d) - 8, 3, -1, 0);
    }
}

static void draw_ants(const world *w)
{
    int left = w->rain.st == HZ_ON ? 1 : 0;
    for (int i = 0; i < ANTS; i++) {
        const ant *a = &w->a[i];
        int u = (int)(a->u / Q8), v = (int)(a->v / Q8), x, y, pal = a->nest ? PAL_OTHER : -1;
        ant_xy(a, &x, &y);
        switch (a->st) {
        case AS_WALK:
            if (w->phase == PH_WIN) {                   /* the picnic is over: they jump for joy */
                draw_ant(x, y - ((w->t / 6 + i) % 3 == 0 ? 3 : 0), 64, w->t / 6, pal, 2);
                break;
            }
            if (a->wait == 1 && w->phase == PH_PLAY) {      /* it dares not go on: it treads on the spot (draw_danger) */
                int red = edge_left(w, a) < EDGE_RED, jig = (a->age / (red ? 3 : 6)) & 1;
                if (red) x += jig * 2 - 1;
            }
            if (left && (u - w->rain.u) * (u - w->rain.u) + (v - w->rain.v) * (v - w->rain.v) < (RAIN_R + 6) * (RAIN_R + 6)) spr(SPR_LEAF, x - 8, y - 12, 2, -1, 0);
            if (a->carry) spr(SPR_BERRY + a->carry - 1, x - 8, y - 15 - (a->age / 5) % 2, 2, -1, 0);
            draw_ant(x, y, sang_of(a->ang), a->wait == 2 ? i : a->age / 4 + i, pal, 2);
            break;
        case AS_FED:
            if (a->t < 16) spr(SPR_PUFF + a->t / 6, x - 4, y - 6 - a->t / 3, 2, -1, 0);
            break;
        case AS_WET:
            if (a->t < 24)                              /* splash! */
                for (int k = -1; k < 2; k++) spr(SPR_DROP + (a->t > 16), x - 4 + k * (4 + a->t / 3), y - 6 - (k ? 3 : 4) * a->t / 4 + a->t * a->t / 26, 2, -1, 0);
            if (a->t < 60 || (a->t / 4) % 2) spr(SPR_SWIM + (a->t / 12) % 2, x - 8, y - 8, 1, pal, 0);
            break;
        case AS_FLAT:
            if (a->t < 56 || (a->t / 4) % 2) spr(SPR_FLAT, x - 8, y - 8, 1, pal, 0);
            break;
        case AS_GONE:
            if (a->t < 18) draw_ant(x, y, sang_of(a->ang), a->t / 3, pal, 2);
            else if ((a->t / 4) % 3) spr(SPR_LOST, x - 4 - (x > 280 ? 14 : x < 20 ? -14 : 0), y - 8 - a->t / 5, 2, -1, 0);
            break;
        default:
            break;
        }
    }
}

static void draw_food(const world *w)
{
    int s = w->need <= 0 ? FOOD_STATES : (w->quota - w->need) * FOOD_STATES / w->quota, x = sx_of(w->g.food_u, w->g.food_v), y = sy_of(w->g.food_u, w->g.food_v);
    int hop = w->events & EV_FED ? 1 : 0;
    if (s < FOOD_STATES) spr_tile(FOOD_TILE + s * 16, x - 16, y - 16 - hop, 32, 32, 4, 1, 0);
    else if (w->phase == PH_WIN && w->t < 70) hu_sparkle(x - hu_ui_x() - 12 + w->t * 7 % 20, y - 12 + w->t * 11 % 20, (w->t / 5) & 1, 2);
}

/* the shoe: its shadow grows, it falls the last few frames, stands, goes up again */
static void draw_shoe(const world *w)
{
    static const int warn[2] = SHOE_WARN;
    const hazard *h = &w->shoe;
    int x = sx_of(h->u, h->v), y = sy_of(h->u, h->v), all = pace(w, warn), up;
    if (h->st == HZ_WAIT) return;
    if (h->st == HZ_WARN) {
        int k = h->t * 4 / all, left = all - h->t;
        k = k > 3 ? 3 : k;
        if (left < 8) spr(SPR_SHOE, x - 24, y - 24 - left * 26, 3, -1, 0);
        if (h->t < 6 && h->t & 1) return;
        for (int q = 0; q < 4; q++) spr(SPR_DARK + k, x - (q & 1 ? 0 : 24), y - (q & 2 ? 0 : 24), 2, -1, (q & 1 ? RS_SPR_HFLIP : 0) | (q & 2 ? RS_SPR_VFLIP : 0));
        return;
    }
    up = h->st == HZ_OFF ? h->t * h->t * 3 / 4 : 0;
    if (h->st == HZ_ON && h->t < 16)                    /* dust */
        for (int i = 0; i < 8; i++) spr(SPR_PUFF + h->t / 6, x + isin(i * 32 + 64) * (24 + h->t) / 4096 - 4, y + isin(i * 32) * (24 + h->t) / 4096 - 4, 3, -1, 0);
    spr(SPR_SHOE, x - 24, y - 24 - up, 3, -1, 0);
}

static void draw_rain(const world *w)
{
    const hazard *h = &w->rain;
    int x = sx_of(h->u, h->v), y = sy_of(h->u, h->v), t = h->t;
    if (h->st == HZ_WARN) {                             /* the way it will go: drops on the edge, the can looks in */
        int e = h->dv > 0 ? 8 : GV - 8, x1 = sx_of(h->u, e), y1 = sy_of(h->u, e);
        if ((t / 6) % 2) spr(SPR_DROP + (t / 12) % 2, x1 - 10, y1 - 4, 3, -1, 0), spr(SPR_DROP + (t / 12 + 1) % 2, x1 + 4, y1, 3, -1, 0);
        x = tall() && h->dv < 0 ? x1 + 6 : x1 - 8, y = tall() ? y1 - 46 : h->dv > 0 ? y1 - 40 : y1 - 34;
        spr(SPR_CAN, x, y, 3, -1, 0);
        return;
    }
    if (h->st != HZ_ON) return;
    for (int i = 0; i < 18; i++) {                      /* it rains in its circle */
        int k = (t + i * 7) % 14, a = i * 91 + (t + i * 7) / 14 * 57, r = (a * 13) % RAIN_R, px = x + isin(a + 64) * r / 4096, py = y + isin(a) * r / 4096;
        spr(SPR_DROP + (k > 9), px - 4, py - 4 - (k > 9 ? 0 : (9 - k) * 4), 3, -1, 0);
    }
    spr(SPR_CAN, x - 6, y - 62 + hu_bob(t, 20, 1), 3, -1, 0);
}

static void draw_bird(const world *w, const view *v)
{
    const hazard *h = &w->bird;
    int x = sx_of(h->u, h->v), y = sy_of(h->u, h->v), t = h->t, s = x < RS_SCREEN_W / 2 ? 1 : -1;
    if (h->st == HZ_WAIT) return;
    if (h->st == HZ_WARN) {                             /* it glides in, its shadow under it */
        int left = BIRD_WARN - t, bx = x - s * left * 3, by = y - left * 2;
        spr(SPR_ROBIN + 2 + (t / 5) % 2, bx - 16, by - 24, 3, -1, s < 0 ? RS_SPR_HFLIP : 0);
        if (t & 1) for (int q = 0; q < 2; q++) spr(SPR_DARK, x - (q ? 0 : 24), y - 18, 1, -1, q ? RS_SPR_HFLIP : 0);
    } else if (h->st == HZ_ON) {
        static const int look[2] = BIRD_LOOK;
        int peck = 0, d = isin(sang_of(w->bird_dir) + 64) < 0, soon = pace(w, look) - t < 70;
        for (int i = 0; i < ANTS; i++) peck |= w->a[i].st == AS_EATEN && w->a[i].t < 14;
        if (v->touch && v->shoo && w->phase == PH_PLAY) spr(SPR_HAND, x - 5, y + (t / 12) % 2 * 4, 3, -1, 0);        /* (first: before the bird) */
        spr(SPR_ROBIN + (peck || (t / 9) % 7 == 6), x - 16, y - 24, 3, -1, d ? RS_SPR_HFLIP : 0);
        if (w->phase != PH_PLAY) return;
        spr(SPR_BANG + soon, x - 8, y - 42 - (soon ? (t / 4) % 2 * 2 : 0), 3, -1, 0);   /* shoo it! */
        if (!v->touch) spr(SPR_ARROW, x + 9, y - 42 + hu_bob(t, 24, 2), 3, -1, 0);
    } else if (t < 40) {
        spr(SPR_ROBIN + 2 + (t / 3) % 2, x - 16 + s * t * 4, y - 24 - t * t / 8, 3, -1, s < 0 ? RS_SPR_HFLIP : 0);
    }
}

/* the drum major: he runs in front of the line, and twirls when he has nothing to do */
static void draw_major(const world *w, const view *v)
{
    int u = (int)(w->pen_u / Q8), pv = (int)(w->pen_v / Q8), x = sx_of(u, pv), y = sy_of(u, pv), id, t = (int)w->frames;
    if (!v->paused) {
        if (x - (pen_x >> 16) > 0) pen_side = 1;
        if (x - (pen_x >> 16) < 0) pen_side = -1;
        pen_moved = pen_x == ((x << 16) | (y & 0xffff)) ? pen_moved + 1 : 0;
        pen_x = (x << 16) | (y & 0xffff);
    }
    if (w->phase == PH_LOST) id = SPR_M_SAD;
    else if (w->phase == PH_WIN) id = (t / 10) % 2 ? SPR_M_HAPPY : SPR_M_TWIRL, y -= (t / 5) % 4 == 0 ? 3 : 0;
    else if (w->pen_down) id = SPR_M_DRAW + (t / 5) % 2;
    else if (pen_moved < 4) id = SPR_M_RUN + (t / 5) % 2;
    else id = pen_moved < 40 || t % 160 < 40 ? SPR_M_TWIRL + (t / 4) % 4 : SPR_M_RUN;
    int fu = u - w->g.food_u, fv = pv - w->g.food_v;    /* he does not stand on the cake */
    if (!w->pen_down && pen_moved > 6 && fu * fu + fv * fv < 28 * 28) x += (pen_moved < 34 ? pen_moved - 6 : 28) * (tall() || x < 270 ? 1 : -1), y += 4;
    spr(id, x - 12, y - 28, 3, -1, pen_side < 0 ? RS_SPR_HFLIP : 0);
    if (pen_moved > 60 && t % 80 < 30 && w->phase == PH_PLAY) spr(SPR_NOTE + (t / 80) % 2, x + 8, y - 34 - t % 80 / 4, 3, -1, 0);
}

/* a newcomer: a hand on it. A line from there fetches it (the first garden: draw_hint shows the whole line) */
static void draw_fetch(const world *w, const view *v)
{
    const ant *a = waiting(w);
    if (!w->first || w->phase != PH_PLAY || !w->stage || w->stage > 3 || w->pen_down || !a) return;
    int x = sx_of((int)(a->u / Q8), (int)(a->v / Q8)), y = sy_of((int)(a->u / Q8), (int)(a->v / Q8)), t = (int)w->frames;
    if (v->touch) spr(SPR_HAND, x - 5, y + 4 - (t / 16) % 2 * 3, 3, -1, 0);
    else hu_glyph(HU_BTN_A, x - hu_ui_x() - 8, y + 8, (t / 16) % 2, 3);
}

/* a newcomer's line has faded: the hand (or the button) knocks at the nest, a new one is needed */
static void draw_again(const world *w, const view *v)
{
    if (!w->first || w->phase != PH_PLAY || w->stage > 3 || !w->drawn || w->pen_down || (w->stray && !w->stage)) return;
    for (int n = 0; n < w->g.nests; n++) {
        int x = sx_of(w->g.n[n].u, w->g.n[n].v), y = sy_of(w->g.n[n].u, w->g.n[n].v), t = (int)w->frames;
        if (!nest_thirsty(w, n)) continue;
        spr(SPR_ARROW, x - 8, y - 38 + hu_bob(t, 32, 3), 3, -1, 0);
        if (v->touch) spr(SPR_HAND, x - 5, y + 2 - (t / 16) % 2 * 3, 3, -1, 0);
        else hu_glyph(HU_BTN_A, x - hu_ui_x() - 8, y + 2, (t / 16) % 2, 3);
    }
}

/* the first garden: a hand draws the way round the puddle, until the player does; a newcomer sees it again when his line
 * does not begin at the nest, or led into the water */
static void draw_hint(const world *w, const view *v)
{
    int t = w->t % 130, k = t < 90 ? t : 90;
    if (w->phase != PH_PLAY || w->stage) return;
    if (!w->fed) spr(SPR_ARROW, sx_of(w->g.food_u, w->g.food_v) - 8, sy_of(w->g.food_u, w->g.food_v) - 36 + hu_bob(w->t, 32, 3), 3, -1, 0);
    if (w->pen_down || (w->drawn && !(w->first && (w->stray || !w->open[0])))) return;
    const ant *a = waiting(w);                          /* one waits at the puddle: the way begins there */
    int n = a ? (int)(a->u / Q8) - 12 : w->g.n[0].u, all = w->g.food_u - n - 14, up = a ? 58 : 52;
#define AT(i) n + 8 + all * (i) / 90, w->g.n[0].v - up * isin((i) * 128 / 90) / 4096
    if (t < 118 || (t & 2))
        for (int i = 4; i <= k; i += 6) hu_sparkle(sx_of(AT(i)) - hu_ui_x() - 4, sy_of(AT(i)) - 4, (t / 6 + i / 6) & 1, 3);
    if (v->touch) spr(SPR_HAND, sx_of(AT(k)) - 5, sy_of(AT(k)), 3, -1, 0);
    else {
        int x = sx_of(AT(k)), y = sy_of(AT(k));
        hu_glyph(HU_BTN_A, x - hu_ui_x() - 17, y + 2, 1, 3), hu_glyph(HU_BTN_DPAD, x - hu_ui_x() + 1, y + 2, 1, 3);
    }
#undef AT
}

/* ---- the HUD: the score, what the streak makes of an ant; under it the ants to feed yet ------------------------------------ */
static void draw_hud(const world *w)
{
    int top = rs_screen_top(), y = top + 8, mid = RS_SCREEN_W / 2, ux = hu_ui_x(), step = 19;
    if (rs_screen_height() > RS_SCREEN_H) {
        int x0, x1;
        ht_view_px(&x0, &x1);
        y = top + 14, step = 24;
        mid = (x0 + x1) / 2 + ux;
    }
    hu_number(w->score, mid - ux, y, 3);
    int s = w->streak >= STREAK_3 ? 2 : w->streak >= STREAK_2, half = w->score > 999 ? 26 : w->score > 99 ? 20 : 14;
    if (s) spr(SPR_TIMES + s - 1, mid - half - 18, y, 3, -1, 0);
    if (w->pop_t < 30 && w->pop > 3 && w->phase == PH_PLAY) {   /* a berry, a robin sent off */
        spr(SPR_PLUS, mid + half + 2, y + 4 - w->pop_t / 6, 3, -1, 0);
        hu_number_at(w->pop, mid + half + 12 - ux, y - w->pop_t / 6, -1, 3);
    }
    int n = w->need > 9 ? 24 : 12, x = mid - (18 + n) / 2;
    y += step;
    spr(SPR_BASKET, x, y, 3, -1, 0);
    hu_number_at(w->need > 0 ? w->need : 0, x + 18 - ux, y, -1, 3);
}

/* fed, and no ant had to wait for its line: + 10 */
static void draw_worth(const world *w)
{
    int cx = RS_SCREEN_W / 2, t = w->t - 14, y = 92;
    if (!w->clean) return;
    if (w->t == 12) hu_panel(14, 10, 12, 5);
    if (t < 0) return;
    int in = t < 10 ? 12 - hu_ease_back(t, 10, 12) : 0;
    spr(SPR_BASKET, cx - 32, y + in, 3, -1, 0), spr(SPR_PLUS, cx - 10, y + 4 + in, 3, -1, 0);
    hu_number_at(CLEAN_BONUS, cx + 3 - hu_ui_x(), y + 1 + in, -1, 3);
    if (t > 8) hu_sparkle(cx - hu_ui_x() - 36 + t % 5 * 3, y - 2 + t % 3 * 5, (t / 5) & 1, 3);
}

/* confetti over the picnic */
static void draw_confetti(const world *w)
{
    int x = sx_of(w->g.food_u, w->g.food_v), y = sy_of(w->g.food_u, w->g.food_v), t = w->t;
    if (t > 70) return;
    for (int i = 0; i < 16; i++) {
        int a = i * 16 + 7, v = 30 + i * 37 % 26, k = t < 24 ? t : 24 + (t - 24) / 6;
        spr(SPR_BIT + i % 3, x + isin(a + 64) * v * k / 24 / 4096 - 4, y + isin(a) * v * k / 24 / 4096 + t * t / 260 - 4, 3, -1, (t / 6 + i) & 1 ? RS_SPR_VFLIP : 0);
    }
}

/* ---- the UI ---------------------------------------------------------------------------------------------------------- */
static void food_load(int kind)
{
    if (shown_food == kind) return;
    shown_food = kind;
    rs_tiles_load(VR_OBJ + FOOD_TILE, gm_food_tiles + kind * FOOD_STATES * 16 * RS_TILE_BYTES, FOOD_STATES * 16);
}

/* the title's parade: out of the nest, the drum major in front, to a cake that gets smaller; then the next cake */
static void draw_parade(int cx, int half, int y0, int y1, int t)
{
    enum { MARCH = 11, GAP = 19 };
    if (half > 150) half = 150;
    int len = 2 * half - 48, all = (len + MARCH * GAP + 70) * 4 / 3, loop = t / all, at = t % all * 3 / 4, y = (y0 + y1) / 2 + (ht_narrow() ? 5 : 12), eaten = 0;
    int x0 = cx - half + 24, x1 = cx + half - 24;
    food_load(loop % FOODS);
    for (int i = 1; i <= MARCH; i++) eaten += at - 10 - i * GAP >= len - 12;
    spr(SPR_NEST, x0 - 16, y - 18, 3, -1, 0);
    if (eaten < MARCH) spr_tile(FOOD_TILE + eaten * FOOD_STATES / MARCH * 16, x1 - 16, y - 22, 32, 32, 4, 3, 0);
    else if (at < len + MARCH * GAP + 50) hu_sparkle(x1 - 10 + at * 7 % 16, y - 16 + at * 5 % 18, (at / 5) & 1, 3);
    if (at < len - 6) {
        spr((t / 90) % 3 == 2 ? SPR_M_TWIRL + (t / 4) % 4 : SPR_M_RUN + (t / 7) % 2, x0 + at - 12, y - 24, 2, -1, 0);
        if (t % 50 < 30 && at > 20) spr(SPR_NOTE + (t / 50) % 2, x0 + at + 12, y - 24 - t % 50 / 3, 3, -1, 0);
    } else {
        spr((t / 12) % 2 ? SPR_M_HAPPY : SPR_M_TWIRL, x1 - 38, y - 24 - 14, 1, -1, 0);
    }
    for (int i = 1; i <= MARCH; i++) {
        int p = at - 10 - i * GAP;
        if (p >= 0 && p < len - 12) draw_ant(x0 + p, y, 0, t / 5 + i, i > 7 ? PAL_OTHER : -1, 2);
    }
}

static void draw_title(const view *v)
{
    int t = v->st_t;
    if (!ht_narrow()) {
        if (shown_state != ST_TITLE) hu_logo(TITLE, title_ramps, 2, 3, 0);
        hu_title_draw(t, v->best);
        hu_title_sprites(t, NULL, NULL);
        draw_parade(RS_SCREEN_W / 2, (rs_screen_right() - rs_screen_left()) / 2, 104, 156, t + 40);
        return;
    }
    ht_title tc = {.verb = HTR(PLAY), .max_players = 1, .top = HT_ROW_SLOTS, .hint = NULL, .airy = 1};
    ht_title_out o;
    int a, b;
    if (shown_state != ST_TITLE) ht_logo(TITLE, title_ramps, 2, HT_ROW_LOGO, 0);
    ht_title_draw(&tc, t, v->best, &o);
    ht_title_sprites(&tc, &o, t, NULL, NULL);
    ht_view_px(&a, &b);
    draw_parade(ht_mid_x(), (b - a) / 2, o.gap_y0, o.gap_y1, t + 40);
}

static void draw_over(const world *w, const view *v, int slide)
{
    int t = v->st_t, first = shown_state != ST_OVER || t == RETRY_LOCK, medal = run_medal(w);
    const char *back = HTR(BACK_TITLE);
    if (ht_narrow()) {
        if (first) { ht_banner(4, HTR(GAME_OVER)); ht_gameover_panel(v->new_best, NULL, back); }
        ht_gameover_sprites(w->score, v->best, medal, t, slide);
        ht_retry_line_at(ht_gameover_retry_row(NULL), t, RETRY_LOCK, back);
    } else {
        if (first) { hu_banner(4, HTR(GAME_OVER)); hu_gameover_panel(1, v->new_best, w->score, 0); }
        hu_gameover_sprites(1, w->score, 0, v->best, medal, t, slide);
        hu_retry_line(t, RETRY_LOCK, back);
    }
}

static void iris_at(int u, int v, int r) { iris_r = r, iris_x = sx_of(u, v), iris_y = sy_of(u, v); }

static void draw_garden(const world *w)
{
    int key = w->stage * 64 + w->id * 2 + w->mirror;
    if (key != shown_garden) {
        shown_garden = key;
        ground_begin(&w->g, w->stage / 3 % DAYS);
        scent_clear();
        if (w->phase != PH_ENTER) ground_step(1);
        food_load(w->stage % FOODS);
        pen_moved = 99;
    }
    if (!ground_ready()) ground_step(0);
}

void draw_frame(const world *w, const view *v)
{
    int play = v->state == ST_PLAY, slide = v->state == ST_OVER ? hu_slide_in(v->st_t, 20, 200) : 0, phase = w->phase;
    ht_pin(play ? HT_PIN_OFF : v->state == ST_TITLE ? HT_PIN_TITLE : HT_PIN_PANEL);
    rs_bg_scroll(RS_BG1, 0, -slide);
    rs_bg_scroll(RS_BG2, -hu_shake_x(), -hu_shake_y());
    rs_bg_scroll(RS_BG3, -hu_shake_x(), -hu_shake_y());

    if (v->state != shown_state || v->best != shown_best) {
        hu_clear();
        shown_state = -1;
    }
    rs_oam_clear();
    behind = v->state == ST_OVER;
    iris_r = -1;
    if (play && phase == PH_ENTER) iris_at(w->g.n[0].u, w->g.n[0].v, hu_ease_in(w->t > 9 ? w->t - 9 : 0, ENTER_T - 9, 470));
    if (play && phase == PH_WIN && w->t > WIN_T - DARK_T) iris_at(w->g.food_u, w->g.food_v, 440 - hu_ease_out(w->t - WIN_T + DARK_T, DARK_T - 1, 440));
    rs_clip_black(iris_r >= 0 ? RS_WIN1_OUT : 0);

    if (v->state == ST_TITLE) {
        if (shown_garden != -2) ground_begin(NULL, 0), shown_garden = -2;
        draw_title(v);
    } else {
        draw_garden(w);
    }
    if (v->state == ST_OVER) draw_over(w, v, slide);
    int sign = play && (phase == PH_ENTER || (phase == PH_PLAY && w->t < 50 && !w->pen_down && w->stage)), won = play && phase == PH_WIN && w->t >= 12;
    if (play && (sign != shown_sign || won != shown_win || shown_state != ST_PLAY)) {
        char s[40];
        hu_clear();
        snprintf(s, sizeof s, "%s %d", HTR(LEVEL), w->stage + 1);
        if (sign) hu_text(ht_narrow() ? ht_center(s, 0) : hu_center(s, 0), tall() ? sy_of(0, 0) / 8 + 3 : 7, s);     /* (a phone: on the dark grass) */
    }
    shown_sign = sign;
    shown_win = won;
    if (v->state != ST_TITLE) {
        if (play) draw_hud(w);
        if (play && !v->paused) {
            if (phase == PH_WIN) draw_worth(w);
            draw_hint(w, v);
            draw_again(w, v);
            draw_fetch(w, v);
        }
        draw_danger(w);
        if (play) draw_breaks(w);
        draw_shoe(w);
        draw_rain(w);
        draw_bird(w, v);
        if (phase == PH_WIN) draw_confetti(w);
        draw_major(w, v);
        draw_ants(w);
        for (int i = 0; i < w->g.treats; i++)
            if (!w->treat_st[i]) spr(SPR_BERRY + i, sx_of(w->treat_u[i], w->treat_v[i]) - 8, sy_of(w->treat_u[i], w->treat_v[i]) - 9 + hu_bob((int)w->frames + i * 19, 50, 1), 2, -1, 0);
        draw_food(w);
        for (int i = 0; i < w->g.nests; i++) spr(SPR_NEST, sx_of(w->g.n[i].u, w->g.n[i].v) - 16, sy_of(w->g.n[i].u, w->g.n[i].v) - 16, 1, -1, 0);
        if (reload) scent_repaint(w), reload = 0;
        scent_draw(w);
    }
    rs_bg_enable(RS_BG2, v->state != ST_TITLE);
    rs_bg_enable(RS_BG1, !play || v->paused || sign || phase == PH_WIN);     /* (nothing in it while the ants walk: the HUD is sprites) */
    shown_state = v->state;
    shown_best = v->best;
    ht_pause(v->paused, 13);
}

/* ---- save states (main.c) ---- */
/* a state saved on a screen of another size brings that size's maps: this screen's again, the UI redrawn */
void draw_state_loaded(void)
{
    if (!ht_shape_reset() && rs_bg_map_w(RS_BG1) == map_w()) return;
    maps_setup();
    ground_shape_changed();
    reload = 1;
    shown_state = -1;
}

#define S(v) rs_state_var("draw." #v, &(v), sizeof(v))
void draw_state(void)
{
    S(shown_state); S(shown_best); S(shown_sign); S(shown_win); S(shown_garden); S(shown_food); S(iris_r); S(iris_x); S(iris_y);
    S(pen_x); S(pen_side); S(pen_moved); S(reload); S(behind);
    ground_state();
    RS_STATE_RASTER(raster);
}
#undef S
