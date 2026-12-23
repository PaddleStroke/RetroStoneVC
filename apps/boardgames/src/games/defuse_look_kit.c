/*
 * Defuse the Bomb's looks, their shared drawing (defuse_look.h: dfl_style). A look gives its colours and paints its
 * board's surface; this draws the rest the same way for all, so every look reads the same:
 * - the traces inked as Trace Route's paper look inks them: each layer's strokes from cell to cell, round at their
 *   ends and joints, the rim a shade darker than the middle; the bottom layer fainter, and broken round the top one's
 *   traces where they cross (a gap of the board between); a trace carrying 1 shows a bright core and a halo (bright
 *   against dark: never the colour alone), the change running along it cell by cell; the junctions a blob of ink;
 *   square pads where a trace meets a part, round vias where it changes layer (their drills and rings). The geometry is
 *   painted once into coverage pictures (each pixel's trace and the cell it belongs to); each frame only the cells'
 *   values pick the colours (a picture made again when one changes);
 * - the parts: a board's real parts (chips in their packages, the gate's symbol printed on them, a slide switch in its
 *   steel frame, a coin cell in its holder, an electrolytic can) or a drawing's (the symbols in fine ink, a footprint's
 *   faint outline round the part and its pads); either way each pin's leg runs from the body onto its square pad
 *   (never a via's ring); the switches' knob up and bright: on; the capacitors' charge a gauge of dots;
 * - the countdown module: its display, POWER's round LED right beside it, A's and B's square LEDs together in their
 *   bezel with a small tick (lit: bright with a halo; out: dark); their traces run straight in to the LEDs' legs;
 *   disarmed, it all dies: display and LEDs dark;
 * - DETONATE: no LED; the board strapped on three big sticks of explosive (their tops above it, their rounded lower
 *   ends below), their fuses looping over to one screw terminal on the board, the module wired to it too: DETONATE's trace
 *   ends there;
 * - the cables arching over it all with their metal ends.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "art.h"
#include "games/defuse_look.h"
#include "games/pzkit.h"

static const uint8_t HOT[3] = {255, 246, 200}, BLACK[3] = {0, 0, 0}, STEEL[3] = {176, 182, 192},
                     DARKSTEEL[3] = {70, 74, 82}, WHITE[3] = {255, 255, 255};

/* sizes, a part of a cell (Trace Route's paper look's) */
#define TRACE_W 0.30f                           /* a trace */
#define CORE_W 0.38f                            /* its lit core, of its width */
#define GLOW_R 0.62f                            /* its halo's reach */
#define GAP_W 0.13f                             /* the bottom layer's gap round a top trace */
#define PAD_R 0.34f                             /* a through-hole pad's copper */
#define DRILL_R 0.13f
#define VIA_R 0.24f
#define VIA_DRILL 0.10f
#define BLOB 1.55f                              /* a junction's blob, of a trace's width */
#define SQ_H 0.3f                               /* a part's pad: a rounded square's half side */

/* ---- shapes ------------------------------------------------------------------------------------------------------ */
static void rr(float x, float y, float w, float h, float r, const uint8_t c[3], uint8_t a)   /* a rounded box */
{
    r = fminf(r, 0.5f * fminf(w, h));
    ui_fill(x + r, y, w - 2 * r, h, c[0], c[1], c[2], a);
    ui_fill(x, y + r, r, h - 2 * r, c[0], c[1], c[2], a);
    ui_fill(x + w - r, y + r, r, h - 2 * r, c[0], c[1], c[2], a);
    if (r < 1) return;
    dfk_disc(x + r, y + r, 2 * r, c, a);
    dfk_disc(x + w - r, y + r, 2 * r, c, a);
    dfk_disc(x + r, y + h - r, 2 * r, c, a);
    dfk_disc(x + w - r, y + h - r, 2 * r, c, a);
}

/* a box's outline, lw wide */
static void outline(float x, float y, float w, float h, float lw, const uint8_t c[3], uint8_t a)
{
    ui_fill(x, y, w, lw, c[0], c[1], c[2], a);
    ui_fill(x, y + h - lw, w, lw, c[0], c[1], c[2], a);
    ui_fill(x, y + lw, lw, h - 2 * lw, c[0], c[1], c[2], a);
    ui_fill(x + w - lw, y + lw, lw, h - 2 * lw, c[0], c[1], c[2], a);
}

static void mix(uint8_t o[3], const uint8_t a[3], const uint8_t b[3], float t)
{
    for (int i = 0; i < 3; i++) o[i] = (uint8_t)(a[i] + (b[i] - a[i]) * t);
}

void dfl_frame(box b, float w, const uint8_t rgb[3])
{
    outline(b.x, b.y, b.w, b.h, w, rgb, 255);
}

void dfl_screw(float cx, float cy, float d)
{
    dfk_disc(cx + 0.06f * d, cy + 0.1f * d, d, BLACK, 90);
    dfk_disc(cx, cy, d, DARKSTEEL, 255);
    dfk_disc(cx, cy, 0.84f * d, STEEL, 255);
    dfk_line(cx - 0.3f * d, cy - 0.3f * d, cx + 0.3f * d, cy + 0.3f * d, fmaxf(1, 0.12f * d), DARKSTEEL, 255);
}

void dfl_grid(box b, float step, float w, const uint8_t rgb[3], uint8_t a, int dots)
{
    if (step < 3) return;
    if (dots) {
        for (float y = b.y + step / 2; y < b.y + b.h; y += step)
            for (float x = b.x + step / 2; x < b.x + b.w; x += step) ui_fill(x - w / 2, y - w / 2, w, w, rgb[0], rgb[1], rgb[2], a);
        return;
    }
    for (float x = b.x; x < b.x + b.w; x += step) ui_fill(x, b.y, w, b.h, rgb[0], rgb[1], rgb[2], a);
    for (float y = b.y; y < b.y + b.h; y += step) ui_fill(b.x, y, b.w, w, rgb[0], rgb[1], rgb[2], a);
}

void dfl_cross(float cx, float cy, float d, float w, const uint8_t rgb[3])
{
    dfk_line(cx - d / 2, cy, cx + d / 2, cy, w, rgb, 255);
    dfk_line(cx, cy - d / 2, cx, cy + d / 2, w, rgb, 255);
}

/* ---- the ink: each layer's coverage, painted once for a board at a size ------------------------------------------
 * cov: the trace's ink (0..255), inner: the same thinner by its rim (the shading), core: its lit core, halo: its lit
 * halo; own, hown: the cell (layer * DF_H * DF_W + y * DF_W + x) each pixel's ink and halo belong to. The top layer
 * holds the pads and vias too (through-hole: on top of all); the bottom one is cut by the top one's gaps. */
typedef struct {
    uint32_t key;                               /* the board, the cell's size, the origin's fraction */
    int W, H;                                   /* the pictures' size */
    float ox, oy;                               /* their top left on the screen, less the origin (x0, y0) */
    uint8_t *cov[2], *inner[2], *core[2], *halo[2];
    uint16_t *own[2], *hown[2];
    uint8_t *rgba;
    SDL_Texture *t[2], *rings;
    uint32_t made[2];                           /* each layer's picture: the key of the values it shows */
} inkset;
static inkset INK[2];                           /* (the board in play, the picker's small ones) */
static int ink_next;

static uint32_t hashb(uint32_t h, const void *p, size_t n)
{
    const uint8_t *b = p;
    while (n--) { h ^= *b++; h *= 16777619u; }
    return h;
}

/* a stroke into a coverage (max), its pixels' cell; soft: a halo's falloff (0: a hard edge) */
static void stroke(uint8_t *m, uint16_t *own, int W, int H, float ax, float ay, float bx, float by, float r, int soft,
                   uint16_t id)
{
    int x0 = (int)fmaxf(0, fminf(ax, bx) - r - 2), x1 = (int)fminf(W - 1, fmaxf(ax, bx) + r + 2);
    int y0 = (int)fmaxf(0, fminf(ay, by) - r - 2), y1 = (int)fminf(H - 1, fmaxf(ay, by) + r + 2);
    for (int y = y0; y <= y1; y++)
        for (int x = x0; x <= x1; x++) {
            float d = pzk_seg_dist(x + 0.5f, y + 0.5f, ax, ay, bx, by), c;
            if (soft) { c = clampf(1 - d / r, 0, 1); c *= c; }
            else c = clampf(r - d + 0.5f, 0, 1);
            uint8_t v = (uint8_t)(255 * c);
            int i = y * W + x;
            if (v > m[i]) { m[i] = v; if (own) own[i] = id; }
        }
}

/* a rounded square's coverage at (px, py): half side h, corners rad */
static float rsq(float px, float py, float cx, float cy, float h, float rad)
{
    float dx = fabsf(px - cx) - (h - rad), dy = fabsf(py - cy) - (h - rad);
    float out = hypotf(fmaxf(dx, 0), fmaxf(dy, 0)) + fminf(fmaxf(dx, dy), 0) - rad;
    return clampf(0.5f - out, 0, 1);
}

/* a part's pad: a rounded square into a coverage (max), its pixels' cell */
static void square(uint8_t *m, uint16_t *own, int W, int H, float cx, float cy, float h, float rad, uint16_t id)
{
    for (int y = (int)fmaxf(0, cy - h - 2); y < H && y <= cy + h + 2; y++)
        for (int x = (int)fmaxf(0, cx - h - 2); x < W && x <= cx + h + 2; x++) {
            uint8_t v = (uint8_t)(255 * rsq(x + 0.5f, y + 0.5f, cx, cy, h, rad));
            if (v > m[y * W + x]) { m[y * W + x] = v; if (own) own[y * W + x] = id; }
        }
}

/* its outline, lw wide, into a picture */
static void square_line(uint8_t *o, int W, int H, float cx, float cy, float h, float rad, float lw, float a)
{
    static const uint8_t W3[3] = {255, 255, 255};
    for (int y = (int)fmaxf(0, cy - h - lw - 2); y < H && y <= cy + h + lw + 2; y++)
        for (int x = (int)fmaxf(0, cx - h - lw - 2); x < W && x <= cx + h + lw + 2; x++) {
            float c = rsq(x + 0.5f, y + 0.5f, cx, cy, h + lw / 2, rad + lw / 2) -
                      rsq(x + 0.5f, y + 0.5f, cx, cy, h - lw / 2, fmaxf(0, rad - lw / 2));
            if (c > 0) pzk_over(o + 4 * (y * W + x), W3, a * c);
        }
}

static void cut_disc(uint8_t *m, int W, int H, float cx, float cy, float r)
{
    for (int y = (int)fmaxf(0, cy - r - 2); y < H && y <= cy + r + 2; y++)
        for (int x = (int)fmaxf(0, cx - r - 2); x < W && x <= cx + r + 2; x++) {
            float c = clampf(r - hypotf(x + 0.5f - cx, y + 0.5f - cy) + 0.5f, 0, 1);
            m[y * W + x] = (uint8_t)(m[y * W + x] * (1 - c));
        }
}

static int pin_cell(const df_level *D, int x, int y)
{
    for (int k = 0; k < D->npins; k++)
        if (D->pin[k].x == x && D->pin[k].y == y) return k;
    return -1;
}

static void ink_free(inkset *k)
{
    for (int l = 0; l < 2; l++) {
        free(k->cov[l]); free(k->inner[l]); free(k->core[l]); free(k->halo[l]); free(k->own[l]); free(k->hown[l]);
        k->cov[l] = k->inner[l] = k->core[l] = k->halo[l] = NULL;
        k->own[l] = k->hown[l] = NULL;
        if (k->t[l]) SDL_DestroyTexture(k->t[l]);
        k->t[l] = NULL;
    }
    free(k->rgba);
    k->rgba = NULL;
    ui_free(&k->rings);
    k->key = 0;
}

static void ink_build(inkset *k, const df_scene *s, uint32_t key)
{
    const df_level *D = s->D;
    float c = s->cell, fx = s->x0 - floorf(s->x0), fy = s->y0 - floorf(s->y0);
    int pad = (int)ceilf(0.9f * c);
    ink_free(k);
    k->key = key;
    k->W = (int)ceilf(D->w * c) + 2 * pad;
    k->H = (int)ceilf(D->h * c) + 2 * pad;
    k->ox = -pad - fx;                          /* (the picture at floor(x0) - pad) */
    k->oy = -pad - fy;
    size_t n = (size_t)k->W * k->H;
    for (int l = 0; l < D->layers; l++) {
        k->cov[l] = calloc(n, 1), k->inner[l] = calloc(n, 1), k->core[l] = calloc(n, 1), k->halo[l] = calloc(n, 1);
        k->own[l] = calloc(n, 2), k->hown[l] = calloc(n, 2);
        if (!k->cov[l] || !k->inner[l] || !k->core[l] || !k->halo[l] || !k->own[l] || !k->hown[l]) { ink_free(k); return; }
    }
    k->rgba = malloc(n * 4);
    uint8_t *cut = D->layers == 2 ? calloc(n, 1) : NULL, *rings = calloc(n * 4, 1);
    if (!k->rgba || !rings || (D->layers == 2 && !cut)) { free(cut); free(rings); ink_free(k); return; }
    float r = 0.5f * TRACE_W * c, rim = fmaxf(0.8f, 0.05f * c), px0 = pad + fx + 0.5f * c, py0 = pad + fy + 0.5f * c;
    for (int l = D->layers - 1; l >= 0; l--)    /* (the top's gaps first: the bottom one is cut by them) */
        for (int y = 0; y < D->h; y++)
            for (int x = 0; x < D->w; x++) {
                unsigned m = D->mask[y][x][l];
                if (!m) continue;
                uint16_t id = (uint16_t)((l * DF_H + y) * DF_W + x);
                float ax = px0 + x * c, ay = py0 + y * c;
                for (int d = 0; d < 8; d++) {
                    if (!(m >> d & 1)) continue;
                    int nx = x + df_dx[d], ny = y + df_dy[d];
                    if (nx >= 0 && ny >= 0 && nx < D->w && ny < D->h && !D->mask[ny][nx][l] && D->map[0][ny][nx] != 'M')
                        continue;               /* (a pin: its pad; the module's: the trace runs into it, to its LED) */
                    float bx = ax + 0.5f * df_dx[d] * c, by = ay + 0.5f * df_dy[d] * c;
                    stroke(k->cov[l], k->own[l], k->W, k->H, ax, ay, bx, by, r, 0, id);
                    stroke(k->inner[l], NULL, k->W, k->H, ax, ay, bx, by, fmaxf(0.5f, r - rim), 0, id);
                    stroke(k->core[l], NULL, k->W, k->H, ax, ay, bx, by, CORE_W * r, 0, id);
                    stroke(k->halo[l], k->hown[l], k->W, k->H, ax, ay, bx, by, GLOW_R * c, 1, id);
                    if (l == 0 && cut) stroke(cut, NULL, k->W, k->H, ax, ay, bx, by, r + GAP_W * c, 0, id);
                }
                if (D->map[l][y][x] == '*') {    /* a junction's blob */
                    stroke(k->cov[l], k->own[l], k->W, k->H, ax, ay, ax, ay, BLOB * r, 0, id);
                    stroke(k->inner[l], NULL, k->W, k->H, ax, ay, ax, ay, BLOB * r - rim, 0, id);
                }
            }
    if (cut)                                    /* the bottom broken round the top's traces */
        for (size_t i = 0; i < n; i++) {
            int keep = 255 - cut[i];
            k->cov[1][i] = (uint8_t)(k->cov[1][i] * keep / 255);
            k->inner[1][i] = (uint8_t)(k->inner[1][i] * keep / 255);
            k->core[1][i] = (uint8_t)(k->core[1][i] * keep / 255);
        }
    free(cut);
    /* the pads (on the top, their cell's layer's value), the vias, the cables' pads, the detonator's; their rings */
    static const uint8_t W3[3] = {255, 255, 255};
    float lw = fmaxf(1.0f, 0.055f * c);
    for (int y = 0; y < D->h; y++)
        for (int x = 0; x < D->w; x++) {
            int pk = pin_cell(D, x, y), hole = D->via[y][x] || D->map[0][y][x] == '!' || D->map[D->layers - 1][y][x] == '!' ||
                (D->map[0][y][x] >= '1' && D->map[0][y][x] <= '9') ||
                (D->map[D->layers - 1][y][x] >= '1' && D->map[D->layers - 1][y][x] <= '9');
            if ((pk < 0 && !hole) || (pk >= 0 && D->pin[pk].part == D->module)) continue;
            int l = pk >= 0 ? D->pin[pk].layer : D->mask[y][x][0] ? 0 : 1;
            uint16_t id = (uint16_t)((l * DF_H + y) * DF_W + x);
            float ax = px0 + x * c, ay = py0 + y * c, pr = D->via[y][x] ? VIA_R * c : PAD_R * c,
                  dr = D->via[y][x] ? VIA_DRILL * c : DRILL_R * c;
            if (pk >= 0) {                      /* a part's pin: a square pad, its leg soldered on it (no drill: never
                                                 * a via's ring) */
                float h = SQ_H * c, rad = 0.07f * c;
                square(k->cov[0], k->own[0], k->W, k->H, ax, ay, h, rad, id);
                square(k->inner[0], NULL, k->W, k->H, ax, ay, h - rim, fmaxf(0, rad - rim), id);
                square(k->core[0], NULL, k->W, k->H, ax, ay, h - 1.6f * rim, fmaxf(0, rad - rim), id);
                stroke(k->halo[0], k->hown[0], k->W, k->H, ax, ay, ax, ay, GLOW_R * c * 1.15f, 1, id);
                square_line(rings, k->W, k->H, ax, ay, h, rad, lw, 0.9f);
                continue;
            }
            stroke(k->cov[0], k->own[0], k->W, k->H, ax, ay, ax, ay, pr, 0, id);
            stroke(k->inner[0], NULL, k->W, k->H, ax, ay, ax, ay, pr - rim, 0, id);
            stroke(k->core[0], NULL, k->W, k->H, ax, ay, ax, ay, pr - 1.6f * rim, 0, id);
            stroke(k->halo[0], k->hown[0], k->W, k->H, ax, ay, ax, ay, GLOW_R * c * 1.15f, 1, id);
            cut_disc(k->cov[0], k->W, k->H, ax, ay, dr);
            cut_disc(k->inner[0], k->W, k->H, ax, ay, dr);
            cut_disc(k->core[0], k->W, k->H, ax, ay, dr + rim);
            pzk_arc(rings, k->W, k->H, ax, ay, fmaxf(0, pr - lw / 2), pr + lw / 2, 0, 360, W3, 0.9f);
            pzk_arc(rings, k->W, k->H, ax, ay, fmaxf(0, dr - lw * 0.42f), dr + lw * 0.42f, 0, 360, W3, 0.9f);
        }
    k->rings = ui_tex(k->W, k->H, rings);
    free(rings);
    for (int l = 0; l < D->layers; l++) {
        k->t[l] = SDL_CreateTexture(ui.r, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STREAMING, k->W, k->H);
        if (k->t[l]) SDL_SetTextureBlendMode(k->t[l], SDL_BLENDMODE_BLEND);
        k->made[l] = 0;
    }
}

/* layer l's picture for the values shown now (made again when they change) */
static void ink_compose(inkset *k, const df_scene *s, const dfl_style *st, int l, const uint8_t *lit, uint32_t key)
{
    if (!k->t[l] || k->made[l] == key) return;
    k->made[l] = key;
    size_t n = (size_t)k->W * k->H;
    const uint8_t *ink = st->layer[l];
    float la = l ? st->bottom_a : 1, rimk = st->rim;
    for (size_t i = 0; i < n; i++) {
        uint8_t *o = k->rgba + 4 * i;
        float a = 0, col[3] = {0, 0, 0};
        uint8_t h = k->halo[l][i], cv = k->cov[l][i];
        if (h && lit[k->hown[l][i]]) {
            a = st->glow_a * h / 255.0f;
            for (int j = 0; j < 3; j++) col[j] = st->glow[j];
        }
        if (cv) {
            float t = cv / 255.0f, sh = 1 - rimk * (1 - k->inner[l][i] / 255.0f), c3[3];
            for (int j = 0; j < 3; j++) c3[j] = ink[j] * sh;
            if (k->core[l][i] && lit[k->own[l][i]]) {
                float q = k->core[l][i] / 255.0f;
                for (int j = 0; j < 3; j++) c3[j] += (st->core[j] - c3[j]) * q;
            }
            float na = t + a * (1 - t);
            for (int j = 0; j < 3; j++) col[j] = na > 0 ? (c3[j] * t + col[j] * a * (1 - t)) / na : 0;
            a = na;
        }
        o[0] = (uint8_t)clampf(col[0], 0, 255);
        o[1] = (uint8_t)clampf(col[1], 0, 255);
        o[2] = (uint8_t)clampf(col[2], 0, 255);
        o[3] = (uint8_t)(255 * clampf(a * la, 0, 1));
    }
    (void)s;
    SDL_UpdateTexture(k->t[l], NULL, k->rgba, k->W * 4);
}

static void traces(const df_scene *s, const dfl_style *st)
{
    const df_level *D = s->D;
    float c = s->cell;
    if (c < 2) return;
    float fx = s->x0 - floorf(s->x0), fy = s->y0 - floorf(s->y0);
    uint32_t key = hashb(2166136261u, D->mask, sizeof D->mask);
    key = hashb(key, D->via, sizeof D->via);
    key = hashb(key, D->map, sizeof D->map);
    key = hashb(key, &c, sizeof c);
    int q[2] = {(int)(fx * 8), (int)(fy * 8)};
    key = hashb(key, q, sizeof q) | 1;
    inkset *k = NULL;
    for (int i = 0; i < 2 && !k; i++)
        if (INK[i].key == key) k = &INK[i];
    if (!k) {
        k = &INK[ink_next];
        ink_next ^= 1;
        ink_build(k, s, key);
    }
    if (!k->rgba) return;
    static uint8_t lit[2 * DF_H * DF_W];
    memset(lit, 0, sizeof lit);
    for (int l = 0; l < D->layers; l++)
        for (int y = 0; y < D->h; y++)
            for (int x = 0; x < D->w; x++)
                if (D->mask[y][x][l]) lit[(l * DF_H + y) * DF_W + x] = (uint8_t)dfs_lit(s, x, y, l);
    uint32_t vk = hashb(hashb(2166136261u, lit, sizeof lit), &st, sizeof st);
    float X = floorf(s->x0) + k->ox + fx, Y = floorf(s->y0) + k->oy + fy;
    for (int l = D->layers - 1; l >= 0; l--) {
        ink_compose(k, s, st, l, lit, vk);
        if (k->t[l]) ui_put(k->t[l], X, Y, (float)k->W, (float)k->H);
    }
    if (k->rings) {
        SDL_SetTextureColorMod(k->rings, st->ring[0], st->ring[1], st->ring[2]);
        SDL_SetTextureAlphaMod(k->rings, (Uint8)(255 * st->ring_a));
        ui_put(k->rings, X, Y, (float)k->W, (float)k->H);
        SDL_SetTextureAlphaMod(k->rings, 255);
        SDL_SetTextureColorMod(k->rings, 255, 255, 255);
    }
    for (int y = 0; y < D->h; y++)              /* the heads of the changes running */
        for (int x = 0; x < D->w; x++)
            for (int l = 0; l < D->layers; l++) {
                int net = D->net[y][x][l];
                if (net == DF_NONE) continue;
                float f = dfs_front(s, net);
                if (f < 0 || fabsf(dfs_dist(s, x, y, l) - f) > 0.5f) continue;
                float cx, cy;
                dfs_center(s, x, y, &cx, &cy);
                dfk_glow(cx, cy, 1.8f * c, 0.6f, HOT);
                dfk_disc(cx, cy, 0.42f * c, HOT, 255);
                ui_animate();
            }
}

/* ---- the parts ----------------------------------------------------------------------------------------------- */
static void out_mark(box b, int side, int lit, float c, const dfl_style *st)
{
    float cx = b.x + b.w / 2, cy = b.y + b.h / 2, r = 0.13f * c;
    float ux = (float)df_dx[side], uy = (float)df_dy[side];
    float tx = cx + ux * (b.w / 2 - 0.16f * c), ty = cy + uy * (b.h / 2 - 0.16f * c);
    const uint8_t *col = lit ? st->core : st->gate_ink;
    for (int k = 0; k < 6; k++) {
        float f = k / 5.0f, w = 2 * r * (1 - f);
        float x = tx - ux * r * (1 - f), y = ty - uy * r * (1 - f);
        dfk_line(x - uy * w / 2, y + ux * w / 2, x + uy * w / 2, y - ux * w / 2, fmaxf(1.5f, 0.45f * r), col, 255);
    }
}

/* each pin's leg: from its pad's middle into the part's body (a chip's tinned lead, a drawing's line of ink); drawn
 * before the body, which hides its end */
static void legs(const df_scene *s, const dfl_style *st, int i, float reach)
{
    const df_level *D = s->D;
    float c = s->cell;
    for (int k = 0; k < D->npins; k++) {
        const df_pin *q = &D->pin[k];
        if (q->part != i) continue;
        float px, py;
        dfs_center(s, q->x, q->y, &px, &py);
        float ex = px + df_dx[q->way] * (0.5f + reach) * c, ey = py + df_dy[q->way] * (0.5f + reach) * c;
        if (st->schematic) {
            dfk_line(px, py, ex, ey, fmaxf(1.5f, 0.07f * c), st->ink, 235);
            continue;
        }
        float w = 0.24f * c;
        dfk_line(px, py, ex, ey, w + 2, DARKSTEEL, 255);
        dfk_line(px, py, ex, ey, w, STEEL, 255);
        dfk_line(px - 0.06f * c * df_dy[q->way], py - 0.06f * c * df_dx[q->way], ex - 0.06f * c * df_dy[q->way],
                 ey - 0.06f * c * df_dx[q->way], fmaxf(1, 0.05f * c), WHITE, 120);   /* (its shine) */
    }
}

/* a chip's package (a board's look): a moulded body, its edge bevelled, the notch and pin 1's dot at its left */
static void package(box b, const dfl_style *st, float c)
{
    float in = 0.14f * c, x = b.x + in, y = b.y + in, w = b.w - 2 * in, h = b.h - 2 * in, r = 0.08f * c;
    uint8_t lo[3], hi[3];
    mix(lo, st->chip, BLACK, 0.45f);
    mix(hi, st->chip, st->chip_hi, 0.45f);
    rr(x + 0.06f * c, y + 0.1f * c, w, h, r, BLACK, 90);   /* (its shadow) */
    rr(x, y, w, h, r, lo, 255);
    rr(x + 0.04f * c, y + 0.03f * c, w - 0.08f * c, h - 0.08f * c, r, st->chip, 255);
    ui_fill(x + 0.1f * c, y + 0.05f * c, w - 0.2f * c, fmaxf(1, 0.05f * c), hi[0], hi[1], hi[2], 200);
    dfk_disc(x, y + h / 2, 0.36f * c, lo, 255);      /* (the notch, at its left end) */
    dfk_disc(x + 0.22f * c, y + h - 0.22f * c, 0.12f * c, lo, 255);
}

static void slide_switch(box b, float lever, const dfl_style *st, float c)
{
    float w = fminf(b.w - 0.2f * c, 0.66f * b.h), h = b.h - 0.24f * c, x = b.x + (b.w - w) / 2, y = b.y + 0.12f * c;
    if (st->schematic) outline(x, y, w, h, fmaxf(1.2f, 0.06f * c), st->ink, 235);
    else {                                      /* (a steel frame, its plastic slot) */
        rr(x + 0.05f * c, y + 0.1f * c, w, h, 0.1f * c, BLACK, 90);
        rr(x, y, w, h, 0.1f * c, DARKSTEEL, 255);
        rr(x + 0.04f * c, y + 0.04f * c, w - 0.08f * c, h - 0.08f * c, 0.08f * c, STEEL, 255);
        rr(x + 0.1f * c, y + 0.1f * c, w - 0.2f * c, h - 0.2f * c, 0.06f * c, st->sw_body, 255);
    }
    float sw = 0.56f * w, sx = x + (w - sw) / 2, sy = y + 0.12f * h, sh = 0.76f * h;
    rr(sx, sy, sw, sh, 0.08f * c, st->schematic ? st->ink : BLACK, st->schematic ? 60 : 220);
    float kh = 0.46f * sh, ky = sy + (1 - lever) * (sh - kh);
    int on = lever > 0.5f;
    const uint8_t *col = on ? st->cap_on : st->cap_off;
    uint8_t dk[3];
    mix(dk, col, BLACK, 0.35f);
    rr(sx - 0.04f * c, ky, sw + 0.08f * c, kh, 0.08f * c, dk, 255);
    rr(sx, ky + 0.03f * c, sw, kh - 0.1f * c, 0.07f * c, col, 255);
    for (int k = 0; k < 3; k++)                 /* (the knob's ridges) */
        ui_fill(sx + 0.15f * sw, ky + (0.25f + 0.2f * k) * kh, 0.7f * sw, fmaxf(1, 0.05f * c), dk[0], dk[1], dk[2], 255);
}

static void battery(box b, const dfl_style *st, float c)
{
    float cx = b.x + b.w / 2, cy = b.y + b.h / 2, r = 0.5f * fminf(b.w, b.h) - 0.1f * c;
    if (st->schematic) {                        /* a coin cell: a ring, + */
        dfk_disc(cx, cy, 2 * r, st->ink, 235);
        dfk_disc(cx, cy, 2 * r - 2 * fmaxf(1.2f, 0.06f * c), st->bg, 255);
        dfk_disc(cx, cy, 1.55f * r, st->batt, 255);
    } else {                                    /* a coin cell in its holder */
        rr(b.x + 0.2f * c + 0.05f * c, b.y + 0.18f * c + 0.1f * c, b.w - 0.4f * c, b.h - 0.36f * c, 0.2f * c, BLACK, 90);
        rr(b.x + 0.2f * c, b.y + 0.18f * c, b.w - 0.4f * c, b.h - 0.36f * c, 0.2f * c, st->sw_body, 255);
        dfk_disc(cx, cy, 2 * r, DARKSTEEL, 255);
        dfk_disc(cx, cy, 1.88f * r, STEEL, 255);
        dfk_disc(cx - 0.2f * r, cy - 0.2f * r, 1.2f * r, WHITE, 60);
        dfk_disc(cx, cy, 1.5f * r, st->batt, 255);
    }
    float k = 0.35f * r, lw = fmaxf(2, 0.22f * k);
    dfk_line(cx - k, cy, cx + k, cy, lw, st->batt_end, 255);
    dfk_line(cx, cy - k, cx, cy + k, lw, st->batt_end, 255);
}

static void gate_sym(box b, int kind, int side, int lit, const dfl_style *st, float c)
{
    int up = side == DFD_N || side == DFD_S;
    float L = up ? b.h : b.w, A = up ? b.w : b.h;   /* along the flow, across it */
    float gw = fminf(A - 0.2f * c, 1.15f * L), gh = L - 0.16f * c;
    if (!st->schematic) gw *= 0.86f, gh *= 0.8f;    /* (printed on its package) */
    uint8_t fill[3];
    if (st->schematic) memcpy(fill, lit ? st->gate_on : st->gate_fill, 3);
    else mix(fill, st->chip, st->gate_on, lit ? 0.85f : 0);
    SDL_Texture *t = dfk_gate_pic(kind, (int)gw, (int)gh, fill, st->gate_ink);
    if (!t) return;
    double deg = side == DFD_N ? 0 : side == DFD_E ? 90 : side == DFD_S ? 180 : 270;
    ui_put_rot(t, b.x + b.w / 2, b.y + b.h / 2 + (st->schematic ? 0 : 0.02f * c), gw, gh, deg);
}

/* a drawing's footprint: one fine outline round the part and its pads (the pads sit inside it, as a chip's do) */
static void footprint(const df_scene *s, const dfl_style *st, int i)
{
    const df_level *D = s->D;
    box b = dfs_part_box(s, i);
    float c = s->cell, x0 = b.x, y0 = b.y, x1 = b.x + b.w, y1 = b.y + b.h;
    for (int k = 0; k < D->npins; k++) {
        const df_pin *q = &D->pin[k];
        if (q->part != i) continue;
        float px = s->x0 + q->x * c, py = s->y0 + q->y * c;
        x0 = fminf(x0, px), y0 = fminf(y0, py), x1 = fmaxf(x1, px + c), y1 = fmaxf(y1, py + c);
    }
    float in = 0.06f * c, lw = fmaxf(1, 0.04f * c);
    uint8_t faint[3];
    mix(faint, st->ink, st->bg, 0.45f);
    outline(x0 + in, y0 + in, x1 - x0 - 2 * in, y1 - y0 - 2 * in, lw, faint, 220);
}

static void part(const df_scene *s, const dfl_style *st, int i)
{
    const df_part *p = &s->D->p[i];
    box b = dfs_part_box(s, i);
    float c = s->cell, cx = b.x + b.w / 2, cy = b.y + b.h / 2, sq = fminf(b.w, b.h);
    int out = dfs_out(s, i);
    if (st->schematic) footprint(s, st, i);
    switch (p->role) {
    case DF_SW:
        legs(s, st, i, 0.2f);
        slide_switch(b, s->lever[p->idx], st, c);
        break;
    case DF_BATTERY:
        legs(s, st, i, 0.35f);
        battery(b, st, c);
        break;
    case DF_GATE:
        legs(s, st, i, 0.3f);
        if (!st->schematic) package(b, st, c);
        gate_sym(b, p->kind, p->side, out, st, c);
        break;
    case DF_FLIP: {                             /* a chip: its state a disc (filled: 1), two arrows (it turns over) */
        legs(s, st, i, 0.3f);
        if (st->schematic) outline(b.x + 0.12f * c, b.y + 0.12f * c, b.w - 0.24f * c, b.h - 0.24f * c,
                                   fmaxf(1.2f, 0.06f * c), st->ink, 235);
        else package(b, st, c);
        float r = 0.2f * sq;
        float qx = cx + (b.w > b.h ? 0.22f * b.w : 0), qy = cy + (b.w > b.h ? 0 : 0.22f * b.h);
        dfk_disc(qx, qy, 2 * r + 2, st->gate_ink, 255);
        dfk_disc(qx, qy, 2 * r, out ? st->core : st->schematic ? st->bg : st->chip, 255);
        float ax = b.w > b.h ? cx - 0.2f * b.w : cx, ay = b.w > b.h ? cy : cy - 0.2f * b.h, a = 0.22f * sq;
        for (int k = 0; k < 2; k++) {
            float x = ax + (k ? 0.5f : -0.5f) * a * 0.8f, dir = k ? 1.0f : -1.0f;
            dfk_line(x, ay - dir * a, x, ay + dir * a, fmaxf(1.5f, 0.07f * c), st->gate_ink, 255);
            dfk_line(x, ay + dir * a, x - 0.4f * a, ay + dir * 0.5f * a, fmaxf(1.5f, 0.07f * c), st->gate_ink, 255);
            dfk_line(x, ay + dir * a, x + 0.4f * a, ay + dir * 0.5f * a, fmaxf(1.5f, 0.07f * c), st->gate_ink, 255);
        }
        out_mark(b, p->side, out, c, st);
        break;
    }
    case DF_CAP: {                              /* an electrolytic can, its charge in steps beside it */
        legs(s, st, i, 0.3f);
        if (st->schematic) outline(b.x + 0.12f * c, b.y + 0.12f * c, b.w - 0.24f * c, b.h - 0.24f * c,
                                   fmaxf(1.2f, 0.06f * c), st->ink, 235);
        float r = 0.38f * sq;
        int n = p->num, ch = s->g->s.ch[p->idx], firing = s->firing[p->idx];
        if (firing) ch = n;
        int across = b.w > b.h;                 /* (the steps in a row along the long side) */
        float kx = across ? cx - 0.22f * b.w : cx, ky = across ? cy : cy - 0.22f * b.h;
        uint8_t rim[3], band[3];
        mix(rim, st->can, WHITE, 0.45f);
        mix(band, st->can, WHITE, 0.7f);
        if (!st->schematic) dfk_disc(kx + 0.05f * c, ky + 0.08f * c, 2 * r, BLACK, 80);
        dfk_disc(kx, ky, 2 * r, st->schematic ? st->ink : rim, 255);
        dfk_disc(kx, ky, 2 * r - 2 * fmaxf(1, 0.05f * c), st->can, 255);
        ui_fill(kx - r * 0.25f, ky - r * 0.95f, r * 0.5f, r * 0.3f, band[0], band[1], band[2], 200);   /* (- stripe) */
        dfk_line(kx - 0.4f * r, ky, kx + 0.4f * r, ky, fmaxf(2, 0.12f * r), st->gate_ink, 200);
        dfk_line(kx, ky - 0.4f * r, kx, ky + 0.4f * r, fmaxf(2, 0.12f * r), st->gate_ink, 200);
        for (int k = 0; k < n; k++) {           /* (the charge: a gauge of dots, filled as it fills) */
            float sp = 0.5f * (across ? b.w : b.h), f = n > 1 ? (float)k / (n - 1) - 0.5f : 0;
            float x = across ? cx + 0.25f * b.w + f * 0.8f * sp * 0.6f : cx + f * 0.8f * sp,
                  y = across ? cy + f * 0.8f * b.h * 0.7f : cy + 0.25f * b.h;
            float d = fminf(0.22f * c, 0.9f * b.h / fmaxf(1, n));
            if (n > 5) {                        /* (many: two rows of them, the first one filled first) */
                int row = (n + 1) / 2, in = k % row;
                float g = 0.28f * c, along = (in - (row - 1) / 2.0f) * g, side = (k < row ? -0.5f : 0.5f) * g;
                x = across ? cx + 0.25f * b.w + side : cx + along;
                y = across ? cy + along : cy + 0.25f * b.h + side;
            }
            dfk_disc(x, y, d + 2, st->gate_ink, 255);
            dfk_disc(x, y, d, k < ch ? st->core : st->schematic ? st->bg : BLACK, 255);
        }
        if (firing) { dfk_glow(kx, ky, 5 * r, 0.9f, HOT); ui_animate(); }
        else if (ch && ch == n - 1) { dfk_glow(kx, ky, 4 * r, 0.25f + 0.2f * sinf(s->ms * 0.03f), st->glow); ui_animate(); }
        break;
    }
    case DF_TIMER: {
        legs(s, st, i, 0.3f);
        if (st->schematic) outline(b.x + 0.12f * c, b.y + 0.12f * c, b.w - 0.24f * c, b.h - 0.24f * c,
                                   fmaxf(1.2f, 0.06f * c), st->ink, 235);
        else package(b, st, c);
        static const uint8_t red[3] = {255, 50, 40};
        int left = s->g->s.tmr;
        float dh = fminf(0.55f * b.h, 0.36f * b.w);
        rr(cx - 0.75f * dh * 1.2f, cy - 0.6f * dh, 1.5f * dh * 1.2f, 1.2f * dh, 0.05f * c, BLACK, 255);
        if (s->dark < 1) dfk_number(cx, cy, dh, left, 2, red, s->blown ? 0.2f : 1 - s->dark);
        out_mark(b, p->side, out, c, st);
        break;
    }
    default: break;
    }
}

/* ---- the countdown module: the display, POWER's LED beside it, A's and B's together -------------------------------- */
static void led(float cx, float cy, float d, int box_led, int lit, const uint8_t on[3], const uint8_t off[3])
{
    if (box_led) {
        rr(cx - 0.62f * d, cy - 0.62f * d, 1.24f * d, 1.24f * d, 0.18f * d, BLACK, 255);
        rr(cx - 0.55f * d, cy - 0.55f * d, 1.1f * d, 1.1f * d, 0.15f * d, DARKSTEEL, 255);
        if (lit) dfk_glow(cx, cy, 3.8f * d, 0.85f, on);
        rr(cx - 0.45f * d, cy - 0.45f * d, 0.9f * d, 0.9f * d, 0.12f * d, lit ? on : off, 255);
        if (lit) rr(cx - 0.3f * d, cy - 0.3f * d, 0.6f * d, 0.6f * d, 0.1f * d, WHITE, 150);
        return;
    }
    dfk_disc(cx, cy, 1.24f * d, BLACK, 255);
    dfk_disc(cx, cy, 1.1f * d, DARKSTEEL, 255);
    if (lit) dfk_glow(cx, cy, 3.8f * d, 0.85f, on);
    dfk_disc(cx, cy, 0.9f * d, lit ? on : off, 255);
    if (lit) dfk_disc(cx, cy, 0.55f * d, WHITE, 150);
}

static void module(const df_scene *s, const dfl_style *st, int i)
{
    const df_level *D = s->D;
    box b = dfs_part_box(s, i);
    float c = s->cell, in = 0.1f * c;
    /* the pins' columns: POWER's, A's, B's (their traces run straight in, under the plate, to their LEDs) */
    float px[3] = {-1, -1, -1};
    for (int k = 0; k < D->npins; k++) {
        const df_pin *p = &D->pin[k];
        if (p->part != i) continue;
        for (int m = 0; m < 3; m++)
            if (D->mpin[m] == p->net && px[m] < 0) px[m] = s->x0 + (p->x + 0.5f) * c;
    }
    rr(b.x + in + 0.08f * c, b.y + in + 0.14f * c, b.w - 2 * in, b.h - 2 * in, 0.2f * c, BLACK, 90);
    rr(b.x + in, b.y + in, b.w - 2 * in, b.h - 2 * in, 0.2f * c, st->panel, 255);
    ui_fill(b.x + in + 0.2f * c, b.y + in + 0.04f * c, b.w - 2 * in - 0.4f * c, fmaxf(1, 0.06f * c), st->panel_hi[0],
            st->panel_hi[1], st->panel_hi[2], 255);
    if (st->screws)
        for (int k = 0; k < 2; k++)             /* (at its left end: the right one holds the fuses' wire) */
            dfl_screw(b.x + 2.2f * in, k ? b.y + b.h - 2.2f * in : b.y + 2.2f * in, 1.8f * in);
    float my = b.y + b.h / 2, d = fminf(0.62f * c, 0.3f * b.h), alive = 1 - s->dark;
    for (int m = 0; m < 3; m++)                 /* each LED's legs, down to the module's edge where its trace comes in */
        if (px[m] >= 0) {
            dfk_line(px[m] - 0.12f * c, my, px[m] - 0.12f * c, b.y + b.h, fmaxf(2, 0.09f * c), STEEL, 255);
            dfk_line(px[m] + 0.12f * c, my, px[m] + 0.12f * c, b.y + b.h, fmaxf(2, 0.09f * c), STEEL, 255);
        }
    /* the disarm LEDs, together in their bezel: square; a small tick on it (disarmed) */
    float a0 = px[DF_PIN_A], a1 = px[DF_PIN_B] >= 0 ? px[DF_PIN_B] : px[DF_PIN_A];
    float lo = fminf(a0, a1) - 1.35f * c, hi = fmaxf(a0, a1) + 0.7f * c;
    rr(lo, my - 0.75f * c, hi - lo, 1.5f * c, 0.2f * c, BLACK, 230);
    static const uint8_t GREEN[3] = {90, 255, 120}, GREEN_OFF[3] = {22, 46, 28}, AMBER[3] = {255, 190, 50},
                         AMBER_OFF[3] = {56, 42, 16};
    {
        float tx = lo + 0.42f * c, ty = my, k = 0.2f * c, lw = fmaxf(2, 0.08f * c);
        dfk_line(tx - k, ty, tx - 0.3f * k, ty + 0.7f * k, lw, st->panel_hi, 230);
        dfk_line(tx - 0.3f * k, ty + 0.7f * k, tx + k, ty - 0.8f * k, lw, st->panel_hi, 230);
    }
    for (int m = DF_PIN_A; m <= DF_PIN_B; m++)
        if (px[m] >= 0) led(px[m], my, d, 1, dfs_pin(s, m) && alive > 0.5f, GREEN, GREEN_OFF);
    /* the display, POWER's round LED right beside it */
    float pl = px[DF_PIN_P] >= 0 ? px[DF_PIN_P] : b.x + c;
    float dx0 = pl + 0.7f * c, dx1 = lo - 0.3f * c, dh = b.h - 2.2f * in - 0.5f * c, dy = my - dh / 2;
    float dw = fminf(dx1 - dx0, 3.6f * dh);
    dx0 = dx0 + (dx1 - dx0 - dw) / 2 * 0.2f;
    rr(dx0 - 0.08f * c, dy - 0.08f * c, dw + 0.16f * c, dh + 0.16f * c, 0.12f * c, BLACK, 255);
    rr(dx0, dy, dw, dh, 0.08f * c, st->screen, 255);
    float bez = fmaxf(pl - 0.65f * c, b.x + in), bezr = dx0 + dw + 0.2f * c;   /* (POWER and the display: one block) */
    outline(bez, dy - 0.24f * c, bezr - bez, dh + 0.48f * c, fmaxf(1, 0.05f * c), st->panel_hi, 200);
    led(pl, my, d, 0, dfs_pin(s, DF_PIN_P) && alive > 0.5f, AMBER, AMBER_OFF);
    static const uint8_t red[3] = {255, 46, 36};
    int secs = s->won ? s->left_ms / 1000 : (s->left_ms + 999) / 1000;
    float a = alive;
    if (s->blown) a = (s->ms / 90) % 3 ? 0.25f : 0.9f;
    else if (!s->won && secs <= 10) a = 0.75f + 0.25f * sinf(s->ms * 0.012f);
    int colon = s->won || s->blown || s->left_ms % 1000 >= 500;
    if (a > 0.01f) dfk_clock(dx0 + dw / 2, my, 0.74f * dh, secs, colon, red, a, 0.09f * a);
}

/* ---- DETONATE: the board strapped on big sticks of explosive, their fuses looped over to one terminal ------------ */
static void charge(const df_scene *s, const dfl_style *st)
{
    box k = dfs_charge(s);
    if (k.w <= 0) return;
    float c = s->cell, gap = 0.1f * c, w = (k.w - 2 * gap) / 3;
    static const uint8_t RED[3] = {200, 38, 32}, DARKRED[3] = {116, 18, 16}, LIGHT[3] = {246, 112, 96};
    ui_shadow_flat(k.x + k.w / 2 + 0.12f * c, k.y + k.h / 2 + 0.2f * c, k.w, k.h, 0.8f);
    for (int i = 0; i < 3; i++) {               /* three sticks standing, seen a little from above: their tops' faces
                                                 * show, their lower ends only as a curved edge */
        float x = k.x + i * (w + gap), e = 0.32f * w;
        rr(x, k.y, w, k.h - 0.5f * e, 0.18f * w, DARKRED, 255);
        rr(x + 0.07f * w, k.y + 0.04f * w, 0.86f * w, k.h - 0.5f * e - 0.08f * w, 0.16f * w, RED, 255);
        ui_fill(x + 0.24f * w, k.y + 0.1f * w, 0.12f * w, k.h - e - 0.2f * w, LIGHT[0], LIGHT[1], LIGHT[2], 150);
        /* its lower end seen from above: no face, the cylinder's curved lower edge, shaded */
        dfk_oval(x + w / 2, k.y + k.h - 0.5f * e, w, e, DARKRED, 255);
        dfk_oval(x + w / 2, k.y + k.h - 0.62f * e, 0.86f * w, 0.8f * e, RED, 255);
        ui_fill(x + 0.24f * w, k.y + k.h - e, 0.12f * w, 0.4f * e, LIGHT[0], LIGHT[1], LIGHT[2], 150);
        dfk_oval(x + w / 2, k.y + 0.1f * w, 0.7f * w, 0.18f * w, DARKRED, 255);   /* (its top, the fuse's hole) */
    }
    (void)st;
}

/* the fuses (out of the sticks' tops, looping over the board's top edge) and the module's wire, all to the terminal
 * where DETONATE's trace ends */
static void fuses(const df_scene *s, const dfl_style *st)
{
    const df_level *D = s->D;
    if (D->det < 0) return;
    box k = dfs_charge(s), m = dfs_part_box(s, D->module);
    const df_part *p = &D->p[D->det];
    float c = s->cell, tx, ty, gap = 0.1f * c, w = (k.w - 2 * gap) / 3;
    dfs_center(s, p->x, p->y, &tx, &ty);
    int lit = dfs_pin(s, DF_PIN_D);
    float t = fmaxf(3, 0.13f * c);
    static const uint8_t WIRE[2][3] = {{232, 196, 40}, {196, 40, 34}};   /* (a detonator's leads: yellow, red) */
    for (int i = 0; i < 4; i++) {
        float sx, sy, c1x, c1y, c2x, c2y;
        if (i < 3) {                            /* a stick's fuse: up out of its top, over, down onto the terminal */
            sx = k.x + i * (w + gap) + w / 2, sy = k.y + 0.1f * w;
            c1x = sx + (i - 1) * 0.6f * c, c1y = sy - 1.9f * c;
            c2x = tx + 0.4f * c, c2y = ty - 2.6f * c;
        } else {                                /* the module's own wire: from its right end */
            sx = m.x + m.w - 0.3f * c, sy = m.y + m.h / 2;
            c1x = sx + 0.4f * c, c1y = sy;
            c2x = tx - 0.2f * c, c2y = ty - 0.6f * c;
        }
        float X[28], Y[28];
        for (int j = 0; j < 28; j++) {
            float u = j / 27.0f, v = 1 - u;
            X[j] = v * v * v * sx + 3 * v * v * u * c1x + 3 * v * u * u * c2x + u * u * u * tx;
            Y[j] = v * v * v * sy + 3 * v * v * u * c1y + 3 * v * u * u * c2y + u * u * u * ty;
        }
        const uint8_t *col = i == 3 ? DARKSTEEL : WIRE[i & 1];
        uint8_t dk[3];
        mix(dk, col, BLACK, 0.5f);
        for (int j = 0; j + 1 < 28; j++) dfk_line(X[j] + 0.2f * t, Y[j] + 0.6f * t, X[j + 1] + 0.2f * t, Y[j + 1] + 0.6f * t, t,
                                                  BLACK, 50);
        for (int j = 0; j + 1 < 28; j++) dfk_line(X[j], Y[j], X[j + 1], Y[j + 1], t + 2, dk, 255);
        for (int j = 0; j < 28; j++) dfk_disc(X[j], Y[j], t + 2, dk, 255);
        for (int j = 0; j + 1 < 28; j++) dfk_line(X[j], Y[j], X[j + 1], Y[j + 1], t, col, 255);
        for (int j = 0; j < 28; j++) dfk_disc(X[j], Y[j], t, col, 255);
        if (lit)
            for (int j = 0; j + 1 < 28; j++) dfk_line(X[j], Y[j], X[j + 1], Y[j + 1], 0.4f * t, st->core, 255);
    }
    /* the terminal: a screw clamp on its pad */
    dfk_disc(tx + 0.04f * c, ty + 0.07f * c, 0.78f * c, BLACK, 90);
    dfk_disc(tx, ty, 0.78f * c, DARKSTEEL, 255);
    dfk_disc(tx, ty, 0.66f * c, STEEL, 255);
    dfk_line(tx - 0.24f * c, ty + 0.24f * c, tx + 0.24f * c, ty - 0.24f * c, fmaxf(2, 0.09f * c), DARKSTEEL, 255);
    if (lit) { dfk_glow(tx, ty, 2.2f * c, 0.55f + 0.25f * sinf(s->ms * 0.02f), st->glow); ui_animate(); }
}

/* ---- the cables -------------------------------------------------------------------------------------------------- */
static void tube(const float *x, const float *y, int n, const uint8_t col[3], int lit, float t, const dfl_style *st)
{
    uint8_t dark[3], sheen[3];
    mix(dark, col, BLACK, 0.55f);
    mix(sheen, col, WHITE, 0.55f);
    for (int i = 0; i + 1 < n; i++)
        dfk_line(x[i] + 0.35f * t, y[i] + 0.8f * t, x[i + 1] + 0.35f * t, y[i + 1] + 0.8f * t, t, BLACK, 60);
    for (int pass = 0; pass < 2; pass++) {
        float w = pass ? 0.8f * t : t + 2;
        const uint8_t *c = pass ? col : dark;
        for (int i = 0; i + 1 < n; i++) dfk_line(x[i], y[i], x[i + 1], y[i + 1], w, c, 255);
        for (int i = 0; i < n; i++) dfk_disc(x[i], y[i], w, c, 255);
    }
    for (int i = 0; i + 1 < n; i++)
        dfk_line(x[i] - 0.12f * t, y[i] - 0.12f * t, x[i + 1] - 0.12f * t, y[i + 1] - 0.12f * t, lit ? 0.34f * t : 0.2f * t,
                 lit ? st->core : sheen, lit ? 255 : 160);
}

static void cables(const df_scene *s, const dfl_style *st)
{
    const df_level *D = s->D;
    float t = fmaxf(5, 0.26f * s->cell);
    for (int k = 0; k < D->ncut; k++) {
        const df_part *p = &D->p[D->cut[k]];
        int la = dfs_net_lit(s, p->in[0], 1e6f), lb = dfs_out(s, D->cut[k]);
        float open = s->open[k], X[2][40], Y[2][40];
        const uint8_t *col = st->cab[k % 4];
        for (int e = 0; e < 2; e++) {           /* (the metal ends on their pads) */
            float ex, ey;
            dfs_cable(s, k, (float)e, &ex, &ey);
            dfk_disc(ex, ey, 1.5f * t, DARKSTEEL, 255);
            dfk_disc(ex, ey, 1.2f * t, STEEL, 255);
        }
        if (open <= 0) {
            for (int i = 0; i < 40; i++) dfs_cable(s, k, 0.03f + 0.94f * i / 39.0f, &X[0][i], &Y[0][i]);
            tube(X[0], Y[0], 40, col, la, t, st);
        } else {
            for (int side = 0; side < 2; side++) {
                for (int i = 0; i < 20; i++) {
                    float f = i / 19.0f, u = 0.03f + 0.47f * f * (1 - 0.3f * open);
                    float x, y;
                    dfs_cable(s, k, side ? 1 - u : u, &x, &y);
                    X[side][i] = x;
                    Y[side][i] = y + open * 0.9f * s->cell * f * f;
                }
                tube(X[side], Y[side], 20, col, side ? lb : la, t, st);
                static const uint8_t copper[3] = {236, 150, 84};
                dfk_disc(X[side][19], Y[side][19], 0.7f * t, copper, 255);
            }
        }
        if (s->spark[k] >= 0 && s->spark[k] < 1) {
            float q = s->spark[k], mx, my;
            dfs_cable(s, k, 0.5f, &mx, &my);
            if (q < 0.2f) dfk_glow(mx, my, s->cell * (1 + 6 * q), 1 - q / 0.2f, HOT);
            for (int i = 0; i < 12; i++) {
                float a = i * 6.2831853f / 12 + 0.5f * sinf(i * 7.1f + k), r = s->cell * (0.4f + 0.3f * (i * 37 % 7) / 7.0f) * q * 1.6f;
                const uint8_t c[3] = {255, (Uint8)(250 - 90 * q), (Uint8)(200 - 160 * q)};
                dfk_disc(mx + r * cosf(a), my + r * sinf(a) + s->cell * 0.3f * q * q, fmaxf(3, 0.08f * s->cell), c,
                         (Uint8)(255 * (1 - q)));
            }
        }
    }
}

void dfl_board(const df_scene *s, const dfl_style *st)
{
    charge(s, st);                              /* (behind the board, strapped on them) */
    st->surface(s, st);
    traces(s, st);
    for (int i = 0; i < s->D->nparts; i++) {
        int r = s->D->p[i].role;
        if (r == DF_MODULE) module(s, st, i);
        else if (r != DF_CABLE && r != DF_DET) part(s, st, i);
    }
    fuses(s, st);
    cables(s, st);
}
