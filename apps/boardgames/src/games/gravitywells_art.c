/*
 * Crooked Sky's pictures and sounds (gravitywells_art.h).
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include "games/gravitywells_art.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "games/pzkit.h"
#include "shell.h"

const uint8_t gwa_ink[2][3] = {{255, 158, 52}, {70, 178, 255}};

/* ---- the view ---------------------------------------------------------------------------------------------------- */
void gwa_to(const gwa_view *v, float x, float y, float *px, float *py)
{
    float dx = (x - GW_W / 2.0f) * v->s, dy = (y - GW_H / 2.0f) * v->s;
    switch (v->rot & 3) {
    case 0: *px = v->cx + dx; *py = v->cy + dy; break;
    case 1: *px = v->cx - dy; *py = v->cy + dx; break;
    case 2: *px = v->cx - dx; *py = v->cy - dy; break;
    default: *px = v->cx + dy; *py = v->cy - dx; break;
    }
}

void gwa_from(const gwa_view *v, float px, float py, float *x, float *y)
{
    float dx = (px - v->cx) / v->s, dy = (py - v->cy) / v->s, tx, ty;
    switch (v->rot & 3) {
    case 0: tx = dx; ty = dy; break;
    case 1: tx = dy; ty = -dx; break;
    case 2: tx = -dx; ty = -dy; break;
    default: tx = -dy; ty = dx; break;
    }
    *x = tx + GW_W / 2.0f;
    *y = ty + GW_H / 2.0f;
}

/* ---- noise ------------------------------------------------------------------------------------------------------- */
static float lattice(int x, int y, int z)
{
    uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u + (uint32_t)z * 2147483647u;
    h = (h ^ h >> 13) * 1274126177u;
    return (float)((h ^ h >> 16) & 0xffff) / 65535;
}

static float noise(float x, float y, float z)
{
    int ix = (int)floorf(x), iy = (int)floorf(y), iz = (int)floorf(z);
    float fx = x - ix, fy = y - iy, fz = z - iz, v = 0;
    fx = fx * fx * (3 - 2 * fx);
    fy = fy * fy * (3 - 2 * fy);
    fz = fz * fz * (3 - 2 * fz);
    for (int k = 0; k < 8; k++)
        v += lattice(ix + (k & 1), iy + (k >> 1 & 1), iz + (k >> 2)) * (k & 1 ? fx : 1 - fx) * (k & 2 ? fy : 1 - fy) *
             (k & 4 ? fz : 1 - fz);
    return v;
}

static float cloud(float x, float y, float z)
{
    return 0.55f * noise(x, y, z) + 0.29f * noise(2.1f * x + 7, 2.1f * y, 2.1f * z) + 0.16f * noise(4.3f * x, 4.3f * y + 3, 4.3f * z);
}

/* ---- the planets ------------------------------------------------------------------------------------------------- */
static float mix(float a, float b, float f) { return a + (b - a) * clampf(f, 0, 1); }

static void blend3(float c[3], const uint8_t to[3], float f)
{
    for (int i = 0; i < 3; i++) c[i] = mix(c[i], to[i], f);
}

/* a planet's ground at (x, y, z) of the unit sphere (y down); *glow: light of its own */
static void ground(int look, float x, float y, float z, float c[3], float *glow)
{
    static const uint8_t LAND[8][3] = {{62, 122, 200}, {214, 168, 108}, {186, 214, 230}, {92, 58, 56},
                                       {226, 176, 160}, {46, 128, 118}, {150, 142, 136}, {150, 118, 204}};
    static const uint8_t MARK[8][3] = {{106, 160, 84}, {156, 98, 62}, {110, 160, 204}, {255, 140, 40},
                                       {178, 106, 112}, {122, 190, 110}, {96, 90, 90}, {98, 70, 160}};
    static const uint8_t WHITE[3] = {250, 250, 246};
    int kind = look & 7;
    float seed = 3.7f * (float)look, n = cloud(2.2f * x + seed, 2.2f * y, 2.2f * z + 9);
    for (int i = 0; i < 3; i++) c[i] = LAND[kind][i];
    *glow = 0;
    if (look == GW_GIANT || kind == 1 || kind == 4 || kind == 7) {   /* bands, stirred */
        float t = y * (look == GW_GIANT ? 5.2f : 4.0f) + 1.5f * (n - 0.5f), b = 0.5f + 0.5f * sinf(3.1416f * t);
        if (look == GW_GIANT) {
            static const uint8_t A[3] = {232, 196, 148}, B[3] = {176, 104, 74}, RED[3] = {198, 74, 52};
            for (int i = 0; i < 3; i++) c[i] = A[i];
            blend3(c, B, b * (0.55f + 0.6f * n));
            blend3(c, WHITE, 0.4f * clampf(cloud(3 * x + 5, 13 * y, 3 * z) * 3 - 1.7f, 0, 1));
            float sx = (x - 0.28f) / 0.30f, sy = (y - 0.34f) / 0.15f;
            blend3(c, RED, 0.75f * clampf(1.6f - 1.6f * hypotf(sx, sy), 0, 1));
        } else {
            blend3(c, MARK[kind], b * (0.5f + 0.7f * n));
            blend3(c, WHITE, 0.3f * clampf(cloud(4 * x, 12 * y + seed, 4 * z) * 3 - 1.8f, 0, 1));
        }
    } else if (kind == 3) {                     /* dark crust, fire in the cracks */
        float v = fabsf(n - 0.5f);
        *glow = clampf(1 - v / 0.045f, 0, 1);
        blend3(c, MARK[kind], *glow);
    } else {
        blend3(c, MARK[kind], clampf((n - 0.52f) * 14, 0, 1));
        if (kind == 0 || kind == 5) {
            blend3(c, WHITE, 0.85f * clampf(cloud(3 * x + 31, 5 * y + seed, 3 * z) * 5 - 2.9f, 0, 1));
            blend3(c, WHITE, clampf((fabsf(y) - 0.86f) * 12, 0, 1));
        }
        if (kind == 6 || kind == 2)
            for (int i = 0; i < 3; i++) c[i] *= 0.82f + 0.36f * noise(6 * x + seed, 6 * y, 6 * z);
    }
    if (look >= 8 && look < 16) {               /* the twin: the same world in other colours */
        float t = c[0];
        c[0] = 0.45f * c[0] + 0.55f * c[2];
        c[2] = 0.45f * c[2] + 0.55f * c[1];
        c[1] = 0.55f * c[1] + 0.45f * t;
    }
}

static const uint8_t *air(int look)             /* the light round a planet */
{
    static const uint8_t AIR[8][3] = {{96, 170, 255}, {255, 206, 140}, {190, 230, 255}, {255, 120, 60},
                                      {255, 180, 170}, {110, 235, 200}, {190, 186, 180}, {186, 150, 255}};
    static const uint8_t GIANT[3] = {255, 200, 140};
    return look == GW_GIANT ? GIANT : AIR[(look + (look >= 8 ? 5 : 0)) & 7];
}

static void hole(uint8_t *o, int w, int h, float cx, float cy, float r)
{
    static const uint8_t DARK[3] = {0, 0, 0}, HOT[3] = {255, 238, 200}, FIRE[3] = {255, 140, 52}, FAR[3] = {150, 60, 140};
    float R = 3.6f * r;
    for (int y = (int)fmaxf(0, cy - R); y < h && y < cy + R; y++)
        for (int x = (int)fmaxf(0, cx - R); x < w && x < cx + R; x++) {
            float dx = x + 0.5f - cx, dy = y + 0.5f - cy, d = hypotf(dx, dy), q = d / r;
            uint8_t *p = o + 4 * ((size_t)y * w + x);
            if (q > 1) {                        /* a disc of fire, wound up, brighter on one side */
                float t = fminf(1, (q - 1) / 2.6f), turn = atan2f(dy, dx) + 5 * logf(q);
                float arm = 0.62f + 0.38f * sinf(2 * turn + 3 * noise(2 * cosf(turn) + 4, 2 * sinf(turn) + 4, 3 * q));
                float side = 0.78f + 0.3f * cosf(atan2f(dy, dx) - 3.6f);
                float a = clampf((1 - t) * (1 - t) * arm * side * 1.15f, 0, 1);
                pzk_over(p, FAR, a * clampf(t * 1.6f, 0, 1));
                pzk_over(p, FIRE, a * clampf(1.25f - 1.5f * t, 0, 1));
                pzk_over(p, HOT, clampf(1.1f - (q - 1) / 0.3f, 0, 1) * side);
            }
            pzk_over(p, DARK, clampf(r - d + 0.5f, 0, 1));
        }
}

void gwa_planet(uint8_t *o, int w, int h, float cx, float cy, float r, int look)
{
    if (look == GW_HOLE) { hole(o, w, h, cx, cy, r); return; }
    const uint8_t *a = air(look);
    float R = 1.38f * r;
    for (int y = (int)fmaxf(0, cy - R); y < h && y < cy + R; y++)
        for (int x = (int)fmaxf(0, cx - R); x < w && x < cx + R; x++) {
            float dx = (x + 0.5f - cx) / r, dy = (y + 0.5f - cy) / r, d2 = dx * dx + dy * dy;
            uint8_t *p = o + 4 * ((size_t)y * w + x);
            float d = sqrtf(d2), lit = -(0.62f * dx + 0.68f * dy);
            if (d > 0.97f) {
                float f = clampf(1 - (d - 1) / 0.36f, 0, 1);
                pzk_over(p, a, 0.5f * f * f * clampf(0.55f + 0.5f * lit / d, 0.1f, 1));
            }
            float in = clampf((1 - d) * r + 0.5f, 0, 1);
            if (in <= 0) continue;
            float z = sqrtf(fmaxf(0, 1 - d2)), c[3], glow;
            float cs = 0.940f, sn = 0.342f;     /* its axis leans */
            ground(look, dx * cs + dy * sn, dy * cs - dx * sn, z, c, &glow);
            float k = clampf(0.62f * lit + 0.62f * z + 0.18f, 0.07f, 1.12f), rim = clampf((d - 0.72f) / 0.28f, 0, 1);
            if (glow > k) k = glow;
            uint8_t q[3];
            for (int i = 0; i < 3; i++)
                q[i] = (uint8_t)clampf(mix(c[i] * k, a[i], 0.55f * rim * rim * clampf(0.2f + lit, 0, 1)), 0, 255);
            pzk_over(p, q, in);
        }
}

/* ---- the sky ----------------------------------------------------------------------------------------------------- */
void gwa_sky(uint8_t *o, int w, int h, const gwa_view *v, const gw_sky *s, uint32_t seed)
{
    enum { Q = 6 };                             /* the mist and the wells are worked out every Q pixels */
    int gw = w / Q + 2, gh = h / Q + 2;
    float *g = malloc(sizeof(float) * 4 * (size_t)gw * gh);
    if (!g) return;
    float off = (float)(seed % 97);
    for (int j = 0; j < gh; j++)
        for (int i = 0; i < gw; i++) {
            float ux, uy, *p = g + 4 * (j * gw + i), pot = 0;
            gwa_from(v, (float)(i * Q), (float)(j * Q), &ux, &uy);
            for (int b = 0; b < s->n; b++) {
                float r = hypotf(ux - s->b[b].x / 10.0f, uy - s->b[b].y / 10.0f), least = s->b[b].r / 10.0f;
                pot += s->b[b].pull / (r < least ? least : r);
            }
            p[0] = pot;
            p[1] = cloud(ux / 34 + off, uy / 34, 2.5f);
            p[2] = cloud(ux / 26 + off, uy / 26 + 40, 7.5f);
        }
    for (int y = 0; y < h; y++) {
        int j = y / Q;
        float fy = (float)(y % Q) / Q;
        for (int x = 0; x < w; x++) {
            int i = x / Q;
            float fx = (float)(x % Q) / Q, f[3], gx, gy;
            const float *a = g + 4 * (j * gw + i), *b = a + 4 * gw;
            for (int k = 0; k < 3; k++)
                f[k] = (a[k] * (1 - fx) + a[k + 4] * fx) * (1 - fy) + (b[k] * (1 - fx) + b[k + 4] * fx) * fy;
            gx = ((a[4] - a[0]) * (1 - fy) + (b[4] - b[0]) * fy) / Q;
            gy = ((b[0] - a[0]) * (1 - fx) + (b[4] - a[4]) * fx) / Q;
            /* the wells: a line where the pull's depth crosses each step, as heights on a map */
            float level = 6 * log2f(f[0] + 1), slope = 6 * 1.4427f * hypotf(gx, gy) / (f[0] + 1);
            float to = fabsf(level - floorf(level + 0.5f)) / fmaxf(slope, 1e-4f);
            float line = clampf(1.05f - to, 0, 1) * clampf(0.35f / fmaxf(slope, 0.01f), 0, 1);
            float deep = clampf((level - 26) / 16, 0, 1);
            float m1 = clampf((f[1] - 0.46f) * 3.2f, 0, 1), m2 = clampf((f[2] - 0.48f) * 3.2f, 0, 1);
            float gr = art_noise(x, y) * 3;
            uint8_t *p = o + 4 * ((size_t)y * w + x);
            p[0] = (uint8_t)clampf(10 + 34 * m1 + 6 * m2 + 26 * line * (0.6f + deep) + gr, 0, 255);
            p[1] = (uint8_t)clampf(13 + 10 * m1 + 30 * m2 + 27 * line * (0.6f + deep) + gr, 0, 255);
            p[2] = (uint8_t)clampf(32 + 40 * m1 + 38 * m2 + 42 * line * (0.6f + deep) + gr, 0, 255);
            p[3] = 255;
        }
    }
    free(g);
    static const uint8_t STAR[4][3] = {{255, 255, 255}, {190, 212, 255}, {255, 226, 190}, {255, 255, 255}};
    for (int k = 0; k < 170; k++) {
        float x = art_hash(k, (int)(seed % 1000)) * w, y = art_hash(k + 500, (int)(seed % 1000)) * h, b = art_hash(k, 77);
        float r = v->s * (0.09f + 0.17f * b * b * b), a = 0.35f + 0.6f * b;
        if (r < 0.6f) { a *= r / 0.6f; r = 0.6f; }
        for (int yy = (int)fmaxf(0, y - r - 1); yy < h && yy < y + r + 1; yy++)
            for (int xx = (int)fmaxf(0, x - r - 1); xx < w && xx < x + r + 1; xx++)
                pzk_over(o + 4 * ((size_t)yy * w + xx), STAR[k & 3],
                         a * clampf(r - hypotf(xx + 0.5f - x, yy + 0.5f - y) + 0.5f, 0, 1));
    }
    for (int i = 0; i < s->n; i++) {
        float px, py;
        gwa_to(v, s->b[i].x / 10.0f, s->b[i].y / 10.0f, &px, &py);
        gwa_planet(o, w, h, px, py, s->b[i].r / 10.0f * v->s, s->b[i].look);
    }
}

/* ---- the sprites ------------------------------------------------------------------------------------------------- */
void gwa_moon(int size, uint8_t *o)
{
    memset(o, 0, (size_t)size * size * 4);
    static const uint8_t PALE[3] = {226, 222, 210}, PIT[3] = {166, 160, 152};
    static const float P[6][3] = {{-0.35f, -0.25f, 0.22f}, {0.3f, 0.1f, 0.28f}, {-0.2f, 0.45f, 0.18f}, {0.15f, -0.55f, 0.14f},
                                  {0.55f, -0.35f, 0.12f}, {-0.6f, 0.15f, 0.12f}};
    float c = size / 2.0f, r = c - 0.5f;
    pzk_ball(o, size, size, c, c, r, PALE, 1, 0.5f);
    for (int k = 0; k < 6; k++) {
        pzk_ball(o, size, size, c + P[k][0] * r, c + P[k][1] * r, P[k][2] * r, PIT, 0.8f, -0.25f);
    }
}

void gwa_station(int who, int size, uint8_t *o)
{
    memset(o, 0, (size_t)size * size * 4);
    static const uint8_t HULL[3] = {214, 218, 228}, EDGE[3] = {70, 76, 96}, PANEL[2][3] = {{180, 96, 30}, {34, 92, 168}};
    const uint8_t *ink = gwa_ink[who & 1];
    float c = size / 2.0f, u = size / 100.0f, t = fmaxf(0.7f, 0.9f * u);
    for (int e = -1; e <= 1; e += 2) {          /* two wings of panels */
        pzk_stroke(o, size, size, c, c, c + e * 38 * u, c, 1.6f * u + t, EDGE, 1);
        for (int k = 0; k < 2; k++) {
            float x = c + e * (22 + 11.5f * k) * u;
            pzk_stroke(o, size, size, x, c - 9 * u, x, c + 9 * u, 4.6f * u + t, EDGE, 1);
            pzk_stroke(o, size, size, x, c - 9 * u, x, c + 9 * u, 4.6f * u, PANEL[who & 1], 1);
            pzk_stroke(o, size, size, x - 1.6f * u, c - 9 * u, x - 1.6f * u, c + 9 * u, 0.9f * u, ink, 0.8f);
            pzk_stroke(o, size, size, x - 3 * u, c, x + 3 * u, c, 0.7f * u, EDGE, 0.7f);
        }
    }
    pzk_arc(o, size, size, c, c, 11.5f * u - t, 17 * u + t, 0, 360, EDGE, 1);
    pzk_arc(o, size, size, c, c, 11.5f * u, 17 * u, 0, 360, HULL, 1);
    for (int k = 0; k < 8; k++) pzk_arc(o, size, size, c, c, 13 * u, 15.6f * u, 45.0f * k + 12, 45.0f * k + 33, ink, 1);
    for (int k = 0; k < 4; k++) {
        float a = 0.7854f + 1.5708f * k;
        pzk_stroke(o, size, size, c, c, c + 12 * u * cosf(a), c + 12 * u * sinf(a), 1.2f * u + 0.5f * t, EDGE, 1);
    }
    pzk_ball(o, size, size, c, c, 8 * u + t, EDGE, 1, 0);
    pzk_ball(o, size, size, c, c, 8 * u, HULL, 1, 0.35f);
    pzk_ball(o, size, size, c, c, 4.6f * u, ink, 1, 0.5f);
}

static void probe_at(uint8_t *o, int size, float cx, float cy, float u, float deg, const uint8_t body[3], int line)
{
    static const uint8_t EDGE[3] = {52, 44, 40}, FIN[3] = {214, 80, 54}, GLASS[3] = {120, 200, 240};
    float c = cosf(deg * ART_PI / 180), s = sinf(deg * ART_PI / 180), t = line ? fmaxf(0.8f, 2.4f * u) : 0;
#define PX(a, b) cx + ((a) * c - (b) * s) * u, cy + ((a) * s + (b) * c) * u
    for (int pass = line ? 0 : 1; pass < 2; pass++) {
        const uint8_t *k = pass ? FIN : EDGE;
        float e = pass ? 0 : t;
        pzk_stroke(o, size, size, PX(-14, -4), PX(-27, -17), 5 * u + e, line ? k : body, 1);
        pzk_stroke(o, size, size, PX(-14, 4), PX(-27, 17), 5 * u + e, line ? k : body, 1);
    }
    if (line) pzk_stroke(o, size, size, PX(-20, 0), PX(16, 0), 11 * u + t, EDGE, 1);
    pzk_stroke(o, size, size, PX(-20, 0), PX(16, 0), 11 * u, body, 1);
    if (line) pzk_stroke(o, size, size, PX(24, 0), PX(33, 0), 5 * u + t, EDGE, 1);
    pzk_stroke(o, size, size, PX(24, 0), PX(33, 0), 5 * u, line ? FIN : body, 1);
    if (line) pzk_stroke(o, size, size, PX(16, 0), PX(20, 0), 9 * u, body, 1);
    pzk_ball(o, size, size, PX(8, 0), 5.4f * u, line ? GLASS : EDGE, 1, 0.4f);
#undef PX
}

void gwa_probe(int size, uint8_t *o)
{
    static const uint8_t WHITE[3] = {250, 248, 240};
    memset(o, 0, (size_t)size * size * 4);
    probe_at(o, size, size / 2.0f, size / 2.0f, size / 84.0f, 0, WHITE, 1);
}

void gwa_halo(int size, uint8_t *o)
{
    memset(o, 0, (size_t)size * size * 4);
    float c = size / 2.0f, r = c - 1, t = fmaxf(1, 0.035f * size);
    for (int y = 0; y < size; y++)
        for (int x = 0; x < size; x++) {
            float d = hypotf(x + 0.5f - c, y + 0.5f - c), in = clampf(r - d + 0.5f, 0, 1);
            uint8_t *p = o + 4 * (y * size + x);
            p[0] = p[1] = p[2] = 255;
            p[3] = (uint8_t)(255 * in * fmaxf(clampf(d - (r - t) + 0.5f, 0, 1) * 0.85f, 0.26f * powf(clampf(d / r, 0, 1), 4)));
        }
}

void gwa_button(int kind, int size, uint8_t *o)
{
    memset(o, 0, (size_t)size * size * 4);
    float c = size / 2.0f, u = size / 100.0f;
    if (kind == GWA_FIRE) {
        static const uint8_t FIRE[3] = {255, 120, 30}, HOT[3] = {255, 226, 120}, WHITE[3] = {255, 252, 244};
        pzk_stroke(o, size, size, c - 20 * u, c + 20 * u, c - 34 * u, c + 34 * u, 7 * u, FIRE, 1);
        pzk_stroke(o, size, size, c - 20 * u, c + 20 * u, c - 28 * u, c + 28 * u, 4 * u, HOT, 1);
        probe_at(o, size, c + 5 * u, c - 5 * u, 1.02f * u, -45, WHITE, 1);
    } else {                                    /* the moon, set down */
        static const uint8_t EDGE[3] = {58, 48, 40}, TICK[3] = {52, 128, 62};
        int d = (int)(56 * u);
        uint8_t *m = d > 2 ? malloc((size_t)d * d * 4) : NULL;
        if (!m) return;
        gwa_moon(d, m);
        pzk_ball(o, size, size, c - 8 * u, c - 8 * u, 31 * u, EDGE, 1, 0);
        art_blend(o, size, size, m, d, d, (int)(c - 8 * u - d / 2.0f), (int)(c - 8 * u - d / 2.0f));
        free(m);
        for (int pass = 0; pass < 2; pass++) {
            const uint8_t *k = pass ? TICK : (const uint8_t[3]){255, 252, 244};
            float r = (pass ? 5 : 9) * u;
            pzk_stroke(o, size, size, c + 2 * u, c + 18 * u, c + 13 * u, c + 29 * u, r, k, 1);
            pzk_stroke(o, size, size, c + 13 * u, c + 29 * u, c + 33 * u, c + 4 * u, r, k, 1);
        }
    }
}

/* ---- the trails -------------------------------------------------------------------------------------------------- */
void gwa_layer_free(gwa_layer *l)
{
    free(l->under);
    free(l->out);
    free(l->mask);
    memset(l, 0, sizeof *l);
}

int gwa_layer_new(gwa_layer *l, int w, int h)
{
    size_t n = (size_t)w * h;
    if (l->w != w || l->h != h || !l->mask) {
        gwa_layer_free(l);
        l->under = malloc(n * 4);
        l->out = malloc(n * 4);
        l->mask = malloc(n * 2);
        if (!l->under || !l->out || !l->mask) { gwa_layer_free(l); return 0; }
        l->w = w;
        l->h = h;
    }
    memset(l->out, 0, n * 4);
    for (size_t i = 0; i < n; i++) l->out[4 * i + 3] = 255;
    memcpy(l->under, l->out, n * 4);
    memset(l->mask, 0, n * 2);
    return 1;
}

void gwa_layer_next(gwa_layer *l, float fade)
{
    size_t n = (size_t)l->w * l->h;
    unsigned k = (unsigned)(256 * fade);
    for (size_t i = 0; i < 4 * n; i++) l->out[i] = i % 4 == 3 ? 255 : (uint8_t)(l->out[i] * k >> 8);
    memcpy(l->under, l->out, 4 * n);
    memset(l->mask, 0, 2 * n);
}

static void light(gwa_layer *l, float ax, float ay, float bx, float by, float core, float glow, float bright, int fast)
{
    float dx = bx - ax, dy = by - ay, l2 = dx * dx + dy * dy;
    int x0 = (int)fmaxf(0, fminf(ax, bx) - glow), x1 = (int)fminf((float)l->w - 1, fmaxf(ax, bx) + glow);
    int y0 = (int)fmaxf(0, fminf(ay, by) - glow), y1 = (int)fminf((float)l->h - 1, fmaxf(ay, by) + glow);
    if (x0 > x1 || y0 > y1) return;
    if (x0 < l->x0) l->x0 = x0;
    if (y0 < l->y0) l->y0 = y0;
    if (x1 >= l->x1) l->x1 = x1 + 1;
    if (y1 >= l->y1) l->y1 = y1 + 1;
    for (int y = y0; y <= y1; y++)
        for (int x = x0; x <= x1; x++) {
            float px = x + 0.5f - ax, py = y + 0.5f - ay, t = l2 > 0 ? clampf((px * dx + py * dy) / l2, 0, 1) : 0;
            px -= t * dx;
            py -= t * dy;
            float d2 = px * px + py * py;
            if (d2 >= glow * glow) continue;
            float g = 1 - sqrtf(d2) / glow, k = clampf(core - sqrtf(d2) + 0.5f, 0, 1);
            int v = (int)(255 * bright * fmaxf(0.34f * g * g, 0.92f * k));
            uint16_t *m = l->mask + (size_t)y * l->w + x;
            if (v > *m >> 8) *m = (uint16_t)(v << 8 | fast);
        }
}

void gwa_trail(gwa_layer *l, const gwa_view *v, int16_t (*path)[2], int a, int b, const uint8_t rgb[3], float bright)
{
    enum { EACH = GWA_EACH, BEAD = 30 };        /* a stretch, a bead (steps) */
    l->x0 = l->w;
    l->y0 = l->h;
    l->x1 = l->y1 = 0;
    if (!l->mask) return;
    float core = fmaxf(0.55f, 0.2f * v->s), glow = fmaxf(2, 1.35f * v->s);
    for (int i = a - a % EACH; i < b; i += EACH) {
        int j = i + EACH < b ? i + EACH : b;
        float ax, ay, bx, by;
        gwa_to(v, path[i][0] / 64.0f, path[i][1] / 64.0f, &ax, &ay);
        gwa_to(v, path[j][0] / 64.0f, path[j][1] / 64.0f, &bx, &by);
        float step = hypotf((float)(path[j][0] - path[i][0]), (float)(path[j][1] - path[i][1])) / 64 / (j - i);
        int fast = (int)(255 * clampf((step - 0.25f) / 0.9f, 0, 1));
        light(l, ax, ay, bx, by, core, glow, bright, fast);
        if (i % BEAD == 0) light(l, ax, ay, ax, ay, 2.1f * core, 1.2f * glow, bright, fast);
    }
    for (int y = l->y0; y < l->y1; y++)
        for (int x = l->x0; x < l->x1; x++) {
            size_t at = (size_t)y * l->w + x;
            unsigned m = l->mask[at] >> 8, fast = l->mask[at] & 255;
            if (!m) continue;
            /* pale where it is brightest, the paler the faster */
            unsigned pale = m * m / 255 * (90 + fast / 2) / 255;
            for (int i = 0; i < 3; i++) {
                unsigned c = rgb[i] + (255 - rgb[i]) * pale / 255, u = l->under[4 * at + i];
                c = c * m / 255;
                l->out[4 * at + i] = (uint8_t)(255 - (255 - u) * (255 - c) / 255);
            }
        }
}

/* ---- the sounds -------------------------------------------------------------------------------------------------- */
#define RATE 44100
static float *clip[GWA_SNDS];
static int len[GWA_SNDS];

static void synth(int s)
{
    static const float SECONDS[GWA_SNDS] = {0.9f, 0.45f, 1.7f, 0.8f, 0.5f, 0.22f};
    int n = (int)(SECONDS[s] * RATE);
    float *c = calloc((size_t)n, sizeof(float)), low = 0, mid = 0, ph = 0;
    if (!c) return;
    uint32_t r = 41u + (uint32_t)s;
    for (int i = 0; i < n; i++) {
        float t = i / (float)RATE, u = i / (float)n, v = 0;
        r = r * 1664525u + 1013904223u;
        float w = (r >> 16) / 32768.0f - 1;
        if (s == GWA_LAUNCH) {                  /* a puff, then a jet that goes away */
            float k = 0.02f + 0.25f * expf(-4 * t);
            low += k * (w - low);
            mid += k * (low - mid);
            ph += (150 + 360 * u) / RATE;
            v = 1.5f * mid * clampf(t * 40, 0, 1) * (1 - u) * (1 - u) + 0.13f * sinf(2 * ART_PI * ph) * clampf(t * 20, 0, 1) * expf(-5 * t);
        } else if (s == GWA_CRASH) {            /* a dull thud on the ground */
            low += 0.12f * (w - low);
            v = 0.7f * sinf(2 * ART_PI * (120 - 110 * t) * t) * expf(-13 * t) + 0.9f * low * expf(-16 * t);
        } else if (s == GWA_BOOM) {             /* a station: a long rumble, a chord of bright metal over it */
            low += (0.03f + 0.2f * expf(-7 * t)) * (w - low);
            mid += 0.3f * (low - mid);
            v = 1.5f * mid * expf(-2.6f * t) + 0.55f * sinf(2 * ART_PI * (74 - 18 * u) * t) * expf(-3.2f * t);
            static const float F[4] = {523.3f, 784, 1046.5f, 1318.5f};
            for (int k = 0; k < 4; k++) {
                float q = t - 0.16f - 0.075f * k;
                if (q > 0) v += 0.1f * sinf(2 * ART_PI * F[k] * q) * expf(-3.4f * q);
            }
        } else if (s == GWA_PING) {             /* so near: a shield rings */
            v = 0.24f * (sinf(2 * ART_PI * 1174.7f * t) + 0.5f * sinf(2 * ART_PI * 1760 * t) + 0.25f * sinf(2 * ART_PI * 3140 * t)) *
                expf(-6 * t) * (0.75f + 0.25f * sinf(2 * ART_PI * 11 * t));
        } else if (s == GWA_FIZZ) {             /* lost: a falling whistle, going out */
            ph += (720 - 480 * u) / RATE;
            v = 0.14f * sinf(2 * ART_PI * ph) * (1 - u) * (1 - u) * clampf(t * 60, 0, 1);
        } else {                                /* the moon set in its place */
            v = 0.34f * sinf(2 * ART_PI * (300 + 240 * u) * t) * expf(-16 * t) + 0.14f * sinf(2 * ART_PI * 910 * t) * expf(-26 * t);
        }
        c[i] = clampf(v, -1, 1) * clampf((n - i) / 500.0f, 0, 1);
    }
    clip[s] = c;
    len[s] = n;
}

void gwa_sound(int s, float volume, float pitch, int delay_ms)
{
    if (!clip[s]) synth(s);
    if (clip[s]) snd_play_own(clip[s], len[s], volume, pitch, delay_ms);
}
