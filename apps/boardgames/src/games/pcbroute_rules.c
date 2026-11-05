/*
 * Trace Route for one player: the rules (pcbroute.h). No SDL: the tests and the solver (tools/pcbroute_solve.c) use
 * them. MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "games/pcbroute.h"

static const int DX[8] = {1, 1, 0, -1, -1, -1, 0, 1}, DY[8] = {0, 1, 1, 1, 0, -1, -1, -1};

const char *const pcb_part_names[PCB_PART_KINDS] = {"none", "dip", "soic", "qfp", "res", "cap", "elcap", "led",
                                                     "diode", "xtal", "header", "usb", "transistor", "hole"};

static int way_of(int dx, int dy)
{
    for (int d = 0; d < 8; d++)
        if (DX[d] == dx && DY[d] == dy) return d;
    return -1;
}

int pcb_next(const pcb_board *b, int cell, int way)
{
    if (cell < 0 || cell >= b->w * b->h || way < 0 || way > 7) return -1;
    int x = cell % b->w + DX[way], y = cell / b->w + DY[way];
    return x < 0 || y < 0 || x >= b->w || y >= b->h ? -1 : x + y * b->w;
}

int pcb_way(const pcb_board *b, int from, int to)
{
    if (from < 0 || to < 0 || from >= b->w * b->h || to >= b->w * b->h) return -1;
    return way_of(to % b->w - from % b->w, to / b->w - from / b->w);
}

int pcb_pad_at(const pcb_board *b, int cell)
{
    for (int i = 0; i < b->npads; i++)
        if (b->pad[i].x + b->pad[i].y * b->w == cell) return i;
    return -1;
}

int pcb_pad_on(const pcb_board *b, int pad, int layer)
{
    if (pad < 0 || pad >= b->npads || layer < 0 || layer >= b->layers) return 0;
    switch (b->pad[pad].kind) {
    case PCB_PAD_TOP: return layer == 0;
    case PCB_PAD_BOTTOM: return layer == b->layers - 1;
    default: return 1;
    }
}

/* ---- the level as text ------------------------------------------------------------------------------------------ */
static int net_of_letter(int ch)
{
    if (ch >= 'a' && ch <= 'p') return ch - 'a';
    if (ch >= 'A' && ch <= 'P') return ch - 'A';
    return -1;
}

/* a line of the text: [s, e) */
static const char *line_end(const char *s)
{
    while (*s && *s != '|') s++;
    return s;
}

static int read_int(const char **p, const char *e, int *v)
{
    const char *s = *p;
    int n = 0, neg = 0, any = 0;
    if (s < e && *s == '-') neg = 1, s++;
    while (s < e && *s >= '0' && *s <= '9') n = n * 10 + (*s++ - '0'), any = 1;
    if (!any) return 0;
    *v = neg ? -n : n;
    *p = s;
    return 1;
}

static int parse_head(pcb_board *b, const char *s, const char *e)
{
    while (s < e && (*s == ' ' || *s == '\n')) s++;
    if (s >= e || *s != 'L') return 0;
    s++;
    if (!read_int(&s, e, &b->layers) || b->layers < 1 || b->layers > PCB_LAYERS) return 0;
    while (s < e) {
        if (*s == ' ' || *s == '\n' || *s == '\t') {
            s++;
            continue;
        }
        char k = *s++;
        const char *w = s;
        while (s < e && *s != ' ' && *s != '\n' && *s != '\t') s++;
        if (k == 'T') {
            for (const char *q = w; q < s; q++) {
                int n = net_of_letter(*q);
                if (n < 0) return 0;
                b->width[n] = PCB_THICK;
            }
        } else if (k == 'P' || k == 'V') {
            const char *q = w;
            int v;
            if (!read_int(&q, s, &v) || q != s || v < 0) return 0;
            if (k == 'P') b->par = v;
            else b->par_vias = v;
        } else if (k == 'N') {
            int n = (int)(s - w);
            if (n > (int)sizeof b->name - 1) n = (int)sizeof b->name - 1;
            for (int i = 0; i < n; i++) b->name[i] = w[i] == '_' ? ' ' : w[i];
            b->name[n] = 0;
        } else return 0;
    }
    return 1;
}

/* "S" + optional net letter + "x,y;x,y..." (0-based): those SMD pads (grid 'A'..'P') on the bottom layer instead */
static int parse_bottom(pcb_board *b, const char *s, const char *e)
{
    int want = -1;
    if (s < e && net_of_letter(*s) >= 0) want = net_of_letter(*s++);
    while (s < e) {
        int x, y;
        if (!read_int(&s, e, &x) || s >= e || *s++ != ',' || !read_int(&s, e, &y)) return 0;
        if (s < e && *s++ != ';') return 0;
        if (x < 0 || y < 0 || x >= b->w || y >= b->h) return 0;
        int p = pcb_pad_at(b, x + y * b->w);
        if (p < 0 || b->pad[p].kind == PCB_PAD_TH || (want >= 0 && b->pad[p].net != want)) return 0;
        b->pad[p].kind = PCB_PAD_BOTTOM;
    }
    return 1;
}

static int parse_part(pcb_board *b, const char *s, const char *e)
{
    if (b->nparts >= PCB_PARTS) return 0;
    pcb_part *p = &b->part[b->nparts];
    memset(p, 0, sizeof *p);
    const char *k = s;
    while (s < e && *s != ',') s++;
    int kind = -1, n = (int)(s - k);
    if (n > 0 && k[0] >= '0' && k[0] <= '9') {
        const char *q = k;
        if (!read_int(&q, s, &kind) || q != s) return 0;
    } else
        for (int i = 0; i < PCB_PART_KINDS; i++)
            if ((int)strlen(pcb_part_names[i]) == n && !strncmp(pcb_part_names[i], k, (size_t)n)) kind = i;
    if (kind <= PCB_PART_NONE || kind >= PCB_PART_KINDS) return 0;
    int v[5];
    for (int i = 0; i < 5; i++) {
        if (s >= e || *s++ != ',' || !read_int(&s, e, &v[i]) || v[i] < 0) return 0;
    }
    if (v[0] + v[2] > b->w || v[1] + v[3] > b->h || v[4] > 3) return 0;
    if (s < e && *s++ != ',') return 0;
    n = (int)(e - s);
    if (n > (int)sizeof p->ref - 1) n = (int)sizeof p->ref - 1;
    memcpy(p->ref, s, (size_t)n);
    p->kind = (uint8_t)kind;
    p->x = (uint8_t)v[0], p->y = (uint8_t)v[1], p->w = (uint8_t)v[2], p->h = (uint8_t)v[3], p->rot = (uint8_t)v[4];
    b->nparts++;
    return 1;
}

int pcb_parse(pcb_board *b, const char *text)
{
    memset(b, 0, sizeof *b);
    for (int n = 0; n < PCB_NETS; n++) b->width[n] = PCB_THIN;
    if (!text) return 0;
    const char *s = text, *e = line_end(s);
    if (!parse_head(b, s, e)) return 0;
    int npn[PCB_NETS] = {0};
    for (s = e; *s == '|';) {
        s++;
        e = line_end(s);
        while (s < e && (*s == ' ' || *s == '\n')) s++;
        if (s < e && (*s == 'S' || *s == 'U')) break;
        if (s == e && !*e) break;               /* a '|' at the very end */
        int n = (int)(e - s);
        if (n < 1 || n > PCB_MAXW || b->h >= PCB_MAXH || (b->h && n != b->w)) return 0;
        b->w = n;
        for (int x = 0; x < n; x++) {
            int ch = s[x];
            if (ch == '.') continue;
            if (ch == '#') b->keep[x + b->h * n] = (uint8_t)((1 << b->layers) - 1);
            else if (ch >= '1' && ch <= '4') {
                if (ch - '1' >= b->layers) return 0;
                b->keep[x + b->h * n] = (uint8_t)(1 << (ch - '1'));
            } else {
                int net = net_of_letter(ch);
                if (net < 0 || b->npads >= PCB_PADS) return 0;
                pcb_pad *p = &b->pad[b->npads++];
                p->x = (uint8_t)x, p->y = (uint8_t)b->h, p->net = (uint8_t)net;
                p->kind = ch >= 'a' ? PCB_PAD_TH : PCB_PAD_TOP;
                if (++npn[net] > PCB_NETPADS) return 0;
                if (net + 1 > b->nnets) b->nnets = net + 1;
            }
        }
        b->h++;
        s = e;
    }
    if (!b->w || !b->h) return 0;
    for (; *s; s = *e ? e + 1 : e) {
        e = line_end(s);
        while (s < e && (*s == ' ' || *s == '\n')) s++;
        if (s >= e) continue;
        if (*s == 'S') {
            if (!parse_bottom(b, s + 1, e)) return 0;
        } else if (*s == 'U') {
            if (!parse_part(b, s + 1, e)) return 0;
        } else return 0;
    }
    if (b->nnets < 1) return 0;
    for (int n = 0; n < b->nnets; n++)
        if (npn[n] < 2) return 0;
    return 1;
}

void pcb_text(const pcb_board *b, char *out)
{
    char *o = out, *end = out + PCB_TEXT - 1;
#define PUT(...) (o += snprintf(o, (size_t)(end - o), __VA_ARGS__), o = o > end ? end : o)
    PUT("L%d", b->layers);
    int thick = 0;
    for (int n = 0; n < b->nnets; n++) thick |= b->width[n] == PCB_THICK;
    if (thick) {
        PUT(" T");
        for (int n = 0; n < b->nnets; n++)
            if (b->width[n] == PCB_THICK) PUT("%c", 'a' + n);
    }
    PUT(" P%d V%d", b->par, b->par_vias);
    if (b->name[0]) {
        PUT(" N");
        for (const char *q = b->name; *q; q++) PUT("%c", *q == ' ' ? '_' : *q);
    }
    int all = (1 << b->layers) - 1;
    for (int y = 0; y < b->h; y++) {
        PUT("|");
        for (int x = 0; x < b->w; x++) {
            int c = x + y * b->w, p = pcb_pad_at(b, c), ch = '.';
            if (p >= 0) ch = (b->pad[p].kind == PCB_PAD_TH ? 'a' : 'A') + b->pad[p].net;
            else if (b->keep[c] == all) ch = '#';
            else if (b->keep[c])
                for (int l = 0; l < b->layers; l++)
                    if (b->keep[c] >> l & 1) ch = '1' + l;
            PUT("%c", ch);
        }
    }
    int first = 1;
    for (int i = 0; i < b->npads; i++)
        if (b->pad[i].kind == PCB_PAD_BOTTOM) {
            PUT("%s%d,%d", first ? "|S" : ";", b->pad[i].x, b->pad[i].y);
            first = 0;
        }
    for (int i = 0; i < b->nparts; i++) {
        const pcb_part *p = &b->part[i];
        PUT("|U%s,%d,%d,%d,%d,%d,%s", pcb_part_names[p->kind < PCB_PART_KINDS ? p->kind : 0], p->x, p->y, p->w,
            p->h, p->rot, p->ref);
    }
#undef PUT
    *o = 0;
}

/* ---- the copper's checks ---------------------------------------------------------------------------------------- */
static int thick(const pcb_board *b, int net) { return net >= 0 && net < PCB_NETS && b->width[net] == PCB_THICK; }

/* new copper of net in cell on layer: the thick nets' clearance with its 4 orthogonal neighbours */
static int clear_ok(const pcb_board *b, const pcb_copper *c, int net, int layer, int cell)
{
    for (int d = 0; d < 8; d += 2) {
        int q = pcb_next(b, cell, d);
        if (q < 0) continue;
        int m = c->cu[layer][q] - 1;
        if (m >= 0 && m != net && (thick(b, net) || thick(b, m))) return 0;
    }
    return 1;
}

int pcb_check_cu(const pcb_board *b, const pcb_copper *c, int net, int layer, int cell, int way)
{
    if (net < 0 || net >= b->nnets || layer < 0 || layer >= b->layers || cell < 0 || cell >= b->w * b->h)
        return PCB_NOTNET;
    if (c->cu[layer][cell] != net + 1) return PCB_NOTNET;
    int t = pcb_next(b, cell, way);
    if (t < 0) return PCB_EDGE;
    if (c->link[layer][cell] >> way & 1) return PCB_OK;
    if (b->keep[t] >> layer & 1) return PCB_KEEPOUT;
    int o = c->cu[layer][t];
    if (o && o != net + 1) return PCB_TAKEN;
    if (way & 1) {                              /* a diagonal: the other diagonal of that corner */
        int x = cell % b->w, y = cell / b->w;
        int c1 = x + DX[way] + y * b->w, dd = way_of(-DX[way], DY[way]), m = c->cu[layer][c1];
        if (m && m != net + 1 && (c->link[layer][c1] >> dd & 1)) return PCB_CROSS;
    }
    if (!o && !clear_ok(b, c, net, layer, t)) return PCB_CLEARANCE;
    return PCB_OK;
}

int pcb_check_via_cu(const pcb_board *b, const pcb_copper *c, int net, int cell)
{
    if (net < 0 || net >= b->nnets || cell < 0 || cell >= b->w * b->h) return PCB_NOTNET;
    int own = 0;
    for (int l = 0; l < b->layers; l++) own |= c->cu[l][cell] == net + 1;
    if (!own) return PCB_NOTNET;
    if (b->layers < 2) return PCB_NOVIA;
    if (c->via[cell]) return c->via[cell] == net + 1 ? PCB_NOVIA : PCB_TAKEN;
    int p = pcb_pad_at(b, cell);
    if (p >= 0) return b->pad[p].net == net ? PCB_NOVIA : PCB_TAKEN;
    for (int l = 0; l < b->layers; l++)
        if (c->cu[l][cell] && c->cu[l][cell] != net + 1) return PCB_TAKEN;
    for (int l = 0; l < b->layers; l++)
        if (b->keep[cell] >> l & 1) return PCB_KEEPOUT;
    for (int l = 0; l < b->layers; l++)
        if (!c->cu[l][cell] && !clear_ok(b, c, net, l, cell)) return PCB_CLEARANCE;
    return PCB_OK;
}

int pcb_check(const pcb_game *g, int net, int layer, int cell, int way)
{
    return pcb_check_cu(&g->b, &g->c, net, layer, cell, way);
}

int pcb_check_via(const pcb_game *g, int net, int cell) { return pcb_check_via_cu(&g->b, &g->c, net, cell); }

/* ---- laying and ripping copper ---------------------------------------------------------------------------------- */
static void lay(const pcb_board *b, pcb_copper *c, int net, int layer, int cell, int way)
{
    int t = pcb_next(b, cell, way);
    c->link[layer][cell] |= (uint8_t)(1 << way);
    c->link[layer][t] |= (uint8_t)(1 << ((way + 4) & 7));
    c->cu[layer][t] = (uint8_t)(net + 1);
}

int pcb_route_cu(const pcb_board *b, pcb_copper *c, int net, int layer, const int16_t *cells, int n, int *steps,
                 int *why)
{
    int laid = 0, k = 0, r = PCB_OK;
    if (n < 1 || net < 0 || net >= b->nnets || layer < 0 || layer >= b->layers || cells[0] < 0 ||
        cells[0] >= b->w * b->h || c->cu[layer][cells[0]] != net + 1)
        r = PCB_NOTNET;
    else
        for (k = 1; k < n; k++) {
            int way = pcb_way(b, cells[k - 1], cells[k]);
            if (way < 0) {
                r = PCB_EDGE;
                break;
            }
            if ((r = pcb_check_cu(b, c, net, layer, cells[k - 1], way)) != PCB_OK) break;
            if (!(c->link[layer][cells[k - 1]] >> way & 1)) {
                lay(b, c, net, layer, cells[k - 1], way);
                laid++;
            }
        }
    if (steps) *steps = k > 0 ? k - 1 : 0;
    if (why) *why = r;
    return laid;
}

int pcb_check_stroke(const pcb_game *g, int net, int layer, const int16_t *cells, int n, int *why)
{
    pcb_copper c = g->c;
    int steps;
    pcb_route_cu(&g->b, &c, net, layer, cells, n, &steps, why);
    return steps;
}

static int degree(uint8_t m)
{
    int n = 0;
    for (; m; m &= (uint8_t)(m - 1)) n++;
    return n;
}

static int first_way(uint8_t m)
{
    for (int d = 0; d < 8; d++)
        if (m >> d & 1) return d;
    return -1;
}

static void unlink_piece(const pcb_board *b, pcb_copper *c, int layer, int cell, int way)
{
    int t = pcb_next(b, cell, way);
    c->link[layer][cell] &= (uint8_t)~(1 << way);
    c->link[layer][t] &= (uint8_t)~(1 << ((way + 4) & 7));
}

/* a node of the copper on that layer: a pad's copper there, a via (the walk of a rip-up stops there) */
static int fixed_at(const pcb_board *b, const pcb_copper *c, int layer, int cell)
{
    int p = pcb_pad_at(b, cell);
    return c->via[cell] || (p >= 0 && pcb_pad_on(b, p, layer));
}

/* rip from cell the way way, on to the next node (a pad, a via, a junction, an end) */
static void rip_walk(const pcb_board *b, pcb_copper *c, int layer, int cell, int way)
{
    while (way >= 0 && (c->link[layer][cell] >> way & 1)) {
        int t = pcb_next(b, cell, way);
        unlink_piece(b, c, layer, cell, way);
        if (fixed_at(b, c, layer, t) || degree(c->link[layer][t]) != 1) return;
        cell = t;
        way = first_way(c->link[layer][t]);
    }
}

/* the copper left without pad, via or trace goes */
static void tidy(const pcb_board *b, pcb_copper *c)
{
    for (int l = 0; l < b->layers; l++)
        for (int i = 0; i < b->w * b->h; i++)
            if (c->cu[l][i] && !c->link[l][i] && !fixed_at(b, c, l, i)) c->cu[l][i] = 0;
}

int pcb_rip_cu(const pcb_board *b, pcb_copper *c, int layer, int cell)
{
    if (layer < 0 || layer >= b->layers || cell < 0 || cell >= b->w * b->h || !c->cu[layer][cell]) return 0;
    if (c->via[cell]) {
        c->via[cell] = 0;
        tidy(b, c);
        return 1;
    }
    uint8_t m = c->link[layer][cell];
    if (!m) return 0;
    if (fixed_at(b, c, layer, cell) || degree(m) != 2)     /* a pad, a junction, an end: every way from it */
        for (int d = 0; d < 8; d++) rip_walk(b, c, layer, cell, d);
    else {
        int d1 = first_way(m), d2 = first_way((uint8_t)(m & ~(1 << d1)));
        rip_walk(b, c, layer, cell, d1);
        rip_walk(b, c, layer, cell, d2);
    }
    tidy(b, c);
    return 1;
}

/* ---- the game --------------------------------------------------------------------------------------------------- */
static void pads_copper(const pcb_board *b, pcb_copper *c)
{
    memset(c, 0, sizeof *c);
    for (int i = 0; i < b->npads; i++)
        for (int l = 0; l < b->layers; l++)
            if (pcb_pad_on(b, i, l)) c->cu[l][b->pad[i].x + b->pad[i].y * b->w] = (uint8_t)(b->pad[i].net + 1);
}

/* the pieces of net's copper: comp[layer * PCB_CELLS + cell] = a piece's number + 1 (the nodes over the layers,
 * joined by the traces, the vias and the through-hole pads); the pieces counted */
static int pieces(const pcb_board *b, const pcb_copper *c, int net, uint8_t *comp)
{
    static int16_t stack[PCB_LAYERS * PCB_CELLS];
    int N = b->w * b->h, k = 0;
    memset(comp, 0, PCB_LAYERS * PCB_CELLS);
    for (int l0 = 0; l0 < b->layers; l0++)
        for (int s = 0; s < N; s++) {
            if (c->cu[l0][s] != net + 1 || comp[l0 * PCB_CELLS + s]) continue;
            int sp = 0;
            k++;
            comp[l0 * PCB_CELLS + s] = (uint8_t)k;
            stack[sp++] = (int16_t)(l0 * PCB_CELLS + s);
            while (sp) {
                int v = stack[--sp], l = v / PCB_CELLS, i = v % PCB_CELLS;
                for (int d = 0; d < 8; d++)
                    if (c->link[l][i] >> d & 1) {
                        int t = l * PCB_CELLS + pcb_next(b, i, d);
                        if (!comp[t]) comp[t] = (uint8_t)k, stack[sp++] = (int16_t)t;
                    }
                int p = pcb_pad_at(b, i);
                if (c->via[i] || (p >= 0 && b->pad[p].kind == PCB_PAD_TH))
                    for (int m = 0; m < b->layers; m++)
                        if (c->cu[m][i] == net + 1 && !comp[m * PCB_CELLS + i])
                            comp[m * PCB_CELLS + i] = (uint8_t)k, stack[sp++] = (int16_t)(m * PCB_CELLS + i);
            }
        }
    return k;
}

static int pad_node(const pcb_board *b, int i)
{
    int l = b->pad[i].kind == PCB_PAD_BOTTOM ? b->layers - 1 : 0;
    return l * PCB_CELLS + b->pad[i].x + b->pad[i].y * b->w;
}

static int joined_cu(const pcb_board *b, const pcb_copper *c, int net)
{
    static uint8_t comp[PCB_LAYERS * PCB_CELLS];
    pieces(b, c, net, comp);
    int first = -1;
    for (int i = 0; i < b->npads; i++)
        if (b->pad[i].net == net) {
            int k = comp[pad_node(b, i)];
            if (first < 0) first = k;
            else if (k != first) return 0;
        }
    return 1;
}

int pcb_length_cu(const pcb_board *b, const pcb_copper *c)
{
    int len = 0;
    for (int l = 0; l < b->layers; l++)
        for (int i = 0; i < b->w * b->h; i++)
            for (int d = 0; d < 4; d++)         /* E, SE, S, SW: each piece once */
                if (c->link[l][i] >> d & 1) len += d & 1 ? 14 : 10;
    return len;
}

static void recount(pcb_game *g)
{
    const pcb_board *b = &g->b;
    g->length = pcb_length_cu(b, &g->c);
    g->vias = 0;
    for (int i = 0; i < b->w * b->h; i++) g->vias += g->c.via[i] != 0;
    g->cost = g->length + PCB_VIA_COST * g->vias;
    g->joined = 0;
    for (int n = 0; n < b->nnets; n++)
        if (joined_cu(b, &g->c, n)) g->joined |= (uint16_t)(1 << n);
}

void pcb_begin(pcb_game *g)
{
    pads_copper(&g->b, &g->c);
    g->nh = 0;
    g->moves = 0;
    recount(g);
}

static void push(pcb_game *g)
{
    if (g->nh >= PCB_HIST) {
        memmove(&g->hist[0], &g->hist[1], sizeof g->hist[0] * (PCB_HIST - 1));
        g->nh = PCB_HIST - 1;
    }
    g->hist[g->nh++] = g->c;
}

/* a move made on a copy: kept (a move) if the copper changed */
static int commit(pcb_game *g, const pcb_copper *c)
{
    if (!memcmp(c, &g->c, sizeof *c)) return 0;
    push(g);
    g->c = *c;
    g->moves++;
    recount(g);
    return 1;
}

int pcb_route(pcb_game *g, int net, int layer, const int16_t *cells, int n)
{
    static pcb_copper c;
    c = g->c;
    int laid = pcb_route_cu(&g->b, &c, net, layer, cells, n, NULL, NULL);
    if (laid) commit(g, &c);
    return laid;
}

int pcb_via(pcb_game *g, int net, int cell)
{
    if (pcb_check_via(g, net, cell) != PCB_OK) return 0;
    static pcb_copper c;
    c = g->c;
    c.via[cell] = (uint8_t)(net + 1);
    for (int l = 0; l < g->b.layers; l++) c.cu[l][cell] = (uint8_t)(net + 1);
    return commit(g, &c);
}

int pcb_rip(pcb_game *g, int layer, int cell)
{
    static pcb_copper c;
    c = g->c;
    return pcb_rip_cu(&g->b, &c, layer, cell) && commit(g, &c);
}

int pcb_rip_net(pcb_game *g, int net)
{
    if (net < 0 || net >= g->b.nnets) return 0;
    static pcb_copper c, bare;
    c = g->c;
    pads_copper(&g->b, &bare);
    for (int l = 0; l < g->b.layers; l++)
        for (int i = 0; i < g->b.w * g->b.h; i++)
            if (c.cu[l][i] == net + 1) {
                c.cu[l][i] = bare.cu[l][i];
                c.link[l][i] = 0;
            }
    for (int i = 0; i < g->b.w * g->b.h; i++)
        if (c.via[i] == net + 1) c.via[i] = 0;
    return commit(g, &c);
}

int pcb_undo(pcb_game *g)
{
    if (g->nh <= 0) return 0;
    g->c = g->hist[--g->nh];
    recount(g);
    return 1;
}

int pcb_joined(const pcb_game *g, int net) { return net >= 0 && net < g->b.nnets && (g->joined >> net & 1); }

int pcb_solved(const pcb_game *g) { return g->b.nnets > 0 && g->joined == (1u << g->b.nnets) - 1; }

int pcb_stars_of(int cost, int par)
{
    if (par <= 0 || cost <= par) return 3;
    return cost * 100 <= par * (100 + PCB_STAR2) ? 2 : 1;
}

int pcb_stars(const pcb_game *g) { return pcb_solved(g) ? pcb_stars_of(g->cost, g->b.par) : 0; }

/* ---- the ratsnest ----------------------------------------------------------------------------------------------- */
int pcb_airwires(const pcb_game *g, pcb_airwire *out)
{
    static uint8_t comp[PCB_LAYERS * PCB_CELLS];
    const pcb_board *b = &g->b;
    int n = 0, N = b->w * b->h;
    for (int net = 0; net < b->nnets; net++) {
        if (g->joined >> net & 1) continue;
        pieces(b, &g->c, net, comp);
        /* the pieces holding a pad; in[k]: joined to the tree so far */
        uint8_t has[256] = {0}, in[256] = {0};
        for (int i = 0; i < b->npads; i++)
            if (b->pad[i].net == net) has[comp[pad_node(b, i)]] = 1;
        for (int i = 0; i < b->npads; i++)
            if (b->pad[i].net == net) {
                in[comp[pad_node(b, i)]] = 1;
                break;
            }
        static int16_t node[PCB_LAYERS * PCB_CELLS];
        int nn = 0;
        for (int l = 0; l < b->layers; l++)
            for (int i = 0; i < N; i++)
                if (comp[l * PCB_CELLS + i] && has[comp[l * PCB_CELLS + i]]) node[nn++] = (int16_t)(l * PCB_CELLS + i);
        for (;;) {
            int best = -1, ba = -1, bb = -1;
            for (int iu = 0; iu < nn; iu++) {
                int u = node[iu];
                if (!in[comp[u]]) continue;
                for (int iv = 0; iv < nn; iv++) {
                    int v = node[iv];
                    if (in[comp[v]]) continue;
                    int dx = u % PCB_CELLS % b->w - v % PCB_CELLS % b->w;
                    int dy = u % PCB_CELLS / b->w - v % PCB_CELLS / b->w, d = dx * dx + dy * dy;
                    if (best < 0 || d < best) best = d, ba = u, bb = v;
                }
            }
            if (best < 0) break;
            in[comp[bb]] = 1;
            pcb_airwire *a = &out[n++];
            a->a = (int16_t)(ba % PCB_CELLS), a->b = (int16_t)(bb % PCB_CELLS);
            a->la = (uint8_t)(ba / PCB_CELLS), a->lb = (uint8_t)(bb / PCB_CELLS), a->net = (uint8_t)net;
        }
    }
    return n;
}

/* ---- the notation ----------------------------------------------------------------------------------------------- */
void pcb_cell_name(const pcb_board *b, int cell, char *out)
{
    int y = cell / b->w + 1, k = 0;
    out[k++] = (char)('a' + cell % b->w);
    if (y >= 10) out[k++] = (char)('0' + y / 10 % 10);
    out[k++] = (char)('0' + y % 10);
    out[k] = 0;
}

/* a cell "e5" at *p: the cell, -1 not one */
static int read_cell(const pcb_board *b, const char **p)
{
    const char *s = *p;
    if (*s < 'a' || *s > 'x') return -1;
    int x = *s++ - 'a', y = 0, any = 0;
    while (*s >= '0' && *s <= '9') y = y * 10 + (*s++ - '0'), any = 1;
    if (!any || x >= b->w || y < 1 || y > b->h) return -1;
    *p = s;
    return x + (y - 1) * b->w;
}

static int one_move(pcb_game *g, const char *s, const char *e)
{
    const pcb_board *b = &g->b;
    if (e - s == 1 && *s == 'u') return pcb_undo(g);
    if (*s == 'R' && s[1] == ':') return e - s == 3 && net_of_letter(s[2]) >= 0 && pcb_rip_net(g, net_of_letter(s[2]));
    if (*s == 'v' || *s == 'x') {
        int k = *s++, l;
        if (!read_int(&s, e, &l) || l < 0 || l >= b->layers || *s++ != ':') return 0;
        int c = read_cell(b, &s);
        if (c < 0 || s != e) return 0;
        if (k == 'x') return pcb_rip(g, l, c);
        return g->c.cu[l][c] && pcb_via(g, g->c.cu[l][c] - 1, c);
    }
    int l;
    if (!read_int(&s, e, &l) || l < 0 || l >= b->layers || *s++ != ':') return 0;
    int net = net_of_letter(*s);
    if (net < 0 || s[1] != ':') return 0;
    s += 2;
    int16_t cells[PCB_CELLS * 2];
    int n = 0;
    for (;;) {
        int c = read_cell(b, &s);
        if (c < 0 || n >= PCB_CELLS * 2) return 0;
        cells[n++] = (int16_t)c;
        if (s == e) break;
        if (*s++ != '-') return 0;
    }
    if (n < 2) return 0;
    static pcb_copper c;
    c = g->c;
    int steps, why;
    pcb_route_cu(b, &c, net, l, cells, n, &steps, &why);
    if (why != PCB_OK) return 0;
    commit(g, &c);
    return 1;
}

int pcb_script(pcb_game *g, const char *moves)
{
    const char *s = moves;
    while (s && *s) {
        while (*s == ' ' || *s == '\n' || *s == '\t') s++;
        if (!*s) break;
        const char *e = s;
        while (*e && *e != ' ' && *e != '\n' && *e != '\t') e++;
        if (!one_move(g, s, e)) return 0;
        s = e;
    }
    return 1;
}

#ifndef PCB_NO_LEVELS                           /* the solver may be built without the levels */
#include "games/pcbroute_levels.h"

int pcb_level(pcb_game *g, int level)
{
    if (level < 0 || level >= PCB_LEVELS || !pcb_parse(&g->b, pcb_levels[level])) return 0;
    pcb_begin(g);
    return 1;
}
#endif
