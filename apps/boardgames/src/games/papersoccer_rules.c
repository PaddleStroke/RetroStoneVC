/*
 * Pencil Football: the rules (no SDL; tested by tests/papersoccer_test.c). The pitch, the notation and the rules:
 * papersoccer.h.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <string.h>

#include "games/papersoccer.h"

const int8_t PS_DX[8] = {0, 1, 1, 1, 0, -1, -1, -1}, PS_DY[8] = {1, 1, 0, -1, -1, -1, 0, 1};

/* a line may join (x, y) to (x1, y1): inside the pitch and not along its edge, or through a goal's mouth */
static int open_line(int w, int h, int x, int y, int x1, int y1)
{
    int m = w / 2, mouth = x >= m - 1 && x <= m + 1 && x1 >= m - 1 && x1 <= m + 1;
    if (y < 0 || y > h) {                       /* from a goal's far point: the same line seen from the pitch */
        int t = x; x = x1; x1 = t;
        t = y; y = y1; y1 = t;
        if (y < 0 || y > h) return 0;
    }
    if (x < 0 || x > w || x1 < 0 || x1 > w) return 0;
    if (y1 < 0 || y1 > h) return mouth && (x1 != x || x == m);   /* a goal's side walls go straight from the posts */
    if (x == x1 && (x == 0 || x == w)) return 0;
    if (y == y1 && (y == 0 || y == h)) return mouth;
    return 1;
}

void psc_start(psc_pos *p, int w, int h)
{
    memset(p, 0, sizeof *p);
    p->w = (uint8_t)(w < 4 ? 4 : w > PS_MAX_W ? PS_MAX_W : w & ~1);
    p->h = (uint8_t)(h < 4 ? 4 : h > PS_MAX_H ? PS_MAX_H : h & ~1);
    memset(p->used, 0xff, sizeof p->used);
    for (int y = 0; y <= p->h; y++)
        for (int x = 0; x <= p->w; x++) {
            uint8_t u = 0;
            for (int d = 0; d < 8; d++)
                if (!open_line(p->w, p->h, x, y, x + PS_DX[d], y + PS_DY[d])) u |= (uint8_t)(1u << d);
            p->used[PS_PT(x, y)] = u;
        }
    p->ball = (int16_t)PS_PT(p->w / 2, p->h / 2);
}

int psc_what(const psc_pos *p, int d)
{
    int q = psc_to(p->ball, d), g = psc_goal(p, q);
    if (g >= 0) return g == p->side ? PS_LOSES : PS_WINS;
    if (!p->used[q]) return PS_NEXT;
    return (p->used[q] | 1u << ((d + 4) & 7)) == 0xff ? PS_LOSES : PS_BOUNCE;
}

int psc_make(psc_pos *p, int d)
{
    if (d < 0 || d > 7 || !psc_can(p, d)) return 0;
    int what = psc_what(p, d), q = psc_to(p->ball, d);
    p->used[p->ball] |= (uint8_t)(1u << d);
    p->used[q] |= (uint8_t)(1u << ((d + 4) & 7));
    p->ball = (int16_t)q;
    if (what == PS_NEXT) p->side ^= 1;
    else if (what != PS_BOUNCE) p->over = (uint8_t)(1 + (what == PS_WINS ? p->side : !p->side));
    return 1;
}

static const char DIGIT[9] = "89632147";

int psc_dir(char c)
{
    const char *s = c ? strchr(DIGIT, c) : NULL;
    return s ? (int)(s - DIGIT) : -1;
}

char psc_digit(int d) { return DIGIT[d & 7]; }

void psc_new(psc_game *g, int w, int h)
{
    g->ply = 0;
    psc_start(&g->pos[0], w, h);
}

int psc_play(psc_game *g, int d)
{
    if (g->ply >= PS_MAX_LINES) return 0;
    psc_pos *next = &g->pos[g->ply + 1];
    *next = *psc_now(g);
    if (!psc_make(next, d)) return 0;
    g->dir[g->ply++] = (uint8_t)d;
    return 1;
}

int psc_undo(psc_game *g)
{
    if (!g->ply) return 0;
    g->ply--;
    return 1;
}

int psc_run(const psc_game *g)
{
    int n = 0;
    while (n < g->ply && g->pos[g->ply - 1 - n].side == g->pos[g->ply - 1].side) n++;
    return n;
}

int psc_script(psc_game *g, const char *s)
{
    for (; *s; s++)
        if (*s != ' ' && !psc_play(g, psc_dir(*s))) return 0;
    return 1;
}
