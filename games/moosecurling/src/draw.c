/*
 * Moose Curling: video. A sheet of ice between two forests, seen from above (DESIGN.md "Screen and layers"):
 *   BG1 the UI (the house kit), BG2 the snowdrifts, BG3 the lake (the ice, the house painted under it, the snow, the pines);
 *   the light changes on the way up the ladder: morning, noon, evening, night, and the dusk of the title. Sprites: the
 *   moose and their stones (OBJ 0; players 2-4 OBJ 1, 4, 5; the rival OBJ 7), the hats, the audience and the fisherman
 *   (OBJ 2), the target, the marks, the effects (OBJ 6), the kit's with its touch buttons (OBJ 3).
 * The sheet is 600 lines long: a phone held upright (a zoomed screen of 600 lines) shows it whole; on 240 lines the camera
 * shows the house while a player aims, then goes with the stone. Widescreen: the sheet is centred, more forest.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/moosecurling/LICENSE.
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
    {RS_RGB8(255, 226, 176), RS_RGB8(226, 160, 104), RS_RGB8(160, 96, 72)},
    {RS_RGB8(240, 252, 255), RS_RGB8(150, 210, 246), RS_RGB8(78, 136, 214)}};

/* the light: what it does to the lake's colours, per 256 */
enum { LIGHT_DUSK = 4 };
static const uint16_t lights[5][3] = {{256, 250, 250}, {250, 254, 256}, {256, 222, 222}, {150, 172, 232}, {80, 100, 166}};

#define LAKE_ROWS   80
#define SNOW_COL    8           /* the snow map: its corner 0,0 at tile 8,31 */
#define SNOW_ROW    31
#define PUFFS       10
#define FAN_ROWS    4
#define TOUCH_TILE  (KIT_OBJ_TILE + HU_OBJ_TILES)       /* the kit's touch buttons, after its other sprites */

enum { FX_NONE, FX_PUFF, FX_POW, FX_CHIP };
typedef struct effect { int16_t kind, x, y, t; } effect;

static int shown_state = -1, shown_best = -1, shown_phase = -1, shown_n, shown_turn;
static int shown_light = -1, shown_rival = -1, btn_loaded;
static int cam;                         /* world y - stage y */
static int16_t row_of[128];             /* the lake's row in each row of the map, -1: none */
static int16_t slot_spr[MOOSE_SLOTS], slot_used[MOOSE_SLOTS], hat_spr;      /* the big sprites in the sprite memory */
static effect fxs[PUFFS];
static int fx_next, joy;                /* joy: frames the audience hops */
static int swx, swy, sw_flip;           /* the sweeper: its place, its side of the stone */
static int pick_y, slots_x[MAX_PLAYERS], slots_y;       /* the title's places a finger may touch */

static int tall(void) { return rs_screen_height() > RS_SCREEN_H; }
static int cam_low(void) { return tall() ? WORLD_TOP - rs_screen_top() : 0; }
static int cam_high(void)
{
    int hi = WORLD_BOTTOM - rs_screen_bottom();
    return hi > cam_low() ? hi : cam_low();
}
int draw_cam(void) { return cam; }

/* ---- the layers --------------------------------------------------------------------------------------------------------- */
static int map_w(void) { return rs_screen_width() > 512 ? 128 : 64; }
static int map_h(void) { return tall() ? 128 : 32; }
static int snow_h(void) { return tall() ? 64 : 32; }        /* (the drifts lie within 32 rows) */

static void maps_setup(void)
{
    rs_bg_setup(RS_BG1, map_w(), 64, VR_BG1);           /* (64 rows: the panels slide in from under the screen) */
    rs_bg_setup(RS_BG2, 32, snow_h(), VR_BG2);
    rs_bg_setup(RS_BG3, map_w(), map_h(), VR_BG3);
    for (int l = 0; l < 3; l++) rs_bg_enable(l, 1);
    for (int r = 0; r < 128; r++) row_of[r] = -1;
    rs_bg_window(RS_BG2, RS_WIN1_OUT);                  /* the snow's map repeats every 256 px */
    rs_window(0, LANE_L - 6, LANE_R + 6);
}

/* The UI's map has 512 lines, an upright phone shows more: under them it would begin again (the top of the results' banner
 * on the last lines) */
static void raster(int line, void *user)
{
    (void)user;
    if (line == rs_screen_top()) rs_bg_enable(RS_BG1, 1);
    if (line == 512) rs_bg_enable(RS_BG1, 0);
    if (ht_narrow() && shown_state == ST_OVER) rs_bg_enable(RS_BG1, ht_pin_line(HT_PIN_PANEL, line));   /* (the panel slides in: once, not twice) */
}

/* the rows of the lake (and of its snow) that the camera sees */
static void draw_lake(const world *w, int play)
{
    int sx = hu_shake_x(), sy = hu_shake_y(), y0 = cam + rs_screen_top() - LAKE_Y0, y1 = y0 + rs_screen_height(), mh = map_h();
    const ice *k = &w->k;
    for (int r = y0 >> 3; r <= y1 >> 3; r++) {
        int m = r & (mh - 1), src = r < 0 ? 0 : r >= LAKE_ROWS ? LAKE_ROWS - 1 : r;
        if (row_of[m] != r) {
            row_of[m] = (int16_t)r;
            for (int x = 0; x < map_w(); x++) rs_bg_put(RS_BG3, x, m, gm_lake_map[src * 64 + (x & 63)]);
        }
        int gy = r - SNOW_ROW;
        if (!play || !k->has_snow) continue;
        for (int gx = 0; gx < SNOW_W - 1; gx++) {
            int in = gy >= 0 && gy < SNOW_H - 1;
            int c = in ? (k->snow[gy][gx] != 0) | (k->snow[gy][gx + 1] != 0) << 1 | (k->snow[gy + 1][gx] != 0) << 2 | (k->snow[gy + 1][gx + 1] != 0) << 3 : 0;
            rs_bg_put(RS_BG2, SNOW_COL + gx, r & (snow_h() - 1), gm_snow_map[c]);
        }
    }
    rs_bg_enable(RS_BG2, play && k->has_snow);
    rs_bg_scroll(RS_BG3, -sx, cam - LAKE_Y0 - sy);
    rs_bg_scroll(RS_BG2, SNOW_COL * 8 - SNOW_X0 - sx, cam - LAKE_Y0 - sy);
}

static void set_light(int l)
{
    if (l == shown_light) return;
    shown_light = l;
    for (int i = 0; i < 64; i++) {                        /* the lake's three palettes, the snow's */
        rs_color c = i < 48 ? gm_lake_pal[i] : gm_snow_pal[i - 48];
        if (!(i & 15)) continue;
        int r = (c & 31) * lights[l][0] >> 8, g = (c >> 5 & 31) * lights[l][1] >> 8, b = (c >> 10 & 31) * lights[l][2] >> 8;
        rs_pal_set(RS_PAL_BG(PAL_LAKE) + i, RS_RGB(r, g, b));
    }
}

void draw_init(void)
{
    rs_screen_origin(rs_screen_margin());               /* widescreen: the 320-px stage centred */
    if (tall()) rs_screen_origin_v(-WORLD_TOP);
    hu_config hc = hu_defaults();       /* BG1 at VRAM 0, the kit at 0 on palette 0, the logo at 320 on palette 5 */
    hc.obj_tile = KIT_OBJ_TILE;         /* the kit sprites after the game's */
    hc.obj_vram = VR_OBJ;
    hc.obj_pal = 3;
    hu_init(&hc);
    rs_backdrop(RS_RGB8(40, 60, 100));
    rs_tiles_load(VR_BG2, gm_snow_tiles, gm_snow_tile_count);
    rs_tiles_load(VR_BG3, gm_lake_tiles, gm_lake_tile_count);
    maps_setup();
    rs_obj_base(VR_OBJ);
    rs_tiles_load(VR_OBJ, gm_obj_tiles, gm_obj_tile_count);
    rs_pal_load(RS_PAL_OBJ(0), gm_obj_pals, 48);        /* (the kit loaded OBJ 3) */
    rs_pal_load(RS_PAL_OBJ(4), gm_obj_pals + 64, 48);
    for (int i = 0; i < MOOSE_SLOTS; i++) slot_spr[i] = -1;
    hat_spr = -1;
    cam = cam_high();
    rs_raster(raster, NULL);
}

/* ---- sprites -------------------------------------------------------------------------------------------------------- */
static int seen(int x, int y, int w, int h)
{
    return x > rs_screen_left() - w && x < rs_screen_right() && y > rs_screen_top() - h && y < rs_screen_bottom();
}

static void spr(int id, int x, int y, int prio, int pal, int flags)
{
    const gm_sprite_def *d = &gm_spr[id];
    if (seen(x, y, d->w, d->h)) rs_spr(x, y, d->tile, d->w, d->h, pal >= 0 ? pal : d->pal, prio, flags);
}
/* the same, at a place on the ice (world y) */
static void wspr(int id, int x, int y, int pal, int flags) { spr(id, x + hu_shake_x(), y - cam + hu_shake_y(), 2, pal, flags); }

static int side_pal(const world *w, int side) { return w->ladder && side ? PAL_RIVAL : side ? hu_player_pal(side) : 0; }

/* a picture of the moose, loaded into a slot of the sprite memory when it is not there; x, y: its corner on the stage */
static void moose(int id, int x, int y, int prio, int pal, int flags, int hat)
{
    int s = -1;
    if (!seen(x, y, 48, 48)) return;
    for (int i = 0; i < MOOSE_SLOTS; i++) if (slot_spr[i] == id) s = i;
    for (int i = 0; i < MOOSE_SLOTS && s < 0; i++)
        if (!slot_used[i]) {
            s = i;
            slot_spr[i] = (int16_t)id;
            rs_tiles_load(VR_OBJ + SLOT_MOOSE + i * 36, gm_rom_tiles + gm_spr[id].tile * RS_TILE_BYTES, 36);
        }
    if (s < 0) return;
    slot_used[s] = 1;
    if (hat >= 0) {
        const int8_t *b = gm_brow[id - SPR_HERO_IDLE];
        if (hat_spr != hat) {
            hat_spr = (int16_t)hat;
            rs_tiles_load(VR_OBJ + SLOT_HAT, gm_rom_tiles + gm_spr[SPR_HAT + hat].tile * RS_TILE_BYTES, 12);
        }
        rs_spr(x + (flags & RS_SPR_HFLIP ? 47 - b[0] : b[0]) - 16, y + b[1] - 18, SLOT_HAT, 32, 24, gm_spr[SPR_HAT].pal, prio, flags);
    }
    rs_spr(x, y, SLOT_MOOSE + s * 36, 48, 48, pal, prio, flags);
}

static int rival_hat(int rung) { return rung < RIVALS ? rung : RIVALS - 1; }
static void side_moose(const world *w, int side, int id, int x, int y, int flags)
{
    moose(id, x + hu_shake_x(), y - cam + hu_shake_y(), 2, side_pal(w, side), flags, w->ladder && side ? rival_hat(w->rung) : -1);
}

static void set_rival(int rung)
{
    rung = rival_hat(rung);
    if (shown_rival == rung) return;
    shown_rival = rung;
    rs_pal_load(RS_PAL_OBJ(PAL_RIVAL), gm_rival_pals + rung * 16, 16);
}

/* +N, gold, rising */
static void points(int n, int cx, int y)
{
    int w = n > 9 ? 3 : 2, x = cx - w * 7 / 2;
    spr(SPR_NUM, x, y, 3, -1, 0);
    if (n > 9) spr(SPR_NUM + 1 + n / 10 % 10, x += 7, y, 3, -1, 0);
    spr(SPR_NUM + 1 + n % 10, x + 7, y, 3, -1, 0);
}

/* ---- the effects: started by the world's events ------------------------------------------------------------------------ */
static void effect_at(int kind, int x, int y)
{
    effect *e = &fxs[fx_next];
    fx_next = (fx_next + 1) % PUFFS;
    e->kind = (int16_t)kind, e->x = (int16_t)x, e->y = (int16_t)y, e->t = 0;
}

void draw_events(const world *w)
{
    const ice *k = &w->k;
    if (w->ev & (EV_BANK | EV_OUT)) { effect_at(FX_PUFF, k->ev_x - 5, k->ev_y); effect_at(FX_PUFF, k->ev_x + 5, k->ev_y - 4); }
    if (w->ev & EV_KNOCK && k->ev_v > 8) effect_at(FX_POW, k->ev_x, k->ev_y);
    if (w->ev & (EV_POST)) effect_at(FX_POW, k->ev_x, k->ev_y);
    if (w->ev & EV_STROKE && w->cur >= 0) {
        effect_at(FX_CHIP, PX(k->s[w->cur].x), PX(k->s[w->cur].y) - 13);
        if (ice_snow_at(k, PX(k->s[w->cur].x), PX(k->s[w->cur].y) - 14)) effect_at(FX_PUFF, PX(k->s[w->cur].x), PX(k->s[w->cur].y) - 15);
    }
    if ((w->ev & EV_KNOCK && k->ev_v > 24) || w->ev & EV_COUNT) joy = joy > 40 ? joy : 40;
    if (w->ev & (EV_BULL | EV_WIN)) joy = 110;
    if (w->ev & EV_TURN) swx = swy = 0;
}

static void draw_effects(void)
{
    for (int i = 0; i < PUFFS; i++) {
        effect *e = &fxs[i];
        if (e->kind == FX_PUFF) wspr(SPR_PUFF + e->t / 7, e->x - 8, e->y - 8, -1, 0);
        if (e->kind == FX_POW) wspr(SPR_POW + e->t / 6, e->x - 16, e->y - 16, -1, 0);
        if (e->kind == FX_CHIP)
            for (int k = -1; k < 2; k++) wspr(SPR_CHIP + (e->t / 4 & 1), e->x - 4 + k * (6 + e->t), e->y - 2 - e->t * (3 - e->t / 5) / 2, -1, 0);
        if (++e->t >= (e->kind == FX_PUFF ? 21 : 12)) e->kind = FX_NONE;
    }
}

/* the weather, over everything on the ice: snow, the wind's streaks */
static void draw_weather(const world *w, int snow, int wind)
{
    int h = rs_screen_height() + 16, wd = rs_screen_width() + 16, t = w->t;
    (void)t;
    if (snow)
        for (int i = 0; i < 20; i++) {
            int v = 1 + i % 2, x = (i * 83 + t * (wind ? (wind > 0 ? 2 : -2) : 0) + hu_bob(t + i * 9, 90, 6)) % wd, y = (i * 57 + t * v * 2 / 3) % h;
            spr(SPR_FLAKE + (i & 1), rs_screen_left() - 8 + (x + wd) % wd, rs_screen_top() - 8 + y, 2, -1, 0);
        }
    if (wind) {
        int a = wind < 0 ? -wind : wind, n = 3 + a * 6 / CURL;
        for (int i = 0; i < n; i++) {
            int sp = 2 + a * 3 / CURL, x = (i * 97 + t * sp) % wd;
            spr(SPR_GUST, wind > 0 ? rs_screen_left() - 16 + x : rs_screen_right() - x, rs_screen_top() + (i * 71 + 40) % rs_screen_height(), 2, -1,
                wind > 0 ? 0 : RS_SPR_HFLIP);
        }
    }
}

/* ---- the ice ------------------------------------------------------------------------------------------------------------- */
static void draw_stone(const world *w, int side, int x, int y, int turn)
{
    wspr(SPR_STONE + (turn & 3), x - 12, y - 13, side_pal(w, side), 0);
}

/* the stones, the lowest on the screen in front; the ones that count shine */
static void draw_stones(const world *w)
{
    int idx[STONES], n = 0, who = -1, lie[STONES], c = ice_lying(&w->k, &who, lie), counting = w->phase == PH_COUNT;
    for (int i = 0; i < w->k.n; i++) {
        if (w->k.s[i].state != SS_REST && w->k.s[i].state != SS_MOVE) continue;
        int j = n++;
        for (; j > 0 && w->k.s[idx[j - 1]].y < w->k.s[i].y; j--) idx[j] = idx[j - 1];
        idx[j] = i;
    }
    for (int i = 0; i < n; i++) {
        const stone *s = &w->k.s[idx[i]];
        draw_stone(w, s->side, PX(s->x), PX(s->y), s->rot >> 9);
    }
    for (int i = 0; i < c; i++) {
        const stone *s = &w->k.s[lie[i]];
        if (counting && i >= w->count_i) break;
        if (counting || ice_dist(s) <= (HOUSE_R + STONE_R) * 16)
            wspr(SPR_GLOW + ((w->t / (counting ? 6 : 24)) & 1), PX(s->x) - 16, PX(s->y) - 17, -1, 0);
    }
}

/* the count: a circle of gold opens round the middle, as far as each stone that counts when its bell rings: the nearest wins */
static void draw_measure(const world *w)
{
    static const int16_t quarter[7] = {256, 247, 222, 181, 128, 66, 0};         /* a cosine, 15 degrees a step */
    if (w->phase != PH_COUNT || !w->count_n) return;
    int i = w->pt / COUNT_T, n = w->count_n, u = i < n ? w->pt % COUNT_T : COUNT_T;
    if (i >= n) i = n - 1;
    int from = i ? ice_dist(&w->k.s[w->count_idx[i - 1]]) : 0, to = ice_dist(&w->k.s[w->count_idx[i]]);
    int r = from + (to - from) * u / COUNT_T;           /* 1/16 px */
    for (int k = 0; k < 24; k++) {
        int q = k / 6, a = k % 6, c = quarter[a], s = quarter[6 - a];
        int x = q == 0 ? c : q == 1 ? -s : q == 2 ? -c : s, y = q == 0 ? s : q == 1 ? c : q == 2 ? -s : -c;
        wspr(SPR_TICK, TEE_X - 4 + x * r / 4096, TEE_Y - 4 + y * r / 4096, -1, 0);
    }
}

/* The first throw, before anybody holds the button: a ghost hand does, over and over, and the mark climbs to the target.
 * Its charge now (0: the hand is up; at the target it lets go and the mark waits there); *down: the hand presses */
static int ghost_charge(const world *w, int *down)
{
    int full = 1, u;
    while (full < CHARGE_T1 && charge_dist(full) < START_Y - w->ty) full++;
    u = w->pt % (24 + full + 36) - 24;
    *down = u >= 0 && u < full;
    return u < 0 ? 0 : u < full ? u + 1 : full;
}

/* the way to the target, as a stone thrown just hard enough would go: less and less of it on the way up the ladder;
 * while the button is held, the way of the throw as it is now and the mark where it stops */
static void draw_aim(const world *w, int hint)
{
    static const uint8_t part[RIVALS] = {100, 100, 85, 85, 70, 70, 60, 60};
    int16_t dots[40][2];
    int32_t vx, vy, ex, ey;
    ice k = w->k;
    k.has_snow = 0, k.wind = 0;                         /* the snow and the wind are left to the player */
    int dist = w->charge ? charge_dist(w->charge) : START_Y - w->ty;
    ice_throw(&k, w->tx, w->ty, w->spin, dist, 0, &vx, &vy);
    int n = ice_path(&k, TEE_X * Q20, START_Y * Q20, vx, vy, w->spin, &ex, &ey, dots, 40);
    int end = w->ladder ? (START_Y - w->ty) * part[rival_hat(w->rung)] / 100 : 400;
    if (w->charge && PX(ey) > OUT_Y) {
        int y = PX(ey) - cam, low = rs_screen_bottom() - 12;        /* still under the screen: it waits at its edge */
        spr(SPR_MARK + (w->t / 5 & 1), PX(ex) - 12, (y > low ? low : y) - 12, 2, -1, 0);
    }
    if (hint && !w->charge) {
        int down, c = ghost_charge(w, &down);
        ice_throw(&k, w->tx, w->ty, w->spin, charge_dist(c), 0, &vx, &vy);
        ice_path(&k, TEE_X * Q20, START_Y * Q20, vx, vy, w->spin, &ex, &ey, NULL, 0);
        if (c && (down || (w->t / 4 & 1))) wspr(SPR_MARK + (w->t / 5 & 1), PX(ex) - 12, PX(ey) - 12, -1, 0);
    }
    wspr(SPR_TARGET + (w->t / 16 & 1), w->tx - 16, w->ty - 16, -1, 0);
    for (int i = 1; i < n; i++) {
        if (!w->charge && START_Y - dots[i][1] > end) break;
        wspr(SPR_DOT + ((i + 40 - w->t / 8) & 1), dots[i][0] - 4, dots[i][1] - 4, -1, 0);
    }
}

/* the stone on its way: the mark where it would stop if nobody swept, until the last metres */
static void draw_slide_mark(const world *w)
{
    const stone *s = &w->k.s[w->cur];
    int32_t ex, ey;
    if (s->state != SS_MOVE || !s->spin) return;
    ice_path(&w->k, s->x, s->y, s->vx, s->vy, s->spin, &ex, &ey, NULL, 0);
    if (PX(s->y) - PX(ey) < 46 || PX(ey) < OUT_Y) return;
    wspr(SPR_MARK + (w->t / 10 & 1), PX(ex) - 12, PX(ey) - 12, -1, 0);
}

static void draw_moose(const world *w)
{
    int side = world_side(w), pt = w->pt, x = TEE_X - 24, y = START_Y - 7;
    if (w->phase == PH_AIM) {
        side_moose(w, side, w->charge ? SPR_HERO_WIND : SPR_HERO_AIM + (w->t / 28 & 1), x, y + (w->charge ? 2 + (w->t >> 2 & 1) : 0), 0);
        side_moose(w, side, SPR_HERO_GLIDE + (w->t / 28 & 1), TEE_X - 80, START_Y - 78, 0);
        return;
    }
    if (w->phase == PH_WINDUP) {
        side_moose(w, side, pt < 12 ? SPR_HERO_WIND : SPR_HERO_PUSH, x, y + (pt < 12 ? pt / 2 : 6), 0);
        side_moose(w, side, SPR_HERO_GLIDE, TEE_X - 80, START_Y - 78, 0);
        return;
    }
    if (w->phase != PH_SLIDE && w->phase != PH_SETTLE) return;
    const stone *s = &w->k.s[w->turn];
    int go = w->phase == PH_SETTLE ? 60 : pt < 60 ? pt : 60;
    int work = w->sweep > 0 && w->phase == PH_SLIDE, sx = PX(s->x), sy = PX(s->y);
    if (!swy) swx = TEE_X - 80, swy = START_Y - 78, sw_flip = 0;
    if (s->state == SS_MOVE || s->state == SS_REST) {
        if (sx < 104) sw_flip = 1;
        if (sx > 216) sw_flip = 0;
        int tx = sw_flip ? sx + (work ? -10 : 8) : sx - (work ? 38 : 56), ty = sy - (work ? 56 : 32);
        if (s->state == SS_REST || w->phase == PH_SETTLE) tx += sw_flip ? 14 : -14;
        int dx = tx - swx, dy = ty - swy;
        swx += work ? dx * 2 / 3 : dx / 5, swy += work ? dy * 2 / 3 : dy / 3;
    }
    side_moose(w, side, work ? SPR_HERO_SWEEP + (w->t / 4 & 3) : SPR_HERO_GLIDE + (w->t / 12 & 1), swx, swy, sw_flip ? RS_SPR_HFLIP : 0);
    side_moose(w, side, SPR_HERO_PUSH, x, y + 6 - hu_ease_out(go, 60, 52), 0);
}

static void draw_fans(const world *w, int t)
{
    (void)w;
    for (int i = 0; i < FAN_ROWS * 2; i++) {
        int right = i & 1, y = 58 + (i >> 1) * 33 + (right ? 9 : 0), x = right ? 264 + (i & 2) : 32 - (i & 2);
        int hop = joy > 0 && (t / 8 + i) % 2;
        if (!tall() && rs_screen_margin() <= 20 && y - 12 - cam < 38) continue;     /* (behind the two sides' icons) */
        wspr(SPR_FAN + (i * 7 / 2 % 5) * 2 + hop, x, y - 12, -1, right ? RS_SPR_HFLIP : 0);
    }
}

/* ---- the HUD --------------------------------------------------------------------------------------------------------------- */
/* a side's icon, its stones still to come (and its points) */
static void draw_side(const world *w, int side, int x, int y, int right)
{
    int left = world_left(w, side), on = w->phase < PH_COUNT && w->phase > PH_ENTER && world_side(w) == side, pal = side_pal(w, side);
    int bob = on ? (w->t / 10 & 1) : 0;
    spr(SPR_HERO_ICON, right ? x - 16 : x, y - bob, 3, pal, 0);
    if (on && w->ladder) spr(SPR_TICK + 1, right ? x - 28 : x + 20, y + 4, 3, -1, 0);
    if (on && !w->ladder) spr(SPR_TICK, right ? x - 12 : x + 4, y - 8 - bob, 3, -1, 0);
    if (!w->ladder) hu_number_at(w->pts[side], right ? x - 18 : x + 18, y, right ? 1 : -1, 3);
    for (int i = 0; i < left; i++) spr(SPR_PEBBLE, right ? x - 9 - i * 9 : x + 1 + i * 9, y + 19, 3, pal, 0);
}

static void draw_hud(const world *w)
{
    int o = rs_screen_origin_x(), x0 = rs_screen_visible_x0() - o + 8, x1 = rs_screen_visible_x1() - o - 8, top = rs_screen_top();
    int y = top + (tall() ? 34 : 8);
    if (!tall()) x0 = rs_screen_margin() > 20 ? -8 : 36, x1 = RS_SCREEN_W - x0;     /* near the sheet, clear of the corner buttons */
    if (w->ladder) {
        hu_number_at(w->total, RS_SCREEN_W / 2, top + 10, 0, 3);
        draw_side(w, 0, x0, y, 0), draw_side(w, 1, x1, y, 1);
        return;
    }
    for (int p = 0; p < w->sides; p++) {
        if (tall()) draw_side(w, p, x0 + 4 + p * (x1 - x0) / w->sides, y - 6, 0);
        else draw_side(w, p, p & 1 ? x1 : x0, y + (p >> 1) * 32, p & 1);
    }
}

/* the ladder: a diamond a rival, the beaten ones gold */
static void draw_ladder(int rung, int cx, int y, int t)
{
    for (int i = 0; i < RIVALS; i++)
        spr(i < rung ? SPR_TICK : i == rung || rung >= RIVALS ? SPR_TICK + 1 : SPR_TICK + 2, cx - RIVALS * 5 + i * 10, y - (i == rung ? t / 12 & 1 : 0), 3, -1, 0);
}

static void draw_button(const view *v, const world *w)
{
    int fast = w->ladder && !world_human(w) && v->rival && w->phase >= PH_AIM && w->phase <= PH_SETTLE;     /* a finger hurries it */
    if (!v->touch || (!fast && (!world_human(w) || w->phase != PH_AIM))) return;
    if (!btn_loaded) {
        hu_touch_load(TOUCH_TILE);
        btn_loaded = 1;
    }
    int x, y;
    hu_button push = v->push;
    if (fast) {
        push.fingers = v->fast != 0;
        hu_button_icon(&push, &x, &y);
        spr(SPR_ICON_FAST, x, y, 3, -1, 0);
        hu_button_draw(&push, 0, TOUCH_TILE, 3);
        return;
    }
    if (v->curl) {
        hu_button_icon(&v->turn, &x, &y);
        spr(SPR_ICON_CURL, x, y, 3, -1, w->spin > 0 ? 0 : RS_SPR_HFLIP);
        hu_button_draw(&v->turn, 0, TOUCH_TILE, 3);
    }
    push.fingers = w->charge != 0;                      /* (a finger on the stone holds it too) */
    hu_button_icon(&push, &x, &y);
    spr(SPR_ICON_THROW, x, y, 3, -1, 0);
    hu_button_draw(&push, 0, TOUCH_TILE, 3);
}

/* The first throws, shown without a word, one thing at a time: the button is held (the target is on the middle already),
 * the broom rubbed; from the second throw on the target is dragged */
static void draw_hint(const world *w, const view *v)
{
    int t = w->t, ty = w->ty - cam;
    if (v->hint & HINT_FAST) {
        if (v->touch && !v->fast && w->phase >= PH_AIM && w->phase <= PH_SETTLE)
            spr(SPR_HAND + (t % 60 > 14), v->push.x - 2, v->push.y + 2 - (t % 60 > 14 ? 0 : 12), 3, -1, 0);
        return;
    }
    if (w->phase == PH_AIM && w->charge && (v->hint & HINT_THROW)) {
        /* let go when the mark is on the target */
        int d = charge_dist(w->charge) - (START_Y - w->ty), up = d > -14;
        if (v->touch) spr(SPR_HAND + !up, v->push.x - 2, v->push.y - 2 - up * 8, 3, -1, 0);
        else hu_glyph(HU_BTN_A, w->tx + 22, ty - 8, !up, 3);
        return;
    }
    if (w->phase == PH_AIM && !w->charge && (v->hint & (HINT_THROW | HINT_AIM))) {
        int first = !(v->hint & HINT_THROW), u = t % 80, down;
        ghost_charge(w, &down);
        if (first && w->pt > 200) return;
        if (first && v->touch) {
            spr(SPR_HAND + (u < 60), w->tx - 4 + hu_bob(t, 80, 22), ty + 4, 3, -1, 0);
        } else if (first) {
            spr(SPR_DPAD + (t / 16 & 1), w->tx + 22, ty - 8, 3, -1, t / 32 & 1 ? RS_SPR_HFLIP : 0);
        } else if (v->touch) {
            spr(SPR_HAND + down, v->push.x - 2, v->push.y + 2 - !down * 12, 3, -1, 0);
        } else {
            hu_glyph(HU_BTN_A, w->tx + 22, ty - 8, down, 3);
        }
        return;
    }
    if (w->phase == PH_SLIDE && (v->hint & HINT_SWEEP)) {
        const stone *s = &w->k.s[w->cur];
        int32_t ex, ey;
        if (s->state != SS_MOVE || !s->spin) return;
        ice_path(&w->k, s->x, s->y, s->vx, s->vy, s->spin, &ex, &ey, NULL, 0);
        if (PX(ey) < TEE_Y + 16) return;                /* long enough: nothing to sweep */
        int x = PX(s->x), y = PX(s->y) - cam;
        if (v->touch) spr(SPR_HAND + 1, x + 14 + hu_bob(t, 16, 9), y + 6, 3, -1, 0);
        else hu_glyph(HU_BTN_A, x + 16, y - 6, t / 7 & 1, 3);
    }
}

/* ---- the title, the banners, the results ------------------------------------------------------------------------------------- */
static void slot_icon(int p, int cx, int cy, int t, void *user)
{
    (void)user;
    spr(SPR_HERO_ICON, cx - 8, cy - 8 + hu_bob(t + p * 16, 64, 1), 3, p ? hu_player_pal(p) : 0, 0);
}

static void draw_title(const world *w, const view *v)
{
    static const char title[] = "MOOSE CURLING";
    int t = v->st_t, n = hu_players(), solo = n == 1, feet, row;
    ht_title tc = {HTR(PLAY), MAX_PLAYERS, HT_ROW_SLOTS, 0, NULL, 1};
    ht_title_out o;
    set_rival(v->rung);
    if (!ht_narrow()) {
        if (shown_state != ST_TITLE) hu_logo(title, title_ramps, 2, 1, 0);
        hu_title_draw(t, v->best);
        hu_title_sprites(t, slot_icon, NULL);
        for (int p = 0; p < MAX_PLAYERS; p++) hu_slot_pos(p, &slots_x[p], &slots_y);
        row = 15, feet = 107;
    } else {
        if (shown_state != ST_TITLE) ht_logo(title, title_ramps, 2, HT_ROW_LOGO, 0);
        ht_title_draw(&tc, t, v->best, &o);
        ht_title_sprites(&tc, &o, t, slot_icon, NULL);
        for (int p = 0; p < MAX_PLAYERS; p++) slots_x[p] = o.slot_cx[p];
        slots_y = o.slot_cy;
        row = (o.gap_y1 - 18 - ht_pin_dy(HT_PIN_TITLE)) / 8;
        feet = 30 * 8 + ht_pin_dy(HT_PIN_TITLE) + 88;
    }
    if (n < MAX_PLAYERS && v->touch) spr(SPR_PLUS, slots_x[n] - 8, slots_y - 8, 3, -1, 0);     /* a friend's place on this phone */
    if (!ht_narrow() && !v->touch) hu_title_share_draw(v->couch, MAX_PLAYERS, slots_x[n & 3], slots_y, t);       /* ... or this pad goes round */
    hu_clear_rows(row, 1);
    pick_y = row * 8 + 4 + (ht_narrow() ? ht_pin_dy(HT_PIN_TITLE) : 0);
    if (solo) {
        const char *name = rivals[rival_hat(v->rung)].name;
        int x = hu_center(name, 0), wd = hu_width(name, 0);
        hu_text(x, row, name);
        if (v->rung > 0) hu_text(x - 3, row, HU_ARROW_LEFT);
        if (v->rung < v->reached) hu_text(x + wd + 2, row, HU_ARROW_RIGHT);
        else if (v->reached < RIVALS - 1) spr(SPR_LOCK, (x + wd + 1) * 8 + 4, pick_y - 4, 3, -1, 0);
        draw_ladder(v->rung, RS_SCREEN_W / 2, ht_narrow() ? feet + 14 : pick_y + 5, t);     /* (a phone: under the two moose) */
    }
    /* who meets on the ice */
    int m = solo ? 2 : n, step = n > 3 ? 52 : n > 2 ? 60 : 72;
    for (int p = 0; p < m; p++) {
        int x = RS_SCREEN_W / 2 - (m - 1) * step / 2 + p * step, id = SPR_HERO_IDLE + (t / 28 & 1);
        int pal = p == 0 ? 0 : solo ? PAL_RIVAL : hu_player_pal(p);
        spr(SPR_STONE + ((t / 24 + p) & 3), x + ((p & 1) && m < 3 ? -36 : 13), feet - 13, 2, pal, 0);
        moose(id, x - 24, feet - 47, 2, pal, 0, solo && p ? rival_hat(v->rung) : -1);
    }
    draw_weather(w, 1, 0);
}

int draw_title_pick(int x, int y)
{
    for (int p = 1; p < MAX_PLAYERS; p++)
        if (x > slots_x[p] - 24 && x < slots_x[p] + 24 && y > slots_y - 13 && y < slots_y + 13) return p + 1;
    if (hu_players() == 1 && y > pick_y - 22 && y < pick_y + 12 && (x < RS_SCREEN_W / 2 - 32 || x > RS_SCREEN_W / 2 + 32))
        return x < RS_SCREEN_W / 2 ? -1 : 1;
    return 0;
}

static void draw_over(const world *w, const view *v, int slide)
{
    static const int medals[4] = MEDAL_SCORES;
    int t = v->st_t, first = shown_state != ST_OVER || t == RETRY_LOCK, one = w->players == 1, n = w->players;
    const char *back = HTR(BACK_TITLE);
    hu_standing rs;
    hu_rank(&rs, n, w->pts, w->pts);
    int medal = world_beaten(w) ? hu_medal_of(w->total, medals) : 0;
    char note[24];                                      /* why it is over (18 letters at most) */
    if (w->count_n) snprintf(note, sizeof note, "%s WON", rivals[rival_hat(w->rung)].name);
    else snprintf(note, sizeof note, "NO STONE IN PLAY");
    if (ht_narrow()) {
        if (first && one) { ht_banner(4, HTR(GAME_OVER)); ht_gameover_panel(v->new_best, note, back); }
        if (first && !one) ht_results_panel(&rs, NULL);
        if (one) ht_gameover_sprites(w->total, v->best, medal, t, slide);
        else ht_results_sprites(&rs, t, slide);
        ht_retry_line_at(one ? ht_gameover_retry_row(note) : ht_results_retry_row(&rs), t, RETRY_LOCK, back);
    } else {
        if (first && one) { hu_banner(4, HTR(GAME_OVER)); hu_gameover_panel(1, v->new_best, w->total, 0); hu_gameover_note(note); }
        if (first && !one) hu_results_panel(&rs, NULL);
        if (one) { hu_gameover_sprites(1, w->total, 0, v->best, medal, t, slide); hu_retry_line(t, RETRY_LOCK, back); }
        else { hu_results_sprites(&rs, t, slide); hu_retry_line_at(hu_results_retry_row(&rs), t, RETRY_LOCK, back); }
    }
    for (int i = 0; i < rs.n && !one; i++) {
        int cx, cy;
        if (ht_narrow()) ht_results_icon_pos(&rs, i, &cx, &cy);
        else hu_results_icon_pos(&rs, i, &cx, &cy);
        spr(SPR_HERO_ICON, cx - 8, cy - 8 + slide, 3, rs.order[i] ? hu_player_pal(rs.order[i]) : 0, 0);
    }
    /* the moose beside the panel: proud, or sorry */
    int who = one ? 0 : rs.order[0], glad = !one || medal;
    int x = ht_narrow() ? RS_SCREEN_W / 2 - 24 : 8, y = ht_narrow() ? ht_pin_dy(HT_PIN_PANEL) + 268 : 186;
    moose((glad ? SPR_HERO_CHEER : SPR_HERO_SAD) + (t / (glad ? 12 : 28) & 1), x, y, 3, who ? hu_player_pal(who) : 0, 0, -1);
    draw_weather(w, 1, 0);
}

/* who comes; whose turn it is; who won */
static void draw_banners(const world *w, int first)
{
    int row = tall() ? 21 : 18;
    if (w->phase == PH_ENTER) {
        if (w->ladder) {
            const char *name = rivals[rival_hat(w->rung)].name;
            if (first) {
                const char *where = world_lake(w->rung)->name;
                int x = hu_center(where, 0), wd = hu_width(where, 0);
                ht_banner(row, name);
                hu_panel(x - 1, row + 4, wd + 2, 3);
                hu_box_text(x, row + 5, where);
            }
            draw_ladder(w->rung, RS_SCREEN_W / 2, (row + 8) * 8, w->pt);
            side_moose(w, 1, SPR_HERO_IDLE + (w->t / 20 & 1), TEE_X - 24, 90 + cam_low() - hu_slide_in(w->pt, 24, 60), 0);
        } else if (first) {
            char s[24];
            snprintf(s, sizeof s, "ROUND %d", w->end + 1);
            ht_banner(row, s);
        }
        return;
    }
    if (w->phase == PH_AIM && !w->ladder && w->pt < 70) {
        char s[16];
        snprintf(s, sizeof s, "P%d", world_side(w) + 1);
        if (first) ht_banner(row, s);
        return;
    }
    if (w->phase != PH_COUNT) return;
    int done = w->count_n * COUNT_T + 14;
    for (int i = 0; i < w->count_i; i++) {
        const stone *s = &w->k.s[w->count_idx[i]];
        int u = w->pt - (i + 1) * COUNT_T;
        if (w->ladder && w->won) break;
        points(w->gain[i], PX(s->x), PX(s->y) - 34 - cam - (u > 20 ? 10 : u / 2));
    }
    if (w->pt < done) return;
    if (w->pt == done) {
        char s[32];
        if (w->won < 0) snprintf(s, sizeof s, "DRAW!");
        else if (w->ladder) snprintf(s, sizeof s, "%s", w->won ? rivals[rival_hat(w->rung)].name : "YOU WIN!");
        else snprintf(s, sizeof s, "P%d SCORES", w->won + 1);
        if (w->ladder && w->won) strncat(s, " WINS", sizeof s - strlen(s) - 1);
        ht_banner(row, s);
    }
    int y = tall() ? 224 : 176, u = w->pt / 10 & 1;
    if (w->won < 0) return;
    if (w->ladder) {
        side_moose(w, 0, (w->won ? SPR_HERO_SAD : SPR_HERO_CHEER) + u, TEE_X - 66, y + cam_low(), 0);
        side_moose(w, 1, (w->won ? SPR_HERO_CHEER : SPR_HERO_SAD) + u, TEE_X + 18, y + cam_low(), 0);
    } else {
        side_moose(w, w->won, SPR_HERO_CHEER + u, TEE_X - 24, y + cam_low(), 0);
    }
}

/* the camera: the house while someone aims, the stone when it slides (a phone held upright: nothing moves) */
static void move_camera(const world *w, const view *v)
{
    int lo = cam_low(), hi = cam_high(), to = lo, quick = 6;
    if (v->state == ST_TITLE) { cam = hi; return; }
    if (w->phase == PH_AIM && !world_human(w)) to = hi;
    if (w->phase == PH_WINDUP) to = hi, quick = 3;
    if ((w->phase == PH_SLIDE || w->phase == PH_SETTLE) && w->turn < w->turns) {
        const stone *s = &w->k.s[w->turn];
        to = PX(s->y) - rs_screen_top() - rs_screen_height() * 62 / 100;
        if (s->state != SS_MOVE && s->state != SS_REST) to = cam;
        quick = 3;
    }
    to = to < lo ? lo : to > hi ? hi : to;
    int d = to - cam;
    cam += d / quick + (d > 0) - (d < 0);
}

void draw_frame(const world *w, const view *v)
{
    int play = v->state == ST_PLAY, phase = play ? w->phase : -1, turn = play ? w->turn * 2 + (w->phase == PH_AIM && w->pt >= 70) : 0;
    int slide = v->state == ST_OVER ? hu_slide_in(v->st_t, 20, 200) : 0;
    const lake *l = world_lake(w->ladder ? w->rung : 0);
    if (!v->paused) {
        move_camera(w, v);
        if (joy > 0) joy--;
    }
    set_light(!play ? LIGHT_DUSK : w->ladder ? l->light : (w->end & 1) ? 2 : 1);
    draw_lake(w, play);
    ht_pin(play ? HT_PIN_OFF : v->state == ST_TITLE ? HT_PIN_TITLE : HT_PIN_PANEL);
    rs_bg_scroll(RS_BG1, 0, -slide);

    int first = v->state != shown_state || v->best != shown_best || phase != shown_phase || hu_players() != shown_n || turn != shown_turn;
    if (first) {
        hu_clear();
        shown_state = -1;
    }
    rs_oam_clear();
    memset(slot_used, 0, sizeof slot_used);
    if (v->state == ST_TITLE) draw_title(w, v);
    if (v->state == ST_OVER) draw_over(w, v, slide);
    if (play) {
        if (w->ladder) set_rival(w->rung);
        draw_hud(w);
        draw_banners(w, first);
        if (world_human(w) || v->hint & HINT_FAST) draw_hint(w, v);
        draw_button(v, w);
    }
    shown_state = v->state, shown_best = v->best, shown_phase = phase, shown_n = hu_players(), shown_turn = turn;
    ht_pause(v->paused, 13);
    if (v->state == ST_TITLE) return;

    if (play) {
        draw_weather(w, w->k.has_snow, w->k.wind);
        draw_effects();
        if (w->phase == PH_AIM || w->phase == PH_WINDUP) {
            int s = world_side(w), pull = w->phase == PH_WINDUP ? (w->pt < 12 ? w->pt / 2 : 6 - (w->pt - 12)) : w->charge ? 2 : 0;
            draw_stone(w, s, TEE_X, START_Y + pull, (w->spin > 0 ? w->t : 4096 - w->t) >> 4);
            if (world_human(w) && w->phase == PH_AIM) draw_aim(w, v->hint & HINT_THROW);
        }
        if (w->phase == PH_SLIDE && world_human(w)) draw_slide_mark(w);
    }
    if (play) draw_measure(w);
    draw_stones(w);                                     /* in front of the moose: the sweeper hides none */
    if (play) draw_moose(w);
    for (int p = 0; p < w->k.posts; p++) wspr(SPR_FISHER + (w->t / 40 & 1), w->k.post_x[p] - 12, w->k.post_y[p] - 22, -1, 0);
    if (l->wind && play) {
        int a = w->k.wind < 0 ? -w->k.wind : w->k.wind;
        wspr(SPR_SOCK + (a > CURL * 45 / 100 ? 2 : a > 60), w->k.wind < 0 ? 246 : 252, 30, -1, w->k.wind < 0 ? RS_SPR_HFLIP : 0);
    }
    draw_fans(w, w->t);
}

/* ---- save states (main.c) ---- */
/* a state saved on a screen of another size brings that size's maps: this screen's again, the UI redrawn */
void draw_state_loaded(void)
{
    int shape = ht_shape_reset();
    if (!shape && rs_bg_map_w(RS_BG3) == map_w() && rs_bg_map_h(RS_BG3) == map_h()) return;
    maps_setup();
    cam = cam_low();
    shown_state = -1;
}

#define S(v) rs_state_var("draw." #v, &(v), sizeof(v))
void draw_state(void)
{
    S(shown_state); S(shown_best); S(shown_phase); S(shown_n); S(shown_turn); S(shown_light); S(shown_rival); S(btn_loaded);
    S(cam); S(row_of); S(slot_spr); S(slot_used); S(hat_spr); S(fxs); S(fx_next); S(joy); S(swx); S(swy); S(sw_flip);
    S(pick_y); S(slots_x); S(slots_y);
    RS_STATE_RASTER(raster);
}
#undef S
