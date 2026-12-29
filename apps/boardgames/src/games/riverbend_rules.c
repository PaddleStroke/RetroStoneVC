/*
 * River Bend: the rules (no SDL; tested by tests/riverbend_test.c). The valley, the tiles, the water, the mills and
 * the notation: riverbend.h.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <string.h>

#include "games/riverbend.h"

/* the valleys: their size, each player's mills at the start, the old dry beds in them (pairs of tiles). Chosen by
 * thousands of games of bot against bot: neither side wins much more than the other, the lead changes hands two or
 * three times, and who is ahead after two thirds of a game still loses about four in ten */
static const struct { uint8_t n, mills, beds; } VALLEY[RIV_VALLEYS] = {{6, 4, 0}, {6, 4, 4}, {7, 6, 0}};

/* a small generator of its own (xorshift): the same seed deals the same valley everywhere */
static int next(uint32_t *s, int n)
{
    *s ^= *s << 13;
    *s ^= *s >> 17;
    *s ^= *s << 5;
    return (int)((*s >> 3) % (uint32_t)n);
}

int riv_next(int n, int c, int side)
{
    int x = c % n + (side == RIV_E) - (side == RIV_W), y = c / n + (side == RIV_N) - (side == RIV_S);
    return x < 0 || y < 0 || x >= n || y >= n ? -1 : y * n + x;
}

int riv_round(int n, int c, int tile, int bed)
{
    if (tile != RIV_NW && tile != RIV_NE) return -1;
    int x = c % n + ((tile == RIV_NE) != bed), y = c / n + !bed;
    return x < 1 || y < 1 || x >= n || y >= n ? -1 : riv_corner(x, y);
}

/* ---- the deal ---------------------------------------------------------------------------------------------------- */
/* no three mills round one square: nobody starts with a cluster */
static int spread(const riv_pos *p)
{
    for (int y = 1; y + 1 < p->n; y++)
        for (int x = 1; x + 1 < p->n; x++)
            if (!!p->mill[riv_corner(x, y)] + !!p->mill[riv_corner(x + 1, y)] + !!p->mill[riv_corner(x, y + 1)] +
                    !!p->mill[riv_corner(x + 1, y + 1)] > 2) return 0;
    return 1;
}

void riv_deal(riv_pos *p, int valley, uint32_t seed)
{
    memset(p, 0, sizeof *p);
    valley = valley < 0 || valley >= RIV_VALLEYS ? 0 : valley;
    uint32_t r = seed * 2654435761u ^ 0x51eab1e5u;
    if (!r) r = 1;
    for (int i = 0; i < 4; i++) next(&r, 2);
    int n = VALLEY[valley].n;
    p->n = (uint8_t)n;
    p->spring = (uint8_t)(1 + next(&r, n - 2));
    p->mouth[0] = (int8_t)p->spring;
    p->mouth[1] = (int8_t)(n * n - 1 - p->spring);
    p->in[0] = RIV_S;
    p->in[1] = RIV_N;
    for (int tries = 0; tries < 10000; tries++) {   /* a few at most */
        memset(p->mill, 0, sizeof p->mill);
        for (int i = 0; i < VALLEY[valley].mills;) {
            int x = 1 + next(&r, n - 1), y = 1 + next(&r, n - 1), a = riv_corner(x, y), b = riv_corner(n - x, n - y);
            if (a == b || p->mill[a]) continue;
            p->mill[a] = 1;
            p->mill[b] = 2;
            i++;
        }
        if (spread(p)) break;
    }
    for (int i = 0; i < VALLEY[valley].beds;) {     /* old beds, never in the two edge rows */
        int c = n + next(&r, n * (n - 2)), d = n * n - 1 - c;
        if (c == d || p->tile[c]) continue;
        p->tile[c] = p->tile[d] = (uint8_t)(1 + next(&r, 3));
        i++;
    }
    p->hand[0] = p->hand[1] = RIV_HAND;
    p->flumes[0] = p->flumes[1] = RIV_FLUMES;
}

/* ---- the moves --------------------------------------------------------------------------------------------------- */
int riv_moves(const riv_pos *p, int *out)
{
    int n = 0;
    for (int r = 0; r < 2; r++) {
        if (p->mouth[r] < 0 || (r && p->mouth[0] == p->mouth[1])) continue;
        out[n++] = RIV_LAY(r, RIV_NW);
        out[n++] = RIV_LAY(r, RIV_NE);
        if (p->flumes[p->side]) out[n++] = RIV_LAY(r, RIV_X);
    }
    if (n && p->hand[p->side])
        for (int y = 1; y < p->n; y++)
            for (int x = 1; x < p->n; x++)
                if (!p->mill[riv_corner(x, y)]) out[n++] = RIV_BUILD + riv_corner(x, y);
    return n;
}

int riv_legal(const riv_pos *p, int m)
{
    int mv[RIV_MOVES], n = riv_moves(p, mv);
    for (int i = 0; i < n; i++)
        if (mv[i] == m) return 1;
    return 0;
}

/* river r runs on from its mouth through the tiles there; what it lets out goes against `who` */
static int flow(riv_pos *p, int r, int who, riv_step *s, int k)
{
    while (p->mouth[r] >= 0 && p->tile[p->mouth[r]]) {
        int c = p->mouth[r], in = p->in[r], t = p->tile[c], bed = riv_bed(t, in);
        if (p->wet[c] >> bed & 1) {             /* the other river, head on: both stop */
            p->mouth[0] = p->mouth[1] = -1;
            p->met = 1;
            if (s && k) s[k - 1].out = 2;
            break;
        }
        p->wet[c] |= (uint8_t)(1 << bed);
        riv_step e = {(int8_t)r, (int8_t)c, (int8_t)in, (int8_t)riv_round(p->n, c, t, bed), 0, 0, 0};
        if (e.corner >= 0) {
            int nth = ++p->bends[e.corner];
            if (p->mill[e.corner]) {
                e.player = (int8_t)(p->mill[e.corner] - 1);
                e.points = (int8_t)nth;
                p->points[e.player] = (uint8_t)(p->points[e.player] + nth);
            }
        }
        int o = riv_out(t, in), to = riv_next(p->n, c, o);
        p->mouth[r] = (int8_t)to;
        p->in[r] = (uint8_t)(o ^ 2);
        if (to < 0) {
            p->points[!who] = (uint8_t)(p->points[!who] + RIV_LOST);
            e.out = 1;
        }
        if (s) s[k] = e;
        k++;
    }
    return k;
}

int riv_run(riv_pos *p, int m, riv_step *s)
{
    int me = p->side, k = 0;
    if (m >= RIV_BUILD) {
        int c = m - RIV_BUILD, b = p->bends[c];
        p->mill[c] = (uint8_t)(me + 1);
        p->hand[me]--;
        p->points[me] = (uint8_t)(p->points[me] + b * (b + 1) / 2);
    } else {
        int r = m >> 2, t = m & 3;
        p->tile[p->mouth[r]] = (uint8_t)t;
        if (t == RIV_X) p->flumes[me]--;
        k = flow(p, r, me, s, k);
        k = flow(p, !r, me, s, k);              /* the other one, when its mouth was there too */
    }
    p->side ^= 1;
    return k;
}

void riv_make(riv_pos *p, int m) { riv_run(p, m, NULL); }

int riv_course(const riv_pos *p, int r, riv_step *s)
{
    int n = p->n, c = r ? n * n - 1 - p->spring : p->spring, in = r ? RIV_N : RIV_S, k = 0;
    while (c >= 0 && p->tile[c] && k < RIV_CELLS * 2) {
        int t = p->tile[c], bed = riv_bed(t, in), o = riv_out(t, in);
        if (!(p->wet[c] >> bed & 1)) break;
        s[k++] = (riv_step){(int8_t)r, (int8_t)c, (int8_t)in, (int8_t)riv_round(n, c, t, bed), 0, 0, 0};
        c = riv_next(n, c, o);
        in = o ^ 2;
        if (c < 0 && !p->met) s[k - 1].out = 1;
    }
    return k;
}

/* ---- the notation ------------------------------------------------------------------------------------------------ */
static const char SIDES[] = "nesw";

int riv_write(const riv_pos *p, int m, char *s)
{
    if (m >= RIV_BUILD) {
        s[0] = '*';
        s[1] = (char)('a' + (m - RIV_BUILD) % 8 - 1);
        s[2] = (char)('0' + (m - RIV_BUILD) / 8);
    } else {
        int r = m >> 2, c = p->mouth[r];
        s[0] = (char)('a' + c % p->n);
        s[1] = (char)('1' + c / p->n);
        s[2] = SIDES[riv_out(m & 3, p->in[r])];
    }
    s[3] = 0;
    return 3;
}

int riv_read(const riv_pos *p, const char **s)
{
    const char *q = *s;
    while (*q == ' ') q++;
    int build = *q == '*';
    q += build;
    if (q[0] < 'a' || q[0] >= 'a' + p->n || q[1] < '1' || q[1] >= '1' + p->n) return -1;
    int x = q[0] - 'a', y = q[1] - '1', c = y * p->n + x;
    q += 2;
    *s = q;
    if (build) return RIV_BUILD + riv_corner(x + 1, y + 1);
    const char *o = *q ? strchr(SIDES, *q) : NULL;
    int r = p->mouth[0] == c ? 0 : p->mouth[1] == c ? 1 : -1;
    if (!o || r < 0 || p->in[r] == o - SIDES) return -1;
    *s = q + 1;
    return RIV_LAY(r, riv_tile(p->in[r], (int)(o - SIDES)));
}

/* ---- a game ------------------------------------------------------------------------------------------------------ */
void riv_new(riv_game *g, int valley, uint32_t seed)
{
    memset(g, 0, sizeof *g);
    riv_deal(&g->pos[0], valley, seed);
}

int riv_play(riv_game *g, int m)
{
    if (g->ply >= RIV_PLIES || !riv_legal(riv_now(g), m)) return 0;
    g->pos[g->ply + 1] = *riv_now(g);
    g->move[g->ply++] = (int16_t)m;
    riv_make(riv_now(g), m);
    return 1;
}

int riv_undo(riv_game *g)
{
    if (!g->ply) return 0;
    g->ply--;
    return 1;
}

int riv_script(riv_game *g, const char *s)
{
    for (;;) {
        while (*s == ' ') s++;
        if (!*s) return 1;
        int m = riv_read(riv_now(g), &s);
        if (m < 0 || !riv_play(g, m)) return 0;
    }
}
