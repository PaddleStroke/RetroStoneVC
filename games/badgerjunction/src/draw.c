/*
 * Badger Junction: video. A small junction seen from above (DESIGN.md "Screen and layers"):
 *   BG1 the UI (the house kit); BG3 the yard (yard.c), whose hill and roofs lie over the trains; sprites: the badger (OBJ 0), the
 *   trains in the colours of the four sheds (OBJ 1, 4, 5, 6: the same tiles), the props (OBJ 2), the kit's (OBJ 3).
 * Widescreen: more hill on the left, more grass on the right, the same yard. A phone held upright: a zoomed screen of 440 lines
 * and the yard turned a quarter: the tunnels above, the sheds below, not a pixel of it different for the rules. The cars and the
 * levers are loaded turned as well; the signs, the badger and the props always stand upright.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/badgerjunction/LICENSE.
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
    {RS_RGB8(255, 255, 250), RS_RGB8(206, 210, 230), RS_RGB8(122, 124, 158)},
    {RS_RGB8(255, 206, 150), RS_RGB8(244, 92, 84), RS_RGB8(166, 30, 72)}};
static const char TITLE[] = "BADGER JUNCTION";
#define SIGN_U      13                  /* a sign waits on the hill here, then goes along with its train */
#define SHED_U      301
#define ANGLES      4

static int shown_state = -1, shown_best = -1;
static int loaded = -1;                         /* the turning sprites: 0 as on a wide screen, 1 turned */
static int behind;                              /* the results are there: the yard's sprites stay behind the panel */
static int bx, by, bt, bside;                   /* the badger: where he is (Q4 of the yard), frames since he came there, the side he looks to */
static int arrived[LANES];                      /* frames since a train came home there */

static void raster(int line, void *user)
{
    (void)user;
    if (ht_narrow() && shown_state == ST_OVER) rs_bg_enable(RS_BG1, ht_pin_line(HT_PIN_PANEL, line));   /* (the panel slides in: once, not twice) */
}

static int map_w(void) { return rs_screen_width() > 512 ? 128 : 64; }

static void maps_setup(void)
{
    rs_bg_setup(RS_BG1, map_w(), 64, VR_BG1);           /* (64 rows: the panels slide in from under the screen) */
    bj_yard_init();
    rs_bg_enable(RS_BG2, 0);
    rs_bg_enable(RS_BG4, 0);
    rs_bg_enable(RS_BG3, 1);
}

/* the sprites that lie on the ground, turned or not: rows and columns change places */
static void sprites_turn(int turn)
{
    if (loaded == turn) return;
    loaded = turn;
    for (int i = 0; i < SPR_COUNT; i++) {
        const gm_sprite_def *d = &gm_spr[i];
        int n = d->w / 8;
        if (!d->turn) continue;
        for (int k = 0; k < n * n; k++) {
            const uint8_t *p = gm_obj_tiles + (d->tile + (turn ? k % n * n + k / n : k)) * RS_TILE_BYTES;
            uint8_t t[64];
            for (int q = 0; q < 64; q++) {
                int x = turn ? q >> 3 : q & 7, y = turn ? q & 7 : q >> 3;
                t[q] = x & 1 ? p[y * 4 + x / 2] & 15 : p[y * 4 + x / 2] >> 4;
            }
            rs_tiles_load8(VR_OBJ + d->tile + k, t, 1);
        }
    }
}

void bj_draw_init(void)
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
    loaded = 0;
    rs_pal_load(RS_PAL_OBJ(0), gm_obj_pals, 48);        /* (the kit loaded OBJ 3) */
    rs_pal_load(RS_PAL_OBJ(4), gm_obj_pals + 64, 48);
    bt = 99, bside = 1, bx = 160 * 16, by = 48 * 16;
    rs_raster(raster, NULL);
}

/* ---- sprites -------------------------------------------------------------------------------------------------------------------- */
/* prio 0: on the ground, under the hill and the roofs; 3: over all */
static void spr(int id, int x, int y, int prio, int pal, int flags)
{
    const gm_sprite_def *d = &gm_spr[id];
    if (x <= rs_screen_left() - d->w || x >= rs_screen_right() || y <= rs_screen_top() - d->h || y >= rs_screen_bottom()) return;
    rs_spr(x, y, d->tile, d->w, d->h, pal >= 0 ? pal : d->pal, behind && prio > 1 ? 1 : prio, flags);
}
/* ... its middle at u, v of the yard, dx, dy px off on the stage */
static void at(int id, int u, int v, int dx, int dy, int prio, int pal, int flags)
{
    const gm_sprite_def *d = &gm_spr[id];
    spr(id, bj_sx(u, v) - d->w / 2 + dx, bj_sy(u, v) - d->h / 2 + dy, prio, pal, flags);
}
static void spark(int x, int y, int f, int prio) { hu_sparkle(x - hu_ui_x(), y, f & 1, behind ? 1 : prio); }

static int car_picture(const bj_train *t, int car)
{
    static const uint8_t pic[TK_COUNT][2] = {{SPR_C_LOCO, SPR_C_COACH}, {SPR_C_DIESEL, SPR_C_WAGON}, {SPR_C_RAILCAR, SPR_C_RAILCAR}, {SPR_C_LOCO, SPR_C_COACH}};
    return pic[t->kind][car > 0];
}

/* the trains, each with its sign on every roof. In the crash's first frames they tremble */
static void draw_trains(const bj_world *w)
{
    int shake = w->phase == PH_CRASH && w->t < 22 ? (w->t / 2 % 2 ? 2 : -2) : 0;
    for (int pass = 0; pass < 2; pass++)                /* (all the signs first: they lie on top) */
        for (int i = 0; i < TRAINS; i++) {
            const bj_train *t = &w->tr[i];
            int hit = i == w->crash_a || i == w->crash_b;
            if (t->st == TR_NONE) continue;
            for (int c = 0; c < t->cars; c++) {
                int u = bj_car_u(t, c), v = bj_track_v(t, u);
                if (u < 14 || u > SHED + 26) continue;
                if (!pass) {
                    if (u >= 26 || c) at(SPR_SIGN + t->to, u, v, hit ? shake : 0, 0, 0, gm_paint_obj[t->to], 0);
                    continue;
                }
                int dv = bj_track_v(t, u + 8) - bj_track_v(t, u - 8), up = dv < 0, a = ((up ? -dv : dv) * (ANGLES - 1) + 8) / 16;
                at(car_picture(t, c) + (a >= ANGLES ? ANGLES - 1 : a), u, v, hit ? shake : 0, 0, 0, gm_paint_obj[t->to], up ? (bj_tall() ? RS_SPR_HFLIP : RS_SPR_VFLIP) : 0);
            }
        }
}

/* what comes: its sign on the hill, over its tunnel, what kind it is above it; then the sign goes out with it */
static void draw_signals(const bj_world *w)
{
    for (int i = 0; i < TRAINS; i++) {
        const bj_train *t = &w->tr[i];
        if (t->st != TR_ON) continue;
        int u = bj_car_u(t, 0), v = LANE_V(t->lane[0]), left = (int)((MOUTH * Q8 - t->nose) / t->v), hop = t->age < 12 ? 12 - hu_ease_back(t->age, 12, 12) : 0;
        if (u >= 26) continue;
        if (left > 0 && left < 50 && (left > 24 || (left / 4) % 2)) at(SPR_LAMP, MOUTH - 3, v, 0, 0, 3, -1, 0);       /* its light in the tunnel */
        at(SPR_BIG + t->to, u < SIGN_U ? SIGN_U : u, v, 0, -hop, 3, gm_paint_obj[t->to], 0);
        if (u < SIGN_U + 4 && t->kind != TK_COACH) {    /* (the common kind says nothing: a picture there is news) */
            if (bj_tall()) at(SPR_MINI + t->kind, SIGN_U - 18, v, 0, -hop, 3, -1, 0);
            else at(SPR_MINI + t->kind, SIGN_U + 4, v + 17, 0, 0, 3, -1, 0);
        }
        if (t->age < 40 && (t->age / 5) % 2 == 0)       /* here! */
            for (int k = 0; k < 4; k++) at(SPR_RING, SIGN_U + (k & 1 ? 12 + t->age / 8 : -12 - t->age / 8), v + (k & 2 ? 12 + t->age / 8 : -12 - t->age / 8), 0, 0, 3, -1, 0);
    }
}

/* two trains will touch if nobody does anything: a red cross blinks over the place, as early as something can be done about it */
#define MEET_AHEAD  240                 /* frames */
static void draw_meeting(const bj_world *w)
{
    int u, v;
    if (w->phase == PH_PLAY && w->frames / 8 % 3 && bj_meet(w, MEET_AHEAD, &u, &v)) at(SPR_CROSS, u, v, 0, 0, 3, -1, 0);
}
/* the way each train will take if nobody touches a switch: dots of its colour run ahead of it; at the end a gold one, or a red
 * cross where it would be wrong */
static void draw_ways(const bj_world *w)
{
    int right = 0, wrong = 0, u;
    if (w->phase != PH_PLAY) return;
    for (int i = 0; i < TRAINS; i++) {
        bj_train t = w->tr[i];
        uint8_t l[COLS + 1];
        if (t.st != TR_ON) continue;
        int out = bj_out(w, &t, l), nose = (int)(t.nose >> 8), from = nose + 10 > MOUTH + 4 ? nose + 10 : MOUTH + 4, step = bj_tall() ? 16 : 24;
        if (nose > ZONE1(2)) continue;
        memcpy(t.lane, l, sizeof l);
        t.at = COLS;
        if (out != t.to) wrong |= 1 << out;
        else right |= 1 << out;
        for (u = from / step * step + (int)(w->frames / 3 + (unsigned)i * 5) % step; u < SHED - 16; u += step)
            if (u >= from) at(SPR_DOT, u, bj_track_v(&t, u), 0, 0, 0, gm_paint_obj[t.to], 0);
    }
    for (int k = 0; k < LANES; k++) {                   /* one mark of a kind at a shed, side by side if there are both */
        int both = (right & wrong) >> k & 1;
        if (wrong >> k & 1) at(SPR_NO, SHED - 9, LANE_V(k) - both * 6, 0, 0, 0, -1, 0);
        if (right >> k & 1) at(SPR_RING, SHED - 5, LANE_V(k) + both * 9, 0, 0, 0, -1, 0);
    }
}

#define HAND_HOME   3
static int hand_on(const bj_world *w, const bj_view *v, int *train);
static void draw_sheds(const bj_world *w, const bj_view *v)
{
    int i, wants = hand_on(w, v, &i) >= 0 ? w->tr[i].to : -1;
    for (int k = 0; k < LANES; k++) {
        int hop = arrived[k] < 24 ? hu_bob(arrived[k] * 2 + 16, 24, 4) : 0, y = LANE_V(k);
        int wrong = w->phase == PH_CRASH && w->crash == CR_SHED;
        if (wrong && w->tr[w->crash_a].to == k && w->t > 26) hop = -hu_bob(w->t, 20, 4);
        if (k == wants) hop = hu_bob((int)w->frames, 32, 3);
        if (arrived[k] < 30) {
            int f = arrived[k];
            for (i = 0; i < 6; i++) spark(bj_sx(SHED_U, y) - 4 + ((i % 3) - 1) * (8 + f / 2), bj_sy(SHED_U, y) - 4 + (i / 3 * 2 - 1) * (7 + f / 2), f / 5 + i, 3);
        }
        at(SPR_BIG + k, SHED_U, y, 0, hop, 3, gm_paint_obj[k], 0);
    }
}

static void draw_levers(const bj_world *w, const bj_view *v)
{
    for (int s = 0; s < SWITCHES && w->phase == PH_PLAY; s++) {      /* (a crash: only the two trains) */
        int u = ZONE0(bj_switch_col(s)) + ZONE / 2, y = LANE_V(bj_switch_lane(s)) + LANE / 2;
        int t = w->shook[s], k = t < 24 ? (t / 3 % 2 ? 3 : -3) : 0, hop = t < 6 ? t * 4 : t < 24 ? 24 : t < 30 ? (30 - t) * 4 : 0;
        if (!v->touch && s == w->cur && w->phase == PH_PLAY) {  /* the D-pad's cursor */
            int r = 15 + ((int)w->frames / 12) % 2;
            for (int q = 0; q < 4; q++) at(SPR_CORNER, u, y, (q & 1 ? r - 8 : 8 - r), (q & 2 ? r - 8 : 8 - r), 3, -1, (q & 1 ? RS_SPR_HFLIP : 0) | (q & 2 ? RS_SPR_VFLIP : 0));
        }
        if (w->lock[s]) at(SPR_SHUT, u, y, k, -hop, hop ? 3 : 0, -1, 0);    /* (a refused tap: it jumps out from under the finger) */
        else at(SPR_LEVER + w->sw[s], u, y, 0, w->last_sw == s && w->throws && (int32_t)w->frames - w->last_throw < 6 ? 2 : 0, 0, -1, 0);
    }
}

/* a newcomer, until three trains are home: the hand (or the button) on the switch that the train on a wrong way needs; for the
 * first one soon, for the others only after a while. -1: no hand now */
static int hand_on(const bj_world *w, const bj_view *v, int *train)
{
    if (!v->hand || w->home >= HAND_HOME || w->phase != PH_PLAY) return -1;
    int s = bj_help(w, train);
    return s >= 0 && w->tr[*train].age >= (w->taught ? 100 : 40) ? s : -1;      /* (first one looks at what comes) */
}
static void draw_hand(const bj_world *w, const bj_view *v)
{
    int i, s = hand_on(w, v, &i), t = (int)w->frames, press = t / 32 % 2;
    if (s < 0) return;
    int u = ZONE0(bj_switch_col(s)) + ZONE / 2, y = LANE_V(bj_switch_lane(s)) + LANE / 2;
    if (v->touch) at(SPR_HAND, u, y, 4, 15 - press * 5, 3, -1, 0);
    else if (w->cur == s) hu_glyph(HU_BTN_A, bj_sx(u, y) - hu_ui_x() - 8, bj_sy(u, y) + 12, press, 3);
    else hu_glyph(HU_BTN_DPAD, bj_sx(u, y) - hu_ui_x() - 8, bj_sy(u, y) + 12, press, 3);
}
/* ... and what that would do, each time it presses: gold beads to the right shed (they lie under trains and levers) */
static void draw_promise(const bj_world *w, const bj_view *v)
{
    int i, s = hand_on(w, v, &i);
    if (s < 0 || !((int)w->frames / 32 % 2)) return;
    bj_world x = *w;
    bj_train g = w->tr[i];
    x.sw[s] ^= 1;
    bj_out(&x, &w->tr[i], g.lane);
    g.at = COLS;
    for (int b = ZONE0(bj_switch_col(s)) + 8; b < SHED - 4; b += 12) if (b > (int)(g.nose >> 8) + 6) at(SPR_RING, b, bj_track_v(&g, b), 0, 0, 0, -1, 0);
}

/* the badger runs along the green to the switch that was thrown last, and pulls */
static void draw_badger(const bj_world *w, int still)
{
    static const int16_t home[SWITCHES][2] = {{80, 96}, {80, 96}, {160, 48}, {240, 96}, {240, 96}};
    int s = w->last_sw, tx = home[s][0] * 16, ty = home[s][1] * 16, dx = tx - bx, dy = ty - by, id, t = (int)w->frames, far = dx || dy;
    if (!still && far) {
        int d = (dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy), v = d > 60 ? d / 5 : d;
        bx += dx * v / d, by += dy * v / d;
        int side = bj_tall() ? dy : dx;
        if (side) bside = side > 0 ? 1 : -1;
        bt = 0;
    } else if (!still && bt < 999) bt++;
    if (w->phase == PH_CRASH) id = SPR_B_SAD;
    else if (far) id = SPR_B_RUN + (t / 4) % 2;
    else if ((int32_t)w->frames - w->last_throw < 24 && w->throws) id = SPR_B_PULL + (bt > 4);
    else if (w->pop_t < 40 && w->pop >= HONEY_POINTS) id = SPR_B_CHEER + (w->pop_t / 5) % 2;
    else id = SPR_B_STAND + (t % 150 < 6);
    at(id, bx / 16, by / 16, 0, -4 + (w->phase == PH_CRASH && w->t < 60 ? w->t / 4 % 2 : 0), 0, -1, bside < 0 ? RS_SPR_HFLIP : 0);
}

static void draw_smoke(const bj_world *w)
{
    for (int i = 0; i < TRAINS; i++) {
        const bj_train *t = &w->tr[i];
        if (t->st != TR_ON || t->kind == TK_RAILCAR || t->kind == TK_FREIGHT || w->phase != PH_PLAY) continue;
        int k = t->age % 26, u = bj_car_u(t, 0) + 6 - k * t->v / Q8;
        if (u < MOUTH || u > SHED || k > 20) continue;
        at(SPR_PUFF + k / 7, u, bj_track_v(t, u), 3 + k / 5, -6 - k / 2, 0, -1, 0);
    }
}

static void draw_honey(const bj_world *w)
{
    const bj_honey *h = &w->honey;
    int u = ZONE1(h->col) + 8, v = LANE_V(h->lane);
    if (!h->on || (h->t > HONEY_LIFE - 90 && (h->t / 6) % 2)) return;
    if (h->t % 70 < 16) spark(bj_sx(u, v) + 2, bj_sy(u, v) - 10, h->t / 6, 0);
    at(SPR_HONEY, u, v, 0, -1 + hu_bob(h->t, 40, 1), 0, -1, 0);
}

/* ---- the crash: what hit what ---------------------------------------------------------------------------------------------------------- */
static void draw_crash(const bj_world *w)
{
    int t = w->t, u = w->crash_u, v = w->crash_v;
    if (w->phase != PH_CRASH) return;
    if (w->crash == CR_SHED) {
        int to = w->tr[w->crash_a].to, y = LANE_V(to);
        if (t > 3) at(SPR_CROSS, SHED_U, v, 0, t < 8 ? t - 8 : 0, 3, -1, 0);           /* not here ... */
        if (t < 14) at(SPR_BANG + (t / 4) % 2, SHED - 2, v, 0, 0, 3, -1, 0);
        at(SPR_BIG + to, SHED - 14 - (t > 10 ? 10 : t), v, 0, 0, 3, gm_paint_obj[to], 0);      /* ... its sign, once more, big ... */
        if (t > 26) {                                   /* ... but there */
            for (int k = 0; k < 8; k++) {
                int a = (k * 8 + t / 2) % 64, dx = a < 16 ? a - 8 : a < 32 ? 8 : a < 48 ? 40 - a : -8, dy = a < 16 ? -8 : a < 32 ? a - 24 : a < 48 ? 8 : 56 - a;
                at(SPR_RING, SHED_U, y, dx * 2, dy * 2, 3, -1, 0);
            }
        }
        return;
    }
    if (t < 16) at(SPR_BANG + (t / 4) % 2, u, v, 0, 0, 3, -1, 0);
    else at(SPR_CROSS, u, v, 0, 0, 3, -1, 0);
    for (int k = 0; k < 8 && t < 40; k++) {             /* bits fly */
        static const int8_t d[8][2] = {{4, 0}, {3, 3}, {0, 4}, {-3, 3}, {-4, 0}, {-3, -3}, {0, -4}, {3, -3}};
        at(SPR_BIT + k % 3, u, v, d[k][0] * (6 + t) / 5, d[k][1] * (6 + t) / 5 + t * t / 90, 3, -1, t / 4 % 2 ? RS_SPR_VFLIP : 0);
    }
    if (t > 20 && t % 24 < 20) at(SPR_PUFF + t % 24 / 7, u, v, 6, -12 - t % 24 / 2, 3, -1, 0);
}

/* ---- the HUD -------------------------------------------------------------------------------------------------------------------------------- */
static void draw_hud(const bj_world *w)
{
    int y = rs_screen_top() + 8, mid = RS_SCREEN_W / 2, ux = hu_ui_x();
    if (rs_screen_height() > RS_SCREEN_H) {
        int x0, x1;
        ht_view_px(&x0, &x1);
        y = rs_screen_top() + 14;
        mid = (x0 + x1) / 2 + ux;
    }
    hu_number(w->score, mid - ux, y, 3);
    if (w->pop_t < 34 && w->phase == PH_PLAY) {         /* + 1 over the shed, + 3 where the honey was */
        int three = w->pop >= HONEY_POINTS, u = three ? ZONE1(1) - 40 : SHED - 18, x = bj_sx(u, LANE_V(w->pop_lane)), py = bj_sy(u, LANE_V(w->pop_lane)) - 12 - w->pop_t / 4;
        spr(SPR_PLUS, x - 10, py + 4, 3, -1, 0);
        hu_number_at(w->pop, x - ux, py, -1, 3);
    }
}

/* ---- the title: a line through the green, trains to the four sheds go by, the badger waves them on -------------------------------------------- */
static void draw_title_scene(int x0, int x1, int track, int t)
{
    static const uint8_t kind[4] = {TK_COACH, TK_RAILCAR, TK_FREIGHT, TK_COACH};
    int mid = (x0 + x1) / 2, all = x1 - x0 + 40, one = 150, near = 0;
    for (int k = t / one - 4; k <= t / one; k++) {
        if (k < 0) continue;
        int age = t - k * one, x = x0 - 20 + age * 5 / 4, n = bj_kind_cars(kind[k & 3]), to = k * 3 & 3;
        bj_train tr = {0};
        tr.kind = kind[k & 3];
        if (x - n * CAR_GAP > x0 + all) continue;
        near |= x > mid - 60 && x - n * CAR_GAP < mid + 20;
        for (int c = 0; c < n; c++) spr(SPR_SIGN + to, x - c * CAR_GAP - 8, track - 8, 2, gm_paint_obj[to], 0);
        for (int c = 0; c < n; c++) spr(car_picture(&tr, c), x - c * CAR_GAP - 16, track - 16, 2, gm_paint_obj[to], 0);
        if (kind[k & 3] == TK_COACH) spr(SPR_PUFF + age % 24 / 8, x + 2 - age % 24, track - 14 - age % 24 / 2, 2, -1, 0);
    }
    spr(near ? SPR_B_CHEER + (t / 10) % 2 : SPR_B_STAND + (t % 130 < 6), mid - 12, track - 45, 2, -1, 0);
}

static void draw_title(const bj_view *v)
{
    int t = v->st_t, track;
    sprites_turn(0);
    if (!ht_narrow()) {
        if (shown_state != ST_TITLE) hu_logo(TITLE, title_ramps, 2, 2, 0);
        hu_title_draw(t, v->best);
        hu_title_sprites(t, NULL, NULL);
        track = 136;
        draw_title_scene(rs_screen_left(), rs_screen_right(), track, t + 150);
    } else {
        ht_title tc = {.verb = HTR(PLAY), .max_players = 1, .top = HT_ROW_SLOTS, .hint = NULL, .airy = 1};
        ht_title_out o;
        int a, b;
        if (shown_state != ST_TITLE) ht_logo(TITLE, title_ramps, 2, HT_ROW_LOGO, 0);
        ht_title_draw(&tc, t, v->best, &o);
        ht_title_sprites(&tc, &o, t, NULL, NULL);
        ht_view_px(&a, &b);
        track = ((o.gap_y0 + o.gap_y1) / 2 + 16) & ~7;
        draw_title_scene(a + hu_ui_x(), b + hu_ui_x(), track, t + 150);
    }
    bj_yard_draw(NULL, track);
}

static void draw_over(const bj_world *w, const bj_view *v, int slide)
{
    int t = v->st_t, first = shown_state != ST_OVER || t == RETRY_LOCK, medal = bj_medal(w->score);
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

void bj_draw_frame(const bj_world *w, const bj_view *v)
{
    int play = v->state == ST_PLAY, slide = v->state == ST_OVER ? hu_slide_in(v->st_t, 20, 200) : 0;
    ht_pin(play ? HT_PIN_OFF : v->state == ST_TITLE ? HT_PIN_TITLE : HT_PIN_PANEL);
    rs_bg_scroll(RS_BG1, 0, -slide);
    rs_bg_scroll(RS_BG3, -hu_shake_x(), -hu_shake_y());
    if (v->state != shown_state || v->best != shown_best) {
        hu_clear();
        shown_state = -1;
    }
    rs_oam_clear();
    behind = v->state == ST_OVER;
    if (v->state == ST_TITLE) {
        draw_title(v);
        for (int k = 0; k < LANES; k++) arrived[k] = 999;
    } else {
        if (play && !v->paused)
            for (int k = 0; k < LANES; k++) {
                if (arrived[k] < 999) arrived[k]++;
                if ((w->events & EV_HOME) && w->pop_lane == k) arrived[k] = 0;
            }
        sprites_turn(bj_tall());
        if (v->state == ST_OVER) draw_over(w, v, slide);
        else draw_hud(w);
        bj_yard_draw(w, 0);
        draw_crash(w);
        draw_hand(w, v);
        draw_meeting(w);
        draw_signals(w);
        draw_sheds(w, v);
        draw_trains(w);
        draw_smoke(w);
        draw_honey(w);
        draw_levers(w, v);
        draw_promise(w, v);
        draw_ways(w);
        draw_badger(w, v->paused || v->state == ST_OVER);
    }
    rs_bg_enable(RS_BG1, !play || v->paused);           /* (nothing in it while the trains run: the HUD is sprites) */
    shown_state = v->state;
    shown_best = v->best;
    ht_pause(v->paused, 13);
}

/* ---- save states (main.c) ---- */
/* a state saved on a screen of another size brings that size's maps: this screen's again, the UI redrawn */
void bj_draw_state_loaded(void)
{
    if (!ht_shape_reset() && rs_bg_map_w(RS_BG1) == map_w()) return;
    maps_setup();
    loaded = -1;
    shown_state = -1;
}

#define S(v) rs_state_var("draw." #v, &(v), sizeof(v))
void bj_draw_state(void)
{
    S(shown_state); S(shown_best); S(loaded); S(behind); S(bx); S(by); S(bt); S(bside); S(arrived);
    bj_yard_state();
    RS_STATE_RASTER(raster);
}
#undef S
