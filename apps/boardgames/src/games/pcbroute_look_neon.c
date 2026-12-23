/*
 * Trace Route's "neon" look: glowing copper on a deep dark board. Each layer its own neon (the top hot magenta, the
 * bottom cyan, the inner ones lime and amber), a bloom round it and a white-hot line down its middle; the layers
 * behind the one drawn on dim. Pads as glowing rings, the parts' outlines and names in a faint violet silkscreen, the
 * keepouts in dark crimson hatching, the airwires as faint flickering dashes, the stroke being drawn white-hot.
 * Solved: the board powers up, a flash, then current pulses running along every net from its first pad.
 * Cached: the board (and all that never moves) a picture; each layer three pictures (its copper, its hot middle, its
 * bloom at half size, blurred) made again when its copper changes; the backdrop a stretched gradient. Drawn each
 * frame: the airwires, the stroke, the pulses (soft dots).
 * The geometry it shares with the paper look (pcbroute_look_paper.c): the copper's coverage, the ratsnest, the parts'
 * outlines and names.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "games/pcbroute_look.h"
#include "games/pzkit.h"
#include "shell.h"

/* pcbroute_look_paper.c */
uint32_t pcbl_hash(uint32_t h, const void *p, size_t n);
void pcbl_copper_mask(const pcb_scene *s, int l, float *m, int W, int H, float ox, float oy, float shrink);
int  pcbl_ratsnest(const pcb_game *g, float *out, int max);
void pcbl_part(uint8_t *o, int W, int H, const pcb_part *p, float x0, float y0, float x1, float y1, float c,
               const uint8_t ink[3], float a);
void pcbl_label(uint8_t *o, int W, int H, const pcb_part *p, float x0, float y0, float x1, float y1, float c,
                const uint8_t ink[3], float a);
int  pcbl_dead_pin(const pcb_board *b, int cell);
extern int pcb_turned;                          /* pcbroute.c */

#define PAD_R 0.35f                             /* as the paper's copper */
#define PAD_R_THICK 0.40f
#define TRACE_THIN 0.22f
#define TRACE_THICK 0.46f
#define MARGIN 0.4f                             /* board round the cells */
#define BLOOM 0.42f                             /* the glow's reach, a part of a cell */
#define FLASH_MS 700                            /* solved: the power-up flash */
#define PULSE_SPEED 5.5f                        /* cells a second */
#define PULSE_GAP 3.2f                          /* cells between two pulses */

static const uint8_t LAYER[4][3] = {{255, 52, 200}, {150, 255, 70}, {255, 178, 40}, {40, 224, 255}};
static const uint8_t BOARD[3] = {11, 13, 30}, SILK[3] = {150, 138, 220}, EDGE[3] = {110, 120, 255},
                     KEEP[3] = {170, 34, 96}, DOTS[3] = {64, 74, 132}, DENY[3] = {255, 60, 60};
static const int WX[8] = {1, 1, 0, -1, -1, -1, 0, 1}, WY[8] = {0, 1, 1, 1, 0, -1, -1, -1};

static int layer_ix(int layer, int layers)
{
    if (layer <= 0) return 0;
    if (layer >= layers - 1) return 3;
    return layer;
}

static uint32_t neon_rgb(int layer, int layers)
{
    const uint8_t *c = LAYER[layer_ix(layer, layers)];
    return (uint32_t)c[0] << 16 | (uint32_t)c[1] << 8 | c[2];
}

static void mix(const uint8_t a[3], const uint8_t b[3], float f, uint8_t out[3])
{
    f = clampf(f, 0, 1);
    for (int i = 0; i < 3; i++) out[i] = (uint8_t)(a[i] + (b[i] - a[i]) * f);
}

static const uint8_t WHITE[3] = {255, 255, 255};

/* ---- the backdrop: a deep violet night, the board's grid running on faintly ------------------------------------- */
static SDL_Texture *t_sky;

static void neon_backdrop(const pcb_scene *s)
{
    if (!t_sky) {                               /* a deep violet night, lighter in the middle, fading into the table */
        enum { N = 32 };
        uint8_t *o = ui_buf(N, N);
        for (int y = 0; y < N; y++)
            for (int x = 0; x < N; x++) {
                float u = (x + 0.5f) / N, v = (y + 0.5f) / N, k = 1 - 4 * (v - 0.5f) * (v - 0.5f);
                float e = fminf(fminf(u, 1 - u), fminf(v, 1 - v)) / 0.16f;
                uint8_t *p = o + 4 * (y * N + x);
                p[0] = (uint8_t)(6 + 14 * k);
                p[1] = (uint8_t)(5 + 6 * k);
                p[2] = (uint8_t)(16 + 26 * k);
                p[3] = (uint8_t)(255 * ui_ease(clampf(e, 0, 1)));
            }
        t_sky = ui_tex(N, N, o);
    }
    if (t_sky) ui_put(t_sky, s->sx, s->sy, s->sw, s->sh);
    float step = 2 * s->cell, in = 0.16f * fminf(s->sw, s->sh);   /* the board's grid running on, inside the fade */
    if (step < 12) return;
    float x0 = s->sx + in, x1 = s->sx + s->sw - in, y0 = s->sy + in, y1 = s->sy + s->sh - in;
    float x = s->x0 + step * ceilf((x0 - s->x0) / step);
    for (; x < x1; x += step) ui_fill(floorf(x), y0, 1, y1 - y0, 70, 40, 140, 30);
    float y = s->y0 + step * ceilf((y0 - s->y0) / step);
    for (; y < y1; y += step) ui_fill(x0, floorf(y), x1 - x0, 1, 70, 40, 140, 30);
}

/* ---- the board: the dark laminate, its glowing edge, a dot a cell, the keepouts, the silkscreen ---------------- */
static struct { uint32_t key; SDL_Texture *t; float x, y; int w, h; } base;
static struct { uint32_t key; SDL_Texture *core, *hot, *glow; float x, y; int w, h; } cu[PCB_LAYERS];
static uint32_t geo_key;

static float rbox(float px, float py, float x0, float y0, float x1, float y1, float rad)   /* outside: > 0 (pixels) */
{
    float cx = (x0 + x1) / 2, cy = (y0 + y1) / 2, hw = (x1 - x0) / 2, hh = (y1 - y0) / 2;
    float dx = fabsf(px - cx) - (hw - rad), dy = fabsf(py - cy) - (hh - rad);
    return hypotf(fmaxf(dx, 0), fmaxf(dy, 0)) + fminf(fmaxf(dx, dy), 0) - rad;
}

static void make_base(const pcb_scene *s)
{
    const pcb_board *b = &s->g->b;
    float c = s->cell, m = MARGIN * c, gl = 0.3f * c;
    float bx = floorf(s->x0 - m - gl), by = floorf(s->y0 - m - gl);
    int W = (int)ceilf(s->x0 + b->w * c + m + gl - bx), H = (int)ceilf(s->y0 + b->h * c + m + gl - by);
    uint8_t *o = malloc((size_t)W * H * 4);
    if (!o) return;
    float x0 = s->x0 - m - bx, y0 = s->y0 - m - by, x1 = s->x0 + b->w * c + m - bx, y1 = s->y0 + b->h * c + m - by;
    float rad = 0.32f * c, ew = fmaxf(1.2f, 0.05f * c);
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            uint8_t *p = o + 4 * ((size_t)y * W + x);
            float d = rbox(x + 0.5f, y + 0.5f, x0, y0, x1, y1, rad);
            float in = clampf(0.5f - d, 0, 1);
            float glow = d > 0 ? 0.38f * expf(-d / (0.09f * c)) : 0;   /* the edge's bloom, outside */
            float edge = clampf(ew / 2 - fabsf(d + ew) + 0.5f, 0, 1);   /* the lit rim, just inside */
            float n = art_noise(x, y), v = clampf(-d / (1.2f * c), 0, 1);
            uint8_t col[3];
            for (int j = 0; j < 3; j++)         /* the laminate: a faint weave, lighter inside */
                col[j] = (uint8_t)clampf(BOARD[j] * (0.86f + 0.22f * v) + 4 * n, 0, 255);
            p[0] = col[0];
            p[1] = col[1];
            p[2] = col[2];
            p[3] = (uint8_t)(255 * in);
            if (glow > 0 && in < 1) {
                p[0] = EDGE[0];
                p[1] = EDGE[1];
                p[2] = EDGE[2];
                p[3] = (uint8_t)(255 * fmaxf(in, glow * (1 - in)));
                if (in > 0) { mix(col, EDGE, 1 - in, p); p[3] = 255; }
            }
            if (edge > 0) pzk_over(p, EDGE, 0.75f * edge);
        }
    float gx = s->x0 - bx, gy = s->y0 - by;
    for (int y = 0; y < b->h; y++)              /* a faint dot a cell: the routing grid */
        for (int x = 0; x < b->w; x++)
            pzk_ball(o, W, H, gx + (x + 0.5f) * c, gy + (y + 0.5f) * c, fmaxf(0.8f, 0.045f * c), DOTS, 0.9f, 0);
    int all = (1 << b->layers) - 1;
    for (int i = 0; i < b->w * b->h; i++) {     /* the keepouts on every layer: dark crimson, hatched */
        int x = i % b->w, y = i / b->w, hole = 0;
        if ((b->keep[i] & all) != all || pcbl_dead_pin(b, i)) continue;
        for (int k = 0; k < b->nparts; k++) {
            const pcb_part *p = &b->part[k];
            if (p->kind == PCB_PART_HOLE && x >= p->x && x < p->x + p->w && y >= p->y && y < p->y + p->h) hole = 1;
        }
        if (hole) continue;
        float cx0 = gx + x * c, cy0 = gy + y * c, per = fmaxf(3, 0.22f * c);
        for (int yy = (int)cy0; yy < (int)(cy0 + c); yy++)
            for (int xx = (int)cx0; xx < (int)(cx0 + c); xx++) {
                if (xx < 0 || yy < 0 || xx >= W || yy >= H) continue;
                float u = fmodf(xx - cx0 + yy - cy0, per);
                uint8_t *p = o + 4 * ((size_t)yy * W + xx);
                pzk_over(p, (const uint8_t[3]){30, 8, 26}, 0.85f);
                pzk_over(p, KEEP, 0.5f * clampf(0.7f - fabsf(u - per / 2) + 0.5f, 0, 1));
            }
    }
    for (int k = 0; k < b->nparts; k++) {       /* the silkscreen */
        const pcb_part *p = &b->part[k];
        float px0 = gx + p->x * c, py0 = gy + p->y * c, px1 = px0 + p->w * c, py1 = py0 + p->h * c;
        pcbl_part(o, W, H, p, px0, py0, px1, py1, c, SILK, 0.55f);
        pcbl_label(o, W, H, p, px0, py0, px1, py1, c, SILK, 0.7f);
    }
    for (int i = 0; i < b->w * b->h; i++)       /* the unused pins: an unlit ring, its drill dark */
        if (pcbl_dead_pin(b, i)) {
            float cx = gx + (i % b->w + 0.5f) * c, cy = gy + (i / b->w + 0.5f) * c, r = PAD_R * c;
            pzk_arc(o, W, H, cx, cy, r - fmaxf(1.5f, 0.1f * c), r, 0, 360, SILK, 0.5f);
            pzk_ball(o, W, H, cx, cy, 0.13f * c, (const uint8_t[3]){4, 4, 10}, 1, 0);
        }
    ui_free(&base.t);
    base.t = ui_tex(W, H, o);
    base.x = bx;
    base.y = by;
    base.w = W;
    base.h = H;
    free(o);
}

/* ---- a layer's copper: the core (rings for pads), its white-hot middle, its bloom -------------------------------- */
static void box_blur(float *a, float *tmp, int W, int H, int r)
{
    if (r < 1) return;
    float k = 1.0f / (2 * r + 1);
    for (int y = 0; y < H; y++) {               /* across */
        float sum = 0;
        for (int x = -r - 1; x < r; x++) sum += a[y * W + (x < 0 ? 0 : x >= W ? W - 1 : x)];
        for (int x = 0; x < W; x++) {
            int in = x + r, out = x - r - 1;
            sum += a[y * W + (in >= W ? W - 1 : in)] - a[y * W + (out < 0 ? 0 : out)];
            tmp[y * W + x] = sum * k;
        }
    }
    for (int x = 0; x < W; x++) {               /* down */
        float sum = 0;
        for (int y = -r - 1; y < r; y++) sum += tmp[(y < 0 ? 0 : y >= H ? H - 1 : y) * W + x];
        for (int y = 0; y < H; y++) {
            int in = y + r, out = y - r - 1;
            sum += tmp[(in >= H ? H - 1 : in) * W + x] - tmp[(out < 0 ? 0 : out) * W + x];
            a[y * W + x] = sum * k;
        }
    }
}

static SDL_Texture *mask_tex(const float *m, int W, int H, float gain)
{
    uint8_t *o = ui_buf(W, H);
    for (int i = 0; i < W * H; i++) {
        o[4 * i] = o[4 * i + 1] = o[4 * i + 2] = 255;
        o[4 * i + 3] = (uint8_t)(255 * clampf(m[i] * gain, 0, 1) + 0.5f);
    }
    return ui_tex(W, H, o);
}

static void make_copper(const pcb_scene *s, int l)
{
    const pcb_board *b = &s->g->b;
    float c = s->cell, pad = 0.5f + BLOOM;
    float ox = floorf(s->x0 - pad * c), oy = floorf(s->y0 - pad * c);
    int W = (int)ceilf((b->w + 2 * pad) * c) + 2, H = (int)ceilf((b->h + 2 * pad) * c) + 2;
    float *m = calloc((size_t)W * H, sizeof *m), *mi = calloc((size_t)W * H, sizeof *mi);
    int gw = W / 2 + 1, gh = H / 2 + 1;
    float *g = calloc((size_t)gw * gh, sizeof *g), *tmp = calloc((size_t)gw * gh, sizeof *tmp);
    if (!m || !mi || !g || !tmp) { free(m); free(mi); free(g); free(tmp); return; }
    pcbl_copper_mask(s, l, m, W, H, ox, oy, 0);
    pcbl_copper_mask(s, l, mi, W, H, ox, oy, fmaxf(1.0f, 0.075f * c));
    for (int p = 0; p < b->npads; p++) {        /* the pads as rings: their middle dim */
        const pcb_pad *pd = &b->pad[p];
        if (!pcb_pad_on(b, p, l)) continue;
        float cx = s->x0 - ox + (pd->x + 0.5f) * c, cy = s->y0 - oy + (pd->y + 0.5f) * c;
        float r = (pd->kind == PCB_PAD_TH ? (b->width[pd->net] == PCB_THICK ? PAD_R_THICK : PAD_R) : 0.33f) * c,
              ri = r - fmaxf(1.5f, 0.1f * c);
        for (int y = (int)fmaxf(0, cy - r - 1); y < H && y <= cy + r + 1; y++)
            for (int x = (int)fmaxf(0, cx - r - 1); x < W && x <= cx + r + 1; x++) {
                float dx = fabsf(x + 0.5f - cx), dy = fabsf(y + 0.5f - cy);
                float d = pd->kind == PCB_PAD_TH ? hypotf(dx, dy) : fmaxf(dx, dy);
                float k = clampf(ri - d + 0.5f, 0, 1);   /* inside the ring */
                m[y * W + x] *= 1 - 0.62f * k;
                mi[y * W + x] *= 1 - k;
            }
    }
    for (int y = 0; y < gh; y++)                /* the bloom: half size, blurred three times */
        for (int x = 0; x < gw; x++) {
            float v = 0;
            for (int j = 0; j < 4; j++) {
                int xx = 2 * x + (j & 1), yy = 2 * y + (j >> 1);
                if (xx < W && yy < H) v += m[yy * W + xx];
            }
            g[y * gw + x] = v / 4;
        }
    int r = (int)fmaxf(1, BLOOM * c / 2 / 2.2f);
    for (int k = 0; k < 3; k++) box_blur(g, tmp, gw, gh, r);
    ui_free(&cu[l].core);
    ui_free(&cu[l].hot);
    ui_free(&cu[l].glow);
    cu[l].core = mask_tex(m, W, H, 1);
    cu[l].hot = mask_tex(mi, W, H, 1);
    cu[l].glow = mask_tex(g, gw, gh, 2.4f);
    cu[l].x = ox;
    cu[l].y = oy;
    cu[l].w = W;
    cu[l].h = H;
    free(m);
    free(mi);
    free(g);
    free(tmp);
}

/* ---- the pulses: each net's copper measured from its first pad (cells along it), over the layers ---------------- */
static float dist[PCB_LAYERS][PCB_CELLS];
static uint32_t dist_key;

static void measure(const pcb_game *g)
{
    const pcb_board *b = &g->b;
    uint32_t key = pcbl_hash(2166136261u, &g->c, sizeof g->c);
    if (key == dist_key) return;
    dist_key = key;
    int n = b->w * b->h;
    static unsigned char done[PCB_LAYERS][PCB_CELLS];
    for (int l = 0; l < PCB_LAYERS; l++)
        for (int i = 0; i < PCB_CELLS; i++) { dist[l][i] = -1; done[l][i] = 0; }
    for (int net = 0; net < b->nnets; net++) {
        int first = -1;
        for (int p = 0; p < b->npads && first < 0; p++)
            if (b->pad[p].net == net) first = p;
        if (first < 0) continue;
        int c0 = b->pad[first].x + b->pad[first].y * b->w;
        for (int l = 0; l < b->layers; l++)
            if (pcb_pad_on(b, first, l)) dist[l][c0] = 0;
        for (;;) {                              /* Dijkstra, the plain way: a few hundred cells */
            int bl = -1, bi = -1;
            float bd = 1e9f;
            for (int l = 0; l < b->layers; l++)
                for (int i = 0; i < n; i++)
                    if (!done[l][i] && dist[l][i] >= 0 && dist[l][i] < bd && g->c.cu[l][i] == net + 1) {
                        bd = dist[l][i];
                        bl = l;
                        bi = i;
                    }
            if (bl < 0) break;
            done[bl][bi] = 1;
            for (int d = 0; d < 8; d++)
                if (g->c.link[bl][bi] >> d & 1) {
                    int j = pcb_next(b, bi, d);
                    float nd = bd + (d & 1 ? 1.4142f : 1);
                    if (j >= 0 && (dist[bl][j] < 0 || nd < dist[bl][j])) dist[bl][j] = nd;
                }
            int p = pcb_pad_at(b, bi), through = g->c.via[bi] || (p >= 0 && b->pad[p].kind == PCB_PAD_TH);
            if (through)
                for (int l = 0; l < b->layers; l++)
                    if (g->c.cu[l][bi] == net + 1 && (dist[l][bi] < 0 || bd < dist[l][bi])) dist[l][bi] = bd;
        }
    }
}

static void draw_pulses(const pcb_scene *s, int l, float t, int a)
{
    const pcb_game *g = s->g;
    const pcb_board *b = &g->b;
    float c = s->cell, phase = fmodf(t * PULSE_SPEED, PULSE_GAP);
    uint8_t hot[3];
    mix(LAYER[layer_ix(l, b->layers)], WHITE, 0.45f, hot);
    for (int i = 0; i < b->w * b->h; i++) {
        if (!g->c.cu[l][i]) continue;
        for (int d = 0; d < 8; d++) {
            if (!(g->c.link[l][i] >> d & 1)) continue;
            int j = pcb_next(b, i, d);
            if (j < 0) continue;
            float da = dist[l][i], db = dist[l][j];
            if (da < 0 || db <= da) continue;   /* each piece once, the way the current goes */
            int k0 = (int)ceilf((da - phase) / PULSE_GAP), k1 = (int)floorf((db - phase) / PULSE_GAP);
            for (int k = k0; k <= k1; k++) {
                float u = (phase + k * PULSE_GAP - da) / (db - da);
                if (u < 0 || u >= 1) continue;
                float x = s->x0 + (i % b->w + 0.5f + u * WX[d]) * c, y = s->y0 + (i / b->w + 0.5f + u * WY[d]) * c;
                pzk_dot(x, y, 0.5f * c, 0.4f * c, (pzk_rgba){hot[0], hot[1], hot[2], (Uint8)(0.8f * a)}, 1);
                pzk_dot(x, y, 0.2f * c, 0.1f * c, (pzk_rgba){255, 255, 255, (Uint8)a}, 1);
            }
        }
    }
}

/* ---- each frame ------------------------------------------------------------------------------------------------- */
static void put_t(SDL_Texture *t, const uint8_t rgb[3], int a, SDL_BlendMode mode, float x, float y, int w, int h)
{
    if (!t || a <= 0) return;
    SDL_SetTextureBlendMode(t, mode);
    SDL_SetTextureColorMod(t, rgb[0], rgb[1], rgb[2]);
    SDL_SetTextureAlphaMod(t, (Uint8)(a > 255 ? 255 : a));
    ui_put(t, x, y, (float)w, (float)h);
}

static void neon_board(const pcb_scene *s)
{
    const pcb_game *g = s->g;
    const pcb_board *b = &g->b;
    float c = s->cell;
    if (c < 2 || b->w <= 0) return;
    uint32_t gk = pcbl_hash(2166136261u, &s->x0, sizeof s->x0);
    gk = pcbl_hash(gk, &s->y0, sizeof s->y0);
    gk = pcbl_hash(gk, &c, sizeof c);
    gk = pcbl_hash(gk, b, sizeof *b);
    gk = pcbl_hash(gk, &pcb_turned, sizeof pcb_turned);
    if (gk != geo_key || !base.t) {
        geo_key = gk;
        make_base(s);
        for (int l = 0; l < PCB_LAYERS; l++) cu[l].key = 0;
    }
    for (int l = 0; l < b->layers; l++) {
        uint32_t k = pcbl_hash(gk, g->c.cu[l], sizeof g->c.cu[l]);
        k = pcbl_hash(k, g->c.link[l], sizeof g->c.link[l]);
        k = pcbl_hash(k, g->c.via, sizeof g->c.via) | 1;
        if (k != cu[l].key) { cu[l].key = k; make_copper(s, l); }
    }
    if (base.t) ui_put(base.t, base.x, base.y, (float)base.w, (float)base.h);
    pcbl_keep_hatch(s, neon_rgb, 0);            /* (one layer's keepouts; the ones of every layer: in the picture) */
    float flash = 0, t = s->ms / 1000.0f;
    if (s->solved_ms) flash = puz_pulse((float)s->solved_ms, 0, FLASH_MS);
    int order[PCB_LAYERS], n = 0;
    for (int l = b->layers - 1; l >= 0; l--)
        if (l != s->layer) order[n++] = l;
    if (s->layer >= 0 && s->layer < b->layers) order[n++] = s->layer;
    for (int q = 0; q < n; q++) {               /* the copper: the bloom added, the core, the white-hot middle */
        int l = order[q], on = l == s->layer || s->solved_ms;
        const uint8_t *col = LAYER[layer_ix(l, b->layers)];
        uint8_t dim[3], hot[3];
        mix((const uint8_t[3]){0, 0, 0}, col, on ? 1 : 0.55f, dim);
        mix(col, WHITE, 0.7f, hot);
        float breathe = 0.92f + 0.08f * sinf(t * 2.1f + l);
        put_t(cu[l].glow, col, (int)((on ? 170 * breathe : 46) + 200 * flash), SDL_BLENDMODE_ADD, cu[l].x, cu[l].y,
              cu[l].w, cu[l].h);
        put_t(cu[l].core, dim, on ? 255 : 120, SDL_BLENDMODE_BLEND, cu[l].x, cu[l].y, cu[l].w, cu[l].h);
        if (on) put_t(cu[l].hot, hot, (int)(170 + 85 * flash), SDL_BLENDMODE_ADD, cu[l].x, cu[l].y, cu[l].w, cu[l].h);
    }
    if (s->focus >= 0 && !s->solved_ms) {       /* the net in hand: its pads breathing */
        float pulse = 0.5f + 0.5f * sinf(s->ms / 220.0f);
        const uint8_t *col = LAYER[layer_ix(s->layer, b->layers)];
        for (int p = 0; p < b->npads; p++)
            if (b->pad[p].net == s->focus)
                pzk_dot(s->x0 + (b->pad[p].x + 0.5f) * c, s->y0 + (b->pad[p].y + 0.5f) * c, 0.9f * c, 0.5f * c,
                        (pzk_rgba){col[0], col[1], col[2], (Uint8)(90 + 110 * pulse)}, 1);
    }
    static float wire[5 * 160];
    int nw = pcbl_ratsnest(g, wire, 160);       /* the airwires: faint dashes, flickering */
    for (int i = 0; i < nw; i++) {
        const float *w = wire + 5 * i;
        int f = (int)w[0] == s->focus;
        float ax = s->x0 + (w[1] + 0.5f) * c, ay = s->y0 + (w[2] + 0.5f) * c;
        float bx = s->x0 + (w[3] + 0.5f) * c, by = s->y0 + (w[4] + 0.5f) * c;
        float dx = bx - ax, dy = by - ay, L = hypotf(dx, dy), skip = 0.42f * c, step = fmaxf(6, 0.3f * c);
        if (L < 0.5f) pcbl_open_ring(ax, ay, c, fmaxf(1.4f, 0.09f * c), (pzk_rgba){200, 214, 255, 230}, 1);
        if (L < 2 * skip) continue;
        int k = (int)((L - 2 * skip) / step);
        float off = (L - 2 * skip - k * step) / 2 + skip, dash = 0.42f * step;
        float flick = art_hash((int)(s->ms / 70) + i * 13, i);   /* now and then a flicker */
        float base_a = (f ? 0.85f : 0.55f) * (flick < 0.06f ? 0.35f : 1);
        for (int j = 0; j <= k; j++) {
            float u0 = (off + j * step - dash / 2) / L, u1 = (off + j * step + dash / 2) / L;
            float wave = 0.75f + 0.25f * sinf(s->ms / 160.0f - j * 0.9f);
            Uint8 a = (Uint8)(255 * base_a * wave);
            pzk_line(ax + dx * u0, ay + dy * u0, ax + dx * u1, ay + dy * u1, fmaxf(1.4f, 0.06f * c), 0,
                     (pzk_rgba){200, 214, 255, a}, 1);
        }
    }
    if (s->draft && s->ndraft > 0 && s->focus >= 0 && s->layer >= 0) {   /* the stroke: white-hot */
        const uint8_t *col = LAYER[layer_ix(s->layer, b->layers)];
        float wd = (b->width[s->focus] == PCB_THICK ? TRACE_THICK : TRACE_THIN) * c;
        for (int pass = 0; pass < 2; pass++)
            for (int i = 0; i < s->ndraft; i++) {
                int cell = s->draft[i], bad = !s->draft_ok && i == s->ndraft - 1;
                float x = s->x0 + (cell % b->w + 0.5f) * c, y = s->y0 + (cell / b->w + 0.5f) * c;
                const uint8_t *k = bad ? DENY : pass ? WHITE : col;
                pzk_rgba pc = {k[0], k[1], k[2], (Uint8)(pass ? 235 : 150)};
                float w = pass ? 0.7f * wd : wd + 0.5f * c, soft = pass ? 0 : 0.35f * c;
                if (i) {
                    int pcell = s->draft[i - 1];
                    pzk_line(s->x0 + (pcell % b->w + 0.5f) * c, s->y0 + (pcell / b->w + 0.5f) * c, x, y, w, soft, pc, 1);
                }
                pzk_dot(x, y, w, soft, pc, 1);
            }
        int last = s->draft[s->ndraft - 1];     /* the spark at its tip */
        float x = s->x0 + (last % b->w + 0.5f) * c, y = s->y0 + (last / b->w + 0.5f) * c;
        float sp = 0.75f + 0.25f * sinf(s->ms / 45.0f);
        pzk_dot(x, y, 1.0f * c * sp, 0.5f * c, (pzk_rgba){255, 255, 255, 140}, 1);
    }
    if (s->bad >= 0 && s->bad < b->w * b->h)
        pzk_dot(s->x0 + (s->bad % b->w + 0.5f) * c, s->y0 + (s->bad / b->w + 0.5f) * c, 1.1f * c, 0.6f * c,
                (pzk_rgba){DENY[0], DENY[1], DENY[2], 220}, 1);
    if (s->solved_ms) {                         /* current running along every net */
        measure(g);
        float pt = (s->solved_ms - FLASH_MS / 2) / 1000.0f;
        if (pt > 0)
            for (int q = 0; q < n; q++)
                draw_pulses(s, order[q], pt, (int)(255 * clampf(pt * 2, 0, 1) * (order[q] == s->layer ? 1 : 0.7f)));
    }
    ui_animate();                               /* the flicker, the breathing, the pulses: always alive */
}

const pcb_look pcb_look_neon = {"neon", neon_backdrop, neon_board, neon_rgb, NULL};
