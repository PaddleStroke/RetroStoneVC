/*
 * Gibbon Gongs: video (DESIGN.md "Screen and layers"):
 *   BG1 the UI (the house kit), BG2 the building (canvas.c), BG3 the bough and the ground, BG4 the hills, the backdrop the
 *   sky; sprites: the gibbon (OBJ 0; its arms are strings of beads, so that they reach anywhere), the fruits 1, the rings,
 *   dots and stars 2, the kit's 3, the map's gongs, the icons and the sun 4.
 * Every gong that wakes makes the sky lighter: night, a red dawn, the sun. No words in play.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/towertoss/LICENSE.
 */
#include "game.h"
#include "assets.h"
#include "house_ui.h"
#define HT_PIN_SLIDES 1          /* the panel slides in once and whole on an upright phone */
#include "house_tall.h"
#include <string.h>

#define ZOOM_H      608                 /* a phone held upright: 281 columns of the stage, 260 on the narrowest */
#define NEAR_X      96                  /* the maps' place of stage (0, 0) */
#define NEAR_Y      84
#define FAR_Y       16
#define BOUGH_Y     47                  /* where the gibbon holds on */
#define PANEL_ROW   8                   /* the panel after a level, UI rows */
#define PANEL_H     14
#define REST_X      54                  /* its shoulders, when it just hangs */
#define REST_Y      82

static const rs_color title_ramps[2][3] = {
    {RS_RGB8(255, 240, 190), RS_RGB8(240, 186, 104), RS_RGB8(196, 116, 66)},
    {RS_RGB8(255, 246, 150), RS_RGB8(250, 204, 62), RS_RGB8(214, 128, 38)}};

static int shown_state = -1;
static int light;                       /* 0 night .. 256 day: what is shown, it follows the gongs */
static int loaded_light;                /* the palettes' */
static int ui_on;                       /* the UI layer has something */
static int oy;                          /* the scene is this much lower (the title) */
static int map_w;                       /* BG3's map: 64 tiles, 128 on a wide screen */
static int place = -1;                  /* whose tiles and colours are loaded */
static int land_of = -1;                /* the level whose land is laid out in BG3 (-1: none) */
static int beads;                       /* the rims of the arms, drawn after their fur (one frame's) */
static int16_t bead_x[48], bead_y[48];

static int tall(void) { return rs_screen_height() > RS_SCREEN_H; }

/* ---- the light -------------------------------------------------------------------------------------------------------------- */
/* of each place, at night, at dawn, by day: top and horizon of the sky, then the tints of the ground and of the hills (per cent) */
static const uint8_t HOUR[PLACES][3][12] = {
    {{20, 22, 62, 74, 62, 128, 66, 64, 92, 44, 44, 78}, {92, 78, 156, 255, 158, 124, 92, 78, 84, 96, 70, 84}, {104, 186, 240, 255, 236, 196, 100, 100, 100, 104, 106, 100}},
    {{10, 26, 58, 30, 84, 118, 60, 70, 88, 36, 52, 74}, {96, 80, 168, 255, 186, 132, 94, 82, 88, 96, 78, 84}, {70, 176, 238, 214, 244, 250, 100, 100, 100, 100, 104, 102}},
    {{24, 24, 74, 84, 96, 168, 58, 62, 88, 42, 46, 74}, {132, 108, 186, 255, 196, 200, 92, 84, 92, 92, 78, 88}, {112, 172, 236, 238, 248, 255, 100, 100, 100, 102, 104, 102}},
    {{34, 18, 60, 134, 58, 92, 64, 56, 84, 48, 38, 66}, {136, 66, 116, 255, 154, 88, 94, 76, 78, 92, 70, 80}, {112, 186, 232, 255, 226, 176, 100, 100, 100, 102, 102, 102}},
    {{18, 22, 52, 78, 66, 112, 62, 58, 86, 44, 42, 70}, {104, 70, 136, 255, 170, 112, 92, 78, 82, 94, 72, 80}, {126, 180, 220, 252, 230, 196, 100, 100, 100, 102, 104, 102}},
    {{18, 14, 62, 76, 62, 150, 58, 58, 90, 44, 42, 78}, {118, 88, 196, 255, 184, 206, 94, 80, 94, 94, 76, 92}, {86, 160, 248, 226, 240, 255, 100, 100, 100, 102, 102, 102}}};

static int hour(int k)
{
    const uint8_t (*H)[12] = HOUR[place];
    int l = light, i = l >= 128, f = i ? l - 128 : l;
    return (H[i][k] * (128 - f) + H[i + 1][k] * f) / 128;
}

static void load_tinted(int first, const uint16_t *pal, int n, int k)
{
    int t[3] = {hour(k), hour(k + 1), hour(k + 2)};
    for (int i = 0; i < n; i++) {
        if (!(i & 15)) continue;
        int v[3] = {pal[i] & 31, pal[i] >> 5 & 31, pal[i] >> 10 & 31};
        for (int c = 0; c < 3; c++) v[c] = v[c] * t[c] / 100 > 31 ? 31 : v[c] * t[c] / 100;
        rs_pal_set(first + i, (rs_color)(v[2] << 10 | v[1] << 5 | v[0]));
    }
}

static void light_load(void)
{
    load_tinted(RS_PAL_BG(PAL_NEAR), gm_near_pal[place], 32, 6);
    load_tinted(RS_PAL_BG(PAL_FAR), gm_far_pal[place], 16, 9);
    loaded_light = light;
}

/* a layer is on only on the lines where it has something: half of what a frame costs is the console drawing them */
static void raster(int line, void *user)
{
    (void)user;
    int top = rs_screen_top(), y = line - oy, st = shown_state;
    if (y < GROUND_Y + 8 && (!(y & 3) || line == top)) {        /* the sky, in bands of 4 lines */
        int k = ((y & ~3) - top) * 256 / (GROUND_Y - top - oy), c[3];
        k = k < 0 ? 0 : k > 256 ? 256 : k;
        for (int i = 0; i < 3; i++) c[i] = (hour(i) * (256 - k) + hour(3 + i) * k) / 256;
        rs_pal_set(0, RS_RGB8(c[0], c[1], c[2]));
    } else if (y == GROUND_Y + 8) {                             /* the near hill goes on down (the map) */
        int c[3];
        for (int i = 0; i < 3; i++) c[i] = gm_back[place][i] * hour(9 + i) / 100 > 255 ? 255 : gm_back[place][i] * hour(9 + i) / 100;
        rs_pal_set(0, RS_RGB8(c[0], c[1], c[2]));
    }
    rs_bg_enable(RS_BG1, ui_on && ht_pin_line(st == ST_TITLE ? HT_PIN_TITLE : st == ST_OVER ? HT_PIN_PANEL : HT_PIN_OFF, line));
    rs_bg_enable(RS_BG2, (st == ST_PLAY || st == ST_OVER) && y >= tt_canvas_top - 4 && y < GROUND_Y + 4);
    rs_bg_enable(RS_BG3, y >= -NEAR_Y && y < 512 - NEAR_Y && st != ST_MAP);
    rs_bg_enable(RS_BG4, y >= 40 && y < GROUND_Y + 8);
}

/* ---- set-up ------------------------------------------------------------------------------------------------------------------- */
static void maps_setup(void)
{
    map_w = rs_screen_width() > 512 ? 128 : 64;
    rs_bg_setup(RS_BG1, 64, 64, VR_BG1);                /* (64 rows: the panel slides in from under the screen) */
    rs_bg_setup(RS_BG2, 64, 32, VR_CANVAS);
    rs_bg_setup(RS_BG3, map_w, 64, VR_NEAR);
    rs_bg_setup(RS_BG4, 32, 32, VR_FAR);
    for (int l = 0; l < 4; l++) rs_bg_enable(l, 1);
    place = land_of = -1;
}

/* the place's tiles, and in front of them the level's land (level -1: none) */
static void scene_load(int p, int level)
{
    if (p == place && level == land_of) return;
    if (p != place) {
        rs_tiles_load(VR_NEAR, gm_near_tiles[p], gm_near_count[p]);
        rs_tiles_load(VR_FAR, gm_far_tiles[p], gm_far_count[p]);
        rs_pal_load(RS_PAL_BG(PAL_CANVAS), gm_canvas_pal[p], 16);
        for (int y = 0; y < 32; y++)
            for (int x = 0; x < 32; x++) rs_bg_put(RS_BG4, x, y, gm_far_map[p][y * 32 + x]);
        place = p;
        light_load();
    }
    for (int y = 0; y < 64; y++)
        for (int x = 0; x < map_w; x++)                 /* the wide map: the ground goes on, its end is left of the art: the trunk */
            rs_bg_put(RS_BG3, x, y, gm_near_map[p][y * 64 + (x < 64 ? x : x >= 124 ? x - 124 : 56 + (x & 7))]);
    land_of = level;
    if (level < 0) return;
    const tt_level *l = tt_level_get(level);
    for (int i = 0; i < l->nl; i++) {                   /* its edges and a filling of 4 x 4 tiles (make_art.py land) */
        const tt_land *d = &l->land[i];
        int x0 = (d->x0 + NEAR_X) / 8, x1 = (d->x1 + NEAR_X) / 8, y0 = (GROUND_Y - d->top + NEAR_Y) / 8, y1 = y0 + d->h / 8;
        if (d->x1 >= 400) x1 = map_w == 128 ? 120 : 65;
        for (int y = y0; y < y1; y++)
            for (int x = x0; x < x1 && x < map_w; x++) {
                int c = x == x0 ? 0 : x == x1 - 1 ? 5 : 1 + (x & 3), r = y == y0 ? 0 : y == y1 - 1 && d->top != d->h ? 6 : y == y0 + 1 ? 1 : 2 + (y & 3);
                rs_bg_put(RS_BG3, x, y, gm_land_map[p][r * 6 + c]);
            }
    }
}

void tt_draw_init(void)
{
    rs_screen_zoom(ZOOM_H);
    rs_screen_origin(rs_screen_margin());
    if (tall()) rs_screen_origin_v((rs_screen_height() - RS_SCREEN_H) / 2 + 44);        /* more sky, less earth */
    hu_config hc = hu_defaults();       /* BG1 at VRAM 0, the kit at 0 on palette 0, the logo at 320 on palette 5 */
    hc.obj_tile = KIT_OBJ_TILE;
    hc.obj_vram = VR_OBJ;
    hc.obj_pal = 3;
    hu_init(&hc);
    maps_setup();
    tt_canvas_init(VR_CANVAS, RS_BG2, PAL_CANVAS);
    rs_obj_base(VR_OBJ);
    rs_tiles_load(VR_OBJ, gm_obj_tiles, gm_obj_tile_count);
    for (int p = 0; p < 5; p++)
        if (p != 3) rs_pal_load(RS_PAL_OBJ(p), gm_obj_pals + p * 16, 16);
    scene_load(0, -1);
    rs_raster(raster, NULL);
}

/* ---- sprites ----------------------------------------------------------------------------------------------------------------------- */
static void spr(int id, int x, int y, int prio, int flags)      /* by its corner, on the screen's stage */
{
    const gm_sprite_def *d = &gm_spr[id];
    if (x <= rs_screen_left() - (int)d->w || x >= rs_screen_right() || y <= rs_screen_top() - (int)d->h || y >= rs_screen_bottom()) return;
    rs_spr(x, y, d->tile, d->w, d->h, d->pal, prio, flags);
}
/* in the scene, by its middle */
static void at(int id, int x, int y, int prio, int flags)
{
    spr(id, x - gm_spr[id].w / 2 + hu_shake_x(), y - gm_spr[id].h / 2 + oy + hu_shake_y(), prio, flags);
}

static void fruit(int kind, int x, int y, uint32_t a, int prio)
{
    int k = (int)((a + 0x08000000u) >> 28);
    if (kind == F_COCO) at(SPR_COCO + (k & 7), x, y, prio, k & 8 ? RS_SPR_HFLIP | RS_SPR_VFLIP : 0);
    else if (kind == F_STAR) at(SPR_STAR_FRUIT + (int)((((uint64_t)a * 20) >> 32) & 3), x, y, prio, 0);
    else at(SPR_DURIAN + (int)((((uint64_t)a * 27) >> 32) % 3), x, y, prio, 0);
}

/* a ring round a place, in quarters: size 0..2 */
static void ring(int size, int x, int y)
{
    for (int q = 0; q < 4; q++)
        at(SPR_WAVE + size, x + (q & 1 ? 12 : -12), y + (q & 2 ? 12 : -12), 3, (q & 1 ? RS_SPR_HFLIP : 0) | (q & 2 ? RS_SPR_VFLIP : 0));
}

/* ---- the gibbon ------------------------------------------------------------------------------------------------------------------------ */
/* an arm from the shoulder to the hand, bent by sag px across; its rims come after the fur of both arms (beads) */
static void arm(int x0, int y0, int x1, int y1, int sag, int prio)
{
    int dx = x1 - x0, dy = y1 - y0, l = (dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy), n = l / 5 + 1;
    if (n > 13) n = 13;
    for (int i = 0; i <= n; i++) {
        int b = 4 * sag * i * (n - i) / (n * n), x = x0 + dx * i / n - (l ? dy * b / l : 0), y = y0 + dy * i / n + (l ? dx * b / l : 0);
        at(SPR_ARM + 1, x, y, prio, 0);
        if (beads < 48) bead_x[beads] = (int16_t)x, bead_y[beads++] = (int16_t)y;
    }
}

/* where its hand with the fruit is, for a pull (Q8 of a full one) at this angle */
static void hand_at(int ang, int pull, int *x, int *y)
{
    uint32_t a = (uint32_t)((int64_t)ang * 4294967296ll / 1440);
    int c = tt_cos(a) * pull / 256, s = tt_sin(a) * pull / 256;
    *x = HAND_X - c * 38 / 16384, *y = HAND_Y + s * 38 / 16384;
}

static void gibbon(int t, int face, int ang, int pull, int follow, int held)
{
    int hx, hy, sx = REST_X, sy = REST_Y;
    hand_at(ang, pull, &hx, &hy);
    if (follow > 0) hx = HAND_X + 14 * follow / 16, hy = HAND_Y - 26 * follow / 16;
    sx += (hx - HAND_X) / 3 + (pull || follow ? 0 : hu_bob(t, 128, 2));       /* the whole ape swings with it */
    sy -= (sx - REST_X) * (sx - REST_X) / 40;
    if (face >= 3 && face <= 4) { hx = sx + 20, hy = sy - 22 + (face - 3) * 6; }
    beads = 0;
    at(SPR_PAW, REST_X - 2, BOUGH_Y, 2, 0);                             /* the hand on the bough */
    if (held >= 0) fruit(held, hx, hy, (uint32_t)pull << 20, 2);
    at(SPR_PAW + (held < 0), hx - (held >= 0 ? 5 : 0), hy + (held >= 0 ? 3 : 0), 2, 0);
    arm(sx + 4, sy + 1, hx - 3, hy + 2, pull ? 5 : 7, 2);
    for (int i = 0; i < beads; i++) at(SPR_ARM, bead_x[i], bead_y[i], 2, 0);
    at(SPR_BODY + face, sx, sy + 4, 2, 0);
    beads = 0;
    arm(sx - 4, sy + 1, REST_X - 2, BOUGH_Y + 3, -4, 1);
    for (int i = 0; i < beads; i++) at(SPR_ARM, bead_x[i], bead_y[i], 1, 0);
}

/* the way it will fly, its first part: enough to aim, not enough to be sure */
static void aim_dots(int ang, int pow)
{
    int32_t vx, vy, x = HAND_X * TT_ONE, y = HAND_Y * TT_ONE;
    tt_launch_speed(ang, pow, &vx, &vy);
    for (int i = 1; i <= 28; i++) {
        vy += GRAVITY;
        x += vx / 16, y += vy / 16;
        if (i % 4 == 0) at(SPR_DOT + (i > 14), x / TT_ONE, y / TT_ONE, 3, 0);
    }
}

/* ---- the play ------------------------------------------------------------------------------------------------------------------------------ */
static void effects(const tt_world *w)
{
    for (int i = 0; i < FX; i++) {
        const tt_fx *f = &w->fx[i];
        int x = f->x / 256, y = f->y / 256, k = f->t * 3 / (f->life ? f->life : 1);
        switch (f->kind) {
        case FX_SHARD: if (f->life - f->t > 12 || f->t & 2) at(SPR_SHARD + (f->look & 1), x, y, 3, (f->t / 6 & 1 ? RS_SPR_HFLIP : 0) | (f->look & 2 ? RS_SPR_VFLIP : 0)); break;
        case FX_DUST: at(SPR_DUST + k, x, y, 3, 0); break;
        case FX_WAVE: ring(f->t * 2 % 32 * 3 / 32, x, y); break;
        case FX_BURST: ring(k, x, y); break;
        case FX_LEAF: at(SPR_LEAF + f->look, x, y, 3, f->t / 5 & 1 ? RS_SPR_HFLIP : 0); break;
        default: break;
        }
    }
}

static void sleepers(const tt_world *w)                         /* a gong still asleep snores */
{
    for (int g = 0; g < w->gongs; g++) {
        int t = (w->t + g * 37) % 120;
        if (w->gong[g] < 0 || w->rung >> g & 1 || t > 70) continue;
        const tt_body *b = &w->P.b[w->gong[g]];
        at(SPR_ZED, b->x / TT_ONE + 8 + hu_bob(t, 40, 2), b->y / TT_ONE - 12 - t / 5, 3, 0);
    }
}

/* while a finger plays: again, at once */
#define AGAIN_X (RS_SCREEN_W / 2 + 54)          /* (beside the stars, well clear of the app's pause button) */
#define AGAIN_Y (tall() ? rs_screen_top() + 18 : 14)

/* three stars in the middle, where the collection has its score; a throw too many, and one falls */
static void hud(const tt_world *w)
{
    int x = RS_SCREEN_W / 2 - 26, y = tall() ? rs_screen_top() + 10 : 6, par = tt_level_get(w->level)->par;
    for (int i = 0; i < 3; i++) {
        int over = w->phase == PH_LOST, spent = i == 2 ? w->used > par : i == 1 ? w->used > par + 1 : 0, lost = spent || over;     /* (no fruit left, a gong asleep: none) */
        int now = over ? !spent : spent && w->used == par + 3 - i && w->phase == PH_FLY;
        if (now && w->pt < 45) spr(SPR_STAR + 1, x + i * 18, y + w->pt * w->pt / 24, 3, w->pt / 4 & 1 ? RS_SPR_HFLIP : 0);
        spr(SPR_STAR + !lost, x + i * 18, y, 3, 0);
    }
    const tt_level *l = tt_level_get(w->level);                 /* the fruits that wait on the bough */
    for (int i = w->used + 1, k = 0; i < l->nf; i++, k++) {
        int fx = 84 + k * 17, fy = 60;
        if (w->phase == PH_AIM && w->used && w->pt < 12) fx += (12 - w->pt) * 17 / 12;
        fruit(l->fruits[i], fx, fy + hu_bob(w->t + k * 20, 90, 1), 0, 2);
    }
}

#define DEMO_T 150
#define DEMO_POW 24                                             /* a throw that wakes the first gong: do as the hand does */
#define DEMO_PULL (60 + DEMO_POW * 196 / 100)
/* what to do, shown by a ghost hand until it has been done once; returns the pull it shows, Q8 (0: none) */
static int demo(const tt_world *w, const tt_view *v, int *ang)
{
    int t = w->pt % DEMO_T;
    if (!(v->learn & LEARN_PULL) || w->phase != PH_AIM || w->pulling || w->pt < 20) return 0;
    *ang = ANG(28);
    int p = t < 30 ? 0 : t < 80 ? (t - 30) * DEMO_PULL / 50 : t < 116 ? DEMO_PULL : 0, x = 170 - 28 * p / DEMO_PULL, y = 150 + 15 * p / DEMO_PULL;
    if (v->touch) {
        if (t < 126) at(SPR_HAND + (t >= 20 && t < 116), x, y + 8, 3, 0);
        for (int i = 1; i < 5 && p > 40; i++) at(SPR_DOT + 1, 170 + (x - 170) * i / 5, 144 + (y - 150) * i / 5, 3, 0);
    }
    return p;
}

static void hint_pad(const tt_world *w, const tt_view *v)
{
    if (v->touch || !(v->learn & LEARN_PULL) || w->phase != PH_AIM) return;
    int k = w->t / 24 % 4;
    at(SPR_DPAD, 24 + (k == 0 ? -1 : k == 2 ? 1 : 0), 140 + (k == 1 ? -1 : k == 3 ? 1 : 0), 3, 0);
    hu_glyph(HU_BTN_A, 40, 132 + oy, w->t / 24 & 1, 3);
}

static void play(const tt_world *w, const tt_view *v)
{
    int face = w->t % 170 < 6, pull = 0, ang = w->ang, follow = 0, held = -1;
    const tt_level *l = tt_level_get(w->level);
    if (w->phase == PH_AIM) {
        int p = demo(w, v, &ang);
        held = l->fruits[w->used < l->nf ? w->used : l->nf - 1];
        pull = w->pulling ? 60 + w->pow * 196 / 100 : p;
        if (w->pulling) aim_dots(w->ang, w->pow);
        else if (p == DEMO_PULL) aim_dots(ang, DEMO_POW);
        if (pull) face = 2;
    } else if (w->phase == PH_SWING) {
        held = l->fruits[w->used], pull = (60 + w->pow * 196 / 100) * (SWING_T - w->pt) / SWING_T, face = 2;
    } else if (w->phase == PH_FLY) {
        follow = w->pt < 6 ? 16 : w->pt < 26 ? 16 - (w->pt - 6) * 16 / 20 : 0;
        face = w->ring_t[w->last_ring] < 50 && w->rung ? 3 + (w->t / 8 & 1) : 0;
    } else {
        face = w->phase == PH_WON ? 3 + (w->t / 8 & 1) : 5;
    }
    if (w->ball >= 0) {
        const tt_body *b = &w->P.b[w->ball];
        int x = b->x / TT_ONE, y = b->y / TT_ONE;
        if ((v->learn & LEARN_TAP(w->fruit)) && tt_tap_helps(w)) {      /* (main.c slows the world down for it: smoothly) */
            x = (b->x + b->vx / 16 * v->part / LEARN_SLOW) / TT_ONE, y = (b->y + b->vy / 16 * v->part / LEARN_SLOW) / TT_ONE;
            if (v->touch) at(SPR_HAND + (v->st_t / 8 & 1), x + 6, y + 18, 3, 0);
            else hu_glyph(HU_BTN_A, x - 8, y + 12 + oy, v->st_t / 8 & 1, 3);
        }
        if (w->tapped && !w->touched) at(SPR_LEAF + 2, x - b->vx / TT_VONE * 2, y - b->vy / TT_VONE * 2, 2, 0);
        if (y < GROUND_Y + 4 || tt_solid(place)) fruit(w->fruit, x, y, b->a, 2);
        if (y < rs_screen_top() - 8) at(SPR_DOT, x, rs_screen_top() + 5 - oy, 3, 0);     /* over the top: where it is */
    }
    hint_pad(w, v);
    effects(w);
    gibbon(w->t, face, ang, pull, follow, held);
    sleepers(w);
    if (v->st == ST_PLAY) hud(w);
    if (v->st == ST_PLAY && v->touch && !v->paused && w->phase < PH_WON) spr(SPR_ICON, AGAIN_X - 12, AGAIN_Y - 12, 1, 0);
}

/* ---- the title, the map, the panel --------------------------------------------------------------------------------------------------------------- */
static void title(const tt_view *v)
{
    static const char name[] = "GIBBON GONGS";
    int t = v->st_t, wave = t % 300 < 90;
    if (!ht_narrow()) {
        if (shown_state != ST_TITLE) hu_logo(name, title_ramps, 2, 3, 0);
        hu_title_draw(t, v->total);
        hu_title_sprites(t, NULL, NULL);
    } else {
        ht_title tc = {.verb = HTR(PLAY), .max_players = 1, .top = HT_ROW_SLOTS, .airy = 1};
        ht_title_out o;
        if (shown_state != ST_TITLE) ht_logo(name, title_ramps, 2, HT_ROW_LOGO, 0);
        ht_title_draw(&tc, t, v->total, &o);
        ht_title_sprites(&tc, &o, t, NULL, NULL);
    }
    gibbon(t, wave ? 3 + (t / 10 & 1) : t % 170 < 6, 0, 0, 0, wave ? -1 : t / 300 % F_COUNT);
}

static int cell_x(int i) { return RS_SCREEN_W / 2 - 100 + i % 6 * 40; }
static int cell_y(int i) { return (tall() ? 54 : 42) + i / 6 * (tall() ? 44 : 34); }

static void map(const tt_view *v)
{
    int dy = ht_pin_dy(HT_PIN_PANEL), n = tt_level_count(), y0 = tall() ? 12 : 4;
    spr(SPR_HAND + (v->st_t / 16 & 1), cell_x(v->pick) + 2, cell_y(v->pick) + 4 + dy, 3, 0);
    spr(SPR_STAR + 1, RS_SCREEN_W / 2 - 34, y0 + dy, 3, 0);
    hu_number_at(v->total, RS_SCREEN_W / 2 + 6, y0 + dy, 0, 3);
    if (v->medal) hu_medal(v->medal, RS_SCREEN_W / 2 + 30, y0 - 4 + dy, 3);
    for (int i = 0; i < n; i++) {
        int x = cell_x(i), y = cell_y(i) + dy, open = i < v->open, s = v->stars[i];
        if (open) for (int k = 0; k < 3; k++) spr(SPR_MINI + (k < s), x - 12 + k * 8, y + 11 + (k == 1), 1, 0);
        else spr(SPR_LOCK, x - 4, y - 4, 1, 0);
        spr(SPR_MEDALLION + (!open ? 0 : s ? 2 : 1), x - 12, y - 12 + (i == v->pick ? hu_bob(v->st_t, 32, 1) : 0), 1, 0);
    }
}

static int icon_x(int i, int won) { return RS_SCREEN_W / 2 + (won ? (i - 1) * 40 : i * 44 - 22); }
#define ICON_Y  146

static void icons(const tt_view *v, int n, int dy, int ready)
{
    for (int i = 0; i < n; i++) {
        int id = i == 0 ? 1 : i == 1 ? 0 : 2, sel = i == v->pick;
        if (sel && v->touch && ready && !v->total && n == 2)            /* the first level lost: once more */
            spr(SPR_HAND + (v->st_t / 16 & 1), icon_x(i, 0) + 2, ICON_Y + 4 + dy, 3, 0);
        if (sel && !v->touch && ready) hu_glyph(HU_BTN_A, icon_x(i, n == 3) + 4, ICON_Y + 4 + dy, v->st_t / 16 & 1, 3);
        spr(SPR_ICON + id, icon_x(i, n == 3) - 12, ICON_Y - 12 + dy - (sel ? 2 + hu_bob(v->st_t, 32, 1) : 0), 3, 0);
    }
}

static void panel(const tt_world *w, const tt_view *v, int slide)
{
    int dy = ht_pin_dy(HT_PIN_PANEL) + slide, t = v->st_t, won = w->phase == PH_WON, mx = RS_SCREEN_W / 2;
    if (shown_state != ST_OVER) {
        hu_clear();
        hu_panel(11, PANEL_ROW, 18, PANEL_H);
    }
    if (tall() && slide > RS_SCREEN_H - (PANEL_ROW + PANEL_H) * 8) return;     /* (a phone: the panel is not in sight yet) */
    for (int i = 0; i < 3; i++) {                               /* the stars land one by one */
        int in = 24 + i * 16, on = won && i < w->stars && t >= in, up = i == 1 ? 4 : 0;
        if (on && t < in + 8) up += 8 - (t - in);
        if (on && t < in + 14) hu_sparkle(mx - 32 + i * 28 - hu_ui_x() + (t & 4), 78 + dy - up, t / 4 & 1, 3);
        spr(SPR_STAR + on, mx - 36 + i * 28, 82 + dy - up, 3, 0);
    }
    if (won && v->new_best && v->medal && t > 76) hu_medal(v->medal, mx - 12 - hu_ui_x(), 106 + dy, 3);
    else if (won) at(SPR_MEDALLION + 2, mx, 116 + dy - oy + hu_bob(t, 32, 1), 3, 0);
    else {                                                      /* somebody is still asleep */
        at(SPR_ZED, mx + 12 + hu_bob(t, 40, 2), 106 + dy - oy - t % 60 / 6, 3, 0);
        at(SPR_MEDALLION + 1, mx, 116 + dy - oy, 3, 0);
    }
    icons(v, 2 + won, dy, t > RETRY_LOCK);
}

int tt_draw_tap(int st, int x, int y, int won)
{
    int dy = ht_pin_dy(HT_PIN_PANEL);
    if (st == ST_MAP) {
        for (int i = 0; i < tt_level_count(); i++) {
            int dx = x - cell_x(i), d = y - cell_y(i) - dy - 3;
            if (dx > -20 && dx < 20 && d > -19 && d < 19) return i + 1;
        }
        return 0;
    }
    if (st == ST_PLAY && !won) return x > AGAIN_X - 18 && x < AGAIN_X + 16 && y > AGAIN_Y - 20 && y < AGAIN_Y + 20;
    if (st == ST_PLAY) dy = 0;                                  /* (the pause's icons) */
    for (int i = 0; i < 2 + won; i++) {
        int dx = x - icon_x(i, won), d = y - ICON_Y - dy;
        if (dx > -20 && dx < 20 && d > -22 && d < 22) return i + 1;
    }
    return 0;
}

/* ---- a frame ------------------------------------------------------------------------------------------------------------------------------------------ */
void tt_draw_frame(const tt_world *w, const tt_view *v)
{
    int st = v->st, slide = st == ST_OVER ? hu_slide_in(v->st_t, 20, 200) : 0, cut = shown_state < 0 || (st != shown_state && st != ST_OVER);
    ht_pin(st == ST_PLAY ? HT_PIN_OFF : st == ST_TITLE ? HT_PIN_TITLE : HT_PIN_PANEL);
    oy = st != ST_TITLE ? 0 : tall() ? rs_screen_bottom() - 36 - GROUND_Y : 62;
    int sx = hu_shake_x(), sy = hu_shake_y() + oy;
    int of = st == ST_PLAY || st == ST_OVER ? w->level : -1;
    scene_load(of >= 0 ? tt_level_get(of)->place : st == ST_MAP ? tt_level_get(v->pick)->place : 0, of);
    rs_bg_scroll(RS_BG1, 0, -slide);
    rs_bg_scroll(RS_BG2, NEAR_X - sx, 16 - sy);
    rs_bg_scroll(RS_BG3, NEAR_X - sx, NEAR_Y - sy);
    rs_bg_scroll(RS_BG4, NEAR_X, FAR_Y - oy + (st == ST_MAP ? -30 : 0));

    int want = st == ST_TITLE ? 128 + hu_bob(v->st_t, 1024, 100) : st == ST_MAP ? v->total * 256 / (3 * tt_level_count())
               : 0;
    if (st == ST_PLAY || st == ST_OVER) {
        int n = 0;
        for (int g = 0; g < w->gongs; g++) n += w->rung >> g & 1;
        want = w->phase == PH_WON ? 256 : w->gongs ? n * 170 / w->gongs : 0;
    }
    if (cut) light = want;
    else if (light < want) light += want - light > 4 ? 4 : want - light;
    else light = want;
    if (light != loaded_light) light_load();

    if (st != shown_state) {
        hu_clear();
        hu_logo_hide();
        if (st == ST_TITLE || st == ST_MAP) tt_canvas_clear();
    }
    rs_oam_clear();
    if (st == ST_TITLE) title(v);
    if (st == ST_MAP) map(v);
    if (st == ST_OVER) panel(w, v, slide);
    if (st == ST_PLAY || st == ST_OVER) {
        tt_canvas_draw(w, st == ST_PLAY);
        if (v->paused) {                                /* everything stays where it is, without the hints */
            tt_view q = *v;
            q.learn = 0;
            icons(v, 3, 0, 1);
            play(w, &q);
        } else play(w, v);
    }
    if (light > 90) spr(SPR_SUN, (tall() ? 226 : 250) - 16, 196 - (light - 90) * 150 / 166 + oy, 0, 0);
    if (light < 110)
        for (int i = 0; i < 7; i++) {                           /* the night's stars */
            static const int16_t P[7][2] = {{150, 18}, {190, 44}, {232, 14}, {286, 34}, {120, 74}, {304, 78}, {214, 72}};
            if ((v->st_t / 20 + i * 3) % 9) spr(SPR_FAR_STAR, P[i][0], P[i][1] + oy - (tall() ? 60 : 0), 0, 0);
        }
    shown_state = st;
    ui_on = st == ST_TITLE || st == ST_OVER || v->paused;
    ht_pause(v->paused, 13);
}

/* ---- save states (main.c) ---- */
void tt_draw_state_loaded(void)
{
    int turned = ht_shape_reset(), wide = map_w != (rs_screen_width() > 512 ? 128 : 64);
    if (!turned && !wide) return;
    if (wide) maps_setup(), tt_canvas_init(VR_CANVAS, RS_BG2, PAL_CANVAS), scene_load(0, -1);      /* (BG1 is empty now: everything is drawn again) */
    shown_state = -1;
}

#define S(v) rs_state_var("draw." #v, &(v), sizeof(v))
void tt_draw_state(void)
{
    S(shown_state); S(light); S(loaded_light); S(ui_on); S(oy); S(map_w); S(place); S(land_of); S(beads); S(bead_x); S(bead_y);
    RS_STATE_RASTER(raster);
    tt_canvas_state();
}
#undef S
