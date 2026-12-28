/*
 * Capybara Ferry: video. A river seen from above, a raft seen from behind (DESIGN.md "Screen and layers"):
 *   BG1 the UI (the house kit), BG2 the raft (a rotating layer: it leans by the pixel, and is under water below one line:
 *   the raster swaps its palette), BG3 the banks, BG4 the ripples, the backdrop the water's colour;
 *   sprites: the capybaras (OBJ 0, 1), the passengers (OBJ 2, 6), the props (7), the pier and the dolphin (4), the kit's (3).
 * Each mood of the river has its light: the water's colour and a tint over the banks, eased from one to the next.
 * Widescreen: the 320-px stage is centred, more meadow on both sides. A phone held upright: a zoomed screen of 500 lines,
 * more river ahead, the score at the screen's top.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/capybaraferry/LICENSE.
 */
#include "game.h"
#include "assets.h"
#include "house_ui.h"
#define HT_PIN_SLIDES 1          /* the panel slides in once and whole on an upright phone */
#include "house_tall.h"
#include <stdlib.h>

/* the title logo: one 3-shade ramp per word (light, mid, dark) */
static const rs_color title_ramps[2][3] = {
    {RS_RGB8(255, 222, 160), RS_RGB8(236, 160, 84), RS_RGB8(176, 98, 54)},
    {RS_RGB8(255, 255, 255), RS_RGB8(206, 240, 250), RS_RGB8(124, 190, 222)}};

/* a mood's light: the water ahead, the water here (RGB), the banks' tint (256: as drawn) */
#define TONES 9
static const int16_t LIGHT[MOODS][TONES] = {
    {58, 150, 178, 84, 186, 198, 256, 256, 256},        /* calm: a clear morning */
    {30, 104, 156, 48, 146, 178, 226, 246, 262},        /* the swell: deep, a little cold */
    {66, 134, 150, 150, 184, 146, 280, 244, 176},       /* the wind: a golden afternoon */
    {62, 92, 122, 90, 122, 142, 182, 198, 222}};        /* the rain */

#define ABOVE       200         /* a phone held upright: the lines above the 240 of the stage (a multiple of 8) */
#define RAFT_HALF   76          /* the raft's picture round its middle: px to its ends, above and below (a little more) */
#define RAFT_UP     14
#define RAFT_DOWN   24
#define WATERLINE   15          /* the raft is under water from this many px below its deck's line */

static int shown_state = -1, shown_best = -1;
static int32_t tone[TONES];     /* the light now (Q4), eased to the mood's; tone[0] 0: not set yet */
static int raft_y;              /* the raft's middle, stage y (the raster's waterline) */
static int raft_lean;           /* how far its ends are up and down, px (the raster draws the layer only where it is) */
static int swell;               /* how far the ripples sway, px */
static int anim;                /* frames: the ripples' own time */
static int flow_y;              /* the ripples' scroll */
static int32_t leaves;          /* how far the wind has carried them (Q8) */

static int tall(void) { return rs_screen_height() > RS_SCREEN_H; }

/* an integer sine: phase 0..255 -> -256..256 */
static int wave(int ph)
{
    int a = ph & 127, s = a * (128 - a) / 16;
    return (ph & 128) ? -s : s;
}

static void light(int mood, int snap)
{
    for (int i = 0; i < TONES; i++) {
        int to = LIGHT[mood][i] * 16, d = to - (int)tone[i];
        tone[i] = snap ? to : tone[i] + (d > 24 || d < -24 ? d / 24 : d > 0 ? 1 : d < 0 ? -1 : 0);
    }
    for (int i = 0; i < 48; i++) {                      /* the banks (two palettes) and the ripples */
        int p = i < 32 ? PAL_BANKS * 16 + i : PAL_WATER * 16 + i - 32;
        rs_color c = i < 32 ? gm_banks_pal[i] : gm_water_pal[i - 32];
        int v[3] = {c & 31, (c >> 5) & 31, (c >> 10) & 31};
        if (!(i & 15)) continue;
        for (int k = 0; k < 3; k++) {
            v[k] = v[k] * (int)(tone[6 + k] / 16) / 256;
            if (v[k] > 31) v[k] = 31;
        }
        rs_pal_set(p, RS_RGB(v[0], v[1], v[2]));
    }
}

static void raster(int line, void *user)
{
    int top = rs_screen_top(), h = rs_screen_height(), k = (line - top) * 256 / h, c[3];
    (void)user;
    if (ht_narrow() && shown_state == ST_OVER) rs_bg_enable(RS_BG1, ht_pin_line(HT_PIN_PANEL, line));   /* (the panel slides in: once, not twice) */
    for (int i = 0; i < 3; i++)
        c[i] = (int)((tone[i] * (256 - k) + tone[3 + i] * k) >> 12) + ((line & 4) ? (i == 1 ? 2 : 4) : 0);
    rs_pal_set(0, RS_RGB8(c[0], c[1], c[2]));
    rs_bg_scroll(RS_BG4, wave((line * 3 + anim * 2) & 255) * swell / 256 - hu_shake_x(), flow_y);
    int wl = raft_y + WATERLINE;
    rs_bg_enable(RS_BG2, line >= raft_y - RAFT_UP - raft_lean && line <= raft_y + RAFT_DOWN + raft_lean);
    if (line == top || line == wl)
        for (int i = 1; i < 16; i++) {                  /* the raft: dry, then seen through the water */
            rs_color r = gm_raft_pal[i];
            if (line == wl) r = hu_lerp_color(r, RS_RGB8((int)(tone[3] >> 4), (int)(tone[4] >> 4), (int)(tone[5] >> 4)), 150);
            rs_pal_set(PAL_RAFT * 16 + i, r);
        }
}

static void maps_setup(void)
{
    rs_bg_setup(RS_BG1, rs_screen_width() > 512 ? 128 : 64, 64, VR_BG1);    /* (64 rows: the panels slide in) */
    rs_bg_setup(RS_BG2, 32, 32, VR_BG2);
    rs_bg_setup(RS_BG3, 64, 32, VR_BG3);                /* a 256-line loop, 512 columns: only meadow past the stage */
    rs_bg_setup(RS_BG4, 32, 32, VR_BG4);
    for (int y = 0; y < 32; y++) {
        for (int x = 0; x < 64; x++) rs_bg_put(RS_BG3, x, y, gm_banks_map[y * 64 + x]);
        for (int x = 0; x < 32; x++) {
            rs_bg_put(RS_BG2, x, y, gm_raft_map[y < 8 ? y * 32 + x : 0]);
            rs_bg_put(RS_BG4, x, y, gm_water_map[(y & 7) * 16 + (x & 15)]);
        }
    }
    for (int l = 0; l < RS_BG_COUNT; l++) rs_bg_enable(l, 1);
}

void draw_init(void)
{
    rs_screen_origin(rs_screen_margin());               /* widescreen: the 320-px stage centred */
    if (tall()) {
        int extra = rs_screen_height() - RS_SCREEN_H;   /* a shorter phone: fewer lines, the raft keeps its place */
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
    maps_setup();
    rs_obj_base(VR_OBJ);
    rs_tiles_load(VR_OBJ, gm_obj_tiles, gm_obj_tile_count);
    rs_pal_load(RS_PAL_OBJ(0), gm_obj_pals, 48);        /* (the kit loaded OBJ 3) */
    rs_pal_load(RS_PAL_OBJ(4), gm_obj_pals + 64, 64);
    raft_y = RAFT_Y;
    light(MOOD_CALM, 1);
    rs_raster(raster, NULL);
}

/* ---- sprites -------------------------------------------------------------------------------------------------------- */
/* a sprite, or its top `h` lines (0: all) */
static void spr_top(int id, int x, int y, int h, int prio, int pal, int flags)
{
    const gm_sprite_def *d = &gm_spr[id];
    if (x <= rs_screen_left() - (int)d->w || x >= rs_screen_right() || y <= rs_screen_top() - (int)d->h ||
        y >= rs_screen_bottom()) return;
    rs_spr(x, y, d->tile, d->w, h ? h : d->h, pal >= 0 ? pal : d->pal, prio, flags);
}
static void spr(int id, int x, int y, int prio, int pal, int flags) { spr_top(id, x, y, 0, prio, pal, flags); }

static int player_pal(int p) { return p ? hu_player_pal(p) : -1; }

/* +N, gold */
static void points(int n, int cx, int y)
{
    int w = n > 9 ? 3 : 2, x = cx - w * 7 / 2;
    spr(SPR_NUM, x, y, 3, -1, 0);
    if (n > 9) spr(SPR_NUM + 1 + n / 10 % 10, x += 7, y, 3, -1, 0);
    spr(SPR_NUM + 1 + n % 10, x + 7, y, 3, -1, 0);
}

/* the raft's place: its middle and its lean (sine, cosine: Q12) */
typedef struct raft { int cx, cy, s, c; } raft;
static raft raft_at(int cx, int cy, int s)
{
    raft r = {cx, cy, s, 4096 - s * s / 8192};
    return r;
}
static int deck_x(const raft *r, int x) { return r->cx + x * r->c / 4096; }
static int deck_y(const raft *r, int x) { return r->cy + x * r->s / 4096; }

static void draw_raft(const raft *r)
{
    int s = r->s / 16, c = r->c / 16;
    rs_affine m = {c, s, -s, c, RAFT_CX, RAFT_CY, 0};
    rs_bg_affine(RS_BG2, &m);
    rs_bg_scroll(RS_BG2, RAFT_CX - r->cx, RAFT_CY - r->cy);
    raft_y = r->cy;
    raft_lean = abs(r->s) * RAFT_HALF / 4096 + 2;
    for (int k = 0; k < 4; k++) {                       /* the wash at its two ends, and behind it */
        int side = k & 1 ? 1 : -1, dy = deck_y(r, side * 62) - r->cy, y = r->cy + WATERLINE + (k > 1 ? 13 : 1);
        int x = r->cx + side * (k > 1 ? 44 : 66 + (dy > 0 ? 3 : 0));
        spr(SPR_WAKE + (anim / 10 + k) % 2, x - 8, y, k > 1 ? 1 : 2, -1, side > 0 ? RS_SPR_HFLIP : 0);
    }
    spr(SPR_WAKE + (anim / 12) % 2, r->cx - 8, r->cy + WATERLINE + 18, 1, -1, 0);
}

static int kind_spr(int kind) { static const uint8_t s[K_COUNT] = {SPR_DUCK, SPR_FROG, SPR_GOAT, SPR_PIG, SPR_SLOTH, SPR_HIPPO}; return s[kind]; }

/* a passenger with its feet at x, y; frame 0 sitting, 1 a step, 2 alarmed; cut: lines hidden (it is in the water) */
static void draw_kind(int kind, int frame, int x, int y, int left, int prio, int cut)
{
    int id = kind_spr(kind) + frame, w = gm_spr[id].w, h = gm_spr[id].h;
    spr_top(id, x - w / 2, y - h + 1 + cut, h - cut, prio, -1, left ? RS_SPR_HFLIP : 0);
}

static void swimmer(int kind, int frame, int x, int y, int left, int prio)
{
    int cut = gm_spr[kind_spr(kind)].h > 24 ? 16 : 8;
    spr(SPR_RING + (anim / 14) % 2, x - 16, y - 3, prio, -1, 0);
    draw_kind(kind, frame, x, y - cut + ((anim / 20) & 1) + cut, left, prio, cut);
}

/* ---- the capybara ------------------------------------------------------------------------------------------------------ */
static void draw_capy(const raft *r, int x, int dir, int sprite, int stack, int sway, int pal, int prio, int buoy)
{
    int px = deck_x(r, x), py = deck_y(r, x) - 3;
    int low = sprite == SPR_CAPY_REACH ? 5 : sprite == SPR_CAPY_DOZE ? 4 : 0;
    for (int k = stack - 1; k >= 0; k--)                /* the fruit on its head: a tower that leans with the raft */
        spr(SPR_YUZU, px + dir * (7 + low / 4) - 8 + sway * (k + 1) * (k + 2) / 64, py - 35 + low - k * 8, prio, -1, 0);
    if (buoy) spr(SPR_BUOY, px - dir * 5 - 8, py - 17 + low / 2, prio, -1, 0);         /* a lifebuoy round its middle */
    spr(sprite, px - 16, py - 22, prio, pal, dir < 0 ? RS_SPR_HFLIP : 0);
}

static void draw_capys(const world *w, const raft *r)
{
    for (int p = 0; p < w->players; p++) {
        const capybara *c = &w->c[p];
        int x = (int)(c->x / Q8_ONE), id = SPR_CAPY_IDLE + ((w->t + p * 60) % 150 > 142);
        if (c->walk) id = SPR_CAPY_WALK + (c->walk / 5) % 4;
        if (c->reach) id = SPR_CAPY_REACH;
        int dir = c->dir;
        if (w->over_t) {                                /* it looks at the one in the water: oh dear */
            for (int i = 0; i < PASS_MAX; i++) if (w->p[i].state == PS_SWIM) dir = w->p[i].side;
            id = w->over_t < 24 ? SPR_CAPY_REACH : SPR_CAPY_IDLE + (w->over_t % 60 > 52);
            if (w->over_t > 12) spr(SPR_SWEAT, deck_x(r, x) - dir * 4 - 4, deck_y(r, x) - 34 + (w->over_t / 6) % 4, 2, -1, 0);
        }
        if (c->spill_t < 44) {                          /* the tower falls, downhill */
            int d = r->s > 0 ? 1 : -1, t = c->spill_t;
            for (int k = 0; k < c->spilled; k++)
                spr(SPR_YUZU, deck_x(r, x) + c->dir * 7 - 8 + d * t * (k + 3) / 4, deck_y(r, x) - 38 - k * 8 - t * 2 + t * t / 9, 2, -1, 0);
        }
        draw_capy(r, x, dir, id, c->stack, r->s / 40, player_pal(p), 2, c->buoy);
    }
}

#define HUD_Y     10            /* the score's line, from the screen's top (house rule) */
#define FRUIT_FLY 24            /* frames a sold yuzu flies to the score */

/* ---- the passengers ------------------------------------------------------------------------------------------------------- */
static int lerp(int a, int b, int t, int n) { return a + (b - a) * t / n; }

static void draw_pass(const world *w, const raft *r, int i, int pass)
{
    static const int8_t depth[K_COUNT] = {4, 4, -6, 3, -6, -5};      /* the big ones behind the capybara */
    const passenger *p = &w->p[i];
    int x = (int)(p->x / Q8_ONE), side = p->side, h = gm_spr[kind_spr(p->kind)].h;
    if (!p->state || pass != depth[p->kind]) return;
    int dx = deck_x(r, x), dy = deck_y(r, x) + depth[p->kind];
    switch (p->state) {
    case PS_BOARD:
    case PS_LEAVE: {
        int in = p->state == PS_BOARD, t = p->t < 0 ? 0 : p->t > JUMP_T ? JUMP_T : p->t, sea = in && p->from == side * LANE_X * Q8_ONE;
        int sx = r->cx + (in ? (int)(p->from / Q8_ONE) : side * PIER_X), sy = RAFT_Y + p->fy + (sea ? 6 : 0);
        if (!in && p->t <= 0) { draw_kind(p->kind, 0, dx, dy, side < 0, 2, 0); break; }
        int ax = in ? sx : dx, ay = in ? sy : dy, bx = in ? dx : sx, by = in ? dy : sy;
        int up = 34 * 4 * t * (JUMP_T - t) / (JUMP_T * JUMP_T);
        draw_kind(p->kind, t > 0 && t < JUMP_T ? 1 : 0, lerp(ax, bx, t, JUMP_T), lerp(ay, by, t, JUMP_T) - up, (in ? side > 0 : side < 0), 2, 0);
        if (sea && p->t < 14) spr(SPR_SPLASH + p->t / 5, sx - 8, sy - 14, 2, -1, 0);
        break;
    }
    case PS_SIT: {
        int look = w->sight_t && w->sight_t < SIGHT_T && p->kind != K_SLOTH, left = x > 0, f = 0, low = 0;
        if (p->walk) { left = p->walk < 0; f = (w->t / 7 + i) & 1; }
        else if (look) left = w->sight_side < 0;
        if (p->kind == K_FROG && p->clock > FROG_EVERY - FROG_CROUCH && !look) {        /* about to hop: it wriggles */
            left = x > 0;
            low = 1 + ((w->t / 4) & 1);
        }
        if (p->kind == K_SLOTH) { left = side > 0; f = (w->t / 40 + i) & 1; }
        if (look && w->sight_t < SIGHT_WARN) spr(SPR_BANG, dx - 4, dy - h - 15 - (w->sight_t < 8 ? w->sight_t / 2 : 4), 2, -1, 0);
        else if (p->kind == K_SLOTH) {
            int q = (w->t + i * 30) % 90;
            if (q < 60) spr(SPR_NOTE, dx + 6 + q / 12, dy - h - 2 - q / 8, 2, -1, 0);
        } else if (r->s * x > 0 && abs(r->s) > world_slide_tilt(w) * 3 / 4)
            spr(SPR_SWEAT, dx + (left ? 6 : -12), dy - h - 4 - (w->t / 6 + i) % 4, 2, -1, 0);
        draw_kind(p->kind, f, dx, dy + low, left, 2, 0);
        break;
    }
    case PS_HOP: {
        int up = 22 * 4 * p->t * (FROG_HOP - p->t) / (FROG_HOP * FROG_HOP);
        draw_kind(p->kind, 1, dx, dy - up, p->home < p->from, 2, 0);
        break;
    }
    case PS_SLIDE:
        if (!w->over_t) spr(SPR_BANG + 1, dx - 4 + (w->t / 2) % 2, dy - h - 17, 2, -1, 0);
        draw_kind(p->kind, 2, dx + (w->t / 3) % 2, dy, r->s > 0, 2, 0);
        break;
    case PS_CLING: {                                    /* out of the water still, holding on to the end of the raft: quicker and quicker */
        int row = 0;                                    /* (several: one behind the other) */
        for (int j = 0; j < i; j++) row += w->p[j].state == PS_CLING && w->p[j].side == side;
        int beat = p->t > world_cling_t(w) / 2 ? 4 : 8, px = deck_x(r, side * 64) + side * row * 11, py = r->cy + WATERLINE + 1 + row * 2;
        if (!w->over_t) spr(SPR_BANG + (p->t / beat) % 2, px - 4, py - h - 14 - (p->t / beat & 1) * 2, 3, -1, 0);
        draw_kind(p->kind, 2, px + (p->t / 3) % 2, py - (p->climb ? p->climb : (p->t / beat) & 1), side > 0, 2, 0);
        spr(SPR_RING + (anim / 10) % 2, px - 16, py - 3, 2, -1, 0);
        break;
    }
    default:
        break;
    }
}

/* in the water: a big splash. The trip is over, and an arrow says who it was; or a capybara's lifebuoy flies there and
 * brings it back */
static void draw_swimmers(const world *w, const raft *r)
{
    for (int i = 0; i < PASS_MAX; i++) {
        const passenger *p = &w->p[i];
        int h = gm_spr[kind_spr(p->kind)].h, t = p->t, u = t < 60 ? t : 60, x = r->cx + p->side * (LANE_X + 4 + u / 4), y = RAFT_Y + 12 + u / 6;
        if (p->state != PS_SWIM) continue;
        if (w->over_t) x = r->cx + p->side * (72 + u / 4), y = RAFT_Y + WATERLINE + 3 + u / 2;
        if (t < 18)
            for (int k = -1; k < 2; k++) spr(SPR_SPLASH + (t / 6 + (k != 0)) % 3, x - 8 + k * 11, y - 14 + (k ? 5 : -t / 3), 3, -1, 0);
        if (w->over_t) {                                /* lost: the river takes it away from the raft, a red mark over it to the end */
            spr(SPR_BANG + 1, x - 4 + (t < 40 ? (t / 2) % 2 : 0), y - h - 12, 3, -1, 0);
            swimmer(p->kind, 2, x, y, p->side > 0, 2);
            continue;
        }
        const capybara *c = &w->c[p->owner];
        int k = t * 256 / BUOY_WAIT, cx = deck_x(r, (int)(c->x / Q8_ONE)), cy = deck_y(r, (int)(c->x / Q8_ONE)) - 16;
        if (k > 256) k = 256;
        spr(SPR_BUOY, cx + (x - cx) * k / 256 - 8, cy + (y - 12 - cy) * k / 256 - 30 * 4 * k * (256 - k) / 65536, 3, -1, 0);
        swimmer(p->kind, 2, x, y, p->side > 0, 2);
    }
}

/* ---- the river ---------------------------------------------------------------------------------------------------------------- */
static void draw_items(const world *w, int sx)
{
    for (int i = 0; i < ITEMS; i++) {
        const item *it = &w->it[i];
        int y = RAFT_Y + item_y(w, it), s = it->side, x = RAFT_X + s * LANE_X + sx;
        if (!it->kind || y < rs_screen_top() - 40 || y > rs_screen_bottom() + 40) continue;
        switch (it->kind) {
        case IT_PIER:
            for (int k = 0; k < it->nout; k++)          /* those who are home: glad */
                draw_kind(it->out[k], (w->t / 8 + k) & 1, RAFT_X + s * (PIER_X + 4 + k * 13) + sx, y + 2 - ((w->t / 8 + k) & 1) * 2, s < 0, 1, 0);
            for (int k = 0; k < it->n; k++)
                draw_kind(it->who[k], 0, RAFT_X + s * (PIER_X + k * PIER_DX) + sx, y - ((w->t + k * 9) % 48 < 6 && y < RAFT_Y ? 2 : 0), s > 0, 1, 0);
            spr(SPR_PIER, s < 0 ? RAFT_X - 138 + sx : RAFT_X + 82 + sx, y - 14, 1, -1, s < 0 ? 0 : RS_SPR_HFLIP);
            break;
        case IT_YUZU:
            if (it->done) break;
            spr(SPR_YUZU, x - 8, y - 9 + hu_bob(w->t + i * 9, 48, 1), 1, -1, 0);
            spr(SPR_RING + ((w->t + i * 7) / 16) % 2, x - 16, y - 2, 1, -1, 0);
            break;
        case IT_BUOY:
            if (it->done) break;
            spr(SPR_BUOY, x - 8, y - 9 + hu_bob(w->t, 48, 2), 1, -1, 0);
            if ((w->t / 12) % 3 == 0) hu_sparkle(x + 4, y - 12, (w->t / 6) & 1, 3);
            break;
        case IT_HIPPO:                                  /* it waits in the water, its fare over its hat */
            if (it->done) break;
            if (!w->over_t) points(HIPPO_FARE, x, y - 48 + hu_bob(w->t, 40, 2));
            swimmer(K_HIPPO, y > RAFT_Y - 60 ? 2 * ((w->t / 16) & 1) : 0, x, y + 8, s > 0, 1);
            break;
        }
    }
}

/* the dolphin: a fin that comes near, then three leaps on its side */
static void draw_dolphin(const world *w)
{
    int t = w->sight_t, s = w->sight_side, x = RAFT_X + s * (LANE_X + 4);
    if (!t) return;
    if (t < 30) { spr(SPR_FIN + (t / 8) % 2, x - 8, RAFT_Y - 60 + t, 1, -1, s < 0 ? RS_SPR_HFLIP : 0); return; }
    int q = (t - 30) % 84;
    if (t > SIGHT_T || q > 56) {
        if (t < SIGHT_T + 30) spr(SPR_FIN + (t / 8) % 2, x - 8, RAFT_Y - 28, 1, -1, 0);
        return;
    }
    int up = 40 * 4 * q * (56 - q) / (56 * 56), y = RAFT_Y - 26 - up;
    x -= s * 6;
    spr(SPR_DOLPHIN + (q < 20 ? 0 : q < 38 ? 1 : 2), x - 24 + q / 3, y, 2, -1, 0);
    if (q < 12) spr(SPR_SPLASH + q / 4, x - 24, RAFT_Y - 18, 2, -1, 0);
    if (q > 44) spr(SPR_SPLASH + (q - 45) / 4, x + 4, RAFT_Y - 18, 2, -1, 0);
}

static void draw_weather(const world *w)
{
    int L = rs_screen_left(), W = rs_screen_right() - L, T = rs_screen_top(), H = rs_screen_height();
    int k = w->mood_t < 60 ? w->mood_t : 60;
    if (w->mood == MOOD_RAIN)
        for (int i = 0; i < 40 * k / 60; i++) {
            int y = (i * 97 + anim * 7) % (H + 16), x = (i * 61 + y / 7 * 60 - anim * 3) % W;
            spr(SPR_RAIN, L + (x < 0 ? x + W : x), T - 8 + y, 2, -1, 0);
        }
    if (w->mood == MOOD_WIND)
        for (int i = 0; i < 14; i++) {
            int x = (i * 83 + (int)(leaves / 256) * (3 + i % 3) / 3) % W, y = (i * 71 + anim / 2) % H;
            if (w->mood_t < 20 + i * 4) continue;
            spr(SPR_LEAF + ((anim / 9 + i) & 1), L + (x < 0 ? x + W : x), T + y + hu_bob(anim + i * 13, 60, 5), 2, -1, w->gust < 0 ? RS_SPR_HFLIP : 0);
        }
}

/* ---- the HUD --------------------------------------------------------------------------------------------------------------------- */
/* a pop of yuzus sold (the fares rise beside the raft): how many they were, 0: another pop */
static int sold(const pop *q)
{
    int k = 0;
    if (abs(q->x - RAFT_X) > 90) return 0;
    while (k * (k + 1) / 2 < q->n) k++;
    return k;
}

/* the score alone, where every game has it; two players: the halves of the screen, a phone's columns beside each other */
static void draw_hud(const world *w)
{
    int y = rs_screen_top() + HUD_Y, late = 0;
    if (w->players == 1) {
        for (int i = 0; i < POPS; i++)                  /* (the yuzus sold are still on their way to it) */
            if (sold(&w->pops[i]) && w->pops[i].t < FRUIT_FLY) late += w->pops[i].n;
        hu_number_at(w->c[0].score - late, RS_SCREEN_W / 2, y, 0, 3);
        return;
    }
    for (int p = 0; p < w->players; p++) {
        int x = tall() ? RS_SCREEN_W / 2 - 58 + p * 62 : hu_score_chip(w->players, p, 0).x - 24;
        spr(SPR_CAPY_ICON, x, y, 3, player_pal(p), 0);
        hu_number_at(w->c[p].score, x + 18, y, -1, 3);
    }
}

/* "hold": down on the glass for a good second, the ring round its tip again and again, then off it for a moment */
static int held(const world *w) { return w->t % 84 > 13; }
static void draw_hand(const world *w, int x, int y)
{
    int down = held(w);
    spr(SPR_HAND + down, x, down ? y : y - 5, 3, -1, 0);
    if (down) spr(SPR_PRESS + (w->t / 8) % 2, x - 1, y - 5, 3, -1, 0);
}

/* the lessons of the first trip, without a word: go to the high side; the fruit is taken from the edge */
static void draw_hint(const world *w, const raft *r, int touch)
{
    const capybara *c = &w->c[0];
    int to = 0, x = (int)(c->x / Q8_ONE), at = 0;
    if (w->over_t) return;
    if (w->climbs < 2)                                  /* somebody clings to the raft: to the other side, quick */
        for (int i = 0; i < PASS_MAX && !to; i++)
            if (w->p[i].state == PS_CLING) to = -w->p[i].side;
    if (to) {
        at = to * DECK_R;
        if ((at - x) * to < 12) return;
        spr(SPR_ARROW, deck_x(r, at) - 8, deck_y(r, at) - 40 + hu_bob(w->t, 16, 4), 3, -1, 0);
    } else if (w->t > 25 * SEC || c->reach) return;
    if (!to && !c->fruit)
        for (int i = 0; i < ITEMS && !to; i++) {
            const item *it = &w->it[i];
            int y = item_y(w, it);
            if (it->kind != IT_YUZU || it->done || y < -110 || y > YUZU_REACH) continue;
            int lean = (world_load(w) + it->side * EDGE_R * world_capy_w(w)) * TILT_K / 10;
            if (abs(lean) > SLIDE_TILT * 9 / 10) continue;      /* never a lesson that ends in the water */
            to = it->side;
            at = to * DECK_R;
            spr(SPR_ARROW, RAFT_X + to * LANE_X - 8, RAFT_Y + y - 30 + hu_bob(w->t, 32, 3), 3, -1, 0);
        }
    if (!to && w->piers == 1) {
        int load = world_load(w);
        if (load > 50 || load < -50) {
            at = -load / world_capy_w(w);
            to = at > 0 ? 1 : -1;
            if ((at - x) * to < 12) return;
            spr(SPR_ARROW, deck_x(r, at) - 8, deck_y(r, at) - 40 + hu_bob(w->t, 32, 3), 3, -1, 0);
        }
    }
    if (!to || (at - x) * to < 6) return;
    int hx = RAFT_X + to * 60, hy = tall() ? RAFT_Y + 62 : RAFT_Y + 44;
    if (touch) draw_hand(w, hx - 8, hy);
    else spr(SPR_DPAD + held(w), hx - 8, hy, 3, -1, to < 0 ? RS_SPR_HFLIP : 0);
}

/* ---- the UI ---------------------------------------------------------------------------------------------------------------------- */
static void slot_icon(int p, int cx, int cy, int t, void *user)
{
    (void)user;
    spr(SPR_CAPY_ICON, cx - 8, cy - 8 + hu_bob(t + p * 16, 64, 1), 3, player_pal(p), 0);
}

/* the title's crew: the raft rocks, the capybara does not mind */
static void draw_crew(int y, int t, int players)
{
    static const struct { int8_t kind, x, d, left; } who[4] = {{K_DUCK, -52, 4, 0}, {K_SLOTH, -34, -4, 0}, {K_FROG, 34, 4, 1}, {K_PIG, 50, 1, 1}};
    raft r = raft_at(RAFT_X, y + hu_bob(t, 120, 1), wave(t * 256 / 260) * 260 / 256);
    for (int p = 0; p < players; p++)
        draw_capy(&r, players > 1 ? (p ? 13 : -13) : 0, p ? -1 : 1, SPR_CAPY_IDLE + ((t + p * 60) % 150 > 142), p ? 1 : 2, r.s / 40, player_pal(p), 2, 0);
    for (int i = 0; i < 4; i++)
        draw_kind(who[i].kind, who[i].kind == K_SLOTH ? (t / 40) & 1 : 0, deck_x(&r, who[i].x), deck_y(&r, who[i].x) + who[i].d, who[i].left, 2, 0);
    draw_raft(&r);
}

static void draw_title(int t, int best)
{
    static const char title[] = "CAPYBARA FERRY";
    if (!ht_narrow()) {
        if (shown_state != ST_TITLE) hu_logo(title, title_ramps, 2, 1, 0);
        hu_title_draw(t, best);
        hu_title_sprites(t, slot_icon, NULL);
        draw_crew(118, t, hu_players());
        return;
    }
    ht_title tc = {HTR(PLAY), MAX_PLAYERS, HT_ROW_SLOTS, 0, NULL, 1};
    ht_title_out o;
    if (shown_state != ST_TITLE) ht_logo(title, title_ramps, 2, HT_ROW_LOGO, 0);
    ht_title_draw(&tc, t, best, &o);
    ht_title_sprites(&tc, &o, t, slot_icon, NULL);
    /* under the texts, in the middle of what is left */
    int from = RS_SCREEN_H + ht_pin_dy(HT_PIN_TITLE), y = (from + rs_screen_bottom()) / 2 + 12;
    if (y > RAFT_Y + 24) y = RAFT_Y + 24;
    draw_crew(y < from + 56 ? from + 56 : y, t, hu_players());      /* (a tablet: the fruit clear of the texts) */
}

static void draw_over(const world *w, int t, int best, int new_best, int slide)
{
    static const int medals[4] = MEDAL_SCORES;
    int first = shown_state != ST_OVER || t == RETRY_LOCK, one = w->players == 1, score[MAX_PLAYERS];
    const char *back = HTR(BACK_TITLE);
    hu_standing rs;
    for (int p = 0; p < w->players; p++) score[p] = w->c[p].score;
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
        spr(SPR_CAPY_ICON, cx - 8, cy - 8 + slide, 3, player_pal(rs.order[i]), 0);
    }
}

/* the river, the raft and everybody: down: how far the raft has drifted (under the panel of a 4:3 screen) */
static void draw_scene(const world *w, int down)
{
    int sx = hu_shake_x(), sy = hu_shake_y(), heave = w->mood == MOOD_SWELL ? wave(w->mood_t * 256 / SWELL_PERIOD * 2) * 2 / 256 : 0;
    raft r = raft_at(RAFT_X + sx, RAFT_Y + down + heave + hu_bob(w->t + w->over_t, 90, 1) + sy, (int)(w->tilt / Q8_ONE));
    static const int8_t depths[4] = {4, 3, -5, -6};
    for (int i = 0; i < POPS; i++) {
        const pop *q = &w->pops[i];
        if (q->t >= 50) continue;
        points(q->n, q->x, q->y - hu_ease_out(q->t, 30, 16));
        for (int k = 0; w->players == 1 && k < sold(q); k++) {      /* the yuzus sold go to the score */
            int y, u = q->t - k * 4;
            y = rs_screen_top() + HUD_Y;
            if (u < 0) spr(SPR_YUZU, q->x - 8, q->y + 8 - k * 8, 3, -1, 0);
            else if (u < FRUIT_FLY) {
                int e = hu_ease_in(u, FRUIT_FLY, 256), y0 = q->y + 8 - k * 8;
                spr(SPR_YUZU, q->x - 8 + (RS_SCREEN_W / 2 - q->x) * e / 256, y0 + (y - y0) * e / 256, 3, -1, 0);
            } else if (u < FRUIT_FLY + 8) hu_sparkle(RS_SCREEN_W / 2 - 12 + k % 3 * 10, y + 2, u / 4 & 1, 3);
        }
        if (q->t < 20) { hu_sparkle(q->x - 18, q->y - q->t / 3, (q->t / 5) & 1, 3); hu_sparkle(q->x + 12, q->y - 6 - q->t / 4, (q->t / 5 + 1) & 1, 3); }
    }
    draw_dolphin(w);
    draw_swimmers(w, &r);                               /* in front: the one that is lost, its mark */
    for (int d = 0; d < 4; d++) {
        if (d == 2) draw_capys(w, &r);
        for (int i = 0; i < PASS_MAX; i++) draw_pass(w, &r, i, depths[d]);
    }
    draw_raft(&r);
    draw_items(w, sx);
    draw_weather(w);
}

void draw_frame(const world *w, int state, int st_t, int best, int new_best, int paused, int touch)
{
    int play = state == ST_PLAY || state == ST_DEAD, title = state == ST_TITLE;
    int slide = state == ST_OVER ? hu_slide_in(st_t, 20, 200) : 0, pin = title ? HT_PIN_TITLE : HT_PIN_PANEL;
    if (!paused) {
        int want = title || w->mood != MOOD_SWELL ? 2 : 9;
        anim++;
        leaves += w->gust * 2 + (w->gust ? 0 : 40);
        if (anim % 12 == 0) swell += want > swell ? 1 : want < swell ? -1 : 0;
        light(title ? MOOD_CALM : w->mood, 0);
    }
    ht_pin(play ? HT_PIN_OFF : pin);                    /* a phone: the title and the panels where every game has them */
    rs_bg_scroll(RS_BG1, 0, -slide);
    int flow = title ? st_t * 3 / 4 : (int)(w->dist / Q8_ONE);
    rs_bg_scroll(RS_BG3, -hu_shake_x(), -flow - hu_shake_y());
    flow_y = -flow * 9 / 8;

    if ((play ? ST_PLAY : state) != shown_state || best != shown_best) {
        hu_clear();
        shown_state = -1;
    }
    rs_oam_clear();
    if (title) draw_title(st_t, best);
    if (state == ST_OVER) draw_over(w, st_t, best, new_best, slide);
    shown_state = play ? ST_PLAY : state;
    shown_best = best;
    ht_pause(paused, 13);
    rs_bg_enable(RS_BG1, !play || paused);              /* (nothing in it in a run: the HUD is sprites) */
    if (title) return;
    if (play) {
        raft r = raft_at(RAFT_X, RAFT_Y, (int)(w->tilt / Q8_ONE));
        draw_hud(w);
        draw_hint(w, &r, touch);
    }
    draw_scene(w, state == ST_OVER && !tall() ? hu_ease_inout(st_t, 40, 34) : 0);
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
    S(shown_state); S(shown_best); S(tone); S(raft_y); S(raft_lean); S(swell); S(anim); S(leaves); S(flow_y);
    RS_STATE_RASTER(raster);
}
#undef S
