/*
 * Trace Route, the "fab" look: the board as it comes back from the fab, the one held in the hand. Soldermask over
 * FR4; the copper of the layer drawn on seen through it, raised and lighter, the mask's sheen along its edges; the
 * other layers' copper faint behind it (an x-ray, each its own tint); pads and vias bare metal (HASL silver or ENIG
 * gold), their drills open to the table under the board; the white silkscreen (the parts' outlines, their names); the
 * routed outline, its corners round, a breakaway tab's mouse bites on each side; two fiducials. The airwires: a fine
 * pale dashed line, as a pick-and-place overlay. The stroke being drawn: fresh copper, before the mask. Solved: the
 * board powers up, its LEDs glow and a light runs once along each net.
 * Four skins, the player's choice: void pcb_fab_palette(int p) (0 green and HASL, 1 OSH Park purple and gold,
 * 2 matte black and gold, 3 blue and HASL), at once; the game declares it extern. PCB_FAB=green|purple|black|blue in
 * the environment overrides it (the screenshots).
 * The board's picture is painted only when the board, its copper, the layer or the layout changes, and kept (two
 * slots: the loupe draws the scene at another size); a frame puts it and draws the few live things over it.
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

/* ---- the fabs' colours ------------------------------------------------------------------------------------------- */
typedef struct {
    uint8_t mask[3], cu[3], edge[3], silk[3], metal[3], hi[3], led[3];
    float gloss;                                /* the mask's sheen (glossy green, matte black) */
    int hasl;                                   /* 1: HASL (silver, lumpy), 0: ENIG (gold, flat) */
} fab_pal;

static const fab_pal PALS[4] = {
    /* classic green, HASL; a red LED */
    {{18, 82, 44}, {60, 126, 56}, {200, 190, 140}, {240, 242, 232}, {188, 192, 198}, {252, 253, 255}, {255, 64, 36},
     0.10f, 1},
    /* OSH Park purple, ENIG */
    {{70, 34, 104}, {132, 84, 164}, {205, 186, 146}, {246, 242, 248}, {214, 170, 84}, {255, 238, 176},
     {80, 255, 120}, 0.09f, 0},
    /* matte black, ENIG */
    {{24, 25, 28}, {54, 57, 62}, {150, 140, 112}, {236, 236, 230}, {210, 168, 82}, {255, 234, 168}, {110, 190, 255},
     0.035f, 0},
    /* blue, HASL */
    {{18, 56, 132}, {54, 108, 188}, {200, 190, 140}, {242, 244, 248}, {190, 194, 200}, {252, 253, 255},
     {255, 168, 40}, 0.10f, 1},
};

static int pal_chosen = -1;                     /* the player's skin (pcb_fab_palette), -1: PCB_FAB's or green */

/* the skin the player chose: 0 green, 1 purple, 2 black, 3 blue (the picture is painted again at the next frame:
 * the palette is part of its key) */
void pcb_fab_palette(int p)
{
    pal_chosen = p >= 0 && p < 4 ? p : 0;
}

static int pal_pick(void)                       /* PCB_FAB in the environment first (the screenshots) */
{
    static int env = -2;
    if (env == -2) {
        const char *e = getenv("PCB_FAB");
        env = !e || !*e ? -1 : !strcmp(e, "purple") ? 1 : !strcmp(e, "black") ? 2 : !strcmp(e, "blue") ? 3 : 0;
    }
    return env >= 0 ? env : pal_chosen >= 0 ? pal_chosen : 0;
}

/* the layers' own colours (the buttons, the x-ray's tints): top amber, bottom sky blue, inner pink and teal */
static uint32_t fab_layer_rgb(int layer, int layers)
{
    if (layer <= 0) return 0xf0a53c;
    if (layer >= layers - 1) return 0x4aa8ff;
    return layer == 1 ? 0xff6f9e : 0x5fe0c8;
}

/* ---- the kept picture -------------------------------------------------------------------------------------------- */
static const int DX[8] = {1, 1, 0, -1, -1, -1, 0, 1}, DY[8] = {0, 1, 1, 1, 0, -1, -1, -1};

typedef struct { float cx, cy, hx, hy, rr, drill; int layer; } fab_pad;   /* layer -1: every layer (through-hole) */

typedef struct {
    int on;
    unsigned age;
    /* the key */
    pcb_board b;
    pcb_copper c;
    float cell, fx, fy, M;
    int pal, layer, turned;                     /* turned: the silkscreen's words run up the picture */
    int base_ok;
    /* the picture: W x H, the grid's top left at (gx, gy) in it; its top left on the screen at the grid's corner less
     * (gx, gy) */
    int W, H;
    float gx, gy, R;
    uint8_t *base, *silk;                       /* the bare board on its shadow (RGBA), the silkscreen (coverage) */
    uint8_t *out, *cu, *op;                     /* the picture, each layer's copper, the mask's openings (kept) */
    SDL_Texture *t;
    /* what the frames draw live */
    int nair;
    pcb_airwire air[PCB_AIRWIRES];
    int16_t dist[PCB_LAYERS][PCB_CELLS];        /* the light's way from each net's first pad (steps), -1 none */
    int maxd[PCB_NETS];
    int nled;
    float led[8][2];                            /* the LEDs (picture pixels) */
} fab_slot;

#define SLOTS 2
static fab_slot slots[SLOTS];
static unsigned clock_age;

static inline float sq(float v) { return v * v; }

/* a rounded box's signed distance (negative inside) */
static inline float sd_rbox(float px, float py, float cx, float cy, float hx, float hy, float r)
{
    float qx = fabsf(px - cx) - (hx - r), qy = fabsf(py - cy) - (hy - r);
    return hypotf(qx > 0 ? qx : 0, qy > 0 ? qy : 0) + fminf(fmaxf(qx, qy), 0) - r;
}

static inline float seg_dist(float x, float y, float ax, float ay, float bx, float by)
{
    float dx = bx - ax, dy = by - ay, l2 = dx * dx + dy * dy, t = 0;
    if (l2 > 0) t = clampf(((x - ax) * dx + (y - ay) * dy) / l2, 0, 1);
    return hypotf(x - ax - t * dx, y - ay - t * dy);
}

/* the masks are painted inside this rectangle only (pixels, [x0, x1) x [y0, y1)): a move repaints its own corner */
static int CLIP[4] = {0, 0, 1 << 30, 1 << 30};

static void clip_to(int *x0, int *y0, int *x1, int *y1, int W, int H)   /* x1, y1: the last one, inclusive */
{
    if (*x0 < CLIP[0]) *x0 = CLIP[0];
    if (*y0 < CLIP[1]) *y0 = CLIP[1];
    if (*x0 < 0) *x0 = 0;
    if (*y0 < 0) *y0 = 0;
    if (*x1 > CLIP[2] - 1) *x1 = CLIP[2] - 1;
    if (*y1 > CLIP[3] - 1) *y1 = CLIP[3] - 1;
    if (*x1 > W - 1) *x1 = W - 1;
    if (*y1 > H - 1) *y1 = H - 1;
}

/* a capsule (a segment r around) into a coverage mask: the most of what covers each pixel */
static void mask_seg(uint8_t *m, int W, int H, float ax, float ay, float bx, float by, float r)
{
    int x0 = (int)floorf(fminf(ax, bx) - r - 1), x1 = (int)ceilf(fmaxf(ax, bx) + r + 1);
    int y0 = (int)floorf(fminf(ay, by) - r - 1), y1 = (int)ceilf(fmaxf(ay, by) + r + 1);
    clip_to(&x0, &y0, &x1, &y1, W, H);
    float dx = bx - ax, dy = by - ay, l2 = dx * dx + dy * dy, in2 = r > 0.5f ? sq(r - 0.5f) : 0, out2 = sq(r + 0.5f);
    for (int y = y0; y <= y1; y++)
        for (int x = x0; x <= x1; x++) {
            float px = x + 0.5f - ax, py = y + 0.5f - ay, t = l2 > 0 ? clampf((px * dx + py * dy) / l2, 0, 1) : 0;
            float d2 = sq(px - t * dx) + sq(py - t * dy);
            if (d2 >= out2) continue;
            uint8_t v = d2 <= in2 ? 255 : (uint8_t)(clampf(r - sqrtf(d2) + 0.5f, 0, 1) * 255 + 0.5f);
            if (v > m[y * W + x]) m[y * W + x] = v;
        }
}

static void mask_box(uint8_t *m, int W, int H, float cx, float cy, float hx, float hy, float rr, float grow)
{
    hx += grow, hy += grow, rr += grow;
    int x0 = (int)floorf(cx - hx - 1), x1 = (int)ceilf(cx + hx + 1), y0 = (int)floorf(cy - hy - 1),
        y1 = (int)ceilf(cy + hy + 1);
    clip_to(&x0, &y0, &x1, &y1, W, H);
    for (int y = y0; y <= y1; y++)
        for (int x = x0; x <= x1; x++) {
            float c = clampf(0.5f - sd_rbox(x + 0.5f, y + 0.5f, cx, cy, hx, hy, rr), 0, 1);
            uint8_t v = (uint8_t)(c * 255 + 0.5f);
            if (v > m[y * W + x]) m[y * W + x] = v;
        }
}

/* ---- the silkscreen (grid units: cells, from the grid's top left) ------------------------------------------------- */
static float SW_;                               /* the ink's width, pixels */

static void silk_seg(fab_slot *S, float ax, float ay, float bx, float by)
{
    float q = S->cell;
    mask_seg(S->silk, S->W, S->H, S->gx + ax * q, S->gy + ay * q, S->gx + bx * q, S->gy + by * q, SW_ / 2);
}

static void silk_rect(fab_slot *S, float x0, float y0, float x1, float y1)
{
    silk_seg(S, x0, y0, x1, y0);
    silk_seg(S, x1, y0, x1, y1);
    silk_seg(S, x1, y1, x0, y1);
    silk_seg(S, x0, y1, x0, y0);
}

/* an arc round (cx, cy), r, from a0 to a1 (degrees, clockwise from the right: y down) */
static void silk_arc(fab_slot *S, float cx, float cy, float r, float a0, float a1)
{
    int n = (int)fmaxf(6, fabsf(a1 - a0) / 12);
    float px = cx + r * cosf(a0 * ART_PI / 180), py = cy + r * sinf(a0 * ART_PI / 180);
    for (int i = 1; i <= n; i++) {
        float a = (a0 + (a1 - a0) * i / n) * ART_PI / 180, x = cx + r * cosf(a), y = cy + r * sinf(a);
        silk_seg(S, px, py, x, y);
        px = x, py = y;
    }
}

static void silk_dot(fab_slot *S, float cx, float cy, float r)
{
    float q = S->cell;
    mask_box(S->silk, S->W, S->H, S->gx + cx * q, S->gy + cy * q, r * q, r * q, r * q, 0);
}

extern int pcb_turned;                          /* pcbroute.c: 1 the board's picture is turned a quarter clockwise */
static int TURN;                                /* the silkscreen being painted for a turned board: its words run up
                                                 * the picture, so they read upright on the screen */

/* a word in the silkscreen's sans, centred on (cx, cy) (picture pixels), px high */
static void silk_text_px(fab_slot *S, const char *s, float cx, float cy, float px)
{
    static const uint8_t white[3] = {255, 255, 255};
    int bold = px < 13;
    int tw = text_line(s, px, bold, white, NULL, 0, 0, 0, 0);
    int th = (int)ceilf(px * 1.5f) + 2;
    if (tw <= 0 || tw > 2000) return;
    tw += 4;
    uint8_t *t = calloc((size_t)tw * th, 4);
    if (!t) return;
    text_line(s, px, bold, white, t, tw, th, 2, 1);
    int ink0 = th, ink1 = -1;                   /* centre on the ink, not the line box */
    for (int y = 0; y < th; y++)
        for (int x = 0; x < tw; x++)
            if (t[4 * (y * tw + x) + 3] > 60) { if (y < ink0) ink0 = y; if (y > ink1) ink1 = y; }
    if (ink1 < 0) { free(t); return; }
    int ox = (int)floorf(cx - tw / 2.0f + 0.5f), oy = (int)floorf(cy - (ink0 + ink1 + 1) / 2.0f + 0.5f);
    if (TURN) {                                 /* a quarter counterclockwise: the line's start at the bottom */
        ox = (int)floorf(cx - (ink0 + ink1 + 1) / 2.0f + 0.5f), oy = (int)floorf(cy - tw / 2.0f + 0.5f);
    }
    for (int y = 0; y < th; y++)
        for (int x = 0; x < tw; x++) {
            int X = ox + x, Y = oy + y;
            if (TURN) X = ox + y, Y = oy + tw - 1 - x;
            if (X < 0 || Y < 0 || X >= S->W || Y >= S->H) continue;
            uint8_t a = t[4 * (y * tw + x) + 3], *m = S->silk + Y * S->W + X;
            if (a > *m) *m = a;
        }
    free(t);
}

static float text_px(const fab_slot *S) { return clampf(0.40f * S->cell, 7.5f, 22); }

static float text_w(const char *s, float px)
{
    static const uint8_t white[3] = {255, 255, 255};
    return (float)text_line(s, px, px < 13, white, NULL, 0, 0, 0, 0);
}

/* is the rectangle (grid units) clear of pads and of other parts, and on the board? */
static float spot_cost(const fab_slot *S, int self, float x0, float y0, float x1, float y1)
{
    const pcb_board *b = &S->b;
    float m = S->M / S->cell * 0.85f, cost = 0;
    if (x0 < -m || y0 < -m || x1 > b->w + m || y1 > b->h + m) return 1e9f;
    for (int i = 0; i < b->npads; i++) {
        float px = b->pad[i].x + 0.5f, py = b->pad[i].y + 0.5f;
        if (px + 0.38f > x0 && px - 0.38f < x1 && py + 0.38f > y0 && py - 0.38f < y1) cost += 10;
    }
    for (int i = 0; i < b->nparts; i++) {
        if (i == self) continue;
        const pcb_part *p = &b->part[i];
        if (p->x + p->w > x0 && p->x < x1 && p->y + p->h > y0 && p->y < y1) cost += 3;
    }
    return cost;
}

/* does a word fit in a body w x h cells (its height `tall` px across, `side` cells spare along it)? */
static int fits(const fab_slot *S, float w, float h, const char *ref, float px, float tall, float side)
{
    float q = S->cell, along = text_w(ref, px) + side * q, across = px * tall;
    return TURN ? h * q > along && w * q > across : w * q > along && h * q > across;
}

static void paint_silk_part(fab_slot *S, int k)
{
    const pcb_board *b = &S->b;
    const pcb_part *p = &b->part[k];
    float x0 = p->x, y0 = p->y, x1 = p->x + p->w, y1 = p->y + p->h, cx = (x0 + x1) / 2, cy = (y0 + y1) / 2;
    int horiz = p->w >= p->h;                   /* the long way */
    /* the pads under it: on its rows (top and bottom), its columns, or all round */
    int top = 0, bot = 0, lft = 0, rgt = 0, n = 0;
    for (int i = 0; i < b->npads; i++) {
        const pcb_pad *d = &b->pad[i];
        if (d->x < p->x || d->x >= x1 || d->y < p->y || d->y >= y1) continue;
        n++;
        top += d->y == p->y, bot += d->y == p->y + p->h - 1, lft += d->x == p->x, rgt += d->x == p->x + p->w - 1;
    }
    int rows = n && top + bot == n && p->h >= 2, cols = !rows && n && lft + rgt == n && p->w >= 2;
    float pcx = cx, pcy = cy;                   /* its pads' middle */
    if (n) {
        pcx = pcy = 0;
        for (int i = 0; i < b->npads; i++) {
            const pcb_pad *d = &b->pad[i];
            if (d->x >= p->x && d->x < x1 && d->y >= p->y && d->y < y1) pcx += d->x + 0.5f, pcy += d->y + 0.5f;
        }
        pcx /= n, pcy /= n;
    }
    float tx = cx, ty = cy, px = text_px(S);
    int inside = 0;
    const char *ref = p->ref;
    switch (p->kind) {
    case PCB_PART_DIP:
    case PCB_PART_SOIC: {
        float bx0 = x0 + 0.06f, bx1 = x1 - 0.06f, by0 = y0 + 0.06f, by1 = y1 - 0.06f;
        if (rows && p->h >= 3) by0 = y0 + 1.02f, by1 = y1 - 1.02f;
        else if (cols && p->w >= 3) bx0 = x0 + 1.02f, bx1 = x1 - 1.02f;
        if (rows && p->h == 3) by0 = y0 + 0.98f, by1 = y1 - 0.98f;
        if (cols && p->w == 3) bx0 = x0 + 0.98f, bx1 = x1 - 0.98f;
        int notch = p->rot & 3;                 /* the pin 1 end: 0 left, 1 top, 2 right, 3 bottom */
        if (p->kind == PCB_PART_DIP) {
            float r = 0.2f;
            float mx = (bx0 + bx1) / 2, my = (by0 + by1) / 2;
            /* the outline, the notch cut in its pin 1 end */
            if (notch == 0) {
                silk_seg(S, bx0, by0, bx1, by0), silk_seg(S, bx1, by0, bx1, by1), silk_seg(S, bx1, by1, bx0, by1);
                silk_seg(S, bx0, by0, bx0, my - r), silk_seg(S, bx0, my + r, bx0, by1);
                silk_arc(S, bx0, my, r, -90, 90);
            } else if (notch == 2) {
                silk_seg(S, bx0, by0, bx1, by0), silk_seg(S, bx0, by0, bx0, by1), silk_seg(S, bx1, by1, bx0, by1);
                silk_seg(S, bx1, by0, bx1, my - r), silk_seg(S, bx1, my + r, bx1, by1);
                silk_arc(S, bx1, my, r, 90, 270);
            } else if (notch == 1) {
                silk_seg(S, bx0, by0, bx0, by1), silk_seg(S, bx1, by0, bx1, by1), silk_seg(S, bx0, by1, bx1, by1);
                silk_seg(S, bx0, by0, mx - r, by0), silk_seg(S, mx + r, by0, bx1, by0);
                silk_arc(S, mx, by0, r, 0, 180);
            } else {
                silk_seg(S, bx0, by0, bx0, by1), silk_seg(S, bx1, by0, bx1, by1), silk_seg(S, bx0, by0, bx1, by0);
                silk_seg(S, bx0, by1, mx - r, by1), silk_seg(S, mx + r, by1, bx1, by1);
                silk_arc(S, mx, by1, r, 180, 360);
            }
        } else {
            silk_rect(S, bx0, by0, bx1, by1);
            float dx = notch == 2 ? bx1 - 0.22f : bx0 + 0.22f, dy = notch == 3 ? by0 + 0.22f : by1 - 0.22f;
            if (notch == 1) dy = by0 + 0.22f;
            if (notch == 2) dy = by0 + 0.22f;
            if (notch == 3) dx = bx1 - 0.22f;
            silk_dot(S, dx, dy, 0.08f);
        }
        tx = (bx0 + bx1) / 2, ty = (by0 + by1) / 2;
        inside = fits(S, bx1 - bx0, by1 - by0, ref, px, 1.05f, 0.3f);
        break;
    }
    case PCB_PART_QFP: {
        float bx0 = x0 + (p->w >= 4 ? 0.95f : 0.1f), bx1 = x1 - (p->w >= 4 ? 0.95f : 0.1f);
        float by0 = y0 + (p->h >= 4 ? 0.95f : 0.1f), by1 = y1 - (p->h >= 4 ? 0.95f : 0.1f), c = 0.3f;
        silk_seg(S, bx0 + c, by0, bx1, by0), silk_seg(S, bx1, by0, bx1, by1), silk_seg(S, bx1, by1, bx0, by1);
        silk_seg(S, bx0, by1, bx0, by0 + c), silk_seg(S, bx0, by0 + c, bx0 + c, by0);
        silk_dot(S, bx0 + 0.3f, by0 + 0.3f, 0.09f);
        tx = (bx0 + bx1) / 2, ty = (by0 + by1) / 2;
        inside = fits(S, bx1 - bx0, by1 - by0, ref, px, 1.05f, 0.3f);
        break;
    }
    case PCB_PART_RES:
    case PCB_PART_DIODE:
    case PCB_PART_CAP: {
        float a, z;                             /* the body between the end pads, along the long way */
        if (horiz) {
            a = x0 + (p->w >= 3 ? 0.92f : 0.05f), z = x1 - (p->w >= 3 ? 0.92f : 0.05f);
            float h = p->w >= 3 ? 0.24f : 0.45f;
            if (p->kind == PCB_PART_CAP && p->w >= 3) {      /* a ceramic disc: two plates */
                silk_seg(S, cx - 0.12f, cy - 0.32f, cx - 0.12f, cy + 0.32f);
                silk_seg(S, cx + 0.12f, cy - 0.32f, cx + 0.12f, cy + 0.32f);
                silk_seg(S, a, cy, cx - 0.12f, cy), silk_seg(S, cx + 0.12f, cy, z, cy);
            } else silk_rect(S, a, cy - h, z, cy + h);
            if (p->kind == PCB_PART_DIODE) {                 /* the cathode's band */
                float bx = (p->rot & 2) ? a + 0.18f : z - 0.18f, e = (p->rot & 2) ? 0.07f : -0.07f;
                silk_seg(S, bx, cy - h, bx, cy + h);
                silk_seg(S, bx + e, cy - h, bx + e, cy + h);
            }
        } else {
            a = y0 + (p->h >= 3 ? 0.92f : 0.05f), z = y1 - (p->h >= 3 ? 0.92f : 0.05f);
            float h = p->h >= 3 ? 0.24f : 0.45f;
            if (p->kind == PCB_PART_CAP && p->h >= 3) {
                silk_seg(S, cx - 0.32f, cy - 0.12f, cx + 0.32f, cy - 0.12f);
                silk_seg(S, cx - 0.32f, cy + 0.12f, cx + 0.32f, cy + 0.12f);
                silk_seg(S, cx, a, cx, cy - 0.12f), silk_seg(S, cx, cy + 0.12f, cx, z);
            } else silk_rect(S, cx - h, a, cx + h, z);
            if (p->kind == PCB_PART_DIODE) {
                float by = (p->rot & 2) ? a + 0.18f : z - 0.18f, e = (p->rot & 2) ? 0.07f : -0.07f;
                silk_seg(S, cx - h, by, cx + h, by);
                silk_seg(S, cx - h, by + e, cx + h, by + e);
            }
        }
        break;
    }
    case PCB_PART_ELCAP: {
        float r = fminf(p->w, p->h) / 2 - 0.04f;
        if (n) {                                /* round its pads (their middle), wide enough to hold them */
            float sx = 0, sy = 0, span = 0;
            for (int i = 0; i < b->npads; i++) {
                const pcb_pad *d = &b->pad[i];
                if (d->x < p->x || d->x >= x1 || d->y < p->y || d->y >= y1) continue;
                sx += d->x + 0.5f, sy += d->y + 0.5f;
            }
            cx = sx / n, cy = sy / n;
            for (int i = 0; i < b->npads; i++) {
                const pcb_pad *d = &b->pad[i];
                if (d->x < p->x || d->x >= x1 || d->y < p->y || d->y >= y1) continue;
                span = fmaxf(span, hypotf(d->x + 0.5f - cx, d->y + 0.5f - cy));
            }
            r = fmaxf(r, span + 0.5f);
        }
        silk_arc(S, cx, cy, r, 0, 360);
        x0 = cx - r, x1 = cx + r, y0 = cy - r, y1 = cy + r;
        /* the minus side shaded (hatched), the plus marked */
        int neg = (p->rot & 3);                 /* the minus side: 0 right, 1 bottom, 2 left, 3 top */
        for (int i = 1; i <= 3; i++) {
            float t = r - 0.07f * i * (r / 0.5f) * 0.9f, c = sqrtf(fmaxf(0, r * r - t * t));
            if (neg == 0) silk_seg(S, cx + t, cy - c, cx + t, cy + c);
            if (neg == 2) silk_seg(S, cx - t, cy - c, cx - t, cy + c);
            if (neg == 1) silk_seg(S, cx - c, cy + t, cx + c, cy + t);
            if (neg == 3) silk_seg(S, cx - c, cy - t, cx + c, cy - t);
        }
        float ux = neg == 0 ? -1 : neg == 2 ? 1 : 0, uy = neg == 1 ? -1 : neg == 3 ? 1 : 0;
        float pr = r * 0.6f;                    /* the plus, inside on the plus side, off the pad */
        float pxx = cx + ux * pr + (uy ? -0.55f * r : 0), pyy = cy + uy * pr + (ux ? -0.55f * r : 0);
        silk_seg(S, pxx - 0.13f, pyy, pxx + 0.13f, pyy), silk_seg(S, pxx, pyy - 0.13f, pxx, pyy + 0.13f);
        break;
    }
    case PCB_PART_LED: {
        float r = fminf(fmaxf(p->w, p->h) / 2, 1.0f) * 0.86f;
        if (r < 0.45f) r = 0.45f;
        cx = pcx, cy = pcy;
        int side = p->rot & 3;                  /* the flat (cathode) side: 0 right, 1 bottom, 2 left, 3 top */
        float fa = side * 90.0f;
        silk_arc(S, cx, cy, r, fa + 35, fa + 325);
        x0 = cx - r, x1 = cx + r, y0 = cy - r, y1 = cy + r;
        float c = r * cosf(35 * ART_PI / 180), s = r * sinf(35 * ART_PI / 180);
        float ex = cosf(fa * ART_PI / 180), ey = sinf(fa * ART_PI / 180);
        silk_seg(S, cx + ex * c - ey * s, cy + ey * c + ex * s, cx + ex * c + ey * s, cy + ey * c - ex * s);
        break;
    }
    case PCB_PART_XTAL: {
        float h = horiz ? fminf(p->h / 2.0f, 0.5f) - 0.04f : fminf(p->w / 2.0f, 0.5f) - 0.04f;
        if (horiz) {
            silk_seg(S, x0 + h + 0.02f, cy - h, x1 - h - 0.02f, cy - h);
            silk_seg(S, x0 + h + 0.02f, cy + h, x1 - h - 0.02f, cy + h);
            silk_arc(S, x0 + h + 0.02f, cy, h, 90, 270), silk_arc(S, x1 - h - 0.02f, cy, h, -90, 90);
        } else {
            silk_seg(S, cx - h, y0 + h + 0.02f, cx - h, y1 - h - 0.02f);
            silk_seg(S, cx + h, y0 + h + 0.02f, cx + h, y1 - h - 0.02f);
            silk_arc(S, cx, y0 + h + 0.02f, h, 180, 360), silk_arc(S, cx, y1 - h - 0.02f, h, 0, 180);
        }
        break;
    }
    case PCB_PART_HEADER:
        silk_rect(S, x0 + 0.03f, y0 + 0.03f, x1 - 0.03f, y1 - 0.03f);
        break;
    case PCB_PART_USB: {
        silk_rect(S, x0 + 0.04f, y0 + 0.04f, x1 - 0.04f, y1 - 0.04f);
        float g = 0.18f;                        /* the shell's lip, where the plug goes in */
        if (p->w >= p->h) silk_seg(S, x0 + g, y0 + 0.04f + g, x1 - g, y0 + 0.04f + g);
        else silk_seg(S, x0 + 0.04f + g, y0 + g, x0 + 0.04f + g, y1 - g);
        tx = cx, ty = cy;
        inside = fits(S, p->w, p->h, ref, px, 1.6f, 0.4f);
        break;
    }
    case PCB_PART_TRANSISTOR: {
        float r = (horiz ? p->w : p->h) / 2.0f - 0.04f;
        int flat = p->rot & 3;                  /* the flat face: 0 bottom, 1 left, 2 top, 3 right */
        float off = fminf(0.5f, 0.8f * r);
        float fx = flat == 1 ? -off : flat == 3 ? off : 0, fy = flat == 0 ? off : flat == 2 ? -off : 0;
        float c = sqrtf(fmaxf(0, r * r - off * off)), ang = acosf(off / r) * 180 / ART_PI;
        float mid = flat == 0 ? 270 : flat == 1 ? 0 : flat == 2 ? 90 : 180;   /* the round face, away from the flat */
        silk_arc(S, cx, cy, r, mid - (180 - ang), mid + (180 - ang));
        x0 = cx - r, x1 = cx + r, y0 = cy - r, y1 = cy + r;   /* its name beside the round outline */
        if (fy) silk_seg(S, cx - c, cy + fy, cx + c, cy + fy);
        else silk_seg(S, cx + fx, cy - c, cx + fx, cy + c);
        break;
    }
    case PCB_PART_HOLE:
        return;                                 /* a bare plated hole: no ink, no name */
    default:
        silk_rect(S, x0 + 0.05f, y0 + 0.05f, x1 - 0.05f, y1 - 0.05f);
        break;
    }
    if (!ref[0]) return;
    float q = S->cell;
    if (!inside) {                              /* beside it: the best clear spot */
        float tw = (text_w(ref, px) + 2) / q, th = px * 1.05f / q, best = 1e9f;
        if (TURN) { float t = tw; tw = th, th = t; }   /* the word runs up the picture */
        float cand[8][2] = {{cx, y0 - th / 2 - 0.06f}, {cx, y1 + th / 2 + 0.06f}, {x0 - tw / 2 - 0.1f, cy},
                            {x1 + tw / 2 + 0.1f, cy}, {x0 + tw / 2, y0 - th / 2 - 0.06f},
                            {x1 - tw / 2, y1 + th / 2 + 0.06f}, {x1 - tw / 2, y0 - th / 2 - 0.06f},
                            {x0 + tw / 2, y1 + th / 2 + 0.06f}};
        for (int i = 0; i < 8; i++) {
            float c = spot_cost(S, k, cand[i][0] - tw / 2, cand[i][1] - th / 2, cand[i][0] + tw / 2,
                                cand[i][1] + th / 2) + i * 0.1f;
            if (c < best) best = c, tx = cand[i][0], ty = cand[i][1];
        }
        if (best >= 1e8f) tx = cx, ty = cy;
    }
    silk_text_px(S, ref, S->gx + tx * q, S->gy + ty * q, px);
}

/* ---- the pads ---------------------------------------------------------------------------------------------------- */
static int part_of(const pcb_board *b, int x, int y)
{
    for (int i = 0; i < b->nparts; i++) {
        const pcb_part *p = &b->part[i];
        if (x >= p->x && x < p->x + p->w && y >= p->y && y < p->y + p->h) return i;
    }
    return -1;
}

/* the pad of a part nearest its pin 1 corner */
static int pin1(const pcb_board *b, const pcb_part *p)
{
    static const float DIPC[4][2] = {{0, 1}, {0, 0}, {1, 0}, {1, 1}}, HDRC[4][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 1}};
    const float *c = p->kind == PCB_PART_DIP || p->kind == PCB_PART_SOIC ? DIPC[p->rot & 3] : HDRC[p->rot & 3];
    float tx = p->x + c[0] * (p->w - 1), ty = p->y + c[1] * (p->h - 1), best = 1e9f;
    int k = -1;
    for (int i = 0; i < b->npads; i++) {
        const pcb_pad *d = &b->pad[i];
        if (d->x < p->x || d->x >= p->x + p->w || d->y < p->y || d->y >= p->y + p->h) continue;
        float dd = sq(d->x - tx) + sq(d->y - ty);
        if (dd < best) best = dd, k = i;
    }
    return k;
}

/* an unused pin of a chip: a cell kept out on every layer, no pad, inside a part (not a hole), on the line of its
 * pads (its rows of pins, or its edges all round): drawn as a pad of no net. Its kind (*kind): its pins'. */
static int unused_pin(const pcb_board *b, int cell, int *kind)
{
    int all = (1 << b->layers) - 1, x = cell % b->w, y = cell / b->w;
    if ((b->keep[cell] & all) != all || pcb_pad_at(b, cell) >= 0) return 0;
    int k = part_of(b, x, y);
    if (k < 0 || b->part[k].kind == PCB_PART_HOLE) return 0;
    const pcb_part *p = &b->part[k];
    int n = 0, rows = 0, cols = 0, x1 = p->x + p->w - 1, y1 = p->y + p->h - 1;
    *kind = PCB_PAD_TH;
    for (int i = 0; i < b->npads; i++) {
        const pcb_pad *d = &b->pad[i];
        if (d->x < p->x || d->x > x1 || d->y < p->y || d->y > y1) continue;
        n++, *kind = d->kind;
        rows += d->y == p->y || d->y == y1, cols += d->x == p->x || d->x == x1;
    }
    if (!n) return 0;
    if (rows == n && p->h >= 2 && cols < n) return y == p->y || y == y1;   /* its pins in rows */
    if (cols == n && p->w >= 2 && rows < n) return x == p->x || x == x1;   /* in columns */
    if (p->w == 1 || p->h == 1) return 1;                                   /* one row: a header */
    return x == p->x || x == x1 || y == p->y || y == y1;                   /* all round (a QFP) */
}

static int pad_shapes(const fab_slot *S, fab_pad *out)
{
    const pcb_board *b = &S->b;
    float q = S->cell;
    int n = 0;
    int one[PCB_PARTS];
    for (int i = 0; i < b->nparts; i++) one[i] = pin1(b, &b->part[i]);
    static pcb_pad all[PCB_PADS + PCB_CELLS];   /* the pads, then the unused pins */
    int na = b->npads, kind;
    memcpy(all, b->pad, sizeof(pcb_pad) * (size_t)b->npads);
    for (int cell = 0; cell < b->w * b->h; cell++)
        if (unused_pin(b, cell, &kind))
            all[na++] = (pcb_pad){(uint8_t)(cell % b->w), (uint8_t)(cell / b->w), 255, (uint8_t)kind};
    for (int i = 0; i < na; i++) {
        const pcb_pad *d = &all[i];
        fab_pad *f = &out[n++];
        f->cx = S->gx + (d->x + 0.5f) * q, f->cy = S->gy + (d->y + 0.5f) * q;
        int k = part_of(b, d->x, d->y);
        const pcb_part *p = k >= 0 ? &b->part[k] : NULL;
        if (d->kind == PCB_PAD_TH) {
            f->layer = -1, f->drill = 0.15f * q;
            f->hx = f->hy = f->rr = 0.34f * q;
            if (p && (p->kind == PCB_PART_DIP || p->kind == PCB_PART_HEADER) && one[k] == i)
                f->hx = f->hy = 0.33f * q, f->rr = 0.05f * q;         /* pin 1: square */
            else if (p && p->kind == PCB_PART_DIP) {                     /* the others oblong, towards the body */
                if (p->w >= p->h) f->hx = f->rr = 0.27f * q, f->hy = 0.40f * q;
                else f->hy = f->rr = 0.27f * q, f->hx = 0.40f * q;
            }
        } else {
            f->layer = d->kind == PCB_PAD_TOP ? 0 : b->layers - 1;
            f->drill = 0;
            f->hx = f->hy = 0.31f * q, f->rr = 0.06f * q;
            if (p && p->w * p->h > 1) {        /* longer away from the part's middle */
                int row = d->y == p->y || d->y == p->y + p->h - 1, col = d->x == p->x || d->x == p->x + p->w - 1;
                int across = row && col ? p->w < p->h : col && !row;   /* a corner: as its long sides' pins */
                if (!row && !col) {
                    float px = p->x + p->w / 2.0f, py = p->y + p->h / 2.0f;
                    across = fabsf((d->x + 0.5f - px) / p->w) >= fabsf((d->y + 0.5f - py) / p->h);
                }
                if (across) f->hx = 0.42f * q, f->hy = 0.24f * q;
                else f->hy = 0.42f * q, f->hx = 0.24f * q;
            }
        }
    }
    for (int i = 0; i < b->nparts; i++) {     /* the mounting holes */
        const pcb_part *p = &b->part[i];
        if (p->kind != PCB_PART_HOLE) continue;
        fab_pad *f = &out[n++];
        float r = fminf(p->w, p->h) * 0.5f * q;
        f->cx = S->gx + (p->x + p->w / 2.0f) * q, f->cy = S->gy + (p->y + p->h / 2.0f) * q;
        f->hx = f->hy = f->rr = 0.84f * r, f->drill = 0.5f * r, f->layer = -1;
    }
    return n;
}

/* ---- the bare board ---------------------------------------------------------------------------------------------- */
static void board_box(const fab_slot *S, float *cx, float *cy, float *hx, float *hy)
{
    float q = S->cell;
    *hx = S->b.w * q / 2 + S->M, *hy = S->b.h * q / 2 + S->M;
    *cx = S->gx + S->b.w * q / 2, *cy = S->gy + S->b.h * q / 2;
}

static void metal_px(uint8_t *p, const fab_pal *P, float nx, float ny, int x, int y, float a)
{
    float col[3], k;
    if (P->hasl) {                              /* solder: a lumpy dome, a bright highlight */
        float dome = 1 - fminf(1, nx * nx + ny * ny);
        float lump = 0.07f * art_noise(x / 2, y / 2) + 0.04f * art_noise(x, y);
        float sp = expf(-(sq(nx + 0.32f) + sq(ny + 0.38f)) / 0.07f);
        k = 0.74f + 0.30f * dome + lump - 0.08f * (nx + ny);
        for (int i = 0; i < 3; i++) col[i] = P->metal[i] * k + (P->hi[i] - P->metal[i] * k) * 0.85f * sp;
    } else {                                    /* gold: flat, a soft sheen */
        float sp = expf(-(sq(nx + 0.25f) + sq(ny + 0.3f)) / 0.25f);
        k = 0.92f - 0.07f * (nx + ny) + 0.03f * art_noise(x, y);
        for (int i = 0; i < 3; i++) col[i] = P->metal[i] * k + (P->hi[i] - P->metal[i] * k) * 0.38f * sp;
    }
    for (int i = 0; i < 3; i++) p[i] = (uint8_t)clampf(p[i] + (col[i] - p[i]) * a, 0, 255);
}

static void base_rows(fab_slot *S, const fab_pal *P, int y0, int y1)
{
    int W = S->W;
    float q = S->cell, cx, cy, hx, hy, R = S->R;
    board_box(S, &cx, &cy, &hx, &hy);
    float soft = 0.17f * q, ox = 0.04f * q, oy = 0.08f * q;
    float tabh = fminf(1.1f * q, hy), tabd = 0.10f * q, br = 0.055f * q, bsp = 0.17f * q;
    float rim = 1.0f + 0.03f * q;
    for (int y = y0; y < y1; y++)
        for (int x = 0; x < W; x++) {
            float px = x + 0.5f, py = y + 0.5f;
            uint8_t *o = S->base + 4 * ((size_t)y * W + x);
            float d = sd_rbox(px, py, cx, cy, hx, hy, R);
            float a = clampf(0.5f - d, 0, 1), tab = 0;
            if (fabsf(py - cy) < tabh / 2 + 1 && fabsf(px - cx) > hx - 1 && fabsf(px - cx) < hx + tabd + 1) {
                float ex = cx + (px > cx ? 1 : -1) * (hx + tabd);       /* the broken tab's end, its bites */
                tab = clampf(fminf(tabh / 2 - fabsf(py - cy), tabd + hx - fabsf(px - cx)) + 0.5f, 0, 1);
                for (float by = cy - tabh / 2 + bsp / 2; by < cy + tabh / 2; by += bsp)
                    tab *= clampf(hypotf(px - ex, py - by) - br + 0.5f, 0, 1);
                if (tab > a) a = tab;
            }
            float sa = 0.6f;                    /* the shadow: under the board, all of it */
            if (d > -0.5f * q) {
                float ds = sd_rbox(px - ox, py - oy, cx, cy, hx, hy, R);
                sa = 0.40f * (1 - clampf((ds + soft) / (2 * soft), 0, 1));
                float dc = sd_rbox(px - 0.02f * q, py - 0.035f * q, cx, cy, hx, hy, R);
                sa += 0.25f * (1 - clampf((dc + 0.06f * q) / (0.12f * q), 0, 1));
                sa = fminf(sa, 0.6f);
            }
            if (a <= 0) { o[0] = o[1] = o[2] = 0, o[3] = (uint8_t)(255 * sa); continue; }
            float u = (px - (cx - hx)) / (2 * hx), v = (py - (cy - hy)) / (2 * hy);
            float light = 1.07f - 0.13f * (0.55f * u + 0.45f * v) + 0.035f * art_noise(x, y) +
                          0.02f * art_noise(x / 3, y / 3);
            float t = 0.55f * u + 0.45f * v;
            float g = P->gloss * expf(-sq((t - 0.30f) / 0.14f)) + 0.5f * P->gloss * expf(-sq((t - 0.78f) / 0.05f));
            float col[3];
            for (int i = 0; i < 3; i++) col[i] = P->mask[i] * light, col[i] += (255 - col[i]) * g;
            float e = tab > 0 && d > 0 ? 1 : clampf(1 + d / rim, 0, 1);          /* the routed edge: bare FR4 */
            for (int i = 0; i < 3; i++) col[i] += (P->edge[i] * (0.55f + 0.25f * (1 - u)) - col[i]) * 0.6f * e;
            float oa = a + sa * (1 - a);
            for (int i = 0; i < 3; i++) o[i] = (uint8_t)clampf(col[i] * a / oa, 0, 255);
            o[3] = (uint8_t)(255 * oa + 0.5f);
        }
}

typedef struct { fab_slot *S; const fab_pal *P; int y0, y1; } base_job;

static int base_run(void *u)
{
    base_job *j = u;
    base_rows(j->S, j->P, j->y0, j->y1);
    return 0;
}

static void paint_base(fab_slot *S, const fab_pal *P)
{
    int W = S->W, H = S->H;
    float q = S->cell, cx, cy, hx, hy, R = S->R;
    board_box(S, &cx, &cy, &hx, &hy);
    base_job jobs[4];                           /* in four bands of rows, three on threads of their own */
    SDL_Thread *t[3] = {0};
    for (int k = 0; k < 4; k++) jobs[k] = (base_job){S, P, H * k / 4, H * (k + 1) / 4};
    for (int k = 0; k < 3; k++)
        if (!(t[k] = SDL_CreateThread(base_run, "pcbfab", &jobs[k]))) base_run(&jobs[k]);
    base_run(&jobs[3]);
    for (int k = 0; k < 3; k++)
        if (t[k]) SDL_WaitThread(t[k], NULL);
    /* two fiducials in the margin: a bare copper dot in a clear ring */
    float fr = fminf(0.2f * q, 0.38f * S->M), fd = 0.42f * fr;
    if (fr >= 2.5f) {
        float fx[2] = {cx - hx + R + 1.4f * fr + 0.6f * q, cx + hx - R - 1.4f * fr - 0.6f * q};
        float fy[2] = {cy - hy + S->M / 2, cy - hy + S->M / 2};      /* both on the top edge: the name below */
        for (int f = 0; f < 2; f++)
            for (int y = (int)(fy[f] - fr - 2); y <= fy[f] + fr + 2; y++)
                for (int x = (int)(fx[f] - fr - 2); x <= fx[f] + fr + 2; x++) {
                    if (x < 0 || y < 0 || x >= W || y >= H) continue;
                    uint8_t *o = S->base + 4 * ((size_t)y * W + x);
                    float dd = hypotf(x + 0.5f - fx[f], y + 0.5f - fy[f]);
                    float ring = clampf(fr - dd + 0.5f, 0, 1), dot = clampf(fd - dd + 0.5f, 0, 1);
                    for (int i = 0; i < 3; i++)
                        o[i] = (uint8_t)(o[i] + ((P->edge[i] * 0.5f + o[i] * 0.35f) - o[i]) * ring);
                    if (dot > 0) metal_px(o, P, (x + 0.5f - fx[f]) / fd, (y + 0.5f - fy[f]) / fd, x, y, dot);
                }
    }
}

static void paint_silk(fab_slot *S, const fab_pal *P)
{
    const pcb_board *b = &S->b;
    float q = S->cell;
    memset(S->silk, 0, (size_t)S->W * S->H);
    SW_ = fmaxf(1.1f, 0.055f * q);
    TURN = S->turned;
    S->nled = 0;
    for (int i = 0; i < b->nparts; i++) {
        paint_silk_part(S, i);
        const pcb_part *p = &b->part[i];
        if (p->kind == PCB_PART_LED && S->nled < 8) {
            S->led[S->nled][0] = S->gx + (p->x + p->w / 2.0f) * q;
            S->led[S->nled][1] = S->gy + (p->y + p->h / 2.0f) * q;
            S->nled++;
        }
    }
    /* the board's name and revision in the margin, as the fab prints them */
    float px = fminf(0.62f * S->M, 0.36f * q);
    if (px >= 6.5f) {
        char name[40], rev[24];
        int n = 0;
        for (const char *c = b->name; *c && n < 30; c++)
            name[n++] = *c == '_' ? ' ' : (*c >= 'a' && *c <= 'z' ? *c - 32 : *c);
        name[n] = 0;
        snprintf(rev, sizeof rev, "REV %c  %02d/26", 'A' + (b->layers - 1), 10 + b->w % 3);
        float cx, cy, hx, hy;
        board_box(S, &cx, &cy, &hx, &hy);
        /* along the screen's bottom edge: the picture's bottom, or its right edge when the board is turned (read
         * from the picture's bottom up) */
        float w1 = text_w(name, px), w2 = text_w(rev, px), sx, sy, dx, dy, L;
        if (TURN) sx = cx + hx - S->M * 0.52f, sy = cy + hy - S->R - 0.2f * q, dx = 0, dy = -1, L = 2 * (hy - S->R - 0.2f * q);
        else sx = cx - hx + S->R + 0.2f * q, sy = cy + hy - S->M * 0.52f, dx = 1, dy = 0, L = 2 * (hx - S->R - 0.2f * q);
#define AT(t) sx + dx * (t), sy + dy * (t)
        if (w1 + w2 + q < L) {
            if (n) silk_text_px(S, name, AT(w1 / 2), px);
            silk_text_px(S, rev, AT(L - w2 / 2), px);
            if (!S->nled) {                     /* no LED of its own: a small power LED by the revision (0603) */
                float t = L - w2 - 0.75f * q, ha = 0.1f * q, hc = 0.085f * q, g = 0.15f * q;
                float ex = TURN ? hc : ha, ey = TURN ? ha : hc;
                for (int k = -1; k <= 1; k += 2) {
                    float px0 = sx + dx * (t + k * g), py0 = sy + dy * (t + k * g);
                    for (int yy = (int)(py0 - ey - 2); yy <= py0 + ey + 2; yy++)
                        for (int xx = (int)(px0 - ex - 2); xx <= px0 + ex + 2; xx++) {
                            if (xx < 0 || yy < 0 || xx >= S->W || yy >= S->H) continue;
                            float a = clampf(0.5f - sd_rbox(xx + 0.5f, yy + 0.5f, px0, py0, ex, ey, 0.02f * q), 0, 1);
                            if (a > 0) metal_px(S->base + 4 * ((size_t)yy * S->W + xx), P, (xx + 0.5f - px0) / ex,
                                                (yy + 0.5f - py0) / ey, xx, yy, a);
                            S->silk[yy * S->W + xx] = 0;
                        }
                }
                silk_text_px(S, "PWR", AT(t - g - ha - text_w("PWR", px * 0.85f) / 2 - 0.12f * q), px * 0.85f);
                S->led[0][0] = sx + dx * t, S->led[0][1] = sy + dy * t, S->nled = 1;
            }
        }
#undef AT
    }
}

/* ---- the picture: the base, the copper of every layer, the silkscreen, the metal --------------------------------- */
static void box_blur(float *a, float *tmp, int W, int H, int r)
{
    float k = 1.0f / (2 * r + 1);
    for (int y = 0; y < H; y++) {
        float *row = a + (size_t)y * W, s = 0;
        for (int x = -r; x <= r; x++) s += row[x < 0 ? 0 : x >= W ? W - 1 : x];
        for (int x = 0; x < W; x++) {
            tmp[(size_t)y * W + x] = s * k;
            int xo = x - r, xi = x + r + 1;
            s += row[xi >= W ? W - 1 : xi] - row[xo < 0 ? 0 : xo];
        }
    }
    for (int x = 0; x < W; x++) {
        float s = 0;
        for (int y = -r; y <= r; y++) s += tmp[(size_t)(y < 0 ? 0 : y >= H ? H - 1 : y) * W + x];
        for (int y = 0; y < H; y++) {
            a[(size_t)y * W + x] = s * k;
            int yo = y - r, yi = y + r + 1;
            s += tmp[(size_t)(yi >= H ? H - 1 : yi) * W + x] - tmp[(size_t)(yo < 0 ? 0 : yo) * W + x];
        }
    }
}

/* the light's way along each net, from its first pad (steps over the copper; a via or a through pad joins layers) */
static void find_dist(fab_slot *S)
{
    const pcb_board *b = &S->b;
    const pcb_copper *c = &S->c;
    static int16_t queue[PCB_LAYERS * PCB_CELLS];
    for (int l = 0; l < PCB_LAYERS; l++)
        for (int i = 0; i < PCB_CELLS; i++) S->dist[l][i] = -1;
    for (int n = 0; n < PCB_NETS; n++) S->maxd[n] = 0;
    for (int n = 0; n < b->nnets; n++) {
        int start = -1;
        for (int i = 0; i < b->npads && start < 0; i++)
            if (b->pad[i].net == n) start = b->pad[i].x + b->pad[i].y * b->w;
        if (start < 0) continue;
        int qh = 0, qt = 0;
        for (int l = 0; l < b->layers; l++)
            if (c->cu[l][start] == n + 1) S->dist[l][start] = 0, queue[qt++] = (int16_t)(l * PCB_CELLS + start);
        while (qh < qt) {
            int node = queue[qh++], l = node / PCB_CELLS, cell = node % PCB_CELLS, d = S->dist[l][cell];
            if (d > S->maxd[n]) S->maxd[n] = d;
            int x = cell % b->w, y = cell / b->w;
            for (int w = 0; w < 8; w++) {
                if (!(c->link[l][cell] & (1 << w))) continue;
                int nx = x + DX[w], ny = y + DY[w];
                if (nx < 0 || ny < 0 || nx >= b->w || ny >= b->h) continue;
                int m = nx + ny * b->w;
                if (S->dist[l][m] < 0 && c->cu[l][m] == n + 1)
                    S->dist[l][m] = (int16_t)(d + 1), queue[qt++] = (int16_t)(l * PCB_CELLS + m);
            }
            int through = c->via[cell] == n + 1;
            if (!through) {
                int k = pcb_pad_at(b, cell);
                through = k >= 0 && b->pad[k].kind == PCB_PAD_TH;
            }
            if (through)
                for (int m = 0; m < b->layers; m++)
                    if (S->dist[m][cell] < 0 && c->cu[m][cell] == n + 1)
                        S->dist[m][cell] = (int16_t)d, queue[qt++] = (int16_t)(m * PCB_CELLS + cell);
        }
    }
}

/* ---- the work split across threads (a big picture painted whole: a new layout, another layer) --------------------- */
typedef struct {
    fab_slot *S;
    const fab_pal *P;
    const float *bl;                            /* the front's copper blurred, over [bx0, bx1) x [by0, by1) */
    int bx0, by0, bx1, by1, o;
    float silk_a, rat[PCB_LAYERS][3], xa[PCB_LAYERS], rcu[3];
} shade_ctx;

typedef struct {
    fab_slot *S;
    const shade_ctx *X;
    int kind, l;                                /* 0: layer l's traces into its mask; 1: shade the rows */
    int r[4];                                   /* the rectangle, pixels */
} shade_job;

static void job_traces(const shade_job *j)
{
    fab_slot *S = j->S;
    const pcb_board *b = &S->b;
    const pcb_copper *c = &S->c;
    int l = j->l, W = S->W, H = S->H;
    float q = S->cell;
    uint8_t *m = S->cu + (size_t)l * W * H;
    for (int cell = 0; cell < b->w * b->h; cell++) {
        int net = c->cu[l][cell];
        if (!net) continue;
        int x = cell % b->w, y = cell / b->w;
        float ax = S->gx + (x + 0.5f) * q, ay = S->gy + (y + 0.5f) * q;
        if (ax + 1.5f * q < j->r[0] || ax - 1.5f * q > j->r[2] || ay + 1.5f * q < j->r[1] || ay - 1.5f * q > j->r[3])
            continue;
        float r = (b->width[net - 1] == PCB_THICK ? 0.27f : 0.14f) * q;
        for (int w = 0; w < 4; w++)
            if (c->link[l][cell] & (1 << w)) mask_seg(m, W, H, ax, ay, ax + DX[w] * q, ay + DY[w] * q, r);
        if (c->via[cell]) mask_seg(m, W, H, ax, ay, ax, ay, fmaxf(r, 0.25f * q));
    }
}

/* the pixels: the mask over the x-ray of the layers behind, the front's copper raised under it, the ink, the openings */
static void job_shade(const shade_job *j)
{
    const shade_ctx *X = j->X;
    fab_slot *S = j->S;
    const fab_pal *P = X->P;
    int W = S->W, H = S->H, layers = S->b.layers, front = S->layer, o = X->o;
    size_t N = (size_t)W * H;
    const uint8_t *cu = S->cu, *op = S->op, *mf = S->cu + (size_t)front * N;
    const float *bl = X->bl;
    int bx0 = X->bx0, by0 = X->by0, bx1 = X->bx1, by1 = X->by1, bw = bx1 - bx0;
    for (int y = j->r[1]; y < j->r[3]; y++)
        for (int x = j->r[0]; x < j->r[2]; x++) {
            size_t i = (size_t)y * W + x;
            uint8_t *p = S->out + 4 * i;
            float bv = bl[(y - by0) * bw + x - bx0];
            if (p[3] < 200 && !mf[i]) continue;
            if (!mf[i] && !op[i] && !S->silk[i] && bv < 0.001f) {   /* most of the board: bare mask, or one x-ray */
                int none = 1;
                for (int l = 0; l < layers && none; l++) none = l == front || !cu[(size_t)l * N + i];
                if (none) continue;
            }
            float col[3] = {p[0], p[1], p[2]}, base[3] = {p[0], p[1], p[2]};
            if (base[0] + base[1] + base[2] < 30) base[0] += 8, base[1] += 8, base[2] += 9;   /* black: still lit */
            for (int l = layers - 1; l >= 0; l--) {
                if (l == front) continue;
                int v = cu[(size_t)l * N + i];
                if (!v) continue;
                float a = X->xa[l] * v / 255.0f;
                for (int k = 0; k < 3; k++) col[k] += (fminf(255, base[k] * X->rat[l][k]) - col[k]) * a;
            }
            float cv = mf[i] / 255.0f;
            if (bv > 0.001f) {
                int xa_ = x - o < bx0 ? bx0 : x - o, xb = x + o >= bx1 ? bx1 - 1 : x + o;
                int ya = y - o < by0 ? by0 : y - o, yb = y + o >= by1 ? by1 - 1 : y + o;
                float h = bl[(yb - by0) * bw + xb - bx0] - bl[(ya - by0) * bw + xa_ - bx0];   /* > 0: lit edge */
                float foot = (1 - cv) * bv;     /* the mask pooling at the trace's foot */
                for (int k = 0; k < 3; k++) {
                    float cuv = fminf(255, base[k] * X->rcu[k]) * (0.92f + 0.08f * bv);
                    float v = col[k] + (cuv - col[k]) * cv;
                    v *= 1 + 0.28f * h * (h > 0 ? 1 : 1.3f);
                    v += (255 - v) * 0.16f * fmaxf(h, 0) * cv;
                    v *= 1 - 0.18f * foot;
                    col[k] = v;
                }
            }
            float sv = S->silk[i] / 255.0f * X->silk_a * (1 - op[i] / 255.0f);
            for (int k = 0; k < 3; k++) col[k] += (P->silk[k] * (0.9f + 0.1f * (1 - y / (float)H)) - col[k]) * sv;
            float ov = op[i] / 255.0f;          /* the mask's opening round a pad: bare laminate */
            for (int k = 0; k < 3; k++) col[k] += ((P->edge[k] * 0.34f + base[k] * 0.42f) - col[k]) * ov;
            for (int k = 0; k < 3; k++) p[k] = (uint8_t)clampf(col[k], 0, 255);
        }
}

static int job_run(void *u)
{
    const shade_job *j = u;
    if (j->kind == 0) job_traces(j);
    else job_shade(j);
    return 0;
}

/* the jobs, on threads of their own (the last one here) when `threads`, else one after the other */
static void run_jobs(shade_job *jobs, int n, int threads)
{
    SDL_Thread *t[PCB_LAYERS] = {0};
    for (int i = 0; i < n - 1 && i < PCB_LAYERS; i++)
        if (!threads || !(t[i] = SDL_CreateThread(job_run, "pcbfab", &jobs[i]))) job_run(&jobs[i]);
    if (n > 0) job_run(&jobs[n - 1]);
    for (int i = 0; i < n - 1 && i < PCB_LAYERS; i++)
        if (t[i]) SDL_WaitThread(t[i], NULL);
}

/* the picture, or its rectangle [rx0, rx1) x [ry0, ry1) (pixels) where the copper changed: the masks and the picture
 * are kept, so a move repaints its own corner and only that part of the texture is sent again */
static void compose(fab_slot *S, const pcb_game *g, const fab_pal *P, int rx0, int ry0, int rx1, int ry1)
{
    int W = S->W, H = S->H, layers = S->b.layers, front = S->layer;
    size_t N = (size_t)W * H;
    float q = S->cell;
    if (!S->base_ok) {
        paint_base(S, P);
        paint_silk(S, P);
        S->base_ok = 1;
    }
    rx0 = rx0 < 0 ? 0 : rx0, ry0 = ry0 < 0 ? 0 : ry0, rx1 = rx1 > W ? W : rx1, ry1 = ry1 > H ? H : ry1;
    if (rx1 <= rx0 || ry1 <= ry0) return;
    int rw = rx1 - rx0, rh = ry1 - ry0;
    uint8_t *out = S->out, *cu = S->cu, *op = S->op;
    for (int y = ry0; y < ry1; y++) {
        size_t i = (size_t)y * W + rx0;
        memcpy(out + 4 * i, S->base + 4 * i, (size_t)rw * 4);
        memset(op + i, 0, (size_t)rw);
        for (int l = 0; l < PCB_LAYERS; l++) memset(cu + (size_t)l * N + i, 0, (size_t)rw);
    }
    CLIP[0] = rx0, CLIP[1] = ry0, CLIP[2] = rx1, CLIP[3] = ry1;
    const pcb_board *b = &S->b;
    const pcb_copper *c = &S->c;
    /* the traces of each layer (the cells near the rectangle), a thread a layer on a big picture */
    shade_job jobs[PCB_LAYERS];
    for (int l = 0; l < layers; l++) jobs[l] = (shade_job){.S = S, .kind = 0, .l = l, .r = {rx0, ry0, rx1, ry1}};
    run_jobs(jobs, layers, (size_t)rw * rh > 120000);
    /* the pads: SMD pads behind the front layer go into their layer's copper; the rest are bare (their openings) */
    static fab_pad pads[PCB_PADS + PCB_PARTS + 2 * PCB_CELLS];
    int np = pad_shapes(S, pads);
    for (int cell = 0; cell < b->w * b->h; cell++)
        if (c->via[cell]) {
            fab_pad *f = &pads[np++];
            f->cx = S->gx + (cell % b->w + 0.5f) * q, f->cy = S->gy + (cell / b->w + 0.5f) * q;
            f->hx = f->hy = f->rr = 0.22f * q, f->drill = 0.09f * q, f->layer = -2;
        }
    float grow = fmaxf(1, 0.05f * q);
    for (int i = 0; i < np; i++) {
        fab_pad *f = &pads[i];
        if (f->layer >= 0 && f->layer != front)
            mask_box(cu + (size_t)f->layer * N, W, H, f->cx, f->cy, f->hx, f->hy, f->rr, 0);
        else mask_box(op, W, H, f->cx, f->cy, f->hx, f->hy, f->rr, f->layer == -2 ? 0.6f * grow : grow);
    }
    CLIP[0] = CLIP[1] = 0, CLIP[2] = CLIP[3] = 1 << 30;
    /* the front's copper, blurred (the rectangle and a rim round it): its relief under the mask */
    uint8_t *mf = cu + (size_t)front * N;
    int br = (int)fmaxf(1, 0.045f * q + 0.5f), o = br, e = 2 * br + 2;
    int bx0 = rx0 - e < 0 ? 0 : rx0 - e, by0 = ry0 - e < 0 ? 0 : ry0 - e;
    int bx1 = rx1 + e > W ? W : rx1 + e, by1 = ry1 + e > H ? H : ry1 + e, bw = bx1 - bx0, bh = by1 - by0;
    float *bl = malloc((size_t)bw * bh * sizeof(float)), *tmp = malloc((size_t)bw * bh * sizeof(float));
    if (!bl || !tmp) { free(bl), free(tmp); return; }
    for (int y = 0; y < bh; y++)
        for (int x = 0; x < bw; x++) bl[y * bw + x] = mf[(size_t)(by0 + y) * W + bx0 + x] / 255.0f;
    box_blur(bl, tmp, bw, bh, br);
    /* the x-ray's tints (as factors on the mask, so its light and grain stay) */
    float rat[PCB_LAYERS][3], xa[PCB_LAYERS], rcu[3];
    for (int l = 0; l < layers; l++) {
        uint32_t rgb = fab_layer_rgb(l, layers);
        float lc[3] = {(float)(rgb >> 16 & 255), (float)(rgb >> 8 & 255), (float)(rgb & 255)};
        for (int i = 0; i < 3; i++) {
            float tint = P->mask[i] * 0.45f + lc[i] * 0.55f;
            rat[l][i] = tint / fmaxf(P->mask[i], 12);
        }
        int far = abs(l - front);
        xa[l] = far <= 1 ? 0.42f : far == 2 ? 0.30f : 0.22f;
    }
    for (int i = 0; i < 3; i++) rcu[i] = P->cu[i] / fmaxf(P->mask[i], 12);
    shade_ctx X = {S, P, bl, bx0, by0, bx1, by1, o, front == 0 ? 0.94f : 0.42f, {{0}}, {0}, {0}};
    memcpy(X.rat, rat, sizeof rat), memcpy(X.xa, xa, sizeof xa), memcpy(X.rcu, rcu, sizeof rcu);
    int nb = (size_t)rw * rh > 120000 ? 4 : 1;  /* the shading: in bands of rows, a thread each on a big picture */
    shade_job bands[4];
    for (int k = 0; k < nb; k++)
        bands[k] = (shade_job){.S = S, .X = &X, .kind = 1, .r = {rx0, ry0 + rh * k / nb, rx1, ry0 + rh * (k + 1) / nb}};
    run_jobs(bands, nb, nb > 1);
    free(bl), free(tmp);
    /* the metal and the drills */
    for (int j = 0; j < np; j++) {
        fab_pad *f = &pads[j];
        if (f->layer >= 0 && f->layer != front) continue;
        int x0 = (int)floorf(f->cx - f->hx - 2), x1 = (int)ceilf(f->cx + f->hx + 2);
        int y0 = (int)floorf(f->cy - f->hy - 2), y1 = (int)ceilf(f->cy + f->hy + 2);
        if (x0 < rx0) x0 = rx0;
        if (y0 < ry0) y0 = ry0;
        if (x1 > rx1 - 1) x1 = rx1 - 1;
        if (y1 > ry1 - 1) y1 = ry1 - 1;
        for (int y = y0; y <= y1; y++)
            for (int x = x0; x <= x1; x++) {
                float px = x + 0.5f, py = y + 0.5f;
                float d = sd_rbox(px, py, f->cx, f->cy, f->hx, f->hy, f->rr);
                float a = clampf(0.5f - d, 0, 1);
                if (a <= 0) continue;
                uint8_t *p = out + 4 * ((size_t)y * W + x);
                metal_px(p, P, (px - f->cx) / f->hx, (py - f->cy) / f->hy, x, y, a);
                if (d > -1.3f) for (int k = 0; k < 3; k++) p[k] = (uint8_t)(p[k] * (1 - 0.16f * a));
                if (f->drill > 0) {
                    float r = hypotf(px - f->cx, py - f->cy);
                    float wall = clampf(f->drill + 1.2f - r + 0.5f, 0, 1), hole = clampf(f->drill - r + 0.5f, 0, 1);
                    if (wall > 0) {             /* the plated barrel: its far wall lit */
                        float lit = 0.35f + 0.35f * clampf((py - f->cy) / f->drill, -1, 1);
                        for (int k = 0; k < 3; k++) p[k] = (uint8_t)(p[k] + (P->metal[k] * lit - p[k]) * wall);
                    }
                    if (hole > 0) {             /* through it, the table, in the board's shadow */
                        float sh = 0.62f;
                        for (int k = 0; k < 3; k++) p[k] = (uint8_t)(p[k] * (1 - hole));
                        p[3] = (uint8_t)(255 * (1 - hole * (1 - sh)));
                    }
                }
            }
    }
    if (!S->t) S->t = ui_tex(W, H, out);
    else {
        SDL_Rect r = {rx0, ry0, rw, rh};
        SDL_UpdateTexture(S->t, &r, out + 4 * ((size_t)ry0 * W + rx0), W * 4);
    }
    S->nair = pcb_airwires(g, S->air);
    find_dist(S);
}

/* where the copper differs from the picture's (pixels; the cells round it too); 0: nowhere */
static int changed(const fab_slot *S, const pcb_copper *c, int *x0, int *y0, int *x1, int *y1)
{
    const pcb_board *b = &S->b;
    int cx0 = 1 << 20, cy0 = 1 << 20, cx1 = -1, cy1 = -1;
    for (int cell = 0; cell < b->w * b->h; cell++) {
        int d = S->c.via[cell] != c->via[cell];
        for (int l = 0; l < b->layers && !d; l++)
            d = S->c.cu[l][cell] != c->cu[l][cell] || S->c.link[l][cell] != c->link[l][cell];
        if (!d) continue;
        int x = cell % b->w, y = cell / b->w;
        if (x < cx0) cx0 = x;
        if (x > cx1) cx1 = x;
        if (y < cy0) cy0 = y;
        if (y > cy1) cy1 = y;
    }
    if (cx1 < 0) return 0;
    float q = S->cell;
    *x0 = (int)floorf(S->gx + (cx0 - 1) * q) - 2, *y0 = (int)floorf(S->gy + (cy0 - 1) * q) - 2;
    *x1 = (int)ceilf(S->gx + (cx1 + 2) * q) + 2, *y1 = (int)ceilf(S->gy + (cy1 + 2) * q) + 2;
    return 1;
}

/* the slot for this scene's layout, its picture up to date */
static fab_slot *slot_for(const pcb_scene *s, float M, float *ox, float *oy)
{
    const pcb_game *g = s->g;
    const pcb_board *b = &g->b;
    float q = s->cell, P = ceilf(0.45f * q + 2);
    *ox = floorf(s->x0 - M - P), *oy = floorf(s->y0 - M - P);
    float fx = s->x0 - *ox, fy = s->y0 - *oy;
    int pal = pal_pick();
    fab_slot *S = NULL, *old = &slots[0];
    for (int i = 0; i < SLOTS; i++) {
        fab_slot *t = &slots[i];
        if (t->on && t->cell == q && t->fx == fx && t->fy == fy && t->M == M && t->pal == pal &&
            t->turned == (pcb_turned != 0) &&
            !memcmp(&t->b, b, sizeof *b)) { S = t; break; }
        if (!t->on || t->age < old->age) old = t;
    }
    if (!S) {
        S = old;
        free(S->base), free(S->silk), free(S->out), free(S->cu), free(S->op);
        ui_free(&S->t);
        memset(S, 0, sizeof *S);
        memcpy(&S->b, b, sizeof *b);
        S->cell = q, S->fx = fx, S->fy = fy, S->M = M, S->pal = pal, S->turned = pcb_turned != 0;
        S->gx = fx, S->gy = fy, S->R = fminf(0.85f * M + 0.12f * q, 0.9f * q);
        S->W = (int)ceilf(fx + b->w * q + M + P) + 1, S->H = (int)ceilf(fy + b->h * q + M + P) + 1;
        size_t N = (size_t)S->W * S->H;
        S->base = malloc(N * 4), S->silk = malloc(N), S->out = malloc(N * 4), S->cu = malloc(N * PCB_LAYERS);
        S->op = malloc(N);
        S->layer = -1;
        if (!S->base || !S->silk || !S->out || !S->cu || !S->op) {
            free(S->base), free(S->silk), free(S->out), free(S->cu), free(S->op);
            S->base = S->silk = S->out = S->cu = S->op = NULL;
            return NULL;
        }
        S->on = 1;
    }
    S->age = ++clock_age;
    int x0, y0, x1, y1;
    if (!S->t || S->layer != s->layer) {        /* all of it */
        memcpy(&S->c, &g->c, sizeof g->c);
        S->layer = s->layer;
        compose(S, g, &PALS[pal], 0, 0, S->W, S->H);
    } else if (changed(S, &g->c, &x0, &y0, &x1, &y1)) {   /* a move: its corner */
        memcpy(&S->c, &g->c, sizeof g->c);
        compose(S, g, &PALS[pal], x0, y0, x1, y1);
    }
    return S;
}

/* ---- each frame --------------------------------------------------------------------------------------------------- */
static pzk_rgba RGBA(int r, int g, int b, float a)
{
    return (pzk_rgba){(Uint8)r, (Uint8)g, (Uint8)b, (Uint8)clampf(a, 0, 255)};
}

static void cell_xy(const pcb_scene *s, int cell, float *x, float *y)
{
    int w = s->g->b.w;
    *x = s->x0 + (cell % w + 0.5f) * s->cell, *y = s->y0 + (cell / w + 0.5f) * s->cell;
}

/* an airwire: a fine dashed line, pale yellow (the focus net's white and marching) */
static void airwire(const pcb_scene *s, float ax, float ay, float bx, float by, int hot)
{
    float q = s->cell, dx = bx - ax, dy = by - ay, l = hypotf(dx, dy);
    if (l < 1) return;
    float wd = fmaxf(1.2f, (hot ? 0.07f : 0.05f) * q), dash = 0.2f * q, gap = 0.13f * q, per = dash + gap;
    float off = hot ? fmodf(s->ms * 0.00035f * q, per) : 0;
    pzk_rgba sh = RGBA(0, 0, 0, hot ? 110 : 80), c = hot ? RGBA(255, 255, 236, 255) : RGBA(255, 238, 160, 225);
    for (int pass = 0; pass < 2; pass++)
        for (float t = -per + off; t < l; t += per) {
            float t0 = fmaxf(t, 0), t1 = fminf(t + dash, l);
            if (t1 <= t0) continue;
            float x0 = ax + dx * t0 / l, y0 = ay + dy * t0 / l, x1 = ax + dx * t1 / l, y1 = ay + dy * t1 / l;
            if (pass == 0) pzk_line(x0 + 0.6f, y0 + 0.9f, x1 + 0.6f, y1 + 0.9f, wd + 1.2f, 0.8f, sh, 0);
            else pzk_line(x0, y0, x1, y1, wd, 0, c, 0);
        }
    for (int e = 0; e < 2; e++) {               /* its ends: a small dot */
        float x = e ? bx : ax, y = e ? by : ay;
        pzk_dot(x, y, 2.6f * wd + 2, 0.6f, RGBA(0, 0, 0, 70), 0);
        pzk_dot(x, y, 2.6f * wd, 0, c, 0);
    }
}

/* the stroke under the finger: fresh copper, before the mask */
static void draft(const pcb_scene *s)
{
    const pcb_game *g = s->g;
    if (!s->draft || s->ndraft < 1) return;
    int net = s->focus;
    float q = s->cell, wd = (net >= 0 && net < PCB_NETS && g->b.width[net] == PCB_THICK ? 0.54f : 0.28f) * q;
    for (int pass = 0; pass < 3; pass++)
        for (int i = 0; i < s->ndraft; i++) {
            float x, y, px, py;
            cell_xy(s, s->draft[i], &x, &y);
            int bad = !s->draft_ok && i == s->ndraft - 1 && i > 0;
            pzk_rgba c = pass == 0   ? RGBA(0, 0, 0, 70)
                         : pass == 1 ? (bad ? RGBA(226, 58, 44, 210) : RGBA(214, 122, 74, 255))
                                     : (bad ? RGBA(255, 150, 130, 0) : RGBA(255, 206, 160, 150));
            float w = pass == 0 ? wd + 0.06f * q : pass == 1 ? wd : 0.36f * wd;
            float sx = pass == 0 ? 0.03f * q : pass == 2 ? -0.12f * wd : 0, sy = pass == 0 ? 0.05f * q : sx;
            if (i > 0) {
                cell_xy(s, s->draft[i - 1], &px, &py);
                pzk_line(px + sx, py + sy, x + sx, y + sy, w, pass == 0 ? 1.5f : 0, c, 0);
            }
            pzk_dot(x + sx, y + sy, w, pass == 0 ? 1.5f : 0, c, 0);
        }
}

static void solved_light(const pcb_scene *s, fab_slot *S, float ox, float oy)
{
    const pcb_game *g = s->g;
    const pcb_board *b = &g->b;
    const fab_pal *P = &PALS[S->pal];
    float t = (float)s->solved_ms, q = s->cell;
    const float RUN = 1500;
    if (t < RUN + 400) {                        /* a light runs along each net, once */
        for (int l = 0; l < b->layers; l++) {
            float k = l == s->layer ? 1 : 0.35f;
            for (int cell = 0; cell < b->w * b->h; cell++) {
                int net = g->c.cu[l][cell];
                if (!net) continue;
                float f = t / RUN * (S->maxd[net - 1] + 4) - 1.5f;
                int x = cell % b->w, y = cell / b->w;
                for (int w = 0; w < 4; w++) {
                    if (!(g->c.link[l][cell] & (1 << w))) continue;
                    int m = (x + DX[w]) + (y + DY[w]) * b->w;
                    if (S->dist[l][cell] < 0 || S->dist[l][m] < 0) continue;
                    float mid = (S->dist[l][cell] + S->dist[l][m]) / 2.0f, e = expf(-sq((mid - f) / 1.3f));
                    if (e < 0.03f) continue;
                    float ax, ay;
                    cell_xy(s, cell, &ax, &ay);
                    float wd = (b->width[net - 1] == PCB_THICK ? 0.54f : 0.28f) * q;
                    pzk_line(ax, ay, ax + DX[w] * q, ay + DY[w] * q, wd * 1.4f, 0.35f * q,
                             RGBA(255, 226, 160, 210 * e * k), 1);
                }
            }
        }
        ui_animate();
    }
    float k = clampf((t - 700) / 450, 0, 1);    /* the LEDs come on */
    if (k <= 0) return;
    float kk = ui_ease(k);
    for (int i = 0; i < S->nled; i++) {
        float x = ox + S->led[i][0], y = oy + S->led[i][1];
        pzk_dot(x, y, 2.8f * q, 1.6f * q, RGBA(P->led[0], P->led[1], P->led[2], 40 * kk), 1);
        pzk_dot(x, y, 1.1f * q, 0.5f * q, RGBA(P->led[0], P->led[1], P->led[2], 120 * kk), 1);
        pzk_dot(x, y, 0.62f * q, 0.25f * q, RGBA(P->led[0], P->led[1], P->led[2], 255 * kk), 0);
        pzk_dot(x - 0.06f * q, y - 0.08f * q, 0.3f * q, 0.14f * q, RGBA(255, 250, 235, 230 * kk), 1);
    }
    if (k < 1) ui_animate();
}

static void fab_board(const pcb_scene *s)
{
    const pcb_game *g = s->g;
    if (!g) return;
    const pcb_board *b = &g->b;
    float q = s->cell;
    if (q < 2 || b->w < 1 || b->h < 1) return;
    /* the margin round the grid: the board's edge, as much as the room allows */
    float room = fminf(fminf(s->x0 - s->sx, s->y0 - s->sy),
                       fminf(s->sx + s->sw - (s->x0 + b->w * q), s->sy + s->sh - (s->y0 + b->h * q)));
    float M = roundf(clampf(room - 0.28f * q, 0.22f * q, 0.6f * q));   /* its shadow inside the room too */
    float ox, oy;
    fab_slot *S = slot_for(s, M, &ox, &oy);
    if (!S || !S->t) return;
    ui_put(S->t, ox, oy, (float)S->W, (float)S->H);
    pcbl_keep_hatch(s, fab_layer_rgb, 1);
    /* the focus net: its copper on the front a little lit, its pads ringed */
    if (s->focus >= 0 && s->focus < b->nnets) {
        int l = s->layer;
        float wd = (b->width[s->focus] == PCB_THICK ? 0.54f : 0.28f) * q;
        for (int cell = 0; cell < b->w * b->h; cell++) {
            if (g->c.cu[l][cell] != s->focus + 1) continue;
            float ax, ay;
            cell_xy(s, cell, &ax, &ay);
            for (int w = 0; w < 4; w++)
                if (g->c.link[l][cell] & (1 << w))
                    pzk_line(ax, ay, ax + DX[w] * q, ay + DY[w] * q, wd, 0.25f * q, RGBA(255, 214, 150, 46), 1);
        }
        for (int i = 0; i < b->npads; i++)
            if (b->pad[i].net == s->focus) {
                float x, y;
                cell_xy(s, b->pad[i].x + b->pad[i].y * b->w, &x, &y);
                pzk_dot(x, y, 1.15f * q, 0.4f * q, RGBA(255, 220, 140, 34), 1);
            }
    }
    /* the airwires of the nets still open */
    for (int i = 0; i < S->nair; i++) {
        float ax, ay, bx, by;
        cell_xy(s, S->air[i].a, &ax, &ay);
        cell_xy(s, S->air[i].b, &bx, &by);
        if (S->air[i].a == S->air[i].b)
            pcbl_open_ring(ax, ay, q, fmaxf(1.4f, 0.09f * q), RGBA(255, 238, 160, 235), 0);
        else airwire(s, ax, ay, bx, by, S->air[i].net == s->focus);
    }
    if (s->focus >= 0 && S->nair) ui_animate();
    draft(s);
    if (s->bad >= 0 && s->bad < b->w * b->h) {
        float x, y;
        cell_xy(s, s->bad, &x, &y);
        float k = 0.6f + 0.4f * sinf(s->ms * 0.012f);
        pzk_dot(x, y, 0.95f * q, 0.25f * q, RGBA(235, 52, 40, 150 * k), 0);
    }
    if (s->solved_ms) solved_light(s, S, ox, oy);
}

const pcb_look pcb_look_fab = {"fab", NULL, fab_board, fab_layer_rgb, NULL};
