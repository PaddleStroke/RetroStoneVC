/*
 * Ebb and Claw: the rules (no SDL; tested by tests/tidepools_test.c). The beach, the tide table, the notation and the
 * rules: tidepools.h.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <string.h>

#include "games/tidepools.h"

/* the beaches' heights, from player 1's edge down (the same turned half round) */
static const char *const SHAPE[TIDE_BEACHES] = {
    "4444444" "3333332" "2121142" "2121212" "2411212" "2333333" "4444444",   /* the cove: a low bay, two rocks */
    "4444444" "3323333" "2132132" "2133312" "2312312" "3333233" "4444444",   /* the sandbars: high banks, channels */
    "4444444" "2333323" "3412142" "2142412" "2412143" "3233332" "4444444",   /* the rocks: six dry refuges */
};
/* their tide tables, each measured on its own with the game's own bots, 1000 games of medium and 220 of hard: the
 * first player takes 44 to 54 of a hundred (a draw is half), and the lead changes hands. The bias swings from one table
 * to the next and with how far the players look ahead: a new table needs both levels (tests/ai_tidepools_test.c,
 * --full). Each starts at low tide and ends with a high one */
static const char *const TABLE[TIDE_BEACHES][TIDE_TABLES] = {
    {"100122322100012210001223", "00122121223210010011123", "0011000121212321001123"},
    {"1121211121012101112223", "0012321011100010001223", "0001101012100122232223"},
    {"001210001001211012123", "0010010122322232210001223", "1121100100111010110012323"},
};
static const uint8_t PAIRS[TIDE_HIGH] = {0, 2, 3, 2};   /* pools of each height, by pairs (the big one besides) */

/* a small generator of its own (xorshift): the same seed deals the same beach everywhere */
static uint32_t next(uint32_t *s)
{
    *s ^= *s << 13;
    *s ^= *s >> 17;
    *s ^= *s << 5;
    return *s >> 3;
}

/* pools well spread: three in a line at most, never three in a block of four */
static int spread(const uint8_t *v)
{
    for (int i = 0; i < TIDE_N; i++) {
        int row = 0, col = 0;
        for (int j = 0; j < TIDE_N; j++) {
            row += v[TIDE_AT(j, i)] > 0;
            col += v[TIDE_AT(i, j)] > 0;
        }
        if (row > 3 || col > 3) return 0;
    }
    for (int y = 0; y + 1 < TIDE_N; y++)
        for (int x = 0; x + 1 < TIDE_N; x++) {
            int c = TIDE_AT(x, y);
            if ((v[c] > 0) + (v[c + 1] > 0) + (v[c + TIDE_N] > 0) + (v[c + TIDE_N + 1] > 0) > 2) return 0;
        }
    return 1;
}

void tide_deal(tide_beach *b, int beach, uint32_t seed)
{
    memset(b, 0, sizeof *b);
    beach = beach < 0 || beach >= TIDE_BEACHES ? 0 : beach;
    uint32_t r = seed * 2654435761u ^ 0x7ede9001u;
    if (!r) r = 1;
    for (int i = 0; i < 4; i++) next(&r);
    int turned = next(&r) & 1;
    const char *t = TABLE[beach][next(&r) % TIDE_TABLES];
    for (int c = 0; c < TIDE_CELLS; c++)
        b->h[c] = (uint8_t)(SHAPE[beach][turned ? TIDE_AT(TIDE_N - 1 - TIDE_X(c), TIDE_Y(c)) : c] - '0');
    for (int i = 0; t[i]; i++) {
        b->tide[i] = (uint8_t)(t[i] - '0');
        b->turns = (uint8_t)i;
    }
    for (int tries = 0; tries < 10000; tries++) {   /* a few dozen at most */
        memset(b->v, 0, sizeof b->v);
        b->v[TIDE_CELLS / 2] = 3;
        for (int h = 1; h < TIDE_HIGH; h++)
            for (int i = 0; i < PAIRS[h];) {
                int c = (int)(next(&r) % TIDE_CELLS);
                if (b->h[c] != h || b->v[c]) continue;
                b->v[c] = b->v[TIDE_CELLS - 1 - c] = h == 1 ? 2 : 1;
                i++;
            }
        if (spread(b->v)) break;
    }
}

void tide_start(const tide_beach *b, tide_pos *p)
{
    (void)b;
    memset(p, 0, sizeof *p);
    for (int i = 0; i < TIDE_CRABS; i++) {
        p->crab[TIDE_AT(1 + 2 * i, 0)] = 1;
        p->crab[TIDE_AT(1 + 2 * i, TIDE_N - 1)] = 2;
    }
}

int tide_change(const tide_beach *b, int ply, int c)
{
    int dry = tide_dry(b, ply, c);
    for (int t = ply + 1; t <= b->turns; t++)
        if (tide_dry(b, t, c) != dry) return t - ply;
    return TIDE_NEVER;
}

/* ---- the moves --------------------------------------------------------------------------------------------------- */
static const int8_t DX[4] = {0, 1, 0, -1}, DY[4] = {1, 0, -1, 0};

int tide_step(int m)
{
    int a = TIDE_FROM(m), c = TIDE_TO(m);
    if (a >= TIDE_CELLS || c >= TIDE_CELLS || a == c) return 0;
    if (TIDE_Y(a) == TIDE_Y(c)) return c > a ? 1 : -1;
    if (TIDE_X(a) == TIDE_X(c)) return c > a ? TIDE_N : -TIDE_N;
    return 0;
}

int tide_lead(const tide_pos *p)
{
    if (p->pearls[0] != p->pearls[1]) return p->pearls[1] > p->pearls[0];
    return p->sea[0] == p->sea[1] ? 2 : p->sea[1] < p->sea[0];
}

int tide_moves(const tide_beach *b, const tide_pos *p, int *out)
{
    int n = 0, me = p->side + 1, level = tide_level(b, p->ply);
    if (tide_over(b, p)) return 0;
    for (int c = 0; c < TIDE_CELLS; c++) {
        if (p->crab[c] != me) continue;
        for (int d = 0; d < 4; d++) {
            int x = TIDE_X(c) + DX[d], y = TIDE_Y(c) + DY[d];
            for (; x >= 0 && y >= 0 && x < TIDE_N && y < TIDE_N; x += DX[d], y += DY[d]) {
                int to = TIDE_AT(x, y);
                if (b->h[to] <= level) break;
                if (p->crab[to]) {
                    int bx = x + DX[d], by = y + DY[d];
                    if (p->crab[to] != me && bx >= 0 && by >= 0 && bx < TIDE_N && by < TIDE_N &&
                        !p->crab[TIDE_AT(bx, by)]) out[n++] = TIDE_MOVE(c, to);
                    break;
                }
                out[n++] = TIDE_MOVE(c, to);
            }
        }
    }
    if (p->sea[p->side])
        for (int x = 0; x < TIDE_N; x++) {
            int c = TIDE_AT(x, p->side ? TIDE_N - 1 : 0);
            if (!p->crab[c]) out[n++] = TIDE_MOVE(TIDE_SEA, c);
        }
    if (!n) out[n++] = TIDE_PASS;
    return n;
}

int tide_legal(const tide_beach *b, const tide_pos *p, int m)
{
    int mv[TIDE_MOVES], n = tide_moves(b, p, mv);
    for (int i = 0; i < n; i++)
        if (mv[i] == m) return 1;
    return 0;
}

int tide_shove(const tide_beach *b, const tide_pos *p, int m)
{
    int s = tide_step(m), to = TIDE_TO(m);
    if (!s || !p->crab[to]) return -1;
    return tide_dry(b, p->ply, to + s) ? to + s : TIDE_SEA;
}

void tide_walk(const tide_beach *b, tide_pos *p, int m)
{
    int from = TIDE_FROM(m), to = TIDE_TO(m), s = tide_step(m), me = p->side + 1;
    if (to >= TIDE_CELLS) return;               /* a pass */
    int q = tide_shove(b, p, m);
    if (q == TIDE_SEA) p->sea[!p->side]++;
    else if (q >= 0) {
        p->crab[q] = (uint8_t)(3 - me);
        if (b->v[q]) p->pool[q] = (uint8_t)(3 - me);
    }
    if (s) {
        p->crab[from] = 0;
        for (int c = from + s; c != to; c += s)
            if (b->v[c]) p->pool[c] = (uint8_t)me;
    } else p->sea[p->side]--;
    p->crab[to] = (uint8_t)me;
    if (b->v[to]) p->pool[to] = (uint8_t)me;
}

void tide_flow(const tide_beach *b, tide_pos *p)
{
    int was = tide_level(b, p->ply), now = tide_level(b, p->ply + 1);
    p->ply++;
    p->side ^= 1;
    if (now <= was) return;
    for (int c = 0; c < TIDE_CELLS; c++) {
        if (b->h[c] <= was || b->h[c] > now) continue;
        if (p->pool[c]) p->pearls[p->pool[c] - 1] = (uint8_t)(p->pearls[p->pool[c] - 1] + b->v[c]);
        if (p->crab[c]) p->sea[p->crab[c] - 1]++;
        p->pool[c] = p->crab[c] = 0;
    }
}

void tide_make(const tide_beach *b, tide_pos *p, int m)
{
    tide_walk(b, p, m);
    tide_flow(b, p);
}

/* ---- the notation ------------------------------------------------------------------------------------------------ */
int tide_write(int m, char *s)
{
    int from = TIDE_FROM(m), to = TIDE_TO(m), n = 0;
    if (to >= TIDE_CELLS) { s[0] = '-'; s[1] = 0; return 1; }
    if (from < TIDE_CELLS) {
        s[n++] = (char)('a' + TIDE_X(from));
        s[n++] = (char)('1' + TIDE_Y(from));
    } else s[n++] = '@';
    s[n++] = (char)('a' + TIDE_X(to));
    s[n++] = (char)('1' + TIDE_Y(to));
    s[n] = 0;
    return n;
}

static int read_square(const char *s)
{
    if (s[0] < 'a' || s[0] >= 'a' + TIDE_N || s[1] < '1' || s[1] >= '1' + TIDE_N) return -1;
    return TIDE_AT(s[0] - 'a', s[1] - '1');
}

int tide_read(const char **s)
{
    const char *q = *s;
    int from = TIDE_SEA, to;
    while (*q == ' ') q++;
    if (*q == '-') { *s = q + 1; return TIDE_PASS; }
    if (*q == '@') q++;
    else {
        if ((from = read_square(q)) < 0) return -1;
        q += 2;
    }
    if ((to = read_square(q)) < 0) return -1;
    *s = q + 2;
    return TIDE_MOVE(from, to);
}

/* ---- a game ------------------------------------------------------------------------------------------------------ */
void tide_new(tide_game *g, int beach, uint32_t seed)
{
    memset(g, 0, sizeof *g);
    tide_deal(&g->b, beach, seed);
    tide_start(&g->b, &g->pos[0]);
}

int tide_play(tide_game *g, int m)
{
    if (g->ply >= g->b.turns || !tide_legal(&g->b, tide_now(g), m)) return 0;
    g->pos[g->ply + 1] = *tide_now(g);
    g->move[g->ply++] = (int16_t)m;
    tide_make(&g->b, tide_now(g), m);
    return 1;
}

int tide_undo(tide_game *g)
{
    if (!g->ply) return 0;
    g->ply--;
    return 1;
}

int tide_script(tide_game *g, const char *s)
{
    for (;;) {
        while (*s == ' ') s++;
        if (!*s) return 1;
        int m = tide_read(&s);
        if (m < 0 || !tide_play(g, m)) return 0;
    }
}
