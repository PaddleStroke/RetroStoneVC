/*
 * Tapir Trail: the bosses. The first world's, the old burdock: a dry burr as big as a boulder.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/tapirtrail/LICENSE.
 *
 * It rolls from wall to wall, quicker and then hopping as it loses its thorns. What the whole world has taught beats it: a
 * seed from the pod, planted in the arena, lifts the tapir out of its way; it runs into the stalk, breaks it and sits
 * dizzy, and the tapir falls on its soft crown. After the first time the crash throws it back a way: the tapir must go after it.
 * The others, each beaten by what its world has taught: the old caltrop (2) swims in a basin that can be drained; old Moonseed (3) opens
 * by night; the old cone (4) trips on ground walked green; the Drought (5) by a stalk, by water, by a vine. All go through the same
 * states (game.h) and lose three rounds. No SDK call: part of the rules (world.c).
 */
#include "game.h"
#include <stdlib.h>
#include <string.h>

#define PX(v) ((int)((v) >> 8))

static int left_wall(const level *l) { return (l->w - ARENA_W + 1) * CELL + BOSS_R; }
static int right_wall(const level *l) { return (l->w - 1) * CELL - BOSS_R; }

static int first_ground(const level *l, int x, int y) { while (y < l->h * CELL && world_cell(l, x / CELL, y / CELL) != C_GROUND) y += CELL; return y / CELL * CELL; }

void boss_start(world *w, const level *l)
{
    boss *b = &w->b;
    memset(b, 0, sizeof *b);
    b->x = l->boss_at.x * SUB, b->y = l->boss_at.y * SUB;
    b->hp = BOSS_HP;
    b->dir = -1;
    if (l->boss == 2 && l->npools) w->filled |= 1, w->water[0] = l->pool_hi[0], b->a = 1;
    if (l->boss == 3) b->a = (int16_t)first_ground(l, l->boss_at.x, l->boss_at.y);
}

static void go(boss *b, int st) { b->st = (uint8_t)st, b->t = 0; }

/* the grown stalk it touches: 1 + the plant, 0 none */
static int stalk_hit(const world *w, const level *l, int x)
{
    for (int i = 0; i < l->nmounds; i++)
        if (w->plants[i].type == SEED_STALK && w->plants[i].h > 24 && abs(l->mound[i].cx * CELL + CELL / 2 - x) < BOSS_R - 5) return i + 1;
    return 0;
}

static void burdock_step(world *w, const level *l, int in)
{
    boss *b = &w->b;
    hero *h = &w->h;
    int hx = PX(h->x) + HERO_W / 2, hy = PX(h->y) + HERO_H, x = PX(b->x), floor = l->boss_at.y;
    if (b->flash) b->flash--;
    b->t++;
    switch (b->st) {
    case B_SLEEP:
        if (hx > (l->w - ARENA_W + 2) * CELL && hy > floor - 40) {
            go(b, B_WAKE);
            world_event(w, EV_BOSS_WAKE, x, floor - BOSS_R, 0);
        }
        return;                                                 /* asleep: it hurts nobody */
    case B_WAKE:
        if (b->t >= BOSS_WAKE_T) go(b, B_READY);
        return;
    case B_READY:                                               /* it shivers, then it comes */
        if (b->t >= (b->hp == 3 ? 60 : 44)) {
            go(b, B_ROLL);
            b->dir = (int8_t)(x > (left_wall(l) + right_wall(l)) / 2 ? -1 : 1);
            b->vx = b->vy = 0;
            world_event(w, EV_BOSS_ROLL, x, floor, 0);
        }
        break;
    case B_ROLL: {
        static const int16_t top[4] = {0, 500, 640, 480};       /* by what is left of it */
        int v = abs(b->vx) + 14;
        if (v > top[b->hp]) v = top[b->hp];
        b->vx = (int16_t)(b->dir * v);
        b->x += b->vx;
        if (b->hp == 1) {                                       /* at the end it hops along */
            b->y += b->vy, b->vy = (int16_t)(b->vy + GRAV_HELD);
            if (b->vy >= 0 && PX(b->y) >= floor) {
                b->y = floor * SUB, b->vy = -760;
                world_event(w, EV_LAND, PX(b->x), floor, 2);
            }
        }
        b->turn = (int16_t)((b->turn + b->vx / 32 + 4096) & 4095);
        x = PX(b->x);
        int p = stalk_hit(w, l, x);
        if (p) {
            w->plants[p - 1] = (plant){0, 0, 0, 0};
            b->y = floor * SUB;
            b->vx = (int16_t)(b->hp == 3 ? 0 : -b->dir * (b->hp == 2 ? 900 : 1200));       /* later it is thrown back: go after it */
            b->vy = 0;
            go(b, B_DIZZY);
            world_event(w, EV_BOSS_CRASH, l->mound[p - 1].cx * CELL + CELL / 2, floor, p - 1);
        } else if ((b->dir < 0 && x <= left_wall(l)) || (b->dir > 0 && x >= right_wall(l))) {
            b->x = (b->dir < 0 ? left_wall(l) : right_wall(l)) * SUB;
            b->y = floor * SUB;
            b->rolls++;
            world_event(w, EV_BOSS_TURN, x, floor, 0);
            if (b->hp == 2 && (b->rolls & 1)) b->dir = (int8_t)-b->dir, b->vx = (int16_t)(b->dir * 260);    /* there and back at once */
            else go(b, B_READY);
        }
        break;
    }
    case B_DIZZY:
        b->x += b->vx, b->vx = (int16_t)(b->vx - b->vx / 24);
        if (PX(b->x) < left_wall(l)) b->x = left_wall(l) * SUB, b->vx = 0;
        if (PX(b->x) > right_wall(l)) b->x = right_wall(l) * SUB, b->vx = 0;
        if (b->t >= BOSS_DIZZY_T) go(b, B_READY);
        break;
    case B_HIT:                                                 /* it flies back to the wall farther from the tapir */
        if (b->t == 1) b->vx = (int16_t)(((hx > (left_wall(l) + right_wall(l)) / 2 ? left_wall(l) : right_wall(l)) - x) * SUB / BOSS_HIT_T);
        b->x += b->vx;
        b->y = (floor - (int)(b->t * (BOSS_HIT_T - b->t)) / 24) * SUB;
        b->turn = (int16_t)((b->turn + b->vx / 32 + 4096) & 4095);
        if (b->t >= BOSS_HIT_T) b->y = floor * SUB, b->rolls = 0, go(b, B_READY);
        return;
    case B_OVER:
        if (b->t >= BOSS_OVER_T && h->ground && !w->goal_t) {
            w->goal_t = 1;
            world_event(w, EV_GOAL, hx, hy, 1);
        }
        return;
    default: return;
    }
    if (h->dead_t || w->goal_t) return;
    int by = PX(b->y) - BOSS_R, dx = hx - PX(b->x), dy = hy - HERO_H / 2 - by;
    if (b->st == B_DIZZY) {                                     /* its crown: a stomp; its sides hurt no more */
        if (h->vy > 0 && !h->ground && abs(dx) < BOSS_R + 6 && hy >= by - BOSS_R && hy < by + 4) {
            h->vy = in & IN_JUMP ? -STOMP_HIGH : -STOMP_V;
            h->rising = 0;
            b->hp--;
            b->flash = 24;
            world_event(w, EV_BOSS_HIT, PX(b->x), by - BOSS_R, b->hp);
            go(b, b->hp ? B_HIT : B_OVER);
            if (!b->hp) {
                memset(w->pellets, 0, sizeof w->pellets);
                world_event(w, EV_BOSS_OVER, PX(b->x), by, 0);
            }
        }
        return;
    }
    if (b->st == B_READY && b->t < 24) return;                  /* it comes round: time to get away */
    int r = BOSS_TOUCH + 6;
    if (dx * dx + dy * dy < r * r) hero_hurt(w, PX(b->x));
}

/* ---- what the later ones share ---------------------------------------------------------------------------------------------------------- */
static int hero_x(const world *w) { return PX(w->h.x) + HERO_W / 2; }
static int hero_y(const world *w) { return PX(w->h.y) + HERO_H; }
static int middle(const level *l) { return (l->w - ARENA_W / 2) * CELL; }

/* it sleeps until the tapir is well inside, wakes, then is ready; 1: nothing else to do now */
static int waking(world *w, const level *l)
{
    boss *b = &w->b;
    if (b->st == B_SLEEP) {
        if (hero_x(w) > (l->w - ARENA_W + 2) * CELL) go(b, B_WAKE), world_event(w, EV_BOSS_WAKE, PX(b->x), PX(b->y) - BOSS_R, 0);
        return 1;
    }
    if (b->st == B_WAKE) {
        if (b->t >= BOSS_WAKE_T) go(b, B_READY);
        return 1;
    }
    if (b->st == B_OVER) {
        if (b->t >= BOSS_OVER_T && (w->h.ground || w->h.swim) && !w->goal_t) w->goal_t = 1, world_event(w, EV_GOAL, hero_x(w), hero_y(w), 1);
        return 1;
    }
    return 0;
}

/* it is soft: does the tapir fall on its crown? half: half its width; tall: its height */
static void crown(world *w, int in, int half, int tall)
{
    boss *b = &w->b;
    hero *h = &w->h;
    int top = PX(b->y) - tall, hy = hero_y(w);
    if (h->dead_t || h->vy <= 0 || h->ground || h->safe_t > HURT_SAFE - 45 ||      /* (thrown up by a hit is no stomp) */
         abs(hero_x(w) - PX(b->x)) >= half + 6 || hy < top || hy > top + 24) return;
    h->vy = in & IN_JUMP ? -STOMP_HIGH : -STOMP_V;
    h->rising = 0;
    b->hp--;
    b->flash = 24;
    world_event(w, EV_BOSS_HIT, PX(b->x), top, b->hp);
    go(b, b->hp ? B_HIT : B_OVER);
    if (!b->hp) memset(w->pellets, 0, sizeof w->pellets), world_event(w, EV_BOSS_OVER, PX(b->x), top + 16, 0);
}

static void touch(world *w, int half, int tall)
{
    boss *b = &w->b;
    int x = hero_x(w), y = hero_y(w), by = PX(b->y);
    if (w->h.dead_t || w->goal_t) return;
    if (abs(x - PX(b->x)) < half + HERO_W / 2 - 2 && y > by - tall + 3 && y - HERO_H < by - 3) hero_hurt(w, PX(b->x));
}

static void drop_pellet(world *w, int x, int y, int vx, int vy)
{
    for (int k = 0; k < MAX_PELLETS; k++)
        if (!w->pellets[k].t) {
            w->pellets[k] = (shot){x * SUB, y * SUB, (int16_t)vx, (int16_t)vy, 200};
            return;
        }
}

/* ---- 2: the old caltrop --------------------------------------------------------------------------------------------------------------- */
/* b->a: the spring that works, the one farther from the tapir: 0 the left one, 1 the right one */
int boss_spring(const world *w, const level *l, int i) { return l->boss == 2 ? i == w->b.a && w->filled : l->boss == 5 ? w->b.hp == 2 && w->b.st == B_READY && !(w->filled & 1) : 1; }

static void other_spring(world *w, const level *l)      /* the one farther from the tapir; seen and heard when it changes */
{
    int a = hero_x(w) < middle(l);
    if (a != w->b.a && a < l->nsprings) world_event(w, EV_DIVE, l->spring[a].x, l->spring[a].y - 8, 1);
    w->b.a = (int16_t)a;
}

static void caltrop_step(world *w, const level *l, int in)
{
    static const int16_t top[4] = {0, 640, 540, 420};
    boss *b = &w->b;
    int x0 = 0, x1 = 0, full = w->water[0] == l->pool_hi[0], cy = l->pool_hi[0] / CELL + 1, bottom = l->pool_lo[0] / CELL * CELL;
    for (int x = l->w - ARENA_W; x < l->w; x++) if (l->pool[cy][x]) { if (!x0) x0 = x * CELL + 34; x1 = x * CELL + CELL - 34; }
    if (waking(w, l)) { if (b->st != B_OVER) b->y = (w->water[0] + 30) * SUB; return; }
    if (b->st == B_READY || b->st == B_ROLL) {
        int y = w->water[0] + 30;
        if (!(w->filled & 1)) {                                 /* the water goes, and it with it */
            b->vx = 0, b->t = 0;
            b->st = B_READY;
            if (y >= bottom) {
                b->y = bottom * SUB;
                go(b, B_DIZZY);
                world_event(w, EV_BOSS_CRASH, PX(b->x), bottom, 0);
                return;
            }
            b->y = y * SUB;
            touch(w, 25, 34);
            return;
        }
        if (b->st == B_READY) {
            b->y = (y + (b->t / 12 & 1)) * SUB;
            b->dir = (int8_t)(PX(b->x) > (x0 + x1) / 2 ? -1 : 1);
            if (!full) b->t = 0;
            if (b->t >= (b->hp == 3 ? 80 : b->hp == 2 ? 60 : 46)) go(b, B_ROLL), b->vx = 0, b->vy = -700, world_event(w, EV_BOSS_ROLL, PX(b->x), y, 0);
        } else {
            int v = abs(b->vx) + 12;
            b->vx = (int16_t)(b->dir * (v > top[b->hp] ? top[b->hp] : v));
            b->x += b->vx;
            if (b->hp == 1) {                                   /* at the end in leaps */
                b->y += b->vy, b->vy = (int16_t)(b->vy + 30);
                if (b->vy > 0 && PX(b->y) >= y) b->y = y * SUB, b->vy = -760, world_event(w, EV_DIVE, PX(b->x), y - 20, 1);
            } else {
                b->y = (y + (b->t / 6 & 1)) * SUB;
            }
            if ((b->dir < 0 && PX(b->x) <= x0) || (b->dir > 0 && PX(b->x) >= x1)) {
                b->x = (b->dir < 0 ? x0 : x1) * SUB;
                b->y = y * SUB;
                world_event(w, EV_BOSS_TURN, PX(b->x), y, 0);
                if (b->hp == 2 && !(b->rolls++ & 1)) b->dir = (int8_t)-b->dir, b->vx = 0;
                else go(b, B_READY);
            }
        }
        touch(w, 25, 34);
    } else if (b->st == B_DIZZY) {
        if (b->t >= 260) {
            w->filled |= 1;
            other_spring(w, l);
            go(b, B_READY);
        }
        crown(w, in, 28, 30);
    } else if (b->st == B_HIT) {                                /* the water comes back; it swims off, away from the tapir */
        int to = hero_x(w) > middle(l) ? x0 : x1, d = to - PX(b->x);
        w->filled |= 1;
        b->y = (w->water[0] + 30 < bottom ? w->water[0] + 30 : bottom) * SUB;
        b->x += (d > 2 ? 2 : d < -2 ? -2 : 0) * SUB;
        b->dir = (int8_t)(d < 0 ? -1 : 1);
        if (full && b->t > BOSS_HIT_T) other_spring(w, l), b->rolls = 0, go(b, B_READY);
    }
}

/* ---- 3: old Moonseed --------------------------------------------------------------------------------------------------------------------- */
/* b->a: the ground's line; b->b: where it swoops to; b->rolls: swoops this night */
static void moonseed_step(world *w, const level *l, int in)
{
    static const int16_t fast[4] = {0, 1000, 880, 760};
    boss *b = &w->b;
    int hx = hero_x(w), x = PX(b->x), y = PX(b->y), home = l->boss_at.y, lo = (l->w - ARENA_W + 1) * CELL + 24, hi = (l->w - 1) * CELL - 24;
    if (waking(w, l)) { if (b->st == B_OVER && y < b->a) b->y += 2 * SUB; return; }
    switch (b->st) {
    case B_READY: {                                             /* by day: shut, above the tapir, it lets seeds fall */
        int per = b->hp == 3 ? 130 : b->hp == 2 ? 108 : 88, k = b->t % per;
        if (y > home) b->y -= SUB;
        if (w->night) { go(b, B_ROLL), b->rolls = 0; world_event(w, EV_BOSS_ROLL, x, y, 0); break; }
        if (k < per - 30) b->x += hx > x + 3 ? 210 : hx < x - 3 ? -210 : 0;
        else if (k == per - 1) {
            for (int i = 0; i < 4 - b->hp; i++) drop_pellet(w, x, y - 6, (i & 1 ? 150 : -150) * ((i + 1) / 2) + (b->hp == 2 ? 75 : 0), 0);
            world_event(w, EV_SPIT, x, y, 0);
        }
        if (PX(b->x) < lo) b->x = lo * SUB;
        if (PX(b->x) > hi) b->x = hi * SUB;
        break;
    }
    case B_ROLL:                                                /* by night: open. It looks, then swoops there; a few times, then it does not come up again */
        if (!w->night) { go(b, B_READY); break; }
        if (b->t < 50) {
            if (y > home) b->y -= 2 * SUB;
            if (b->t == 34) b->b = (int16_t)(hx < lo ? lo : hx > hi ? hi : hx);
            if (b->t == 49) {
                int n = (b->a - y) * SUB / fast[b->hp];
                b->vy = fast[b->hp], b->vx = (int16_t)((b->b - x) * SUB / (n > 0 ? n : 1));
                b->dir = (int8_t)(b->vx < 0 ? -1 : 1);
                world_event(w, EV_SWOOP, x, y, 2);
            }
        } else if (b->vy > 0) {
            b->x += b->vx, b->y += b->vy;
            if (PX(b->y) >= b->a) {
                b->y = b->a * SUB;
                world_event(w, EV_BOSS_CRASH, PX(b->x), b->a, 0);
                if (++b->rolls >= 4 - b->hp) go(b, B_DIZZY);
                else b->vy = -420, b->vx = (int16_t)(b->vx / 3);
            }
        } else {
            b->x += b->vx, b->y += b->vy;
            if (PX(b->x) < lo) b->x = lo * SUB;
            if (PX(b->x) > hi) b->x = hi * SUB;
            if (PX(b->y) <= home) b->t = 14, b->vx = b->vy = 0;
        }
        break;
    case B_DIZZY:
        if (b->t >= 180) b->rolls = 0, go(b, w->night ? B_ROLL : B_READY), b->vy = 0;
        crown(w, in, 22, 38);
        return;
    case B_HIT:                                                 /* it shuts, and the day is back */
        w->night = 0;
        if (y > home) b->y -= 2 * SUB;
        else if (b->t >= BOSS_HIT_T) go(b, B_READY);
        return;
    default: return;
    }
    if (b->st == B_READY && b->t < 24) return;
    touch(w, 18, 40);
}

/* ---- 4: the old cone ---------------------------------------------------------------------------------------------------------------------- */
/* b->a: the column it slid over last; b->b: green ones in this slide */
static void cone_step(world *w, const level *l, int in)
{
    static const int16_t top[4] = {0, 880, 760, 620};
    boss *b = &w->b;
    int floor = l->boss_at.y, x = PX(b->x), lo = left_wall(l) + 2, hi = right_wall(l) - 2;
    if (waking(w, l)) return;
    switch (b->st) {
    case B_READY:
        b->dir = (int8_t)(x > (lo + hi) / 2 ? -1 : 1);
        if (b->t >= (b->hp == 3 ? 84 : b->hp == 2 ? 68 : 56)) go(b, B_ROLL), b->vx = 0, b->b = 0, b->a = (int16_t)(x / CELL), world_event(w, EV_BOSS_ROLL, x, floor, 0);
        break;
    case B_ROLL: {
        int v = abs(b->vx) + 22, cx, cy = floor / CELL;
        b->vx = (int16_t)(b->dir * (v > top[b->hp] ? top[b->hp] : v));
        b->x += b->vx;
        x = PX(b->x), cx = x / CELL;
        if (cx != b->a) {
            int n = l->top[cy][cx];
            b->a = (int16_t)cx;
            if (n && (w->thaw[(n - 1) >> 3] >> ((n - 1) & 7) & 1)) {        /* grass: it stumbles */
                b->b++;
                b->vx = (int16_t)(b->vx * 7 / 8);
                world_event(w, EV_THORN_BLOOM, x, floor - 30, b->b);      /* one more blossom each time: it gets weaker */
                if (b->b >= (b->hp == 3 ? 4 : b->hp == 2 ? 6 : 8)) {
                    b->vx = 0;
                    go(b, B_DIZZY);
                    world_event(w, EV_BOSS_CRASH, x, floor, 0);
                    return;
                }
            }
        }
        if ((b->dir < 0 && x <= lo) || (b->dir > 0 && x >= hi)) {
            b->x = (b->dir < 0 ? lo : hi) * SUB;
            world_event(w, EV_BOSS_TURN, x, floor, 0);
            go(b, B_READY);
        }
        break;
    }
    case B_DIZZY:
        if (b->t >= 200) go(b, B_READY);
        crown(w, in, 20, 40);
        return;
    case B_HIT:                                                 /* back to a wall, and all is frost again */
        if (b->t == 1) b->vx = (int16_t)(((hero_x(w) > (lo + hi) / 2 ? lo : hi) - x) * SUB / BOSS_HIT_T);
        b->x += b->vx;
        b->y = (floor - (int)(b->t * (BOSS_HIT_T - b->t)) / 24) * SUB;
        if (b->t >= BOSS_HIT_T) {
            b->y = floor * SUB;
            memset(w->thaw, 0, sizeof w->thaw);
            world_event(w, EV_BOSS_TURN, PX(b->x), floor, 9);
            go(b, B_READY);
        }
        return;
    default: return;
    }
    if (b->st == B_READY && b->t < 24) return;
    touch(w, 18, b->st == B_ROLL ? 28 : 40);
}

/* ---- 5: the Drought ----------------------------------------------------------------------------------------------------------------------- */
/* b->a: where its root comes up (px), b->turn: how long since; b->rolls: shut again in this round (nothing) */
static void drought_step(world *w, const level *l, int in)
{
    boss *b = &w->b;
    hero *h = &w->h;
    int home = l->boss_at.y, x = PX(b->x), y = PX(b->y), hx = hero_x(w), hit = 0;
    /* only the gift of this round is there */
    for (int i = 0; i < l->npods; i++)
        if (l->pod[i].x > (l->w - ARENA_W) * CELL && l->pod_type[i] != (b->hp == 3 ? SEED_STALK : b->hp == 1 ? SEED_VINE : SEED_NONE)) w->pod_t[i] = 2;
    if (waking(w, l)) { b->turn = 0; return; }
    /* its roots: a tip that trembles, then a spike */
    if (b->st == B_READY) {
        int per = b->hp == 3 ? 150 : b->hp == 2 ? 130 : 116;
        if (++b->turn >= per) b->turn = 0;
        if (b->turn == 40 && (hero_y(w) < first_ground(l, x, home) - 8 && h->ground)) b->turn = 0;        /* it does not reach the ledges */
        if (b->turn == 40) b->a = (int16_t)hx, world_event(w, EV_CRUMBLE, hx, first_ground(l, hx, hero_y(w) - 8), 0);
        if (b->turn == 84) world_event(w, EV_BOSS_TURN, b->a, first_ground(l, b->a, home), 0);
        if (b->hp < 3 && b->turn == 20) {                       /* it spits, too */
            int d = hx - x;
            drop_pellet(w, x, y - 20, d > 0 ? 330 : -330, -500);
            if (b->hp == 1) drop_pellet(w, x, y - 20, d > 0 ? 190 : -190, -640);
            world_event(w, EV_SPIT, x, y - 20, 0);
        }
        if (b->turn >= 84 && b->turn < 118 && !h->dead_t && !w->goal_t) {
            int fl = first_ground(l, b->a, (l->h - 6) * CELL);
            if (abs(hx - b->a) < 13 && hero_y(w) > fl - 42) hero_hurt(w, b->a);
        }
    } else {
        b->turn = 0;
    }
    switch (b->st) {
    case B_READY:
        b->y = (home + (b->t / 24 & 1)) * SUB;
        if (b->hp == 3) {                                       /* a stalk grows into it */
            for (int i = 0; i < l->nmounds; i++)
                if (w->plants[i].type == SEED_STALK && l->mound[i].cy * CELL + CELL - w->plants[i].h < y + 18 && abs(l->mound[i].cx * CELL + 8 - x) < 30) hit = i + 1;
        } else if (b->hp == 2) {                                /* the water reaches it */
            hit = l->npools && w->water[0] < y - 14;
        } else {                                                /* a vine takes hold of it */
            for (int i = 0; i < l->nmounds; i++) {
                int tip = l->mound[i].cx * CELL + 8 + w->plants[i].dir * w->plants[i].h, at = l->mound[i].cy * CELL + CELL;
                if (w->plants[i].type == SEED_VINE && abs(tip - x) < 26 && at < y && at > y - 60) hit = i + 1, w->plants[i].still = 1;
            }
        }
        if (hit) {
            if (b->hp == 3) w->plants[hit - 1] = (plant){0, 0, 0, 0};
            memset(w->pellets, 0, sizeof w->pellets);
            go(b, B_DIZZY);
            world_event(w, EV_BOSS_CRASH, x, y, 0);
            return;
        }
        touch(w, 22, 46);
        break;
    case B_DIZZY:
        if (b->hp == 3) {                                       /* it falls to the ground */
            int fl = first_ground(l, x, y - 8);
            if (y < fl) b->y += (b->t * 24 > 900 ? 900 : b->t * 24);
            if (PX(b->y) >= fl) b->y = fl * SUB;
        } else if (b->hp == 2) {
            b->y = (w->water[0] + 26 + (b->t / 20 & 1)) * SUB;
        }
        if (b->t >= 420) {
            w->filled = 0;
            for (int i = 0; i < l->nmounds; i++) if (w->plants[i].type == SEED_VINE) w->plants[i] = (plant){0, 0, 0, 0};
            go(b, B_HIT);
        }
        if (b->st == B_DIZZY) crown(w, in, 26, 42);
        break;
    case B_HIT:                                                 /* up again, the water goes */
        w->filled = 0;
        if (PX(b->y) > home) b->y -= 2 * SUB;
        else if (PX(b->y) < home) b->y += SUB;
        if (b->t >= BOSS_HIT_T && abs(PX(b->y) - home) <= 2 && (!l->npools || w->water[0] == l->pool_lo[0])) go(b, B_READY);
        break;
    default: break;
    }
}

void boss_step(world *w, const level *l, int in)
{
    boss *b = &w->b;
    if (l->boss < 2) { burdock_step(w, l, in); return; }
    if (b->flash) b->flash--;
    b->t++;
    if (l->boss == 2) caltrop_step(w, l, in);
    else if (l->boss == 3) moonseed_step(w, l, in);
    else if (l->boss == 4) cone_step(w, l, in);
    else drought_step(w, l, in);
}
