/*
 * Pinball Pond: video (DESIGN.md "Screen and layers"):
 *   BG1 the UI (the house kit), BG2 the pond's banks, islands and bamboo over transparent water, BG3 the ripples, the
 *   backdrop the water's gradient; sprites: the ball (OBJ 0: the player whose turn it is), the heron 1, the frogs 2, the
 *   kit's 3, the carp 4, the whirlpool 5, the lilies 6, the props 7; on the title and the ranking 1, 4, 5 are players 2-4.
 * The score is alone at the top's middle, the step of the quest a small row under it. A 240-line
 * screen shows half of the table and follows the ball; a phone held upright shows the whole table, the score above it. The hour of the day (play.c sky_of) tints the palettes.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/pinballpond/LICENSE.
 */
#include "game.h"
#include "table.h"
#include "assets.h"
#include "house_ui.h"
#define HT_PIN_SLIDES 1          /* the panel slides in once and whole on an upright phone */
#include "house_tall.h"
#include <string.h>

/* the title logo: one 3-shade ramp per word (light, mid, dark) */
static const rs_color title_ramps[2][3] = {
    {RS_RGB8(255, 214, 160), RS_RGB8(250, 116, 74), RS_RGB8(196, 48, 66)},
    {RS_RGB8(226, 252, 160), RS_RGB8(130, 214, 96), RS_RGB8(48, 146, 92)}};

#define MAP_COL     20          /* the table's place in the 64-tile map */
#define HUD_TALL    46          /* a phone held upright: the lines above the table */
#define OVER        30          /* a level screen: the lines above it, for the score when the ball is up there */
#define UNDER       12          /* 4:3: the lines shown under the table */
#define HOURS       12          /* a day (play.c sky_of) */
#define NIGHT_STEP  4           /* frames between two steps of the light */

static int shown_state = -1, shown_best = -1, shown_msg = -1;
static int cam_q8, cam_v;       /* the table line at the screen's top, its speed (Q8) */
static int ui_end;              /* in play the UI layer is on down to this stage line (raster) */
static int light;               /* the hour shown, Q8: it follows the game's */
#define NO_LINE 9999
static int wilt = NO_LINE;      /* a flipper is tired: from this line on the heron's palette is the faded props' (raster) */
#define WILT_Y  340             /* (a table line: the heron never comes so low, the flippers are all under it) */
static int pals;                /* the OBJ palettes loaded: PALS_* | the ball's player */
enum { PALS_PLAYERS = 16, PALS_GOLD = 32 };

static int tall(void) { return rs_screen_height() > RS_SCREEN_H; }
static int table_x(void) { return RS_SCREEN_W / 2 - TABLE_W / 2; }

/* ---- the light of the day ---------------------------------------------------------------------------------------------- */
/* the morning, noon, a golden evening, dusk, night: a tint, per cent for each colour */
static const struct { uint8_t at, r, g, b; } DAY[] = {
    {0, 100, 100, 100}, {3, 104, 102, 94}, {6, 108, 86, 70}, {8, 84, 62, 84}, {9, 58, 56, 88}, {11, 40, 48, 82}, {12, 100, 100, 100}};

static void tint_now(int t[3])
{
    int h = light % (HOURS * 256), i = 0;
    while (h >= DAY[i + 1].at * 256) i++;
    int span = (DAY[i + 1].at - DAY[i].at) * 256, k = h - DAY[i].at * 256;
    const uint8_t *a = &DAY[i].r, *b = &DAY[i + 1].r;
    for (int c = 0; c < 3; c++) t[c] = (a[c] * (span - k) + b[c] * k) * 256 / (span * 100);
}

static rs_color tinted(rs_color c, const int t[3], int part)     /* part: how much of the tint, 0 .. 256 */
{
    int v[3] = {c & 31, c >> 5 & 31, c >> 10 & 31};
    for (int i = 0; i < 3; i++) {
        int k = 256 + (t[i] - 256) * part / 256;
        v[i] = (v[i] * k + 128) >> 8;
        if (v[i] > 31) v[i] = 31;
    }
    return (rs_color)(v[2] << 10 | v[1] << 5 | v[0]);
}

static void load_tinted(int first, const uint16_t *pal, int n, const int t[3], int part)
{
    for (int i = 0; i < n; i++)
        if (i & 15) rs_pal_set(first + i, tinted(pal[i], t, part));
}

static void light_load(void)
{
    int t[3];
    tint_now(t);
    load_tinted(RS_PAL_BG(PAL_TABLE), gm_table_pal, 64, t, 256);
    load_tinted(RS_PAL_BG(PAL_WATER), gm_water_pal, 16, t, 256);
}

/* The OBJ palettes: gm_obj_pals has the ball's four, then frog, lily, heron, carp, props, water, golden frog. */
static void palettes_load(int want)
{
    static const uint8_t slot[6] = {OBJ_FROG, OBJ_LILY, OBJ_HERON, OBJ_CARP, OBJ_PROPS, OBJ_WATER};
    if (want == pals) return;
    pals = want;
    if (want & PALS_PLAYERS) rs_pal_load(RS_PAL_OBJ(0), gm_obj_pals, 16);
    else rs_pal_load(RS_PAL_OBJ(0), gm_obj_pals + (want & 3) * 16, 16);
    for (int i = 0; i < 6; i++) rs_pal_load(RS_PAL_OBJ(slot[i]), gm_obj_pals + (4 + i) * 16, 16);
    if (want & PALS_GOLD) rs_pal_load(RS_PAL_OBJ(OBJ_FROG), gm_obj_pals + 10 * 16, 16);
    if (want & PALS_PLAYERS) rs_pal_load(RS_PAL_OBJ(OBJ_PROPS), gm_obj_pals + 7 * 16, 16);      /* (the title's carp) */
    if (want & PALS_PLAYERS)
        for (int p = 1; p < MAX_PLAYERS; p++) rs_pal_load(RS_PAL_OBJ(hu_player_pal(p)), gm_obj_pals + p * 16, 16);
}

/* the water: light at the table's top, deep where the carp lives; a phone's lines above and under it are bank */
static void raster(int line, void *user)
{
    static const uint8_t top[3] = {92, 190, 208}, low[3] = {28, 92, 156};
    int y = line - rs_screen_top() + cam_q8 / 256, t[3], c[3];
    (void)user;
    if (ht_narrow() && shown_state == ST_OVER) rs_bg_enable(RS_BG1, ht_pin_line(HT_PIN_PANEL, line));   /* (the panel slides in: once, not twice) */
    y = y < 0 ? 0 : y > TABLE_H ? TABLE_H : y;
    tint_now(t);
    for (int i = 0; i < 3; i++) {
        c[i] = (top[i] * (TABLE_H - y) + low[i] * y) / TABLE_H * t[i] / 256 + ((y & 4) ? (i == 1 ? 2 : 4) : 0);
        if (c[i] > 255) c[i] = 255;
    }
    rs_pal_set(0, RS_RGB8(c[0], c[1], c[2]));
    if (line == wilt) rs_pal_load(RS_PAL_OBJ(OBJ_HERON), gm_tired_pal, 16);
    if (shown_state == ST_PLAY) {               /* the UI layer: only the lines that have something in it (cheaper) */
        if (line == rs_screen_top()) rs_bg_enable(RS_BG1, 1);
        if (line == ui_end) rs_bg_enable(RS_BG1, 0);
    }
}

/* ---- set-up ---------------------------------------------------------------------------------------------------------------- */
static void maps_setup(void)
{
    rs_bg_setup(RS_BG1, 64, 64, VR_BG1);                /* (64 rows: the panels slide in from under the screen) */
    rs_bg_setup(RS_BG2, 64, 64, VR_BG2);                /* 512 px: the widest screen never sees the table twice */
    rs_bg_setup(RS_BG3, 32, 32, VR_BG3);
    for (int y = 0; y < 64; y++)
        for (int x = 0; x < 64; x++) {
            int in = x >= MAP_COL && x < MAP_COL + TABLE_TW;
            rs_bg_put(RS_BG2, x, y, in ? gm_table_map[y * TABLE_TW + x - MAP_COL] : gm_bank_map[(y & 7) * 8 + (x & 7)]);
        }
    for (int i = 0; i < 32 * 32; i++) rs_bg_put(RS_BG3, i & 31, i >> 5, gm_water_map[(i >> 5 & 7) * 8 + (i & 7)]);
    rs_bg_enable(RS_BG1, 1), rs_bg_enable(RS_BG3, 1);
}

void draw_init(void)
{
    rs_screen_origin(rs_screen_margin());               /* widescreen: the 320-px stage centred */
    hu_config hc = hu_defaults();       /* BG1 at VRAM 0, the kit at 0 on palette 0, the logo at 320 on palette 5 */
    hc.obj_tile = KIT_OBJ_TILE;         /* the kit sprites after the game's */
    hc.obj_vram = VR_OBJ;
    hc.obj_pal = 3;
    hu_init(&hc);
    rs_tiles_load(VR_BG2, gm_bg2_tiles, gm_bg2_tile_count);
    rs_tiles_load(VR_BG3 + 1, gm_water_tiles, WATER_TILES);
    maps_setup();
    rs_obj_base(VR_OBJ);
    rs_tiles_load(VR_OBJ, gm_obj_tiles, gm_obj_tile_count);
    pals = -1;
    palettes_load(PALS_PLAYERS);
    light_load();
    rs_raster(raster, NULL);
}

/* ---- the camera --------------------------------------------------------------------------------------------------------------- */
/* It keeps the lowest ball in sight with room ahead of it, more on its way down (the flippers must be seen in time), and
 * never jumps: its speed changes little by little. A screen that shows the whole table does not move. */
static void camera(const world *w, int cut)
{
    int h = rs_screen_height(), lo = tall() ? -HUD_TALL : -OVER, hi = TABLE_H + (tall() ? 50 : UNDER) - h, want = hi;
    if (hi < lo) hi = lo;
    int32_t y = -1, vy = 0;
    for (int i = 0; i < BALLS; i++) {
        const ball *b = &w->b[i];
        int32_t by = b->state == B_LOG ? LOG_Y * ONE + (EXIT_Y - LOG_Y) * ONE / LOG_WAIT * b->t : b->y;
        if (b->state != B_OFF && by > y) y = by, vy = b->vy;
    }
    if (y >= 0) {
        int px = y / ONE, ahead = (int)(vy / 256) * (vy > 0 ? 16 : 8) / 256;
        want = px - h / 2 + ahead;
    }
    want = want < lo ? lo : want > hi ? hi : want;
    if (cut || lo == hi) { cam_q8 = want * 256, cam_v = 0; return; }
    int v = (want * 256 - cam_q8) / 9;
    v = v > 13 * 256 ? 13 * 256 : v < -13 * 256 ? -13 * 256 : v;
    cam_v += (v - cam_v) / 5;
    if (v == 0) cam_v = 0;
    cam_q8 += cam_v;
    if (cam_q8 < lo * 256) cam_q8 = lo * 256;
    if (cam_q8 > hi * 256) cam_q8 = hi * 256;
}

/* ---- sprites -------------------------------------------------------------------------------------------------------- */
static void spr(int id, int x, int y, int prio, int pal, int flags)
{
    const gm_sprite_def *d = &gm_spr[id];
    if (x <= rs_screen_left() - (int)d->w || x >= rs_screen_right() || y <= rs_screen_top() - (int)d->h ||
        y >= rs_screen_bottom()) return;
    rs_spr(x, y, d->tile, d->w, d->h, pal >= 0 ? pal : d->pal, prio, flags);
}

static int ox, oy;              /* the stage place of the table's (0, 0), set by draw_frame */
/* a sprite at a place of the table, by its middle */
static void at(int id, int x, int y, int prio, int flags)
{
    spr(id, ox + x - gm_spr[id].w / 2, oy + y - gm_spr[id].h / 2, prio, -1, flags);
}

static int player_pal(int p) { return p ? hu_player_pal(p) : 0; }

/* +N in gold, its middle at cx; what: 0 the +, 11 the x */
static void gold_number(int n, int cx, int y, int what)
{
    int d[7], k = 0;
    do d[k++] = n % 10; while ((n /= 10) && k < 6);
    int x = cx - (k + 1) * 7 / 2;
    spr(SPR_NUM + what, x, y, 3, -1, 0);
    while (k--) spr(SPR_NUM + 1 + d[k], x += 7, y, 3, -1, 0);
}

static void draw_ball(const ball *b, int t)
{
    int x = b->x / ONE, y = b->y / ONE;
    switch (b->state) {
    case B_LANE:
        spr(SPR_BUG_ICON, ox + x - 8, oy + y - 8 + ((t / 20) & 1), 2, -1, 0);
        return;
    case B_LOG: {                               /* under water: its bubbles go from the log to the lane of the right flipper */
        for (int k = 0; k < 5; k++) {
            int u = b->t - k * 3;
            if (u < 0) continue;
            at(SPR_BUBBLE + (k > 1), LOG_X + (EXIT_X - LOG_X) * u / LOG_WAIT + (k & 1 ? 3 : -2),
               LOG_Y + 8 + (EXIT_Y - LOG_Y - 8) * u / LOG_WAIT + hu_bob(u * 4, 32, 3), 2, 0);
        }
        return;
    }
    case B_POOL: {
        int r = 7 - b->t / 7, a = b->t / 2 % 4;
        if (r > 0) at(SPR_BALL_V + (b->t / 2 & 7), x + (a == 0 ? r : a == 2 ? -r : 0), y + (a == 1 ? r : a == 3 ? -r : 0), 2, 0);
        return;
    }
    case B_PLAY:
    case B_SPIT: {
        int32_t ax = b->vx < 0 ? -b->vx : b->vx, ay = b->vy < 0 ? -b->vy : b->vy;
        int across = ax > ay * 3 / 2, roll = (int)((across ? b->roll_x : b->roll_y) / (ONE * 47 / 10));
        at((across ? SPR_BALL_H : SPR_BALL_V) + (-roll & 7), x, y, 2, 0);
        if (ax + ay > PX(7))                    /* a fast one leaves bubbles */
            for (int k = 1; k < 3; k++) at(SPR_BUBBLE + k - 1, (b->x - b->vx * 3 / 2 * k) / ONE, (b->y - b->vy * 3 / 2 * k) / ONE, 1, 0);
        return;
    }
    default:
        return;
    }
}

static void draw_flippers(const world *w)
{
    for (int i = 0; i < 2; i++) {
        int k = (w->flip[i] * 4 + FLIP_STEPS / 2) / FLIP_STEPS, up = k > 2, x = i ? 2 * TABLE_MID - FLIP_X - 56 + FLIP_OX : FLIP_X - FLIP_OX;
        if (up) k = 4 - k;
        spr(SPR_FLIPPER + k, ox + x, oy + FLIP_Y - (up ? 32 - FLIP_OY[k] : FLIP_OY[k]), 2, w->rested[i] < FORCE_TIRED ? OBJ_HERON : -1, (i ? RS_SPR_HFLIP : 0) | (up ? RS_SPR_VFLIP : 0));
        if (w->sling_t[i] < 6) spr(SPR_SLING, ox + (i ? 2 * TABLE_MID - 42 - 24 : 42), oy + 314, 2, -1, i ? RS_SPR_HFLIP : 0);
    }
}

static void draw_heron(const world *w, const seat *s)
{
    int x = w->heron_x / 256, y = HERON_Y1 + HERON_R - 23, t = w->heron_t;
    if (s->phase == Q_LILIES) {
        at(SPR_HERON_SLEEP, x + (t < 8 ? (t / 2 & 1) * 2 - 1 : 0), y + (t >= 8 && w->t / 40 & 1), 2, 0);        /* it breathes */
    } else if (s->phase == Q_HERON) {
        int hit = t < (s->hits ? 16 : 30), flip = w->heron_dir > 0 ? RS_SPR_HFLIP : 0;
        at(hit ? SPR_HERON_HIT : SPR_HERON_WALK + (w->t / 9 & 1), x + (hit ? (t & 2) - 1 : 0), y - (hit ? hu_bob(t, 16, 2) : 0), 2, flip);
        if (s->hits && t < 30)
            for (int k = 0; k < 3; k++) at(SPR_FEATHER, x + (k - 1) * (6 + t / 2), y - 8 + t / 2 - k * 3, 2, (t / 6 + k) & 1 ? RS_SPR_HFLIP : 0);
    } else if (t < 130) {                       /* away */
        at(SPR_HERON_FLY + (t / 7 & 1), x - t, y - t * 2, 3, 0);
    }
}

/* the leaf over the carp's mouth: what the ball lands on. One that was won flies there; it dips under the ball, blinks for
 * its last two seconds, then it is gone and the carp looks hungry */
static void draw_leaf(const world *w)
{
    int left = leaf_left(w), x = TABLE_MID, y = LEAF_Y + 12, down = w->carp == CARP_SPIT && w->carp_t < SPIT_T + 6;
    if (w->s[w->cur].leaf && w->leaf_t < LEAF_FLY && !down) {
        int k = w->leaf_t, u = LEAF_FLY - k;
        x = (w->leaf_x * u + x * k) / LEAF_FLY, y = (w->leaf_y * u + y * k) / LEAF_FLY - k * u / 16;
        hu_sparkle(ox + x - hu_ui_x(), oy + y - 6, k / 4 & 1, 3);
        if (w->saves && w->save_t > SAVE_GRACE) at(SPR_LEAF, TABLE_MID, LEAF_Y + 12, 2, 0);        /* (the launch's is still there) */
    } else if (down) {
        y += w->carp_t < SPIT_T ? 1 + hu_bob(w->carp_t, SPIT_T, 1) : -1;
    } else if (!left && w->b[0].state != B_LANE) {
        return;
    } else if (left && left < LEAF_BLINK && left / 6 & 1) {
        return;
    } else {
        y += hu_bob(w->t, 96, 1);
    }
    at(SPR_LEAF, x, y, 2, 0);
}

/* a froglet in each side lane, until it has thrown a ball up; a loop on its side brings it back */
static void draw_froglets(const world *w, const seat *s)
{
    for (int i = 0; i < 2; i++) {
        int x = i ? 2 * TABLE_MID - 15 : 15, t = w->guard_t[i], here = s->guards >> i & 1;
        if (here && t < 40) {                   /* back, with a hop */
            at(SPR_FROGLET + 1, x, KICK_Y + 12 - (t < 24 ? t * (24 - t) / 14 : 0), 2, 0);
            hu_sparkle(ox + x - 4 - hu_ui_x(), oy + KICK_Y - 10 - t / 4, t / 6 & 1, 3);
        } else if (here) {
            at(SPR_FROGLET, x, KICK_Y + 12 + ((w->t + i * 40) / 48 & 1), 2, 0);
        } else if (t < 26) {                    /* the throw, then under water */
            at(SPR_FROGLET + 1, x, KICK_Y + 12 - (t < 16 ? t * (16 - t) / 8 : 0), 2, 0);
        } else if (t < 46) {
            at(SPR_SPLASH + (t - 26) / 10, x, KICK_Y + 14, 2, 0);
        }
    }
}

static void draw_carp(const world *w, const seat *s)
{
    (void)s;
    int x = TABLE_MID, y = 446, f = 0, t = w->carp_t, low = 0, ate = w->carp == CARP_GULP;
    for (int i = 0; i < BALLS; i++) {
        const ball *b = &w->b[i];
        if (b->state != B_PLAY) continue;
        if (b->y / ONE > 330 && b->x < LANE_WALL_X * ONE) {
            low = 1;
            int d = b->x / ONE - TABLE_MID;
            x = TABLE_MID + (d > 22 ? 22 : d < -22 ? -22 : d) / 2;
        }
    }
    int calm = w->b[0].state == B_LANE || leaf_left(w) > 0;
    /* from the first frame on: the ball it gives back only tickles it, eyes shut, up on its toes; a ball it eats goes in at
     * the open mouth and down in three gulps, and only bubbles come up */
    if (t < 26 && !ate) f = 2, x = TABLE_MID, y -= 4 + hu_bob(t, 13, 2);
    else if (t < 7 && ate) f = 1, x = TABLE_MID, y -= 3;
    else if (t < 46 && ate) f = 0, x = TABLE_MID, y += t % 13 < 7 ? 1 : 5;
    else if (w->carp == CARP_SPIT && t < 46) f = 3, x = TABLE_MID;
    else if (calm) f = 2;
    else if (low) f = 1, y -= 3;
    y += hu_bob(w->t, 96, 1) + (f == 0 && t >= 26 ? 4 : 0);
    if (t < 20) at(SPR_SPLASH + t / 10, TABLE_MID, 436, 2, 0);
    if (!ate && t < 40)                                             /* good news twinkles, */
        for (int i = 0; i < 3; i++) hu_sparkle(ox + TABLE_MID - 30 + i * 26 - hu_ui_x(), oy + 424 - i % 2 * 8 - t / 4, (t / 6 + i) & 1, 3);
    if (ate)
        for (int i = 0; i < 4; i++) if (t > 6 + i * 13 && t < 36 + i * 13) at(SPR_BUBBLE + (i & 1), TABLE_MID - 9 + i * 7 % 20 + hu_bob(t + i * 9, 24, 2), 442 - (t - i * 13), 3, 0);
    at(SPR_CARP + f, x, y, 2, 0);
}

/* the places to shoot at, now: the goal can be read on the table itself */
static void draw_goals(const world *w, const seat *s)
{
    static const int16_t shot[3][2] = {{17, 216}, {199, 216}, {LOG_X, 222}};
    int bob = hu_bob(w->t, 32, 2), left = 0;
    for (int i = 0; i < LILY_COUNT; i++) left += !(s->lilies >> i & 1);
    if (s->phase == Q_HERON && w->heron_t > 50) at(SPR_ARROW, w->heron_x / 256, 146 + bob, 3, 0);
    if (s->phase == Q_POOL && w->b[0].state != B_LANE) at(SPR_ARROW, POOL_X, 162 + bob, 3, 0);
    if (s->phase == Q_LILIES && (left <= 3 || (s->round == 1 && w->b[0].state != B_LANE)))
        for (int i = 0; i < LILY_COUNT; i++)
            if (!(s->lilies >> i & 1)) at(SPR_ARROW, LILY_AT[i][0] / ONE, LILY_AT[i][1] / ONE - 18 + bob, 3, 0);
    if (s->phase == Q_MULTI)
        for (int i = 0; i < 3; i++) {
            if (s->jackpots >> i & 1) continue;
            at(SPR_ARROW, shot[i][0], shot[i][1] + 6 - bob, 3, RS_SPR_VFLIP);
            for (int k = 0; k < 3; k++)
                at(SPR_FIREFLY + ((w->t / 6 + k) & 1), shot[i][0] + hu_bob(w->t * 2 + k * 40 + i * 9, 96, 12), shot[i][1] - 14 + hu_bob(w->t * 3 + k * 32, 96, 8), 3, 0);
        }
}

static void draw_table(const world *w, const seat *s, int play)
{
    for (int i = 0; i < POPS && play; i++) {
        const pop *p = &w->p[i];
        if (p->t < 50 && (p->t < 40 || p->t & 2)) gold_number(p->n, ox + (p->x < 24 ? 24 : p->x > 196 ? 196 : p->x), oy + p->y - 14 - p->t / 2, 0);
    }
    if (play) draw_goals(w, s);
    for (int i = 0; i < 3; i++) {                               /* a hit frog jumps over the ball */
        if (w->frog_t[i] < 14) at(SPR_FROG + (w->frog_t[i] < 5 ? 2 : 3), FROG_AT[i][0] / ONE, FROG_AT[i][1] / ONE - 1, 2, 0);
        if (w->berry_hit_t[i] < 20) at(SPR_SPLASH + w->berry_hit_t[i] / 10, BERRY_AT[i][0] / ONE, BERRY_AT[i][1] / ONE + 4, 2, 0);
        if (w->lane_t[i] < 20) at(SPR_FIREFLY + (w->lane_t[i] / 3 & 1), TOPLANE_AT[i][0] / ONE, 50 - w->lane_t[i] / 2, 2, 0);
    }
    for (int i = 0; i < BALLS; i++) draw_ball(&w->b[i], w->t);
    draw_flippers(w);
    draw_leaf(w);
    draw_carp(w, s);
    draw_froglets(w, s);
    for (int i = 0; i < 3; i++) {
        if (w->frog_t[i] >= 14)
            at(SPR_FROG + ((w->t + i * 70) % 190 < 7), FROG_AT[i][0] / ONE, FROG_AT[i][1] / ONE - 1, 2, 0);
        if (!(s->berries >> i & 1)) at(SPR_BERRY, BERRY_AT[i][0] / ONE, BERRY_AT[i][1] / ONE, 2, 0);
        at(SPR_PIP + (s->lanes >> i & 1), TOPLANE_AT[i][0] / ONE, 74, 1, 0);
    }
    draw_heron(w, s);
    if (s->phase == Q_POOL || w->multi_left) at(SPR_WHIRL + w->t / 4 % 3, POOL_X, POOL_Y, 1, 0);
    /* the log's lamps: how near its next leaf is */
    int lamps = s->logs <= LOGS_LEAF ? s->logs : s->logs <= LOGS_MORE ? (s->logs - LOGS_LEAF) * 4 / (LOGS_MORE - LOGS_LEAF)
              : s->logs % LOGS_MORE ? s->logs % LOGS_MORE * 4 / LOGS_MORE : 4;
    for (int i = 0; i < 4; i++) at(SPR_MUSHROOM + (i < lamps && (w->log_t > 40 || w->t & 4)), 41 + i * 9, 172 - (i == 0 ? 1 : 0), 2, 0);
    for (int i = 0; i < LILY_COUNT; i++) {
        int open = s->lilies >> i & 1, t = w->lily_t[i];
        at(SPR_LILY + (!open ? 0 : t < 8 ? 1 : t < 40 ? 2 + (t / 5 & 1) : 2 + ((w->t / 24 + i) % 6 == 0)), LILY_AT[i][0] / ONE,
           LILY_AT[i][1] / ONE + (open ? 0 : hu_bob(w->t + i * 20, 64, 1)), 1, 0);
    }
}

/* the launch: how strong it is, and what to press, until one has done it */
static void draw_launch(const world *w, const view *v)
{
    const ball *b = &w->b[0];
    int x = LANE_X_Q16 / ONE;
    if (b->state != B_LANE) return;
    int lit = w->power * 8 / POWER_T + (w->power > 0);
    for (int i = 0; i < 8; i++) at(SPR_CHEVRON + (i < lit), x, LANE_Y - 18 - i * 9, 2, 0);
    if (b->t < 30 || (v->learn == 0 && b->t < 240)) return;
    int down = (w->t / 32) & 1;
    if (v->touch) at(SPR_HAND + down, x - 22, LANE_Y - 30 + down, 3, 0);
    else hu_glyph(HU_BTN_A, ox + x - 30, oy + LANE_Y - 38, down, 3);
}

static void draw_learn(const world *w, const view *v)
{
    int down = (w->t / 24) & 1;
    if (!v->learn || w->b[0].state == B_LANE || w->launched > 15 * SEC) return;
    for (int i = 0; i < 2; i++) {
        int x = i ? 2 * TABLE_MID - 34 : 34, y = 424;
        if (!(v->learn >> i & 1)) continue;
        if (v->touch) at(SPR_HAND + down, x, y, 3, i ? 0 : RS_SPR_HFLIP);
        else if (i) hu_glyph(HU_BTN_A, ox + x - 8, oy + y - 8, down, 3);
        else at(SPR_DPAD, x, y + down, 3, 0);
    }
}

/* ---- the score -------------------------------------------------------------------------------------------------------------------- */
/* the step of the quest, one small row: the lilies, the blows the heron still needs, the whirlpool, the fireflies' shots */
static void draw_quest(const world *w, const seat *s, int cx, int y)
{
    if (s->phase == Q_LILIES)
        for (int i = 0; i < LILY_COUNT; i++) spr(SPR_PIP + (s->lilies >> i & 1), cx - 34 + i * 12, y, 3, -1, 0);
    else if (s->phase == Q_HERON)
        for (int i = 0, k = HERON_HITS(s->round) - s->hits; i < k; i++) spr(SPR_HERON_ICON, cx - k * 8 + i * 16, y - 4, 3, -1, 0);
    else if (s->phase == Q_MULTI)
        for (int i = 0; i < 3; i++)
            spr(SPR_FIREFLY + (s->jackpots >> i & 1 ? 0 : w->t / 8 & 1), cx - 16 + i * 12, y - (s->jackpots >> i & 1 ? 0 : 1), 3, -1, 0);
}

/* one player: the score alone at the top's middle; more: the kit's chips (a phone held upright: the one whose turn it is) */
static void draw_hud(const world *w)
{
    const seat *s = &w->s[w->cur];
    int y = rs_screen_top() + 10, cx = RS_SCREEN_W / 2, n = tall() ? 1 : w->players, score[MAX_PLAYERS];
    for (int p = 0; p < w->players; p++) score[p] = w->s[p].score;
    if (n == 1) hu_number_at(s->score, cx, y, 0, 3);
    else hu_score_chips(n, score, 0);
    draw_quest(w, s, cx, y + 21);
    if (s->mult > 1) gold_number(s->mult, cx + (s->phase == Q_HERON ? 60 : 52), y + 17, 11);
}

/* the UI layer in play: the players' tags, whose turn it is; drawn again only when it changes */
static void draw_hud_text(const world *w, int paused)
{
    int turn = w->players > 1 && w->b[0].state == B_LANE && w->b[0].t < 80 && !w->power, tags = !tall() && w->players > 2;
    ui_end = paused || turn || tags ? rs_screen_bottom() : rs_screen_top();
    int msg = w->cur | turn << 2 | 1 << 3;
    if (shown_state == ST_PLAY && msg == shown_msg) return;
    hu_clear();
    shown_msg = msg;
    if (tags) hu_score_tags(w->players, 0);
    if (turn) {
        char s[24];
        rs_strf(s, sizeof s, hu_str(HS_PLAYER_TAG), w->cur + 1);
        hu_big(hu_center(s, 1), tall() ? 10 : 12, s, HU_BIG_FREE);
    }
}

/* ---- the title -------------------------------------------------------------------------------------------------------------------- */
static void slot_icon(int p, int cx, int cy, int t, void *user)
{
    (void)user;
    spr(SPR_BUG_ICON, cx - 8, cy - 8 + hu_bob(t + p * 16, 64, 1), 3, player_pal(p), 0);
}

static int plus_x, plus_y;      /* the next player's place on the title: a tap there adds one on this phone */

/* Pip on its leaf, waving, a frog on each side; y: the leaf's middle */
static void draw_mascot(int x, int y, int t)
{
    int b = hu_bob(t, 96, 2), wave = t % 260 < 80, hop = t % 170;
    spr(SPR_BUG + (wave ? 1 + (t / 9 & 1) : 0), x - 16, y - 32 + b, 2, 0, 0);
    spr(SPR_LEAF, x - 32, y - 14 + b, 2, -1, 0);
    for (int i = 0; i < 2; i++) {
        int fx = x + (i ? 66 : -66), jump = i == (t / 170 & 1) && hop < 24;
        spr(SPR_FROG + (jump ? 3 : (t + i * 50) % 150 < 6), fx - 16, y - 20 - b - (jump ? hop * (24 - hop) / 10 : 0), 2, -1, 0);
        spr(SPR_LEAF, fx - 32, y - 8 - b, 1, -1, i ? RS_SPR_HFLIP : 0);
    }
}

static void draw_title(const view *v)
{
    static const char title[] = "PINBALL POND";
    int n = hu_players(), t = v->st_t;
    if (!ht_narrow()) {
        if (shown_state != ST_TITLE) hu_logo(title, title_ramps, 2, 3, 0);
        hu_title_draw(t, v->best);
        hu_title_sprites(t, slot_icon, NULL);
        hu_slot_pos(n & 3, &plus_x, &plus_y);
        if (!v->touch) hu_title_share_draw(v->couch, MAX_PLAYERS, plus_x, plus_y, t);       /* this pad goes round */
        draw_mascot(RS_SCREEN_W / 2, 118, t);
        for (int i = 0; i < 2; i++) spr(SPR_LILY + 2 + ((t / 24 + i) % 5 == 0), i ? 276 : 20, (i ? 84 : 96) + hu_bob(t + i * 30, 64, 1), 1, -1, 0);
    } else {
        ht_title tc = {.verb = HTR(PLAY), .max_players = MAX_PLAYERS, .top = HT_ROW_SLOTS, .airy = 1};
        ht_title_out o;
        if (shown_state != ST_TITLE) ht_logo(title, title_ramps, 2, HT_ROW_LOGO, 0);
        ht_title_draw(&tc, t, v->best, &o);
        ht_title_sprites(&tc, &o, t, slot_icon, NULL);
        plus_x = o.slot_cx[n & 3], plus_y = o.slot_cy;
        int foot = RS_SCREEN_H + ht_pin_dy(HT_PIN_TITLE), room = rs_screen_bottom() - foot;
        if (room > 70) draw_mascot(ht_mid_x(), foot + room / 2 - 4, t);
        if (room > 130) {                       /* the carp comes up to look, now and then opens its mouth */
            int x = ht_mid_x(), y = rs_screen_bottom() - 26;
            spr(SPR_CARP + (t % 220 > 190), x - 24, y - 16 + hu_bob(t, 96, 2), 2, OBJ_PROPS, 0);
            for (int i = 0; i < 2; i++) spr(SPR_LILY + 2 + ((t / 24 + i) % 5 == 0), x + (i ? 52 : -76), y - 22 + hu_bob(t + i * 30, 64, 1), 1, -1, 0);
        }
    }
    if (n >= MAX_PLAYERS) plus_x = -1000;
}

int draw_title_tap(int x, int y)
{
    int dx = x - plus_x, dy = y - plus_y;
    return dx > -22 && dx < 22 && dy > -18 && dy < 18 ? 2 : 1;
}

static void draw_over(const world *w, const view *v, int slide)
{
    static const int medals[4] = MEDAL_SCORES;
    int t = v->st_t, first = shown_state != ST_OVER || t == RETRY_LOCK, one = w->players == 1, score[MAX_PLAYERS];
    const char *back = HTR(BACK_TITLE);
    hu_standing rs;
    for (int p = 0; p < w->players; p++) score[p] = w->s[p].score;
    hu_rank(&rs, w->players, score, score);
    int medal = hu_medal_of(score[0], medals);
    if (ht_narrow()) {
        if (first && one) { ht_banner(4, HTR(GAME_OVER)); ht_gameover_panel(v->new_best, NULL, back); }
        if (first && !one) ht_results_panel(&rs, NULL);
        if (one) ht_gameover_sprites(score[0], v->best, medal, t, slide);
        else ht_results_sprites(&rs, t, slide);
        ht_retry_line_at(one ? ht_gameover_retry_row(NULL) : ht_results_retry_row(&rs), t, RETRY_LOCK, back);
    } else {
        if (first && one) { hu_banner(4, HTR(GAME_OVER)); hu_gameover_panel(1, v->new_best, score[0], 0); }
        if (first && !one) hu_results_panel(&rs, NULL);
        if (one) { hu_gameover_sprites(1, score[0], 0, v->best, medal, t, slide); hu_retry_line(t, RETRY_LOCK, back); }
        else { hu_results_sprites(&rs, t, slide); hu_retry_line_at(hu_results_retry_row(&rs), t, RETRY_LOCK, back); }
    }
    for (int i = 0; i < rs.n && !one; i++) {
        int cx, cy;
        if (ht_narrow()) ht_results_icon_pos(&rs, i, &cx, &cy);
        else hu_results_icon_pos(&rs, i, &cx, &cy);
        spr(SPR_BUG_ICON, cx - 8, cy - 8 + slide, 3, player_pal(rs.order[i]), 0);
    }
}

/* ---- a frame ------------------------------------------------------------------------------------------------------------------------ */
void draw_frame(const world *w, const view *v)
{
    const seat *s = &w->s[w->cur];
    int play = v->st == ST_PLAY, title = v->st == ST_TITLE;
    int slide = v->st == ST_OVER ? hu_slide_in(v->st_t, 20, 200) : 0;
    int cut = shown_state < 0 || (shown_state == ST_TITLE) != title;
    ht_pin(play ? HT_PIN_OFF : title ? HT_PIN_TITLE : HT_PIN_PANEL);    /* a phone: the house's place for them */
    camera(w, cut);
    int table = cam_q8 / 256 - rs_screen_top();                         /* the table line at stage y 0 */
    ox = table_x() + hu_shake_x(), oy = -table + hu_shake_y();
    rs_bg_scroll(RS_BG1, 0, -slide);
    rs_bg_scroll(RS_BG2, MAP_COL * 8 - ox, -oy);
    rs_bg_scroll(RS_BG3, (title ? v->st_t / 8 : 0) - ox, -oy);
    rs_bg_enable(RS_BG2, !title);
    rs_bg_enable(RS_BG1, 1);                    /* (raster) */
    int phase = (title ? v->st_t : w->t) / 16 & 3;
    rs_tiles_load(VR_BG3 + 1, gm_water_tiles + phase * WATER_TILES * RS_TILE_BYTES, WATER_TILES);

    /* the light goes to the hour of the game, always forward */
    int hour = title ? 0 : sky_of(w) * 256, was = light;
    if (cut) light = hour;
    else if (light != hour) light = hour < light ? hour : light + (hour - light > 5 * 256 ? 24 : 6) > hour ? hour : light + (hour - light > 5 * 256 ? 24 : 6);
    if (light / 24 != was / 24 || cut) light_load();
    palettes_load(title || (v->st == ST_OVER && w->players > 1) ? PALS_PLAYERS
                  : (w->cur & 3) | (w->gold_t > 100 || (w->gold_t & 8) ? PALS_GOLD : 0));

    if (v->st != shown_state || v->best != shown_best) {
        hu_clear();
        shown_state = -1;
    }
    if (wilt != NO_LINE) rs_pal_load(RS_PAL_OBJ(OBJ_HERON), gm_obj_pals + (4 + 2) * 16, 16);        /* (the raster of the last frame) */
    wilt = !title && (w->rested[0] < FORCE_TIRED || w->rested[1] < FORCE_TIRED) ? WILT_Y + oy : NO_LINE;
    if (wilt < rs_screen_top()) wilt = rs_screen_top();
    rs_oam_clear();
    if (title) draw_title(v);
    if (v->st == ST_OVER) draw_over(w, v, slide);
    if (play) draw_hud_text(w, v->paused);
    shown_state = v->st;
    shown_best = v->best;
    ht_pause(v->paused, 13);
    if (title || (v->st == ST_OVER && w->players > 1)) return;
    if (play) {
        draw_hud(w);
        draw_launch(w, v);
        draw_learn(w, v);
    }
    draw_table(w, s, play);
}

/* ---- save states (main.c) ---- */
/* a state saved on a phone held upright, loaded on a level screen (or the other way): the UI and the camera again (the maps
 * are the same on every screen) */
void draw_state_loaded(void)
{
    if (!ht_shape_reset()) return;
    shown_state = -1;
}

#define S(v) rs_state_var("draw." #v, &(v), sizeof(v))
void draw_state(void)
{
    S(shown_state); S(shown_best); S(shown_msg); S(ui_end); S(cam_q8); S(cam_v); S(light); S(wilt); S(pals); S(ox); S(oy); S(plus_x); S(plus_y);
    RS_STATE_RASTER(raster);
}
#undef S
