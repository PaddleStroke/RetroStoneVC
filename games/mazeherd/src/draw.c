/*
 * Bunny Bedlam: video. A garden at night, seen from above (DESIGN.md "Screen and layers"):
 *   BG1 the UI (the house kit), off while they run; BG3 the garden, 40 x 32 cells of 16 px, the blocks among them; sprites:
 *   the bunnies (OBJ 0, 1, 4, 5 by player), the bears (OBJ 6, the cap's colour by their level), the props (OBJ 2; OBJ 7: what
 *   nobody can pay yet), the kit's (OBJ 3). The evening's colours, the night's and the dawn's are the day's, turned.
 * The camera follows its bunny; 2 to 4 players: a view each. Widescreen: more garden. A phone held upright: a zoomed screen of
 * 496 lines, the buttons in its lower part; past the garden's end the screen is dark.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/mazeherd/LICENSE.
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
    {RS_RGB8(255, 240, 250), RS_RGB8(255, 172, 200), RS_RGB8(222, 96, 150)},
    {RS_RGB8(210, 200, 255), RS_RGB8(144, 124, 240), RS_RGB8(90, 70, 186)}};
static const char TITLE[] = "BUNNY BEDLAM";

#define ABOVE       56          /* a phone held upright: the lines above the 240 of the stage (a multiple of 8) */
#define WORLD_W     (GW * CELL)
#define WORLD_H     (GH * CELL)
#define PAL_GREEN   1           /* BG: 1 the garden, 2 house, cot and pond, 3 the blocks */
#define PAL_BEAR    6           /* OBJ */
#define PAL_DIM     7
#define PAL_BAND    4           /* BG: the strip under the HUD */
#define BAND_TILE   1000        /* ... its two tiles, after the kit's */
#define TOUCH_TILE  (KIT_OBJ_TILE + HU_OBJ_TILES)       /* the kit's stick and buttons, after its other sprites */
#define STIR_T      40          /* frames before a dizzy or dozing bear gets up: one sees it come */
#define NEAR        190         /* px: a bear off the screen this near: its sign blinks */

static int shown_state = -1, shown_best = -1, shown_pick = -1;
static int shown_light = -1, shown_level = -1;  /* the hour and the level whose colours are loaded */
static uint8_t shown_cell[CELLS];               /* the tile (T_*) on each cell, 255: none */
static int land_y0, land_y1;                    /* the lines with garden (for the raster) */
static int band_y1;                             /* the UI layer shows above this line only (for the raster) */
static int cam_x, cam_y;                        /* one view: the garden's point at the stage's top left */
static int room;                                /* sprites this view may still have (scratch, the same) */
static int vx0, vx1, vy0, vy1, under;           /* what the sprites are clipped to; all of them under the panels (scratch: set before they are drawn) */

static int tall(void) { return rs_screen_height() > RS_SCREEN_H; }
static int iabs(int v) { return v < 0 ? -v : v; }
/* a sine: 1024 a turn, +-4096 (a parabola each half: near enough for stars that go round) */
static int wave(int a)
{
    int h = a & 511, v = h * (512 - h) >> 4;
    return a & 512 ? -v : v;
}
static int clamp(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

static void raster(int line, void *user)
{
    (void)user;
    rs_bg_enable(RS_BG1, line < band_y1 && (!tall() || shown_state != ST_OVER || ht_pin_line(HT_PIN_PANEL, line)));
    rs_bg_enable(RS_BG3, line >= land_y0 && line < land_y1);
}

/* ---- the maps ----------------------------------------------------------------------------------------------------------- */
static int map_w(void) { return rs_screen_width() > 512 ? 128 : 64; }

static void maps_setup(void)
{
    rs_bg_setup(RS_BG1, map_w(), 64, VR_BG1);           /* (64 rows: the panels slide in from under the screen) */
    rs_bg_setup(RS_BG3, 128, 64, VR_BG3);
    memset(shown_cell, 255, sizeof shown_cell);
    rs_bg_enable(RS_BG1, 1), rs_bg_enable(RS_BG2, 0), rs_bg_enable(RS_BG3, 1), rs_bg_enable(RS_BG4, 0);
}

void mh_draw_init(void)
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
    hu_touch_load(TOUCH_TILE);
    uint8_t strip[2][32];
    memset(strip[0], 0x11, 32), memset(strip[1], 0x11, 32), memset(strip[1] + 20, 0x22, 8), memset(strip[1] + 28, 0x33, 4);
    rs_tiles_load(VR_BG1 + BAND_TILE, strip[0], 2);
    rs_pal_set(RS_PAL_BG(PAL_BAND) + 1, RS_RGB8(34, 28, 74)), rs_pal_set(RS_PAL_BG(PAL_BAND) + 2, RS_RGB8(112, 96, 190)), rs_pal_set(RS_PAL_BG(PAL_BAND) + 3, RS_RGB8(16, 14, 40));
    rs_tiles_load(VR_BG3, gm_garden_tiles, gm_garden_tile_count);
    maps_setup();
    rs_obj_base(VR_OBJ);
    rs_tiles_load(VR_OBJ, gm_obj_tiles, gm_obj_tile_count);
    for (int k = 0; k < 7; k++) if (k != 3) rs_pal_load(RS_PAL_OBJ(k), gm_obj_pals + k * 16, 16);       /* (the kit loaded OBJ 3) */
    for (int i = 0; i < 16; i++) rs_pal_set(RS_PAL_OBJ(PAL_DIM) + i, hu_lerp_color(gm_obj_pals[32 + i], RS_RGB8(48, 52, 100), 150));
    land_y0 = -1000, land_y1 = 1000;
    rs_raster(raster, NULL);
}

/* ---- the light of the hour: each day colour times a tint, 256 is as it is ---------------------------------------------------- */
static rs_color tinted(rs_color c, const int16_t k[3])
{
    int r = (c & 31) * k[0] >> 8, g = (c >> 5 & 31) * k[1] >> 8, b = (c >> 10 & 31) * k[2] >> 8;
    return (rs_color)(r | g << 5 | b << 10);
}

/* at: 0 .. 255 dusk to the first light, 256 + 0 .. 63: the sun comes up; negative: the light goes out, -1 .. -32 */
static void light_load(int at)
{
    static const struct { int16_t at, k[3]; } key[] = {
        {0, {236, 184, 196}}, {34, {136, 146, 226}}, {110, {118, 134, 216}}, {200, {126, 140, 222}}, {240, {212, 172, 196}}, {256, {240, 200, 188}}, {320, {256, 256, 244}}};
    int i = 1;
    int16_t k[3], half[3];
    if (at == shown_light) return;
    shown_light = at;
    int out = at < 0 ? -at : 0;
    if (out) at = 110;
    while (at > key[i].at) i++;
    for (int c = 0; c < 3; c++) {
        int span = key[i].at - key[i - 1].at;
        k[c] = (int16_t)(key[i - 1].k[c] + (key[i].k[c] - key[i - 1].k[c]) * (at - key[i - 1].at) / span);
        k[c] = (int16_t)(k[c] - k[c] * out / 80);
        half[c] = (int16_t)((k[c] * 3 + 256 * 2) / 5);  /* the blocks: brighter, they matter */
    }
    for (int p = 0; p < 3; p++)
        for (int c = 1; c < 16; c++) {
            rs_color day = gm_garden_pals[p * 16 + c];
            int ground = p == 2 && (c == 13 || c == 14), lit = p == 1 && (c == 10 || c == 11);
            rs_pal_set(RS_PAL_BG(PAL_GREEN + p) + c, lit ? day : tinted(day, p == 2 && !ground ? half : k));
        }
    rs_pal_set(0, tinted(gm_garden_pals[8], k));        /* outside: the hedges' dark */
}

static void bears_load(int level)
{   /* the caps: violet, blue, green, gold, orange, red, pink, black */
    static const uint8_t mid[LEVELS][3] = {{132, 112, 232}, {70, 140, 240}, {60, 180, 130}, {240, 190, 50}, {244, 130, 50}, {226, 50, 70}, {230, 80, 190}, {70, 64, 96}};
    if (level == shown_level) return;
    shown_level = level;
    rs_color c = RS_RGB8(mid[level][0], mid[level][1], mid[level][2]);
    rs_pal_set(RS_PAL_OBJ(PAL_BEAR) + CAP0, hu_lerp_color(c, RS_RGB8(255, 255, 255), 100));
    rs_pal_set(RS_PAL_OBJ(PAL_BEAR) + CAP1, c);
    rs_pal_set(RS_PAL_OBJ(PAL_BEAR) + CAP2, hu_lerp_color(c, RS_RGB8(30, 16, 60), 90));
    rs_pal_set(RS_PAL_OBJ(PAL_BEAR) + CAP3, hu_lerp_color(c, RS_RGB8(30, 16, 60), 150));
}

/* ---- the garden ------------------------------------------------------------------------------------------------------------ */
static int same(const mh_world *w, int x, int y, int g) { return x < 0 || y < 0 || x >= GW || y >= GH || w->ground[y * GW + x] == g; }

static int cell_tile(const mh_world *w, int c)
{
    int x = c % GW, y = c / GW, g = w->ground[c], b = w->block[c];
    unsigned h = (unsigned)(x * 7 + y * 13 + x * y);
    if (b && b != B_MUSIC && !mh_plugs(w, c)) return (g == G_PATH ? T_PILLOP : T_PILLOG) + (b == B_BRICK);     /* it only lies there */
    if (b) {
        int t = b == B_PILLOW ? (w->hp[c] <= PILLOW_HP / 2) : b == B_BRICK ? T_BRICKAG - T_PILLAG + (w->hp[c] <= BRICK_HP / 3 ? 2 : w->hp[c] <= BRICK_HP * 2 / 3) : T_BOXAG - T_PILLAG + (w->t / 16 & 1);
        return (g == G_PATH ? T_PILLAP : T_PILLAG) + t;
    }
    if (g == G_HEDGE || g == G_POND) {
        int k = !same(w, x, y - 1, g) + 2 * !same(w, x + 1, y, g) + 4 * !same(w, x, y + 1, g) + 8 * !same(w, x - 1, y, g);
        if (g == G_POND) return k ? T_POND0 + k : h % 3 ? T_POND0 : T_LILY;
        return !k && h % 5 == 0 ? T_ROSE : T_HEDGE0 + k;
    }
    if (g == G_HOUSE) return T_HOME0 + (x - 17) + y * 6;
    if (g == G_COT) return T_COT0 + (x - COT_X) + (y - COT_Y) * 4;
    if (g == G_DOOR) return T_STEP;
    if (g == G_PATH) return T_PAVEA + (int)((x + y) & 1);
    return T_GRASSA + (h % 9 == 0 ? 3 : h % 5 == 1 ? 1 : h % 7 == 2 ? 2 : 0);
}

/* behind the title: the bears' house above, the hedges below, a calm lawn where the words are */
static int title_tile(const mh_world *w, int c)
{
    int y = c / GW, side = c % GW < 20 ? 19 - c % GW : c % GW - 20;
    if (y < 3 || y >= 24) return cell_tile(w, c);
    if (side >= 9) return T_HEDGE0 + (side == 9 ? c % GW < 20 ? 2 : 8 : 0);
    return y < 5 && side < 2 ? T_STEP : T_GRASSA + (c * 7 % 23 == 0 ? 3 : c % 11 == 1);
}

static void draw_garden(const mh_world *w, int title)
{
    for (int c = 0; c < CELLS; c++) {
        int t = c < GW && w->ground[c + GW] == G_HOUSE ? T_HOME0 + c - 17 : title ? title_tile(w, c) : cell_tile(w, c);     /* (the roof lies over the hedge) */
        if (t == shown_cell[c]) continue;
        shown_cell[c] = (uint8_t)t;
        for (int q = 0; q < 4; q++) rs_bg_put(RS_BG3, c % GW * 2 + (q & 1), c / GW * 2 + (q >> 1), gm_meta[t][q]);
    }
}

/* ---- sprites -------------------------------------------------------------------------------------------------------------- */
static void spr(int id, int x, int y, int prio, int pal, int flags)
{
    const gm_sprite_def *d = &gm_spr[id];
    if (x <= vx0 - (int)d->w || x >= vx1 || y <= vy0 - (int)d->h || y >= vy1) return;
    if (--room < 0) return;
    rs_spr(x, y, d->tile, d->w, d->h, pal >= 0 ? pal : d->pal, under && prio > 2 ? 2 : prio, flags);
}

static void draw_bunny(const mh_world *w, int i, int cx, int cy, int me)
{
    const mh_runner *r = &w->r[i];
    int x = (int)(r->x / ONE) - cx, y = (int)(r->y / ONE) - cy, pal = hu_player_pal(i), step = r->moving ? 1 + r->walk / 5 % 2 : 0;
    if (w->phase == P_DAWN) {
        spr(SPR_R_JOY + (w->over_t / 9 + i) % 2, x - 8, y - 19 - ((w->over_t / 9 + i) % 2 ? 4 : 0), 2, pal, 0);
        return;
    }
    if (r->fresh && (r->fresh / 4) % 3 == 0) return;
    if (w->block[mh_cell(r->x, r->y)]) y -= 6;                      /* over a block */
    if (r->glad) { int u = (HUH_T - r->glad) % 20; y -= u * (20 - u) / 11; }     /* it has fooled a bear */
    if (i == me && (w->t < 4 * SEC || r->fresh)) spr(SPR_TIP + 1, x - 4, y - 30 + hu_bob(w->t, 24, 2), 3, -1, 0);    /* that is you */
    int id = (r->dir == 1 ? SPR_R_UP : r->dir == 3 ? SPR_R_DOWN : SPR_R_SIDE) + step;
    spr(id, x - 8, y - 19, 2, pal, r->dir == 4 ? RS_SPR_HFLIP : 0);
}

static void draw_held(const mh_world *w, const mh_bear *b, int x, int y, int t)
{
    if (b->has) spr(SPR_R_HELD + (t / 7) % 2, x - 8, y, 2, hu_player_pal(b->has - 1), 0);
    (void)w;
}

static void draw_bear(const mh_world *w, int i, int cx, int cy)
{
    const mh_bear *b = &w->b[i];
    int x = (int)(b->x / ONE) - cx, y = (int)(b->y / ONE) - cy, d = b->dir, flip = d == 4 ? RS_SPR_HFLIP : 0, walk = b->walk / 9, t = b->t, id;
    if (b->mode == M_HOME) return;
    int nap = b->mode == M_DIZZY ? DIZZY_T - t : b->mode == M_DOZE ? MUSIC_T - MUSIC_LESS * w->level - t : 99;
    if (w->phase != P_PLAY || nap > STIR_T) nap = STIR_T;
    if (nap < STIR_T) x += (t / 3) % 2 * 2 - 1;         /* it comes to: it shakes itself, then it is up. Away from it! */
    if (nap < STIR_T / 4) {
        spr(SPR_B_DOWN, x - 16, y - 20, 2, -1, 0);
        return;
    }
    switch (b->mode) {
    case M_WIND:                                        /* it has seen one: the warning */
        spr(SPR_SAY, x - 4, y > vy0 + 4 && y < vy0 + 44 ? vy0 + 6 : y - 38 - (t < 6 ? 6 - t : 0), 3, -1, 0);      /* (never under the HUD) */
        spr(SPR_B_STAMP, x - 16 + (t / 3) % 2, y - 20 - (t / 5) % 2 * 2, 2, -1, 0);
        return;
    case M_DIZZY:
        for (int k = 0; k < (nap * 3 + STIR_T - 1) / STIR_T; k++) {       /* (the last stars go out one by one) */
            int a = t * 20 + k * 341;
            spr(SPR_RING, x - 4 + wave(a + 256) * 13 / 4096, y - 20 + wave(a) * 4 / 4096, 3, -1, 0);
        }
        spr(SPR_B_SIT + 1, x - 16, y - 18, 2, -1, 0);
        return;
    case M_DOZE:
        for (int k = 0; k < 2 && nap == STIR_T; k++) { int u = (t + k * 30) % 60; spr(SPR_ZED, x + 6 + u / 6, y - 22 - u / 3, 3, -1, 0); }
        spr(SPR_B_SIT, x - 16, y - 18 + (t / 32) % 2, 2, -1, 0);
        return;
    case M_HUG: {                                       /* got you! up in the air with it: the bear's face stays in sight */
        int up = t < 10 ? 14 + t : 24;
        spr(SPR_B_STAMP, x - 16, y - 20, 2, -1, 0);
        draw_held(w, b, x, y - 16 - up, t);
        return;
    }
    case M_TUCK:
        draw_held(w, b, x, y - 4, t);
        spr(SPR_B_DOWN + (t / 12) % 2, x - 16, y - 20, 2, -1, 0);
        return;
    case M_HIT: {
        int down = t % HIT_T >= HIT_T * 2 / 3;
        if (d == 1) spr(SPR_B_UP + down, x - 16, y - 20 - down * 5, 2, -1, 0);
        else if (d == 3) spr(down ? SPR_B_DOWN : SPR_B_STAMP, x - 16, y - 20 + down * 4, 2, -1, 0);
        else spr(SPR_B_BLOW + down, x - 16 + down * (d == 2 ? 4 : -4), y - 20, 2, -1, flip);
        return;
    }
    case M_CHARGE:
        id = d == 1 ? SPR_B_UP : d == 3 ? SPR_B_DOWN : SPR_B_RUN;
        spr(id + (t / 3) % 2, x - 16, y - 20, 2, -1, flip);
        if (t % 4 < 2) spr(SPR_FLUFF, x - 4 - mh_dx[d] * 18, y + 4 - mh_dy[d] * 14, 2, -1, 0);
        return;
    case M_HUH:                                         /* where has the way gone? */
        spr(SPR_ASK, x - 4 + (t / 10) % 2, y - 38 - (t < 6 ? 6 - t : 0), 3, -1, 0);
        spr(SPR_B_SIDE, x - 16, y - 20, 2, -1, (t / 14) % 2 ? RS_SPR_HFLIP : 0);
        return;
    case M_PANT:
        spr(SPR_B_DOWN, x - 16, y - 20 + (t / 8) % 2, 2, -1, 0);
        return;
    default: break;
    }
    if (b->has && d != 1) draw_held(w, b, x + mh_dx[d] * 10, d == 3 ? y - 4 : y - 14, t);      /* (never over its face) */
    id = d == 1 ? SPR_B_UP + walk % 2 : d == 3 ? SPR_B_DOWN + walk % 2 : SPR_B_SIDE + 1 + walk % 2;
    spr(id, x - 16, y - 20, 2, -1, flip);
    if (b->has && d == 1) draw_held(w, b, x, y - 26, t);
}

/* everybody, the lowest on the screen in front */
static void draw_actors(const mh_world *w, int cx, int cy, int me)
{
    int order[RUNNERS + BEARS], n = 0;
    int32_t foot[RUNNERS + BEARS];
    for (int i = 0; i < RUNNERS + w->bears; i++) {
        if (i < RUNNERS && (w->r[i].state != R_RUN || w->bear_player == i + 1)) continue;
        int32_t f = i < RUNNERS ? w->r[i].y : w->b[i - RUNNERS].y + 8 * ONE;
        int j = n++;
        while (j > 0 && foot[j - 1] < f) foot[j] = foot[j - 1], order[j] = order[j - 1], j--;
        foot[j] = f, order[j] = i;
    }
    for (int k = 0; k < n; k++) {
        if (order[k] < RUNNERS) draw_bunny(w, order[k], cx, cy, me);
        else draw_bear(w, order[k] - RUNNERS, cx, cy);
    }
    for (int k = 0; k < n; k++) {
        int i = order[k], big = i >= RUNNERS;
        if (big && w->b[i - RUNNERS].mode == M_HOME) continue;
        int x = (int)((big ? w->b[i - RUNNERS].x : w->r[i].x) / ONE) - cx, y = (int)((big ? w->b[i - RUNNERS].y : w->r[i].y) / ONE) - cy;
        if (big) spr(SPR_SHADEB, x - 16, y + 6, 2, -1, 0);
        else if (w->players < 3) spr(SPR_SHADE, x - 8, y, 2, -1, 0);
    }
}

/* the cot: who sleeps in it, and how near a friend is to waking them */
static void draw_cot(const mh_world *w, int cx, int cy, int me)
{
    const mh_runner *self = &w->r[me];
    int x0 = COT_X * CELL - cx, y0 = COT_Y * CELL - cy, any = 0, near = 0;
    for (int i = 0; i < RUNNERS; i++) {
        if (w->bear_player == i + 1) continue;
        if (w->r[i].state == R_RUN && w->r[i].free_t > near) near = w->r[i].free_t;
        if (w->r[i].state != R_BED) continue;
        int t = w->r[i].t, u = (t + i * 17) % 70;
        any = 1;
        if (w->phase != P_DAWN && u < 50) spr(SPR_ZED, x0 + i * 16 + 9 + u / 10, y0 + 2 - u / 4, 3, -1, 0);
        spr(SPR_R_NAP + (t / 40) % 2, x0 + i * 16, y0 + 8, 2, hu_player_pal(i), 0);
    }
    if (!any || w->phase != P_PLAY) return;
    if (near)
        for (int k = 0; k < 8; k++) spr(SPR_DOT + (k * FREE_T >= near * 8), x0 + k * 8, y0 - 12, 3, -1, 0);
    else if ((w->t / 24) % 2)                           /* here: come close */
        for (int k = 0; k < 4; k++) spr(SPR_RING, x0 - 9 + (k & 1) * 74, y0 - 9 + (k >> 1) * 58, 2, -1, 0);
    if (!near && !w->night && w->players == 1 && self->human && self->state == R_RUN && !self->freed) {     /* and you: until he has done it once in the first night */
        int up = hu_bob(w->t, 24, 2);
        spr(SPR_TIP + 1, x0 + 28, y0 + 51 - up, 3, -1, RS_SPR_VFLIP);
        spr(SPR_R_FACE, x0 + 24, y0 + 60 - up, 3, hu_player_pal(me), 0);
    }
}

static void draw_things(const mh_world *w, int cx, int cy)
{
    for (int i = 0; i < 8; i++) {                       /* blows, feathers, tunes */
        int t = w->puff[i].t, c = w->puff[i].c, kind = w->puff[i].kind, x = c % GW * CELL + 4 - cx, y = c / GW * CELL + 4 - cy;
        if (!kind || t < 0 || t >= (kind == 1 || kind == 4 ? 14 : kind == 2 ? 30 : kind == 5 ? 40 : 60)) continue;
        for (int k = 0; k < (kind == 1 || w->players > 2 ? 3 : 5); k++) {
            int a = k * 1024 / 5 + c * 37;
            if (kind == 4) {                            /* it snaps in */
                if (k < 4) spr(SPR_RING, x + (k & 1 ? 1 : -1) * (14 - t / 2), y + (k & 2 ? 1 : -1) * (14 - t / 2), 3, -1, 0);
            } else if (kind == 5) spr(SPR_RING, x + wave(a + 256) * (6 + t / 3) / 4096, y - 4 - t / 2 + wave(a) * (6 + t / 3) / 6000, 3, -1, 0);
            else if (kind == 3) spr(SPR_NOTE, x + wave(t * 24 + k * 200) * 8 / 4096 + (k - 2) * 9, y - 8 - t / 2 - k % 2 * 7, 3, -1, 0);
            else spr(kind == 1 ? SPR_BIT : SPR_FLUFF + k % 2, x + wave(a + 256) * t / (kind == 1 ? 4096 : 5200), y + wave(a) * t / 6000 - t * (30 - t) / 24, 3, -1, 0);
        }
    }
}

/* a bear that stamps will run straight on: red prints where, over its whole breadth, until it stands again */
static void draw_lanes(const mh_world *w, int cx, int cy)
{
    for (int i = 0; i < w->bears; i++) {
        const mh_bear *b = &w->b[i];
        int a = b->ay * GW + b->ax, d = b->dir, most = b->mode == M_WIND ? CHARGE_CELLS : b->left + 1;
        if (w->phase != P_PLAY || (b->mode != M_WIND && b->mode != M_CHARGE)) continue;
        for (int k = 0; k < most; k++) {
            int c;
            a += mh_dy[d] * GW + mh_dx[d];
            if (a < 0 || a >= CELLS || !w->fit[a]) break;
            if (b->mode == M_WIND && k > b->t / 2) break;           /* (they run ahead, in a quarter of a second) */
            for (int s = -8; s <= 8; s += 16)
                spr(SPR_PAW + 1, (a % GW + 1) * CELL - 4 + (d & 1 ? s : 0) - cx, (a / GW + 1) * CELL - 4 + (d & 1 ? 0 : s) - cy, 1, -1, 0);
            if ((c = mh_enter_block(w, a, d)) >= 0 && mh_plugs(w, c)) break;       /* (there it will see stars) */
        }
    }
}

/* the way of the nearest bear that is up and about: its prints run ahead of it */
static void draw_trail(const mh_world *w, int me, int cx, int cy)
{
    const mh_runner *r = &w->r[me];
    int best = -1, bd = 300, run = w->t / 4 % 22;
    uint16_t to[TRAIL];
    if (w->phase != P_PLAY || r->state != R_RUN) return;
    for (int i = 0; i < w->bears; i++) {
        int d = iabs((int)((w->b[i].x - r->x) / ONE)) + iabs((int)((w->b[i].y - r->y) / ONE));
        if (w->b[i].mode == M_WALK && !w->b[i].human && d < bd) bd = d, best = i;
    }
    if (best < 0) return;
    int n = mh_trail(w, &w->b[best], to, TRAIL);
    int tail = w->players > 2 ? 2 : 6;                  /* (four views: the sprites have to do for all) */
    for (int i = run > tail ? run - tail : 0; i < n && i <= run; i++) {
        int from = i ? to[i - 1] : w->b[best].by * GW + w->b[best].bx, upright = iabs(to[i] - from) == GW, side = i & 1 ? 4 : -4;
        spr(SPR_PAW, (to[i] % GW + 1) * CELL - 4 + (upright ? side : 0) - cx, (to[i] / GW + 1) * CELL - 4 + (upright ? 0 : side) - cy, 1, -1, 0);
    }
}

/* a gap that he runs towards, or stands in: soon it is behind him; -1: none */
static int gap_ahead(const mh_world *w, int me)
{
    const mh_runner *r = &w->r[me];
    int c = mh_cell(r->x, r->y), on = mh_dy[r->dir] * GW + mh_dx[r->dir], side = r->dir & 1 ? 1 : GW;
    if (!r->human || !r->moving || r->state != R_RUN || r->stars < PILLOW_COST || w->phase != P_PLAY) return -1;
    for (int k = 0; k < 4 && !SOLID(w->ground[c]); k++, c += on)        /* (hedges all round: it ends in the garden) */
        for (int s = -1; s <= 1; s++)
            if (!SOLID(w->ground[c + s * side]) && mh_shuts(w, c + s * side)) return c + s * side;
    return -1;
}

/* here, now, a block would shut a gap: a frame; before that sparks at the gap's two ends (the runner hides its middle) */
static void draw_ghost(const mh_world *w, int me, int cx, int cy)
{
    int c = mh_gap_now(w, me);
    if (c >= 0) { spr(SPR_GHOST, c % GW * CELL - cx, c / GW * CELL - cy, 1, -1, 0); return; }
    c = gap_ahead(w, me);
    if (c < 0 || w->t / 5 % 3 == 2) return;
    int x = c % GW * CELL + 4 - cx, y = c / GW * CELL + 4 - cy, upright = w->r[me].dir & 1;
    for (int k = -22; k <= 22; k += 44) spr(SPR_RING, x + (upright ? k : 0), y + (upright ? 0 : k), 3, -1, 0);
}

static void draw_stars(const mh_world *w, int cx, int cy)
{
    for (int i = 0; i < STARS; i++) {
        const mh_star *s = &w->star[i];
        int x = s->x * CELL + 8 - cx, y = s->y * CELL + 8 - cy, big = s->kind == 2, f = (w->t / 8 + i) % 6;
        if (!s->kind || s->t < -STAR_FALL) continue;
        if (s->t < 0) {
            spr(SPR_FLUFF, x - 4 - s->t * 2 + 9, y - 4 + s->t * 5 - 12, 3, -1, 0);
            spr(big ? SPR_BIG : SPR_STAR, x - 8 - s->t * 2, y - 9 + s->t * 5, 3, -1, 0);
        } else spr(big ? SPR_BIG + (w->t / 6) % 2 : SPR_STAR + (f == 1), x - 8, y - 9 - (s->t < 12 ? s->t * (12 - s->t) / 5 : 0), 1, -1, 0);
    }
}

/* ---- what is off the screen: a bear's face on the edge, the cot when somebody sleeps in it; for a player's bear, the bunnies */
static void draw_edge(int x, int y, int face, int pal, int blink, int x0, int y0, int x1, int y1)
{
    int ex = clamp(x, x0, x1), ey = clamp(y, y0, y1), dx = x - ex, dy = y - ey;
    if (blink) return;
    if (iabs(dx) >= iabs(dy)) spr(SPR_TIP, ex + (dx > 0 ? 9 : -17), ey - 4, 3, -1, dx > 0 ? 0 : RS_SPR_HFLIP);
    else spr(SPR_TIP + 1, ex - 4, ey + (dy > 0 ? 9 : -17), 3, -1, dy > 0 ? 0 : RS_SPR_VFLIP);
    spr(face, ex - 8, ey - 8, 3, pal, 0);
}

static void draw_edges(const mh_world *w, int cx, int cy, int px, int py, int x0, int y0, int x1, int y1)
{
    int far = w->players > 2 ? 260 : 1 << 20;           /* four small views: only the bears that matter, the sprites have to do for all */
    for (int i = 0; i < w->bears; i++) {
        const mh_bear *b = &w->b[i];
        int x = (int)(b->x / ONE) - cx, y = (int)(b->y / ONE) - cy, d = iabs(x - px) + iabs(y - py);
        if (d > far) continue;
        if (b->mode == M_HOME || b->mode == M_DOZE || (x > x0 - 18 && x < x1 + 18 && y > y0 - 18 && y < y1 + 18)) continue;
        int stamps = b->mode == M_WIND || b->mode == M_CHARGE;
        if (stamps && d < NEAR) spr(SPR_SAY, clamp(x, x0, x1) - 4, clamp(y, y0, y1) + (y < y0 ? 8 : -24), 3, -1, 0);        /* it is about to charge: the sign, too */
        draw_edge(x, y, SPR_B_FACE, -1, !stamps && d < NEAR && (w->t / 5) % 3 == 0, x0, y0, x1, y1);
    }
    for (int i = 0; i < RUNNERS; i++) {
        if (w->r[i].state != R_BED || w->bear_player == i + 1) continue;
        int x = (COT_X + 2) * CELL - cx, y = COT_Y * CELL + 24 - cy;
        if (x > x0 - 40 && x < x1 + 40 && y > y0 - 30 && y < y1 + 30) break;
        draw_edge(x, y, SPR_BED, -1, (w->t / 8) % 5 == 0, x0, y0, x1, y1);
        break;
    }
}

/* a player's bear: where the bunnies are that are up */
static void draw_prey(const mh_world *w, int cx, int cy, int x0, int y0, int x1, int y1)
{
    for (int i = 0; i < RUNNERS; i++) {
        int x = (int)(w->r[i].x / ONE) - cx, y = (int)(w->r[i].y / ONE) - cy;
        if (w->r[i].state != R_RUN || w->bear_player == i + 1 || (x > x0 - 14 && x < x1 + 14 && y > y0 - 14 && y < y1 + 14)) continue;
        draw_edge(x, y, SPR_R_FACE, hu_player_pal(i), 0, x0, y0, x1, y1);
    }
}

/* ---- the HUD: the hours on their way from the moon to the sun; the stars he has ------------------------------------------- */
static void draw_hours(const mh_world *w, int cx, int y)
{
    int dawn = w->phase == P_DAWN || w->hour >= HOURS - 1;
    spr(SPR_MOON, cx - HOURS * 5 - 18, y - 4, 3, -1, 0);
    for (int i = 0; i < HOURS; i++) spr(SPR_DOT + (i >= w->hour && !(i == w->hour && (w->t / 20) % 2)), cx - HOURS * 5 + 1 + i * 10, y, 3, -1, 0);
    spr(SPR_SUN, cx + HOURS * 5 + 2, y - 4 - (dawn ? (w->t / 10) % 2 : 0), 3, -1, 0);
}

static void draw_purse(const mh_runner *r, int x, int y)
{
    int poor = r->made == 1 && r->made_t < 20;
    spr(SPR_STAR, x + (poor ? (r->made_t / 3) % 2 * 3 - 1 : 0), y, 3, -1, 0);
    hu_number_at(r->stars, x + 18, y + 1, -1, 3);
}

/* ---- the buttons: a finger's, and for a pad the signs of what its buttons do ------------------------------------------------- */
static const uint8_t price[BT_COUNT] = {0, PILLOW_COST, BRICK_COST, MUSIC_COST};

void mh_place_buttons(const mh_world *w, mh_touch *t)
{
    static const uint8_t at[BT_COUNT][2] = {{0, 0}, {HU_BUTTON_DX, HU_BUTTON_DY}, {HU_BUTTON_DX + 52, HU_BUTTON_DY}, {HU_BUTTON_DX, HU_BUTTON_DY + 52}};
    for (int k = BT_PILLOW; k < BT_COUNT; k++) {
        if (w->r[0].state == R_RUN && (k == BT_PILLOW || w->r[0].picked >= price[k])) hu_button_corner(&t->b[k], at[k][0], at[k][1]);     /* (each comes when it can first be paid) */
        else hu_button_drop(&t->b[k]), t->b[k].r = 0;
    }
}

static int danger(const mh_world *w, const mh_runner *r)
{
    for (int i = 0; i < w->bears; i++)
        if (w->b[i].mode != M_HOME && iabs((int)((w->b[i].x - r->x) / ONE)) + iabs((int)((w->b[i].y - r->y) / ONE)) < 170) return 1;
    return 0;
}

/* a newcomer who stands still while a bear comes: the way he had better run, 1 .. 4; 0: no need */
static int flee(const mh_world *w, const mh_runner *r)
{
    int bx = 0, by = 0, near = 120, lane = 0, best = 0, most;
    if (r->state != R_RUN || r->moving || r->ran || w->phase != P_PLAY) return 0;
    for (int i = 0; i < w->bears; i++) {
        const mh_bear *b = &w->b[i];
        int dx = (int)((r->x - b->x) / ONE), dy = (int)((r->y - b->y) / ONE);
        if ((b->mode != M_WALK && b->mode != M_WIND && b->mode != M_CHARGE) || iabs(dx) + iabs(dy) >= near) continue;
        near = iabs(dx) + iabs(dy), bx = dx, by = dy, lane = b->mode == M_WALK ? 0 : b->dir;
    }
    if (near == 120) return 0;
    most = -near / 4;                                   /* (across its way at the least: never into its arms) */
    for (int d = 1; d <= 4; d++) {                      /* away from it, and not into a hedge */
        int c = mh_cell(r->x, r->y), open = 0, far = mh_dx[d] * bx + mh_dy[d] * by;
        if (lane && (d + lane) % 2) far += near;        /* (it charges: to the side, out of the red) */
        while (open < 3 && !SOLID(w->ground[c])) c += mh_dy[d] * GW + mh_dx[d], open++;
        if (open == 3 && far > most) most = far, best = d;
    }
    return best;
}

static void draw_controls(const mh_world *w, const mh_view *v)
{
    static const uint8_t glyph[BT_COUNT] = {0, HU_BTN_A, HU_BTN_B, HU_BTN_X};
    const mh_runner *r = &w->r[0];
    const hu_button *b = v->fingers->b;
    int x, y, gap = mh_gap_now(w, 0) >= 0, hint = v->moved && !v->built && r->stars > 0 && r->state == R_RUN && (gap || (w->t > 25 * SEC && !danger(w, r)));     /* (with a bear near and no gap a pillow is no help: run) */
    if (hint && v->touch && b[BT_PILLOW].r) spr(SPR_HAND, b[BT_PILLOW].x - 2, b[BT_PILLOW].y + 4 + (w->t / 12) % 2 * 5, 3, -1, 0);
    for (int k = BT_PILLOW; k < BT_COUNT; k++) {
        int can = r->stars >= price[k];
        if (!b[k].r) continue;
        if (v->touch) hu_button_icon(&b[k], &x, &y);
        else {                                          /* a pad: no discs over the garden, a row of small signs in the corner */
            x = b[BT_PILLOW].x + 4 - (k - BT_PILLOW) * 24, y = b[BT_PILLOW].y + 7;
            hu_glyph(glyph[k], x, y - 23, hint && k == BT_PILLOW && (w->t / 12) % 2, 3);
        }
        if (gap && k == BT_PILLOW && !hu_button_down(&b[k]))        /* now! the frame in the garden and the button say it together */
            for (int q = 0; q < 4; q++) spr(SPR_RING, x + 4 + (q & 1 ? 19 : -19), y + 4 + (q & 2 ? 19 : -19), 3, -1, 0);
        spr(SPR_TOY + k - BT_PILLOW, x, y - 5, 3, can ? -1 : PAL_DIM, 0);
        spr(SPR_COST + k - BT_PILLOW, x, y + 11, 3, can ? -1 : PAL_DIM, 0);
        if (v->touch) hu_button_draw(&b[k], !can, TOUCH_TILE, 3);
        room -= 4;
    }
    int run = v->moved && !v->built ? flee(w, r) : 0;
    if (!v->touch) {
        int k = run ? w->t % 24 / 2 : 0;                /* (a bear: the cross runs the way he had better run) */
        if (!v->moved || run) hu_glyph(HU_BTN_DPAD, (int)(r->x / ONE) - cam_x - 8 + mh_dx[run] * k, (int)(r->y / ONE) - cam_y - 42 + mh_dy[run] * k, run || (w->t / 16) % 2, 3);
        return;
    }
    if (v->fingers->stick.finger) hu_stick_draw(&v->fingers->stick, TOUCH_TILE, 3);
    else if ((!v->moved || run) && r->state == R_RUN) { /* so: a finger pulls it */
        int u = w->t % 80, d = (w->t / 80) % 2, k = u < 20 ? u : u < 50 ? 20 : 0, dx = d ? k : 0, dy = d ? 0 : -k;
        if (run) u = 0, k = 10 + w->t % 24 / 2, dx = mh_dx[run] * k, dy = mh_dy[run] * k;       /* (at once, and again and again: there is no time) */
        x = hu_touch_left() - rs_screen_origin_x() + 48, y = rs_screen_bottom() - 54;
        if (u < 60) spr(SPR_HAND, x + dx - 5, y + dy + 2, 3, -1, 0);
        hu_stick_show(TOUCH_TILE, x, y, dx, dy, 3);
    }
    room -= 5;
}

/* ---- one view of the night -------------------------------------------------------------------------------------------------- */
/* whom player p looks at: his bunny, his bear, or the cot he sleeps in */
static void focus(const mh_world *w, int p, int *x, int *y)
{
    const mh_runner *r = &w->r[p];
    if (w->bear_player == p + 1) *x = (int)(w->b[0].x / ONE), *y = (int)(w->b[0].y / ONE);
    else *x = (int)(r->x / ONE), *y = (int)(r->y / ONE) - 6;
}

static void draw_night(const mh_world *w, int p, int cx, int cy)
{
    draw_actors(w, cx, cy, p);
    draw_cot(w, cx, cy, p);
    draw_stars(w, cx, cy);
    draw_lanes(w, cx, cy);
    draw_ghost(w, p, cx, cy);
    draw_things(w, cx, cy);                             /* (what is only nice comes last: in four views there may be no room for it) */
    draw_trail(w, p, cx, cy);
}

static int band_rows(void) { return tall() ? 6 : 4; }

/* a strip for the HUD: whoever runs under it is out of sight */
static void draw_band(void)
{
    int top = rs_screen_top() / 8, c0 = (rs_screen_left() - 7) / 8, c1 = (rs_screen_right() + 7) / 8, rows = band_rows();
    for (int y = 0; y < rows; y++)
        for (int x = c0; x < c1; x++) rs_bg_put(RS_BG1, x & (map_w() - 1), (top + y) & 63, RS_MAP(BAND_TILE + (y == rows - 1), PAL_BAND, 1, 0, 0));
}

static void set_view(int x0, int x1, int y0, int y1) { room = 124; vx0 = x0, vx1 = x1, vy0 = y0, vy1 = y1; }

static void one_view(const mh_world *w, const mh_view *v)
{
    int x, y, l = rs_screen_left(), r = rs_screen_right(), top = rs_screen_top(), up = tall(), band = v->state == ST_PLAY ? band_rows() * 8 : 0;
    focus(w, 0, &x, &y);
    cam_x = clamp(x - RS_SCREEN_W / 2, up && ht_narrow() ? -46 : -l, up && ht_narrow() ? WORLD_W - 274 : WORLD_W - r);
    cam_y = clamp(y - (up ? 150 : 132), -top - band, WORLD_H - (up ? 262 : RS_SCREEN_H));
    land_y0 = -1000, land_y1 = WORLD_H - cam_y;
    rs_bg_scroll(RS_BG3, cam_x - hu_shake_x(), cam_y - hu_shake_y());
    set_view(l, r, top, rs_screen_bottom());
    if (v->state != ST_PLAY) {
        under = 1;
        draw_night(w, 0, cam_x, cam_y);
        under = 0;
        return;
    }
    if (shown_state != ST_PLAY) draw_band();
    band_y1 = v->paused ? 1000 : top + band;
    if (w->phase == P_PLAY && !v->paused) {             /* (a bear's face at the edge stands before the buttons) */
        if (up) draw_edges(w, cam_x, cam_y, x - cam_x, y - cam_y, 76, top + band + 18, 244, 276);
        else draw_edges(w, cam_x, cam_y, x - cam_x, y - cam_y, l + 14, band + 18, r - 14, 224);
        draw_controls(w, v);
    }
    /* the score alone in the middle, the hours under it, the stars beside it (clear of the app's two corners) */
    hu_number(w->r[0].score, RS_SCREEN_W / 2, top + (up ? 10 : 4), 3);
    draw_hours(w, RS_SCREEN_W / 2, top + (up ? 32 : 21));
    draw_purse(&w->r[0], up ? 84 : l + 36, top + (up ? 10 : 4));
    vy0 = top + band - 4;
    under = v->paused;                                  /* (the word PAUSED stands before everybody) */
    draw_night(w, 0, cam_x, cam_y);
    under = 0;
}

static void split_views(const mh_world *w, const mh_view *v)
{
    rs_viewport vp[8];
    int n = hu_split(w->players, HU_SPLIT_QUAD, vp), all = n;
    land_y0 = -1000, land_y1 = 1000;
    for (int p = 0; p < n; p++) {
        int x, y;
        focus(w, p, &x, &y);
        int cx = clamp(x - vp[p].w / 2, 0, WORLD_W - vp[p].w), cy = clamp(y - vp[p].h / 2, 0, WORLD_H - vp[p].h);
        vp[p].layers = 4, vp[p].objs = 1;
        vp[p].sx[2] = (int16_t)cx, vp[p].sy[2] = (int16_t)cy;
        hu_view_oam_begin(&vp[p]);
        int left = p ? room > 0 ? room : 0 : 0;         /* what the view before did not need */
        set_view(0, vp[p].w, 0, vp[p].h);
        room = 116 / n + left;
        if (!v->paused) {
            int bl = p == 0 ? 36 : 4, br = p == 1 ? 52 : 20;     /* clear of the app's back and pause buttons */
            if (p == 0) draw_hours(w, vp[p].w / 2, 38);
            if (w->bear_player == p + 1) spr(SPR_B_FACE, bl, 3, 3, -1, 0), hu_number_at(w->b[0].score, bl + 18, 4, -1, 3);
            else draw_purse(&w->r[p], bl, 3);
            spr(w->bear_player == p + 1 ? SPR_B_FACE : SPR_R_FACE, vp[p].w - br, 3, 3, w->bear_player == p + 1 ? -1 : hu_player_pal(p), 0);
            if (w->r[p].state == R_BED && w->bear_player != p + 1) hu_glyph(HU_BTN_A, x - cx - 8, y - cy + 22, (w->t / 8) % 2, 3);
            if (w->bear_player == p + 1) draw_prey(w, cx, cy, 12, 40, vp[p].w - 12, vp[p].h - 12);
            else draw_edges(w, cx, cy, x - cx, y - cy, 12, p ? 40 : 66, vp[p].w - 12, vp[p].h - 12);
        }
        draw_night(w, p, cx, cy);
        hu_view_oam_end(&vp[p]);
    }
    if (tall()) {                                       /* (above and below them: dark) */
        for (int k = 0; k < 2; k++) {
            memset(&vp[all], 0, sizeof vp[all]);
            vp[all].x = (int16_t)rs_screen_left(), vp[all].w = (int16_t)rs_screen_width();
            vp[all].y = (int16_t)(k ? RS_SCREEN_H : rs_screen_top()), vp[all].h = (int16_t)(k ? rs_screen_bottom() - RS_SCREEN_H : -rs_screen_top());
            all += vp[all].h > 0;
        }
    }
    if (v->paused) {                                    /* the word, over the middle */
        rs_viewport box = {.x = 72, .y = 96, .w = 176, .h = 32, .layers = 1};
        box.sx[0] = box.x, box.sy[0] = box.y;
        vp[all++] = box;
    }
    rs_viewports(all, vp, RS_HEX(0x1a1a38));
}

/* ---- the UI --------------------------------------------------------------------------------------------------------------- */
static void icon(int p, int cx, int cy, int t, void *user)
{
    const mh_view *v = user;
    int last = p == hu_players() - 1 && p > 0, bear = v->bear == p + 1;
    if (last && v->state == ST_TITLE) spr(SPR_TIP, cx + 11, cy - 4 + (t / 20) % 2, 3, -1, 0), spr(SPR_TIP, cx - 19, cy - 4 + (t / 20) % 2, 3, -1, RS_SPR_HFLIP);
    spr(bear ? SPR_B_FACE : SPR_R_FACE, cx - 8, cy - 8 + hu_bob(t + p * 16, 64, 1), 3, bear ? -1 : hu_player_pal(p), 0);
}

/* the title's little play: a bear after a bunny; a pillow drops; feathers, stars, and off it goes */
static void draw_mascots(int cx, int y, int t)
{
    enum { LOOP = 330, DROP = 96, HIT = 140, UP = 250 };
    int u = t % LOOP, run = (u / 5) % 2, bx = -120 + u * 3 / 2, gx = u < HIT ? -186 + u * 4 / 3 : u < UP ? 0 : (u - UP) * 3 / 2;
    if (u < HIT) gx = -30 - (HIT - u) * 5 / 4;
    else gx += -30;
    if (u >= DROP && u < HIT) spr(SPR_FLUFF, cx + 1, y - 26, 3, -1, 0);
    if (u >= HIT && u < HIT + 40)
        for (int k = 0; k < 6; k++) { int a = k * 170, q = u - HIT; spr(SPR_FLUFF + k % 2, cx - 4 + wave(a + 256) * q / 4096, y - 14 + wave(a) * q / 6000 - q * (40 - q) / 30, 3, -1, 0); }
    if (bx < 120) spr(SPR_R_SIDE + 1 + run, cx + bx - 8, y - 23, 2, 0, 0);
    if (u > 200 && u < LOOP) spr(SPR_R_JOY + (u / 9) % 2, cx + 60, y - 24 - (u / 9) % 2 * 3, 2, 0, 0);
    if (u >= HIT && u < UP) {
        for (int k = 0; k < 3; k++) { int a = u * 20 + k * 341; spr(SPR_RING, cx + gx - 4 + wave(a + 256) * 13 / 4096, y - 32 + wave(a) * 4 / 4096, 3, -1, 0); }
        spr(SPR_B_SIT + 1, cx + gx - 16, y - 31, 2, -1, 0);
    } else spr((u < HIT ? SPR_B_RUN : SPR_B_SIDE + 1) + run, cx + gx - 16, y - 31, 2, -1, 0);
}

static int arrow_y;                             /* the title: the night's row (the taps look it up) */
static int title_mid(void) { return ht_narrow() ? ht_mid_x() : RS_SCREEN_W / 2; }

int mh_draw_arrow_at(int x, int y)
{
    int dx = x - title_mid();
    if (shown_state != ST_TITLE || iabs(y - arrow_y) > 18 || iabs(dx) > 90) return 0;
    return dx < -14 ? -1 : dx > 14 ? 1 : 0;
}

static void draw_title(const mh_world *w, const mh_view *v)
{
    char s[24];
    int t = v->st_t;
    (void)w;
    snprintf(s, sizeof s, "%s NIGHT %d %s", v->pick > 0 ? HU_ARROW_LEFT : " ", v->pick + 1, v->pick < v->open - 1 ? HU_ARROW_RIGHT : " ");
    if (!ht_narrow()) {
        if (shown_state != ST_TITLE) hu_logo(TITLE, title_ramps, 2, 2, 0);
        hu_title_draw(t, v->best);
        hu_title_sprites(t, icon, (void *)v);
        hu_clear_rows(10, 1);
        if (v->open > 1) hu_text(hu_center(s, 0), 10, s);
        arrow_y = 84;
        draw_mascots(RS_SCREEN_W / 2, 132, t);
        return;
    }
    ht_title tc = {.verb = HTR(PLAY), .max_players = RUNNERS, .top = HT_ROW_SLOTS, .hint = v->open > 1 ? s : NULL, .airy = 1};
    ht_title_out o;
    if (shown_state != ST_TITLE) ht_logo(TITLE, title_ramps, 2, HT_ROW_LOGO, 0);
    ht_title_draw(&tc, t, v->best, &o);
    ht_title_sprites(&tc, &o, t, icon, (void *)v);
    arrow_y = o.gap_y1 + 4;
    int feet = rs_screen_bottom() - 14;                 /* between the hedges under the words */
    draw_mascots(ht_mid_x(), feet < 384 ? feet : 384, t);
}

static void draw_over(const mh_world *w, const mh_view *v, int slide)
{
    static const int medals[4] = MEDAL_SCORES;
    int t = v->st_t, first = shown_state != ST_OVER || t == RETRY_LOCK, score = w->r[0].score, medal = hu_medal_of(score, medals);
    const char *back = HTR(BACK_TITLE), *title = w->phase == P_DAWN ? "GOOD MORNING" : w->players > 1 ? "GOOD NIGHT" : "GAME OVER";
    if (w->players > 1) {
        int key[RUNNERS];
        hu_standing rank;
        for (int p = 0; p < w->players; p++) key[p] = w->bear_player == p + 1 ? w->b[0].score : w->r[p].score;
        hu_rank(&rank, w->players, key, key);
        if (ht_narrow()) {
            if (first) ht_results_panel(&rank, title);
            ht_results_sprites(&rank, t, slide);
        } else {
            if (first) hu_results_panel(&rank, title);
            hu_results_sprites(&rank, t, slide);
        }
        for (int i = 0; i < rank.n; i++) {
            int x, y;
            if (ht_narrow()) ht_results_icon_pos(&rank, i, &x, &y);
            else hu_results_icon_pos(&rank, i, &x, &y);
            icon(rank.order[i], x, y + slide, t, (void *)v);
        }
        if (ht_narrow()) ht_retry_line_at(hu_results_retry_row(&rank), t, RETRY_LOCK, back);
        else hu_retry_line_at(hu_results_retry_row(&rank), t, RETRY_LOCK, back);
    } else if (ht_narrow()) {
        if (first) { ht_banner(4, title); ht_gameover_panel(v->new_best, NULL, back); }
        ht_gameover_sprites(score, v->best, medal, t, slide);
        ht_retry_line_at(ht_gameover_retry_row(NULL), t, RETRY_LOCK, back);
    } else {
        if (first) { hu_banner(4, title); hu_gameover_panel(1, v->new_best, score, 0); }
        hu_gameover_sprites(1, score, 0, v->best, medal, t, slide);
        hu_retry_line(t, RETRY_LOCK, back);
    }
}

void mh_draw_frame(const mh_world *w, const mh_view *v)
{
    int play = v->state == ST_PLAY, split = play && w->players > 1, slide = v->state == ST_OVER ? hu_slide_in(v->st_t, 20, 200) : 0;
    rs_screen_fill(!split);                             /* (set before the UI: it follows the columns shown) */
    ht_pin(play ? HT_PIN_OFF : v->state == ST_TITLE ? HT_PIN_TITLE : HT_PIN_PANEL);
    rs_bg_scroll(RS_BG1, 0, -slide);
    if (v->state != shown_state || v->best != shown_best || v->pick != shown_pick) {
        hu_clear();
        shown_state = -1;
    }
    rs_oam_clear();
    set_view(rs_screen_left(), rs_screen_right(), rs_screen_top(), rs_screen_bottom());
    light_load(v->state == ST_TITLE ? 34 : w->phase == P_LOST ? -(w->over_t < 60 ? 1 + w->over_t / 2 : 31) : w->phase == P_DAWN ? 256 + (w->over_t < 128 ? w->over_t / 2 : 64) : (int)((int64_t)w->t * 256 / NIGHT_T(w->night)) & ~1);
    bears_load(w->level < LEVELS ? w->level : LEVELS - 1);
    draw_garden(w, v->state == ST_TITLE);
    band_y1 = 1000;
    if (v->state == ST_TITLE) {
        draw_title(w, v);
        cam_x = WORLD_W / 2 - RS_SCREEN_W / 2, cam_y = tall() ? ABOVE : 64;
        land_y0 = -1000, land_y1 = 1000;
        rs_bg_scroll(RS_BG3, cam_x, cam_y);
        rs_viewports(0, NULL, 0);
    } else if (split) split_views(w, v);
    else {
        if (v->state == ST_OVER) draw_over(w, v, slide);
        rs_viewports(0, NULL, 0);
        one_view(w, v);
    }
    shown_state = v->state;
    shown_best = v->best;
    shown_pick = v->pick;
    ht_pause(v->paused, 13);
}

/* ---- save states (main.c) ---- */
/* a state saved on a screen of another size brings that size's maps: this screen's again, the UI redrawn */
void mh_draw_state_loaded(void)
{
    if (!ht_shape_reset() && rs_bg_map_w(RS_BG1) == map_w()) return;
    maps_setup();
    shown_state = -1;
}

#define S(v) rs_state_var("draw." #v, &(v), sizeof(v))
void mh_draw_state(void)
{
    S(shown_state); S(shown_best); S(shown_pick); S(shown_light); S(shown_level); S(shown_cell);
    S(land_y0); S(land_y1); S(band_y1); S(cam_x); S(cam_y); S(arrow_y);
    RS_STATE_RASTER(raster);
}
#undef S
