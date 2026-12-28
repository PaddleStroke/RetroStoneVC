/*
 * Meerkat Freeze: video. A savanna seen from the side (DESIGN.md "Screen and layers"):
 *   BG1 the UI (the house kit); BG2 what the birds sit on (the tree, the termites' mound, a cloud): it goes by slowly, so a
 *   field's birds are on the screen all the time; BG3 the hills, the plain, the path, the earth (two speeds, split at the
 *   horizon by the raster); the backdrop the sky, lower sun, warmer sky.
 *   Sprites: the sun (behind the hills), the birds (OBJ 6, 7), the meerkats (OBJ 0; players 2-4: 1, 4, 5), the props (2),
 *   the kit's (3). The meerkats' and the birds' pictures are copied into the video memory when they change.
 * When a bird has seen somebody, and only then, the light goes: the scenery darkens, the meerkats and the birds stay bright;
 * the bird comes down and flies off with the meerkat.
 * The daylight left is a bar at the top: a small sun on its way to the moon.
 * Widescreen: more savanna on both sides. A phone held upright: a zoomed screen of 520 lines, more sky above, the burrows
 * under the ground below. The play is the same everywhere.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/meerkatfreeze/LICENSE.
 */
#include "game.h"
#include "assets.h"
#include "house_ui.h"
#define HT_PIN_SLIDES 1          /* the panel slides in once and whole on an upright phone */
#include "house_tall.h"
#include <string.h>

/* the title logo: one 3-shade ramp per word (light, mid, dark) */
static const rs_color title_ramps[2][3] = {
    {RS_RGB8(255, 226, 150), RS_RGB8(246, 168, 76), RS_RGB8(196, 100, 48)},
    {RS_RGB8(255, 255, 255), RS_RGB8(190, 232, 252), RS_RGB8(104, 164, 220)}};

#define GROUND_Y0   104         /* the savanna's first line (tools/make_art.py GROUND_TOP), 256 lines high */
#define HORIZON     148
#define PERCH_Y0    (-88)       /* the tree's top line (PERCH_TOP) */
#define SEAT_Y      101         /* the birds' feet */
#define ABOVE       160         /* a phone held upright: the lines above the 240 of the stage (a multiple of 8) */
#define GROUP_DX    640         /* px of BG2 between two fields' birds (its map is 1024 wide) */
#define DRIFT       32          /* how far a field's birds go by while it is crossed */
#define SUN_X       80
#define PATH_END    216         /* the earth begins */
#define FRONT_Y     208         /* the feet of what is in front */

static int shown_state = -1, shown_best = -1;
static int shown_perch = -1;                    /* the field whose tree and mound are on BG2 */
static int shown_hero[MAX_PLAYERS] = {-1, -1, -1, -1};          /* the picture in each slot */
static int shown_bird[2] = {-1, -1};
static int sun_q4 = SUN_FULL * 16;              /* the sun as shown: it follows the daylight smoothly */
static int glare;                               /* 0 .. 256: a bird has seen somebody, the light goes */
static int night;                               /* 0 .. 256: the sun is down */
/* set by draw_frame for the raster */
static int scene_dy, hill_x, path_x;
static uint8_t sky_top[3], sky_hor[3];

static int tall(void) { return rs_screen_height() > RS_SCREEN_H; }

/* ---- the light ------------------------------------------------------------------------------------------------------ */
static int mix(int a, int b, int k) { return a + (b - a) * k / 256; }

static void raster(int line, void *user)
{
    int top = rs_screen_top(), y = line - scene_dy, hor = HORIZON - 12, c[3];
    (void)user;
    if (ht_narrow() && shown_state == ST_OVER) rs_bg_enable(RS_BG1, ht_pin_line(HT_PIN_PANEL, line));   /* (the panel slides in: once, not twice) */
    int k = y >= hor ? 256 : (y - (top - scene_dy)) * 256 / (hor - (top - scene_dy));
    if (k < 0) k = 0;
    static const uint8_t earth[3] = {100, 52, 48};      /* (under the last line, when the picture shakes) */
    for (int i = 0; i < 3; i++) c[i] = y > PATH_END ? earth[i] : mix(sky_top[i], sky_hor[i], k) + ((line & 4) ? (i == 1 ? 2 : 4) : 0);
    rs_pal_set(0, RS_RGB8(c[0] > 255 ? 255 : c[0], c[1] > 255 ? 255 : c[1], c[2] > 255 ? 255 : c[2]));
    if (line == top) {                                  /* above the savanna's 256 lines, and the tree's 240: nothing */
        rs_bg_enable(RS_BG3, 0);
        rs_bg_enable(RS_BG2, 0);
        rs_bg_scroll(RS_BG3, hill_x, -GROUND_Y0 - scene_dy - hu_shake_y());
    }
    if (y >= GROUND_Y0 + 5 && y < GROUND_Y0 + 9) rs_bg_enable(RS_BG3, 1);        /* (its first lines are empty: room to shake) */
    if (y == GROUND_Y0 + 256) rs_bg_enable(RS_BG3, 0);
    if (y >= PERCH_Y0 && y < HORIZON + 8 && line >= top) rs_bg_enable(RS_BG2, 1);
    if (y == HORIZON + 8) rs_bg_enable(RS_BG2, 0);
    if (y == HORIZON) rs_bg_scroll(RS_BG3, path_x, -GROUND_Y0 - scene_dy - hu_shake_y());
}

static void put_pal(int first, const uint16_t *src, int n, int dusk)
{
    for (int i = 0; i < n; i++) {
        rs_color c = hu_lerp_color(src[i], RS_RGB8(120, 48, 84), dusk * 96 / 256);
        c = hu_lerp_color(c, RS_RGB8(26, 22, 66), night * 150 / 256);
        rs_pal_set(first + i, hu_lerp_color(c, RS_RGB8(44, 18, 62), glare * 120 / 256));
    }
}

/* the colours of the hour: sun 0 .. 256 (high) */
static void light(int sun)
{
    static const uint8_t key[4][2][3] = {               /* top, horizon: noon, afternoon, sunset, night */
        {{64, 150, 208}, {214, 236, 222}}, {{84, 134, 196}, {255, 224, 160}}, {{92, 74, 146}, {255, 142, 88}}, {{14, 16, 50}, {72, 52, 104}}};
    int s = 256 - sun, i = s < 128 ? 0 : 1, k = i ? (s - 128) * 2 : s * 2;
    for (int j = 0; j < 3; j++) {
        int a = mix(mix(key[i][0][j], key[i + 1][0][j], k), key[3][0][j], night);
        int b = mix(mix(key[i][1][j], key[i + 1][1][j], k), key[3][1][j], night);
        static const uint8_t dark[3] = {50, 18, 62};
        sky_top[j] = (uint8_t)mix(a, dark[j], glare * 150 / 256);
        sky_hor[j] = (uint8_t)mix(b, dark[j], glare * 100 / 256);
    }
    int dusk = s < 96 ? 0 : (s - 96) * 256 / 160;
    put_pal(RS_PAL_BG(1), gm_ground_pal, 32, dusk);
    put_pal(RS_PAL_BG(3), gm_perch_pal, 16, dusk);
}

/* ---- the maps ------------------------------------------------------------------------------------------------------- */
static int map_w(void) { return rs_screen_width() > 512 ? 128 : 64; }

static void perch_block(int x, int y, int sx, int sy, int w, int h)     /* px, multiples of 8: from the sheet to line y */
{
    for (int j = 0; j < h / 8; j++)
        for (int i = 0; i < w / 8; i++)
            rs_bg_put(RS_BG2, (x / 8 + i) & 127, y / 8 + j, gm_perch_map[(sy / 8 + j) * (PERCH_W / 8) + sx / 8 + i]);
}

static int pair(const field *f) { return f->kind[1] >= 0; }
static int bird_dx(const field *f, int i) { return pair(f) ? (i ? 56 : -48) : 0; }
static int on_mound(const field *f, int i) { return pair(f) ? i : f->kind[0] == WK_VULTURE || (f->n > 4 && (f->n & 1)); }

/* field f's tree, mound and cloud, and nothing else */
static void perch_paint(const field *f)
{
    int c = (f->n * GROUP_DX & 1023) + 1024;
    for (int y = 0; y < 32; y++)                        /* the field we leave is still on the screen: it stays, to its second cloud */
        for (int x = 0; x < 128; x++) {
            int d = (x * 8 - c) & 1023;
            if (d < 256 || d >= 528) rs_bg_put(RS_BG2, x, y, 0);
        }
    perch_block(pair(f) ? c + 8 : c - 104, 48, 96, 8, 64, 24);
    if (rs_screen_width() <= 480) perch_block(c + 80, 96, 96, 8, 64, 24);       /* it would come round on a wider one */
    for (int i = 0; i < (pair(f) ? 2 : 1); i++) {
        int x = c + bird_dx(f, i);
        if (on_mound(f, i)) perch_block(x - 32, 184, 96, 184, 64, 56);
        else perch_block(x - 40, 0, 0, 0, 96, 240);
    }
    shown_perch = f->n;
}

static void maps_setup(void)
{
    int mw = map_w();
    rs_bg_setup(RS_BG1, mw, 64, VR_BG1);                /* (64 rows: the panels slide in from under the screen) */
    rs_bg_setup(RS_BG2, 128, 32, VR_BG2);
    rs_bg_setup(RS_BG3, mw, 32, VR_BG3);
    rs_tiles_load(VR_BG3, gm_bg3_tiles, tall() ? gm_bg3_tile_count : GROUND_TILES_43);
    for (int y = 0; y < 32; y++)
        for (int x = 0; x < mw; x++) {
            int row = tall() || y < 17 ? y : 17;        /* 4:3: no burrows under the title's text, only earth */
            rs_bg_put(RS_BG3, x, y, (uint16_t)(gm_ground_map[row * 32 + (x & 31)] | RS_MAP_PRIO));
        }
    for (int l = 0; l < 3; l++) rs_bg_enable(l, 1);
    shown_perch = -1;
}

void draw_init(void)
{
    rs_screen_origin(rs_screen_margin());               /* widescreen: the 320-px stage centred */
    if (tall()) {
        int extra = rs_screen_height() - RS_SCREEN_H;   /* a shorter phone: fewer lines, the stage keeps its place */
        rs_screen_origin_v((extra * ABOVE / (ZOOM_H - RS_SCREEN_H) + 7) & ~7);      /* (up: never a line under the ground's last) */
    }
    hu_config hc = hu_defaults();       /* BG1 at VRAM 0, the kit at 0 on palette 0, the logo at 320 on palette 5 */
    hc.obj_tile = KIT_OBJ_TILE;         /* the kit sprites after the game's */
    hc.obj_vram = VR_OBJ;
    hc.obj_pal = 3;
    hu_init(&hc);
    rs_tiles_load(VR_BG2, gm_bg2_tiles, gm_bg2_tile_count);
    maps_setup();
    rs_obj_base(VR_OBJ);
    rs_tiles_load(VR_OBJ, gm_obj_tiles, gm_obj_tile_count);
    rs_pal_load(RS_PAL_OBJ(0), gm_obj_pals, 48);        /* (the kit loaded OBJ 3) */
    rs_pal_load(RS_PAL_OBJ(4), gm_obj_pals + 64, 32);
    rs_raster(raster, NULL);
}

/* ---- sprites -------------------------------------------------------------------------------------------------------- */
static void spr(int id, int x, int y, int prio, int pal, int flags)
{
    const gm_sprite_def *d = &gm_spr[id];
    if (x <= rs_screen_left() - (int)d->w || x >= rs_screen_right() || y <= rs_screen_top() - (int)d->h ||
        y >= rs_screen_bottom()) return;
    rs_spr(x, y, d->tile, d->w, d->h, pal >= 0 ? pal : d->pal, prio, flags);
}

/* a meerkat's picture (HERO_*), its feet at x, y */
static void hero(int p, int pic, int x, int y, int prio, int flip)
{
    if (shown_hero[p] != pic) {
        rs_tiles_load(VR_OBJ + SLOT_HERO + p * 16, gm_hero_tiles + gm_hero_first[pic] * 32, 16);
        shown_hero[p] = pic;
    }
    if (x > rs_screen_left() - 16 && x < rs_screen_right() + 16)
        rs_spr(x - 16, y - 31, SLOT_HERO + p * 16, 32, 32, hu_player_pal(p), prio, flip ? RS_SPR_HFLIP : 0);
}

/* bird i's picture, its feet at x, y */
static void bird(int i, int kind, int pose, int x, int y, int prio)
{
    int pic = kind * BIRD_POSES + pose;
    if (shown_bird[i] < 0 || shown_bird[i] / BIRD_POSES != kind) rs_pal_load(RS_PAL_OBJ(6 + i), gm_bird_pals + kind * 16, 16);
    if (shown_bird[i] != pic) {
        rs_tiles_load(VR_OBJ + SLOT_BIRD + i * 36, gm_bird_tiles + pic * 36 * 32, 36);
        shown_bird[i] = pic;
    }
    if (y > rs_screen_top()) rs_spr(x - 24, y - 48, SLOT_BIRD + i * 36, 48, 48, 6 + i, prio, 0);
}

/* +N (or N), gold, then a red x2 */
static void points(int n, int cx, int y, int plus, int twice)
{
    int d = n > 99 ? 3 : n > 9 ? 2 : 1, w = d + plus + (twice ? 2 : 0), x = cx - w * 7 / 2;
    if (plus) spr(SPR_NUM, x, y, 3, -1, 0), x += 7;
    for (int k = d == 3 ? 100 : d == 2 ? 10 : 1; k; k /= 10, x += 7) spr(SPR_NUM + 1 + n / k % 10, x, y, 3, -1, 0);
    if (twice) spr(SPR_NUM + 11, x + 1, y, 3, -1, 0), spr(SPR_NUM + 12, x + 8, y, 3, -1, 0);
}

/* ---- the field ------------------------------------------------------------------------------------------------------ */
static int cam_px(const world *w) { return (int)(w->cam >> 8); }
static int stage_x(const world *w, int x) { return CAM_X + x - cam_px(w) + hu_shake_x(); }
static int lane_x(const world *w, int p) { return (w->players - 1 - p) * 7 - (w->players - 1) * 7 / 2; }   /* the farther, the more to the right */
static int feet_y(const world *w, int p) { return w->players == 1 ? 197 : 206 - (w->players - 1 - p) * (24 / w->players); }

/* the grass: a row behind the meerkats and one in front of them */
static void draw_grass(const field *f, int x0, int front)
{
    for (int i = 0; i < f->zones; i++) {
        const zone *z = &f->z[i];
        if (z->kind != Z_GRASS) continue;
        for (int k = 0, x = 0; x < z->w; x += 26, k++) {
            int at = x + 32 > z->w ? z->w - 32 : x;
            if (front) spr(SPR_TUFT + (k & 1), x0 + z->x + at, FRONT_Y - 20, 2, -1, k & 2 ? RS_SPR_HFLIP : 0);
            else spr(SPR_TUFT + (~k & 1), x0 + z->x + at, 162, 2, -1, k & 2 ? 0 : RS_SPR_HFLIP);
        }
    }
}

static void draw_things(const world *w, const field *f, int x0, int melon)
{
    for (int i = 0; i < f->beetles; i++) {
        const beetle *b = &f->b[i];
        if (b->gone) continue;
        spr((b->gold ? SPR_GOLDBUG : SPR_BEETLE) + ((w->t + i * 7) / 12 & 1), x0 + b->x - 8, FRONT_Y - 19, 2, -1, 0);
        if (b->gold && ((w->t / 8 + i) & 3) == 0) hu_sparkle(x0 + b->x + 2, FRONT_Y - 20, w->t / 4 & 1, 2);
    }
    spr(SPR_MELON + melon, x0 + f->len, FRONT_Y - 34, 2, -1, 0);
    for (int i = 0; i < f->zones; i++) {
        const zone *z = &f->z[i];
        if (z->kind == Z_ANTS) spr(SPR_ANTS + (w->t / 6 & 1), x0 + z->x, 189, 2, -1, 0);
        if (z->kind == Z_BURROW) spr(SPR_HOLE, x0 + z->x - 2, 190, 2, -1, 0);
    }
    int n = f->n + 1;                                   /* the field's number, on its sign */
    if (n > 9) spr(SPR_NUM + 1 + n / 10 % 10, x0 - 32, 155, 2, -1, 0);
    spr(SPR_NUM + 1 + n % 10, x0 - (n > 9 ? 25 : 28), 155, 2, -1, 0);
    spr(SPR_SIGN, x0 - 36, 154, 2, -1, 0);
}

static int hero_picture(const world *w, const meerkat *m, int p)
{
    const watcher *a = &w->w[w->act];
    int wakes = w->phase == PH_PLAY && (a->state == WS_RED || a->state == WS_LOOK);
    switch (m->state) {
    case MS_RUN: return HERO_RUN + (m->t / (m->v > 520 ? 3 : 4)) % 4;
    case MS_SLIDE: return HERO_SLIDE;
    case MS_HOP: return HERO_HOP + (m->t / 4) % 2;
    case MS_SEEN:
        if (w->phase == PH_CAUGHT && w->pt < CAUGHT_T)  /* caught in the act: what it did wrong stands still for a moment */
            return m->was == MS_HOP ? HERO_HOP : m->was == MS_SLIDE ? HERO_SLIDE : HERO_RUN;
        return HERO_SEEN + (m->t / 3) % 2;
    case MS_PEEK: return HERO_PEEK + (m->t > 6);
    case MS_CHEER: return HERO_CHEER + ((w->t + p * 5) / 8) % 2;
    case MS_SLEEP: return m->t < 30 ? HERO_STAND + 1 : HERO_SLEEP + (m->t / 32) % 2;
    default:
        if (wakes) return HERO_STILL;                   /* arms down, at ease: safe */
        return HERO_STAND + ((w->t + p * 37) % 90 > 84);
    }
}

static int group_x(const world *w);

/* The end of a run, for everybody to see: the bird that saw it comes down and flies off with it. Its feet at x, y: 0 it is
 * on its way, 1 it has somebody. */
#define HANG        28          /* px from the bird's feet to the meerkat's */
static int catch_at(const world *w, int *x, int *y)
{
    int u = w->pt - FRIGHT_T, x0 = group_x(w) + bird_dx(&w->f, w->act), x1 = stage_x(w, (int)(w->catch_x >> 8)), y1 = 197 - HANG;
    if (u < 0) u = 0;
    if (u < SWOOP_T) {                                  /* down in a bow */
        *x = x0 + (x1 - x0) * u / SWOOP_T;
        *y = SEAT_Y + (y1 - SEAT_Y) * u * u / (SWOOP_T * SWOOP_T);
        return 0;
    }
    u -= SWOOP_T;
    *x = x1 - u - u * u / 8;                            /* (off every screen in LIFT_T) */
    *y = y1 - u * 2 - u * u / 4;
    return 1;
}

static void draw_meerkats(const world *w)
{
    for (int k = w->players - 1; k >= 0; k--) {         /* the nearest first */
        const meerkat *m = &w->m[k];
        int x = stage_x(w, (int)(m->x >> 8)) + lane_x(w, k), y = feet_y(w, k), hop = 0, bx, by;
        if (m->out) continue;
        if (m->state == MS_SEEN && catch_at(w, &bx, &by)) {     /* carried off (two at once: side by side) */
            hero(k, hero_picture(w, m, k), bx + (k & 1 ? 9 : 0) - (k > 1 ? 9 : 0), by + HANG, 2, 0);
            continue;
        }
        if (m->state == MS_DIG) {                       /* the molehill runs, the sand flies */
            spr(SPR_DIGGER + (m->t / 3 & 1), x - 8, y - 14, 2, -1, 0);
            for (int i = 0; i < 3; i++) {
                int u = (m->t + i * 4) % 12;
                spr(SPR_PUFF + u / 4, x + (m->dig_to < m->x ? 10 : -16) + i * 3 - 4, y - 8 - u, 2, -1, 0);
            }
            continue;
        }
        if (m->state == MS_HOP) hop = m->t < HOP_T ? (m->t * (HOP_T - m->t)) / 14 : 0;
        if (m->state == MS_SEEN && w->pt < CAUGHT_T) {  /* in mid-stride, the dust it raised behind it */
            if (m->was == MS_HOP) hop = 8;
            else for (int i = 0; i < 3; i++) spr(SPR_PUFF + i, x - 22 - i * 9, y - 7 - (i & 1) * 4, 2, -1, 0);
        } else if (m->state == MS_SEEN) {               /* it jumps with fright */
            int u = w->pt - CAUGHT_T;
            hop = u < 14 ? u * (14 - u) / 4 : 0;
            for (int i = 0; i < 2; i++) spr(SPR_SWEAT, x + (i ? 12 : -20) + (i ? u : -u) / 3, y - 34 - hop + u / 2, 2, -1, i ? 0 : RS_SPR_HFLIP);
        }
        if (m->ants > ANTS_T / 3 && (m->ants / 3 & 1)) x++;                     /* it itches */
        if (m->state == MS_SLIDE)
            for (int i = 0; i < 2; i++) spr(SPR_PUFF + (m->t / 4 + i) % 3, x + 8 - i * 14, y - 7 - i * 2, 2, -1, 0);
        if (m->state == MS_RUN && m->t % 12 < 9) spr(SPR_PUFF + m->t % 12 / 3, x - 20 - m->t % 12, y - 7, 2, -1, 0);
        if (m->state == MS_SLEEP && m->t > 40)
            for (int i = 0; i < 2; i++) {
                int u = (m->t + i * 32 + k * 13) % 64;
                spr(SPR_ZZ, x + 12 + u / 6, y - 18 - u / 3, 2, -1, 0);
            }
        hero(k, hero_picture(w, m, k), x, y - hop, 2, 0);
        spr(SPR_SHADOW, x - 12, y - 5, 2, -1, 0);
    }
}

/* what the dash is worth so far, over its meerkat; then what was made safe, rising */
static void draw_points(const world *w)
{
    int red = w->f.n >= DOUBLE_FIELD && world_waking(w);
    for (int p = 0; p < w->players; p++) {
        const meerkat *m = &w->m[p];
        int x = stage_x(w, (int)(m->x >> 8)) + lane_x(w, p), y = feet_y(w, p) - 50;
        if (m->pot && m->state != MS_DIG) points(m->pot, x + 4, y, 0, red && (w->t / 4 & 1));
        if (m->pop_t < 50) {
            int up = m->pop_t < 24 ? m->pop_t / 2 : 12;
            if (m->pop_t < 40 || (m->pop_t & 2)) points(m->pop, x + 4, y - up - (m->pot ? 14 : 0), 1, 0);
            if (m->pop_t < 24) {
                hu_sparkle(x - 18, y - up + 6, (m->pop_t / 5) & 1, 3);
                hu_sparkle(x + 24, y - up, (m->pop_t / 5 + 1) & 1, 3);
                if (m->pop2) hu_sparkle(x + 4, y - up - 12, (m->pop_t / 4) & 1, 3), hu_sparkle(x - 8, y + 14, (m->pop_t / 4 + 1) & 1, 3);
            }
        }
    }
}

/* what a bird shows over its head: a gold "?" (the hornbill: its knocks), a red "!". At 240 lines the daylight's bar (the
 * title: the logo) is there: beside its head, on the meerkat's side. */
static void draw_mark(const watcher *a, int x, int y, int t)
{
    if (!tall()) x -= 28, y += 14;
    if (a->state == WS_RED) spr(SPR_SURE, x - 8 + (t / 2 & 1), y - (a->t < 8 ? a->t : 8) - 8, 3, -1, 0);
    if (a->state != WS_HALF) return;
    if (a->kind != WK_HORNBILL) {
        spr(SPR_MAYBE, x - 8, y - (a->t < 8 ? a->t : 8) - 8 + hu_bob(t, 24, 1), 3, -1, 0);
        return;
    }
    for (int k = 0; k <= a->t * KNOCKS / a->len && k < KNOCKS; k++)
        spr(SPR_TICK, x - 14 + k * 10, y - 6 - (a->t - k * (a->len / KNOCKS) < 5 ? 3 : 0), 3, -1, 0);
}

/* the birds' pictures (tools/make_art.py bird()) */
enum { BP_SLEEP, BP_STIR = 2, BP_OPENING, BP_LOOK, BP_FLY = 6, BP_GLARE, BP_SCREECH };

#define NOD_T       10          /* frames until its eyes are shut again */
static int sleep_picture(int t) { return BP_SLEEP + (t / 40 & 1); }

/* half open, its eyes do not see yet; wide open, they do */
static int bird_picture(const watcher *a, int t)
{
    switch (a->state) {
    case WS_HALF: return a->kind == WK_HORNBILL ? BP_SLEEP : BP_STIR;           /* (it nods, still asleep) */
    case WS_RED: return BP_OPENING;
    case WS_LOOK:                                       /* a look to the left, one to the right */
        return a->t < EYES_T ? BP_OPENING : BP_LOOK + ((a->t - EYES_T) / 16 & 1);
    default: return a->nod && a->t < NOD_T ? BP_OPENING : sleep_picture(t);         /* (nobody moved: it nods off) */
    }
}

/* z, z over a bird that sleeps, its head at x, y */
static void draw_zz(int x, int y, int t)
{
    for (int i = 0; i < 2; i++) {
        int u = (t + i * 40) % 80;
        if (u < 28) spr(SPR_ZZ, x + 11 + u / 5, y - u / 4, 2, -1, 0);
        else if (u < 72) spr(SPR_BIGZ, x + 7 + u / 5 + (u / 12 & 1), y - 6 - u / 4, 2, -1, 0);
    }
}

static int group_x(const world *w)             /* the stage x of the middle of the field's birds */
{
    int x0 = pair(&w->f) ? 194 : 200, len = w->f.len, c = cam_px(w);
    if (w->phase == PH_TUNNEL) return x0 + (GROUP_DX - DRIFT) * -c / FIELD_GAP;
    return x0 - DRIFT * (c < 0 ? 0 : c > len ? len : c) / len;
}

/* from the bird's eyes (x, y) to who moved, dot by dot: that is what it has seen */
static void draw_sight(const world *w, int x, int y)
{
    for (int p = 0; p < w->players; p++) {
        const meerkat *m = &w->m[p];
        if (m->state != MS_SEEN) continue;
        int x1 = stage_x(w, (int)(m->x >> 8)) + lane_x(w, p) + 10, y1 = feet_y(w, p) - 28;
        for (int i = 1; i < 9 && i <= 2 + w->pt * 2; i++) spr(SPR_PUFF, x + (x1 - x) * i / 9 - 4, y + (y1 - y) * i / 9 - 4, 3, -1, 0);
    }
}

/* the melon is reached, or the sun is down: nobody was seen, so the birds sleep on, or nod off again. Never a wing: only a
 * bird that has seen somebody spreads them. */
#define REST_T      14          /* frames until one that was awake has its eyes shut */
static void draw_rest(const world *w, const field *f, int i, int x)
{
    const watcher *a = &w->w[i];
    int awake = f == &w->f && i == w->act && a->state != WS_AWAY && !(a->state == WS_HALF && a->kind == WK_HORNBILL), y = SEAT_Y;
    if (awake && w->pt >= REST_T && w->pt < REST_T + 12) y += (w->pt - REST_T) / 6 ? 1 : 2;     /* its head drops */
    if (!awake) draw_zz(x, y - 46, w->t + i * 30);
    else if (w->pt >= REST_T) draw_zz(x, y - 46, w->pt - REST_T + 24);
    bird(i, f->kind[i], awake && w->pt < REST_T ? BP_OPENING : sleep_picture(w->t + i * 50), x, y, 1);
}

static void draw_birds(const world *w)
{
    for (int i = 0; i < 2; i++) {
        int back = group_x(w) - GROUP_DX + bird_dx(&w->old, i) + hu_shake_x();
        if (w->phase == PH_TUNNEL && w->old.kind[i] >= 0 && back > rs_screen_left() - 24) {     /* the field we leave: asleep on its tree */
            draw_rest(w, &w->old, i, back);
            continue;
        }
        if (w->f.kind[i] < 0) continue;
        const watcher *a = &w->w[i];
        int x = group_x(w) + bird_dx(&w->f, i) + hu_shake_x(), y = SEAT_Y, act = i == w->act && w->phase == PH_PLAY;
        int pic = act ? bird_picture(a, w->t) : sleep_picture(w->t + i * 50);
        if (w->phase == PH_CLEAR || (w->phase == PH_OVER && w->end == END_NIGHT)) {
            draw_rest(w, &w->f, i, x);
            continue;
        }
        if (w->phase == PH_CAUGHT && i == w->act) {     /* the screech, its wings spread; then down it comes */
            int down = w->pt >= FRIGHT_T, stare = w->pt < CAUGHT_T;
            if (down) catch_at(w, &x, &y);
            if (stare) draw_sight(w, x, y - 38);
            bird(i, w->f.kind[i], stare ? BP_GLARE : down && (w->pt / 5 & 1) ? BP_FLY : BP_SCREECH, x, y, down ? 2 : 1);
            continue;
        }
        if (w->phase == PH_OVER && w->end == END_SEEN && i == w->act) continue;                 /* off with it */
        if (act && a->state == WS_HALF && a->kind == WK_HORNBILL && a->t % (a->len / KNOCKS) < 6) y += 3, x += 2;    /* knock */
        if (act && a->state == WS_RED && a->t < 8) y -= a->t * (8 - a->t) / 4;                                      /* awake! */
        int nods = act && a->nod && a->state == WS_AWAY;
        if (nods && a->t >= NOD_T && a->t < NOD_T + 12) y += (a->t - NOD_T) / 6 ? 1 : 2;                               /* its head drops */
        if (pic < BP_STIR && w->phase != PH_TUNNEL && !(act && a->state == WS_HALF)) draw_zz(x, y - 46, nods ? a->t - NOD_T + 24 : w->t + i * 30);
        if (act) draw_mark(a, x, y - (a->kind == WK_OWL ? 54 : 50), w->t);
        bird(i, w->f.kind[i], pic, x, y, 1);
    }
}

static void draw_sun(int x, int sun)
{
    int hi = tall() ? -20 : 56, y = HORIZON + 6 - (HORIZON + 6 - hi) * sun / SUN_FULL;
    spr(SPR_SUN, x - 16, y - 16 + scene_dy, 0, -1, 0);
}

/* the daylight left, under the score: gold, a small sun at its end on its way to the moon; it blinks red when little is left.
 * A melon's light flies up to it. */
#define GAUGE_N     14          /* cells of 8 px */
#define GLOW_T      50          /* the melon's light is there: the bar grows */
static void draw_gauge(const world *w, int sun)
{
    int y = rs_screen_top() + (tall() ? 34 : 28), x0 = RS_SCREEN_W / 2 - GAUGE_N * 4 + 4, px = sun * GAUGE_N * 8 / SUN_FULL;
    int red = sun < SUN_LOW && (w->t / 8 & 1), kx = x0 + px - 8;
    if (w->phase == PH_CLEAR && w->pt >= 24 && w->pt < GLOW_T + 12)
        for (int i = 0; i < 3; i++) {
            int u = w->pt - 24 - i * 6, mx = stage_x(w, w->f.len) + 8, my = FRONT_Y - 28;
            if (u >= 0 && u <= 26) spr(SPR_KNOB, mix(mx, kx, u * 256 / 26), mix(my, y, u * u * 256 / (26 * 26)), 3, -1, 0);
        }
    if (sun < SUN_LOW && (w->t / 8 & 1)) y++;
    if (w->phase == PH_OVER && w->end == END_NIGHT)     /* the sun has reached the moon: that is why it is over */
        for (int i = 0; i < 4; i++) hu_sparkle(x0 - 9 + (i & 1 ? 12 : -8), y + (i & 2 ? 9 : -5), (w->pt / 6 + i) & 1, 3);
    spr(SPR_KNOB, kx, y, 3, -1, 0);
    spr(SPR_MOON, x0 - 13, y, 3, -1, 0);
    for (int i = 0; i < GAUGE_N; i++) {
        int f = px - i * 8;
        spr(SPR_GAUGE + (red ? 9 : 0) + (f < 0 ? 0 : f > 8 ? 8 : f), x0 + i * 8, y + 4, 3, -1, 0);
    }
    spr(SPR_GAUGE_END, x0 + GAUGE_N * 8, y + 4, 3, -1, 0);
}

/* the score, where every game has it; 2-4 players: the kit's chips, each with its icon until it is out (a phone held
 * upright: under the daylight, two and two) */
static void draw_hud(const world *w)
{
    int n = w->players;
    if (n == 1) {
        hu_number_at(w->m[0].score, RS_SCREEN_W / 2, rs_screen_top() + (tall() ? 14 : 10), 0, 3);
        return;
    }
    for (int p = 0; p < n; p++) {
        int score = w->m[p].score, wd = score > 999 ? 48 : score > 99 ? 36 : score > 9 ? 24 : 12, x, y;
        if (tall()) {
            x = RS_SCREEN_W / 2 - 92 + (p & 1) * 106, y = rs_screen_top() + 54 + (p >> 1) * 20;
            hu_number_at(score, x + 18, y, -1, 3);
        } else {
            hu_chip c = hu_score_chip(n, p, 0);
            hu_number_at(score, c.x, c.y, c.align, 3);
            x = c.x + (c.align < 0 ? wd + 2 : c.align > 0 ? -wd - 18 : -wd / 2 - 19), y = c.y;
        }
        if (!w->m[p].out) spr(SPR_HERO_ICON, x, y, 3, hu_player_pal(p), 0);
    }
}

/* the first field, shown without a word: the finger (or A) down while the bird sleeps, up while it is awake, until two looks
 * have found nobody moving */
static void draw_hint(const world *w, int touch)
{
    const meerkat *m = &w->m[0];
    const watcher *a = &w->w[w->act];
    if (w->f.n || w->phase != PH_PLAY || w->looks - m->seen > (a->state == WS_LOOK ? 2 : 1)) return;
    int go = a->state == WS_AWAY, press = go && (m->state == MS_RUN || (w->t / 16 & 1));
    int x = stage_x(w, (int)(m->x >> 8)) + (touch && tall() ? 40 : 30), y = touch && tall() ? 252 : 208;
    if (touch) spr(SPR_HAND + press, x - 8, y + (go ? 0 : -8), 3, -1, 0);
    else if (go) hu_glyph(HU_BTN_A, x, y, press, 3);    /* (no button while it looks: a raised one says "press" too) */
}

static void slot_icon(int p, int cx, int cy, int t, void *user)
{
    (void)user;
    spr(SPR_HERO_ICON, cx - 8, cy - 8 + hu_bob(t + p * 16, 64, 1), 3, hu_player_pal(p), 0);
}

/* the title's little scene: a meerkat on its way past a bird; every five looks another bird */
#define SHOW_T 330
static int show_state(int t) { t %= SHOW_T; return t < 190 || t >= 296 ? WS_AWAY : t < 236 ? WS_RED : WS_LOOK; }
static void draw_show(int t)
{
    int round = t / SHOW_T, u = t % SHOW_T, st = show_state(t), kind = round / 4 % WATCHER_KINDS;
    int run = u < 216 ? u : 216, x = rs_screen_left() - 40 + ((round % 4) * 216 + run) * (rs_screen_width() + 80) / (4 * 216), y = 192 + scene_dy;
    int bx = tall() ? 226 : 216;
    watcher a = {kind, st, st == WS_RED ? u - 190 : st == WS_LOOK ? u - 236 : u, 60, 0};
    if (shown_perch != -2 - kind) {
        shown_perch = -2 - kind;
    }
    draw_mark(&a, bx, y - 56, t);
    if (st == WS_AWAY) draw_zz(bx + 2, y - 38, t);
    int pic = u < 216 ? HERO_RUN + (t / 4) % 4 : u < 225 ? HERO_SLIDE : st == WS_AWAY ? HERO_STAND : HERO_STILL;
    hero(0, pic, x, y, 2, 0);
    spr(SPR_SHADOW, x - 12, y - 5, 2, -1, 0);
    bird(0, kind, bird_picture(&a, t), bx, y - 4, 2);
    spr(SPR_SHADOW, bx - 12, y - 8, 2, -1, 0);
}

/* ---- the UI ---------------------------------------------------------------------------------------------------------- */
static void draw_title(int t, int best)
{
    static const char title[] = "MEERKAT FREEZE";
    if (!ht_narrow()) {
        if (shown_state != ST_TITLE) hu_logo(title, title_ramps, 2, 2, 0);
        hu_title_draw(t, best);
        hu_title_sprites(t, slot_icon, NULL);
        return;
    }
    ht_title tc = {HTR(PLAY), MAX_PLAYERS, HT_ROW_SLOTS, 0, NULL, 1};
    ht_title_out o;
    if (shown_state != ST_TITLE) ht_logo(title, title_ramps, 2, HT_ROW_LOGO, 0);
    ht_title_draw(&tc, t, best, &o);
    ht_title_sprites(&tc, &o, t, slot_icon, NULL);
}

static void draw_over(const world *w, int t, int best, int new_best, int slide)
{
    static const int medals[4] = MEDAL_SCORES;
    int first = shown_state != ST_OVER || t == RETRY_LOCK, one = w->players == 1, score[MAX_PLAYERS];
    const char *back = HTR(BACK_TITLE);
    hu_standing rs;
    for (int p = 0; p < w->players; p++) score[p] = w->m[p].score;
    hu_rank(&rs, w->players, score, score);
    int medal = hu_medal_of(score[0], medals);
    if (ht_narrow()) {
        if (first && one) { ht_banner(4, HTR(GAME_OVER)); ht_gameover_panel(new_best, NULL, back); }
        if (first && !one) ht_results_panel(&rs, NULL);
        if (one) ht_gameover_sprites(score[0], best, medal, t, slide);
        else ht_results_sprites(&rs, t, slide);
        ht_retry_line_at(one ? ht_gameover_retry_row(NULL) : ht_results_retry_row(&rs), t, RETRY_LOCK, back);
    } else {
        if (first && one) { hu_banner(4, HTR(GAME_OVER)); hu_gameover_panel(1, new_best, score[0], 0); }
        if (first && !one) hu_results_panel(&rs, NULL);
        if (one) { hu_gameover_sprites(1, score[0], 0, best, medal, t, slide); hu_retry_line(t, RETRY_LOCK, back); }
        else { hu_results_sprites(&rs, t, slide); hu_retry_line_at(hu_results_retry_row(&rs), t, RETRY_LOCK, back); }
    }
    for (int i = 0; i < rs.n && !one; i++) {
        int cx, cy;
        if (ht_narrow()) ht_results_icon_pos(&rs, i, &cx, &cy);
        else hu_results_icon_pos(&rs, i, &cx, &cy);
        spr(SPR_HERO_ICON, cx - 8, cy - 8 + slide, 3, hu_player_pal(rs.order[i]), 0);
    }
}

void draw_frame(const world *w, int state, int st_t, int best, int new_best, int paused, int touch)
{
    int play = state == ST_PLAY || state == ST_DEAD, title = state == ST_TITLE;
    int slide = state == ST_OVER ? hu_slide_in(st_t, 20, 200) : 0, pin = title ? HT_PIN_TITLE : HT_PIN_PANEL;
    int look = !title && world_alarm(w), sun = title ? SUN_FULL * 5 / 16 : w->sun;
    if (!paused) {
        glare += look ? (256 - glare) / 3 : -((glare + 5) / 6);
        night = title ? (tall() ? 84 : 0) : w->phase != PH_OVER || w->end != END_NIGHT ? 0 : night < 256 ? night + 4 : 256;       /* (darker: the text) */
        int d = !title && w->phase == PH_CLEAR && w->pt < GLOW_T ? 0 : sun * 16 - sun_q4;       /* (the melon's light is on its way) */
        sun_q4 += title || (state == ST_PLAY && w->t < 2) ? d : d / 12 + (d > 0) - (d < 0);
    }
    scene_dy = title ? (tall() ? 48 : -64) : 0;
    int s = sun_q4 / 16;
    light(s * 256 / SUN_FULL);
    int at = title ? st_t / 4 : (int)(w->base + cam_px(w));
    hill_x = at / 8 - hu_shake_x();
    path_x = title ? 40 : at - hu_shake_x();
    if (!title) {
        if (shown_perch != w->f.n) perch_paint(&w->f);
        rs_bg_scroll(RS_BG2, (w->f.n * GROUP_DX & 1023) - group_x(w) - hu_shake_x(), -PERCH_Y0 - hu_shake_y());
    } else rs_bg_scroll(RS_BG2, 0, 0);
    rs_bg_window(RS_BG2, title ? RS_WIN1 : 0);          /* no tree on the title: window 1 is the whole screen */
    rs_window(0, rs_screen_left(), rs_screen_right());
    ht_pin(play ? HT_PIN_OFF : pin);                    /* a phone: the title and the panels where every game has them */
    rs_bg_scroll(RS_BG1, 0, -slide);
    rs_bg_enable(RS_BG1, 1);                            /* (raster) */

    if ((play ? ST_PLAY : state) != shown_state || best != shown_best) {
        hu_clear();
        shown_state = -1;
        if (play && w->players >= 3 && !tall()) hu_score_tags(w->players, 0);           /* P1 .. P4 by the corner chips */
    }
    rs_oam_clear();
    if (title) draw_title(st_t, best);
    if (state == ST_OVER) draw_over(w, st_t, best, new_best, slide);
    shown_state = play ? ST_PLAY : state;
    shown_best = best;
    ht_pause(paused, 13);
    if (title) {
        draw_show(st_t + SHOW_T);                       /* (a round in: the meerkat is on the screen from the start) */
        draw_sun(tall() ? 64 : 60, tall() ? s - SUN_FULL / 14 : s);      /* (a phone: beside the credits, clear of the lines above) */
        return;
    }
    if (play) {
        draw_gauge(w, s);
        draw_hud(w);
        draw_hint(w, touch);
        draw_points(w);
    }
    int x0 = stage_x(w, 0), xo = x0 - w->old.len - FIELD_GAP;
    draw_grass(&w->f, x0, 1);
    if (w->phase == PH_TUNNEL) draw_grass(&w->old, xo, 1);
    draw_meerkats(w);
    draw_birds(w);
    draw_things(w, &w->f, x0, w->phase == PH_CLEAR && w->pt > 26);
    draw_grass(&w->f, x0, 0);
    if (w->phase == PH_TUNNEL) {
        draw_things(w, &w->old, xo, 1);
        draw_grass(&w->old, xo, 0);
    }
    draw_sun(SUN_X, s);
}

/* ---- save states (main.c) ---- */
/* a state saved on a screen of another size brings that size's maps and tiles: this screen's again, the UI redrawn */
void draw_state_loaded(void)
{
    int shape = ht_shape_reset();
    if (!shape && rs_bg_map_w(RS_BG3) == map_w()) return;
    maps_setup();
    shown_state = -1;
}

#define S(v) rs_state_var("draw." #v, &(v), sizeof(v))
void draw_state(void)
{
    S(shown_state); S(shown_best); S(shown_perch); S(shown_hero); S(shown_bird); S(sun_q4); S(glare); S(night);
    S(scene_dy); S(hill_x); S(path_x); S(sky_top); S(sky_hor);
    RS_STATE_RASTER(raster);
}
#undef S
