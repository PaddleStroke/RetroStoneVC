/*
 * The house kit's touch controls: one stick and one round button, the same size and look in every game that needs them.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 *
 * The look of Seal Shove, Fishy Feast and Ladybug Laps, measured there: the stick shows where the finger goes down (a
 * 46-px ring, a 16-px knob, full speed after 26 px), the button is a round see-through blue disc of radius 22 in the
 * bottom right corner of what the phone shows, a 16x16 icon of the game's on it, 1 px lower while pressed.
 * Header-only (static inline) like house_tall.h: a game that does not include it does not change by a byte.
 * For a game that reads the fingers itself (rs_game.touch_native). Player 1, up to RS_TOUCH_MAX fingers.
 *
 * Input (once per update, in play):
 *     unsigned taken = 0;                                          // the fingers that went down on something, this frame
 *     hu_button_corner(&T.jump, HU_BUTTON_DX, HU_BUTTON_DY);       // where it is on this screen
 *     if (hu_button_update(&T.jump, 0, &taken)) ...                // 1 on the frame a finger goes down on it
 *     hu_stick_update(&T.stick, hu_touch_left(), hu_touch_mid(), &taken);
 *     hu_stick_vec(&T.stick, &dx, &dy);                            // -256 .. 256, or hu_stick_pull for directions
 * The buttons first, then the stick: a finger belongs to what it went down on until it is lifted. When the fingers must
 * not play (a pause, a new run, the panel): hu_stick_drop, hu_button_drop; they count again once put down anew.
 * State: only the two structs, which the game owns and registers (rs_state_var). A load forgets the fingers, as the SDK does.
 *
 * Picture: hu_touch_load(tile) once after hu_init (HU_TOUCH_TILES sprite tiles from `tile`, counted from the OBJ base as
 * hu_config.obj_tile; the kit's sprite palette, whose free entry 15 becomes the blue). Then, front to back: the icon at
 * hu_button_icon, hu_button_draw, hu_stick_draw. They only read the structs.
 * Positions: fingers in screen pixels, everything drawn in stage pixels, upright and landscape alike.
 */
#ifndef HOUSE_TOUCH_H
#define HOUSE_TOUCH_H

#include <stdint.h>
#include "house_ui.h"

#define HU_STICK_REACH   26     /* px of drag for full speed; the knob stops there */
#define HU_STICK_DEAD    3      /* px: below this nothing moves (hu_stick_vec: slow at first, so a small one is enough) */
#define HU_STICK_DEAD_DIR 7     /* px: for a game that walks at full speed at once: a resting thumb must not (hu_stick_pull) */
#define HU_STICK_FOLLOW  32     /* px: past this the centre follows the finger, so that turning back answers at once */
#define HU_BUTTON_R      22
#define HU_BUTTON_SLOP   8      /* px around the button that still press it */
#define HU_BUTTON_DX     36     /* its centre from the right edge ... */
#define HU_BUTTON_DY     36     /* ... and the bottom of what the phone shows */

typedef struct hu_stick {
    int16_t x0, y0, x, y;       /* the centre, the finger (screen px) */
    uint8_t finger, pad_;       /* 1 + the finger's slot, 0: nobody holds it */
} hu_stick;
typedef struct hu_button {
    int16_t x, y;               /* the centre (stage px) */
    uint8_t r, fingers;         /* the radius; the fingers on it, a bit each */
} hu_button;

/* ---- where (what the phone shows: a zoomed upright picture is cut at its sides) -------------------------------------- */
/* screen px: the columns shown, their middle (the stick's zone) */
static inline int hu_touch_left(void) { return rs_screen_visible_x0(); }
static inline int hu_touch_right(void) { return rs_screen_visible_x1(); }
static inline int hu_touch_mid(void) { return (rs_screen_visible_x0() + rs_screen_visible_x1()) / 2; }
/* the button's centre in stage px (a second one, a game's own place: the thumb must reach it) */
static inline void hu_button_at(hu_button *b, int x, int y)
{
    b->x = (int16_t)x;
    b->y = (int16_t)y;
    b->r = HU_BUTTON_R;
}
/* ... dx, dy from the bottom right corner (a second button: 52 px further; between two, the one updated first wins) */
static inline void hu_button_corner(hu_button *b, int dx, int dy)
{
    hu_button_at(b, rs_screen_visible_x1() - rs_screen_origin_x() - dx, rs_screen_bottom() - dy);
}

/* ---- input ------------------------------------------------------------------------------------------------------------- */
static inline int hu_touch_sqrt(int v)
{
    int r = 0;
    for (int b = 1 << 12; b; b >>= 1) if ((r + b) * (r + b) <= v) r += b;
    return r;
}
static inline void hu_stick_drop(hu_stick *s) { s->finger = 0; }
static inline void hu_button_drop(hu_button *b) { b->fingers = 0; }
static inline int  hu_button_down(const hu_button *b) { return b->fingers != 0; }

/* wide 1: a finger anywhere on the right half presses it (one main button: the thumb need not look for it; after the
 * others' updates). Returns 1 on a frame a finger goes down on it. */
static inline int hu_button_update(hu_button *b, int wide, unsigned *taken)
{
    int hit = 0;
    for (int i = 0; i < RS_TOUCH_MAX; i++) {
        const rs_touch_point *t = rs_touch(i);
        unsigned bit = 1u << i;
        if (!t || !t->down || t->pressed) b->fingers &= (uint8_t)~bit;      /* (pressed: another finger in the same slot) */
        if (!t || !t->down || !t->pressed || (*taken & bit)) continue;
        int dx = t->x0 - rs_screen_origin_x() - b->x, dy = t->y0 - rs_screen_origin_y() - b->y, r = b->r + HU_BUTTON_SLOP;
        if (dx * dx + dy * dy > r * r && !(wide && t->x0 >= hu_touch_mid())) continue;
        b->fingers |= (uint8_t)bit;
        *taken |= bit;
        hit = 1;
    }
    return hit;
}

/* a finger that goes down in the screen columns x0 .. x1 - 1 holds the stick, if nobody does; returns 1 while held */
static inline int hu_stick_update(hu_stick *s, int x0, int x1, unsigned *taken)
{
    const rs_touch_point *t = s->finger ? rs_touch(s->finger - 1) : NULL;
    if (!t || !t->down || t->pressed) s->finger = 0;
    for (int i = 0; i < RS_TOUCH_MAX && !s->finger; i++) {
        t = rs_touch(i);
        if (!t || !t->down || !t->pressed || (*taken & 1u << i) || t->x0 < x0 || t->x0 >= x1) continue;
        s->finger = (uint8_t)(i + 1);
        s->x0 = t->x0;
        s->y0 = t->y0;
        *taken |= 1u << i;
    }
    if (!s->finger) return 0;
    t = rs_touch(s->finger - 1);
    s->x = t->x;
    s->y = t->y;
    int dx = s->x - s->x0, dy = s->y - s->y0, d = hu_touch_sqrt(dx * dx + dy * dy);
    if (d > HU_STICK_FOLLOW) {
        s->x0 = (int16_t)(s->x0 + dx * (d - HU_STICK_FOLLOW) / d);
        s->y0 = (int16_t)(s->y0 + dy * (d - HU_STICK_FOLLOW) / d);
    }
    return 1;
}

/* how far the finger is from the centre: px, and the length; 0 when nobody holds it */
static inline int hu_stick_pull(const hu_stick *s, int *dx, int *dy)
{
    *dx = s->finger ? s->x - s->x0 : 0;
    *dy = s->finger ? s->y - s->y0 : 0;
    return hu_touch_sqrt(*dx * *dx + *dy * *dy);
}
/* the speed asked for: a vector of length 0 (up to HU_STICK_DEAD) .. 256 (from HU_STICK_REACH); returns the length */
static inline int hu_stick_vec(const hu_stick *s, int *dx, int *dy)
{
    int d = hu_stick_pull(s, dx, dy);
    int k = d <= HU_STICK_DEAD ? 0 : d >= HU_STICK_REACH ? 256 : (d - HU_STICK_DEAD) * 256 / (HU_STICK_REACH - HU_STICK_DEAD);
    *dx = k ? *dx * k / d : 0;
    *dy = k ? *dy * k / d : 0;
    return k;
}

/* ---- picture ------------------------------------------------------------------------------------------------------------ */
enum { HU_TOUCH_RING = 0, HU_TOUCH_KNOB = 9, HU_TOUCH_DISC = 13, HU_TOUCH_TILES = 40 };   /* (a disc: up, pressed, off) */
#define HU_TOUCH_BLUE    RS_RGB8(96, 120, 184)

static inline void hu_touch_load(int tile)
{
    /* the kit's sprite palette: outline, white, light blue, grey, cream; the blue in the entry the kit leaves free */
    enum { OUT = 1, WHITE = 2, LIGHT = 3, GREY = 6, CREAM = 12, BLUE = 15 };
    int first = hu_cfg()->obj_vram + tile;
    rs_pal_set(RS_PAL_OBJ(hu_cfg()->obj_pal) + BLUE, HU_TOUCH_BLUE);
    for (int pic = 0; pic < 5; pic++) {                     /* the ring, the knob, the three discs; round ones: a quarter */
        int knob = pic == 1, n = knob ? 2 : 3, at = first + (pic == 0 ? HU_TOUCH_RING : knob ? HU_TOUCH_KNOB : HU_TOUCH_DISC + (pic - 2) * 9);
        for (int k = 0; k < n * n; k++) {
            uint8_t px[64];
            for (int i = 0; i < 64; i++) {
                int x = k % n * 8 + i % 8, y = k / n * 8 + i / 8, c = knob ? 15 : 47, v = 0;
                int ex = 2 * x - c, ey = 2 * y - c, d = ex * ex + ey * ey;      /* twice the distance to the centre, squared */
                if (knob) {
                    int lit = ex + ey;
                    if (d <= 156) v = lit < -8 ? WHITE : lit < 6 ? CREAM : lit < 13 ? LIGHT : BLUE;
                    else if (d <= 210) v = OUT;
                } else if (d > 44 * 44) {
                    v = d <= 46 * 46 ? OUT : 0;
                } else if (d > 40 * 40) {
                    v = pic == 4 ? GREY : CREAM;
                } else if (pic == 0) {
                    v = (x + y) % 4 == 0 ? BLUE : 0;                            /* a few dots: the game shows through */
                } else if (pic == 3) {
                    v = LIGHT;
                } else {
                    v = (x + y) % 2 == 0 ? pic == 4 ? GREY : BLUE : 0;
                }
                px[i] = (uint8_t)v;
            }
            rs_tiles_load8(at + k, px, 1);
        }
    }
}

static inline void hu_touch_quarters(int tile, int x, int y, int prio)
{
    for (int k = 0; k < 4; k++)
        rs_spr(x - (k & 1 ? 0 : 24), y - (k & 2 ? 0 : 24), tile, 24, 24, hu_cfg()->obj_pal, prio,
               (k & 1 ? RS_SPR_HFLIP : 0) | (k & 2 ? RS_SPR_VFLIP : 0));
}
/* a stick at stage x, y with its knob pulled by dx, dy: for a hint that shows the first move (hu_stick_draw otherwise) */
static inline void hu_stick_show(int tile, int x, int y, int dx, int dy, int prio)
{
    int d = hu_touch_sqrt(dx * dx + dy * dy);
    if (d > HU_STICK_REACH) dx = dx * HU_STICK_REACH / d, dy = dy * HU_STICK_REACH / d;
    rs_spr(x + dx - 8, y + dy - 8, tile + HU_TOUCH_KNOB, 16, 16, hu_cfg()->obj_pal, prio, 0);
    hu_touch_quarters(tile + HU_TOUCH_RING, x, y, prio);
}
/* the stick under the finger; nothing while nobody holds it */
static inline void hu_stick_draw(const hu_stick *s, int tile, int prio)
{
    if (s->finger) hu_stick_show(tile, s->x0 - rs_screen_origin_x(), s->y0 - rs_screen_origin_y(), s->x - s->x0, s->y - s->y0, prio);
}
/* the top left of the button's 16x16 icon: the game draws it, in its own palette, before the button */
static inline void hu_button_icon(const hu_button *b, int *x, int *y)
{
    *x = b->x - 8;
    *y = b->y - 8 + hu_button_down(b);
}
/* off: grey, for a move that is not there yet (it can still be pressed: the game decides) */
static inline void hu_button_draw(const hu_button *b, int off, int tile, int prio)
{
    int down = hu_button_down(b);
    hu_touch_quarters(tile + HU_TOUCH_DISC + (down ? 9 : off ? 18 : 0), b->x, b->y + down, prio);
}

#endif
