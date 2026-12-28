/*
 * Panda Plates: video. A little theatre (DESIGN.md "Screen and layers"):
 *   BG1 the UI (the house kit), BG2 the curtain (over the play; window 1 is its opening, its top, the pelmet, is always
 *   there: the score's place), BG3 the painted backcloth, the floor and the audience, the backdrop the sky's gradient;
 *   sprites: the pandas (OBJ 0; players 2-4 OBJ 1, 4, 5), the plates (OBJ 2, blushing OBJ 7), the props (OBJ 6), the kit's.
 * Widescreen: the 320-px stage is centred, more curtain and more audience on both sides. A phone held upright: a zoomed
 * screen of 560 lines, longer poles, the curtain's top and the score at the screen's top, more audience at its bottom.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/pandaplates/LICENSE.
 */
#include "game.h"
#include "assets.h"
#include "house_ui.h"
#define HT_PIN_SLIDES 1          /* the panel slides in once and whole on an upright phone */
#include "house_tall.h"
#include <string.h>

/* the title logo: one 3-shade ramp per word (light, mid, dark) */
static const rs_color title_ramps[2][3] = {
    {RS_RGB8(255, 255, 255), RS_RGB8(226, 232, 244), RS_RGB8(150, 160, 200)},
    {RS_RGB8(255, 240, 150), RS_RGB8(252, 206, 74), RS_RGB8(214, 138, 34)}};
/* the sky behind the backcloth: a phone's top, the 4:3 screen's top, the horizon */
static const uint8_t SKY_HIGH[3] = {22, 40, 72}, SKY_TOP[3] = {38, 72, 108}, SKY_HORIZON[3] = {206, 164, 140};
#define HORIZON_Y   176

#define FLOOR_POLE  194         /* a pole's foot */
#define HEM_Y       200         /* the closed curtain's bottom */
#define AUD_Y       218         /* the audience, from this line (tools/make_art.py) */
#define OPEN_L      32          /* the open curtain's edges, stage x: just past a phone's columns */
#define OPEN_R      288
#define STAR_HINT_AT 40         /* frames a run's first star is there before the hand points at its pole ... */
#define STAR_HINT_T 300         /* ... and how long it does */
#define ABOVE       248         /* a phone held upright: the lines above the 240 of the stage (a multiple of 8) */

static int shown_state = -1, shown_best = -1;
static int open_l, open_r;      /* the curtain's opening (window 1), set by draw_frame for the raster */
static int hop;                 /* the audience jumps by this many lines */
static int side[MAX_PLAYERS];   /* where each panda stands by its pole: eased to -10 / 10 px while it shakes */

static int tall(void) { return rs_screen_height() > RS_SCREEN_H; }
static int pelmet_h(void) { return tall() ? PELMET_TALL : PELMET_H; }

/* the sky's colour on a stage line, with the house dither step (4 lines of 8 a little lighter: no RGB555 bands) */
static rs_color sky(int y)
{
    const uint8_t *to = y < 0 ? SKY_HIGH : SKY_HORIZON;
    int k = y < 0 ? -y * 256 / ABOVE : y < HORIZON_Y ? y * 256 / HORIZON_Y : 256, c[3];
    for (int i = 0; i < 3; i++) c[i] = (SKY_TOP[i] * (256 - k) + to[i] * k) / 256 + ((y & 4) ? (i == 1 ? 2 : 4) : 0);
    return RS_RGB8(c[0], c[1], c[2]);
}

static void raster(int line, void *user)
{
    int top = rs_screen_top();
    (void)user;
    if (ht_narrow() && shown_state == ST_OVER) rs_bg_enable(RS_BG1, ht_pin_line(HT_PIN_PANEL, line));   /* (the panel slides in: once, not twice) */
    rs_pal_set(0, sky(line));
    if (line == top) {
        rs_window(0, 0, 0);                             /* the pelmet: never open */
        rs_bg_scroll(RS_BG3, -hu_shake_x(), -hu_shake_y());
    }
    if (line == top + pelmet_h()) rs_window(0, open_l, open_r);
    if (line == HEM_Y) rs_window(0, rs_screen_left(), rs_screen_right());       /* no curtain under its hem */
    if (line == AUD_Y) rs_bg_scroll(RS_BG3, -hu_shake_x(), hop);
    if (line == rs_screen_bottom() - 3) rs_bg_scroll(RS_BG3, -hu_shake_x(), 0);     /* (the picture ends there: no line of its top under a jump) */
}

/* The maps: 64 tiles wide, 128 on a screen wider than 512 columns (the backcloth's second half mirrored); a tall
 * screen's are 64 rows high (a line is stage y & 511), and need the stage's other tiles (its top, more audience). */
static int map_w(void) { return rs_screen_width() > 512 ? 128 : 64; }

static void maps_setup(void)
{
    int mw = map_w(), mh = tall() ? 64 : 32, top = rs_screen_top();
    rs_bg_setup(RS_BG1, mw, 64, VR_BG1);                /* (64 rows: the panels slide in from under the screen) */
    rs_bg_setup(RS_BG2, mw, mh, VR_BG2);
    rs_bg_setup(RS_BG3, mw, mh, VR_BG3);
    rs_tiles_load(VR_BG3, gm_bg3_tiles, tall() ? gm_bg3_tile_count : STAGE_TILES_43);
    for (int y = 0; y < mh; y++)
        for (int x = 0; x < 64; x++) {
            uint16_t e = tall() || y < 30 ? gm_stage_map[y * 64 + x] : 0;
            rs_bg_put(RS_BG3, x, y, e);
            if (mw > 64) rs_bg_put(RS_BG3, 127 - x, y, (uint16_t)(e ^ RS_MAP_HFLIP));
        }
    for (int y = top; y < HEM_Y; y += 8) {
        int row = y - top < pelmet_h() ? (tall() ? 8 : 4) + (y - top) / 8 : y >= HEM_Y - 24 ? 1 + (y - HEM_Y + 24) / 8 : 0;
        for (int x = 0; x < mw; x++)
            rs_bg_put(RS_BG2, x, (y >> 3) & (mh - 1), (uint16_t)(gm_curtain_map[row * 8 + (x & 7)] | RS_MAP_PRIO));
    }
    for (int l = 0; l < 3; l++) rs_bg_enable(l, 1);
    rs_bg_window(RS_BG2, RS_WIN1);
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
    rs_tiles_load(VR_BG2, gm_bg2_tiles, gm_bg2_tile_count);
    rs_pal_load(RS_PAL_BG(1), gm_stage_pal, 32);
    rs_pal_load(RS_PAL_BG(PAL_CURTAIN), gm_curtain_pal, 16);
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

/* where pole i's plate turns: the poles alternate, so that two plates side by side never touch */
static int pole_top(int i)
{
    int len = (i & 1) ? 120 : 104;
    if (tall()) len += -rs_screen_top() * 136 / ABOVE & ~7;
    return FLOOR_POLE - len;
}

/* +N, gold, rising */
static void points(int n, int cx, int y)
{
    int w = n > 9 ? 3 : 2, x = cx - w * 7 / 2;
    spr(SPR_NUM, x, y, 3, -1, 0);
    if (n > 9) spr(SPR_NUM + 1 + n / 10 % 10, x += 7, y, 3, -1, 0);
    spr(SPR_NUM + 1 + n % 10, x + 7, y, 3, -1, 0);
}

/* 2 to 4 players: the flag on a plate's pole, in the colour of the panda that is out if it breaks */
static void draw_flag(const world *w, int i, int sx, int sy)
{
    const plate *p = &w->pl[i];
    if (w->players < 2 || p->state == PS_EMPTY || p->state == PS_LEAVE) return;
    int up = p->state == PS_ARRIVE ? ARRIVE_T - p->t : 0;       /* hoisted as the plate comes */
    spr(SPR_HERO_FLAG + (w->t / 12 + i) % 2, pole_x(i) + 1 + sx, pole_top(i) + 14 + up + sy, 2, player_pal(p->owner), 0);
}

static void draw_pole(const world *w, int i, int sx, int sy)
{
    static const int wave[8] = {0, 1, 2, 1, 0, -1, -2, -1};
    const plate *p = &w->pl[i];
    int x = pole_x(i) - 4 + sx, y = pole_top(i), left = FLOOR_POLE - y, k = 0;
    int bend = p->shake ? wave[w->t & 7] : 0;
    while (left > 0) {                                  /* three short pieces that bend, then long ones */
        int h = k < 3 ? 16 : left >= 64 ? 64 : left >= 32 ? 32 : left >= 16 ? 16 : 8;
        int off = k == 0 ? bend : k < 3 ? bend / 2 : -bend / 2;
        rs_spr(x + off, y + sy, gm_spr[SPR_POLE].tile + (k == 1 ? 2 : 0), 8, h, gm_spr[SPR_POLE].pal, 2, 0);
        y += h, left -= h, k++;
    }
}

static void draw_dish(const plate *p, int x, int y, int t)
{
    if (p->dish == DISH_STEAMER) spr(SPR_STEAMER, x - 12, y - 24, 2, -1, 0);
    if (p->dish == DISH_SOUP) {
        spr(SPR_SOUP, x - 12, y - 15, 2, -1, 0);
        spr(SPR_STEAM + (t / 12) % 2, x - 4, y - 28, 2, -1, 0);
    }
}

/* the way down of something dropped from behind the pelmet: 0 at t = ARRIVE_T */
static int drop_y(int t)
{
    int h = tall() ? 170 : 90;
    return t >= ARRIVE_T ? 0 : -h + h * t * t / (ARRIVE_T * ARRIVE_T);
}

static void draw_plate(const world *w, int i, int sx, int sy)
{
    static const int8_t tilt[4] = {1, 0, -1, 0};
    static const int8_t svx[6] = {-14, -8, -3, 4, 9, 13}, svy[6] = {18, 26, 31, 29, 24, 20};
    const plate *p = &w->pl[i];
    int x = pole_x(i) + sx, y = pole_top(i) - 1 + sy, t = w->t + i * 5, fl = FLOOR_POLE - 14 + sy;
    if (p->pop_t < 46) {
        int over = p->dish == DISH_STEAMER ? 18 : p->dish ? 10 : 0;     /* clear of what the plate still carries */
        points(p->pop, x, y - 20 - over - p->pop_t / 2);
        if (p->pop_t < 20) {
            hu_sparkle(x - 18, y - 8 - p->pop_t / 3, (p->pop_t / 5) & 1, 3);
            hu_sparkle(x + 12, y - 14 - p->pop_t / 4, (p->pop_t / 5 + 1) & 1, 3);
        }
    }
    switch (p->state) {
    case PS_ARRIVE:
        spr(SPR_PLATE0 + (t / 2) % 4, x - 16, y - 12 + drop_y(p->t), 2, -1, 0);
        break;
    case PS_LEAVE:
        spr(SPR_PLATE0 + (t / 2) % 4, x - 16, y - 12 + drop_y(ARRIVE_T - p->t), 2, -1, 0);
        break;
    case PS_SPIN: {
        static const int8_t step[4] = {3, 7, 5, 3};     /* the wobble's rhythm: it sways, then it rattles */
        int l = w->over_t ? 1 : w->calm ? 0 : plate_level(w, i), f = (t / step[l]) % 4, dx = l * tilt[f];
        if (p->star && (STAR_LIFE - p->star_t > 120 || (p->star_t / 6) & 1))
            spr(SPR_STAR + (w->t / 10) % 2, x - 8, y - (p->dish == DISH_STEAMER ? 42 : 32) + hu_bob(w->t, 48, 2), 2, -1, 0);
        else if (l >= 2 && !w->over_t && !w->calm)
            spr(SPR_BANG + (l == 3), x - 4 + (l == 3 ? (w->t / 2) % 2 : 0),
                y - (p->dish == DISH_STEAMER ? 42 : p->dish ? 34 : 28) - (l == 3 ? (w->t / 4) % 2 : 0), 2, -1, 0);
        if (p->dish) draw_dish(p, x + dx, y + drop_y(p->dish_t), w->t);
        spr(SPR_PLATE0 + l * 4 + f, x - 16 + dx / 2, y - 12, 2, l == 3 && !w->calm && (w->t / 4) % 2 ? PAL_ALERT : -1, 0);
        if (w->calm && !w->over_t && (w->calm > 90 || (w->calm / 6) & 1)) {      /* the star's gift: gold dust on every plate */
            hu_sparkle(x - 17 + (t / 9 % 4) * 9, y - 10 + (t / 9 % 3) * 4, (t / 6) & 1, 2);
            hu_sparkle(x + 13 - (t / 11 % 4) * 9, y - 5 - (t / 11 % 3) * 4, (t / 6 + 1) & 1, 2);
        }
        break;
    }
    case PS_FALL: {
        int k = p->t > FALL_T ? FALL_T : p->t, yy = y + (fl - y) * k * k / (FALL_T * FALL_T);
        if (p->dish) draw_dish(p, x + (i & 1 ? k / 3 : -k / 3), yy + 6, w->t);
        spr(SPR_TUMBLE + (p->t / 4) % 4, x - 16, yy - 16, 2, -1, 0);
        spr(SPR_BANG + 1, x - 4 + p->t / 2 % 2, FLOOR_POLE - 80 - p->t / 4 % 2 + sy, 3, -1, 0);        /* be here, now: it can be caught */
        break;
    }
    case PS_TOSS: {
        int k = TOSS_T - p->t, y0 = FLOOR_POLE - 40;
        spr(SPR_PLATE0 + (t / 2) % 4, x - 16, y - 12 + (y0 - y) * k * k / (TOSS_T * TOSS_T), 2, -1, 0);
        break;
    }
    case PS_BROKEN:
        if (!w->over_t && p->t > WRECK_T - 24 && (p->t & 2)) break;    /* swept away: the show goes on */
        if (p->t >= 8) spr(SPR_WRECK, x - 12, fl + 3, 2, -1, 0);        /* it stays there, an arrow on it: that one */
        if (p->t >= 12) spr(SPR_ARROW, x - 8, fl - 18 + hu_bob(p->t, 24, 3), 3, -1, 0);
        if (p->t < BROKEN_T && (p->t < BROKEN_T - 14 || (p->t & 2)))
            for (int k = 0; k < 6; k++) {
                int dy = svy[k] * p->t / 8 - p->t * p->t * 5 / 64;
                if (dy < 0) dy = 0;
                spr(SPR_SHARD + (k + (dy ? p->t / 4 : 0)) % 4, x - 4 + svx[k] * (p->t < 30 ? p->t : 30) / 9, fl + 6 - dy, 2, -1, 0);
            }
        if (p->t < 12) spr(SPR_PUFF + p->t / 4, x - 4, fl + 2, 2, -1, 0);
        break;
    default:
        break;
    }
}

static int panda_sprite(const panda *h, int t)
{
    switch (h->state) {
    case HS_RUN: return SPR_HERO_RUN + (h->t / 4) % 4;
    case HS_SHAKE: return SPR_HERO_SHAKE + (t / 3) % 2;
    case HS_CHEER: return SPR_HERO_CHEER + (h->t / 6) % 2;
    case HS_DOWN: return h->t < 40 ? SPR_HERO_WORRY + (h->t / 3) % 2 : SPR_HERO_DOWN + (h->t / 24) % 2;
    default: return SPR_HERO_IDLE + (t / 24) % 2;
    }
}

static void draw_pandas(const world *w, int sx, int sy)
{
    for (int k = 0; k < 2 * w->players; k++) {          /* those that are out sit behind the others */
        int p = k % w->players, danger = 0;
        const panda *h = &w->h[p];
        if (h->out != (k >= w->players)) continue;
        for (int i = 0; i < POLES; i++)
            danger |= w->pl[i].owner == p && (w->pl[i].state == PS_FALL || (plate_level(w, i) == 3 && !w->calm));
        int left = w->players > 1 ? p & 1 : h->dir < 0;
        if (h->x < pole_x(1) * Q8_ONE) left = 1;        /* the end poles: always from the stage's side */
        if (h->x > pole_x(POLES - 2) * Q8_ONE) left = 0;
        int want = h->state == HS_SHAKE ? (left ? 10 : -10) : 0;
        side[p] += want > side[p] + 2 ? 3 : want < side[p] - 2 ? -3 : want - side[p];
        int flip = h->state == HS_SHAKE ? left : h->dir < 0, x = (int)(h->x / Q8_ONE) + side[p] + sx;
        if (danger && !w->over_t && !h->out && h->state != HS_CHEER)
            spr(SPR_SWEAT, x + (flip ? 9 : -17), 163 + (w->t / 6 + p) % 4 + sy, 2, -1, 0);
        spr(panda_sprite(h, w->t + p * 11), x - 16, GROUND_Y - 30 + (p & 1) * 2 + sy, 2, player_pal(p), flip ? RS_SPR_HFLIP : 0);
    }
}

/* the flowers of a bravo, thrown from the audience onto the stage */
static void draw_flowers(int t)
{
    if (t >= 130 || (t > 110 && (t & 2))) return;
    for (int k = 0; k < 12; k++) {
        int u = t - k * 3, x0 = 50 + (k * 67) % 220, x1 = 48 + (k * 101) % 224;
        if (u < 0) continue;
        if (u > 44) u = 44;
        int y = 226 + (198 - (k & 3) * 3 - 226) * u / 44 - 120 * u * (44 - u) / (22 * 44);
        spr(SPR_FLOWER + (k & 1), x0 + (x1 - x0) * u / 44 - 4, y - 4, 2, -1, u < 44 && (u / 4) & 1 ? RS_SPR_HFLIP : 0);
    }
}

/* the score, on the curtain's top (which ends at y 24: hence y 7). 2 to 4 players: a row of hats and scores, clear of the
 * screen's corners (a phone held upright: under them, the app's buttons are there) */
static void draw_hud(const world *w)
{
    int n = w->players, y = rs_screen_top() + (!tall() ? 7 : n == 1 ? 14 : 34);
    if (n == 1) {
        hu_number_at(w->h[0].score, RS_SCREEN_W / 2, y, 0, 3);
        return;
    }
    int step = n == 2 ? (tall() ? 116 : 160) : 57;
    for (int p = 0; p < n; p++) {
        int s = w->h[p].score, half = 9 + (s > 999 ? 24 : s > 99 ? 18 : s > 9 ? 12 : 6);
        int cx = RS_SCREEN_W / 2 + (2 * p - n + 1) * step / 2;
        spr(SPR_HERO_ICON, cx - half, y, 3, player_pal(p), w->h[p].out ? RS_SPR_VFLIP : 0);      /* head over heels: out */
        hu_number_at(s, cx - half + 17, y, -1, 3);
    }
}

/* where to press for a pole, without a word: a finger's hand on it, or the pad's next button beside the panda */
static void hint_at(const world *w, int pole, int touch)
{
    int x = pole_x(pole), px = (int)(w->h[0].x / Q8_ONE), d = x - px;
    if (touch) {
        spr(SPR_HAND + (w->t / 16) % 2, x - 4, FLOOR_POLE - 62, 3, -1, 0);
    } else if (d < POLE_DX / 2 && d > -POLE_DX / 2) {
        hu_glyph(HU_BTN_A, px + 18, GROUND_Y - 34, (w->t / 16) % 2, 3);
    } else {
        spr(SPR_ARROW, px - 8, GROUND_Y - 48, 3, -1, 0);
        spr(SPR_DPAD + (w->t / 16) % 2, px + (d > 0 ? 18 : -34), GROUND_Y - 30, 3, -1, d > 0 ? 0 : RS_SPR_HFLIP);
    }
}

/* a run's first star, until the player has silver: that it is taken by shaking its pole, though the plate does not wobble. Only in a
 * calm moment */
static void draw_star_hint(const world *w, int best, int touch)
{
    static const int medals[4] = MEDAL_SCORES;
    int star = -1;
    if (best >= medals[1] || !w->h[0].saves || w->h[0].out || w->over_t || w->t >= STAR_FROM + STAR_EVERY) return;
    for (int i = 0; i < POLES; i++) {
        if (w->pl[i].state == PS_FALL || (w->pl[i].state == PS_SPIN && plate_level(w, i) > 1)) return;
        if (w->pl[i].star && w->pl[i].star_t > STAR_HINT_AT && w->pl[i].star_t < STAR_HINT_AT + STAR_HINT_T) star = i;
    }
    if (star >= 0) hint_at(w, star, touch);
}

/* the first save of a run, shown without a word: an arrow over the slowest plate; where to press */
static void draw_hint(const world *w, int touch)
{
    int low = -1;
    if (w->h[0].saves || w->h[0].out || w->t < CURTAIN_T || w->over_t) return;
    for (int i = 0; i < POLES; i++)                     /* (a falling plate has no spin left: it stays the one) */
        if (w->pl[i].owner == 0 && (w->pl[i].state == PS_SPIN || w->pl[i].state == PS_FALL) && (low < 0 || w->pl[i].spin < w->pl[low].spin)) low = i;
    if (low < 0 || w->pl[low].spin > SPIN_ARM) return;
    spr(SPR_ARROW, pole_x(low) - 8, pole_top(low) - 46 + hu_bob(w->t, 32, 3), 3, -1, 0);
    hint_at(w, low, touch);
}

static void slot_icon(int p, int cx, int cy, int t, void *user)
{
    (void)user;
    spr(SPR_HERO_ICON, cx - 8, cy - 8 + hu_bob(t + p * 16, 64, 1), 3, player_pal(p), 0);
}

/* the title's panda, in front of the curtain: a plate on its hat, one in each hand. y: its feet */
static void draw_mascot(int x, int y, int t)
{
    static const int8_t px[3] = {0, -17, 17}, py[3] = {-62, -44, -44};
    int b = hu_bob(t, 64, 1), pal = gm_spr[SPR_POLE].pal, tile = gm_spr[SPR_POLE].tile + 1;
    for (int k = 0; k < 3; k++) {                       /* now and then one of them wobbles */
        int u = t + k * 37, s = hu_bob(u, 96, 1), l = (t / 96) % 4 == k + 1;
        spr(SPR_PLATE0 + l * 4 + (u / (l ? 7 : 3)) % 4, x + px[k] + s - 16, y + py[k] + b - 12, 3, -1, 0);
        rs_spr(x + px[k] - 4, y + py[k] + b, tile, 8, k ? 24 : 32, pal, 3, 0);
        if (!k) spr(SPR_HERO_CHEER + (t / 32) % 2, x - 16, y - 32 + b, 3, -1, 0);
    }
}

/* ---- the UI ---------------------------------------------------------------------------------------------------------- */
static void draw_title(int t, int best)
{
    static const char title[] = "PANDA PLATES";
    if (!ht_narrow()) {
        if (shown_state != ST_TITLE) hu_logo(title, title_ramps, 2, 3, 0);
        hu_title_draw(t, best);
        hu_title_sprites(t, slot_icon, NULL);
        draw_mascot(RS_SCREEN_W / 2, 140, t);
        return;
    }
    ht_title tc = {HTR(PLAY), MAX_PLAYERS, HT_ROW_SLOTS, 0, NULL, 1};
    ht_title_out o;
    if (shown_state != ST_TITLE) ht_logo(title, title_ramps, 2, HT_ROW_LOGO, 0);
    ht_title_draw(&tc, t, best, &o);
    ht_title_sprites(&tc, &o, t, slot_icon, NULL);
    /* on the stage, before the curtain, under the texts; a tablet is too short for that: beside the credits */
    int feet = AUD_Y - 8, room = feet - (RS_SCREEN_H + ht_pin_dy(HT_PIN_TITLE)) >= 76;
    draw_mascot(ht_mid_x() + (room ? 0 : 106), feet, t);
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
    /* the panda comes out in front of the curtain: proud of a medal, or sorry */
    int to = ht_narrow() ? RS_SCREEN_W / 2 : 40, from = ht_narrow() ? 0 : rs_screen_left() - 20, go = to - from;
    int who = one ? 0 : rs.order[0], x = from + (t * 5 / 2 < go ? t * 5 / 2 : go), y = HEM_Y - 26;
    int id = x < to ? SPR_HERO_RUN + (t / 4) % 4 : !one || medal || new_best ? SPR_HERO_CHEER + (t / 10) % 2 : SPR_HERO_DOWN + (t / 24) % 2;
    spr(id, x - 16, y, 3, player_pal(who), 0);
}

void draw_frame(const world *w, int state, int st_t, int best, int new_best, int paused, int touch)
{
    int play = state == ST_PLAY || state == ST_DEAD, sx = hu_shake_x(), sy = hu_shake_y(), half = 0;
    int slide = state == ST_OVER ? hu_slide_in(st_t, 20, 200) : 0, pin = state == ST_TITLE ? HT_PIN_TITLE : HT_PIN_PANEL;
    int full = (OPEN_R - OPEN_L) / 2;
    if (play) half = w->over_t > CURTAIN_WAIT ? full - hu_ease_inout(w->over_t - CURTAIN_WAIT, CURTAIN_T, full)
                                              : hu_ease_out(w->t, CURTAIN_T, full);
    if (half <= 0) open_l = open_r = 0;
    else open_l = RS_SCREEN_W / 2 - half, open_r = RS_SCREEN_W / 2 + half;
    hop = play && w->bravo_t < 100 ? (w->bravo_t / 5 % 2) * 3 : 0;
    ht_pin(play ? HT_PIN_OFF : pin);                    /* a phone: the title and the panels where every game has them */
    rs_bg_scroll(RS_BG1, 0, -slide);
    rs_bg_enable(RS_BG1, 1);                            /* (raster) */
    rs_bg_scroll(RS_BG2, 0, -sy);

    if ((play ? ST_PLAY : state) != shown_state || best != shown_best) {
        hu_clear();
        shown_state = -1;
    }
    rs_oam_clear();
    if (state == ST_TITLE) draw_title(st_t, best);
    if (state == ST_OVER) draw_over(w, st_t, best, new_best, slide);
    shown_state = play ? ST_PLAY : state;
    shown_best = best;
    ht_pause(paused, 13);
    if (!play) return;

    draw_hud(w);
    draw_hint(w, touch);
    draw_star_hint(w, best, touch);
    if (half > 0) {                                     /* the curtain's gold edges */
        for (int y = rs_screen_top() + pelmet_h(), k = 0; y < HEM_Y; y += 64, k++) {
            int left = HEM_Y - y, h = left < 64 ? left & ~7 : 64;
            const gm_sprite_def *d = &gm_spr[SPR_TRIM];
            rs_spr(open_l - 5, y, d->tile, 8, h, d->pal, 3, 0);
            rs_spr(open_r - 3, y, d->tile, 8, h, d->pal, 3, RS_SPR_HFLIP);
        }
        draw_flowers(w->bravo_t);
        draw_pandas(w, sx, sy);
        for (int i = 0; i < POLES; i++) draw_plate(w, i, sx, sy);
        for (int i = 0; i < POLES; i++) draw_flag(w, i, sx, sy);
        for (int i = 0; i < POLES; i++) draw_pole(w, i, sx, sy);
    }
}

/* ---- save states (main.c) ---- */
/* a state saved on a screen of another size brings that size's maps and tiles: this screen's again, the UI redrawn */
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
    S(shown_state); S(shown_best); S(open_l); S(open_r); S(hop); S(side);
    RS_STATE_RASTER(raster);
}
#undef S
