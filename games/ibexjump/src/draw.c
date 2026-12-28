/*
 * Ibex Ski Jump: video. A hill seen from the side, the camera on the ibex (DESIGN.md "Screen and layers"):
 *   BG1 the UI (the house kit; off in a run), BG2 the hill's snow: a picture that depends on the distance from the hill's
 *   edge alone; the raster lines it up, line by line, with the point where the hill crosses the line, so that any hill is
 *   drawn by the pixel (window 1 on screens wider than the picture's empty side; the gorge is cut out by window 2); BG3 what stands behind this hill, BG4 the peaks, the backdrop the sky;
 *   sprites: the ibex (OBJ 0, 1, 4, 5) and the rival (7), loaded from the cartridge as they are needed, the props (2), the
 *   trees (6), the kit's (3).
 * Each hill has its light, and another one in the next round of the tour.
 * Widescreen: the 320-px stage is centred, more hill on both sides. A phone held upright: a zoomed screen of 500 lines, more
 * hill below, the HUD in rows at the screen's top.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/ibexjump/LICENSE.
 */
#include "game.h"
#include "assets.h"
#include "house_ui.h"
#define HT_PIN_SLIDES 1          /* the panel slides in once and whole on an upright phone */
#include "house_tall.h"
#include <stdlib.h>
#include <string.h>

/* the title logo: one 3-shade ramp per word (light, mid, dark) */
static const rs_color title_ramps[3][3] = {
    {RS_RGB8(255, 232, 176), RS_RGB8(240, 176, 92), RS_RGB8(180, 104, 60)},
    {RS_RGB8(255, 255, 255), RS_RGB8(206, 230, 255), RS_RGB8(124, 172, 232)},
    {RS_RGB8(255, 255, 255), RS_RGB8(206, 230, 255), RS_RGB8(124, 172, 232)}};

/* a hill's light: the sky at the top and at the horizon, the tint of the snow and of all behind it (256: as drawn), how far
 * the peaks fade into the horizon, stars, flakes in the air */
typedef struct light { int16_t top[3], low[3], tint[3], haze, stars, flakes; } light;
#define TITLE_LIGHT (HILLS * 2)
static const light LIGHTS[HILLS * 2 + 1] = {
    {{60, 142, 226}, {204, 234, 250}, {256, 256, 256}, 96, 0, 0},               /* the meadow: a clear morning */
    {{118, 152, 190}, {212, 226, 238}, {236, 244, 250}, 150, 0, 22},            /* the forest: it snows */
    {{16, 20, 66}, {74, 84, 164}, {170, 186, 246}, 120, 20, 6},                 /* the village: night */
    {{22, 98, 200}, {172, 230, 250}, {244, 254, 262}, 90, 0, 10},               /* the glacier: noon, thin air */
    {{106, 112, 196}, {255, 204, 164}, {268, 246, 232}, 120, 0, 8},             /* the gorge: a golden evening */
    {{52, 40, 122}, {250, 150, 150}, {262, 226, 240}, 130, 8, 8},               /* the giant: above the clouds, dusk */
    {{96, 84, 180}, {255, 184, 170}, {266, 228, 232}, 130, 0, 8},               /* the next round: the meadow at sunset, */
    {{12, 22, 62}, {60, 92, 150}, {160, 188, 236}, 130, 14, 26},                /* the forest by night, */
    {{120, 146, 214}, {255, 214, 190}, {262, 240, 236}, 120, 0, 14},            /* the village at dawn, */
    {{14, 16, 60}, {56, 120, 150}, {168, 206, 240}, 110, 22, 12},               /* the glacier under the stars, */
    {{52, 128, 210}, {214, 236, 248}, {250, 254, 256}, 110, 0, 22},             /* the gorge in the snow, */
    {{8, 10, 40}, {66, 60, 140}, {172, 176, 236}, 120, 26, 10},                 /* the giant at midnight */
    {{14, 18, 62}, {74, 84, 164}, {176, 190, 248}, 120, 20, 0}};
/* how far below the peaks' top the hills in front of them begin, px */
static const int8_t FAR_UP[HILLS] = {34, 50, 38, 20, 30, 14};

#define ABOVE       150         /* a phone held upright: the lines above the 240 of the stage (a multiple of 8) */
#define IBEX_X      108         /* where the camera keeps the ibex, stage px */
#define IBEX_Y      96
#define LINES       RS_SCREEN_H_MAX
#define HERO_TILES  36
#define RIVAL_TILES 12
#define POPS        4

typedef struct pop { int n, x, y, t; } pop;     /* +n, world px */

static int shown_state = -1, shown_best = -1;
static int shown_hill = -1, shown_light = -1;   /* what is in the video memory */
static int hero_id = -1, rival_id = -1;
static int cam_x, cam_y;                        /* the world px at the stage's corner */
static int aim_x, aim_y, off_x, off_y;          /* where the camera wants to be; what is left of its last leap */
static int mid_y, far_y, snow_on;               /* the raster's: the layers' lines, */
static int snow_win;                            /* ... a screen wider than the picture's empty side */
static int gap_x0, gap_x1;                      /* ... the gorge, stage x */
static int16_t edge[LINES + 1];                 /* ... where the hill crosses each line (stage x); [0]: the line above the screen */
static int sky_top[3], sky_low[3], fill;        /* ... the sky */
static int anim;                                /* frames: the picture's own time */
static int32_t drift;                           /* how far the wind has carried the flakes, Q8 */
static int wind_x;                              /* the wind's cloud: its place, stage x Q4 */
static pop pops[POPS];
static int pop_next;
static int slots_x[MAX_PLAYERS], slots_y;       /* the title's places (draw_title_pick) */

static int tall(void) { return rs_screen_height() > RS_SCREEN_H; }
static int clamp(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

/* ---- the light and the layers --------------------------------------------------------------------------------------------- */
static rs_color tinted(rs_color c, const int16_t t[3])
{
    int v[3] = {c & 31, (c >> 5) & 31, (c >> 10) & 31};
    for (int k = 0; k < 3; k++) v[k] = clamp((v[k] * t[k] + 128) / 256, 0, 31);
    return RS_RGB(v[0], v[1], v[2]);
}

static void set_light(int id, int hill)
{
    const light *l = &LIGHTS[id];
    rs_color low = RS_RGB8(l->low[0], l->low[1], l->low[2]);
    if (id == shown_light) return;
    shown_light = id;
    for (int i = 0; i < 3; i++) sky_top[i] = l->top[i], sky_low[i] = l->low[i];
    int night = l->tint[0] < 200;                       /* (the village is drawn in its night colours) */
    static const int16_t plain[3] = {256, 256, 256}, dawn[3] = {420, 380, 300};
    const int16_t *mt = hill == 2 ? (night ? plain : dawn) : l->tint;
    static const int16_t dim[3] = {140, 150, 190};      /* the title's texts stand on its roofs */
    if (id == TITLE_LIGHT) mt = dim;
    for (int i = 1; i < 16; i++) {
        rs_color c = gm_mid[hill].pal[i];
        rs_pal_set(PAL_SNOW * 16 + i, tinted(gm_snow_pal[i], l->tint));
        rs_pal_set(PAL_MID * 16 + i, tinted(c, hill == 2 && (c & 31) > (c >> 10) + 6 ? plain : mt));      /* (lit windows) */
        rs_pal_set(PAL_FAR * 16 + i, hu_lerp_color(tinted(gm_far_pal[i], l->tint), low, l->haze));
    }
    fill = tinted(gm_mid[hill].fill, mt);
}

static void load_hill(int hill)
{
    if (hill == shown_hill) return;
    const gm_mid_def *m = &gm_mid[hill];
    shown_hill = hill;
    shown_light = -1;
    rs_tiles_load(VR_BG3, m->tiles, m->count);
    for (int y = 0; y < 32; y++) {
        int from = y < MID_H / 8 ? y : MID_H / 8 - 4 + (y - MID_H / 8) % 4;     /* (below it: its last rows go on) */
        for (int x = 0; x < 32; x++) rs_bg_put(RS_BG3, x, y, m->map[from * 32 + x]);
    }
}

static void raster(int line, void *user)
{
    int top = rs_screen_top(), i = line - top, h = mid_y + 64 - top, k = i * 256 / (h > 1 ? h : 1), c[3];
    (void)user;
    if (line >= mid_y + 64) rs_pal_set(0, (rs_color)fill);
    else {
        k = k > 256 ? 256 : k;
        for (int n = 0; n < 3; n++) c[n] = (sky_top[n] * (256 - k) + sky_low[n] * k) / 256 + ((line & 4) ? 2 : 0);
        rs_pal_set(0, RS_RGB8(c[0] > 255 ? 255 : c[0], c[1] > 255 ? 255 : c[1], c[2] > 255 ? 255 : c[2]));
    }
    if (tall() && shown_state == ST_OVER) rs_bg_enable(RS_BG1, ht_pin_line(HT_PIN_PANEL, line));  /* (the panel slides in: once, not twice) */
    int x = snow_on ? edge[i + 1] : -9999, all = x >= rs_screen_right() && gap_x1 <= gap_x0;
    rs_bg_enable(RS_BG4, !all && line >= far_y && line < far_y + FAR_H);
    rs_bg_enable(RS_BG3, !all && line >= mid_y && line < mid_y + 256);
    rs_bg_enable(RS_BG2, x > rs_screen_left());
    if (x <= rs_screen_left()) return;
    /* the picture's band with an outline as long as the hill is flat here; deep in the hill the one that is all snow */
    static const uint8_t rim[] = SNOW_RIMS;
    int e = edge[i], n = 0;
    if (e - rs_screen_right() > 126) n = (int)sizeof rim;
    else while (n < (int)sizeof rim - 1 && rim[n] < x - e) n++;
    if (snow_win) rs_window(0, rs_screen_left(), x);
    rs_bg_scroll(RS_BG2, SNOW_EDGE - e, n * 32 + ((cam_y + line) & 31) - line);
}

/* where the hill crosses each line of the screen: the snow is all that is left of it (the hills only go down) */
static void find_edge(const hill *h)
{
    int top = rs_screen_top(), n = rs_screen_height(), x = rs_screen_left(), end = rs_screen_right() + 320;
    for (int i = 0; i <= n; i++) {
        int y = cam_y + top + i - 1;
        while (x < end && hill_y(h, x + cam_x) <= y) x++;
        edge[i] = (int16_t)x;
    }
}

static void maps_setup(void)
{
    rs_bg_setup(RS_BG1, rs_screen_width() > 512 ? 128 : 64, 64, VR_BG1);    /* (64 rows: the panels slide in) */
    rs_bg_setup(RS_BG2, 128, 32, VR_BG2);
    rs_bg_setup(RS_BG3, 32, 32, VR_BG3);
    rs_bg_setup(RS_BG4, 32, 32, VR_BG4);
    for (int y = 0; y < 32; y++) {
        for (int x = 0; x < 128; x++) rs_bg_put(RS_BG2, x, y, gm_snow_map[y * 128 + x]);
        for (int x = 0; x < 32; x++) rs_bg_put(RS_BG4, x, y, gm_far_map[(y < FAR_H / 8 ? y : FAR_H / 8 - 1) * 32 + x]);
    }
    for (int l = 0; l < RS_BG_COUNT; l++) rs_bg_enable(l, 1);
    snow_win = rs_screen_width() > 1024 - SNOW_EDGE;
    shown_hill = -1;
}

void draw_init(void)
{
    rs_screen_origin(rs_screen_margin());               /* widescreen: the 320-px stage centred */
    if (tall()) {
        int extra = rs_screen_height() - RS_SCREEN_H;   /* a shorter phone: fewer lines, the ibex keeps its place */
        rs_screen_origin_v(extra * ABOVE / (ZOOM_H - RS_SCREEN_H) & ~7);
    }
    hu_config hc = hu_defaults();       /* BG1 at VRAM 0, the kit at 0 on palette 0, the logo at 320 on palette 5 */
    hc.obj_tile = KIT_OBJ_TILE;         /* the kit sprites after the game's */
    hc.obj_vram = VR_OBJ;
    hc.obj_pal = 3;
    hu_init(&hc);
    rs_tiles_load(VR_BG2, gm_snow_tiles, gm_snow_tile_count);
    rs_tiles_load(VR_BG4, gm_far_tiles, gm_far_tile_count);
    maps_setup();
    rs_obj_base(VR_OBJ);
    rs_tiles_load(VR_OBJ + SLOTS_END, gm_obj_tiles, gm_obj_tile_count);
    rs_pal_load(RS_PAL_OBJ(0), gm_obj_pals, 48);        /* (the kit loaded OBJ 3) */
    rs_pal_load(RS_PAL_OBJ(4), gm_obj_pals + 64, 64);
    for (int i = 0; i < POPS; i++) pops[i].t = 99;
    rs_raster(raster, NULL);
}

#define SPRITES_MAX 104         /* ... of the game's; the rest is for the kit's (128 in all) */
static int drawn;               /* in this frame */

/* ---- sprites ----------------------------------------------------------------------------------------------------------------- */
static void put(int tile, int w, int h, int x, int y, int prio, int pal, int flags)
{
    if (x <= rs_screen_left() - w || x >= rs_screen_right() || y <= rs_screen_top() - h || y >= rs_screen_bottom()) return;
    if (drawn >= SPRITES_MAX) return;                   /* (front to back: the last flakes and trees go without) */
    drawn++;
    rs_spr(x, y, tile, w, h, pal, prio, flags);
}
static void spr(int id, int x, int y, int prio, int pal, int flags)
{
    const gm_sprite_def *d = &gm_spr[id];
    put(d->tile, d->w, d->h, x, y, prio, pal >= 0 ? pal : d->pal, flags);
}
/* ... at a place of the world */
static void wspr(int id, int x, int y, int prio, int flags) { spr(id, x - cam_x, y - cam_y, prio, -1, flags); }

static int player_pal(int p) { return p ? hu_player_pal(p) : 0; }

/* one picture of the ibex is in the sprite memory, and one of the rival: the one that shows */
static void hero(int id, int x, int y, int prio, int pal)
{
    if (id != hero_id) rs_tiles_load(VR_OBJ + SLOT_HERO, gm_rom_tiles + gm_spr[id].tile * RS_TILE_BYTES, HERO_TILES);
    hero_id = id;
    put(SLOT_HERO, 48, 48, x, y, prio, pal, 0);
}
/* ... with its boots at x, y */
static void hero_feet(int id, int x, int y, int prio, int pal)
{
    const int8_t *f = gm_feet[id - SPR_IBEX_FLY];
    hero(id, x - f[0], y - f[1], prio, pal);
}
static void rival(int who, int up, int x, int y, int prio)
{
    int id = SPR_RIVAL + who * 2 + up;
    if (id != rival_id) rs_tiles_load(VR_OBJ + SLOT_RIVAL, gm_rom_tiles + gm_spr[id].tile * RS_TILE_BYTES, RIVAL_TILES);
    rival_id = id;
    put(SLOT_RIVAL, 24, 32, x - 12, y - 31, prio, gm_spr[id].pal, 0);
}

/* small gold digits from x on; plus: a + before, metres: an M after. Returns the px they take */
static int digits(int n, int x, int y, int plus, int metres)
{
    int x0 = x, d = n > 999 ? 1000 : n > 99 ? 100 : n > 9 ? 10 : 1;
    if (plus) spr(SPR_NUM, x, y, 3, -1, 0), x += 7;
    for (; d; d /= 10) spr(SPR_NUM + 1 + n / d % 10, x, y, 3, -1, 0), x += 7;
    if (metres) spr(SPR_NUM + 11, x + 1, y, 3, -1, 0), x += 8;
    return x - x0;
}
/* red: - n M, around cx: the metres that are missing; 0 M: a fall has none */
static void missing(int n, int cx, int y)
{
    int d = n > 99 ? 100 : n > 9 ? 10 : 1, x = cx - (n > 99 ? 19 : n > 9 ? 15 : n ? 12 : 8);
    if (n) spr(SPR_BAD, x, y, 3, -1, 0), x += 8;
    for (; d; d /= 10, x += 7) spr(SPR_BAD + 1 + n / d % 10, x, y, 3, -1, 0);
    spr(SPR_BAD + 11, x + 1, y, 3, -1, 0);
}
static int digits_w(int n, int more) { return (more + (n > 999 ? 4 : n > 99 ? 3 : n > 9 ? 2 : 1)) * 7; }

/* a number that belongs to a place, 0 .. 255 */
static int chance(int a, int b)
{
    uint32_t v = (uint32_t)a * 2654435761u ^ (uint32_t)b * 2246822519u;
    v ^= v >> 15; v *= 3266489917u; v ^= v >> 13;
    return (int)(v & 255);
}

/* one player: the last jump was short of the flag: the end */
static int lost(const world *w) { return w->players == 1 && w->phase >= PH_SLIDE && !w->beat; }

static int degrees(int slope) { return slope * 57 / 256 - (slope * slope >> 13); }

/* ---- the hill's furniture ------------------------------------------------------------------------------------------------------ */
static void draw_flags(const world *w, const hill *h)
{
    for (int i = 0; i < 3; i++) {                       /* the three beats before the lip */
        int x = h->mark_x[i], on = w->phase > PH_RUN || (w->phase == PH_RUN && h->run_t - w->ph_t <= (3 - i) * BEAT);
        int up = on && w->phase == PH_RUN && h->run_t - w->ph_t > (3 - i) * BEAT - 8 ? 3 : 0;
        wspr(on ? SPR_FLAGON : SPR_FLAGOFF, x - 3, hill_y(h, x) - 13 - up, 1, 0);
    }
    int go = w->phase > PH_RUN, up = w->phase == PH_AIR && w->ph_t < 8 ? 3 : 0;          /* ... and the fourth: the lip */
    wspr(go ? SPR_FLAGON : SPR_FLAGOFF, h->lip - 6, h->lip_y - 17 - up, 1, 0);
    wspr(SPR_LIP, h->lip - 23, h->lip_y - 5, 2, 0);
    wspr(SPR_HUT, -35, hill_y(h, -6) - 36, 1, 0);
}

/* the marks on the snow: the rival's flag with the rival next to it, the longest jump ever, a post every ten metres */
static void draw_marks(const world *w, const hill *h)
{
    int f = (anim / 10) & 1, seen = w->phase == PH_AIR ? w->j.x / Q12_ONE : 0;
    if (w->mark) {
        int x = h->lip + PX_OF(w->mark), y = hill_y(h, x), won = w->phase >= PH_SLIDE && w->beat;
        int cheer = w->phase >= PH_SLIDE && !w->beat, wow = w->phase == PH_AIR && seen > x - 90;
        wspr(SPR_BANNER + f, x - 3, y - 29, 1, 0);
        if (w->players == 1)
            rival(w->hill, cheer ? (anim / 9) & 1 : wow || (won && w->ph_t < 30), x + 21 - cam_x, hill_y(h, x + 21) + 3 - (cheer && (anim / 9) & 1 ? 4 : 0) - cam_y, 1);
    }
    if (w->record[w->hill] && !(lost(w) && w->record[w->hill] == w->metres)) {           /* (no gold flag for a jump that lost) */
        int x = h->lip + PX_OF(w->record[w->hill]);
        wspr(SPR_GOLD + f, x - 3, hill_y(h, x) - 29, 1, 0);
    }
    for (int m = 10; m < 400; m += 10) {
        int x = h->lip + PX_OF(m), sx = x - cam_x;
        if (sx < rs_screen_left() - 8) continue;
        if (sx > rs_screen_right() + 8) break;
        if (x > h->gap0 - 6 && x < h->gap1 + 4) continue;
        wspr(SPR_POST + (m % 50 == 0), x - 4, hill_y(h, x) - 13, 1, 0);
    }
}

static void draw_gorge(const hill *h)
{
    if (!h->gap1) return;
    for (int s = 0; s < 2; s++) {
        int x = s ? h->gap1 - 6 : h->gap0 - 2, y = hill_y(h, s ? h->gap1 : h->gap0) + 1, n = 0;
        if (x - cam_x < rs_screen_left() - 8 || x - cam_x > rs_screen_right()) continue;
        for (; y - cam_y < rs_screen_bottom(); y += 32) wspr(SPR_WALL + (n++ & 1), x, y, 2, s ? RS_SPR_HFLIP : 0);
    }
}

/* trees and rocks: at the hill's edge, and on the near side of the mountain; the public by the outrun */
static void draw_trees(const world *w, const hill *h)
{
    static const struct { uint8_t edge, near, rocks, snowy; } wood[HILLS] = {
        {46, 66, 20, 40}, {130, 140, 10, 150}, {40, 56, 10, 128}, {0, 30, 255, 0}, {56, 66, 110, 90}, {0, 36, 255, 0}};
    int L = rs_screen_left(), R = rs_screen_right(), T = rs_screen_top(), B = rs_screen_bottom(), id = w->hill;
    int flat = h->lip + PX_OF(hill_defs[id].k) + 40;
    for (int c = (cam_x + L) / 26 - 2; c <= (cam_x + R) / 26 + 1; c++) {
        int v = chance(c, id + 7), x = c * 26 + v % 14, y = hill_y(h, x);
        if (y - cam_y > B + 40 || (x > -44 && x < 12) || (x > h->lip - 40 && x < h->lip + 30)) continue;
        if (h->gap1 && x > h->gap0 - 20 && x < h->gap1 + 20) continue;
        if (x > flat && x < flat + 230) {               /* the public */
            int up = w->phase == PH_SLIDE && w->beat && (anim / 8 + c) & 1;
            wspr(SPR_SHEEP + up, x - 8, y - 14, 1, v & 1 ? RS_SPR_HFLIP : 0);
            continue;
        }
        if (v >= wood[id].edge) continue;
        if (v & 1 || id == 0) wspr(SPR_FIR + (chance(c, 3) < wood[id].snowy), x - 12, y - 35, 1, 0);
        else wspr(SPR_BUSH, x - 8, y - 20, 1, 0);
    }
    for (int cy = (cam_y + T) / 48 - 1; cy <= (cam_y + B) / 48 + 1; cy++)
        for (int cx = (cam_x + L) / 46 - 1; cx <= (cam_x + R) / 46 + 1; cx++) {
            int v = chance(cx * 3 + 1, cy * 5 + id), x = cx * 46 + v % 23, y = cy * 48 + chance(cy, cx) % 24;
            if (y - hill_y(h, x) < 52) continue;
            if (h->gap1 && x > h->gap0 - 24 && x < h->gap1 + 24) continue;
            if (v < wood[id].near) {
                if (chance(cx, cy + 9) < wood[id].rocks) wspr(SPR_ROCK + (v & 1), x - 8, y - 14, 2, 0);
                else wspr(SPR_FIR + (chance(cx, cy) < wood[id].snowy), x - 12, y - 38, 2, 0);
            } else if (v > 190) wspr(SPR_DRIFT + (v & 1), x - 16, y - 6, 2, v & 2 ? RS_SPR_HFLIP : 0);
        }
}

/* the air that rises: smoke, or snow blown up out of the gorge */
static void draw_updraft(const world *w, const hill *h)
{
    const hill_def *d = &hill_defs[w->hill];
    if (!d->up) return;
    int x0 = h->lip + PX_OF(d->up_at), n = PX_OF(d->up_w), y0 = hill_y(h, x0 + n / 2) + (d->gap_w ? 60 : 0);
    int k = n > 90 ? 9 : 6;
    for (int i = 0; i < k; i++) {
        int q = (anim * 3 / 2 + i * 150 / k) % 150;
        wspr(SPR_SMOKE + ((anim / 12 + i) & 1), x0 + (i * 37 + chance(i, w->hill)) % (n - 8) - 4 + hu_bob(anim + i * 9, 60, 3), y0 - q, 1, 0);
    }
    if (!d->gap_w) wspr(SPR_ROCK, x0 + n / 2 - 8, y0 - 12, 1, 0);
}

/* ---- the wind ------------------------------------------------------------------------------------------------------------------------ */
/* a cloud that blows: to the left when it comes from ahead, from behind to the right */
static void draw_wind(const world *w)
{
    int v = (int)(w->wind + w->shake / 2), s = abs(v), f = s < 150 ? 0 : s < 520 ? 1 : 2, back = v < 0;
    int x = wind_x / 16, y = (tall() ? rs_screen_top() + 96 : 30) + hu_bob(anim, 80, 2) + (f == 2 ? (anim / 2) & 1 : 0);
    spr(SPR_CLOUD + f, x - 16, y, 3, -1, back ? RS_SPR_HFLIP : 0);
    for (int i = 0; i < f; i++) {
        int q = (anim * (1 + f) / 2 + i * 14) % 28;
        spr(SPR_BREATH + ((anim / 8 + i) & 1), back ? x + 16 + q : x - 32 - q, y + 12 + i * 4 - 2, 3, -1, back ? RS_SPR_HFLIP : 0);
    }
}

static void draw_flakes(int n)
{
    int L = rs_screen_left(), W = rs_screen_right() - L, T = rs_screen_top(), H = rs_screen_height();
    if (tall()) n = n * 3 / 2;
    for (int i = 0; i < n; i++) {
        int k = 2 + i % 3, x = (i * 83 + (int)(drift / 256) - cam_x * k / 3) % W, y = (i * 59 + anim * k / 4 - cam_y * k / 3) % H;
        spr(SPR_FLAKE + (i % 4 == 0), L + (x < 0 ? x + W : x), T + (y < 0 ? y + H : y), i & 1 ? 1 : 2, -1, 0);
    }
}

static void draw_stars(int n)
{
    int L = rs_screen_left(), W = rs_screen_right() - L, T = rs_screen_top(), H = far_y + 26 - T;
    for (int i = 0; i < n && H > 20; i++)
        if ((anim / 16 + i * 5) % 23) spr(SPR_STAR, L + (i * 97 + 13) % W, T + (i * 61 + i * i * 7) % H, 0, -1, 0);
}

/* ---- the ibex ------------------------------------------------------------------------------------------------------------------------- */
static void draw_shadow(const world *w, const hill *h, int x, int y)
{
    int g = hill_y(h, x), s = degrees(hill_slope(h, x));
    if (y >= g - 2 || (h->gap1 && x > h->gap0 && x < h->gap1)) return;
    int low = w->phase == PH_AIR && g - y < FLARE_H && w->j.air_t > 24;
    wspr(SPR_SHADOW + (s < 22 ? 0 : low ? 2 : 1), x - 12, g - 8, 2, 0);
}

static void draw_ibex(const world *w, const hill *h, int pal)
{
    const ibex *j = &w->j;
    int x = j->x / Q12_ONE, y = j->y / Q12_ONE, t = w->ph_t, s = degrees(hill_slope(h, x)), id;
    int s8 = clamp((s + 4) / 8, 0, 5), s16 = clamp((s + 8) / 16, 0, 2), sx = x - cam_x, sy = y - cam_y;
    switch (w->phase) {
    case PH_PAN:
    case PH_GATE:
        hero(SPR_IBEX_SIT + (anim % 110 > 102), -21 - cam_x, hill_y(h, -6) - 37 - cam_y, 2, pal);
        return;
    case PH_RUN:
        hero_feet(SPR_IBEX_RUN + s8, sx, sy + 1 + (t > 20 ? (t / 3) & 1 : 0), 2, pal);
        if (t & 2) wspr(SPR_PUFF + (t / 4) % 2, x - 26, y - 20, 2, 0);
        return;
    case PH_AIR:
        if (j->flip) id = SPR_IBEX_FLIP + clamp(j->flip * 8 / (FLIP_T + 1), 0, 7);
        else if (j->flare > 2) id = SPR_IBEX_TELE + 3;
        else id = SPR_IBEX_FLY + clamp((j->lean / 256 + 4) / 8, 0, 15) * 2 + ((anim / 5) & 1);
        hero_feet(id, sx, sy, 2, pal);
        if (abs(j->lean / 256 - LEAN_BEST) <= LEAN_BAND && !j->flip && j->flare == 0)       /* the air carries */
            for (int i = 0; i < 3; i++) {
                int q = (anim * 5 + i * 23) % 46;
                spr(SPR_STREAK + ((anim / 3 + i) & 1), sx - 18 - q, sy - 6 - i * 13 - q / 3, 2, -1, 0);
            }
        draw_shadow(w, h, x, y);
        return;
    case PH_SLIDE:
        if (w->land == LD_BELLY && t < 62) id = SPR_IBEX_BELLY + s16;
        else if (w->land == LD_TELE && t < 40) id = SPR_IBEX_TELE + s16;
        else if (t > 54 && w->beat) id = SPR_IBEX_CHEER + ((t / 9) & 1);
        else if (t > 40 && lost(w)) id = SPR_IBEX_SAD;  /* short of the flag: it sits down in the snow */
        else id = SPR_IBEX_STAND + s8;
        hero_feet(id, sx, sy + 1, 2, pal);
        if (j->vx > Q12_ONE && t < 60) wspr(SPR_PUFF + (t / 4) % 3, x - 28, y - 22, 2, 0);
        if (t < 15) wspr(SPR_PUFF + t / 5, x + 6, y - 12, 2, 0), wspr(SPR_PUFF + t / 5, x - 14, y - 16, 2, 0);
        return;
    case PH_DOWN:
        if (w->land == LD_GAP) {                        /* an ibex climbs out of anything */
            int gx = h->gap1 + 14, gy = hill_y(h, gx);
            if (t > 36) hero_feet(SPR_IBEX_SAD, gx - cam_x, gy + 2 + clamp(66 - t, 0, 30) - cam_y, t > 66 ? 2 : 1, pal);
            return;
        }
        if (t < 46 && j->vx > Q12_ONE / 2) {
            hero_feet(SPR_IBEX_FLIP + (7 - (t / 4) % 8), sx, sy - 2 - (t % 16 < 8 ? t % 16 : 16 - t % 16) * 2, 2, pal);
            wspr(SPR_PUFF + (t / 4) % 3, x - 8, y - 14, 2, 0), wspr(SPR_PUFF + (t / 5 + 1) % 3, x - 24, y - 20, 2, 0);
        } else hero_feet(SPR_IBEX_SAD, sx, sy + 2, 2, pal);
        return;
    default:
        if (w->land == LD_GAP) hero_feet(SPR_IBEX_SAD, h->gap1 + 14 - cam_x, hill_y(h, h->gap1 + 14) + 2 - cam_y, 2, pal);
        else hero_feet(w->land == LD_CRASH || lost(w) ? SPR_IBEX_SAD : w->beat ? SPR_IBEX_CHEER + ((anim / 9) & 1) : SPR_IBEX_STAND + s8, sx, sy + 1, 2, pal);
        return;
    }
}

/* ---- the HUD ------------------------------------------------------------------------------------------------------------------------------ */
/* the score; under it, small, the metres to beat and the metres flown: all in the middle, clear of the corner buttons */
static void draw_hud(const world *w)
{
    int y = rs_screen_top() + (tall() ? 8 : 10), mid = RS_SCREEN_W / 2;
    if (w->players == 1) hu_number_at(w->p[0].score, mid, y, 0, 3);
    else {
        int n = w->players, step = tall() ? 54 : 64, x = mid - n * step / 2 + 4;
        for (int p = 0; p < n; p++) {
            spr(SPR_IBEX_ICON, x + p * step, y - (p == w->who ? (anim / 10) & 1 : 0), 3, player_pal(p), 0);
            digits(w->p[p].score, x + p * step + 17, y + 1, 0, 0);
            if (p == w->who) hu_sparkle(x + p * step - 4, y - 3, (anim / 12) & 1, 3);
        }
    }
    if (w->mark) {
        int x = mid - (15 + digits_w(w->mark, 1)) / 2;
        spr(SPR_MARK, x, y + 20, 3, -1, 0);
        digits(w->mark, x + 15, y + 20, 0, 1);
    }
    if (w->phase >= PH_AIR && w->phase <= PH_SHOW && w->land != LD_CRASH && w->land != LD_GAP) {
        int m = w->phase == PH_AIR ? world_dist(w) : w->metres, x = mid - digits_w(m, 1) / 2;
        digits(m, x, y + 35, 0, 1);
        if (w->mark && m >= w->mark) {
            hu_sparkle(x - 12, y + 37, (anim / 8) & 1, 3);
            hu_sparkle(x + digits_w(m, 1) + 6, y + 41, (anim / 8 + 1) & 1, 3);
        }
    }
    if (w->phase == PH_DOWN && (w->ph_t > 36 || w->ph_t / 4 & 1)) missing(0, mid, y + 35);         /* a fall: no metres, however far */
}

#define LET_GO_T 26             /* the hand goes up this many frames before the snow: a telemark, with some 10 frames to follow it */
/* the button, up or down: a finger's hand, or a pad's A */
static void hint(int x, int y, int down, int touch)
{
    if (touch) spr(SPR_HAND + down, x - 8, y, 3, -1, 0);
    else hu_glyph(HU_BTN_A, x - 8, y, down, 3);
}

/* the lesson of the first hill (and of the second, after a poor first jump), without a word: press, press at the lip, hold, let go near the snow */
static void draw_hint(const world *w, const hill *h, int touch)
{
    const ibex *j = &w->j;
    int first = w->p[w->who].jumps < 1 || (w->players == 1 && (!w->stage || (w->stage == 1 && w->p[0].metres[0] < hill_defs[0].par * 3 / 4))), x = j->x / Q12_ONE - cam_x, y = j->y / Q12_ONE - cam_y;
    if (w->phase == PH_GATE && (first || w->ph_t > 150)) hint(34 - cam_x, hill_y(h, 0) - 44 - cam_y, w->ph_t / 18 & 1, touch);
    if (!first) return;
    if (w->phase == PH_RUN && !j->jumped) {
        int left = h->run_t - w->ph_t;
        if (left < 3 * BEAT + 6)                        /* it comes down on the lip as the ibex gets there: one press, then */
            hint(h->lip + 12 - cam_x, h->lip_y - 34 - left * 2 / 3 - cam_y, left <= TK_FULL, touch);
    }
    if (w->phase == PH_AIR && !j->flip) {
        /* let go so many frames before the snow, however low it flies: after a weak push the skis skim the hill for long, and lying down helps
         * there too (when it has just let go for the landing, the hand stays up) */
        int32_t sinks = j->vy - j->vx / 256 * hill_slope(h, j->x / Q12_ONE);
        int landing = !j->held && j->free_t < 40 && j->air_t - j->free_t > 24;      /* (not who only tapped at the lip: hold!) */
        int soon = LET_GO_T + (landing ? 30 : 0), low = sinks > 0 && world_height(w) < soon * (sinks / 16) / (Q12_ONE / 16);
        int down = (!low || j->air_t <= 24) && (!w->stage || j->lean < (LEAN_BEST + 14) * 256);     /* (the first hill holds the lean by itself) */
        /* it beckons until the button is down, then it stays there: hold; it goes up to let go */
        hint(x + 58, y - 30 - (down ? !j->held && w->ph_t / 5 % 2 ? 3 : 0 : 7), down, touch);
    }
}

/* ---- the UI ----------------------------------------------------------------------------------------------------------------------------------- */
static void slot_icon(int p, int cx, int cy, int t, void *user)
{
    (void)user;
    spr(SPR_IBEX_ICON, cx - 8, cy - 8 + hu_bob(t + p * 16, 64, 1), 3, player_pal(p), 0);
}

/* the title: over the village, across the moon */
static void draw_title(int t, int best, int touch, int couch)
{
    static const char title[] = "IBEX SKI JUMP";
    int n = hu_players(), cy;
    if (!ht_narrow()) {
        if (shown_state != ST_TITLE) hu_logo(title, title_ramps, 3, 1, 0);
        hu_title_draw(t, best);
        hu_title_sprites(t, slot_icon, NULL);
        for (int p = 0; p < MAX_PLAYERS; p++) hu_slot_pos(p, &slots_x[p], &slots_y);
        cy = 104;
        mid_y = 182;                                    /* (the texts stand on the dark hills) */
    } else {
        ht_title tc = {HTR(PLAY), MAX_PLAYERS, HT_ROW_SLOTS, 0, NULL, 1};
        ht_title_out o;
        if (shown_state != ST_TITLE) ht_logo(title, title_ramps, 3, HT_ROW_LOGO, 0);
        ht_title_draw(&tc, t, best, &o);
        ht_title_sprites(&tc, &o, t, slot_icon, NULL);
        for (int p = 0; p < MAX_PLAYERS; p++) slots_x[p] = o.slot_cx[p];
        slots_y = o.slot_cy;
        int from = RS_SCREEN_H + ht_pin_dy(HT_PIN_TITLE);               /* under the texts */
        cy = (from + rs_screen_bottom()) / 2 - 14;
        if (cy < from + 28) cy = from + 28;
        mid_y = rs_screen_bottom() - 118;
    }
    far_y = mid_y - FAR_UP[2];
    if (n < MAX_PLAYERS && (touch || hu_touch())) spr(SPR_PLUS, slots_x[n] - 8, slots_y - 8, 3, -1, 0);     /* a friend's place on this phone */
    if (!ht_narrow() && !touch) hu_title_share_draw(couch, MAX_PLAYERS, slots_x[n & 3], slots_y, t);       /* ... or this pad goes round */
    for (int p = 0; p < n; p++) {
        int x = RS_SCREEN_W / 2 - 24 + (n - 1 - 2 * p) * 27 + hu_bob(t + p * 40, 150, 6), y = cy - 24 + hu_bob(t + p * 30, 96, 4) + p * 3;
        hero(SPR_IBEX_FLY + 16 + ((t / 6) & 1), x, y, 2, player_pal(p));
    }
    spr(SPR_MOON, RS_SCREEN_W / 2 - 24, cy - 30, 1, -1, 0);
    for (int i = 0; i < 3; i++) {
        int q = (t * 4 + i * 40) % 120;
        spr(SPR_STREAK + (i & 1), RS_SCREEN_W / 2 - 30 - q, cy - 14 + i * 13, 1, -1, 0);
    }
}

int draw_title_pick(int x, int y)
{
    for (int p = 1; p < MAX_PLAYERS; p++)
        if (x > slots_x[p] - 24 && x < slots_x[p] + 24 && y > slots_y - 13 && y < slots_y + 13) return p + 1;
    return 0;
}

static void draw_over(const world *w, int t, int best, int new_best, int slide)
{
    static const int medals[4] = MEDAL_SCORES;
    int first = shown_state != ST_OVER || t == RETRY_LOCK, one = w->players == 1, score[MAX_PLAYERS];
    const char *back = HTR(BACK_TITLE);
    hu_standing rs;
    for (int p = 0; p < w->players; p++) score[p] = w->p[p].score;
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
        spr(SPR_IBEX_ICON, cx - 8, cy - 8 + slide, 3, player_pal(rs.order[i]), 0);
    }
}

/* ---- the scene ------------------------------------------------------------------------------------------------------------------------------------ */
static void add_pop(int n, int x, int y)
{
    pop q = {n, x, y, 0};
    if (n > 0) pops[pop_next++ % POPS] = q;
}

/* the camera: on the flag, over to the gate, then with the ibex; a leap of its aim is made up for softly */
static void camera(const world *w, const hill *h, int step)
{
    int x = w->j.x / Q12_ONE, y = w->j.y / Q12_ONE;
    if (w->phase == PH_PAN) {
        int far = h->lip + PX_OF(w->mark ? w->mark : hill_defs[w->hill].par * 3 / 4), k = hu_ease_inout(w->ph_t - 16, PAN_T - 20, 256);
        x = far + (0 - far) * k / 256 + 30 * (256 - k) / 256;
        y = hill_y(h, x) - 40 * (256 - k) / 256;
    }
    if (w->land == LD_GAP && w->phase >= PH_DOWN) x = h->gap1 + 14, y = hill_y(h, x);
    int nx = x - IBEX_X, ny = y - IBEX_Y;
    if (w->phase == PH_PAN && w->ph_t <= 1) off_x = off_y = 0;
    else if (step) {
        int far = w->phase == PH_PAN ? 60 : 24;         /* (the way back to the gate is fast by itself) */
        if (abs(nx - aim_x) > far || abs(ny - aim_y) > far) off_x += aim_x - nx, off_y += aim_y - ny;
        off_x -= off_x / 6 + (off_x > 0) - (off_x < 0);
        off_y -= off_y / 6 + (off_y > 0) - (off_y < 0);
    }
    aim_x = nx, aim_y = ny;
    cam_x = nx + off_x - hu_shake_x();
    cam_y = ny + off_y - hu_shake_y();
}

static void draw_scene(const world *w, int state, int touch)
{
    const hill *h = hill_get(w->hill);
    int x = w->j.x / Q12_ONE, y = w->j.y / Q12_ONE, drop = hill_y(h, h->lip + PX_OF(hill_defs[w->hill].k) + 200) + 1;
    int l = w->hill + (world_level(w) & 1 ? HILLS : 0);
    snow_on = 1;
    find_edge(h);
    gap_x0 = h->gap0 - cam_x, gap_x1 = h->gap1 - cam_x;
    if (gap_x1 <= rs_screen_left() || gap_x0 >= rs_screen_right()) gap_x0 = gap_x1 = 0;
    rs_window(1, gap_x0, gap_x1);
    rs_bg_window(RS_BG2, (snow_win ? RS_WIN1_OUT : 0) | (gap_x1 > gap_x0 ? RS_WIN2 : 0));
    mid_y = (tall() ? 128 : 92) - clamp(cam_y + IBEX_Y, 0, drop) * 64 / drop;
    far_y = mid_y - FAR_UP[w->hill] - clamp(cam_y + IBEX_Y, 0, drop) * 8 / drop;
    if (state == ST_PLAY) {
        draw_hud(w);
        draw_hint(w, h, touch);
        draw_wind(w);
        for (int i = 0; i < POPS; i++)
            if (pops[i].t < 50) digits(pops[i].n, pops[i].x - cam_x - digits_w(pops[i].n, 1) / 2, pops[i].y - cam_y - hu_ease_out(pops[i].t, 30, 18), 1, 0);
    }
    if (w->hill == HILLS - 1 && w->beat && w->phase >= PH_SLIDE && w->players == 1)
        spr(SPR_CUP, x - cam_x - 8, y - cam_y - 78 + hu_bob(anim, 40, 2), 2, -1, 0);
    if (w->beat && w->phase == PH_SLIDE)
        for (int i = 0; i < 14; i++) {
            int q = w->ph_t * (2 + i % 3) / 2 - i * 3;
            if (q > 0 && q < 90) spr(SPR_CONFETTI + i % 3, x - cam_x - 60 + i * 11 + hu_bob(q + i * 5, 24, 3), y - cam_y - 80 + q, 2, -1, 0);
        }
    if (state == ST_PLAY && lost(w) && w->land < LD_CRASH && w->ph_t > 12 && (w->ph_t > 36 || w->ph_t / 4 & 1)) {
        int at = h->lip + PX_OF(w->mark) + 28;                      /* how much was missing, over the rival at the flag it did not reach (clear of the ibex, the flag and the raised arms) */
        missing(w->mark - w->metres, clamp(at - cam_x, rs_screen_left() + 24, rs_screen_right() - 24),
                clamp(hill_y(h, at) - cam_y - 64, rs_screen_top() + 62, rs_screen_bottom() - 20));
    }
    if (w->perfect && w->phase == PH_SLIDE)                         /* without a fault: it glitters */
        for (int i = 0; i < 4 && w->ph_t < 64; i++)
            hu_sparkle(x - cam_x - 26 + i * 15, y - cam_y - 20 - (i * 23) % 40, (w->ph_t / 6 + i) & 1, 2);
    draw_ibex(w, h, player_pal(w->who));
    draw_gorge(h);
    draw_flags(w, h);
    draw_marks(w, h);
    draw_updraft(w, h);
    draw_trees(w, h);
    draw_flakes(LIGHTS[l].flakes);
    if (w->hill == 0 && !(world_level(w) & 1))
        for (int i = 0; i < 2; i++) spr(SPR_BIRD + ((anim / 12 + i) & 1), 250 + i * 22 - (anim / 5 + cam_x / 5) % 420, 46 + i * 9 - cam_y / 12, 0, -1, RS_SPR_HFLIP);
    draw_stars(LIGHTS[l].stars);
}

void draw_frame(const world *w, int state, int st_t, int best, int new_best, int paused, int touch, int couch)
{
    int play = state == ST_PLAY, title = state == ST_TITLE;
    int slide = state == ST_OVER ? hu_slide_in(st_t, 20, 200) : 0;
    if (!paused) {
        int want = w->wind < 0 ? 64 : 256;
        if (tall()) want = w->wind < 0 ? 84 : 236;
        anim++;
        drift -= w->wind / 8 + 30;
        if (abs((int)w->wind) > 60) wind_x += (want * 16 - wind_x) / 12;
        if (!wind_x) wind_x = want * 16;
        for (int i = 0; i < POPS; i++) if (pops[i].t < 90) pops[i].t++;
        int x = w->j.x / Q12_ONE, y = w->j.y / Q12_ONE;
        if (play && w->events & EV_JUMP) add_pop(w->pts_take, x, y - 52);
        if (play && w->events & EV_FLIPPED) add_pop(PTS_FLIP * w->j.flips, x, y - 52);
        if (play && w->events & EV_LAND && !lost(w)) add_pop(w->pts_air + w->pts_land + (w->perfect ? PTS_PERFECT : 0), x - 16, y - 56);
        if (play && w->events & EV_CUP) add_pop(PTS_CUP, x + 10, y - 88);
    }
    ht_pin(play ? HT_PIN_OFF : title ? HT_PIN_TITLE : HT_PIN_PANEL);    /* a phone: the title and the panels where every game has them */
    rs_bg_scroll(RS_BG1, 0, -slide);
    load_hill(title ? 2 : w->hill);
    set_light(title ? TITLE_LIGHT : w->hill + (world_level(w) & 1 ? HILLS : 0), title ? 2 : w->hill);

    if (state != shown_state || best != shown_best) {
        hu_clear();
        shown_state = -1;
    }
    rs_oam_clear();
    drawn = 0;
    if (title) {
        cam_x = st_t, cam_y = 0, snow_on = 0;
        draw_title(st_t, best, touch, couch);
        draw_stars(LIGHTS[TITLE_LIGHT].stars);
    }
    if (state == ST_OVER) draw_over(w, st_t, best, new_best, slide);
    shown_state = state;
    shown_best = best;
    ht_pause(paused, 13);
    rs_bg_enable(RS_BG1, !play || paused);              /* (nothing in it in a run: the HUD is sprites) */
    if (!title) {
        camera(w, hill_get(w->hill), !paused);
        draw_scene(w, state, touch);
        if (!paused && play) {                          /* from one jump to the next: a short night */
            int b = w->phase == PH_FADE ? 15 - w->ph_t * 16 / FADE_T : w->phase == PH_PAN && w->ph_t < 12 ? 3 + w->ph_t : 15;
            rs_brightness(clamp(b, 0, 15));
        }
    }
    rs_bg_scroll(RS_BG3, cam_x / 5, -mid_y);
    rs_bg_scroll(RS_BG4, cam_x / 16 + 40, -far_y);
}

/* ---- save states (main.c) ---- */
/* a state saved on a screen of another size brings that size's maps: this screen's again, the UI redrawn */
void draw_state_loaded(void)
{
    int shape = ht_shape_reset();
    if (!shape && rs_bg_map_w(RS_BG1) == (rs_screen_width() > 512 ? 128 : 64)) return;
    maps_setup();
    shown_state = -1;
}

#define S(v) rs_state_var("draw." #v, &(v), sizeof(v))
void draw_state(void)
{
    S(shown_state); S(shown_best); S(shown_hill); S(shown_light); S(hero_id); S(rival_id);
    S(cam_x); S(cam_y); S(aim_x); S(aim_y); S(off_x); S(off_y); S(mid_y); S(far_y); S(snow_on); S(snow_win); S(gap_x0); S(gap_x1);
    S(edge); S(sky_top); S(sky_low); S(fill); S(anim); S(drawn); S(drift); S(wind_x); S(pops); S(pop_next); S(slots_x); S(slots_y);
    RS_STATE_RASTER(raster);
}
#undef S
