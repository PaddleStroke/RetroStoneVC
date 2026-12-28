/*
 * Hermit Swap: video. A beach seen from the side (DESIGN.md "Screen and layers"):
 *   BG1 the UI (the house kit; off in a run), BG2 the sand (its columns are written as the crab walks), BG3 the water in the
 *   pools, half see-through (only on its lines, only when a pool is on the screen), BG4 far away: clouds, islands, the far
 *   beach, each at its own pace (the raster); the backdrop is the sky and the sea;
 *   sprites: the crab (OBJ 0), the shells (2), the props (7), what stands on the beach and the tide (6), the kit's (3).
 * The day goes by with the beach: morning, noon, evening, night, eased from one to the next.
 * The crab keeps its place on the screen; a wider screen shows more beach ahead. A phone held upright: a zoomed screen of
 * 520 lines, more sky and more sand, the score at the screen's top.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/hermitswap/LICENSE.
 */
#include "game.h"
#include "assets.h"
#include "house_ui.h"
#define HT_PIN_SLIDES 1          /* the panel slides in once and whole on an upright phone */
#include "house_tall.h"
#include <stdlib.h>
#include <string.h>

/* the title logo: one 3-shade ramp per word (light, mid, dark) */
static const rs_color title_ramps[2][3] = {
    {RS_RGB8(255, 206, 140), RS_RGB8(248, 124, 72), RS_RGB8(196, 58, 62)},
    {RS_RGB8(255, 246, 170), RS_RGB8(250, 204, 66), RS_RGB8(208, 130, 40)}};

/* an hour's light: the sky above and at the horizon, the sea there and at the beach (RGB), the sand's and the far beach's
 * tint (256: as drawn) */
#define HOURS 4
#define TONES 15
#define HOUR_LEN 2600           /* px of beach */
static const int16_t LIGHT[HOURS][TONES] = {
    {74, 158, 224, 190, 234, 240, 70, 178, 206, 134, 216, 218, 256, 256, 256},          /* the morning */
    {44, 122, 212, 150, 214, 246, 40, 144, 200, 96, 202, 216, 262, 256, 244},           /* noon */
    {104, 74, 142, 252, 168, 112, 176, 104, 128, 240, 164, 130, 262, 216, 196},         /* the evening */
    {14, 18, 58, 52, 74, 128, 26, 50, 104, 56, 100, 148, 168, 176, 224}};               /* the night */

#define ABOVE       168         /* a phone held upright: the lines above the 240 of the stage */
#define TITLE_LIFT  38          /* 4:3: how much higher the title's beach lies, clear of its lines */
#define WET_LINE    (WATER_Y - 2)

static int shown_state = -1, shown_best = -1;
static int32_t tone[TONES];     /* the light now (Q4), eased to the hour's; tone[0] 0: not set yet */
static int anim;                /* frames: the water's and the sky's own time */
static int cam;                 /* the beach's px at stage x 0 */
static int lift;                /* px the beach is drawn higher (the title) */
static int pool;                /* there is water on the screen */
static int col0, col1;          /* the columns of the beach in the maps: [col0, col1); col1 0: none */
static int sign_x0, sign_t;     /* the section the first board shows (where it starts), frames since */

static int tall(void) { return rs_screen_height() > RS_SCREEN_H; }
static int imin(int a, int b) { return a < b ? a : b; }
static int imax(int a, int b) { return a > b ? a : b; }

static void tint(int first, const uint16_t *pal, const int32_t *t)
{
    for (int i = 1; i < 16; i++) {
        int v[3] = {pal[i] & 31, (pal[i] >> 5) & 31, (pal[i] >> 10) & 31};
        for (int k = 0; k < 3; k++) v[k] = imin(v[k] * (int)(t[k] / 16) / 256, 31);
        rs_pal_set(first + i, RS_RGB(v[0], v[1], v[2]));
    }
}

static void light(int hour, int snap)
{
    int moved = snap;
    for (int i = 0; i < TONES; i++) {
        int to = LIGHT[hour][i] * 16, d = to - (int)tone[i];
        if (!d) continue;
        moved = 1;
        tone[i] = snap ? to : tone[i] + (d > 100 || d < -100 ? d / 100 : d > 0 ? 1 : -1);
    }
    if (!moved) return;
    tint(PAL_SAND * 16, gm_sand_pal, tone + 12);
    tint(PAL_FAR * 16, gm_far_pal, tone + 12);
}

static void raster(int line, void *user)
{
    int y = line + lift, top = rs_screen_top(), a, b, k, c[3];       /* y: the beach's own line */
    (void)user;
    if (y < SEA_Y) a = 0, b = 3, k = (line - top) * 256 / (SEA_Y - lift - top);
    else a = 6, b = 9, k = imin((y - SEA_Y) * 256 / 72, 256);
    for (int i = 0; i < 3; i++) c[i] = (int)((tone[a + i] * (256 - k) + tone[b + i] * k) >> 12) + ((line & 4) ? (i == 1 ? 2 : 4) : 0);
    rs_pal_set(0, RS_RGB8(c[0], c[1], c[2]));
    /* far away: the clouds drift, the islands hardly move, the far beach half as fast as this one */
    int sx = y < 94 ? cam / 24 + anim / 12 : y < SHORE_Y - 34 ? cam / 12 : cam / 4;
    if (y < 0) {                                        /* a tall screen: the clouds again, shifted, one band over the other */
        int n = (89 - y) / 90;
        rs_bg_scroll(RS_BG4, sx + n * 150 + 60, lift + n * 90);
    } else rs_bg_scroll(RS_BG4, sx, lift);
    if (tall() && shown_state == ST_OVER) rs_bg_enable(RS_BG1, ht_pin_line(HT_PIN_PANEL, line));  /* (the panel slides in: once, not twice) */
    rs_bg_enable(RS_BG2, y >= BASE_Y - 66);
    if (y >= 364) rs_bg_scroll(RS_BG2, cam, lift - 96);     /* deeper than the map (the title on a phone) */
    rs_bg_enable(RS_BG3, pool && y >= WET_LINE - 3 && y < BASE_Y - POOL_H + 4);
}

/* ---- the beach's columns ------------------------------------------------------------------------------------------------ */
static int map_cols(void) { return rs_screen_width() > 512 ? 128 : 64; }

/* deep: the row where the darker sand starts (the title's lines stand on it) */
static void put_col(const world *w, int c, int deep)
{
    int m = map_cols() - 1, x = c & m, a = w->h[c & (COLS - 1)], b = w->h[(c + 1) & (COLS - 1)];
    int top = BASE_Y - imax(a, b), row = top >> 3, s = (b - a) / 2 + 3, k = s * 4 + ((top & 7) >> 1);
    unsigned rnd = (unsigned)c * 2654435761u >> 7;
    for (int y = 14; y < 46; y++) {                     /* 32 rows: the lines 112 to 367 (a shake shows a little more) */
        uint16_t e = 0;
        int d = y - row;
        if (d >= 0 && d < 3) e = gm_sand_map[d * 32 + k];
        if (d >= 3 || (d > 0 && y >= deep)) {
            unsigned r = (rnd ^ (unsigned)y * 40503u) * 2654435761u >> 20;
            int f = r % 5 == 0 ? 1 + (int)(r >> 4) % 5 : r % 83 == 1 ? 6 : r % 97 == 2 ? 7 : 0;
            if (y == deep) f = 8 + (c & 3);
            if (y > deep) f = r % 3 == 0 ? 13 : r % 29 == 1 ? 14 : r % 13 == 2 ? 15 : 12;
            e = gm_sand_map[96 + f];
        }
        rs_bg_put(RS_BG2, x, y & 31, e);
        e = 0;
        if (w->water[c & (COLS - 1)] && y >= WATER_Y / 8 && y < 30) e = gm_water_map[(y == WATER_Y / 8 ? 0 : 8) + (c & 3)] | RS_MAP_PRIO;
        rs_bg_put(RS_BG3, x, y & 31, e);
    }
}

static void draw_beach(const world *w, int deep)
{
    int a = (cam + rs_screen_left()) / 8 - 1, b = (cam + rs_screen_right()) / 8 + 2;
    if (!col1 || a < col0 || a > col1 || b - a > map_cols()) col0 = col1 = a;
    while (col1 < b) put_col(w, col1++, deep);
    if (col1 - map_cols() > col0) col0 = col1 - map_cols();
    pool = 0;
    for (int c = a; c < b && !pool; c++) pool = w->water[c & (COLS - 1)];
    if (pool && anim % 12 == 0)                         /* the ripples: two frames of the surface's four tiles */
        for (int c = a; c < b; c++)
            if (w->water[c & (COLS - 1)])
                rs_bg_put(RS_BG3, c & (map_cols() - 1), (WATER_Y / 8) & 31, gm_water_map[(anim / 12 % 2 ? 4 : 0) + (c & 3)] | RS_MAP_PRIO);
    int sx = cam - hu_shake_x(), sy = lift - hu_shake_y();
    rs_bg_scroll(RS_BG2, sx, sy);
    rs_bg_scroll(RS_BG3, sx, sy);
}

static void maps_setup(void)
{
    rs_bg_setup(RS_BG1, map_cols(), 64, VR_BG1);        /* (64 rows: the panels slide in) */
    rs_bg_setup(RS_BG2, map_cols(), 32, VR_BG2);
    rs_bg_setup(RS_BG3, map_cols(), 32, VR_BG3);
    rs_bg_setup(RS_BG4, map_cols(), 32, VR_BG4);
    for (int y = 0; y < 32; y++)
        for (int x = 0; x < map_cols(); x++) rs_bg_put(RS_BG4, x, y, gm_far_map[y * 64 + (x & 63)]);
    rs_bg_enable(RS_BG1, 1);
    rs_bg_enable(RS_BG4, 1);
    rs_math(RS_MATH_ADD | RS_MATH_HALF, RS_MATH_BG3, 0);
    col0 = col1 = 0;
}

void draw_init(void)
{
    if (tall()) {
        int extra = rs_screen_height() - RS_SCREEN_H;   /* a shorter phone: fewer lines, in the same proportion */
        rs_screen_origin_v(extra * ABOVE / (ZOOM_H - RS_SCREEN_H) & ~7);
    }
    hu_config hc = hu_defaults();       /* BG1 at VRAM 0, the kit at 0 on palette 0, the logo at 320 on palette 5 */
    hc.obj_tile = KIT_OBJ_TILE;         /* the kit sprites after the game's */
    hc.obj_vram = VR_OBJ;
    hc.obj_pal = 3;
    hu_init(&hc);
    rs_tiles_load(VR_BG2, gm_bg2_tiles, gm_bg2_tile_count);
    rs_tiles_load(VR_BG3, gm_bg3_tiles, gm_bg3_tile_count);
    rs_tiles_load(VR_BG4, gm_bg4_tiles, gm_bg4_tile_count);
    rs_pal_load(PAL_WATER * 16, gm_water_pal, 16);
    maps_setup();
    rs_obj_base(VR_OBJ);
    rs_tiles_load(VR_OBJ, gm_obj_tiles, gm_obj_tile_count);
    rs_pal_load(RS_PAL_OBJ(0), gm_obj_pals, 48);        /* (the kit loaded OBJ 3) */
    rs_pal_load(RS_PAL_OBJ(4), gm_obj_pals + 64, 64);
    light(0, 1);
    rs_raster(raster, NULL);
}

/* ---- sprites -------------------------------------------------------------------------------------------------------- */
/* at a place of the stage */
static void spr(int id, int x, int y, int prio, int flags)
{
    const gm_sprite_def *d = &gm_spr[id];
    if (x <= rs_screen_left() - (int)d->w || x >= rs_screen_right() || y <= rs_screen_top() - (int)d->h || y >= rs_screen_bottom()) return;
    rs_spr(x, y, d->tile, d->w, d->h, d->pal, prio, flags);
}
/* at a place of the beach */
static void at(int id, int x, int y, int prio, int flags) { spr(id, x - cam + hu_shake_x(), y - lift + hu_shake_y(), prio, flags); }

/* +N, gold */
static void points(int n, int cx, int y)
{
    at(SPR_NUM, cx - 7, y, 3, 0);
    at(SPR_NUM + 1 + n % 10, cx, y, 3, 0);
}

/* the crab with its feet at x, y (the beach) */
static void draw_crab(const crab *c, int x, int y, int dead, int t)
{
    int s = c->worn, wet = c->wet, prio = wet ? 0 : 2, step = c->roll / 256;
    if (c->safe && !dead && (c->safe / 4) & 1) return;                  /* hurt: it blinks */
    int id = SPR_CRAB_WALK + (step / 5) % 4, bob = 0, slam = c->dong_t < 14;
    if (dead) id = SPR_CRAB_HURT;
    else if (c->climb) id = SPR_CRAB_WALK + (t / 4) % 4;
    else if (c->air && !wet) id = SPR_CRAB_JUMP;
    else if (c->land_t < 7) id = SPR_CRAB_SQUAT;
    if (c->swap_t < 8) bob = -(8 - c->swap_t) / 2;                      /* a swap: a little hop out of the shell */
    y += bob;

    /* the shell in its claw, held up; for a moment both change places */
    int head = s == SH_WHEEL ? 34 : s == SH_BELL ? 25 : 22, hx = x + (s == SH_WHEEL ? 0 : 7), k = imin(c->swap_t, 8);
    if (c->claw && dead && !c->wet && c->hit_y) {       /* the end: what it only held falls into the sand, upside down */
        int d = c->hit_t, up = head + 9 - d * d / 9;
        at(SPR_SMALL + c->claw - 1, hx - 8 - imin(d, 24), y - 15 - imax(up, 0), 2, d > 8 && c->claw != SH_WHEEL ? RS_SPR_VFLIP : 0);
    } else if (c->claw) {
        int sy = y - head - 24 + hu_bob(t, 40, 1), sx = hx - 8;
        if (k < 8) sx += (x - 8 - sx) * (8 - k) / 8, sy += (y - 18 - sy) * (8 - k) / 8;
        at(SPR_SMALL + c->claw - 1, sx, sy, prio, 0);
        at(SPR_CLAW_UP, hx - 8, y - head - 11 + hu_bob(t, 40, 1), prio, 0);
    }
    if (s == SH_WHEEL && !dead) {
        at(SPR_FACE + (t % 170 > 162), x - 8, y - 24, prio, 0);
        at(SPR_WHEEL + (step * 4 * 8 / 92) % 4, x - 16, y - 31, prio, 0);
        return;
    }
    if (!c->claw) at(SPR_CLAW_DOWN + ((t / 9) % 7 == 0), x + 5, y - 15, prio, 0);
    if (s == SH_CORK) at(SPR_CORK, x - 18, y - 24 - (id == SPR_CRAB_JUMP ? 2 : 0) + (c->glide ? (t / 4) & 1 : 0), prio, 0);
    if (s == SH_BELL) at(SPR_BELL + (slam && (t / 2) & 1), x - 17, y - 25 + (slam ? 1 : 0), prio, 0);
    at(id, x - 16, y - 22, prio, 0);
    if (!s) at(SPR_TAIL + (step / 9) % 2, x - 17, y - 17 - (id == SPR_CRAB_JUMP ? 3 : 0), prio, 0);
}

static void draw_things(const world *w)
{
    for (int i = 0; i < PEARLS; i++) {
        const pearl *p = &w->pe[i];
        if (p->x < 0) continue;
        if (!p->got) {
            int fit = pearl_worth(w, p->x) == PEARL_FIT && !w->over_t;         /* the right shell for this place: they glitter */
            at(SPR_PEARL + ((anim / (fit ? 5 : 10) + i) % (fit ? 3 : 6) == 0), p->x - 4, p->y - 4 - (fit && (anim / 6 + i) % 4 == 0), 1, 0);
            if (fit && (anim / 8 + i) % 3 == 0) hu_sparkle(p->x + 1 - cam, p->y - 9 - lift, (anim / 4) & 1, 3);
        }
        else if (p->got < 12) hu_sparkle(p->x - 4 - cam, p->y - 6 - p->got / 2 - lift, (p->got / 4) & 1, 3);
    }
    for (int i = 0; i < THINGS; i++) {
        const thing *t = &w->th[i];
        int x = thing_x(t), d = t->dead;
        if (!t->kind || x - cam > rs_screen_right() + 20 || x + t->w - cam < rs_screen_left() - 40) continue;
        if (d > 30) continue;
        if (d && t->kind != TH_SHELL) {                 /* it flies to pieces */
            int n = t->kind == TH_WALL ? 8 : 4, h = t->h;
            for (int k = 0; k < n; k++) {
                int vx = (k * 37 % 11) - 3, vy = 3 + k * 5 % 4;
                at(t->kind == TH_WALL ? SPR_GRAIN + (k & 1) : t->kind == TH_GULL ? SPR_GRAIN + 1 : SPR_GRAIN, x + (t->kind == TH_WALL ? 12 : 0) - 4 + vx * d / 2,
                   t->y - h / 2 - k * h / n - vy * d / 2 + d * d / 8, 2, 0);
            }
            if (d > 3 || t->kind != TH_WALL) continue;
        }
        switch (t->kind) {
        case TH_SHELL:
            if (d) break;
            at(SPR_SMALL + t->v - 1, x - 8, t->y - 15 + hu_bob(anim + i * 9, 50, 1), 1, 0);
            if ((anim / 8 + i) % 5 == 0) hu_sparkle(x + 4 - cam, t->y - 18 - lift, (anim / 4) & 1, 3);
            break;
        case TH_URCHIN: at(SPR_URCHIN + ((anim / 16 + i) & 1), x - 8, t->y - 14, 1, 0); break;
        case TH_JELLY: at(SPR_JELLY + ((anim / 20 + i) & 1), x - 8, t->y - 12 + hu_bob(anim + i * 11, 64, 2), 0, 0); break;
        case TH_GULL: at(SPR_GULL + (int[4]){0, 1, 2, 1}[(anim / 6) & 3], x - 12, t->y - 8, 1, 0); break;
        case TH_WALL:
            for (int y = 16; y < t->h; y += 16) at(SPR_WALL_MID, x - 4, t->y - t->h + y, 1, 0);
            at(SPR_WALL_TOP, x - 4, t->y - t->h, 1, 0);
            break;
        case TH_PLANK:                                  /* (in front of a bare crab: it is under it) */
            for (int k = 0; k < t->w; k += 16)
                at(k == 0 ? SPR_WALK_L : k + 16 >= t->w ? SPR_WALK_R : SPR_WALK_M, k + 16 >= t->w ? x + t->w - 16 : x + k, t->y - 32, 2, 0);
            break;
        default: break;
        }
    }
}

/* the tide: a wave as tall as a house, and the sea behind it */
static void draw_tide(const world *w)
{
    int x = (int)(w->tide >> 8), y = BASE_Y + 8, left = cam + rs_screen_left();
    if (x + 32 < left) return;
    int heave = hu_bob(anim, 44, 3) + 3, f = (anim / 10) & 1;
    at(SPR_TIDE_TOP, x - 28, y - 96 + heave, 2, 0);
    at(SPR_TIDE_LOW + f, x - 28, y - 32, 2, 0);
    for (int k = 1; k < 9 && x - 28 - k * 32 + 32 > left; k++)
        for (int r = 0; r < 3; r++)
            at(SPR_TIDE_SEA + (r > 0), x - 28 - k * 32, r ? y - 96 + r * 32 : y - 82 + heave * (3 - k) / 4, 2, 0);
    for (int k = 0; k < 3; k++) {                       /* spray over its lip */
        int q = (anim * 2 + k * 17) % 34;
        at(SPR_GRAIN + 1, x + 2 + q / 2 + k * 3, y - 84 - k * 6 + q * q / 40, 2, 0);
    }
}

/* where the best run ended: a flag, and a sparkle when the crab goes by */
static void draw_flag(const world *w, int flag)
{
    int sx = flag - cam;
    if (flag <= 200 || sx < rs_screen_left() - 16 || sx > rs_screen_right() + 16) return;        /* (off the screen: maybe no beach yet) */
    at(SPR_FLAG + ((anim / 14) & 1), flag - 4, imin(sand_y(w, flag), WATER_Y + 4) - 23, 1, 0);
}

static void draw_effects(const world *w, int x, int y)
{
    const crab *c = &w->c;
    if (c->dong_t < 16) {                               /* the stroke goes out */
        int r = 12 + c->dong_t * 3, f = c->dong_t > 9;
        at(SPR_RING + f, x + r - 8, y - 30, 2, 0);
        at(SPR_RING + f, x - r - 8, y - 30, 2, RS_SPR_HFLIP);
    }
    if (c->hit_y && c->hit_t < 60 && (c->hit_t < 8 || (c->hit_t / 6) & 1)) at(SPR_OUCH + ((c->hit_t / 5) & 1), c->hit_x - 8, c->hit_y - 8, 3, 0);     /* what did it */
    if (c->lost && c->hit_t < 40)                       /* its shell in pieces */
        for (int k = 0; k < 6; k++) {
            int t = c->hit_t, vx = k * 3 - 8;
            at(SPR_SHARD + c->lost - 1, x - 10 + vx * t / 5, y - 18 - (4 + k % 3) * t / 2 + t * t / 7, 2, k & 1 ? RS_SPR_HFLIP : 0);
        }
    if (!w->over_t && !c->air && !c->wet && c->vx > 440) {                  /* sand behind quick feet, and a fast wheel */
        int n = c->vx > SMASH_V ? 4 : 1;
        for (int k = 0; k < n; k++) {
            int q = (anim * 2 + k * 5) % 16;
            at(SPR_GRAIN + (q > 8), x - 14 - q - k * 2, y - 6 - q / 2 - k * 2, 2, 0);
        }
    }
    if (c->wet && c->worn == SH_CORK) at(SPR_SPLASH + (anim / 6) % 2, x - 26, WATER_Y - 13, 0, 0);
    if (c->wet && (c->worn == SH_BELL || c->worn == SH_WHEEL)) {            /* bubbles */
        int q = (anim + 7) % 40;
        at(SPR_BUBBLE, x + 4 + (q / 6 & 1), y - 24 - q / 2, 0, 0);
    }
    if (!w->over_t && tide_gap(w) < 90 && (anim / 5) % 3) at(SPR_SWEAT, x - 16, y - 34 - (anim / 5) % 3, 3, 0);
    for (int i = 0; i < POPS; i++)
        if (w->pops[i].t < 40) points(w->pops[i].n, w->pops[i].x, w->pops[i].y - hu_ease_out(w->pops[i].t, 24, 14));
}

/* ---- the HUD --------------------------------------------------------------------------------------------------------------------- */
static void draw_hud(const world *w, int touch)
{
    int mid = tall() ? RS_SCREEN_W / 2 : hu_ui_x() + RS_SCREEN_W / 2, y = rs_screen_top() + (tall() ? 14 : 10);
    hu_number_at(w->score, mid - hu_ui_x(), y, 0, 3);
    /* two boards under it (the corners are the app's): what comes, and what comes after it: the shell for the second lies
     * before the first */
    int bx = mid - 25, by = y + 20;
    const section *s = world_section(w, 0);
    int slide = 26 - hu_ease_out(sign_t, 16, 26);
    for (int k = 0; k < 2; k++) {
        const section *q = world_section(w, k);
        if (!q || !s) continue;
        int x = bx + k * 26 + slide;
        spr(SPR_ICON + q->kind - 1, x + 4, by + 4, 3, 0);
        spr(SPR_SIGN, x, by, 3, 0);
    }
    /* the tide, when it is near and still out of sight */
    int seen = CRAB_X - (tall() ? rs_screen_visible_x0() - rs_screen_origin_x() : rs_screen_left()), gap = tide_gap(w);
    if (gap > seen + 24 && gap < 300 && !w->over_t) {
        int in = imin((300 - gap) / 4, 14) - 14;
        spr(SPR_WAVE, CRAB_X - seen + 5 + in + ((anim / (gap < 200 ? 5 : 12)) & 1), BASE_Y - 44, 3, 0);
    }
    /* a phone held upright: the two thumbs' places, the shell a swap would bring */
    if (touch && tall()) {
        int l = rs_screen_visible_x0() - rs_screen_origin_x(), r = rs_screen_visible_x1() - rs_screen_origin_x(), b = rs_screen_bottom() - 64;
        int down = w->c.swap_t < 6 ? 2 : 0;
        spr(SPR_SWAP, l + (r - l) / 4 - 8, b + down, 2, 0);
        if (w->c.claw || w->c.worn) {
            if (w->c.claw) spr(SPR_SMALL + w->c.claw - 1, l + (r - l) / 4 - 8, b - 18 + down, 2, 0);
        }
        spr(SPR_UP, l + (r - l) * 3 / 4 - 8, b + (w->c.held ? 2 : 0), 2, 0);
    }
}

/* The first beach's lessons, without a word: the jump at the first wall, then a swap for each shell. A hand on the side of
 * the screen to press (a pad: its button), the arrows over the crab. */
static void draw_hint(const world *w, int touch)
{
    const crab *c = &w->c;
    const section *s = world_section(w, 0);
    int x = (int)(c->x >> 8), f = (anim / 14) & 1, what = 0;
    if (!s || w->nse < 1 || x > 8000 || w->over_t) return;
    int d = s->x0 - x;
    if (s->x0 < 400 && !c->jumped && d < 100 && x < s->x0 + 10) what = 1;
    if (s->x0 > 400 && c->claw && c->worn != c->claw && d < 170 && s->x1 - x > 40) {
        int want = s->kind == SE_POOL ? SH_CORK : s->kind == SE_DUNES ? SH_WHEEL : s->kind == SE_WALLS ? SH_BELL : 0;
        if (c->claw == want) what = 2;
    }
    if (!what && !c->worn && c->claw && !c->safe && s->kind != SE_PLANKS)       /* a shell is no shield in the claw: on with it */
        for (int i = 0; i < THINGS && !what; i++) {
            const thing *t = &w->th[i];
            int far = thing_x(t) - x;
            if ((t->kind == TH_URCHIN || t->kind == TH_GULL) && !t->dead && far > 0 && far < 210) what = 3;
        }
    if (!what) return;
    int l = tall() ? rs_screen_visible_x0() - rs_screen_origin_x() : rs_screen_left(), r = tall() ? rs_screen_visible_x1() - rs_screen_origin_x() : rs_screen_right();
    int hx = what == 1 ? l + (r - l) * 3 / 4 : l + (r - l) / 4, hy = tall() ? rs_screen_bottom() - 44 : 206;
    if (x > 3400 && what != 3) ;                                     /* the lesson is over: the arrows alone, for some time yet */
    else if (touch) spr(SPR_HAND + f, hx - 8, hy + (tall() ? 0 : 6), 3, 0);
    else hu_glyph(what == 1 ? HU_BTN_A : HU_BTN_B, hx - 8, hy, f, 3);
    if ((x <= 3400 || what == 3) && (!touch || !tall())) spr(what == 1 ? SPR_UP : SPR_SWAP, hx + (touch ? -8 : 10), hy - (touch ? 14 : 0), 3, 0);
    at(what == 1 ? SPR_UP : SPR_SWAP, x - 8 + (what == 1 ? 0 : -14), (int)(c->y >> 8) - (what == 1 && !c->claw ? 44 : 60) - f * 2, 3, 0);
}

/* ---- the UI ---------------------------------------------------------------------------------------------------------------------- */
/* the title: the crab strolls along and changes its shell every now and then */
static void title_crab(int t)
{
    static const uint8_t worn[4] = {SH_BELL, SH_WHEEL, SH_CORK, SH_NONE};
    crab c;
    memset(&c, 0, sizeof c);
    int k = t / 130 % 4;
    c.worn = worn[k], c.claw = worn[(k + 1) & 3];
    c.swap_t = t < 130 ? 100 : t % 130;
    c.hit_t = c.land_t = c.dong_t = 1000;
    c.roll = t * 420;
    draw_crab(&c, cam + (tall() ? RS_SCREEN_W / 2 : hu_ui_x() + RS_SCREEN_W / 2), BASE_Y, 0, t);
}

/* returns the line its beach's ground goes on, over the prompt */
static int draw_title(int t, int best)
{
    static const char title[] = "HERMIT SWAP";
    if (!ht_narrow()) {
        if (shown_state != ST_TITLE) hu_logo(title, title_ramps, 2, 1, 0);
        hu_title_draw(t, best);
        hu_title_sprites(t, NULL, NULL);
        return BASE_Y - TITLE_LIFT;
    }
    ht_title tc = {HTR(PLAY), 1, HT_ROW_SLOTS, 0, NULL, 1};
    ht_title_out o;
    if (shown_state != ST_TITLE) ht_logo(title, title_ramps, 2, HT_ROW_LOGO, 0);
    ht_title_draw(&tc, t, best, &o);
    ht_title_sprites(&tc, &o, t, NULL, NULL);
    return o.gap_y1 - 12;
}

static void draw_over(const world *w, int t, int best, int new_best, int slide)
{
    static const int medals[4] = MEDAL_SCORES;
    int first = shown_state != ST_OVER || t == RETRY_LOCK, medal = hu_medal_of(w->score, medals);
    const char *back = HTR(BACK_TITLE);
    if (ht_narrow()) {
        if (first) { ht_banner(4, HTR(GAME_OVER)); ht_gameover_panel(new_best, NULL, back); }
        ht_gameover_sprites(w->score, best, medal, t, slide);
        ht_retry_line_at(ht_gameover_retry_row(NULL), t, RETRY_LOCK, back);
    } else {
        if (first) { hu_banner(4, HTR(GAME_OVER)); hu_gameover_panel(1, new_best, w->score, 0); }
        hu_gameover_sprites(1, w->score, 0, best, medal, t, slide);
        hu_retry_line(t, RETRY_LOCK, back);
    }
}

void draw_frame(const world *w, int state, int st_t, int best, int new_best, int flag, int paused, int touch)
{
    int play = state == ST_PLAY || state == ST_DEAD, title = state == ST_TITLE;
    int slide = state == ST_OVER ? hu_slide_in(st_t, 20, 200) : 0, x = (int)(w->c.x >> 8), y = (int)(w->c.y >> 8);
    if (!paused) {
        const section *s = world_section(w, 0);
        anim++;
        if (s && s->x0 != sign_x0) sign_x0 = s->x0, sign_t = 0;
        else if (sign_t < 100) sign_t++;
        light(title ? 0 : x / HOUR_LEN % HOURS, title && st_t < 2);
    }
    ht_pin(play ? HT_PIN_OFF : title ? HT_PIN_TITLE : HT_PIN_PANEL);        /* a phone: the title and the panels where every game has them */
    rs_bg_scroll(RS_BG1, -hu_ui_x(), -slide);
    if ((play ? ST_PLAY : state) != shown_state || best != shown_best) {
        hu_clear();
        if ((state == ST_TITLE) != (shown_state == ST_TITLE) || state == ST_TITLE || shown_state == ST_OVER) col1 = 0;    /* another beach */
        shown_state = -1;
    }
    rs_oam_clear();
    lift = 0;
    cam = title ? st_t * 420 / 256 : x - CRAB_X;
    if (title) {
        static const world flat;                        /* an empty, level beach */
        lift = BASE_Y - draw_title(st_t, best);
        title_crab(st_t);
        draw_beach(&flat, 24);
    } else {
        if (state == ST_OVER) draw_over(w, st_t, best, new_best, slide);
        if (play) {
            draw_hud(w, touch);
            draw_hint(w, touch);
        }
        draw_effects(w, x, y);
        if (w->washed) {                                /* out to sea, on the wave */
            int t = w->over_t;
            draw_tide(w);
            x = imin(x, (int)(w->tide >> 8) - 6);
            if (t > 16) y = BASE_Y - 70 + hu_bob(anim, 50, 4);
            else y -= (y - BASE_Y + 70) * t / 16;
            draw_crab(&w->c, x, y, 1, anim);
        } else {
            draw_crab(&w->c, x, y, w->over_t > 0, anim);
            draw_tide(w);
        }
        draw_flag(w, flag);
        draw_things(w);
        draw_beach(w, 33);
    }
    shown_state = play ? ST_PLAY : state;
    shown_best = best;
    ht_pause(paused, 13);
    rs_bg_enable(RS_BG1, !play || paused);              /* (nothing in it in a run: the HUD is sprites) */
}

/* ---- save states (main.c) ---- */
/* a state saved on a screen of another size brings that size's maps: this screen's again, the UI redrawn */
void draw_state_loaded(void)
{
    int shape = ht_shape_reset();
    if (!shape && rs_bg_map_w(RS_BG1) == map_cols()) return;
    maps_setup();
    shown_state = -1;
}

#define S(v) rs_state_var("draw." #v, &(v), sizeof(v))
void draw_state(void)
{
    S(shown_state); S(shown_best); S(tone); S(anim); S(cam); S(lift); S(pool); S(col0); S(col1); S(sign_x0); S(sign_t);
    RS_STATE_RASTER(raster);
}
#undef S
