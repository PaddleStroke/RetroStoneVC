/*
 * Tapir Trail: the camera and the touch controls.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/tapirtrail/LICENSE.
 *
 * The camera. The tapir runs with most of the window before it: at 42 % of the width when it goes right, 58 % when it goes
 * left (a phone held upright: 36 / 64). It changes sides only after 40 px the other way, and slides over: small steps back
 * and forth leave it still. Up and down it follows the ground the tapir stands on, not its jumps, unless the tapir nears an
 * edge of the window.
 *
 * The thumbs. The left half of the screen runs: the first touch goes to the side of the drawn pad it lands on, and from
 * there the thumb's turning point follows it, PAD_LEAD px behind: sliding back a little turns the tapir round, wherever the
 * thumb has wandered to. The right half jumps for as long as it is held. With the water, a second button lies by the jump's.
 */
#include "game.h"
#include "rs.h"
#include <stdlib.h>
#include <string.h>

static int tall(void) { return rs_screen_height() > RS_SCREEN_H; }
int view_x0(void) { return tall() ? rs_screen_visible_x0() : 0; }
int view_x1(void) { return tall() ? rs_screen_visible_x1() : rs_screen_width(); }
int view_h(int play) { return rs_screen_height() - (tall() && play ? DECK_H : 0); }

static int32_t lead(int side)
{
    int w = view_x1() - view_x0(), k = tall() ? 36 : 42;
    return (int32_t)(view_x0() + w * (side > 0 ? k : 100 - k) / 100) * SUB;
}
static int32_t feet_at(int h) { return (int32_t)(h * (tall() ? 71 : 63) / 100) * SUB; }

static void clamp(view *v, const level *l, int play)
{
    int h = view_h(play);
    int32_t lo = -view_x0() * SUB, hi = (l->w * CELL - view_x1()) * SUB;
    if (l->boss) hi += CELL * SUB;                              /* room for the tapir on the arena's last ledge */
    if (hi < lo) lo = hi = (l->w * CELL - view_x0() - view_x1()) / 2 * SUB;
    if (v->x < lo) v->x = lo;
    if (v->x > hi) v->x = hi;
    int32_t bottom = (l->h * CELL - h) * SUB;                   /* a tall window shows more ground under the level */
    if (!tall() && v->y > bottom) v->y = bottom;
    if (tall() && v->y > bottom + 128 * SUB) v->y = bottom + 128 * SUB;
}

void view_at(view *v, const level *l, int x, int feet, int snap, int play)
{
    int32_t tx = x * SUB - (int32_t)(view_x0() + view_x1()) / 2 * SUB, ty = feet * SUB - feet_at(view_h(play));
    if (snap) v->x = tx, v->y = ty;
    v->x += (tx - v->x) / 12;
    v->y += (ty - v->y) / 12;
    clamp(v, l, play);
}

void view_start(view *v, const level *l, const world *w)
{
    memset(v, 0, sizeof *v);
    v->side = 1;
    v->off = lead(1);
    v->mark = w->h.x;
    v->ty = w->h.y + HERO_H * SUB - feet_at(view_h(1));
    v->x = w->h.x + HERO_W / 2 * SUB - v->off;
    v->y = v->ty;
    clamp(v, l, 1);
}

void view_step(view *v, const level *l, const world *w)
{
    const hero *h = &w->h;
    if (h->dead_t) return;                                      /* it looks on, still */
    int32_t x = h->x + HERO_W / 2 * SUB, feet = h->y + HERO_H * SUB;
    if ((x - v->mark) * v->side > 0) v->mark = x;               /* the farthest it went this way */
    else if (abs((int)(x - v->mark)) > 40 * SUB) v->side = (int8_t)-v->side, v->mark = x;
    int32_t to = l->boss && w->b.st ? 0 : lead(v->side), d = to - v->off, s = d / 28;
    int32_t top = (h->vx < 0 ? -h->vx : h->vx) / 2 + 90;        /* it slides over only as fast as the tapir makes up for */
    if (s > top) s = top;
    if (s < -top) s = -top;
    if (l->boss && w->b.st) {                                   /* the boss: the arena, whole */
        int32_t ax = (l->w * CELL - ARENA_W * CELL / 2) * SUB - (int32_t)(view_x0() + view_x1()) / 2 * SUB;
        int32_t ax0 = (l->w - ARENA_W) * CELL * SUB - view_x0() * SUB;
        if (view_x1() - view_x0() < ARENA_W * CELL) ax = x - (int32_t)(view_x0() + view_x1()) / 2 * SUB;       /* a narrow window follows */
        if (view_x1() - view_x0() < ARENA_W * CELL && ax < ax0) ax = ax0;
        d = (ax - v->x) / 16;
        v->x += d > 4 * SUB ? 4 * SUB : d < -4 * SUB ? -4 * SUB : d;
    } else {
        v->off += s;
        int32_t was = v->x;
        v->x = x - v->off;
        if (v->x - was > 12 * SUB) v->x = was + 12 * SUB;       /* (after a start again far off) */
        if (was - v->x > 12 * SUB) v->x = was - 12 * SUB;
    }
    int hh = view_h(1);
    if (h->ground || h->ride) v->ty = feet - feet_at(hh);
    if (feet - v->y < hh * 34 / 100 * SUB) v->ty = feet - hh * 40 / 100 * SUB;
    if (feet - v->y > hh * 80 / 100 * SUB && h->vy > 0) v->ty = feet - hh * 62 / 100 * SUB;
    d = (v->ty - v->y) / 10;
    v->y += d > 6 * SUB ? 6 * SUB : d < -6 * SUB ? -6 * SUB : d;
    if (feet - v->y > hh * 86 / 100 * SUB) v->y = feet - hh * 86 / 100 * SUB;
    if (feet - v->y < 44 * SUB) v->y = feet - 44 * SUB;
    clamp(v, l, 1);
}

/* ---- the thumbs -------------------------------------------------------------------------------------------------------------------- */
void touch_places(int *pad_x, int *pad_y, int *jump_x, int *jump_y, int *act_x, int *act_y)
{
    int h = rs_screen_height(), x0 = view_x0(), x1 = view_x1();
    if (tall()) {
        *pad_y = h - DECK_H / 2 + 6;
        *pad_x = x0 + 62;
        *jump_x = x1 - 40;
        *jump_y = *pad_y + 12;
        *act_x = x1 - 84;
        *act_y = *pad_y - 40;
    } else {
        *pad_y = h - 32;
        *pad_x = 64;
        *jump_x = x1 - 38;
        *jump_y = h - 36;
        *act_x = x1 - 92;
        *act_y = h - 32;
    }
}

int touch_step(touchpad *t, int water)
{
    int px, py, jx, jy, ax, ay, in = 0, mid = (view_x0() + view_x1()) / 2, held = 0;
    touch_places(&px, &py, &jx, &jy, &ax, &ay);
    (void)py, (void)jx, (void)jy;
    int was = t->jump, gap = 0;
    t->jump = t->act = 0;
    if (t->slot > 0) {
        const rs_touch_point *p = rs_touch(t->slot - 1);
        if (!p || !p->down || p->pressed) t->slot = 0;
    }
    for (int i = 0; i < RS_TOUCH_MAX; i++) {
        const rs_touch_point *p = rs_touch(i);
        if (!p || !p->down) continue;
        t->seen = 1;
        if (p->x0 < mid) {
            if (!t->slot || p->pressed) {                       /* the newest thumb runs, to the side of the pad it came down on */
                t->slot = (int8_t)(i + 1);
                t->pivot = (int16_t)(p->x > px ? p->x - PAD_LEAD : p->x + PAD_LEAD);        /* a drift of a few px turns nothing round */
            }
            if (t->slot != i + 1) continue;
            held = 1;
            if (p->x > t->pivot + PAD_LEAD) t->pivot = (int16_t)(p->x - PAD_LEAD);
            if (p->x < t->pivot - PAD_LEAD) t->pivot = (int16_t)(p->x + PAD_LEAD);
            if (p->x > t->pivot + 1) t->dir = 1;
            if (p->x < t->pivot - 1) t->dir = -1;
        } else if (water && (p->x0 - ax) * (p->x0 - ax) + (p->y0 - ay) * (p->y0 - ay) < 30 * 30) {
            t->act = 1;
        } else if (p->pressed || t->jslot == i + 1) {           /* the newest touch jumps: a palm that rests there blocks nothing */
            if (p->pressed && was && t->jslot != i + 1) gap = 1;
            t->jslot = (int8_t)(i + 1);
            t->jump = 1;
        }
    }
    if (!held) t->dir = 0;
    if (t->dir) in |= t->dir > 0 ? IN_RIGHT : IN_LEFT;
    if (gap) t->jump = 0;                                       /* a new press on an old one: let go for a frame */
    if (t->jump) in |= IN_JUMP;
    if (t->act) in |= IN_ACT;
    return in;
}
