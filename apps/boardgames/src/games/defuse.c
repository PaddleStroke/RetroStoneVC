/*
 * Defuse the Bomb in RetroStone Board, for one player (the rules: defuse_rules.c, defuse.h; the design:
 * docs/defuse_rework.md). One circuit board, its traces routed over it on a layer or two: the switches and the
 * battery feed gates, flip-flops, capacitors and a board timer, jumper cables reach between far points, and the traces
 * run into the countdown module's pins (POWER: its LED beside the display; A and B: their LEDs together) and off the
 * board to the detonator in the sticks of explosive under it (DETONATE).
 * This file is the game: the layout, the input (a tap on a switch flips it, on a cable cuts it), the clock (it runs
 * while the game is on the screen: a gap, or the clock leaping far, is not counted: Mental Math's way), the change
 * running along the traces from its driver (CELL_MS a cell; a capacitor's pulse runs twice: fired, then over), the end
 * (disarmed: A and B light, then the whole bomb dies: the display, the LEDs, the traces dark; blown: the flash, the
 * board shaking, a fireball, smoke, scorched), the bar, the pictures for the shell; and the kit the looks draw with
 * (dfk_*: the house's part pictures painted here at any size, shapes, digits). The board itself is drawn by a look
 * (defuse_look.h; five looks to choose from, the picker's).
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "games/defuse.h"
#include "games/defuse_look.h"
#include "games/puzzles.h"
#include "games/pzkit.h"
#include "pages.h"
#include "shell.h"
#include "text.h"

#define CELL_MS 34.0f                           /* the change along one cell of trace */
#define FLIP_MS 150
#define HOLD_MS 160                             /* a capacitor's pulse shown, before it ends */
#define CUT_MS 720
#define MEND_MS 360
#define HINT_MS 2400
#define WIN_MS 2100                             /* disarmed: the bomb dies (DARK_MS in), then the end card */
#define DARK_MS 650
#define FADE_MS 450
#define BOOM_MS 1900
#define LEAP_MS 300000                          /* the clock leaping that far (a kept game played again) */

static df_game G;

/* ---- the colours ------------------------------------------------------------------------------------------------ */
static const uint8_t GOLD[3] = {255, 206, 84}, BRASS[3] = {128, 102, 56}, INK[3] = {28, 20, 14},
                     TRACE[3] = {150, 124, 60}, LIT[3] = {255, 214, 86},
                     PCB[3] = {22, 104, 52}, RED[3] = {196, 34, 30}, CHIP[3] = {38, 38, 42};

static art_style style(const uint8_t fill[3], float light, float line)
{
    art_style s;
    for (int i = 0; i < 3; i++) {
        s.fill[i] = fill[i];
        s.outer[i] = s.inner[i] = s.mark[i] = INK[i];
    }
    s.light = light;
    s.line = line;
    return s;
}

/* ---- a quick painter for the parts' figures (Logic Gates' own: one sample a pixel, its coverage from its distance
 * to the edge) ------------------------------------------------------------------------------------------------------ */
#define FIG_SHAPES 32
#define FIG_PTS 720
typedef struct { int ell, role, p0, n; float cx, cy, rx, ry, x0, y0, x1, y1; } fig_shape;
typedef struct { int ns, np; fig_shape s[FIG_SHAPES]; float x[FIG_PTS], y[FIG_PTS]; } fig;

static fig *fig_new(void) { return calloc(1, sizeof(fig)); }
static void fig_free(fig *f) { free(f); }

static fig_shape *fig_add(fig *f, int role)
{
    if (!f || f->ns >= FIG_SHAPES) return NULL;
    fig_shape *s = &f->s[f->ns++];
    memset(s, 0, sizeof *s);
    s->role = role;
    s->p0 = f->np;
    s->x0 = s->y0 = 1e9f;
    s->x1 = s->y1 = -1e9f;
    return s;
}

static void fig_poly(fig *f, int role, const float *p, int n)
{
    fig_shape *s = fig_add(f, role);
    if (!s) return;
    for (int i = 0; i < n && f->np < FIG_PTS; i++) {
        f->x[f->np] = p[2 * i];
        f->y[f->np++] = p[2 * i + 1];
        s->x0 = fminf(s->x0, p[2 * i]);
        s->x1 = fmaxf(s->x1, p[2 * i]);
        s->y0 = fminf(s->y0, p[2 * i + 1]);
        s->y1 = fmaxf(s->y1, p[2 * i + 1]);
        s->n++;
    }
    if (s->n < 3) f->ns--;
}

static void fig_rect(fig *f, int role, float x0, float y0, float x1, float y1)
{
    const float p[8] = {x0, y0, x1, y0, x1, y1, x0, y1};
    fig_poly(f, role, p, 4);
}

static void fig_ellipse(fig *f, int role, float cx, float cy, float rx, float ry)
{
    fig_shape *s = fig_add(f, role);
    if (!s) return;
    s->ell = 1;
    s->cx = cx;
    s->cy = cy;
    s->rx = fmaxf(rx, 0.01f);
    s->ry = fmaxf(ry, 0.01f);
    s->x0 = cx - rx;
    s->x1 = cx + rx;
    s->y0 = cy - ry;
    s->y1 = cy + ry;
}

static void fig_render(const fig *f, const art_style *st, int w, int h, uint8_t *out)
{
    float *acc = calloc((size_t)w * h, 4 * sizeof(float));
    if (!acc || !f) { free(acc); return; }
    float wl = st->line, reach = wl + 1;
    int near[FIG_PTS];
    float cross[FIG_PTS];
    for (int k = 0; k < f->ns; k++) {
        const fig_shape *s = &f->s[k];
        int mark = s->role == ART_MARK;
        int xa = (int)fmaxf(0, floorf(s->x0 - reach)), xb = (int)fminf(w - 1, ceilf(s->x1 + reach));
        int ya = (int)fmaxf(0, floorf(s->y0 - reach)), yb = (int)fminf(h - 1, ceilf(s->y1 + reach));
        float cx = (s->x0 + s->x1) * 0.5f, hw = (s->x1 - s->x0) * 0.5f + 1e-3f, hh = fmaxf(1, s->y1 - s->y0);
        for (int py = ya; py <= yb; py++) {
            float y = py + 0.5f;
            int nn = 0, nc = 0;
            if (!s->ell)
                for (int i = 0, j = s->n - 1; i < s->n; j = i++) {
                    float ax = f->x[s->p0 + j], ay = f->y[s->p0 + j], bx = f->x[s->p0 + i], by = f->y[s->p0 + i];
                    if (fminf(ay, by) - reach <= y && fmaxf(ay, by) + reach >= y) near[nn++] = j;
                    if ((by > y) != (ay > y)) cross[nc++] = (ax - bx) * (y - by) / (ay - by) + bx;
                }
            for (int a = 1; a < nc; a++)
                for (int b = a; b > 0 && cross[b - 1] > cross[b]; b--) {
                    float t = cross[b];
                    cross[b] = cross[b - 1];
                    cross[b - 1] = t;
                }
            int ci = 0;
            for (int px = xa; px <= xb; px++) {
                float x = px + 0.5f, d;
                if (s->ell) {
                    float u = (x - s->cx) / s->rx, v = (y - s->cy) / s->ry, l = sqrtf(u * u + v * v);
                    if (l < 1e-4f) d = -fminf(s->rx, s->ry);
                    else d = (l - 1) / (sqrtf(u * u / (s->rx * s->rx) + v * v / (s->ry * s->ry)) / l);
                } else {
                    while (ci < nc && cross[ci] < x) ci++;
                    int in = ci & 1;
                    float d2 = 1e9f;
                    for (int q = 0; q < nn; q++) {
                        int j = near[q], i = j + 1 == s->n ? 0 : j + 1;
                        float ax = f->x[s->p0 + j], ay = f->y[s->p0 + j], bx = f->x[s->p0 + i], by = f->y[s->p0 + i];
                        if (x < fminf(ax, bx) - reach || x > fmaxf(ax, bx) + reach) continue;
                        float ex = ax - bx, ey = ay - by, wx = x - bx, wy = y - by;
                        float t = clampf((wx * ex + wy * ey) / (ex * ex + ey * ey + 1e-12f), 0, 1);
                        float dx = wx - ex * t, dy = wy - ey * t;
                        d2 = fminf(d2, dx * dx + dy * dy);
                    }
                    d = d2 > 1e8f ? (in ? -1e4f : 1e4f) : in ? -sqrtf(d2) : sqrtf(d2);
                }
                float cf = clampf(0.5f - d, 0, 1), ct = mark ? cf : clampf(0.5f - (d - wl), 0, 1);
                if (ct <= 0) continue;
                float c[3];
                if (mark) {
                    for (int i = 0; i < 3; i++) c[i] = st->mark[i] * cf;
                } else {
                    float t = (x - cx) / hw + 0.35f;
                    float l = 1.0f + st->light * (0.55f - t * t) - st->light * 0.45f * (y - s->y0) / hh;
                    for (int i = 0; i < 3; i++) c[i] = clampf(st->fill[i] * l, 0, 255) * cf + st->outer[i] * (ct - cf);
                }
                float *o = acc + 4 * ((size_t)py * w + px);
                for (int i = 0; i < 3; i++) o[i] = c[i] + o[i] * (1 - ct);
                o[3] = ct + o[3] * (1 - ct);
            }
        }
    }
    for (int i = 0; i < w * h; i++) {
        float *a = acc + 4 * (size_t)i;
        uint8_t *o = out + 4 * (size_t)i;
        if (a[3] <= 1e-4f) { memset(o, 0, 4); continue; }
        for (int k = 0; k < 3; k++) o[k] = (uint8_t)clampf(a[k] / a[3] + 0.5f, 0, 255);
        o[3] = (uint8_t)clampf(255 * a[3] + 0.5f, 0, 255);
    }
    free(acc);
}

/* a figure painted over what o holds */
static void fig_over(fig *f, const art_style *st, int w, int h, uint8_t *o)
{
    uint8_t *b = calloc((size_t)w * h, 4);
    if (b) {
        fig_render(f, st, w, h, b);
        art_blend(o, w, h, b, w, h, 0, 0);
        free(b);
    }
    fig_free(f);
}

static int curve(float *p, int k, float ax, float ay, float bx, float by, float cx, float cy, int n)
{
    for (int i = 0; i <= n; i++) {
        float t = (float)i / n, u = 1 - t;
        p[k++] = u * u * ax + 2 * u * t * bx + t * t * cx;
        p[k++] = u * u * ay + 2 * u * t * by + t * t * cy;
    }
    return k;
}

/* a rounded plate (w x h) of a colour, a faint grain, bevelled */
static void paint_plate(uint8_t *o, int w, int h, const uint8_t rgb[3], float k, float grain)
{
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            float g = sinf((x * 0.55f + y * 0.1f) * 0.32f + 1.9f * sinf(y * 0.07f + x * 0.01f)) * 0.5f + 0.5f;
            uint8_t *p = o + 4 * (y * w + x);
            for (int i = 0; i < 3; i++) p[i] = (uint8_t)clampf(rgb[i] * k * (1 + grain * (g - 0.5f)), 0, 255);
            p[3] = 255;
        }
    float m = fminf(w, h);
    puz_bevel(o, w, h, 0.16f * m, fmaxf(1.5f, 0.07f * m), 0.4f);
}

/* ---- the gates: Logic Gates' brass shapes and their names (in English, as on any circuit drawing) --------------- */
static const char *const GNAME[] = {"NOT", "AND", "OR", "XOR", "NAND", "NOR"};

/* a word in capitals in an em-high font, engraved (a dark cut, a light edge under it), centred on (cx, cy) */
static void engrave(uint8_t *o, int w, int h, const char *s, float cx, float cy, float em, float maxw,
                    const uint8_t cut[3], const uint8_t edge[3])
{
    int n = (int)strlen(s), c = 0, x0[8], x1[8];
    uint8_t *g[8] = {0};
    static const uint8_t white[3] = {255, 255, 255};
    float total = 0;
    if (n > 8) return;
    for (int pass = 0; pass < 2; pass++) {
        c = (int)ceilf(1.6f * em) + 2;
        total = 0;
        for (int i = 0; i < n; i++) {
            free(g[i]);
            g[i] = calloc((size_t)c * c, 4);
            if (!g[i] || !text_glyph(s[i], em, 1, white, g[i], c, c)) goto done;
            x0[i] = c;
            x1[i] = -1;
            for (int y = 0; y < c; y++)
                for (int x = 0; x < c; x++)
                    if (g[i][4 * (y * c + x) + 3] > 12) {
                        if (x < x0[i]) x0[i] = x;
                        if (x > x1[i]) x1[i] = x;
                    }
            if (x1[i] < x0[i]) x0[i] = x1[i] = c / 2;
            total += x1[i] - x0[i] + 1;
        }
        total += (n - 1) * 0.14f * em;
        if (total <= maxw || pass) break;
        em *= maxw / total;
    }
    for (int layer = edge ? 0 : 1; layer < 2; layer++) {
        float x = cx - total / 2;
        int dy = layer ? 0 : (int)fmaxf(1, 0.06f * em);
        for (int i = 0; i < n; i++) {
            int ox2 = (int)lroundf(x) - x0[i], oy2 = (int)lroundf(cy - c / 2.0f) + dy;
            for (int y = 0; y < c; y++)
                for (int xx = 0; xx < c; xx++) {
                    int px = ox2 + xx, py = oy2 + y;
                    if (px < 0 || py < 0 || px >= w || py >= h) continue;
                    uint8_t *p = o + 4 * (py * w + px);
                    float a = g[i][4 * (y * c + xx) + 3] / 255.0f * (layer ? 0.95f : 0.5f);
                    if (a <= 0 || p[3] < 128) continue;
                    const uint8_t *col = layer ? cut : edge;
                    for (int k = 0; k < 3; k++) p[k] = (uint8_t)(p[k] * (1 - a) + col[k] * a);
                }
            x += x1[i] - x0[i] + 1 + 0.14f * em;
        }
    }
done:
    for (int i = 0; i < n; i++) free(g[i]);
}

/* a gate's brass shape, pointing up, in a w x h picture; its output's lead up to the top edge (lw wide); its name.
 * Lit: gold. */
static const uint8_t *gate_fill, *gate_ink;      /* (dfk_gate_pic's colours: else brass, gold when lit) */
static void paint_gate(int kind, int lit, int w, int h, float lw, int named, uint8_t *o)
{
    memset(o, 0, (size_t)w * h * 4);
    art_style st = style(gate_fill ? gate_fill : lit ? GOLD : BRASS, gate_fill ? 0.12f : 0.4f, fmaxf(1.0f, 0.04f * fminf(w, h)));
    if (gate_ink)
        for (int i = 0; i < 3; i++) st.outer[i] = st.inner[i] = st.mark[i] = gate_ink[i];
    fig *f = fig_new();
    float xl = 0.1f * w, xr = 0.9f * w, xc = 0.5f * w, yb = 0.94f * h, yt = 0.07f * h;
    int bubble = kind == DF_NOT || kind == DF_NAND || kind == DF_NOR;
    float rb = 0.085f * fminf(w, 1.6f * h);
    if (bubble) yt += 2 * rb;
    fig_rect(f, ART_PART, xc - lw / 2, 0, xc + lw / 2, yt + 0.1f * h);
    float p[2 * 200];
    int n = 0;
    if (kind == DF_AND || kind == DF_NAND) {
        float rx = (xr - xl) / 2, ry = fminf(rx * 0.9f, (yb - yt) * 0.62f), ym = yt + ry;
        p[n++] = xl; p[n++] = yb;
        p[n++] = xr; p[n++] = yb;
        for (int i = 0; i <= 24; i++) {
            float a = 3.14159265f * i / 24;
            p[n++] = xc + rx * cosf(a);
            p[n++] = ym - ry * sinf(a);
        }
        fig_poly(f, ART_PART, p, n / 2);
    } else if (kind == DF_NOT) {
        float q[] = {xl + 0.03f * w, yb, xr - 0.03f * w, yb, xc, yt};
        fig_poly(f, ART_PART, q, 3);
    } else {
        float back = 0.17f * (yb - yt), gap = kind == DF_XOR ? 0.13f * (yb - yt) : 0;
        float b = yb - gap;
        n = curve(p, n, xl, b, xc, b - 2 * back, xr, b, 16);
        n = curve(p, n, xr, b, xr, yt + 0.42f * (b - yt), xc, yt, 16);
        n = curve(p, n, xc, yt, xl, yt + 0.42f * (b - yt), xl, b, 16);
        fig_poly(f, ART_PART, p, n / 2);
        if (kind == DF_XOR) {
            float t = fmaxf(1.5f, 0.06f * (yb - yt));
            int m = curve(p, 0, xl, yb, xc, yb - 2 * back, xr, yb, 16);
            float q[2 * 40];
            int k = curve(q, 0, xr, yb - t, xc, yb - t - 2 * back, xl, yb - t, 16);
            memcpy(p + m, q, sizeof(float) * (size_t)k);
            fig_poly(f, ART_PART, p, (m + k) / 2);
        }
    }
    if (bubble) fig_ellipse(f, ART_PART, xc, yt - rb, rb, rb);
    fig_render(f, &st, w, h, o);
    fig_free(f);
    if (!named || h < 26 || kind < DF_NOT || kind > DF_NOR) return;
    /* the name across the body where the shape is wide (Logic Gates' places) */
    float body = yb - yt, ff, wf;
    switch (kind) {
    case DF_NOT: ff = 0.8f; wf = 0.58f; break;
    case DF_AND: case DF_NAND: ff = 0.62f; wf = 0.86f; break;
    case DF_XOR: ff = 0.44f; wf = 0.76f; break;
    default: ff = 0.52f; wf = 0.78f;
    }
    const uint8_t edge[3] = {255, 238, 176}, cut[3] = {lit ? 92 : 46, lit ? 52 : 30, lit ? 8 : 12};
    float em = fminf(0.42f * body, 0.3f * w);
    engrave(o, w, h, GNAME[kind], 0.5f * w, yt + ff * body, em, wf * (xr - xl), gate_ink ? gate_ink : cut, gate_ink ? NULL : edge);
}

/* ---- the other parts ---------------------------------------------------------------------------------------------- */
/* a chip: black epoxy, a faint grain, bevelled; a small notch at its top */
static void paint_chip(int w, int h, uint8_t *o)
{
    paint_plate(o, w, h, CHIP, 1.0f, 0.05f);
    float r = 0.09f * fminf(w, h);
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            float dx = x + 0.5f - 0.5f * w, dy = y + 0.5f - 0.1f * h;
            if (dx * dx + dy * dy < r * r) {
                uint8_t *p = o + 4 * (y * w + x);
                for (int i = 0; i < 3; i++) p[i] = (uint8_t)(p[i] * 0.5f);
            }
        }
}

/* a flip-flop (w x h): a chip, two arrows turning over on its left (it flips), its state lamp on the right (green: 1) */
static void paint_flip(int on, int w, int h, uint8_t *o)
{
    paint_chip(w, h, o);
    float r = 0.17f * fminf(w, 1.7f * h), cy = 0.56f * h, lx = 0.68f * w, ax = 0.32f * w;
    const uint8_t green[3] = {110, 255, 120}, dark[3] = {24, 60, 30}, white[3] = {236, 236, 228};
    art_style st = style(on ? green : dark, on ? 0.25f : 0.5f, fmaxf(1, 0.03f * h));
    fig *f = fig_new();
    fig_ellipse(f, ART_PART, lx, cy, r, r);
    fig_over(f, &st, w, h, o);
    art_style sw = style(white, 0, 0);
    for (int i = 0; i < 3; i++) sw.mark[i] = white[i];
    f = fig_new();                              /* an arrow up, an arrow down, side by side */
    float a = 0.9f * r, t = 0.22f * r;
    for (int k = 0; k < 2; k++) {
        float x = ax + (k ? 0.55f : -0.55f) * a, dir = k ? 1.0f : -1.0f, tip = cy + dir * a, base = cy - dir * 0.2f * a;
        const float head[] = {x, tip, x - 0.55f * a, tip - dir * 0.6f * a, x + 0.55f * a, tip - dir * 0.6f * a};
        fig_poly(f, ART_MARK, head, 3);
        fig_rect(f, ART_MARK, x - t, fminf(base, tip - dir * 0.6f * a), x + t, fmaxf(base, tip - dir * 0.6f * a));
    }
    fig_over(f, &sw, w, h, o);
}

/* a capacitor (w x h): a chip, an upright blue can on its left (its minus stripe), the charge gauge's frame on its
 * right (its steps drawn live) */
static void paint_cap(int w, int h, uint8_t *o)
{
    paint_chip(w, h, o);
    const uint8_t blue[3] = {40, 92, 186}, stripe[3] = {214, 226, 240}, top[3] = {178, 186, 198};
    float cx = 0.32f * w, rw = 0.17f * w, y0 = 0.18f * h, y1 = 0.92f * h;
    art_style sb = style(blue, 0.6f, fmaxf(1, 0.03f * h));
    fig *f = fig_new();
    fig_rect(f, ART_PART, cx - rw, y0 + 0.08f * h, cx + rw, y1);
    fig_ellipse(f, ART_PART, cx, y0 + 0.08f * h, rw, 0.08f * h);
    fig_over(f, &sb, w, h, o);
    art_style ss = style(stripe, 0.2f, 0);
    f = fig_new();
    fig_rect(f, ART_PART, cx + 0.45f * rw, y0 + 0.14f * h, cx + 0.8f * rw, y1 - 0.04f * h);
    fig_over(f, &ss, w, h, o);
    art_style st = style(top, 0.5f, 1);
    f = fig_new();
    fig_ellipse(f, ART_PART, cx, y0 + 0.08f * h, 0.8f * rw, 0.06f * h);
    fig_over(f, &st, w, h, o);
    for (int y = (int)(0.16f * h); y < (int)(0.9f * h); y++)   /* the gauge's well */
        for (int x = (int)(0.6f * w); x < (int)(0.84f * w); x++) {
            uint8_t *p = o + 4 * ((size_t)y * w + x);
            p[0] = 10; p[1] = 12; p[2] = 14;
        }
}
/* the board timer's plate (w x h): dark steel, a black window for its two digits (drawn live), a lamp under it */
static void paint_timer_plate(int w, int h, uint8_t *o)
{
    const uint8_t steel[3] = {64, 66, 74};
    paint_plate(o, w, h, steel, 1.0f, 0.03f);
    for (int y = (int)(0.12f * h); y < (int)(0.58f * h); y++)
        for (int x = (int)(0.08f * w); x < (int)(0.92f * w); x++) {
            uint8_t *p = o + 4 * ((size_t)y * w + x);
            p[0] = 22; p[1] = 10; p[2] = 10;
        }
}

/* a toggle switch's plate (w x h): dark steel, a hex nut in its middle, a little lamp at its top (lit: on) */
static void paint_plate_sw(int on, int w, int h, uint8_t *o)
{
    const uint8_t steel[3] = {70, 74, 82};
    paint_plate(o, w, h, steel, 1.0f, 0.03f);
    float cx = 0.5f * w, cy = 0.56f * h, r = 0.3f * w;
    const uint8_t nut[3] = {176, 182, 192}, on_c[3] = {120, 255, 120}, off_c[3] = {40, 60, 40};
    art_style sn = style(nut, 0.6f, fmaxf(1, 0.03f * w));
    fig *f = fig_new();
    float p[12];
    for (int i = 0; i < 6; i++) {
        p[2 * i] = cx + r * cosf(i * 3.14159265f / 3);
        p[2 * i + 1] = cy + r * sinf(i * 3.14159265f / 3);
    }
    fig_poly(f, ART_PART, p, 6);
    fig_over(f, &sn, w, h, o);
    art_style sl = style(on ? on_c : off_c, 0.3f, fmaxf(1, 0.02f * w));
    f = fig_new();
    fig_ellipse(f, ART_PART, cx, 0.12f * h, 0.11f * w, 0.11f * w);
    fig_over(f, &sl, w, h, o);
}

/* a toggle's lever (w x h, its pivot at the middle of the picture, pointing up): a chrome bat, a ball at its end */
static void paint_lever(int w, int h, uint8_t *o)
{
    memset(o, 0, (size_t)w * h * 4);
    const uint8_t chrome[3] = {214, 220, 230};
    art_style st = style(chrome, 0.7f, fmaxf(1, 0.04f * w));
    fig *f = fig_new();
    float cx = 0.5f * w, r = 0.3f * w, top = 0.03f * h + r;
    const float bat[] = {cx - 0.16f * w, 0.5f * h, cx + 0.16f * w, 0.5f * h, cx + 0.24f * w, top, cx - 0.24f * w, top};
    fig_poly(f, ART_PART, bat, 4);
    fig_ellipse(f, ART_PART, cx, top, r, r);
    fig_render(f, &st, w, h, o);
    fig_free(f);
}

/* the battery (w x h): an upright cell, its plus end at the top (its output), a gold band, a plus sign */
static void paint_battery(int w, int h, uint8_t *o)
{
    memset(o, 0, (size_t)w * h * 4);
    const uint8_t body[3] = {34, 40, 52}, band[3] = {232, 176, 54}, cap[3] = {196, 200, 210}, white[3] = {245, 245, 240};
    float cx = 0.5f * w, bw = 0.4f * w, top = 0.12f * h, bot = 0.96f * h;
    art_style sb = style(body, 0.55f, fmaxf(1, 0.03f * w));
    fig *f = fig_new();
    fig_rect(f, ART_PART, cx - bw, top + 0.04f * h, cx + bw, bot);
    fig_render(f, &sb, w, h, o);
    fig_free(f);
    art_style sg = style(band, 0.5f, 0);
    f = fig_new();
    fig_rect(f, ART_PART, cx - bw + 1, top + 0.04f * h, cx + bw - 1, top + 0.3f * h);
    fig_over(f, &sg, w, h, o);
    art_style sc = style(cap, 0.6f, fmaxf(1, 0.03f * w));
    f = fig_new();
    fig_rect(f, ART_PART, cx - 0.42f * bw, 0, cx + 0.42f * bw, top + 0.05f * h);
    fig_over(f, &sc, w, h, o);
    art_style sw = style(white, 0, 0);
    f = fig_new();
    float py = 0.6f * h, s = 0.42f * bw, t = 0.1f * bw;
    fig_rect(f, ART_MARK, cx - s, py - t, cx + s, py + t);
    fig_rect(f, ART_MARK, cx - t, py - s, cx + t, py + s);
    sw.mark[0] = white[0];
    sw.mark[1] = white[1];
    sw.mark[2] = white[2];
    fig_over(f, &sw, w, h, o);
}

/* the power symbol (a ring open at the top, a bar through the gap) in rgb, centred, r its radius */
static void power_sign(uint8_t *o, int w, int h, float cx, float cy, float r, const uint8_t rgb[3])
{
    float t = 0.24f * r;
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            float dx = x + 0.5f - cx, dy = y + 0.5f - cy, d = sqrtf(dx * dx + dy * dy), a = 0;
            float ang = atan2f(dx, -dy);                    /* 0 at the top */
            if (fabsf(d - r) < t && fabsf(ang) > 0.6f) a = clampf(t - fabsf(d - r), 0, 1);
            if (fabsf(dx) < t * 0.8f && dy < 0.15f * r && dy > -1.25f * r) a = fmaxf(a, clampf(t * 0.8f - fabsf(dx), 0, 1));
            if (a <= 0) continue;
            uint8_t *p = o + 4 * (y * w + x);
            for (int i = 0; i < 3; i++) p[i] = (uint8_t)(p[i] * (1 - a) + rgb[i] * a);
            p[3] = (uint8_t)fmaxf(p[3], 255 * a);
        }
}

/* a module lamp (w x h): a dark base with two legs, the dome over it, its sign on the dome: POWER amber (the power
 * sign), DISARM green (a tick), DETONATE red (a spark) */
static void paint_led(int role, int lit, int w, int h, uint8_t *o)
{
    memset(o, 0, (size_t)w * h * 4);
    static const uint8_t base[3] = {40, 42, 48}, leg[3] = {190, 196, 206};
    static const uint8_t ON[3][3] = {{255, 186, 50}, {120, 255, 140}, {255, 84, 60}},
                         OFF[3][3] = {{92, 62, 26}, {24, 74, 40}, {96, 22, 18}},
                         INK_ON[3][3] = {{120, 60, 0}, {14, 70, 30}, {120, 10, 0}},
                         INK_OFF[3][3] = {{214, 170, 120}, {200, 236, 210}, {220, 120, 100}};
    int c = role;
    const uint8_t *dome = lit ? ON[c] : OFF[c], *ink = lit ? INK_ON[c] : INK_OFF[c];
    float xc = w / 2.0f, sb = 0.22f * h, r = fminf(0.46f * w, 0.36f * h);
    art_style sl = style(leg, 0.5f, 1);
    fig *f = fig_new();
    fig_rect(f, ART_PART, xc - 0.3f * r - 1, h - sb, xc - 0.3f * r + 1, (float)h);
    fig_rect(f, ART_PART, xc + 0.3f * r - 1, h - sb, xc + 0.3f * r + 1, (float)h);
    fig_render(f, &sl, w, h, o);
    fig_free(f);
    art_style sk = style(base, 0.5f, fmaxf(1, 0.025f * w));
    f = fig_new();
    fig_rect(f, ART_PART, xc - 1.08f * r, h - sb - 0.16f * r, xc + 1.08f * r, h - sb + 0.12f * r);
    fig_over(f, &sk, w, h, o);
    art_style sg = style(dome, lit ? 0.25f : 0.6f, fmaxf(1, 0.025f * w));
    f = fig_new();
    float p[2 * 40];
    int n = 0;
    float y0 = h - sb - 0.16f * r;
    p[n++] = xc - r; p[n++] = y0;
    for (int i = 0; i <= 24; i++) {
        float a = 3.14159265f * i / 24;
        p[n++] = xc - r * cosf(a);
        p[n++] = y0 - 0.9f * r - r * sinf(a);
    }
    p[n++] = xc + r; p[n++] = y0;
    fig_poly(f, ART_PART, p, n / 2);
    fig_over(f, &sg, w, h, o);
    float cy = y0 - 0.95f * r;
    art_style sm = style(ink, 0, 0);
    for (int i = 0; i < 3; i++) sm.mark[i] = ink[i];
    if (c == 0) {
        power_sign(o, w, h, xc, cy + 0.05f * r, 0.42f * r, ink);
    } else if (c == 1) {                        /* a tick */
        f = fig_new();
        float t = 0.13f * r;
        const float a1[] = {xc - 0.5f * r, cy, xc - 0.5f * r + 2 * t, cy - t, xc - 0.12f * r + t, cy + 0.32f * r - t,
                            xc - 0.12f * r, cy + 0.32f * r + t};
        const float a2[] = {xc - 0.12f * r, cy + 0.32f * r + t, xc - 0.12f * r - t, cy + 0.32f * r - 2 * t,
                            xc + 0.5f * r - t, cy - 0.45f * r, xc + 0.5f * r + t, cy - 0.3f * r};
        fig_poly(f, ART_MARK, a1, 4);
        fig_poly(f, ART_MARK, a2, 4);
        fig_over(f, &sm, w, h, o);
    } else {                                    /* a spark: an eight-pointed star */
        f = fig_new();
        float q[32];
        for (int i = 0; i < 16; i++) {
            float a = i * 3.14159265f / 8, rr = (i & 1 ? 0.22f : 0.6f) * r;
            q[2 * i] = xc + rr * cosf(a);
            q[2 * i + 1] = cy + rr * sinf(a);
        }
        fig_poly(f, ART_MARK, q, 16);
        fig_over(f, &sm, w, h, o);
    }
    for (int y = 0; y < h; y++)                 /* the dome's shine */
        for (int x = 0; x < w; x++) {
            float dx = (x + 0.5f - (xc - 0.42f * r)) / (0.26f * r), dy = (y + 0.5f - (cy - 0.45f * r)) / (0.4f * r);
            float a = 1 - (dx * dx + dy * dy);
            uint8_t *q = o + 4 * (y * w + x);
            if (a <= 0 || q[3] < 200) continue;
            a = fminf(1, a) * 0.5f;
            for (int i = 0; i < 3; i++) q[i] = (uint8_t)(q[i] + (255 - q[i]) * a);
        }
}

/* a cable's terminal (d x d): a brass post seen from above, slotted (lit: gold) */
static void paint_post(int lit, int d, uint8_t *o)
{
    memset(o, 0, (size_t)d * d * 4);
    const uint8_t brass[3] = {196, 156, 76}, head[3] = {170, 132, 62}, gold[3] = {255, 214, 110},
                  gold2[3] = {236, 184, 70};
    float c = d / 2.0f, m = fmaxf(1, 0.05f * d);
    for (int part = 0; part < 2; part++) {
        art_style st = style(part ? (lit ? gold2 : head) : lit ? gold : brass, 0.5f, m);
        fig *f = fig_new();
        if (!part) {
            fig_ellipse(f, ART_PART, c, c, 0.47f * d, 0.47f * d);
        } else {
            fig_ellipse(f, ART_PART, c, c, 0.3f * d, 0.3f * d);
            const float slot[] = {c - 0.24f * d, c + 0.1f * d, c + 0.1f * d, c - 0.24f * d, c + 0.24f * d,
                                  c - 0.1f * d, c - 0.1f * d, c + 0.24f * d};
            fig_poly(f, ART_MARK, slot, 4);
        }
        fig_over(f, &st, d, d, o);
    }
}

static const uint8_t CABLE[4][3] = {{218, 50, 40}, {44, 104, 214}, {240, 192, 36}, {236, 236, 228}};

/* a cable picture (w x h): a red jumper arcing between two brass posts; cut: two halves apart */
static void paint_cable_pic(int cut, int w, int h, uint8_t *o)
{
    memset(o, 0, (size_t)w * h * 4);
    float t = 0.16f * h, pd = 0.3f * h, ax = 0.18f * w, bx = 0.82f * w, y0 = 0.68f * h, top = 0.12f * h;
    for (int half = 0; half < (cut ? 2 : 1); half++) {
        float u0 = cut ? (half ? 0.58f : 0) : 0, u1 = cut ? (half ? 1 : 0.42f) : 1;
        float p[2 * 70];
        int n = 0;
        for (int side = 0; side < 2; side++)
            for (int i = 0; i <= 32; i++) {
                float u = u0 + (u1 - u0) * (side ? 1 - i / 32.0f : i / 32.0f), x = ax + (bx - ax) * u;
                float y = y0 - 4 * (y0 - top) * u * (1 - u) + (side ? t / 2 : -t / 2);
                p[n++] = x;
                p[n++] = y + (cut ? 0.1f * h * fabsf(u - 0.5f) * 0 : 0);
            }
        art_style st = style(CABLE[0], 0.45f, fmaxf(1, 0.04f * h));
        fig *f = fig_new();
        fig_poly(f, ART_PART, p, n / 2);
        fig_over(f, &st, w, h, o);
    }
    uint8_t *b = calloc((size_t)w * h, 4);
    if (!b) return;
    for (int k = 0; k < 2; k++) {
        int d = (int)pd;
        memset(b, 0, (size_t)w * h * 4);
        paint_post(1, d, b);
        art_blend(o, w, h, b, d, d, (int)((k ? bx : ax) - d / 2.0f), (int)(y0 - d / 2.0f));
    }
    free(b);
}

/* the bomb's casing (w x h): red enamel, a lighter rim, a dark edge, a screw in each corner; the timer's window (a
 * box in it: dark glass) */
static void paint_casing(int w, int h, box win, uint8_t *o)
{
    float rad = 0.07f * fminf(w, h), e = fmaxf(2, 0.012f * fminf(w, h));
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            uint8_t *p = o + 4 * ((size_t)y * w + x);
            float dx = fmaxf(0, fmaxf(rad - x, x + 1 - (w - rad))), dy = fmaxf(0, fmaxf(rad - y, y + 1 - (h - rad)));
            float d = rad - sqrtf(dx * dx + dy * dy);      /* inside the rounded rect: > 0 */
            float edge = fminf(fminf(x, w - 1 - x), fminf(y, h - 1 - y));
            if (dx > 0 && dy > 0) edge = d;
            if (edge < 0) { memset(p, 0, 4); continue; }
            float k = 0.86f + 0.22f * (1 - (float)y / h) - 0.08f * fabsf((float)x / w - 0.5f);
            float n = sinf(x * 0.37f + y * 0.11f) * sinf(y * 0.23f - x * 0.05f) * 0.02f;
            k += n;
            if (edge < e) k *= 0.45f;                       /* the dark edge */
            else if (edge < 3 * e) k *= 1.18f;              /* the rim, catching the light */
            for (int i = 0; i < 3; i++) p[i] = (uint8_t)clampf(RED[i] * k, 0, 255);
            p[3] = (uint8_t)(255 * clampf(edge + 0.5f, 0, 1));
        }
    /* the screws */
    int sd = (int)fmaxf(8, 0.045f * fminf(w, h));
    uint8_t *b = calloc((size_t)sd * sd, 4);
    if (b) {
        const uint8_t steel[3] = {190, 194, 202};
        for (int k = 0; k < 4; k++) {
            memset(b, 0, (size_t)sd * sd * 4);
            art_style st = style(steel, 0.6f, 1);
            fig *f = fig_new();
            fig_ellipse(f, ART_PART, sd / 2.0f, sd / 2.0f, 0.46f * sd, 0.46f * sd);
            float a = 0.6f + k, c = sd / 2.0f, l = 0.34f * sd, t = 0.07f * sd;
            float slot[] = {c - l * cosf(a) - t * sinf(a), c - l * sinf(a) + t * cosf(a), c + l * cosf(a) - t * sinf(a),
                            c + l * sinf(a) + t * cosf(a), c + l * cosf(a) + t * sinf(a), c + l * sinf(a) - t * cosf(a),
                            c - l * cosf(a) + t * sinf(a), c - l * sinf(a) - t * cosf(a)};
            fig_poly(f, ART_MARK, slot, 4);
            fig_render(f, &st, sd, sd, b);
            fig_free(f);
            int m = (int)(rad * 0.55f);
            art_blend(o, w, h, b, sd, sd, k & 1 ? w - m - sd : m, k & 2 ? h - m - sd : m);
        }
        free(b);
    }
    /* the timer's window: dark glass in a black bezel */
    for (int y = (int)win.y; y < (int)(win.y + win.h); y++)
        for (int x = (int)win.x; x < (int)(win.x + win.w); x++) {
            if (x < 0 || y < 0 || x >= w || y >= h) continue;
            float ex = fminf(x - win.x, win.x + win.w - 1 - x), ey = fminf(y - win.y, win.y + win.h - 1 - y);
            float r = 0.12f * win.h, cx = fmaxf(0, r - ex), cy = fmaxf(0, r - ey);
            if (cx * cx + cy * cy > r * r) continue;
            uint8_t *p = o + 4 * ((size_t)y * w + x);
            float edge = fminf(ex, ey), bez = fmaxf(2, 0.07f * win.h);
            int g = edge < bez ? 12 : 22 + (int)(8 * (1 - (y - win.y) / win.h));
            p[0] = (uint8_t)g;
            p[1] = (uint8_t)(g * 0.6f);
            p[2] = (uint8_t)(g * 0.6f);
            if (edge >= bez && y < win.y + 0.35f * win.h) {   /* the glass's sheen */
                float a = 0.06f * (1 - (y - win.y) / (0.35f * win.h));
                for (int i = 0; i < 3; i++) p[i] = (uint8_t)(p[i] + (255 - p[i]) * a);
            }
            p[3] = 255;
        }
}

/* the circuit board (w x h): green solder mask, its light uneven, a thin silkscreen frame, a gold-ringed hole in each
 * corner; a dark shadow round its edge where it sits in the casing */
static void paint_pcb(int w, int h, uint8_t *o)
{
    float sh = 0.02f * fminf(w, h), inset = 0.035f * fminf(w, h);
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            uint8_t *p = o + 4 * ((size_t)y * w + x);
            float e = fminf(fminf(x, w - 1 - x), fminf(y, h - 1 - y));
            float k = 0.9f + 0.14f * (1 - fabsf((float)x / w - 0.5f)) * (1 - fabsf((float)y / h - 0.5f));
            k += 0.03f * sinf(x * 0.9f) * sinf(y * 0.83f);
            if (e < sh) k *= 0.55f + 0.45f * e / sh;
            float fx = fminf(fabsf(x - inset), fabsf(w - 1 - inset - x)), fy = fminf(fabsf(y - inset), fabsf(h - 1 - inset - y));
            int silk = (fx < 0.8f && y > inset && y < h - 1 - inset) || (fy < 0.8f && x > inset && x < w - 1 - inset);
            for (int i = 0; i < 3; i++) p[i] = (uint8_t)clampf(PCB[i] * k, 0, 255);
            if (silk) { p[0] = (uint8_t)(p[0] + 90); p[1] = (uint8_t)fminf(255, p[1] + 90); p[2] = (uint8_t)(p[2] + 90); }
            p[3] = 255;
        }
    float r = fmaxf(4, 0.022f * fminf(w, h));
    for (int k = 0; k < 4; k++) {
        float cx = k & 1 ? w - 2.4f * inset : 2.4f * inset, cy = k & 2 ? h - 2.4f * inset : 2.4f * inset;
        for (int y = (int)(cy - 2 * r); y <= (int)(cy + 2 * r); y++)
            for (int x = (int)(cx - 2 * r); x <= (int)(cx + 2 * r); x++) {
                if (x < 0 || y < 0 || x >= w || y >= h) continue;
                float d = hypotf(x + 0.5f - cx, y + 0.5f - cy);
                uint8_t *p = o + 4 * ((size_t)y * w + x);
                if (d < 0.55f * r) { p[0] = 10; p[1] = 18; p[2] = 12; }
                else if (d < r) { p[0] = 214; p[1] = 172; p[2] = 74; }
            }
    }
}

/* a seven-segment digit (w x h, white: tinted when drawn): the segments of mask (bit 0 a, the top, .. bit 6 g) */
static const uint8_t SEG[10] = {0x3f, 0x06, 0x5b, 0x4f, 0x66, 0x6d, 0x7d, 0x07, 0x7f, 0x6f};
static void paint_digit(int mask, int w, int h, uint8_t *o)
{
    memset(o, 0, (size_t)w * h * 4);
    const uint8_t white[3] = {255, 255, 255};
    art_style st = style(white, 0, 0);
    for (int i = 0; i < 3; i++) st.mark[i] = 255;
    fig *f = fig_new();
    float t = 0.15f * w, g = 0.03f * h, x0 = 0.14f * w, x1 = 0.86f * w, y0 = 0.06f * h, y1 = 0.94f * h,
          ym = 0.5f * h, sl = 0.1f;                 /* the slant: x moves left going down */
    #define SX(x, y) ((x) + sl * (ym - (y)))
    float hs[3] = {y0, ym, y1};                     /* the three across: a, g, d */
    int hb[3] = {0, 6, 3};
    for (int k = 0; k < 3; k++) {
        if (!(mask >> hb[k] & 1)) continue;
        float y = hs[k];
        float p[] = {SX(x0 + g + t / 2, y), y, SX(x0 + g + t, y - t / 2), y - t / 2, SX(x1 - g - t, y - t / 2), y - t / 2,
                     SX(x1 - g - t / 2, y), y, SX(x1 - g - t, y + t / 2), y + t / 2, SX(x0 + g + t, y + t / 2), y + t / 2};
        if (k == 0) for (int i = 1; i < 12; i += 2) p[i] = fmaxf(p[i], y - 0.01f * h) + t / 2;
        if (k == 2) for (int i = 1; i < 12; i += 2) p[i] = fminf(p[i], y + 0.01f * h) - t / 2;
        fig_poly(f, ART_MARK, p, 6);
    }
    struct { int bit; float x, ya, yb; } V[4] = {{5, x0, y0, ym}, {1, x1, y0, ym}, {4, x0, ym, y1}, {2, x1, ym, y1}};
    for (int k = 0; k < 4; k++) {
        if (!(mask >> V[k].bit & 1)) continue;
        float x = V[k].x + (V[k].x < 0.5f * w ? t / 2 : -t / 2), ya = V[k].ya + g + t / 2, yb = V[k].yb - g - t / 2;
        float p[] = {SX(x, ya - t / 2), ya - t / 2, SX(x + t / 2, ya), ya, SX(x + t / 2, yb), yb,
                     SX(x, yb + t / 2), yb + t / 2, SX(x - t / 2, yb), yb, SX(x - t / 2, ya), ya};
        fig_poly(f, ART_MARK, p, 6);
    }
    #undef SX
    fig_render(f, &st, w, h, o);
    fig_free(f);
}

/* ---- the chapters' pictures, the token, the thumbnails ----------------------------------------------------------- */
static void paint_toggle_pic(int on, int w, int h, uint8_t *o)   /* a whole toggle switch, its lever up when on */
{
    memset(o, 0, (size_t)w * h * 4);
    uint8_t *p = calloc((size_t)w * h, 4), *l = calloc((size_t)w * h, 4);
    if (!p || !l) { free(p); free(l); return; }
    int pw2 = (int)(0.62f * w), ph2 = (int)(0.8f * h);
    paint_plate_sw(on, pw2, ph2, p);
    art_blend(o, w, h, p, pw2, ph2, (w - pw2) / 2, (h - ph2) / 2);
    int lw = (int)(0.36f * w), lh = (int)(0.72f * h);
    paint_lever(lw, lh, l);
    if (!on) {                                  /* pointing down */
        for (int y = 0; y < lh / 2; y++)
            for (int x = 0; x < lw; x++) {
                uint8_t t[4];
                memcpy(t, l + 4 * (y * lw + x), 4);
                memcpy(l + 4 * (y * lw + x), l + 4 * ((lh - 1 - y) * lw + x), 4);
                memcpy(l + 4 * ((lh - 1 - y) * lw + x), t, 4);
            }
    }
    art_blend(o, w, h, l, lw, lh, (w - lw) / 2, (int)((h - ph2) / 2 + 0.56f * ph2 - lh / 2.0f));
    free(p);
    free(l);
}

/* the chapters' pictures: one network (a toggle), cables, flip-flops, capacitors, the board timer, DETONATE */
static void paint_emblem(int c, int size, uint8_t *o)
{
    memset(o, 0, (size_t)size * size * 4);
    int w = (int)(0.8f * size), h = (int)(0.8f * size);
    uint8_t *b = calloc((size_t)size * size, 4);
    if (!b) return;
    switch (c) {
    case 0: paint_toggle_pic(1, w, h, b); break;
    case 1: paint_cable_pic(1, w, h, b); break;
    case 2: h = (int)(0.56f * size); paint_flip(1, w, h, b); break;
    case 3: h = (int)(0.56f * size); paint_cap(w, h, b); break;
    case 4: w = (int)(0.62f * size); paint_timer_plate(w, h, b); break;
    default: paint_led(2, 1, w, h, b);
    }
    art_blend(o, size, size, b, w, h, (size - w) / 2, (size - h) / 2);
    free(b);
}

static void token(int player, int size, uint8_t *rgba)   /* DISARM, lit */
{
    (void)player;
    memset(rgba, 0, (size_t)size * size * 4);
    int w = (int)(0.7f * size), h = (int)(0.96f * size);
    uint8_t *b = calloc((size_t)w * h, 4);
    if (!b) return;
    paint_led(1, 1, w, h, b);
    art_blend(rgba, size, size, b, w, h, (size - w) / 2, (size - h) / 2);
    free(b);
}

/* the menu's card and the die tab's: the casing, its timer, the board with its module of three lamps on a black plate
 * and chips under them (the difficulties: one, two or three chips: a gate, a flip-flop, a capacitor) */
static void thumb(int variant, int size, uint8_t *rgba)
{
    float S = (float)size;
    box win = {0.2f * S, 0.08f * S, 0.6f * S, 0.22f * S};
    memset(rgba, 0, (size_t)size * size * 4);
    paint_casing(size, size, win, rgba);
    int pw2 = (int)(0.84f * S), ph2 = (int)(0.56f * S);
    uint8_t *b = calloc((size_t)size * size, 4);
    if (!b) return;
    paint_pcb(pw2, ph2, b);
    art_blend(rgba, size, size, b, pw2, ph2, (int)(0.08f * S), (int)(0.36f * S));
    int dw = (int)(0.11f * S), dh = (int)(0.16f * S);   /* the digits: 0:42 (the menu), 1:00 (the die tab) */
    int dig[3] = {variant < 0 ? 0 : 1, variant < 0 ? 4 : 0, variant < 0 ? 2 : 0};
    const float xs[3] = {0.27f, 0.47f, 0.62f};
    for (int k = 0; k < 3; k++) {
        memset(b, 0, (size_t)size * size * 4);
        paint_digit(SEG[dig[k]], dw, dh, b);
        for (int i = 0; i < dw * dh; i++) {
            b[4 * i + 1] = (uint8_t)(b[4 * i + 1] * 0.2f);
            b[4 * i + 2] = (uint8_t)(b[4 * i + 2] * 0.16f);
        }
        art_blend(rgba, size, size, b, dw, dh, (int)(xs[k] * S), (int)(0.11f * S));
    }
    for (int k = 0; k < 2; k++) {               /* the colon */
        int y = (int)((0.15f + 0.07f * k) * S), x = (int)(0.41f * S), d = (int)fmaxf(2, 0.025f * S);
        for (int yy = y; yy < y + d; yy++)
            for (int xx = x; xx < x + d; xx++) {
                uint8_t *p = rgba + 4 * (yy * size + xx);
                p[0] = 255; p[1] = 52; p[2] = 40;
            }
    }
    /* the traces: a bus across, up into the three lamps, down to the chips */
    float t = fmaxf(2, 0.028f * S), lx[3] = {0.3f * S, 0.5f * S, 0.7f * S};
    puz_ink_rect(rgba, size, size, 0.2f * S, 0.66f * S - t / 2, 0.8f * S, 0.66f * S + t / 2, LIT, 1);
    for (int k = 0; k < 3; k++)
        puz_ink_rect(rgba, size, size, lx[k] - t / 2, 0.52f * S, lx[k] + t / 2, 0.86f * S, k == 2 ? TRACE : LIT, 1);
    int pl = (int)(0.6f * S), ph3 = (int)(0.14f * S);   /* the module's plate */
    for (int y = (int)(0.4f * S); y < (int)(0.4f * S) + ph3; y++)
        for (int x = (int)(0.2f * S); x < (int)(0.2f * S) + pl; x++) {
            uint8_t *p = rgba + 4 * (y * size + x);
            p[0] = 26; p[1] = 26; p[2] = 30;
        }
    int lw = (int)(0.17f * S), lh = (int)(1.3f * lw);
    const int R[3] = {0, 1, 2};
    for (int k = 0; k < 3; k++) {
        memset(b, 0, (size_t)size * size * 4);
        paint_led(R[k], k < 2, lw, lh, b);
        art_blend(rgba, size, size, b, lw, lh, (int)(lx[k] - lw / 2.0f), (int)(0.53f * S - lh));
    }
    int nchip = variant < 0 ? 2 : variant + 1, cw2 = (int)(0.2f * S), ch2 = (int)(0.13f * S);
    for (int k = 0; k < nchip; k++) {
        float x = (0.5f + (k - (nchip - 1) / 2.0f) * 0.24f) * S;
        memset(b, 0, (size_t)size * size * 4);
        if (k == 1) paint_flip(1, cw2, ch2, b);
        else if (k == 2) paint_cap(cw2, ch2, b);
        else paint_gate(DF_AND, 1, cw2, ch2, t, 0, b);
        art_blend(rgba, size, size, b, cw2, ch2, (int)(x - cw2 / 2.0f), (int)(0.72f * S));
    }
    free(b);
}

/* ---- the kit: the part pictures at any size (kept), shapes, digits ------------------------------------------------ */
typedef struct { int what, k, w, h; SDL_Texture *t; } pic;
#define PICS 96
static pic PIC[PICS];
static int npic;
static SDL_Texture *t_dot, *t_glow, *t_puff, *t_bar_par;
static int made_shared = -1, made_bar = -1;

static SDL_Texture *tex_buf(int w, int h, uint8_t *b)
{
    SDL_Texture *t = ui_tex(w, h, b);
    free(b);
    return t;
}

static void pics_free(void)
{
    for (int i = 0; i < npic; i++) ui_free(&PIC[i].t);
    npic = 0;
}

SDL_Texture *dfk_pic(int what, int k, int w, int h)
{
    if (w < 1 || h < 1 || w > 4096 || h > 4096) return NULL;
    for (int i = 0; i < npic; i++)
        if (PIC[i].what == what && PIC[i].k == k && PIC[i].w == w && PIC[i].h == h) return PIC[i].t;
    if (npic >= PICS) pics_free();
    uint8_t *b = calloc((size_t)w * h, 4);
    if (!b) return NULL;
    switch (what) {
    case DFK_CHIP: paint_chip(w, h, b); break;
    case DFK_GATE: case DFK_GATE_LIT: paint_gate(k, what == DFK_GATE_LIT, w, h, fmaxf(2, 0.07f * w), 1, b); break;
    case DFK_PLATE: paint_plate_sw(k, w, h, b); break;
    case DFK_LEVER: paint_lever(w, h, b); break;
    case DFK_BATTERY: paint_battery(w, h, b); break;
    case DFK_FLIP: paint_flip(k, w, h, b); break;
    case DFK_CAP: paint_cap(w, h, b); break;
    case DFK_TIMER: paint_timer_plate(w, h, b); break;
    case DFK_POST: paint_post(k, w < h ? w : h, b); break;
    case DFK_LED: paint_led(k / 2, k & 1, w, h, b); break;
    case DFK_DIGIT: paint_digit(k < 10 ? SEG[k] : 0x7f, w, h, b); break;
    }
    PIC[npic] = (pic){what, k, w, h, tex_buf(w, h, b)};
    return PIC[npic++].t;
}

typedef struct { int kind, w, h; uint8_t f[3], k[3]; SDL_Texture *t; } gpic;
#define GPICS 48
static gpic GP[GPICS];
static int ngp;

SDL_Texture *dfk_gate_pic(int kind, int w, int h, const uint8_t fill[3], const uint8_t ink[3])
{
    if (w < 4 || h < 4 || w > 2048 || h > 2048) return NULL;
    for (int i = 0; i < ngp; i++)
        if (GP[i].kind == kind && GP[i].w == w && GP[i].h == h && !memcmp(GP[i].f, fill, 3) && !memcmp(GP[i].k, ink, 3))
            return GP[i].t;
    if (ngp >= GPICS) {
        for (int i = 0; i < ngp; i++) ui_free(&GP[i].t);
        ngp = 0;
    }
    uint8_t *b = calloc((size_t)w * h, 4);
    if (!b) return NULL;
    gate_fill = fill;
    gate_ink = ink;
    paint_gate(kind, 0, w, h, 0.01f, 1, b);
    gate_fill = gate_ink = NULL;
    GP[ngp] = (gpic){kind, w, h, {fill[0], fill[1], fill[2]}, {ink[0], ink[1], ink[2]}, tex_buf(w, h, b)};
    return GP[ngp++].t;
}

void dfk_line(float x0, float y0, float x1, float y1, float w, const uint8_t rgb[3], uint8_t a)
{
    float dx = x1 - x0, dy = y1 - y0, l = hypotf(dx, dy);
    if (l < 1e-3f) return;
    float nx = -dy / l * w / 2, ny = dx / l * w / 2;
    SDL_Color c = {rgb[0], rgb[1], rgb[2], a};
    SDL_Vertex v[4] = {{{x0 + nx, y0 + ny}, c, {0, 0}}, {{x1 + nx, y1 + ny}, c, {0, 0}},
                       {{x1 - nx, y1 - ny}, c, {0, 0}}, {{x0 - nx, y0 - ny}, c, {0, 0}}};
    static const int idx[6] = {0, 1, 2, 0, 2, 3};
    SDL_RenderGeometry(ui.r, NULL, v, 4, idx, 6);
}

void dfk_oval(float cx, float cy, float w, float h, const uint8_t rgb[3], uint8_t a)
{
    if (!t_dot) return;
    SDL_SetTextureColorMod(t_dot, rgb[0], rgb[1], rgb[2]);
    SDL_SetTextureAlphaMod(t_dot, a);
    ui_put_c(t_dot, cx, cy, w, h);
    SDL_SetTextureAlphaMod(t_dot, 255);
    SDL_SetTextureColorMod(t_dot, 255, 255, 255);
}

void dfk_disc(float cx, float cy, float d, const uint8_t rgb[3], uint8_t a)
{
    if (!t_dot) return;
    SDL_SetTextureColorMod(t_dot, rgb[0], rgb[1], rgb[2]);
    SDL_SetTextureAlphaMod(t_dot, a);
    ui_put_c(t_dot, cx, cy, d, d);
    SDL_SetTextureAlphaMod(t_dot, 255);
    SDL_SetTextureColorMod(t_dot, 255, 255, 255);
}

void dfk_glow(float x, float y, float d, float a, const uint8_t rgb[3])
{
    if (!t_glow) return;
    SDL_SetTextureColorMod(t_glow, rgb[0], rgb[1], rgb[2]);
    SDL_SetTextureAlphaMod(t_glow, (Uint8)clampf(255 * a, 0, 255));
    ui_put_c(t_glow, x, y, d, d);
    SDL_SetTextureAlphaMod(t_glow, 255);
    SDL_SetTextureColorMod(t_glow, 255, 255, 255);
}

static float ghost_a = 24 / 255.0f;            /* the unlit segments' alpha */

static void digit_at(float x, float y, float w, float h, int d, const uint8_t rgb[3], float a)
{
    SDL_Texture *g = dfk_pic(DFK_DIGIT, 10, (int)w, (int)h), *t = d >= 0 ? dfk_pic(DFK_DIGIT, d, (int)w, (int)h) : NULL;
    if (g && ghost_a > 0) {
        SDL_SetTextureColorMod(g, rgb[0], rgb[1], rgb[2]);
        SDL_SetTextureAlphaMod(g, (Uint8)(255 * ghost_a));
        ui_put(g, x, y, w, h);
        SDL_SetTextureAlphaMod(g, 255);
        SDL_SetTextureColorMod(g, 255, 255, 255);
    }
    if (t) {
        SDL_SetTextureColorMod(t, rgb[0], rgb[1], rgb[2]);
        SDL_SetTextureAlphaMod(t, (Uint8)clampf(255 * a, 0, 255));
        ui_put(t, x, y, w, h);
        SDL_SetTextureAlphaMod(t, 255);
        SDL_SetTextureColorMod(t, 255, 255, 255);
    }
}

void dfk_number(float cx, float cy, float h, int n, int digits, const uint8_t rgb[3], float a)
{
    float w = floorf(0.56f * h), gap = 0.12f * w, x = cx - (digits * w + (digits - 1) * gap) / 2;
    h = floorf(h);
    for (int k = 0; k < digits; k++) {
        int p = 1;
        for (int j = k + 1; j < digits; j++) p *= 10;
        digit_at(x + k * (w + gap), cy - h / 2, w, h, n / p % 10, rgb, a);
    }
}

void dfk_clock(float cx, float cy, float h, int secs, int colon, const uint8_t rgb[3], float a, float ghost)
{
    h = floorf(h);
    float w = floorf(0.56f * h), gap = 0.12f * w, cl = 0.45f * w, total = 3 * w + 2 * gap + cl, x = cx - total / 2;
    int mm = secs / 60, ss = secs % 60;
    ghost_a = ghost;
    digit_at(x, cy - h / 2, w, h, mm % 10, rgb, a);
    digit_at(x + w + gap + cl, cy - h / 2, w, h, ss / 10, rgb, a);
    digit_at(x + 2 * w + 2 * gap + cl, cy - h / 2, w, h, ss % 10, rgb, a);
    ghost_a = 24 / 255.0f;
    float dd = 0.16f * w, cxp = x + w + gap + cl / 2 - 0.05f * w;
    for (int k = 0; k < 2; k++)
        ui_fill(cxp - dd / 2, cy + (k ? 0.2f : -0.2f) * h - dd / 2, dd, dd, rgb[0], rgb[1], rgb[2],
                (Uint8)(colon ? 255 * a : 60 * a));
}

static void shared_textures(void)
{
    int key = (int)ui.unit;
    if (made_shared == key) return;
    made_shared = key;
    const uint8_t white[3] = {255, 255, 255};
    int d = (int)(0.5f * ui.unit) | 1;
    ui_free(&t_dot);
    uint8_t *b = calloc((size_t)d * d, 4);
    if (b) { art_disc(d, white, 1, 0, b); t_dot = tex_buf(d, d, b); }
    int g = (int)(2 * ui.unit);
    ui_free(&t_glow);
    b = calloc((size_t)g * g, 4);
    if (b) { art_disc(g, white, 0.85f, 1.6f, b); t_glow = tex_buf(g, g, b); }
    ui_free(&t_puff);
    b = calloc((size_t)g * g, 4);
    if (b) { art_disc(g, white, 1, 0.8f, b); t_puff = tex_buf(g, g, b); }
}

/* ---- the board's traces: each cell's distance from its net's driver -------------------------------------------- */
static float DIST[DF_H][DF_W][2], NETLEN[DF_NETS];
static float PINDIST[DF_PARTS][3];              /* the change's way to each input of a part (cells) */
static int MPIN[3];                             /* the module's pins (D.pin's), -1 none */

static int any_layer(const df_level *D, int x, int y) { return D->mask[y][x][0] ? 0 : 1; }

static void distances(void)
{
    const df_level *D = &G.D;
    static int qx[DF_H * DF_W * 2], qy[DF_H * DF_W * 2], ql[DF_H * DF_W * 2];
    for (int y = 0; y < DF_H; y++)
        for (int x = 0; x < DF_W; x++) DIST[y][x][0] = DIST[y][x][1] = 1e9f;
    int n = 0;
    for (int k = 0; k < D->npins; k++)          /* the drivers' pins */
        if (D->pin[k].out) {
            const df_pin *p = &D->pin[k];
            DIST[p->y][p->x][p->layer] = 0.5f;
            qx[n] = p->x, qy[n] = p->y, ql[n++] = p->layer;
        }
    for (int k = 0; k < D->ncut; k++) {         /* the cables' far pads */
        const df_cablegeo *c = &D->cg[k];
        int l = any_layer(D, c->bx, c->by);
        DIST[c->by][c->bx][l] = 0;
        qx[n] = c->bx, qy[n] = c->by, ql[n++] = l;
    }
    for (int y = 0; y < D->h; y++)               /* a net nobody drives: from its first cell */
        for (int x = 0; x < D->w; x++)
            for (int l = 0; l < D->layers; l++) {
                int net = D->net[y][x][l];
                if (net == DF_NONE || D->driver[net] != DF_NONE) continue;
                int seen = 0;
                for (int i = 0; i < n && !seen; i++) seen = D->net[qy[i]][qx[i]][ql[i]] == net;
                if (seen) continue;
                DIST[y][x][l] = 0;
                qx[n] = x, qy[n] = y, ql[n++] = l;
            }
    for (int changed = 1, guard = 0; changed && guard < 600; guard++) {   /* (relaxed until settled: few cells) */
        changed = 0;
        for (int y = 0; y < D->h; y++)
            for (int x = 0; x < D->w; x++)
                for (int l = 0; l < D->layers; l++) {
                    float here = DIST[y][x][l];
                    if (here >= 1e8f) continue;
                    if (D->mask[y][x][!l] && D->net[y][x][!l] == D->net[y][x][l] && here < DIST[y][x][!l] - 1e-4f) {
                        DIST[y][x][!l] = here;  /* (through a via, a pad) */
                        changed = 1;
                    }
                    for (int d = 0; d < 8; d++) {
                        if (!(D->mask[y][x][l] & (1u << d))) continue;
                        int nx = x + df_dx[d], ny = y + df_dy[d];
                        if (nx < 0 || ny < 0 || nx >= D->w || ny >= D->h || !D->mask[ny][nx][l]) continue;
                        float step = d & 1 ? 1.4142f : 1, *there = &DIST[ny][nx][l];
                        if (here + step < *there - 1e-4f) { *there = here + step; changed = 1; }
                    }
                }
    }
    for (int k = 0; k < DF_NETS; k++) NETLEN[k] = 0;
    for (int y = 0; y < D->h; y++)
        for (int x = 0; x < D->w; x++)
            for (int l = 0; l < D->layers; l++) {
                int net = D->net[y][x][l];
                if (net != DF_NONE && DIST[y][x][l] < 1e8f && DIST[y][x][l] + 0.5f > NETLEN[net])
                    NETLEN[net] = DIST[y][x][l] + 0.5f;
            }
    for (int i = 0; i < D->nparts; i++)
        for (int s = 0; s < 3; s++) PINDIST[i][s] = 0;
    for (int k = 0; k < 3; k++) MPIN[k] = -1;
    for (int k = 0; k < D->npins; k++) {
        const df_pin *p = &D->pin[k];
        if (p->out) continue;
        const df_part *q = &D->p[p->part];
        for (int s = 0; s < q->nin; s++)
            if (q->in[s] == p->net) PINDIST[p->part][s] = DIST[p->y][p->x][p->layer] + 0.5f;
        if (p->part == D->module)
            for (int m = 0; m < 3; m++)
                if (D->mpin[m] == p->net) MPIN[m] = k;
    }
    if (D->det >= 0) {                          /* the detonator: at its pad */
        const df_part *q = &D->p[D->det];
        PINDIST[D->det][0] = DIST[q->y][q->x][any_layer(D, q->x, q->y)];
    }
    for (int k = 0; k < D->ncut; k++) {         /* a cable: from its feeding pad's place */
        const df_cablegeo *c = &D->cg[k];
        PINDIST[D->cut[k]][0] = DIST[c->ay][c->ax][any_layer(D, c->ax, c->ay)];
    }
}

/* ---- the change running along the traces ------------------------------------------------------------------------ */
typedef struct {
    Uint32 t0;                                  /* 0: none */
    df_values a, b;                             /* the values before, after */
    float start[DF_NETS];                       /* when the change sets off along each net (ms after t0) */
    float arr[DF_PARTS];                        /* when each part shows its new value */
    float end;
    int origin, pulse;                          /* the part moved (or firing); a capacitor's pulse in this one */
} wave;
#define WAVES DF_STEPS
static wave WV[WAVES];
static int nwv;
static Uint32 now_ms;
static struct { int cable; Uint32 t; int mend; } snip = {-1, 0, 0};
static struct { int sw; Uint32 t; } flip = {-1, 0};
static struct { int on; df_move m; Uint32 t; } hint;
static Uint32 deny_reset, boom_t, win_t;
static int boom_at;                             /* where it blew: 1 the module's DETONATE, 0 the countdown */
static int boomed;                              /* its sound played */

static void wave_make(wave *v, const df_values *a, const df_values *b, int origin, Uint32 t0)
{
    const df_level *D = &G.D;
    v->a = *a;
    v->b = *b;
    v->t0 = t0 ? t0 : 1;
    v->origin = origin;
    v->pulse = 0;
    v->end = 0;
    for (int n = 0; n < DF_NETS; n++) v->start[n] = 0;
    for (int o = 0; o < D->nparts; o++) {
        int i = D->order[o];
        const df_part *p = &D->p[i];
        float m = -1;
        if (i == origin) m = p->role == DF_CABLE ? 0.25f * CUT_MS : 0.6f * FLIP_MS;
        for (int s = 0; s < p->nin; s++) {
            int n = p->in[s];
            if (a->net[n] != b->net[n]) m = fmaxf(m, v->start[n] + PINDIST[i][s] * CELL_MS);
        }
        v->arr[i] = m < 0 ? 0 : m;
        if (v->arr[i] > v->end) v->end = v->arr[i];
        for (int s = 0; s < p->nout; s++) {
            int n = p->out[s];
            v->start[n] = v->arr[i];
            if (a->net[n] != b->net[n] && v->start[n] + NETLEN[n] * CELL_MS > v->end)
                v->end = v->start[n] + NETLEN[n] * CELL_MS;
        }
    }
}

/* ms since t, below 0 before it (signed: a game played again from its record ran on a clock of long ago, past the
 * wrap) */
static int since(Uint32 t) { return (int)(now_ms - t); }

static const wave *cur_wave(void)                /* the wave showing now (the last begun), or NULL */
{
    for (int k = nwv - 1; k >= 0; k--)
        if (since(WV[k].t0) >= 0 || k == 0) return &WV[k];
    return NULL;
}
static float wave_t(const wave *v) { return v ? (float)(int)(now_ms - v->t0) : 1e9f; }
static int blown(void) { return G.over == DF_LOST && boom_t && since(boom_t) >= 0; }
/* disarmed and dying: 0 alive .. 1 all dark */
static float dark(void)
{
    if (G.over != DF_WON || !win_t || since(win_t) < DARK_MS) return 0;
    float q = (now_ms - win_t - DARK_MS) / (float)FADE_MS;
    if (q < 1) ui_animate();
    return clampf(q, 0, 1);
}
static int dead(void) { return blown() || dark() > 0; }

static int animating(void)
{
    for (int k = 0; k < nwv; k++)
        if ((float)(int)(now_ms - WV[k].t0) < WV[k].end + 40) return 1;
    return 0;
}

int dfs_out(const df_scene *s, int part)
{
    (void)s;
    if (dead()) return 0;
    const wave *v = cur_wave();
    if (!v) return G.v.out[part];
    return wave_t(v) >= v->arr[part] ? v->b.out[part] : v->a.out[part];
}

int dfs_net_lit(const df_scene *s, int net, float d)
{
    (void)s;
    if (net == DF_NONE || dead()) return 0;
    const wave *v = cur_wave();
    if (!v) return G.v.net[net];
    d = fminf(d, NETLEN[net]);                  /* (1e6: its far end, a cable's) */
    return wave_t(v) >= v->start[net] + d * CELL_MS ? v->b.net[net] : v->a.net[net];
}

float dfs_dist(const df_scene *s, int x, int y, int layer)
{
    (void)s;
    float d = DIST[y][x][layer];
    return d > 1e8f ? 0 : d;
}

int dfs_lit(const df_scene *s, int x, int y, int layer)
{
    return dfs_net_lit(s, s->D->net[y][x][layer], dfs_dist(s, x, y, layer));
}

float dfs_front(const df_scene *s, int net)
{
    (void)s;
    const wave *v = cur_wave();
    if (!v || dead() || net == DF_NONE || v->a.net[net] == v->b.net[net]) return -1;
    float f = (wave_t(v) - v->start[net]) / CELL_MS;
    return f < 0 || f > NETLEN[net] ? -1 : f;
}

int dfs_pin(const df_scene *s, int which)
{
    if (dead()) return 0;
    if (which == DF_PIN_D) {
        if (G.D.det < 0) return 0;
        const df_part *q = &G.D.p[G.D.det];
        return dfs_net_lit(s, q->in[0], PINDIST[G.D.det][0]);
    }
    int k = MPIN[which];
    if (k < 0) return 0;
    const df_pin *p = &G.D.pin[k];
    return dfs_net_lit(s, p->net, DIST[p->y][p->x][p->layer] + 0.5f);
}

void dfs_center(const df_scene *s, float x, float y, float *px, float *py)
{
    *px = s->x0 + (x + 0.5f) * s->cell;
    *py = s->y0 + (y + 0.5f) * s->cell;
}

box dfs_part_box(const df_scene *s, int part)
{
    const df_part *p = &s->D->p[part];
    return (box){s->x0 + p->x * s->cell, s->y0 + p->y * s->cell, p->w * s->cell, p->h * s->cell};
}

/* the sticks of explosive: standing behind the board, showing above it and below it (the fit leaves CHARGE_TOP cells
 * above the board, for their tops and the fuses' loops, and CHARGE_BOT below, for their ends) */
#define CHARGE_TOP 2.2f
#define CHARGE_BOT 1.3f
box dfs_charge(const df_scene *s)
{
    float c = s->cell;
    return (box){s->board.x - 0.12f * c, s->board.y - 1.3f * c, s->board.w + 0.24f * c, s->board.h + 2.5f * c};
}

/* a cable's arc: from its feeding pad to the other, bowed sideways and lifted (its shadow is the look's); its bow's
 * side and height the ones that keep it off the parts (their symbols stay readable), found once a board */
static void cable_arc(const df_level *D, int k, float sign, float f, float t, float *x, float *y)
{
    const df_cablegeo *c = &D->cg[k];
    float ax = c->ax + 0.5f, ay = c->ay + 0.5f, bx = c->bx + 0.5f, by = c->by + 0.5f;   /* (in cells) */
    float dx = bx - ax, dy = by - ay, l = hypotf(dx, dy) + 1e-3f;
    float nx = -dy / l, ny = dx / l;
    if (ny > 0 || (fabsf(ny) < 1e-3f && (k & 1))) nx = -nx, ny = -ny;
    float bow = fminf(0.28f * l, 2.6f) * f * sign;
    float u = 1 - t, b4 = 4 * t * u;
    *x = u * ax + t * bx + nx * bow * b4;
    *y = u * ay + t * by + ny * bow * b4 - 0.25f * b4;
}

static float BOW[DF_MAXCUT][2];                 /* each cable's bow: its side, its height */
static const df_level *bow_for;

static void cable_bows(const df_level *D)
{
    static const float F[4] = {1, 0.7f, 0.45f, 0.2f};
    for (int k = 0; k < D->ncut; k++) {
        float best = 1e9f;
        for (int sgn = 0; sgn < 2; sgn++)
            for (int j = 0; j < 4; j++) {
                float over = 0, sign = sgn ? -1.0f : 1.0f;
                for (int q = 2; q <= 22; q++) {     /* (its points over a part's body, the module's not counted) */
                    float x, y;
                    cable_arc(D, k, sign, F[j], q / 24.0f, &x, &y);
                    for (int i = 0; i < D->nparts; i++) {
                        const df_part *p = &D->p[i];
                        if (p->role == DF_CABLE || p->role == DF_DET || p->role == DF_MODULE) continue;
                        if (x > p->x - 0.2f && x < p->x + p->w + 0.2f && y > p->y - 0.2f && y < p->y + p->h + 0.2f)
                            over += 1;
                    }
                    if (x < 0 || y < 3 || x > D->w || y > D->h) over += 0.5f;
                }
                over += 0.15f * j + 0.1f * sgn;     /* (the high bow, its first side, when all else is equal) */
                if (over < best) { best = over; BOW[k][0] = sign; BOW[k][1] = F[j]; }
            }
    }
    bow_for = D;
}

void dfs_cable(const df_scene *s, int k, float t, float *x, float *y)
{
    if (bow_for != s->D) cable_bows(s->D);
    float cx, cy;
    cable_arc(s->D, k, BOW[k][0], BOW[k][1], t, &cx, &cy);
    *x = s->x0 + cx * s->cell;
    *y = s->y0 + cy * s->cell;
}

/* ---- the layout ------------------------------------------------------------------------------------------------- */
static box B, BOARD;
static float cell, gx0, gy0;
enum { T_RESET, T_HINT, T_SKIN, TOOLS };

static void fit(void)
{
    const df_level *D = &G.D;
    if (!D->w) return;
    float m = 0.6f, W = D->w + 2 * m, H = D->h + 2 * m, HH = H + CHARGE_TOP + CHARGE_BOT;   /* (the explosive) */
    cell = floorf(fminf(fminf(B.w / W, B.h / HH), 1.5f * ui.unit));
    BOARD = (box){floorf(B.x + (B.w - W * cell) / 2), floorf(B.y + (B.h - HH * cell) / 2 + CHARGE_TOP * cell),
                  floorf(W * cell), floorf(H * cell)};
    gx0 = BOARD.x + m * cell;
    gy0 = BOARD.y + m * cell;
    ui_board_used(BOARD.x, BOARD.y, BOARD.w, BOARD.h);
}

static void layout(box b)
{
    B = b;
    ui_tools_shown(TOOLS);
    shared_textures();
    fit();
}

/* ---- the clock: the shell's play clock (it waits while the game is away or covered, the same when the game is played
 * again from its record); the leap at such a replay's end not counted ----------------------------------------------- */
static struct { Uint32 last, ms; int stop; } clk;
static int last_sec;
static int picking;                             /* the looks' picker is open (the clock waits meanwhile) */
static int pick_counts;                         /* a game kept by a version whose clock ran under the picker: it does */

static void clock_frame(void)
{
    Uint32 now = ui_play_ms();
    if (!clk.stop && !(picking && !pick_counts) && now - clk.last <= LEAP_MS) clk.ms += now - clk.last;
    clk.last = now;
}
static void pick(int open)                      /* the picker open or shut: the clock up to now first */
{
    clock_frame();
    picking = open;
}
static int left_ms(void) { int l = G.D.secs * 1000 - (int)clk.ms; return l < 0 ? 0 : l; }

static void calm(void)
{
    nwv = 0;
    snip.cable = -1;
    flip.sw = -1;
    hint.on = 0;
    deny_reset = 0;
    boom_t = win_t = 0;
    boomed = 0;
}

/* ---- the level --------------------------------------------------------------------------------------------------- */
static void fresh_clock(void)
{
    memset(&clk, 0, sizeof clk);
    clk.last = ui_play_ms();                    /* it runs from now (not from the first frame drawn: a game played
                                                 * again draws its frames elsewhere) */
    last_sec = -1;
}

static void start(int level)
{
    if (!df_open(&G, level)) df_open(&G, 0);
    bow_for = NULL;
    picking = 0;
    distances();
    calm();
    fresh_clock();
    if (B.w > 0) fit();
}

static void start_random(int variant)
{
    uint32_t seed = (uint32_t)ui_random(0x7fffffff) + 1u;
    if (!df_random(&G, variant, seed)) df_open(&G, 0);
    bow_for = NULL;
    picking = 0;
    distances();
    calm();
    fresh_clock();
    if (B.w > 0) fit();
}

/* the board in play in a number (game.stamp). A game kept without one was played with the clock running under the
 * looks' picker: played again so */
static uint32_t stamp(int unstamped)
{
    pick_counts = unstamped;
    return unstamped ? !df_was_other(&G) : df_stamp(&G);
}

static int chapter_of(int level) { return df_chapter(level); }
static int status(void) { return G.over == DF_WON ? GS_WIN0 : GS_PLAY; }
static int turn(void) { return 0; }
static int level_stars(void) { return df_stars(&G); }
static int score(void) { return G.nh; }
static int par(void) { return G.par; }

static int busy(void)
{
    now_ms = ui_ms();
    if (animating()) return 1;
    if (flip.sw >= 0 && now_ms - flip.t < FLIP_MS) return 1;
    if (snip.cable >= 0 && now_ms - snip.t < (Uint32)(snip.mend ? MEND_MS : CUT_MS)) return 1;
    if (G.over == DF_WON && win_t && (int)(now_ms - win_t) < WIN_MS) return 1;
    return G.over == DF_LOST && boom_t && (int)(now_ms - boom_t) < BOOM_MS;
}

/* a change's waves (its steps: a move's one; a tick's pulse and its end) from what showed before, setting off at t0;
 * its outcome: the explosion's time, or the win's */
static void moved(const df_values *before, const df_steps *st, int r, Uint32 t0)
{
    nwv = 0;
    const df_values *a = before;
    for (int k = 0; k < st->n && k < WAVES; k++) {
        wave_make(&WV[k], a, &st->v[k], st->origin[k], t0);
        WV[k].pulse = st->n > 1 && k == 0;
        t0 = WV[k].t0 + (Uint32)(WV[k].end + HOLD_MS);
        a = &st->v[k];
        nwv++;
    }
    if (!nwv) return;
    const wave *last = &WV[nwv - 1];
    if (r == DF_LOST) {
        boom_at = 1;
        boom_t = last->t0 + (Uint32)(last->end + 420);   /* (DETONATE lit a moment first) */
    }
    if (r == DF_WON) win_t = last->t0 + (Uint32)last->end;
    if (r != DF_SAFE) clk.stop = 1;
    ui_animate();
}

static void boom_sound(void)
{
    ui_sound(SND_CAPTURE);
    ui_sound_later(SND_DROP, 60);
    ui_sound_later(SND_DICE, 140);
}

static int same(const df_values *a, const df_values *b) { return !memcmp(a->net, b->net, sizeof a->net); }

/* a tick: the capacitors charge (a pulse when one fills), the board timer counts down; what changes runs */
static void tick_once(void)
{
    df_values before = G.v;
    df_steps st;
    G.ticks++;
    Uint32 late = clk.ms - (Uint32)G.ticks * DF_TICK_MS, t0 = ui_ms() - late;   /* (its own time: the frame that
                                                 * finds it due is another one when the game is played again) */
    int r = df_tick(&G.D, &G.s, &st);
    df_eval(&G.D, &G.s, NULL, 0, &G.v);
    if (r == DF_LOST) G.v.det = 1;
    if (r != DF_SAFE) G.over = r, clk.ms = (Uint32)G.ticks * DF_TICK_MS;   /* (the clock stops at it) */
    int any = r != DF_SAFE;
    for (int k = 0; k < st.n; k++) any |= !same(&before, &st.v[k]);
    if (any) {
        snip.cable = -1;
        flip.sw = -1;
        moved(&before, &st, r, t0);
        if (st.origin[0] >= 0 && G.D.p[st.origin[0]].role == DF_CAP) ui_sound(SND_DROP);
        else if (st.origin[0] >= 0) ui_sound(SND_TAP);
    }
    ui_animate();
}

/* the ticks the clock has reached (none past the time running out, however late the frame) */
static void sync_ticks(void)
{
    Uint32 t = clk.ms < (Uint32)G.D.secs * 1000 ? clk.ms : (Uint32)G.D.secs * 1000;
    for (int guard = 0; guard < 600 && !G.over && G.ticks < (int)(t / DF_TICK_MS); guard++) tick_once();
}

static int undo(void)
{
    if (G.over == DF_LOST) return 0;
    df_values before = G.v;
    df_state prev = G.s;
    if (!df_undo(&G)) return 0;
    calm();
    int mended = -1;
    for (int k = 0; k < G.D.ncut; k++)
        if ((prev.cut >> k & 1) && !(G.s.cut >> k & 1)) mended = k;
    df_steps st = {1, {G.v}, {mended >= 0 ? G.D.cut[mended] : -1}};
    moved(&before, &st, DF_SAFE, ui_ms());
    if (mended >= 0) {
        snip.cable = mended;
        snip.t = WV[0].t0;
        snip.mend = 1;
    }
    if (clk.stop) clk.last = ui_play_ms();      /* (stopped: it goes on from now) */
    clk.stop = 0;
    return 1;
}

static void restart(void)
{
    df_restart(&G);
    calm();
    fresh_clock();
}

static void do_move(df_move m)
{
    if (G.over) return;
    df_values before = G.v;
    df_state probe = G.s;
    df_steps st;
    if (df_move_do(&G.D, &probe, m, &st) < 0) { ui_sound(SND_DENY); return; }
    int r = df_play(&G, m);
    if (r < 0) { ui_sound(SND_DENY); return; }
    hint.on = 0;
    deny_reset = 0;
    snip.cable = -1;
    flip.sw = -1;
    moved(&before, &st, r, ui_ms());
    if (m.kind == DF_MCUT) {
        snip.cable = m.idx;
        snip.t = WV[0].t0;
        snip.mend = 0;
        ui_sound(SND_PLACE);
        ui_sound_later(SND_TAP, 45);
    } else {
        flip.sw = m.idx;
        flip.t = WV[0].t0;
        ui_sound(SND_MOVE);
    }
}

/* the notation (defuse.h): the moves as taps would make them (the last change runs: --at catches it); "w5": five
 * seconds pass (five ticks) */
static int script(const char *moves)
{
    now_ms = ui_ms();
    for (const char *s = moves; *s;) {
        if (*s == ' ') { s++; continue; }
        char c = *s++;
        int n = 0, digits = 0;
        while (*s >= '0' && *s <= '9') { n = n * 10 + *s++ - '0'; digits++; }
        if (c == 'w') {
            clk.ms = (G.ticks + (digits ? n : 1)) * (Uint32)DF_TICK_MS;
            sync_ticks();
            if (left_ms() <= 0 && !G.over) df_blow(&G);
            continue;
        }
        if (c == 'u') { if (!undo()) return 0; continue; }
        if (c == 'x') { restart(); continue; }
        if (c == 'h') {
            if (!df_hint(&G, &hint.m)) return 0;
            hint.on = 1;
            hint.t = ui_ms();
            G.hinted = 1;
            continue;
        }
        if (c == '=') {
            char eq[2] = "=";
            if (!df_script(&G, eq)) return 0;
            calm();
            clk.ms = (Uint32)G.ticks * DF_TICK_MS;
            win_t = ui_ms() - WIN_MS;
            clk.stop = 1;
            continue;
        }
        if ((c != 's' && c != 'c') || n < 1 || G.over) return 0;
        df_move m = {(uint8_t)(c == 's' ? DF_MFLIP : DF_MCUT), (uint8_t)(n - 1)};
        if (c == 'c' && m.idx >= G.D.ncut) return 0;
        if (c == 's' && m.idx >= G.D.nsw) return 0;
        int was = G.nh;
        do_move(m);
        if (G.nh == was) return 0;
    }
    return 1;
}

/* ---- the scene for the look ------------------------------------------------------------------------------------- */
static float spring(float q) { return q <= 0 ? 0 : q >= 1 ? 1 : 1 - expf(-5.5f * q) * cosf(9.5f * q); }

/* the looks the player chooses from (kept as "defuse/skin"; DF_LOOK=<name> in the environment overrides it: the
 * screenshots) */
static const df_look *const LOOKS[] = {&df_look_paper, &df_look_toy, &df_look_fab, &df_look_eagle, &df_look_neon};
#define NLOOKS ((int)(sizeof LOOKS / sizeof LOOKS[0]))
static int skin = -1;

static void skin_set(int k, int keep)
{
    skin = k < 0 || k >= NLOOKS ? 0 : k;
    if (keep) {
        uint8_t v = (uint8_t)skin;
        ui_save_set("defuse/skin", &v, 1);
    }
}

static const df_look *look(void)
{
    if (skin < 0) {
        const char *e = getenv("DF_LOOK");
        uint8_t v = 0;
        skin_set(ui_save_get("defuse/skin", &v, 1) == 1 ? v : 0, 0);
        for (int i = 0; e && i < NLOOKS; i++)
            if (!strcmp(e, LOOKS[i]->name)) skin = i;
    }
    return LOOKS[skin];
}

static float shx, shy;                          /* the shake */

static void scene(df_scene *S)
{
    memset(S, 0, sizeof *S);
    S->g = &G;
    S->D = &G.D;
    S->cell = cell;
    S->x0 = gx0 + roundf(shx);
    S->y0 = gy0 + roundf(shy);
    S->board = (box){BOARD.x + roundf(shx), BOARD.y + roundf(shy), BOARD.w, BOARD.h};
    S->ms = now_ms;
    S->left_ms = left_ms();
    S->won = G.over == DF_WON;
    S->blown = blown();
    S->dark = dark();
    for (int k = 0; k < G.D.nsw; k++) {
        float p = (float)(G.s.sw >> k & 1);
        if (flip.sw == k && now_ms - flip.t < FLIP_MS) {
            float q = puz_ease((now_ms - flip.t) / (float)FLIP_MS);
            p = p > 0.5f ? q : 1 - q;
            ui_animate();
        }
        S->lever[k] = p;
    }
    for (int k = 0; k < G.D.ncut; k++) {
        float open = (float)(G.s.cut >> k & 1);
        S->spark[k] = -1;
        if (snip.cable == k) {
            Uint32 dt = now_ms - snip.t;
            if (snip.mend && dt < MEND_MS) { open = 1 - puz_ease(dt / (float)MEND_MS); ui_animate(); }
            else if (!snip.mend && dt < CUT_MS) {
                float q = dt / (float)CUT_MS;
                open = spring((q - 0.1f) / 0.9f);
                S->spark[k] = q;
                ui_animate();
            }
        }
        S->open[k] = open;
    }
    const wave *v = cur_wave();
    for (int k = 0; k < G.D.ncap; k++)
        S->firing[k] = v && v->pulse && v->origin == G.D.cap[k] && wave_t(v) < v->end + HOLD_MS;
    S->hint_part = -1;
}

/* ---- the end: disarmed (the bomb dies: all dark), blown (flash, shake, fireball, smoke, scorch) ----------------- */
static void module_spot(float *x, float *y, float *w)
{
    const df_part *m = &G.D.p[G.D.module];
    *x = gx0 + shx + (m->x + m->w / 2.0f) * cell;
    *y = gy0 + shy + (m->y + m->h / 2.0f) * cell;
    *w = m->w * cell;
}

static void boom_place(float *x, float *y)
{
    df_scene S;                                 /* (the explosive behind the board: its lower half) */
    memset(&S, 0, sizeof S);
    S.D = &G.D;
    S.cell = cell;
    S.x0 = gx0, S.y0 = gy0;
    S.board = BOARD;
    box k = dfs_charge(&S);
    *x = k.x + k.w / 2;
    *y = k.y + 0.62f * k.h;
}

static void shake(void)
{
    shx = shy = 0;
    if (!blown()) return;
    float q = (now_ms - boom_t) / (float)BOOM_MS;
    if (q >= 0.45f) return;
    float a = ui.unit * 0.35f * (1 - q / 0.45f) * (1 - q / 0.45f);
    shx = a * sinf(now_ms * 0.09f) * cosf(now_ms * 0.031f);
    shy = a * cosf(now_ms * 0.083f);
}

static void puff(float x, float y, float d, float a, const uint8_t rgb[3])   /* a soft round cloud */
{
    SDL_SetTextureColorMod(t_puff, rgb[0], rgb[1], rgb[2]);
    SDL_SetTextureAlphaMod(t_puff, (Uint8)clampf(255 * a, 0, 255));
    ui_put_c(t_puff, x, y, d, d);
    SDL_SetTextureAlphaMod(t_puff, 255);
    SDL_SetTextureColorMod(t_puff, 255, 255, 255);
}

static void explosion(void)
{
    if (!blown() || !t_puff) return;
    float q = (now_ms - boom_t) / (float)BOOM_MS, x, y;
    boom_place(&x, &y);
    float R = fmaxf(BOARD.w, BOARD.h);
    static const uint8_t soot[3] = {0, 0, 0}, smoke[3] = {58, 54, 50}, smoke2[3] = {96, 90, 84};
    ui_fill(BOARD.x + shx, BOARD.y + shy, BOARD.w, BOARD.h, 0, 0, 0, (Uint8)(130 * clampf(q * 4, 0, 1)));
    puff(x, y, 0.75f * R * clampf(0.3f + q * 3, 0, 1), 0.8f * clampf(q * 5, 0, 1), soot);
    if (q < 1) {
        ui_animate();
        if (q < 0.5f) {                         /* the fireball: white, yellow, orange, then red going brown */
            float f = q / 0.5f, e = puz_ease(f);
            uint8_t c[3] = {(uint8_t)(255 - 60 * f), (uint8_t)(220 - 170 * f), (uint8_t)(140 - 130 * f)};
            SDL_SetTextureBlendMode(t_puff, SDL_BLENDMODE_ADD);
            for (int k = 0; k < 7; k++) {
                float a = k * 2.39996f, r = k ? R * 0.16f * e : 0;
                puff(x + r * cosf(a), y + r * sinf(a) - R * 0.1f * e, R * (0.22f + 0.5f * e) * (k ? 0.7f : 1),
                     powf(1 - f, 0.7f), c);
            }
            uint8_t w[3] = {255, 250, 230};
            puff(x, y, R * (0.12f + 0.3f * e), (1 - f) * (1 - f), w);
            SDL_SetTextureBlendMode(t_puff, SDL_BLENDMODE_BLEND);
        }
        for (int k = 0; k < 12; k++) {          /* the smoke rising and spreading */
            float a = k * 2.39996f, t = clampf((q - 0.08f - 0.04f * (k % 4)) / 0.9f, 0, 1);
            float px = x + cosf(a) * R * 0.22f * (0.3f + t) + R * 0.05f * sinf(t * 5 + k);
            float py = y + sinf(a) * R * 0.12f * (0.3f + t) - R * 0.4f * t * t;
            puff(px, py, R * (0.16f + 0.42f * t), 0.85f * sinf(3.14159f * t), k & 1 ? smoke : smoke2);
        }
        for (int k = 0; k < 30; k++) {          /* the sparks and bits flying */
            float a = k * 6.2831853f / 30 + 0.3f * sinf(k * 3.7f), sp = 0.35f + 0.55f * (k * 29 % 11) / 11.0f;
            float r = R * sp * puz_ease(fminf(1, q * 2.2f)), px = x + r * cosf(a), py = y + r * sinf(a) + R * 0.5f * q * q;
            float s = fmaxf(3, ui.unit * 0.18f * (1 - q));
            const uint8_t c[3] = {255, (Uint8)(220 - 120 * q), (Uint8)(120 - 100 * q)};
            dfk_disc(px, py, s, c, (Uint8)(255 * (1 - q)));
        }
        if (q < 0.12f) ui_fill(B.x, B.y, B.w, B.h, 255, 250, 235, (Uint8)(255 * (1 - q / 0.12f)));   /* the flash */
    } else {                                    /* a last wisp of smoke */
        float t = fmodf((now_ms - boom_t) / 2600.0f, 1);
        puff(x + R * 0.03f * sinf(t * 6), y - R * 0.3f * t, R * (0.12f + 0.2f * t), 0.4f * sinf(3.14159f * t), smoke2);
        ui_animate();
    }
}

static void hint_mark(void)
{
    if (!hint.on || G.over) return;
    Uint32 dt = now_ms - hint.t;
    if (dt < HINT_MS) ui_animate();
    if (dt < HINT_MS && dt / 300 % 2) return;
    df_scene S;
    scene(&S);
    float x, y, d = 2.2f * cell;
    if (hint.m.kind == DF_MWAIT) {              /* wait: the module's display glows (time must pass first) */
        float w;
        module_spot(&x, &y, &w);
        d = 0.8f * w;
    } else if (hint.m.kind == DF_MCUT) {
        dfs_cable(&S, hint.m.idx, 0.5f, &x, &y);
        d *= 0.8f;
    } else {
        box b = dfs_part_box(&S, G.D.sw[hint.m.idx]);
        x = b.x + b.w / 2;
        y = b.y + b.h / 2;
    }
    ui_mark_gold(x, y, d);
}

/* ---- the looks' picker: a card a look, the board in play drawn small by that look ------------------------------ */
static void paint_skin(int kind, int size, uint8_t *o)   /* the tool's picture: four swatches, the looks' colours */
{
    (void)kind;
    static const uint8_t C[4][3] = {{232, 112, 32}, {26, 108, 52}, {244, 238, 222}, {110, 236, 255}};
    memset(o, 0, (size_t)size * size * 4);
    int d = (int)(0.34f * size);
    uint8_t *b = calloc((size_t)d * d, 4);
    if (!b) return;
    for (int i = 0; i < 4; i++) {
        art_disc(d, C[i], 1, 0, b);
        art_blend(o, size, size, b, d, d, (int)((0.32f + 0.36f * (i & 1)) * size - d / 2.0f),
                  (int)((0.32f + 0.36f * (i >> 1)) * size - d / 2.0f));
    }
    free(b);
}

static void card_spot(int k, box *c)
{
    const df_level *D = &G.D;
    float aspect = (D->w + 1.2f) / (D->h + 1.2f + CHARGE_TOP + CHARGE_BOT), gap = 0.3f * ui.unit, best = 0;
    int cols = 1;
    for (int n = 1; n <= NLOOKS; n++) {         /* (the columns that give the biggest cards) */
        int rows = (NLOOKS + n - 1) / n;
        float w = (B.w - gap * (n + 1)) / n, h = (B.h - gap * (rows + 1)) / rows;
        if (w / h > aspect) w = h * aspect;
        else h = w / aspect;
        if (w * h > best) best = w * h, cols = n;
    }
    int rows = (NLOOKS + cols - 1) / cols, r = k / cols, col = k % cols, inrow = r == rows - 1 ? NLOOKS - r * cols : cols;
    float w = (B.w - gap * (cols + 1)) / cols, h = (B.h - gap * (rows + 1)) / rows;
    if (w / h > aspect) w = h * aspect;
    else h = w / aspect;
    float rw = inrow * w + (inrow - 1) * gap, th = rows * h + (rows - 1) * gap;
    *c = (box){floorf(B.x + (B.w - rw) / 2 + col * (w + gap)), floorf(B.y + (B.h - th) / 2 + r * (h + gap)), floorf(w),
               floorf(h)};
}

static int card_hit(float x, float y)
{
    for (int k = 0; k < NLOOKS; k++) {
        box c;
        card_spot(k, &c);
        if (x >= c.x && y >= c.y && x < c.x + c.w && y < c.y + c.h) return k;
    }
    return -1;
}

static void draw_picker(void)
{
    ui_fill(B.x, B.y, B.w, B.h, 0, 0, 0, 190);
    df_scene S;
    scene(&S);
    for (int k = 0; k < NLOOKS; k++) {
        box c;
        card_spot(k, &c);
        float f = k == skin ? fmaxf(3, 0.08f * ui.unit) : 1;   /* (the look in use: a gold frame) */
        if (k == skin) ui_fill(c.x - f, c.y - f, c.w + 2 * f, c.h + 2 * f, 236, 194, 96, 255);
        else ui_fill(c.x - f, c.y - f, c.w + 2 * f, c.h + 2 * f, 90, 90, 90, 255);
        ui_fill(c.x, c.y, c.w, c.h, 20, 20, 20, 255);
        float hh = G.D.h + 1.2f + CHARGE_TOP + CHARGE_BOT, q = floorf(fminf(c.w / (G.D.w + 1.2f), c.h / hh));
        S.cell = q;
        S.board = (box){floorf(c.x + (c.w - (G.D.w + 1.2f) * q) / 2), floorf(c.y + (c.h - hh * q) / 2 + CHARGE_TOP * q),
                        (G.D.w + 1.2f) * q, (G.D.h + 1.2f) * q};
        S.x0 = S.board.x + 0.6f * q;
        S.y0 = S.board.y + 0.6f * q;
        SDL_Rect clip = {(int)c.x, (int)c.y, (int)c.w, (int)c.h};
        SDL_RenderSetClipRect(ui.r, &clip);
        LOOKS[k]->board(&S);
        SDL_RenderSetClipRect(ui.r, NULL);
    }
}

static void draw_tools(void)
{
    int blink = deny_reset && now_ms - deny_reset < HINT_MS;
    if (blink) ui_animate();
    int lost = G.over == DF_LOST && blown() && now_ms - boom_t > BOOM_MS / 2;
    if (lost) ui_animate();
    int lit = (blink && (now_ms - deny_reset) / 300 % 2 == 0) || (lost && now_ms / 450 % 2 == 0);
    ui_tools_shown(TOOLS);
    ui_tool(T_RESET, ICON_REPLAY, lit ? UI_LIT : lost ? UI_ON : 0);
    ui_tool(T_HINT, ICON_HINT, G.over ? UI_DIM : 0);
    ui_tool_paint(T_SKIN, paint_skin, 0, 0.7f, picking ? UI_ON : 0);
}

static void draw(void)
{
    now_ms = ui_ms();
    if (made_shared < 0) layout(B);
    if (!G.D.w) return;
    if (!G.over) {
        clock_frame();
        ui_animate();                           /* (the countdown runs) */
        sync_ticks();                           /* (the board's own time: capacitors, the board timer) */
        int sec = (left_ms() + 999) / 1000;
        if (sec != last_sec) {
            if (last_sec > 0 && sec <= 10 && sec > 0) ui_sound_soft(SND_TAP, 0.45f);
            last_sec = sec;
        }
        if (left_ms() <= 0 && !G.over) {       /* time's up */
            Uint32 end = (Uint32)G.D.secs * 1000;
            df_blow(&G);
            clk.stop = 1;
            boom_at = 0;
            boom_t = now_ms - (clk.ms - end);   /* (as the time ran out: not at the frame that saw it) */
            clk.ms = end;
            nwv = 0;
        }
    }
    if (G.over == DF_LOST && boom_t && since(boom_t) >= 0 && !boomed) {   /* (its sound as it blows, once) */
        boomed = 1;
        boom_sound();
    }
    shake();
    df_scene S;
    scene(&S);
    look()->board(&S);
    hint_mark();
    explosion();
    draw_tools();
    if (picking) draw_picker();
    if (animating()) ui_animate();
    shx = shy = 0;
}

/* ---- the pointer --------------------------------------------------------------------------------------------- */
static void press(float x, float y)
{
    now_ms = ui_ms();
    int t = ui_tool_hit(x, y);
    if (t == T_SKIN) {                          /* the looks' picker, open or shut */
        pick(!picking);
        ui_sound(SND_TAP);
        ui_animate();
        return;
    }
    if (picking) {                              /* a card: that look, kept; elsewhere: the picker goes */
        int k = t >= 0 ? -1 : card_hit(x, y);
        if (k >= 0) skin_set(k, 1);
        pick(0);
        ui_sound(SND_TAP);
        ui_animate();
        if (t < 0) return;
    }
    if (t == T_RESET) {
        if (!G.nh && !G.over && !G.ticks && !G.hinted) { ui_sound(SND_DENY); return; }   /* (nothing to start
                                                 * again; its time alone can have lost it) */
        ui_sound(SND_TAP);
        restart();
        return;
    }
    if (t == T_HINT) {
        if (G.over) { ui_sound(SND_DENY); return; }
        if (df_hint(&G, &hint.m)) {
            hint.on = 1;
            hint.t = now_ms;
            G.hinted = 1;
            deny_reset = 0;
            ui_sound(SND_TAP);
        } else {
            deny_reset = now_ms | 1;
            ui_sound(SND_DENY);
        }
        ui_animate();
        return;
    }
    if (G.over == DF_LOST) {                    /* blown: a tap on the board, once it settled, starts again */
        if (blown() && now_ms - boom_t > BOOM_MS) {
            ui_sound(SND_TAP);
            restart();
        }
        return;
    }
    if (G.over) return;
    df_scene S;
    scene(&S);
    int best = -1, kind = 0;
    float bd = 1e9f;
    for (int k = 0; k < G.D.nsw; k++) {          /* a switch: its box, a little slack round it */
        box b = dfs_part_box(&S, G.D.sw[k]);
        float dx = fmaxf(0, fmaxf(b.x - x, x - b.x - b.w)), dy = fmaxf(0, fmaxf(b.y - y, y - b.y - b.h));
        float d = hypotf(dx, dy);
        if (d < bd) { bd = d; best = k; kind = DF_MFLIP; }
    }
    for (int k = 0; k < G.D.ncut; k++)          /* a cable: near its arc */
        for (int i = 0; i <= 24; i++) {
            float px, py;
            dfs_cable(&S, k, i / 24.0f, &px, &py);
            float d = hypotf(x - px, y - py) - 0.15f * cell;
            if (d < bd) { bd = d; best = k; kind = DF_MCUT; }
        }
    if (best < 0 || bd > 0.45f * cell) return;
    if (kind == DF_MCUT && (G.s.cut >> best & 1)) { ui_sound(SND_DENY); return; }
    do_move((df_move){(uint8_t)kind, (uint8_t)best});
}

static void motion(float x, float y) { (void)x; (void)y; }
static void release(float x, float y) { (void)x; (void)y; }

/* ---- the bar: the moves, the par (the level stays on the level screen: here it read as a count) ------------------ */
static void bar(int player, box b)
{
    (void)player;
    float u = ui.unit, cy = b.y + b.h / 2;
    int sz = (int)(0.6f * u);
    if (made_bar != sz) {                       /* the par's flag (the house's: the fewest moves) */
        made_bar = sz;
        uint8_t *bf = calloc((size_t)sz * sz, 4);
        if (bf) {
            art_icon(ICON_PAR, sz, bf);
            ui_free(&t_bar_par);
            t_bar_par = ui_tex(sz, sz, bf);
            free(bf);
        }
    }
    float x = b.x;
    float dh = 0.46f * u, mw = ui_number_w(G.nh, dh), pw_ = ui_number_w(G.par, dh), s = 0.6f * u, gap = 0.12f * u;
    float need = mw + 0.4f * u + s + gap + pw_, room = b.x + b.w - x;
    float k = need > room ? fmaxf(0.55f, room / need) : 1;
    dh *= k, mw *= k, pw_ *= k, s *= k, gap *= k;
    ui_number(x + mw / 2, cy, dh, G.nh, 1);
    float px = fmaxf(x + mw + 0.4f * u * k + s + gap, b.x + b.w - pw_);
    if (t_bar_par && ui_ink_dark()) SDL_SetTextureColorMod(t_bar_par, 48, 43, 35);   /* inked on a light bar */
    if (t_bar_par) ui_put(t_bar_par, px - gap - s, cy - s / 2, s, s);
    if (t_bar_par) SDL_SetTextureColorMod(t_bar_par, 255, 255, 255);
    ui_number(px + pw_ / 2, cy, dh, G.par, 1);
}

/* ---- a level's tile ---------------------------------------------------------------------------------------------- */
/* the board at the start as the paper look draws it, simplified: the module a dark panel with its red display and its
 * LEDs; the traces of each layer in its ink (the ones carrying 1 gold); the parts' shapes without their names; a switch
 * a slot with its cap (gold when on) */
static void level_thumb(int level, int size, uint8_t *rgba)
{
    static const uint8_t PAPER[3] = {246, 240, 226}, INKS[3] = {54, 48, 46},
                         LAYER[2][3] = {{210, 74, 42}, {112, 132, 178}},
                         ON[3] = {240, 172, 26}, PANEL[3] = {58, 60, 66}, SCREEN[3] = {60, 8, 8},
                         DIGIT[3] = {255, 60, 44},
                         GATE[3] = {255, 250, 238}, GATE_ON[3] = {255, 226, 120},
                         CAPS[2][3] = {{70, 66, 64}, {255, 206, 60}};
    static df_game T;
    if (!df_open(&T, level)) return;
    const df_level *L = &T.D;
    float m = 0.6f, c = size / (fmaxf(L->w, L->h) + 2 * m), x0 = (size - L->w * c) / 2, y0 = (size - L->h * c) / 2;
    float t = fmaxf(0.9f, 0.13f * c);           /* half a trace's width */
    int l0 = (int)lroundf(x0 - m * c), l1 = size - l0, h0 = (int)lroundf(y0 - m * c), h1 = size - h0;
    l0 = l0 < 0 ? 0 : l0, h0 = h0 < 0 ? 0 : h0, l1 = l1 > size ? size : l1, h1 = h1 > size ? size : h1;
    int rim = (int)fmaxf(2, 0.02f * size);
    for (int y = h0; y < h1; y++)               /* the paper, in a rim of red (the explosive under the board) */
        for (int x = l0; x < l1; x++) {
            int in = x >= l0 + rim && x < l1 - rim && y >= h0 + rim && y < h1 - rim;
            uint8_t *q = rgba + 4 * ((size_t)y * size + x);
            memcpy(q, in ? PAPER : RED, 3);
            q[3] = 255;
        }
    for (int l = L->layers - 1; l >= 0; l--)    /* the traces: the bottom layer's first */
        for (int y = 0; y < L->h; y++)
            for (int x = 0; x < L->w; x++) {
                int k = L->mask[y][x][l], net = L->net[y][x][l];
                float cx = x0 + (x + 0.5f) * c, cy = y0 + (y + 0.5f) * c;
                const uint8_t *ink = net != DF_NONE && T.v.net[net] ? ON : LAYER[l];
                for (int d = 0; d < 8; d++)     /* (to the edge of its cell: the neighbour's goes on from there) */
                    if (k >> d & 1)
                        pzk_stroke(rgba, size, size, cx, cy, cx + 0.5f * df_dx[d] * c, cy + 0.5f * df_dy[d] * c, t, ink,
                                   1);
            }
    for (int k = 0; k < L->ncut; k++) {         /* the cables, over the board from pad to pad */
        const df_cablegeo *g = &L->cg[k];
        float ax = x0 + (g->ax + 0.5f) * c, ay = y0 + (g->ay + 0.5f) * c, bx = x0 + (g->bx + 0.5f) * c,
              by = y0 + (g->by + 0.5f) * c;
        pzk_stroke(rgba, size, size, ax, ay, bx, by, 1.5f * t, CABLE[1 + k % 2], 1);
        pzk_ball(rgba, size, size, ax, ay, 2.4f * t, INKS, 1, 0);
        pzk_ball(rgba, size, size, bx, by, 2.4f * t, INKS, 1, 0);
    }
    uint8_t *b = calloc((size_t)size * size, 4);
    for (int i = 0; i < L->nparts && b; i++) {
        const df_part *p = &L->p[i];
        float px = x0 + p->x * c, py = y0 + p->y * c, w = p->w * c, h = p->h * c, cx = px + w / 2, cy = py + h / 2;
        int iw = (int)w, ih = (int)h;
        if (p->role == DF_MODULE) {
            puz_ink_rect(rgba, size, size, px - 0.3f * c, py - 0.3f * c, px + w + 0.3f * c, py + h - 0.2f * c, PANEL,
                         1);
            puz_ink_rect(rgba, size, size, px + 0.14f * w, py + 0.1f * h, px + 0.56f * w, py + 0.76f * h, SCREEN, 1);
            for (int k = 0; k < 3; k++)         /* (the digits: three red bars) */
                puz_ink_rect(rgba, size, size, px + (0.2f + 0.12f * k) * w, py + 0.22f * h,
                             px + (0.27f + 0.12f * k) * w,
                             py + 0.64f * h, DIGIT, 1);
            continue;
        }
        if (p->role == DF_DET) {
            pzk_ball(rgba, size, size, cx, cy, 0.7f * c, RED, 1, 0.4f);
            continue;
        }
        if (iw < 3 || ih < 3) continue;
        if (p->role == DF_GATE) {               /* (its output up, as most stand: the shape tells the gate) */
            gate_fill = T.v.out[i] ? GATE_ON : GATE;
            gate_ink = INKS;
            paint_gate(p->kind, 0, iw, ih, t, 0, b);
            gate_fill = gate_ink = NULL;
            art_blend(rgba, size, size, b, iw, ih, (int)px, (int)py);
        } else if (p->role == DF_SW) {
            int on = T.s.sw >> p->idx & 1;
            float q = fminf(w, 0.6f * h) / 2, r = h / 2;
            puz_ink_rect(rgba, size, size, cx - q, cy - r, cx + q, cy + r, INKS, 1);
            puz_ink_rect(rgba, size, size, cx - q + 1, cy - r + 1, cx + q - 1, cy + r - 1, PAPER, 1);
            puz_ink_rect(rgba, size, size, cx - q + 1, on ? cy - r + 1 : cy, cx + q - 1, on ? cy : cy + r - 1, CAPS[on],
                         1);
        } else {                                /* the battery (a plus), a flip-flop, a capacitor, the timer */
            if (p->role == DF_BATTERY) paint_battery(iw, ih, b);
            else if (p->role == DF_FLIP) paint_flip(T.v.out[i], iw, ih, b);
            else if (p->role == DF_CAP) paint_cap(iw, ih, b);
            else paint_timer_plate(iw, ih, b);
            art_blend(rgba, size, size, b, iw, ih, (int)px, (int)py);
        }
    }
    free(b);
}

static const game defuse_game = {
    .id = "defuse", .order = 371, .variants = DF_RANDOM,
    .thumb = thumb, .token = token, .start = start, .layout = layout, .draw = draw,
    .press = press, .motion = motion, .release = release, .undo = undo, .turn = turn, .status = status,
    .bar = bar, .script = script, .busy = busy, .players = 1u << 1,
    .levels = DF_LEVELS, .chapters = DF_CHAPTERS, .chapter_of = chapter_of, .chapter_icon = paint_emblem,
    .level_thumb = level_thumb, .level_stars = level_stars, .start_random = start_random, .score = score, .par = par,
    .fill = 1, .tools = TOOLS, .stamp = stamp,
};
REGISTER_GAME(defuse_game)
