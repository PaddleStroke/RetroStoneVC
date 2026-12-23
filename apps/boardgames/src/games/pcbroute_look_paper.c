/*
 * Trace Route's "paper" look: the designer's drawing of the board on cream engineering paper (a faint grid, the cells
 * ruled stronger), in the house frame on the table. Each layer a coloured ink (the top vermilion, the bottom deep
 * blue, the inner ones jade and amber), its edges a shade darker where the ink pools; the layers behind the one drawn
 * on faint. Pads as neat inked rings, vias as small double circles, the parts as fine ink outlines with their names,
 * the keepouts hatched in pencil (a layer's own in its ink), the airwires as dotted pencil lines. Solved: the ink dries
 * gold from left to right, and a round stamp with a tick lands in the corner.
 * Cached: the paper (and all that never moves) a picture, each layer's ink a picture made again when its copper
 * changes, the pads' rings a picture; drawn each frame: the vias' rings, the airwires, the stroke, the marks.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "games/pcbroute_look.h"
#include "games/pzkit.h"
#include "shell.h"
#include "text.h"

/* sizes, a part of a cell */
#define TRACE_THIN 0.22f
#define TRACE_THICK 0.46f
#define PAD_R 0.35f                             /* a through-hole pad's copper */
#define PAD_R_THICK 0.40f
#define DRILL_R 0.13f
#define SMD_H 0.33f                             /* an SMD pad's half side */
#define VIA_R 0.25f
#define VIA_DRILL 0.10f
/* shared with the neon look (declared there): pcbl_hash, pcbl_copper_mask, pcbl_ratsnest, pcbl_part, pcbl_label,
 * pcbl_dead_pin; with the others too (pcbroute_look.h): pcbl_open_ring, pcbl_keep_hatch */
#define MARGIN 0.42f                            /* paper round the board's cells (the game leaves 0.7) */
#define BEHIND 72                               /* the layers behind: their ink's alpha */
#define DRY_MS 1100                             /* solved: the ink dries gold across the board */
#define STAMP_MS 480                            /* then the stamp lands */

static const uint8_t PAPER[3] = {246, 240, 226}, INK[3] = {54, 48, 46}, GRID[3] = {72, 136, 146},
                     GRAPHITE[3] = {86, 86, 94}, GOLD[3] = {214, 160, 46}, STAMP[3] = {178, 36, 52},
                     DENY[3] = {206, 44, 40};
static const uint8_t LAYER[4][3] = {{210, 74, 42}, {48, 134, 98}, {206, 146, 36}, {38, 72, 146}};
static const int WX[8] = {1, 1, 0, -1, -1, -1, 0, 1}, WY[8] = {0, 1, 1, 1, 0, -1, -1, -1};

static int layer_ix(int layer, int layers)      /* top vermilion, bottom blue, inner jade then amber */
{
    if (layer <= 0) return 0;
    if (layer >= layers - 1) return 3;
    return layer;
}

static uint32_t paper_rgb(int layer, int layers)
{
    const uint8_t *c = LAYER[layer_ix(layer, layers)];
    return (uint32_t)c[0] << 16 | (uint32_t)c[1] << 8 | c[2];
}

uint32_t pcbl_hash(uint32_t h, const void *p, size_t n)
{
    const uint8_t *b = p;
    while (n--) { h ^= *b++; h *= 16777619u; }
    return h;
}

/* ---- painting into a picture ------------------------------------------------------------------------------------ */
/* a rounded square's coverage at (px, py) round (cx, cy), half sides hw, hh, corners rad; grow: pixels added round */
static float rrect_cov(float px, float py, float cx, float cy, float hw, float hh, float rad, float grow)
{
    float dx = fabsf(px - cx) - (hw - rad), dy = fabsf(py - cy) - (hh - rad);
    float out = hypotf(fmaxf(dx, 0), fmaxf(dy, 0)) + fminf(fmaxf(dx, dy), 0) - rad;
    return clampf(grow - out + 0.5f, 0, 1);
}

static void rrect_mask(float *m, int W, int H, float cx, float cy, float hw, float hh, float rad, float grow)
{
    for (int y = (int)fmaxf(0, cy - hh - grow - 2); y < H && y <= cy + hh + grow + 2; y++)
        for (int x = (int)fmaxf(0, cx - hw - grow - 2); x < W && x <= cx + hw + grow + 2; x++) {
            float c = rrect_cov(x + 0.5f, y + 0.5f, cx, cy, hw, hh, rad, grow);
            if (c > m[y * W + x]) m[y * W + x] = c;
        }
}

static void hole_cut(float *m, int W, int H, float cx, float cy, float r)
{
    for (int y = (int)fmaxf(0, cy - r - 2); y < H && y <= cy + r + 2; y++)
        for (int x = (int)fmaxf(0, cx - r - 2); x < W && x <= cx + r + 2; x++) {
            float d = hypotf(x + 0.5f - cx, y + 0.5f - cy);
            m[y * W + x] *= 1 - clampf(r - d + 0.5f, 0, 1);
        }
}

/* a rounded square's outline, lw wide, inked over a picture */
static void rrect_line(uint8_t *o, int W, int H, float cx, float cy, float hw, float hh, float rad, float lw,
                       const uint8_t rgb[3], float a)
{
    for (int y = (int)fmaxf(0, cy - hh - lw - 2); y < H && y <= cy + hh + lw + 2; y++)
        for (int x = (int)fmaxf(0, cx - hw - lw - 2); x < W && x <= cx + hw + lw + 2; x++) {
            float c = rrect_cov(x + 0.5f, y + 0.5f, cx, cy, hw, hh, rad, lw / 2) -
                      rrect_cov(x + 0.5f, y + 0.5f, cx, cy, hw, hh, rad, -lw / 2);
            if (c > 0) pzk_over(o + 4 * (y * W + x), rgb, a * c);
        }
}

static void ring(uint8_t *o, int W, int H, float cx, float cy, float r, float lw, const uint8_t rgb[3], float a)
{
    pzk_arc(o, W, H, cx, cy, fmaxf(0, r - lw / 2), r + lw / 2, 0, 360, rgb, a);
}

/* ---- the copper of a layer, as coverage ------------------------------------------------------------------------- */
/* layer l's copper (traces, pads, vias) into m (W x H), the picture's top left at (ox, oy) on the screen; each stroke
 * thinner by shrink pixels (the ink's middle, for its darker rim) */
void pcbl_copper_mask(const pcb_scene *s, int l, float *m, int W, int H, float ox, float oy, float shrink)
{
    const pcb_game *g = s->g;
    const pcb_board *b = &g->b;
    float c = s->cell, px0 = s->x0 - ox + 0.5f * c, py0 = s->y0 - oy + 0.5f * c;
    for (int i = 0; i < b->w * b->h; i++) {
        int net = g->c.cu[l][i];
        if (!net) continue;
        int x = i % b->w, y = i / b->w;
        float r = fmaxf(0.4f, (b->width[net - 1] == PCB_THICK ? TRACE_THICK : TRACE_THIN) * c / 2 - shrink);
        for (int d = 0; d < 4; d++)
            if (g->c.link[l][i] >> d & 1)
                pzk_stroke_mask(m, W, H, px0 + x * c, py0 + y * c, px0 + (x + WX[d]) * c, py0 + (y + WY[d]) * c, r);
        if (g->c.via[i]) pzk_stroke_mask(m, W, H, px0 + x * c, py0 + y * c, px0 + x * c, py0 + y * c,
                                         fmaxf(0.4f, VIA_R * c - shrink));
    }
    for (int p = 0; p < b->npads; p++) {
        const pcb_pad *pd = &b->pad[p];
        if (!pcb_pad_on(b, p, l)) continue;
        float cx = px0 + pd->x * c, cy = py0 + pd->y * c;
        if (pd->kind == PCB_PAD_TH) {
            float r = (b->width[pd->net] == PCB_THICK ? PAD_R_THICK : PAD_R) * c - shrink;
            pzk_stroke_mask(m, W, H, cx, cy, cx, cy, fmaxf(0.4f, r));
        } else rrect_mask(m, W, H, cx, cy, SMD_H * c - shrink, SMD_H * c - shrink, 0.1f * c, 0);
    }
    for (int p = 0; p < b->npads; p++)          /* the drills: the paper through them */
        if (b->pad[p].kind == PCB_PAD_TH) hole_cut(m, W, H, px0 + b->pad[p].x * c, py0 + b->pad[p].y * c, DRILL_R * c);
    for (int i = 0; i < b->w * b->h; i++)
        if (g->c.via[i]) hole_cut(m, W, H, px0 + i % b->w * c, py0 + i / b->w * c, VIA_DRILL * c);
}

/* ---- the ratsnest: the shortest lines joining the pieces of each net still open ----------------------------------- */
#define MAXAIR 160
static struct { int net; float ax, ay, bx, by; } air[MAXAIR];
static int nair;
static uint32_t air_key;
static int uf[PCB_LAYERS * PCB_CELLS];

static int uf_find(int a)
{
    while (uf[a] != a) a = uf[a] = uf[uf[a]];
    return a;
}

static void uf_join(int a, int b) { a = uf_find(a); b = uf_find(b); if (a != b) uf[a] = b; }

static void ratsnest(const pcb_game *g)
{
    const pcb_board *b = &g->b;
    uint32_t key = pcbl_hash(pcbl_hash(2166136261u, &g->c, sizeof g->c), b, sizeof *b);
    key = pcbl_hash(key, &g->joined, sizeof g->joined);
    if (key == air_key) return;
    air_key = key;
    nair = 0;
    int n = b->w * b->h;
    for (int i = 0; i < PCB_LAYERS * PCB_CELLS; i++) uf[i] = i;
    for (int l = 0; l < b->layers; l++)
        for (int i = 0; i < n; i++) {
            if (!g->c.cu[l][i]) continue;
            for (int d = 0; d < 4; d++)
                if (g->c.link[l][i] >> d & 1) {
                    int j = pcb_next(b, i, d);
                    if (j >= 0) uf_join(l * PCB_CELLS + i, l * PCB_CELLS + j);
                }
            if (l && g->c.via[i]) uf_join(i, l * PCB_CELLS + i);
        }
    for (int p = 0; p < b->npads; p++) {        /* a through-hole pad joins its layers */
        int i = b->pad[p].x + b->pad[p].y * b->w, first = -1;
        for (int l = 0; l < b->layers; l++)
            if (pcb_pad_on(b, p, l)) {
                if (first < 0) first = l;
                else uf_join(first * PCB_CELLS + i, l * PCB_CELLS + i);
            }
    }
    static int comp[PCB_LAYERS * PCB_CELLS], cell_of[PCB_LAYERS * PCB_CELLS], root[64];
    for (int net = 0; net < b->nnets && net < PCB_NETS; net++) {
        if (g->joined >> net & 1) continue;
        int np = 0, nr = 0;
        for (int l = 0; l < b->layers; l++)
            for (int i = 0; i < n; i++)
                if (g->c.cu[l][i] == net + 1) {
                    int r = uf_find(l * PCB_CELLS + i), k;
                    for (k = 0; k < nr && root[k] != r; k++) {}
                    if (k == nr) { if (nr == 64) continue; root[nr++] = r; }
                    comp[np] = k;
                    cell_of[np++] = i;
                }
        if (nr < 2) continue;
        int in[64] = {0};
        in[0] = 1;
        for (int step = 1; step < nr && nair < MAXAIR; step++) {   /* Prim: the nearest piece joined next */
            float best = 1e9f;
            int ba = -1, bb = -1;
            for (int a = 0; a < np; a++) {
                if (!in[comp[a]]) continue;
                int ax = cell_of[a] % b->w, ay = cell_of[a] / b->w;
                for (int q = 0; q < np; q++) {
                    if (in[comp[q]]) continue;
                    float dx = (float)(cell_of[q] % b->w - ax), dy = (float)(cell_of[q] / b->w - ay), d = dx * dx + dy * dy;
                    if (d < best) { best = d; ba = a; bb = q; }
                }
            }
            if (bb < 0) break;
            in[comp[bb]] = 1;
            air[nair].net = net;
            air[nair].ax = (float)(cell_of[ba] % b->w);
            air[nair].ay = (float)(cell_of[ba] / b->w);
            air[nair].bx = (float)(cell_of[bb] % b->w);
            air[nair].by = (float)(cell_of[bb] / b->w);
            nair++;
        }
    }
}

/* ---- the paper: the frame, the grid, the board's outline, the keepouts, the parts' outlines and names ------------- */
static struct { uint32_t key; SDL_Texture *t; float x, y; int w, h; } base, pads, cu[PCB_LAYERS];
static uint32_t geo_key;

/* the airwires for another look: up to max, 5 floats each (the net, its ends' cells x, y, x, y); how many */
int pcbl_ratsnest(const pcb_game *g, float *out, int max)
{
    ratsnest(g);
    int n = nair < max ? nair : max;
    for (int i = 0; i < n; i++) {
        float *o = out + 5 * i;
        o[0] = (float)air[i].net;
        o[1] = air[i].ax;
        o[2] = air[i].ay;
        o[3] = air[i].bx;
        o[4] = air[i].by;
    }
    return n;
}

static int part_covers(const pcb_board *b, int kind, int x, int y)
{
    for (int k = 0; k < b->nparts; k++) {
        const pcb_part *p = &b->part[k];
        if (p->kind == kind && x >= p->x && x < p->x + p->w && y >= p->y && y < p->y + p->h) return 1;
    }
    return 0;
}

static void line(uint8_t *o, int W, int H, float ax, float ay, float bx, float by, float lw, const uint8_t rgb[3], float a)
{
    pzk_stroke(o, W, H, ax, ay, bx, by, lw / 2, rgb, a);
}

static void rect_line(uint8_t *o, int W, int H, float x0, float y0, float x1, float y1, float lw, const uint8_t rgb[3],
                      float a)
{
    rrect_line(o, W, H, (x0 + x1) / 2, (y0 + y1) / 2, (x1 - x0) / 2, (y1 - y0) / 2, 0, lw, rgb, a);
}

/* a part's silkscreen: its outline over its cells (x0, y0)..(x1, y1) (pixels), c a cell; side: rot (0 left, 1 top,
 * 2 right, 3 bottom: pin 1's end, a diode's cathode, a connector's mouth) */
void pcbl_part(uint8_t *o, int W, int H, const pcb_part *p, float x0, float y0, float x1, float y1, float c,
                       const uint8_t ink[3], float a)
{
    float lw = fmaxf(1.0f, 0.05f * c), mx = (x0 + x1) / 2, my = (y0 + y1) / 2, w = x1 - x0, h = y1 - y0;
    int side = p->rot & 3, horiz = w >= h;
    float sx = side == 0 ? x0 : side == 2 ? x1 : mx, sy = side == 1 ? y0 : side == 3 ? y1 : my;   /* its side's middle */
    switch (p->kind) {
    case PCB_PART_DIP:
    case PCB_PART_SOIC:
    case PCB_PART_QFP: {
        float in = 0.06f * c;
        rect_line(o, W, H, x0 + in, y0 + in, x1 - in, y1 - in, lw, ink, a);
        if (p->kind == PCB_PART_DIP) {          /* the notch at pin 1's end */
            float r = 0.26f * c, ang0 = side == 0 ? -90 : side == 1 ? 180 : side == 2 ? 90 : 0;
            float nx = side == 0 ? x0 + in : side == 2 ? x1 - in : mx, ny = side == 1 ? y0 + in : side == 3 ? y1 - in : my;
            pzk_arc(o, W, H, nx, ny, r - lw / 2, r + lw / 2, ang0, ang0 + 180, ink, a);
        }
        float dx = side == 2 ? x1 - 0.3f * c : x0 + 0.3f * c, dy = side == 3 ? y1 - 0.3f * c : y0 + 0.3f * c;
        if (p->kind != PCB_PART_DIP) pzk_ball(o, W, H, dx, dy, 0.08f * c, ink, a, 0);
        break;
    }
    case PCB_PART_RES:
    case PCB_PART_DIODE: {                      /* a body between its leads */
        float L = horiz ? w : h, t = fminf(0.36f * c, (horiz ? h : w) * 0.36f);
        float b0 = 0.5f * c + 0.08f * L, b1 = L - 0.5f * c - 0.08f * L;
        if (b1 - b0 < 0.6f * c) { b0 = L / 2 - 0.3f * c; b1 = L / 2 + 0.3f * c; }
        float ax0 = horiz ? x0 + b0 : mx, ay0 = horiz ? my : y0 + b0, ax1 = horiz ? x0 + b1 : mx, ay1 = horiz ? my : y0 + b1;
        rrect_line(o, W, H, (ax0 + ax1) / 2, (ay0 + ay1) / 2, horiz ? (b1 - b0) / 2 : t, horiz ? t : (b1 - b0) / 2,
                   0.08f * c, lw, ink, a);
        if (horiz) {
            line(o, W, H, x0 + 0.5f * c + 0.4f * c, my, ax0 - lw / 2, my, lw, ink, a);
            line(o, W, H, ax1 + lw / 2, my, x1 - 0.5f * c - 0.4f * c, my, lw, ink, a);
        } else {
            line(o, W, H, mx, y0 + 0.9f * c, mx, ay0 - lw / 2, lw, ink, a);
            line(o, W, H, mx, ay1 + lw / 2, mx, y1 - 0.9f * c, lw, ink, a);
        }
        if (p->kind == PCB_PART_DIODE) {        /* the cathode's band */
            int at_end = side == 2 || side == 3;
            float q = at_end ? (horiz ? ax1 : ay1) - 0.16f * c : (horiz ? ax0 : ay0) + 0.16f * c;
            if (horiz) line(o, W, H, q, my - t, q, my + t, 2.4f * lw, ink, a);
            else line(o, W, H, mx - t, q, mx + t, q, 2.4f * lw, ink, a);
        }
        break;
    }
    case PCB_PART_CAP: {                        /* the symbol: two plates across, its leads */
        float g = 0.1f * c, t = 0.34f * c;
        if (horiz) {
            line(o, W, H, mx - g, my - t, mx - g, my + t, 1.6f * lw, ink, a);
            line(o, W, H, mx + g, my - t, mx + g, my + t, 1.6f * lw, ink, a);
            line(o, W, H, x0 + 0.9f * c, my, mx - g, my, lw, ink, a);
            line(o, W, H, mx + g, my, x1 - 0.9f * c, my, lw, ink, a);
        } else {
            line(o, W, H, mx - t, my - g, mx + t, my - g, 1.6f * lw, ink, a);
            line(o, W, H, mx - t, my + g, mx + t, my + g, 1.6f * lw, ink, a);
            line(o, W, H, mx, y0 + 0.9f * c, mx, my - g, lw, ink, a);
            line(o, W, H, mx, my + g, mx, y1 - 0.9f * c, lw, ink, a);
        }
        rrect_line(o, W, H, mx, my, w / 2 - 0.08f * c, h / 2 - 0.08f * c, 0.3f * c, lw * 0.7f, ink, a * 0.5f);
        break;
    }
    case PCB_PART_ELCAP:
    case PCB_PART_LED:
    case PCB_PART_TRANSISTOR: {                 /* round bodies */
        float big = fmaxf(w, h), r = fabsf(w - h) < 1 ? big / 2 - 0.1f * c : 0.36f * big + 0.1f * c;   /* round its pads */
        if (p->kind == PCB_PART_TRANSISTOR) {   /* TO-92: a circle with a flat side */
            float ang0 = side == 0 ? 90 + 40 : side == 1 ? 180 + 40 : side == 2 ? 270 + 40 : 40;
            pzk_arc(o, W, H, mx, my, r - lw / 2, r + lw / 2, ang0, ang0 + 280, ink, a);
            float a0 = (ang0 + 280) * ART_PI / 180, a1 = ang0 * ART_PI / 180;
            line(o, W, H, mx + r * cosf(a0), my - r * sinf(a0), mx + r * cosf(a1), my - r * sinf(a1), lw, ink, a);
            break;
        }
        ring(o, W, H, mx, my, r, lw, ink, a);
        float ux = sx - mx, uy = sy - my, ul = hypotf(ux, uy);
        if (ul < 1) { ux = -1; uy = 0; ul = 1; }
        ux /= ul;
        uy /= ul;
        if (p->kind == PCB_PART_LED) {          /* the flat by the cathode, opposite pin 1 */
            float fx = mx - ux * r * 0.82f, fy = my - uy * r * 0.82f, k = r * 0.58f;
            line(o, W, H, fx - uy * k, fy + ux * k, fx + uy * k, fy - ux * k, 1.4f * lw, ink, a);
            ring(o, W, H, mx, my, r * 0.62f, lw * 0.7f, ink, a * 0.5f);
        } else {                                /* +: pin 1; the minus side shaded */
            float px = mx + ux * r * 0.55f - uy * r * 0.5f, py = my + uy * r * 0.55f + ux * r * 0.5f, k = 0.14f * c;
            line(o, W, H, px - k, py, px + k, py, lw, ink, a);
            line(o, W, H, px, py - k, px, py + k, lw, ink, a);
            for (int i = 1; i <= 3; i++) {
                float d = r * (0.62f + 0.1f * i), hh = sqrtf(fmaxf(0, r * r - d * d));
                float qx = mx - ux * d, qy = my - uy * d;
                line(o, W, H, qx - uy * hh, qy + ux * hh, qx + uy * hh, qy - ux * hh, lw * 0.8f, ink, a * 0.8f);
            }
        }
        break;
    }
    case PCB_PART_XTAL: {                       /* HC-49: a stadium */
        float in = 0.08f * c, hw = w / 2 - in, hh = h / 2 - in;
        rrect_line(o, W, H, mx, my, hw, hh, fminf(hw, hh), lw, ink, a);
        rrect_line(o, W, H, mx, my, hw - 0.12f * c, hh - 0.12f * c, fminf(hw, hh) - 0.12f * c, lw * 0.6f, ink, a * 0.5f);
        break;
    }
    case PCB_PART_HEADER: {                     /* a pin's square each, chamfered */
        int nx = (int)(w / c + 0.5f), ny = (int)(h / c + 0.5f);
        rect_line(o, W, H, x0 + 0.04f * c, y0 + 0.04f * c, x1 - 0.04f * c, y1 - 0.04f * c, lw, ink, a);
        for (int i = 1; i < nx; i++) line(o, W, H, x0 + i * c, y0 + 0.04f * c, x0 + i * c, y0 + 0.2f * c, lw, ink, a);
        for (int i = 1; i < nx; i++) line(o, W, H, x0 + i * c, y1 - 0.2f * c, x0 + i * c, y1 - 0.04f * c, lw, ink, a);
        for (int i = 1; i < ny; i++) line(o, W, H, x0 + 0.04f * c, y0 + i * c, x0 + 0.2f * c, y0 + i * c, lw, ink, a);
        for (int i = 1; i < ny; i++) line(o, W, H, x1 - 0.2f * c, y0 + i * c, x1 - 0.04f * c, y0 + i * c, lw, ink, a);
        float dx = side == 2 ? x1 - 0.5f * c : x0 + 0.5f * c, dy = side == 3 ? y1 - 0.5f * c : y0 + 0.5f * c;
        rrect_line(o, W, H, dx, dy, 0.42f * c, 0.42f * c, 0.02f * c, lw * 0.7f, ink, a * 0.7f);   /* pin 1 */
        break;
    }
    case PCB_PART_USB: {                        /* the shell, its mouth at the board's edge (side), two lugs */
        float in = 0.04f * c;
        rect_line(o, W, H, x0 + in, y0 + in, x1 - in, y1 - in, 1.3f * lw, ink, a);
        float d = 0.32f * c;
        float mx0 = side == 0 ? x0 + in : side == 2 ? x1 - in - d : x0 + 0.6f * c;
        float mx1 = side == 0 ? x0 + in + d : side == 2 ? x1 - in : x1 - 0.6f * c;
        float my0 = side == 1 ? y0 + in : side == 3 ? y1 - in - d : y0 + 0.6f * c;
        float my1 = side == 1 ? y0 + in + d : side == 3 ? y1 - in : y1 - 0.6f * c;
        for (float t = 0; t < 1; t += 0.2f) {   /* the mouth hatched */
            if (side == 0 || side == 2) line(o, W, H, mx0, my0 + t * (my1 - my0), mx1, my0 + (t + 0.1f) * (my1 - my0),
                                             lw * 0.6f, ink, a * 0.6f);
            else line(o, W, H, mx0 + t * (mx1 - mx0), my0, mx0 + (t + 0.1f) * (mx1 - mx0), my1, lw * 0.6f, ink, a * 0.6f);
        }
        rect_line(o, W, H, mx0, my0, mx1, my1, lw * 0.7f, ink, a);
        break;
    }
    case PCB_PART_HOLE: {                       /* a mounting hole: its drill, its keepout ring, a cross */
        float r = fminf(w, h) / 2 - 0.08f * c;
        ring(o, W, H, mx, my, r, lw, ink, a);
        ring(o, W, H, mx, my, r * 0.48f, 1.4f * lw, ink, a);
        line(o, W, H, mx - r * 1.12f, my, mx - r * 0.62f, my, lw * 0.7f, ink, a);
        line(o, W, H, mx + r * 0.62f, my, mx + r * 1.12f, my, lw * 0.7f, ink, a);
        line(o, W, H, mx, my - r * 1.12f, mx, my - r * 0.62f, lw * 0.7f, ink, a);
        line(o, W, H, mx, my + r * 0.62f, mx, my + r * 1.12f, lw * 0.7f, ink, a);
        break;
    }
    default:
        rect_line(o, W, H, x0 + 0.06f * c, y0 + 0.06f * c, x1 - 0.06f * c, y1 - 0.06f * c, lw, ink, a);
    }
}

extern int pcb_turned;                          /* pcbroute.c: the board's picture turned a quarter clockwise */

/* a part's name in the drafting hand, upright on the screen: above its outline at the left (as the screen shows it),
 * or in its middle when the part is big; the part's cells (x0, y0)..(x1, y1) in the picture */
void pcbl_label(uint8_t *o, int W, int H, const pcb_part *p, float x0, float y0, float x1, float y1, float c,
                const uint8_t ink[3], float a)
{
    float px = fminf(0.42f * c, 15);
    if (!p->ref[0] || px < 5 || p->kind == PCB_PART_HOLE) return;
    char s[8];
    snprintf(s, sizeof s, "%.6s", p->ref);
    int tw = text_line(s, px, 0, ink, NULL, 0, 0, 0, 0) + 2, th = (int)ceilf(px * 1.35f) + 2;
    uint8_t *t = calloc((size_t)tw * th, 4);
    if (!t) return;
    text_line(s, px, 0, ink, t, tw, th, 1, 1);
    for (int i = 0; i < tw * th; i++) t[4 * i + 3] = (uint8_t)(t[4 * i + 3] * a);
    int mid = p->w >= 3 && p->h >= 3;
    if (!pcb_turned) {
        float x = mid ? (x0 + x1 - tw) / 2 : x0 + 0.04f * c, y = mid ? (y0 + y1 - th) / 2 : y0 - 1.1f * px - 2;
        art_blend(o, W, H, t, tw, th, (int)floorf(x), (int)floorf(y));
    } else {                                    /* turned a quarter back: it reads upright once the picture turns */
        uint8_t *r = malloc((size_t)tw * th * 4);
        if (r) {
            for (int y = 0; y < tw; y++)
                for (int x = 0; x < th; x++) memcpy(r + 4 * (y * th + x), t + 4 * (x * tw + (tw - 1 - y)), 4);
            /* the screen's top is the picture's left, the screen's left its bottom */
            float x = mid ? (x0 + x1 - th) / 2 : x0 - 1.1f * px - 2, y = mid ? (y0 + y1 - tw) / 2 : y1 - 0.04f * c - tw;
            art_blend(o, W, H, r, th, tw, (int)floorf(x), (int)floorf(y));
            free(r);
        }
    }
    free(t);
}

/* an unused pin of a chip: a keepout on every layer, no pad, inside a part (not a mounting hole) */
int pcbl_dead_pin(const pcb_board *b, int i)
{
    int all = (1 << b->layers) - 1, x = i % b->w, y = i / b->w;
    if ((b->keep[i] & all) != all || pcb_pad_at(b, i) >= 0) return 0;
    for (int k = 0; k < b->nparts; k++) {
        const pcb_part *p = &b->part[k];
        if (p->kind != PCB_PART_HOLE && x >= p->x && x < p->x + p->w && y >= p->y && y < p->y + p->h) return 1;
    }
    return 0;
}

static void make_base(const pcb_scene *s)
{
    const pcb_board *b = &s->g->b;
    float c = s->cell;
    int fr = (int)fmaxf(3, fminf(roundf(0.2f * c), floorf(0.27f * c) - 1));   /* frame and paper inside 0.7 cell */
    float m = MARGIN * c;
    float bx = floorf(s->x0 - m) - fr, by = floorf(s->y0 - m) - fr;   /* the picture's top left on the screen */
    int pw = (int)ceilf(s->x0 + b->w * c + m) - (int)floorf(s->x0 - m);
    int ph = (int)ceilf(s->y0 + b->h * c + m) - (int)floorf(s->y0 - m);
    int W = pw + 2 * fr, H = ph + 2 * fr;
    uint8_t *o = malloc((size_t)W * H * 4);
    if (!o) return;
    art_plank(pw, ph, fr, o);
    float edge = fmaxf(3, 0.012f * pw);
    for (int y = fr; y < fr + ph; y++)          /* cream paper, fine fibres, a shade darker by the frame */
        for (int x = fr; x < fr + pw; x++) {
            float d = fminf(fminf(x - fr, fr + pw - 1 - x), fminf(y - fr, fr + ph - 1 - y));
            float sh = 1 + 0.016f * art_noise(x, y) + 0.012f * art_noise(x / 5 + 31, y / 5 + 17) -
                       0.06f * clampf(1 - d / edge, 0, 1);
            uint8_t *p = o + 4 * ((size_t)y * W + x);
            for (int j = 0; j < 3; j++) p[j] = (uint8_t)clampf(PAPER[j] * sh, 0, 255);
            p[3] = 255;
        }
    float gx = s->x0 - bx, gy = s->y0 - by;     /* cell (0, 0)'s top left in the picture */
    int sub = c >= 20 ? 4 : c >= 10 ? 2 : 1;    /* the fine grid: quarters of a cell, as room allows */
    for (int k = -sub * 2; k <= (b->w + 2) * sub; k++) {   /* the engineering grid, over the whole paper */
        float x = gx + k * c / sub;
        if (x < fr || x > fr + pw - 1) continue;
        float a = k % sub ? 0.06f : 0.13f;
        art_tint_rect(o, W, H, x - 0.5f, (float)fr, x + 0.5f, (float)(fr + ph), GRID, a);
    }
    for (int k = -sub * 2; k <= (b->h + 2) * sub; k++) {
        float y = gy + k * c / sub;
        if (y < fr || y > fr + ph - 1) continue;
        float a = k % sub ? 0.06f : 0.13f;
        art_tint_rect(o, W, H, (float)fr, y - 0.5f, (float)(fr + pw), y + 0.5f, GRID, a);
    }
    float lw = fmaxf(1.2f, 0.06f * c), bw = b->w * c, bh = b->h * c;
    rect_line(o, W, H, gx, gy, gx + bw, gy + bh, lw, INK, 0.85f);   /* the board's outline, corner marks outside */
    float t = 0.32f * c, g = 0.14f * c;
    for (int k = 0; k < 4; k++) {
        float cx = k & 1 ? gx + bw : gx, cy = k & 2 ? gy + bh : gy, sx = k & 1 ? 1 : -1, sy = k & 2 ? 1 : -1;
        line(o, W, H, cx + sx * g, cy, cx + sx * (g + t), cy, lw * 0.7f, INK, 0.6f);
        line(o, W, H, cx, cy + sy * g, cx, cy + sy * (g + t), lw * 0.7f, INK, 0.6f);
    }
    int all = (1 << b->layers) - 1;             /* the keepouts on every layer: pencil cross-hatched */
    for (int i = 0; i < b->w * b->h; i++) {
        int x = i % b->w, y = i / b->w;
        if ((b->keep[i] & all) != all || part_covers(b, PCB_PART_HOLE, x, y) || pcbl_dead_pin(b, i)) continue;
        float x0 = gx + x * c, y0 = gy + y * c, per = fmaxf(3, 0.2f * c);
        for (int yy = (int)y0; yy < (int)(y0 + c); yy++)
            for (int xx = (int)x0; xx < (int)(x0 + c); xx++) {
                if (xx < 0 || yy < 0 || xx >= W || yy >= H) continue;
                float u = fmodf(xx - x0 + yy - y0, per), v = fmodf(xx - x0 - (yy - y0) + 4 * c, per);
                float cov = fmaxf(clampf(0.7f - fabsf(u - per / 2) + 0.5f, 0, 1),
                                  clampf(0.7f - fabsf(v - per / 2) + 0.5f, 0, 1) * 0.7f);
                pzk_over(o + 4 * ((size_t)yy * W + xx), GRAPHITE, 0.38f * cov * (0.85f + 0.3f * art_noise(xx, yy)));
            }
#define KO(j) ((b->keep[j] & all) == all && !pcbl_dead_pin(b, j))
        int l = x > 0 && KO(i - 1), r = x < b->w - 1 && KO(i + 1), u = y > 0 && KO(i - b->w),
            d = y < b->h - 1 && KO(i + b->w);
#undef KO
        float e = fmaxf(1, 0.04f * c);           /* the area's edge */
        if (!l) line(o, W, H, x0, y0, x0, y0 + c, e, GRAPHITE, 0.6f);
        if (!r) line(o, W, H, x0 + c, y0, x0 + c, y0 + c, e, GRAPHITE, 0.6f);
        if (!u) line(o, W, H, x0, y0, x0 + c, y0, e, GRAPHITE, 0.6f);
        if (!d) line(o, W, H, x0, y0 + c, x0 + c, y0 + c, e, GRAPHITE, 0.6f);
    }
    for (int k = 0; k < b->nparts; k++) {       /* the parts, in fine ink, their names */
        const pcb_part *p = &b->part[k];
        float x0 = gx + p->x * c, y0 = gy + p->y * c, x1 = x0 + p->w * c, y1 = y0 + p->h * c;
        pcbl_part(o, W, H, p, x0, y0, x1, y1, c, INK, 0.8f);
        pcbl_label(o, W, H, p, x0, y0, x1, y1, c, INK, 0.75f);
    }
    ui_free(&base.t);
    base.t = ui_tex(W, H, o);
    base.x = bx;
    base.y = by;
    base.w = W;
    base.h = H;
    free(o);
}

/* the pads' ink: a ring round each pad's copper, another round its drill */
static void make_pads(const pcb_scene *s)
{
    const pcb_board *b = &s->g->b;
    float c = s->cell, ox = floorf(s->x0 - 0.5f * c), oy = floorf(s->y0 - 0.5f * c);
    int W = (int)ceilf((b->w + 1) * c) + 2, H = (int)ceilf((b->h + 1) * c) + 2;
    uint8_t *o = calloc((size_t)W * H, 4);
    if (!o) return;
    float lw = fmaxf(1.0f, 0.055f * c);
    for (int p = 0; p < b->npads; p++) {
        const pcb_pad *pd = &b->pad[p];
        float cx = s->x0 - ox + (pd->x + 0.5f) * c, cy = s->y0 - oy + (pd->y + 0.5f) * c;
        if (pd->kind == PCB_PAD_TH) {
            float r = (b->width[pd->net] == PCB_THICK ? PAD_R_THICK : PAD_R) * c;
            ring(o, W, H, cx, cy, r, lw, INK, 0.9f);
            ring(o, W, H, cx, cy, DRILL_R * c, lw * 0.85f, INK, 0.9f);
        } else {
            float a = pd->kind == PCB_PAD_TOP ? 0.9f : 0.55f;   /* a bottom pad: lighter */
            rrect_line(o, W, H, cx, cy, SMD_H * c, SMD_H * c, 0.1f * c, lw, INK, a);
        }
    }
    for (int i = 0; i < b->w * b->h; i++)       /* the unused pins: a ring, no copper, its drill */
        if (pcbl_dead_pin(b, i)) {
            float cx = s->x0 - ox + (i % b->w + 0.5f) * c, cy = s->y0 - oy + (i / b->w + 0.5f) * c;
            ring(o, W, H, cx, cy, PAD_R * c, lw, INK, 0.7f);
            ring(o, W, H, cx, cy, DRILL_R * c, lw * 0.85f, INK, 0.7f);
        }
    ui_free(&pads.t);
    pads.t = ui_tex(W, H, o);
    pads.x = ox;
    pads.y = oy;
    pads.w = W;
    pads.h = H;
    free(o);
}

/* layer l's ink: white, its rim a shade darker, a little grain (tinted by the layer's colour when drawn); a keepout of
 * that layer alone hatched in it */
static void make_copper(const pcb_scene *s, int l)
{
    const pcb_board *b = &s->g->b;
    float c = s->cell, ox = floorf(s->x0 - 0.5f * c), oy = floorf(s->y0 - 0.5f * c);
    int W = (int)ceilf((b->w + 1) * c) + 2, H = (int)ceilf((b->h + 1) * c) + 2;
    float *m = calloc((size_t)W * H, sizeof *m), *mi = calloc((size_t)W * H, sizeof *mi);
    uint8_t *o = malloc((size_t)W * H * 4);
    if (!m || !mi || !o) { free(m); free(mi); free(o); return; }
    float rim = fmaxf(0.8f, 0.05f * c);
    pcbl_copper_mask(s, l, m, W, H, ox, oy, 0);
    pcbl_copper_mask(s, l, mi, W, H, ox, oy, rim);
    for (int i = 0; i < W * H; i++) {
        uint8_t *p = o + 4 * i;
        float sh = 0.72f + 0.28f * mi[i], n = art_noise(i % W, i / W);
        p[0] = p[1] = p[2] = (uint8_t)(255 * clampf(sh + 0.04f * n, 0, 1));
        p[3] = (uint8_t)(255 * clampf(m[i] * (0.93f + 0.12f * n), 0, 1));
    }
    int all = (1 << b->layers) - 1;
    static const uint8_t WHITE[3] = {235, 235, 235};
    for (int i = 0; i < b->w * b->h; i++) {     /* this layer's own keepouts: hatched one way, outlined */
        if (!(b->keep[i] >> l & 1) || (b->keep[i] & all) == all) continue;
        float x0 = s->x0 - ox + i % b->w * c, y0 = s->y0 - oy + i / b->w * c, per = fmaxf(3, 0.22f * c),
              in = 0.06f * c;
        for (int yy = (int)(y0 + in); yy < (int)(y0 + c - in); yy++)
            for (int xx = (int)(x0 + in); xx < (int)(x0 + c - in); xx++) {
                if (xx < 0 || yy < 0 || xx >= W || yy >= H) continue;
                float u = fmodf(xx - x0 + yy - y0, per);
                pzk_over(o + 4 * ((size_t)yy * W + xx), WHITE, 0.55f * clampf(0.75f - fabsf(u - per / 2) + 0.5f, 0, 1));
            }
        rrect_line(o, W, H, x0 + c / 2, y0 + c / 2, c / 2 - in, c / 2 - in, 0.08f * c, fmaxf(1, 0.04f * c), WHITE,
                   0.55f);
    }
    ui_free(&cu[l].t);
    cu[l].t = ui_tex(W, H, o);
    cu[l].x = ox;
    cu[l].y = oy;
    cu[l].w = W;
    cu[l].h = H;
    free(m);
    free(mi);
    free(o);
}

/* ---- small pictures kept: a via's double circle, the stamp ------------------------------------------------------- */
static SDL_Texture *t_via, *t_stamp;
static int via_px, stamp_px;

static void make_via(float c)
{
    int S = (int)ceilf(2 * (VIA_R + 0.05f) * c) + 2;
    if (S == via_px && t_via) return;
    via_px = S;
    uint8_t *o = calloc((size_t)S * S, 4);
    if (!o) return;
    float lw = fmaxf(1.0f, 0.05f * c);
    ring(o, S, S, S / 2.0f, S / 2.0f, VIA_R * c, lw, INK, 0.9f);
    ring(o, S, S, S / 2.0f, S / 2.0f, VIA_DRILL * c, lw * 0.8f, INK, 0.9f);
    ui_free(&t_via);
    t_via = ui_tex(S, S, o);
    free(o);
}

/* the rubber stamp: two rings, a ring of small stars, a big tick; the ink taken unevenly */
static void make_stamp(int S)
{
    if (S == stamp_px && t_stamp) return;
    stamp_px = S;
    uint8_t *o = calloc((size_t)S * S, 4);
    if (!o) return;
    float R = S / 2.0f - 1, cx = S / 2.0f;
    pzk_arc(o, S, S, cx, cx, R * 0.88f, R, 0, 360, STAMP, 1);
    pzk_arc(o, S, S, cx, cx, R * 0.66f, R * 0.71f, 0, 360, STAMP, 1);
    art_fig *f = art_fig_new();
    for (int k = 0; k < 12; k++) {
        float a = k * 2 * ART_PI / 12;
        art_star(f, ART_PART, 0.5f + 0.395f * cosf(a), 0.5f + 0.395f * sinf(a), 0.045f);
    }
    float tick[] = {0.30f, 0.52f, 0.37f, 0.45f, 0.46f, 0.55f, 0.66f, 0.32f, 0.73f, 0.39f, 0.46f, 0.68f};
    art_poly(f, ART_PART, tick, 6);
    uint8_t *q = calloc((size_t)S * S, 4);
    if (q) {
        art_fig_paint(q, S, f, STAMP, STAMP, 0, 0);
        art_blend(o, S, S, q, S, S, 0, 0);
        free(q);
    } else art_fig_free(f);
    for (int i = 0; i < S * S; i++) {           /* the ink uneven: worn patches, a grain */
        float n = 0.6f * art_noise(i % S / 3 + 7, i / S / 3 + 3) + 0.4f * art_noise(i % S, i / S);
        o[4 * i + 3] = (uint8_t)(o[4 * i + 3] * clampf(0.82f + 0.9f * n, 0.25f, 1));
    }
    ui_free(&t_stamp);
    t_stamp = ui_tex(S, S, o);
    free(o);
}

/* ---- each frame ------------------------------------------------------------------------------------------------- */
static void put(SDL_Texture *t, float x, float y, int w, int h) { if (t) ui_put(t, x, y, (float)w, (float)h); }

static void tint(SDL_Texture *t, const uint8_t rgb[3], int a, SDL_BlendMode mode)
{
    SDL_SetTextureBlendMode(t, mode);
    SDL_SetTextureColorMod(t, rgb[0], rgb[1], rgb[2]);
    SDL_SetTextureAlphaMod(t, (Uint8)a);
}

static void mix(const uint8_t a[3], const uint8_t b[3], float f, uint8_t out[3])
{
    f = clampf(f, 0, 1);
    for (int i = 0; i < 3; i++) out[i] = (uint8_t)(a[i] + (b[i] - a[i]) * f);
}

static void draw_layers(const pcb_scene *s, float dry_x, int dry)   /* dry: the ink gold left of dry_x */
{
    const pcb_board *b = &s->g->b;
    int order[PCB_LAYERS], n = 0;
    for (int l = b->layers - 1; l >= 0; l--)    /* the bottom first, the one drawn on last */
        if (l != s->layer) order[n++] = l;
    if (s->layer >= 0 && s->layer < b->layers) order[n++] = s->layer;
    for (int k = 0; k < n; k++) {
        int l = order[k], a = l == s->layer || s->solved_ms ? 255 : BEHIND;
        SDL_Texture *t = cu[l].t;
        if (!t) continue;
        const uint8_t *col = LAYER[layer_ix(l, b->layers)];
        tint(t, col, a, SDL_BLENDMODE_BLEND);
        put(t, cu[l].x, cu[l].y, cu[l].w, cu[l].h);
        if (dry) {                              /* the ink drying gold: left of the line, and a sheen on it */
            uint8_t g[3];
            mix(col, GOLD, 0.24f, g);
            SDL_Rect clip = {(int)cu[l].x, (int)cu[l].y, (int)(dry_x - cu[l].x), cu[l].h};
            if (clip.w > 0) {
                SDL_RenderSetClipRect(ui.r, &clip);
                tint(t, g, a, SDL_BLENDMODE_BLEND);
                put(t, cu[l].x, cu[l].y, cu[l].w, cu[l].h);
                SDL_RenderSetClipRect(ui.r, NULL);
            }
            if (dry == 1) {                     /* the sheen: soft slices, brightest at the line */
                static const uint8_t SHEEN[3] = {170, 128, 40};
                float band = 2.4f * s->cell;
                for (int k = 0; k < 10; k++) {
                    float u0 = k / 10.0f;
                    int xa = (int)floorf(dry_x - band * (1 - u0)), xb = (int)floorf(dry_x - band * (0.9f - u0));
                    SDL_Rect sh = {xa, (int)cu[l].y, xb - xa, cu[l].h};
                    float f = u0 < 0.8f ? u0 / 0.8f : (1 - u0) / 0.2f + 0.4f;
                    SDL_RenderSetClipRect(ui.r, &sh);
                    tint(t, SHEEN, (int)(a * clampf(f, 0, 1)), SDL_BLENDMODE_ADD);
                    put(t, cu[l].x, cu[l].y, cu[l].w, cu[l].h);
                }
                SDL_RenderSetClipRect(ui.r, NULL);
            }
        }
        tint(t, (const uint8_t[3]){255, 255, 255}, 255, SDL_BLENDMODE_BLEND);
    }
}

/* a net open in one cell (its copper on two layers there, no via between them): a small ring instead of an airwire */
void pcbl_open_ring(float x, float y, float c, float wd, pzk_rgba col, int add)
{
    float r = 0.42f * c;
    for (int k = 0; k < 16; k += 2) {           /* (dashed, as the airwires) */
        float a = k * 0.3926991f, e = a + 0.3926991f;
        pzk_line(x + r * cosf(a), y + r * sinf(a), x + r * cosf(e), y + r * sinf(e), wd, 0.5f, col, add);
    }
}

/* the keepouts a look does not have in its picture, hatched live: each layer's own in its colour (the one drawn on
 * brighter), with `every` also the ones of every layer, in grey (not under a mounting hole or an unused pin) */
void pcbl_keep_hatch(const pcb_scene *s, uint32_t (*layer_rgb)(int, int), int every)
{
    const pcb_board *b = &s->g->b;
    int all = (1 << b->layers) - 1;
    float c = s->cell, wd = fmaxf(1, 0.07f * c), e = 0.06f * c;
    for (int i = 0; i < b->w * b->h; i++) {
        int m = b->keep[i] & all, x = i % b->w, y = i / b->w;
        if (!m || (m == all && (!every || pcbl_dead_pin(b, i))) || part_covers(b, PCB_PART_HOLE, x, y)) continue;
        float x0 = s->x0 + x * c + e, y0 = s->y0 + y * c + e, w = c - 2 * e;
        for (int l = 0; l < b->layers; l++) {
            if (!(m >> l & 1)) continue;
            if (m != all && l != s->layer && s->layer >= 0 && s->g->c.cu[s->layer][i]) continue;   /* (under copper) */
            uint32_t rgb = m == all ? 0xd8d8d8 : layer_rgb(l, b->layers);
            pzk_rgba col = {(Uint8)(rgb >> 16), (Uint8)(rgb >> 8), (Uint8)rgb,
                            (Uint8)(m == all ? 150 : l == s->layer ? 220 : 90)};
            for (int k = 1; k < 6; k++) {       /* five diagonals, corner to corner; an odd layer's the other way */
                float t = k / 3.0f, a = fmaxf(0, t - 1) * w, z = fminf(1, t) * w;
                if (l & 1) pzk_line(x0 + w - a, y0 + z, x0 + w - z, y0 + a, wd, 0.5f, col, 0);
                else pzk_line(x0 + a, y0 + z, x0 + z, y0 + a, wd, 0.5f, col, 0);
            }
            if (m == all) break;
        }
    }
}

static void dotted(float ax, float ay, float bx, float by, float c, float r, pzk_rgba col)
{
    float dx = bx - ax, dy = by - ay, L = hypotf(dx, dy), skip = 0.4f * c, step = fmaxf(4, 0.2f * c);
    if (L < 2 * skip) return;
    int n = (int)((L - 2 * skip) / step);
    float off = (L - 2 * skip - n * step) / 2 + skip;
    for (int i = 0; i <= n; i++) {
        float t = (off + i * step) / L;
        pzk_dot(ax + dx * t, ay + dy * t, r, 0, col, 0);
    }
}

static void paper_board(const pcb_scene *s)
{
    const pcb_game *g = s->g;
    const pcb_board *b = &g->b;
    float c = s->cell;
    if (c < 2 || b->w <= 0) return;
    uint32_t gk = pcbl_hash(2166136261u, &s->x0, sizeof s->x0);
    gk = pcbl_hash(gk, &s->y0, sizeof s->y0);
    gk = pcbl_hash(gk, &c, sizeof c);
    gk = pcbl_hash(gk, b, sizeof *b);
    int light = art_frame_is_light();
    gk = pcbl_hash(gk, &light, sizeof light);
    gk = pcbl_hash(gk, &pcb_turned, sizeof pcb_turned);
    if (gk != geo_key || !base.t) {
        geo_key = gk;
        make_base(s);
        make_pads(s);
        for (int l = 0; l < PCB_LAYERS; l++) cu[l].key = 0;
        make_via(c);
    }
    for (int l = 0; l < b->layers; l++) {
        uint32_t k = pcbl_hash(gk, g->c.cu[l], sizeof g->c.cu[l]);
        k = pcbl_hash(k, g->c.link[l], sizeof g->c.link[l]);
        k = pcbl_hash(k, g->c.via, sizeof g->c.via) | 1;
        if (k != cu[l].key) { cu[l].key = k; make_copper(s, l); }
    }
    put(base.t, base.x, base.y, base.w, base.h);
    int anim = 0;
    float dry_x = 0;
    int dry = 0;
    if (s->solved_ms) {
        float t = clampf(s->solved_ms / (float)DRY_MS, 0, 1);
        dry_x = s->x0 - 2 * c + t * (b->w * c + 4 * c);
        dry = t < 1 ? 1 : 2;
        anim |= t < 1;
    }
    draw_layers(s, dry_x, dry);
    put(pads.t, pads.x, pads.y, pads.w, pads.h);
    if (t_via) {                                /* the vias' double circles */
        for (int i = 0; i < b->w * b->h; i++)
            if (g->c.via[i]) ui_put_c(t_via, s->x0 + (i % b->w + 0.5f) * c, s->y0 + (i / b->w + 0.5f) * c,
                                      (float)via_px, (float)via_px);
    }
    if (s->focus >= 0 && !s->solved_ms) {       /* the net in hand: its pads in gold light */
        float pulse = 0.5f + 0.5f * sinf(s->ms / 260.0f);
        for (int p = 0; p < b->npads; p++)
            if (b->pad[p].net == s->focus)
                ui_mark_gold_a(s->x0 + (b->pad[p].x + 0.5f) * c, s->y0 + (b->pad[p].y + 0.5f) * c, 1.25f * c,
                               0.3f + 0.25f * pulse);
        anim = 1;
    }
    ratsnest(g);                                /* the airwires: dotted pencil */
    for (int i = 0; i < nair; i++) {
        int f = air[i].net == s->focus;
        pzk_rgba col = f ? (pzk_rgba){60, 60, 70, 235} : (pzk_rgba){GRAPHITE[0], GRAPHITE[1], GRAPHITE[2], 170};
        if (air[i].ax == air[i].bx && air[i].ay == air[i].by) {
            pcbl_open_ring(s->x0 + (air[i].ax + 0.5f) * c, s->y0 + (air[i].ay + 0.5f) * c, c, fmaxf(1.4f, 0.09f * c),
                           col, 0);
            continue;
        }
        dotted(s->x0 + (air[i].ax + 0.5f) * c, s->y0 + (air[i].ay + 0.5f) * c, s->x0 + (air[i].bx + 0.5f) * c,
               s->y0 + (air[i].by + 0.5f) * c, c, fmaxf(1.6f, (f ? 0.1f : 0.075f) * c), col);
    }
    if (s->draft && s->ndraft > 0 && s->focus >= 0 && s->layer >= 0) {   /* the stroke: wet ink, not laid yet */
        const uint8_t *col = LAYER[layer_ix(s->layer, b->layers)];
        float wd = (b->width[s->focus] == PCB_THICK ? TRACE_THICK : TRACE_THIN) * c;
        for (int i = 0; i < s->ndraft; i++) {
            int cell = s->draft[i];
            float x = s->x0 + (cell % b->w + 0.5f) * c, y = s->y0 + (cell / b->w + 0.5f) * c;
            int bad = !s->draft_ok && i == s->ndraft - 1;
            pzk_rgba pc = bad ? (pzk_rgba){DENY[0], DENY[1], DENY[2], 230} : (pzk_rgba){col[0], col[1], col[2], 170};
            if (i) {
                int pcell = s->draft[i - 1];
                float px = s->x0 + (pcell % b->w + 0.5f) * c, py = s->y0 + (pcell / b->w + 0.5f) * c;
                pzk_line(px, py, x, y, wd, 0, pc, 0);
            }
            pzk_dot(x, y, wd, 0, pc, 0);
            if (bad) {                          /* a small cross where it is refused */
                float k = 0.22f * c;
                pzk_rgba d = {DENY[0], DENY[1], DENY[2], 255};
                pzk_line(x - k, y - k, x + k, y + k, fmaxf(1.5f, 0.07f * c), 0, d, 0);
                pzk_line(x - k, y + k, x + k, y - k, fmaxf(1.5f, 0.07f * c), 0, d, 0);
            }
        }
        int last = s->draft[s->ndraft - 1];     /* the pen's nib */
        float x = s->x0 + (last % b->w + 0.5f) * c, y = s->y0 + (last / b->w + 0.5f) * c;
        pzk_dot(x, y, 0.62f * c, fmaxf(1, 0.12f * c), (pzk_rgba){INK[0], INK[1], INK[2], 60}, 0);
    }
    if (s->bad >= 0 && s->bad < b->w * b->h)
        ui_mark_glow(s->x0 + (s->bad % b->w + 0.5f) * c, s->y0 + (s->bad / b->w + 0.5f) * c, 1.3f * c);
    if (s->solved_ms > DRY_MS / 2) {            /* the stamp lands in the corner */
        float bw = b->w * c, bh = b->h * c;
        int S = (int)fminf(3.4f * c, 0.42f * fminf(bw, bh) + 0.8f * c);
        make_stamp(S);
        float t = (s->solved_ms - DRY_MS / 2) / (float)STAMP_MS, k = t < 1 ? 1 + 0.9f * (1 - t) * (1 - t) : 1;
        if (t_stamp) {
            SDL_SetTextureAlphaMod(t_stamp, (Uint8)(235 * clampf(t * 2.5f, 0, 1)));
            ui_put_rot(t_stamp, s->x0 + bw - 0.58f * S, s->y0 + bh - 0.56f * S, S * k, S * k, -14);
            SDL_SetTextureAlphaMod(t_stamp, 255);
        }
        anim |= t < 1;
    }
    if (anim) ui_animate();
}

const pcb_look pcb_look_paper = {"paper", NULL, paper_board, paper_rgb, NULL};
