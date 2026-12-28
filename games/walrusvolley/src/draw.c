/*
 * Walrus Volley: video. A beach in the far north (DESIGN.md "Screen and layers"):
 *   BG1 the UI (the house kit), BG2 the sand, the fence and the two ice pillars, BG3 the clouds, the mountains and the
 *   audience (it hops: a scroll from its first line), the backdrop the sky's and the sea's gradient; the light changes on
 *   the way up the ladder: morning, noon, evening, night. Sprites: the walruses (OBJ 0; players 2-4 OBJ 1, 4, 5; the rival
 *   OBJ 7), the hats, the ball, the net and the gull (OBJ 2), the effects (OBJ 6), the kit's with its touch buttons (OBJ 3).
 * Widescreen: the court is centred, more beach on both sides. A phone held upright: a zoomed screen of 600 lines, more sky
 * above, a longer beach below with the touch buttons on it.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/walrusvolley/LICENSE.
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
    {RS_RGB8(255, 236, 200), RS_RGB8(244, 178, 130), RS_RGB8(196, 104, 92)},
    {RS_RGB8(255, 240, 150), RS_RGB8(252, 206, 74), RS_RGB8(214, 138, 34)}};

/* the light: the sky (a phone's top, the 4:3 screen's top, the horizon), the sea (far, near), what it does to the layers */
#define SEA_Y       150
#define CROWD_Y     150         /* the audience, from this line: above it nothing moves */
#define BEACH_Y     191
typedef struct light { uint8_t high[3], top[3], horizon[3], far[3], near[3]; uint16_t tint[3]; } light;
static const light lights[4] = {
    {{64, 128, 188}, {116, 180, 220}, {246, 226, 204}, {120, 180, 206}, {72, 140, 186}, {256, 250, 246}},      /* morning */
    {{40, 110, 190}, {88, 168, 226}, {196, 226, 240}, {84, 160, 206}, {46, 118, 180}, {256, 256, 256}},        /* noon */
    {{66, 64, 130}, {146, 106, 160}, {250, 178, 130}, {200, 138, 140}, {104, 88, 146}, {250, 214, 214}},       /* evening */
    {{12, 18, 52}, {28, 44, 92}, {84, 116, 156}, {58, 86, 136}, {30, 50, 104}, {150, 172, 226}}};              /* night */

#define ABOVE       230         /* a phone held upright: the lines above the stage's 240 ... */
static int shown_state = -1, shown_best = -1, shown_phase = -1, shown_light = -1, shown_rung = -1, shown_n = 0;
static int light_now;           /* 0 .. 3, for the raster */
static int hop;                 /* the audience is this many lines up */
static int empty;               /* the 4:3 title: no audience yet, no pillars, for its texts */
static int btn_loaded;          /* the kit's buttons are in VRAM: in the title logo's place (it comes back with the title) */
#define LOGO_TILE   320         /* hu_defaults: from BG1's first tile */
#define TOUCH_LOAD  (VR_BG1 + LOGO_TILE - VR_OBJ)       /* ... counted from the sprites' first: before it, */
#define TOUCH_TILE  (TOUCH_LOAD & (RS_TILE_MAX - 1))    /* so a sprite finds it once round */

static int tall(void) { return rs_screen_height() > RS_SCREEN_H; }

static rs_color mix(const uint8_t a[3], const uint8_t b[3], int k, int y)
{
    int c[3];                                           /* with the house dither step (4 lines of 8 a little lighter) */
    for (int i = 0; i < 3; i++) c[i] = (a[i] * (256 - k) + b[i] * k) / 256 + ((y & 4) ? (i == 1 ? 2 : 4) : 0);
    return RS_RGB8(c[0] > 255 ? 255 : c[0], c[1] > 255 ? 255 : c[1], c[2] > 255 ? 255 : c[2]);
}

static rs_color sky(int y)
{
    const light *l = &lights[light_now & 3];
    if (y >= SEA_Y) return mix(l->far, l->near, y < BEACH_Y ? (y - SEA_Y) * 256 / (BEACH_Y - SEA_Y) : 256, y);
    if (y < 0) return mix(l->top, l->high, -y * 256 / ABOVE > 256 ? 256 : -y * 256 / ABOVE, y);
    return mix(l->top, l->horizon, y * 256 / SEA_Y, y);
}

static void raster(int line, void *user)
{
    (void)user;
    if (ht_narrow() && shown_state == ST_OVER) rs_bg_enable(RS_BG1, ht_pin_line(HT_PIN_PANEL, line));   /* (the panel slides in: once, not twice) */
    if (line <= BEACH_Y) rs_pal_set(0, sky(line));
    if (line == rs_screen_top()) rs_bg_scroll(RS_BG3, -hu_shake_x(), -hu_shake_y());
    if (line == CROWD_Y) rs_bg_scroll(RS_BG3, -hu_shake_x(), hop);
    if (empty && line >= CROWD_Y + 4) rs_bg_scroll(RS_BG3, 0, 244 - line);      /* the map's empty rows */
}

/* The maps: 64 tiles wide, 128 on a screen wider than 512 columns (the same again); a tall screen's are 128 rows high
 * and need the panoramas' other tiles. */
static int map_w(void) { return rs_screen_width() > 512 ? 128 : 64; }
static int map_h(void) { return tall() ? 128 : 32; }

static void maps_setup(void)
{
    int mw = map_w(), mh = map_h();
    rs_bg_setup(RS_BG1, mw, 64, VR_BG1);                /* (64 rows: the panels slide in from under the screen) */
    rs_bg_setup(RS_BG2, mw, mh, VR_BG2);
    rs_bg_setup(RS_BG3, mw, mh, VR_BG3);
    rs_tiles_load(VR_BG2, gm_bg2_tiles, tall() ? BEACH_TILES : BEACH_TILES_43);
    rs_tiles_load(VR_BG3, gm_bg3_tiles, tall() ? FAR_TILES : FAR_TILES_43);
    for (int r = 0; r < PANO_ROWS; r++) {
        int row = r + PANO_TOP / 8;                     /* the stage's row */
        if (!tall() && (row < 0 || row >= 30)) continue;
        for (int x = 0; x < mw; x++) {
            rs_bg_put(RS_BG2, x, row & (mh - 1), gm_beach_map[r * 64 + (x & 63)]);
            rs_bg_put(RS_BG3, x, row & (mh - 1), gm_far_map[r * 64 + (x & 63)]);
        }
    }
    for (int l = 0; l < 3; l++) rs_bg_enable(l, 1);
}

/* the pillars' columns of the beach, or the plain fence and sand in their place (it repeats every 4 columns) */
static void set_empty(int on)
{
    if (tall() || on == empty) return;
    empty = on;
    for (int r = 0; r < 30; r++)
        for (int x = 0; x < 10; x++) {
            int c = x < 5 ? x : 30 + x, from = !on ? c : x < 5 ? c + 8 : c - 8;
            rs_bg_put(RS_BG2, c, r, gm_beach_map[(r - PANO_TOP / 8) * 64 + from]);
            if (map_w() > 64) rs_bg_put(RS_BG2, c + 64, r, gm_beach_map[(r - PANO_TOP / 8) * 64 + c]);
        }
}

/* the hour of day of a rung: the layers' colours in its light */
static int light_of(int rung) { return rung >= 6 ? 3 : rung / 2; }
static void set_light(int l)
{
    if (l == shown_light) return;
    for (int i = 0; i < 64; i++) {
        rs_color c = i < 32 ? gm_beach_pal[i] : gm_far_pal[i - 32];
        const uint16_t *t = lights[l].tint;
        rs_pal_set(RS_PAL_BG(PAL_BEACH) + i, RS_RGB((c & 31) * t[0] / 256, (c >> 5 & 31) * t[1] / 256, (c >> 10 & 31) * t[2] / 256));
    }
    light_now = shown_light = l;
}

void draw_init(void)
{
    rs_screen_origin(rs_screen_margin());               /* widescreen: the 320-px stage centred */
    if (tall()) {
        int extra = rs_screen_height() - RS_SCREEN_H;   /* a shorter phone: fewer lines, the stage keeps its place */
        rs_screen_origin_v(extra * ABOVE / (ZOOM_H - RS_SCREEN_H) & ~7);
    }
    hu_config hc = hu_defaults();       /* BG1 at VRAM 0, the kit at 0 on palette 0, the logo at 320 on palette 5 */
    hc.obj_tile = KIT_OBJ_TILE;         /* the kit sprites after the game's */
    hc.obj_vram = VR_OBJ;
    hc.obj_pal = 3;
    hu_init(&hc);
    maps_setup();
    set_light(0);
    rs_obj_base(VR_OBJ);
    rs_tiles_load(VR_OBJ, gm_obj_tiles, gm_obj_tile_count);
    rs_pal_load(RS_PAL_OBJ(0), gm_obj_pals, 48);        /* (the kit loaded OBJ 3) */
    rs_pal_load(RS_PAL_OBJ(4), gm_obj_pals + 64, 48);
    rs_pal_load(RS_PAL_OBJ(7), gm_rival_pals, 16);
    rs_raster(raster, NULL);
}

/* ---- sprites -------------------------------------------------------------------------------------------------------- */
#define PAL_RIVAL 7
static void spr(int id, int x, int y, int prio, int pal, int flags)
{
    const gm_sprite_def *d = &gm_spr[id];
    if (x <= rs_screen_left() - (int)d->w || x >= rs_screen_right() || y <= rs_screen_top() - (int)d->h ||
        y >= rs_screen_bottom()) return;
    rs_spr(x, y, d->tile, d->w, d->h, pal >= 0 ? pal : d->pal, prio, flags);
}

static int player_pal(int p) { return p ? hu_player_pal(p) : -1; }

static void set_rival(int k)
{
    if (k == shown_rung) return;
    rs_pal_load(RS_PAL_OBJ(PAL_RIVAL), gm_rival_pals + 16 * k, 16);
    rs_tiles_load(VR_OBJ + gm_spr[SPR_HAT].tile, gm_hat_tiles + k * HAT_TILES * 32, HAT_TILES);
    shown_rung = k;
}

/* a walrus in one of its frames, its feet at (x, y); hat: a rival's, or -1 */
static void draw_walrus(int frame, int x, int y, int left, int pal, int hat, int prio)
{
    int fx = x - (left ? 24 : 23), fy = y - 39;
    if (hat >= 0) {
        const int8_t *b = gm_brow[frame];
        spr(SPR_HAT, left ? fx + 47 - b[0] - 17 : fx + b[0] - 14, fy + b[1] - 23, prio, -1, left ? RS_SPR_HFLIP : 0);
    }
    spr(SPR_HERO_IDLE + frame, fx, fy, prio, pal, left ? RS_SPR_HFLIP : 0);
}

enum { FR_IDLE = 0, FR_WALK = 2, FR_UP = 6, FR_FALL, FR_SMASH, FR_BUMP, FR_LAND, FR_CHEER, FR_SAD = 13 };
static int frame_of(const world *w, int p)
{
    const walrus *h = &w->h[p];
    int t = w->t + p * 13;
    if (h->hit_t < (h->smash ? 14 : 9)) return h->smash ? FR_SMASH : FR_BUMP;
    if (h->air) return h->vy < 0 ? FR_UP : FR_FALL;
    if (h->mood == MOOD_CHEER) return FR_CHEER + (t / 8) % 2;
    if (h->mood == MOOD_SAD) return FR_SAD + (t / 20) % 2;
    if (h->land_t < 7) return FR_LAND;
    if (h->walk_t) return FR_WALK + (h->walk_t / 5) % 4;
    return FR_IDLE + (t / 28) % 2;
}

static void draw_ball(int x, int y, int32_t spin)
{
    spr(SPR_BALL + (int)((uint32_t)(spin + (1 << 28)) / Q16) % 6, x - 12, y - 12, 2, -1, 0);
}

static void draw_players(const world *w, int sx, int sy)
{
    for (int p = 0; p < w->n; p++) {
        const walrus *h = &w->h[p];
        int two = w->n > 2 ? (p & 2 ? -3 : 3) : 0;      /* two on a side: one a little further back */
        int pal = h->rival < 0 || !w->ladder ? player_pal(p) : PAL_RIVAL;
        draw_walrus(frame_of(w, p), PX(h->x) + sx, PX(h->y) + two + sy, h->side, pal, h->rival, 2);
    }
}

static void draw_shadows(const world *w, int sx, int sy)
{
    int ball = w->phase == PH_SERVE || w->phase == PH_RALLY || w->phase == PH_POINT;
    if (w->phase == PH_RALLY && w->land_t > 0) {        /* where it comes down */
        spr(SPR_MARK + (w->t / 10) % 2, w->land_x - 16 + sx, GROUND_Y - 1 + sy, 2, -1, 0);
    }
    if (ball) {
        int up = GROUND_Y - BALL_R - PX(w->b.y), k = up > 95 ? 0 : up > 40 ? 1 : 2;
        if (w->phase != PH_SERVE || w->pt > 8) spr(SPR_SHADE + k, PX(w->b.x) - 16 + sx, GROUND_Y - 1 + sy, 2, -1, 0);
    }
    for (int p = 0; p < w->n; p++)
        spr(SPR_SHADE_BIG, PX(w->h[p].x) - 24 + sx, GROUND_Y - 4 + (w->n > 2 ? (p & 2 ? -3 : 3) : 0) + sy, 2, -1, 0);
}

static void draw_effects(const world *w, int sx, int sy)
{
    int bx = PX(w->b.x) + sx, by = PX(w->b.y) + sy;
    for (int p = 0; p < w->n; p++) {                    /* the hit, the landing */
        const walrus *h = &w->h[p];
        int x = PX(h->x) + sx, side = h->side ? -1 : 1;
        if (h->hit_t < 6 && w->phase != PH_ENTER) {
            if (h->smash) spr(SPR_POW + (h->hit_t > 2), bx - 16 - side * h->hit_t * 4, by - 16, 2, -1, 0);
            else hu_sparkle(bx - 4 - side * 6, by + 2 + h->hit_t, h->hit_t / 3, 2);
        }
        if (h->land_t < 15 && w->t > 30) {
            spr(SPR_PUFF + h->land_t / 5, x - 24 - h->land_t / 3, GROUND_Y - 12 + sy, 2, -1, 0);
            spr(SPR_PUFF + h->land_t / 5, x + 8 + h->land_t / 3, GROUND_Y - 12 + sy, 2, -1, RS_SPR_HFLIP);
        }
    }
    if (w->phase == PH_RALLY && w->smash_t < 40)        /* a smash leaves a streak */
        for (int k = 1; k < 5 && k <= w->smash_t; k++)
            spr(SPR_STREAK + (k > 2), bx - PX(w->b.vx * k) * 5 / 4 - 8, by - PX(w->b.vy * k) * 5 / 4 - 8, 2, -1, 0);
    if (w->phase == PH_POINT && w->pt < 18) {
        int x = PX(w->b.x) + sx;
        for (int k = -1; k <= 1; k++)
            spr(SPR_PUFF + w->pt / 6, x - 8 + k * (6 + w->pt * 2 / 3), GROUND_Y - 13 - (k ? 0 : w->pt / 2) + sy, 2, -1, k < 0 ? RS_SPR_HFLIP : 0);
    }
}

/* thrown in the air for a winner */
static void draw_confetti(int t, int x0, int x1)
{
    for (int k = 0; k < 18; k++) {
        int u = t - k * 3, top = tall() ? -90 : -8;
        if (u < 0) continue;
        int y = top + u * (14 + k % 5 * 3) / 10, x = x0 + (k * 67 + 20) % (x1 - x0) + hu_bob(u + k * 9, 40, 5);
        if (y < GROUND_Y) spr(SPR_CONFETTI + k % 4, x, y, 2, -1, (u / 6 + k) & 1 ? RS_SPR_HFLIP : 0);
    }
}

static void draw_gull(const world *w)
{
    int t = w->phase == PH_SERVE ? w->pt : w->phase == PH_RALLY && !w->rally && !w->touches ? SERVE_T + w->pt : -1, d = w->serve ? 1 : -1;
    if (t < 0 || t > SERVE_T + 50) return;
    int far = 200, x = w->serve_x + d * far * (SERVE_T - t) / SERVE_T, y = SERVE_Y - 24;
    if (t > SERVE_T) y -= (t - SERVE_T) * 3 / 2;
    if (t < SERVE_T) draw_ball(x, y + 24 + hu_bob(t, 32, 1), 0);
    spr(SPR_GULL + (t / 7) % 2, x - 16, y - 8, 2, -1, d > 0 ? RS_SPR_HFLIP : 0);
}

/* ---- the run's score in the middle; on both sides who plays and the points of the match, three to win ------------------ */
static void draw_hud(const world *w)
{
    int y = tall() ? rs_screen_top() + 10 : 10, dx = tall() ? 56 : 80;
    if (w->ladder) {
        hu_number_at(w->total, RS_SCREEN_W / 2, y, 0, 3);
        if (w->phase == PH_RALLY && w->rally && w->rally % 5 == 0)      /* a long one */
            hu_sparkle(RS_SCREEN_W / 2 - 30, y, (w->t / 6) & 1, 3), hu_sparkle(RS_SCREEN_W / 2 + 24, y + 6, (w->t / 6 + 1) & 1, 3);
        if (w->rung == RIVALS) return;                  /* the endless rally: nothing to win but the score */
    }
    for (int s = 0; s < 2; s++) {
        int x = RS_SCREEN_W / 2 + (s ? dx + 6 : -dx - 22), last = w->score[s] >= WIN_POINTS;     /* the match: it goes on blinking */
        int fresh = w->phase >= PH_POINT && w->won == s && (last || (w->phase == PH_POINT && w->pt < 40)) && (w->pt / 5) & 1;
        for (int p = s; p < w->n; p += 2)
            spr(SPR_HERO_ICON, x + (s ? 1 : -1) * (p / 2) * 17, y, 3, w->ladder && s ? PAL_RIVAL : player_pal(p), s ? RS_SPR_HFLIP : 0);
        for (int k = 0; k < WIN_POINTS; k++)
            spr(SPR_PIP + (k < w->score[s] - (last ? fresh * WIN_POINTS : fresh)), s ? x - 11 - k * 9 : x + 19 + k * 9, y + 4, 3, -1, 0);
    }
}

/* the ladder: a dot a rival, the beaten ones gold */
static void draw_ladder(int rung, int cx, int y, int t)
{
    for (int k = 0; k < RIVALS; k++) {
        int now = k == rung;
        if (now && (t / 12) & 1) continue;
        spr(SPR_TICK + (k < rung ? 0 : now ? 1 : 2), cx - RIVALS * 5 + k * 10 + 1, y, 3, -1, 0);
    }
}

/* ---- the touch buttons, the first seconds' hints ---------------------------------------------------------------------------- */
/* what the hint presses: -1 left, 1 right, 2 the jump soon, 3 the jump now, 0 nothing. While the rival comes the two
 * arrows in turn; then only what this ball asks for: to where it comes down, and up when it comes down on the head */
static int hint_key(const world *w, int hint)
{
    int serve = w->phase == PH_SERVE, to = serve ? w->serve_x : w->land_x, dx = to - PX(w->h[0].x);
    if (w->phase == PH_ENTER) return !(hint & 1) ? 0 : (w->t / 48) % 2 ? -1 : 1;
    if ((!serve && w->phase != PH_RALLY) || to >= NET_X || w->h[0].air) return 0;
    if (hint & 1) return dx < -14 ? -1 : dx > 14 ? 1 : 0;
    if (serve || dx < -24 || dx > 24 || w->land_t > 76 || w->land_t < 30) return 0;
    return w->land_t < 50 ? 3 : 2;
}

/* after the walruses, so behind them: on a 4:3 screen there is no room beside the court */
static void draw_pads(const view *v)
{
    if (!btn_loaded) {
        hu_touch_load(TOUCH_LOAD);
        btn_loaded = 1;
    }
    for (int i = 0; i < v->pad.n; i++) {
        const hu_button *b = &v->pad.b[i];
        int x, y;
        hu_button_icon(b, &x, &y);
        spr(v->pad.jump[i] ? SPR_ICON_JUMP : SPR_ICON_SIDE, x, y, 3, -1, v->pad.flip[i] ? RS_SPR_HFLIP : 0);
        hu_button_draw(b, 0, TOUCH_TILE, 3);
    }
}

static void draw_hint(const world *w, const view *v)
{
    int key = v->hint ? hint_key(w, v->hint) : 0;
    if (!key) return;
    if (key < 2 && w->phase != PH_ENTER) {              /* an arrow over the ring: go there */
        int to = w->phase == PH_SERVE ? w->serve_x : w->land_x;
        spr(SPR_ICON_JUMP, to - 8, GROUND_Y - 24 - (w->t / 8 & 1) * 4, 3, -1, RS_SPR_VFLIP);
    }
    if (v->touch) {                                     /* a hand on the button */
        const hu_button *b = &v->pad.b[key > 1 ? 2 : key > 0];
        spr(SPR_HAND + (key > 1 ? key == 3 : (w->t / 12) % 2), b->x - 4, b->y + 2, 3, -1, 0);
        return;
    }
    int x = PX(w->h[0].x), y = GROUND_Y - 70;
    if (key < 2) {
        int f = key < 0;
        spr(SPR_DPAD + ((w->t / 10) & 1), x - 8 + (f ? -4 : 4), y, 3, -1, f ? RS_SPR_HFLIP : 0);
    } else {
        hu_glyph(HU_BTN_A, x - 8, y, key == 3, 3);
    }
}

/* ---- the UI ---------------------------------------------------------------------------------------------------------- */
static void slot_icon(int p, int cx, int cy, int t, void *user)
{
    (void)user;
    spr(SPR_HERO_ICON, cx - 8, cy - 8 + hu_bob(t + p * 16, 64, 1), 3, player_pal(p), 0);
}

static int pick_y;                      /* the title's rival line, stage y, for the taps */
static int slot2_x, slot2_y;            /* the second player's place */

/* the title's two: the hero and the rival it meets next, or the first two friends; a ball between them. Upright they stand
 * on the court, on a 4:3 screen above the texts. y: their feet */
static void draw_duel(const view *v, int y, int t)
{
    int duo = hu_players() > 1, half = tall() ? 66 : 70, high = tall() ? 24 : 14, cx = RS_SCREEN_W / 2;
    int u = t % 80, back = (t / 80) & 1, span = 2 * half - 24, go = u * span / 80;
    int king = v->rung >= RIVALS ? RIVALS - 1 : v->rung;
    draw_ball(back ? cx + half - 12 - go : cx - half + 12 + go, y - 50 - u * (80 - u) * high / 1600, (back ? -t : t) * Q16 / 9);
    if (tall()) spr(SPR_NET, NET_X - 8, NET_TOP - 1, 2, -1, 0);
    draw_walrus(u < 8 && !back ? FR_BUMP : FR_IDLE + (t / 28) % 2, cx - half, y, 0, -1, -1, 3);
    draw_walrus(u < 8 && back ? FR_BUMP : FR_IDLE + (t / 28 + 1) % 2, cx + half, y, 1, duo ? player_pal(1) : PAL_RIVAL,
                duo ? -1 : king, 3);
    for (int s = -1; s < 2 && tall(); s += 2) spr(SPR_SHADE_BIG, cx + s * half - 24, y - 4, 2, -1, 0);
}

static const char *rung_name(int rung) { return rung >= RIVALS ? "ENDLESS RALLY" : rivals[rung].name; }

static void draw_title(const view *v)
{
    static const char title[] = "WALRUS VOLLEY";
    int t = v->st_t, solo = hu_players() == 1, narrow = ht_narrow(), feet = tall() ? GROUND_Y : 124, row;
    ht_title tc = {HTR(PLAY), MAX_PLAYERS, HT_ROW_SLOTS, 0, NULL, 1};
    ht_title_out o;
    set_rival(v->rung >= RIVALS ? RIVALS - 1 : v->rung);
    btn_loaded = 0;
    if (!narrow) {
        if (shown_state != ST_TITLE) hu_logo(title, title_ramps, 2, 1, 0);
        hu_title_draw(t, v->best);
        hu_title_sprites(t, slot_icon, NULL);
        hu_slot_pos(1, &slot2_x, &slot2_y);
        row = 16;
    } else {
        if (shown_state != ST_TITLE) ht_logo(title, title_ramps, 2, HT_ROW_LOGO, 0);
        ht_title_draw(&tc, t, v->best, &o);
        ht_title_sprites(&tc, &o, t, slot_icon, NULL);
        slot2_x = o.slot_cx[1], slot2_y = o.slot_cy;
        row = (o.gap_y1 - 18 - ht_pin_dy(HT_PIN_TITLE)) / 8;
    }
    if (solo && (v->touch || hu_touch())) spr(SPR_PLUS, slot2_x - 8, slot2_y - 8, 3, -1, 0);        /* a friend's place: a tap joins on this phone */
    hu_clear_rows(row, 1);
    pick_y = row * 8 + 4 + (narrow ? ht_pin_dy(HT_PIN_TITLE) : 0);
    if (solo) {
        const char *name = rung_name(v->rung);
        int x = hu_center(name, 0), w = hu_width(name, 0);
        hu_text(x, row, name);
        if (v->rung > 0) hu_text(x - 3, row, HU_ARROW_LEFT);
        if (v->rung < v->reached) hu_text(x + w + 2, row, HU_ARROW_RIGHT);
        else if (v->reached < RIVALS) spr(SPR_LOCK, (x + w + 1) * 8 + 4, pick_y - 4, 3, -1, 0);
    }
    draw_duel(v, feet, t);
    if (solo) draw_ladder(v->rung, RS_SCREEN_W / 2, pick_y - 16, t);
}

int draw_title_pick(int x, int y)
{
    int dx = x - slot2_x, dy = y - slot2_y;
    if (dx > -22 && dx < 22 && dy > -13 && dy < 13) return 2;
    if (hu_players() == 1 && y > pick_y - 22 && y < pick_y + 12 && (x < RS_SCREEN_W / 2 - 32 || x > RS_SCREEN_W / 2 + 32))
        return x < RS_SCREEN_W / 2 ? -1 : 1;
    return 0;
}

static void draw_over(const world *w, const view *v, int slide)
{
    static const int medals[4] = MEDAL_SCORES;
    int t = v->st_t, first = shown_state != ST_OVER || t == RETRY_LOCK, one = w->players == 1, score[MAX_PLAYERS], n = w->players;
    const char *back = HTR(BACK_TITLE), *team = n > 2 ? (w->won ? (n == 4 ? "P2+P4 WIN" : "P2 WINS") : "P1+P3 WIN") : NULL;
    hu_standing rs;
    for (int p = 0; p < n; p++) score[p] = w->score[p & 1];
    hu_rank(&rs, n, score, score);
    int medal = world_beaten(w) ? hu_medal_of(w->total, medals) : 0, endless = w->rung >= RIVALS;
    char note[24];                                      /* why it is over: who won the match (18 letters at most) */
    if (endless) snprintf(note, sizeof note, "%s WON", rivals[RIVALS - 1].name);
    else snprintf(note, sizeof note, "%s WON %d-%d", rivals[w->rung].name, w->score[1], w->score[0]);
    if (ht_narrow()) {
        if (first && one) { ht_banner(4, HTR(GAME_OVER)); ht_gameover_panel(v->new_best, note, back); }
        if (first && !one) ht_results_panel(&rs, team);
        if (one) ht_gameover_sprites(w->total, v->best, medal, t, slide);
        else ht_results_sprites(&rs, t, slide);
        ht_retry_line_at(one ? ht_gameover_retry_row(note) : ht_results_retry_row(&rs), t, RETRY_LOCK, back);
    } else {
        if (first && one) { hu_banner(4, HTR(GAME_OVER)); hu_gameover_panel(1, v->new_best, w->total, 0); hu_gameover_note(note); }
        if (first && !one) hu_results_panel(&rs, team);
        if (one) { hu_gameover_sprites(1, w->total, 0, v->best, medal, t, slide); hu_retry_line(t, RETRY_LOCK, back); }
        else { hu_results_sprites(&rs, t, slide); hu_retry_line_at(hu_results_retry_row(&rs), t, RETRY_LOCK, back); }
    }
    for (int i = 0; i < rs.n && !one; i++) {
        int cx, cy;
        if (ht_narrow()) ht_results_icon_pos(&rs, i, &cx, &cy);
        else hu_results_icon_pos(&rs, i, &cx, &cy);
        spr(SPR_HERO_ICON, cx - 8, cy - 8 + slide, 3, player_pal(rs.order[i]), 0);
    }
}

void draw_frame(const world *w, const view *v)
{
    int play = v->state == ST_PLAY, sx = hu_shake_x(), sy = hu_shake_y();
    int slide = v->state == ST_OVER ? hu_slide_in(v->st_t, 20, 200) : 0;
    int phase = play ? w->phase : -1, rung = v->state == ST_TITLE ? v->rung : w->rung;
    set_light(w->ladder || v->state == ST_TITLE ? light_of(rung) : 1);
    /* the audience: it hops for a point (sits still for a lost one) and through a long rally, higher as it goes on */
    int joy = w->phase == PH_POINT && w->ladder && w->won ? 0 : w->phase == PH_POINT || w->phase == PH_MATCH ? 3 : w->phase == PH_RALLY && w->rally >= 6 ? (w->rally >= 12 ? 3 : 2) : 0;
    hop = play && joy ? (w->t / 6) % 2 * joy : 0;
    set_empty(v->state == ST_TITLE);
    ht_pin(play ? HT_PIN_OFF : v->state == ST_TITLE ? HT_PIN_TITLE : HT_PIN_PANEL);
    rs_bg_scroll(RS_BG1, 0, -slide);
    rs_bg_enable(RS_BG1, 1);                            /* (raster) */
    rs_bg_scroll(RS_BG2, -sx, -sy);

    if (v->state != shown_state || v->best != shown_best || phase != shown_phase || hu_players() != shown_n) {
        hu_clear();
        shown_state = -1;
    }
    rs_oam_clear();
    if (v->state == ST_TITLE) draw_title(v);
    if (v->state == ST_OVER) draw_over(w, v, slide);
    if (play && w->ladder) {
        set_rival(w->rung >= RIVALS ? RIVALS - 1 : w->rung);
        if (phase == PH_ENTER) {                        /* who comes: its name, its rung */
            if (shown_state < 0) ht_banner(tall() ? 2 : 4, rung_name(w->rung));
            draw_ladder(w->rung, RS_SCREEN_W / 2, tall() ? 54 : 70, w->pt);
        }
    }
    shown_state = v->state;
    shown_best = v->best;
    shown_phase = phase;
    shown_n = hu_players();
    ht_pause(v->paused, 13);
    if (v->state == ST_TITLE) return;

    if (play) {
        draw_hud(w);
        draw_hint(w, v);
    }
    if (w->phase == PH_MATCH || (w->phase == PH_OVER && !w->ladder)) draw_confetti(w->pt, COURT_L + 4, COURT_R - 12);
    draw_effects(w, sx, sy);
    if (w->phase == PH_RALLY || w->phase == PH_POINT) draw_ball(PX(w->b.x) + sx, PX(w->b.y) + sy, w->b.spin);
    draw_gull(w);
    spr(SPR_NET, NET_X - 8 + sx, NET_TOP - 1 + sy, 2, -1, 0);
    draw_players(w, sx, sy);
    draw_shadows(w, sx, sy);
    if (play && v->pad.on) draw_pads(v);
}

/* ---- save states (main.c) ---- */
/* a state saved on a screen of another size brings that size's maps and tiles: this screen's again, the UI redrawn */
void draw_state_loaded(void)
{
    int shape = ht_shape_reset();
    if (!shape && rs_bg_map_w(RS_BG2) == map_w() && rs_bg_map_h(RS_BG2) == map_h()) return;
    maps_setup();
    empty = 0;                                          /* (maps_setup drew the pillars) */
    shown_state = -1;
}

#define S(v) rs_state_var("draw." #v, &(v), sizeof(v))
void draw_state(void)
{
    S(shown_state); S(shown_best); S(shown_phase); S(shown_light); S(shown_rung); S(shown_n);
    S(light_now); S(hop); S(empty); S(btn_loaded); S(pick_y); S(slot2_x); S(slot2_y);
    RS_STATE_RASTER(raster);
}
#undef S
