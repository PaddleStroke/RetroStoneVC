/*
 * Dot Siege: the rules (no SDL; tested by tests/dotsiege_test.c against two slower ways to find the fences). The
 * sheet, the notation and the rules: dotsiege.h.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 *
 * How the fences are found, for the player `who`, after a dot:
 *   1. the outside is flooded from the frame by side steps, stopped by who's live dots only: what it does not reach is
 *      fenced in;
 *   2. each pocket of it (joined by side steps) with a live enemy dot in it is taken. Its walls are who's dots beside
 *      it; the outside flooded again, stopped by those walls alone, leaves the pocket, its walls and all they surround
 *      (smaller fences, their insides): one patch;
 *   3. the patch's dots beside the outside are the fence, all the rest of it is inside. Walked round, they give the
 *      chain in order.
 * A dot reached by the outside is never taken, a dot not reached always is: nested fences and several at once need
 * nothing more. A fence's dots all touch the pocket by a side, so the enemy takes all of a fence with its inside, or
 * nothing of it.
 */
#include <stdio.h>
#include <string.h>

#include "games/dotsiege.h"

const int8_t DS_STEP[8] = {DS_ROW, DS_ROW + 1, 1, 1 - DS_ROW, -DS_ROW, -DS_ROW - 1, -1, DS_ROW - 1};

/* floods from point `from` by side steps over the points where wall[] is 0, marking them m; the frame counts as open.
 * Returns how many, their list in out (may be NULL) */
static int flood(const uint8_t *wall, uint8_t *mark, int from, uint8_t m, uint8_t *out)
{
    uint8_t queue[DS_PTS];
    int n = 0;
    queue[n++] = (uint8_t)from;
    mark[from] = m;
    for (int i = 0; i < n; i++)
        for (int d = 0; d < 8; d += 2) {
            int q = queue[i] + DS_STEP[d];
            if (q < 0 || q >= DS_PTS || mark[q] || wall[q]) continue;
            mark[q] = m;
            queue[n++] = (uint8_t)q;
        }
    if (out) memcpy(out, queue, (size_t)n);
    return n;
}

/* the patch's dots along the outside, in order: a walk along its border, the outside kept on the right. out[] is 0 on
 * the patch. */
static int walk(const uint8_t *out, uint8_t *chain, int cap)
{
    int p = 0, n = 0;
    while (p < DS_PTS && out[p]) p++;
    if (p == DS_PTS) return 0;
    /* p: the patch's first point in its lowest row: the side below it (d 4) is outside */
    int d = 4, p0 = p, d0 = d;                  /* standing on p, the outside in direction d */
    do {
        if (!n || chain[n - 1] != p) {
            if (n == cap) return n;
            chain[n++] = (uint8_t)p;
        }
        /* round p counterclockwise (seen y up): the next side along is d - 2; the corner between them is d - 1 */
        int corner = p + DS_STEP[(d + 7) & 7], side = p + DS_STEP[(d + 6) & 7];
        if (!out[corner]) { p = corner; d = (d + 2) & 7; }
        else if (!out[side]) p = side;
        else d = (d + 6) & 7;
    } while (p != p0 || d != d0);
    while (n > 1 && chain[n - 1] == chain[0]) n--;
    return n;
}

/* the pockets of who's fences with live enemy dots in them, taken; how many enemy dots */
static int take(ds_pos *p, int who, ds_fences *f)
{
    uint8_t wall[DS_PTS], out[DS_PTS] = {0};
    int total = 0, found = 0;
    for (int i = 0; i < DS_PTS; i++) wall[i] = (uint8_t)ds_live(p, i, who);
    flood(wall, out, 0, 1, NULL);
    for (int i = 0; i < DS_PTS; i++) {
        if (out[i] || !ds_live(p, i, !who)) continue;
        uint8_t pocket[DS_PTS], own[DS_PTS] = {0}, rest[DS_PTS] = {0};
        int n = flood(wall, out, i, 2, pocket), took = 0;
        for (int k = 0; k < n; k++)
            for (int d = 0; d < 8; d += 2) {
                int q = pocket[k] + DS_STEP[d];
                if (wall[q]) own[q] = 1;
            }
        flood(own, rest, 0, 1, NULL);
        ds_fence *t = f && found < DS_FENCES ? &f->f[found] : NULL;
        if (t) memset(t->in, 0, sizeof t->in);
        for (int q = 0; q < DS_PTS; q++) {
            if (rest[q]) continue;
            if (own[q] && (rest[q + DS_ROW] || rest[q - DS_ROW] || rest[q + 1] || rest[q - 1])) continue;
            took += ds_live(p, q, !who);
            p->land[q] = (uint8_t)(1 + who);
            if (t) t->in[q] = 1;
        }
        if (t) {
            t->who = (uint8_t)who;
            t->took = (int16_t)took;
            t->n = (uint8_t)walk(rest, t->chain, DS_MAX_DOTS);
        }
        found++;
        total += took;
    }
    if (f) {                                    /* a fence found first that a wider one swallowed: only the wider one */
        f->n = found < DS_FENCES ? found : DS_FENCES;
        for (int a = 0; a < f->n; a++)
            for (int b = 0; b < f->n; b++) {
                if (a == b) continue;
                int inside = 1;
                for (int q = 0; q < DS_PTS && inside; q++) inside = !f->f[a].in[q] || f->f[b].in[q];
                if (!inside) continue;
                f->f[b].took = (int16_t)(f->f[b].took + f->f[a].took);
                f->f[a] = f->f[--f->n];
                a--;
                break;
            }
    }
    return total;
}

static void count(ds_pos *p)
{
    p->took[0] = p->took[1] = p->left = 0;
    for (int i = 0; i < DS_PTS; i++) {
        if (ds_free(p, i)) p->left++;
        for (int who = 0; who < 2; who++) p->took[who] += p->dot[i] == 2 - who && p->land[i] == 1 + who;
    }
}

int ds_open(const ds_pos *p, int who)
{
    uint8_t wall[DS_PTS], out[DS_PTS] = {0};
    for (int i = 0; i < DS_PTS; i++) wall[i] = ds_live(p, i, who) || ds_free(p, i);
    flood(wall, out, 0, 1, NULL);
    for (int i = 0; i < DS_PTS; i++)
        if (!out[i] && ds_live(p, i, !who)) return 1;
    return 0;
}

void ds_blank(ds_pos *p, int w, int h)
{
    memset(p, 0, sizeof *p);
    p->w = (uint8_t)(w < 3 ? 3 : w > DS_MAX_W ? DS_MAX_W : w);
    p->h = (uint8_t)(h < 3 ? 3 : h > DS_MAX_H ? DS_MAX_H : h);
    memset(p->dot, DS_OFF, sizeof p->dot);
    for (int y = 0; y < p->h; y++)
        for (int x = 0; x < p->w; x++) p->dot[DS_PT(x, y)] = 0;
    count(p);
}

void ds_start(ds_pos *p, int w, int h)
{
    ds_blank(p, w, h);
    int x = (p->w - 1) / 2, y = (p->h - 1) / 2;
    p->dot[DS_PT(x, y)] = p->dot[DS_PT(x + 1, y + 1)] = 1;
    p->dot[DS_PT(x + 1, y)] = p->dot[DS_PT(x, y + 1)] = 2;
    count(p);
}

int ds_make(ds_pos *p, int pt, ds_fences *f)
{
    if (f) f->n = 0;
    if (p->over || pt < 0 || pt >= DS_PTS) return 0;
    if (pt == DS_STOP) {
        p->side ^= 1;
        if (++p->stops == 2) p->over = 1;
        return 1;
    }
    if (!ds_free(p, pt)) return 0;
    p->dot[pt] = (uint8_t)(1 + p->side);
    p->stops = 0;
    if (!take(p, p->side, f)) take(p, !p->side, f);   /* no fence closed: maybe a trap stepped into */
    count(p);
    p->side ^= 1;
    if (!p->left || (!ds_open(p, 0) && !ds_open(p, 1))) p->over = 1;
    return 1;
}

int ds_point(const ds_pos *p, const char *s, int *len)
{
    if (!strncmp(s, "stop", 4)) { *len = 4; return DS_STOP; }
    int x = s[0] - 'a', y = 0, k = 1;
    for (; s[k] >= '0' && s[k] <= '9' && k < 3; k++) y = 10 * y + s[k] - '0';
    *len = k;
    return x >= 0 && x < p->w && y >= 1 && y <= p->h ? DS_PT(x, y - 1) : -1;
}

void ds_name(int pt, char out[8])
{
    if (pt == DS_STOP) snprintf(out, 8, "stop");
    else snprintf(out, 8, "%c%d", (char)('a' + (DS_X(pt) & 15)), (DS_Y(pt) & 31) + 1);
}

void ds_new(ds_game *g, int w, int h)
{
    g->ply = 0;
    ds_start(&g->pos[0], w, h);
}

int ds_play(ds_game *g, int pt, ds_fences *f)
{
    if (f) f->n = 0;
    if (g->ply >= DS_MAX_PLY) return 0;
    ds_pos *next = &g->pos[g->ply + 1];
    *next = *ds_now(g);
    if (!ds_make(next, pt, f)) return 0;
    g->move[g->ply++] = (uint8_t)pt;
    return 1;
}

int ds_undo(ds_game *g)
{
    if (!g->ply) return 0;
    g->ply--;
    return 1;
}

int ds_script(ds_game *g, const char *s)
{
    while (*s) {
        if (*s == ' ') { s++; continue; }
        int len, pt = ds_point(ds_now(g), s, &len);
        if (pt < 0 || (s[len] && s[len] != ' ') || !ds_play(g, pt, NULL)) return 0;
        s += len;
    }
    return 1;
}
