/*
 * Stork Softly: video. A side-scroller (DESIGN.md "Screen"):
 *   BG1 the UI (the house kit), BG2 the ground, the obstacles and the nests' stands (a palette a land), written column by
 *   column as they come, BG3 the far hills and the clouds (parallax 1/4), the backdrop the sky's gradient: the hills' and the
 *   sky's colours melt from one land's to the next's;
 *   sprites: the storks (OBJ 0; players 2-4 OBJ 1, 4, 5), the babies (OBJ 2), the nests and the props (OBJ 6), what flies
 *   (OBJ 7), the kit's.
 * Widescreen: the stage's origin is the screen's left edge, a wider screen sees further ahead. A phone held upright: a
 * zoomed screen of 540 lines, more sky above and more ground below; the play is the same.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/storkexpress/LICENSE.
 */
#include "game.h"
#include "assets.h"
#include "house_ui.h"
#define HT_PIN_SLIDES 1          /* the panel slides in once and whole on an upright phone */
#include "house_tall.h"
#include <string.h>

/* the title logo: one 3-shade ramp per word (light, mid, dark) */
static const rs_color title_ramps[2][3] = {
    {RS_RGB8(255, 255, 255), RS_RGB8(226, 234, 248), RS_RGB8(156, 176, 218)},
    {RS_RGB8(255, 206, 150), RS_RGB8(250, 142, 82), RS_RGB8(212, 84, 62)}};

#define HORIZON_Y   200
#define GROUND_ROW  25          /* the ground picture's first line is stage y 200: its tufts */
#define GROUND_ROWS 13          /* its rows; the last 8 repeat below (a phone) */
#define ABOVE       184         /* a phone held upright: the lines above the 240 of the stage (a multiple of 8) */
#define MELT        320         /* px over which a land's colours turn into the next one's */
#define VIEW_X      14          /* a phone's first column in play: just behind the stork's tail */

static int shown_state = -1, shown_best = -1;
static int drawn_to = -1;       /* the next column of the world to write, in tiles; what is written follows ... */
static int32_t drawn_cam;       /* ... this camera (a run that starts again goes back) ... */
static uint32_t drawn_seed;     /* ... of this course */
static uint8_t sky[3][3];       /* the sky now: a phone's top, the 4:3 screen's top, the horizon */
static int view_t;              /* 0..32: the phone's view, from the title's (centred) to the play's */
static int dusk = 32;           /* 32..0: the title is before sunrise (its text reads), a run starts with the day */

/* VRAM is written as it is needed (the 64 KiB of a console of the time): two lands' tiles, and of the big or many-framed
 * sprites the one frame each shows, in the place of its set's first frames */
enum { SLOT_HERO, SLOT_BUNDLE = MAX_PLAYERS, SLOT_SKY = 2 * MAX_PLAYERS, SLOT_STORM, SLOT_BLOW, SLOT_CROW, SLOTS };
static int16_t slot_id[SLOTS];  /* the sprite in it, -1: none */
static int8_t bank_land[2];     /* the land in each half of BG2's tiles */

static int tall(void) { return rs_screen_height() > RS_SCREEN_H; }
static int mix(int a, int b, int k) { return a + (b - a) * k / 256; }

/* the sky's colour on a stage line, with the house dither step (4 lines of 8 a little lighter: no RGB555 bands) */
static void raster(int line, void *user)
{
    int up = line < 0, k = up ? -line * 256 / ABOVE : line < HORIZON_Y ? line * 256 / HORIZON_Y : 256, c[3];
    (void)user;
    if (ht_narrow() && shown_state == ST_OVER) rs_bg_enable(RS_BG1, ht_pin_line(HT_PIN_PANEL, line));   /* (the panel slides in: once, not twice) */
    if (k > 256) k = 256;
    for (int i = 0; i < 3; i++) c[i] = mix(sky[1][i], sky[up ? 0 : 2][i], k) + ((line & 4) ? (i == 1 ? 1 : 3) : 0);
    for (int i = 0; i < 3; i++) if (c[i] > 255) c[i] = 255;
    rs_pal_set(0, RS_RGB8(c[0], c[1], c[2]));
    if (rs_screen_top() < 0) rs_bg_enable(RS_BG2, !up);     /* (a phone: the ground's map comes round again at the top) */
}

/* the colours at world x: a land's, or between two near a border */
static void colours(int32_t x)
{
    int a = land_at(x), b = (a + 1) % LANDS, d = (int)(x % LAND_LEN) - (LAND_LEN - MELT), k = d > 0 ? d * 256 / MELT : 0;
    static const uint8_t early[4][3] = {{34, 40, 92}, {44, 58, 124}, {196, 124, 148}, {44, 52, 104}};      /* the sky's, the hills' */
    rs_color far[FAR_COLOURS];
    for (int j = 0; j < 3; j++)
        for (int i = 0; i < 3; i++) sky[j][i] = (uint8_t)mix(gm_sky_rgb[a][j][i], gm_sky_rgb[b][j][i], k);
    for (int j = 0; j < 3 && dusk; j++)
        for (int i = 0; i < 3; i++) sky[j][i] = (uint8_t)mix(sky[j][i], early[j][i], dusk * 6);
    for (int j = 0; j < FAR_COLOURS; j++) {
        const uint8_t *p = gm_far_rgb[a][j], *q = gm_far_rgb[b][j];
        int c[3];
        for (int i = 0; i < 3; i++) c[i] = mix(mix(p[i], q[i], k), early[3][i], dusk * 5);
        far[j] = RS_RGB8(c[0], c[1], c[2]);
    }
    rs_pal_load(RS_PAL_BG(PAL_FAR) + 1, far + 1, FAR_COLOURS - 1);
    /* at night what flies gets a pale outline: a dark cloud and a dark crow, seen in time */
    int night = b == LAND_TOWN ? k : a == LAND_TOWN ? 256 - k : 0;
    rs_pal_set(RS_PAL_OBJ(0) + AIR_OUT, hu_lerp_color(gm_obj_pals[AIR_OUT], RS_RGB8(178, 168, 230), night));
}

/* The maps: 64 tiles wide, 128 on a screen wider than 496 columns (the hills' second half mirrored); a tall screen's are 64
 * rows high (a line is stage y & 511). */
static int map_w(void) { return rs_screen_width() > 496 ? 128 : 64; }

static void maps_setup(void)
{
    int mw = map_w(), mh = tall() ? 64 : 32;
    rs_bg_setup(RS_BG1, mw, 64, VR_BG1);                /* (64 rows: the panels slide in from under the screen) */
    rs_bg_setup(RS_BG2, mw, mh, VR_BG2);
    rs_bg_setup(RS_BG3, mw, mh, VR_BG3);
    for (int y = 0; y < mh; y++)
        for (int x = 0; x < 64; x++) {
            uint16_t e = gm_far_map[y * 64 + x];
            rs_bg_put(RS_BG3, x, y, e);
            if (mw > 64) rs_bg_put(RS_BG3, 127 - x, y, (uint16_t)(e ^ RS_MAP_HFLIP));
        }
    for (int l = 0; l < 3; l++) rs_bg_enable(l, 1);
    drawn_to = -1;
}

static void need_land(int land)
{
    if (bank_land[land & 1] == land) return;
    bank_land[land & 1] = (int8_t)land;
    rs_tiles_load(VR_BG2 + (land & 1) * BG2_BANK, gm_bg2_tiles + gm_bg2_first[land] * 32, gm_bg2_first[land + 1] - gm_bg2_first[land]);
}

/* column c of the world (in tiles): the ground, then what stands on it */
static void draw_column(const world *w, int c)
{
    int mh = rs_bg_map_h(RS_BG2), mx = c & (map_w() - 1), land = land_at((int32_t)c * 8), in = c % (LAND_LEN / 8);
    int wall = c >= LAND_LEN / 8 && in < 2, last = tall() ? 48 : 32;
    need_land(land);
    for (int y = 0; y < mh; y++) rs_bg_put(RS_BG2, mx, y, 0);
    for (int y = GROUND_ROW; y < last; y++) {
        int r = y - GROUND_ROW;
        if (r >= GROUND_ROWS) r = GROUND_ROWS - 8 + (r - GROUND_ROWS) % 8;
        rs_bg_put(RS_BG2, mx, y & (mh - 1), wall ? gm_wall_map[r * 2 + in] : gm_ground_map[land * 16 * GROUND_ROWS + r * 16 + (c & 15)]);
    }
    for (int i = 0; i < w->np; i++) {
        const prop *p = &w->props[i];
        const prop_def *d = &prop_defs[p->type];
        int x = c - (int)(p->x / 8);
        if (x < 0 || x >= d->w) continue;
        need_land(p->type / 4);
        for (int y = 0; y < d->h; y++) {
            uint16_t e = gm_prop_map[gm_prop_at[p->type] + y * d->w + x];
            if (y < d->h - 1 || (e & 1023) != (gm_prop_map[gm_prop_at[p->type]] & 1023))       /* (the tufts stay round its foot) */
                rs_bg_put(RS_BG2, mx, GROUND_ROW + 1 - d->h + y, e);
        }
    }
    for (int i = 0; i < w->nn; i++) {                   /* a nest's stand: its cap, two rows that repeat, its foot */
        const nest *n = &w->nests[i];
        int x = c - (int)(n->x / 8) + 2, top = n->y / 8 + 1;
        if (x < 0 || x > 3 || n->land == LAND_HARBOUR) continue;
        need_land(n->land);
        for (int y = top; y <= GROUND_ROW; y++) {
            int r = y == top ? 0 : y == GROUND_ROW ? 3 : 1 + (y & 1);
            rs_bg_put(RS_BG2, mx, y, gm_prop_map[gm_prop_at[PROP_STANDS + n->land] + r * 4 + x]);
        }
    }
}

static void draw_course(const world *w)
{
    int left = (int)(w->cam / Q8 / 8), right = left + rs_screen_width() / 8 + 2;
    if (drawn_to < 0 || w->cam < drawn_cam || w->seed != drawn_seed || drawn_to < left) drawn_to = left > 0 ? left - 1 : 0;
    while (drawn_to < right) draw_column(w, drawn_to++);
    drawn_cam = w->cam;
    drawn_seed = w->seed;
}

/* the slot sprite id of player p is shown from, -1: it is in VRAM for good */
static int slot_of(int id, int p)
{
    if (id < SPR_HERO_ICON) return SLOT_HERO + p;
    if (id >= SPR_BUNNY && id < SPR_BABY) return SLOT_BUNDLE + p;
    if (id == SPR_SUN || id == SPR_MOON) return SLOT_SKY;
    if (id >= SPR_BLOW && id < SPR_STORM) return SLOT_BLOW;
    if (id >= SPR_STORM && id < SPR_CROW) return SLOT_STORM;
    return id >= SPR_CROW && id < SPR_SUN ? SLOT_CROW : -1;
}

/* its first tile, once its picture is there */
static int sprite_tile(int id, int p)
{
    static const uint8_t home[SLOTS] = {SPR_HERO_FLAP, SPR_HERO_FLAP + 1, SPR_HERO_FLAP + 2, SPR_HERO_FLAP + 3, SPR_BUNNY, SPR_BUNNY + 1,
                                        SPR_BUNNY + 2, SPR_CHICK, SPR_SUN, SPR_STORM, SPR_BLOW, SPR_CROW};
    const gm_sprite_def *d = &gm_spr[id];
    int s = slot_of(id, p), at;
    if (s < 0) return d->tile;
    at = gm_spr[home[s]].tile;
    if (slot_id[s] != id) {
        slot_id[s] = (int16_t)id;
        rs_tiles_load(VR_OBJ + at, gm_obj_tiles + d->tile * 32, d->w * d->h / 64);
    }
    return at;
}

void draw_init(void)
{
    if (tall()) {
        int extra = rs_screen_height() - RS_SCREEN_H;   /* a shorter phone: fewer lines, the stage keeps its place */
        rs_screen_origin_v(extra * ABOVE / (ZOOM_H - RS_SCREEN_H) & ~7);
    }
    hu_config hc = hu_defaults();       /* BG1 at VRAM 0, the kit at 0 on palette 0, the logo at 320 on palette 5 */
    hc.obj_tile = KIT_OBJ_TILE;         /* the kit sprites after the game's */
    hc.obj_vram = VR_OBJ;
    hc.obj_pal = 3;
    hu_init(&hc);
    rs_tiles_load(VR_BG2 + BG2_WALL, gm_bg2_tiles + gm_bg2_first[4] * 32, gm_bg2_first[5] - gm_bg2_first[4]);
    bank_land[0] = bank_land[1] = -1;
    rs_tiles_load(VR_BG3, gm_bg3_tiles, gm_bg3_tile_count);
    rs_pal_load(RS_PAL_BG(PAL_LAND), gm_land_pals, 64);
    rs_pal_load(RS_PAL_BG(PAL_WALL), gm_land_pals + 64, 16);
    maps_setup();
    rs_obj_base(VR_OBJ);
    for (int i = 0; i < SPR_COUNT; i++)
        if (slot_of(i, 0) < 0) rs_tiles_load(VR_OBJ + gm_spr[i].tile, gm_obj_tiles + gm_spr[i].tile * 32, gm_spr[i].w * gm_spr[i].h / 64);
    for (int i = 0; i < SLOTS; i++) slot_id[i] = -1;
    rs_pal_load(RS_PAL_OBJ(0), gm_obj_pals, 48);        /* (the kit loaded OBJ 3) */
    rs_pal_load(RS_PAL_OBJ(4), gm_obj_pals + 64, 64);
    rs_raster(raster, NULL);
}

/* ---- sprites -------------------------------------------------------------------------------------------------------- */
static void spr_of(int p, int id, int x, int y, int prio, int pal, int flags)
{
    const gm_sprite_def *d = &gm_spr[id];
    if (x <= rs_screen_left() - (int)d->w || x >= rs_screen_right() || y <= rs_screen_top() - (int)d->h ||
        y >= rs_screen_bottom()) return;
    rs_spr(x, y, sprite_tile(id, p), d->w, d->h, pal >= 0 ? pal : d->pal, prio, flags);
}
static void spr(int id, int x, int y, int prio, int pal, int flags) { spr_of(0, id, x, y, prio, pal, flags); }

static int player_pal(int p) { return p ? hu_player_pal(p) : -1; }

/* +N, gold, rising */
static void points(int n, int cx, int y)
{
    int w = n > 9 ? 3 : 2, x = cx - w * 7 / 2;
    spr(SPR_NUM, x, y, 3, -1, 0);
    if (n > 9) spr(SPR_NUM + 1 + n / 10 % 10, x += 7, y, 3, -1, 0);
    spr(SPR_NUM + 1 + n % 10, x + 7, y, 3, -1, 0);
}

static int baby_sprite(int kind) { return kind == KIND_CHICK ? SPR_CHICK : kind == KIND_ELEPHANT ? SPR_ELEPHANT : SPR_BUNNY; }

/* what is under the bundle at world x: the height where it would land */
static int floor_at(const world *w, int p, int x)
{
    int y = GROUND_Y;
    for (int i = 0; i < w->np; i++)
        for (int k = 0; k < 3; k++) {
            const prop_box *b = &prop_defs[w->props[i].type].box[k];
            if (b->h && x >= w->props[i].x + b->x0 && x < w->props[i].x + b->x1 && GROUND_Y - b->h < y) y = GROUND_Y - b->h;
        }
    for (int i = 0; i < w->nn; i++) {
        const nest *n = &w->nests[i];
        if (!n->got[p] && x >= n->x - NEST_W && x <= n->x + NEST_W && nest_y(w, n) < y) y = nest_y(w, n);
    }
    return y;
}

/* the rope, the bundle (or the baby under its umbrella) */
static void draw_bundle(const hero *h, int p, int cam, int sx, int sy)
{
    int x0 = (int)(h->x / Q8) - cam + sx, y0 = (int)(h->y / Q8) + sy, x1 = (int)(h->bx / Q8) - cam + sx, y1 = (int)(h->by / Q8) + sy;
    int swing = h->ang < 0 ? -h->ang : h->ang, id = baby_sprite(h->kind);
    if (h->state == HS_OUT && !h->rope) return;         /* (it had just delivered) */
    if (h->state == HS_OUT) {
        int drift = h->t > 16 ? hu_bob(h->t, 72, 3) : 0;
        spr_of(p, id + (h->t < 40 ? 2 : 0), x1 - 12 + drift, y1 - 14, 2, -1, 0);
        if (h->t >= 12) spr(SPR_BROLLY, x1 - 12 + drift, y1 - 35, 2, -1, 0);
        return;
    }
    if (!h->rope) return;
    spr_of(p, id + (h->cry ? 2 : swing > 30000 ? 1 : 0), x1 - 12, y1 - 14, 2, -1, 0);
    for (int k = 0, n = h->rope / 5 - 1; k < n; k++)    /* from the beak to the knot */
        spr(SPR_ROPE, x0 + (x1 - x0) * k * 5 / ROPE - 4, y0 + (y1 - y0) * k * 5 / ROPE - 4, 2, -1, 0);
}

static void draw_stork(const hero *h, int p, int t, int cam, int sx, int sy)
{
    int x = (int)(h->x / Q8) - cam + sx, y = (int)(h->y / Q8) + sy, id;
    if (h->state == HS_OUT) {
        int down = h->y >= (GROUND_Y - 10) * Q8;
        if (down && h->t > 14) spr_of(p, SPR_HERO_DOWN + (h->t / 12) % 2, x - 46, GROUND_Y - 36 + sy, 2, player_pal(p), 0);
        else spr_of(p, SPR_HERO_HURT, x - 46, y - 18, 2, player_pal(p), 0);
        for (int k = 0; k < 3 && h->t < 60; k++)
            spr(SPR_FEATHER + (h->t / 8 + k) % 2, x - 40 + k * 13 + hu_bob(h->t + k * 20, 40, 5), y - 30 + h->t / 2 - k * 5, 2, -1, 0);
        return;
    }
    if (h->held) id = SPR_HERO_FLAP + (h->beat / 4 + 1) % 4;
    else id = SPR_HERO_GLIDE + ((t / 90) % 2 && t % 90 < 8);
    spr_of(p, id, x - 46, y - 18, 2, player_pal(p), 0);     /* (a nest missed: only the baby minds; hurt is a crash) */
}

/* what it crashed into: a red star at the spot, until the panel */
static void draw_ouch(const world *w, const hero *h, int cam, int sx, int sy)
{
    if (h->state != HS_OUT || (h->t > 60 && w->players > 1)) return;
    spr(SPR_OUCH + (h->t / 6) % 2, (int)h->hit_x - cam + sx - 8, h->hit_y + sy - 8, 3, -1, 0);
}

static void draw_nest(const world *w, const nest *n, int cam, int sx, int sy)
{
    const hero *h = &w->h[0];
    int x = (int)n->x - cam + sx, y = nest_y(w, n) + sy, waiting = 0, lit = 0, k = 0, dir;
    if (x < rs_screen_left() - 40 || x > rs_screen_right() + 40) return;
    for (int p = 0; p < w->players; p++) waiting |= !n->got[p] && w->h[p].state == HS_FLY;
    if (!n->got[0] && h->state == HS_FLY && h->rope == ROPE) {
        int d = (int)(h->bx / Q8 - n->x);
        lit = d >= -NEST_CENTRE - 3 && d <= NEST_CENTRE + 1;
        if (h == &w->h[0] && next_nest(w, 0) == n && !w->over_t && d < -56)
            spr(SPR_ARROW, x - 8, y - 32 + hu_bob(w->t, 32, 3), 2, -1, 0);
    }
    if (w->players == 1 && n->got[0] < 0 && n->got_t[0] < 60 && n->got_t[0] / 5 % 2 == 0)    /* missed: it was here */
        spr(SPR_ARROW, x - 8, y - 32, 2, -1, 0);
    spr(SPR_NEST + lit, x - 24, y - 3, 2, -1, 0);
    for (int p = 0; p < w->players; p++) {              /* who is home: up it comes, then it looks round */
        int t = n->got_t[p], up = t < 10 ? t : 10;
        if (n->got[p] <= 0) continue;
        if (t > 12 && t < 48) up += hu_bob(t, 12, 2);
        spr(SPR_BABY + n->got[p] / 256 * 2 + (t / 20) % 2, x - 12 + (w->players > 1 ? k * 11 - 14 : 0), y - 8 - up, 2, -1, 0);
        k++;
    }
    wind_at(w, n->x, &dir);
    if (waiting) spr(SPR_FLAG + (w->t / 10) % 2, dir == WIND_AHEAD ? x + 17 : x - 32, y - 13, 2, -1, dir == WIND_AHEAD ? 0 : RS_SPR_HFLIP);
    if (n->land == LAND_HARBOUR) {
        int foot = 196 + (y - sy - n->y) / 2 + sy, m = y + 12;
        spr(SPR_HULL, x - 24, foot - 6, 2, -1, 0);
        for (; m < foot; m += 32) {
            int left = (foot + 7 - m) & ~7;
            rs_spr(x - 4, m, gm_spr[SPR_MAST].tile, 8, left > 32 ? 32 : left, gm_spr[SPR_MAST].pal, 2, 0);
        }
    }
}

/* the points and the joy over the nests just served */
static void draw_joy(const world *w, int cam)
{
    for (int i = 0; i < w->nn; i++)
        for (int p = 0; p < w->players; p++) {
            const nest *n = &w->nests[i];
            int t = n->got_t[p], pts = n->got[p] % 256, x = (int)n->x - cam + (w->players > 1 ? p * 18 - 27 : 0), y = nest_y(w, n) - 36 - t / 4;
            if (n->got[p] <= 0 || t >= 50) continue;
            if (x < rs_screen_visible_x0() + 14) x = rs_screen_visible_x0() + 14;
            if (y < 30) y = 30;
            points(pts, x, y);
            for (int k = 0; k < 4 && pts >= 3 && t < 32; k++)
                hu_sparkle(x - 4 + (k & 1 ? 18 + t / 3 : -18 - t / 3) - hu_ui_x(), y + (k & 2 ? 14 + t / 4 : -2 - t / 4), (t / 5 + k) & 1, 3);
        }
}

/* the plumb line: where the bundle would come down, near the nest */
static void draw_plumb(const world *w, const hero *h, int p, int cam)
{
    const nest *n = next_nest(w, p);
    if (h->state != HS_FLY || h->rope < ROPE || w->over_t || !n) return;
    int bx = (int)(h->bx / Q8), d = (int)n->x - bx, y = (int)(h->by / Q8) + 14, fl = floor_at(w, p, bx), gap = w->players > 1 ? 18 : 9;
    if (d > 150 || d < -NEST_W) return;
    for (int k = 0; y + k * gap < fl - 3; k++) spr(SPR_DOT, bx - cam - 4, y + k * gap - 4 + w->t / 3 % 3, 2, -1, 0);
    if (fl > y) spr(SPR_SHADOW, bx - cam - 12, fl - 4, 2, -1, 0);
}

static void draw_sky(const world *w, int cam, int title)
{
    int vw = rs_screen_visible_x1() - rs_screen_visible_x0(), x0 = rs_screen_visible_x0(), land = land_at(w->cam / Q8 + STORK_X);
    int in = (int)((w->cam / Q8 + STORK_X) % LAND_LEN), sx = x0 + vw - 56;
    /* the wind: the cloud that blows it, streaks and leaves across its stretch */
    for (int i = 0; i < w->nw; i++) {
        const wind *d = &w->winds[i];
        int ahead = d->kind == WIND_AHEAD, x = (int)(ahead ? d->x0 + 30 : d->x1 - 70) - cam;
        if (d->kind != WIND_UP)
            spr(SPR_BLOW + (w->t / 12) % 2, x, 40 + hu_bob(w->t, 80, 3), 1, -1, ahead ? 0 : RS_SPR_HFLIP);
    }
    for (int k = 0; k < (w->players > 2 ? 12 : 18); k++) {
        int span = rs_screen_width() + 40, dir, t = w->t * (3 + k % 3) / 2, up = 0;
        int a = (k * 97 + t) % span - 20, b = span - 40 - a, y = 34 + (k * 47) % 160, f;
        f = wind_at(w, cam + a, &dir);
        if (f && dir == WIND_AHEAD) {
            if (k * 2 < f + 4) spr(SPR_STREAK + (k % 5 == 0), a, y + (k % 5 ? 0 : hu_bob(t, 30, 3)), 1, -1, 0);
            continue;
        }
        f = wind_at(w, cam + b, &dir);
        if (f && dir == WIND_BACK) {
            if (k * 2 < f + 4) spr(SPR_STREAK + (k % 5 == 0), b, y + (k % 5 ? 0 : hu_bob(t, 30, 3)), 1, -1, RS_SPR_HFLIP);
            continue;
        }
        up = (k * 61 + 20) % 420 - cam % 420;           /* warm air: standing in the world, rising */
        if (up < -20) up += 420;
        f = wind_at(w, cam + up, &dir);
        if (f && dir == WIND_UP) spr(SPR_RISE, up, 200 - (k * 53 + w->t * 3 / 2) % 170, 1, -1, (w->t / 12 + k) & 1 ? RS_SPR_HFLIP : 0);
    }
    if (title) spr(SPR_MOON, sx, tall() ? rs_screen_top() + 40 : 84, 0, -1, 0);    /* (clear of the logo) */
    else if (land == LAND_TOWN) spr(SPR_MOON, sx, 40 + (tall() ? -70 : 0) - (in < 200 ? (200 - in) / 2 : 0), 0, -1, 0);
    else if (land == LAND_HARBOUR) spr(SPR_SUN, sx - 20, 60 + in * 44 / LAND_LEN, 0, -1, 0);
    else spr(SPR_SUN, sx, tall() ? -60 : 36, 0, -1, 0);
    if (land == LAND_TOWN || title)
        for (int k = 0; k < (w->players > 2 ? 9 : 18); k++) {
            int y = rs_screen_top() + (k * 61 + 12) % (120 - rs_screen_top()), x = (k * 89 + 30) % rs_screen_width();
            spr(SPR_TWINKLE + ((w->t / 16 + k) % 7 == 0), x, y, 0, -1, 0);
        }
}

/* the next nest is still off the screen (a phone, a 4:3 screen): how high it is, at the screen's edge */
static void draw_ahead(const world *w, int cam)
{
    const nest *n = next_nest(w, 0);
    int edge = rs_screen_visible_x1();
    if (!n || w->h[0].state != HS_FLY || w->over_t || n->x - cam < edge + 32 || n->x - cam > edge + 200) return;
    spr(SPR_AHEAD, edge - 20 + hu_bob(w->t, 32, 2), nest_y(w, n) - 10, 2, -1, 0);
}

static void draw_airs(const world *w, int cam, int sx, int sy)
{
    for (int i = 0; i < w->na; i++) {
        const air *a = &w->airs[i];
        int x = (int)(a->x / Q8) - cam + sx, y = a->y + sy;
        if (a->kind == AIR_CLOUD) spr(SPR_STORM + (w->t / 24 % 3 == 0), x - 24, y - 12 + hu_bob(w->t, 90, 1), 2, -1, 0);
        else spr(SPR_CROW + (w->t / 6) % 3, x - 12, y - 8, 2, -1, 0);
    }
}

/* The score, where every game has it; under it the stars of the perfect deliveries in a row, from the first one on (all three
 * flash for a bravo). Two to four: the kit's chips with each one's stork; a phone held upright: a row clear of the corners */
static void draw_hud(const world *w)
{
    int n = w->players, top = rs_screen_top(), cx = tall() ? (rs_screen_visible_x0() + rs_screen_visible_x1()) / 2 : rs_screen_width() / 2;
    if (n == 1) {
        const hero *h = &w->h[0];
        int bravo = h->pop > BRAVO && h->pop_t < 60, stars = bravo ? STARS : h->stars, y = top + (tall() ? 34 : 30);
        hu_number_at(h->score, cx - hu_ui_x(), top + (tall() ? 14 : 10), 0, 3);
        if (h->pop_t < 24 && (h->pop_t / 4) & 1) y--;
        for (int k = 0; k < STARS && stars && !(bravo && (h->pop_t / 5) & 1); k++) spr(SPR_STAR + (k >= stars), cx - 15 + k * 11, y, 3, -1, 0);
        return;
    }
    for (int p = 0; p < n; p++) {
        int score = w->h[p].score, wd = score > 99 ? 36 : score > 9 ? 24 : 12;
        if (tall()) {
            int x = cx - n * 30 + 4 + p * 60;
            spr(SPR_HERO_ICON, x, top + 34, 3, player_pal(p), 0);
            hu_number_at(score, x + 18 - hu_ui_x(), top + 34, -1, 3);
            continue;
        }
        hu_chip c = hu_score_chip(n, p, 0);
        hu_number_at(score, c.x, c.y, c.align, 3);
        spr(SPR_HERO_ICON, c.x + hu_ui_x() + (c.align < 0 ? wd + 2 : c.align > 0 ? -wd - 18 : -wd / 2 - 19), c.y, 3, player_pal(p), 0);
    }
}

/* the first deliveries, shown without a word: the way down to the nest in gold, a hand (or the button) that holds and lets go,
 * and an arrow beside it while the stork is too low or too high */
static void draw_hint(const world *w, int touch, int cam)
{
    const hero *h = &w->h[0];
    const nest *n = next_nest(w, 0);
    int far = n && n->x > STORK_X + 160 + LEG_0 + LEG_LEN;      /* (past the second nest: only who has not delivered yet) */
    if (!n || h->state != HS_FLY || w->over_t || h->done > 1 || (far && h->done && h->climb >= CLIMB_HELD)) return;
    int want = bot_height(w, 0), off = (int)(h->y / Q8) - want, hold = h->y / Q8 + h->vy * 7 / Q8 > want, x = (int)(h->x / Q8) - cam, y = (int)(h->y / Q8);
    if (h->rope == ROPE && !far)
        for (int d = (int)(n->x - h->bx / Q8) / 16 * 16, k = 0; d > 0 && k < 16; d -= 16, k++) {
            int yy = nest_y(w, n) - BUNDLE_R - d * 12 / 20;
            if (yy < 56 + ROPE) yy = 56 + ROPE;
            if (n->x - d > h->bx / Q8 + 18) spr(SPR_DOT + 1, (int)n->x - d - cam - 4, yy - 4 - ((w->t / 6 + k) % 8 == 0), 2, -1, 0);
        }
    if (off > 14 || off < -14) hold = off > 0;          /* (a clear order far from the way, no trembling) */
    y = y < 70 && !tall() ? y + 22 : y - 44;            /* (a phone held upright has room above) */
    if (off > 14 || off < -14) spr(SPR_ARROW, x - 20, y + hu_bob(w->t, 24, 2), 3, -1, off > 0 ? RS_SPR_VFLIP : 0);
    if (touch) {                                        /* (up: the finger off the glass; down: it stays there, ring after ring) */
        spr(SPR_HAND + hold, x - 38, hold ? y : y - 5, 3, -1, 0);
        if (hold) spr(SPR_PRESS + (w->t / 8) % 2, x - 39, y - 5, 3, -1, 0);
    }
    else if (hold) hu_glyph(HU_BTN_A, x - 38 - hu_ui_x(), y, 1, 3);     /* (down: no button, "A" beside the arrow would say that it goes down) */
}

static void slot_icon(int p, int cx, int cy, int t, void *user)
{
    (void)user;
    spr(SPR_HERO_ICON, cx - 8 + hu_ui_x(), cy - 8 + hu_bob(t + p * 16, 64, 1), 3, player_pal(p), 0);
}

/* the title's stork, on the wing, a bundle swinging under its beak. x, y: the beak */
static void draw_mascot(int x, int y, int t)
{
    int yy = y + hu_bob(t, 64, 3), s = hu_bob(t + 20, 96, 9), kind = t / 192 % KINDS;
    spr(SPR_HERO_FLAP + (t / 7) % 4, x - 46, yy - 18, 3, -1, 0);
    spr(baby_sprite(kind), x + s - 12, yy + 15, 3, -1, 0);
    for (int k = 0; k < 5; k++) spr(SPR_ROPE, x + s * k / 6 - 4, yy + k * 4 - 4, 3, -1, 0);
}

/* ---- the UI ---------------------------------------------------------------------------------------------------------- */
static void draw_title(int t, int best)
{
    static const char title[] = "STORK SOFTLY";
    if (!ht_narrow()) {
        if (shown_state != ST_TITLE) hu_logo(title, title_ramps, 2, 2, 0);
        hu_title_draw(t, best);
        hu_title_sprites(t, slot_icon, NULL);
        draw_mascot(RS_SCREEN_W / 2 + 14 + hu_ui_x(), 100, t);
        return;
    }
    ht_title tc = {HTR(PLAY), MAX_PLAYERS, HT_ROW_SLOTS, 0, NULL, 1};
    ht_title_out o;
    if (shown_state != ST_TITLE) ht_logo(title, title_ramps, 2, HT_ROW_LOGO, 0);
    ht_title_draw(&tc, t, best, &o);
    ht_title_sprites(&tc, &o, t, slot_icon, NULL);
    draw_mascot(ht_mid_x() - 24, ht_pin_dy(HT_PIN_TITLE) - 44, t);      /* over the logo: no room under it for the bundle */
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
        spr(SPR_HERO_ICON, cx - 8 + hu_ui_x(), cy - 8 + slide, 3, player_pal(rs.order[i]), 0);
    }
}

void draw_frame(const world *w, int state, int st_t, int best, int new_best, int paused, int touch)
{
    int play = state == ST_PLAY || state == ST_DEAD, sx = hu_shake_x(), sy = hu_shake_y(), cam = (int)(w->cam / Q8);
    int slide = state == ST_OVER ? hu_slide_in(st_t, 20, 200) : 0, pin = state == ST_TITLE ? HT_PIN_TITLE : HT_PIN_PANEL;
    if (tall()) {                                       /* the title and the panels: centred; the play: a little to the left */
        int vw = rs_screen_visible_x1() - rs_screen_visible_x0(), mid = rs_screen_width() / 2;
        if (play && view_t < 32) view_t++;
        if (!play && view_t > 0) view_t -= 2;
        if (view_t < 0 || state == ST_TITLE) view_t = 0;
        rs_screen_focus_x(mid - (vw < rs_screen_width() ? hu_ease_inout(view_t, 32, mid - VIEW_X - vw / 2) : 0));
    }
    dusk = state == ST_TITLE ? 32 : dusk > 0 ? dusk - 1 : 0;
    if (!tall()) sy -= dusk * 12 / 32;                  /* (the title's last lines: on the bare earth) */
    ht_pin(play ? HT_PIN_OFF : pin);                    /* a phone: the title and the panels where every game has them */
    draw_course(w);
    colours(w->cam / Q8 + STORK_X);
    rs_bg_scroll(RS_BG1, -hu_ui_x(), -slide);
    rs_bg_enable(RS_BG1, 1);                            /* (raster) */
    rs_bg_scroll(RS_BG2, (cam - sx) & (map_w() * 8 - 1), -sy);
    rs_bg_scroll(RS_BG3, (cam / 4 - sx) & (map_w() * 8 - 1), -sy);

    if ((play ? ST_PLAY : state) != shown_state || best != shown_best) {
        hu_clear();
        shown_state = -1;
        if (play && w->players >= 3 && !tall()) hu_score_tags(w->players, 0);  /* P1..P4 by the corner chips */
    }
    rs_oam_clear();
    if (state == ST_TITLE) draw_title(st_t, best);
    if (state == ST_OVER) draw_over(w, st_t, best, new_best, slide);
    shown_state = play ? ST_PLAY : state;
    shown_best = best;
    ht_pause(paused, 13);

    /* front to back */
    if (play) {
        draw_hud(w);
        draw_hint(w, touch, cam);
        draw_joy(w, cam);
    }
    if (state != ST_TITLE) {
        for (int p = 0; p < w->players; p++) {
            draw_ouch(w, &w->h[p], cam, sx, sy);
            draw_bundle(&w->h[p], p, cam, sx, sy);
            draw_stork(&w->h[p], p, w->t + p * 17, cam, sx, sy);
        }
        for (int p = 0; p < w->players; p++) draw_plumb(w, &w->h[p], p, cam);
    }
    for (int i = 0; i < w->nn; i++) draw_nest(w, &w->nests[i], cam, sx, sy);
    if (play) draw_ahead(w, cam);
    draw_airs(w, cam, sx, sy);
    draw_sky(w, cam, state == ST_TITLE);
}

/* ---- save states (main.c) ---- */
/* a state saved on a screen of another size brings that size's maps: this screen's again, the UI redrawn */
void draw_state_loaded(void)
{
    int shape = ht_shape_reset();
    if (!shape && rs_bg_map_w(RS_BG2) == map_w() && rs_bg_map_h(RS_BG2) == (tall() ? 64 : 32)) return;
    maps_setup();
    shown_state = -1;
}

#define S(v) rs_state_var("draw." #v, &(v), sizeof(v))
void draw_state(void)
{
    S(shown_state); S(shown_best); S(drawn_to); S(drawn_cam); S(drawn_seed); S(sky); S(view_t); S(dusk); S(slot_id); S(bank_land);
    RS_STATE_RASTER(raster);
}
#undef S
