/*
 * Moonlit Squeak: video. A cave cut open under a night with a moon (DESIGN.md "Screen and layers"):
 *   BG1 the UI (the house kit); BG2 the squeak's ring: one colour added to the picture (colour math) between two circles
 *   (windows 1 and 2, line by line); BG3 the rock, its tiles drawn from the heights the rules use as it comes into view, its
 *   palette the light that is left on it (world_light): bright, fading, or not drawn at all; BG4 the hills over the cave, the
 *   dust in its air, the moon's beam (slanted line by line), the ground under it; sprites: the bat (OBJ 0), the owls (OBJ 1; 5
 *   asleep in the dark), all the rest (OBJ 2; 4 fading), the kit's (OBJ 3).
 * The dark is a deep blue and never black, what is lit nearly white: on a phone in daylight there is no "a little visible".
 * Widescreen: more cave on both sides, the ring as far as ever. A phone held upright: a zoomed screen of 480 lines, more sky
 * with the moon and the score, more ground under the thumb. The play is the same everywhere.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/moonlitsqueak/LICENSE.
 */
#include "game.h"
#include "assets.h"
#include "house_ui.h"
#define HT_PIN_SLIDES 1          /* the panel slides in once and whole on an upright phone */
#include "house_tall.h"
#include <string.h>

/* the title logo: one 3-shade ramp per word (light, mid, dark) */
static const rs_color title_ramps[2][3] = {
    {RS_RGB8(255, 252, 214), RS_RGB8(255, 226, 118), RS_RGB8(232, 164, 60)},
    {RS_RGB8(255, 200, 220), RS_RGB8(250, 130, 168), RS_RGB8(196, 72, 140)}};
static const char TITLE[] = "MOONLIT SQUEAK";

#define ABOVE       152         /* a phone held upright: the lines above the 240 of the stage (a multiple of 8) */
#define GROUND      32          /* the ground's first line: the night over it, the cave under it */
#define CAVE_END    240
#define R0          (GROUND / 8)        /* the rock's rows */
#define ROWS        26
#define PAL_MOONLIT 6
#define PAL_SCENE   7
#define PAL_OWL_DIM 5
#define PAL_DIM     4
#define SC          (VR_BG4 - VR_BG3)   /* the scene's tiles, for BG3 */
#define FILLS       4           /* rock far from the air: 4 tiles; then those drawn as the cave comes */
#define POOL        (1 + FILLS)
#define POOL_N      (SC - POOL)
#define COLS        128         /* the rock's columns kept (by world column & 127) */

static const uint8_t AIR[3] = {24, 22, 58}, SKY_TOP[3] = {20, 26, 74}, SKY_LOW[3] = {74, 88, 164}, DEEP[3] = {14, 12, 34}, OUCH[3] = {150, 30, 58};
/* the rock where the ring has just passed: rim, light, middle, dark, inside; a hue for each cave */
static const uint8_t ROCK[4][5][3] = {
    {{246, 252, 255}, {168, 216, 250}, {108, 158, 224}, {76, 108, 184}, {56, 74, 140}},
    {{248, 255, 244}, {164, 238, 206}, {92, 186, 176}, {58, 130, 146}, {44, 88, 118}},
    {{255, 248, 252}, {246, 188, 226}, {200, 128, 200}, {142, 88, 170}, {98, 62, 132}},
    {{255, 252, 236}, {252, 216, 156}, {216, 152, 116}, {158, 98, 106}, {106, 66, 98}}};
static const uint8_t MOONROCK[5][3] = {{255, 254, 230}, {214, 222, 242}, {150, 164, 212}, {100, 112, 174}, {68, 78, 138}};

static int shown_state = -1, shown_best = -1, shown_theme = -2;   /* (theme -1: the title) */
static int32_t rock_to, scene_to;       /* the world columns drawn so far (one past the last) */
static uint16_t rock[COLS][ROWS];       /* the tile on each of the rock's places, 0: air */
static int32_t owner[POOL_N];           /* the world column that uses each tile of the pool */
static int pool_at;
static int32_t cam_px;                  /* for the raster: the camera, the ring */
static int ring_x, ring_y, ring_out, ring_in, moon_t;
static uint8_t air[3] = {24, 22, 58};   /* ... and the cave's air now: AIR, red for a moment at a knock */

static int tall(void) { return rs_screen_height() > RS_SCREEN_H; }
static int clampi(int v, int a, int b) { return v < a ? a : v > b ? b : v; }
static rs_color mix3(const uint8_t a[3], const uint8_t b[3], int k, int plus)
{
    int c[3];
    for (int i = 0; i < 3; i++) c[i] = clampi((a[i] * (256 - k) + b[i] * k) / 256 + plus, 0, 255);
    return RS_RGB8(c[0], c[1], c[2]);
}

static void raster(int line, void *user)
{
    int top = rs_screen_top(), first = line == top, sx = hu_shake_x(), sy = hu_shake_y();
    (void)user;
    if (ht_narrow() && shown_state == ST_OVER) rs_bg_enable(RS_BG1, ht_pin_line(HT_PIN_PANEL, line));   /* (the panel slides in: once, not twice) */
    if (line < GROUND) {                                /* the night: lighter near the hills; the house's dither step */
        int k = tall() ? (line - top) * 256 / (GROUND - top) : 140 + line * 116 / GROUND;
        rs_pal_set(0, mix3(SKY_TOP, SKY_LOW, k, (line & 4) ? 4 : 0));
        if (first) rs_bg_scroll(RS_BG4, (int)(cam_px / 4), 0);
    } else {
        if (line == GROUND || first) rs_pal_set(0, RS_RGB8(air[0], air[1], air[2]));
        if (line >= CAVE_END) rs_pal_set(0, mix3(air, DEEP, clampi((line - CAVE_END) * 4, 0, 256), (line & 4) ? 2 : 0));
        if (line < CAVE_END) rs_bg_scroll(RS_BG4, (int)cam_px + (line - GROUND) * 3 / 8 - sx, -sy);
        else if (line == CAVE_END) rs_bg_scroll(RS_BG4, (int)cam_px - sx, -sy);
    }
    if (first || line == GROUND - 8 || line == CAVE_END) rs_bg_enable(RS_BG3, line >= GROUND - 8 && line < CAVE_END);
    int dy = line - ring_y, in = ring_out > 0 && line >= GROUND && line < CAVE_END && dy < ring_out && dy > -ring_out;
    if (in) {
        int a = isqrt32(ring_out * ring_out - dy * dy - 1), b = ring_in * ring_in > dy * dy ? isqrt32(ring_in * ring_in - dy * dy - 1) : 0;    /* (- 1: no nose at the middle) */
        rs_window(0, ring_x - a, ring_x + a);
        rs_window(1, ring_x - b, ring_x + b);
    }
    if (first || line == GROUND || in || line == ring_y + ring_out || line == CAVE_END) {
        rs_bg_enable(RS_BG2, in);
        rs_bg_window(RS_BG2, in ? RS_WIN1_OUT | RS_WIN2 : 0);       /* (a window costs its line time, seen or not) */
    }
}

/* ---- the maps ----------------------------------------------------------------------------------------------------------- */
static int map_w(void) { return rs_screen_width() > 400 ? 128 : 64; }

static void maps_setup(void)
{
    int mw = map_w(), mh = tall() ? 64 : 32;
    rs_bg_setup(RS_BG1, rs_screen_width() > 512 ? 128 : 64, 64, VR_BG1);        /* (64 rows: the panels slide in from below) */
    rs_bg_setup(RS_BG2, 32, 32, VR_BG4);
    rs_bg_setup(RS_BG3, mw, 32, VR_BG3);
    rs_bg_setup(RS_BG4, mw, mh, VR_BG4);
    for (int l = 0; l < 4; l++) rs_bg_enable(l, 1);
    rs_bg_window(RS_BG2, RS_WIN1_OUT | RS_WIN2);
    rs_bg_fill(RS_BG2, RS_MAP(T_RING, PAL_SCENE, 0, 0, 0));
    rs_tiles_load(VR_BG4, gm_scene_tiles, tall() ? SCENE_TILES : SCENE_TILES_43);
    rs_tiles_load(VR_BG4 + T_RING, gm_scene_tiles + T_RING * 32, 1);
    for (int x = 0; x < mw; x++) {
        for (int y = 0; y < 4; y++) rs_bg_put(RS_BG4, x, y, RS_MAP(gm_outside_map[(y + 2) * 16 + (x & 15)], PAL_SCENE, 0, 0, 0));
        if (!tall()) continue;
        rs_bg_put(RS_BG4, x, 62, RS_MAP(gm_outside_map[x & 15], PAL_SCENE, 0, 0, 0));
        rs_bg_put(RS_BG4, x, 63, RS_MAP(gm_outside_map[16 + (x & 15)], PAL_SCENE, 0, 0, 0));
        for (int y = 30; y < 62; y++) {
            unsigned h = ((unsigned)(x * 7 + y * 131) * 2654435761u) >> 24;
            rs_bg_put(RS_BG4, x, y, RS_MAP(y < 44 ? gm_deep_map[(y & 7) * 8 + (x & 7)] : h < 9 ? B_STAR0 : h < 12 ? B_STAR1 : 0, PAL_SCENE, 0, 0, 0));
        }
    }
    rock_to = scene_to = -1;
    memset(owner, 0xff, sizeof owner);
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
    for (int f = 0; f < FILLS; f++)                     /* rock far inside: a few grains */
        for (int y = 0; y < 8; y++)
            for (int x = 0; x < 8; x++)
                rs_tile_pixel(VR_BG3 + 1 + f, x, y, ((x * 5 + y * 3 + f * 11) % 23 == 0 && ((x ^ y) & 1)) || (f == 1 && y == 3 && x > 1 && x < 6) ? 4 : 5);
    maps_setup();
    rs_obj_base(VR_OBJ);
    rs_tiles_load(VR_OBJ, gm_obj_tiles, gm_obj_tile_count);
    rs_pal_load(RS_PAL_OBJ(0), gm_obj_pals, 48);        /* (the kit loaded OBJ 3) */
    rs_pal_load(RS_PAL_OBJ(4), gm_obj_pals + 64, 32);
    rs_pal_load(RS_PAL_BG(PAL_SCENE), gm_scene_pal, 15);
    for (int i = 0; i < 5; i++) rs_pal_set(RS_PAL_BG(PAL_MOONLIT) + 1 + i, mix3(MOONROCK[i], AIR, 0, 0));
    rs_math(RS_MATH_ADD, RS_MATH_BG2, 0);
    rs_raster(raster, NULL);
}

/* the rock's colours: a cave's hue; under the title's texts everything is a little darker */
static void theme_load(int theme)
{
    static const uint8_t white[3] = {255, 255, 255};
    if (theme == shown_theme) return;
    int soft = theme < 0, t = soft ? 0 : theme & 3;
    for (int i = 0; i < 5; i++) {
        const uint8_t *c = ROCK[t][i];
        rs_pal_set(RS_PAL_BG(1) + 1 + i, soft ? mix3(c, AIR, 80, 0) : mix3(c, white, 110, 0));
        rs_pal_set(RS_PAL_BG(2) + 1 + i, mix3(c, AIR, soft ? 110 : 0, 0));
        rs_pal_set(RS_PAL_BG(3) + 1 + i, mix3(c, AIR, soft ? 160 : 76, 0));
        rs_pal_set(RS_PAL_BG(4) + 1 + i, mix3(c, AIR, soft ? 206 : 150, 0));
    }
    shown_theme = theme;
}

/* ---- the rock ------------------------------------------------------------------------------------------------------------- */
#define EDGE 13                 /* px: this deep the rock still shades towards the air */

/* column c of 8 px of world w: its tiles, drawn */
static void rock_column(const world *w, int32_t c)
{
    int up[8 + 16], down[8 + 16], hi = 0, lo = 255;
    int32_t left = (cam_px + rs_screen_left()) >> 3;
    for (int i = 0; i < 24; i++) {
        up[i] = cave_roof(w, c * 8 + i - 8), down[i] = cave_floor(w, c * 8 + i - 8);
        if (up[i] > hi) hi = up[i];
        if (down[i] < lo) lo = down[i];
    }
    int near_hi = 0, near_lo = 255, far_hi = 255, far_lo = 0;
    for (int i = 8; i < 16; i++) {
        if (up[i] > near_hi) near_hi = up[i];
        if (up[i] < far_hi) far_hi = up[i];
        if (down[i] < near_lo) near_lo = down[i];
        if (down[i] > far_lo) far_lo = down[i];
    }
    for (int r = 0; r < ROWS; r++) {
        int y0 = GROUND + r * 8, fill = 1 + (int)(((uint32_t)(c * 13 + r * 7) * 2654435761u) >> 30);
        uint16_t *t = &rock[c & (COLS - 1)][r];
        uint8_t px[64];
        int solid = 0, inner = 1;
        if (y0 >= near_hi && y0 + 8 <= near_lo) { *t = 0; continue; }           /* air */
        if ((y0 + 8 + EDGE < far_hi && y0 + 8 < lo) || (y0 > far_lo + EDGE && y0 >= hi)) {
            int clear = 1;                                                       /* (no air beside it either) */
            for (int i = 0; i < 24; i++) clear &= y0 + 8 <= up[i] || y0 >= down[i];
            if (clear) { *t = (uint16_t)fill; continue; }
        }
        for (int y = 0; y < 8; y++)
            for (int x = 0; x < 8; x++) {
                int yy = y0 + y, d = 99;
                if (yy >= up[x + 8] && yy < down[x + 8]) { px[y * 8 + x] = 0; continue; }
                for (int k = -8; k <= 8; k++) {          /* how far the air is, by the rows and columns round it */
                    int a = up[x + 8 + k], b = down[x + 8 + k], v = yy < a ? a - yy : yy >= b ? yy - b + 1 : 0, e = (k < 0 ? -k : k) + v;
                    if (e < d) d = e;
                }
                int n = (int)(((uint32_t)((c * 8 + x) * 31 + yy * 17) * 2654435761u) >> 30), roof = yy < up[x + 8];
                d += d > 3 ? n - 1 : 0;
                int v = d <= 1 ? 1 : d <= (roof ? 2 : 4) ? 2 : d <= 7 ? 3 : d <= 12 ? 4 : 5;     /* the light comes from above */
                px[y * 8 + x] = (uint8_t)v;
                solid = 1;
                inner &= v == 5;
            }
        if (!solid) { *t = 0; continue; }
        if (inner || owner[pool_at] >= left) { *t = (uint16_t)fill; continue; }
        rs_tiles_load8(VR_BG3 + POOL + pool_at, px, 1);
        owner[pool_at] = c;
        *t = (uint16_t)(POOL + pool_at);
        pool_at = (pool_at + 1) % POOL_N;
    }
}

static void draw_cave(const world *w)
{
    static const uint8_t pal_of[6] = {0, 4, 3, 2, 1, PAL_MOONLIT};
    int mw = map_w();
    int32_t c0 = (cam_px + rs_screen_left() - 8) >> 3, c1 = (cam_px + rs_screen_right() + 8) >> 3, s1 = c1 + 11;
    if (rock_to < c0 || rock_to > c1 + 4) {                             /* a new cave */
        rock_to = c0;
        memset(owner, 0xff, sizeof owner);
    }
    for (; rock_to <= c1; rock_to++) {
        rock_column(w, rock_to);
        int hole = cave_roof(w, rock_to * 8 + 4) < GROUND;
        rs_bg_put(RS_BG3, (int)(rock_to & (mw - 1)), R0 - 1, hole ? 0 : RS_MAP(SC + B_GRASS0 + (((uint32_t)rock_to * 2654435761u) >> 20) % 6, PAL_SCENE, 0, 0, 0));
    }
    if (scene_to < c0 || scene_to > s1 + 4) scene_to = c0;
    for (; scene_to <= s1; scene_to++) {
        int beam = 0;
        for (int i = 0; i < HALLS; i++) {
            int32_t a = (w->hall_x[i] - 22) >> 3, b = (w->hall_x[i] + 21) >> 3;
            if (w->hall_x[i] && scene_to >= a && scene_to <= b) beam = scene_to == a ? B_BEAML : scene_to == b ? B_BEAMR : B_BEAM;
        }
        for (int y = R0; y < CAVE_END / 8; y++) {
            unsigned h = ((uint32_t)(scene_to * 61 + y * 1543) * 2654435761u) >> 24;
            rs_bg_put(RS_BG4, (int)(scene_to & (mw - 1)), y, RS_MAP(beam ? beam : h < 26 ? B_DUST0 + (int)(h % 3) : 0, PAL_SCENE, 0, 0, 0));
        }
    }
    uint16_t *map = rs_bg_map(RS_BG3);
    for (int32_t c = c0; c <= c1; c++) {
        const uint16_t *t = rock[c & (COLS - 1)];
        uint16_t *m = map + (R0 * mw) + (c & (mw - 1));
        for (int r = 0; r < ROWS; r++, m += mw) {
            int l = t[r] ? world_light(w, c * 8 + 4, GROUND + r * 8 + 4) : 0;
            *m = l ? (uint16_t)(t[r] | pal_of[l] << 10) : 0;
        }
    }
}

/* the squeak's ring: wide and gold as far as it is loud, thin and blue beyond */
static void draw_ring(const world *w, int hide)
{
    int r = w->ring_t * RING_V, loud = r <= LOUD_R;
    ring_out = 0;
    if (!w->ring_t || hide) return;
    int k = loud ? 256 : 256 - (r - LOUD_R) * 130 / (RING_R - LOUD_R);
    ring_out = r, ring_in = r - (loud ? 13 : 6);
    if (ring_in < 0) ring_in = 0;
    ring_x = (int)(w->ring_x - cam_px), ring_y = w->ring_y;
    rs_pal_set(RS_PAL_BG(PAL_SCENE) + 15, loud ? RS_RGB8(224, 168, 40) : RS_RGB8(70 * k / 256, 130 * k / 256, 190 * k / 256));
}

/* ---- sprites -------------------------------------------------------------------------------------------------------- */
static void spr(int id, int x, int y, int prio, int pal, int flags)
{
    const gm_sprite_def *d = &gm_spr[id];
    if (x <= rs_screen_left() - (int)d->w || x >= rs_screen_right() || y <= rs_screen_top() - (int)d->h ||
        y >= rs_screen_bottom()) return;
    rs_spr(x, y, d->tile, d->w, d->h, pal >= 0 ? pal : d->pal, prio, flags);
}

/* +N, gold, rising; a big catch jumps */
static void draw_pops(const world *w)
{
    for (int i = 0; i < POPS; i++) {
        const pop *p = &w->pops[i];
        if (p->t >= 50) continue;
        int n = p->n, big = n >= MOON_MAX, wd = n > 9 ? 3 : 2, x = (int)(p->x - cam_px) - wd * 7 / 2, y = p->y - 10 - p->t / 2 - (big && p->t < 12 ? hu_bob(p->t, 12, 4) : 0);
        spr(SPR_NUM, x, y, 3, -1, 0);
        if (n > 9) spr(SPR_NUM + 1 + n / 10 % 10, x += 7, y, 3, -1, 0);
        spr(SPR_NUM + 1 + n % 10, x + 7, y, 3, -1, 0);
        if (big && p->t < 24) {
            hu_sparkle(x - 8 - p->t / 4, y - 2, (p->t / 5) & 1, 3);
            hu_sparkle(x + 16 + p->t / 4, y + 2, (p->t / 5 + 1) & 1, 3);
        }
    }
}

/* frames since the knock, the hit-stop counted; none yet: 1000 */
static int knock_age(const world *w) { return w->over_t ? w->over_t - 1 + STOP_T - w->stop : 1000; }

/* the knock is plain to see: a burst all round the bat, and round the point it flew into */
static void draw_knock(const world *w)
{
    int t = knock_age(w), y = (int)(w->y / Q8);
    static const int8_t way[8][2] = {{15, 6}, {6, 15}, {-6, 15}, {-15, 6}, {-15, -6}, {-6, -15}, {6, -15}, {15, -6}};
    if (t < 20)
        for (int i = 0; i < 8; i++) hu_sparkle(BAT_X - 4 + way[i][0] * (10 + t * 2) / 16, y - 4 + way[i][1] * (10 + t * 2) / 16, (t / 5) & 1, 3);
    int best = 40, at = -1;                             /* the point it flew into blinks */
    for (int i = 0; i < OBJS && w->knocks[0] && t < 200; i++) {
        int dx = (int)(w->o[i].x / Q8 - cam_px) - BAT_X, d = dx < 0 ? -dx : dx;
        if (w->o[i].kind == O_SPIKE && w->o[i].flip == w->hit_roof && d < best) best = d, at = i;
    }
    if (at >= 0 && (t / 6) & 1) spr(SPR_TIP + 1, (int)(w->o[at].x / Q8 - cam_px) - 8, (int)(w->o[at].y / Q8) - (w->o[at].flip ? 15 : 0), 3, -1, w->o[at].flip ? 0 : RS_SPR_VFLIP);
}

static void draw_bat(const world *w)
{
    int x = BAT_X - 16, y = (int)(w->y / Q8) - 13, f = (w->t / 4) % 4, id = SPR_B_FLY + f;
    if (w->over_t) {
        id = SPR_B_HURT;
        spr(id, x, y, 2, -1, (w->over_t / 7) & 1 ? RS_SPR_VFLIP : 0);
        for (int i = 0; i < 3; i++) hu_sparkle(BAT_X - 4 + hu_bob(w->over_t + i * 14, 42, 12), y - 6 - i % 2 * 4, (w->over_t / 6 + i) & 1, 3);
        return;
    }
    if (w->since < 16) id = SPR_B_SQUEAK + (w->since / 6) % 2;
    else if (w->munch) id = SPR_B_MUNCH + (w->munch / 4) % 2;
    if (w->scrape)                                      /* along the smooth rock: dust, no more */
        for (int k = 0; k < 3; k++) spr(SPR_PUFF + k, BAT_X - 10 - k * 7 - w->t % 4, (int)(w->y / Q8) - 4 + w->scrape_y * 6 - w->scrape_y * k * 2, 2, -1, 0);
    spr(id, x, y, 2, -1, 0);
}

static void draw_owl(const obj *o, int x, int y, int t, int lit)
{
    int late = o->state != S_HEARD || o->t > 6;       /* on the wing (it is drawn where it is: the picture is what knocks) */
    if (o->state == S_REST) {                           /* asleep: always there to be seen, Z Z */
        int u = (t + o->id * 13) % 90;
        spr(SPR_O_SLEEP + (t / 32) % 2, x - 12, y - 13, 1, lit ? -1 : PAL_OWL_DIM, 0);
        if (u < 70) spr(SPR_Z + (u > 35), x + 8 + u / 12, y - 16 - u / 5, 2, -1, 0);
        return;
    }
    if (!late) {
        spr(SPR_BANG, x - 4, y - 32, 3, -1, 0);
        spr(SPR_O_WAKE, x - 12, y - 13 - o->t / 2, 1, -1, 0);
        return;
    }
    if (o->state == S_HEARD) {                          /* where it will fly: a line of dots at the height it heard */
        spr(SPR_BANG, x - 4, y - 28, 3, -1, 0);
        for (int k = 0; k < 11; k++) if ((k + t / 3) % 4) spr(SPR_EYES, x - 28 - k * 14, o->lane - 4, 1, -1, 0);
    }
    spr(SPR_O_FLY + (t / (o->state == S_GO ? 8 : 5)) % 2, x - 16, y - 13, 2, -1, 0);
}

static void draw_things(const world *w)
{
    int t = w->t;
    for (int i = 0; i < OBJS; i++) {
        const obj *o = &w->o[i];
        if (!o->kind) continue;
        int x = (int)(o->x / Q8 - cam_px), y = (int)(o->y / Q8), l = world_light(w, o->x / Q8, y), pal = l == L_LOW ? PAL_DIM : -1, u = t + o->id * 11;
        if (x < rs_screen_left() - 24 || x > rs_screen_right() + 24) continue;
        switch (o->kind) {
        case O_MOTH:
            if (l) spr(SPR_MOTH + (u / 6) % 2, x - 8, y - 8 + hu_bob(u, 40, 2), 1, pal, 0);
            break;
        case O_GOLD:                                    /* it shines by itself */
            if ((u / 7) % 5 < 2) hu_sparkle(x - 12 + (u / 35) % 3 * 8, y - 12 + (u / 35) % 2 * 12, (u / 7) & 1, 2);
            spr(SPR_GOLD + (u / (o->state == S_GO ? 2 : 6)) % 2, x - 8, y - 8 + hu_bob(u, 40, 2), 1, -1, 0);
            break;
        case O_SPIKE:                                   /* a point ends the run: it stands out in any light, and near the bat in none */
            if (l || world_glint(w, o))                 /* (in the dark it twinkles, red and white: daylight on the screen) */
                spr(SPR_TIP + (!l && (t / 8) & 1), x - 8, y - (o->flip ? 15 : 0), 1, world_glint(w, o) ? -1 : pal, o->flip ? 0 : RS_SPR_VFLIP);
            break;
        case O_FIG:
            if (l) spr(SPR_FIG, x - 8, y - 8 + hu_bob(u, 50, 2), 1, pal, 0);
            break;
        case O_OWL:
            draw_owl(o, x, y, t, l != L_DARK && l != L_LOW);
            break;
        case O_CRYSTAL: {
            int sings = o->state == S_HEARD, fl = o->flip ? RS_SPR_VFLIP : 0;
            if (sings) {
                int r = o->t * RING_V;
                for (int k = 0; k < 16 && r < SING_R + 30; k++) {       /* its own ring: sparks */
                    static const int8_t c16[16] = {64, 59, 45, 24, 0, -24, -45, -59, -64, -59, -45, -24, 0, 24, 45, 59};
                    hu_sparkle(x - 4 + c16[k] * r / 64, y - 4 + c16[(k + 12) & 15] * r / 64, (t / 4 + k) & 1, 2);
                }
                if (SING_T - o->t > 60 || (o->t / 5) & 1) hu_sparkle(x - 4 + hu_bob(t, 30, 7), y - 4 + (o->flip ? 12 : -12) + hu_bob(t + 9, 22, 3), (t / 5) & 1, 2);
            }
            if (l || sings) spr(SPR_CRYSTAL + sings, x - 8, y - 9 + 2 * o->flip, 1, sings ? -1 : pal, fl);
            else if (o->state == S_REST) {              /* a glint in the dark: something is there */
                spr(SPR_CRYSTAL, x - 8, y - 9 + 2 * o->flip, 1, PAL_DIM, fl);
                if (u % 48 < 12) hu_sparkle(x - 4, y - 5, (u / 6) & 1, 2);
            }
            break;
        }
        case O_STONE:
            if (o->state == S_DONE) {
                if (o->t < 26) for (int k = 0; k < 4; k++) {
                    static const int8_t vx[4] = {-6, -2, 3, 6};
                    int up = o->t * (10 + k * 2) / 8 - o->t * o->t / 10;
                    spr(SPR_BIT + (k & 1), x - 4 + vx[k] * o->t / 6, y - 4 - (up > 0 ? up : 0), 1, -1, 0);
                }
                if (o->t < 9) spr(SPR_PUFF + o->t / 3, x - 4, y - 6, 1, -1, 0);
            } else if (l || o->state != S_REST) {
                int shake = o->state == S_HEARD ? (o->t / 2) % 2 * 2 - 1 : 0;
                spr(SPR_STONE, x - 8 + shake, y - 7, 1, o->state != S_REST ? -1 : pal, 0);
                if (shake > 0) spr(SPR_BIT + 1, x - 8 + (o->t * 5) % 12, y + 4 + o->t / 2, 1, -1, 0);
            }
            break;
        default:
            break;
        }
    }
}

/* the score alone; beside it, clear of the app's buttons, the moon that grows with the silence: what a moth is worth */
static void draw_hud(const world *w)
{
    int top = rs_screen_top(), m = world_moon(w), mx, my;
    if (tall()) {
        int mid = RS_SCREEN_W / 2, low = -top;          /* the sky's height */
        hu_number(w->score, mid, top + 10, 3);
        mx = mid - 16 + 44, my = low > 90 ? -(low - 50) / 2 - 16 : 0;
    } else {
        hu_number(w->score, RS_SCREEN_W / 2, 10, 3);
        mx = RS_SCREEN_W / 2 + 44, my = 0;
    }
    if (m < MOON_MAX && w->squeaks && moon_t > 0 && (w->quiet / Q8) % MOON_STEP > MOON_STEP - 6) my -= 1;
    int nx = tall() ? mx + 9 : mx + 35, ny = tall() ? my + 35 : 12;     /* "+N": what a moth is worth now */
    spr(SPR_NUM, nx, ny, 3, -1, 0);
    spr(SPR_NUM + 1 + m, nx + 7, ny, 3, -1, 0);
    spr(SPR_MOON + m - 1, mx, my - (moon_t > 0 ? hu_bob(12 - moon_t, 12, 3) : 0), 0, -1, 0);
    if (m == MOON_MAX && (w->t / 8) % 6 < 2) hu_sparkle(mx + ((w->t / 48) & 1 ? 26 : 0), my + ((w->t / 48) % 3) * 9 + 2, (w->t / 8) & 1, 1);
}

/* the first seconds without a word: up and down; then, in the dark, a squeak; then, who has only squeaked: up and down again */
static void draw_hint(const world *w, const view *v)
{
    int by = (int)(w->y / Q8), x = BAT_X + 26, u = w->t % 64, dark = !world_light(w, w->cam / Q8 + BAT_X + 40, 128);
    if (w->over_t) return;
    int only = w->squeaks > (v->taught ? 0 : 1) && w->since > 20 && w->since < 260;
    if (!v->steered && ((w->t < 200 && !dark) || only)) {
        int dy = hu_bob(w->t, 64, 16);
        spr(SPR_ARROW, BAT_X - 8, by - 34 - (u < 32) * 2, 3, -1, 0);
        spr(SPR_ARROW, BAT_X - 8, by + 18 + (u >= 32) * 2, 3, -1, RS_SPR_VFLIP);
        if (v->touch) spr(SPR_HAND + 1, x, by - 6 + dy, 3, -1, 0);
        else hu_glyph(HU_BTN_DPAD, x, by - 8, (w->t / 16) % 2, 3);
        return;
    }
    if (w->squeaks > 1 || (w->squeaks && v->taught)) { if (w->since < 260 || w->in_hall) return; }
    else if (w->since < 90 || (!dark && w->t < 230)) return;
    int press = u % 32 < 12;                            /* a tap, and the ring it makes */
    if (v->touch) spr(SPR_HAND + press, x, by - 2, 3, -1, 0);
    else hu_glyph(HU_BTN_A, x, by - 8, press, 3);
    if (press) for (int k = 0; k < 8; k++) {
        static const int8_t c8[8] = {16, 11, 0, -11, -16, -11, 0, 11};
        int r = 12 + (u % 32) * 2;
        hu_sparkle(BAT_X - 4 + c8[k] * r / 16, by - 4 + c8[(k + 6) & 7] * r / 16, k & 1, 3);
    }
}

/* ---- the UI ---------------------------------------------------------------------------------------------------------- */
static void draw_title(int t, int best)
{
    if (!ht_narrow()) {
        if (shown_state != ST_TITLE) hu_logo(TITLE, title_ramps, 2, 2, 0);
        hu_title_draw(t, best);
        hu_title_sprites(t, NULL, NULL);
        return;
    }
    ht_title tc = {HTR(PLAY), 1, HT_ROW_SLOTS, 0, NULL, 1};
    ht_title_out o;
    if (shown_state != ST_TITLE) ht_logo(TITLE, title_ramps, 2, HT_ROW_LOGO, 0);
    ht_title_draw(&tc, t, best, &o);
    ht_title_sprites(&tc, &o, t, NULL, NULL);
}

static void draw_over(const world *w, const view *v, int slide)
{
    static const int medals[4] = MEDAL_SCORES;
    int first = shown_state != ST_OVER || v->st_t == RETRY_LOCK, t = v->st_t, medal = hu_medal_of(w->score, medals);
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
    /* the bat: a medal, a loop of joy; or head down, one eye open for the next time */
    int x = ht_narrow() ? RS_SCREEN_W / 2 : 38, y = ht_narrow() ? 232 : 110;
    if (medal || v->new_best) spr(SPR_B_CHEER + (t / 7) % 2, x - 16, y - 12 + hu_bob(t, 48, 5) + slide, 3, -1, 0);
    else spr(SPR_B_HANG + ((t / 50) % 3 == 2), x - 8, (ht_narrow() ? 210 : GROUND + 4) - slide, 3, -1, 0);
}

void draw_frame(const world *w, const view *v)
{
    int state = v->state, play = state == ST_PLAY || state == ST_DEAD;
    int slide = state == ST_OVER ? hu_slide_in(v->st_t, 20, 200) : 0, pin = state == ST_TITLE ? HT_PIN_TITLE : HT_PIN_PANEL;
    ht_pin(play ? HT_PIN_OFF : pin);                    /* a phone: the title and the panels where every game has them */
    cam_px = w->cam / Q8;
    int red = play && knock_age(w) < 26 ? clampi((26 - knock_age(w)) * 14, 0, 200) : 0;
    for (int i = 0; i < 3; i++) air[i] = (uint8_t)(AIR[i] + (OUCH[i] - AIR[i]) * red / 256);
    if (w->events & EV_MOON) moon_t = 12;
    else if (moon_t > 0 && !v->paused) moon_t--;
    rs_bg_scroll(RS_BG1, 0, -slide);
    rs_bg_scroll(RS_BG3, (int)cam_px - hu_shake_x(), -hu_shake_y());
    theme_load(play || state == ST_OVER ? w->stage & 3 : -1);
    draw_cave(w);
    draw_ring(w, 0);

    if ((play ? ST_PLAY : state) != shown_state || v->best != shown_best) {
        hu_clear();
        shown_state = -1;
    }
    rs_oam_clear();
    if (state == ST_TITLE) draw_title(v->st_t, v->best);
    if (state == ST_OVER) draw_over(w, v, slide);
    shown_state = play ? ST_PLAY : state;
    shown_best = v->best;
    ht_pause(v->paused, 13);
    rs_bg_enable(RS_BG1, !play || v->paused);           /* (nothing in it in a run: the HUD is sprites) */
    if (play) {
        draw_hud(w);
        if (state == ST_PLAY) draw_hint(w, v);
        draw_pops(w);
    } else if (state == ST_TITLE) {
        int up = ht_narrow() ? rs_screen_top() + 44 : -1;
        spr(SPR_MOON + 3, ht_narrow() ? RS_SCREEN_W / 2 - 16 : 236, up, 0, -1, 0);
    }
    if (play) draw_knock(w);
    if (state != ST_OVER) draw_bat(w);
    draw_things(w);
}

/* ---- save states (main.c) ---- */
/* a state saved on a screen of another size brings that size's maps and tiles: this screen's again, the UI redrawn */
void draw_state_loaded(void)
{
    int shape = ht_shape_reset();
    if (!shape && rs_bg_map_w(RS_BG3) == map_w() && rs_bg_map_h(RS_BG4) == (tall() ? 64 : 32)) return;
    maps_setup();
    shown_state = -1;
}

#define S(v) rs_state_var("draw." #v, &(v), sizeof(v))
void draw_state(void)
{
    S(shown_state); S(shown_best); S(shown_theme); S(rock_to); S(scene_to); S(rock); S(owner); S(pool_at);
    S(cam_px); S(ring_x); S(ring_y); S(ring_out); S(ring_in); S(moon_t); S(air);
    RS_STATE_RASTER(raster);
}
#undef S
