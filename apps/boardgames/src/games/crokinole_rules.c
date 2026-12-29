/*
 * Crokinole's rules (crokinole.h): the board, the shot run by the table's physics (cuetable.h: its round table), then
 * what the shot had to touch or reach, the ditch, the round's count, the end. No SDL.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <stdio.h>
#include <string.h>

#include "games/crokinole.h"

static const int GAME[CRK_VARIANTS][2] = {{2, 8}, {2, 12}, {4, 12}};   /* rounds, a side's discs */

void crk_table(cue_table *t)
{
    memset(t, 0, sizeof *t);
    t->w = t->h = CRK_SIZE;
    t->mu = 58;
    t->drag = 0.5f;
    t->e_ball = 0.86f;
    t->e_wall = t->slip = 1;
    t->nholes = 1;
    t->hx[0] = t->hy[0] = CRK_MID;
    t->hr[0] = CRK_CATCH;
    t->hole_v = CRK_HOLE_V;
    t->edge = CRK_EDGE;
    t->nposts = CRK_PEGS;
    t->post_r = CRK_PEG_R;
    t->e_post = 0.7f;
    for (int k = 0; k < CRK_PEGS; k++) {        /* a gap between two straight ahead of each player */
        float a = (22.5f + 45 * k) * CUE_PI / 180;
        t->post_x[k] = CRK_MID + CRK_RING15 * cosf(a);
        t->post_y[k] = CRK_MID + CRK_RING15 * sinf(a);
    }
}

static void round_new(crk_pos *p)
{
    memset(&p->w, 0, sizeof p->w);
    memset(p->team, 0, sizeof p->team);
    p->w.n = 1;
    p->w.b[0].r = CRK_R;
    p->w.b[0].m = 1;
    p->w.b[0].down = CRK_OUT;
    p->shot = 0;
    p->turn = p->round % p->players;
}

void crk_new(crk_pos *p, int variant, int players)
{
    memset(p, 0, sizeof *p);
    variant = variant < 0 || variant >= CRK_VARIANTS ? 0 : variant;
    p->players = players == 4 ? 4 : 2;
    p->rounds = GAME[variant][0];
    p->discs = GAME[variant][1];
    round_new(p);
}

int crk_worth(const cue_ball *b)
{
    if (b->down >= 0) return b->down == CRK_TWENTY ? 20 : 0;
    float d = crk_dist(b) + b->r;
    return d <= CRK_RING15 ? 15 : d <= CRK_RING10 ? 10 : d <= CRK_LINE ? 5 : 0;
}

int crk_points(const crk_pos *p, int team)
{
    int s = 0;
    for (int i = 1; i < p->w.n; i++)
        if (p->team[i] == team) s += crk_worth(&p->w.b[i]);
    return s;
}

int crk_score(const crk_pos *p, int team) { return p->total[team] + (p->status == CRK_PLAY ? crk_points(p, team) : 0); }

static int count(const crk_pos *p, int team, int down)
{
    int n = 0;
    for (int i = 1; i < p->w.n; i++) n += p->team[i] == team && p->w.b[i].down == down;
    return n;
}

int crk_holed(const crk_pos *p, int team) { return count(p, team, CRK_TWENTY); }
int crk_on(const crk_pos *p, int team) { return count(p, team, CRK_ON); }

int crk_left(const crk_pos *p, int team)
{
    int n = p->discs;
    for (int i = 1; i < p->w.n; i++) n -= p->team[i] == team;
    return n;
}

void crk_turn_pt(int side, float x, float y, float *ox, float *oy)
{
    float dx = x - CRK_MID, dy = y - CRK_MID;
    switch (side & 3) {
    case 0: *ox = CRK_MID + dx; *oy = CRK_MID + dy; break;
    case 1: *ox = CRK_MID + dy; *oy = CRK_MID - dx; break;
    case 2: *ox = CRK_MID - dx; *oy = CRK_MID - dy; break;
    default: *ox = CRK_MID - dy; *oy = CRK_MID + dx; break;
    }
}

void crk_spot(const crk_pos *p, int seat, int pos, float *x, float *y)
{
    float a = (float)(pos < -1000 ? -1000 : pos > 1000 ? 1000 : pos) / 1000 * CRK_ARC * CUE_PI / 180;
    crk_turn_pt(crk_side(p, seat), CRK_MID + CRK_LINE * sinf(a), CRK_MID + CRK_LINE * cosf(a), x, y);
}

int crk_spot_free(const crk_pos *p, int seat, int pos)
{
    float x, y;
    if (pos < -1000 || pos > 1000) return 0;
    crk_spot(p, seat, pos, &x, &y);
    return !cue_overlaps(&p->w, x, y, CRK_R, 0);
}

int crk_free_pos(const crk_pos *p, int seat, int want)
{
    want = want < -1000 ? -1000 : want > 1000 ? 1000 : want;
    for (int d = 0; d <= 2000; d += 10) {
        if (crk_spot_free(p, seat, want - d)) return want - d;
        if (crk_spot_free(p, seat, want + d)) return want + d;
    }
    return want;
}

int crk_ready(const crk_pos *p, int pos, int ang, int pow, cue_world *w)
{
    if (p->status != CRK_PLAY || pow < 1 || pow > 1000 || ang < 0 || ang >= 36000 || !crk_spot_free(p, p->turn, pos))
        return 0;
    *w = p->w;
    crk_spot(p, p->turn, pos, &w->b[0].x, &w->b[0].y);
    w->b[0].down = CRK_ON;
    for (int i = 0; i < w->n; i++) w->b[i].vx = w->b[i].vy = 0;
    cue_strike(w, 0, ang, CRK_VMAX * (float)pow / 1000);
    return 1;
}

/* disc i into the ditch, where it left the board (from the middle: on its player's side), beside those lying there */
static void ditch(crk_pos *p, int i, int side)
{
    cue_ball *b = &p->w.b[i];
    float a = CUE_PI / 2 * (1 - side), step = 0.02f;
    if (crk_dist(b) > 1) a = atan2f(b->y - CRK_MID, b->x - CRK_MID);
    b->down = CRK_OUT;
    b->vx = b->vy = 0;
    for (int k = 0; k < 320; k++) {
        float c = a + (k & 1 ? -step : step) * (float)((k + 1) / 2);
        b->x = CRK_MID + CRK_DITCH * cosf(c);
        b->y = CRK_MID + CRK_DITCH * sinf(c);
        int free = 1;
        for (int j = 0; j < p->w.n && free; j++) {
            const cue_ball *o = &p->w.b[j];
            float R = 2 * CRK_R + 0.1f;
            if (j != i && o->down == CRK_OUT && crk_dist(o) > CRK_EDGE + 1)
                free = (o->x - b->x) * (o->x - b->x) + (o->y - b->y) * (o->y - b->y) >= R * R;
        }
        if (free) return;
    }
}

static void round_end(crk_pos *p)
{
    for (int t = 0; t < 2; t++) {
        p->total[t] += crk_points(p, t);
        p->twenties[t] += crk_holed(p, t);
    }
    if (++p->round < p->rounds) {
        round_new(p);
        return;
    }
    int d = p->total[0] - p->total[1];
    if (!d) d = p->twenties[0] - p->twenties[1];
    p->status = d > 0 ? CRK_WIN0 : d < 0 ? CRK_WIN1 : CRK_DRAW;
}

/* the rules after a shot ran (p->w at rest, its disc still at 0; p->team as before it) */
static void apply(crk_pos *p, const cue_events *ev, crk_pos *end)
{
    int seat = p->turn, team = crk_team(p, seat), side = crk_side(p, seat), open = 1, good = 0;
    cue_world *w = &p->w;
    p->team[0] = (int8_t)team;
    for (int k = 0; k < ev->npot; k++)          /* off the board while it ran: into the ditch, in order */
        if (w->b[ev->pot[k]].down == CRK_OUT) ditch(p, ev->pot[k], side);
    for (int i = 1; i < w->n; i++)              /* the other side's discs: those there before the shot */
        if (p->team[i] != team && (w->b[i].down == CRK_ON || ev->moved >> i & 1)) {
            open = 0;
            good |= ev->moved >> i & 1;
        }
    if (open)
        for (int i = 0; i < w->n; i++)
            if (p->team[i] == team && ev->moved >> i & 1)
                good |= w->b[i].down == CRK_TWENTY ||
                        (w->b[i].down == CRK_ON && crk_dist(&w->b[i]) - CRK_R < CRK_RING15);
    p->foul = good ? CRK_GOOD : open ? CRK_SHORT : CRK_MISSED;
    p->gone = 0;
    for (int i = 0; i < w->n; i++) {
        if (w->b[i].down == CRK_OUT) continue;
        if (!good && (i == 0 || (p->team[i] == team && ev->moved >> i & 1))) p->gone |= 1u << i;
        if (w->b[i].down == CRK_ON && crk_dist(&w->b[i]) + CRK_R > CRK_LINE) p->gone |= 1u << i;
    }
    for (int i = 0; i < w->n; i++)
        if (p->gone >> i & 1) ditch(p, i, side);
    w->b[w->n] = w->b[0];                       /* the disc shot takes its place among the round's */
    p->team[w->n] = (int8_t)team;
    if (p->gone & 1) p->gone = (p->gone & ~1u) | 1u << w->n;
    w->n++;
    w->b[0].down = CRK_OUT;                     /* (0: the next one, in nobody's way) */
    w->b[0].x = CRK_MID;
    w->b[0].y = CRK_MID;
    p->turn = (seat + 1) % p->players;
    if (++p->shot < 2 * p->discs) return;
    if (end) *end = *p;
    round_end(p);
}

int crk_shot(crk_pos *p, int pos, int ang, int pow, cue_events *ev, crk_pos *end)
{
    cue_table t;
    cue_events e;
    cue_world w;
    if (!crk_ready(p, pos, ang, pow, &w)) return 0;
    crk_table(&t);
    cue_events_clear(&e);
    cue_run(&t, &w, &e);
    p->w = w;
    apply(p, &e, end);
    if (ev) *ev = e;
    return 1;
}

/* slowed by mu + drag v: from v to rest */
float crk_roll(int pow)
{
    cue_table t;
    crk_table(&t);
    float v = CRK_VMAX * (float)pow / 1000, k = t.drag;
    return v / k - t.mu / (k * k) * logf(1 + k * v / t.mu);
}

int crk_power_for(float dist)
{
    int lo = 1, hi = 1000;
    while (lo < hi) {
        int m = (lo + hi) / 2;
        if (crk_roll(m) < dist) lo = m + 1;
        else hi = m;
    }
    return lo;
}

int crk_ray(const cue_world *w, float x, float y, float dx, float dy, float *dist)
{
    cue_table t;
    crk_table(&t);
    int edge, hit = cue_ray(&t, w, x, y, CRK_R, dx, dy, 0, dist, &edge);   /* the discs (its cushions: past the edge) */
    float ox = x - CRK_MID, oy = y - CRK_MID, b = ox * dx + oy * dy;
    float off = -b + sqrtf(fmaxf(0, b * b - ox * ox - oy * oy + CRK_EDGE * CRK_EDGE));
    if (hit < 0) *dist = off;
    for (int k = 0; k < t.nposts; k++) {
        float R = CRK_R + t.post_r, px = t.post_x[k] - x, py = t.post_y[k] - y, along = px * dx + py * dy;
        float d2 = px * px + py * py - along * along;
        if (along <= 0 || d2 >= R * R) continue;
        float s = along - sqrtf(R * R - d2);
        if (s < *dist) { *dist = s < 0 ? 0 : s; hit = -2; }
    }
    return hit;
}

int crk_parse(const char *s, int *pos, int *ang, int *pow, int *len)
{
    int n = 0;
    if (sscanf(s, "%d:%d:%d%n", pos, ang, pow, &n) != 3) return 0;
    if (len) *len = n;
    return 1;
}

void crk_game_new(crk_game *g, int variant, int players)
{
    g->ply = 0;
    g->end_ply = -1;
    crk_new(&g->pos[0], variant, players);
}

int crk_play(crk_game *g, int pos, int ang, int pow, cue_events *ev)
{
    if (g->ply >= CRK_HIST) return 0;           /* (no game is so long) */
    crk_pos *p = &g->pos[g->ply + 1];
    *p = g->pos[g->ply];
    int round = p->round;
    if (!crk_shot(p, pos, ang, pow, ev, &g->end)) return 0;
    if (p->round != round) g->end_ply = g->ply + 1;
    g->shot[g->ply][0] = pos;
    g->shot[g->ply][1] = ang;
    g->shot[g->ply][2] = pow;
    g->ply++;
    return 1;
}

int crk_undo(crk_game *g)
{
    if (!g->ply) return 0;
    g->ply--;
    g->end_ply = -1;
    return 1;
}
