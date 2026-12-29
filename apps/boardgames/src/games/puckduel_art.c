/*
 * Ember Puck's pictures (the lacquered tables, the turned mallets, the puck, the lights) and its sounds, by code.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "games/puckduel.h"
#include "games/puckduel_art.h"
#include "games/pzkit.h"
#include "shell.h"

const uint8_t PDA_LIGHT[2][3] = {{255, 205, 110}, {150, 190, 255}};
/* each table's lacquer, and the ink of its lines */
static const uint8_t LACQUER[PD_TABLES][3] = {{26, 82, 98}, {92, 40, 74}, {50, 92, 58}, {52, 58, 116}};
static const uint8_t LINE[PD_TABLES][3] = {{226, 212, 170}, {240, 200, 190}, {226, 226, 176}, {206, 212, 240}};
static const uint8_t BRASS[3] = {214, 170, 92};

void pda_at(const pda_view *v, float x, float y, float *px, float *py)
{
    *px = v->ox + v->k * (v->lying ? PD_H - y : x);
    *py = v->oy + v->k * (v->lying ? x : y);
}

static uint8_t u8(float v) { return (uint8_t)clampf(v, 0, 255); }

/* how far inside the table's rounded edge (x, y) is */
static float inside(float x, float y)
{
    float c = PD_CORNER, dx = fabsf(x - PD_W / 2) - (PD_W / 2 - c), dy = fabsf(y - PD_H / 2) - (PD_H / 2 - c);
    return c - hypotf(fmaxf(dx, 0), fmaxf(dy, 0)) - fminf(fmaxf(dx, dy), 0);
}

/* a line's ink at distance d (units) from its middle: hw half its width, k pixels a unit */
static float ink(float d, float hw, float k) { return clampf((hw - fabsf(d)) * k + 0.5f, 0, 1); }

/* a chevron pointing down at (0, 0), in a frame y down: its ink */
static float chevron(float x, float y, float k)
{
    float d = (y + fabsf(x) * 0.55f) * 0.876f;
    return fabsf(x) < 95 ? ink(d, 9, k) : 0;
}

void pda_table(int table, const pda_view *v, int w, int h, uint8_t *o)
{
    float k = v->k;
    const uint8_t *base = LACQUER[table], *line = LINE[table];
    {                                           /* the walnut: a plank's frame, thick enough to be all there is */
        int f = (int)ceilf(PDA_FRAME * k) + 2;
        art_plank(w > 2 * f ? w - 2 * f : 1, h > 2 * f ? h - 2 * f : 1, w > 2 * f && h > 2 * f ? f : 0, o);
    }
    float lw = fmaxf(4, 0.8f / k);
    for (int py = 0; py < h; py++)
        for (int px = 0; px < w; px++) {
            float sx = (px + 0.5f - v->ox) / k, sy = (py + 0.5f - v->oy) / k;
            float x = v->lying ? sy : sx, y = v->lying ? PD_H - sx : sy, d = inside(x, y);
            uint8_t *p = o + 4 * ((size_t)py * w + px);
            /* the corners behind the rail: walnut too, not the plank's pale field */
            if (d < -5 && x > -4 && x < PD_W + 4 && y > -4 && y < PD_H + 4) {
                float g = 0.9f + 0.03f * art_noise(px / 3, py) - 0.25f * clampf((d + 26) / 12, 0, 1);
                p[0] = u8(88 * g), p[1] = u8(54 * g), p[2] = u8(38 * g);
            }
            if (d < -14) continue;
            if (d < 1) {                        /* the brass rail round it, its lip in the shadow */
                float a = clampf((d + 13) * k * 0.5f, 0, 1), lit = 0.75f + 0.5f * clampf((d + 13) / 13, 0, 1);
                if (d > -4) lit *= 0.55f;
                for (int i = 0; i < 3; i++) p[i] = u8(p[i] * (1 - a) + BRASS[i] * lit * a);
                if (d < -0.5f / k) continue;
            }
            float dx = x - PD_W / 2, dy = y - PD_H / 2, r = hypotf(dx, dy);
            /* the lacquer: a broad soft light across it, darker by the rails */
            float gl = 0.92f + 0.22f * expf(-(sx - 330 + 0.35f * (sy - 500)) * (sx - 330 + 0.35f * (sy - 500)) / 90000.0f);
            float m = gl * (0.72f + 0.28f * clampf(d / 130, 0, 1)) * (0.8f + 0.2f * clampf(d / 16, 0, 1));
            if (table == PD_HILL) {             /* the crest in the light, the slopes going down from it */
                float s = fabsf(pd_slope(y));
                m *= 1.02f + 0.34f * expf(-dy * dy / 9000.0f) - 0.17f * s;
            }
            float c[3];
            for (int i = 0; i < 3; i++) c[i] = base[i] * m + 2.2f * art_noise(px, py);
            /* the air's holes */
            float hx = fmodf(x + 25, 50) - 25, hy = fmodf(y + 25, 50) - 25, hd = hypotf(hx, hy);
            if (hd < 9 && d > 30) {
                float a = 0.5f * clampf((3.4f - hd) * k + 0.5f, 0, 1);
                float b = clampf((3.4f - hypotf(hx - 1.6f, hy - 1.6f)) * k + 0.5f, 0, 1);
                for (int i = 0; i < 3; i++) c[i] = c[i] * (1 - a) + (b > a * 2 ? 26.0f * (b - 2 * a) : 0);
            }
            /* the lines */
            float a = 0.62f * ink(dy, lw * 1.1f, k) * (d > 4);
            if (table != PD_BUMPERS) a = fmaxf(a, 0.62f * ink(r - 150, lw, k));
            float gy = PD_H / 2 - fabsf(dy), gr = hypotf(dx, gy);   /* from the nearer goal's middle */
            if (table == PD_SLIDING) {          /* the way each goal goes */
                a = fmaxf(a, 0.4f * ink(gy - 60, lw * 0.8f, k) * (fabsf(dx) < PD_GOAL + PD_SLIDE));
                float t = fabsf(fabsf(dx) - (PD_GOAL + PD_SLIDE));
                a = fmaxf(a, 0.4f * ink(t, lw * 0.8f, k) * (gy < 60));
            } else a = fmaxf(a, 0.5f * ink(gr - 290, lw, k));
            if (table == PD_HILL) {             /* which way it rolls */
                float from = fabsf(dy);
                for (int j = 0; j < 3; j++) {
                    float ch = chevron(dx, from - 235 - 80 * j, k) * (0.42f - 0.1f * j);
                    a = fmaxf(a, ch);
                }
            }
            if (table == PD_BUMPERS) {
                float bx, by;
                for (int j = 0; pd_bumper(table, j, &bx, &by); j++) {
                    float q = hypotf(x - bx, y - by);
                    a = fmaxf(a * (q > 100), 0.55f * ink(q - 100, lw, k));
                    if (q < 90) for (int i = 0; i < 3; i++) c[i] *= 0.62f + 0.38f * clampf((q - 50) / 40, 0, 1);
                }
            }
            for (int i = 0; i < 3; i++) c[i] += (line[i] - c[i]) * a;
            float cov = clampf(d * k + 0.5f, 0, 1);
            for (int i = 0; i < 3; i++) p[i] = u8(p[i] * (1 - cov) + c[i] * cov);
        }
}

/* w x h, its middle on the goal's: the frame's part above the table's edge (the picture's foot) */
void pda_mouth(float k, int w, int h, uint8_t *o)
{
    memset(o, 0, (size_t)w * h * 4);
    float hw = PD_GOAL * k, deep = h - fmaxf(2, 7 * k), rad = 0.35f * deep, lip = fmaxf(1.2f, 7 * k);
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            float ax = fabsf(x + 0.5f - w / 2.0f), up = h - (y + 0.5f);   /* up: from the table's edge */
            float qx = ax - (hw - rad), qy = up - (deep - rad);
            float d = rad - hypotf(fmaxf(qx, 0), fmaxf(qy, 0)) - fminf(fmaxf(qx, qy), 0);
            float out = clampf(d + lip + 0.5f, 0, 1), in = clampf(d + 0.5f, 0, 1);
            if (out <= 0) continue;
            uint8_t *p = o + 4 * (y * w + x);
            float br = 0.72f + 0.35f * clampf((up - deep * 0.3f) / deep, 0, 1);
            float dark = 10 + 26 * clampf(1 - up / deep, 0, 1);
            for (int i = 0; i < 3; i++) p[i] = u8(BRASS[i] * br * (1 - in) + dark * (i == 2 ? 0.9f : i ? 0.82f : 1) * in);
            p[3] = u8(255 * out);
        }
}

/* turned work seen from above, lit from the upper left: h(r) its height (r 0..1), the colour and the shine at r */
typedef struct { float r, rise; uint8_t c[3]; float gloss; } turn_part;   /* up to r: its slope outwards (- down) */

static void turned(const turn_part *t, int n, int size, uint8_t *o)
{
    memset(o, 0, (size_t)size * size * 4);
    float R = size / 2.0f - 0.5f, c = size / 2.0f;
    for (int y = 0; y < size; y++)
        for (int x = 0; x < size; x++) {
            float s[3] = {0, 0, 0}, cov = 0;
            for (int q = 0; q < 4; q++) {       /* four looks a pixel: the rings' edges smooth */
                float dx = (x + 0.25f + 0.5f * (q & 1) - c) / R, dy = (y + 0.25f + 0.5f * (q >> 1) - c) / R;
                float r = hypotf(dx, dy);
                if (r > 1) continue;
                int i = 0;
                while (i < n - 1 && r > t[i].r) i++;
                float r0 = i ? t[i - 1].r : 0, f = (r - r0) / (t[i].r - r0 + 1e-4f), sl = t[i].rise;
                if (i == 0) sl *= f;            /* the middle: a dome */
                float nx = r > 0.001f ? -sl * dx / r : 0, ny = r > 0.001f ? -sl * dy / r : 0;
                float l = 1 / sqrtf(nx * nx + ny * ny + 1), li = (-0.46f * nx - 0.56f * ny + 0.69f) * l;
                float hz = (-0.25f * nx - 0.31f * ny + 0.92f) * l, sp = powf(clampf(hz, 0, 1), 26) * t[i].gloss;
                float k = 0.42f + 0.78f * clampf(li, 0, 1);
                for (int j = 0; j < 3; j++) s[j] += t[i].c[j] * k + 190 * sp * (i == 0 || sl != 0);
                cov += 1;
            }
            if (cov <= 0) continue;
            uint8_t *p = o + 4 * (y * size + x);
            for (int j = 0; j < 3; j++) p[j] = u8(s[j] / cov);
            p[3] = u8(cov * 63.75f);
        }
}

void pda_mallet(int player, int size, uint8_t *o)
{
    static const turn_part IVORY[] = {
        {0.40f, -1.5f, {246, 234, 208}, 0.55f}, {0.46f, -1.9f, {206, 188, 156}, 0}, {0.66f, 0.12f, {232, 218, 188}, 0.1f},
        {0.735f, 0, {226, 158, 48}, 0.2f}, {0.86f, 0.1f, {238, 226, 198}, 0.15f}, {1.0f, -1.3f, {214, 198, 166}, 0.3f}};
    static const turn_part EBONY[] = {
        {0.40f, -1.5f, {70, 62, 62}, 0.8f}, {0.46f, -1.9f, {26, 22, 24}, 0}, {0.66f, 0.12f, {50, 44, 46}, 0.12f},
        {0.735f, 0, {146, 176, 226}, 0.2f}, {0.86f, 0.1f, {58, 51, 53}, 0.2f}, {1.0f, -1.3f, {84, 76, 80}, 0.4f}};
    turned(player ? EBONY : IVORY, 6, size, o);
}

void pda_puck(float heat, int size, uint8_t *o)
{
    turn_part p[] = {{0.36f, 0, {0}, 0}, {0.44f, 0.5f, {0}, 0}, {0.80f, 0, {0}, 0.1f}, {1.0f, -1.2f, {0}, 0.5f}};
    static const float COOL[4][3] = {{250, 178, 96}, {150, 52, 26}, {226, 92, 40}, {196, 70, 34}},
                       HOT[4][3] = {{255, 255, 235}, {255, 190, 60}, {255, 216, 92}, {255, 150, 40}};
    for (int i = 0; i < 4; i++)
        for (int j = 0; j < 3; j++) p[i].c[j] = u8(COOL[i][j] + (HOT[i][j] - COOL[i][j]) * heat);
    turned(p, 4, size, o);
    for (int i = 0; i < size * size && heat > 0; i++)   /* it shines of itself */
        for (int j = 0; j < 3; j++) o[4 * i + j] = u8(o[4 * i + j] * (1 + 0.35f * heat));
}

void pda_bumper(int size, uint8_t *o)
{
    static const turn_part B[] = {
        {0.52f, -0.9f, {214, 60, 58}, 0.7f}, {0.60f, 0, {250, 226, 190}, 0.1f}, {0.74f, -0.3f, {190, 44, 48}, 0.2f},
        {0.86f, 0.9f, {226, 182, 104}, 0.7f}, {1.0f, -1.2f, {206, 160, 84}, 0.6f}};
    turned(B, 5, size, o);
}

void pda_glow(int size, uint8_t *o)
{
    for (int y = 0; y < size; y++)
        for (int x = 0; x < size; x++) {
            float r = hypotf(x + 0.5f - size / 2.0f, y + 0.5f - size / 2.0f) / (size / 2.0f), a = clampf(1 - r, 0, 1);
            uint8_t *p = o + 4 * (y * size + x);
            p[0] = p[1] = p[2] = 255;
            p[3] = u8(255 * a * a * (3 - 2 * a));
        }
}

void pda_ring(int size, uint8_t *o)
{
    for (int y = 0; y < size; y++)
        for (int x = 0; x < size; x++) {
            float r = hypotf(x + 0.5f - size / 2.0f, y + 0.5f - size / 2.0f) / (size / 2.0f), d = (r - 0.86f) / 0.13f;
            uint8_t *p = o + 4 * (y * size + x);
            p[0] = p[1] = p[2] = 255;
            p[3] = u8(255 * clampf(1 - d * d, 0, 1) * (d < 0 ? clampf(1 + d * 0.6f, 0, 1) : 1));
        }
}

void pda_streak(int w, int h, uint8_t *o)
{
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            float u = (x + 0.5f) / w, v = fabsf(y + 0.5f - h / 2.0f) / (h / 2.0f), wide = 0.25f + 0.75f * u;
            float a = clampf(1 - v / wide, 0, 1) * u * clampf((1 - u) * w / (h * 0.5f), 0, 1);
            uint8_t *p = o + 4 * (y * w + x);
            p[0] = p[1] = p[2] = 255;
            p[3] = u8(255 * a);
        }
}

void pda_shine(uint8_t *o, int w, int h, float cx, float cy, float r, const uint8_t rgb[3], float a)
{
    int x0 = (int)(cx - r), x1 = (int)(cx + r) + 1, y0 = (int)(cy - r), y1 = (int)(cy + r) + 1;
    for (int y = y0 < 0 ? 0 : y0; y < h && y < y1; y++)
        for (int x = x0 < 0 ? 0 : x0; x < w && x < x1; x++) {
            float q = clampf(1 - hypotf(x + 0.5f - cx, y + 0.5f - cy) / r, 0, 1), k = a * q * q * (3 - 2 * q);
            uint8_t *p = o + 4 * ((size_t)y * w + x);
            for (int i = 0; i < 3; i++) p[i] = u8(p[i] + rgb[i] * k);
        }
}

/* ---- the sounds --------------------------------------------------------------------------------------------------- */
#define RATE 44100

static void tone(float *b, int n, float t0, float f, float f1, float amp, float decay)   /* f sliding to f1 */
{
    double ph = 0;
    for (int i = (int)(t0 * RATE); i < n; i++) {
        float t = (float)i / RATE - t0;
        ph += 6.283185307 * (f1 + (f - f1) * expf(-t / 0.05f)) / RATE;
        b[i] += amp * expf(-t / decay) * (float)sin(ph) * fminf(1, t * RATE / 24);
    }
}

/* noise between two low-passes (k1 > k0: a band), its loudness rising over `rise` s, then decaying */
static void hiss(float *b, int n, float t0, float amp, float rise, float decay, float k1, float k0)
{
    unsigned seed = 4711;
    float l1 = 0, l0 = 0;
    for (int i = (int)(t0 * RATE); i < n; i++) {
        float t = (float)i / RATE - t0, e = t < rise ? t / rise : expf(-(t - rise) / decay);
        seed = seed * 1664525u + 1013904223u;
        float w = (float)(seed >> 9) / 4194304.0f - 1;
        l1 += k1 * (w - l1);
        l0 += k0 * (w - l0);
        b[i] += amp * e * (l1 - l0);
    }
}

void pda_sound(int s, float volume, float pitch, int delay_ms)
{
    static const float LEN[PDS_N] = {0.16f, 0.10f, 0.5f, 0.7f, 2.0f, 0.14f, 0.5f, 0.4f, 0.2f};
    static float *clip[PDS_N];
    static int len[PDS_N];
    if (s < 0 || s >= PDS_N || snd_muted || !snd_ready()) return;
    if (!clip[s]) {
        for (int j = 0; j < PDS_N; j++) {       /* all at the first one: none made in a rally */
            if (clip[j]) continue;
            int n = len[j] = (int)(LEN[j] * RATE);
            float *b = clip[j] = calloc((size_t)n, sizeof *b);
            if (!b) return;
            switch (j) {
            case PDS_HIT:                       /* the mallet: a hard knock with weight under it */
                tone(b, n, 0, 1180, 1080, 0.34f, 0.016f);
                tone(b, n, 0, 2240, 2100, 0.14f, 0.008f);
                tone(b, n, 0, 290, 150, 0.60f, 0.040f);
                hiss(b, n, 0, 0.55f, 0.0005f, 0.004f, 0.7f, 0.1f);
                break;
            case PDS_WALL:                      /* the rail: smaller, brighter */
                tone(b, n, 0, 1720, 1650, 0.24f, 0.012f);
                tone(b, n, 0, 640, 560, 0.24f, 0.022f);
                hiss(b, n, 0, 0.35f, 0.0005f, 0.003f, 0.8f, 0.2f);
                break;
            case PDS_BUMP:                      /* a bumper: a small bell on a spring */
                tone(b, n, 0, 1318, 1318, 0.24f, 0.14f);
                tone(b, n, 0, 2637, 2637, 0.10f, 0.07f);
                tone(b, n, 0, 3560, 3560, 0.05f, 0.03f);
                tone(b, n, 0, 240, 120, 0.50f, 0.05f);
                break;
            case PDS_GOAL:                      /* in: the drop, then two notes of a horn */
                tone(b, n, 0, 210, 70, 0.75f, 0.09f);
                hiss(b, n, 0, 0.5f, 0.001f, 0.02f, 0.5f, 0.05f);
                for (int h = 1; h <= 4; h++) {
                    tone(b, n, 0.05f, 392.0f * h, 392.0f * h, 0.17f / h, 0.22f);
                    tone(b, n, 0.17f, 523.3f * h, 523.3f * h, 0.19f / h, 0.28f);
                }
                break;
            case PDS_CHEER:                     /* people, a small crowd: voices as bands of noise, swelling */
                hiss(b, n, 0, 1.0f, 0.28f, 0.50f, 0.16f, 0.045f);
                hiss(b, n, 0.06f, 0.55f, 0.35f, 0.42f, 0.36f, 0.16f);
                for (int i = 0; i < n; i++) b[i] *= 0.8f + 0.2f * sinf(i * 0.0011f) * sinf(i * 0.00047f + 1);
                break;
            case PDS_LAMP:
                tone(b, n, 0, 880, 880, 0.26f, 0.035f);
                tone(b, n, 0, 440, 440, 0.16f, 0.03f);
                break;
            case PDS_GO:
                tone(b, n, 0, 1318, 1318, 0.24f, 0.12f);
                tone(b, n, 0, 1976, 1976, 0.12f, 0.09f);
                break;
            case PDS_HOP:                       /* over it goes: air */
                hiss(b, n, 0, 0.7f, 0.12f, 0.07f, 0.45f, 0.12f);
                tone(b, n, 0, 300, 620, 0.12f, 0.12f);
                break;
            default:                            /* landing on the lacquer */
                tone(b, n, 0, 720, 560, 0.30f, 0.03f);
                tone(b, n, 0.07f, 760, 620, 0.13f, 0.02f);
                hiss(b, n, 0, 0.3f, 0.0005f, 0.006f, 0.6f, 0.1f);
                break;
            }
        }
    }
    snd_play_own(clip[s], len[s], volume, pitch, delay_ms);
}
