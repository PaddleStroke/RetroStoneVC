/*
 * Pencil Football (id papersoccer) in RetroStone Board: a pitch coloured in on a sheet of squared paper, the ball, the
 * line the two crayons draw behind it (the rules and the notation: papersoccer_rules.c, papersoccer.h).
 * Player 0's crayon is blue, player 1's red (an ivory line would not show on paper); each goal's net has the colour of
 * the player who keeps it, so one shoots at the other colour. The pitch fills the room (game.fill): upright on a phone
 * held upright, a goal by each player's bar; lying on a wide screen, player 0 shooting to the right.
 * The points the ball can go to: a dot in the crayon of the player to draw, in gold light where it bounces (draw
 * again), crossed out in red light where the line would lose at once (an own goal, a dead end). A tap on one, or the
 * ball dragged: it bounces along under the finger, a whole run in one stroke. Before a person's first line ever, a
 * glove taps the dot towards the goal (ghosthand.h).
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "games/ghosthand.h"
#include "games/paper.h"
#include "games/papersoccer.h"
#include "games/pzkit.h"
#include "shell.h"

#define SIDE 0.5f                               /* paper beside the pitch, in squares (and past the goals: END) */
#define END 0.3f
#define FRAME 0.2f
#define LINE_W 0.15f                            /* a crayon line's width, in squares */
#define BALL 0.5f
#define REACH 0.62f                             /* how far from a point a finger still finds it, in squares */
#define CATCH 0.4f                              /* the same while the ball is dragged through it */
#define STEP_MS 170                             /* the ball along a line; a bot's run is a little slower */
#define BOT_STEP_MS 260
#define BOT_RUN_MS 2600                         /* a long run of the bot's: faster, about so long in all */
#define BOUNCE_MS 620                           /* the gold ring where the ball bounced: again */

static const uint8_t GREEN[3] = {112, 176, 96}, CHALK[3] = {255, 255, 250}, WHITE[3] = {255, 255, 255};
static const uint8_t INK[2][3] = {{34, 86, 178}, {206, 50, 44}};
static const int SIZE[3][2] = {{6, 8}, {8, 10}, {10, 12}};

static psc_game G;
static int size_w = 8, size_h = 10;
static int cell, fr, turned, made, made_w, made_t;   /* the pictures' sizes: a square, the frame; lying: turned 1 */
static float ox, oy;                            /* the pitch's top left corner on the screen */
static float bx, by;                            /* the picture's */
static int bw, bh;
static SDL_Texture *t_board, *t_net, *t_ball, *t_seg[2][3];
static int seg_w[2], seg_h;
static struct { int on, from; Uint32 t0; int ms, rung, bot; } anim;   /* the lines from `from` on, in turn */
static struct { int on, p; Uint32 t0; } ripple[4];   /* the last bounces: where, when the ball gets there */
static struct { int on, drag, dir; } hold;      /* the finger is down: the line it shows (-1: none) */
static ghost_hand hint = {.key = "papersoccer/tap"};

/* ---- the position ------------------------------------------------------------------------------------------------ */
static void calm(void)
{
    anim.on = hold.on = 0;
    memset(ripple, 0, sizeof ripple);
}

static void start(int variant)
{
    int v = variant < 0 || variant > 2 ? 1 : variant;
    size_w = SIZE[v][0];
    size_h = SIZE[v][1];
    psc_new(&G, size_w, size_h);
    calm();
}

static int status(void)
{
    int o = psc_now(&G)->over;
    return o ? gs_win(o - 1) : GS_PLAY;
}

static int turn(void) { return psc_now(&G)->side; }

static Uint32 anim_end(void)                    /* when the ball comes to rest */
{
    return anim.t0 + (Uint32)((G.ply - anim.from) * anim.ms);
}

static int moving(void) { return anim.on && (Sint32)(ui_ms() - anim_end()) < 0; }

/* one line drawn, its animation after those still running */
static int play(int d, int ms, int bot)
{
    int run = moving(), from = G.ply;
    if (!psc_play(&G, d)) return 0;
    if (!run) {
        anim.on = 1;
        anim.from = anim.rung = from;
        anim.t0 = ui_ms();
        anim.ms = ms;
        anim.bot = bot;
    }
    return 1;
}

static int undo(void)
{
    if (!psc_undo(&G)) return 0;
    calm();
    return 1;
}

static int script(const char *s)
{
    int ok = psc_script(&G, s);
    calm();
    return ok;
}

/* the lines since the start, a digit each (the shell's game.history) */
static int history(int i, char *move, int cap)
{
    if (move && cap >= 2 && i >= 0 && i < G.ply) {
        move[0] = psc_digit(G.dir[i]);
        move[1] = 0;
    }
    return G.ply;
}

/* the bot's side (bots.h): the game, read-only; a whole turn in the notation, its lines drawn one after another */
const psc_game *papersoccer_live(void) { return &G; }

int papersoccer_show(const char *move)
{
    psc_pos p = *psc_now(&G);
    if (!*move) return 0;
    for (const char *s = move; *s; s++)         /* all of it legal, or none of it played */
        if (!psc_make(&p, psc_dir(*s))) return 0;
    hold.on = 0;
    int ms = (int)clampf(BOT_RUN_MS / (float)strlen(move), 110, BOT_STEP_MS);
    for (; *move; move++) play(psc_dir(*move), ms, 1);
    return 1;
}

/* ---- the pictures ------------------------------------------------------------------------------------------------ */
/* the paper's pitch into a picture: w x h squares of c pixels, the pitch's top left corner at (x0, y0), lying down when
 * lie; everything but the nets' colours, the same seen from both ends */
typedef struct { uint8_t *o; int W, H; float x0, y0, c; int w, h, lie; } sheet;

static void at(const sheet *s, float x, float y, float *px, float *py)   /* y up, as in the rules */
{
    *px = s->x0 + s->c * (s->lie ? y : x);
    *py = s->y0 + s->c * (s->lie ? x : s->h - y);
}

static void mark(const sheet *s, float x0, float y0, float x1, float y1, float r, const uint8_t rgb[3], float a,
                 int seed)
{
    float ax, ay, cx, cy;
    at(s, x0, y0, &ax, &ay);
    at(s, x1, y1, &cx, &cy);
    paper_crayon(s->o, s->W, s->H, ax, ay, cx, cy, r, rgb, a, seed);
}

static void paint_pitch(const sheet *s, int px0, int py0, int px1, int py1)   /* the paper's rectangle */
{
    float c = s->c, m = s->w / 2.0f, wall = fmaxf(1, 0.055f * c);
    int long_x = s->lie, W = s->W;
    float edge = fmaxf(3, 0.25f * c), pw = c * (s->lie ? s->h : s->w), ph = c * (s->lie ? s->w : s->h);
    for (int y = py0; y < py1; y++)
        for (int x = px0; x < px1; x++) {
            float d = fminf(fminf(x - px0, px1 - 1 - x), fminf(y - py0, py1 - 1 - y));
            uint8_t *p = s->o + 4 * ((size_t)y * W + x);
            paper_pixel(p, x, y, d, edge);
            float gx = x + 0.5f - s->x0, gy = y + 0.5f - s->y0;   /* the grass, coloured in, a band a square */
            float in = clampf(fminf(fminf(gx, pw - gx), fminf(gy, ph - gy)) + 0.5f, 0, 1);
            if (in > 0) {
                int band = (int)floorf((long_x ? gx : gy) / c + (s->h & 2 ? 0.5f : 0)) & 1;
                float hatch = 0.5f + 0.5f * sinf((gx + (band ? gy : -gy)) * 6.2831853f / fmaxf(3, 0.13f * c));
                pzk_over(p, GREEN, in * ((band ? 0.36f : 0.24f) + 0.13f * hatch) * paper_grain(x, y));
            }
        }
    paper_rule(s->o, W, s->H, px0, py0, px1, py1, s->x0, s->y0, c);
    float cx, cy, k = fmaxf(1, 0.045f * c);     /* the chalk: the middle, the circle, the boxes */
    at(s, m, s->h / 2.0f, &cx, &cy);
    mark(s, 0, s->h / 2.0f, (float)s->w, s->h / 2.0f, k, CHALK, 0.8f, 1);
    float cr = s->w >= 8 ? 1.5f : 1.2f, box_w = s->w >= 10 ? 3 : 2.5f;
    if (s->w < 8) box_w = 2;
    pzk_arc(s->o, W, s->H, cx, cy, cr * c - k, cr * c + k, 0, 360, CHALK, 0.8f);
    for (int e = 0; e < 2; e++) {
        float y = e ? (float)s->h : 0, in = e ? s->h - 1.5f : 1.5f;
        mark(s, m - box_w, y, m - box_w, in, k, CHALK, 0.8f, 2 + e);
        mark(s, m + box_w, y, m + box_w, in, k, CHALK, 0.8f, 4 + e);
        mark(s, m - box_w, in, m + box_w, in, k, CHALK, 0.8f, 6 + e);
    }
    for (int y = 1; y < s->h; y++)              /* the points inside: a little pencil dot each */
        for (int x = 1; x < s->w; x++) {
            at(s, (float)x, (float)y, &cx, &cy);
            pzk_ball(s->o, W, s->H, cx, cy, fmaxf(1, 0.045f * c), GRAPHITE, 0.5f, 0);
        }
    for (int pass = 0; pass < 2; pass++) {      /* the edge and the goals: a pencil pressed hard, gone over twice */
        float j = pass ? 0.018f : -0.012f, w = (float)s->w, a = pass ? 0.6f : 0.95f;
        mark(s, j, 0, j, (float)s->h, wall, GRAPHITE, a, 10 + pass);
        mark(s, w + j, 0, w + j, (float)s->h, wall, GRAPHITE, a, 12 + pass);
        for (int e = 0; e < 2; e++) {
            float y = e ? (float)s->h : 0, g = e ? s->h + 1.0f : -1;
            mark(s, 0, y + j, m - 1, y + j, wall, GRAPHITE, a, 14 + pass + 2 * e);
            mark(s, m + 1, y + j, w, y + j, wall, GRAPHITE, a, 18 + pass + 2 * e);
            mark(s, m - 1 + j, y, m - 1 + j, g, wall, GRAPHITE, a, 22 + pass + 2 * e);
            mark(s, m + 1 + j, y, m + 1 + j, g, wall, GRAPHITE, a, 26 + pass + 2 * e);
            mark(s, m - 1, g + j, m + 1, g + j, wall, GRAPHITE, a, 30 + pass + 2 * e);
        }
    }
}

/* a goal's net, w x h pixels, in one colour: its ground tinted, its meshes */
static void paint_net(uint8_t *o, int w, int h, float c, const uint8_t rgb[3])
{
    float per = c / 4.5f, t = fmaxf(0.6f, 0.028f * c);
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            float u = fmodf(x + y + 0.5f, per), v = fmodf(x - y + 64 * per, per);
            float d = fminf(fminf(u, per - u), fminf(v, per - v)) * 0.7071f;
            pzk_over(o + 4 * (y * w + x), rgb, 0.26f * paper_grain(x, y) + 0.55f * clampf(t - d + 0.5f, 0, 1));
        }
}

/* a football, size x size: white, its patches dark, lit from the top left */
static void paint_ball(int size, uint8_t *o)
{
    memset(o, 0, (size_t)size * size * 4);
    static const uint8_t dark[3] = {38, 38, 46}, pale[3] = {252, 252, 250};
    float R = size / 2.0f - 0.5f, c = size / 2.0f, r = R - fmaxf(1, 0.07f * R);
    pzk_ball(o, size, size, c, c, R, dark, 1, 0);
    for (int y = 0; y < size; y++)
        for (int x = 0; x < size; x++) {
            float dx = (x + 0.5f - c) / r, dy = (y + 0.5f - c) / r, d = hypotf(dx, dy);
            float in = clampf((1 - d) * r + 0.5f, 0, 1);
            if (in <= 0) continue;
            uint8_t *p = o + 4 * (y * size + x);
            float k = 1.02f - 0.16f * hypotf(dx + 0.35f, dy + 0.4f);
            uint8_t b[3];
            for (int i = 0; i < 3; i++) b[i] = (uint8_t)clampf(pale[i] * k, 0, 255);
            pzk_over(p, b, in);
            float ang = atan2f(dx, -dy), patch = 0;   /* a pentagon in the middle, five at the rim, seams between */
            float s5 = 1.2566371f, a5 = ang - s5 * floorf(ang / s5 + 0.5f);
            float pent = d * cosf(fabsf(a5) - s5 / 2) / cosf(s5 / 2);
            patch = clampf((0.36f - pent) * r * 0.8f + 0.5f, 0, 1);
            float ex = d * sinf(a5), ey = d * cosf(a5);   /* the spoke's own frame: a corner straight up */
            patch = fmaxf(patch, clampf((0.27f - hypotf(ex, (ey - 1.0f) * 1.1f)) * r + 0.5f, 0, 1));
            if (ey > 0.3f && ey < 0.8f) patch = fmaxf(patch, 0.85f * clampf(0.05f * r - fabsf(ex) * r + 0.5f, 0, 1));
            pzk_over(p, dark, patch * in);
        }
}

/* a player's shirt, size x size: the bars', the end card's token */
static void paint_shirt(int player, int size, uint8_t *rgba)
{
    static const float BODY[] = {0.36f, 0.10f, 0.42f, 0.16f, 0.50f, 0.185f, 0.58f, 0.16f, 0.64f, 0.10f, 0.76f, 0.145f,
                                 0.97f, 0.36f, 0.83f, 0.52f, 0.74f, 0.44f, 0.75f, 0.92f, 0.25f, 0.92f, 0.26f, 0.44f,
                                 0.17f, 0.52f, 0.03f, 0.36f, 0.24f, 0.145f};
    static const uint8_t trim[3] = {252, 246, 232};
    uint8_t ink[3];
    for (int i = 0; i < 3; i++) ink[i] = (uint8_t)(INK[player & 1][i] * 0.45f);
    art_fig *f = art_fig_new();
    art_poly(f, ART_PART, BODY, (int)(sizeof BODY / sizeof BODY[0] / 2));
    art_fig_paint(rgba, size, f, INK[player & 1], ink, 0.035f, 0.5f);
    f = art_fig_new();
    if (player & 1) {                           /* red: a sash; blue: a hoop (told apart without the colours) */
        static const float SASH[] = {0.305f, 0.30f, 0.41f, 0.22f, 0.70f, 0.70f, 0.70f, 0.87f, 0.64f, 0.87f};
        art_poly(f, ART_PART, SASH, 5);
    } else art_rect(f, ART_PART, 0.295f, 0.46f, 0.705f, 0.64f);
    art_fig_paint(rgba, size, f, trim, NULL, 0, 0);
}

static void tex(SDL_Texture **t, int w, int h, const uint8_t *o)
{
    ui_free(t);
    *t = ui_tex(w, h, o);
}

static uint8_t *clear(int w, int h)
{
    uint8_t *o = ui_buf(w, h);
    memset(o, 0, (size_t)w * h * 4);
    return o;
}

static void layout(box b)
{
    float across = size_w + 2 * (SIDE + FRAME), along = size_h + 2 + 2 * (END + FRAME);
    float up = fminf(b.w / across, b.h / along), lie = fminf(b.w / along, b.h / across);
    turned = lie > 1.02f * up;
    cell = (int)fmaxf(8, floorf(fmaxf(up, lie)));
    fr = (int)fmaxf(3, FRAME * cell);
    int side = (int)(SIDE * cell), end = (int)((1 + END) * cell);
    int pw = size_w * cell + 2 * side, ph = size_h * cell + 2 * end;   /* the paper, upright */
    if (turned) { int t = pw; pw = ph; ph = t; t = side; side = end; end = t; }
    bw = pw + 2 * fr;
    bh = ph + 2 * fr;
    bx = floorf(b.x + (b.w - bw) / 2);
    by = floorf(b.y + (b.h - bh) / 2);
    ox = bx + fr + side;
    oy = by + fr + end;
    ui_board_used(bx, by, (float)bw, (float)bh);
    if (made == cell && made_w == size_w && made_t == turned) return;
    made = cell;
    made_w = size_w;
    made_t = turned;
    uint8_t *o = ui_buf(bw, bh);
    art_plank(pw, ph, fr, o);
    sheet s = {o, bw, bh, (float)(fr + side), (float)(fr + end), (float)cell, size_w, size_h, turned};
    paint_pitch(&s, fr, fr, fr + pw, fr + ph);
    tex(&t_board, bw, bh, o);
    int nw = turned ? cell : 2 * cell, nh = turned ? 2 * cell : cell;
    o = clear(nw, nh);
    paint_net(o, nw, nh, (float)cell, WHITE);
    tex(&t_net, nw, nh, o);
    int d = (int)(BALL * cell) | 1;
    paint_ball(d, ui_buf(d, d));
    tex(&t_ball, d, d, ui_buf(d, d));
    float r = fmaxf(1.2f, LINE_W * cell / 2);
    seg_h = (int)ceilf(2 * r) + 6;
    for (int k = 0; k < 2; k++) {               /* a line's picture, white (tinted when drawn): straight, diagonal */
        float l = cell * (k ? 1.41421356f : 1);
        seg_w[k] = (int)ceilf(l + 2 * r) + 4;
        for (int v = 0; v < 3; v++) {
            o = clear(seg_w[k], seg_h);
            float x0 = (seg_w[k] - l) / 2;
            paper_crayon(o, seg_w[k], seg_h, x0, seg_h / 2.0f, x0 + l, seg_h / 2.0f, r, WHITE, 1, 40 + 7 * v + k);
            tex(&t_seg[k][v], seg_w[k], seg_h, o);
        }
    }
}

/* ---- the pitch on the screen ------------------------------------------------------------------------------------- */
static void xy(float x, float y, float *px, float *py)   /* a point of the pitch (y up) on the screen */
{
    if (ui.flipped) { x = size_w - x; y = size_h - y; }
    *px = ox + cell * (turned ? y : x);
    *py = oy + cell * (turned ? x : size_h - y);
}

static void pt_xy(int p, float *px, float *py) { xy((float)PS_X(p), (float)PS_Y(p), px, py); }

static void tint(SDL_Texture *t, const uint8_t rgb[3], float a)
{
    SDL_SetTextureColorMod(t, rgb[0], rgb[1], rgb[2]);
    SDL_SetTextureAlphaMod(t, (Uint8)(255 * clampf(a, 0, 1)));
}

/* the line that way from point p, up to t (0..1) of it: in rgb, faded */
static void seg_at(int p, int d, float t, const uint8_t rgb[3], float a)
{
    float x0, y0, x1, y1;
    pt_xy(p, &x0, &y0);
    pt_xy(psc_to(p, d), &x1, &y1);
    int k = d & 1;
    SDL_Texture *s = t_seg[k][(p * 7 + d * 3) % 3];
    if (!s || t <= 0) return;
    double deg = atan2f(y1 - y0, x1 - x0) * 180 / ART_PI;
    tint(s, rgb, a);
    if (t >= 1) { ui_put_rot(s, (x0 + x1) / 2, (y0 + y1) / 2, (float)seg_w[k], (float)seg_h, deg); return; }
    float l = hypotf(x1 - x0, y1 - y0), over = (seg_w[k] - l) / 2;   /* cut where the ball is */
    int w = (int)(over + t * l);
    if (w < 1) return;
    SDL_Rect src = {0, 0, w, seg_h};
    float mx = (w / 2.0f - over) / l;
    SDL_FRect dst = {x0 + (x1 - x0) * mx - w / 2.0f, y0 + (y1 - y0) * mx - seg_h / 2.0f, (float)w, (float)seg_h};
    SDL_RenderCopyExF(ui.r, s, &src, &dst, deg, NULL, SDL_FLIP_NONE);
}

/* a marker pen's stroke under a line */
static void marker(int p, int d, float t, pzk_rgba c)
{
    float x0, y0, x1, y1;
    pt_xy(p, &x0, &y0);
    pt_xy(psc_to(p, d), &x1, &y1);
    pzk_line(x0, y0, x0 + (x1 - x0) * t, y0 + (y1 - y0) * t, 0.4f * cell, 0, c, 0);
}

static void ball_at(float x, float y, float k, double deg)
{
    float d = BALL * cell * k;
    ui_shadow_flat(x, y, d, d, 1);
    ui_put_rot(t_ball, x, y, d, d, deg);
}

/* the way to shoot, on each player's first line: chevrons from the ball towards the goal */
static void draw_way(const psc_pos *p)
{
    float x0, y0, x1, y1;
    pt_xy(p->ball, &x0, &y0);
    xy(size_w / 2.0f, p->side ? -0.5f : size_h + 0.5f, &x1, &y1);
    float dx = x1 - x0, dy = y1 - y0, l = hypotf(dx, dy);
    if (l < 2 * cell) return;
    dx /= l;
    dy /= l;
    pzk_rgba c = {INK[p->side][0], INK[p->side][1], INK[p->side][2], 0};
    for (int i = 0; i < 3; i++) {
        float s = (1.75f + 0.5f * i) * cell, q = 0.24f * cell, x = x0 + dx * s, y = y0 + dy * s;
        if (s + q > l) break;
        c.a = (Uint8)(210 - 50 * i);
        for (int e = -1; e <= 1; e += 2)
            pzk_line(x, y, x - q * dx + e * q * dy, y - q * dy - e * q * dx, 0.09f * cell, 0, c, 0);
    }
}

static int bots_turn(void) { return ui_bot_seats() >> turn() & 1; }

/* a bounce: gold rings opening from the point, as from a trampoline */
static void draw_ripples(void)
{
    for (int i = 0; i < 4; i++) {
        int t = (int)(ui_ms() - ripple[i].t0);
        float x, y;
        if (!ripple[i].on || t < 0) continue;
        if (t >= BOUNCE_MS) { ripple[i].on = 0; continue; }
        pt_xy(ripple[i].p, &x, &y);
        for (int j = 0; j < 2; j++) {
            float f = clampf(t / (float)BOUNCE_MS * 1.35f - 0.35f * j, 0, 1), k = (0.35f + 0.6f * ui_ease(f)) * cell;
            if (f <= 0 || f >= 1) continue;
            for (int n = 0; n < 24; n++) {      /* a ring of short strokes */
                float a = n * ART_PI / 12, b = a + 0.2f;
                pzk_line(x + k * cosf(a), y + k * sinf(a), x + k * cosf(b), y + k * sinf(b), fmaxf(2, 0.1f * cell), 0,
                         (pzk_rgba){250, 178, 16, (Uint8)(255 * (1 - f))}, 0);
            }
        }
        ui_animate();
    }
}

static void draw(void)
{
    const psc_pos *p = psc_now(&G);
    float x, y, x1, y1;
    ui_put(t_board, bx, by, (float)bw, (float)bh);
    for (int e = 0; e < 2; e++) {               /* the nets, each in its keeper's colour */
        xy(size_w / 2.0f, e ? size_h + 0.5f : -0.5f, &x, &y);
        tint(t_net, INK[e], 1);
        ui_put_c(t_net, x, y, turned ? (float)cell : 2.0f * cell, turned ? 2.0f * cell : (float)cell);
    }
    int done = G.ply, over = p->over, run = moving();   /* the lines drawn whole, the part of the next one */
    float part = 0;
    if (anim.on) {
        Uint32 el = ui_ms() - anim.t0;
        int n = (int)(el / (Uint32)anim.ms), all = G.ply - anim.from;
        if (n < all) {
            done = anim.from + n;
            part = ui_ease((el % (Uint32)anim.ms) / (float)anim.ms);
        }
        for (; anim.rung < G.ply && anim.rung < done + (n < all); anim.rung++) {
            ui_sound_soft(SND_PLACE, 0.8f);     /* each kick, a chime if it bounces */
            const psc_pos *a = &G.pos[anim.rung], *b = a + 1;
            if (!b->over && b->side == a->side) {
                ui_sound_soft(SND_CHECK, 0.45f);
                ripple[anim.rung & 3].on = 1;
                ripple[anim.rung & 3].p = b->ball;
                ripple[anim.rung & 3].t0 = anim.t0 + (Uint32)((anim.rung - anim.from + 1) * anim.ms);
            } else if (b->over && psc_goal(b, b->ball) < 0) ui_sound_later(SND_DENY, anim.ms);   /* a dead end */
        }
        if (n < all) ui_animate();
        else anim.on = 0;
    }
    int landed = done == G.ply;
    if (landed && over) {                       /* a goal: gold in the net; a dead end: red round the ball */
        int g = psc_goal(p, p->ball);
        pt_xy(p->ball, &x, &y);
        if (g >= 0) {
            xy(size_w / 2.0f, g ? size_h + 0.5f : -0.5f, &x1, &y1);
            ui_mark_gold(x1, y1, 3.6f * cell);
        } else ui_mark_glow(x, y, 2.2f * cell);
    }
    /* the marker under the last turn: the one drawn now, else the one just played */
    int last = done + (part > 0) - 1, first = last;
    if (last >= 0) {
        while (first > 0 && G.pos[first - 1].side == G.pos[last].side) first--;
        pzk_rgba yellow = {255, 226, 70, 120};
        if (landed && over && psc_goal(p, p->ball) >= 0) yellow = (pzk_rgba){255, 200, 40, 200};
        for (int i = first; i <= last; i++) marker(G.pos[i].ball, G.dir[i], i == done ? part : 1, yellow);
    }
    for (int i = 0; i < done; i++) seg_at(G.pos[i].ball, G.dir[i], 1, INK[G.pos[i].side], i < first ? 0.8f : 1);
    if (part > 0) seg_at(G.pos[done].ball, G.dir[done], part, INK[G.pos[done].side], 1);

    if (landed && !over && !bots_turn()) {      /* where the ball can go */
        const uint8_t *ink = INK[p->side];
        if (hold.on && hold.dir >= 0) seg_at(p->ball, hold.dir, 1, ink, 0.55f);
        if (!G.ply || (psc_run(&G) == G.ply && G.pos[G.ply - 1].side != p->side)) draw_way(p);
        for (int d = 0; d < 8; d++) {
            if (!psc_can(p, d)) continue;
            int what = psc_what(p, d), on = hold.on && hold.dir == d;
            pt_xy(psc_to(p->ball, d), &x, &y);
            if (what == PS_LOSES) ui_mark_glow(x, y, 0.95f * cell);
            else if (what != PS_NEXT) ui_mark_gold(x, y, (what == PS_WINS ? 1.5f : 1.15f) * cell);
            float k = (on ? 0.42f : 0.27f) * cell;   /* in the crayon of the player to draw, a white rim (gold: bounces) */
            pzk_rgba rim = what == PS_BOUNCE || what == PS_WINS ? (pzk_rgba){255, 196, 30, 255}   /* gold: again */
                                                                : (pzk_rgba){255, 255, 255, 235};
            pzk_dot(x, y, k + fmaxf(3, (rim.b < 255 ? 0.15f : 0.09f) * cell), 0, rim, 0);
            if (what != PS_LOSES) pzk_dot(x, y, k, 0, (pzk_rgba){ink[0], ink[1], ink[2], 255}, 0);
            else {                              /* crossed out */
                float q = 0.36f * k, w = fmaxf(1.5f, 0.24f * k);
                pzk_dot(x, y, k, 0, (pzk_rgba){70, 58, 62, 255}, 0);
                pzk_line(x - q, y - q, x + q, y + q, w, 0, (pzk_rgba){255, 255, 255, 255}, 0);
                pzk_line(x - q, y + q, x + q, y - q, w, 0, (pzk_rgba){255, 255, 255, 255}, 0);
            }
        }
    }
    draw_ripples();
    const psc_pos *q = &G.pos[done];             /* the ball, rolling along the line it draws */
    pt_xy(q->ball, &x, &y);
    double roll = 0;
    for (int i = 0; i < done; i++) roll += 97 * (1 + 0.41 * (G.dir[i] & 1));
    if (part > 0) {
        pt_xy(psc_to(q->ball, G.dir[done]), &x1, &y1);
        x += (x1 - x) * part;
        y += (y1 - y) * part;
        roll += 97 * (1 + 0.41 * (G.dir[done] & 1)) * part;
    }
    ball_at(x, y, hold.on && hold.drag && !run ? 1.25f : 1, fmod(roll, 360));

    int way = p->side ? 4 : 0;                  /* the glove: straight on, towards the goal */
    int show = gh_ms(&hint, landed && !over && !bots_turn() && !hold.on && !run && psc_can(p, way));
    if (show >= 0) {
        pt_xy(psc_to(p->ball, way), &x, &y);
        gh_tap(x, y, 1.1f * ui.unit, show % (GH_TAPPED + 900), ui_upside(p->side) ? 180 : 0);
    }
}

/* ---- the pointer ------------------------------------------------------------------------------------------------- */
/* the line towards the free point nearest to (x, y), within `reach` squares; -1 */
static int nearest(float x, float y, float reach)
{
    const psc_pos *p = psc_now(&G);
    int best = -1;
    float bd = reach * cell, px, py;
    for (int d = 0; d < 8; d++) {
        if (!psc_can(p, d)) continue;
        pt_xy(psc_to(p->ball, d), &px, &py);
        float dist = hypotf(x - px, y - py);
        if (dist < bd) { bd = dist; best = d; }
    }
    return best;
}

static int on_ball(float x, float y, float reach)
{
    float px, py;
    pt_xy(psc_now(&G)->ball, &px, &py);
    return hypotf(x - px, y - py) < reach * cell;
}

static void press(float x, float y)
{
    if (status() != GS_PLAY || (anim.bot && moving())) return;   /* the bot's run first: the ball isn't there yet */
    hold.on = 1;
    hold.drag = on_ball(x, y, 0.5f);
    hold.dir = hold.drag ? -1 : nearest(x, y, REACH);
    if (hold.drag) ui_sound(SND_TAP);
    else if (hold.dir < 0) ui_sound(SND_DENY);
}

static void motion(float x, float y)
{
    if (!hold.on || status() != GS_PLAY) return;
    ui_animate();
    if (hold.drag) {                            /* dragged through a point that bounces: drawn, and on from there */
        int d = nearest(x, y, CATCH);
        if (d >= 0 && psc_what(psc_now(&G), d) == PS_BOUNCE) play(d, STEP_MS, 0);
    }
    hold.dir = on_ball(x, y, CATCH) ? -1 : nearest(x, y, REACH);
}

static void release(float x, float y)
{
    if (!hold.on) return;
    hold.on = 0;
    if (status() != GS_PLAY || on_ball(x, y, CATCH)) return;
    int d = nearest(x, y, REACH);               /* slid away from every point: nothing */
    if (d >= 0 && play(d, STEP_MS, 0)) gh_learnt(&hint);
}

/* ---- the shell's pictures ---------------------------------------------------------------------------------------- */
/* the lines of a run, on the bar of the player who drew the last turn: from two on */
static void bar(int player, box b)
{
    int n = psc_run(&G);
    if (n > 1 && G.pos[G.ply - 1].side == player) ui_bar_count(b, t_ball, n);
}

static void token(int player, int size, uint8_t *rgba) { paint_shirt(player, size, rgba); }

/* the cards' games, in the notation; the menu's: a run into the goal, seen from close */
static const char *const CARD[3] = {"8 9 3 1 47 9", "9 7 89 6 1 41 2 3", "9 6 7 7 74 1 2 1 3 6 98 6"};

static void thumb(int variant, int size, uint8_t *rgba)
{
    psc_game *g = malloc(sizeof *g);
    int v = variant < 0 ? 1 : variant > 2 ? 2 : variant, menu = variant < 0;
    if (!g) return;
    psc_new(g, SIZE[v][0], SIZE[v][1]);
    psc_script(g, menu ? "9 7 8 4 1 6 98 72 9 616 78" : CARD[v]);
    int f = (int)fmaxf(2, 0.045f * size), S, W, H;
    float c;
    if (menu) {                                 /* the far half of the pitch, filling the card */
        c = (size - 2 * f) / 6.6f;
        W = H = size;
    } else {
        c = (size - 2 * f) / (g->pos[0].h + 2 + 2 * END);
        W = (int)(c * (g->pos[0].w + 2 * SIDE)) + 2 * f;
        H = size;
    }
    S = W * H;
    uint8_t *o = malloc((size_t)S * 4);
    if (!o) { free(g); return; }
    art_plank(W - 2 * f, H - 2 * f, f, o);
    uint8_t *wood = malloc((size_t)S * 4);
    if (wood) memcpy(wood, o, (size_t)S * 4);
    sheet s = {o, W, H, menu ? size / 2.0f - c * g->pos[0].w / 2 : f + SIDE * c, f + (menu ? 1.5f : 1 + END) * c, c,
               g->pos[0].w, g->pos[0].h, 0};
    paint_pitch(&s, f, f, W - f, H - f);
    int nw = (int)(2 * c), nh = (int)c;
    uint8_t *net = malloc((size_t)nw * nh * 4);
    for (int e = 0; net && e < 2; e++) {
        float x, y;
        memset(net, 0, (size_t)nw * nh * 4);
        paint_net(net, nw, nh, c, INK[e]);
        at(&s, g->pos[0].w / 2.0f - 1, e ? g->pos[0].h + 1.0f : 0, &x, &y);
        art_blend(o, W, H, net, nw, nh, (int)lroundf(x), (int)lroundf(y));
    }
    free(net);
    for (int i = 0; i < g->ply; i++) {
        int a = g->pos[i].ball, b = psc_to(a, g->dir[i]);
        mark(&s, (float)PS_X(a), (float)PS_Y(a), (float)PS_X(b), (float)PS_Y(b),
             fmaxf(1.1f, (menu ? 0.1f : 0.085f) * c), INK[g->pos[i].side], 1, 40 + i);
    }
    int d = (int)((menu ? 0.8f : 0.75f) * c) | 1;
    float x, y;
    at(&s, (float)PS_X(psc_now(g)->ball), (float)PS_Y(psc_now(g)->ball), &x, &y);
    uint8_t *ball = malloc((size_t)d * d * 4);
    if (ball) {
        paint_ball(d, ball);
        art_flat_put(o, W, H, ball, d, x, y);
    }
    free(ball);
    if (wood)                                   /* what ran over the frame: the frame again */
        for (int yy = 0; yy < H; yy++)
            for (int xx = 0; xx < W; xx++)
                if (xx < f || yy < f || xx >= W - f || yy >= H - f)
                    memcpy(o + 4 * (yy * W + xx), wood + 4 * (yy * W + xx), 4);
    free(wood);
    art_blend(rgba, size, size, o, W, H, (size - W) / 2, (size - H) / 2);
    free(o);
    free(g);
}

static int busy(void) { return moving(); }    /* the end waits for the ball */

static const game papersoccer_game = {
    .id = "papersoccer", .order = 82, .variants = 3, .variant_first = 1, .fill = 1,
    .thumb = thumb, .token = token, .start = start, .layout = layout, .draw = draw,
    .press = press, .motion = motion, .release = release, .undo = undo, .turn = turn, .status = status,
    .bar = bar, .script = script, .busy = busy, .history = history,
};
REGISTER_GAME(papersoccer_game)
