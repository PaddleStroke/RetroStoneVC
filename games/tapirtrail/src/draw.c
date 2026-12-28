/*
 * Tapir Trail: the picture. It only reads the rules (world.c); what it adds of its own (the green trail, the bits that fly)
 * changes nothing in them.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/tapirtrail/LICENSE.
 *
 * Layers: BG1 the UI (the house kit, priority 1; on a tall screen also the board under the thumbs), BG2 the ground (the cells in
 * the window, written afresh each frame: any width, any height, any state), BG3 and BG4 the hills (loops of 512 px), the backdrop
 * a sky gradient set line by line. Sprite palettes: 0 the tapir, 1 the husks, 2 what grows, 3 what lives in
 * this world only, 4 all white (a hit), 5 the kit, 6 and 7 the touch buttons. 4 to 7 are blended with the picture while the buttons show
 * (the kit's signs are for pads: never then).
 * The land has two looks: dry, and awake. The ground turns green where the tapir has been; at a level's end the hills and
 * the sky follow.
 */
#include "game.h"
#include "assets.h"
#define HT_PIN_SLIDES 1          /* the panel slides in once and whole on an upright phone */
#include "house_tall.h"
#include "house_ui.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define PX(v) ((int)((v) >> 8))
static const rs_color title_ramps[2][3] = {
    {RS_RGB8(196, 240, 120), RS_RGB8(110, 200, 84), RS_RGB8(48, 138, 72)},
    {RS_RGB8(255, 206, 222), RS_RGB8(248, 128, 172), RS_RGB8(196, 62, 124)}};

/* ---- the picture's own memory (saved in states) ------------------------------------------------------------------------------- */
typedef struct bit { int32_t x, y; int16_t vx, vy; uint8_t kind, t, grav; } bit;
#define MAX_BITS 48
#define GREEN_FULL 12
static uint8_t green[LV_H][LV_W];              /* 0 dry, 1 .. GREEN_FULL: it sprouts, it is green */
static uint32_t opened;                        /* hollows found, a bit each */
static bit bits[MAX_BITS];
static int bit_next, theme, shown, shown_a, shown_b, awake, bounce_t[MAX_MOUNDS], flash_t, anim;
static uint8_t waking;                                           /* the end of a level: all of it turns green */
static int rest_t;                                               /* the ending: when the tapir came home */
static uint8_t swum;                                             /* frames swum up so far: no more hint after 30 */
static uint8_t floated;                                          /* frames floated with the dandelion in this level: no more hint after 40 */
static int16_t stand_cy;                                         /* the row the tapir last stood in */
static uint32_t dice = 0x7a91u;
/* the sprites' tiles: only the frames in use lie in the VRAM, in a pool; the one unseen the longest makes room for a new one */
#define POOL 480
#define ROOM (K.h > 260 || rs_screen_width() > 400 ? POOL : 368)       /* a larger window shows more at once; the console's stays under 64 KiB */
static uint16_t own[POOL];                     /* 1 + the sprite frame a tile belongs to; 0 free */
static int16_t slot[SPR_COUNT];                /* 1 + where a frame lies in the pool; 0 not there */
static uint32_t used_at[SPR_COUNT], pictures;
/* set by draw_frame for the raster of the same picture (state_audit.txt) */
static rs_color r_top, r_low;
static int r_deck, r_pin, r_ui, r_uiy, r_sky, r_mid, r_far, r_y;
static uint8_t r_earth[RS_SCREEN_H_MAX / CELL + 2];              /* rows of the picture where solid ground hides all that is behind */

typedef struct cam { int x, y, h; } cam;
static int dark, dark_shown;                                    /* the night: 0 day .. 256; the colours last loaded */
static cam K;                                                   /* this picture's window; between two pictures the last one's */

static int rnd(int n) { dice ^= dice << 13; dice ^= dice >> 17; dice ^= dice << 5; return (int)(dice % (uint32_t)n); }

static void raster(int line, void *user)
{
    (void)user;
    if (r_deck && line >= r_deck) {
        if (line == r_deck) {
            for (int l = 1; l < 4; l++) rs_bg_enable(l, 0);
            rs_bg_enable(RS_BG1, 1);
            rs_bg_scroll(RS_BG1, r_ui, 32 * 8 - r_deck);
            rs_pal_set(0, RS_RGB8(20, 28, 58));
        }
        return;
    }
    if (line == 0) {
        for (int l = 1; l < 4; l++) rs_bg_enable(l, 1);
        rs_bg_scroll(RS_BG1, r_ui, r_uiy);
    }
    rs_bg_enable(RS_BG1, ht_narrow() ? ht_pin_line(r_pin, line) && line - ht_pin_dy(r_pin) >= -r_uiy : line >= -r_uiy);
    int earth = r_earth[(line + r_y) >> 4];                     /* a third of the picture, often: no hills, no sky to draw there */
    rs_bg_enable(RS_BG3, line >= r_mid && !earth);              /* above the hills only sky: their maps are no higher than needed */
    rs_bg_enable(RS_BG4, line >= r_far && !earth);
    if (earth) return;
    int k = line * 256 / r_sky;
    if (k > 256) k = 256;
    k = (k & ~7) + ((line & 1) && (k & 4) ? 8 : 0);            /* bands of eight, the steps between them softened */
    rs_pal_set(0, hu_lerp_color(r_top, r_low, k > 256 ? 256 : k));
}

/* ---- set-up ------------------------------------------------------------------------------------------------------------------------ */
static int map_w(void) { return rs_screen_width() > 512 ? 128 : 64; }
static int map_h(void) { return ht_narrow() ? 128 : 32; }

static void hills(int layer, const uint16_t *map, int rows)
{
    for (int y = 0; y < map_h(); y++)                          /* the hills, then their foot going on down */
        for (int x = 0; x < map_w(); x++) rs_bg_put(layer, x, y, map[(y < rows ? y : rows - 1) * 64 + (x & 63)]);
}

static void theme_load(void)
{
    int k = tt_theme_hill[theme], set = tt_theme_set[theme];
    rs_tiles_load(VR_BG2, tt_land_tiles[set], LAND_TILES);
    rs_pal_load(RS_PAL_OBJ(3), tt_world_pal + set * 16, 16);
    rs_tiles_load(VR_BG3, tt_mid_tiles + tt_mid_off[k] * RS_TILE_BYTES, tt_mid_count[k]);
    rs_tiles_load(VR_BG4, tt_far_tiles + tt_far_off[k] * RS_TILE_BYTES, tt_far_count[k]);
    hills(RS_BG3, tt_mid_map + k * 64 * MID_H, MID_H);
    hills(RS_BG4, tt_far_map + k * 64 * FAR_H, FAR_H);
    dark_shown = -1;
}

/* the land's colours, the hills' and the sky's: by day, by night, or on the way between; awake as far as k (0 .. 256) */
static rs_color shade(const uint16_t two[2][THEMES * 32], int i, int k)
{
    rs_color a = hu_lerp_color(two[0][i], two[0][i + 16], k);
    return dark ? hu_lerp_color(a, hu_lerp_color(two[1][i], two[1][i + 16], k), dark) : a;
}
static rs_color sky(int i, int k)
{
    rs_color a = hu_lerp_color(tt_sky[0][theme * 4 + i], tt_sky[0][theme * 4 + i + 2], k);
    return dark ? hu_lerp_color(a, hu_lerp_color(tt_sky[1][theme * 4 + i], tt_sky[1][theme * 4 + i + 2], k), dark) : a;
}
static void colours(int k)
{
    int mark = dark * 512 + k;                                  /* only when something changed */
    r_top = sky(0, k), r_low = sky(1, k);
    if (mark == dark_shown) return;
    dark_shown = mark;
    rs_color c[64];
    for (int i = 0; i < 16; i++) {
        c[i] = hu_lerp_color(tt_land_pal[0][theme * 16 + i], tt_land_pal[1][theme * 16 + i], dark);
        c[16 + i] = shade(tt_far_pal, theme * 32 + i, k);
        c[32 + i] = shade(tt_mid_pal, theme * 32 + i, k);
        c[48 + i] = hu_lerp_color(tt_extra_pal[0][theme * 16 + i], tt_extra_pal[1][theme * 16 + i], dark);
    }
    rs_pal_load(RS_PAL_BG(PAL_LAND) + 1, c + 1, 15);
    rs_pal_load(RS_PAL_BG(PAL_FAR) + 1, c + 17, 15);
    rs_pal_load(RS_PAL_BG(PAL_MID) + 1, c + 33, 15);
    rs_pal_load(RS_PAL_BG(PAL_EXTRA) + 1, c + 49, 15);
    if (tt_theme_set[theme] == 4) {
        rs_pal_load(RS_PAL_BG(PAL_WATER), tt_extra_pal[0] + 7 * 16, 16);
        for (int i = 1; i < 16; i++) c[i] = hu_lerp_color(tt_extra_pal[0][8 * 16 + i], tt_extra_pal[1][8 * 16 + i], dark);
        rs_pal_load(RS_PAL_BG(PAL_SKIES) + 1, c + 1, 15);
    }
}

static void maps_setup(void)
{
    rs_bg_setup(RS_BG1, map_w(), ht_narrow() ? 64 : 32, VR_BG1);
    rs_bg_setup(RS_BG2, map_w(), map_h(), VR_BG2);
    rs_bg_setup(RS_BG3, map_w(), map_h(), VR_BG3);
    rs_bg_setup(RS_BG4, map_w(), map_h(), VR_BG4);
    for (int l = 0; l < 4; l++) rs_bg_enable(l, 1);
    shown = -1;
}

void draw_init(void)
{
    hu_config hc = hu_defaults();
    hc.obj_tile = POOL;
    hc.obj_vram = VR_OBJ;
    hc.obj_pal = 5;
    hu_init(&hc);
    rs_obj_base(VR_OBJ);
    rs_pal_load(RS_PAL_OBJ(0), tt_obj_pals, 48);
    rs_pal_load(RS_PAL_OBJ(4), tt_obj_pals + 4 * 16, 16);
    rs_pal_load(RS_PAL_OBJ(6), tt_obj_pals + 6 * 16, 32);
    maps_setup();
    theme_load();
    rs_raster(raster, NULL);
}

/* ---- the green trail, the bits that fly ------------------------------------------------------------------------------------------------ */
static int is_open(const level *l, int cx, int cy) { return opened >> l->index[cy][cx] & 1; }

/* does it look like ground here? */
static int full(const level *l, int cx, int cy)
{
    if (cx < 0 || cx >= l->w) return 1;
    if (cy >= l->h) cy = l->h - 1;
    if (cy < 0) {
        if (l->theme != 2) return 0;
        cy = 0;
    }
    int c = l->cell[cy][cx];
    return c == C_GROUND || (c == C_HOLLOW && !is_open(l, cx, cy));
}

void draw_green(const level *l, int cx, int cy)
{
    if (l->frost && !waking) return;                            /* there green is a rule: what is thawed (EV_THAW) */
    if (cx < 0 || cx >= l->w || cy < 0 || cy >= l->h || green[cy][cx]) return;
    int c = l->cell[cy][cx];
    if (c == C_LEDGE || (full(l, cx, cy) && !full(l, cx, cy - 1))) green[cy][cx] = 1;
}

static void add(int kind, int x, int y, int vx, int vy, int t, int grav)
{
    bits[bit_next] = (bit){x * SUB, y * SUB, (int16_t)vx, (int16_t)vy, (uint8_t)kind, (uint8_t)t, (uint8_t)grav};
    bit_next = (bit_next + 1) % MAX_BITS;
}
enum { P_PETAL, P_PETAL2, P_LEAF, P_GOLD, P_DUST, P_DUST2, P_DUST3, P_WATER, P_SPARK, P_SPARK2, P_STRAW };
static void burst(int kind, int kinds, int x, int y, int n, int v, int grav)
{
    for (int i = 0; i < n; i++) {                  /* one draw a statement: the same on every machine */
        int life = 24 + rnd(20), vy = -rnd(v) - v / 4, vx = rnd(2 * v) - v, dy = rnd(9) - 4, dx = rnd(9) - 4, k = rnd(kinds);
        add(kind + k, x + dx, y + dy, vx, vy, life, grav);
    }
}

void draw_level(const level *l, const world *w, int keep)
{
    if (!keep) {
        memset(green, 0, sizeof green);
        memset(bits, 0, sizeof bits);
        memset(bounce_t, 0, sizeof bounce_t);
        opened = 0;
        awake = waking = 0;
        dark = w->night * 256;
        flash_t = 0;
        floated = 0;
        shown = -1;
        rs_pal_load(RS_PAL_OBJ(4), tt_obj_pals + 4 * 16, 16);       /* the ending borrows these */
        rs_pal_load(RS_PAL_OBJ(6), tt_obj_pals + 6 * 16, 32);
        for (int d = -2; d <= 1; d++) {                         /* it has just come from the left */
            int cx = (w->h.x >> 12) + d, cy = (w->h.y >> 12) + 1;
            draw_green(l, cx, cy);
            if (cx >= 0 && cx < l->w && cy < l->h && green[cy][cx]) green[cy][cx] = GREEN_FULL;
        }
    }
    theme = l->theme < THEMES ? l->theme : 0;
    theme_load();
}

void draw_step(const level *l, const world *w, int st)
{
    const hero *h = &w->h;
    int hx = PX(h->x) + HERO_W / 2, hy = PX(h->y) + HERO_H;
    anim++;
    for (int cy = 0; cy < l->h; cy++)
        for (int cx = 0; cx < l->w; cx++)
            if (green[cy][cx] && green[cy][cx] < GREEN_FULL) green[cy][cx]++;
    for (int i = 0; i < MAX_BITS; i++) {
        bit *b = &bits[i];
        if (!b->t) continue;
        b->t--;
        b->x += b->vx, b->y += b->vy, b->vy = (int16_t)(b->vy + b->grav);
        if (b->kind <= P_LEAF && b->vy > 200) b->vy = 200, b->vx = (int16_t)(((b->t + i * 7) / 12 & 1) ? 110 : -110);     /* petals sway down */
    }
    for (int i = 0; i < MAX_MOUNDS; i++) if (bounce_t[i]) bounce_t[i]--;
    if (flash_t) flash_t--;
    if (dark != w->night * 256) dark += w->night ? 16 : -16;
    if (h->ground) stand_cy = (int16_t)((hy - 1) >> 4);
    if (h->gliding && floated < 255) floated++;
    if (st == ST_END) for (int cy = 0; cy < l->h; cy++) for (int k = -30; k < 40; k++) if (k < w->t / 10) draw_green(l, (hx >> 4) + k, cy);      /* the green runs ahead of it */
    if (h->swim && !h->ground && h->vy < 0 && swum < 255) swum++;
    if (st != ST_PLAY && st != ST_CLEAR) return;
    for (int k = 0; k < 4 && K.h > 0; k++) {                    /* what is not to be overlooked moves: petals in the rising air, glints on the frost, grit before the dust */
        int x = K.x + rnd(rs_screen_width()), y = K.y + rnd(K.h), c = world_cell(l, x >> 4, y >> 4);
        if (c == C_DRAFT && k < 2) add(P_PETAL + rnd(3), x, y, 0, -420, 34, 0);
        else if (l->frost && c == C_GROUND && world_cell(l, x >> 4, (y >> 4) - 1) != C_GROUND && y >= 16 && !green[y >> 4][x >> 4]) add(P_SPARK2, x, (y & ~15) + 2, 0, -12, 22, 0);
    }
    if (l->climb && w->dust_t < 60000 && anim % 3 == 0) {
        int v = rnd(120) - 60;                          /* one draw a statement: the same picture on every machine */
        add(P_STRAW, K.x + rnd(rs_screen_width()), PX(w->dust) + 6, v, -330, 26, 6);
    }
    int cx = hx >> 4, cy = (hy + 2) >> 4;
    if (h->ground && !h->dead_t) {
        draw_green(l, cx, cy);
        if (abs(h->vx) > 500 && anim % 9 == 0) add(P_DUST2, hx - h->face * 8, hy - 3, -h->vx / 6, -40, 14, 0);
        if (h->slip && abs(h->vx) > 100 && anim % 5 == 0) add(P_SPARK2, hx - h->face * 6, hy - 1, 0, -20, 18, 0);     /* it slides */
        if (h->skid && anim % 3 == 0) add(P_DUST + rnd(2), hx + h->face * -6, hy - 3, h->vx / 4, -80, 16, 0);
    }
    cy = (hy - 6) >> 4;
    if (cx >= 0 && cx < l->w && cy >= 0 && cy < l->h && l->cell[cy][cx] == C_HOLLOW && !is_open(l, cx, cy)) {
        opened |= 1u << l->index[cy][cx];
        burst(P_DUST, 3, hx, hy - 8, 6, 200, 10);
    }
    waking = w->goal_t > 0;
    if (w->goal_t) {                                            /* the land wakes, from the tree on */
        int gx = l->has_goal ? l->goal.x : hx;
        for (int y = 0; y < l->h; y++)
            for (int d = -1; d <= 1; d += 2) draw_green(l, (gx + d * w->goal_t * 5) >> 4, y);
        if (awake < 256) awake += 2;
        if (l->has_goal && w->goal_t % 6 == 0) {
            int vx = rnd(120) - 60, dy = rnd(20), dx = rnd(56), k = rnd(3);
            add(k, l->goal.x - 28 + dx, l->goal.y - 62 + dy, vx, 60, 80, 4);
        }
    }
    if (h->gliding && anim % 14 == 0) add(P_SPARK2, hx + rnd(20) - 10, hy - 34, 0, 60, 26, 0);
    if (l->boss && w->b.st == B_ROLL && anim % 4 == 0) add(P_DUST + rnd(2), PX(w->b.x) - w->b.dir * 16, PX(w->b.y) - 4, -w->b.dir * 60, -90, 20, 2);
    for (int i = 0; i < w->nev; i++) {
        int x = w->ev[i].x, y = w->ev[i].y, a = w->ev[i].arg;
        switch (w->ev[i].kind) {
        case EV_JUMP: add(P_DUST2, x - 5, y - 3, -90, -20, 14, 0), add(P_DUST2, x + 5, y - 3, 90, -20, 14, 0); break;
        case EV_LAND:
            if (a) add(P_DUST, x - 6, y - 3, -120, -30, 16, 0), add(P_DUST, x + 6, y - 3, 120, -30, 16, 0);
            break;
        case EV_POP:
            burst(P_PETAL, 3, x, y, 10, 420, 18);
            for (int d = -1; d <= 1; d++) for (int k = 0; k < 4; k++) draw_green(l, (x >> 4) + d, ((y + 7) >> 4) + k);
            break;
        case EV_HURT: burst(P_PETAL, 2, x, y - 8, 4, 380, 26); flash_t = 6; break;
        case EV_LOSE_POWER: burst(P_SPARK, 2, x, y - 8, 9, 420, 20); flash_t = 6; break;
        case EV_DEATH: burst(P_STRAW, 1, x, y, 12, 460, 26); break;
        case EV_DROP: add(P_SPARK, x, y, 0, -60, 14, 0), add(P_WATER, x - 3, y, -110, -160, 16, 22), add(P_WATER, x + 3, y, 110, -160, 16, 22); break;
        case EV_GOURD: burst(P_GOLD, 1, x, y, 8, 380, 24), burst(P_WATER, 1, x, y, 5, 300, 24); break;
        case EV_CALF: burst(P_GOLD, 1, x, y, 8, 420, 16), burst(P_PETAL, 3, x, y, 8, 420, 16); break;
        case EV_HEAL: burst(P_PETAL, 2, x, y, 8, 260, 6); break;
        case EV_SEED: burst(P_LEAF, 1, x, y, 5, 300, 20), add(P_SPARK, x, y, 0, -80, 18, 0); break;
        case EV_PLANT: burst(P_DUST, 3, x, y - 4, 8, 300, 20); break;
        case EV_GROWN:
            burst(P_LEAF, 1, x, y, 6, 320, 18);
            for (int d = -2; d <= 2; d++) for (int k = 0; k < l->h; k++) if (abs(d) + k < 3) for (int m = 0; m < l->nmounds; m++)
                if (l->mound[m].cx == x >> 4) draw_green(l, (x >> 4) + d, l->mound[m].cy + 1);
            break;
        case EV_BOUNCE: bounce_t[a] = 10, burst(P_PETAL, 2, x, y, 4, 260, 14); break;
        case EV_CHECK:
            burst(P_PETAL, 3, x, y - 28, 12, 420, 12);
            for (int d = -4; d <= 4; d++) for (int k = -1; k <= 2; k++) draw_green(l, (x >> 4) + d, (y >> 4) + k);
            break;
        case EV_GOAL: burst(P_PETAL, 3, x, y - 40, 14, 520, 10); break;
        case EV_POWER: burst(P_SPARK, 2, x, y, 10, 380, 4); break;
        case EV_SPLASH: burst(a ? P_STRAW : P_WATER, 1, x, y, 5, 260, 26); break;
        case EV_THORN_BLOOM: burst(P_PETAL, 3, x, y, 3, 260, 14); break;
        case EV_CRUMBLE: burst(P_STRAW, 1, x, y + 2, 4, 180, 24); break;
        case EV_SPIT: add(P_DUST2, x, y, 0, -100, 14, 0); break;
        case EV_BOSS_TURN:
            if (a == 9) memset(green, 0, sizeof green);         /* the old cone: all is frost again */
            burst(P_DUST, 3, x, y - 6, 8, 420, 24); break;
        case EV_BOSS_CRASH: burst(P_LEAF, 1, x, y - 24, 12, 560, 26), burst(P_DUST, 3, x, y - 8, 8, 460, 24); break;
        case EV_BOSS_HIT: burst(P_STRAW, 1, x, y + 10, 12, 640, 30), burst(P_PETAL, 2, x, y, 8, 520, 16); break;
        case EV_BOSS_OVER: burst(P_PETAL, 3, x, y - 10, 16, 640, 12); break;
        case EV_RESPAWN:
            if (l->frost) for (int cy_ = 0; cy_ < l->h; cy_++) for (int cx_ = 0; cx_ < l->w; cx_++) if (l->cell[cy_][cx_] != C_LEDGE) green[cy_][cx_] = 0;       /* frosted over again */
            burst(P_LEAF, 1, x, y - 8, 6, 280, 12); break;
        case EV_SPRING: burst(P_WATER, 1, x, y - 10, 12, 520, 24); break;
        case EV_DIVE: burst(P_WATER, 1, x, y - 6, 8, 420, 28); break;
        case EV_LEAP: burst(P_WATER, 1, x, y - 6, 7, 380, 26); break;
        case EV_BELL: burst(a ? P_SPARK2 : P_GOLD, 1, x, y, 12, 420, 10); break;
        case EV_SHARD: burst(P_WATER, 1, x, y - 4, 6, 320, 26); break;
        case EV_THAW:
            if (l->cell[y >> 4][x >> 4] == C_GROUND && !green[y >> 4][x >> 4]) green[y >> 4][x >> 4] = 1, add(P_LEAF, x, y - 3, rnd(120) - 60, -180, 20, 14);
            break;
        case EV_SLIDE: add(P_DUST2, x, y - 3, 0, -60, 14, 0); break;
        default: break;
        }
    }
    if (h->swim && anim % 26 == 0) add(P_WATER, hx + h->face * 14, hy - 24, 0, -90, 22, 0);
}

/* ---- the ground ------------------------------------------------------------------------------------------------------------------------------- */
static void put_cell(const level *l, const world *w, int cx, int cy)
{
    int e[4] = {0, 0, 0, 0}, prio = 0, in = cx >= 0 && cx < l->w && cy >= 0 && cy < l->h, vf = 0;
    int g = in ? green[cy][cx] : 0, look = (cx * 7 + cy * 3 + (cx >> 2)) & 1;
    int c = in ? l->cell[cy][cx] : C_AIR, own_ = 0;             /* own_: the tiles that lie in the world's own palette, a bit each */
    int wet = in && l->pool[cy][cx] ? (w->water[l->pool[cy][cx] - 1] >> 3) - cy * 2 : 9;       /* the row of tiles in it where the water begins */
    if (full(l, cx, cy)) {
        int up = !full(l, cx, cy - 1), dn = !full(l, cx, cy + 1), lf = !full(l, cx - 1, cy), rt = !full(l, cx + 1, cy);
        int top = up ? (g ? 2 : 1) : 0, er = (cy & 1) * 8 + (cx & 1) * 2;
        e[0] = top || lf ? T_T001L + look * 16 + (top * 2 + lf - 1) * 2 : T_EARTH0 + er;
        e[1] = top || rt ? T_T001R + look * 16 + (top * 2 + rt - 1) * 2 : T_EARTH0 + er + 1;
        e[2] = dn || lf ? T_B001L + look * 16 + (dn * 2 + lf - 1) * 2 : T_EARTH0 + er + 4;
        e[3] = dn || rt ? T_B001R + look * 16 + (dn * 2 + rt - 1) * 2 : T_EARTH0 + er + 5;
        prio = c == C_HOLLOW;
    } else if (c == C_HOLLOW) {
        for (int q = 0; q < 4; q++) e[q] = T_BACK0 + q;
    } else if (c == C_LEDGE) {
        int k = g ? 4 : 0;
        e[0] = T_BRANCH00 + k + (world_cell(l, cx - 1, cy) == C_LEDGE ? 1 + (cx & 1) : 0);
        e[1] = T_BRANCH00 + k + (world_cell(l, cx + 1, cy) == C_LEDGE ? 2 - (cx & 1) : 3);
    } else if (c == C_THORN_U || c == C_THORN_D) {
        int k = thorn_live(w, l, cx, cy) ? T_THORN00 : T_THORN10;
        vf = c == C_THORN_D;
        for (int q = 0; q < 4; q++) e[q] = k + (vf ? q ^ 2 : q);
    } else if (c == C_DAY || c == C_MOON) {
        int k = c == C_DAY ? (w->night ? X_DAYLEAF1_0 : X_DAYLEAF0_0) : w->night ? X_MOONLEAF0_0 : X_MOONLEAF1_0;
        e[0] = k + (world_cell(l, cx - 1, cy) == c ? 1 + (cx & 1) : 0);
        e[1] = k + (world_cell(l, cx + 1, cy) == c ? 2 - (cx & 1) : 3);
        own_ = 3;
    } else if (c == C_DAYDOOR || c == C_MOONDOOR) {
        int k = c == C_DAYDOOR ? (w->night ? X_DAYDOOR1_0 : X_DAYDOOR0_0) : w->night ? X_MOONDOOR0_0 : X_MOONDOOR1_0;
        for (int q = 0; q < 4; q++) e[q] = k + q;
        own_ = 15;
    } else if (c == C_ICE) {
        int m = w->crumble[l->index[cy][cx]];
        if (m >= 0 || (m > -24 && (m & 4))) for (int q = 0; q < 4; q++) e[q] = (m > MELT_T / 2 || m <= 0 ? X_ICE0_0 : X_ICE1_0) + q;
        own_ = 15;
    } else if (c == C_DRAFT) {
        int r = (cy * 2 + anim / 3) & 3;                        /* two cells high, on its way up */
        for (int q = 0; q < 4; q++) e[q] = X_AIR0 + ((r + (q >> 1)) & 3) * 2 + (q & 1);
        own_ = 15;
    }
    if (c != C_THORN_U && c != C_DRAFT && c != C_ICE && c != C_DAYDOOR && c != C_MOONDOOR && wet > 1 && !full(l, cx, cy) && full(l, cx, cy + 1) && cx >= 0 && cx < l->w && cy + 1 >= 0 && cy + 1 < l->h && c != C_HOLLOW) {   /* grass on the ground below */
        int a = green[cy + 1][cx], r = (cx * 13 + cy * 5) & 15;
        for (int q = 0; q < 2; q++, r = (r * 5 + 3) & 15) {
            int t = !a ? (r < 9 ? T_DRY0 + (r & 3) : 0) : a < 6 ? T_SPROUT0 + (r & 1) : T_GREEN0 + (r < 9 ? r % 2 : 2 + r % 4);
            if (t) e[2 + q] = t;
        }
    }
    if (cx >= 0 && cx < l->w && cy >= l->pit[cx] && !full(l, cx, cy))                   /* a pit is a hole: dark, more so from row to row */
        for (int q = 0, d; q < 4; q++) if (!e[q]) d = (cy - l->pit[cx]) * 2 + (q >> 1), e[q] = T_PIT0 + (d < 3 ? d : 3);
    if (wet < 2 && !full(l, cx, cy))                            /* the water */
        for (int q = 0; q < 4; q++) {
            int row = (q >> 1) - wet;
            if (row < 0 || e[q]) continue;
            e[q] = row ? X_WATER0 + q : (anim / 20 & 1 ? X_SURF1_0 : X_SURF0_0) + (q & 1);
            own_ |= 1 << q;
        }
    int pal = PAL_EXTRA;
    if (own_ && tt_theme_set[theme] == 4 && c != C_DRAFT) {     /* the last world has some of the others' tiles too, each with its palette */
        int by = wet < 2 ? X5_WATER - X_SURF0_0 : X5_SKIES - X_DAYLEAF0_0;
        pal = wet < 2 ? PAL_WATER : PAL_SKIES;
        for (int q = 0; q < 4; q++) if (own_ >> q & 1 && e[q]) e[q] += by;
    }
    int mw = map_w() - 1, mh = map_h() - 1;
    uint16_t *m = rs_bg_map(RS_BG2);
    for (int q = 0; q < 4; q++)
        if (cy * 2 + (q >> 1) >= K.y >> 3 && cy * 2 + (q >> 1) <= (K.y + K.h - 1) >> 3)        /* only the rows seen: the map is no higher */
            m[((cy * 2 + (q >> 1)) & mh) * (mw + 1) + ((cx * 2 + (q & 1)) & mw)] = RS_MAP(e[q], own_ >> q & 1 ? pal : PAL_LAND, prio, 0, vf);
}

/* ---- sprites -------------------------------------------------------------------------------------------------------------------------------------- */

/* where a sprite frame's tiles lie, loaded now if they are not there; -1: no room */
static int tiles_of(int id)
{
    const tt_sprite *d = &tt_spr[id];
    int n = d->w * d->h / 64, at_ = -1;
    used_at[id] = pictures;
    if (slot[id]) return slot[id] - 1;
    while (at_ < 0) {
        for (int i = 0, run = 0; i < ROOM; i++) {
            run = own[i] ? 0 : run + 1;
            if (run == n) { at_ = i - n + 1; break; }
        }
        if (at_ >= 0) break;
        int old = -1;
        for (int k = 0; k < SPR_COUNT; k++) if (slot[k] && used_at[k] != pictures && (old < 0 || used_at[k] < used_at[old])) old = k;
        if (old < 0) { rs_log("sprite tiles: no room for %d", id); return -1; }
        const tt_sprite *o = &tt_spr[old];
        for (int i = 0; i < o->w * o->h / 64; i++) own[slot[old] - 1 + i] = 0;
        slot[old] = 0;
    }
    for (int i = 0; i < n; i++) own[at_ + i] = (uint16_t)(id + 1);
    slot[id] = (int16_t)(at_ + 1);
    rs_tiles_load(VR_OBJ + at_, tt_obj_tiles + d->tile * RS_TILE_BYTES, n);
    return at_;
}

/* a sprite frame at a place of the screen */
static void put(int id, int x, int y, int pal, int prio, int flags)
{
    const tt_sprite *d = &tt_spr[id];
    int n = tiles_of(id);
    if (n >= 0) rs_spr(x, y, n, d->w, d->h, pal >= 0 ? pal : d->pal, prio, flags);
}

static void spr(int id, int x, int y, int prio, int flags, int pal)
{
    const tt_sprite *d = &tt_spr[id];
    if (x <= -(int)d->w || x >= rs_screen_width() || y <= -(int)d->h || y >= K.h) return;
    put(id, x, y, pal, prio, flags);
}
static void at(int id, int x, int y, int flags) { spr(id, x - K.x, y - K.y, 2, flags, -1); }

static int seed_of(int s) { return s == SEED_VINE ? SPR_VINESEED : SPR_SEED + s - 1; }
static int pod_of(int s) { return s == SEED_VINE ? SPR_VINEPOD : SPR_POD + s - 1; }

static void draw_tapir(const hero *h, int mid, int feet, int t, int cheer)
{
    int id, s = abs(h->vx), y = feet - 31, pal = flash_t > 2 ? 4 : -1, f = h->face < 0 ? RS_SPR_HFLIP : 0;
    if (h->dead_t) id = SPR_HERO_HURT;
    else if (cheer) id = SPR_HERO_CHEER + (t / 10 & 1);
    else if (h->lock_t) id = SPR_HERO_HURT;
    else if (h->act_t) id = SPR_HERO_SPRAY;
    else if (h->swim && !h->ground) id = SPR_HERO_SWIM + (t / (h->held & IN_JUMP || s > 40 ? 7 : 16) & 3);
    else if (h->gliding) id = SPR_HERO_GLIDE + (t / 12 & 1);
    else if (!h->ground) id = h->vy < 60 ? SPR_HERO_JUMP : SPR_HERO_FALL;
    else if (h->skid) id = SPR_HERO_SKID;
    else if (h->land_t > 3 && s < 260) id = SPR_HERO_LAND;
    else if (s > 40) id = SPR_HERO_RUN + h->run_d / (6 * SUB) % 6;
    else id = t % 170 < 7 ? SPR_HERO_IDLE + 2 : SPR_HERO_IDLE + (t / 32 & 1);
    if (h->safe_t & 4 && !h->lock_t && !h->dead_t) return;
    if (h->gliding) at(SPR_PARASOL, mid - 12 + h->face * 2, feet - 50, f);
    if (h->seed) at(seed_of(h->seed), mid - 8 - h->face * 4, feet - 35 + (s > 40 && h->ground ? h->run_d / (9 * SUB) & 1 : 0), 0);
    spr(id, mid - 16 + h->face - K.x, y - K.y, 2, f, pal);
}

static void draw_foe(const level *l, const world *w, int i, int t)
{
    const foe *f = &w->f[i];
    int x = PX(f->x), y = PX(f->y), type = l->foe[i].type, id = 0, fl = f->dir > 0 ? RS_SPR_HFLIP : 0;
    if (abs(x - K.x - rs_screen_width() / 2) > rs_screen_width() / 2 + 24) return;
    if (f->live == 2) {                                         /* what it was: a flower */
        if (f->t) at(SPR_NODE + 2, x - 8, y - 14 - (SPRITE_POP - f->t), 0);
        return;
    }
    int zt = t, sleeps = w->night && (type == F_BURR || type == F_HOPPER || type == F_WHIRLY || type == F_PITCHER);
    if (sleeps) t = 0;                                          /* asleep: quite still */
    switch (type) {
    case F_BURR: id = SPR_BURR + (f->clock / 7 & 3); break;
    case F_HOPPER: id = SPR_HOPPER + (f->st ? (f->vy < 0 ? 2 : 3) : f->t > HOP_WAIT - 14 ? 1 : 0); break;
    case F_THISTLE: id = SPR_THISTLE + (f->clock / 11 & 1); break;
    case F_WHIRLY:
        if (f->clock < 24 && w->t > 60 && (t & 2)) return;
        id = SPR_WHIRLY + (t / 3 & 3);
        break;
    case F_SKIPPER: id = SPR_SKIPPER + (f->st ? t / 8 & 3 : 0); break;
    case F_CALTROP: id = SPR_CALTROP + (t / 14 & 1), y += 4; break;
    case F_MOTH:
        id = f->st < 2 ? SPR_MOTH + (f->st && (t & 4)) : SPR_MOTH + 2 + (t / 6 & 1);
        if (!f->st) fl = 0;
        break;
    case F_CONE:
        id = SPR_CONE + (f->st == 2 ? 2 + (t / 4 & 1) : f->st == 3 ? 4 : f->st);
        if (f->st == 1) x += (t & 2) - 1;
        break;
    case F_ICICLE:
        if (f->st == 3) return;
        if (f->st == 1) x += (t & 2) - 1;
        if (f->clock < 24 && w->t > 60 && (t & 2)) return;
        at(SPR_ICICLE, x - 8, y - 24, 0);
        return;
    case F_DIVER: id = SPR_DIVER + (f->st < 3 ? f->st : 3); if (f->st == 1) x += (t & 2) - 1; break;
    default: id = SPR_PITCHER + (f->t >= PITCH_SPIT && f->t < PITCH_SPIT + 12 ? 2 : f->t >= PITCH_LEAN && f->t < PITCH_SPIT ? 1 : 0);
        if (id == SPR_PITCHER + 1 && (t & 4)) x += f->dir > 0 ? -1 : 1;
        break;
    }
    at(id, x - 12, y - (type == F_WHIRLY ? 14 : 23), fl);
    if (sleeps) at(SPR_ZZZ + (zt / 30 & 1), x + 4 + (zt / 30 & 1) * 3, y - 32 - (zt / 10 % 3), 0);
}

/* the places, world by world */
static const char *const PLACE[LEVELS] = {"FIRST GREEN", "BOUNCY DELL", "OLD ORCHARD", "THE BURROW", "WINDY RIDGE", "OLD BURDOCK",
    "REED BANK", "THE SPRINGS", "LILY STAIRS", "BLUE GROTTO", "DEEP LAKE", "OLD CALTROP", "FIRST NIGHT", "MOTH WOOD", "BELL HOLLOW", "TWO SKIES", "LONG DUSK", "MOONSEED",
    "WHITE STEPS", "VINE BRIDGE", "ICE CAVE", "COLD WATER", "HIGH PASS", "OLD CONE", "THE ROOTS", "WARM WINDS", "DUST WALL", "HIGH CROWN", "LAST CLIMB", "THE DROUGHT"};
/* a boss at rest, and healed: its picture, how far to put it from its feet */
static const struct { int16_t sit, flower; uint8_t w, h; } BOSS[WORLDS] = {{SPR_BOSS_SIT, SPR_BOSS_FLOWER, 48, 46}, {SPR_BOSS2 + 2, SPR_BOSS2_FLOWER, 64, 47},
    {SPR_BOSS3, SPR_BOSS3_FLOWER, 48, 47}, {SPR_BOSS4, SPR_BOSS4_FLOWER, 48, 47}, {SPR_BOSS5, SPR_BOSS5_FLOWER, 64, 63}};
static void healed(int k, int x, int feet, int flower, int t, int pal) { spr(flower ? BOSS[k].flower : BOSS[k].sit, x - BOSS[k].w / 2 - K.x, feet - BOSS[k].h + hu_bob(t, 90, 1) - K.y, 2, 0, pal); }

static void stars(int x, int y, int t)
{
    for (int k = 0; k < 3; k++) at(SPR_BIT + P_SPARK, x - 4 + hu_bob(t + k * 16, 48, 20), y + hu_bob(t + 12 + k * 16, 48, 3), 0);
}
/* the bosses of worlds 2 to 5 */
static void draw_boss2(const level *l, const world *w, int t)
{
    const boss *b = &w->b;
    int k = l->boss - 1, id = BOSS[k].sit, x = PX(b->x), y = PX(b->y), fl = b->dir > 0 ? RS_SPR_HFLIP : 0, shake = 0;
    if (b->st == B_OVER) {
        if (b->t >= 10) id = BOSS[k].flower, fl = 0, y += b->t < 22 ? 22 - b->t : hu_bob(t, 60, 1);
        else id = k == 0 ? id : k == 1 ? SPR_BOSS2 + 4 : k == 2 ? SPR_BOSS3 + 5 : k == 3 ? SPR_BOSS4 + 5 : SPR_BOSS5 + 4;
    } else if (l->boss == 2) {
        id = SPR_BOSS2 + (t / 10 & 1);
        if (b->st == B_DIZZY) id += 2, stars(x, y - 50, t), shake = b->t > 220;
        else if (b->st == B_HIT) id = SPR_BOSS2 + (b->t < 40 ? 4 : t / 6 & 1);
        else if (b->st == B_READY || b->st == B_WAKE) shake = b->t > 24;
    } else if (l->boss == 3) {
        id = SPR_BOSS3;
        if (b->st == B_READY) id += b->t % (b->hp == 3 ? 130 : b->hp == 2 ? 108 : 88) >= (b->hp == 3 ? 100 : b->hp == 2 ? 78 : 58);
        else if (b->st == B_WAKE) id += b->t > 50;
        else if (b->st == B_ROLL) id += b->t < 14 ? 1 : 2 + (b->vy > 0 ? 0 : t / 7 & 1), shake = b->t > 33 && b->t < 50;
        else if (b->st == B_DIZZY) id += 4, stars(x, y - 48, t), shake = b->t > 144;
        else if (b->st == B_HIT) id += b->t < 34 ? 5 : 0;
    } else if (l->boss == 4) {
        id = SPR_BOSS4;
        if (b->st == B_READY || b->st == B_WAKE) id += b->t > 30, shake = b->t > 30;
        else if (b->st == B_ROLL) id += 2 + (t / 4 & 1);
        else if (b->st == B_DIZZY) id += 4, stars(x, y - 48, t), shake = b->t > 164;
        else if (b->st == B_HIT) id += 5;
    } else {
        id = SPR_BOSS5;
        fl = 0;
        if (b->st == B_READY) id += b->turn >= 40 && b->turn < 118 ? 2 : b->hp < 3 && b->turn < 30 ? 2 : 1;
        else if (b->st == B_WAKE) id += b->t > 40, shake = b->t > 20 && b->t < 70;
        else if (b->st == B_DIZZY) id += 3, stars(x, y - 66, t), shake = b->t > 380;
        else if (b->st == B_HIT) id += b->t < 40 ? 4 : 1;
        if (b->st == B_READY && b->turn >= 42 && b->turn < 126) {       /* the root: its tip, then all of it */
            int fy = PX(b->y), gone = b->turn > 116 ? (b->turn - 116) * 5 : b->turn < 90 && b->turn >= 84 ? (90 - b->turn) * 6 : 0;
            while (fy < l->h * CELL && world_cell(l, b->a >> 4, fy >> 4) != C_GROUND) fy += CELL;
            fy &= ~(CELL - 1);
            at(b->turn < 84 ? SPR_ROOT : SPR_ROOT + 1, b->a - 12 + (b->turn < 84 ? (t & 2) - 1 : 0), fy - 47 + gone, 0);
        }
    }
    if (shake) x += (t & 2) - 1;
    spr(id, x - BOSS[k].w / 2 - K.x, y - BOSS[k].h - K.y, 2, fl, b->flash > 14 ? 4 : -1);
}

static void draw_boss(const level *l, const world *w, int t)
{
    const boss *b = &w->b;
    if (l->boss > 1) { draw_boss2(l, w, t); return; }
    int x = PX(b->x) - 24, y = PX(b->y) - 46, id = SPR_BOSS_SIT, fl = 0;
    switch (b->st) {
    case B_SLEEP: y += hu_bob(t, 90, 1); break;
    case B_WAKE: id += b->t > 50; x += b->t > 20 && b->t < 70 ? (t & 2) - 1 : 0; break;
    case B_READY: id += 1; x += b->t > 20 ? (t & 2) - 1 : 0; break;
    case B_ROLL: id = SPR_BOSS_BALL + (b->turn >> 6 & 1); fl = (b->turn >> 7 & 1 ? RS_SPR_HFLIP : 0) | (b->turn >> 8 & 1 ? RS_SPR_VFLIP : 0); break;
    case B_DIZZY:
        id += 2;
        x += b->t > BOSS_DIZZY_T - 36 ? (t & 2) - 1 : 0;        /* it comes to: a warning */
        for (int k = 0; k < 3; k++) at(SPR_BIT + P_SPARK, x + 20 + hu_bob(t + k * 16, 48, 18), y - 4 + hu_bob(t + 12 + k * 16, 48, 3), 0);
        break;
    case B_HIT: id += 3; break;
    default: id = SPR_BOSS_FLOWER; y += b->t < 12 ? 12 - b->t : hu_bob(t, 60, 1); break;
    }
    spr(id, x - K.x, y - K.y, 2, fl, b->flash > 14 ? 4 : -1);
    (void)l;
}

static void draw_plants(const level *l, const world *w, int t)
{
    for (int i = 0; i < l->nmounds; i++) {
        const plant *p = &w->plants[i];
        int x = l->mound[i].cx * CELL + CELL / 2, base = l->mound[i].cy * CELL + CELL, lx, ly, lw;
        if (abs(x - K.x - rs_screen_width() / 2) > rs_screen_width() / 2 + 40) continue;
        if (p->type == SEED_STALK) {
            if (!p->still) at(SPR_SPROUT + (t / 4 & 1), x - 8, base - p->h - 13, 0);
            for (int k = 0, n = leaf_count(p); k < n; k++) {
                leaf_box(l, w, i, k, &lx, &ly, &lw);
                if (p->h > 10 || k) at(k ? SPR_LEAF32 : SPR_LEAF40, k ? lx - 2 : lx, ly - 1, 0);
            }
            for (int y = base - p->h + 5; y < base; y += 16) {
                int over = y + 16 - base;                       /* the lowest piece goes into the mound */
                at(SPR_STEM, x - 4, over > 6 ? base - 14 : y, 0);
            }
        } else if (p->type == SEED_VINE) {
            leaf_box(l, w, i, 0, &lx, &ly, &lw);
            for (int k = 0; k < p->h; k += 16) at(SPR_VINE + (k >> 4 & 1), p->dir > 0 ? x + (k > p->h - 16 ? p->h - 16 : k) : x - 16 - (k > p->h - 16 ? p->h - 16 : k), ly - 1, 0);
            at(SPR_VINETIP + (t / 8 & 1), p->dir > 0 ? x + p->h - 6 : x - p->h - 10, ly - 5, p->dir < 0 ? RS_SPR_HFLIP : 0);
        } else if (p->type == SEED_BLOOM) {
            if (p->still) at(SPR_BLOOM + (bounce_t[i] > 4), x - 16, base - 24, 0);
            else at(SPR_SPROUT + (t / 4 & 1), x - 8, base - 6 - p->h / 2, 0);
        }
        at(SPR_MOUND + (w->h.seed && w->h.seed != p->type && (t / 12 & 1)), x - 16, base - 15, 0);
    }
}

/* the dust: a bank of billows, its front where the rules say, all behind it hidden */
static void draw_dust(const level *l, const world *w, int t)
{
    int up = l->climb > 0, n = up ? rs_screen_width() / 36 + 2 : K.h / 36 + 2, front = PX(w->dust) - (up ? K.y : K.x);
    if (up ? front > K.h + 40 : front < -40) return;
    if (w->dust_t >= 60000 && (t & 1)) return;                  /* spent: it thins out */
    for (int i = 0; i < n; i++)
        for (int k = 0; k < (up ? 3 : 12); k++) {               /* from the left: as far as the window's edge, no land behind it */
            int along = i * 36 + ((k & 1) ? 0 : 18) - 32 + hu_bob(t + i * 23, 70 + k * 10, 4), in = k * 38 + 20 + hu_bob(t + i * 37 + k * 11, 54, 5);
            int x = up ? along : front - in - 26, y = up ? front + in - 38 : along;
            if (k > 1 && (up ? y > K.h : x < -64)) break;
            spr(SPR_DUST + (i + k + t / 24) % 2, x, y, 2, (i + k) & 1 ? RS_SPR_HFLIP : 0, -1);
        }
}

static void draw_things(const level *l, const world *w, int t)
{
    for (int i = 0; i < MAX_SHOTS; i++) if (w->shots[i].t) at(SPR_SHOT + (t / 4 & 1), PX(w->shots[i].x) - 8, PX(w->shots[i].y) - 8, 0);
    for (int i = 0; i < MAX_PELLETS; i++) if (w->pellets[i].t) at(SPR_PELLET + (t / 4 & 1), PX(w->pellets[i].x) - 4, PX(w->pellets[i].y) - 4, 0);
    for (int i = 0; i < l->nfoes; i++) if (w->f[i].live != 2 || w->f[i].t) draw_foe(l, w, i, t);
    for (int i = 0; i < CALVES; i++)
        if (l->calf_set[i] && !(w->calf_got >> i & 1) && !full(l, l->calf[i].x >> 4, (l->calf[i].y - 1) >> 4)) at(SPR_CALF + (t % 90 < 8 ? 1 : t % 180 > 150 ? 2 + (t / 6 & 1) : 0), l->calf[i].x - 12, l->calf[i].y - 15, w->h.x / SUB < l->calf[i].x ? RS_SPR_HFLIP : 0);
    for (int i = 0; i < l->ndrops; i++) {
        int x = l->drop[i].x - 8;
        if (w->drop_got[i >> 3] >> (i & 7) & 1 || x + 16 < K.x || x > K.x + rs_screen_width()) continue;
        at(SPR_DROP + ((t / 9 + x / 16) & 3), x, l->drop[i].y - 16, 0);
    }
    for (int i = 0; i < l->ngourds; i++) if (!(w->gourd_got >> i & 1)) at(SPR_GOURD, l->gourd[i].x - 8, l->gourd[i].y - 15 + hu_bob(t, 60, 1), 0);
    for (int i = 0; i < l->npowers; i++)
        at(w->power_t[i] || w->h.power == l->power_type[i] ? SPR_POD + 2 : l->power_type[i] == POW_DANDELION ? SPR_DANDELION : SPR_WATERLILY, l->power[i].x - 12, l->power[i].y - 23, 0);
    for (int i = 0; i < l->npods; i++) at(w->pod_t[i] ? SPR_POD + 2 : pod_of(l->pod_type[i]), l->pod[i].x - 12, l->pod[i].y - 23, 0);
    draw_plants(l, w, t);
    for (int i = 0; i < l->nchecks; i++) at(SPR_SAPLING + (w->check_seen >> i & 1), l->check[i].x - 16, l->check[i].y - 39, 0);
    if (l->has_goal) at(SPR_TREE + (w->goal_t > 12), l->goal.x - 32, l->goal.y - 63, 0);
    for (int i = 0; i < l->nlilies; i++) at(SPR_LILY, l->lily[i].x - 24, w->lily_y[i] - 5, i & 1 ? RS_SPR_HFLIP : 0);
    for (int i = 0; i < l->nsprings; i++) at(SPR_SPRING + (l->boss ? !boss_spring(w, l, i) : w->filled >> l->spring_pool[i] & 1), l->spring[i].x - 16, l->spring[i].y - 15, 0);
    for (int i = 0; i < l->nbells; i++) at(SPR_BELL + w->night * 2 + (w->bell_t && w->bell_on >> i & 1), l->bell[i].x - 12, l->bell[i].y - 24, w->bell_t & 4 ? RS_SPR_HFLIP : 0);
    for (int i = 0; i < l->npuffs; i++) at(SPR_PUFF, w->puff_x[i] - 2, w->puff_y[i] - 4, 0);
    for (int i = 0; i < l->ncrumble; i++) {
        int c = w->crumble[i], x = (l->crumble_cx[i][0] | l->crumble_cx[i][1] << 8) * CELL, y = l->crumble_cy[i] * CELL, d = CRUMBLE_BACK + c;
        if (c > 0) at(SPR_DRYLEAF, x + (c & 2) - 1, y + (c < CRUMBLE_T / 2), 0);
        else if (c < 0 && d < 24) at(SPR_DRYLEAF + 1, x, y + d * d / 5, 0);
        else if (c == 0 || (c > -24 && (c & 4))) at(SPR_DRYLEAF + (i & 1), x, y, 0);
    }
}

/* ---- the texts, the panels ---------------------------------------------------------------------------------------------------------------------- */
static void clock_text(char *s, size_t n, uint32_t frames)
{
    unsigned sec = (unsigned)(frames / 60);
    if (frames) snprintf(s, n, "%u:%02u.%u", sec / 60, sec % 60, (unsigned)(frames % 60 / 6));
    else snprintf(s, n, "-:--.-");
}

static void deck(void)                                          /* the board under the thumbs: the UI map's rows 32 .. */
{
    int box = hu_cfg()->tile_base + 96;                         /* the panel's fill: its blank glyph */
    for (int y = 0; y < 30; y++)
        for (int x = 0; x < map_w(); x++) rs_bg_put(RS_BG1, x, 32 + y, RS_MAP(box, PAL_UI, 1, 0, 0));
}

static void hud(const world *w, const level *l, int t)
{
    int x = hu_ui_x() + 86, y = 6;
    const hero *h = &w->h;
    int beat = h->petals == 1 && (t / 16 & 1);
    spr(SPR_LIFE + h->petals, x, y - beat, 3, 0, -1);
    int brim = h->can >= CAN_FULL;                              /* full: no number any more, it sways and shines */
    spr(SPR_DROP, x + 30 + (brim ? 4 : 0), y + 4 + (brim ? hu_bob(t, 40, 2) : 0), 3, 0, h->heal_t & 4 || (brim && t % 40 < 6) ? 4 : -1);
    char s[8];
    if (brim) snprintf(s, sizeof s, "  ");
    else snprintf(s, sizeof s, "%-2d", h->can);
    hu_text(17, 2, s);
    for (int i = 0; i < CALVES; i++) if (l->calf_set[i]) spr(SPR_CALFICON + (w->calf_got >> i & 1), x + 74 + i * 17, y + 4, 3, 0, -1);
    if (h->power) spr(SPR_POWERICON + h->power - 1, x + 132, y + 4, 3, 0, -1);
    if (l->boss && w->b.st) for (int i = 0; i < BOSS_HP; i++) spr(w->b.hp > i ? SPR_NODE : SPR_NODE + 2, x + 54 + i * 18, y + 26, 3, 0, -1);
}

/* the pad, and an arrow beside it that moves the way to go */
static void pad_hint(int x, int y, int dir, int on)
{
    hu_glyph(HU_BTN_DPAD, x - 8 - hu_ui_x(), y, on, 3);
    spr(SPR_ARROW, x + dir * (15 + on * 3) - 4, y + 4, 3, dir < 0 ? RS_SPR_HFLIP : 0, -1);
}

static void hints(const world *w, const level *l, const scene *s, int t)
{
    const hero *h = &w->h;
    int x = PX(h->x) + HERO_W / 2 - K.x, y = PX(h->y) - 28 - K.y, on = t / 20 & 1;
    int go = s->idle > 150 && h->ground && !h->ride, jump = s->stuck > 45, tall = 0, hop = 0, act = h->power == POW_WATER && s->lv >= 0 && w->power_t[0] > POWER_BACK - 170;
    if (!s->lv && !s->pg->done[0] && !w->check && PX(h->x) < l->start.x + CELL) go = s->idle > 40 && h->ground;      /* the very first step: at once */
    if (go) {                                                   /* on, to the right: by a jump, if a pit or a step comes at once */
        int cx = ((int)(h->x >> 8) + HERO_W / 2) >> 4, cy = ((int)(h->y >> 8) + HERO_H - 1) >> 4;
        for (int k = 1; k <= 2; k++) {
            if (world_cell(l, cx + k, cy) == C_GROUND && world_cell(l, cx + k, cy - 4) != C_GROUND) { act = 0, hop = 1; break; }
            int y = cy + 1;
            while (y < l->h && !world_blocks(w, l, cx + k, y) && !world_walks(w, l, cx + k, y) && world_cell(l, cx + k, y) != C_LEDGE && world_cell(l, cx + k, y) != C_CRUMBLE) y++;
            if (y >= l->h && !l->pool[cy + 1 < l->h ? cy + 1 : cy][cx + k]) { act = 0, hop = 1; break; }
        }
    }
    if (l->boss && w->b.st) go = hop = 0;                             /* it may wait there, for the boss */
    int swim = h->swim && (jump || (swum < 30 && s->idle + s->stuck > 30)) && s->lv >= 0 && !s->pg->done[s->lv];          /* never swum up yet: the jump, held */
    if (swim && jump && world_solid(w, l, PX(h->x), PX(h->y) - 20, HERO_W, HERO_H)) {       /* rock ahead and above: back */
        if (s->touch->seen) {
            int px, py, u;
            touch_places(&px, &py, &u, &u, &u, &u);
            put(SPR_FINGER + on, px - h->face * 27 - 6, py - 2, -1, 3, 0);
        } else {
            pad_hint(x, y, -h->face, on);
        }
        return;
    }
    if (h->swim) jump = 0;
    if (hop) go = 0;
    int fly = swim || hop || (!jump && !h->ground && h->power == POW_DANDELION && floated < 40 && (s->lv < 0 || !s->pg->done[s->lv]));      /* never floated yet: the jump, held all the way */
    if (h->dead_t || w->goal_t || s->paused || (!go && !jump && !act && !fly)) return;
    if (fly && !swim && !hop && h->vy > 0 && !h->gliding && (t & 4)) at(SPR_PARASOL, PX(h->x) + HERO_W / 2 - 12 + h->face * 2, PX(h->y) + HERO_H - 50, h->face < 0 ? RS_SPR_HFLIP : 0);
    if (jump) {                                                 /* a wall no jump clears: the pod, or the mound, calls instead */
        int cx = ((int)(h->x >> 8) + HERO_W / 2 + h->face * CELL) >> 4, cy = h->ground ? ((int)(h->y >> 8) + HERO_H - 1) >> 4 : stand_cy;       /* seen from the ground, in a jump too */
        while (world_cell(l, cx, cy - tall) == C_GROUND) tall++;
        int front = world_cell(l, cx, cy), door = (front == C_DAYDOOR || front == C_MOONDOOR) && world_blocks(w, l, cx, cy);
        if (door) tall = 9;                                     /* only the other sky opens it */
        int up = (int)(h->x >> 8) + HERO_W / 2, shut = 0;       /* no head room to jump it, here or on top of it: only the way back is left */
        for (int k = 1; k <= tall + 1; k++) shut |= world_cell(l, up >> 4, cy - k) == C_GROUND;
        shut |= world_cell(l, cx, cy - tall - 1) == C_GROUND;
        if (tall > 4 || shut) {
            int bob = hu_bob(t, 30, 4), any = 0, grown = 0, to = (int)(h->x >> 8) - h->face * 99;
            int best = shut ? 0 : 240, n = -1;                                 /* the mound that belongs to this wall: the nearest */
            for (int i = 0; i < l->nmounds; i++) {
                int d = abs(l->mound[i].cx * CELL - (int)(h->x >> 8));
                if (d < best) best = d, n = i;
            }
            if (n >= 0 && w->plants[n].type) grown = 1, x = l->mound[n].cx * CELL + CELL / 2 - K.x;     /* it stands already: jump there */
            int near_ = 480, what = -1;                         /* a spring that is shut, a bell: nearer than a pod, it is the way */
            if (!h->seed && !grown) {
                for (int i = 0; i < l->nsprings && !door; i++) if (!(w->filled >> l->spring_pool[i] & 1) && abs(l->spring[i].x - (int)(h->x >> 8)) < near_) near_ = abs(l->spring[i].x - (int)(h->x >> 8)), what = i;
                for (int i = 0; i < l->nbells; i++) if (abs(l->bell[i].x - (int)(h->x >> 8)) < near_ && (!door || (l->bell[i].x - (int)(h->x >> 8)) * h->face < 12)) near_ = abs(l->bell[i].x - (int)(h->x >> 8)), what = 100 + i;
                for (int i = 0; i < l->npods && !door; i++) if (!w->pod_t[i] && abs(l->pod[i].x - (int)(h->x >> 8)) < near_) what = -1;
            }
            if (what >= 0) {
                const spot *p = what >= 100 ? &l->bell[what - 100] : &l->spring[what];
                any = 1, to = p->x;
                if (what >= 100) at(SPR_NODE + 1, p->x - 8, p->y - 40 + bob, 0);
                else at(SPR_DROP, p->x - 8, p->y - 40 + bob, 0);
            } else if (shut) any = 1;
            else if (grown) any = 0;
            else if (!h->seed && !door) for (int i = 0; i < l->npods; i++) if (!w->pod_t[i] && abs(l->pod[i].x - (int)(h->x >> 8)) < 480)
                any = 1, at(seed_of(l->pod_type[i]), l->pod[i].x - 8, l->pod[i].y - 46 + bob, 0), at(SPR_NODE + 1, l->pod[i].x - 8, l->pod[i].y - 26, 0);
            if (!shut && !grown && h->seed && !door) for (int i = 0; i < l->nmounds; i++) if (!w->plants[i].type && abs(l->mound[i].cx * CELL - (int)(h->x >> 8)) < 480)
                any = 1, at(seed_of(h->seed), l->mound[i].cx * CELL, l->mound[i].cy * CELL - 14 + bob, 0);
            if (any || (grown && s->touch->seen)) {             /* and the way there: back */
                if (s->touch->seen) {
                    int px, py, u;
                    touch_places(&px, &py, &u, &u, &u, &u);
                    put(SPR_FINGER + on, px + (to < (int)(h->x >> 8) ? -27 : 27) - 6, py - 2, -1, 3, 0);
                } else {
                    pad_hint(x, y - 10, to < (int)(h->x >> 8) ? -1 : 1, on);
                }
                return;
            }
            if (door) return;                                   /* no button helps here */
            if (!grown && tall > 4) {                           /* nor here: back, there was a step */
                if (s->touch->seen) {
                    int px, py, u;
                    touch_places(&px, &py, &u, &u, &u, &u);
                    put(SPR_FINGER + on, px - h->face * 27 - 6, py - 2, -1, 3, 0);
                } else {
                    pad_hint(x, y - 10, -h->face, on);
                }
                return;
            }
        } else if (tall > 2) {                                  /* a tap is too low for this one: the button stays down, and a ghost climbs as long */
            int high = t % 72, up_ = tall * CELL, over = high * 2 > up_ ? high * 2 - up_ : 0;
            on = high < 54;
            if (on && h->ground && (t & 1))                     /* every other picture: it is half there */
                at(SPR_HERO_JUMP, PX(h->x) + HERO_W / 2 - 16 + h->face * (over > 24 ? 24 : over), (cy + 1) * CELL - 31 - (over ? up_ : high * 2), h->face < 0 ? RS_SPR_HFLIP : 0);
        }
    }
    if (fly) on = 1;
    if (s->touch->seen) {
        int px, py, jx, jy, ax, ay;
        touch_places(&px, &py, &jx, &jy, &ax, &ay);
        int fx = jump || fly ? jx : act ? ax : px + 27, fy = jump || fly ? jy : act ? ay : py;
        put(SPR_FINGER + on, fx - 6, fy - 2, -1, 3, 0);
    } else {
        if (jump || fly || act) hu_glyph(jump || fly ? HU_BTN_A : HU_BTN_B, x - 8 - hu_ui_x(), y - (fly ? 24 : h->seed ? 10 : 0), on, 3);
        else pad_hint(x, y - (h->seed ? 10 : 0), 1, on);
    }
}

static void buttons(const scene *s, const world *w)
{
    int px, py, jx, jy, ax, ay;
    const touchpad *t = s->touch;
    if (!t->seen && !ht_narrow()) return;
    touch_places(&px, &py, &jx, &jy, &ax, &ay);
    put(SPR_BUTTON, px - 27 - 24, py - 24, t->dir < 0 ? 7 : 6, 3, RS_SPR_HFLIP);
    put(SPR_BUTTON, px + 27 - 24, py - 24, t->dir > 0 ? 7 : 6, 3, 0);
    put(SPR_BUTTON + 1, jx - 24, jy - 24, t->jump ? 7 : 6, 3, 0);
    if (w->h.power == POW_WATER) put(SPR_BUTTON + 2, ax - 24, ay - 24, t->act ? 7 : 6, 3, 0);
}

static void title(const scene *s)
{
    int first = shown != ST_TITLE;
    static const ht_title tc = {"RUN", 1, HT_ROW_SLOTS, 0, NULL, 1};
    ht_title_out o;
    if (!ht_narrow()) {
        if (first) hu_logo("TAPIR TRAIL", title_ramps, 2, 2, 0);
        hu_title_draw(s->st_t, 0);
        hu_title_sprites(s->st_t, NULL, NULL);
        return;
    }
    if (first) ht_logo("TAPIR TRAIL", title_ramps, 2, HT_ROW_LOGO, 0);
    ht_title_draw(&tc, s->st_t, 0, &o);
    ht_title_sprites(&tc, &o, s->st_t, NULL, NULL);
}

/* go on: the A button, or a finger once the screen was touched */
static void go_on(const scene *s, int y, int t)
{
    if (s->touch->seen) put(SPR_FINGER + (t / 20 & 1), 152 + hu_ui_x(), y, -1, 3, 0);
    else hu_glyph(HU_BTN_A, 152, y, t / 20 & 1, 3);
}


static void map_panel(const scene *s, const level *l, int t)
{
    const progress *g = s->pg;
    int at_ = s->map->at + s->map->world * WORLD_LEVELS, dy = ht_pin_dy(HT_PIN_PANEL), x = hu_ui_x();
    char b[16];
    if (shown != ST_MAP || shown_a != at_) {
        hu_clear();
        hu_panel(8, 4, 24, 7);
        hu_big(hu_center(PLACE[at_], 1), 5, PLACE[at_], HU_BIG_BANNER);
        if (g->done[at_]) {
            clock_text(b, sizeof b, g->best[at_]);
            hu_box_text(at_ % WORLD_LEVELS < WORLD_LEVELS - 1 ? 20 : 17, 8, b);
        }
        shown_a = at_;
    }
    if (g->done[at_]) for (int i = 0; i < CALVES && at_ % WORLD_LEVELS < WORLD_LEVELS - 1; i++) spr(SPR_CALFICON + (g->calves[at_] >> i & 1), x + 104 + i * 17, 60 + dy, 3, 0, -1);
    else go_on(s, 60 + dy, t);                                  /* (no calf hides where a boss lives) */
    (void)l;
}

static void clear_panel(const scene *s, const world *w, const level *l, int slide)
{
    int x = hu_ui_x(), dy = ht_pin_dy(HT_PIN_PANEL) + slide, last = l->boss, t = s->st_t;
    char a[24];
    if (shown != ST_CLEAR) {
        hu_clear();
        if (ht_narrow()) ht_banner(4, last ? "GREEN AGAIN!" : "IN BLOOM!");
        else hu_banner(4, last ? "GREEN AGAIN!" : "IN BLOOM!");
        hu_panel(11, 9, 18, 9);
        clock_text(a, sizeof a, (uint32_t)w->t);
        hu_box_text(15, 14, a);
        if (s->new_best) hu_box_text(22, 14, "BEST!");
        snprintf(a, sizeof a, "%d/%d", w->drops, l->ndrops + l->ngourds * 5);
        hu_box_text(17, 16, a);
    }
    int n = 0;
    for (int i = 0; i < CALVES; i++) {
        if (!l->calf_set[i]) continue;
        int got = w->calf_got >> i & 1, pop = t - 14 - n * 10;
        if (got && pop > 0) spr(SPR_CALF + (pop < 20 ? 3 : (t / 24 + i) & 1), x + 112 + i * 34, 84 + dy - (pop < 16 ? pop * (16 - pop) / 5 : 0), 3, 0, -1);
        else spr(SPR_CALFICON, x + 116 + i * 34, 84 + dy, 3, 0, -1);
        n++;
    }
    if (l->boss) for (int i = 0; i < BOSS_HP; i++) if (t > 14 + i * 10) spr(SPR_NODE + 2, x + 118 + i * 34, 84 + dy + hu_bob(t + i * 12, 40, 1), 3, 0, -1);
    spr(SPR_DROP, x + 118, 122 + dy, 3, 0, -1);
    if (t >= CLEAR_LOCK) go_on(s, 148 + dy, t);
}

/* ---- the whole picture ------------------------------------------------------------------------------------------------------------------------------------ */
static void end_panel(const scene *s, int t)
{
    if (shown != ST_END) hu_clear(), shown_a = 0;
    if (rest_t && t - rest_t > 90 && !shown_a) {
        if (ht_narrow()) ht_banner(4, "THE END");
        else hu_banner(4, "THE END");
        shown_a = 1;
    }
}
/* every calf it found walks behind it; the husks' old ones stand there in flower */
static void draw_end(const level *l, const world *w, const scene *s, int t)
{
    const hero *h = &w->h;
    int hx = PX(h->x) + HERO_W / 2, base = PX(h->y) + HERO_H, home = l->goal.x - 60, past = 0;
    if (hx >= l->goal.x - 48) {
        if (!rest_t) rest_t = t;
        past = (t - rest_t) * 5 / 4;
    } else {
        rest_t = 0;
    }
    static const uint8_t slot[WORLDS] = {2, 3, 4, 6, 7};        /* here all worlds' bosses stand in a row: the white and the touch buttons lend their colours */
    if (s->st_t % 32 < 2) for (int i = 1; i < WORLDS; i++) rs_pal_load(RS_PAL_OBJ(slot[i]), tt_world_pal + i * 16, 16);
    draw_tapir(h, hx, base, t, rest_t > 0);
    for (int i = 0; i < s->calves; i++) {                       /* they go on, round the tree, and settle in the grass there */
        int x = hx - 24 - i * 17 + past, seat = home + 40 + (i * 53) % 230, sit = x >= seat && rest_t;
        at(sit ? SPR_CALF + ((t + i * 40) % 120 < 8) : SPR_CALF + 2 + ((x >> 3) & 1), (sit ? seat : x) - 12, base - 15 - (sit ? (i & 3) * 0 : (x >> 2 & 3) == 1), RS_SPR_HFLIP);
    }
    for (int i = 0; i < l->nchecks && i < WORLDS; i++) healed(i, l->check[i].x, l->check[i].y, 1, t + i * 30, i ? slot[i] : -1);
    at(SPR_TREE + 1, l->goal.x - 32, l->goal.y - 63, 0);
    if (s->st_t < 1100) for (int k = 0; k < (s->st_t < 900 ? 2 : 1); k++) {      /* the rain at last, down to the grass: MAX_BITS live too short to fall all the way, so they begin at any height */
        int y = rnd(base - K.y) - 60, x = rnd(rs_screen_width() + 100) - 20;
        add(P_WATER, K.x + x, K.y + y, -110, 1300, (base - K.y - y) / 5 < 40 ? (base - K.y - y) / 5 : 40, 8);
    }
    else if (t % 9 == 0) {
        int y = rnd((base - K.y) * 3 / 4) - 4, x = rnd(rs_screen_width() + 60), kind = P_PETAL + rnd(3);
        add(kind, K.x + x, K.y + y, -60, 60, 200, 4);
    }
}

static void draw_map(const level *l, const scene *s, int t)
{
    const progress *g = s->pg;
    const map_state *m = s->map;
    hero h;
    memset(&h, 0, sizeof h);
    h.ground = 1, h.petals = PETALS;
    int walk = m->at != m->to || m->x != l->check[m->at].x * SUB;
    h.vx = (int16_t)(walk ? 400 : 0);
    h.face = (int8_t)(m->to < m->at || (m->to == m->at && m->x > l->check[m->at].x * SUB) ? -1 : 1);
    h.run_d = (uint16_t)m->x;
    draw_tapir(&h, PX(m->x), PX(m->y), t, 0);
    int base = m->world * WORLD_LEVELS;
    if (m->more && (t / 24 & 1)) spr(SPR_FINGER, view_x1() - 20, K.h / 2 + 10, 3, 0, -1);       /* the world goes on there */
    for (int i = 0; i < l->nchecks; i++) {
        int x = l->check[i].x, y = l->check[i].y, open = i <= m->opened;
        if (i == WORLD_LEVELS - 1) {                            /* the old burdock sleeps there, or flowers */
            healed(m->world, x, y, g->done[base + i], t, -1);
            continue;
        }
        if (open) at(SPR_SAPLING + (g->done[base + i] != 0), x - 42, y - 40, 0);       /* a young tree a level: bare, green once done */
        else at(SPR_NODE, x - 8, y - 15, 0);
    }
}

void draw_frame(const level *l, const world *w, const view *v, const scene *s)
{
    int play = s->st == ST_PLAY || s->st == ST_CLEAR, k = awake > 256 ? 256 : awake, t = anim;
    if (s->st == ST_MAP) for (int i = k = 0; i < WORLD_LEVELS; i++) k += s->pg->done[s->map->world * WORLD_LEVELS + i] ? 256 / WORLD_LEVELS + 1 : 0;
    if (s->st == ST_END) k = s->st_t / 3;
    if (k > 256) k = 256;
    K.h = view_h(play);
    K.x = PX(v->x) - hu_shake_x(), K.y = PX(v->y) - hu_shake_y();
    if (theme != (l->theme < THEMES ? l->theme : 0)) theme = l->theme, theme_load();

    /* the land */
    int was = 0, solid = 0;                                     /* full from side to side: the row two above, the row above */
    r_y = K.y & (CELL - 1);
    memset(r_earth, 0, sizeof r_earth);
    for (int cy = (K.y >> 4) - 1; cy <= ((K.y + K.h) >> 4) + 1; cy++) {
        int all = 1;
        for (int cx = (K.x >> 4) - 1; cx <= (K.x + rs_screen_width()) >> 4; cx++) {
            if (cy <= (K.y + K.h) >> 4) put_cell(l, w, cx, cy);
            all = all && full(l, cx, cy);
        }
        int row = cy - 1 - (K.y >> 4);                          /* its own edges are open to nothing: earth all over */
        if (row >= 0 && row < (int)sizeof r_earth) r_earth[row] = (uint8_t)(was && solid && all);
        was = solid, solid = all;
    }
    int hz = K.h / 2 - 60, drift = (PX(v->y) - (l->h * CELL - K.h)) / 8, pm = map_w() * 8 - 1;
    if (drift < -60) drift = -60;
    rs_bg_scroll(RS_BG2, K.x & pm, K.y & 1023);
    r_mid = hz + 56 - drift, r_far = hz - drift / 2;
    rs_bg_scroll(RS_BG3, (K.x / 3) & pm, -r_mid & 1023);
    rs_bg_scroll(RS_BG4, (K.x / 8) & pm, -r_far & 1023);
    colours(k);
    r_sky = hz + 90;
    r_deck = play && ht_narrow() ? K.h : 0;
    r_pin = s->st == ST_TITLE ? HT_PIN_TITLE : s->st == ST_PLAY ? HT_PIN_OFF : HT_PIN_PANEL;
    int slide = s->st == ST_CLEAR ? hu_slide_in(s->st_t, 20, 200) : 0;
    r_ui = -hu_ui_x();
    r_uiy = -slide;
    rs_bg_scroll(RS_BG1, r_ui, r_uiy);
    ht_pin(r_pin);
    rs_math(ht_narrow() || !s->touch->seen || s->st != ST_PLAY ? RS_MATH_OFF : RS_MATH_ADD | RS_MATH_HALF, RS_MATH_OBJ, 0);

    /* the sprites, front to back */
    rs_oam_clear();
    pictures++;
    if (s->st == ST_PLAY) {
        if (shown != ST_PLAY) hu_clear();
        if (!w->goal_t) hints(w, l, s, t);
        hud(w, l, t);
        buttons(s, w);
    } else if (s->st == ST_CLEAR) {
        clear_panel(s, w, l, slide);
    } else if (s->st == ST_TITLE) {
        if (shown != ST_TITLE) hu_clear();
        title(s);
    } else if (s->st == ST_END) {
        end_panel(s, t);
    } else {
        map_panel(s, l, t);
    }
    if (play && r_deck && shown != s->st) deck();
    shown = s->st;
    for (int i = 0; i < MAX_BITS; i++)
        if (bits[i].t && (bits[i].t > 8 || (bits[i].t & 1))) at(SPR_BIT + bits[i].kind + (bits[i].kind == P_SPARK && bits[i].t < 6), PX(bits[i].x) - 4, PX(bits[i].y) - 4, 0);
    if (s->st == ST_MAP) {
        draw_map(l, s, t);
    } else if (s->st == ST_END) {
        draw_end(l, w, s, t);
    } else {
        const hero *h = &w->h;
        if (h->dead_t < 26 || (h->dead_t & 2)) draw_tapir(h, PX(h->x) + HERO_W / 2, PX(h->y) + HERO_H, t, w->goal_t > 24);
        if (l->chase || l->climb) draw_dust(l, w, t);
        if (l->boss) draw_boss(l, w, t);
        draw_things(l, w, t);
    }
    hu_pause(s->paused, 13);
    if (s->paused && shown_b != 1) {
        hu_panel(9, 17, 9, 3), hu_box_text(11, 18, s->touch->seen ? " MAP" : "B MAP");
        hu_panel(22, 17, 9, 3), hu_box_text(23, 18, s->touch->seen ? " PLAY" : "A PLAY");
    } else if (!s->paused && shown_b == 1 && s->st == ST_PLAY) {
        hu_clear_rows(17, 3);
    }
    shown_b = s->paused;
    if (s->fade) rs_brightness(15 - s->fade * 15 / FADE_T);
}

/* ---- save states (main.c) ----------------------------------------------------------------------------------------------------------------------------------------- */
/* after a state: 1 when it came from a screen of another shape (the camera starts again then) */
int draw_state_loaded(void)
{
    int shape = ht_shape_reset();
    if (!shape && rs_bg_map_w(RS_BG2) == map_w()) return 0;
    maps_setup();
    theme_load();
    return 1;
}

#define S(v) rs_state_var("draw." #v, &(v), sizeof(v))
void draw_state(void)
{
    S(green); S(opened); S(bits); S(bit_next); S(theme); S(shown); S(shown_a); S(shown_b); S(awake); S(bounce_t); S(flash_t); S(anim); S(dice); S(floated); S(stand_cy); S(dark); S(dark_shown); S(waking); S(rest_t); S(swum);
    S(own); S(slot); S(used_at); S(pictures); S(K);             /* K: what flies is placed by the last picture's window */
    RS_STATE_RASTER(raster);
}
#undef S
