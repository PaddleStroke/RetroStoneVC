/*
 * Hippo Hose: video. A street at nightfall (DESIGN.md "Screen and layers"):
 *   BG1 the UI (the house kit), BG2 the houses and the street (its columns are written as they come into view), BG3 the
 *   town far away, the backdrop the sky's gradient; sprites: the hippos (OBJ 0; players 2-4 OBJ 1, 4, 5), the fire
 *   (OBJ 2), the water and the props (OBJ 6), the townspeople and their washing (OBJ 7), the kit's (OBJ 3).
 * The rules' pixels are the 320x240 stage's. A phone held upright: a zoomed screen, the floors twice as tall (vy), so
 * that a fingertip covers one window; the play is the same.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/hippohose/LICENSE.
 */
#include "game.h"
#include "assets.h"
#include "house_ui.h"
#define HT_PIN_SLIDES 1          /* the panel slides in once and whole on an upright phone */
#include "house_tall.h"
#include <string.h>

/* the title logo: one 3-shade ramp per word (light, mid, dark) */
static const rs_color title_ramps[2][3] = {
    {RS_RGB8(228, 212, 255), RS_RGB8(180, 152, 232), RS_RGB8(122, 92, 188)},
    {RS_RGB8(214, 246, 255), RS_RGB8(112, 200, 250), RS_RGB8(48, 126, 220)}};
/* the sky of the town's four lights (tools/make_art.py LIGHTS): high up, at the top of a 4:3 screen, over the roofs */
#define LIGHTS 4
static const uint8_t SKY[LIGHTS][3][3] = {
    {{70, 70, 140}, {132, 104, 164}, {250, 176, 136}}, {{36, 36, 92}, {62, 56, 124}, {190, 120, 150}},
    {{14, 20, 56}, {26, 36, 84}, {72, 86, 140}}, {{84, 112, 178}, {140, 150, 200}, {250, 204, 190}}};
#define SKY_LOW     170

#define ABOVE       224         /* a phone held upright: the lines above the 240 of the stage (a multiple of 8) */
#define TITLE_UP    64          /* 4:3: the title's street is this much higher, the prompts on the road */
#define CALM_Y0     (-126)      /* a phone's title: the lines of the logo and of the texts, over the roofs */
#define CALM_Y1     98
#define LOT         (HOUSE_DX / 8)      /* tiles between two houses */
#define SQUARE      (-1)        /* the lot of the title: a little square, no house */

static int shown_state = -1, shown_best = -1;
static int col_lo, col_hi;      /* the world columns written in BG2's map: col_lo .. col_hi - 1 */
static int cam_x;               /* this frame's camera (world px of stage x 0), for the raster */
static int light_a, light_b, light_k;   /* this frame's sky: from one light to another, 0..256 */
static int street_up;           /* the title's TITLE_UP */
static int calm;                /* the title of a phone: no cloud, no star behind its lines (raster) */
static int sink_lot = -1, sink; /* the house that gives way (-1: none), tiles so far; the columns are written so */
static int alarm, alarm_lot;    /* the house that trembles: how red its walls are in this frame (0..256), and which it is */
static int quake;               /* the house trembles: px it stands aside in this frame (raster) */

static int tall(void) { return rs_screen_height() > RS_SCREEN_H; }
/* floors twice as tall: when the screen has the lines for four of them (a phone; a tablet keeps the 4:3 floors) */
static int high(void) { return tall() && rs_screen_top() <= -176; }
static int floor_h(void) { return high() ? 2 * CELL_H : CELL_H; }
/* the rules' y -> the stage's, and back (a finger) */
static int vy(int y) { return high() && y < FACADE_Y ? FACADE_Y - (FACADE_Y - y) * 2 : y; }
int draw_rules_y(int y) { return high() && y < FACADE_Y ? FACADE_Y - 1 - (FACADE_Y - 1 - y) / 2 : y; }

/* ---- the sky, line by line ------------------------------------------------------------------------------------------- */
static int sky_part(int light, int y, int c)
{
    const uint8_t (*s)[3] = SKY[light];
    if (y < 0) return s[1][c] + (s[0][c] - s[1][c]) * (y < -ABOVE ? ABOVE : -y) / ABOVE;
    return s[1][c] + (s[2][c] - s[1][c]) * (y > SKY_LOW ? SKY_LOW : y) / SKY_LOW;
}

static void raster(int line, void *user)
{
    int c[3];
    (void)user;
    if (ht_narrow() && shown_state == ST_OVER) rs_bg_enable(RS_BG1, ht_pin_line(HT_PIN_PANEL, line));   /* (the panel slides in: once, not twice) */
    for (int i = 0; i < 3; i++) {
        int a = sky_part(light_a, line, i);
        if (light_k) a += (sky_part(light_b, line, i) - a) * light_k / 256;
        a += (line & 4) ? (i == 1 ? 2 : 4) : 0;
        c[i] = a > 255 ? 255 : a;
    }
    rs_pal_set(0, RS_RGB8(c[0], c[1], c[2]));
    if (calm && line == CALM_Y0) rs_bg_enable(RS_BG3, 0);
    if (line == CALM_Y1 || line == rs_screen_top()) rs_bg_enable(RS_BG3, 1);
    if (quake && (line == rs_screen_top() || line == GROUND_Y - 8)) rs_bg_scroll(RS_BG2, cam_x - (line < GROUND_Y - 8 ? quake : 0), -hu_shake_y());
    if (!street_up) return;                             /* the 4:3 title: past the road's end, its cobbles again */
    int y = line + street_up;
    if (y >= 232) y = 220 + (y - 220) % 12;
    rs_bg_scroll(RS_BG2, cam_x, y - line);
}

/* ---- the street's columns ------------------------------------------------------------------------------------------------ */
static int fdiv(int a, int b) { return a >= 0 ? a / b : -((b - 1 - a) / b); }
static int map_w(void) { return rs_screen_width() > 504 ? 128 : 64; }
static int map_h(void) { return tall() ? 64 : 32; }

static void lot_size(int lot, int *cols, int *rows)
{
    if (lot >= 0) house_size(lot, cols, rows);
    else *cols = lot == SQUARE ? 0 : 4, *rows = 3;
}
/* the camera on a lot: its house in the middle (houses start on a whole tile: an odd one is 4 px to the right) */
static int lot_cam(int lot)
{
    int cols, rows;
    lot_size(lot, &cols, &rows);
    return lot * HOUSE_DX - (RS_SCREEN_W - HOUSE_DX) / 2 + (cols & 1 ? 4 : 0);
}

static void put(int wc, int y, uint16_t e) { rs_bg_put(RS_BG2, wc & (map_w() - 1), (y >> 3) & (map_h() - 1), e); }
/* a house that has gone down is so many tiles lower: only its roof lies on the pavement */
static int sink_all(int lot)
{
    int cols, rows;
    lot_size(lot, &cols, &rows);
    return 5 + rows * floor_h() / 8;
}
static int sunk(int lot) { return lot >= 0 && lot == sink_lot ? sink : 0; }

/* column cx of a part w tiles wide, h high, its top at stage y; nothing of it below the pavement's edge */
static void part(int wc, int y, const uint16_t *e, int w, int h, int cx, int pal)
{
    for (int k = 0; k < h && y + k * 8 < GROUND_Y - 8; k++) {
        uint16_t v = e[k * w + cx];
        if (v) put(wc, y + k * 8, (uint16_t)(v + ((pal) << 10)));
    }
}
#define PART(name, v, y, cx, pal) part(wc, (y), gm_blk_##name[v], BLK_##name##_W, BLK_##name##_H, (cx), (pal))
/* the assets' names are small letters, their sizes capitals */
#define BLK_road_W BLK_ROAD_W
#define BLK_road_H BLK_ROAD_H
#define BLK_tree_W BLK_TREE_W
#define BLK_tree_H BLK_TREE_H
#define BLK_fence_W BLK_FENCE_W
#define BLK_fence_H BLK_FENCE_H
#define BLK_lamp_W BLK_LAMP_W
#define BLK_lamp_H BLK_LAMP_H
#define BLK_shop_W BLK_SHOP_W
#define BLK_shop_H BLK_SHOP_H
#define BLK_shope_W BLK_SHOPE_W
#define BLK_shope_H BLK_SHOPE_H
#define BLK_win_W BLK_WIN_W
#define BLK_win_H BLK_WIN_H
#define BLK_edge_W BLK_EDGE_W
#define BLK_edge_H BLK_EDGE_H
#define BLK_roof_W BLK_ROOF_W
#define BLK_roof_H BLK_ROOF_H
#define BLK_roofe_W BLK_ROOFE_W
#define BLK_roofe_H BLK_ROOFE_H
#define BLK_twin_W BLK_TWIN_W
#define BLK_twin_H BLK_TWIN_H
#define BLK_tedge_W BLK_TEDGE_W
#define BLK_tedge_H BLK_TEDGE_H
#define BLK_troof_W BLK_TROOF_W
#define BLK_troof_H BLK_TROOF_H
#define BLK_troofe_W BLK_TROOFE_W
#define BLK_troofe_H BLK_TROOFE_H

static void put_col(int wc)
{
    int lot = fdiv(wc, LOT), lc = wc - lot * LOT, cols, rows, top = rs_screen_top(), pal = (lot + 300) % 3;
    for (int y = top; y < top + map_h() * 8; y += 8) put(wc, y, 0);
    for (int y = GROUND_Y - 8, k = 0; y < rs_screen_bottom() + 8 || y < 256; y += 8, k++)
        put(wc, y, gm_blk_road[0][(k < BLK_ROAD_H ? k : 3 + (k - 3) % 6) * BLK_ROAD_W + (wc & 7)]);
    lot_size(lot, &cols, &rows);
    int left = cols ? (LOT - cols * 5 + 1) / 2 : LOT, right = cols ? left + cols * 5 : 0, x = lc - left;
    if (cols && lc >= left - 1 && lc <= right) {
        int side = lc < left ? 0 : 1, wall = lc < left || lc == right, col = x / 5, cx = x % 5, y = FACADE_Y - rows * floor_h();
        int kind = lot * 7 + 300, base = FACADE_Y + sunk(lot) * 8;
        y += sunk(lot) * 8;
        if (wall) {
            PART(shope, side, base, 0, pal);
            for (int r = 0; r < rows; r++) {
                if (high()) PART(tedge, side, base - (r + 1) * floor_h(), 0, pal);
                else PART(edge, side, base - (r + 1) * floor_h(), 0, pal);
            }
            if (high()) PART(troofe, side, y - 40, 0, pal);
            else PART(roofe, side, y - 24, 0, pal);
            return;
        }
        PART(shop, col == cols / 2 ? 1 : (kind + col) % 2 ? 0 : 2, base, cx, pal);
        for (int r = 0; r < rows; r++) {
            int v = (kind + r * 2 + (r & 1 ? col : cols - col)) % 3;
            if (high()) PART(twin, v, base - (r + 1) * floor_h(), cx, pal);
            else PART(win, v, base - (r + 1) * floor_h(), cx, pal);
        }
        if (high()) PART(troof, col == (kind & 1 ? 0 : cols - 1), y - 40, cx, pal);
        else PART(roof, col == (kind & 1 ? 0 : cols - 1), y - 24, cx, pal);
        return;
    }
    if (!cols) {                                        /* the title's square: trees, a lamp, a fence */
        if (lc < 4) PART(tree, 0, 128, lc, 0);
        else if (lc >= 28) PART(tree, 0, 128, lc - 28, 0);
        else if (lc >= 6 && lc < 8) PART(lamp, 0, 128, lc - 6, 0);
        else PART(fence, 0, 176, lc & 1, 0);
        return;
    }
    /* between two houses: a fence, a tree where there is room, a lamp by the next house */
    int room = left - 1, back = LOT - right - 1;
    PART(fence, 0, 176, lc & 1, 0);
    if (lc < left && room >= 6 && lc >= room - 5 && lc < room - 1) PART(tree, 0, 128, lc - room + 5, 0);
    if (lc > right && back >= 6 && lc - right - 1 >= 1 && lc - right - 1 < 5) PART(tree, 0, 128, lc - right - 2, 0);
    if (room < 6 && (lc == 0 || lc == 1)) PART(lamp, 0, 128, lc, 0);
}

/* the house that goes down: its columns again, each time it is a tile lower (and once more when another run begins) */
static void sink_columns(const world *w)
{
    int lot = w->phase == PH_DOWN ? w->house : -1, was = sink, old = sink_lot, now = 0;
    if (lot >= 0) now = w->pt >= SINK_T ? sink_all(lot) : sink_all(lot) * w->pt / SINK_T * w->pt / SINK_T;
    if (now == was && lot == old) return;
    sink_lot = lot, sink = now;
    if (lot < 0) lot = old;
    for (int wc = lot * LOT; wc < (lot + 1) * LOT; wc++) if (wc >= col_lo && wc < col_hi) put_col(wc);
}

/* the columns the screen shows, and the paint of their houses */
static void street_columns(void)
{
    int lo = fdiv(cam_x + rs_screen_left() - 8, 8), hi = fdiv(cam_x + rs_screen_right() + 7 + 8, 8);
    if (hi - lo > map_w()) hi = lo + map_w();
    if (lo < col_lo || lo > col_hi || hi - col_lo > 4 * map_w()) col_lo = col_hi = lo;
    for (; col_hi < hi; col_hi++) put_col(col_hi);
    if (col_hi - col_lo > map_w()) col_lo = col_hi - map_w();
    for (int lot = fdiv(lo, LOT); lot <= fdiv(hi - 1, LOT); lot++)
        rs_pal_load(RS_PAL_BG(PAL_HOUSE + (lot + 300) % 3), gm_house_pals[(lot * 5 + 306) % 6], 16);
    if (!alarm) return;                                 /* the house that trembles glows red, on and off */
    for (int i = 1; i < 16; i++)
        rs_pal_set(RS_PAL_BG(PAL_HOUSE + (alarm_lot + 300) % 3) + i, hu_lerp_color(gm_house_pals[(alarm_lot * 5 + 306) % 6][i], RS_RGB8(216, 40, 32), alarm));
}

static int town_w(void) { return rs_screen_width() > 248 ? 64 : 32; }

static void maps_setup(void)
{
    int mh = map_h(), tw = town_w();
    rs_bg_setup(RS_BG1, map_w(), 64, VR_BG1);           /* (64 rows: the panels slide in from under the screen) */
    rs_bg_setup(RS_BG2, map_w(), mh, VR_BG2);
    rs_bg_setup(RS_BG3, tw, mh, VR_BG3);
    rs_tiles_load(VR_BG2, gm_bg2_tiles, gm_bg2_tile_count);
    if (high()) rs_tiles_load(VR_BG2 + gm_bg2_tile_count, gm_tfloors_tiles, gm_tfloors_tile_count);
    else rs_tiles_load(VR_BG2 + gm_bg2_tile_count, gm_floors_tiles, gm_floors_tile_count);
    for (int y = 0; y < mh; y++)
        for (int x = 0; x < tw; x++) {                  /* one moon: the town has a low one and, for a phone, a high one */
            int low = (x & 31) >= 11 && (x & 31) < 15 && y < 6, up = (x & 31) >= 20 && (x & 31) < 24 && y >= 43 && y < 47;
            int moon = (low && (x > 31 || high())) || (up && (x > 31 || !high()));
            rs_bg_put(RS_BG3, x, y, moon ? 0 : gm_town_map[y * 32 + (x & 31)]);
        }
    for (int l = 0; l < 3; l++) rs_bg_enable(l, 1);
    col_lo = col_hi = 1 << 20;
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
    rs_pal_load(RS_PAL_BG(PAL_STREET), gm_street_pal, 16);
    rs_tiles_load(VR_BG3, gm_bg3_tiles, gm_bg3_tile_count);
    maps_setup();
    rs_obj_base(VR_OBJ);
    rs_tiles_load(VR_OBJ, gm_obj_tiles, gm_obj_tile_count);
    rs_pal_load(RS_PAL_OBJ(0), gm_obj_pals, 48);        /* (the kit loaded OBJ 3) */
    rs_pal_load(RS_PAL_OBJ(4), gm_obj_pals + 64, 64);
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

static int player_pal(int p) { return p ? hu_player_pal(p) : -1; }
static int iabs(int v) { return v < 0 ? -v : v; }

/* +N, gold, rising */
static void points(int n, int cx, int y)
{
    int x = cx - (n > 9 ? 3 : 2) * 7 / 2;
    spr(SPR_NUM, x, y, 3, -1, 0);
    if (n > 9) spr(SPR_NUM + 1 + n / 10 % 10, x += 7, y, 3, -1, 0);
    spr(SPR_NUM + 1 + n % 10, x + 7, y, 3, -1, 0);
}

/* the window's sill in a cell, below the cell's middle */
static int sill_y(int i) { return vy(cell_y(i)) + (high() ? 16 : 9); }

enum { HEAD_CALM, HEAD_SIDE, HEAD_UP, HEAD_HAPPY, HEAD_SAD, HEAD_DRINK };
/* a hippo: x the middle of its feet, y their line; size the belly's; legs: 0 stand, 1, 2 run, 3 squashed */
static void draw_hippo(int x, int y, int size, int legs, int head, int left, int pal, int nod)
{
    static const int8_t top[3] = {4, 2, 0};
    const gm_sprite_def *b = &gm_spr[SPR_BODY0 + size * 4];
    int flags = left ? RS_SPR_HFLIP : 0;
    spr(SPR_HEAD + head, left ? x - 24 : x - 16, y - 23 + top[size] - 15 + nod + (legs == 3 ? 4 : 0), 2, pal, flags);
    spr(SPR_BODY0 + size * 4 + legs, left ? x - b->w / 2 - 1 : x - b->w / 2 + 1, y - 23, 2, pal, flags);
}

/* where the water leaves the nozzle, from the hippo's x and feet; steep: it looks up */
static int steep(int dx, int y1) { return iabs(dx) * 3 < (GROUND_Y - 42 - y1) * 2; }

/* how many of a jet's 16 drops are drawn: 128 sprites a frame in all, the water takes what the rest leaves */
static int jet_drops(const world *w)
{
    int n = 34 + 7 * w->players, jets = 0;              /* the score, the washing, the hydrants; hippos and gauges */
    for (int i = 0; i < CELLS; i++) {
        const cell *c = &w->c[i];
        if (!cell_used(w, i)) continue;
        n += (c->heat > 0) + (c->hiss > 0) + (c->smoke ? c->smoke < 64 ? 4 : 2 : 0) + (c->pop_t < 20 ? 4 : c->pop_t < 46 ? 2 : 0);
    }
    for (int k = 0; k < JUMPERS; k++) n += w->j[k].state != JS_NONE ? 3 : 0;
    for (int p = 0; p < w->players; p++) {
        int on = 0;
        for (int i = 0; i < FLY_T; i++) on |= w->h[p].drops[i].on;
        if (hippo_wastes(w, &w->h[p]) >= 0) n += 5;
        jets += on;
    }
    n = (126 - n) / (jets ? jets : 1);
    int most = w->players < 2 ? FLY_T : w->players == 2 ? 13 : w->players == 3 ? 10 : 8;     /* (and 32 a line) */
    return n > most ? most : n < 6 ? 6 : n;
}

/* fine: twice the drops (a lone hippo) */
static void draw_jet(const hippo *h, int t, int x_off, int fine, int drops)
{
    for (int i = 0; i < FLY_T; i++) {
        const drop *d = &h->drops[i];
        if (!d->on || (i + 1) * drops / FLY_T == i * drops / FLY_T) continue;
        int age = (t - i) & (FLY_T - 1), y1 = vy(d->y), dx = d->x - d->x0, up = steep(dx, y1), s = dx < 0 ? -1 : 1;
        int x0 = d->x0 + s * (up ? 9 : 20), y0 = GROUND_Y - (up ? 38 : 30), hump = 10 + iabs(dx) / 5;
        for (int k = age * 2 + fine; k >= age * 2; k--) {
            int n = FLY_T * 2, x = x0 + (d->x - x0) * k / n, y = y0 + (y1 - y0) * k / n - hump * 4 * k * (n - k) / (n * n);
            spr(SPR_DROP + (k < 5 ? 2 : k < 14 ? 1 : 0), x - 4 + x_off, y - 4, 2, -1, 0);
        }
        if (age >= FLY_T - 1) spr(SPR_SPLASH + (t / 3) % 2, d->x - 8 + x_off, y1 - 8, 2, -1, 0);
    }
}

/* water where nothing burns: it runs down the wall in the jet's place, to a puddle on the pavement */
static void draw_waste(const world *w, const hippo *h, int x_off)
{
    int i = hippo_wastes(w, h);
    if (i < 0) return;
    int x = cell_x(w, i) + x_off, y = sill_y(i), way = GROUND_Y - 8 - y;
    for (int k = 0; k < 4; k++) {
        int u = (w->t + k * 8) % 32;
        spr(SPR_DROP + (u < 20 ? 0 : 1), x - 12 + k * 13 % 17, y + way * u * u / (32 * 32) - 4, 2, -1, 0);
    }
    spr(SPR_SPLASH + (w->t / 5) % 2, x - 8, GROUND_Y - 14, 2, -1, 0);
}

static void draw_gauge(const hippo *h, int x, int y)
{
    int n = (h->water * 10 + TANK - 1) / TANK;
    if (h->water <= TANK / 4 && (h->t / 6) % 2 && h->state != HS_DRINK) return;
    for (int k = 0; k < 5; k++) spr(SPR_GAUGE + (n >= 2 * k + 2 ? 2 : n == 2 * k + 1), x - 20 + k * 8, y, 2, -1, 0);
}

static void draw_hippos(const world *w, int sx)
{
    int over = w->over_t > 0, drops = jet_drops(w);
    for (int p = w->players - 1; p >= 0; p--) {
        draw_jet(&w->h[p], w->t, sx, w->players == 1, drops);
        if (!over && w->phase == PH_FIRE) draw_waste(w, &w->h[p], sx);
    }
    for (int p = 0; p < w->players; p++) {
        const hippo *h = &w->h[p];
        int x = (int)(h->x / Q8_ONE), legs = 0, head = HEAD_CALM, nod = 0, left = h->dir < 0, y = GROUND_Y;
        int run = h->state == HS_RUN;
        if (w->house == 0 && w->t < PAN_T && !over) {           /* it comes running from the title's square */
            int from = RS_SCREEN_W / 2;
            if (w->players == 1) x = from + (x - from) * w->t / PAN_T;
            run = 1;
            left = 0;
        }
        if (run) legs = 1 + (w->t / 5 + p) % 2;
        else nod = (w->t / 24 + p) % 2;
        if (h->spray) {
            head = steep(h->ax - x, vy(h->ay)) ? HEAD_UP : HEAD_SIDE;
            nod = (w->t / 3) % 2;
        } else if (h->state == HS_DRINK) {
            head = HEAD_DRINK;
            nod = (w->t / 5) % 2;
            left = hydrant_near(w, x) > RS_SCREEN_W / 2 ? 0 : 1;
        } else if (h->dry) {
            head = HEAD_SAD;
        }
        if (w->phase == PH_CLEAR) {
            int k = (w->pt + p * 7) % 28;
            head = HEAD_HAPPY;
            if (w->pt < 84) y -= k < 20 ? k * (20 - k) / 8 : 0;
            if (k >= 20 && w->pt < 84) legs = 3;
        }
        if (w->phase == PH_DOWN) head = HEAD_SAD;
        if (h->bounce) { head = HEAD_HAPPY; legs = h->bounce > 14 || (h->bounce / 3) % 2 ? 3 : 0; }
        if (over) { head = HEAD_SAD; legs = 0; nod = 1 + (h->t / 30) % 2; }
        if (h->dry || (over && w->over_t > 20)) spr(SPR_SWEAT, x + (left ? 12 : -20) + sx, y - 44 + (w->t + w->over_t) / 5 % 4, 2, -1, 0);
        if (w->phase == PH_FIRE && !over && h->water < (w->players > 2 ? TANK * 3 / 5 : TANK)) draw_gauge(h, x + sx, GROUND_Y + 3 + (p & 1) * 8);
        draw_hippo(x + sx, y, belly_size(h), legs, head, left, player_pal(p), nod);
    }
}

/* the townspeople: at a window, under an umbrella, bouncing off a belly, sitting in the street */
static void draw_people(const world *w, int ox)
{
    static const int8_t ring[8] = {0, 5, 8, 5, 0, -5, -8, -5};
    for (int k = 0; k < JUMPERS; k++) {
        const jumper *j = &w->j[k];
        int x = (int)(j->x / Q8_ONE) + ox, t = j->t;
        if (j->state == JS_NONE) continue;
        if (j->state == JS_WAVE) {
            int y = sill_y(j->cell) - 15 - (t / 8) % 2;
            spr(SPR_BANG + (t / 8) % 2, x - 4, y - (high() ? 32 : 26), 2, -1, 0);       /* over the flames */
            spr(SPR_WAVE + j->kind * 2 + (t / 8) % 2, x - 8, y, 2, -1, 0);
        }
        if (j->state == JS_FALL) {
            int y = vy((int)(j->y / Q8_ONE)), sway = hu_bob(t + k * 9, 48, 2);
            if (t < 12) y -= t * (12 - t) / 4;
            spr(SPR_FALL + j->kind, x - 8 + sway, y - 12, 2, -1, 0);
            if (t > 8) spr(SPR_UMBRELLA, x - 8 + sway, y - 27, 2, -1, 0);
        }
        if (j->state == JS_BOUNCE) {                            /* up off the belly, down beside it, and off it goes */
            int y = t < 34 ? BELLY_Y - 10 + (GROUND_Y - 12 - BELLY_Y + 10) * t / 34 - 34 * 4 * t * (34 - t) / (34 * 34)
                           : GROUND_Y - 12 - ((t - 34) % 12) * (12 - (t - 34) % 12) / 6;
            if (t > 58 && (t & 2)) continue;
            if (t < 50 && j->pop) points(j->pop, x, BELLY_Y - 48 - t / 2);
            spr(SPR_HOP + j->kind, x - 8 + j->dir * t * 4 / 5, y - 12, 2, -1, j->dir < 0 ? RS_SPR_HFLIP : 0);
        }
        if (j->state == JS_PLOP) {                              /* no harm done: a cloud of dust, stars, a sulk */
            if (w->missed && t > 16 && (t / 8) & 1 && w->over_t < PANEL_DELAY) spr(SPR_ARROW, x - 8, GROUND_Y - 44, 3, -1, 0);      /* that one: nobody was there */
            if (t < 14) spr(SPR_SPLASH + t / 7, x - 8, GROUND_Y - 14, 2, -1, 0);
            if (t < 44) spr(SPR_UMBRELLA, x - 8 + j->dir * t * 3 / 4, GROUND_Y - 39 - t + t * t / 48, 2, -1, (t / 5) & 1 ? 0 : RS_SPR_VFLIP);     /* no soft landing: it turns over and flies off */
            for (int s = 0; s < 2; s++)
                spr(SPR_DIZZY + (t / 6 + s) % 2, x - 4 + ring[(t / 5 + s * 4) & 7], GROUND_Y - 24 + ring[(t / 5 + s * 4 + 2) & 7] / 3, 2, -1, 0);
            spr(SPR_SIT + j->kind, x - 8, GROUND_Y - 14, 2, -1, 0);
        }
    }
}

/* where people will land: on the ground, behind the hippos */
static void draw_marks(const world *w, int ox)
{
    for (int k = 0; k < JUMPERS; k++) {
        const jumper *j = &w->j[k];
        if (j->state != JS_WAVE && j->state != JS_FALL) continue;
        spr(SPR_MARK + (j->t / (j->state == JS_FALL ? 5 : 12)) % 2, (int)(j->x / Q8_ONE) - 12 + ox, GROUND_Y - 5, 2, -1, 0);
    }
}

static void draw_cells(const world *w, int ox)
{
    int down = sunk(w->house) * 8;
    static const uint8_t rise[3] = {0, 11, 22};
    for (int i = 0; i < CELLS; i++) {
        const cell *c = &w->c[i];
        if (!cell_used(w, i)) continue;
        int x = cell_x(w, i) + ox, y = sill_y(i) + down, t = w->t + w->over_t + i * 7, l = fire_level(c), f = (t / 6) % 3;
        if (down && y > GROUND_Y - 12) continue;                /* (it went down with its house) */
        if (c->pop_t < 46) {
            if (c->pop) points(c->pop, x, y - 28 - c->pop_t / 2);
            if (c->pop_t < 20) {
                hu_sparkle(x - 16, y - 16 - c->pop_t / 3, (c->pop_t / 5) & 1, 3);
                hu_sparkle(x + 9, y - 22 - c->pop_t / 4, (c->pop_t / 5 + 1) & 1, 3);
            }
        }
        if (c->hiss) spr(SPR_STEAM + (t / 5) % 2, x - 8 + (t / 5 % 3 - 1) * 4, y - 26 - (t % 10), 2, -1, 0);
        if (l == 1) spr(SPR_FIRE1 + f, x - 8, y - 15, 2, -1, 0);
        if (l == 2) spr(SPR_FIRE2 + f, x - 12, y - 23, 2, -1, 0);
        if (l == 3) spr(SPR_FIRE3 + f, x - 16, y - 31, 2, -1, 0);
        if (c->smoke) {                                         /* a warning: smoke, then an ember on its way, a flicker */
            for (int k = 0; k < 2; k++) {
                int u = (t + k * 17) % 34;
                spr(SPR_SMOKE + u / 12, x - 8 + (k ? 3 : -3), y - 12 - rise[u / 12] - (u % 12) * 11 / 12, 2, -1, 0);
            }
            if (c->smoke < 50 && (c->smoke / 4) & 1) spr(SPR_FIRE1 + f, x - 8, y - 15, 2, -1, 0);
            if (c->smoke < 64) {
                int k = 64 - c->smoke, sx = c->src >= 0 ? cell_x(w, c->src) + ox : x + 20;
                int sy = c->src >= 0 ? sill_y(c->src) - 16 : FACADE_Y - w->rows * floor_h() - 20;
                spr(SPR_EMBER + (t / 4) % 2, sx + (x - sx) * k / 64 - 4, sy + (y - 10 - sy) * k / 64 - k * (64 - k) / 48 - 4, 2, -1, 0);
            }
        } else if (!l && c->wet && (t / 3) % 5 == 0) {          /* it drips */
            spr(SPR_DROP + 2, x - 8 + (t * 5) % 13, y + 2 + (t % 15) / 2, 2, -1, 0);
        }
    }
}

/* the washing between the windows, and what the end of the house pays for it */
static void draw_wash(const world *w, int house, int ox)
{
    int at[WASH_MAX], cols, rows, n = house_wash(w->seed, house, at), now = house == w->house;
    house_size(house, &cols, &rows);
    for (int k = 0; k < n; k++) {
        int x = RS_SCREEN_W / 2 + (2 * (at[k] % COLS_MAX) - cols + 2) * CELL_W / 2 + ox, y = sill_y(at[k]) - (high() ? 30 : 15) + sunk(house) * 8;
        if (sunk(house) && y > GROUND_Y - 24) continue;
        int wind = (w->t / 20 + k) % 4 == 0;
        if (now && w->phase == PH_CLEAR && w->wash_ok[k] && w->pt >= WASH_AT(k)) {
            int u = w->pt - WASH_AT(k);
            if (u < 46) points(WASH_PTS, x, y - 10 - u / 2);
            if (u < 24) hu_sparkle(x - 14, y - u / 3, (u / 5) & 1, 3), hu_sparkle(x + 8, y + 6 - u / 4, (u / 5 + 1) & 1, 3);
        }
        if (now && !w->wash_ok[k]) spr(SPR_RAG, x - 12, y, 1, -1, 0);
        else spr(SPR_WASH + (house + k) % 3, x - 12, y + wind, 2, -1, 0);
    }
}

static void draw_hydrants(const world *w, int house, int ox)
{
    int at[2], thirsty = 0;
    house_hydrants(house, w->players, at);
    for (int p = 0; p < w->players; p++) thirsty |= belly_size(&w->h[p]) == 0 && w->h[p].state != HS_DRINK;
    for (int k = 0; k < 2; k++) {
        if (!at[k]) continue;
        int x = at[k] + (at[k] > RS_SCREEN_W / 2 ? 18 : -18) + ox;      /* (at the end of its snout) */
        if (house == w->house && w->phase == PH_FIRE && thirsty && !w->over_t)
            spr(SPR_ARROW, x - 8, GROUND_Y - 48 + hu_bob(w->t, 24, 4), 3, -1, 0);
        spr(SPR_HYDRANT, x - 8, GROUND_Y - 24, 2, -1, 0);
    }
}

#define CHIPS_LOW  222          /* three and four players: the lower chips' line, under the pavement */
/* three and four players on a wide screen: the kit's corners, with their tags */
static int corners(int n) { return n > 2 && !tall(); }

/* the score alone, where every game has it; the kit's chips for a crew. A phone's columns: icons side by side */
static void draw_hud(const world *w)
{
    int y = rs_screen_top() + 10, n = w->players, score[MAX_PLAYERS];
    for (int p = 0; p < n; p++) score[p] = w->h[p].score;
    if (n == 1) hu_number_at(score[0], RS_SCREEN_W / 2, y, 0, 3);
    else if (corners(n)) hu_score_chips(n, score, CHIPS_LOW);
    else {
        int step = tall() ? 56 : 160, x0 = tall() ? RS_SCREEN_W / 2 - n * step / 2 : hu_score_chip(n, 0, 0).x - 24;
        if (!tall()) step = hu_score_chip(n, 1, 0).x - hu_score_chip(n, 0, 0).x;
        for (int p = 0; p < n; p++) {
            spr(SPR_HERO_ICON, x0 + p * step, y, 3, player_pal(p), 0);
            hu_number_at(score[p], x0 + p * step + 17, y, -1, 3);
        }
    }
}

/* the first fire, the first jump, shown without a word: where to put the finger, or which button */
static void draw_hint(const world *w, int touch)
{
    const hippo *h = &w->h[0];
    int x = (int)(h->x / Q8_ONE), who = -1;
    if (w->over_t || w->phase != PH_FIRE || w->t < PAN_T) return;
    for (int k = 0; k < JUMPERS && !w->catches; k++)
        if (w->j[k].state == JS_WAVE || w->j[k].state == JS_FALL) who = who < 0 || w->j[k].t > w->j[who].t ? k : who;
    if (who >= 0) {
        int to = (int)(w->j[who].x / Q8_ONE), d = to - x;
        if (iabs(d) < 12) return;
        spr(SPR_ARROW, to - 8, GROUND_Y - 30 + hu_bob(w->t, 24, 4), 3, -1, 0);
        if (touch) spr(SPR_HAND + (w->t / 16) % 2, to - 4, GROUND_Y + 6, 3, -1, 0);
        else spr(SPR_DPAD + (w->t / 16) % 2, x + (d > 0 ? 22 : -38), GROUND_Y - 24, 3, -1, d > 0 ? 0 : RS_SPR_HFLIP);
        return;
    }
    if (!w->drank && belly_size(h) == 0 && h->water < TANK / 8) {       /* an empty belly: not to the fire, to the hydrant */
        int to = hydrant_near(w, x), d = to - x;
        if (touch) spr(SPR_HAND + (w->t / 16) % 2, to - 4, GROUND_Y + 6, 3, -1, 0);
        else if (iabs(d) > 4) spr(SPR_DPAD + (w->t / 16) % 2, x + (d > 0 ? 22 : -38), GROUND_Y - 24, 3, -1, d > 0 ? 0 : RS_SPR_HFLIP);
        return;
    }
    /* A held on, half a second after its fire went out: that button again, for the next one (who lets go in time never sees it) */
    int more = 0;
    for (int i = 0; i < CELLS; i++) more |= w->c[i].heat || w->c[i].smoke;
    if (!touch && w->outs < 8 && h->target >= 0 && hippo_wastes(w, h) == h->target && w->c[h->target].pop_t > SEC / 2 && more) {
        hu_glyph(HU_BTN_A, x + 22, GROUND_Y - 44, (w->t / 8) % 2, 3);
        return;
    }
    if (w->outs >= 2 || (h->spray && h->puff >= PUFF_T)) return;        /* (a jet that only dribbles: still shown) */
    for (int k = 0; k < CELLS * 2; k++) {                       /* a fire first; none: a smoke, a splash there and it does not burn */
        int i = k % CELLS;
        if (k < CELLS ? !w->c[i].heat : !w->c[i].smoke) continue;
        if (touch) spr(SPR_HAND + (w->t / 16) % 2, cell_x(w, i) - 4, sill_y(i) + 2, 3, -1, 0);
        else hu_glyph(HU_BTN_A, x + 22, GROUND_Y - 44, w->t % 64 >= 16, 3);     /* (held, not beaten) */
        return;
    }
}

/* the house trembles: crumbs of its wall fall, a "!" over the roof, quicker and quicker; it goes down in a cloud of dust */
static void draw_fall(const world *w, int ox)
{
    int half = w->cols * CELL_W / 2, roof = FACADE_Y - w->rows * floor_h() - (high() ? 40 : 24), t = w->t, mid = RS_SCREEN_W / 2 + ox;
    /* the signs: over the roof, clear of flames and tiles; a tall house on a low screen has no room there: beside its walls */
    int sign = roof - (high() ? 16 : 14), aside = sign < rs_screen_top() + 28;
    if (w->phase == PH_FIRE && w->crack && !w->over_t) {
        int beat = w->crack > CRACK_T * 2 / 3 ? 4 : 8;
        for (int k = -1; k < 2; k++) {
            int up = ((t / beat + k) & 1) * 2, id = SPR_BANG + (t / beat) % 2;
            if (!aside) spr(id, mid - 4 + k * 14, sign - up, 3, -1, 0);
            for (int s = -1; s < 2 && aside; s += 2) spr(id, mid - 4 + s * (half + 14), FACADE_Y - w->rows * CELL_H / 2 + k * 20 - up, 3, -1, 0);
        }
        for (int k = 0; k < 6; k++) {
            int u = (t + k * 11) % 40;
            spr(SPR_PUFF + u / 14, mid - half + (k * 53 + (t + k * 11) / 40 * 37) % (2 * half) - 4, roof + 24 + (k * 29) % 40 + u * u / 14, 2, -1, 0);
        }
    }
    if (w->phase == PH_DOWN) {
        if (w->pt < SINK_T + 24)
            for (int k = 0; k < 9; k++) {
                int u = (w->pt + k * 7) % 21;
                spr(u < 12 ? SPR_SMOKE + u / 4 : SPR_STEAM + (u / 4) % 2, mid - half - 12 + k * (2 * half + 8) / 8, GROUND_Y - 24 - u, 2, -1, 0);
            }
    }
}

static void slot_icon(int p, int cx, int cy, int t, void *user)
{
    (void)user;
    spr(SPR_HERO_ICON, cx - 8, cy - 8 + hu_bob(t + p * 16, 64, 1), 3, player_pal(p), 0);
}

/* the title's hippo: it drinks at the hydrant until it is round, then makes a fountain until it is slim again */
static void draw_mascot(int x, int y, int t, int high_up)
{
    int u = t % 300, jet = u >= 90 && u < 270, size = u < 30 ? 0 : u < 60 ? 1 : u < 170 ? 2 : u < 240 ? 1 : 0;
    int hx = x - 34;
    for (int k = 0; k < 40; k += 2) {                           /* two arcs of water from the nozzle */
        int s = t - k, v = s % 300;
        if (v < 90 || v >= 270) continue;
        int side = (k / 2) % 2 ? -1 : 1, reach = 30 + (k / 2 % 4) * 4, n = 40;
        spr(SPR_DROP + (k < 10 ? 2 : k < 26 ? 1 : 0), x + 9 + side * reach * k / n - 4,
            y - 40 + 44 * k * k / (n * n) - high_up * 4 * k * (n - k) / (n * n), 2, -1, 0);
    }
    if (jet) {
        spr(SPR_SPLASH + (t / 4) % 2, x + 9 + 34, y - 8, 2, -1, 0);
        spr(SPR_SPLASH + (t / 4 + 1) % 2, x + 9 - 52, y - 8, 2, -1, 0);
    }
    draw_hippo(x, y, size, 0, jet ? HEAD_UP : u < 80 ? HEAD_DRINK : HEAD_HAPPY, u < 80, -1, jet ? (t / 3) % 2 : (t / 16) % 2);
    spr(SPR_HYDRANT, hx - 8, y - 24, 2, -1, 0);
}

/* ---- the UI ---------------------------------------------------------------------------------------------------------- */
static void draw_title(int t, int best)
{
    static const char title[] = "HIPPO HOSE";
    if (!ht_narrow()) {
        if (shown_state != ST_TITLE) hu_logo(title, title_ramps, 2, 2, 0);
        hu_title_draw(t, best);
        hu_title_sprites(t, slot_icon, NULL);
        draw_mascot(RS_SCREEN_W / 2, GROUND_Y - TITLE_UP - 4, t, 14);
        return;
    }
    ht_title tc = {.verb = HTR(PLAY), .max_players = MAX_PLAYERS, .top = HT_ROW_SLOTS, .airy = 1};
    ht_title_out o;
    if (shown_state != ST_TITLE) ht_logo(title, title_ramps, 2, HT_ROW_LOGO, 0);
    ht_title_draw(&tc, t, best, &o);
    ht_title_sprites(&tc, &o, t, slot_icon, NULL);
    draw_mascot(ht_mid_x(), GROUND_Y, t, 20);
}

static void draw_over(const world *w, int t, int best, int new_best, int slide)
{
    static const int medals[4] = MEDAL_SCORES;
    int first = shown_state != ST_OVER || t == RETRY_LOCK, one = w->players == 1, score[MAX_PLAYERS];
    const char *back = HTR(BACK_TITLE);
    hu_standing rs;
    for (int p = 0; p < w->players; p++) score[p] = w->h[p].score;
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
        spr(SPR_HERO_ICON, cx - 8, cy - 8 + slide, 3, player_pal(rs.order[i]), 0);
    }
}

void draw_frame(const world *w, int state, int st_t, int best, int new_best, int paused, int touch)
{
    int play = state == ST_PLAY || state == ST_DEAD, sx = hu_shake_x(), sy = hu_shake_y();
    int slide = state == ST_OVER ? hu_slide_in(st_t, 20, 200) : 0, pin = state == ST_TITLE ? HT_PIN_TITLE : HT_PIN_PANEL;
    int home = lot_cam(w->house);
    /* the camera and the light of the hour */
    cam_x = home;
    light_a = light_b = w->house / 2 % LIGHTS;
    light_k = 0;
    if (state == ST_TITLE) cam_x = lot_cam(SQUARE);
    else if (w->house == 0 && w->t < PAN_T) cam_x = lot_cam(SQUARE) + hu_ease_inout(w->t, PAN_T, home - lot_cam(SQUARE));
    if (w->phase == PH_MOVE && state != ST_TITLE) {
        cam_x += hu_ease_inout(w->pt, MOVE_T, lot_cam(w->house + 1) - home);
        light_b = (w->house + 1) / 2 % LIGHTS;
        light_k = light_a == light_b ? 0 : w->pt * 256 / MOVE_T;
    }
    int ox = home - cam_x + sx;
    for (int i = 1; i < 16; i++)
        rs_pal_set(RS_PAL_BG(PAL_TOWN) + i, hu_lerp_color(gm_town_pals[light_a][i], gm_town_pals[light_b][i], light_k));
    street_up = state == ST_TITLE && !tall() ? TITLE_UP : 0;
    calm = state == ST_TITLE && tall();
    cam_x -= sx;
    quake = play && !paused && w->phase == PH_FIRE && w->crack && !w->over_t ? ((w->t / 3) & 1 ? 1 : -1) * (w->crack > CRACK_T * 2 / 3 ? 2 : 1) : 0;
    alarm = 0;
    if (play && w->phase == PH_FIRE && w->crack && !w->over_t) {        /* a slow pulse, then a quicker one (never more than two a second) */
        int beat = w->crack > CRACK_T * 2 / 3 ? 30 : 60, u = w->crack % beat;
        alarm = (u * 2 < beat ? u : beat - u) * 2 * 130 / beat;
        alarm_lot = w->house;
    }
    sink_columns(w);
    street_columns();
    ht_pin(play ? HT_PIN_OFF : pin);                    /* a phone: the title and the panels where every game has them */
    rs_bg_scroll(RS_BG1, 0, -slide);
    rs_bg_scroll(RS_BG2, cam_x, street_up - sy);
    rs_bg_scroll(RS_BG3, fdiv(cam_x, 4), street_up - sy);

    if ((play ? ST_PLAY : state) != shown_state || best != shown_best) {
        hu_clear();
        shown_state = -1;
    }
    rs_oam_clear();
    if (state == ST_TITLE) draw_title(st_t, best);
    if (state == ST_OVER) draw_over(w, st_t, best, new_best, slide);
    if (play) {
        if (shown_state != ST_PLAY && corners(w->players)) hu_score_tags(w->players, CHIPS_LOW);
        draw_hud(w);
        draw_hint(w, touch);
    }
    shown_state = play ? ST_PLAY : state;
    shown_best = best;
    ht_pause(paused, 13);
    rs_bg_enable(RS_BG1, !play || paused || corners(w->players));       /* (else nothing in it in a run: the HUD is sprites) */
    if (state == ST_TITLE) return;

    if (w->phase == PH_CLEAR && w->pt < 46) points(CLEAR_PTS, (int)(w->h[0].x / Q8_ONE), GROUND_Y - 72 - w->pt / 2);
    draw_people(w, ox);
    draw_hippos(w, sx);
    draw_hydrants(w, w->house, ox);
    draw_marks(w, ox);
    draw_fall(w, ox);
    draw_cells(w, ox + quake);
    draw_wash(w, w->house, ox + quake);
    if (w->phase == PH_MOVE) {
        int next = ox + lot_cam(w->house + 1) - home;
        draw_hydrants(w, w->house + 1, next);
        draw_wash(w, w->house + 1, next);
    }
}

/* ---- save states (main.c) ---- */
/* a state saved on a screen of another size brings that size's maps and tiles: this screen's again, the UI redrawn */
void draw_state_loaded(void)
{
    int shape = ht_shape_reset();
    if (!shape && rs_bg_map_w(RS_BG2) == map_w() && rs_bg_map_h(RS_BG2) == map_h() && rs_bg_map_w(RS_BG3) == town_w()) return;
    maps_setup();
    shown_state = -1;
}

#define S(v) rs_state_var("draw." #v, &(v), sizeof(v))
void draw_state(void)
{
    S(shown_state); S(shown_best); S(col_lo); S(col_hi); S(cam_x); S(light_a); S(light_b); S(light_k); S(street_up); S(calm); S(sink_lot); S(sink); S(quake); S(alarm); S(alarm_lot);
    RS_STATE_RASTER(raster);
}
#undef S
