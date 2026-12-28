/*
 * Magpie Heist: video. A room of a museum at night, seen from above (DESIGN.md "Screen and layers"):
 *   BG1 the UI (the house kit); BG2 the light: the very picture the rules look the bird up in (world.lit), a tile of the
 *   video memory drawn anew for each 8x8 px it fills in part, added to the colours under it; BG3 the room, 13 x 13 cells
 *   of 16 px in its walls; BG4 the night outside; sprites: the magpie (OBJ 0), the watchmen (OBJ 1; OBJ 4 those with a
 *   lantern), the props (OBJ 2), the kit's (OBJ 3). Those on the floor are under the light (priority 1), signs over it.
 * Widescreen: more night, the same room. A phone held upright: a zoomed screen of 496 lines, the score over the room, the
 * stick and the button under it. The play is the same everywhere.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/magpieheist/LICENSE.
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
    {RS_RGB8(196, 252, 244), RS_RGB8(74, 200, 220), RS_RGB8(36, 120, 186)},
    {RS_RGB8(255, 236, 150), RS_RGB8(250, 186, 66), RS_RGB8(206, 112, 48)}};
static const char TITLE[] = "MAGPIE HEIST";

#define ROOM_X      56          /* the room's place on the stage; its walls: 8 px round it, 24 over it */
#define ROOM_Y      24
#define WALL_L      (ROOM_X - 8)
#define WALL_R      (ROOM_X + ROOM_PX + 8)
#define ABOVE       56          /* a phone held upright: the lines above the 240 of the stage (a multiple of 8) */
#define TOUCH_TILE  (KIT_OBJ_TILE + HU_OBJ_TILES)       /* the kit's stick and button, after its other sprites */
#define PAL_ROOM    1           /* 1 the room, 2 its cases, 3 the window */
#define PAL_LIGHT   4
#define PAL_NIGHT   7
#define PAL_CURATOR 4           /* OBJ */
#define PAL_DARK    5           /* OBJ: the magpie in the dark, where nobody sees it */
#define LT          (GW * 2)    /* the room in tiles of 8 px */
#define POOL        4           /* the light's tiles: 0 none, 1 warm, 2 cool, 3 both, from 4 on drawn anew each frame */
#define POOL_MAX    (VR_BG3 - VR_BG2 - POOL)

static int shown_state = -1, shown_best = -1, shown_room = -1, shown_sign;
static int shown_wing = -1, shown_red = -1;     /* the wing whose colours are loaded, how red */
static uint8_t shown_cell[CELLS];               /* the tile (T_*) on each of the room's cells, 255: none */
static uint8_t shown_win = 255;
static uint16_t shown_light[LT * LT];
static int iris_r, iris_x, iris_y;              /* the picture is black out of this circle; r < 0: no iris (for the raster) */
static int clip_y0, clip_y1, room_on;            /* the lines of the room (of the title's light); is there a room? (for the raster) */
static int drift, city_y;                       /* the clouds' way; the first line of the town's roofs (for the raster) */
static uint32_t lit_rows;                       /* the rows of 8 px of the light's picture that have any in them (for the raster) */
static int light_sy;                            /* ... and how far down that picture is scrolled */
static uint8_t spread[256][4];                  /* 8 pixels of a bit each as 4 bytes of two pixels */

static int tall(void) { return rs_screen_height() > RS_SCREEN_H; }

static void raster(int line, void *user)
{
    (void)user;
    if (ht_narrow() && shown_state == ST_OVER) rs_bg_enable(RS_BG1, ht_pin_line(HT_PIN_PANEL, line));   /* (the panel slides in: once, not twice) */
    if (iris_r >= 0) {
        int dy = line - iris_y, w = dy * dy < iris_r * iris_r ? isqrt(iris_r * iris_r - dy * dy) : 0;
        rs_window(0, iris_x - w, iris_x + w);
    }
    int first = line <= rs_screen_top();
    if (first || line == 0 || line == 256 || line == city_y)           /* the town; over it the sky, which drifts */
        rs_bg_scroll(RS_BG4, line >= city_y ? 0 : drift, line >= city_y ? 256 - city_y : line < 0 ? 256 : line < 256 ? 0 : -256);
    if (first || line == clip_y0 || line == clip_y1) {
        int in = line >= clip_y0 && line < clip_y1;
        rs_bg_enable(RS_BG3, in && room_on);            /* (its map repeats below; off, it costs nothing) */
    }
    int row = (line + light_sy - ROOM_Y) >> 3;          /* the light: only the lines that have some */
    rs_bg_enable(RS_BG2, line >= clip_y0 && line < clip_y1 && row >= 0 && row < LT && (lit_rows >> row & 1));
}

/* ---- the maps ----------------------------------------------------------------------------------------------------------- */
static int map_w(void) { return rs_screen_width() > 512 ? 128 : 64; }

static void maps_setup(void)
{
    rs_bg_setup(RS_BG1, map_w(), 64, VR_BG1);           /* (64 rows: the panels slide in from under the screen) */
    rs_bg_setup(RS_BG2, 64, 32, VR_BG2);                /* (64 columns: seen once on the widest screen) */
    rs_bg_setup(RS_BG3, 64, 32, VR_BG3);
    rs_bg_setup(RS_BG4, 32, 64, VR_BG4);                /* the sky; from row 32 on the town */
    memset(shown_cell, 255, sizeof shown_cell);
    memset(shown_light, 0, sizeof shown_light);
    shown_win = 255;
    shown_wing = -1;
    for (int l = 0; l < 4; l++) rs_bg_enable(l, 1);
    for (int y = 0; y < 32; y++)
        for (int x = 0; x < 32; x++) {
            rs_bg_put(RS_BG2, x, y, RS_MAP(0, PAL_LIGHT, 0, 0, 0));
            rs_bg_put(RS_BG2, x + 32, y, RS_MAP(0, PAL_LIGHT, 0, 0, 0));
            rs_bg_put(RS_BG4, x, y, RS_MAP(gm_night_map[(y & 7) * 8 + (x & 7)], PAL_NIGHT, 0, 0, 0));
            rs_bg_put(RS_BG4, x, y + 32, RS_MAP(y < 7 ? gm_city_map[y * 16 + (x & 15)] : 0, PAL_NIGHT, 0, 0, 0));
        }
}

void draw_init(void)
{
    static const rs_color light[6] = {0, RS_RGB8(88, 78, 0), RS_RGB8(150, 136, 40), RS_RGB8(12, 84, 84), RS_RGB8(64, 160, 152), RS_RGB8(124, 128, 72)};
    uint8_t shared[4][32];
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
    rs_tiles_load(VR_BG3, gm_room_tiles, gm_room_tile_count);
    rs_tiles_load(VR_BG4, gm_night_tiles, gm_night_tile_count);
    for (int k = 0; k < 4; k++) memset(shared[k], (k == 1 ? 1 : k == 2 ? 3 : k == 3 ? 5 : 0) * 0x11, 32);
    rs_tiles_load(VR_BG2, shared[0], 4);
    for (int b = 0; b < 256; b++)
        for (int i = 0; i < 8; i++) if (b >> i & 1) spread[b][i / 2] |= i & 1 ? 1 : 16;
    maps_setup();
    rs_obj_base(VR_OBJ);
    rs_tiles_load(VR_OBJ, gm_obj_tiles, gm_obj_tile_count);
    rs_pal_load(RS_PAL_OBJ(0), gm_obj_pals, 48);        /* (the kit loaded OBJ 3) */
    rs_pal_load(RS_PAL_OBJ(PAL_CURATOR), gm_obj_pals + PAL_CURATOR * 16, 16);
    for (int i = 0; i < 16; i++) rs_pal_set(RS_PAL_OBJ(PAL_DARK) + i, hu_lerp_color(gm_obj_pals[i], RS_RGB8(64, 78, 160), 116));
    rs_pal_load(RS_PAL_BG(PAL_LIGHT), light, 6);
    rs_math(RS_MATH_ADD, RS_MATH_BG2, 0);
    iris_r = -1;
    rs_raster(raster, NULL);
}

/* a wing's colours; red 0 .. 256: the alarm's lamps */
static void wing_load(int wing, int red)
{
    if (wing == shown_wing && red == shown_red) return;
    rs_color c = RS_RGB8(255, 84, 72);
    for (int i = 1; i < 16; i++) {
        rs_pal_set(RS_PAL_BG(PAL_ROOM) + i, hu_lerp_color(gm_wing_pal[wing][i], c, red));
        for (int k = 0; k < 2; k++)                     /* the cases and the window stand on the same floor */
            rs_pal_set(RS_PAL_BG(PAL_ROOM + 1 + k) + i, hu_lerp_color(i <= 4 ? gm_wing_pal[wing][i] : gm_thing_pals[k * 16 + i], c, red));
        if (i <= 3) rs_pal_set(RS_PAL_BG(PAL_NIGHT) + i, gm_night_pal[wing][i - 1]);
    }
    rs_pal_load(RS_PAL_BG(PAL_NIGHT) + 4, gm_city_pal, 3);
    rs_pal_set(0, gm_night_pal[wing][0]);
    shown_wing = wing;
    shown_red = red;
}

/* ---- the light ------------------------------------------------------------------------------------------------------------- */
/* the picture of the rules on BG2: 1 px of its rim brighter, warm and cool light in two colours */
static void draw_light(const litmap *lit)
{
    static const litmap none;
    uint32_t rim[2][8][7];
    int used = 0;
    lit_rows = 0;
    for (int ty = 0; ty < LT; ty++) {
        const uint32_t *row[2][8];
        uint32_t any = 0;
        for (int p = 0; p < 2; p++)
            for (int k = 0; k < 8; k++) {
                int y = ty * 8 + k;
                const uint32_t *m = lit ? lit[p][y] : none[0], *up = lit && y ? lit[p][y - 1] : m, *dn = lit && y < ROOM_PX - 1 ? lit[p][y + 1] : m;
                row[p][k] = m;
                for (int i = 0; i < 7; i++) {
                    uint32_t l = m[i] << 1 | (i ? m[i - 1] >> 31 : 1), r = m[i] >> 1 | (i < 6 ? m[i + 1] << 31 : 0x8000);
                    any |= m[i];
                    rim[p][k][i] = m[i] & ~(up[i] & dn[i] & l & r);
                }
            }
        lit_rows |= (uint32_t)!!any << ty;
        for (int tx = 0; tx < LT; tx++) {
            uint16_t e = 0;
            int i = tx >> 2, s = (tx & 3) * 8;
            if (any) {
                uint32_t a = 0, b = 0, na = 255, nb = 255, edge = 0;
                for (int k = 0; k < 8; k++) {
                    uint32_t w = row[0][k][i] >> s & 255, c = row[1][k][i] >> s & 255;
                    a |= w, b |= c, na &= w, nb &= c;
                    edge |= (rim[0][k][i] | rim[1][k][i]) >> s & 255;
                }
                if (!edge && (!a || na == 255) && (!b || nb == 255)) e = (uint16_t)((a ? 1 : 0) + (b ? 2 : 0));
                else if (used < POOL_MAX) {
                    uint8_t t[32];
                    for (int k = 0; k < 8; k++) {
                        uint32_t w = row[0][k][i] >> s & 255, c = row[1][k][i] >> s & 255, both = w & c;
                        uint32_t wr = rim[0][k][i] >> s & 255 & ~c, cr = rim[1][k][i] >> s & 255 & ~w;
                        w &= ~both, c &= ~both;
                        const uint8_t *b0 = spread[(w & ~wr) | (c & ~cr) | both], *b1 = spread[wr | (c & ~cr)], *b2 = spread[cr | both];
                        for (int j = 0; j < 4; j++) t[k * 4 + j] = (uint8_t)(b0[j] | b1[j] << 1 | b2[j] << 2);
                    }
                    e = (uint16_t)(POOL + used);
                    rs_tiles_load(VR_BG2 + POOL + used++, t, 1);
                }
            }
            if (shown_light[ty * LT + tx] == e) continue;
            shown_light[ty * LT + tx] = e;
            rs_bg_put(RS_BG2, (ROOM_X / 8 + tx) & 63, ROOM_Y / 8 + ty, RS_MAP(e, PAL_LIGHT, 0, 0, 0));
        }
    }
}

/* ---- the room ------------------------------------------------------------------------------------------------------------ */
static int cell_x(int c) { return ROOM_X + c % GW * CELL + CELL / 2; }  /* a cell's centre, on the stage */
static int cell_y(int c) { return ROOM_Y + c / GW * CELL + CELL / 2; }

static int is_tall(const grid *g, int x, int y)
{
    if (x < 0 || x >= GW || y < 0 || y >= GH || g->solid[y * GW + x] != C_TALL) return 0;
    for (int i = 0; i < g->watchers; i++) if (g->kind[i] == WK_CAMERA && g->way[i].cell[0] == y * GW + x) return 0;
    return 1;
}
static int is_face(const grid *g, int x, int y) { return is_tall(g, x, y) && !is_tall(g, x, y + 1); }

static int cell_tile(const world *w, int c)
{
    const grid *g = &w->g;
    int x = c % GW, y = c / GW, f = w->room / WING_ROOMS;
    unsigned h = (unsigned)(x * 5 + y * 11 + w->room * 3);
    if (is_face(g, x, y)) return T_FACE0A + f * 3 + (int)(h % 5 < 3 ? h % 3 : 0);
    if (is_tall(g, x, y))
        return T_TOP0 + !is_tall(g, x, y - 1) + 2 * (!is_tall(g, x + 1, y) || is_face(g, x + 1, y)) + 8 * (!is_tall(g, x - 1, y) || is_face(g, x - 1, y));
    if (g->solid[c] == C_TALL) return T_POST;
    if (g->solid[c]) return T_CASEA + (int)(h % 4);
    for (int i = 0; i < g->holes; i++) if (g->hole[i] == c) return T_VENT;
    if (g->creak[c]) return w->b.state != B_HOP && w->b.from == c ? T_CREAKED : T_CREAK;
    if (c == g->exit && world_open(w)) return T_SILL;
    return T_FLOOR0A + f * 2 + (f == 0 || f == 1 || f == 3 ? (x + y) & 1 : (int)(h >> 1 & 1));
}

static void put8(int x, int y, int tile, int q) { rs_bg_put(RS_BG3, x & 63, y, gm_meta[tile][q]); }

static void draw_room(const world *w)
{
    int win = world_open(w) || w->phase == PH_OUT ? T_OPEN : w->phase == PH_ALARM ? T_GRILLE : T_SHUT, f = w->room / WING_ROOMS;
    if (shown_win == 255 || shown_room != w->room * 2 + w->mirror) {  /* the walls round it */
        for (int x = WALL_L / 8; x < WALL_R / 8; x++) {
            put8(x, 0, T_FTOP, x & 1), put8(x, 29, T_FTOP, 2 + (x & 1));
            for (int y = 1; y < 3; y++) put8(x, y, T_FACE0A + f * 3 + (x / 2 % 3 == 1 ? x / 6 % 2 + 1 : 0), (y - 1) * 2 + (x + 1) % 2);
        }
        for (int y = 1; y < 29; y++) put8(WALL_L / 8, y, T_FSIDE, y & 1 ? 0 : 2), put8(WALL_R / 8 - 1, y, T_FSIDE, y & 1 ? 1 : 3);
        shown_win = 254;
    }
    if (win != shown_win) {
        for (int q = 0; q < 4; q++) put8(ROOM_X / 8 + w->g.exit % GW * 2 + (q & 1), 1 + (q >> 1), win, q);
        shown_win = (uint8_t)win;
    }
    for (int c = 0; c < CELLS; c++) {
        int t = cell_tile(w, c);
        if (t == shown_cell[c]) continue;
        shown_cell[c] = (uint8_t)t;
        for (int q = 0; q < 4; q++) put8(ROOM_X / 8 + c % GW * 2 + (q & 1), ROOM_Y / 8 + c / GW * 2 + (q >> 1), t, q);
    }
}

/* ---- sprites -------------------------------------------------------------------------------------------------------- */
static void spr(int id, int x, int y, int prio, int pal, int flags)
{
    const gm_sprite_def *d = &gm_spr[id];
    if (x <= rs_screen_left() - (int)d->w || x >= rs_screen_right() || y <= rs_screen_top() - (int)d->h ||
        y >= rs_screen_bottom()) return;
    rs_spr(x, y, d->tile, d->w, d->h, pal >= 0 ? pal : d->pal, prio, flags);
}

/* Its feet decide (play.c): in the dark it is a blue shadow, even with a torch on its head; in the light all its colours
 * show, and it is seen. */
static void draw_bird(const world *w, int t)
{
    const bird *b = &w->b;
    int pal = w->phase <= PH_PLAY && !w->seen ? PAL_DARK : -1;
    int x = ROOM_X + b->x, y = ROOM_Y + b->y - b->z, fly = w->phase == PH_ALARM, flip = b->dir == D_LEFT ? RS_SPR_HFLIP : 0, k = b->t * 2 / (b->dur ? b->dur : 1);
    if (b->state == B_GONE) {                           /* out of the window, up into the night */
        int u = w->t, up = u * u / 6;
        if (u > 30) return;
        spr(SPR_M_FLYUP + (u / 4) % 2, x - 16, y - 16 - up, 3, -1, 0);
        return;
    }
    if (b->state == B_CAUGHT) {
        spr(SPR_NET + 1, x - 14, y - 13, 2, -1, 0);
        spr(SPR_M_CAUGHT, x - 12, y - 15, 2, -1, 0);
        return;
    }
    if (b->state == B_FLAP || (fly && b->state == B_HOP)) {
        int id = b->dir == D_UP ? SPR_M_FLYUP : b->dir == D_DOWN ? SPR_M_FLYDOWN : SPR_M_FLY;
        spr(id + (t / (b->state == B_FLAP ? 3 : 4)) % 2, x - 16, y - 15, 2, pal, flip);
    } else if (fly) {
        spr((b->dir == D_UP ? SPR_M_FLYUP : b->dir == D_DOWN ? SPR_M_FLYDOWN : SPR_M_FLY) + (t / 5) % 2, x - 16, y - 18, 2, -1, flip);
    } else {
        int up = b->state == B_HOP, id = b->dir == D_UP ? SPR_M_UP + up : b->dir == D_DOWN ? SPR_M_DOWN + up : SPR_M_SIDE + (up ? 2 + (k > 0 && b->t > b->dur - 2) : (t / 50) % 3 == 2);
        spr(id, x - 12, y - 17, 2, pal, flip);
    }
    spr(SPR_SHADE, x - 8, ROOM_Y + b->y + 1, 2, -1, 0);
}

static void draw_watcher(const world *w, const watcher *v)
{
    int x = ROOM_X + v->x, y = ROOM_Y + v->y, d = ((v->ang + 128) & 1023) >> 8, chase = v->mode == M_CHASE, walk;
    int pal = v->kind == WK_LANTERN ? PAL_CURATOR : -1, flip = d == 2 ? RS_SPR_HFLIP : 0, dx = d == 0 ? 1 : d == 2 ? -1 : 0;
    if (v->kind == WK_CAMERA) {
        static const uint8_t pic[8] = {0, 1, 2, 1, 0, 4, 3, 4};
        int e = ((v->ang + 64) & 1023) >> 7;
        spr(SPR_CAM + pic[e], x - 8, y - 15, 2, -1, e >= 3 && e <= 5 ? RS_SPR_HFLIP : 0);
        return;
    }
    if (v->kind == WK_SPOT) {                           /* where a lamp that is out will shine again */
        if (!v->off || w->phase > PH_PLAY || (w->t / 6) % 2) return;
        spr(SPR_MARK, x - 17, y - 17, 2, -1, 0), spr(SPR_MARK, x + 9, y - 17, 2, -1, RS_SPR_HFLIP);
        spr(SPR_MARK, x - 17, y + 9, 2, -1, RS_SPR_VFLIP), spr(SPR_MARK, x + 9, y + 9, 2, -1, RS_SPR_HFLIP | RS_SPR_VFLIP);
        return;
    }
    if (v->mode == M_NET || w->phase == PH_CAUGHT) {
        int hit = v->mode == M_NET && v->t >= NET_T;
        if (v->mode == M_NET && !hit) spr(SPR_NET, x - (dx < 0 ? 2 : 22), y - 32, 3, -1, flip);
        if (hit && !v->net_hit) spr(SPR_NET + 1, x - 12 + (dx ? dx * 16 : 0), y - 12 + (d == 1 ? 14 : d == 3 ? -14 : 2), 2, -1, flip);
        spr(SPR_G_NET + hit, x - 12, y - 18, 2, pal, flip);
        return;
    }
    if (chase && v->t < SURPRISE_T) {
        spr(SPR_SAY + 1, x - 4, y - 34 - (v->t < 6 ? 6 - v->t : 0), 3, -1, 0);
        spr(SPR_G_SHOCK, x - 12, y - 18 - (v->t < 8 ? 3 : 0), 2, pal, 0);
        return;
    }
    if (v->mode == M_HEAR || v->mode == M_GO || (v->mode == M_LOOK && (v->t / 10) % 3)) spr(SPR_SAY, x - 4, y - 34, 3, -1, 0);
    walk = v->walk / (chase ? 4 : 7) % 2;
    if (v->kind == WK_LANTERN && !chase) spr(SPR_LANTERN, x + (dx ? dx * 11 : 9) - 4, y - 9 + walk, 2, -1, 0);
    else if (!chase) spr(SPR_TORCH + (dx ? 0 : d == 3 ? 1 : 2), x + (dx ? dx * 10 : d == 3 ? 5 : -5) - 4, y - 6 + (d == 3 ? -7 : d == 1 ? 3 : 0), 2, -1, flip);
    if (chase) spr(SPR_NET, x - (dx < 0 ? 0 : 24), y - 28 + walk, 2, -1, flip);
    int still = v->mode == M_LOOK || v->mode == M_HEAR || v->mode == M_WAIT || v->from == v->to;
    int id = d == 1 ? SPR_G_DOWN + (still ? 0 : walk) : d == 3 ? SPR_G_UP + (still ? 0 : walk) : SPR_G_SIDE + (still ? 0 : 1 + walk);
    spr(id, x - 12, y - 18 + (still && (w->t / 24) % 2 && d == 1), 2, pal, flip);
}

static void draw_loot(const world *w)
{
    for (int i = 0; i < w->g.loots; i++) {
        int x = cell_x(w->g.loot[i]), y = cell_y(w->g.loot[i]), t = w->frames + i * 23;
        if (w->got >> i & 1) continue;
        if (i) {
            spr(SPR_COIN + (t / 7) % 4, x - 8, y - 9, 2, -1, 0);
            continue;
        }
        if ((t / 7) % 9 < 3 && w->phase != PH_OUT) hu_sparkle(x - 8 + (t / 63) % 3 * 5, y - 13 + (t / 63) % 2 * 6, (t / 7) & 1, 3);
        spr(SPR_JEWEL + w->room / WING_ROOMS, x - 8, y - 11 + hu_bob(t, 50, 1), 2, -1, 0);
    }
}

/* everybody, the lowest on the screen in front */
static void draw_actors(const world *w, int t)
{
    int order[WATCH_MAX + 1], n = w->nw + 1;            /* w->nw: the bird */
    for (int i = 0; i < n; i++) {
        order[i] = i;
        for (int j = i; j > 0; j--) {
            int a = order[j - 1], b = order[j], ya = a < w->nw ? w->w[a].y : w->b.y, yb = b < w->nw ? w->w[b].y : w->b.y;
            if (ya > yb || (ya == yb && a == w->nw)) break;
            order[j - 1] = b, order[j] = a;
        }
    }
    for (int i = 0; i < n; i++) {
        if (order[i] < w->nw) draw_watcher(w, &w->w[order[i]]);
        else draw_bird(w, t);
    }
}

/* how far a noise is heard: a ring of dots runs out to it */
static void draw_noise(const world *w)
{
    int t = w->noise_t, r = t < 12 ? w->noise_r * (t + 1) / 12 : w->noise_r;
    if (t >= 24 || w->phase != PH_PLAY) return;
    for (int i = 0; i < 24; i++) {
        int a = i * 1024 / 24 + 11, x = w->noise_x + isin(a + 256) * r / 4096, y = w->noise_y + isin(a) * r / 4096;
        if (x < 0 || y < 0 || x >= ROOM_PX || y >= ROOM_PX) continue;
        spr(SPR_RING + (t > 16), ROOM_X + x - 4, ROOM_Y + y - 4, 3, -1, 0);
    }
}

/* ---- the HUD: the moon over the room; the score (beside the room, or over it on a phone held upright) ---- */
static int hud_rx(void) { return (WALL_R + rs_screen_right()) / 2; }
#define SIGN_Y      190         /* what A does, for a pad: beside the room */
static int sign_x(void) { return hud_rx() < 294 ? 294 : hud_rx(); }

static void draw_hud(const world *w)
{
    int top = rs_screen_top(), alarm = w->phase == PH_ALARM, low = w->moon <= 8 * SEC;
    int y2 = top + 30 < -24 ? top + 30 : -24;           /* (a tablet has less room over the room) */
    int ex = tall() ? RS_SCREEN_W / 2 - 17 : hud_rx() - 17, ey = tall() ? y2 : 58, left = (ALARM_T - w->t + SEC - 1) / SEC;
    int last = w->phase == PH_PLAY && w->moon <= 5 * SEC;       /* the moon's last seconds, counted where the alarm's are */
    if (alarm) {                                        /* seen: the ten seconds; or nobody saw it, the moon has set */
        spr(w->moon ? SPR_EYE + 1 : SPR_MOON + 1, ex, ey, 3, -1, 0);
        if (!w->moon && w->t < 40) spr(SPR_MOON + 1, ROOM_X + 184, -4 + w->t * w->t / 60, 3, -1, 0);
        if (left > 3 || (w->t / 5) % 3) hu_number_at(left, ex + 18, ey + 1, -1, 3);
        for (int i = 0; i < 12; i++) spr(SPR_PIP + (i * 60 < w->t + 60), ROOM_X + 12 + i * 16, 0, 3, -1, 0);
    } else if (w->phase == PH_CAUGHT && w->late) {      /* too late: that was it */
        spr(w->moon ? SPR_EYE + 1 : SPR_MOON + 1, ex, ey, 3, -1, 0);
        if ((w->t / 5) % 3) hu_number_at(0, ex + 18, ey + 1, -1, 3);
    } else if (w->phase <= PH_PLAY) {
        int at = 176 - 176 * w->moon / (w->moon_all ? w->moon_all : 1);
        if (!low || (w->t / 6) % 3) spr(SPR_MOON + low, ROOM_X + 8 + at, -4, 3, -1, 0);
        for (int i = 0; i < 12; i++) if (i * 16 > at + 6 || i * 16 < at - 14) spr(SPR_PIP + (i * 16 < at), ROOM_X + 12 + i * 16, 0, 3, -1, 0);
    }
    if (last) {
        spr(SPR_MOON + 1, ex, ey, 3, -1, 0);
        hu_number_at((w->moon + SEC - 1) / SEC, ex + 18, ey + 1, -1, 3);
    }
    if (tall()) {
        hu_number(w->score, RS_SCREEN_W / 2, top + 10, 3);
    }
    if (w->ghost && !last && !alarm && w->phase != PH_CAUGHT) {                           /* rooms in a row that nobody saw it in */
        spr(SPR_EYE, ex, ey, 3, -1, 0);
        hu_number_at(w->ghost, ex + 18, ey + 1, -1, 3);
    }
    if (tall()) return;
    hu_number(w->score, hud_rx(), 36, 3);
}

/* ---- the touch controls ------------------------------------------------------------------------------------------------------ */
static void draw_controls(const world *w, const view *v)
{
    int x, y;
    if (!v->touch) {                                    /* a pad: what A does, beside the room */
        if (tall() || rs_screen_width() < RS_SCREEN_W) return;
        hu_glyph(HU_BTN_A, sign_x() - 17, SIGN_Y, 0, 3);
        spr(SPR_WING, sign_x() + 1, SIGN_Y, 3, -1, 0);
        return;
    }
    hu_button_icon(&v->flap, &x, &y);
    spr(SPR_WING, x, y, 3, -1, 0);
    hu_button_draw(&v->flap, 0, TOUCH_TILE, 3);
    hu_stick_draw(&v->stick, TOUCH_TILE, 3);
    if (v->stick.finger || w->moved) return;            /* so: a finger pulls it */
    int u = w->t % 80, d = (w->t / 80) % 2, k = u < 20 ? u * 14 / 20 : u < 50 ? 14 : 0, dx = d ? k : 0, dy = d ? 0 : -k;
    x = rs_screen_visible_x0() - rs_screen_origin_x() + HU_BUTTON_DX, y = v->flap.y;
    if (u < 60) spr(SPR_HAND, x + dx - 5, y + dy + 2, 3, -1, 0);
    hu_stick_show(TOUCH_TILE, x, y, dx, dy, 3);
}

/* without a word: that is what we came for; that is the way out; and that is how to fly */
static void draw_hint(const world *w, const view *v)
{
    int bob = hu_bob(w->t, 32, 3), first = w->rooms_won < 2 && !w->night;
    if (w->phase != PH_PLAY && w->phase != PH_ALARM) return;
    if (first && !(w->got & 1) && w->phase == PH_PLAY) spr(SPR_ARROW, cell_x(w->g.loot[0]) - 8, cell_y(w->g.loot[0]) - 30 + bob, 3, -1, 0);
    if (world_open(w) && (first || w->phase == PH_ALARM || (w->t / 16) % 2)) spr(SPR_ARROW, cell_x(w->g.exit) - 8, cell_y(w->g.exit) + 10 - bob, 3, -1, RS_SPR_VFLIP);
    if (!w->rooms_won && !w->moved && !v->touch) hu_glyph(HU_BTN_DPAD, cell_x(w->g.start) + 14, cell_y(w->g.start) - 20, (w->t / 16) % 2, 3);
    if (w->rooms_won && !v->flapped && w->phase == PH_PLAY && w->t < 400 && (w->t / 20) % 2) {
        if (v->touch) spr(SPR_HAND, v->flap.x + 2, v->flap.y + 6, 3, -1, 0);
        else hu_sparkle(sign_x() + 12, SIGN_Y - 4, (w->t / 8) & 1, 3);
    }
}

/* out: what it was worth, a line after the other */
static void draw_worth(const world *w)
{
    int icon[4] = {SPR_COIN, SPR_JEWEL + w->room / WING_ROOMS, SPR_EYE, SPR_MOON}, n[4] = {w->last_loot, w->last_all, w->last_ghost, w->last_moon};
    int cx = RS_SCREEN_W / 2, y = 84, t = w->t - 14, rows = 0, left = !(w->got & 1);     /* left: it is out, the jewel is not */
    for (int i = 0; i < 4; i++) rows += n[i] || (i == 2 && w->last_seen) || (i == 1 && left);
    if (w->t == 12) hu_panel(14, 9, 12, (rows * 20 + 20) / 8);
    if (w->last_seen) icon[2] = w->moon ? SPR_EYE + 1 : SPR_MOON + 1;       /* (the alarm: seen, or the moon had set) */
    for (int i = 0; i < 4; i++) {
        if (!n[i] && !(i == 2 && w->last_seen) && !(i == 1 && left)) continue;
        if (t < 0) return;
        int in = t < 10 ? 12 - hu_ease_back(t, 10, 12) : 0;
        spr(icon[i], cx - 34, y + in, 3, i == 1 && left ? PAL_DARK : -1, 0);
        if (n[i] || (i == 1 && left)) {
            spr(SPR_PLUS, cx - 12, y + 4 + in, 3, -1, 0);
            hu_number_at(n[i], cx + 1, y + 1 + in, -1, 3);
        }
        y += 20, t -= 10;
    }
}

/* ---- the UI ---------------------------------------------------------------------------------------------------------- */
/* the title's little play on a shelf: a watchman shines his torch, the magpie stands in the shadow of a vase; he goes, and
 * so does the ring. The light is the game's own, shadow and all. */
static void draw_mascots(int cx, int y, int t)
{
    enum { LOOP = 430, HERE = 60, TURN = 190, GONE = 250, GRAB = 290, OFF = 350 };
    static grid g;
    static litmap lit[2];
    int u = t % LOOP, gx, left = u < TURN, bx = -52, bz = 0, id;
    for (int i = 0; i < 6; i++) spr(SPR_PLANK, cx - 96 + i * 32, y, 2, -1, 0);
    gx = u < HERE ? 126 - u : u < TURN + 12 ? 66 : 66 + (u - TURN - 12);
    if (u < TURN && u > HERE) gx -= (u - HERE) / 9;
    if (u >= TURN) gx -= (TURN - HERE) / 9;
    /* the bird */
    if (u < 40) bx = -110 + u * 58 / 40, bz = (u % 10) * (10 - u % 10) / 4, id = SPR_M_SIDE + 2;
    else if (u < GONE) id = SPR_M_SIDE + (u / 50 % 3 == 1);
    else if (u < GRAB) { int k = u - GONE; bx = -52 + k * 78 / 40; bz = k * (40 - k) * 46 / 400 + 14 * k / 40; id = SPR_M_FLY + (u / 4) % 2; }
    else if (u < OFF) bx = 26, bz = 14, id = SPR_M_HAPPY + (u / 8) % 2;
    else { int k = u - OFF; bx = 26 - k * 2; bz = 14 + k * k / 10; id = SPR_M_FLY + (u / 4) % 2; }
    if (u >= OFF) spr(SPR_JEWEL, cx + bx - 12, y - bz - 14, 3, -1, 0);
    else if (u < GRAB) {
        spr(SPR_JEWEL, cx + 18, y - 29 + hu_bob(t, 50, 1), 1, -1, 0);
        if ((t / 7) % 6 < 2) hu_sparkle(cx + 28, y - 30, (t / 7) & 1, 3);
    } else spr(SPR_JEWEL, cx + 18, y - 53 - (u / 8) % 2 * 3, 1, -1, 0);
    if (bz < 100) {
        int wide = gm_spr[id].w;
        spr(id, cx + bx - wide / 2, y - 23 - bz, 2, u >= 40 && u < GONE ? PAL_DARK : -1, u >= OFF ? RS_SPR_HFLIP : 0);
    }
    if (gx < 130) {
        int still = u >= HERE && u < TURN + 12 ? (u / 9) % 9 != 0 : 0;
        spr(SPR_TORCH, cx + gx + (left ? -10 : 10) - 4, y - 11, 2, -1, left ? RS_SPR_HFLIP : 0);
        spr(SPR_G_SIDE + (still ? 0 : 1 + (u / 7) % 2), cx + gx - 12, y - 23, 2, -1, left ? RS_SPR_HFLIP : 0);
    }
    spr(SPR_STAND, cx + 18, y - 15, 1, -1, 0);
    spr(SPR_VASE, cx - 38, y - 32, 1, -1, 0);
    /* his torch: the room's light, on a floor that stands upright */
    light_clear(lit[0]), light_clear(lit[1]);
    g.boxes = 1;
    g.shade[0] = (box){ROOM_PX / 2 - 36, 150 - 32, ROOM_PX / 2 - 17, 150};
    if (left) light_watcher(&g, lit, WK_GUARD, ROOM_PX / 2 + gx - 8, 150 - 8, 512 + (u > HERE ? isin((u - HERE) * 16) / 100 : 0));
    draw_light(lit);
    light_sy = ROOM_Y + 150 - y;
    rs_bg_scroll(RS_BG2, ROOM_X + ROOM_PX / 2 - cx, light_sy);
    clip_y0 = y - 60, clip_y1 = y;
}

static int bits(const uint32_t n[2])
{
    int k = 0;
    for (int i = 0; i < ROOMS; i++) k += n[i / 32] >> (i & 31) & 1;
    return k;
}

static void draw_title(const view *v)
{
    char s[24];
    int t = v->st_t, n = bits(v->nest);
    snprintf(s, sizeof s, "   %d/%d", n, ROOMS);         /* the jewels brought home, of all the museum's */
    if (!ht_narrow()) {
        if (shown_state != ST_TITLE) hu_logo(TITLE, title_ramps, 2, 2, 0);
        hu_title_draw(t, v->best);
        hu_title_sprites(t, NULL, NULL);
        hu_clear_rows(18, 1);
        if (n) {
            hu_text(hu_center(s, 0), 18, s);
            spr(SPR_JEWEL + (t / 90) % WINGS, RS_SCREEN_W / 2 - hu_width(s, 0) * 4 - 4, 140, 3, -1, 0);
        }
        draw_mascots(RS_SCREEN_W / 2, 130, t);
        return;
    }
    ht_title tc = {.verb = HTR(PLAY), .max_players = 1, .top = HT_ROW_SLOTS, .hint = n ? s : NULL, .airy = 1};
    ht_title_out o;
    if (shown_state != ST_TITLE) ht_logo(TITLE, title_ramps, 2, HT_ROW_LOGO - 1, 0);     /* (his light needs the row) */
    ht_title_draw(&tc, t, v->best, &o);
    ht_title_sprites(&tc, &o, t, NULL, NULL);
    if (n) spr(SPR_JEWEL + (t / 90) % WINGS, ht_mid_x() - hu_width(s, 0) * 4 - 4, o.gap_y1 - 4, 3, -1, 0);
    draw_mascots(ht_mid_x(), o.gap_y1 - 16, t);
}

static void draw_over(const world *w, const view *v, int slide)
{
    static const int medals[4] = MEDAL_SCORES;
    int t = v->st_t, first = shown_state != ST_OVER || t == RETRY_LOCK, medal = hu_medal_of(w->score, medals);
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

void draw_frame(const world *w, const view *v)
{
    int play = v->state == ST_PLAY, slide = v->state == ST_OVER ? hu_slide_in(v->st_t, 20, 200) : 0, phase = w->phase, red = 0;
    ht_pin(play ? HT_PIN_OFF : v->state == ST_TITLE ? HT_PIN_TITLE : HT_PIN_PANEL);
    rs_bg_scroll(RS_BG1, 0, -slide);
    light_sy = -hu_shake_y();
    rs_bg_scroll(RS_BG2, -hu_shake_x(), light_sy);
    rs_bg_scroll(RS_BG3, -hu_shake_x(), -hu_shake_y());
    drift = (int)(rs_frame_count() / 16 & 63);
    city_y = rs_screen_bottom() - (v->state == ST_TITLE && !tall() ? 0 : 56);     /* (not behind the credits) */
    room_on = v->state != ST_TITLE;
    clip_y0 = 0, clip_y1 = RS_SCREEN_H;

    if (v->state != shown_state || v->best != shown_best) {
        hu_clear();
        shown_state = -1;
    }
    rs_oam_clear();
    iris_r = -1;
    if (play && phase == PH_ENTER) iris_r = hu_ease_in(w->t, ENTER_T, 330), iris_x = cell_x(w->g.start), iris_y = cell_y(w->g.start);
    if (play && phase == PH_OUT && w->t > OUT_T - 26) iris_r = 330 - hu_ease_out(w->t - OUT_T + 26, 25, 330), iris_x = cell_x(w->g.exit), iris_y = 16;
    rs_clip_black(iris_r >= 0 ? RS_WIN1_OUT : 0);
    if (phase == PH_ALARM) red = 44 + isin(w->t * 1024 / 40) * 28 / 4096;
    else if (phase == PH_CAUGHT) red = 36;
    wing_load(v->state == ST_TITLE ? 0 : w->room / WING_ROOMS, v->state == ST_TITLE ? 0 : red);

    if (v->state == ST_TITLE) draw_title(v);
    if (v->state == ST_OVER) draw_over(w, v, slide);
    if (play && phase == PH_ENTER && w->t == 0) hu_clear();
    int sign = play && (phase == PH_ENTER || (phase == PH_PLAY && w->t < 40 && !w->moved));
    if (sign != shown_sign || shown_state != v->state) {        /* which room this is */
        char s[40];
        snprintf(s, sizeof s, "%s %d", HTR(LEVEL), w->stage + 1);
        if (v->state == ST_PLAY) hu_clear_rows(20, 2);
        if (sign) hu_text(ht_narrow() ? ht_center(s, 0) : hu_center(s, 0), 21, s);
        shown_sign = sign;
    }
    if (v->state != ST_TITLE) {
        if (play && !v->paused) {
            if (phase == PH_OUT) draw_worth(w);
            draw_hint(w, v);                            /* (first: the hand over the button) */
            draw_hud(w);
            if (phase == PH_PLAY && w->seen) {          /* it stands in the light: the eye opens */
                int x = ROOM_X + w->b.x, y = ROOM_Y + w->b.y;
                for (int i = 0; i < 4; i++) spr(SPR_PIP + (w->seen * 4 > i * world_seen_most(w) ? 0 : 1), x - 16 + i * 8, y - 26, 3, -1, 0);
                spr(SPR_EYE + 1, x - 8, y - 41, 3, -1, 0);
            }
            draw_noise(w);
            draw_controls(w, v);
        }
        draw_room(w);
        draw_light(phase == PH_PLAY || phase == PH_ENTER || phase == PH_OUT ? w->lit : NULL);
        draw_actors(w, w->frames);
        draw_loot(w);
    }
    rs_bg_enable(RS_BG1, !play || v->paused || sign || phase == PH_OUT);     /* (nothing in it while the bird is at work: the HUD is sprites) */
    shown_state = v->state;
    shown_best = v->best;
    if (v->state != ST_TITLE) shown_room = w->room * 2 + w->mirror;
    ht_pause(v->paused, 13);
}

/* ---- save states (main.c) ---- */
/* a state saved on a screen of another size brings that size's maps: this screen's again, the UI redrawn */
void draw_state_loaded(void)
{
    if (!ht_shape_reset() && rs_bg_map_w(RS_BG1) == map_w()) return;
    maps_setup();
    shown_state = -1;
}

#define S(v) rs_state_var("draw." #v, &(v), sizeof(v))
void draw_state(void)
{
    S(shown_state); S(shown_best); S(shown_room); S(shown_sign); S(shown_wing); S(shown_red); S(shown_cell); S(shown_win); S(shown_light);
    S(iris_r); S(iris_x); S(iris_y); S(clip_y0); S(clip_y1); S(room_on); S(drift); S(city_y); S(lit_rows); S(light_sy); S(spread);
    RS_STATE_RASTER(raster);
}
#undef S
