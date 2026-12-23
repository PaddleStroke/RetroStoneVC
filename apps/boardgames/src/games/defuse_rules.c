/*
 * Defuse the Bomb: the rules (defuse.h). The level's text read and checked (the board's traces followed cell to cell
 * into nets, the parts and their pins, the cables' directions, the order of the values), the values of a state, the
 * moves and the ticks (the capacitors' charges and pulses, the flip-flops turning over, the board timer), the solver
 * (the fewest moves, the ticks passing between them, never a change that lights DETONATE), the hint, undo, the
 * notation, and the rating the authoring tool and the test read.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "games/defuse.h"
#ifdef DF_NO_LEVELS                            /* (the authoring tool: it reads its own) */
const char *const df_levels[DF_LEVELS];
const uint8_t df_pars[DF_LEVELS];
const char *const df_pool[DF_RANDOM][DF_POOL];
const uint8_t df_pool_pars[DF_RANDOM][DF_POOL];
#else
#include "games/defuse_levels.h"
#include "games/defuse_pool.h"
#endif

static int fail(char *err, int size, const char *fmt, ...)
{
    if (err && size > 0) {
        va_list ap;
        va_start(ap, fmt);
        vsnprintf(err, (size_t)size, fmt, ap);
        va_end(ap);
    }
    return 0;
}

/* ---- the level's text ---------------------------------------------------------------------------------------------- */
#define BIT(d) (1u << (d))
#define OPP(d) (((d) + 4) & 7)
#define ORTHO(d) (!((d) & 1))

/* a trace character's ways; 0: not one */
static unsigned fixed_mask(char c)
{
    switch (c) {
    case '-': return BIT(DFD_E) | BIT(DFD_W);
    case '|': return BIT(DFD_N) | BIT(DFD_S);
    case '/': return BIT(DFD_NE) | BIT(DFD_SW);
    case '\\': return BIT(DFD_NW) | BIT(DFD_SE);
    }
    return 0;
}
static int hole(char c) { return c == 'o' || c == '!' || (c >= '1' && c <= '9'); }   /* through both layers */
static int derived(char c) { return c == '.' || c == '*' || hole(c); }
static int is_part(char c) { return ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')) && c != 'x' && c != 'o'; }
static int popc(unsigned m) { int n = 0; for (; m; m &= m - 1) n++; return n; }

static int uf[DF_H * DF_W * 2];
static int uf_find(int a) { while (uf[a] != a) a = uf[a] = uf[uf[a]]; return a; }
static void uf_join(int a, int b) { a = uf_find(a); b = uf_find(b); if (a != b) uf[b] = a; }

typedef struct { char letter; int role, kind, num, side, npins; char pins[4]; } legend;

/* the order the values are found in (every part after the parts driving its inputs); 0: a loop */
static int order_parts(df_level *D)
{
    int done[DF_PARTS] = {0}, n = 0;
    for (int guard = 0; n < D->nparts && guard <= D->nparts; guard++)
        for (int i = 0; i < D->nparts; i++) {
            if (done[i]) continue;
            int ready = 1;
            for (int k = 0; k < D->p[i].nin; k++) {
                int dv = D->driver[D->p[i].in[k]];
                if (dv != DF_NONE && !done[dv]) ready = 0;
            }
            if (ready) { done[i] = 1; D->order[n++] = i; }
        }
    return n == D->nparts;
}

static int kind_of(const char *k, int *role, int *kind)
{
    static const char *const G[6] = {"NOT", "AND", "OR", "XOR", "NAND", "NOR"};
    for (int i = 0; i < 6; i++)
        if (!strcmp(k, G[i])) { *role = DF_GATE; *kind = i; return 1; }
    *kind = 0;
    if (!strcmp(k, "SW")) *role = DF_SW;
    else if (!strcmp(k, "BAT")) *role = DF_BATTERY;
    else if (!strcmp(k, "TIMER")) *role = DF_TIMER;
    else if (!strcmp(k, "FF")) *role = DF_FLIP;
    else if (!strcmp(k, "CAP")) *role = DF_CAP;
    else return 0;
    return 1;
}

static int side_of(char c)
{
    return c == '^' ? DFD_N : c == '>' ? DFD_E : c == 'v' ? DFD_S : c == '<' ? DFD_W : -1;
}

/* a pin's place on its part: the side it is on (DFD_*), its offset along that side, the side's length */
static void pin_place(const df_part *p, const df_pin *q, int *side, int *at, int *len)
{
    *side = OPP(q->way);
    int ns = *side == DFD_N || *side == DFD_S;
    *at = ns ? q->x - p->x : q->y - p->y;
    *len = ns ? p->w : p->h;
}

/* the footprint: the pins where a real part has them (an output in the middle of its side, the inputs facing it:
 * one in the middle, two at the ends, three at the ends and the middle; a source's one pin in a side's middle) */
static int footprint(df_level *D, int i, char *err, int errsize)
{
    df_part *p = &D->p[i];
    int nin = 0, nout = 0, ins = 0;
    for (int k = 0; k < D->npins; k++) {
        const df_pin *q = &D->pin[k];
        if (q->part != i) continue;
        int side, at, len;
        pin_place(p, q, &side, &at, &len);
        if (p->role == DF_MODULE) {
            if (side != DFD_S) return fail(err, errsize, "M: a pin off its lower side");
            continue;
        }
        if (q->out) {
            if (len % 2 == 0 || at != len / 2) return fail(err, errsize, "%c: its output off its side's middle", p->letter);
            if (p->role == DF_SW || p->role == DF_BATTERY || p->role == DF_TIMER) p->side = (uint8_t)side;
            nout++;
            continue;
        }
        if (side != OPP(p->side)) return fail(err, errsize, "%c: an input off the side facing its output", p->letter);
        ins |= 1 << at;
        nin++;
        if (len != 1 && len != 3) return fail(err, errsize, "%c: a side of %d (1 or 3)", p->letter, len);
    }
    if (p->role == DF_MODULE) return 1;
    if (nout != 1) return fail(err, errsize, "%c: %d output pins (one wanted)", p->letter, nout);
    if (!nin) return 1;
    int len = p->side == DFD_N || p->side == DFD_S ? p->w : p->h;
    int want = len == 1 ? 1 : nin == 1 ? 2 : nin == 2 ? 5 : 7;
    if (ins != want) return fail(err, errsize, "%c: its inputs not in their places", p->letter);
    return 1;
}

int df_parse(const char *src, df_level *D, char *err, int errsize)
{
    memset(D, 0, sizeof *D);
    D->secs = DF_SECS;
    D->timer = -1;
    D->module = -1;
    D->det = -1;
    D->layers = 1;
    legend LG[DF_PARTS];
    int nl = 0, grid = -1, rows[2] = {0, 0};
    /* the lines */
    for (const char *s = src; *s;) {
        const char *e = strchr(s, '\n');
        int n = e ? (int)(e - s) : (int)strlen(s);
        char line[128];
        if (n > 0 && s[n - 1] == '\r') n--;
        if (n < 0 || n >= (int)sizeof line) return fail(err, errsize, "a line too long");
        memcpy(line, s, (size_t)n);
        line[n] = 0;
        s = e ? e + 1 : s + strlen(s);
        if (grid >= 0) {
            if (!strcmp(line, "=")) {
                if (grid) return fail(err, errsize, "a third layer");
                grid = 1;
                D->layers = 2;
                continue;
            }
            if (rows[grid] >= DF_H) return fail(err, errsize, "more than %d rows", DF_H);
            if (n > DF_W) return fail(err, errsize, "row %d: more than %d columns", rows[grid] + 1, DF_W);
            memcpy(D->map[grid][rows[grid]], line, (size_t)n + 1);
            if (n > D->w) D->w = n;
            rows[grid]++;
            continue;
        }
        if (line[0] == '#' || !line[0]) continue;
        if (!strcmp(line, "=")) { grid = 0; continue; }
        if (line[0] == 'T' && line[1] >= '0' && line[1] <= '9') {
            D->secs = atoi(line + 1);
            if (D->secs < 10 || D->secs > 600) return fail(err, errsize, "a bad countdown");
            continue;
        }
        if (!is_part(line[0]) || line[1] != ':' || nl >= DF_PARTS) return fail(err, errsize, "a bad line: %s", line);
        legend *l = &LG[nl];
        memset(l, 0, sizeof *l);
        l->letter = line[0];
        l->side = -1;
        for (int k = 0; k < nl; k++)
            if (LG[k].letter == l->letter) return fail(err, errsize, "%c twice", l->letter);
        char tok[4][16];
        int nt = sscanf(line + 2, "%15s %15s %15s %15s", tok[0], tok[1], tok[2], tok[3]);
        if (nt < 1) return fail(err, errsize, "%c: nothing", l->letter);
        if (l->letter == 'M') {
            l->role = DF_MODULE;
            for (int k = 0; k < nt; k++) {
                if (strlen(tok[k]) != 1 || !strchr("PAB", tok[k][0])) return fail(err, errsize, "M: a bad pin");
                l->pins[l->npins++] = tok[k][0];
            }
            nl++;
            continue;
        }
        if (!kind_of(tok[0], &l->role, &l->kind)) return fail(err, errsize, "%c: no kind %s", l->letter, tok[0]);
        int t = 1;
        if (l->role == DF_SW || l->role == DF_TIMER || l->role == DF_FLIP || l->role == DF_CAP) {
            if (t >= nt) return fail(err, errsize, "%c: its number", l->letter);
            l->num = atoi(tok[t++]);
        }
        if (l->role == DF_GATE || l->role == DF_FLIP || l->role == DF_CAP) {
            if (t >= nt || (l->side = side_of(tok[t][0])) < 0) return fail(err, errsize, "%c: its output's side", l->letter);
            t++;
        }
        if (t != nt) return fail(err, errsize, "%c: too much", l->letter);
        if ((l->role == DF_SW || l->role == DF_FLIP) && l->num > 1) return fail(err, errsize, "%c: 0 or 1", l->letter);
        if (l->role == DF_CAP && (l->num < 2 || l->num > 15)) return fail(err, errsize, "%c: a size 2..15", l->letter);
        if (l->role == DF_TIMER && (l->num < 1 || l->num > 60)) return fail(err, errsize, "%c: 1..60 s", l->letter);
        nl++;
    }
    D->h = rows[0];
    if (!D->h) return fail(err, errsize, "no board");
    if (D->layers == 2 && rows[1] > rows[0]) return fail(err, errsize, "the layers' rows differ");   /* (fewer: blank) */
    int W = D->w, H = D->h, L = D->layers;
    for (int l = 0; l < 2; l++)
        for (int y = 0; y < H; y++) {
            int n = (int)strlen(D->map[l][y]);
            memset(D->map[l][y] + n, ' ', (size_t)(W - n));
            D->map[l][y][W] = 0;
        }
#define AT(l, x, y) ((x) >= 0 && (y) >= 0 && (x) < W && (y) < H ? D->map[l][y][x] : ' ')
    /* the cells: a part the same on both layers, nothing under it; a trace character's ways */
    for (int l = 0; l < L; l++)
        for (int y = 0; y < H; y++)
            for (int x = 0; x < W; x++) {
                char c = D->map[l][y][x], top = D->map[0][y][x];
                if (l && is_part(top) != is_part(c)) return fail(err, errsize, "row %d col %d: the layers' parts differ", y + 1, x + 1);
                if (c == ' ' || is_part(c)) continue;
                if ((D->mask[y][x][l] = (uint8_t)fixed_mask(c)) != 0) continue;
                if (!derived(c)) return fail(err, errsize, "row %d col %d: '%c'?", y + 1, x + 1, c);
                char o = L == 2 ? D->map[!l][y][x] : ' ';
                if (hole(c) && o != c && o != ' ') return fail(err, errsize, "row %d col %d: a hole on a trace", y + 1, x + 1);
                if (!hole(c) && hole(o)) return fail(err, errsize, "row %d col %d: a hole on a trace", y + 1, x + 1);
            }
    for (int l = 0; l < L; l++)
        for (int y = 0; y < H; y++)
            for (int x = 0; x < W; x++) {
                char c = D->map[l][y][x];
                if (!derived(c)) continue;
                unsigned m = 0;
                for (int d = 0; d < 8; d++) {
                    char n = AT(l, x + df_dx[d], y + df_dy[d]);
                    if (fixed_mask(n) ? (fixed_mask(n) & BIT(OPP(d))) != 0 : derived(n)) m |= BIT(d);
                }
                D->mask[y][x][l] = (uint8_t)m;
                int k = popc(m);
                if (c == '.' && k != 2) return fail(err, errsize, "row %d col %d: a bend of %d ways", y + 1, x + 1, k);
                if (c == '*' && k < 3) return fail(err, errsize, "row %d col %d: a junction of %d ways", y + 1, x + 1, k);
            }
    int ndet = 0;
    for (int y = 0; y < H; y++)                 /* the holes: a via, a pad, the detonator's, through both layers */
        for (int x = 0; x < W; x++) {
            char c = D->map[0][y][x], b = L == 2 ? D->map[1][y][x] : ' ';
            if (!hole(c) && !hole(b)) continue;
            int both = hole(c) && b == c, k0 = popc(D->mask[y][x][0]), k1 = popc(D->mask[y][x][1]);
            char h = hole(c) ? c : b;
            if (h == 'o') {
                if (both && (!k0 || !k1)) return fail(err, errsize, "row %d col %d: a via with a bare side", y + 1, x + 1);
                /* (a via on one layer alone is a trace going nowhere: refused) */
                if (!both) return fail(err, errsize, "row %d col %d: a dead end (a trace to nowhere)", y + 1, x + 1);
                D->via[y][x] = 1;
            } else if (h == '!') {
                if (k0 + k1 != 1) return fail(err, errsize, "row %d col %d: the detonator's pad of %d ways", y + 1, x + 1, k0 + k1);
                if (x && y != H - 1 && x != W - 1) return fail(err, errsize, "the detonator's pad off the board's edge");
                ndet++;
            } else if (!k0 && !k1) {
                return fail(err, errsize, "row %d col %d: a pad on no trace", y + 1, x + 1);
            }
        }
    if (ndet != 1) return fail(err, errsize, "%d detonator's pads (one wanted)", ndet);
    /* the traces followed: every way meets a way back, a dot, or a part's side (a pin) */
    for (int i = 0; i < W * H * 2; i++) uf[i] = i;
    struct { int x, y, l, d; char letter; } P[DF_PINS];
    int np = 0;
    for (int l = 0; l < L; l++)
        for (int y = 0; y < H; y++)
            for (int x = 0; x < W; x++) {
                char c = D->map[l][y][x];
                if (derived(c)) {               /* two dots side by side join (a bend after a bend, at a slant too) */
                    for (int d = 0; d < 8; d++)
                        if ((D->mask[y][x][l] & BIT(d)) && derived(AT(l, x + df_dx[d], y + df_dy[d])))
                            uf_join((y * W + x) * 2 + l, ((y + df_dy[d]) * W + x + df_dx[d]) * 2 + l);
                    if (l == 0 && hole(c) && L == 2 && D->map[1][y][x] == c) uf_join((y * W + x) * 2, (y * W + x) * 2 + 1);
                    continue;
                }
                for (int d = 0; d < 8; d++) {
                    if (!(D->mask[y][x][l] & BIT(d))) continue;
                    int nx = x + df_dx[d], ny = y + df_dy[d];
                    char n = AT(l, nx, ny);
                    if (fixed_mask(n)) {
                        if (!(fixed_mask(n) & BIT(OPP(d))))
                            return fail(err, errsize, "row %d col %d: '%c' runs into '%c'", y + 1, x + 1, c, n);
                        uf_join((y * W + x) * 2 + l, (ny * W + nx) * 2 + l);
                    } else if (derived(n)) {
                        uf_join((y * W + x) * 2 + l, (ny * W + nx) * 2 + l);
                    } else if (is_part(n)) {
                        if (!ORTHO(d)) return fail(err, errsize, "row %d col %d: a pin at a slant", y + 1, x + 1);
                        if (np >= DF_PINS) return fail(err, errsize, "too many pins");
                        for (int k = 0; k < np; k++)
                            if (P[k].x == x && P[k].y == y && P[k].d == d)   /* (the other layer's) */
                                return fail(err, errsize, "row %d col %d: a pin twice", y + 1, x + 1);
                        P[np].x = x, P[np].y = y, P[np].l = l, P[np].d = d, P[np].letter = n;
                        np++;
                    } else {
                        return fail(err, errsize, "row %d col %d: '%c' runs into nothing", y + 1, x + 1, c);
                    }
                }
            }
    /* two slants crossing between cells on one layer: refused (no two traces cross on a layer) */
    for (int l = 0; l < L; l++)
        for (int y = 0; y + 1 < H; y++)
            for (int x = 0; x + 1 < W; x++)
                if ((D->mask[y][x][l] & BIT(DFD_SE)) && (D->mask[y][x + 1][l] & BIT(DFD_SW)))
                    return fail(err, errsize, "row %d col %d: slants crossing on a layer", y + 1, x + 1);
    /* the nets, numbered in reading order */
    int id[DF_H * DF_W * 2];
    for (int i = 0; i < W * H * 2; i++) id[i] = -1;
    memset(D->net, DF_NONE, sizeof D->net);
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++)
            for (int l = 0; l < L; l++) {
                if (!D->mask[y][x][l]) continue;
                int r = uf_find((y * W + x) * 2 + l);
                if (id[r] < 0) {
                    if (D->nnets >= DF_NETS) return fail(err, errsize, "too many nets");
                    id[r] = D->nnets++;
                }
                D->net[y][x][l] = (uint8_t)id[r];
            }
    memset(D->driver, DF_NONE, sizeof D->driver);
    /* the parts: rectangles of their letters */
    for (int k = 0; k < nl; k++) {
        legend *l = &LG[k];
        int x0 = W, y0 = H, x1 = -1, y1 = -1, n = 0;
        for (int y = 0; y < H; y++)
            for (int x = 0; x < W; x++)
                if (D->map[0][y][x] == l->letter) {
                    n++;
                    if (x < x0) x0 = x;
                    if (y < y0) y0 = y;
                    if (x > x1) x1 = x;
                    if (y > y1) y1 = y;
                }
        if (!n) return fail(err, errsize, "%c: not on the board", l->letter);
        if (n != (x1 - x0 + 1) * (y1 - y0 + 1)) return fail(err, errsize, "%c: not a rectangle", l->letter);
        df_part *p = &D->p[D->nparts];
        p->role = (uint8_t)l->role;
        p->kind = (uint8_t)l->kind;
        p->letter = l->letter;
        p->x = (int8_t)x0, p->y = (int8_t)y0, p->w = (int8_t)(x1 - x0 + 1), p->h = (int8_t)(y1 - y0 + 1);
        p->num = (uint8_t)l->num;
        p->side = (uint8_t)(l->side < 0 ? 0 : l->side);
        p->idx = -1;
        if (l->role == DF_MODULE) D->module = D->nparts;
        D->nparts++;
    }
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            char c = D->map[0][y][x];
            if (!is_part(c)) continue;
            int k = 0;
            while (k < nl && LG[k].letter != c) k++;
            if (k == nl) return fail(err, errsize, "row %d col %d: no part %c", y + 1, x + 1, c);
        }
    if (D->module < 0) return fail(err, errsize, "no module");
    /* the pins: a source's out; a gate's on its output's side out; the module's in, left to right */
    for (int k = 0; k < np; k++) {
        int pi = 0;
        while (D->p[pi].letter != P[k].letter) pi++;
        df_part *p = &D->p[pi];
        int side = OPP(P[k].d), net = D->net[P[k].y][P[k].x][P[k].l];
        int out = p->role == DF_SW || p->role == DF_BATTERY || p->role == DF_TIMER ||
                  ((p->role == DF_GATE || p->role == DF_FLIP || p->role == DF_CAP) && side == p->side);
        D->pin[D->npins++] = (df_pin){(int8_t)P[k].x, (int8_t)P[k].y, (uint8_t)pi, (uint8_t)P[k].d, (uint8_t)net,
                                      (uint8_t)out, (uint8_t)P[k].l};
        if (out) {
            if (p->nout >= 4) return fail(err, errsize, "%c: too many outputs", p->letter);
            p->out[p->nout++] = (uint8_t)net;
            if (D->driver[net] != DF_NONE)
                return fail(err, errsize, "row %d col %d: a net driven twice", P[k].y + 1, P[k].x + 1);
            D->driver[net] = (uint8_t)pi;
        } else if (p->role != DF_MODULE) {
            if (p->nin >= 3) return fail(err, errsize, "%c: too many inputs", p->letter);
            p->in[p->nin++] = (uint8_t)net;
        }
    }
    memset(D->mpin, DF_NONE, sizeof D->mpin);
    {
        df_part *m = &D->p[D->module];
        int pins[4], n = 0;
        for (int k = 0; k < D->npins; k++)
            if (D->pin[k].part == D->module) {
                int j = n++;
                if (n > 3) return fail(err, errsize, "M: too many pins");
                while (j > 0 && D->pin[pins[j - 1]].x > D->pin[k].x) {
                    pins[j] = pins[j - 1];
                    j--;
                }
                pins[j] = k;
            }
        int want = 0;
        const char *names = NULL;
        for (int k = 0; k < nl; k++)
            if (LG[k].role == DF_MODULE) { want = LG[k].npins; names = LG[k].pins; }
        if (n != want) return fail(err, errsize, "M: %d pins on the board, %d named", n, want);
        for (int k = 0; k < n; k++) {
            int which = names[k] == 'P' ? DF_PIN_P : names[k] == 'A' ? DF_PIN_A : DF_PIN_B;
            if (D->mpin[which] != DF_NONE) return fail(err, errsize, "M: a pin named twice");
            D->mpin[which] = D->pin[pins[k]].net;
            m->in[m->nin++] = D->pin[pins[k]].net;
        }
        if (D->mpin[DF_PIN_P] == DF_NONE || D->mpin[DF_PIN_A] == DF_NONE) return fail(err, errsize, "M: POWER and A needed");
    }
    for (int y = 0; y < H; y++)                 /* the detonator: its pad's net, a part of its own */
        for (int x = 0; x < W; x++) {
            if (D->map[0][y][x] != '!' && D->map[L - 1][y][x] != '!') continue;
            if (D->nparts >= DF_PARTS) return fail(err, errsize, "too many parts");
            df_part *p = &D->p[D->nparts];
            p->role = DF_DET;
            p->letter = '!';
            p->x = (int8_t)x, p->y = (int8_t)y, p->w = p->h = 1;
            p->idx = -1;
            p->nin = 1;
            p->in[0] = D->net[y][x][D->mask[y][x][0] ? 0 : 1];
            p->side = (uint8_t)(y == H - 1 ? DFD_S : x == 0 ? DFD_W : DFD_E);
            D->mpin[DF_PIN_D] = p->in[0];
            D->det = D->nparts++;
        }
    for (int i = 0; i < D->nparts; i++) {
        df_part *p = &D->p[i];
        int one = p->role == DF_FLIP || p->role == DF_CAP || (p->role == DF_GATE && p->kind == DF_NOT);
        if (p->role == DF_MODULE || p->role == DF_DET) continue;
        if (!p->nout) return fail(err, errsize, "%c: no output", p->letter);
        if (one && p->nin != 1) return fail(err, errsize, "%c: %d inputs (1 wanted)", p->letter, p->nin);
        if (p->role == DF_GATE && !one && (p->nin < 2 || p->nin > 3))
            return fail(err, errsize, "%c: %d inputs (2 or 3 wanted)", p->letter, p->nin);
        if (p->role == DF_TIMER) {
            if (D->timer >= 0) return fail(err, errsize, "two board timers");
            D->timer = i;
        }
    }
    for (int i = 0; i < D->nparts; i++)
        if (D->p[i].role != DF_DET && !footprint(D, i, err, errsize)) return 0;
    /* the cables: two pads of a digit; the end whose net is driven feeds the other */
    int cab_net[10][2], cab_xy[10][4], cab_n[10] = {0}, top = 0;
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            char c = D->map[0][y][x];
            if (c < '1' || c > '9') c = D->map[L - 1][y][x];
            if (c < '1' || c > '9') continue;
            int k = c - '0';
            if (cab_n[k] >= 2) return fail(err, errsize, "cable %d: more than two pads", k);
            cab_net[k][cab_n[k]] = D->net[y][x][D->mask[y][x][0] ? 0 : 1];
            cab_xy[k][2 * cab_n[k]] = x;
            cab_xy[k][2 * cab_n[k] + 1] = y;
            cab_n[k]++;
            if (k > top) top = k;
        }
    if (top > DF_MAXCUT) return fail(err, errsize, "too many cables");
    int dir[10];
    for (int k = 1; k <= top; k++) {
        if (cab_n[k] != 2) return fail(err, errsize, "cable %d: %d pads", k, cab_n[k]);
        if (cab_net[k][0] == cab_net[k][1]) return fail(err, errsize, "cable %d: both ends on one trace", k);
        dir[k] = -1;
    }
    for (int changed = 1, last = 0; changed || !last;) {
        if (!changed) last = 1;             /* (the floating ones last: a to b) */
        changed = 0;
        for (int k = 1; k <= top; k++) {
            if (dir[k] >= 0) continue;
            int da = D->driver[cab_net[k][0]] != DF_NONE, db = D->driver[cab_net[k][1]] != DF_NONE;
            if (da && db) return fail(err, errsize, "cable %d: both ends driven", k);
            if (!da && !db && !last) continue;
            dir[k] = db ? 1 : 0;
            if (D->nparts >= DF_PARTS) return fail(err, errsize, "too many parts");
            df_part *p = &D->p[D->nparts];
            p->role = DF_CABLE;
            p->letter = (char)('0' + k);
            p->idx = (int8_t)(k - 1);
            p->nin = 1;
            p->in[0] = (uint8_t)cab_net[k][dir[k]];
            p->nout = 1;
            p->out[0] = (uint8_t)cab_net[k][!dir[k]];
            D->driver[p->out[0]] = (uint8_t)D->nparts;
            D->cut[k - 1] = D->nparts;
            int a = dir[k];
            D->cg[k - 1] = (df_cablegeo){(int8_t)cab_xy[k][2 * a], (int8_t)cab_xy[k][2 * a + 1],
                                         (int8_t)cab_xy[k][2 * !a], (int8_t)cab_xy[k][2 * !a + 1]};
            D->nparts++;
            changed = 1;
            last = 0;
        }
    }
    D->ncut = top;
    if (!order_parts(D)) return fail(err, errsize, "a loop through the logic");
    /* every trace runs from a pin to pins: driven, and taken by a part, the module or the detonator; every part
     * matters (it reaches the module or DETONATE through the logic) */
    {
        uint8_t fed[DF_NETS] = {0}, need[DF_NETS] = {0};
        for (int i = 0; i < D->nparts; i++)
            for (int k = 0; k < D->p[i].nin; k++) fed[D->p[i].in[k]] = 1;
        for (int k = 0; k < D->nnets; k++) {
            if (D->driver[k] == DF_NONE) return fail(err, errsize, "a trace nobody drives");
            if (!fed[k]) return fail(err, errsize, "%c: a trace that feeds nothing", D->p[D->driver[k]].letter);
        }
        int use[DF_PARTS] = {0};
        for (int k = 0; k < D->p[D->module].nin; k++) need[D->p[D->module].in[k]] = 1;
        need[D->mpin[DF_PIN_D]] = 1;
        for (int j = D->nparts - 1; j >= 0; j--) {   /* (the order backwards: a part's sinks before it) */
            const df_part *p = &D->p[D->order[j]];
            if (p->role == DF_MODULE || p->role == DF_DET) continue;
            for (int k = 0; k < p->nout; k++) use[D->order[j]] |= need[p->out[k]];
            if (use[D->order[j]])
                for (int k = 0; k < p->nin; k++) need[p->in[k]] = 1;
        }
        for (int i = 0; i < D->nparts; i++)
            if (D->p[i].role != DF_MODULE && D->p[i].role != DF_DET && !use[i])
                return fail(err, errsize, "%c: a part that reaches neither the module nor DETONATE", D->p[i].letter);
    }
    /* the numbers: switches, flip-flops, capacitors in reading order (the parts are in the legend's order) */
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++)
            for (int i = 0; i < D->nparts; i++) {
                df_part *p = &D->p[i];
                if (p->role == DF_CABLE || p->role == DF_DET || p->x != x || p->y != y) continue;
                if (p->role == DF_SW) {
                    if (D->nsw >= DF_MAXSW) return fail(err, errsize, "too many switches");
                    p->idx = (int8_t)D->nsw;
                    D->sw[D->nsw++] = i;
                } else if (p->role == DF_FLIP) {
                    if (D->nff >= DF_MAXFF) return fail(err, errsize, "too many flip-flops");
                    p->idx = (int8_t)D->nff;
                    D->ff[D->nff++] = i;
                } else if (p->role == DF_CAP) {
                    if (D->ncap >= DF_MAXCAP) return fail(err, errsize, "too many capacitors");
                    p->idx = (int8_t)D->ncap;
                    D->cap[D->ncap++] = i;
                }
            }
#undef AT
    return 1;
}

df_state df_start(const df_level *D)
{
    df_state s;
    memset(&s, 0, sizeof s);
    for (int i = 0; i < D->nsw; i++)
        if (D->p[D->sw[i]].num) s.sw |= (uint8_t)(1u << i);
    for (int k = 0; k < D->nff; k++)
        if (D->p[D->ff[k]].num) s.ff |= (uint8_t)(1u << k);
    s.tmr = D->timer >= 0 ? D->p[D->timer].num : 0;
    return s;
}

/* ---- the values ---------------------------------------------------------------------------------------------------- */
static int gate(int kind, const uint8_t *in, int n)
{
    int a = 1, o = 0, x = 0;
    for (int i = 0; i < n; i++) { a &= in[i]; o |= in[i]; x ^= in[i]; }
    switch (kind) {
    case DF_NOT: return !in[0];
    case DF_AND: return a;
    case DF_OR: return o;
    case DF_XOR: return x;
    case DF_NAND: return !a;
    default: return !o;
    }
}

void df_eval(const df_level *D, df_state *st, const uint8_t *before, unsigned fire, df_values *v)
{
    memset(v->net, 0, sizeof v->net);
    for (int o = 0; o < D->nparts; o++) {
        int i = D->order[o];
        const df_part *p = &D->p[i];
        uint8_t in[3] = {0, 0, 0};
        for (int s = 0; s < p->nin; s++) in[s] = v->net[p->in[s]];
        int k = p->idx, out = 0;
        switch (p->role) {
        case DF_SW: out = st->sw >> k & 1; break;
        case DF_BATTERY: out = 1; break;
        case DF_TIMER: out = st->tmr == 0; break;
        case DF_FLIP:
            v->ffin[k] = in[0];
            if (before && in[0] && !before[k]) st->ff ^= (uint8_t)(1u << k);
            out = st->ff >> k & 1;
            break;
        case DF_CAP:
            v->capin[k] = in[0];
            out = fire >> k & 1;
            break;
        case DF_GATE: out = gate(p->kind, in, p->nin); break;
        case DF_CABLE: out = in[0] && !(st->cut >> k & 1); break;
        default: out = 0;
        }
        v->out[i] = (uint8_t)out;
        for (int s = 0; s < p->nout; s++) v->net[p->out[s]] = (uint8_t)out;
    }
    for (int k = 0; k < 4; k++) v->pin[k] = D->mpin[k] == DF_NONE ? 1 : v->net[D->mpin[k]];
    v->powered = v->pin[DF_PIN_P];
    v->det = v->powered && v->pin[DF_PIN_D];
    v->disarm = v->powered && v->pin[DF_PIN_A] && v->pin[DF_PIN_B];
    v->win = !v->det && (!v->powered || v->disarm);
}

static int outcome(const df_values *v) { return v->det ? DF_LOST : v->win ? DF_WON : DF_SAFE; }

static void step(df_steps *st, const df_values *v, int origin)
{
    if (!st || st->n >= DF_STEPS) return;
    st->v[st->n] = *v;
    st->origin[st->n++] = origin;
}

int df_tick(const df_level *D, df_state *s, df_steps *st)
{
    df_values b, v;
    if (st) st->n = 0;
    df_eval(D, s, NULL, 0, &b);
    int origin = -1;
    if (s->tmr > 0 && --s->tmr == 0) origin = D->timer;
    unsigned fire = 0;
    for (int k = 0; k < D->ncap; k++) {
        if (!b.capin[k]) { s->ch[k] = 0; continue; }
        if (++s->ch[k] >= D->p[D->cap[k]].num) {
            fire |= 1u << k;
            s->ch[k] = 0;
            origin = D->cap[k];
        }
    }
    df_eval(D, s, b.ffin, fire, &v);
    step(st, &v, origin);
    int r = outcome(&v);
    if (r != DF_SAFE || !fire) return r;
    df_values e;                                /* the pulse ends */
    df_eval(D, s, v.ffin, 0, &e);
    step(st, &e, origin);
    return outcome(&e);
}

int df_move_do(const df_level *D, df_state *s, df_move m, df_steps *st)
{
    if (m.kind == DF_MWAIT) return df_tick(D, s, st);
    df_values b, v;
    if (st) st->n = 0;
    df_eval(D, s, NULL, 0, &b);
    int origin;
    if (m.kind == DF_MFLIP) {
        if (m.idx >= D->nsw) return -1;
        s->sw ^= (uint8_t)(1u << m.idx);
        origin = D->sw[m.idx];
    } else if (m.kind == DF_MCUT) {
        if (m.idx >= D->ncut || (s->cut >> m.idx & 1)) return -1;
        s->cut |= (uint8_t)(1u << m.idx);
        origin = D->cut[m.idx];
    } else {
        return -1;
    }
    df_eval(D, s, b.ffin, 0, &v);
    step(st, &v, origin);
    return outcome(&v);
}

int df_moves(const df_level *D, const df_state *s, df_move *m)
{
    int n = 0;
    for (int i = 0; i < D->nsw; i++) m[n++] = (df_move){DF_MFLIP, (uint8_t)i};
    for (int i = 0; i < D->ncut; i++)
        if (!(s->cut >> i & 1)) m[n++] = (df_move){DF_MCUT, (uint8_t)i};
    return n;
}

/* ---- the solver: the fewest moves, then the fewest ticks (a cheapest-first search; a state is its switches, cuts,
 * flip-flops, charges, the board timer and the moves made since the last tick) ----------------------------------- */
static uint64_t pack(const df_state *s, int quick)
{
    uint64_t k = s->sw | (uint64_t)s->cut << 8 | (uint64_t)s->ff << 16 | (uint64_t)s->tmr << 20 | (uint64_t)quick << 27;
    for (int i = 0; i < DF_MAXCAP; i++) k |= (uint64_t)(s->ch[i] & 15) << (30 + 4 * i);
    return k + 1;                               /* (0: an empty slot) */
}

static df_state unpack(uint64_t k, int *quick)
{
    df_state s;
    k--;
    s.sw = (uint8_t)k;
    s.cut = (uint8_t)(k >> 8);
    s.ff = (uint8_t)(k >> 16 & 15);
    s.tmr = (uint8_t)(k >> 20 & 127);
    *quick = (int)(k >> 27 & 7);
    for (int i = 0; i < DF_MAXCAP; i++) s.ch[i] = (uint8_t)(k >> (30 + 4 * i) & 15);
    return s;
}

#define SLOTS (1 << 17)
#define COST(m, t) ((uint32_t)(m) << 12 | (uint32_t)(t))
typedef struct { uint64_t key; uint32_t cost; uint16_t first; uint8_t done; } slot;
typedef struct { uint32_t cost, at; } heapit;

static int frozen;                              /* the rating's: no time passes */
static int pace = DF_QUICK;                     /* the moves in a tick, at most (df_fair's: one) */

static uint32_t find(slot *H, uint64_t key)
{
    uint32_t h = (uint32_t)((key * 0x9e3779b97f4a7c15ull) >> 47) & (SLOTS - 1);
    while (H[h].key && H[h].key != key) h = (h + 1) & (SLOTS - 1);
    return h;
}

static void push(heapit *Q, int *n, heapit x)
{
    int i = (*n)++;
    while (i > 0 && Q[(i - 1) / 2].cost > x.cost) { Q[i] = Q[(i - 1) / 2]; i = (i - 1) / 2; }
    Q[i] = x;
}

static heapit pop(heapit *Q, int *n)
{
    heapit top = Q[0], x = Q[--*n];
    int i = 0;
    for (;;) {
        int c = 2 * i + 1;
        if (c >= *n) break;
        if (c + 1 < *n && Q[c + 1].cost < Q[c].cost) c++;
        if (Q[c].cost >= x.cost) break;
        Q[i] = Q[c];
        i = c;
    }
    if (*n) Q[i] = x;
    return top;
}

/* `most`: the ticks the countdown has left, no move after the last of them (0: the level's own limit) */
static int solve_in(const df_level *D, const df_state *s0, int quick0, int most, df_move *first, int *ticks)
{
    df_state t = *s0;
    df_values v;
    df_eval(D, &t, NULL, 0, &v);
    if (v.win) { if (ticks) *ticks = 0; return 0; }
    /* (the tables kept between searches, made once; only the slots used are cleared after) */
    static slot *H;
    static heapit *Q;
    static uint32_t *used;
    if (!H) H = calloc(SLOTS, sizeof(slot));
    if (!Q) Q = malloc(sizeof(heapit) * SLOTS * 2);
    if (!used) used = malloc(sizeof(uint32_t) * SLOTS);
    int res = -1, nq = 0, stored = 0, limit = D->secs > 8 ? D->secs - 4 : D->secs;
    if (most > 0 && most < limit) limit = most;
    uint32_t best = 0xffffffffu;
    uint16_t best_first = 0;
    if (!H || !Q || !used) return -1;
    uint32_t h = find(H, pack(s0, quick0));
    used[stored++] = h;
    H[h] = (slot){pack(s0, quick0), 0, 0xffff, 0};
    push(Q, &nq, (heapit){0, h});
    while (nq) {
        heapit it = pop(Q, &nq);
        slot *sl = &H[it.at];
        if (sl->done || it.cost != sl->cost) continue;
        if (it.cost >= best) break;
        sl->done = 1;
        int q;
        df_state s = unpack(sl->key, &q);
        df_move ms[DF_MAXSW + DF_MAXCUT + 1];
        int nm = q < pace && !(most > 0 && (int)(it.cost & 4095) >= most) ? df_moves(D, &s, ms) : 0;
        if (!frozen && (int)(it.cost & 4095) < limit) ms[nm++] = (df_move){DF_MWAIT, 0};
        for (int k = 0; k < nm; k++) {
            df_state ns = s;
            int r = df_move_do(D, &ns, ms[k], NULL);
            if (r < 0 || r == DF_LOST) continue;
            int wait = ms[k].kind == DF_MWAIT;
            uint32_t c = it.cost + (wait ? 1 : 1u << 12);
            uint16_t f = sl->first == 0xffff ? (uint16_t)(ms[k].kind << 8 | ms[k].idx) : sl->first;
            if (r == DF_WON) {
                if (c < best) { best = c; best_first = f; }
                continue;
            }
            uint64_t key = pack(&ns, wait ? 0 : q + 1);
            uint32_t at = find(H, key);
            if (H[at].key && (H[at].done || H[at].cost <= c)) continue;
            if (!H[at].key) {
                if (stored >= SLOTS * 3 / 4 || nq >= SLOTS * 2 - 1) goto done;   /* too big: given up */
                H[at].key = key;
                used[stored++] = at;
            }
            H[at].cost = c;
            H[at].first = f;
            H[at].done = 0;
            if (nq >= SLOTS * 2 - 1) goto done;
            push(Q, &nq, (heapit){c, at});
        }
    }
    if (best != 0xffffffffu) {
        res = (int)(best >> 12);
        if (ticks) *ticks = (int)(best & 4095);
        if (first) *first = (df_move){(uint8_t)(best_first >> 8), (uint8_t)(best_first & 255)};
    }
done:
    for (int i = 0; i < stored; i++) H[used[i]] = (slot){0, 0, 0, 0};
    return res;
}

static int solve_q(const df_level *D, const df_state *s0, int quick0, df_move *first, int *ticks)
{
    return solve_in(D, s0, quick0, 0, first, ticks);
}

int df_solve(const df_level *D, const df_state *s, df_move *first, int *ticks)
{
    return solve_q(D, s, 0, first, ticks);
}

/* ---- the game ------------------------------------------------------------------------------------------------------ */
void df_load(df_game *g, const df_level *D, int level, int par)
{
    if (&g->D != D) g->D = *D;
    g->level = level;
    g->board = -1;
    g->par = par;
    g->start = df_start(&g->D);
    df_restart(g);
}

void df_restart(df_game *g)
{
    g->s = g->start;
    g->nh = 0;
    g->ticks = 0;
    g->hinted = 0;
    g->over = 0;
    df_eval(&g->D, &g->s, NULL, 0, &g->v);
}

int df_open(df_game *g, int level)
{
    if (level < 0 || level >= DF_LEVELS || !df_levels[level]) return 0;
    static df_level D;
    if (!df_parse(df_levels[level], &D, NULL, 0)) return 0;
    df_load(g, &D, level, df_pars[level]);
    return 1;
}

static int after(df_game *g, int r)
{
    df_eval(&g->D, &g->s, NULL, 0, &g->v);
    if (r == DF_LOST) g->v.det = 1;             /* (it blew at a pulse: shown so) */
    if (r != DF_SAFE) g->over = r;
    return r;
}

int df_play(df_game *g, df_move m)
{
    if (g->over || m.kind == DF_MWAIT) return m.kind == DF_MWAIT && !g->over ? df_pass(g) : -1;
    df_state before = g->s;
    int r = df_move_do(&g->D, &g->s, m, NULL);
    if (r < 0) return -1;
    if (g->nh < DF_HIST) g->hist[g->nh] = before;
    g->nh++;
    return after(g, r);
}

int df_pass(df_game *g)
{
    if (g->over) return -1;
    g->ticks++;
    return after(g, df_tick(&g->D, &g->s, NULL));
}

int df_undo(df_game *g)
{
    if (!g->nh || g->over == DF_LOST || g->nh > DF_HIST) return 0;
    g->s = g->hist[--g->nh];
    g->over = 0;
    df_eval(&g->D, &g->s, NULL, 0, &g->v);
    return 1;
}

void df_blow(df_game *g)
{
    if (!g->over) g->over = DF_LOST;
}

int df_stars(const df_game *g)
{
    if (g->over != DF_WON) return 0;
    int moves = g->nh, par = g->par > 0 ? g->par : moves;
    int s = moves <= par ? 3 : 2 * moves <= 3 * par ? 2 : 1;
    if (g->hinted && s > 2) s = 2;
    return s;
}

int df_hint(const df_game *g, df_move *m)
{
    int left = g->D.secs - g->ticks;            /* (no way that waits longer than the countdown has left) */
    if (g->over || left <= 0) return 0;
    return solve_in(&g->D, &g->s, 0, left, m, NULL) >= 0 && !g->v.win;   /* (0 moves: time alone wins, a wait) */
}

int df_script(df_game *g, const char *s)
{
    while (*s) {
        if (*s == ' ') { s++; continue; }
        char c = *s++;
        int n = 0, digits = 0;
        while (*s >= '0' && *s <= '9') { n = n * 10 + *s++ - '0'; digits++; }
        if (c == 'u') { if (!df_undo(g)) return 0; continue; }
        if (c == 'x') { df_restart(g); continue; }
        if (c == 'w') {
            for (int k = 0; k < (digits ? n : 1) && !g->over; k++) df_pass(g);
            continue;
        }
        if (c == 'h') {
            df_move m;
            if (!df_hint(g, &m)) return 0;
            g->hinted = 1;
            continue;
        }
        if (c == '=') {
            df_restart(g);
            df_move m;
            for (int k = 0; k < 200 && !g->over; k++) {
                if (df_solve(&g->D, &g->s, &m, NULL) < 0) return 0;
                if (m.kind == DF_MWAIT) df_pass(g);
                else df_play(g, m);
            }
            if (g->over != DF_WON) return 0;
            continue;
        }
        if ((c != 's' && c != 'c') || n < 1) return 0;
        df_move m = {(uint8_t)(c == 's' ? DF_MFLIP : DF_MCUT), (uint8_t)(n - 1)};
        if (df_play(g, m) < 0) return 0;
    }
    return 1;
}

/* ---- the rating ---------------------------------------------------------------------------------------------------- */
/* how far towards a win a state looks: A and B lit, POWER out the most */
static int progress(const df_values *v)
{
    if (!v->powered) return 10;
    return v->pin[DF_PIN_A] + v->pin[DF_PIN_B];
}

/* the best way's actions from s (moves and waits), each the solver's next */
static int best_way(const df_level *D, const df_state *s0, df_move *way, int cap)
{
    df_state s = *s0;
    int n = 0, q = 0;
    while (n < cap) {
        df_move m;
        if (solve_q(D, &s, q, &m, NULL) <= 0) break;
        way[n++] = m;
        int r = df_move_do(D, &s, m, NULL);
        q = m.kind == DF_MWAIT ? 0 : q + 1;
        if (r != DF_SAFE) break;
    }
    return n;
}

/* the best way's moves in every order (its waits kept in their places): the orders that still win */
static void orders(const df_level *D, const df_state *s0, const df_move *way, int n, int *ways, int *all)
{
    int ns = 0;
    df_move mv[16];
    for (int i = 0; i < n && ns < 16; i++)
        if (way[i].kind != DF_MWAIT) mv[ns++] = way[i];
    *ways = *all = 0;
    if (ns > 7) { *ways = 1; *all = 2; return; }
    int perm[7], used[7];
    int total = 1;
    for (int i = 2; i <= ns; i++) total *= i;
    static df_move seen[5040][7];
    int nseen = 0;
    for (int p = 0; p < total; p++) {
        int x = p;
        memset(used, 0, sizeof used);
        for (int i = 0; i < ns; i++) {
            int k = x % (ns - i);
            x /= ns - i;
            int j = -1;
            while (k >= 0) { j++; if (!used[j]) k--; }
            used[j] = 1;
            perm[i] = j;
        }
        df_move seq[7];
        for (int i = 0; i < ns; i++) seq[i] = mv[perm[i]];
        int dup = 0;
        for (int a = 0; a < nseen && !dup; a++) dup = !memcmp(seen[a], seq, sizeof(df_move) * (size_t)ns);
        if (dup) continue;
        memcpy(seen[nseen++], seq, sizeof(df_move) * (size_t)ns);
        df_state s = *s0;
        int r = DF_SAFE, k = 0;
        for (int i = 0; i < n && r == DF_SAFE; i++)
            r = df_move_do(D, &s, way[i].kind == DF_MWAIT ? way[i] : seq[k++], NULL);
        (*all)++;
        if (r == DF_WON) (*ways)++;
    }
}

int df_rate(const df_level *D, const df_state *start, df_rating *r)
{
    memset(r, 0, sizeof *r);
    df_state s = *start;
    df_values v;
    df_eval(D, &s, NULL, 0, &v);
    if (v.det || v.win) return 0;
    r->par = df_solve(D, start, NULL, &r->ticks);
    if (r->par <= 0) return 0;
    df_move ms[DF_MAXSW + DF_MAXCUT + 1];
    int nm = df_moves(D, start, ms), best_p = progress(&v), greedy = -1;
    r->moves_first = nm;
    for (int k = 0; k < nm; k++) {
        df_state ns = *start;
        int res = df_move_do(D, &ns, ms[k], NULL);
        if (res == DF_LOST) { r->lose_first++; continue; }
        int p = solve_q(D, &ns, 1, NULL, NULL);
        if (res == DF_SAFE && p < 0) r->dead_first++;
        if (res == DF_WON || (res == DF_SAFE && p == r->par - 1)) r->nsol++;
        df_values a;
        df_eval(D, &ns, NULL, 0, &a);
        int pr = res == DF_WON ? 20 : progress(&a);
        if (pr > best_p) { best_p = pr; greedy = k; }
    }
    if (greedy >= 0) {
        df_state ns = *start;
        int res = df_move_do(D, &ns, ms[greedy], NULL);
        r->greedy_ok = res == DF_WON || (res == DF_SAFE && solve_q(D, &ns, 1, NULL, NULL) == r->par - 1);
    }
    df_move way[64];
    int n = best_way(D, start, way, 64);
    orders(D, start, way, n, &r->ways, &r->orders);
    df_state w = *start;
    for (int t = 1; t <= 40; t++) {
        int res = df_tick(D, &w, NULL);
        if (res == DF_LOST) { r->deadline = t; break; }
        if (res == DF_WON) break;
    }
    frozen = 1;
    int fp = df_solve(D, start, NULL, NULL);
    frozen = 0;
    r->timing = fp != r->par || r->deadline > 0;
    /* the board: crossings, junctions, trace cells */
    for (int y = 0; y < D->h; y++)
        for (int x = 0; x < D->w; x++) {
            r->crossings += D->mask[y][x][0] && D->mask[y][x][1] && D->net[y][x][0] != D->net[y][x][1];
            r->junctions += D->map[0][y][x] == '*' || D->map[1][y][x] == '*';
            r->vias += D->via[y][x] == 1;
            r->cells += (D->mask[y][x][0] != 0) + (D->mask[y][x][1] != 0);
        }
    return 1;
}

/* the board left alone for t seconds: a way is left to a person who makes a move a second */
static int still(const df_level *D, int t)
{
    df_state s = df_start(D);
    for (int k = 0; k < t; k++) {
        int r = df_tick(D, &s, NULL);
        if (r != DF_SAFE) return r == DF_WON;
    }
    pace = 1;
    int ok = solve_in(D, &s, 0, D->secs - t, NULL, NULL) >= 0;
    pace = DF_QUICK;
    return ok;
}

int df_fair(const df_level *D, int *alone, int *last)
{
    df_state s = df_start(D);
    int a = D->secs, r = DF_SAFE;
    for (int t = 1; t <= D->secs && r == DF_SAFE; t++)
        if ((r = df_tick(D, &s, NULL)) == DF_LOST) a = t;
    int ok = a >= DF_FLOOR && still(D, r == DF_LOST ? (a + 1) / 2 : DF_FLOOR);
    if (alone) *alone = a;
    if (last)
        for (*last = a - 1; *last >= 0 && !still(D, *last); --*last) {}
    return ok;
}

/* the design rules the levels and the generator keep (beyond the reading: df_parse): DETONATE comes from logic (a
 * gate, a flip-flop, a capacitor; never a switch, the battery or the timer alone, cable or not), and that logic shares
 * a switch or the timer with POWER, A or B, so the danger is in the interaction */
int df_design(const df_level *D, char *err, int errsize)
{
    uint32_t net[DF_NETS] = {0};
    for (int j = 0; j < D->nparts; j++) {
        int i = D->order[j];
        const df_part *p = &D->p[i];
        uint32_t c = p->role == DF_SW ? 1u << p->idx : p->role == DF_TIMER ? 1u << 16 : 0;
        for (int k = 0; k < p->nin; k++) c |= net[p->in[k]];
        for (int k = 0; k < p->nout; k++) net[p->out[k]] = c;
    }
    int d = D->driver[D->mpin[DF_PIN_D]];
    while (d != DF_NONE && D->p[d].role == DF_CABLE) d = D->driver[D->p[d].in[0]];
    if (d == DF_NONE || D->p[d].role == DF_SW || D->p[d].role == DF_BATTERY || D->p[d].role == DF_TIMER)
        return fail(err, errsize, "DETONATE straight from a source (a switch, the battery, the timer)");
    uint32_t mod = 0;
    for (int k = 0; k < 3; k++)
        if (D->mpin[k] != DF_NONE) mod |= net[D->mpin[k]];
    if (!(net[D->mpin[DF_PIN_D]] & mod)) return fail(err, errsize, "DETONATE shares no switch with POWER, A or B");
    return 1;
}

/* ---- random play: boards made by chance (the die tab) ----------------------------------------------------------
 * First the logic (sources, gates, flip-flops, capacitors, the board timer, cables on some inputs, the module's pins),
 * checked by the solver on the logic alone: a par in the variant's range, a trap, the obvious move wrong from the
 * second variant on. Then the board (below: placed, then routed as a router does; one layer for the first variant,
 * two for the others), written as a level's text and read back by the validator (df_parse), its par checked again. */
#include "games/puzrand.h"
#ifndef DF_FLOW
#define DF_FLOW 6.0f
#endif
#ifndef DF_FILL
#define DF_FILL 0.3f
#endif


typedef struct {
    int W, H, sw_lo, sw_hi, g_lo, g_hi, kinds, ff, cap, timer, cables, b, par_lo, par_hi, greedy, secs, way, layers;
} df_gspec;

#define GK(k) (1 << DF_##k)
static const df_gspec GSPEC[DF_RANDOM] = {
    {13, 18, 3, 3, 2, 3, GK(AND) | GK(OR) | GK(NOT), 0, 0, 0, 0, 0, 2, 3, 1, 60, 0, 1},
    {15, 22, 3, 4, 2, 3, GK(AND) | GK(OR) | GK(NOT) | GK(XOR), 1, 0, 0, 1, 1, 3, 4, 0, 75, 0, 2},
    {16, 24, 3, 4, 2, 3, GK(AND) | GK(OR) | GK(NOT) | GK(XOR) | GK(NAND) | GK(NOR), 1, 1, 1, 2, 1, 4, 6, 0, 90, 0, 2},
};

#define LN 24
typedef struct { int role, kind, nin, src[3], cab[3], num, used; } lnode;
typedef struct { int n, pin[4], pcab[4]; lnode v[LN]; } logic;

/* a signal to take: an unused one first; how 1: not the battery; 2: nor a capacitor */
static int lpick(uint32_t *s, const logic *L, int avoid, int how)
{
    int c[LN], n = 0;
    for (int pass = 0; pass < 2 && !n; pass++)
        for (int i = 0; i < L->n; i++) {
            if (i == avoid || (how && L->v[i].role == DF_BATTERY) || (how == 2 && L->v[i].role == DF_CAP)) continue;
            if (!pass && L->v[i].used) continue;
            c[n++] = i;
        }
    return n ? c[pr_below(s, n)] : -1;
}

static int ladd(logic *L, int role, int kind, int a, int b)
{
    if (L->n >= LN) return -1;
    lnode *g = &L->v[L->n];
    memset(g, 0, sizeof *g);
    g->role = role;
    g->kind = kind;
    if (a >= 0) { g->src[g->nin++] = a; L->v[a].used++; }
    if (b >= 0) { g->src[g->nin++] = b; L->v[b].used++; }
    return L->n++;
}

static int grow_logic(uint32_t *s, const df_gspec *sp, logic *L)
{
    memset(L, 0, sizeof *L);
    int nsw = sp->sw_lo + pr_below(s, sp->sw_hi - sp->sw_lo + 1);
    for (int i = 0; i < nsw; i++) L->v[ladd(L, DF_SW, 0, -1, -1)].num = pr_below(s, 2);
    int bat = ladd(L, DF_BATTERY, 0, -1, -1);
    if (sp->timer) L->v[ladd(L, DF_TIMER, 0, -1, -1)].num = 4 + pr_below(s, 9);
    int kinds[6], nk = 0;
    for (int k = DF_AND; k <= DF_NOR; k++)
        if (sp->kinds >> k & 1) kinds[nk++] = k;
    int todo[12], nt = 0, G = sp->g_lo + pr_below(s, sp->g_hi - sp->g_lo + 1);
    for (int i = 0; i < G; i++) todo[nt++] = (sp->kinds & GK(NOT)) && pr_below(s, 100) < 22 ? 100 : kinds[pr_below(s, nk)];
    for (int i = 0; i < sp->ff; i++) todo[nt++] = 101;
    for (int i = 0; i < sp->cap; i++) todo[nt++] = 102;
    pr_shuffle(s, todo, nt);
    for (int t = 0; t < nt; t++) {
        int k = todo[t];
        if (k >= 100) {
            int a = lpick(s, L, -1, 2);
            if (a < 0) return 0;
            int g = ladd(L, k == 100 ? DF_GATE : k == 101 ? DF_FLIP : DF_CAP, DF_NOT, a, -1);
            if (g < 0) return 0;
            if (k == 101) L->v[g].num = pr_below(s, 2);
            if (k == 102) L->v[g].num = 2 + pr_below(s, 3);
        } else {
            int a = lpick(s, L, -1, 1), b = a >= 0 ? lpick(s, L, a, k == DF_AND || k == DF_XOR ? 0 : 1) : -1;
            if (b < 0 || ladd(L, DF_GATE, k, a, b) < 0) return 0;
        }
    }
    /* POWER: the battery alone, or through an AND with a signal, or that OR another signal */
    int p = bat, form = pr_below(s, 10);
    if (form >= 3) {
        int x = lpick(s, L, bat, 2);
        p = ladd(L, DF_GATE, DF_AND, bat, x);
        if (p >= 0 && form >= 7) {
            int y = lpick(s, L, x, 2);
            if (y >= 0) p = ladd(L, DF_GATE, DF_OR, p, y);
        }
    }
    if (p < 0) return 0;
    L->v[p].used++;
    L->pin[DF_PIN_P] = p;
    /* A (and B): deep signals; DETONATE: an AND or an OR of two signals, shared with the others mostly */
    int deep = -1;
    for (int i = L->n - 1; i >= 0 && deep < 0; i--)
        if ((L->v[i].role == DF_GATE || L->v[i].role == DF_FLIP) && i != p && !L->v[i].used) deep = i;
    L->pin[DF_PIN_A] = deep >= 0 ? deep : lpick(s, L, p, 2);
    if (L->pin[DF_PIN_A] < 0) return 0;
    L->v[L->pin[DF_PIN_A]].used++;
    L->pin[DF_PIN_B] = -1;
    if (sp->b) {
        L->pin[DF_PIN_B] = lpick(s, L, L->pin[DF_PIN_A], 2);
        if (L->pin[DF_PIN_B] < 0 || L->pin[DF_PIN_B] == p) return 0;
        L->v[L->pin[DF_PIN_B]].used++;
    }
    /* (DETONATE shares a signal with the module's pins: one input from their logic, not the battery; the other an
     * unused signal when there is one: no spare part) */
    int cone[LN] = {0}, cand[LN], ncand = 0;
    for (int k = 0; k < 3; k++)
        if (L->pin[k] >= 0) cone[L->pin[k]] = 1;
    for (int i = L->n - 1; i >= 0; i--)
        if (cone[i])
            for (int k = 0; k < L->v[i].nin; k++) cone[L->v[i].src[k]] = 1;
    for (int i = 0; i < L->n; i++)
        if (cone[i] && L->v[i].role != DF_BATTERY && i != p) cand[ncand++] = i;
    if (!ncand) return 0;
    int e1 = cand[pr_below(s, ncand)], e2 = lpick(s, L, e1, 1);
    if (e2 < 0) return 0;
    int d = ladd(L, DF_GATE, pr_below(s, 3) ? DF_AND : DF_OR, e1, e2);
    if (d < 0) return 0;
    L->v[d].used++;
    L->pin[DF_PIN_D] = d;
    for (int i = 0; i < L->n; i++)              /* (no spare part) */
        if (!L->v[i].used) return 0;
    /* the cables, on gates' inputs and the module's A, B, DETONATE */
    for (int c = 0, guard = 0; c < sp->cables && guard < 40; guard++) {
        int i = pr_below(s, L->n + 3);
        if (i >= L->n) {
            int k = i - L->n + 1;
            if (L->pin[k] < 0 || L->pcab[k]) continue;
            L->pcab[k] = 1;
            c++;
            continue;
        }
        lnode *g = &L->v[i];
        if (!g->nin) continue;
        int j = pr_below(s, g->nin);
        if (g->cab[j]) continue;
        g->cab[j] = 1;
        c++;
    }
    return 1;
}

/* the logic as a level of its own (no board): the solver's */
static int logic_level(const logic *L, df_level *D, int secs)
{
    memset(D, 0, sizeof *D);
    D->secs = secs;
    D->timer = -1;
    memset(D->driver, DF_NONE, sizeof D->driver);
    memset(D->mpin, DF_NONE, sizeof D->mpin);
    int nets = L->n;
    for (int i = 0; i < L->n; i++) {
        const lnode *g = &L->v[i];
        df_part *p = &D->p[i];
        p->role = (uint8_t)g->role;
        p->kind = (uint8_t)g->kind;
        p->num = (uint8_t)g->num;
        p->idx = -1;
        p->nout = 1;
        p->out[0] = (uint8_t)i;
        D->driver[i] = (uint8_t)i;
    }
    D->nparts = L->n;
    for (int i = 0; i <= L->n; i++) {           /* the inputs; a cable on one: a part and a net more */
        int nin = i < L->n ? L->v[i].nin : 4;
        for (int s = 0; s < nin; s++) {
            int src = i < L->n ? L->v[i].src[s] : L->pin[s], cab = i < L->n ? L->v[i].cab[s] : L->pcab[s];
            if (src < 0) continue;
            int net = src;
            if (cab) {
                if (D->nparts >= DF_PARTS - 1 || D->ncut >= DF_MAXCUT) return 0;
                df_part *c = &D->p[D->nparts];
                c->role = DF_CABLE;
                c->idx = (int8_t)D->ncut;
                c->nin = 1;
                c->in[0] = (uint8_t)src;
                c->nout = 1;
                c->out[0] = (uint8_t)nets;
                D->driver[nets] = (uint8_t)D->nparts;
                D->cut[D->ncut++] = D->nparts++;
                net = nets++;
            }
            if (i < L->n) D->p[i].in[s] = (uint8_t)net, D->p[i].nin = (uint8_t)(s + 1);
            else D->mpin[s] = (uint8_t)net;
        }
    }
    D->module = D->nparts;
    D->p[D->nparts++].role = DF_MODULE;
    D->nnets = nets;
    for (int i = 0; i < L->n; i++) {
        df_part *p = &D->p[i];
        if (p->role == DF_SW) { p->idx = (int8_t)D->nsw; D->sw[D->nsw++] = i; }
        if (p->role == DF_FLIP) { p->idx = (int8_t)D->nff; D->ff[D->nff++] = i; }
        if (p->role == DF_CAP) { p->idx = (int8_t)D->ncap; D->cap[D->ncap++] = i; }
        if (p->role == DF_TIMER) D->timer = i;
    }
    return order_parts(D);
}

static int logic_ok(const df_gspec *sp, const df_level *D, const df_state *s0, df_rating *r)
{
    df_state t = *s0;                           /* (the quick checks first: the rating is slow) */
    df_values v;
    df_eval(D, &t, NULL, 0, &v);
    if (v.det || v.win) return 0;
    int par = df_solve(D, s0, NULL, NULL);
    if (par < sp->par_lo || par > sp->par_hi) return 0;
    if (df_rate(D, s0, r) != 1) return 0;
    if (r->par < sp->par_lo || r->par > sp->par_hi || r->ticks > sp->secs - 20) return 0;
    if (r->lose_first + r->dead_first < 1 || r->lose_first + r->dead_first >= r->moves_first) return 0;
    if (!sp->greedy && r->greedy_ok) return 0;
    return 1;
}

/* a board that blows too soon by itself, or is lost too soon (df_fair): its capacitor and its timer a little slower,
 * the least that makes it fair, still a puzzle of its kind (its par the same if that can be); 0: none does, *L as it
 * was */
static int logic_slow(const df_gspec *sp, logic *L, df_level *D, df_state *s0, df_rating *r)
{
    if (df_fair(D, NULL, NULL)) return 1;
    int c = D->ncap ? D->cap[0] : -1, z = D->timer, par = r->par;
    df_rating was = *r;
    int cn = c >= 0 ? D->p[c].num : 0, zn = z >= 0 ? D->p[z].num : 0;
    for (int any = 0, more = 1; any < 2; more = more < 12 ? more + 1 : (any++, 1))
        for (int k = 0; k <= more; k++) {       /* (k of it the timer's) */
            if ((c < 0 && k < more) || (z < 0 && k) || cn + more - k > 15) continue;
            if (c >= 0) D->p[c].num = (uint8_t)(cn + more - k);
            if (z >= 0) D->p[z].num = s0->tmr = (uint8_t)(zn + k);
            if (!df_fair(D, NULL, NULL) || !logic_ok(sp, D, s0, r) || (!any && r->par != par)) continue;
            if (c >= 0) L->v[c].num = D->p[c].num;
            if (z >= 0) L->v[z].num = D->p[z].num;
            return 1;
        }
    *r = was;
    return 0;
}

/* ---- the board: the parts placed, then the nets routed as a board's router does -------------------------------------
 * The placement: each part a footprint (a gate, a flip-flop, a capacitor, the battery, the board timer 3 x 2; a
 * switch 1 x 2), its output up (the flow towards the module), two free cells round it at least; the cables' pads and
 * the detonator's pad placed with them; a few thousand small moves keep the ones that make the board tidier: the
 * wiring's spread (each net's), the flow upwards (a part above what feeds it), the connections as straight lines
 * crossing each other or a part's body, the cables crossing each other; so the parts sit above and near what feeds
 * them, as a designer puts them (the right column too: the logic of DETONATE right of the A and B pins). The
 * routing: each connection in turn (a net's first sink from its driver's pin, the others branching off it at a
 * right angle), a cheapest path in straight
 * runs and 45s (a right angle costs more than two 45s), on two layers when the board has them (the top one runs up
 * and down, the bottom one across, a via between; a trace crosses the other layer's straight across it, never along
 * it nor turning over it: so the traces cross as on a real board, never on one layer); sometimes by a
 * waypoint (a detour to follow: no level uses it now). No decoys, no dead ends: every trace runs from a pin to pins;
 * the rows left empty at the bottom are cut off. The text is read back by the validator, the design checked. */
typedef struct {
    int W, H, L;
    int8_t part[DF_H][DF_W];                    /* -1 free, -2 the module, else the logic's node */
    uint8_t m[2][DF_H][DF_W];                   /* the ways on each layer */
    int16_t net[2][DF_H][DF_W];
    char hole[DF_H][DF_W];                      /* a via 'o', a pad's digit, '!' */
    uint8_t holel[DF_H][DF_W];                  /* its layers (bits) */
    int16_t holenet[DF_H][DF_W];                /* (-1: none yet) */
    uint8_t pin[DF_H][DF_W];                    /* a pin's cell: straight into its part, its layers both taken */
    int16_t keep[DF_H][DF_W];                   /* kept for a net (net + 1), for a part's inputs (-100 - node); 0 */
} rboard;

static int popn(unsigned m) { int n = 0; for (; m; m &= m - 1) n++; return n; }
static int straight_m(unsigned m) { return popn(m) == 2 && (m & (m >> 4 | m << 4)) != 0; }
static int inb(const rboard *b, int x, int y) { return x >= 0 && y >= 0 && x < b->W && y < b->H; }
/* a dot there on layer l (a bend, a junction, a hole): in the text it joins every dot beside it */
static int dot_at(const rboard *b, int l, int x, int y)
{
    if (!inb(b, x, y)) return 0;
    unsigned m = b->m[l][y][x];
    return (b->holel[y][x] >> l & 1) || (m && !straight_m(m));
}
/* no dot beside (x, y) on layer l (at a slant too) but where its ways (after) lead */
static int lonely(const rboard *b, int l, int x, int y, unsigned ways)
{
    for (int d = 0; d < 8; d++)
        if (!(ways >> d & 1) && dot_at(b, l, x + df_dx[d], y + df_dy[d])) return 0;
    return 1;
}
/* a slant from (x, y) along d crossing another slant between the cells, on layer l */
static int corner_cut(const rboard *b, int l, int x, int y, int d)
{
    if (!(d & 1)) return 0;
    int ax = x + df_dx[d], ay = y;
    int w = df_dx[d] > 0 ? (df_dy[d] > 0 ? DFD_SW : DFD_NW) : (df_dy[d] > 0 ? DFD_SE : DFD_NE);
    return inb(b, ax, ay) && (b->m[l][ay][ax] >> w & 1);
}
static int kept_for(const rboard *b, int x, int y, int net, int node)
{
    int k = b->keep[y][x];
    return !k || k == net + 1 || (node >= 0 && k == -100 - node);
}
/* a cell net may run through on layer l (node: the part it goes to, -1 none) */
static int open_cell(const rboard *b, int l, int x, int y, int net, int node)
{
    if (!inb(b, x, y) || b->part[y][x] != -1 || b->m[l][y][x] || b->hole[y][x] || b->pin[y][x]) return 0;
    if (b->L == 2 && b->m[!l][y][x] && b->net[!l][y][x] == net) return 0;
    return kept_for(b, x, y, net, node);
}

/* stepping along e into (x, y) on layer l over the other layer's trace there: only across it (straight, not along it) */
static int crosses_ok(const rboard *b, int l, int x, int y, int e)
{
    if (b->L < 2) return 1;
    unsigned m = b->m[!l][y][x];
    return !m || (straight_m(m) && !(m >> e & 1) && !(m >> ((e + 4) & 7) & 1));
}

#define RS_N (2 * DF_H * DF_W * 9 * 4)
#define RS(l, x, y, a, pd, ph) ((((((l) * DF_H + (y)) * DF_W + (x)) * 9 + (a)) * 2 + (pd)) * 2 + (ph))
#define RS_CELL(s) (((s) >> 2) / 9)             /* (l * DF_H + y) * DF_W + x */
#define RS_A(s) (((s) >> 2) % 9)                /* the way it was entered by (8: a hole's, a via's: any way out) */
typedef struct { float c; int s; } rq;

static void rpush(rq *Q, int *n, rq x)
{
    int i = (*n)++;
    while (i > 0 && Q[(i - 1) / 2].c > x.c) { Q[i] = Q[(i - 1) / 2]; i = (i - 1) / 2; }
    Q[i] = x;
}
static rq rpop(rq *Q, int *n)
{
    rq top = Q[0], x = Q[--*n];
    int i = 0;
    for (;;) {
        int c = 2 * i + 1;
        if (c >= *n) break;
        if (c + 1 < *n && Q[c + 1].c < Q[c].c) c++;
        if (Q[c].c >= x.c) break;
        Q[i] = Q[c];
        i = c;
    }
    if (*n) Q[i] = x;
    return top;
}

/* a route's end: a pin's cell and the way from it into its part, or a hole (way -1: a pad, the detonator's) */
typedef struct { int x, y, way; } rtarget;

static int8_t TG[DF_H][DF_W];
static float NOISE[DF_H][DF_W];

/* the cost of a step along e on layer l into (x, y) */
static float step_cost(const rboard *b, int l, int x, int y, int e, int net)
{
    float c = (e & 1 ? 1.414f : 1.0f) * NOISE[y][x];
    if (b->L == 2) {                            /* the top runs up and down, the bottom across */
        int vert = e == DFD_N || e == DFD_S, horiz = e == DFD_E || e == DFD_W;
        if ((l == 0 && horiz) || (l == 1 && vert)) c *= 1.9f;
        else if (e & 1) c *= 1.12f;
    }
    for (int d = 0; d < 8; d += 2) {            /* (room kept between traces) */
        int nx = x + df_dx[d], ny = y + df_dy[d];
        if (inb(b, nx, ny) && b->m[l][ny][nx] && b->net[l][ny][nx] != net) c += 0.18f;
    }
    return c;
}

static int route_pops;
static int commit(rboard *b, int net, const int *path, int np, int first, const rtarget *g, int gx, int gy, int gl);

/* a path for net to one of the targets (by (wx, wy) first: -1 none), committed; the target reached, -1 none. It starts
 * at the driver's pin (sx, sy, its way out sd), or else off the net's cells (a branch at a right angle, a hole of it) */
static int route(rboard *b, uint32_t *rs, int net, int node, int sx, int sy, int sd, const rtarget *tg, int ntg, int wx,
                 int wy)
{
    static float C[RS_N];
    static int from[RS_N];
    static rq Q[RS_N];
    int W = b->W, H = b->H;
    for (int i = 0; i < RS_N; i++) C[i] = 1e30f;
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) NOISE[y][x] = 1 + pr_below(rs, 30) / 100.0f;
    for (int k = 0; k < ntg; k++) TG[tg[k].y][tg[k].x] = (int8_t)(k + 1);
    int nq = 0, ph0 = wx < 0, goal = -1, gfrom = -1;
    float gcost = 1e30f;
    route_pops = 0;
#define PUSH(s_, c_, f_) do { int s__ = (s_); float c__ = (c_); \
        if (c__ < C[s__]) { C[s__] = c__; from[s__] = (f_); if (nq < RS_N - 1) rpush(Q, &nq, (rq){c__, s__}); } } while (0)
    if (sx >= 0) {                              /* the driver's pin: straight out of its part */
        for (int l = 0; l < b->L; l++)
            if (!b->m[l][sy][sx] && !b->m[!l][sy][sx]) PUSH(RS(l, sx, sy, sd, 0, ph0), 0, -1);
    } else {                                    /* a branch: off the net's traces at a right angle, or its holes */
        for (int l = 0; l < b->L; l++)
            for (int y = 0; y < H; y++)
                for (int x = 0; x < W; x++) {
                    if (b->hole[y][x]) {
                        if (b->holenet[y][x] == net && (b->holel[y][x] >> l & 1) && b->hole[y][x] != '!')
                            PUSH(RS(l, x, y, 8, 1, ph0), 0.5f, -1);
                        continue;
                    }
                    unsigned m = b->m[l][y][x];
                    if (!m || b->net[l][y][x] != net || b->pin[y][x] || (b->L == 2 && b->m[!l][y][x])) continue;
                    for (int e = 0; e < 8; e++) {
                        if (m >> e & 1) continue;
                        int ok = 1;
                        for (int w = 0; w < 8 && ok; w++)   /* (no sharper than a right angle with any way) */
                            if (m >> w & 1) { int t = (e - w + 8) & 7; ok = t >= 2 && t <= 6; }
                        if (!ok || !lonely(b, l, x, y, m | 1u << e) || corner_cut(b, l, x, y, e)) continue;
                        int nx = x + df_dx[e], ny = y + df_dy[e];
                        if (!inb(b, nx, ny) || TG[ny][nx] || !open_cell(b, l, nx, ny, net, node) ||
                            !crosses_ok(b, l, nx, ny, e))
                            continue;
                        PUSH(RS(l, nx, ny, e, 1, ph0 || (nx == wx && ny == wy)), 1.5f + step_cost(b, l, nx, ny, e, net),
                             -2 - ((l * DF_H + y) * DF_W + x));
                    }
                }
    }
    while (nq) {
        rq it = rpop(Q, &nq);
        if (it.c > C[it.s]) continue;
        if (it.c >= gcost) break;
        route_pops++;
        int s = it.s, ph = s & 1, a = RS_A(s), cell = RS_CELL(s);
        int x = cell % DF_W, y = cell / DF_W % DF_H, l = cell / (DF_W * DF_H);
        int pinc = x == sx && y == sy;
        for (int e = 0; e < 8; e++) {
            int t = a < 8 ? (e - a + 8) & 7 : 0, bend = t != 0;
            if (t >= 3 && t <= 5) continue;     /* (no turn sharper than a right angle) */
            if (pinc && bend) continue;         /* (a pin's cell stays straight) */
            if (bend && b->L == 2 && b->m[!l][y][x]) continue;   /* (straight over a trace: no dot on it) */
            int isdot = bend || a == 8;
            if (bend) {
                if (!lonely(b, l, x, y, 1u << e | 1u << ((a + 4) & 7))) continue;
            }
            int nx = x + df_dx[e], ny = y + df_dy[e];
            if (!inb(b, nx, ny) || corner_cut(b, l, x, y, e)) continue;
            float c = it.c + step_cost(b, l, nx, ny, e, net) + (t == 1 || t == 7 ? 0.35f : t ? 1.4f : 0);
            int k = TG[ny][nx];
            if (k) {
                const rtarget *g = &tg[k - 1];
                if (!ph || b->m[l][ny][nx]) continue;
                if (g->way >= 0) {              /* a pin: reached straight, both its layers free */
                    if (e != g->way || b->m[!l][ny][nx]) continue;
                } else {                        /* a hole: a dot, alone */
                    int ok = lonely(b, l, nx, ny, 1u << ((e + 4) & 7));
                    if (b->L == 2) ok = ok && lonely(b, !l, nx, ny, 0);
                    if (!ok) continue;
                }
                if (c < gcost) { gcost = c; goal = RS(l, nx, ny, e, isdot, 1); gfrom = s; }
                continue;
            }
            if (!open_cell(b, l, nx, ny, net, node) || !crosses_ok(b, l, nx, ny, e)) continue;
            PUSH(RS(l, nx, ny, e, isdot, ph || (nx == wx && ny == wy)), c, s);
        }
        /* a via: the trace goes on on the other layer from here */
        if (b->L == 2 && a < 8 && !pinc && !b->m[!l][y][x] && !b->pin[y][x] &&
            lonely(b, l, x, y, 1u << ((a + 4) & 7)) && lonely(b, !l, x, y, 0))
            PUSH(RS(!l, x, y, 8, 1, ph), it.c + 5.0f, s);
    }
    for (int k = 0; k < ntg; k++) TG[tg[k].y][tg[k].x] = 0;
#undef PUSH
    if (goal < 0) return -1;
    /* the path back: goal, ..., the first state, then how it began (-1 a pin or a hole, -2 - cell a branch) */
    static int path[DF_H * DF_W * 4];
    int np = 0, first;
    path[np++] = goal;
    for (int s = gfrom;;) {
        if (np >= DF_H * DF_W * 4 - 1) return -1;
        path[np++] = s;
        if (from[s] < 0) { first = from[s]; break; }
        s = from[s];
    }
    for (int i = 0; i < np; i++)                /* (no cell twice) */
        for (int j = i + 1; j < np; j++)
            if (RS_CELL(path[i]) == RS_CELL(path[j])) return -1;
    int end = -1, gc = RS_CELL(goal), gx = gc % DF_W, gy = gc / DF_W % DF_H, gl = gc / (DF_W * DF_H);
    for (int k = 0; k < ntg; k++)
        if (tg[k].x == gx && tg[k].y == gy) end = k;
    static rboard undo;
    undo = *b;
    if (!commit(b, net, path, np, first, &tg[end], gx, gy, gl)) { *b = undo; return -1; }
    return end;
}
/* the path laid on the board (path: goal first; first: how it began), then checked: the text reads it back as laid
 * (every dot linked to each dot beside it); 0 when it does not */
static int commit(rboard *b, int net, const int *path, int np, int first, const rtarget *g, int gx, int gy, int gl)
{
    for (int i = np - 1; i >= 0; i--) {
        int s = path[i], cell = RS_CELL(s), a = RS_A(s);
        int x = cell % DF_W, y = cell / DF_W % DF_H, l = cell / (DF_W * DF_H);
        b->net[l][y][x] = (int16_t)net;
        if (i == np - 1) {
            if (first <= -2) {                  /* a branch: the junction's new way */
                int bc = -2 - first, bx = bc % DF_W, by = bc / DF_W % DF_H, bl = bc / (DF_W * DF_H);
                b->m[bl][by][bx] |= (uint8_t)(1u << a);
                b->m[l][y][x] |= (uint8_t)(1u << ((a + 4) & 7));
            } else if (a < 8) {                 /* the driver's pin: its way into its part */
                b->m[l][y][x] |= (uint8_t)(1u << ((a + 4) & 7));
                b->pin[y][x] = 1;
                b->keep[y][x] = (int16_t)(net + 1);
            }
            continue;
        }
        int p = path[i + 1], pc = RS_CELL(p), px = pc % DF_W, py = pc / DF_W % DF_H, pl = pc / (DF_W * DF_H);
        if (a == 8) {                           /* a via: the cell before is this one on the other layer */
            if (px != x || py != y || pl == l) return 0;
            b->hole[y][x] = 'o';
            b->holel[y][x] = 3;
            b->holenet[y][x] = (int16_t)net;
            continue;
        }
        if (pl != l || px + df_dx[a] != x || py + df_dy[a] != y) return 0;
        b->m[l][py][px] |= (uint8_t)(1u << a);
        b->m[l][y][x] |= (uint8_t)(1u << ((a + 4) & 7));
    }
    if (g->way >= 0) {                          /* the goal: a pin (its way in), or a hole */
        b->m[gl][gy][gx] |= (uint8_t)(1u << g->way);
        b->pin[gy][gx] = 1;
        b->keep[gy][gx] = (int16_t)(net + 1);
    } else {
        b->holenet[gy][gx] = (int16_t)net;
    }
    for (int i = -1; i < np; i++) {             /* (each cell laid and the ones round it: its dots linked) */
        int cell = i < 0 ? (first <= -2 ? -2 - first : RS_CELL(path[0])) : RS_CELL(path[i]);
        int x0 = cell % DF_W, y0 = cell / DF_W % DF_H;
        for (int l = 0; l < b->L; l++)
            for (int y = y0 - 1; y <= y0 + 1; y++)
                for (int x = x0 - 1; x <= x0 + 1; x++)
                    if (dot_at(b, l, x, y)) {
                        unsigned m = b->m[l][y][x];
                        for (int d = 0; d < 8; d++)
                            if (!(m >> d & 1) && dot_at(b, l, x + df_dx[d], y + df_dy[d])) return 0;
                    }
    }
    return 1;
}

/* ---- the placement ---- */
enum { OB_PART, OB_PAD, OB_DET };
typedef struct { int kind, node, x, y, side; } obj;   /* a part (its body's top left, its output's side), a pad, the
                                                        * detonator's pad (a cell) */
#define NOBJ (LN + 2 * DF_MAXCUT + 1)

static int across_of(const lnode *g) { return g->role == DF_SW ? 1 : 3; }

static void dims(const lnode *g, int side, int *w, int *h)
{
    int a = across_of(g);
    if (side == DFD_N || side == DFD_S) *w = a, *h = 2;
    else *w = 2, *h = a;
}

/* pin k of a part (0 its output, 1.. its inputs, of n): its cell and the way from it into the part */
static void pin_of(const lnode *g, const obj *o, int k, int n, int *x, int *y, int *way)
{
    int w, h;
    dims(g, o->side, &w, &h);
    int side = k ? (o->side + 4) & 7 : o->side, len = side == DFD_N || side == DFD_S ? w : h;
    int off = !k || len == 1 ? len / 2 : n == 1 ? 1 : n == 2 ? 2 * (k - 1) : k - 1;
    switch (side) {
    case DFD_N: *x = o->x + off, *y = o->y - 1; break;
    case DFD_S: *x = o->x + off, *y = o->y + h; break;
    case DFD_E: *x = o->x + w, *y = o->y + off; break;
    default: *x = o->x - 1, *y = o->y + off;
    }
    *way = (side + 4) & 7;
}

typedef struct {
    int W, H, L, n, nobj, mx[3], mcount;        /* the module's pins' columns (P, A, B); L the layers */
    obj o[NOBJ];
    int part_obj[LN], pad_obj[DF_MAXCUT][2], det_obj;
    int cab_src[DF_MAXCUT], cab_dst[DF_MAXCUT], cab_slot[DF_MAXCUT], ncab;   /* a cable: its source net, the node it
                                                                            * feeds (-1 - pin: a module's, the D) */
} placing;

static int ob_legal(const placing *P, const logic *L, int i)
{
    const obj *o = &P->o[i];
    int x0, y0, x1, y1;                         /* its cells, and the clearance round them */
    if (o->kind == OB_PART) {
        int w, h;
        dims(&L->v[o->node], o->side, &w, &h);
        x0 = o->x, y0 = o->y, x1 = o->x + w - 1, y1 = o->y + h - 1;
        if (x0 < 1 || x1 > P->W - 1 || y0 < 6 || y1 > P->H - 3) return 0;   /* (the right column too: a part feeding
                                                                             * DETONATE right of the A and B pins) */
    } else {
        x0 = x1 = o->x, y0 = y1 = o->y;
        if (o->kind == OB_PAD && (x0 < 0 || x0 >= P->W || y0 < 4 || y0 > P->H - 2)) return 0;
        if (o->kind == OB_DET && (x0 != P->W - 1 || y0 != 3)) return 0;   /* (the fuse's terminal: under the module's
                                                                         * right end, by the sticks' fuses) */
        for (int k = 0; k < P->mcount; k++)
            if (x0 == P->mx[k] && y0 <= 4) return 0;
    }
    for (int j = 0; j < P->nobj; j++) {
        if (j == i) continue;
        const obj *q = &P->o[j];
        int a0, b0, a1, b1, gap;
        if (q->kind == OB_PART) {
            int w, h;
            dims(&L->v[q->node], q->side, &w, &h);
            a0 = q->x, b0 = q->y, a1 = q->x + w - 1, b1 = q->y + h - 1;
        } else {
            a0 = a1 = q->x, b0 = b1 = q->y;
        }
        gap = o->kind == OB_PART && q->kind == OB_PART ? 2 : o->kind == OB_PART || q->kind == OB_PART ? 1 : 1;
        if (x0 - gap <= a1 && a0 <= x1 + gap && y0 - gap <= b1 && b0 <= y1 + gap) return 0;
    }
    return 1;
}

/* a net's terminals' spread (half its bounding box's perimeter) */
typedef struct { int x0, y0, x1, y1, n; } spread;
static void sp_add(spread *s, int x, int y)
{
    if (!s->n++) { s->x0 = s->x1 = x, s->y0 = s->y1 = y; return; }
    if (x < s->x0) s->x0 = x;
    if (x > s->x1) s->x1 = x;
    if (y < s->y0) s->y0 = y;
    if (y > s->y1) s->y1 = y;
}

/* where each net's terminals are: the score (the wiring's length, the sides) */
static float pl_score(const placing *P, const logic *L)
{
    spread S[LN + DF_MAXCUT];
    memset(S, 0, sizeof S);
    float pen = 0;
    for (int i = 0; i < L->n; i++) {
        const lnode *g = &L->v[i];
        const obj *o = &P->o[P->part_obj[i]];
        int x, y, w;
        pin_of(g, o, 0, g->nin, &x, &y, &w);
        sp_add(&S[i], x, y);
        pen += o->side == DFD_N ? 0 : o->side == DFD_S ? 3.0f : 1.2f;
        for (int k = 0; k < g->nin; k++) {
            pin_of(g, o, k + 1, g->nin, &x, &y, &w);
            int c = -1;
            for (int j = 0; j < P->ncab; j++)
                if (P->cab_dst[j] == i && P->cab_slot[j] == k) c = j;
            sp_add(&S[c >= 0 ? L->n + c : g->src[k]], x, y);
            if (c < 0) {                        /* (the flow upwards: a part above what feeds it, as a designer
                                                 * lays a board out; a trace running down and round is dear) */
                const lnode *f = &L->v[g->src[k]];
                int fx, fy, fw;
                pin_of(f, &P->o[P->part_obj[g->src[k]]], 0, f->nin, &fx, &fy, &fw);
                if (y >= fy) pen += DF_FLOW * (y - fy + 1);
            }
        }
    }
    for (int k = 0; k < 4; k++) {               /* the module's pins, the detonator's */
        if (L->pin[k] < 0) continue;
        int c = -1, x, y;
        for (int j = 0; j < P->ncab; j++)
            if (P->cab_dst[j] == -1 - k) c = j;
        if (k == DF_PIN_D) x = P->o[P->det_obj].x, y = P->o[P->det_obj].y;
        else x = P->mx[k], y = 3;
        sp_add(&S[c >= 0 ? L->n + c : L->pin[k]], x, y);
    }
    for (int j = 0; j < P->ncab; j++) {         /* a cable's pads: its source's, its own net's */
        sp_add(&S[P->cab_src[j]], P->o[P->pad_obj[j][0]].x, P->o[P->pad_obj[j][0]].y);
        sp_add(&S[L->n + j], P->o[P->pad_obj[j][1]].x, P->o[P->pad_obj[j][1]].y);
        const obj *a = &P->o[P->pad_obj[j][0]], *b = &P->o[P->pad_obj[j][1]];
        int d = abs(a->x - b->x) + abs(a->y - b->y);   /* (a cable reaches far) */
        if (d < (P->W + P->H) / 6) pen += 4.0f * ((P->W + P->H) / 6 - d);
        for (int q = 1; q < 16; q++) {          /* (and not over a part: its symbol stays readable) */
            float u = q / 16.0f, fx = a->x + (b->x - a->x) * u + 0.5f, fy = a->y + (b->y - a->y) * u + 0.5f;
            for (int i = 0; i < L->n; i++) {
                const obj *o = &P->o[P->part_obj[i]];
                int w, h;
                dims(&L->v[o->node], o->side, &w, &h);
                if (fx >= o->x && fx < o->x + w && fy >= o->y - 0.5f && fy < o->y + h) pen += 1.5f;
            }
        }
    }
    int x0 = P->W, x1 = 0, y1 = 0;              /* (the parts spread over the board's width, as a designer uses it: no
                                                 * empty band at its sides; the rows left empty at its bottom are cut
                                                 * off the board) */
    for (int i = 0; i < L->n; i++) {
        const obj *o = &P->o[P->part_obj[i]];
        int w, h;
        dims(&L->v[o->node], o->side, &w, &h);
        if (o->x < x0) x0 = o->x;
        if (o->x + w > x1) x1 = o->x + w;
        if (o->y + h > y1) y1 = o->y + h;
    }
    (void)y1;
    pen += DF_FILL * ((x0 > 2 ? x0 - 2 : 0) + (P->W - 2 - x1 > 0 ? P->W - 2 - x1 : 0));
    /* (the connections as straight lines, from a driver's pin to its sink's: two crossing each other mean a detour
     * on one layer, a via on two; one over another part means a trace bent round it) */
    int nseg = 0, sg[96][5];                    /* x0 y0 x1 y1 net */
#define SEG(n_, ax, ay, bx, by) do { if (nseg < 96) { sg[nseg][0] = ax, sg[nseg][1] = ay, sg[nseg][2] = bx, \
                                     sg[nseg][3] = by, sg[nseg][4] = n_; nseg++; } } while (0)
    for (int i = 0; i < L->n; i++) {
        const lnode *g = &L->v[i];
        const obj *o = &P->o[P->part_obj[i]];
        for (int k = 0; k < g->nin; k++) {
            int x, y, w, c = -1, fx, fy, fw;
            pin_of(g, o, k + 1, g->nin, &x, &y, &w);
            for (int j = 0; j < P->ncab; j++)
                if (P->cab_dst[j] == i && P->cab_slot[j] == k) c = j;
            const lnode *f = &L->v[g->src[k]];
            pin_of(f, &P->o[P->part_obj[g->src[k]]], 0, f->nin, &fx, &fy, &fw);
            if (c < 0) { SEG(g->src[k], fx, fy, x, y); continue; }
            const obj *a = &P->o[P->pad_obj[c][0]], *b = &P->o[P->pad_obj[c][1]];
            SEG(g->src[k], fx, fy, a->x, a->y);
            SEG(L->n + c, b->x, b->y, x, y);
        }
    }
    for (int k = 0; k < 4; k++) {
        if (L->pin[k] < 0) continue;
        const lnode *f = &L->v[L->pin[k]];
        int fx, fy, fw, c = -1, tx = k == DF_PIN_D ? P->o[P->det_obj].x : P->mx[k],
            ty = k == DF_PIN_D ? P->o[P->det_obj].y : 3;
        pin_of(f, &P->o[P->part_obj[L->pin[k]]], 0, f->nin, &fx, &fy, &fw);
        for (int j = 0; j < P->ncab; j++)
            if (P->cab_dst[j] == -1 - k) c = j;
        if (c < 0) { SEG(L->pin[k], fx, fy, tx, ty); continue; }
        const obj *a = &P->o[P->pad_obj[c][0]], *b = &P->o[P->pad_obj[c][1]];
        SEG(L->pin[k], fx, fy, a->x, a->y);
        SEG(L->n + c, b->x, b->y, tx, ty);
    }
    int cab0 = nseg;                            /* (the cables' own chords: two crossing each other is a tangle) */
    for (int j = 0; j < P->ncab; j++)
        SEG(1000 + j, P->o[P->pad_obj[j][0]].x, P->o[P->pad_obj[j][0]].y, P->o[P->pad_obj[j][1]].x,
            P->o[P->pad_obj[j][1]].y);
#undef SEG
    for (int i = 0; i < nseg; i++) {
        long ax = sg[i][0], ay = sg[i][1], bx = sg[i][2], by = sg[i][3];
        for (int j = i + 1; j < nseg; j++) {
            if (sg[j][4] == sg[i][4] || ((i >= cab0) != (j >= cab0))) continue;
            long cx = sg[j][0], cy = sg[j][1], dx = sg[j][2], dy = sg[j][3];
            long d1 = (bx - ax) * (cy - ay) - (by - ay) * (cx - ax), d2 = (bx - ax) * (dy - ay) - (by - ay) * (dx - ax),
                 d3 = (dx - cx) * (ay - cy) - (dy - cy) * (ax - cx), d4 = (dx - cx) * (by - cy) - (dy - cy) * (bx - cx);
            if ((d1 || d2) && (d3 || d4) && ((d1 >= 0 && d2 <= 0) || (d1 <= 0 && d2 >= 0)) &&
                ((d3 >= 0 && d4 <= 0) || (d3 <= 0 && d4 >= 0)))   /* (touching too: a pin on the way) */
                pen += i >= cab0 ? 10.0f : P->L == 1 ? 8.0f : 2.5f;
        }
        if (i >= cab0) continue;                /* (a cable over a part: counted above) */
        for (int q = 1; q < 8; q++) {           /* (over a part's body) */
            float u = q / 8.0f, fx = ax + (bx - ax) * u + 0.5f, fy = ay + (by - ay) * u + 0.5f;
            for (int m = 0; m < L->n; m++) {
                const obj *o = &P->o[P->part_obj[m]];
                int w, h;
                dims(&L->v[o->node], o->side, &w, &h);
                if (fx > o->x && fx < o->x + w && fy > o->y && fy < o->y + h) pen += 1.0f;
            }
        }
    }
    float s = pen;
    for (int i = 0; i < L->n + P->ncab; i++)
        if (S[i].n > 1) s += (S[i].x1 - S[i].x0) + 1.2f * (S[i].y1 - S[i].y0);
    return s;
}

static int ob_random(placing *P, const logic *L, uint32_t *rs, int i)
{
    obj *o = &P->o[i];
    for (int t = 0; t < 200; t++) {
        if (o->kind == OB_PART) {
            const lnode *g = &L->v[o->node];
            int src = g->role == DF_SW || g->role == DF_BATTERY || g->role == DF_TIMER, r = pr_below(rs, 10);
            o->side = DFD_N;                    /* (outputs up: the symbols upright, the flow to the module) */
            (void)src, (void)r;
            o->x = 1 + pr_below(rs, P->W - 2);
            o->y = 6 + pr_below(rs, P->H - 8);
        } else if (o->kind == OB_PAD) {
            o->x = pr_below(rs, P->W);
            o->y = 4 + pr_below(rs, P->H - 5);
        } else {
            o->x = P->W - 1;
            o->y = 3;
        }
        if (ob_legal(P, L, i)) return 1;
    }
    return 0;
}

static int place(placing *P, const logic *L, uint32_t *rs, int W, int H, int layers)
{
    memset(P, 0, sizeof *P);
    P->W = W, P->H = H, P->L = layers, P->n = L->n;
    P->mcount = L->pin[DF_PIN_B] >= 0 ? 3 : 2;   /* the module's pins: POWER by the display, A (and B) towards the right,
                                                 * the fuse's terminal at the right end */
    P->mx[DF_PIN_P] = 1;
    P->mx[DF_PIN_A] = P->mcount == 3 ? W - 5 : W - 3;
    P->mx[DF_PIN_B] = W - 3;
    for (int i = 0; i < L->n; i++) {            /* the cables: on inputs, on the module's pins, on DETONATE */
        for (int k = 0; k < L->v[i].nin; k++)
            if (L->v[i].cab[k] && P->ncab < DF_MAXCUT) {
                P->cab_src[P->ncab] = L->v[i].src[k], P->cab_dst[P->ncab] = i, P->cab_slot[P->ncab++] = k;
            }
    }
    for (int k = 0; k < 4; k++)
        if (L->pin[k] >= 0 && L->pcab[k] && P->ncab < DF_MAXCUT)
            P->cab_src[P->ncab] = L->pin[k], P->cab_dst[P->ncab] = -1 - k, P->cab_slot[P->ncab++] = 0;
    for (int i = 0; i < L->n; i++) P->part_obj[i] = P->nobj, P->o[P->nobj++] = (obj){OB_PART, i, 0, 0, DFD_N};
    for (int j = 0; j < P->ncab; j++)
        for (int e = 0; e < 2; e++) P->pad_obj[j][e] = P->nobj, P->o[P->nobj++] = (obj){OB_PAD, j, 0, 0, 0};
    P->det_obj = P->nobj, P->o[P->nobj++] = (obj){OB_DET, 0, 0, 0, 0};
    int nob = P->nobj;
    P->nobj = 0;
    for (int i = 0; i < nob; i++) {             /* (one at a time: each where it fits among the ones before) */
        P->nobj = i + 1;
        if (!ob_random(P, L, rs, i)) return 0;
    }
    float score = pl_score(P, L);
    for (int it = 0; it < 2500; it++) {         /* small moves: kept when the wiring gets shorter (now and then not) */
        int i = pr_below(rs, nob);
        if (P->o[i].kind == OB_DET) continue;
        obj keep = P->o[i];
        obj *o = &P->o[i];
        int r = pr_below(rs, 10);
        if (r < 5) { o->x += pr_below(rs, 5) - 2; o->y += pr_below(rs, 5) - 2; }
        else if (r < 9) {                     /* (two of a kind swapped) */
            int j = pr_below(rs, nob);
            if (P->o[j].kind != o->kind || j == i || o->kind == OB_DET) continue;
            obj q = P->o[j];
            P->o[j].x = o->x, P->o[j].y = o->y;
            o->x = q.x, o->y = q.y;
            if (!ob_legal(P, L, i) || !ob_legal(P, L, j)) { P->o[j] = q; *o = keep; continue; }
            float s2 = pl_score(P, L);
            if (s2 <= score || pr_below(rs, 1000) < 15) score = s2;
            else { P->o[j] = q; *o = keep; }
            continue;
        } else if (!ob_random(P, L, rs, i)) { *o = keep; continue; }
        if (!ob_legal(P, L, i)) { *o = keep; continue; }
        float s2 = pl_score(P, L);
        if (s2 <= score || pr_below(rs, 1000) < 15) score = s2;
        else *o = keep;
    }
    return 1;
}

/* ---- the board laid: placed, routed, written ---- */
static const char LETTERS[] = "abcdefghijklnpqrstuvwyzABCDEFGHIJKLNPQRSTUVWYZ";

static int lay_fail;                           /* (the line a board last failed at, and how often each: the tool's) */
static int lay_hist[4096];
#define LFAIL do { lay_fail = __LINE__; lay_hist[__LINE__ & 4095]++; return 0; } while (0)

/* a connection: a net to bring to a part's input (node, its input k), a module's pin (node -1, pin k), a cell (node
 * -2: a pad, the detonator's) */
typedef struct { int net, node, k, x, y; float len; } rconn;

static int free_spot(const rboard *b, int x, int y)
{
    if (!inb(b, x, y) || y < 4 || b->part[y][x] != -1 || b->hole[y][x] || b->m[0][y][x] || b->m[1][y][x] ||
        b->pin[y][x] || b->keep[y][x])
        return 0;
    for (int d = 0; d < 8; d++) {
        int nx = x + df_dx[d], ny = y + df_dy[d];
        if (inb(b, nx, ny) && (b->hole[ny][nx] || b->pin[ny][nx] || dot_at(b, 0, nx, ny) || dot_at(b, 1, nx, ny))) return 0;
    }
    return 1;
}

static int lay_board(uint32_t *rs, const df_gspec *sp, const logic *L, char *out, int size)
{
    static placing P;
    static rboard b, b0;
    if (!place(&P, L, rs, sp->W, sp->H, sp->layers)) LFAIL;
    memset(&b, 0, sizeof b);
    b.W = sp->W, b.H = sp->H, b.L = sp->layers;
    memset(b.part, -1, sizeof b.part);
    for (int y = 0; y < b.H; y++)
        for (int x = 0; x < b.W; x++) b.holenet[y][x] = -1;
    for (int y = 0; y < 3; y++)
        for (int x = 0; x < b.W; x++) b.part[y][x] = -2;
    int pinx[LN][4], piny[LN][4], pinw[LN][4];  /* each part's pins: 0 its output, 1.. its inputs */
    for (int i = 0; i < L->n; i++) {
        const lnode *g = &L->v[i];
        const obj *o = &P.o[P.part_obj[i]];
        int w, h;
        dims(g, o->side, &w, &h);
        for (int yy = 0; yy < h; yy++)
            for (int xx = 0; xx < w; xx++) b.part[o->y + yy][o->x + xx] = (int8_t)i;
        for (int k = 0; k <= g->nin; k++) {
            pin_of(g, o, k, g->nin, &pinx[i][k], &piny[i][k], &pinw[i][k]);
            int x = pinx[i][k], y = piny[i][k], bx = x - df_dx[pinw[i][k]], by = y - df_dy[pinw[i][k]];
            int16_t kp = (int16_t)(k ? -100 - i : i + 1);
            b.keep[y][x] = kp;                  /* (the pin's cell and the one before it kept for its net) */
            if (inb(&b, bx, by) && b.part[by][bx] == -1 && !b.keep[by][bx]) b.keep[by][bx] = kp;
        }
    }
    int nets = L->n + P.ncab;
    int mnet[4];                                /* the nets of the module's pins and DETONATE (a cable's: its own) */
    for (int k = 0; k < 4; k++) {
        mnet[k] = L->pin[k];
        for (int j = 0; j < P.ncab; j++)
            if (P.cab_dst[j] == -1 - k) mnet[k] = L->n + j;
    }
    for (int k = 0; k < 3; k++) {               /* the module's pins: their cells kept */
        if (k >= P.mcount) break;
        b.keep[3][P.mx[k]] = (int16_t)(mnet[k] + 1);
        b.keep[4][P.mx[k]] = (int16_t)(mnet[k] + 1);
    }
    for (int j = 0; j < P.ncab; j++)            /* the holes: the pads, the detonator's */
        for (int e = 0; e < 2; e++) {
            const obj *o = &P.o[P.pad_obj[j][e]];
            b.hole[o->y][o->x] = (char)('1' + j);
            b.holel[o->y][o->x] = (uint8_t)(b.L == 2 ? 3 : 1);
            b.holenet[o->y][o->x] = (int16_t)(e ? L->n + j : -1);
        }
    {
        const obj *o = &P.o[P.det_obj];
        b.hole[o->y][o->x] = '!';
        b.holel[o->y][o->x] = (uint8_t)(b.L == 2 ? 3 : 1);
    }
    /* the connections, shortest first (a little shuffled; another order when stuck) */
    static rconn cn[96];
    int nc = 0;
    for (int i = 0; i < L->n; i++)
        for (int k = 0; k < L->v[i].nin; k++) {
            int c = -1;
            for (int j = 0; j < P.ncab; j++)
                if (P.cab_dst[j] == i && P.cab_slot[j] == k) c = j;
            if (c >= 0) {
                const obj *a = &P.o[P.pad_obj[c][0]];
                cn[nc++] = (rconn){L->v[i].src[k], -2, 0, a->x, a->y, 0};
                cn[nc++] = (rconn){L->n + c, i, k, 0, 0, 0};
            } else {
                cn[nc++] = (rconn){L->v[i].src[k], i, k, 0, 0, 0};
            }
        }
    for (int k = 0; k < 4; k++) {
        if (L->pin[k] < 0) continue;
        int c = -1;
        for (int j = 0; j < P.ncab; j++)
            if (P.cab_dst[j] == -1 - k) c = j;
        if (c >= 0) {
            const obj *a = &P.o[P.pad_obj[c][0]];
            cn[nc++] = (rconn){L->pin[k], -2, 0, a->x, a->y, 0};
        }
        if (k == DF_PIN_D) cn[nc++] = (rconn){mnet[k], -2, 0, P.o[P.det_obj].x, P.o[P.det_obj].y, 0};
        else cn[nc++] = (rconn){mnet[k], -1, k, P.mx[k], 3, 0};
    }
    for (int i = 0; i < L->n; i++)              /* (an output nobody takes: never; the logic is refused before) */
        if (!L->v[i].used) LFAIL;
    for (int q = 0; q < nc; q++) {              /* (each one's length from its driver: the shorter routed first) */
        rconn *c = &cn[q];
        int dx, dy;
        if (c->net < L->n) dx = pinx[c->net][0], dy = piny[c->net][0];
        else dx = P.o[P.pad_obj[c->net - L->n][1]].x, dy = P.o[P.pad_obj[c->net - L->n][1]].y;
        int tx = c->node >= 0 ? pinx[c->node][1] : c->x, ty = c->node >= 0 ? piny[c->node][1] : c->y;
        c->len = (float)(abs(tx - dx) + abs(ty - dy));
    }
    b0 = b;
    int routed = 0;
    for (int attempt = 0; attempt < 12 && !routed; attempt++) {
        b = b0;
        int started[LN + DF_MAXCUT] = {0}, ord[96];
        for (int q = 0; q < nc; q++) ord[q] = q;
        for (int q = 1; q < nc; q++)            /* (by length, a little shuffled; more each attempt) */
            for (int r = q; r > 0; r--) {
                float la = cn[ord[r - 1]].len + pr_below(rs, 3 + 3 * attempt), lb = cn[ord[r]].len + pr_below(rs, 3 + 3 * attempt);
                if (la <= lb) break;
                int t = ord[r]; ord[r] = ord[r - 1]; ord[r - 1] = t;
            }
        routed = 1;
        for (int q = 0; q < nc && routed; q++) {
            const rconn *c = &cn[ord[q]];
            int net = c->net, nt = 0, sx = -1, sy = -1, sd = 0;
            rtarget tg[8];
            if (!started[net] && net < L->n) sx = pinx[net][0], sy = piny[net][0], sd = (pinw[net][0] + 4) & 7;
            if (c->node >= 0) {                 /* a part's input: any of its free input pins */
                const lnode *g = &L->v[c->node];
                for (int k = 1; k <= g->nin; k++) {
                    int x = pinx[c->node][k], y = piny[c->node][k];
                    if (!b.pin[y][x]) tg[nt++] = (rtarget){x, y, pinw[c->node][k]};
                }
            } else if (c->node == -1) {
                tg[nt++] = (rtarget){c->x, c->y, DFD_N};
            } else {
                tg[nt++] = (rtarget){c->x, c->y, -1};
            }
            if (!nt) { routed = 0; break; }
            int wx = -1, wy = -1;
            if (pr_below(rs, 100) < sp->way) {   /* a waypoint off the way: a detour to follow */
                int ax = sx >= 0 ? sx : tg[0].x, ay = sx >= 0 ? sy : tg[0].y;
                for (int t = 0; t < 40 && wx < 0; t++) {
                    int cx = (ax + tg[0].x) / 2 - 4 + pr_below(rs, 9), cy = (ay + tg[0].y) / 2 - 4 + pr_below(rs, 9);
                    if (free_spot(&b, cx, cy) && cy >= 5) wx = cx, wy = cy;
                }
            }
            int node = c->node >= 0 ? c->node : -1;
            int end = route(&b, rs, net, node, sx, sy, sd, tg, nt, wx, wy);
            if (end < 0 && wx >= 0) end = route(&b, rs, net, node, sx, sy, sd, tg, nt, -1, -1);
            if (end < 0) { routed = 0; break; }
            if (c->node >= 0) {                 /* (the cell before an input pin no longer kept) */
                int x = tg[end].x - df_dx[tg[end].way], y = tg[end].y - df_dy[tg[end].way];
                if (inb(&b, x, y) && b.keep[y][x] == -100 - c->node) b.keep[y][x] = 0;
            }
            started[net] = 1;
        }
    }
    if (!routed) LFAIL;
    for (int y = 0; y < b.H; y++)               /* (the cells kept and not used: free) */
        for (int x = 0; x < b.W; x++)
            if (!b.pin[y][x]) b.keep[y][x] = 0;
    (void)nets;
    /* the text */
    char *o = out;
    int left = size;
    #define OUT(...) do { int w_ = snprintf(o, (size_t)left, __VA_ARGS__); if (w_ < 0 || w_ >= left) LFAIL; \
                          o += w_; left -= w_; } while (0)
    OUT("T%d\nM:", sp->secs);
    for (int k = 0; k < P.mcount; k++) OUT(" %c", "PAB"[k]);
    OUT("\n");
    static const char *const KN[6] = {"NOT", "AND", "OR", "XOR", "NAND", "NOR"};
    static const char SD[8] = {'^', 0, '>', 0, 'v', 0, '<', 0};
    for (int i = 0; i < L->n; i++) {
        const lnode *g = &L->v[i];
        char c = LETTERS[i];
        int side = P.o[P.part_obj[i]].side;
        switch (g->role) {
        case DF_SW: OUT("%c: SW %d\n", c, g->num); break;
        case DF_BATTERY: OUT("%c: BAT\n", c); break;
        case DF_TIMER: OUT("%c: TIMER %d\n", c, g->num); break;
        case DF_FLIP: OUT("%c: FF %d %c\n", c, g->num, SD[side]); break;
        case DF_CAP: OUT("%c: CAP %d %c\n", c, g->num, SD[side]); break;
        default: OUT("%c: %s %c\n", c, KN[g->kind], SD[side]);
        }
    }
    int rows = 4;                               /* (the rows left empty at the bottom: cut off the board) */
    for (int y = 0; y < b.H; y++)
        for (int x = 0; x < b.W; x++)
            if (b.part[y][x] != -1 || b.hole[y][x] || b.m[0][y][x] || b.m[1][y][x]) rows = y + 1;
    for (int l = 0; l < b.L; l++) {
        OUT("=\n");
        for (int y = 0; y < rows; y++) {
            char row[DF_W + 2];
            for (int x = 0; x < b.W; x++) {
                unsigned m = b.m[l][y][x];
                char c = ' ';
                if (b.part[y][x] == -2) c = 'M';
                else if (b.part[y][x] >= 0) c = LETTERS[b.part[y][x]];
                else if (b.holel[y][x] >> l & 1) c = b.hole[y][x];
                else if (popn(m) >= 3) c = '*';
                else if (popn(m) == 2)
                    c = m == (1u << DFD_E | 1u << DFD_W) ? '-' : m == (1u << DFD_N | 1u << DFD_S) ? '|'
                      : m == (1u << DFD_NE | 1u << DFD_SW) ? '/' : m == (1u << DFD_NW | 1u << DFD_SE) ? '\\' : '.';
                else if (m) LFAIL;              /* (a loose end: never) */
                row[x] = c;
            }
            int n = b.W;
            while (n > 0 && row[n - 1] == ' ') n--;
            row[n] = 0;
            OUT("%s\n", row);
        }
    }
    #undef OUT
    return 1;
}

static char gen_err[160];
static int gen_stat[4];                        /* (the tool's: logics found, boards laid, read back, kept) */
int df_make(uint32_t seed, int variant, char *out, int size, int *par)
{
    const df_gspec *sp = &GSPEC[variant < 0 ? 0 : variant >= DF_RANDOM ? DF_RANDOM - 1 : variant];
    uint32_t s = pr_seed(seed);
    static df_level D, R;
    static logic L;
    for (int t = 0; t < 1500; t++) {
        if (!grow_logic(&s, sp, &L) || !logic_level(&L, &D, sp->secs)) continue;
        /* the switches' first states: every setting from a random one on, the first that makes a puzzle */
        int nsw = D.nsw, n = 1 << nsw, first = pr_below(&s, n), found = 0, fair = 0;
        df_rating r;
        for (int k = 0; k < n && !found; k++) {
            int set = (first + k) % n;
            df_state s0 = df_start(&D);
            s0.sw = (uint8_t)set;
            if (!logic_ok(sp, &D, &s0, &r)) continue;
            for (int i = 0; i < nsw; i++) L.v[D.sw[i]].num = D.p[D.sw[i]].num = set >> i & 1;
            found = 1;
            fair = logic_slow(sp, &L, &D, &s0, &r);
        }
        if (!found) continue;
        gen_stat[0]++;
        for (int k = 0; k < 16; k++) {
            if (!lay_board(&s, sp, &L, out, size)) continue;
            gen_stat[1]++;
            if (!df_parse(out, &R, gen_err, sizeof gen_err)) {
#ifdef DF_GEN_DEBUG
                if (getenv("BAD")) fprintf(stderr, "BAD: %s\n%s\n", gen_err, out);
#endif
                continue;
            }
            if (!df_design(&R, gen_err, sizeof gen_err)) continue;
            gen_stat[2]++;
            df_state s1 = df_start(&R);
            if (df_solve(&R, &s1, NULL, NULL) != r.par) continue;
            if (!fair) break;                   /* (dropped here, not before: the other boards of the pool stay the
                                                 * ones their seeds gave without this rule) */
            *par = r.par;
            return 1;
        }
    }
    return 0;
}


/* the die tab's boards: the generator's, made beforehand (defuse_pool.h: a hard one takes a second on a computer,
 * several on a phone) */
int df_random(df_game *g, int variant, uint32_t seed)
{
    int z = variant < 0 ? 0 : variant >= DF_RANDOM ? DF_RANDOM - 1 : variant, k = (int)(pr_seed(seed) % DF_POOL);
    static df_level D;
    if (!df_pool[z][k] || !df_parse(df_pool[z][k], &D, NULL, 0)) return 0;
    df_load(g, &D, -1, df_pool_pars[z][k]);
    g->board = z * DF_POOL + k;
    return 1;
}

/* ---- the stamp a game in progress is kept with ------------------------------------------------------------------- */
uint32_t df_stamp(const df_game *g)
{
    const char *s = g->level >= 0 ? df_levels[g->level] : g->board >= 0 ? df_pool[g->board / DF_POOL][g->board % DF_POOL]
                                                                        : NULL;
    uint32_t h = 2166136261u;
    for (int start = 1, note = 0; s && *s; s++) {   /* (its text, but the '#' lines) */
        if (start) note = *s == '#';
        start = *s == '\n';
        if (!note) h = (h ^ (uint8_t)*s) * 16777619u;
    }
    return h;
}

/* the boards changed since the games in progress were kept without a stamp (December 2026: their capacitor or timer
 * slower). Nothing to add here: the stamps tell the later changes */
int df_was_other(const df_game *g)
{
    static const uint8_t LV[] = {31, 33, 34, 38, 39, 40, 44, 49, 52, 57};   /* the levels, from 1 */
    static const uint8_t RND[] = {7, 12, 14, 17, 30, 38, 41, 43, 51, 56, 58};   /* the hardest random boards, from 0 */
    for (size_t i = 0; i < sizeof LV; i++)
        if (g->level == LV[i] - 1) return 1;
    for (size_t i = 0; i < sizeof RND; i++)
        if (g->level < 0 && g->board == 2 * DF_POOL + RND[i]) return 1;
    return 0;
}

/* ---- the authoring tool's drafts: a level's logic written by hand, its board drawn by the router ----------------
 * The spec (lines): "size W H", "layers 1|2", "T secs", "way %" (a detour now and then: 0 by default); the module's pins "P: x", "A: x",
 * "B: x", and DETONATE "D: x" (x a part's letter; "~x": through a cable); the parts "x: BAT", "x: SW 0|1", "x: TIMER n", "x: FF 0|1 y", "x: CAP n y",
 * "x: AND y z" (NOT, OR, XOR, NAND, NOR; "~y": that input through a cable). The board: the first one the router
 * draws from the seed. */
int df_draw(const char *spec, uint32_t seed, char *out, int size, char *err, int errsize)
{
    static logic L;
    df_gspec sp;
    memset(&L, 0, sizeof L);
    memset(&sp, 0, sizeof sp);
    sp.W = 13, sp.H = 18, sp.secs = DF_SECS, sp.way = 0, sp.layers = 1;
    for (int k = 0; k < 4; k++) L.pin[k] = -1;
    char let[LN] = {0}, line[128];
    typedef struct { int node, slot; char src; int cab; } sref;
    sref ref[LN * 3 + 4];
    int nref = 0;
    for (const char *s = spec; *s;) {
        const char *e = strchr(s, '\n');
        int n = e ? (int)(e - s) : (int)strlen(s);
        if (n >= (int)sizeof line) return fail(err, errsize, "a long line");
        memcpy(line, s, (size_t)n);
        line[n] = 0;
        s = e ? e + 1 : s + n;
        char a[16] = "", b[16] = "", c[16] = "", d[16] = "";
        int nt = sscanf(line, "%15s %15s %15s %15s", a, b, c, d);
        if (nt < 1 || a[0] == '#' || a[0] == '@') continue;
        if (!strcmp(a, "size")) { sp.W = atoi(b), sp.H = atoi(c); continue; }
        if (!strcmp(a, "decoys")) return fail(err, errsize, "no decoys: every trace runs from a pin to pins");
        if (!strcmp(a, "layers")) { sp.layers = atoi(b) == 2 ? 2 : 1; continue; }
        if (!strcmp(a, "way")) { sp.way = atoi(b); continue; }
        if (a[0] == 'T' && a[1] >= '0' && a[1] <= '9') { sp.secs = atoi(a + 1); continue; }
        if (strlen(a) != 2 || a[1] != ':' || nt < 2) return fail(err, errsize, "a bad line: %s", line);
        if (strchr("PABD", a[0]) && a[0] != 0 && (b[0] == '~' ? b[1] : b[0]) >= 'a' && strlen(b) <= 2) {
            int pin = a[0] == 'P' ? DF_PIN_P : a[0] == 'A' ? DF_PIN_A : a[0] == 'B' ? DF_PIN_B : DF_PIN_D;
            ref[nref++] = (sref){-1, pin, b[0] == '~' ? b[1] : b[0], b[0] == '~'};
            continue;
        }
        if (L.n >= LN) return fail(err, errsize, "too many parts");
        int i = L.n++, role, kind;
        let[i] = a[0];
        lnode *g = &L.v[i];
        memset(g, 0, sizeof *g);
        if (!kind_of(b, &role, &kind)) return fail(err, errsize, "%c: no kind %s", a[0], b);
        g->role = role, g->kind = kind;
        const char *ins[2] = {c, d};
        int nin = role == DF_GATE ? (kind == DF_NOT ? 1 : 2) : role == DF_FLIP || role == DF_CAP ? 1 : 0, at = 0;
        if (role == DF_SW || role == DF_TIMER || role == DF_FLIP || role == DF_CAP) g->num = atoi(c), at = 1;
        if (role == DF_FLIP || role == DF_CAP) ins[0] = d;
        for (int k = 0; k < nin; k++) {
            const char *x = ins[k - 0 + (at && role == DF_GATE)];
            if (!x[0]) return fail(err, errsize, "%c: an input missing", a[0]);
            ref[nref++] = (sref){i, k, x[0] == '~' ? x[1] : x[0], x[0] == '~'};
        }
        g->nin = nin;
    }
    for (int r = 0; r < nref; r++) {
        int j = -1;
        for (int i = 0; i < L.n; i++)
            if (let[i] == ref[r].src) j = i;
        if (j < 0) return fail(err, errsize, "no part %c", ref[r].src);
        L.v[j].used++;
        if (ref[r].node < 0) { L.pin[ref[r].slot] = j; L.pcab[ref[r].slot] = ref[r].cab; }
        else { L.v[ref[r].node].src[ref[r].slot] = j; L.v[ref[r].node].cab[ref[r].slot] = ref[r].cab; }
    }
    if (L.pin[DF_PIN_P] < 0 || L.pin[DF_PIN_A] < 0 || L.pin[DF_PIN_D] < 0) return fail(err, errsize, "P, A, D needed");
    for (int i = 0; i < L.n; i++)               /* (no spare part: every output taken) */
        if (!L.v[i].used) return fail(err, errsize, "%c: feeds nothing (no spare parts)", let[i]);
    uint32_t rs = pr_seed(seed);
    static df_level check;
    for (int t = 0; t < 400; t++)
        if (lay_board(&rs, &sp, &L, out, size) && df_parse(out, &check, err, errsize)) {
            if (!df_design(&check, err, errsize)) return 0;
            return 1;
        }
    return fail(err, errsize, "no board drawn (line %d)", lay_fail);
}
