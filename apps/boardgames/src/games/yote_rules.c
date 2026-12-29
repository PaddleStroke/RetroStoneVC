/*
 * Yoté's rules (yote.h): men set down, steps, jumps and the second man they take, the ends. No SDL.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <string.h>

#include "games/yote.h"

#define ALL ((1u << YOT_N) - 1)
#define COL(x) (0x1041041u << (x))              /* a column: its 5 holes */
#define EAST1 (ALL & ~COL(5))                   /* the holes with one more to the east; with two */
#define EAST2 (EAST1 & ~COL(4))
#define WEST1 (ALL & ~COL(0))
#define WEST2 (WEST1 & ~COL(1))

int yot_bits(uint32_t v)
{
    v -= v >> 1 & 0x55555555u;
    v = (v & 0x33333333u) + (v >> 2 & 0x33333333u);
    return (int)(((v + (v >> 4)) & 0x0f0f0f0fu) * 0x01010101u >> 24);
}

/* the men of `player` that can jump each way: 0 east, 1 west, 2 north, 3 south */
static void jumps(const yotpos *p, int player, uint32_t j[4])
{
    uint32_t me = p->men[player], foe = p->men[!player], no = ALL & ~(me | foe);
    j[0] = me & EAST2 & foe >> 1 & no >> 2;
    j[1] = me & WEST2 & foe << 1 & no << 2;
    j[2] = me & foe >> YOT_W & no >> 2 * YOT_W;
    j[3] = me & foe << YOT_W & no << 2 * YOT_W;
}

uint32_t yot_jumpers(const yotpos *p, int player)
{
    uint32_t j[4];
    jumps(p, player, j);
    return j[0] | j[1] | j[2] | j[3];
}

uint32_t yot_victims(const yotpos *p, int player)
{
    uint32_t j[4];
    jumps(p, player, j);
    return j[0] << 1 | j[1] >> 1 | j[2] << YOT_W | j[3] >> YOT_W;
}

static const int8_t WAY[4] = {1, -1, YOT_W, -YOT_W};

int yot_legal(const yotpos *p, yotmove *out)
{
    int n = 0;
    uint32_t me = p->men[p->side], foe = p->men[!p->side], no = ALL & ~(me | foe);
    if (p->taking) {
        for (int h = 0; h < YOT_N; h++)
            if (foe >> h & 1) out[n++] = (yotmove){YOT_TAKE, (uint8_t)h, (uint8_t)h};
        return n;
    }
    uint32_t j[4], s[4] = {me & EAST1 & no >> 1, me & WEST1 & no << 1, me & no >> YOT_W, me & no << YOT_W};
    jumps(p, p->side, j);
    for (int h = 0; h < YOT_N; h++) {
        if (me >> h & 1)
            for (int d = 0; d < 4; d++) {
                if (j[d] >> h & 1) out[n++] = (yotmove){YOT_JUMP, (uint8_t)h, (uint8_t)(h + 2 * WAY[d])};
                if (s[d] >> h & 1) out[n++] = (yotmove){YOT_STEP, (uint8_t)h, (uint8_t)(h + WAY[d])};
            }
        else if (p->hand[p->side] && no >> h & 1) out[n++] = (yotmove){YOT_PLACE, (uint8_t)h, (uint8_t)h};
    }
    return n;
}

void yot_make(yotpos *p, yotmove m)
{
    int me = p->side;
    p->quiet = m.kind == YOT_STEP ? (uint8_t)(p->quiet + 1) : 0;
    switch (m.kind) {
    case YOT_PLACE:
        p->men[me] |= 1u << m.to;
        p->hand[me]--;
        break;
    case YOT_TAKE:
        p->men[!me] &= ~(1u << m.to);
        p->taking = 0;
        break;
    case YOT_JUMP:
        p->men[!me] &= ~(1u << (m.from + m.to) / 2);
        p->men[me] ^= 1u << m.from | 1u << m.to;
        p->last = (uint8_t)(1 + me);
        p->taking = p->men[!me] != 0;
        if (p->taking) return;                  /* the same player takes the second one */
        break;
    default:
        p->men[me] ^= 1u << m.from | 1u << m.to;
    }
    p->side = (uint8_t)!me;
}

static int can_step(const yotpos *p)            /* the side to move: a man set down, a step (a jump: yot_jumpers) */
{
    uint32_t me = p->men[p->side], no = ALL & ~(me | p->men[!p->side]);
    if (p->hand[p->side] && no) return 1;
    return (me & ((EAST1 & no >> 1) | (WEST1 & no << 1) | no >> YOT_W | no << YOT_W)) != 0;
}

int yot_ahead(const yotpos *p)
{
    int d = yot_left(p, 0) - yot_left(p, 1);
    return d > 0 ? 0 : d < 0 ? 1 : p->last - 1;
}

int yot_over(const yotpos *p)
{
    if (p->taking) return YOT_PLAY;
    int a = yot_left(p, 0), b = yot_left(p, 1);
    if (!a) return YOT_WIN1;
    if (!b) return YOT_WIN0;
    int jump = yot_jumpers(p, p->side) != 0;
    if (a <= YOT_FEW && b <= YOT_FEW && !jump) return YOT_DRAW;
    if (p->quiet < YOT_QUIET && (jump || can_step(p))) return YOT_PLAY;
    int w = yot_ahead(p);
    return w < 0 ? YOT_DRAW : w ? YOT_WIN1 : YOT_WIN0;
}

int yot_hole(const char *s)
{
    int x = s[0] - 'a', y = s[0] ? s[1] - '1' : -1;
    return x >= 0 && y >= 0 && x < YOT_W && y < YOT_H ? YOT_AT(x, y) : -1;
}

void yot_name(yotmove m, char *s)
{
    if (m.kind == YOT_TAKE) *s++ = 'x';
    if (m.kind == YOT_STEP || m.kind == YOT_JUMP) {
        *s++ = (char)('a' + m.from % YOT_W);
        *s++ = (char)('1' + m.from / YOT_W);
    }
    *s++ = (char)('a' + m.to % YOT_W);
    *s++ = (char)('1' + m.to / YOT_W);
    *s = 0;
}

void yot_new(yotgame *g)
{
    memset(&g->pos[0], 0, sizeof g->pos[0]);
    g->pos[0].hand[0] = g->pos[0].hand[1] = YOT_MEN;
    g->ply = 0;
}

int yot_play(yotgame *g, yotmove m)
{
    yotmove l[YOT_MAX_MOVES];
    if (g->ply >= YOT_MAX_PLY || yot_over(yot_pos(g)) != YOT_PLAY) return 0;
    int n = yot_legal(yot_pos(g), l), i = 0;
    while (i < n && (l[i].kind != m.kind || l[i].from != m.from || l[i].to != m.to)) i++;
    if (i == n) return 0;
    g->pos[g->ply + 1] = g->pos[g->ply];
    yot_make(&g->pos[g->ply + 1], m);
    g->move[g->ply++] = m;
    return 1;
}

int yot_undo(yotgame *g)
{
    if (!g->ply) return 0;
    g->ply--;
    return 1;
}

int yot_read(const yotpos *p, const char **s, yotmove *m)
{
    const char *t = *s;
    while (*t == ' ') t++;
    int take = *t == 'x', a = yot_hole(t += take), b = -1;
    if (a < 0 || take != p->taking) return 0;
    t += 2;
    if (!take && *t && *t != ' ') {
        if ((b = yot_hole(t)) < 0) return 0;
        t += 2;
    }
    if (*t && *t != ' ') return 0;
    while (*t == ' ') t++;
    yotmove l[YOT_MAX_MOVES];
    int n = yot_legal(p, l);
    for (int i = 0; i < n; i++)
        if (b < 0 ? l[i].to == a && l[i].from == a : l[i].from == a && l[i].to == b) {
            *m = l[i];
            *s = t;
            return 1;
        }
    return 0;
}

int yot_script(yotgame *g, const char *s)
{
    yotmove m;
    while (*s == ' ') s++;
    while (*s)
        if (!yot_read(yot_pos(g), &s, &m) || !yot_play(g, m)) return 0;
    return 1;
}
