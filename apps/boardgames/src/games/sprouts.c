/*
 * Bud to Bud (id sprouts) in RetroStone Board: buds on a page of a sketchbook, the stems two pens draw between them (the
 * rules and the notation: sprouts_rules.c, sprouts.h; the drawing: sprouts_ink.c).
 * Player 0's ink is green, its stems bear leaves; player 1's plum, with berries. A bud has a petal for each stem end it
 * can still take, turned to where there is room; full, it is a knot. A space where nobody can draw any more is washed in
 * the colour of dry paper (nobody's: it is no land won); its buds that still had petals sleep, pale. The last stem
 * takes the whole page: gold light along it, then all of it in its player's colour.
 * A finger draws from a bud: the ink follows it the legal way, whatever lines it brushes, and what is seen is what will
 * be drawn. Near a bud it can end on, the stem is there, the bud in gold light: let go. Or taps: a bud, points of the
 * paper to pass by, a bud. The new bud grows, then the whole drawing makes room. Before a person's first stem ever, a
 * glove (ghosthand.h) draws one.
 * The page fills the room (game.fill), upright, or lying on a wide screen.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "games/ghosthand.h"
#include "games/paper.h"
#include "games/pzkit.h"
#include "games/sprouts.h"
#include "games/sprouts_ink.h"
#include "shell.h"

#define FRAME 0.022f                            /* the walnut round the page, in page widths */
#define STEM_W 11.0f                            /* sizes in the sheet's units (INK_W across) */
#define HEART 13.0f
#define PETAL 13.5f
#define KNOT 8.5f
#define GRAB 95.0                               /* how far from a bud a finger still takes it */
#define SNAP 80.0                               /* a stem's end jumps to a bud so near */
#define LAST 140.0                              /* and to this near when the finger lifts */
#define HOME 50.0                               /* back so near its bud, the pen gives the stem up */
#define TAP 26.0                                /* a finger that moved less has tapped */
#define PEN_MS 620                              /* a bot's stem, drawn */
#define POP_MS 260                              /* a new bud */
#define REST_MS 850                             /* the drawing makes room */
#define WASH_MS 500
#define BLOOM_MS 1300                           /* the end: the whole drawing in flower */

#define SHOW_MS 4200                            /* the glove's stem, again and again: drawn until SHOW_UP */
#define SHOW_UP 2100

static const uint8_t INK[2][3] = {{38, 122, 70}, {158, 46, 116}}, PALE[2][3] = {{126, 196, 120}, {232, 142, 194}};
static const uint8_t WASH[2][3] = {{122, 190, 116}, {222, 132, 184}}, DRY[3] = {176, 160, 134};
static const uint8_t PETALS[3] = {248, 176, 40}, RIM[3] = {96, 58, 30}, DARK[3] = {70, 46, 34}, ASLEEP[3] = {206, 196, 176};

static bud_game G;
static ink K[BUD_MOVES + 1];                    /* the drawing after each move, at rest once the next is played */
static int rested;                              /* the steps the last one has made towards its rest */
static int dots = 4;
static ghost_hand hint = {.key = "sprouts/draw"};
static Uint32 nudge;                            /* a finger put down where no stem starts: when; 0 */
#define NUDGE_MS 900
static struct { int on, bot; Uint32 t0; int rung; } anim;
static struct {
    int on, down, from, to, points, moved;      /* a stem begun; the finger down; its buds; the points tapped */
    float x, y, x0, y0;                         /* the finger, where it came down */
    double far;                                 /* the farthest it has been from its bud */
    ink_trace *t;
    int fresh;                                  /* the finger moved since the stem below was looked for */
    double run, seen;                           /* how far it went; then */
    char note[64];                              /* the stem as it would be drawn now; "": none */
    ink k;
    double turn, px, py;                        /* the area gone round */
} pen;

/* ---- the position ------------------------------------------------------------------------------------------------ */
static const bud_pos *now(void) { return bud_now(&G); }

static void drop(void)                          /* the stem begun is given up */
{
    ink_trace_free(pen.t);
    memset(&pen, 0, sizeof pen);
    pen.to = -1;
}

static void settle(int steps)                   /* the drawing on its way to rest, no farther than its last step */
{
    if (steps > INK_STEPS) steps = INK_STEPS;
    if (steps > rested) ink_relax(&K[G.ply], now(), rested, steps);
    if (steps > rested) rested = steps;
}

static void calm(void)
{
    drop();
    settle(INK_STEPS);
    anim.on = 0;
}

static void start(int variant)
{
    dots = 3 + (variant < 0 || variant > 3 ? 1 : variant);
    memset(&G, 0, sizeof G);
    bud_new(&G.pos[0], dots);
    ink_new(&K[0], dots);
    rested = INK_STEPS;
    calm();
}

static int status(void) { return now()->over ? gs_win(now()->over - 1) : GS_PLAY; }
static int turn(void) { return now()->side; }

static int play(const char *note)               /* the move, its drawing not yet at rest */
{
    settle(INK_STEPS);
    if (G.ply >= BUD_MOVES) return 0;
    K[G.ply + 1] = K[G.ply];
    if (!ink_draw(&K[G.ply + 1], now(), note) || !bud_play(&G, note)) return 0;
    rested = 0;
    return 1;
}

static int undo(void)
{
    if (!G.ply) return 0;
    drop();
    G.ply--;
    rested = INK_STEPS;
    anim.on = 0;
    return 1;
}

static int script(const char *s)
{
    int ok = 1;
    while (ok && *s) {
        char m[64];
        int n = 0;
        while (*s == ' ') s++;
        for (; *s && *s != ' '; s++)
            if (n < 63) m[n++] = *s;
        m[n] = 0;
        if (n) ok = play(m);
    }
    calm();
    return ok;
}

static int history(int i, char *move, int cap)
{
    if (move && i >= 0 && i < G.ply && (int)strlen(G.note[i]) < cap) strcpy(move, G.note[i]);
    return G.ply;
}

static int animate(const char *note, int bot)
{
    if (!play(note)) return 0;
    anim.on = 1;
    anim.bot = bot;
    anim.t0 = ui_ms();
    anim.rung = 0;
    return 1;
}

const bud_game *sprouts_live(void) { return &G; }
int sprouts_show(const char *move)
{
    drop();
    return animate(move, 1);
}

/* ms since the stem was there whole (a bot's is drawn first); after everything: a large number */
static int since(void) { return anim.on ? (int)(ui_ms() - anim.t0) - (anim.bot ? PEN_MS : 0) : 1 << 20; }
static int show_ms(void) { return POP_MS / 2 + REST_MS + (now()->over ? BLOOM_MS : 0); }
static int busy(void) { return anim.on && since() < show_ms(); }

/* who closed each face of the position after `ply` moves (-1: one can still draw there) */
static void closers(int ply, int8_t who[BUD_FACES])
{
    memset(who, -1, BUD_FACES);
    for (int i = 1; i <= ply; i++)
        for (int f = 0; f < G.pos[i].faces; f++)
            if (who[f] < 0 && !bud_alive(&G.pos[i], f)) who[f] = (int8_t)G.pos[i - 1].side;
}

/* the buds a stem from s can end on now, a bit each */
static uint32_t ends(const bud_pos *p, int s)
{
    int c[3], e[3], k = bud_corners(p, s, c);
    uint32_t r = 0;
    if (p->over || !k) return 0;
    for (int b = 0; b < p->spots; b++) {
        int n = bud_corners(p, b, e);
        for (int i = 0; i < k; i++)
            for (int j = 0; j < n; j++)
                if ((b != s || p->deg[s] < 2) && bud_face(p, s, c[i]) == bud_face(p, b, e[j])) r |= 1u << b;
    }
    return r;
}

/* ---- the page on the screen --------------------------------------------------------------------------------------------- */
static float ox, oy, S;                         /* the page's top left corner; pixels a unit */
static int turned, bw, bh, made_w, made_t = -1, fr;
static float bx, by;
static SDL_Texture *t_board, *t_wash, *t_flower[3], *t_leaf[2];

static void xy(ink_pt q, float *x, float *y)
{
    if (ui.flipped) { q.x = INK_W - q.x; q.y = INK_H - q.y; }
    *x = ox + S * (float)(turned ? q.y : q.x);
    *y = oy + S * (float)(turned ? INK_W - q.x : q.y);
}
static ink_pt sheet_at(float x, float y)
{
    ink_pt q = {(x - ox) / S, (y - oy) / S};
    if (turned) q = (ink_pt){INK_W - q.y, q.x};
    if (ui.flipped) q = (ink_pt){INK_W - q.x, INK_H - q.y};
    return q;
}

static void tex(SDL_Texture **t, int w, int h, const uint8_t *o)
{
    ui_free(t);
    *t = ui_tex(w, h, o);
}

/* a flower, d x d: player 0's, 1's, or white (2) */
static void paint_flower(uint8_t *o, int W, int H, float cx, float cy, float r, int kind, float turn)
{
    static const uint8_t white[3] = {255, 252, 240}, heart[3] = {250, 190, 50};
    const uint8_t *c = kind == 2 ? white : kind ? PALE[1] : PALE[0];
    int n = kind == 2 ? 7 : kind ? 5 : 6;
    for (int pass = 0; pass < 2; pass++)
        for (int i = 0; i < n; i++) {
            float a = turn + 6.2831853f * i / n, k = 0.56f * r, q = r * (n == 7 ? 0.29f : 0.36f);
            pzk_ball(o, W, H, cx + k * cosf(a), cy + k * sinf(a), q + (pass ? 0 : fmaxf(0.7f, 0.07f * r)), pass ? c : RIM,
                     pass ? 1 : 0.8f, pass ? 0.35f : 0);
        }
    pzk_ball(o, W, H, cx, cy, 0.31f * r, RIM, 0.8f, 0);
    pzk_ball(o, W, H, cx, cy, 0.25f * r, heart, 1, 0.4f);
}

/* a leaf (player 0's) or a pair of berries (1's) pointing right from the picture's middle left */
static void paint_leaf(uint8_t *o, int w, int kind)
{
    float c = w / 2.0f;
    if (kind) {
        pzk_stroke(o, w, w, 0, c, 0.42f * w, c, fmaxf(0.7f, 0.045f * w), INK[1], 1);
        pzk_ball(o, w, w, 0.62f * w, c, 0.27f * w, INK[1], 1, 0);
        pzk_ball(o, w, w, 0.62f * w, c, 0.27f * w - fmaxf(0.8f, 0.07f * w), PALE[1], 1, 0.5f);
        return;
    }
    for (int y = 0; y < w; y++)
        for (int x = 0; x < w; x++) {
            float t = (x + 0.5f) / w, h = 0.31f * w * powf(sinf(ART_PI * clampf(t, 0, 1)), 0.8f) * (1.15f - 0.45f * t);
            float d = h - fabsf(y + 0.5f - c), in = clampf(d + 0.5f, 0, 1);
            uint8_t *p = o + 4 * (y * w + x);
            pzk_over(p, INK[0], in);
            pzk_over(p, PALE[0], clampf(d - fmaxf(0.8f, 0.07f * w) + 0.5f, 0, 1));
            if (t < 0.75f) pzk_over(p, INK[0], in * clampf(fmaxf(0.5f, 0.03f * w) - fabsf(y + 0.5f - c) + 0.5f, 0, 1));
        }
}

/* the page: its paper in the walnut frame */
static void paint_page(uint8_t *o, int w, int h, int f)
{
    art_plank(w - 2 * f, h - 2 * f, f, o);
    float edge = 0.06f * (w < h ? w : h);
    for (int y = f; y < h - f; y++)
        for (int x = f; x < w - f; x++)
            paper_pixel(o + 4 * ((size_t)y * w + x), x, y, fminf(fminf(x - f, w - f - 1 - x), fminf(y - f, h - f - 1 - y)), edge);
}

/* a wash of watercolour, white: how much of the colour each pixel takes */
static float wash_at(int x, int y, float c)
{
    float u = x / c, v = y / c;
    float a = sinf(2.1f * u + 1.3f * sinf(1.7f * v)) + sinf(1.9f * v + 1.6f * sinf(1.3f * u + 2)) +
              0.6f * sinf(4.3f * u - 3.1f * v);
    return clampf(0.80f + 0.07f * a + 0.10f * art_noise(x, y), 0, 1);
}

static void layout(box b)
{
    float w = (float)INK_W, h = (float)INK_H, m = 2 * FRAME * w;
    float up = fminf(b.w / (w + m), b.h / (h + m)), lie = fminf(b.w / (h + m), b.h / (w + m));
    turned = lie > 1.02f * up;
    S = fmaxf(up, lie);
    int pw = (int)(S * (turned ? h : w)), ph = (int)(S * (turned ? w : h));
    fr = (int)fmaxf(3, FRAME * w * S);
    bw = pw + 2 * fr;
    bh = ph + 2 * fr;
    bx = floorf(b.x + (b.w - bw) / 2);
    by = floorf(b.y + (b.h - bh) / 2);
    ox = bx + fr;
    oy = by + fr;
    ui_board_used(bx, by, (float)bw, (float)bh);
    if (made_w == bw && made_t == turned) return;
    made_w = bw;
    made_t = turned;
    uint8_t *o = ui_buf(bw, bh);
    paint_page(o, bw, bh, fr);
    tex(&t_board, bw, bh, o);
    o = ui_buf(pw, ph);
    for (int y = 0; y < ph; y++)
        for (int x = 0; x < pw; x++) {
            uint8_t *p = o + 4 * ((size_t)y * pw + x);
            p[0] = p[1] = p[2] = 255;
            p[3] = (uint8_t)(255 * wash_at(x, y, 90 * S));
        }
    tex(&t_wash, pw, ph, o);
    int d = (int)(64 * S) | 1;
    for (int i = 0; i < 3; i++) {
        o = ui_buf(d, d);
        memset(o, 0, (size_t)d * d * 4);
        paint_flower(o, d, d, d / 2.0f, d / 2.0f, 0.47f * d, i, 0.3f);
        tex(&t_flower[i], d, d, o);
    }
    int l = (int)fmaxf(7, 30 * S);
    for (int i = 0; i < 2; i++) {
        o = ui_buf(l, l);
        memset(o, 0, (size_t)l * l * 4);
        paint_leaf(o, l, i);
        tex(&t_leaf[i], l, l, o);
    }
}

/* ---- drawing ------------------------------------------------------------------------------------------------------------ */
#define ROUND 4                                 /* pieces a stretch between two points is bent in */
#define BEND (ROUND * (INK_POINTS + 2) * 4)
static int bend(const ink_pt *q, int n, SDL_FPoint *out, int cap)   /* through the points, round (Catmull and Rom's) */
{
    int c = 0;
    for (int i = 0; i + 1 < n; i++) {
        ink_pt a = q[i ? i - 1 : 0], b = q[i], d = q[i + 1], e = q[i + 2 < n ? i + 2 : n - 1];
        for (int j = 0; j < ROUND && c < cap - 1; j++) {
            double t = (double)j / ROUND, u = t * t, v = u * t;
            ink_pt z = {0.5 * (2 * b.x + (d.x - a.x) * t + (2 * a.x - 5 * b.x + 4 * d.x - e.x) * u + (3 * b.x - a.x - 3 * d.x + e.x) * v),
                        0.5 * (2 * b.y + (d.y - a.y) * t + (2 * a.y - 5 * b.y + 4 * d.y - e.y) * u + (3 * b.y - a.y - 3 * d.y + e.y) * v)};
            xy(z, &out[c].x, &out[c].y);
            c++;
        }
    }
    if (n) { xy(q[n - 1], &out[c].x, &out[c].y); c++; }
    return c;
}

/* a ribbon w pixels wide, its edges smoothed, in one piece (no seams where it is see-through) */
static void ribbon(const SDL_FPoint *q, int n, float w, const uint8_t rgb[3], float alpha)
{
    static SDL_Vertex v[4 * BEND];
    static int ix[18 * BEND];
    int k = 0;
    if (n < 2) return;
    if (n > BEND) n = BEND;
    SDL_Color in = {rgb[0], rgb[1], rgb[2], (Uint8)(255 * clampf(alpha, 0, 1))}, out = {rgb[0], rgb[1], rgb[2], 0};
    float h = fmaxf(0.1f, w / 2 - 0.5f);
    for (int i = 0; i < n; i++) {
        float dx = q[i + 1 < n ? i + 1 : i].x - q[i ? i - 1 : 0].x, dy = q[i + 1 < n ? i + 1 : i].y - q[i ? i - 1 : 0].y;
        float l = hypotf(dx, dy), side[4] = {-h - 1, -h, h, h + 1};
        if (l < 1e-4f) { dx = 1; dy = 0; l = 1; }
        for (int j = 0; j < 4; j++) {
            v[4 * i + j].position.x = q[i].x - dy / l * side[j];
            v[4 * i + j].position.y = q[i].y + dx / l * side[j];
            v[4 * i + j].color = j == 1 || j == 2 ? in : out;
            v[4 * i + j].tex_coord = (SDL_FPoint){0, 0};
        }
        if (i)
            for (int j = 0; j < 3; j++) {
                int a = 4 * (i - 1) + j, b = 4 * i + j;
                int s[6] = {a, a + 1, b, b, a + 1, b + 1};
                memcpy(ix + k, s, sizeof s);
                k += 6;
            }
    }
    SDL_SetRenderDrawBlendMode(ui.r, SDL_BLENDMODE_BLEND);
    SDL_RenderGeometry(ui.r, NULL, v, 4 * n, ix, k);
}

static void stem(const SDL_FPoint *q, int n, int who, float a)   /* its ink, a lit line along it */
{
    float w = fmaxf(2.4f, STEM_W * S);
    ribbon(q, n, w, INK[who], a);
    if (w > 3) ribbon(q, n, 0.36f * w, PALE[who], 0.75f * a);
}

static int points(const ink *k, const bud_pos *p, int l, ink_pt *q)
{
    int n = k->line[l].n + 2;
    for (int i = 0; i < n; i++) q[i] = ink_at(k, p, l, i);
    return n;
}

/* the pen's stroke, part t of it from the start: points q cut short */
static int cut(SDL_FPoint *q, int n, float t)
{
    float len = 0, run = 0;
    for (int i = 1; i < n; i++) len += hypotf(q[i].x - q[i - 1].x, q[i].y - q[i - 1].y);
    len *= t;
    for (int i = 1; i < n; i++) {
        float d = hypotf(q[i].x - q[i - 1].x, q[i].y - q[i - 1].y);
        if (run + d >= len) {
            float u = d > 0 ? (len - run) / d : 0;
            q[i].x = q[i - 1].x + u * (q[i].x - q[i - 1].x);
            q[i].y = q[i - 1].y + u * (q[i].y - q[i - 1].y);
            return i + 1;
        }
        run += d;
    }
    return n;
}

static void ball(float x, float y, float d, const uint8_t rgb[3], float a)
{
    pzk_dot(x, y, fmaxf(1, d), 0, (pzk_rgba){rgb[0], rgb[1], rgb[2], (Uint8)(255 * clampf(a, 0, 1))}, 0);
}

/* the closed spaces' washes: fade 0..1 for those closed by the last move; won 0..1: the last stem's colour over all */
static void washes(float fade, float won)
{
    static double q[6 * 1200];
    static uint8_t face[1200];
    static SDL_Vertex v[3 * 1200];
    int8_t who[BUD_FACES], was[BUD_FACES];
    const bud_pos *p = now();
    uint32_t set = 0;
    uint8_t c[3];
    for (int i = 0; i < 3; i++) c[i] = (uint8_t)(DRY[i] + (p->over ? won * (WASH[p->over - 1][i] - DRY[i]) : 0));
    closers(G.ply, who);
    closers(G.ply ? G.ply - 1 : 0, was);
    for (int f = 0; f < p->faces; f++)
        if (who[f] >= 0) set |= 1u << f;
    if (!set) return;
    int n = ink_fill(&K[G.ply], p, set, q, face, 1200);
    for (int i = 0; i < 3 * n; i++) {
        int f = face[i / 3];
        xy((ink_pt){q[2 * i], q[2 * i + 1]}, &v[i].position.x, &v[i].position.y);
        v[i].color = (SDL_Color){c[0], c[1], c[2], (Uint8)((95 + 55 * (p->over ? won : 0)) * (was[f] >= 0 ? 1 : fade))};
        v[i].tex_coord.x = clampf((v[i].position.x - ox) / (bw - 2 * fr), 0, 1);
        v[i].tex_coord.y = clampf((v[i].position.y - oy) / (bh - 2 * fr), 0, 1);
    }
    SDL_SetTextureBlendMode(t_wash, SDL_BLENDMODE_BLEND);
    SDL_RenderGeometry(ui.r, t_wash, v, 3 * n, NULL, 0);
}

/* the room round point q, up to `most`, line `but` left out */
static double room(const ink *k, const bud_pos *p, ink_pt q, int but, double most)
{
    for (int l = 0; l < 2 * p->moves; l++)
        for (int i = 0; l != but && i <= k->line[l].n; i++) {
            ink_pt a = ink_at(k, p, l, i), b = ink_at(k, p, l, i + 1);
            most = fmin(most, pzk_seg_dist((float)q.x, (float)q.y, (float)a.x, (float)a.y, (float)b.x, (float)b.y));
        }
    for (int s = 0; s < p->spots; s++) most = fmin(most, hypot(k->bud[s].x - q.x, k->bud[s].y - q.y) - 20);
    return most;
}

/* the leaves of a line, as large as the room beside it lets them */
static void leaves(const ink *k, const bud_pos *p, int l, float grown)
{
    int n = k->line[l].n, who = (l >> 1) & 1, i = (n + 1) / 2;
    if (n < 3 || grown <= 0) return;
    ink_pt a = ink_at(k, p, l, i - 1), b = ink_at(k, p, l, i), c = ink_at(k, p, l, i + 1);
    double dx = c.x - a.x, dy = c.y - a.y, h = hypot(dx, dy);
    if (h < 1) return;
    dx /= h;
    dy /= h;
    int side = l & 1 ? 1 : -1;
    double ux = 0.62 * dx - side * 0.78 * dy, uy = 0.62 * dy + side * 0.78 * dx;
    double r = room(k, p, (ink_pt){b.x + 22 * ux, b.y + 22 * uy}, l, 24);
    if (r < 9) return;
    double w = 34 * clampf((float)(r - 3) / 17, 0, 1) * grown;
    float x, y, x1, y1;
    xy((ink_pt){b.x + (w / 2 + 2) * ux, b.y + (w / 2 + 2) * uy}, &x, &y);
    xy((ink_pt){b.x + (w / 2 + 30) * ux, b.y + (w / 2 + 30) * uy}, &x1, &y1);
    SDL_SetTextureAlphaMod(t_leaf[who], 255);
    ui_put_rot(t_leaf[who], x, y, (float)w * S, (float)w * S, atan2f(y1 - y, x1 - x) * 180 / ART_PI);
}

/* where bud s's petals point (the screen's angles): one for each life, where there is room between its stems */
static int petals(const ink *k, const bud_pos *p, int s, float a[3])
{
    float x, y, x1, y1, e[2];
    int d = p->first[s], n = p->deg[s];
    xy(k->bud[s], &x, &y);
    for (int i = 0; i < n && i < 2; i++, d = p->next[d]) {
        int l = d >> 1;
        xy(ink_at(k, p, l, d & 1 ? k->line[l].n : 1), &x1, &y1);
        e[i] = atan2f(y1 - y, x1 - x);
    }
    if (!n) for (int i = 0; i < 3; i++) a[i] = -ART_PI / 2 + 2 * ART_PI / 3 * i + 0.35f * (s - 2);
    else if (n == 1) { a[0] = e[0] + 2.1f; a[1] = e[0] - 2.1f; }
    else {
        float g = fmodf(e[1] - e[0] + 4 * ART_PI, 2 * ART_PI);
        a[0] = g > ART_PI ? e[0] + g / 2 : e[0] + g / 2 + ART_PI;
    }
    return 3 - n;
}

/* the last petal swings over when the other side of its stem has more room, it doesn't jump */
static float swing(int s, float to)
{
    static float is[BUD_SPOTS];
    static Uint32 at[BUD_SPOTS];
    Uint32 t = ui_ms(), dt = t - at[s];
    float d = remainderf(to - is[s], 2 * ART_PI);
    if (!at[s] || dt > 400) is[s] = to;
    else is[s] += d * (1 - expf(-(float)dt / 90));
    at[s] = t;
    if (fabsf(remainderf(to - is[s], 2 * ART_PI)) < 0.02f) is[s] = to;
    else ui_animate();
    return is[s];
}

static void draw_bud(const ink *k, const bud_pos *p, int s, float size, float a)
{
    float x, y, q[3], u = S * size;
    xy(k->bud[s], &x, &y);
    if (p->deg[s] >= 3) {
        ball(x, y, 2 * (KNOT + 2) * u, RIM, a);
        ball(x, y, 2 * KNOT * u - 1, DARK, a);
        return;
    }
    int n = petals(k, p, s, q), wake = ends(p, s) != 0;
    if (n == 1) q[0] = swing(s, q[0]);
    const uint8_t *c = wake ? PETALS : ASLEEP;
    float r = PETAL * u, m = 17.5f * u, line = fmaxf(1, 3 * u);
    if (!p->deg[s]) m = 16 * u;
    ui_shadow_flat(x, y, 56 * u, 56 * u, 0.5f * a);
    for (int i = 0; i < n; i++) ball(x + m * cosf(q[i]), y + m * sinf(q[i]), 2 * (r + line), RIM, a * (wake ? 1 : 0.6f));
    ball(x, y, 2 * (HEART * u + line), RIM, a * (wake ? 1 : 0.6f));
    for (int i = 0; i < n; i++) {
        ball(x + m * cosf(q[i]), y + m * sinf(q[i]), 2 * r, c, a);
        ball(x + m * cosf(q[i]) - 0.25f * r, y + m * sinf(q[i]) - 0.3f * r, 0.75f * r, (const uint8_t[3]){255, 236, 170}, a * (wake ? 0.8f : 0.3f));
    }
    ball(x, y, 2 * HEART * u, wake ? DARK : (const uint8_t[3]){150, 134, 116}, a);
}

/* the end: each bud in flower, the last stem's first */
static void bloom(const ink *k, const bud_pos *p, int t)
{
    for (int s = 0; s < p->spots; s++) {
        float f = clampf((t - 38.0f * (p->spots - 1 - s)) / 420, 0, 1), x, y;
        if (f <= 0) continue;
        f = f < 0.7f ? 1.15f * ui_ease(f / 0.7f) : 1.15f - 0.15f * (f - 0.7f) / 0.3f;
        xy(k->bud[s], &x, &y);
        int kind = s < dots ? 2 : (s - dots) & 1;
        float d = (float)fmin(64, 1.5 * room(k, p, k->bud[s], -2, 60) + 80) * S * f;
        ui_put_rot(t_flower[kind], x, y, d, d, 40 * s + 60 * (1 - f));
    }
}

static int target(ink_pt q, double reach);
static void look(int to);
static int bots_turn(void) { return ui_bot_seats() >> turn() & 1; }

/* on a new page: the glove draws a stem from bud to bud; ms of its show. The stem under the buds, then the glove */
static void draw_hint(int ms, int glove)
{
    static SDL_FPoint way[BEND];
    ink_pt a = K[0].bud[0], b = K[0].bud[1], q[12];
    double dx = b.x - a.x, dy = b.y - a.y, h = hypot(dx, dy);
    for (int i = 0; i < 12; i++) {
        double t = i / 11.0, s = 0.13 * h * sin(6.2831853 * t);
        q[i] = (ink_pt){a.x + t * dx - s * dy / h, a.y + t * dy + s * dx / h};
    }
    int n = bend(q, 12, way, BEND), mid = n / 2;
    float go = gh_go(ms, GH_TAP + 60, SHOW_UP - 100), fade = 1 - gh_go(ms, SHOW_MS - 900, SHOW_MS - 500);
    SDL_FPoint half = way[mid];
    n = cut(way, n, go);
    if (!glove) {
        if (go > 0) stem(way, n, turn(), 0.75f * fade);
        float in = gh_go(ms, SHOW_UP + 100, SHOW_UP + 100 + POP_MS);   /* the new bud */
        ball(half.x, half.y, 26 * S * in, INK[turn()], in > 0 ? fade : 0);
        ball(half.x, half.y, 15 * S * in, PETALS, in > 0 ? fade : 0);
        return;
    }
    float size = 1.1f * ui.unit, deg = ui_upside(turn()) ? 180 : 0;
    float in = gh_go(ms, 0, GH_TAP - 120), out = gh_go(ms, SHOW_UP + 200, SHOW_UP + 600);
    float away = (1 - in + 0.6f * out) * (deg != 0 ? -0.9f : 0.9f) * size;
    gh_draw(way[n - 1].x + 0.5f * away, way[n - 1].y + away, size,
            gh_go(ms, GH_TAP - 100, GH_TAP) * (1 - gh_go(ms, SHOW_UP, SHOW_UP + 120)), in * (1 - out), deg);
}

static void draw(void)
{
    static SDL_FPoint q[2 * BEND];
    static ink_pt u[600];
    const bud_pos *p = now();
    int t = since(), fresh = G.ply && t < 1 << 19, la = 2 * p->moves - 2;
    if (anim.on) {
        settle(t <= 0 ? 0 : (int)((float)t / REST_MS * INK_STEPS));
        if (t >= 0 && anim.rung < 1) {
            anim.rung = 1;
            ui_sound(SND_PLACE);
        }
        if (t >= POP_MS / 2 && anim.rung < 2) {
            int8_t a[BUD_FACES], b[BUD_FACES];
            int closed = 0;
            anim.rung = 2;
            closers(G.ply, a);
            closers(G.ply - 1, b);
            for (int f = 0; f < p->faces; f++) closed |= a[f] >= 0 && (f >= G.pos[G.ply - 1].faces || b[f] < 0);
            ui_sound_soft(closed ? SND_CHECK : SND_TAP, closed ? 0.55f : 0.8f);
        }
        if (busy()) ui_animate();
        else {
            settle(INK_STEPS);
            anim.on = 0;
        }
    }
    const ink *k = &K[G.ply];
    ui_put(t_board, bx, by, (float)bw, (float)bh);
    washes(fresh ? clampf((t - POP_MS / 2.0f) / WASH_MS, 0, 1) : 1,
           fresh ? clampf((t - POP_MS / 2.0f - REST_MS) / WASH_MS, 0, 1) : 1);
    int show = gh_ms(&hint, !G.ply && !pen.on && !bots_turn());
    if (show >= 0) draw_hint(show %= SHOW_MS, 0);
    for (int l = 0; l < 2 * p->moves; l++) {    /* the last stem brighter: a halo of light under it */
        if (l < la) continue;
        int n = bend(u, points(k, p, l, u), q, 2 * BEND);
        if (t >= 0) ribbon(q, n, (p->over ? 4 : 2.6f) * fmaxf(2.4f, STEM_W * S), (const uint8_t[3]){255, 214, 90}, p->over ? 0.9f : 0.5f);
    }
    for (int l = 0; l < la; l++) stem(q, bend(u, points(k, p, l, u), q, 2 * BEND), (l >> 1) & 1, 1);
    if (G.ply) {                                /* the last one, maybe still under the bot's pen */
        int n = points(k, p, la, u);
        n += points(k, p, la + 1, u + n - 1) - 1;
        n = bend(u, n, q, 2 * BEND);
        if (t < 0) n = cut(q, n, ui_ease(clampf(1 + (float)t / PEN_MS, 0, 1)));
        stem(q, n, (la >> 1) & 1, 1);
        if (t < 0) ball(q[n - 1].x, q[n - 1].y, 20 * S, INK[(la >> 1) & 1], 1);
    }
    for (int l = 0; l < 2 * p->moves; l++) leaves(k, p, l, l < la ? 1 : clampf((float)(t - 200) / 500, 0, 1));

    uint32_t to = 0;
    if (pen.fresh) {
        pen.fresh = 0;
        look(target((ink_pt){pen.px, pen.py}, SNAP));
    }
    if (pen.on) {                               /* the stem being drawn, under the buds */
        const bud_pos *z = p;
        double off = 0;
        int n;
        to = ends(p, pen.from);
        if (pen.note[0]) {
            bud_pos next = *z;
            bud_move m;
            bud_read(z, pen.note, &m);
            bud_make(&next, m);
            n = points(&pen.k, &next, la + 2, u);
            n += points(&pen.k, &next, la + 3, u + n - 1) - 1;
            stem(q, bend(u, n, q, 2 * BEND), p->side, 1);
            float x, y;
            xy(pen.k.bud[next.spots - 1], &x, &y);
            ball(x, y, 26 * S, INK[p->side], 1);
            ball(x, y, 15 * S, PETALS, 1);
        } else if (pen.t && (pen.points || pen.far > TAP)) {
            n = ink_trace_way(pen.t, u, 500, &off);
            n = bend(u, n, q, 2 * BEND);
            stem(q, n, p->side, 0.7f);
            if (off > 55) ui_mark_glow(q[n - 1].x, q[n - 1].y, 110 * S);    /* it can go no farther */
            ball(q[n - 1].x, q[n - 1].y, 24 * S, INK[p->side], 1);
            ball(q[n - 1].x, q[n - 1].y, 12 * S, PALE[p->side], 1);
        }
        for (int s = 0; s < p->spots; s++) {
            float x, y;
            xy(k->bud[s], &x, &y);
            if (s == pen.from) ui_mark_gold_a(x, y, 150 * S, 0.7f);
            else if (to >> s & 1) ui_mark_gold_a(x, y, 150 * S, pen.note[0] && pen.to != s ? 0.35f : 1);
        }
        if (pen.note[0] && pen.to == pen.from) {
            float x, y;
            xy(k->bud[pen.from], &x, &y);
            ui_mark_gold(x, y, 190 * S);
        }
    }
    int over = p->over && t > POP_MS / 2 + REST_MS;
    if (nudge && (pen.on || p->over || bots_turn() || ui_ms() - nudge >= NUDGE_MS)) nudge = 0;
    if (nudge) {
        ui_animate();
        for (int s = 0; s < p->spots; s++) {
            float x, y;
            xy(k->bud[s], &x, &y);
            if (ends(p, s)) ui_mark_gold_a(x, y, 150 * S, sinf(ART_PI * (ui_ms() - nudge) / NUDGE_MS));
        }
    }
    for (int s = 0; s < p->spots; s++) {
        float size = 1, a = 1;
        if (fresh && s == p->spots - 1) {       /* the new bud swells, a little too much, then right */
            float f = (float)t / POP_MS;
            size = f <= 0 ? 0 : f < 0.7f ? 1.3f * ui_ease(f / 0.7f) : f < 1 ? 1.3f - 0.3f * (f - 0.7f) / 0.3f : 1;
        }
        if (pen.on && s != pen.from && !(to >> s & 1)) a = 0.45f;
        if (pen.note[0] && s == pen.to) size = 1.25f;
        const bud_pos *z = t < 0 && s < p->spots - 1 ? &G.pos[G.ply - 1] : p;   /* its petals until the pen is there */
        if (size > 0) draw_bud(k, z, s, size, a);
    }
    if (over) bloom(k, p, t > 1 << 19 ? 1 << 19 : t - POP_MS / 2 - REST_MS);
    if (show >= 0) draw_hint(show, 1);
}

/* ---- the finger ------------------------------------------------------------------------------------------------------------ */
/* the bud nearest to a point of the sheet among those of `set`, within reach; -1 */
static int bud_at(ink_pt q, uint32_t set, double reach)
{
    int best = -1;
    for (int s = 0; s < now()->spots; s++) {
        double d = hypot(K[G.ply].bud[s].x - q.x, K[G.ply].bud[s].y - q.y);
        if (set >> s & 1 && d < reach) { reach = d; best = s; }
    }
    return best;
}

/* the stem as it would be if it ended at bud `to` now (-1: none); the one there stays while the finger only trembles */
static void look(int to)
{
    if (to == pen.to && (to < 0 || (pen.note[0] && pen.run - pen.seen < 60))) return;
    pen.to = to;
    pen.seen = pen.run;
    pen.note[0] = 0;
    double off;
    if (to < 0 || !ink_trace_note(pen.t, to, pen.note, &off)) { pen.note[0] = 0; return; }
    if (!ink_trace_draw(pen.t, pen.note, &pen.k)) pen.note[0] = 0;
}

/* the bud the stem can end on, for a finger at q; none for a finger back on the pen's own bud: that gives the stem up,
 * unless it went round */
static int target(ink_pt q, double reach)
{
    ink_pt a = K[G.ply].bud[pen.from];
    uint32_t set = ends(now(), pen.from), own = 1u << pen.from;
    double turn = fabs(pen.turn), back = hypot(q.x - a.x, q.y - a.y);
    int round = turn > 9000 || (turn > 2500 && turn > 0.028 * pen.run * pen.run);   /* a small one, but round */
    if (pen.far < SNAP || !round || back > 0.9 * pen.far) set &= ~own;
    return !(set & own) && back < HOME ? -1 : bud_at(q, set, reach);
}

static void begin(int s)
{
    drop();
    pen.t = ink_trace_new(&K[G.ply], now(), s);
    if (!pen.t) return;
    pen.on = 1;
    pen.from = s;
    pen.px = K[G.ply].bud[s].x;
    pen.py = K[G.ply].bud[s].y;
}

static void go(ink_pt q)                        /* the pen goes on to a point */
{
    ink_pt a = K[G.ply].bud[pen.from];
    ink_trace_to(pen.t, q.x, q.y);
    pen.turn += ((pen.px - a.x) * (q.y - a.y) - (pen.py - a.y) * (q.x - a.x)) / 2;
    pen.run += hypot(q.x - pen.px, q.y - pen.py);
    pen.px = q.x;
    pen.py = q.y;
    pen.far = fmax(pen.far, hypot(q.x - a.x, q.y - a.y));
}

static void finish(void)
{
    char note[64];
    gh_learnt(&hint);
    strcpy(note, pen.note);
    drop();
    animate(note, 0);
}

static void press(float x, float y)
{
    if (status() != GS_PLAY || (anim.on && since() < 0)) return;    /* the bot's pen first */
    settle(INK_STEPS);
    ink_pt q = sheet_at(x, y);
    pen.x0 = x;
    pen.y0 = y;
    pen.moved = 0;
    if (pen.on) { pen.down = 1; return; }       /* by taps: seen as the finger lifts */
    uint32_t set = 0;
    for (int s = 0; s < now()->spots; s++)
        if (ends(now(), s)) set |= 1u << s;
    int s = bud_at(q, set, GRAB);
    if (s < 0) {                                /* no stem starts there: the buds where one can light up */
        nudge = ui_ms() | 1;
        ui_sound(SND_DENY);
        ui_animate();
        return;
    }
    begin(s);
    pen.down = pen.on;
    ui_sound(SND_TAP);
}

static void motion(float x, float y)
{
    if (!pen.on || !pen.down) return;
    if (!pen.moved && hypotf(x - pen.x0, y - pen.y0) < TAP * S) return;
    if (!pen.moved) {
        pen.moved = 1;
        uint32_t set = 0;
        for (int s = 0; s < now()->spots; s++)
            if (ends(now(), s)) set |= 1u << s;
        int s = bud_at(sheet_at(pen.x0, pen.y0), set, GRAB);
        if (s >= 0 && s != pen.from) {          /* dragged from another bud: a new stem */
            begin(s);
            pen.down = pen.on;
            pen.moved = 1;
            if (!pen.on) return;
        }
    }
    ink_pt q = sheet_at(x, y);
    go(q);
    pen.fresh = 1;                              /* the stem is looked for once a frame (draw) */
    ui_animate();
}

static void release(float x, float y)
{
    if (!pen.on || !pen.down) return;
    ink_pt q = sheet_at(x, y);
    pen.down = 0;
    if (pen.moved) {                            /* drawn: it ends on the bud there, or is given up */
        look(target(q, LAST));
        if (pen.note[0]) finish();
        else {
            ui_sound(SND_DENY);
            drop();
        }
        return;
    }
    if (!pen.points && pen.far == 0) { /* the first tap: its bud is chosen */
        pen.far = 1e-3;
        return;
    }
    int s = bud_at(q, ends(now(), pen.from) | 1u << pen.from, GRAB);
    if (s == pen.from && !pen.points) { ui_sound(SND_TAP); drop(); return; }    /* the same again: never mind */
    if (s < 0) {                                /* a point of the paper to pass by */
        uint32_t set = 0;
        for (int b = 0; b < now()->spots; b++)
            if (ends(now(), b)) set |= 1u << b;
        int other = bud_at(q, set, GRAB);
        if (other >= 0) {                       /* a bud out of its reach: that one, then */
            begin(other);
            pen.far = 1e-3;
            ui_sound(SND_TAP);
            return;
        }
        go(q);
        pen.points++;
        ui_sound_soft(SND_TAP, 0.7f);
        return;
    }
    go(K[G.ply].bud[s]);
    pen.to = -1;
    look(s);
    if (pen.note[0]) finish();
    else {
        ui_sound(SND_DENY);
        drop();
    }
}

/* ---- the shell's pictures ------------------------------------------------------------------------------------------------------ */
/* a player's sprig, size x size: green with leaves, plum with berries */
static void token(int player, int size, uint8_t *rgba)
{
    float u = size / 100.0f;
    const uint8_t *c = INK[player & 1], *l = PALE[player & 1];
    static const float LEAF[5][4] = {{50, 66, 22, 50}, {50, 58, 80, 40}, {50, 40, 26, 22}, {50, 36, 74, 16}, {50, 30, 50, 6}};
    pzk_stroke(rgba, size, size, 50 * u, 94 * u, 50 * u, 28 * u, 4.4f * u, c, 1);
    for (int i = 0; i < 5; i++) {
        float ax = LEAF[i][0], ay = LEAF[i][1], bx_ = LEAF[i][2], by_ = LEAF[i][3];
        if (player & 1) {
            pzk_stroke(rgba, size, size, ax * u, ay * u, bx_ * u, by_ * u, 3 * u, c, 1);
            pzk_ball(rgba, size, size, bx_ * u, (by_ + 4) * u, 13.5f * u, c, 1, 0);
            pzk_ball(rgba, size, size, bx_ * u, (by_ + 4) * u, 9.5f * u, l, 1, 0.5f);
        } else
            for (int pass = 0; pass < 2; pass++)    /* a leaf: discs along it, wide in the middle */
                for (int j = 0; j <= 24; j++) {
                    float t = j / 24.0f, r = 12.5f * powf(sinf(ART_PI * (0.06f + 0.92f * t)), 0.9f) * (1.1f - 0.35f * t) - 3.6f * pass;
                    if (r > 0.5f) pzk_ball(rgba, size, size, (ax + (bx_ - ax) * t) * u, (ay + (by_ - ay) * t) * u, r * u, pass ? l : c, 1, 0);
                }
    }
}

/* a drawing painted into a picture: the page's corner at (x0, y0), s pixels a unit */
static void paint_ink(uint8_t *o, int W, int H, const ink *k, const bud_game *g, float x0, float y0, float s, int flowers)
{
    const bud_pos *p = bud_now(g);
    double *xy6 = malloc(sizeof(double) * 6 * 1200);
    uint8_t *face = malloc(1200);
    float *m = malloc(sizeof(float) * (size_t)W * H);
    if (xy6 && face && m) {
        int who[BUD_FACES], n;
        uint32_t set = 0;
        for (int f = 0; f < BUD_FACES; f++) who[f] = -1;
        for (int i = 1; i <= g->ply; i++)
            for (int f = 0; f < g->pos[i].faces; f++)
                if (who[f] < 0 && !bud_alive(&g->pos[i], f)) who[f] = g->pos[i - 1].side, set |= 1u << f;
        n = set ? ink_fill(k, p, set, xy6, face, 1200) : 0;
        for (int i = 0; i < n; i++) {
            float q[6];
            for (int j = 0; j < 6; j++) q[j] = (float)xy6[6 * i + j] * s + (j & 1 ? y0 : x0);
            int ya = (int)fmaxf(0, floorf(fminf(q[1], fminf(q[3], q[5])))), yb = (int)fminf((float)H, ceilf(fmaxf(q[1], fmaxf(q[3], q[5]))));
            int xa = (int)fmaxf(0, floorf(fminf(q[0], fminf(q[2], q[4])))), xb = (int)fminf((float)W, ceilf(fmaxf(q[0], fmaxf(q[2], q[4]))));
            for (int y = ya; y < yb; y++)
                for (int x = xa; x < xb; x++) {
                    float px = x + 0.5f, py = y + 0.5f;
                    int in = 1;
                    for (int e = 0; e < 3 && in; e++) {
                        float ax = q[2 * e], ay = q[2 * e + 1], bx_ = q[(2 * e + 2) % 6], by_ = q[(2 * e + 3) % 6];
                        float c = (bx_ - ax) * (py - ay) - (by_ - ay) * (px - ax);
                        in = c > 0 || (c == 0 && (by_ < ay || (by_ == ay && bx_ > ax)));    /* a side's pixels once */
                    }
                    if (in) pzk_over(o + 4 * ((size_t)y * W + x), p->over ? WASH[p->over - 1] : DRY,
                                     (p->over ? 0.59f : 0.37f) * wash_at(x, y, 90 * s));
                }
        }
        for (int c = 0; c < 2; c++)
            for (int pass = 0; pass < 2; pass++) {
                memset(m, 0, sizeof(float) * (size_t)W * H);
                for (int l = 0; l < 2 * p->moves; l++)
                    for (int i = 0; ((l >> 1) & 1) == c && i <= k->line[l].n; i++) {
                        ink_pt a = ink_at(k, p, l, i), b = ink_at(k, p, l, i + 1);
                        pzk_stroke_mask(m, W, H, x0 + s * (float)a.x, y0 + s * (float)a.y, x0 + s * (float)b.x, y0 + s * (float)b.y,
                                        fmaxf(1, STEM_W * s / 2) * (pass ? 0.36f : 1));
                    }
                pzk_mask_paint(o, W, H, m, pass ? PALE[c] : INK[c], pass ? 0.75f : 1);
            }
        for (int b = 0; b < p->spots; b++) {
            float x = x0 + s * (float)k->bud[b].x, y = y0 + s * (float)k->bud[b].y;
            if (flowers && (p->deg[b] > 2 || p->over)) {
                paint_flower(o, W, H, x, y, 44 * s, b < g->pos[0].spots ? 2 : (b - g->pos[0].spots) & 1, 0.7f * b);
                continue;
            }
            if (p->deg[b] > 2) { pzk_ball(o, W, H, x, y, (KNOT + 2) * s, DARK, 1, 0); continue; }
            float a[3], e[2];
            int d = p->first[b], lives = 3 - p->deg[b];
            for (int i = 0; i < p->deg[b]; i++, d = p->next[d]) {
                ink_pt z = ink_at(k, p, d >> 1, d & 1 ? k->line[d >> 1].n : 1);
                e[i] = atan2f((float)(z.y - k->bud[b].y), (float)(z.x - k->bud[b].x));
            }
            if (lives == 3) for (int i = 0; i < 3; i++) a[i] = -ART_PI / 2 + 2 * ART_PI / 3 * i + 0.35f * (b - 2);
            else if (lives == 2) { a[0] = e[0] + 2.1f; a[1] = e[0] - 2.1f; }
            else {
                float t = fmodf(e[1] - e[0] + 4 * ART_PI, 2 * ART_PI);
                a[0] = e[0] + t / 2 + (t > ART_PI ? 0 : ART_PI);
            }
            float r = PETAL * s, q = 17 * s, ln = fmaxf(0.8f, 3 * s);
            for (int pass = 0; pass < 2; pass++)
                for (int i = 0; i < lives; i++)
                    pzk_ball(o, W, H, x + q * cosf(a[i]), y + q * sinf(a[i]), r + (pass ? 0 : ln), pass ? PETALS : RIM, 1, pass ? 0.4f : 0);
            pzk_ball(o, W, H, x, y, HEART * s, DARK, 1, 0);
        }
    }
    free(xy6);
    free(face);
    free(m);
}

/* the menu's card: a game's drawing, half in flower; the picker's: so many buds, the first stem drawn */
static void thumb(int variant, int size, uint8_t *rgba)
{
    static const char *const CARD[5] = {"cc. c1d0.ab be1 af1 ab. b1g1. a0i0.", "bc~", "cd~", "ab~", "ab~"};
    int menu = variant < 0, v = menu ? 0 : variant > 3 ? 3 : variant;
    bud_game *g = calloc(1, sizeof *g);
    ink *k = malloc(sizeof *k);
    uint8_t *o = malloc((size_t)size * size * 4);
    if (g && k && o) {
        bud_new(&g->pos[0], 3 + v);
        ink_new(k, 3 + v);
        for (const char *s = CARD[menu ? 0 : 1 + v]; *s;) {
            char m[64];
            int n = 0;
            while (*s == ' ') s++;
            while (*s && *s != ' ' && n < 63) m[n++] = *s++;
            m[n] = 0;
            if (!n || !ink_draw(k, bud_now(g), m) || !bud_play(g, m)) break;
            ink_relax(k, bud_now(g), 0, menu ? 150 : 60);
        }
        int f = (int)fmaxf(2, 0.045f * size);
        int H = size, W = menu ? size : (int)(size * INK_W / INK_H);
        paint_page(o, W, H, f);
        uint8_t *wood = malloc((size_t)W * H * 4);
        if (wood) memcpy(wood, o, (size_t)W * H * 4);
        float s = (H - 2 * f) / (float)INK_H, x0 = (float)f, y0 = (float)f;
        if (menu) {                             /* the drawing itself fills the card */
            const bud_pos *p = bud_now(g);
            double xa = INK_W, xb = 0, ya = INK_H, yb = 0;
            for (int l = 0; l < 2 * p->moves; l++)
                for (int i = 0; i < k->line[l].n + 2; i++) {
                    ink_pt q = ink_at(k, p, l, i);
                    xa = fmin(xa, q.x), xb = fmax(xb, q.x), ya = fmin(ya, q.y), yb = fmax(yb, q.y);
                }
            s = (size - 2 * f) / (float)(fmax(xb - xa, yb - ya) + 110);
            x0 = size / 2.0f - s * (float)(xa + xb) / 2;
            y0 = size / 2.0f - s * (float)(ya + yb) / 2;
        }
        paint_ink(o, W, H, k, g, x0, y0, s, menu);
        for (int y = 0; wood && y < H; y++)     /* what ran over the frame: the frame again */
            for (int x = 0; x < W; x++)
                if (x < f || y < f || x >= W - f || y >= H - f) memcpy(o + 4 * (y * W + x), wood + 4 * (y * W + x), 4);
        free(wood);
        art_blend(rgba, size, size, o, W, H, (size - W) / 2, 0);
    }
    free(g);
    free(k);
    free(o);
}

static const game sprouts_game = {
    .id = "sprouts", .order = 90, .variants = 4, .variant_first = 1, .fill = 1,
    .thumb = thumb, .token = token, .start = start, .layout = layout, .draw = draw,
    .press = press, .motion = motion, .release = release, .undo = undo, .turn = turn, .status = status,
    .script = script, .busy = busy, .history = history,
};
REGISTER_GAME(sprouts_game)
