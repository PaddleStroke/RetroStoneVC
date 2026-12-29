/*
 * Ember Puck: the match and the table's physics (puckduel.h). No SDL.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "games/puckduel.h"

#define DT (1.0f / PD_HZ)
#define HAND_MAX 60.0f                          /* a mallet goes no further than this in a step */
#define HIT_MAX 3600.0f                         /* the fastest a mallet counts in a hit */
#define E_MALLET 0.82f                          /* the bounces */
#define E_WALL 0.86f
#define E_BUMPER 0.15f                          /* a shot that hits one comes back slow: time to meet it */
#define DRAG 0.16f                              /* the air's: a part of the speed lost each second */
#define HILL 560.0f
#define BREATH 260.0f                           /* the rim's air: a slow puck by a wall drifts off it */
#define RIM 64.0f
#define TOUCH (PD_MALLET + PD_PUCK)

static float clamp(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }

uint32_t pd_rand(pd_pos *p)                     /* xorshift */
{
    uint32_t x = p->rng ? p->rng : 0x9e3779b9u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    return p->rng = x;
}

static pd_event *tell(pd_game *g, int kind, int who, float x, float y)
{
    if (g->nev == PD_EVENTS) memmove(g->ev, g->ev + 1, (PD_EVENTS - 1) * sizeof g->ev[0]), g->nev--;
    pd_event *e = &g->ev[g->nev++];
    memset(e, 0, sizeof *e);
    e->kind = kind;
    e->who = who;
    e->at = g->tick;
    e->x = x;
    e->y = y;
    return e;
}

float pd_goal_x(const pd_pos *p, int seat)
{
    if (p->table != PD_SLIDING) return PD_W / 2;
    int per = (int)(PD_SLIDE_S * PD_HZ);
    float s = PD_SLIDE * sinf(6.2831853f * (float)(p->clock % per) / (float)per);
    return PD_W / 2 + (seat ? -s : s);
}

int pd_bumper(int table, int i, float *x, float *y)
{
    if (table != PD_BUMPERS || i < 0 || i > 1) return 0;
    *x = PD_W / 2 + (i ? 255.0f : -255.0f);
    *y = PD_H / 2;
    return 1;
}

float pd_slope(float y)                         /* flat on the crest and before the goals */
{
    float d = y - PD_H / 2, a = fabsf(d);
    float k = a < 60 ? a / 60 : a > 460 ? clamp(1 - (a - 460) / 120, 0, 1) : 1;
    return d < 0 ? -k : k;
}

float pd_vmax(const pd_pos *p) { return 2600.0f + 170.0f * (float)p->heat; }

/* ---- the match --------------------------------------------------------------------------------------------------- */
static void face_off(pd_game *g)                /* the puck at rest before the player who serves */
{
    pd_pos *p = &g->p;
    p->px = PD_W / 2;
    p->py = PD_H / 2 + (p->serve ? -390.0f : 390.0f);
    p->pvx = p->pvy = 0;
    p->last_hit = -1;
    p->heat = 0;
    p->side = p->serve;
    p->side_t = 0;
}

void pd_new(pd_game *g, int table, uint32_t seed, unsigned bots)
{
    void (*brain)(pd_game *, int) = g->brain;
    memset(g, 0, sizeof *g);
    g->brain = brain;
    g->hit_at[0] = g->hit_at[1] = -100;
    pd_pos *p = &g->p;
    p->table = table < 0 || table >= PD_TABLES ? 0 : table;
    p->rng = seed * 2654435761u + 77;
    for (int k = 0; k < 4; k++) pd_rand(p);
    p->scorer = -1;
    /* one person: they serve; else either */
    p->serve = (bots & 3) == 1 ? 1 : (bots & 3) == 2 ? 0 : (int)(pd_rand(p) >> 9 & 1);
    for (int s = 0; s < 2; s++) {
        p->m[s].x = p->m[s].tx = PD_W / 2;
        p->m[s].y = p->m[s].ty = s ? 190 : PD_H - 190;
        p->b[s].level = PD_PERSON;
    }
    face_off(g);
}

void pd_hand(pd_game *g, int seat, float x, float y)
{
    pd_mallet *m = &g->p.m[seat & 1];
    if (g->p.b[seat & 1].level != PD_PERSON) return;
    m->tx = clamp(x, -500, PD_W + 500);
    m->ty = clamp(y, -500, PD_H + 500);
    m->held = 1;
}

void pd_lift(pd_game *g, int seat)
{
    pd_mallet *m = &g->p.m[seat & 1];
    if (g->p.b[seat & 1].level != PD_PERSON) return;
    m->held = 0;
    m->tx = m->x;
    m->ty = m->y;
}

void pd_pause(pd_game *g)
{
    pd_pos *p = &g->p;
    if (p->phase == PD_OVER) return;
    if (p->phase == PD_SCORED) face_off(g);
    if (p->phase == PD_HOP) {                   /* landed */
        p->side = p->py > PD_H / 2 ? 0 : 1;
        p->side_t = 0;
    }
    p->phase = PD_READY;
    p->timer = 0;
    for (int s = 0; s < 2; s++) {
        pd_lift(g, s);
        p->m[s].vx = p->m[s].vy = 0;
    }
}

/* ---- the physics ------------------------------------------------------------------------------------------------- */
/* a mallet's centre kept on its half, off the walls, the corners and the bumpers */
static void fence(const pd_pos *p, int s, float *x, float *y)
{
    float r = PD_MALLET, lo = s ? r : PD_H / 2 + r, hi = s ? PD_H / 2 - r : PD_H - r;
    for (int k = 0; k < 2; k++) {
        float bx, by;
        for (int i = 0; pd_bumper(p->table, i, &bx, &by); i++) {
            float dx = *x - bx, dy = *y - by, d = hypotf(dx, dy), least = r + PD_BUMPER;
            if (d >= least) continue;
            if (d < 1) dx = 0, dy = s ? -1 : 1, d = 1;
            *x = bx + dx / d * least;
            *y = by + dy / d * least;
        }
        *x = clamp(*x, r, PD_W - r);
        *y = clamp(*y, lo, hi);
        float cx = clamp(*x, PD_CORNER, PD_W - PD_CORNER), cy = clamp(*y, PD_CORNER, PD_H - PD_CORNER);
        float dx = *x - cx, dy = *y - cy, d = hypotf(dx, dy);
        if (dx != 0 && dy != 0 && d > PD_CORNER - r) {
            *x = cx + dx / d * (PD_CORNER - r);
            *y = cy + dy / d * (PD_CORNER - r);
        }
    }
}

/* the puck bounced off something still, (nx, ny) from it to the puck: the speed it came in at (0: leaving) */
static float bounce(pd_pos *p, float nx, float ny, float e)
{
    float v = p->pvx * nx + p->pvy * ny;
    if (v >= 0) return 0;
    p->pvx -= (1 + e) * v * nx;
    p->pvy -= (1 + e) * v * ny;
    return -v;
}

static void wall_hit(pd_game *g, float nx, float ny, float in)
{
    if (in < 60) return;
    pd_event *e = tell(g, PD_E_WALL, -1, g->p.px - nx * PD_PUCK, g->p.py - ny * PD_PUCK);
    e->nx = nx, e->ny = ny;
    e->force = in;
}

/* the walls, the corners, the goals' posts, the bumpers. 1: it had to be moved */
static int walls(pd_game *g)
{
    pd_pos *p = &g->p;
    float r = PD_PUCK, in;
    int moved = 0;
    for (int s = 0; s < 2; s++) {               /* a goal's mouth: open between its posts */
        float gx = pd_goal_x(p, s), off = p->px - gx, y = s ? p->py : PD_H - p->py;   /* y: from that wall */
        if (y >= r || fabsf(off) >= PD_GOAL + r) continue;
        float out = s ? 1 : -1;                 /* the way back to the table */
        if (fabsf(off) < PD_GOAL && y > -r) {   /* in the mouth: a post, near enough */
            float dx = fabsf(off) - PD_GOAL, d = hypotf(dx, y > 0 ? y : 0);
            if (d < r) {
                float nx = (off < 0 ? -1 : 1) * dx / (d > 0.01f ? d : 0.01f), ny = y > 0 && d > 0.01f ? out * y / d : 0;
                if (y <= 0) nx = off < 0 ? 1 : -1;
                p->px += nx * (r - d);
                p->py += ny * (r - d);
                in = bounce(p, nx, ny, E_WALL);
                wall_hit(g, nx, ny, in);
                moved = 1;
            }
        }
        if (fabsf(p->px - gx) < PD_GOAL) return moved;   /* no wall behind it */
    }
    float cx = clamp(p->px, PD_CORNER, PD_W - PD_CORNER), cy = clamp(p->py, PD_CORNER, PD_H - PD_CORNER);
    float dx = p->px - cx, dy = p->py - cy, d = hypotf(dx, dy);
    if (dx != 0 && dy != 0) {
        if (d > PD_CORNER - r) {
            float nx = -dx / d, ny = -dy / d;
            p->px = cx - nx * (PD_CORNER - r);
            p->py = cy - ny * (PD_CORNER - r);
            in = bounce(p, nx, ny, E_WALL);
            wall_hit(g, nx, ny, in);
            moved = 1;
        }
    } else {
        float nx = p->px < r ? 1 : p->px > PD_W - r ? -1 : 0, ny = p->py < r ? 1 : p->py > PD_H - r ? -1 : 0;
        if (nx != 0) {
            p->px = nx > 0 ? r : PD_W - r;
            wall_hit(g, nx, 0, bounce(p, nx, 0, E_WALL));
            moved = 1;
        }
        if (ny != 0) {
            p->py = ny > 0 ? r : PD_H - r;
            wall_hit(g, 0, ny, bounce(p, 0, ny, E_WALL));
            moved = 1;
        }
    }
    float bx, by;
    for (int i = 0; pd_bumper(p->table, i, &bx, &by); i++) {
        dx = p->px - bx, dy = p->py - by, d = hypotf(dx, dy);
        if (d >= r + PD_BUMPER) continue;
        if (d < 1) dx = 1, dy = 0, d = 1;
        float nx = dx / d, ny = dy / d;
        p->px = bx + nx * (r + PD_BUMPER);
        p->py = by + ny * (r + PD_BUMPER);
        in = bounce(p, nx, ny, E_BUMPER);
        moved = 1;
        if (in <= 0) continue;
        float kick = 240;                       /* it takes the sting out of a shot, and gives a slow puck life */
        p->pvx += nx * kick;
        p->pvy += ny * kick;
        pd_event *e = tell(g, PD_E_BUMP, i, bx + nx * PD_BUMPER, by + ny * PD_BUMPER);
        e->nx = nx, e->ny = ny;
        e->force = in + kick;
    }
    return moved;
}

/* the mallets against the puck: it leaves each at its bounce plus the mallet's own speed. 1: it had to be moved */
static int mallets(pd_game *g)
{
    pd_pos *p = &g->p;
    int moved = 0;
    for (int s = 0; s < 2; s++) {
        const pd_mallet *m = &p->m[s];
        float dx = p->px - m->x, dy = p->py - m->y, d = hypotf(dx, dy);
        if (d >= TOUCH) continue;
        if (d < 0.01f) dx = 0, dy = s ? 1 : -1, d = 1;
        float nx = dx / d, ny = dy / d;
        p->px = m->x + nx * TOUCH;
        p->py = m->y + ny * TOUCH;
        moved = 1;
        float mv = hypotf(m->vx, m->vy), k = mv > HIT_MAX ? HIT_MAX / mv : 1;
        float v = (p->pvx - k * m->vx) * nx + (p->pvy - k * m->vy) * ny;
        if (v >= 0) continue;
        p->pvx -= (1 + E_MALLET) * v * nx;
        p->pvy -= (1 + E_MALLET) * v * ny;
        if (p->last_hit != s && -v > 150) {     /* it changed hands: hotter */
            if (p->last_hit >= 0 && p->heat < PD_HEAT) p->heat++;
            if (p->heat > p->best) p->best = p->heat;
            p->last_hit = s;
        }
        if (-v < 60 || g->tick - g->hit_at[s] < 14) continue;   /* (pushed along, pinched: told once) */
        g->hit_at[s] = g->tick;
        pd_event *e = tell(g, PD_E_HIT, s, m->x + nx * PD_MALLET, m->y + ny * PD_MALLET);
        e->nx = nx, e->ny = ny;
        e->force = -v;
    }
    return moved;
}

static int apart(const pd_pos *p)               /* the puck clear of both mallets */
{
    for (int s = 0; s < 2; s++)
        if (hypotf(p->px - p->m[s].x, p->py - p->m[s].y) < TOUCH - 0.6f) return 0;
    return 1;
}

static int in_table(const pd_pos *p)            /* and on the table (or in a goal's mouth) */
{
    if (p->px < PD_PUCK - 0.6f || p->px > PD_W - PD_PUCK + 0.6f) return 0;
    for (int s = 0; s < 2; s++)
        if ((s ? p->py : PD_H - p->py) < PD_PUCK - 0.6f && fabsf(p->px - pd_goal_x(p, s)) >= PD_GOAL) return 0;
    return 1;
}

/* a step's motion, in parts; the puck: 0 not there (a goal is cheered), 1 in play, 2 lying still, not to be moved */
static void move(pd_game *g, int puck)
{
    pd_pos *p = &g->p;
    float gx[2], gy[2], far = puck == 1 ? hypotf(p->pvx, p->pvy) * DT : 0;
    float ox[2] = {p->m[0].x, p->m[1].x}, oy[2] = {p->m[0].y, p->m[1].y};
    for (int s = 0; s < 2; s++) {               /* the hands: where each mallet goes in this step, its speed */
        pd_mallet *m = &p->m[s];
        float tx = m->tx, ty = m->ty;
        fence(p, s, &tx, &ty);
        gx[s] = (tx - m->x) * PD_FOLLOW;
        gy[s] = (ty - m->y) * PD_FOLLOW;
        float l = hypotf(gx[s], gy[s]);
        if (l > HAND_MAX) gx[s] *= HAND_MAX / l, gy[s] *= HAND_MAX / l, l = HAND_MAX;
        m->vx += (gx[s] * PD_HZ - m->vx) * 0.3f;
        m->vy += (gy[s] * PD_HZ - m->vy) * 0.3f;
        if (l > far) far = l;
    }
    int n = 1 + (int)(2 * far / PD_PART);
    for (int k = 0; k < n; k++) {
        float lx = p->px, ly = p->py, mx[2], my[2];
        for (int s = 0; s < 2; s++) {
            pd_mallet *m = &p->m[s];
            mx[s] = m->x, my[s] = m->y;
            m->x += gx[s] / n;
            m->y += gy[s] / n;
            fence(p, s, &m->x, &m->y);
        }
        if (!puck) continue;
        if (puck == 2) {                        /* the puck lies there: they go round it */
            for (int s = 0; s < 2; s++) {
                pd_mallet *m = &p->m[s];
                float dx = m->x - p->px, dy = m->y - p->py, d = hypotf(dx, dy);
                if (d >= TOUCH) continue;
                if (d < 1) dx = 0, dy = s ? -1 : 1, d = 1;
                m->x = p->px + dx / d * TOUCH;
                m->y = p->py + dy / d * TOUCH;
                fence(p, s, &m->x, &m->y);
            }
            continue;
        }
        p->px += p->pvx * DT / n;
        p->py += p->pvy * DT / n;
        for (int t = 0; t < 4 && (walls(g) | mallets(g)); t++) {}
        float v = hypotf(p->pvx, p->pvy), top = pd_vmax(p);
        if (v > top) p->pvx *= top / v, p->pvy *= top / v;
        if (!apart(p) || !in_table(p)) {        /* pinched, against a wall or the other mallet: both stay */
            p->px = lx, p->py = ly;
            p->pvx *= 0.5f, p->pvy *= 0.5f;
            for (int s = 0; s < 2; s++)
                if (hypotf(p->px - p->m[s].x, p->py - p->m[s].y) < TOUCH) p->m[s].vx = p->m[s].vy = 0;
            for (int s = 0; s < 2; s++) p->m[s].x = mx[s], p->m[s].y = my[s];
        }
        if (p->py < 0 || p->py > PD_H) break;
    }
    for (int s = 0; s < 2; s++) {               /* a mallet held back by the puck gives what it really does */
        pd_mallet *m = &p->m[s];
        if (hypotf(m->x - ox[s], m->y - oy[s]) < 0.3f * hypotf(gx[s], gy[s])) m->vx *= 0.6f, m->vy *= 0.6f;
    }
}

/* the table's own pull on the puck: the air, the slope, the rim */
static void drift(pd_pos *p)
{
    float v = hypotf(p->pvx, p->pvy), k = 1 - DRAG * DT;
    p->pvx *= k;
    p->pvy *= k;
    if (p->table == PD_HILL) p->pvy += HILL * pd_slope(p->py) * DT;
    if (v > 170) return;
    float edge = PD_PUCK + RIM;
    if (p->px < edge) p->pvx += BREATH * DT;
    if (p->px > PD_W - edge) p->pvx -= BREATH * DT;
    if (p->py < edge) p->pvy += BREATH * DT;
    if (p->py > PD_H - edge) p->pvy -= BREATH * DT;
}

static void goal(pd_game *g, int in)            /* in seat `in`'s goal */
{
    pd_pos *p = &g->p;
    p->scorer = !in;
    p->score[!in]++;
    p->serve = in;
    pd_event *e = tell(g, PD_E_GOAL, !in, pd_goal_x(p, in), in ? 0 : PD_H);
    e->ny = in ? 1 : -1;
    e->force = hypotf(p->pvx, p->pvy);
    p->phase = pd_winner(p) >= 0 ? PD_OVER : PD_SCORED;
    p->timer = 0;
}

static void play(pd_game *g)
{
    pd_pos *p = &g->p;
    p->clock++;
    drift(p);
    move(g, 1);
    if (p->py < 0) { goal(g, 1); return; }
    if (p->py > PD_H) { goal(g, 0); return; }
    int side = p->py > PD_H / 2 ? 0 : 1;
    p->side_t = side == p->side ? p->side_t + 1 : 0;
    p->side = side;
    if (p->side_t < PD_BURN) return;            /* kept too long: it hops to the other player */
    p->phase = PD_HOP;
    p->timer = 0;
    p->fx = p->px;
    p->fy = p->py;
    p->px = PD_W / 2;
    p->py = PD_H / 2 + (side ? 390.0f : -390.0f);
    p->pvx = p->pvy = 0;
    p->heat = 0;
    p->last_hit = -1;
    tell(g, PD_E_HOP, side, p->fx, p->fy);
}

void pd_step(pd_game *g)
{
    pd_pos *p = &g->p;
    g->tick++;
    for (int s = 0; s < 2; s++)
        if (p->b[s].level != PD_PERSON && g->brain) g->brain(g, s);
    switch (p->phase) {
    case PD_READY:
        move(g, 2);
        if ((p->m[0].held || p->b[0].level != PD_PERSON) && (p->m[1].held || p->b[1].level != PD_PERSON)) {
            p->phase = PD_COUNT;
            p->timer = 0;
        }
        break;
    case PD_COUNT:
        move(g, 2);
        if (p->timer % PD_COUNT_ON == 0 && p->timer < 3 * PD_COUNT_ON)
            tell(g, PD_E_LAMP, p->timer / PD_COUNT_ON, PD_W / 2, PD_H / 2);
        if (++p->timer >= 3 * PD_COUNT_ON) {
            p->phase = PD_PLAY;
            p->timer = 0;
            tell(g, PD_E_GO, -1, p->px, p->py);
        }
        break;
    case PD_PLAY: play(g); break;
    case PD_SCORED:
        move(g, 0);
        if (++p->timer < PD_GOAL_ON) break;
        face_off(g);
        p->phase = PD_HOP;                      /* it drops in from above, there */
        p->timer = PD_HOP_ON / 2;
        p->fx = p->px;
        p->fy = p->py;
        break;
    case PD_HOP:
        move(g, 2);
        if (++p->timer < PD_HOP_ON) break;
        p->phase = PD_PLAY;
        p->timer = 0;
        p->side = p->py > PD_H / 2 ? 0 : 1;
        p->side_t = 0;
        tell(g, PD_E_LAND, -1, p->px, p->py);
        break;
    case PD_OVER:
        move(g, 0);
        if (p->timer < 1 << 20) p->timer++;
        break;
    }
}

/* ---- kept, and played by script ---------------------------------------------------------------------------------- */
#define WORDS ((int)(sizeof(pd_pos) / 4))
_Static_assert(sizeof(pd_pos) % 4 == 0, "pd_pos: four-byte fields");

static uint32_t sum_of(const uint32_t *w)
{
    uint32_t h = 2166136261u ^ (uint32_t)WORDS;
    for (int i = 0; i < WORDS; i++) h = (h ^ w[i]) * 16777619u;
    return h;
}

int pd_write(const pd_pos *p, char *out, int cap)
{
    uint32_t w[WORDS];
    if (cap < 8 * (WORDS + 1) + 2) return 0;
    memcpy(w, p, sizeof w);
    *out++ = '=';
    for (int i = 0; i < WORDS; i++, out += 8) snprintf(out, 9, "%08x", (unsigned)w[i]);
    snprintf(out, 9, "%08x", (unsigned)sum_of(w));
    return 8 * (WORDS + 1) + 1;
}

static int within(float v, float lo, float hi) { return v >= lo && v <= hi; }   /* (0 for a NaN) */

int pd_read(pd_pos *p, const char *s)
{
    uint32_t w[WORDS + 1];
    if (*s++ != '=') return 0;
    for (int i = 0; i <= WORDS; i++) {
        w[i] = 0;
        for (int k = 0; k < 8; k++, s++) {
            int c = *s, d = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
            if (d < 0) return 0;
            w[i] = w[i] << 4 | (uint32_t)d;
        }
    }
    if (w[WORDS] != sum_of(w)) return 0;
    pd_pos q;
    memcpy(&q, w, sizeof q);
    if (q.table < 0 || q.table >= PD_TABLES || q.phase < PD_READY || q.phase > PD_OVER || q.clock < 0 || q.timer < 0 ||
        q.serve < 0 || q.serve > 1 || q.side < 0 || q.side > 1 || q.side_t < 0 || q.heat < 0 || q.heat > PD_HEAT ||
        !within(q.px, 0, PD_W) || !within(q.py, -100, PD_H + 100) || !within(q.pvx, -9e3f, 9e3f) ||
        !within(q.pvy, -9e3f, 9e3f)) return 0;
    for (int k = 0; k < 2; k++)
        if (q.score[k] < 0 || q.score[k] > PD_WINS || q.b[k].level < PD_PERSON || q.b[k].level > 2 ||
            !within(q.m[k].x, 0, PD_W) || !within(q.m[k].y, 0, PD_H)) return 0;
    *p = q;
    return 1;
}

int pd_script(pd_game *g, const char *s)
{
    pd_pos *p = &g->p;
    while (*s) {
        while (*s == ' ' || *s == '\t' || *s == '\n') s++;
        if (!*s) break;
        int a, b, n = 0;
        float x, y, vx, vy;
        char c;
        if (*s == '=') {
            if (!pd_read(p, s)) return 0;
        } else if (!strncmp(s, "go", 2)) {
            p->phase = PD_PLAY;
            p->timer = 0;
        } else if (sscanf(s, "b%1d%c%n", &a, &c, &n) == 2 && n && a < 2) {
            const char *l = strchr("pemh", c);
            if (!l) return 0;
            p->b[a].level = (int)(l - "pemh") - 1;
            p->m[a].tx = p->m[a].x;
            p->m[a].ty = p->m[a].y;
            p->m[a].held = 0;
        } else if (sscanf(s, "k%f,%f,%f,%f%n", &x, &y, &vx, &vy, &n) == 4 && n) {
            if (!within(x, PD_PUCK, PD_W - PD_PUCK) || !within(y, PD_PUCK, PD_H - PD_PUCK) || !within(vx, -9e3f, 9e3f) ||
                !within(vy, -9e3f, 9e3f)) return 0;
            p->px = x, p->py = y, p->pvx = vx, p->pvy = vy;
            p->side = y > PD_H / 2 ? 0 : 1;
            p->side_t = 0;
        } else if (sscanf(s, "p%1d:%f,%f%n", &a, &x, &y, &n) == 3 && n && a < 2) {
            if (!within(x, -500, PD_W + 500) || !within(y, -500, PD_H + 500)) return 0;
            pd_hand(g, a, x, y);
        } else if (sscanf(s, "u%1d%n", &a, &n) == 1 && n && a < 2) {
            pd_lift(g, a);
        } else if (sscanf(s, "s%d-%d%n", &a, &b, &n) == 2 && n) {
            if (a < 0 || b < 0 || a >= PD_WINS || b >= PD_WINS) return 0;
            p->score[0] = a;
            p->score[1] = b;
        } else if (sscanf(s, "h%d%n", &a, &n) == 1 && n) {
            if (a < 0 || a > PD_HEAT) return 0;
            p->heat = a;
        } else if (sscanf(s, "r%d%n", &a, &n) == 1 && n) {
            if (a < 0 || a > 3600000) return 0;
            for (int i = (int)((int64_t)a * PD_HZ / 1000); i > 0; i--) pd_step(g);
        } else return 0;
        while (*s && *s != ' ') s++;
    }
    return 1;
}
