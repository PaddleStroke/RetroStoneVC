/*
 * Smuggler's Night: the rules (smugglers.h): the three bays, the light and its shadows, the rows, the keeper's moves,
 * the nights, the notation. No SDL.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <string.h>

#include "games/smugglers.h"

/* '.' the sea, '#' a rock or land, 'o' a cove, 'L' the lighthouse, 'P' the patrol boat at nightfall */
typedef struct { uint8_t w, h, rounds, beam; const char *map; } bay_def;
static const bay_def BAY[SM_VARIANTS] = {
    {7, 9, 13, 0,
     "......."
     "......."
     "o..#..o"
     "......."
     "#..L..#"
     "......."
     "o.#.#.o"
     "...P..."
     "#o...o#"},
    {8, 10, 14, 0,
     "........"
     "........"
     "o..#...o"
     "......#."
     ".#......"
     "#...L..."
     "o......o"
     "..#..#.."
     "...P...."
     "#o.##.o#"},
    {9, 11, 16, 0,
     "........."
     "........."
     "o..#....o"
     "......#.."
     ".#......."
     "#...L...#"
     "o......#."
     "..#.....o"
     ".....#..."
     "o..P....."
     "##o.#.o##"},
};

static const int8_t DX[4] = {0, 1, 0, -1}, DY[4] = {-1, 0, 1, 0};

/* the way from the lighthouse to (dx, dy): an eighth of a turn each, 22.5 degrees either side (tan 22.5 = 0.41421) */
static int way_of(int dx, int dy)
{
    int ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy;
    if (ax * 10000 < ay * 4142) return dy < 0 ? 0 : 4;
    if (ay * 10000 < ax * 4142) return dx > 0 ? 2 : 6;
    return dx > 0 ? (dy < 0 ? 1 : 3) : (dy < 0 ? 7 : 5);
}

/* a rock at (rx, ry) from the lighthouse hides (dx, dy): it stands on the way, less than 0.45 square off the ray */
static int hides(int rx, int ry, int dx, int dy)
{
    int dot = rx * dx + ry * dy, len = dx * dx + dy * dy, cross = rx * dy - ry * dx;
    return dot > 0 && dot < len && cross * cross * 5 < len;
}

void smg_bay_make(smg_bay *b, int variant)
{
    const bay_def *d = &BAY[variant >= 0 && variant < SM_VARIANTS ? variant : 0];
    memset(b, 0, sizeof *b);
    b->w = d->w;
    b->h = d->h;
    b->n = (uint8_t)(d->w * d->h);
    b->rounds = d->rounds;
    b->beam = d->beam;
    for (int c = 0; c < b->n; c++) {
        char k = d->map[c];
        b->kind[c] = k == '#' ? SM_LAND : k == 'L' ? SM_LIGHT : SM_SEA;
        b->cove[c] = -1;
        if (k == 'o') { b->cove[c] = (int8_t)b->coves; b->at[b->coves++] = (uint8_t)c; }
        if (k == 'L') b->light = (uint8_t)c;
        if (k == 'P') b->patrol = (uint8_t)c;
    }
    int lx = b->light % b->w, ly = b->light / b->w;
    for (int c = 0; c < b->n; c++) {
        int x = c % b->w, y = c / b->w;
        for (int k = 0; k < 4; k++) {
            int nx = x + DX[k], ny = y + DY[k], t = ny * b->w + nx;
            b->next[c][k] = (int8_t)(nx < 0 || ny < 0 || nx >= b->w || ny >= b->h || b->kind[t] != SM_SEA ? -1 : t);
        }
        b->way[c] = 255;
        if (b->kind[c] != SM_SEA) continue;
        int dark = 0;
        for (int r = 0; r < b->n && !dark; r++)
            dark = b->kind[r] == SM_LAND && hides(r % b->w - lx, r / b->w - ly, x - lx, y - ly);
        if (!dark) b->way[c] = (uint8_t)way_of(x - lx, y - ly);
    }
    memset(b->dist, 99, sizeof b->dist);
    for (int a = 0; a < b->n; a++) {
        if (b->kind[a] != SM_SEA) continue;
        uint8_t q[SM_CELLS];
        int head = 0, tail = 0;
        q[tail++] = (uint8_t)a;
        b->dist[a][a] = 0;
        while (head < tail) {
            int c = q[head++];
            for (int k = 0; k < 4; k++) {
                int t = b->next[c][k];
                if (t < 0 || b->dist[a][t] != 99) continue;
                b->dist[a][t] = (uint8_t)(b->dist[a][c] + 1);
                q[tail++] = (uint8_t)t;
            }
        }
    }
}

void smg_night(const smg_bay *b, smg_pos *p, int night)
{
    p->phase = SM_ENTER;
    p->night = (uint8_t)night;
    p->round = 0;
    p->boat = -1;
    p->beam = b->beam;
    p->patrol = b->patrol;
    p->landed = 0;
    memset(p->log, 0, sizeof p->log);
}

void smg_start(const smg_bay *b, smg_pos *p)
{
    memset(p, 0, sizeof *p);
    smg_night(b, p, 0);
}

int smg_side(const smg_pos *p)
{
    return p->phase == SM_KEEP ? !p->night : p->phase == SM_DAWN ? 1 : p->night;
}

int smg_between(const smg_bay *b, int beam, int patrol, int a, int c)
{
    int lit = -1;
    for (int k = 0; k < 4; k++) {
        int m = b->next[a][k];
        if (m < 0 || b->dist[m][c] != 1 || smg_near(b, patrol, m)) continue;
        if (!smg_lit(b, beam, m)) return m;
        if (lit < 0) lit = m;
    }
    return lit;
}

int smg_can_row(const smg_bay *b, int beam, int patrol, int a, int c, int *glimpse)
{
    if (glimpse) *glimpse = -1;
    if (b->dist[a][c] > 2 || smg_near(b, patrol, c)) return 0;
    if (b->dist[a][c] < 2) return 1;
    int m = smg_between(b, beam, patrol, a, c);
    if (glimpse && m >= 0 && smg_lit(b, beam, m)) *glimpse = m;
    return m < 0 ? 0 : 2;
}

static int turned(int a, int b)                 /* eighths of a turn between two ways */
{
    int d = (a - b) & 7;
    return d > 4 ? 8 - d : d;
}

int smg_reach(const smg_pos *p)
{
    int i = p->round - 1;
    if (i < 0) return SM_SAIL;
    const smg_round *r = &p->log[i];
    return r->seen >= 0 || r->glimpse >= 0 || (i && p->log[i - 1].seen2 >= 0) ? SM_CHASE : SM_SAIL;
}

static int legal(const smg_bay *b, const smg_pos *p, int m)
{
    if (m < 0 || m >= SM_MOVES) return 0;
    if (m == SM_GO) return p->phase == SM_DAWN;
    if (m >= SM_BEAM) return p->phase == SM_KEEP && m - SM_BEAM != p->beam && turned(m - SM_BEAM, p->beam) <= SM_TURN;
    if (m >= b->n || b->kind[m] != SM_SEA) return 0;
    if (p->phase == SM_ENTER) return m < b->w && !smg_near(b, p->patrol, m);
    if (p->phase == SM_ROW) return p->boat >= 0 && smg_can_row(b, p->beam, p->patrol, p->boat, m, NULL) != 0;
    return p->phase == SM_KEEP && b->dist[p->patrol][m] <= smg_reach(p);
}

int smg_moves(const smg_bay *b, const smg_pos *p, uint8_t *out)
{
    int n = 0;
    for (int m = 0; m < SM_MOVES; m++)
        if (legal(b, p, m)) out[n++] = (uint8_t)m;
    return n;
}

/* the second smuggler (night 1) is ahead for good: more crates, or as many and the last one sooner */
static int ahead(const smg_pos *p)
{
    return p->crates[1] > p->crates[0] || (p->crates[1] && p->crates[1] == p->crates[0] && p->last[1] < p->last[0]);
}

int smg_last_crate(const smg_bay *b, const smg_pos *p, int landed, int crates, int round)
{
    int n = 0;
    for (int k = 0; k < b->coves; k++) n += landed >> k & 1;
    if (n + 1 == b->coves) return 1;
    return p->night && (crates + 1 > p->crates[0] || (crates + 1 == p->crates[0] && round < p->last[0]));
}

static void dawn(smg_pos *p)
{
    if (!p->night) { p->phase = SM_DAWN; return; }
    p->phase = SM_OVER;
    p->over = ahead(p) ? 2 : p->crates[0] ? 1 : 3;   /* the second has to do better: he knew what to beat */
}

int smg_make(const smg_bay *b, smg_pos *p, int m)
{
    if (!legal(b, p, m)) return 0;
    if (p->phase == SM_DAWN) { smg_night(b, p, 1); return 1; }
    if (p->phase != SM_KEEP) {
        smg_round *r = &p->log[p->round++];
        int g = -1;
        r->from = p->boat;
        r->to = p->boat = (int8_t)m;
        r->fast = r->from >= 0 && smg_can_row(b, p->beam, p->patrol, r->from, m, &g) == 2;
        r->seen = (int8_t)(smg_lit(b, p->beam, m) ? m : -1);
        r->glimpse = (int8_t)g;
        r->beam = p->beam;
        r->patrol = p->patrol;
        r->kept = 0;
        r->seen2 = -1;
        int k = b->cove[m];
        r->cove = (int8_t)(k >= 0 && !(p->landed >> k & 1) ? k : -1);
        p->phase = SM_KEEP;
        if (r->cove >= 0) {
            int end = smg_last_crate(b, p, p->landed, p->crates[p->night], p->round);
            p->landed |= (uint8_t)(1 << k);
            p->crates[p->night]++;
            p->last[p->night] = p->round;
            if (end) dawn(p);
        }
        return 1;
    }
    if (m >= SM_BEAM) p->beam = (uint8_t)(m - SM_BEAM);
    else p->patrol = (uint8_t)m;
    smg_round *r = &p->log[p->round - 1];
    r->kept = 1;
    r->beam2 = p->beam;
    r->patrol2 = p->patrol;
    p->phase = SM_ROW;
    if (p->boat < 0) return 1;                  /* a view: the boat isn't known */
    if (smg_near(b, p->patrol, p->boat)) {
        p->caught[p->night] = 1;
        r->seen2 = p->boat;
        dawn(p);
        return 1;
    }
    r->seen2 = (int8_t)(smg_lit(b, p->beam, p->boat) ? p->boat : -1);
    if (p->round >= b->rounds) dawn(p);
    return 1;
}

int smg_wake(const smg_pos *p)
{
    int i = p->round - 2;                       /* the row before the last one */
    return i >= 0 && p->log[i].fast ? p->log[i].from : -1;
}

void smg_view(const smg_pos *p, int seat, smg_pos *out)
{
    *out = *p;
    if (seat == p->night || p->phase == SM_DAWN || p->phase == SM_OVER) return;   /* at dawn everything shows */
    out->boat = -1;
    for (int i = 0; i < p->round; i++) {
        smg_round *r = &out->log[i];
        if (i == p->round - 1) {                /* its foam and its crate's lantern come with the next row */
            r->fast = 0;
            if (r->cove >= 0) {
                out->landed &= (uint8_t)~(1 << r->cove);
                out->crates[p->night]--;
                out->last[p->night] = 0;
                for (int j = 0; j < i; j++)
                    if (p->log[j].cove >= 0) out->last[p->night] = (uint8_t)(j + 1);
                r->cove = -1;
            }
        }
        if (!r->fast) r->from = -1;
        r->to = r->seen;
    }
}

/* ---- a game ------------------------------------------------------------------------------------------------------ */
void smg_new(smg_game *g, int variant)
{
    memset(g, 0, sizeof *g);
    g->variant = (uint8_t)(variant >= 0 && variant < SM_VARIANTS ? variant : 0);
    smg_bay_make(&g->bay, g->variant);
    smg_start(&g->bay, &g->pos);
}

int smg_play(smg_game *g, int m)
{
    if (g->n >= SM_MAX_MOVES || !smg_make(&g->bay, &g->pos, m)) return 0;
    g->move[g->n++] = (uint8_t)m;
    return 1;
}

static const char WAYS[8][3] = {"N", "NE", "E", "SE", "S", "SW", "W", "NW"};

void smg_write(const smg_bay *b, int m, char *out)
{
    if (m == SM_GO) { strcpy(out, "go"); return; }
    if (m >= SM_BEAM && m < SM_GO) { strcpy(out, WAYS[m - SM_BEAM]); return; }
    int y = m / b->w + 1;
    *out++ = (char)('a' + m % b->w);
    if (y > 9) *out++ = '1';
    *out++ = (char)('0' + y % 10);
    *out = 0;
}

int smg_read(const smg_bay *b, const char *s, int len)
{
    char w[4] = "", t[4];
    if (len < 1 || len > 3) return -1;
    memcpy(w, s, (size_t)len);
    for (int m = 0; m < SM_MOVES; m++) {
        if (m >= b->n && m < SM_BEAM) continue;
        smg_write(b, m, t);
        if (!strcmp(w, t)) return m;
    }
    return -1;
}

int smg_script(smg_game *g, const char *s)
{
    while (*s) {
        while (*s == ' ' || *s == '\n') s++;
        int n = 0;
        while (s[n] && s[n] != ' ' && s[n] != '\n') n++;
        if (!n) break;
        int m = smg_read(&g->bay, s, n);
        if (m < 0 || !smg_play(g, m)) return 0;
        s += n;
    }
    return 1;
}
