/*
 * Trace Route's "eagle" look: the board as the classic Eagle board editor shows it, made cleaner for a phone. A black
 * window, the grid's grey dots on every routing point, the board's outline (Dimension) in a dull yellow; the copper
 * layers in Eagle's colours (Top red, Route2 violet, Route15 teal, Bottom blue), the layer being drawn on over the
 * others, which stay dimmed behind it; thin and thick wires with round ends, so the 45-degree bends join smoothly;
 * through-hole pads and vias in green with their black drill holes (a DIP's pads long, its pin 1 square, a header's
 * octagons), SMD pads in their layer's colour; the parts' outlines and names (tPlace, tNames) in light grey in Eagle's
 * vector font; the keepouts hatched; the airwires of the nets still open in thin yellow. The wire being drawn is
 * brighter, the crosshair at its end; a refused piece is drawn faint, a red cross where it stops. Solved: every
 * layer lit, a current running along every net from its first pad.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 *
 * What never changes while a level is played (the dark board, the dots, the hatches; the pads, the outline, the
 * silkscreen) is painted once into two pictures, under and over the copper; the copper, the vias, the airwires and the
 * stroke are drawn each frame.
 */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "games/pcbroute_look.h"
#include "games/pzkit.h"
#include "shell.h"

extern int pcb_turned;                         /* pcbroute.c: the board shown turned a quarter (names kept upright) */

static const uint8_t BG[3] = {0, 0, 0}, DOTS[3] = {92, 92, 92}, PAD[3] = {54, 198, 62}, SILK[3] = {200, 200, 200},
                     DIM[3] = {170, 164, 78}, AIR[3] = {230, 224, 70}, HOLE[3] = {0, 0, 0}, HATCH[3] = {120, 120, 120};
/* Eagle's Top, Route2, Route15, Bottom, toned a little for a phone's screen */
static const uint8_t LAYER[4][3] = {{222, 54, 48}, {176, 84, 206}, {40, 172, 178}, {62, 96, 230}};

static int lay_ix(int layer, int layers)       /* a layer's colour: the top, the inner ones in order, the bottom */
{
    if (layer <= 0) return 0;
    if (layer >= layers - 1) return 3;
    return layer < 3 ? layer : 2;
}

static uint32_t eagle_rgb(int layer, int layers)
{
    const uint8_t *c = LAYER[lay_ix(layer, layers)];
    return (uint32_t)c[0] << 16 | (uint32_t)c[1] << 8 | c[2];
}

static const int DX[8] = {1, 1, 0, -1, -1, -1, 0, 1}, DY[8] = {0, 1, 1, 1, 0, -1, -1, -1};

/* ---- painting into a picture --------------------------------------------------------------------------------------- */
enum { SH_ROUND, SH_BOX, SH_OCT, SH_LONG };

static float sd_shape(int kind, float dx, float dy, float hx, float hy)   /* < 0 inside, pixels */
{
    float ax = fabsf(dx), ay = fabsf(dy);
    switch (kind) {
    case SH_ROUND: return hypotf(dx, dy) - hx;
    case SH_OCT: {
        float box = fmaxf(ax - hx, ay - hx), diag = (ax + ay) * 0.70710678f - hx * 1.0824f;
        return fmaxf(box, diag);
    }
    case SH_LONG: {                             /* a stadium along its longer side */
        float r = fminf(hx, hy);
        return hx > hy ? hypotf(fmaxf(ax - (hx - r), 0), ay) - r : hypotf(ax, fmaxf(ay - (hy - r), 0)) - r;
    }
    default: {                                  /* a box, its corners a little round */
        float rr = 0.18f * fminf(hx, hy), qx = ax - (hx - rr), qy = ay - (hy - rr);
        return hypotf(fmaxf(qx, 0), fmaxf(qy, 0)) + fminf(fmaxf(qx, qy), 0) - rr;
    }
    }
}

static void shape(uint8_t *o, int W, int H, float cx, float cy, int kind, float hx, float hy, const uint8_t c[3],
                  float a)
{
    float ex = fmaxf(hx, hy) + 2;
    for (int y = (int)fmaxf(0, cy - ex); y < H && y <= cy + ex; y++)
        for (int x = (int)fmaxf(0, cx - ex); x < W && x <= cx + ex; x++) {
            float cov = clampf(0.5f - sd_shape(kind, x + 0.5f - cx, y + 0.5f - cy, hx, hy), 0, 1);
            if (cov > 0) pzk_over(o + 4 * (y * W + x), c, a * cov);
        }
}

typedef struct {                                /* where the board is in the picture being painted */
    uint8_t *o;
    int W, H;
    float ox, oy, q;                            /* cell 0's top left, a cell's side */
    float lw;                                   /* the silkscreen's line */
} pic;

static float PX(const pic *p, float cx) { return p->ox + cx * p->q; }
static float PY(const pic *p, float cy) { return p->oy + cy * p->q; }

static void silk_line(const pic *p, float ax, float ay, float bx, float by)   /* cell units */
{
    pzk_stroke(p->o, p->W, p->H, PX(p, ax), PY(p, ay), PX(p, bx), PY(p, by), p->lw / 2, SILK, 1);
}

static void silk_rect(const pic *p, float x0, float y0, float x1, float y1)
{
    silk_line(p, x0, y0, x1, y0);
    silk_line(p, x1, y0, x1, y1);
    silk_line(p, x1, y1, x0, y1);
    silk_line(p, x0, y1, x0, y0);
}

/* an arc of radius r (cells) round (cx, cy), from a0 to a1 degrees (counterclockwise from the right, y up) */
static void silk_arc(const pic *p, float cx, float cy, float r, float a0, float a1)
{
    float R = r * p->q;
    pzk_arc(p->o, p->W, p->H, PX(p, cx), PY(p, cy), R - p->lw / 2, R + p->lw / 2, a0, a1, SILK, 1);
}

/* a box with its corners rounded (r cells), an outline */
static void silk_round(const pic *p, float x0, float y0, float x1, float y1, float r)
{
    r = fminf(r, fminf(x1 - x0, y1 - y0) / 2);
    silk_line(p, x0 + r, y0, x1 - r, y0);
    silk_line(p, x0 + r, y1, x1 - r, y1);
    silk_line(p, x0, y0 + r, x0, y1 - r);
    silk_line(p, x1, y0 + r, x1, y1 - r);
    silk_arc(p, x1 - r, y0 + r, r, 0, 90);
    silk_arc(p, x0 + r, y0 + r, r, 90, 180);
    silk_arc(p, x0 + r, y1 - r, r, 180, 270);
    silk_arc(p, x1 - r, y1 - r, r, 270, 360);
}

/* ---- Eagle's vector font (a 4 x 6 grid: polylines of "xy" points, a space between two) ---------------------------- */
static const char *const FONT_DIGIT[10] = {
    "103041453616050110", "112026 1636", "01103041420646", "0110304142334445361605 1333", "36300444",
    "4000033344453606", "30100105163645443303", "00404116", "103041423313020110 1304051636454433",
    "43130201103041453616",
};
static const char *const FONT_ALPHA[26] = {
    "0602204246 0444", "003041423303 334445360600", "4130100105163645", "00304145360600", "40000646 0333",
    "400006 0333", "41301001051636454323", "0006 4046 0343", "1030 2026 1636", "4045361605", "0006 4004 1346",
    "000646", "0600234046", "06004640", "103041453616050110", "06003041423303", "103041453616050110 2346",
    "06003041423303 2346", "41301001020113334445361605", "0040 2026", "000516364540", "002640", "0016233640",
    "0046 4006", "002340 2326", "00400646",
};

static const char *glyph(char ch)
{
    if (ch >= '0' && ch <= '9') return FONT_DIGIT[ch - '0'];
    if (ch >= 'a' && ch <= 'z') ch = (char)(ch - 32);
    if (ch >= 'A' && ch <= 'Z') return FONT_ALPHA[ch - 'A'];
    if (ch == '+') return "0343 2125";
    if (ch == '-') return "0343";
    return NULL;
}

static float text_w(const char *s, float th) { int n = (int)strlen(s); return n ? (n * 6 - 2) * th / 6 : 0; }

/* a name centred on (cx, cy) cells, th cells high; up: read from the bottom up (a part standing upright) */
static void silk_text(const pic *p, const char *s, float cx, float cy, float th, int up)
{
    float u = th / 6, w = text_w(s, th), lw = fmaxf(1.0f, 0.13f * th * p->q);
    for (int i = 0; s[i]; i++) {
        const char *g = glyph(s[i]);
        if (!g) continue;
        float gx = -w / 2 + i * 6 * u;
        float px0 = 0, py0 = 0;
        int have = 0;
        for (const char *k = g; *k; ) {
            if (*k == ' ') { have = 0; k++; continue; }
            if (!k[1]) break;
            float lx = gx + (k[0] - '0') * u, ly = (k[1] - '0') * u - th / 2, x, y;
            if (up) { x = cx + ly; y = cy - lx; }
            else { x = cx + lx; y = cy + ly; }
            if (have)
                pzk_stroke(p->o, p->W, p->H, PX(p, px0), PY(p, py0), PX(p, x), PY(p, y), lw / 2, SILK, 1);
            px0 = x;
            py0 = y;
            have = 1;
            k += 2;
        }
    }
}

/* ---- the parts -------------------------------------------------------------------------------------------------- */
typedef struct { int n; float x0, y0, x1, y1; int idx[PCB_PADS]; } padset;   /* centres, cells */

static void pads_in(const pcb_board *b, const pcb_part *pt, padset *ps)
{
    ps->n = 0;
    ps->x0 = ps->y0 = 1e9f;
    ps->x1 = ps->y1 = -1e9f;
    for (int i = 0; i < b->npads; i++) {
        const pcb_pad *d = &b->pad[i];
        if (d->x < pt->x || d->y < pt->y || d->x >= pt->x + pt->w || d->y >= pt->y + pt->h) continue;
        float x = d->x + 0.5f, y = d->y + 0.5f;
        ps->idx[ps->n++] = i;
        ps->x0 = fminf(ps->x0, x);
        ps->y0 = fminf(ps->y0, y);
        ps->x1 = fmaxf(ps->x1, x);
        ps->y1 = fmaxf(ps->y1, y);
    }
    if (!ps->n) {                               /* no pads: the part's own cells */
        ps->x0 = pt->x + 0.5f;
        ps->y0 = pt->y + 0.5f;
        ps->x1 = pt->x + pt->w - 0.5f;
        ps->y1 = pt->y + pt->h - 0.5f;
    }
}
/* does the part lie across (its rows of pins along the screen's width)? By its pads: more columns of them than rows (a
 * DIP across), else the longer spread; no telling: its cells' shape */
static int lies_across(const pcb_board *b, const pcb_part *pt)
{
    padset ps;
    pads_in(b, pt, &ps);
    if (ps.n >= 2) {
        uint32_t cols = 0, rows = 0;
        for (int i = 0; i < ps.n; i++) {
            cols |= 1u << ((b->pad[ps.idx[i]].x - pt->x) & 31);
            rows |= 1u << ((b->pad[ps.idx[i]].y - pt->y) & 31);
        }
        int nx = __builtin_popcount(cols), ny = __builtin_popcount(rows);
        if (nx != ny) return nx > ny;
        float sx = ps.x1 - ps.x0, sy = ps.y1 - ps.y0;
        if (sx != sy) return sx > sy;
    }
    return pt->w >= pt->h;
}


/* which end the part's mark is at: 0 left, 1 bottom, 2 right, 3 top (its long side across, or up) */
static int mark_side(const pcb_board *b, const pcb_part *pt)
{
    int across = lies_across(b, pt), r = pt->rot & 3;
    if (across) return r == 2 || r == 3 ? 2 : 0;
    return r == 1 || r == 2 ? 1 : 3;
}

/* the pad of the part nearest its pin 1 corner (with the mark at the left: the bottom left; turned with it) */
static int pin1(const pcb_board *b, const pcb_part *pt, const padset *ps)
{
    if (!ps->n) return -1;
    static const float CX[4] = {0, 1, 1, 0}, CY[4] = {1, 1, 0, 0};   /* by the mark's side: left, bottom, right, top */
    int side = mark_side(b, pt);
    float tx = pt->x + CX[side] * pt->w, ty = pt->y + CY[side] * pt->h, best = 1e9f;
    int k = -1;
    for (int i = 0; i < ps->n; i++) {
        const pcb_pad *d = &b->pad[ps->idx[i]];
        float dd = hypotf(d->x + 0.5f - tx, d->y + 0.5f - ty);
        if (dd < best - 1e-3f) { best = dd; k = ps->idx[i]; }
    }
    return k;
}

static void part_name(const pic *p, const pcb_board *b, const pcb_part *pt, float bx0, float by0, float bx1, float by1)
{
    char ref[8];
    memcpy(ref, pt->ref, 6);
    ref[6] = 0;
    if (!ref[0]) return;
    float bw = bx1 - bx0, bh = by1 - by0, cx = (bx0 + bx1) / 2, cy = (by0 + by1) / 2;
    int up = pcb_turned || bh > bw * 1.4f;
    int chip = pt->kind == PCB_PART_DIP || pt->kind == PCB_PART_SOIC || pt->kind == PCB_PART_QFP ||
                                   pt->kind == PCB_PART_USB;
    float along = up ? bh : bw, across = up ? bw : bh;
    float th = fminf(0.62f, fminf(across * 0.55f, along * 0.9f * 6 / (6.0f * (float)strlen(ref) - 2)));
    if (chip && th >= 0.34f) { silk_text(p, ref, cx, cy, th, up); return; }
    /* a small part: its name beside it, outside its outline, on a side with room (none: no name) */
    th = 0.42f;
    float g = 0.14f + th / 2, tw = text_w(ref, th);
    float cand[4][2] = {{bx1 + g, cy}, {bx0 - g, cy}, {cx, by0 - g}, {cx, by1 + g}};
    for (int i = 0; i < 4; i++) {
        float x = cand[up ? i : (i + 2) & 3][0], y = cand[up ? i : (i + 2) & 3][1];
        float hw = (up ? th : tw) / 2, hh = (up ? tw : th) / 2;
        if (x - hw < 0.1f || y - hh < 0.1f || x + hw > b->w - 0.1f || y + hh > b->h - 0.1f) continue;
        int clash = 0;
        for (int k = 0; k < b->nparts && !clash; k++) {
            const pcb_part *o = &b->part[k];
            if (o == pt) continue;
            clash = x + hw > o->x + 0.1f && x - hw < o->x + o->w - 0.1f && y + hh > o->y + 0.1f &&
                    y - hh < o->y + o->h - 0.1f;
        }
        for (int k = 0; k < b->npads && !clash; k++)
            clash = fabsf(b->pad[k].x + 0.5f - x) < hw + 0.3f && fabsf(b->pad[k].y + 0.5f - y) < hh + 0.3f;
        if (clash) continue;
        silk_text(p, ref, x, y, th, up);
        return;
    }
}

static void draw_part(const pic *p, const pcb_board *b, const pcb_part *pt)
{
    padset ps;
    pads_in(b, pt, &ps);
    int across = lies_across(b, pt), side = mark_side(b, pt);
    float x0 = pt->x, y0 = pt->y, x1 = pt->x + pt->w, y1 = pt->y + pt->h;   /* the cells it covers */
    float mx = (ps.x0 + ps.x1) / 2, my = (ps.y0 + ps.y1) / 2;
    float span = across ? ps.x1 - ps.x0 : ps.y1 - ps.y0;
    float bx0 = x0 + 0.15f, by0 = y0 + 0.15f, bx1 = x1 - 0.15f, by1 = y1 - 0.15f;   /* the body for the name */
    switch (pt->kind) {
    case PCB_PART_DIP:
    case PCB_PART_SOIC: {
        float gap = pt->kind == PCB_PART_DIP ? 0.5f : 0.48f;
        if (across) {
            bx0 = ps.x0 - 0.55f; bx1 = ps.x1 + 0.55f;
            by0 = ps.y0 + gap; by1 = ps.y1 - gap;
            if (by1 - by0 < 0.5f) { by0 = my - 0.3f; by1 = my + 0.3f; }
        } else {
            by0 = ps.y0 - 0.55f; by1 = ps.y1 + 0.55f;
            bx0 = ps.x0 + gap; bx1 = ps.x1 - gap;
            if (bx1 - bx0 < 0.5f) { bx0 = mx - 0.3f; bx1 = mx + 0.3f; }
        }
        if (pt->kind == PCB_PART_DIP) {        /* the outline, its notch at the pin 1 end */
            float r = fminf(0.26f, 0.22f * (across ? by1 - by0 : bx1 - bx0));
            float nx = side == 0 ? bx0 : side == 2 ? bx1 : (bx0 + bx1) / 2;
            float ny = side == 3 ? by0 : side == 1 ? by1 : (by0 + by1) / 2;
            if (side != 3) silk_line(p, bx0, by0, bx1, by0); else { silk_line(p, bx0, by0, nx - r, by0); silk_line(p, nx + r, by0, bx1, by0); }
            if (side != 1) silk_line(p, bx0, by1, bx1, by1); else { silk_line(p, bx0, by1, nx - r, by1); silk_line(p, nx + r, by1, bx1, by1); }
            if (side != 0) silk_line(p, bx0, by0, bx0, by1); else { silk_line(p, bx0, by0, bx0, ny - r); silk_line(p, bx0, ny + r, bx0, by1); }
            if (side != 2) silk_line(p, bx1, by0, bx1, by1); else { silk_line(p, bx1, by0, bx1, ny - r); silk_line(p, bx1, ny + r, bx1, by1); }
            static const float A0[4] = {-90, 0, 90, 180};
            silk_arc(p, nx, ny, r, A0[side], A0[side] + 180);
        } else {                                /* an SO body: the outline, a dot by pin 1 */
            silk_rect(p, bx0, by0, bx1, by1);
            float dx = side == 2 ? bx1 - 0.3f : bx0 + 0.3f, dy = side == 3 ? by0 + 0.3f : by1 - 0.3f;
            if (side == 1) dx = bx1 - 0.3f;
            shape(p->o, p->W, p->H, PX(p, dx), PY(p, dy), SH_ROUND, 0.09f * p->q, 0, SILK, 1);
        }
        break;
    }
    case PCB_PART_QFP: {
        bx0 = x0 + 1.0f; by0 = y0 + 1.0f; bx1 = x1 - 1.0f; by1 = y1 - 1.0f;
        if (bx1 - bx0 < 0.6f) { bx0 = x0 + 0.3f; bx1 = x1 - 0.3f; }
        if (by1 - by0 < 0.6f) { by0 = y0 + 0.3f; by1 = y1 - 0.3f; }
        float c = 0.3f;                         /* the pin 1 corner cut, a dot by it */
        silk_line(p, bx0 + c, by0, bx1, by0);
        silk_line(p, bx1, by0, bx1, by1);
        silk_line(p, bx1, by1, bx0, by1);
        silk_line(p, bx0, by1, bx0, by0 + c);
        silk_line(p, bx0, by0 + c, bx0 + c, by0);
        shape(p->o, p->W, p->H, PX(p, bx0 + 0.42f), PY(p, by0 + 0.42f), SH_ROUND, 0.1f * p->q, 0, SILK, 1);
        break;
    }
    case PCB_PART_RES:
    case PCB_PART_DIODE: {
        if (span >= 2.2f) {                     /* axial: the body between the pads, the leads to it */
            float l = fminf(span - 1.3f, 2.6f), hw = 0.3f;
            if (across) {
                bx0 = mx - l / 2; bx1 = mx + l / 2; by0 = my - hw; by1 = my + hw;
                silk_line(p, ps.x0 + 0.42f, my, bx0, my);
                silk_line(p, bx1, my, ps.x1 - 0.42f, my);
            } else {
                by0 = my - l / 2; by1 = my + l / 2; bx0 = mx - hw; bx1 = mx + hw;
                silk_line(p, mx, ps.y0 + 0.42f, mx, by0);
                silk_line(p, mx, by1, mx, ps.y1 - 0.42f);
            }
            if (pt->kind == PCB_PART_RES) {     /* Eagle's 0207: a body with wider ends */
                float e = 0.32f * fminf(1, l / 2);
                if (across) {
                    silk_round(p, bx0, by0 - 0.06f, bx0 + e, by1 + 0.06f, 0.1f);
                    silk_round(p, bx1 - e, by0 - 0.06f, bx1, by1 + 0.06f, 0.1f);
                    silk_line(p, bx0 + e, by0 + 0.04f, bx1 - e, by0 + 0.04f);
                    silk_line(p, bx0 + e, by1 - 0.04f, bx1 - e, by1 - 0.04f);
                } else {
                    silk_round(p, bx0 - 0.06f, by0, bx1 + 0.06f, by0 + e, 0.1f);
                    silk_round(p, bx0 - 0.06f, by1 - e, bx1 + 0.06f, by1, 0.1f);
                    silk_line(p, bx0 + 0.04f, by0 + e, bx0 + 0.04f, by1 - e);
                    silk_line(p, bx1 - 0.04f, by0 + e, bx1 - 0.04f, by1 - e);
                }
            } else {                            /* a diode: its body, the cathode's band */
                silk_rect(p, bx0, by0, bx1, by1);
                float k = 0.16f * (across ? bx1 - bx0 : by1 - by0);
                int cat = side == 2 || side == 1;
                for (int i = 0; i < 3; i++) {
                    float f = (0.12f + 0.06f * i) * (across ? bx1 - bx0 : by1 - by0);
                    if (across) {
                        float x = cat ? bx1 - f : bx0 + f;
                        silk_line(p, x, by0, x, by1);
                    } else {
                        float y = cat ? by1 - f : by0 + f;
                        silk_line(p, bx0, y, bx1, y);
                    }
                }
                (void)k;
            }
        } else {                                /* a small one (SMD, or close pads): two lines between the pads */
            if (across) {
                silk_line(p, ps.x0 + 0.35f, my - 0.42f, ps.x1 - 0.35f, my - 0.42f);
                silk_line(p, ps.x0 + 0.35f, my + 0.42f, ps.x1 - 0.35f, my + 0.42f);
                bx0 = ps.x0 - 0.4f; bx1 = ps.x1 + 0.4f; by0 = my - 0.42f; by1 = my + 0.42f;
            } else {
                silk_line(p, mx - 0.42f, ps.y0 + 0.35f, mx - 0.42f, ps.y1 - 0.35f);
                silk_line(p, mx + 0.42f, ps.y0 + 0.35f, mx + 0.42f, ps.y1 - 0.35f);
                by0 = ps.y0 - 0.4f; by1 = ps.y1 + 0.4f; bx0 = mx - 0.42f; bx1 = mx + 0.42f;
            }
            if (pt->kind == PCB_PART_DIODE) {
                int cat = side == 2 || side == 1;
                if (across) { float x = cat ? ps.x1 - 0.5f : ps.x0 + 0.5f; silk_line(p, x, my - 0.42f, x, my + 0.42f); }
                else { float y = cat ? ps.y1 - 0.5f : ps.y0 + 0.5f; silk_line(p, mx - 0.42f, y, mx + 0.42f, y); }
            }
        }
        break;
    }
    case PCB_PART_CAP: {                        /* a disc capacitor: a rounded outline round both pads, its plates */
        float hw = 0.42f;
        if (across) { bx0 = ps.x0 - 0.5f; bx1 = ps.x1 + 0.5f; by0 = my - hw; by1 = my + hw; }
        else { by0 = ps.y0 - 0.5f; by1 = ps.y1 + 0.5f; bx0 = mx - hw; bx1 = mx + hw; }
        silk_round(p, bx0, by0, bx1, by1, hw);
        if (span >= 1.5f) {
            float g = 0.09f;
            if (across) { silk_line(p, mx - g, my - 0.26f, mx - g, my + 0.26f); silk_line(p, mx + g, my - 0.26f, mx + g, my + 0.26f); }
            else { silk_line(p, mx - 0.26f, my - g, mx + 0.26f, my - g); silk_line(p, mx - 0.26f, my + g, mx + 0.26f, my + g); }
        }
        break;
    }
    case PCB_PART_ELCAP:
    case PCB_PART_LED: {                        /* round: an electrolytic's can (its + by pin 1), an LED's flat side */
        float r = fminf(span / 2 + 0.62f, fminf(x1 - x0, y1 - y0) / 2 + 0.2f);
        if (r < 0.7f) r = 0.7f;
        bx0 = mx - r; bx1 = mx + r; by0 = my - r; by1 = my + r;
        if (pt->kind == PCB_PART_LED) {
            static const float FLAT[4] = {0, 270, 180, 90};   /* the cathode's side: away from the mark */
            float f = FLAT[(side + 2) & 3], h = 32;
            silk_arc(p, mx, my, r, f + h, f + 360 - h);
            float a1 = (f + h) * ART_PI / 180, a2 = (f - h) * ART_PI / 180;
            float ax = mx + r * cosf(a1), ay = my - r * sinf(a1), bx = mx + r * cosf(a2), by = my - r * sinf(a2);
            silk_line(p, ax, ay, bx, by);
        } else {
            silk_arc(p, mx, my, r, 0, 360);
            int k = pin1(b, pt, &ps);
            if (k >= 0) {
                float px = b->pad[k].x + 0.5f, py = b->pad[k].y + 0.5f;
                float dx = px - mx, dy = py - my, l = hypotf(dx, dy) + 1e-3f;
                float qx = mx + dx / l * r * 0.62f - dy / l * 0.5f, qy = my + dy / l * r * 0.62f + dx / l * 0.5f;
                silk_line(p, qx - 0.16f, qy, qx + 0.16f, qy);
                silk_line(p, qx, qy - 0.16f, qx, qy + 0.16f);
            }
        }
        break;
    }
    case PCB_PART_XTAL: {                       /* HC49: two rounded outlines round both pads */
        float hw = 0.62f;
        if (across) { bx0 = ps.x0 - 0.75f; bx1 = ps.x1 + 0.75f; by0 = my - hw; by1 = my + hw; }
        else { by0 = ps.y0 - 0.75f; by1 = ps.y1 + 0.75f; bx0 = mx - hw; bx1 = mx + hw; }
        silk_round(p, bx0, by0, bx1, by1, hw);
        silk_round(p, bx0 + 0.16f, by0 + 0.16f, bx1 - 0.16f, by1 - 0.16f, hw - 0.16f);
        break;
    }
    case PCB_PART_HEADER: {                     /* a pin header: an octagon's outline round each pin */
        for (int i = 0; i < ps.n; i++) {
            const pcb_pad *d = &b->pad[ps.idx[i]];
            float cx = d->x + 0.5f, cy = d->y + 0.5f, h = 0.5f, c = 0.22f;
            silk_line(p, cx - h + c, cy - h, cx + h - c, cy - h);
            silk_line(p, cx - h + c, cy + h, cx + h - c, cy + h);
            silk_line(p, cx - h, cy - h + c, cx - h, cy + h - c);
            silk_line(p, cx + h, cy - h + c, cx + h, cy + h - c);
            silk_line(p, cx - h, cy - h + c, cx - h + c, cy - h);
            silk_line(p, cx + h - c, cy - h, cx + h, cy - h + c);
            silk_line(p, cx + h, cy + h - c, cx + h - c, cy + h);
            silk_line(p, cx - h + c, cy + h, cx - h, cy + h - c);
        }
        if (!ps.n) silk_rect(p, x0 + 0.1f, y0 + 0.1f, x1 - 0.1f, y1 - 0.1f);
        bx0 = x0; by0 = y0; bx1 = x1; by1 = y1;
        /* its name outside: beside a row */
        {
            char ref[8];
            memcpy(ref, pt->ref, 6);
            ref[6] = 0;
            if (ref[0]) {
                if (across && pcb_turned) silk_text(p, ref, x1 + 0.36f, (y0 + y1) / 2, 0.42f, 1);
                else if (across) silk_text(p, ref, (x0 + x1) / 2, y0 - 0.36f, 0.42f, 0);
                else silk_text(p, ref, x1 + 0.36f, (y0 + y1) / 2, 0.42f, 1);
            }
        }
        return;
    }
    case PCB_PART_USB: {                        /* a USB socket: its body, the mouth on the board's edge side */
        bx0 = x0 + 0.08f; by0 = y0 + 0.08f; bx1 = x1 - 0.08f; by1 = y1 - 0.08f;
        silk_rect(p, bx0, by0, bx1, by1);
        int edge = side;                        /* the mouth: towards the nearest edge of the board */
        float dl = x0, dr = b->w - x1, dt = y0, db = b->h - y1, m = fminf(fminf(dl, dr), fminf(dt, db));
        edge = m == dl ? 0 : m == dr ? 2 : m == dt ? 3 : 1;
        float d = 0.5f;
        if (edge == 0 || edge == 2) {
            float x = edge == 0 ? bx0 + d : bx1 - d, h = (by1 - by0) * 0.3f;
            silk_line(p, x, by0, x, by1);
            silk_rect(p, edge == 0 ? bx0 : x, my - h, edge == 0 ? x : bx1, my + h);
        } else {
            float y = edge == 3 ? by0 + d : by1 - d, w = (bx1 - bx0) * 0.3f;
            silk_line(p, bx0, y, bx1, y);
            silk_rect(p, mx - w, edge == 3 ? by0 : y, mx + w, edge == 3 ? y : by1);
        }
        break;
    }
    case PCB_PART_TRANSISTOR: {                 /* TO-92: the D of its body, flat on the mark's side */
        float r = fmaxf(span / 2 + 0.5f, 0.8f), o = 0.42f;
        float a = asinf(clampf(o / r, 0, 1)) * 180 / ART_PI;
        if (across) {
            int flat_down = side == 0;
            float fy = flat_down ? my + o : my - o;
            if (flat_down) silk_arc(p, mx, my, r, -a, 180 + a); else silk_arc(p, mx, my, r, 180 - a, 360 + a);
            float c = sqrtf(fmaxf(r * r - o * o, 0));
            silk_line(p, mx - c, fy, mx + c, fy);
            bx0 = mx - r; bx1 = mx + r; by0 = my - r; by1 = my + r;
        } else {
            int flat_right = side == 3;
            float fx = flat_right ? mx + o : mx - o;
            if (flat_right) silk_arc(p, mx, my, r, 90 - a, 270 + a); else silk_arc(p, mx, my, r, -90 - a, 90 + a);
            float c = sqrtf(fmaxf(r * r - o * o, 0));
            silk_line(p, fx, my - c, fx, my + c);
            bx0 = mx - r; bx1 = mx + r; by0 = my - r; by1 = my + r;
        }
        break;
    }
    case PCB_PART_HOLE: {                       /* a mounting hole: the drill, a ring round it */
        float cx = (x0 + x1) / 2, cy = (y0 + y1) / 2, r = fminf(x1 - x0, y1 - y0) / 2;
        shape(p->o, p->W, p->H, PX(p, cx), PY(p, cy), SH_ROUND, 0.62f * r * p->q, 0, HOLE, 1);
        pzk_arc(p->o, p->W, p->H, PX(p, cx), PY(p, cy), 0.62f * r * p->q - p->lw / 2, 0.62f * r * p->q + p->lw / 2,
                0, 360, DIM, 1);
        pzk_arc(p->o, p->W, p->H, PX(p, cx), PY(p, cy), 0.9f * r * p->q - p->lw / 2, 0.9f * r * p->q + p->lw / 2, 0,
                360, SILK, 0.7f);
        return;
    }
    default:
        silk_rect(p, bx0, by0, bx1, by1);
        break;
    }
    part_name(p, b, pt, bx0, by0, bx1, by1);
}

/* a pad's shape: a DIP's long (its pin 1 square), a header's octagons (pin 1 square), the others round */
static void pad_shape(const pcb_board *b, int i, int *kind, float *hx, float *hy)
{
    const pcb_pad *d = &b->pad[i];
    *kind = SH_ROUND;
    *hx = *hy = 0.33f;
    if (d->kind != PCB_PAD_TH) {                /* SMD: a box, long across its part's row */
        *kind = SH_BOX;
        *hx = *hy = 0.3f;
    }
    for (int k = 0; k < b->nparts; k++) {
        const pcb_part *pt = &b->part[k];
        if (d->x < pt->x || d->y < pt->y || d->x >= pt->x + pt->w || d->y >= pt->y + pt->h) continue;
        padset ps;
        pads_in(b, pt, &ps);
        int across = lies_across(b, pt), first = pin1(b, pt, &ps) == i;
        if (d->kind != PCB_PAD_TH) {
            int lx;
            if (pt->kind == PCB_PART_QFP) lx = d->x == pt->x || d->x == pt->x + pt->w - 1;
            else lx = !across;
            *hx = lx ? 0.42f : 0.22f;
            *hy = lx ? 0.22f : 0.42f;
            return;
        }
        if (pt->kind == PCB_PART_DIP) {
            *kind = first ? SH_BOX : SH_LONG;
            *hx = across ? 0.27f : 0.44f;
            *hy = across ? 0.44f : 0.27f;
            if (first) { *hx = across ? 0.27f : 0.4f; *hy = across ? 0.4f : 0.27f; }
        } else if (pt->kind == PCB_PART_HEADER) {
            *kind = first ? SH_BOX : SH_OCT;
            *hx = *hy = first ? 0.34f : 0.36f;
        } else if (pt->kind == PCB_PART_USB) {
            *kind = SH_ROUND;
            *hx = *hy = 0.3f;
        }
        return;
    }
}

/* a '#' keepout of every layer inside a part's outline (not a mounting hole): a pin of no net (a chip's unused pin, a
 * connector's lug), drawn as a pad; the part, else -1 */
static int dead_pin(const pcb_board *b, int c)
{
    int all = (1 << b->layers) - 1, cx = c % b->w, cy = c / b->w;
    if ((b->keep[c] & all) != all || pcb_pad_at(b, c) >= 0) return -1;
    for (int k = 0; k < b->nparts; k++) {
        const pcb_part *pt = &b->part[k];
        if (cx >= pt->x && cy >= pt->y && cx < pt->x + pt->w && cy < pt->y + pt->h)
            return pt->kind == PCB_PART_HOLE ? -1 : k;
    }
    return -1;
}

/* ---- the pictures that stay -------------------------------------------------------------------------------------- */
static struct {
    uint32_t key;
    int W, H;
    SDL_Texture *under, *over, *smd[2];        /* smd: a white pad across, and up (tinted when drawn) */
    float smd_w[2], smd_h[2];
} K;

static uint32_t hash_scene(const pcb_scene *s, int act)
{
    const uint8_t *p = (const uint8_t *)&s->g->b;
    uint32_t h = 2166136261u;
    for (size_t i = 0; i < sizeof s->g->b; i++) h = (h ^ p[i]) * 16777619u;
    int v[7] = {(int)s->cell, (int)(s->x0 - s->sx), (int)(s->y0 - s->sy), (int)s->sw, (int)s->sh, act, pcb_turned};
    for (int i = 0; i < 7; i++) h = (h ^ (uint32_t)v[i]) * 16777619u;
    return h;
}

static void dimmed(const uint8_t c[3], float k, uint8_t out[3])
{
    for (int i = 0; i < 3; i++) out[i] = (uint8_t)(c[i] * k);
}

#define DIM_K 0.5f

static void make_static(const pcb_scene *s, int act)
{
    uint32_t key = hash_scene(s, act);
    if (K.under && key == K.key) return;
    K.key = key;
    const pcb_board *b = &s->g->b;
    int W = (int)s->sw, H = (int)s->sh;
    K.W = W;
    K.H = H;
    uint8_t *o = malloc((size_t)W * H * 4);
    if (!o) return;
    float q = s->cell;
    pic P = {o, W, H, s->x0 - s->sx, s->y0 - s->sy, q, fmaxf(1.2f, 0.065f * q)};
    /* under the copper: the black, the grid's dots, the keepouts hatched */
    for (int i = 0; i < W * H; i++) {
        o[4 * i] = BG[0]; o[4 * i + 1] = BG[1]; o[4 * i + 2] = BG[2]; o[4 * i + 3] = 255;
    }
    float dr = fmaxf(0.75f, 0.035f * q);
    for (int gy = -3; gy < b->h + 3; gy++)
        for (int gx = -3; gx < b->w + 3; gx++) {
            float x = PX(&P, gx + 0.5f), y = PY(&P, gy + 0.5f);
            if (x < -2 || y < -2 || x > W + 2 || y > H + 2) continue;
            int in = gx >= 0 && gy >= 0 && gx < b->w && gy < b->h;
            shape(o, W, H, x, y, SH_ROUND, dr, 0, DOTS, in ? 1 : 0.5f);
        }
    int all = (1 << b->layers) - 1;
    for (int c = 0; c < b->w * b->h; c++) {
        int m = b->keep[c] & all;
        if (!m) continue;
        int cx = c % b->w, cy = c / b->w, hole = 0;
        for (int k = 0; k < b->nparts; k++) {
            const pcb_part *pt = &b->part[k];
            if (pt->kind == PCB_PART_HOLE && cx >= pt->x && cy >= pt->y && cx < pt->x + pt->w && cy < pt->y + pt->h)
                hole = 1;
        }
        if (hole || dead_pin(b, c) >= 0) continue;
        int x0 = (int)floorf(PX(&P, (float)cx)), y0 = (int)floorf(PY(&P, (float)cy));
        int x1 = (int)floorf(PX(&P, cx + 1.0f)), y1 = (int)floorf(PY(&P, cy + 1.0f));
        int per = (int)fmaxf(4, q / 4.5f), wd = (int)fmaxf(1, per / 4);
        for (int l = 0; l < b->layers; l++) {
            if (!(m >> l & 1)) continue;
            uint8_t col[3];
            const uint8_t *base = m == all ? HATCH : LAYER[lay_ix(l, b->layers)];
            float k = m == all || act < 0 || act == l ? 0.55f : 0.3f;
            dimmed(base, k, col);
            for (int y = y0; y < y1; y++)
                for (int x = x0; x < x1; x++) {
                    if (x < 0 || y < 0 || x >= W || y >= H) continue;
                    int t = (l & 1) ? (x - y) : (x + y);
                    if (((t % per) + per) % per < wd) {
                        uint8_t *px = o + 4 * (y * W + x);
                        px[0] = col[0]; px[1] = col[1]; px[2] = col[2];
                    }
                }
            if (m == all) break;
        }
    }
    ui_free(&K.under);
    K.under = ui_tex(W, H, o);
    /* over the copper: the through-hole pads and their holes, the board's outline, the silkscreen */
    memset(o, 0, (size_t)W * H * 4);
    for (int i = 0; i < b->npads; i++) {
        const pcb_pad *d = &b->pad[i];
        if (d->kind != PCB_PAD_TH) continue;
        int kind;
        float hx, hy, x = PX(&P, d->x + 0.5f), y = PY(&P, d->y + 0.5f);
        pad_shape(b, i, &kind, &hx, &hy);
        shape(o, W, H, x, y, kind, hx * q, hy * q, PAD, 1);
        shape(o, W, H, x, y, SH_ROUND, 0.13f * q, 0, HOLE, 1);
    }
    for (int c = 0; c < b->w * b->h; c++) {     /* the pins of no net: pads of the part's kind, their holes */
        int k = dead_pin(b, c);
        if (k < 0) continue;
        const pcb_part *pt = &b->part[k];
        float x = PX(&P, c % b->w + 0.5f), y = PY(&P, c / b->w + 0.5f);
        int across = lies_across(b, pt);
        if (pt->kind == PCB_PART_DIP)
            shape(o, W, H, x, y, SH_LONG, (across ? 0.27f : 0.44f) * q, (across ? 0.44f : 0.27f) * q, PAD, 1);
        else if (pt->kind == PCB_PART_HEADER) shape(o, W, H, x, y, SH_OCT, 0.36f * q, 0.36f * q, PAD, 1);
        else shape(o, W, H, x, y, SH_ROUND, 0.33f * q, 0, PAD, 1);
        shape(o, W, H, x, y, SH_ROUND, 0.13f * q, 0, HOLE, 1);
    }
    float dl = fmaxf(1.2f, 0.05f * q);
    {
        float ax = PX(&P, 0), ay = PY(&P, 0), bx = PX(&P, (float)b->w), by = PY(&P, (float)b->h);
        pzk_stroke(o, W, H, ax, ay, bx, ay, dl / 2, DIM, 1);
        pzk_stroke(o, W, H, bx, ay, bx, by, dl / 2, DIM, 1);
        pzk_stroke(o, W, H, bx, by, ax, by, dl / 2, DIM, 1);
        pzk_stroke(o, W, H, ax, by, ax, ay, dl / 2, DIM, 1);
    }
    for (int k = 0; k < b->nparts; k++) draw_part(&P, b, &b->part[k]);
    ui_free(&K.over);
    K.over = ui_tex(W, H, o);
    free(o);
    /* the SMD pads' shapes, white */
    for (int a = 0; a < 2; a++) {
        float hx = (a ? 0.22f : 0.42f) * q, hy = (a ? 0.42f : 0.22f) * q;
        int w = (int)ceilf(2 * hx) + 2, h = (int)ceilf(2 * hy) + 2;
        uint8_t *t = ui_buf(w, h);
        memset(t, 0, (size_t)w * h * 4);
        static const uint8_t WHITE[3] = {255, 255, 255};
        shape(t, w, h, w / 2.0f, h / 2.0f, SH_BOX, hx, hy, WHITE, 1);
        ui_free(&K.smd[a]);
        K.smd[a] = ui_tex(w, h, t);
        K.smd_w[a] = (float)w;
        K.smd_h[a] = (float)h;
    }
}

/* ---- the copper, each frame ------------------------------------------------------------------------------------- */
static pzk_rgba rgba(const uint8_t c[3], int a) { return (pzk_rgba){c[0], c[1], c[2], (Uint8)a}; }

static void mix(const uint8_t a[3], const uint8_t b[3], float t, uint8_t out[3])
{
    for (int i = 0; i < 3; i++) out[i] = (uint8_t)(a[i] + (b[i] - a[i]) * t);
}

static float CXs(const pcb_scene *s, int cell) { return s->x0 + (cell % s->g->b.w + 0.5f) * s->cell; }
static float CYs(const pcb_scene *s, int cell) { return s->y0 + (cell / s->g->b.w + 0.5f) * s->cell; }

static float wire_w(const pcb_scene *s, int net)
{
    return (s->g->b.width[net] == PCB_THICK ? 0.5f : 0.25f) * s->cell;
}

static void smd_pad(const pcb_scene *s, int i, const uint8_t c[3])
{
    int kind;
    float hx, hy;
    pad_shape(&s->g->b, i, &kind, &hx, &hy);
    int a = hy > hx;
    SDL_Texture *t = K.smd[a];
    if (!t) return;
    SDL_SetTextureColorMod(t, c[0], c[1], c[2]);
    const pcb_pad *d = &s->g->b.pad[i];
    int cell = d->x + d->y * s->g->b.w;
    float w = K.smd_w[a], h = K.smd_h[a];
    if (fabsf(hx - hy) < 0.01f) w = h = fminf(w, h) * 0.75f + 2;   /* a lone one: square */
    ui_put_c(t, CXs(s, cell), CYs(s, cell), w, h);
    SDL_SetTextureColorMod(t, 255, 255, 255);
}

static void draw_layer(const pcb_scene *s, int l, int act)
{
    const pcb_game *g = s->g;
    const pcb_board *b = &g->b;
    int dim = act >= 0 && l != act;
    const uint8_t *base = LAYER[lay_ix(l, b->layers)];
    uint8_t c[3], hi[3];
    static const uint8_t WHITE[3] = {255, 255, 255};
    if (dim) dimmed(base, DIM_K, c);
    else memcpy(c, base, 3);
    mix(c, WHITE, 0.28f, hi);
    int n = b->w * b->h;
    for (int cell = 0; cell < n; cell++) {
        int net = g->c.cu[l][cell] - 1, lk = g->c.link[l][cell];
        if (net < 0 || !lk) continue;
        const uint8_t *col = !dim && net == s->focus ? hi : c;
        float wd = wire_w(s, net), x = CXs(s, cell), y = CYs(s, cell);
        pzk_dot(x, y, wd, 0, rgba(col, 255), 0);
        for (int d = 0; d < 4; d++) {
            if (!(lk >> d & 1)) continue;
            int nx = cell % b->w + DX[d], ny = cell / b->w + DY[d];
            if (nx < 0 || ny < 0 || nx >= b->w || ny >= b->h) continue;
            int o = nx + ny * b->w;
            pzk_line(x, y, CXs(s, o), CYs(s, o), wd, 0, rgba(col, 255), 0);
        }
    }
    /* the layer's SMD pads, over its wires */
    for (int i = 0; i < b->npads; i++) {
        const pcb_pad *d = &b->pad[i];
        if (d->kind == PCB_PAD_TH || !pcb_pad_on(b, i, l)) continue;
        smd_pad(s, i, dim ? c : base);
    }
}

static void draw_draft(const pcb_scene *s)
{
    if (!s->draft || s->ndraft < 1 || s->focus < 0) return;
    const pcb_board *b = &s->g->b;
    static const uint8_t WHITE[3] = {255, 255, 255};
    uint8_t c[3];
    mix(LAYER[lay_ix(s->layer, b->layers)], WHITE, 0.2f, c);
    float wd = wire_w(s, s->focus);
    int good = s->draft_ok ? s->ndraft : s->ndraft - 1;
    for (int i = 0; i < good; i++) {
        float x = CXs(s, s->draft[i]), y = CYs(s, s->draft[i]);
        pzk_dot(x, y, wd, 0, rgba(c, 255), 0);
        if (i + 1 < good) pzk_line(x, y, CXs(s, s->draft[i + 1]), CYs(s, s->draft[i + 1]), wd, 0, rgba(c, 255), 0);
    }
    if (!s->draft_ok && s->ndraft >= 2) {       /* the refused piece: faint, a red cross where it stops */
        int a = s->draft[s->ndraft - 2], z = s->draft[s->ndraft - 1];
        pzk_line(CXs(s, a), CYs(s, a), CXs(s, z), CYs(s, z), fmaxf(1.5f, 0.1f * s->cell), 0.8f,
                 rgba(WHITE, 110), 0);
    }
}

static void draw_marks(const pcb_scene *s)
{
    static const uint8_t WHITE[3] = {255, 255, 255}, RED[3] = {255, 64, 52};
    float q = s->cell, lw = fmaxf(1.2f, 0.05f * q);
    if (s->draft && s->ndraft >= 1) {           /* Eagle's crosshair on the stroke's end */
        int e = s->draft[s->ndraft - 1];
        float x = CXs(s, e), y = CYs(s, e), r = 1.1f * q, g = 0.36f * q;
        pzk_line(x - r, y, x - g, y, lw, 0.6f, rgba(WHITE, 170), 0);
        pzk_line(x + g, y, x + r, y, lw, 0.6f, rgba(WHITE, 170), 0);
        pzk_line(x, y - r, x, y - g, lw, 0.6f, rgba(WHITE, 170), 0);
        pzk_line(x, y + g, x, y + r, lw, 0.6f, rgba(WHITE, 170), 0);
        if (!s->draft_ok) {
            float k = 0.3f * q;
            pzk_line(x - k, y - k, x + k, y + k, 2.2f * lw, 0.6f, rgba(RED, 255), 0);
            pzk_line(x - k, y + k, x + k, y - k, 2.2f * lw, 0.6f, rgba(RED, 255), 0);
        }
    }
    if (s->bad >= 0 && s->bad < s->g->b.w * s->g->b.h) {   /* a refused move: Eagle's error marker, pulsing */
        float x = CXs(s, s->bad), y = CYs(s, s->bad), p = 0.5f + 0.5f * sinf(s->ms / 70.0f), k = 0.34f * q;
        ui_fill(x - 0.5f * q, y - 0.5f * q, q, q, RED[0], RED[1], RED[2], (Uint8)(50 + 50 * p));
        pzk_line(x - k, y - k, x + k, y + k, 2.2f * lw, 0.6f, rgba(RED, 255), 0);
        pzk_line(x - k, y + k, x + k, y - k, 2.2f * lw, 0.6f, rgba(RED, 255), 0);
    }
}

/* ---- the airwires: each open net's pieces joined by the shortest lines (the rules' ratsnest) ------------------- */
static void draw_airwires(const pcb_scene *s)
{
    static pcb_airwire aw[PCB_AIRWIRES];
    int n = pcb_airwires(s->g, aw);
    for (int i = 0; i < n; i++) {
        int focus = aw[i].net == s->focus;
        float lw = fmaxf(1.2f, (focus ? 0.075f : 0.05f) * s->cell);
        if (aw[i].a == aw[i].b) {
            pcbl_open_ring(CXs(s, aw[i].a), CYs(s, aw[i].a), s->cell, 1.4f * lw, rgba(AIR, focus ? 255 : 215), 0);
            continue;
        }
        pzk_line(CXs(s, aw[i].a), CYs(s, aw[i].a), CXs(s, aw[i].b), CYs(s, aw[i].b), lw, 0.5f,
                 rgba(AIR, focus ? 255 : 215), 0);
    }
}

/* ---- solved: a current along every net from its first pad -------------------------------------------------- */
static int16_t dist[PCB_LAYERS * PCB_CELLS];

static void draw_flow(const pcb_scene *s)
{
    const pcb_game *g = s->g;
    const pcb_board *b = &g->b;
    int n = b->w * b->h, maxd = 1;
    static int queue[PCB_LAYERS * PCB_CELLS];
    for (int i = 0; i < PCB_LAYERS * PCB_CELLS; i++) dist[i] = -1;
    int qh = 0, qt = 0;
    for (int net = 0; net < b->nnets; net++)   /* every net from its first pad, on every layer it has there */
        for (int i = 0; i < b->npads; i++)
            if (b->pad[i].net == net) {
                int c = b->pad[i].x + b->pad[i].y * b->w;
                for (int l = 0; l < b->layers; l++)
                    if (g->c.cu[l][c] == net + 1 && dist[l * PCB_CELLS + c] < 0) {
                        dist[l * PCB_CELLS + c] = 0;
                        queue[qt++] = l * PCB_CELLS + c;
                    }
                break;
            }
    while (qh < qt) {
        int v = queue[qh++], l = v / PCB_CELLS, c = v % PCB_CELLS, lk = g->c.link[l][c];
        for (int d = 0; d < 8; d++) {
            if (!(lk >> d & 1)) continue;
            int nx = c % b->w + DX[d], ny = c / b->w + DY[d];
            if (nx < 0 || ny < 0 || nx >= b->w || ny >= b->h) continue;
            int w2 = l * PCB_CELLS + nx + ny * b->w;
            if (dist[w2] >= 0) continue;
            dist[w2] = (int16_t)(dist[v] + 1);
            if (dist[w2] > maxd) maxd = dist[w2];
            queue[qt++] = w2;
        }
        int cross = g->c.via[c] != 0;
        for (int i = 0; i < b->npads && !cross; i++)
            if (b->pad[i].kind == PCB_PAD_TH && b->pad[i].x + b->pad[i].y * b->w == c) cross = 1;
        if (cross)
            for (int l2 = 0; l2 < b->layers; l2++) {
                int w2 = l2 * PCB_CELLS + c;
                if (l2 == l || g->c.cu[l2][c] != g->c.cu[l][c] || dist[w2] >= 0) continue;
                dist[w2] = dist[v];
                queue[qt++] = w2;
            }
    }
    (void)n;
    float T = 1300, front = s->solved_ms / T * (maxd + 6) - 3;
    if (front > maxd + 3) return;
    static const uint8_t GLOW[3] = {255, 236, 170}, CORE[3] = {255, 255, 240};
    for (int l = 0; l < b->layers; l++)         /* a soft light round the front, a bright core along the wire */
        for (int c = 0; c < b->w * b->h; c++) {
            int v = l * PCB_CELLS + c, lk = g->c.link[l][c];
            if (dist[v] < 0 || !lk) continue;
            int net = g->c.cu[l][c] - 1;
            float wd = wire_w(s, net < 0 ? 0 : net), e = front - dist[v], k = expf(-e * e / 2.5f);
            if (k >= 0.03f) pzk_dot(CXs(s, c), CYs(s, c), wd * 1.4f, 0.55f * s->cell, rgba(GLOW, (int)(120 * k)), 1);
            for (int d = 0; d < 4; d++) {
                if (!(lk >> d & 1)) continue;
                int nx = c % b->w + DX[d], ny = c / b->w + DY[d];
                if (nx < 0 || ny < 0 || nx >= b->w || ny >= b->h) continue;
                int o = nx + ny * b->w, w2 = l * PCB_CELLS + o;
                if (dist[w2] < 0) continue;
                float at = (dist[v] + dist[w2]) / 2.0f, kk = expf(-(front - at) * (front - at) / 2.5f);
                if (kk < 0.03f) continue;
                pzk_line(CXs(s, c), CYs(s, c), CXs(s, o), CYs(s, o), wd * 0.45f, 1.0f, rgba(CORE, (int)(230 * kk)), 0);
            }
        }
}

/* ---- the scene -------------------------------------------------------------------------------------------------- */
/* the room: Eagle's black, the grid's dots running on past the board (faint) */
static void eagle_backdrop(const pcb_scene *s)
{
    static SDL_Texture *t;
    static int kw, kh, kq, kx, ky;
    int W = (int)s->sw, H = (int)s->sh, q = (int)s->cell;
    if (W < 1 || H < 1 || q < 2) return;
    int ox = (int)floorf(s->x0 - s->sx) % q, oy = (int)floorf(s->y0 - s->sy) % q;
    if (ox < 0) ox += q;
    if (oy < 0) oy += q;
    if (!t || kw != W || kh != H || kq != q || kx != ox || ky != oy) {
        kw = W; kh = H; kq = q; kx = ox; ky = oy;
        uint8_t *o = malloc((size_t)W * H * 4);
        if (!o) return;
        for (int i = 0; i < W * H; i++) {
            o[4 * i] = BG[0]; o[4 * i + 1] = BG[1]; o[4 * i + 2] = BG[2]; o[4 * i + 3] = 255;
        }
        float dr = fmaxf(0.75f, 0.035f * q);
        for (float y = oy + q / 2.0f; y < H; y += q)
            for (float x = ox + q / 2.0f; x < W; x += q) shape(o, W, H, x, y, SH_ROUND, dr, 0, DOTS, 0.5f);
        ui_free(&t);
        t = ui_tex(W, H, o);
        free(o);
    }
    if (t) ui_put(t, s->sx, s->sy, (float)W, (float)H);
}

static void eagle_board(const pcb_scene *s)
{
    const pcb_game *g = s->g;
    const pcb_board *b = &g->b;
    int act = s->solved_ms ? -1 : s->layer;
    make_static(s, act);
    if (K.under) ui_put(K.under, s->sx, s->sy, (float)K.W, (float)K.H);
    /* the layers from the bottom up, the one drawn on last (over the others) */
    for (int l = b->layers - 1; l >= 0; l--)
        if (l != act) draw_layer(s, l, act);
    if (act >= 0) {
        draw_layer(s, act, act);
        draw_draft(s);
    }
    /* the vias: green rings, their holes */
    float q = s->cell;
    for (int c = 0; c < b->w * b->h; c++) {
        int net = g->c.via[c] - 1;
        if (net < 0) continue;
        float r = (b->width[net] == PCB_THICK ? 0.68f : 0.56f) * q;
        pzk_dot(CXs(s, c), CYs(s, c), r, 0, rgba(PAD, 255), 0);
        pzk_dot(CXs(s, c), CYs(s, c), 0.2f * q, 0, rgba(HOLE, 255), 0);
    }
    draw_airwires(s);
    if (K.over) ui_put(K.over, s->sx, s->sy, (float)K.W, (float)K.H);
    draw_marks(s);
    if (s->solved_ms) draw_flow(s);
}

const pcb_look pcb_look_eagle = {"eagle", eagle_backdrop, eagle_board, eagle_rgb, NULL};
