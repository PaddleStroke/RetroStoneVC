/*
 * Kangaroo Rounds: video. A boxing ring at a country fair (DESIGN.md "Screen and layers"):
 *   BG1 the UI (the house kit), BG2 the ring, its ropes and the red earth, BG3 the table mountains, the gum trees, the lamps
 *   and the audience (it hops: a scroll from its first line), the backdrop the sky's gradient; the light changes on the way
 *   up the ladder: morning, noon, evening, night. Sprites: the player (OBJ 0), player 2 (OBJ 1), the rival (OBJ 7), the
 *   signs and the score's (OBJ 2), the effects (OBJ 6), the kit's with its touch buttons (OBJ 3).
 * A boxer has 14 or 16 frames of 72x64; only the one that shows is in VRAM, loaded when it changes (load_boxer).
 * Widescreen: the ring is centred, more fair on both sides. A phone held upright: a zoomed screen of 440 lines, more sky
 * above, the front row and the touch buttons below.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/kangaroorounds/LICENSE.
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
    {RS_RGB8(255, 226, 170), RS_RGB8(246, 164, 92), RS_RGB8(198, 98, 66)},
    {RS_RGB8(255, 178, 150), RS_RGB8(240, 78, 68), RS_RGB8(172, 36, 62)}};

/* the light: the sky (a phone's top, the 4:3 screen's top, the horizon), what it does to the layers */
#define HORIZON_Y   160
#define CROWD_Y     126         /* the audience, from this line: above it nothing moves */
typedef struct light { uint8_t high[3], top[3], horizon[3]; uint16_t tint[3]; } light;
static const light lights[4] = {
    {{88, 152, 204}, {140, 194, 222}, {255, 230, 198}, {256, 250, 244}},        /* morning */
    {{54, 126, 204}, {98, 176, 232}, {214, 234, 236}, {256, 256, 256}},         /* noon */
    {{84, 62, 132}, {176, 104, 148}, {255, 182, 116}, {252, 212, 206}},         /* evening */
    {{14, 16, 50}, {36, 40, 96}, {110, 92, 150}, {168, 168, 228}}};             /* night */

#define ABOVE       96          /* a phone held upright: the lines above the stage's 240 (make_art.py Y0) */
#define TITLE_LINES 228         /* ... and on its title the lines from the stage's top to the screen's bottom */
#define TOUCH_TILE  (KIT_OBJ_TILE + HU_OBJ_TILES)       /* the kit's touch buttons, after its other sprites */
#define EMPTY_ROW   13          /* the 4:3 title: from this row on there is only earth, for its texts */
static int shown_state = -1, shown_best = -1, shown_phase = -1, shown_light = -1, shown_n = 0;
static int shown_frame[2] = {-1, -1};       /* the boxers' frames in VRAM */
static int shown_rung = -1;                 /* the rival whose palette is loaded */
static int light_now;           /* 0 .. 3, for the raster */
static int hop;                 /* the audience is this many lines up */
static int title_map;           /* the maps are the title's */
static int btn_loaded;          /* the kit's touch buttons are in VRAM */
static int look;                /* a phone held upright: the stage's first line on the screen */
static int sign_age;            /* frames the joey's sign has been up */

static int tall(void) { return rs_screen_height() > RS_SCREEN_H; }

static rs_color mix(const uint8_t a[3], const uint8_t b[3], int k, int y)
{
    int c[3];                                           /* with the house dither step (4 lines of 8 a little lighter) */
    for (int i = 0; i < 3; i++) c[i] = (a[i] * (256 - k) + b[i] * k) / 256 + ((y & 4) ? (i == 1 ? 2 : 4) : 0);
    return RS_RGB8(c[0] > 255 ? 255 : c[0], c[1] > 255 ? 255 : c[1], c[2] > 255 ? 255 : c[2]);
}

static rs_color sky(int y)
{
    const light *l = &lights[light_now & 3];
    if (y < 0) return mix(l->top, l->high, -y * 256 / ABOVE > 256 ? 256 : -y * 256 / ABOVE, y);
    return mix(l->top, l->horizon, y > HORIZON_Y ? 256 : y * 256 / HORIZON_Y, y);
}

static void raster(int line, void *user)
{
    (void)user;
    if (ht_narrow() && shown_state == ST_OVER) rs_bg_enable(RS_BG1, ht_pin_line(HT_PIN_PANEL, line));   /* (the panel slides in: once, not twice) */
    if (line <= HORIZON_Y) rs_pal_set(0, sky(line));
    if (line == rs_screen_top()) rs_bg_scroll(RS_BG3, -hu_shake_x(), -hu_shake_y());
    if (line == CROWD_Y) rs_bg_scroll(RS_BG3, -hu_shake_x(), hop);
}

/* The maps: 64 tiles wide, 128 on a screen wider than 512 columns (the same again); a tall screen's are 128 rows high
 * (the title looks far up) and need the panoramas' other tiles. */
static int map_w(void) { return rs_screen_width() > 512 ? 128 : 64; }
static int map_h(void) { return tall() ? 128 : 32; }

static void maps_setup(void)
{
    int mw = map_w(), mh = map_h();
    rs_bg_setup(RS_BG1, mw, 64, VR_BG1);                /* (64 rows: the panels slide in from under the screen) */
    rs_bg_setup(RS_BG2, mw, mh, VR_BG2);
    rs_bg_setup(RS_BG3, mw, mh, VR_BG3);
    rs_tiles_load(VR_BG2, gm_bg2_tiles, tall() ? RING_TILES : RING_TILES_43);
    rs_tiles_load(VR_BG3, gm_bg3_tiles, tall() ? FAR_TILES : FAR_TILES_43);
    for (int r = 0; r < PANO_ROWS; r++) {
        int row = r + PANO_TOP / 8;                     /* the stage's row */
        if (!tall() && (row < 0 || row >= 30)) continue;
        for (int x = 0; x < mw; x++) {
            rs_bg_put(RS_BG2, x, row & (mh - 1), gm_ring_map[r * 64 + (x & 63)]);
            rs_bg_put(RS_BG3, x, row & (mh - 1), gm_far_map[r * 64 + (x & 63)]);
        }
    }
    for (int l = 0; l < 3; l++) rs_bg_enable(l, 1);
}

/* The title: no lamps behind its texts; on a 4:3 screen plain earth in the ring's place too (it repeats every 8 columns;
 * column 40 is beside the ring). */
static void set_scene(int title)
{
    if (title == title_map) return;
    title_map = title;
    for (int r = tall() ? PANO_TOP / 8 : 0; r < 30; r++)
        for (int x = 0; x < map_w(); x++) {
            const uint16_t *map = gm_ring_map - PANO_TOP / 8 * 64;
            int i = (r - PANO_TOP / 8) * 64 + (x & 63);
            if (i < TITLE_ROWS * 64) rs_bg_put(RS_BG3, x, r & (map_h() - 1), gm_far_map[title ? PANO_ROWS * 64 + i : i]);
            if (tall()) continue;
            int e = !title ? map[r * 64 + (x & 63)] : r < EMPTY_ROW ? 0 : map[(25 + (r - EMPTY_ROW) % 4) * 64 + 40 + (x & 7)];
            rs_bg_put(RS_BG2, x, r, (uint16_t)e);
        }
}

/* the hour of day of a rung: the layers' colours in its light; the lamps burn at any hour */
static int light_of(int rung) { return rung >= 6 ? 3 : rung / 2; }
static void set_light(int l)
{
    if (l == shown_light) return;
    for (int i = 0; i < 64; i++) {
        rs_color c = i < 32 ? gm_ring_pal[i] : gm_far_pal[i - 32];
        const uint16_t *t = lights[l].tint;
        if (i < 32 || !gm_glow[i - 32]) c = RS_RGB((c & 31) * t[0] / 256, (c >> 5 & 31) * t[1] / 256, (c >> 10 & 31) * t[2] / 256);
        rs_pal_set(RS_PAL_BG(PAL_RING) + i, c);
    }
    light_now = shown_light = l;
}

/* A phone held upright: the stage's place on the screen. The title looks up, the ring at the bottom under its texts; a run
 * looks down on it, the touch buttons below. */
static int look_at(int title)
{
    if (title) return rs_screen_height() - TITLE_LINES;
    return (rs_screen_height() - RS_SCREEN_H) * ABOVE / (ZOOM_H - RS_SCREEN_H) & ~7;    /* a shorter phone: fewer lines */
}

static void look_move(int title)
{
    if (!tall()) return;
    int d = look_at(title) - look;
    look += d > 0 ? (d + 5) / 6 : (d - 5) / 6;
    rs_screen_origin_v(look);
}

void draw_init(void)
{
    rs_screen_origin(rs_screen_margin());               /* widescreen: the 320-px stage centred */
    if (tall()) rs_screen_origin_v(look = look_at(1));
    hu_config hc = hu_defaults();       /* BG1 at VRAM 0, the kit at 0 on palette 0, the logo at 320 on palette 5 */
    hc.obj_tile = KIT_OBJ_TILE;         /* the kit sprites after the game's */
    hc.obj_vram = VR_OBJ;
    hc.obj_pal = 3;
    hu_init(&hc);
    maps_setup();
    set_light(0);
    rs_obj_base(VR_OBJ);
    rs_tiles_load(VR_OBJ + OBJ_FIRST, gm_obj_tiles, OBJ_COUNT);
    rs_pal_load(RS_PAL_OBJ(0), gm_obj_pals, 48);        /* (the kit loaded OBJ 3) */
    rs_pal_load(RS_PAL_OBJ(6), gm_obj_pals + 96, 16);
    rs_raster(raster, NULL);
}

/* ---- sprites -------------------------------------------------------------------------------------------------------- */
#define PAL_RIVAL 7
static void spr(int id, int x, int y, int prio, int pal, int flags)
{
    const gm_sprite_def *d = &gm_spr[id];
    if (x <= rs_screen_left() - (int)d->w || x >= rs_screen_right() || y <= rs_screen_top() - (int)d->h ||
        y >= rs_screen_bottom()) return;
    rs_spr(x, y, d->tile, d->w, d->h, pal >= 0 ? pal : d->pal, prio, flags);
}

static void set_rival(int k)
{
    if (k == shown_rung) return;
    rs_pal_load(RS_PAL_OBJ(PAL_RIVAL), gm_rival_pals + 16 * k, 16);
    shown_rung = k;
}

/* boxer s (0 on the left, 1 on the right) in a frame: the hero's (who < 0) or a rival's; its feet at (x, y), both face the
 * middle. The cell is 72 wide: a 64-px sprite and an 8-px one */
static void draw_boxer(int s, int who, int frame, int x, int y, int prio)
{
    int f = who < 0 ? frame : HERO_FRAMES + who * RIVAL_FRAMES + frame, tile = s * BOXER_TILES;
    int pal = who < 0 ? s : PAL_RIVAL, flip = s ? RS_SPR_HFLIP : 0, x0 = s ? x - 41 : x - 31;
    if (who >= 0) set_rival(who);
    if (f != shown_frame[s]) {
        rs_tiles_load(VR_OBJ + tile, gm_boxers + f * BOXER_TILES * RS_TILE_BYTES, BOXER_TILES);
        shown_frame[s] = f;
    }
    rs_spr(x0 + (s ? 8 : 0), y - 62, tile, 64, 64, pal, prio, flip);
    rs_spr(x0 + (s ? 0 : 64), y - 62, tile + 64, 8, 64, pal, prio, flip);
}

/* what a boxer looks like: its frame, and where it stands from its place (dx: toward the middle) */
typedef struct pose { int frame, dx, dy; } pose;

static int arc(int t, int dur, int high) { return t <= 0 || t >= dur ? 0 : 4 * high * t * (dur - t) / (dur * dur); }
static int slide(int t, int dur, int from, int to) { return t <= 0 ? from : t >= dur ? to : from + (to - from) * t / dur; }

#define OUT_DX  (-27)           /* a hop: this far back */
static pose player_pose(const boxer *b, int t)
{
    pose p = {H_IDLE0 + (t / 26) % 2, 0, 0};
    int k = b->t;
    switch (b->act) {
    case A_HOP:
        if (k < 2) p.frame = H_CROUCH;
        else if (k < 11) p.frame = H_AIR, p.dx = slide(k - 1, 9, 0, OUT_DX), p.dy = -arc(k - 1, 10, 13);
        else if (k < HOP_SAFE - 5) p.frame = H_CROUCH, p.dx = OUT_DX;
        else p.frame = H_AIR, p.dx = slide(k - HOP_SAFE + 5, 9, OUT_DX, 0), p.dy = -arc(k - HOP_SAFE + 5, 10, 9);
        break;
    case A_JAB:
        p.frame = k < 3 ? H_JAB0 : k < 14 ? H_JAB1 : H_IDLE0;
        p.dx = k < 3 ? -3 : k < 14 ? slide(k - 2, 4, 4, 24) : slide(k - 13, 7, 16, 0);
        break;
    case A_KICK:
        p.frame = k < 5 ? H_TUCK : k < 18 ? H_KICK : k < 25 ? H_TUCK : H_CROUCH;
        p.dx = k < KICK_HIT + 6 ? slide(k, KICK_HIT, OUT_DX, 22) : slide(k - KICK_HIT - 6, 12, 22, 0);
        p.dy = -arc(k + 3, 32, 20);
        break;
    case A_BOUNCE:
        p.frame = H_BOUNCE, p.dx = slide(k, 7, 10, -10);
        if (k > 15) p.frame = H_IDLE0, p.dx = slide(k - 15, 8, -10, 0);
        p.dy = -arc(k, 9, 6);
        break;
    case A_DIZZY:
        p.frame = H_DIZZY0 + (k / 9) % 2, p.dx = k < 34 ? slide(k, 5, 0, -14) : slide(k - 34, 10, -14, 0);
        break;
    case A_DOWN:
        p.frame = k < 14 ? H_BOUNCE : H_DOWN, p.dx = slide(k, 14, 0, -20), p.dy = -arc(k, 14, 18) - arc(k - 14, 8, 4);
        break;
    case A_CHEER:
        p.frame = H_CHEER0 + (k / 9) % 2, p.dy = -arc(k % 18, 18, 7);
        break;
    default:
        break;
    }
    return p;
}

static pose rival_pose(const world *w, int t)
{
    const boxer *b = &w->h[1];
    pose p = {R_GUARD0 + (t / 18) % 2, 0, 0};
    int k = b->t, left = b->dur - k;
    switch (b->act) {
    case A_TELL:
        switch (b->kind) {
        case K_BIG: p.frame = R_WIND0 + (k / 5) % 2; break;
        case K_SWEEP: p.frame = R_OWN0 + (k / 7) % 2; break;
        case K_DOUBLE: case K_TRIPLE: p.frame = b->blows - b->blow > 1 ? R_TWO : R_ONE; break;
        case K_FEINT: p.frame = w->who == DUCHESS ? R_OWN0 + (k / 6) % 2 : R_ONE; break;
        default: p.frame = R_ONE; break;
        }
        p.dx = slide(k, 8, 0, -5);
        if (left < 9 && b->kind != K_FEINT) p.dx = -5 + (k & 2) - 1;            /* now! */
        break;
    case A_CURL:
        p.frame = R_OWN0 + (k / 6) % 2, p.dy = -arc(k, 12, 9);
        break;
    case A_NAP:
        p.frame = R_OWN0 + (k / 26) % 2;
        if (left < 12) p.dx = (k & 2) - 1;
        break;
    case A_BLOW:
        p.frame = b->kind == K_BIG || b->kind == K_SWEEP ? R_BIG : R_BLOW;
        p.dx = k < 8 ? slide(k, 2, 8, 27) : slide(k - 8, 4, 27, 8);
        if (b->kind == K_SWEEP) p.dx = k < 8 ? slide(k, 3, 10, 40) : slide(k - 8, 4, 40, 16);
        break;
    case A_OPEN:
        p.frame = R_OPEN0 + (k / 12) % 2, p.dx = left < 6 ? 2 : 6;
        break;
    case A_GLOAT: case A_LAUGH: case A_CHEER:
        p.frame = R_GLOAT0 + (k / 9) % 2, p.dy = -arc(k % 18, 18, 4);
        break;
    case A_DIZZY:
        p.frame = R_DIZZY, p.dx = k < b->dur - 8 ? slide(k, 5, 0, -11) + ((k / 9) & 1) : slide(left, 8, 0, -11);
        p.dy = -arc(k, 8, 5);
        break;
    case A_DOWN:
        p.frame = k < 16 ? R_DIZZY : R_DOWN, p.dx = slide(k, 16, 0, -20), p.dy = -arc(k, 16, 20) - arc(k - 16, 9, 5);
        break;
    default:
        break;
    }
    if (w->phase == PH_ENTER) {                         /* it comes in hopping */
        int e = w->pt < 54 ? w->pt : 54;
        p.dx = -(54 - e) * 5 / 2, p.dy = -arc(e % 18, 18, 9);
        if (e < 54) p.frame = R_GUARD0;
        else if (w->pt < ENTER_T - 14) p.frame = R_GLOAT0 + (w->pt / 9) % 2;
    }
    return p;
}

static int side_x(int s, int dx) { return s ? PLACE_R - dx : PLACE_L + dx; }

static void draw_stars(int x, int y, int t)
{
    static const int8_t round[8][2] = {{16, 0}, {11, 3}, {0, 5}, {-11, 3}, {-16, 0}, {-11, -3}, {0, -5}, {11, -3}};
    for (int k = 0; k < 3; k++) {
        const int8_t *o = round[(t / 4 + k * 8 / 3) & 7];
        spr(SPR_STAR + (o[1] < 0), x - 4 + o[0], y - 4 + o[1], 2, -1, 0);
    }
}

/* what hangs around a boxer: stars, the glints on the gloves drawn back (one for each blow to come), sweat, zeds */
static void draw_around(const world *w, int s, const pose *p, int sx, int sy)
{
    const boxer *b = &w->h[s];
    int x = side_x(s, p->dx) + sx, y = GROUND_Y + p->dy + sy, m = s ? -1 : 1, k = b->t, left = b->dur - k;
    if (b->act == A_DIZZY || (b->act == A_DOWN && k > 14)) draw_stars(x + (b->act == A_DOWN ? 0 : m * 2), y - (b->act == A_DOWN ? 44 : 54), w->t);
    if (b->act == A_TELL && b->kind == K_FEINT) {       /* it cannot keep a straight face */
        spr(SPR_SWEAT, x + m * -10, y - 56 + (k / 3) % 6, 2, -1, 0), spr(SPR_SWEAT, x + m * 16, y - 60 + (k / 3 + 3) % 6, 2, -1, 0);
    } else if (b->act == A_TELL) {
        int n = b->blows - b->blow, big = b->kind == K_SWEEP || b->kind == K_BIG;
        int gx = big ? x - m * 14 : x - m * 23, gy = b->kind == K_SWEEP ? y - 54 : b->kind == K_BIG ? y - 42 : y - 27;
        int f = left > 24 ? 0 : left > LATE_HOP ? 2 : 1;
        for (int i = 0; i < n; i++) spr(SPR_GLINT + (i ? 0 : f), gx - 8 - m * i * 2, gy - 10 - i * 15, 2, -1, 0);
    }
    if (b->act == A_OPEN) spr(SPR_SWEAT, x - m * (12 + (k / 4) % 4), y - 52 + (k / 2) % 10, 2, -1, 0);
    if (b->act == A_NAP)
        for (int i = 0; i < 2; i++) {
            int u = (k + i * 22) % 44;
            spr(SPR_ZED + i, x + m * 8 + u / 5 * m, y - 52 - u / 2, 2, -1, 0);
        }
    /* feet that come down: dust */
    int land = b->act == A_HOP ? (k >= 10 && k < 19 ? k - 10 : k >= HOP_SAFE + 3 ? k - HOP_SAFE - 3 : -1) : b->act == A_DOWN ? k - 15 : -1;
    if (land >= 0 && land < 12) {
        spr(SPR_PUFF + land / 4, x - 22 - land / 2, y - 13, 2, -1, 0);
        spr(SPR_PUFF + land / 4, x + 6 + land / 2, y - 13, 2, -1, RS_SPR_HFLIP);
    }
}

static void draw_effects(const world *w, const pose p[2], int sx, int sy)
{
    const boxer *a = &w->h[0], *b = &w->h[1];
    int hurt = (a->act == A_DIZZY || a->act == A_DOWN) && !((b->act == A_DIZZY || b->act == A_DOWN) && b->t < a->t);
    if (w->blow_t < 11 && w->phase != PH_ENTER) {       /* a blow that lands */
        int x = hurt ? PLACE_L + 12 : PLACE_R - 14, y = GROUND_Y - 38;
        spr(SPR_POW + (w->blow_t > 4), x - 16 + sx, y - 16 + sy, 2, -1, 0);
    }
    for (int s = 0; s < 2; s++) {
        const boxer *h = &w->h[s];
        int x = side_x(s, 0) + (s ? -1 : 1) * 36 + sx;
        if (h->act == A_BOUNCE && h->t < 12) spr(SPR_NEAR + (h->t > 5), x - 8, GROUND_Y - 44 + sy, 2, -1, 0);
        if (h->act == A_HOP && h->late && h->t < 30) {  /* a close call: that kick will pay one more */
            int hx = side_x(s, p[s].dx) + (s ? -1 : 1) * 20;
            spr(SPR_NEAR + (w->t / 5) % 2, hx - 8 + sx, GROUND_Y - 62 + sy, 2, -1, 0);
        }
    }
    if (w->pop_t < 44 && w->pop > 0) {                  /* what it paid */
        int x = side_x(w->pop_side, 0), up = w->pop_t < 12 ? w->pop_t * 2 : 24;
        if (w->pop_t < 36 || w->pop_t & 2) spr(SPR_PAY + (w->pop > 4 ? 3 : w->pop - 1), x - 8, GROUND_Y - 62 - up, 3, -1, 0);
    }
}

/* the joey in the pouch holds up a sign: what to press. It comes up behind its mother's ears */
static void draw_sign(const world *w, int dx, int dy)
{
    if (!w->sign_t || w->players == 2) { sign_age = 0; return; }
    if (sign_age < 100) sign_age++;
    int up = sign_age < 8 ? sign_age * 4 : w->sign_t < 6 ? w->sign_t * 5 : 32;
    int hold = w->hold ? (w->t / 10) & 1 : 0;
    spr(SPR_SIGN + w->sign - 1, PLACE_L - 24 + dx, GROUND_Y - 58 - up + hold * 2 + dy, 2, -1, 0);
}

static void draw_players(const world *w, int sx, int sy)
{
    pose p[2];
    p[0] = player_pose(&w->h[0], w->t);
    p[1] = w->players == 2 ? player_pose(&w->h[1], w->t + 13) : rival_pose(w, w->t);
    draw_effects(w, p, sx, sy);
    for (int s = 0; s < 2; s++) draw_around(w, s, &p[s], sx, sy);
    const boxer *b = &w->h[1];                          /* who strikes is in front */
    int first = b->act == A_BLOW || b->act == A_JAB || b->act == A_KICK || b->act == A_CURL;
    for (int i = 0; i < 2; i++) {
        int s = i ^ first, dx = p[s].dx;
        draw_boxer(s, s && w->players == 1 ? w->who : -1, p[s].frame, side_x(s, dx) + sx, GROUND_Y + p[s].dy + sy, 2);
    }
    draw_sign(w, p[0].dx + sx, p[0].dy + sy);
    for (int s = 0; s < 2; s++) spr(SPR_SHADE, side_x(s, p[s].dx) - 24 + sx, GROUND_Y - 4 + sy, 2, -1, 0);
}

/* thrown in the air for a winner */
static void draw_confetti(int t)
{
    for (int k = 0; k < 18; k++) {
        int u = t - k * 3, top = tall() ? -60 : -8, x0 = 76, x1 = 244;
        if (u < 0) continue;
        int y = top + u * (14 + k % 5 * 3) / 10, x = x0 + (k * 67 + 20) % (x1 - x0) + hu_bob(u + k * 9, 40, 5);
        if (y < GROUND_Y + 10) spr(SPR_CONFETTI + k % 4, x, y, 2, -1, (u / 6 + k) & 1 ? RS_SPR_HFLIP : 0);
    }
}

/* ---- the run's score in the middle, the points of the bout on both sides: the first to six ------------------------------------ */
static void draw_hud(const world *w)
{
    int up = tall(), y = up ? rs_screen_top() + 10 : 10, mid = RS_SCREEN_W / 2, two = w->players == 2;
    int blink = w->blow_t < 36 && (w->blow_t / 5) & 1;
    if (!two) hu_number_at(w->total, mid, y, 0, 3);
    for (int s = 0; s < 2; s++) {
        int d = s ? 1 : -1, out = up ? 68 : two ? 104 : 124;            /* the outer end, from the middle */
        for (int k = 0; k < GOAL; k++) {                                /* they fill towards the middle */
            int on = k < w->h[s].pts && !(blink && k >= w->h[s].pts - w->h[s].got && w->h[!s].act >= A_DIZZY && w->h[!s].act <= A_DOWN);
            spr(SPR_PIP + !on, mid + d * (out - 4 - k * 9) - 4, y + (up ? 22 : 4), 3, -1, 0);
        }
        if (!two) continue;
        spr(SPR_HERO_ICON, mid + d * (up ? out - 8 : out + 10) - 8, y, 3, s, s ? RS_SPR_HFLIP : 0);
        for (int k = 0; k < VS_ROUNDS; k++)                             /* the bouts won */
            spr(SPR_TICK + (k < w->h[s].rounds ? 0 : 2), mid + d * (up ? out - 24 - k * 10 : out - 4 - k * 10) - 4, y + (up ? 4 : 16), 3, -1, 0);
    }
}

/* the ladder: a dot a rival, the beaten ones gold */
static void draw_ladder(int rung, int cx, int y, int t)
{
    for (int k = 0; k < RIVALS; k++) {
        int now = k == rung;
        if (now && (t / 12) & 1) continue;
        spr(SPR_TICK + (k < rung ? 0 : now ? 1 : 2), cx - RIVALS * 5 + k * 10 + 1, y, 3, -1, 0);
    }
}

/* the button that the joey's sign means, when it is time to press it: 1 hop, 2 boop, 0 none. A hop too early comes down again
 * before the blow does, so its button waits for the last frames of the tell */
#define CUE_HOP 28
static int cue(const world *w)
{
    const boxer *b = &w->h[1];
    if (!w->sign_t || w->phase != PH_FIGHT || w->players == 2 || w->h[0].act != A_REST) return 0;
    if (w->sign == SIGN_HOP) return b->act == A_TELL && b->dur - b->t <= CUE_HOP;
    return w->sign == SIGN_BOOP && (b->act == A_TELL || b->act == A_NAP) ? 2 : 0;
}

/* ---- the touch buttons, the first lesson ------------------------------------------------------------------------------------ */
static void draw_pads(const world *w, const view *v)
{
    if (!btn_loaded) {
        hu_touch_load(TOUCH_TILE);
        btn_loaded = 1;
    }
    int now = w->hold ? 0 : cue(w);
    for (int i = 0; i < v->pad.n; i++) {
        hu_button b = v->pad.b[i];
        int x, y;
        if (w->hold && v->pad.boop[i] == (w->sign == SIGN_BOOP)) {      /* this one, now */
            int f = (w->t / 10) & 1;
            spr(SPR_HAND + f, b.x - 4, b.y + 6, 3, -1, 0), spr(SPR_RING + f, b.x - 16, b.y - 56 + f * 2, 3, -1, 0);
            b.fingers = (uint8_t)f;
        }
        if (now == 1 + v->pad.boop[i]) {                                /* a move not known yet: the sign's button calls */
            int f = (w->t / 5) & 1;
            spr(SPR_RING + f, b.x - 16, b.y - 56 + f * 2, 3, -1, 0);
            b.fingers = 1;
        }
        hu_button_icon(&b, &x, &y);
        spr(v->pad.boop[i] ? SPR_ICON_BOOP : SPR_ICON_HOP, x, y, 3, -1, v->couch && x > RS_SCREEN_W / 2 ? RS_SPR_HFLIP : 0);
        hu_button_draw(&b, 0, TOUCH_TILE, 3);
    }
}

/* ---- the UI ---------------------------------------------------------------------------------------------------------- */
static void slot_icon(int p, int cx, int cy, int t, void *user)
{
    (void)user;
    spr(SPR_HERO_ICON, cx - 8, cy - 8 + hu_bob(t + p * 16, 64, 1), 3, p, 0);
}

static int pick_y;                      /* the title's rival line, stage y, for the taps */
static int slot2_x, slot2_y;            /* the second player's place */

/* the title's two: the hero and the rival it meets next, or two friends. A small show of the game: a wind-back and a hop,
 * then a kick. y: their feet */
static void draw_duel(const view *v, int y, int t)
{
    int duo = hu_players() > 1, king = v->rung >= RIVALS ? RIVALS - 1 : v->rung, u = t % 260 - 80;
    boxer a = {A_REST, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
    pose p = {H_IDLE0 + (t / 26) % 2, 0, 0}, q = {duo ? H_IDLE0 + (t / 26 + 1) % 2 : R_GUARD0 + (t / 18) % 2, 0, 0};
    if (!duo && u >= 0) {
        if (u < 46) q.frame = R_ONE, q.dx = -5;
        else if (u < 57) q.frame = R_BLOW, q.dx = 22;
        else if (u < 74) q.frame = R_OPEN0, q.dx = 6;
        else if (u < 118) q.frame = R_DIZZY, q.dx = -9;
        if (u >= 38 && u < 62) a.act = A_HOP, a.t = u - 38 < 26 ? u - 38 : 26;
        else if (u >= 62 && u < 62 + KICK_T) a.act = A_KICK, a.t = u - 62;
        if (a.act) p = player_pose(&a, t);
        if (!tall()) p.dy /= 4;                         /* (the logo is just above) */
        if (u >= 72 && u < 82) spr(SPR_POW + (u > 76), PLACE_R - 30, y - 54, 3, -1, 0);
        if (u >= 74 && u < 118) draw_stars(PLACE_R + 6, y - 54, t);
    }
    int first = u >= 46 && u < 57;
    for (int i = 0; i < 2; i++) {
        int s = i ^ first;
        const pose *o = s ? &q : &p;
        draw_boxer(s, s && !duo ? king : -1, o->frame, side_x(s, o->dx), y + o->dy, 3);
    }
    for (int s = 0; s < 2; s++) spr(SPR_SHADE, side_x(s, s ? q.dx : p.dx) - 24, y - 4, 2, -1, 0);
}

static const char *rung_name(int rung) { return rung >= RIVALS ? "LAP OF HONOUR" : rivals[rung].name; }

static void draw_title(const view *v)
{
    static const char title[] = "KANGAROO ROUNDS";
    int t = v->st_t, solo = hu_players() == 1, narrow = ht_narrow(), feet = tall() ? GROUND_Y : 114, row;
    ht_title tc = {HTR(PLAY), MAX_PLAYERS, HT_ROW_SLOTS, 0, NULL, 1};
    ht_title_out o;
    if (!narrow) {
        if (shown_state != ST_TITLE) hu_logo(title, title_ramps, 2, 1, 0);
        hu_title_draw(t, v->best);
        hu_title_sprites(t, slot_icon, NULL);
        hu_slot_pos(1, &slot2_x, &slot2_y);
        row = 15;
    } else {
        if (shown_state != ST_TITLE) ht_logo(title, title_ramps, 2, HT_ROW_LOGO, 0);
        ht_title_draw(&tc, t, v->best, &o);
        ht_title_sprites(&tc, &o, t, slot_icon, NULL);
        slot2_x = o.slot_cx[1], slot2_y = o.slot_cy;
        row = (o.gap_y1 - 18 - ht_pin_dy(HT_PIN_TITLE)) / 8;
    }
    if (solo && (v->touch || hu_touch())) spr(SPR_PLUS, slot2_x - 8, slot2_y - 8, 3, -1, 0);        /* a friend's place: a tap joins on this phone */
    hu_clear_rows(row, 1);
    pick_y = row * 8 + 4 + (narrow ? ht_pin_dy(HT_PIN_TITLE) : 0);
    if (solo) {
        const char *name = rung_name(v->rung);
        int x = hu_center(name, 0), w = hu_width(name, 0);
        hu_text(x, row, name);
        if (v->rung > 0) hu_text(x - 3, row, HU_ARROW_LEFT);
        if (v->rung < v->reached) hu_text(x + w + 2, row, HU_ARROW_RIGHT);
        else if (v->reached < RIVALS) spr(SPR_LOCK, (x + w + 1) * 8 + 4, pick_y - 4, 3, -1, 0);
        draw_ladder(v->rung, RS_SCREEN_W / 2, pick_y + (narrow ? -16 : 7), t);
    }
    draw_duel(v, feet, t);
}

int draw_title_pick(int x, int y)
{
    int dx = x - slot2_x, dy = y - slot2_y;
    if (dx > -22 && dx < 22 && dy > -13 && dy < 13) return 2;
    if (hu_players() == 1 && y > pick_y - 22 && y < pick_y + 12 && (x < RS_SCREEN_W / 2 - 32 || x > RS_SCREEN_W / 2 + 32))
        return x < RS_SCREEN_W / 2 ? -1 : 1;
    return 0;
}

static void draw_over(const world *w, const view *v, int slide_y)
{
    static const int medals[4] = MEDAL_SCORES;
    int t = v->st_t, first = shown_state != ST_OVER || t == RETRY_LOCK, one = w->players == 1, score[MAX_PLAYERS];
    const char *back = HTR(BACK_TITLE);
    hu_standing rs;
    for (int p = 0; p < MAX_PLAYERS; p++) score[p] = w->h[p].rounds;
    hu_rank(&rs, w->players, score, score);
    int medal = world_beaten(w) ? hu_medal_of(w->total, medals) : 0;
    char note[24];                                      /* why it is over: who won the bout (18 letters at most) */
    snprintf(note, sizeof note, "%s WON %d-%d", rivals[w->who].name, w->h[1].pts, w->h[0].pts);
    if (ht_narrow()) {
        if (first && one) { ht_banner(4, HTR(GAME_OVER)); ht_gameover_panel(v->new_best, note, back); }
        if (first && !one) ht_results_panel(&rs, NULL);
        if (one) ht_gameover_sprites(w->total, v->best, medal, t, slide_y);
        else ht_results_sprites(&rs, t, slide_y);
        ht_retry_line_at(one ? ht_gameover_retry_row(note) : ht_results_retry_row(&rs), t, RETRY_LOCK, back);
    } else {
        if (first && one) { hu_banner(4, HTR(GAME_OVER)); hu_gameover_panel(1, v->new_best, w->total, 0); hu_gameover_note(note); }
        if (first && !one) hu_results_panel(&rs, NULL);
        if (one) { hu_gameover_sprites(1, w->total, 0, v->best, medal, t, slide_y); hu_retry_line(t, RETRY_LOCK, back); }
        else { hu_results_sprites(&rs, t, slide_y); hu_retry_line_at(hu_results_retry_row(&rs), t, RETRY_LOCK, back); }
    }
    for (int i = 0; i < rs.n && !one; i++) {
        int cx, cy;
        if (ht_narrow()) ht_results_icon_pos(&rs, i, &cx, &cy);
        else hu_results_icon_pos(&rs, i, &cx, &cy);
        spr(SPR_HERO_ICON, cx - 8, cy - 8 + slide_y, 3, rs.order[i], 0);
    }
}

void draw_frame(const world *w, const view *v)
{
    int play = v->state == ST_PLAY, sx = hu_shake_x(), sy = hu_shake_y();
    int slide_y = v->state == ST_OVER ? hu_slide_in(v->st_t, 20, 200) : 0;
    int phase = play ? w->phase : -1, rung = v->state == ST_TITLE ? v->rung : w->rung;
    set_light(hu_players() == 2 ? 2 : rung >= RIVALS && play ? w->defence % 4 : light_of(rung));
    /* the audience hops for every blow that lands, and for a winner */
    int joy = w->phase == PH_WON || w->phase == PH_ROUND || w->phase == PH_OVER ? 3 : w->blow_t < 40 ? 2 : 0;
    hop = play && joy ? (w->t / 6) % 2 * joy : 0;
    set_scene(v->state == ST_TITLE);
    look_move(v->state == ST_TITLE);
    ht_pin(play ? HT_PIN_OFF : v->state == ST_TITLE ? HT_PIN_TITLE : HT_PIN_PANEL);
    rs_bg_scroll(RS_BG1, 0, -slide_y);
    rs_bg_scroll(RS_BG2, -sx, -sy);

    if (v->state != shown_state || v->best != shown_best || phase != shown_phase || hu_players() != shown_n) {
        hu_clear();
        shown_state = -1;
    }
    rs_oam_clear();
    if (v->state == ST_TITLE) draw_title(v);
    if (v->state == ST_OVER) draw_over(w, v, slide_y);
    if (phase == PH_ENTER) {                            /* who comes: its name, its rung; the bell */
        int row = tall() ? 5 : 4;
        if (shown_state < 0) {
            char s[20];
            snprintf(s, sizeof s, "ROUND %d", w->round + 1);
            ht_banner(row, w->players == 2 ? s : w->rung >= RIVALS ? rivals[w->who].name : rung_name(w->rung));
        }
        if (w->players == 1) draw_ladder(w->rung, RS_SCREEN_W / 2, row * 8 + 38, w->pt);
    }
    shown_state = v->state;
    shown_best = v->best;
    shown_phase = phase;
    shown_n = hu_players();
    ht_pause(v->paused, 10);
    rs_bg_enable(RS_BG1, !play || phase == PH_ENTER || v->paused);      /* (nothing in it in a bout: the HUD is sprites) */
    if (v->state == ST_TITLE) return;

    if (play) {
        if (phase != PH_ENTER) draw_hud(w);
        if (v->pad.on) draw_pads(w, v);
        if (w->hold && !v->touch) hu_glyph(w->sign == SIGN_BOOP ? HU_BTN_A : HU_BTN_B, PLACE_L - 26, GROUND_Y - 108, (w->t / 14) % 2, 3);
        int ring = phase == PH_ENTER && w->pt >= ENTER_T - 14 ? w->pt - ENTER_T + 14 : phase == PH_FIGHT && w->pt < 22 && w->t < 1200 * SEC ? w->pt + 14 : -1;
        if (ring >= 0) spr(SPR_BELL + (ring / 4) % 2, RS_SCREEN_W / 2 - 12, (tall() ? 88 : 96) - (ring < 6 ? 6 - ring : 0), 3, -1, (ring / 8) & 1 ? RS_SPR_HFLIP : 0);
    }
    if (w->phase == PH_WON || (w->phase == PH_OVER && w->players == 2)) draw_confetti(w->pt);
    draw_players(w, sx, sy);
}

/* ---- save states (main.c) ---- */
/* a state saved on a screen of another size brings that size's maps and tiles: this screen's again, the UI redrawn */
void draw_state_loaded(void)
{
    int shape = ht_shape_reset();
    if (!shape && rs_bg_map_w(RS_BG2) == map_w() && rs_bg_map_h(RS_BG2) == map_h()) return;
    if (shape && tall()) look = look_at(shown_state == ST_TITLE);
    maps_setup();
    title_map = 0;                                      /* (maps_setup drew the ring) */
    shown_state = -1;
}

#define S(v) rs_state_var("draw." #v, &(v), sizeof(v))
void draw_state(void)
{
    S(shown_state); S(shown_best); S(shown_phase); S(shown_light); S(shown_n); S(shown_frame); S(shown_rung);
    S(light_now); S(hop); S(title_map); S(btn_loaded); S(look); S(sign_age); S(pick_y); S(slot2_x); S(slot2_y);
    RS_STATE_RASTER(raster);
}
#undef S
