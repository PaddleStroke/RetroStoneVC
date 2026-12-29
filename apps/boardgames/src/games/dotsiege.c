/*
 * Dot Siege (id dotsiege) in RetroStone Board: dots of two crayons on a sheet of squared paper, the fences they close
 * (the rules and the notation: dotsiege_rules.c, dotsiege.h; the pictures and sounds: dotsiege_art.c).
 * Player 0's crayon is blue, player 1's red, and red's dots have an eye. The sheet fills the room (game.fill): upright
 * on a phone held upright, lying on a wide screen.
 * A finger down shows the dot under it, two pale lines through it to the edges (the finger hides the point) and what it
 * would do: the fence it closes, or the trap it steps into in red light; it slides to another point, lifts to play, and
 * off the sheet nothing is played. Where the points are small, the shell's loupe shows them magnified meanwhile.
 * A fence closed is drawn by the crayon from dot to dot, then its inside is coloured in, the dots taken crossed out and
 * counted. The players' bars show the dots they took, in gold light the count of the one who wins as it stands (as many
 * each: red). Before a person's first dot ever, a glove (ghosthand.h) shows what a fence is: it taps the dots missing
 * round an enemy's, the line runs round them, the enemy's dot is crossed out.
 * The pass button stops; the crayon of the one who has stopped lies on the paper until the other plays or stops too.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "games/dotsiege.h"
#include "games/dotsiege_art.h"
#include "games/ghosthand.h"
#include "games/paper.h"
#include "shell.h"

#define SIDE 0.78f                              /* paper round the points, in squares */
#define FRAME 0.2f
#define DOT 0.64f                               /* a dot, in squares */
#define LINE_W 0.17f                            /* a fence's line */
#define REACH 0.75f                             /* how far from a point a finger still finds it, in squares */
#define LOUPE 0.085f                            /* the loupe shows for squares under this part of the short side */
#define LOUPE_PTS 5.0f
#define POP_MS 130                              /* a dot set down */
#define LINK_MS 75                              /* the crayon from dot to dot (a fence: DRAW_MIN .. DRAW_MAX in all) */
#define DRAW_MIN 420
#define DRAW_MAX 1300
#define FILL_MS 260                             /* the inside coloured in */
#define BADGE_MS 1100                           /* the count over it, then gone */
#define SHOW_STEP 850                           /* the glove, from one missing dot to the next */
#define NOPE_MS 480                             /* a cross where no dot can go */
#define GUARD_MS 5600                           /* the glove, where the enemy would close a fence */
#define FENCES 128                              /* fences on a sheet at most: each takes a dot, 192 between them */

static const int SIZE[3][2] = {{9, 12}, {10, 14}, {12, 16}};
static const uint8_t WHITE[3] = {255, 255, 255};

static ds_game G;
static int size_w = 10, size_h = 14;
typedef struct { uint8_t who, n, took, chain[DS_MAX_DOTS]; int ply; } line;
static line fence[FENCES];                      /* the fences drawn, in the order they were closed */
static int fences;
static struct { int on, bot, newest; Uint32 t0; int draw; } anim;   /* the last dot, the fences from `newest` on */
static ghost_hand hint = {.key = "dotsiege/dot"}, guard = {.key = "dotsiege/guard"};
static struct { int on; float x, y; Uint32 t0; } nope;   /* a tap where no dot can go */
static struct { int on, pt; ds_fences f; } hold;    /* the finger is down: the point it shows (0: none) */

/* where the sheet is: on the screen, in the loupe, in a picture */
typedef struct { float x0, y0, c; int w, h, lie, flip; } view;
static view V;                                  /* the board's: (x0, y0) its point at the top left */
static float bx, by;                            /* the picture's top left, in its frame */
static int bw, bh, fr, made, made_w, made_h, made_lie;
static box room;
static SDL_Texture *t_board, *t_dot[2], *t_dead[2], *t_seg[2][3], *t_wash, *t_new, *t_crayon[2], *t_small[2];
static int dot_px, seg_w[2], seg_h, crayon_px, small_px, washed = -1, wash_flip;

/* ---- the position ------------------------------------------------------------------------------------------------ */
static void calm(void) { anim.on = hold.on = nope.on = 0; }

static void add_fences(const ds_fences *f, int ply)
{
    for (int i = 0; i < f->n && fences < FENCES; i++) {
        line *l = &fence[fences++];
        const ds_fence *s = &f->f[i];
        int at = 0;                             /* drawn from the dot just played, where it is on it */
        for (int k = 0; k < s->n; k++)
            if (s->chain[k] == G.move[ply]) at = k;
        l->who = s->who;
        l->n = s->n;
        l->took = (uint8_t)s->took;
        l->ply = ply;
        for (int k = 0; k < s->n; k++) l->chain[k] = s->chain[(at + k) % s->n];
    }
}

static void refresh(void)                       /* the fences of the whole game again (undo, a script) */
{
    static ds_fences f;
    fences = 0;
    for (int i = 0; i < G.ply; i++) {
        if (G.pos[i].took[0] == G.pos[i + 1].took[0] && G.pos[i].took[1] == G.pos[i + 1].took[1]) continue;
        ds_pos p = G.pos[i];
        ds_make(&p, G.move[i], &f);
        add_fences(&f, i);
    }
    anim.newest = fences;
    washed = -1;
}

static void start(int variant)
{
    int v = variant < 0 || variant > 2 ? 1 : variant;
    size_w = SIZE[v][0];
    size_h = SIZE[v][1];
    ds_new(&G, size_w, size_h);
    calm();
    refresh();
}

static int status(void) { return ds_now(&G)->over ? gs_win(ds_winner(ds_now(&G))) : GS_PLAY; }
static int turn(void) { return ds_now(&G)->side; }

static Uint32 anim_len(void) { return (Uint32)(POP_MS + (anim.newest < fences ? anim.draw + FILL_MS : 0)); }
static int moving(void) { return anim.on && ui_ms() - anim.t0 < anim_len(); }

static int play(int pt, int bot)
{
    static ds_fences f;
    if (!ds_play(&G, pt, &f)) return 0;
    hold.on = 0;
    anim.newest = fences;
    anim.bot = bot;
    if (pt == DS_STOP) { anim.on = 0; ui_sound(SND_MOVE); return 1; }
    add_fences(&f, G.ply - 1);
    int links = 0;
    for (int i = anim.newest; i < fences; i++) links = fence[i].n > links ? fence[i].n : links;
    anim.draw = (int)clampf((float)(links * LINK_MS), DRAW_MIN, DRAW_MAX);
    anim.on = 1;
    anim.t0 = ui_ms();
    dsa_sound(DSA_SND_DOT, 1, turn() ? 1 : 0.88f, 0);
    if (links) {
        washed = -1;
        dsa_sound(DSA_SND_SCRATCH, 0.9f, 1, POP_MS);
        if (anim.draw > 700) dsa_sound(DSA_SND_SCRATCH, 0.8f, 1.06f, POP_MS + anim.draw - 620);
        int who = fence[anim.newest].who, bots = ui_bot_seats();   /* the device took a person's dots: it falls */
        dsa_sound((bots >> who & 1) && !(bots >> !who & 1) ? DSA_SND_LOST : DSA_SND_CLOSE, 0.8f, 1, POP_MS + anim.draw);
    }
    return 1;
}

static int undo(void)
{
    if (!ds_undo(&G)) return 0;
    calm();
    refresh();
    return 1;
}

static int script(const char *s)
{
    int ok = ds_script(&G, s);
    calm();
    refresh();
    return ok;
}

static int history(int i, char *move, int cap)
{
    if (move && cap >= 8 && i >= 0 && i < G.ply) ds_name(G.move[i], move);
    return G.ply;
}

/* the pass button: once the opening is over, or to answer the other's stop */
static int can_pass(void)
{
    const ds_pos *p = ds_now(&G);
    return !p->over && (p->stops || 4 * p->left < 3 * p->w * p->h);
}
static void pass(void) { play(DS_STOP, 0); }

/* the bot's side (bots.h): the game, read-only; a move in the notation, played as a tap does */
const ds_game *dotsiege_live(void) { return &G; }

int dotsiege_show(const char *move)
{
    int len, pt = ds_point(ds_now(&G), move, &len);
    return pt >= 0 && !move[len] && play(pt, 1);
}

/* ---- the sheet --------------------------------------------------------------------------------------------------- */
static void xy(const view *v, int pt, float *x, float *y)
{
    int px = DS_X(pt), py = DS_Y(pt);
    if (v->flip) { px = v->w - 1 - px; py = v->h - 1 - py; }
    *x = v->x0 + v->c * (v->lie ? py : px);
    *y = v->y0 + v->c * (v->lie ? px : v->h - 1 - py);
}

static void paint_paper(uint8_t *o, int W, int H, int px0, int py0, int px1, int py1, float x0, float y0, float c)
{
    float edge = fmaxf(3, 0.25f * c);
    for (int y = py0; y < py1; y++)
        for (int x = px0; x < px1; x++) {
            float d = fminf(fminf(x - px0, px1 - 1 - x), fminf(y - py0, py1 - 1 - y));
            paper_pixel(o + 4 * ((size_t)y * W + x), x, y, d, edge);
        }
    paper_rule(o, W, H, px0, py0, px1, py1, x0, y0, c);
}

/* a fence's inside, coloured into a picture; faded once the enemy has taken it back */
static void paint_inside(uint8_t *o, int W, int H, const view *v, const line *l, float a)
{
    float p[2 * DS_MAX_DOTS];
    for (int i = 0; i < l->n; i++) xy(v, l->chain[i], &p[2 * i], &p[2 * i + 1]);
    dsa_hatch(o, W, H, p, l->n, v->c, l->who, a);
}

/* a fence whose dots the other has taken since */
static int fallen(const ds_pos *p, const line *l) { return !ds_live(p, l->chain[0], l->who); }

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

/* the insides coloured in, two pictures as large as the paper: the fences drawn already, and the newest ones */
static void wash(void)
{
    if (washed == fences && wash_flip == V.flip && !(t_new && anim.newest == fences)) return;
    view v = V;
    int w = bw - 2 * fr, h = bh - 2 * fr;
    v.x0 -= bx + fr;
    v.y0 -= by + fr;
    for (int k = 0; k < 2; k++) {
        int a = k ? anim.newest : 0, b = k ? fences : anim.newest;
        SDL_Texture **t = k ? &t_new : &t_wash;
        ui_free(t);
        if (a == b) continue;
        uint8_t *o = clear(w, h);
        for (int i = a; i < b; i++) paint_inside(o, w, h, &v, &fence[i], fallen(ds_now(&G), &fence[i]) ? 0.45f : 1);
        *t = ui_tex(w, h, o);
    }
    washed = fences;
    wash_flip = V.flip;
}

static void layout(box b)
{
    float across = size_w - 1 + 2 * (SIDE + FRAME), along = size_h - 1 + 2 * (SIDE + FRAME);
    float up = fminf(b.w / across, b.h / along), lie = fminf(b.w / along, b.h / across);
    V.lie = lie > 1.02f * up;
    int c = (int)fmaxf(8, floorf(fmaxf(up, lie)));
    fr = (int)fmaxf(3, FRAME * c);
    int side = (int)(SIDE * c), pw = (size_w - 1) * c + 2 * side, ph = (size_h - 1) * c + 2 * side;
    if (V.lie) { int t = pw; pw = ph; ph = t; }
    bw = pw + 2 * fr;
    bh = ph + 2 * fr;
    bx = floorf(b.x + (b.w - bw) / 2);
    by = floorf(b.y + (b.h - bh) / 2);
    V.x0 = bx + fr + side;
    V.y0 = by + fr + side;
    V.c = (float)c;
    V.w = size_w;
    V.h = size_h;
    room = b;
    washed = -1;
    ui_board_used(bx, by, (float)bw, (float)bh);
    int sm = (int)(0.6f * ui.unit) | 1;
    if (small_px != sm) {
        small_px = sm;
        for (int p = 0; p < 2; p++) {
            uint8_t *o = clear(sm, sm);
            dsa_dot(o, sm, sm, sm / 2.0f, sm / 2.0f, 0.9f * sm, p, 1);
            tex(&t_small[p], sm, sm, o);
        }
    }
    if (made == c && made_w == size_w && made_h == size_h && made_lie == V.lie) return;
    made = c;
    made_w = size_w;
    made_h = size_h;
    made_lie = V.lie;
    uint8_t *o = ui_buf(bw, bh);
    art_plank(pw, ph, fr, o);
    paint_paper(o, bw, bh, fr, fr, fr + pw, fr + ph, (float)(fr + side), (float)(fr + side), (float)c);
    tex(&t_board, bw, bh, o);
    int z = c < LOUPE * fminf((float)ui.w, (float)ui.h) ? 2 : 1;   /* twice the size where the loupe shows them */
    dot_px = (int)(DOT * c) * z + 4;
    for (int p = 0; p < 2; p++) {
        float m = dot_px / 2.0f, d = (float)(dot_px - 4);
        o = clear(dot_px, dot_px);
        dsa_dot(o, dot_px, dot_px, m, m, d, p, 1);
        tex(&t_dot[p], dot_px, dot_px, o);
        o = clear(dot_px, dot_px);
        dsa_dot(o, dot_px, dot_px, m, m, 0.82f * d, p, 0.55f);
        dsa_cross(o, dot_px, dot_px, m, m, d);
        tex(&t_dead[p], dot_px, dot_px, o);
    }
    float r = fmaxf(1.2f, LINE_W * c / 2);
    seg_h = (int)ceilf(2 * r) + 6;
    for (int k = 0; k < 2; k++) {               /* a line's picture, white (tinted when drawn): straight, diagonal */
        float l = c * (k ? 1.41421356f : 1);
        seg_w[k] = (int)ceilf(l + 2 * r) + 4;
        for (int i = 0; i < 3; i++) {
            o = clear(seg_w[k], seg_h);
            float x0 = (seg_w[k] - l) / 2;
            paper_crayon(o, seg_w[k], seg_h, x0, seg_h / 2.0f, x0 + l, seg_h / 2.0f, r, WHITE, 1, 40 + 7 * i + k);
            tex(&t_seg[k][i], seg_w[k], seg_h, o);
        }
    }
    crayon_px = (int)(2.6f * c);
    for (int p = 0; p < 2; p++) {
        dsa_crayon(p, crayon_px, ui_buf(crayon_px, crayon_px));
        tex(&t_crayon[p], crayon_px, crayon_px, ui_buf(crayon_px, crayon_px));
    }
}

/* ---- the sheet on the screen ------------------------------------------------------------------------------------- */
/* the line from a dot to the next, as far as t (0..1); its tip in *tx, *ty */
static void link_at(const view *v, int a, int b, float t, const uint8_t rgb[3], float alpha, float *tx, float *ty)
{
    float x0, y0, x1, y1, z = v->c / V.c;
    xy(v, a, &x0, &y0);
    xy(v, b, &x1, &y1);
    int k = DS_X(a) != DS_X(b) && DS_Y(a) != DS_Y(b);
    SDL_Texture *s = t_seg[k][(a * 7 + b * 3) % 3];
    float l = hypotf(x1 - x0, y1 - y0) / z, over = (seg_w[k] - l) / 2;
    int w = t >= 1 ? seg_w[k] : (int)(over + t * l);
    if (tx) { *tx = x0 + (x1 - x0) * t; *ty = y0 + (y1 - y0) * t; }
    if (!s || w < 1 || l <= 0) return;
    SDL_SetTextureColorMod(s, rgb[0], rgb[1], rgb[2]);
    SDL_SetTextureAlphaMod(s, (Uint8)(255 * clampf(alpha, 0, 1)));
    SDL_Rect src = {0, 0, w, seg_h};
    float mx = (w / 2.0f - over) / l;
    SDL_FRect dst = {x0 + (x1 - x0) * mx - w * z / 2, y0 + (y1 - y0) * mx - seg_h * z / 2, w * z, seg_h * z};
    SDL_RenderCopyExF(ui.r, s, &src, &dst, atan2f(y1 - y0, x1 - x0) * 180 / ART_PI, NULL, SDL_FLIP_NONE);
}

/* a whole chain, or as much of it as t (0..1) */
static void chain_at(const view *v, const uint8_t *c, int n, float t, const uint8_t rgb[3], float a, float *tx,
                     float *ty)
{
    float upto = t * n;
    for (int i = 0; i < n && i < upto; i++) link_at(v, c[i], c[(i + 1) % n], fminf(1, upto - i), rgb, a, tx, ty);
}

static void dot_at(const view *v, SDL_Texture *t, int pt, float k, float a)
{
    float x, y, d = k * (DOT * v->c) * dot_px / (dot_px - 4);
    xy(v, pt, &x, &y);
    SDL_SetTextureAlphaMod(t, (Uint8)(255 * a));
    ui_put_c(t, x, y, d, d);
    SDL_SetTextureAlphaMod(t, 255);
}

/* what the finger's dot would do */
static void draw_ghost(const view *v)
{
    if (!hold.on || !hold.pt) return;
    int me = turn();
    const uint8_t *ink = DSA_INK[me];
    float x, y, x1, y1;
    pzk_rgba c = {ink[0], ink[1], ink[2], 95};
    float wd = fmaxf(1.5f, 0.07f * v->c);
    xy(v, hold.pt, &x, &y);
    xy(v, DS_PT(DS_X(hold.pt), 0), &x1, &y1);
    float x2, y2;
    xy(v, DS_PT(DS_X(hold.pt), size_h - 1), &x2, &y2);
    pzk_line(x1, y1, x2, y2, wd, 0, c, 0);
    xy(v, DS_PT(0, DS_Y(hold.pt)), &x1, &y1);
    xy(v, DS_PT(size_w - 1, DS_Y(hold.pt)), &x2, &y2);
    pzk_line(x1, y1, x2, y2, wd, 0, c, 0);
    for (int i = 0; i < hold.f.n; i++) {
        const ds_fence *f = &hold.f.f[i];
        if (f->who == me) {
            for (int q = 0; q < DS_PTS; q++)    /* the dots it would take, in gold light */
                if (f->in[q] && ds_live(ds_now(&G), q, !me)) {
                    xy(v, q, &x1, &y1);
                    ui_mark_gold(x1, y1, 1.7f * v->c);
                }
        } else ui_mark_glow(x, y, 2.4f * v->c);
        chain_at(v, f->chain, f->n, 1, DSA_INK[f->who], 0.6f, NULL, NULL);
    }
    dot_at(v, t_dot[me], hold.pt, 1.12f, 0.85f);
}

/* before a person's first dot: what a fence is, shown by the glove round the enemy's dot nearest to being taken */
static void draw_lesson(void)
{
    static const int DX[4] = {0, 1, 0, -1}, DY[4] = {1, 0, -1, 0};
    const ds_pos *p = ds_now(&G);
    int me = turn(), best = 0, most = 1;
    uint8_t ring[4];
    int ms = gh_ms(&hint, G.ply <= 1 && !p->over && !hold.on && !moving() && !(ui_bot_seats() >> me & 1));
    if (ms < 0) return;
    for (int q = 0; q < DS_PTS; q++) {
        int mine = 0, ok = p->dot[q] == 2 - me && DS_X(q) > 0 && DS_Y(q) > 0 && DS_X(q) < size_w - 1 && DS_Y(q) < size_h - 1;
        for (int i = 0; ok && i < 4; i++) {
            int d = p->dot[DS_PT(DS_X(q) + DX[i], DS_Y(q) + DY[i])];
            if (d == 1 + me) mine++;
            else if (d) ok = 0;
        }
        if (ok && mine > most) most = mine, best = q;
    }
    if (!best) return;
    int gap[4], n = 0;
    for (int i = 0; i < 4; i++) {
        ring[i] = (uint8_t)DS_PT(DS_X(best) + DX[i], DS_Y(best) + DY[i]);
        if (!p->dot[ring[i]]) gap[n++] = ring[i];
    }
    int last = GH_TAP + (n - 1) * SHOW_STEP;    /* its last tap; then the fence */
    ms %= last + 3900;
    float a = 1 - gh_go(ms, last + 2500, last + 2900), hx = 0, hy = 0, x1, y1, down = 0;
    for (int i = 0; i < n; i++) {               /* the dots missing, one after the other */
        int tap = GH_TAP + i * SHOW_STEP;
        float in = clampf((ms - tap) / (float)POP_MS, 0, 1), go = i ? gh_go(ms, tap - SHOW_STEP + 350, tap - 150) : 1;
        if (in > 0) dot_at(&V, t_dot[me], gap[i], 0.5f + 0.5f * ui_ease(in), 0.7f * a);
        xy(&V, gap[i], &x1, &y1);
        hx += (x1 - hx) * go;
        hy += (y1 - hy) * go;
        down += gh_go(ms, tap - 100, tap) * (1 - gh_go(ms, tap + 180, tap + 300));
    }
    float line = clampf((ms - last - 500) / 900.0f, 0, 1), done = clampf((ms - last - 1450) / 250.0f, 0, 1);
    if (line > 0) chain_at(&V, ring, 4, line, DSA_INK[me], 0.55f * a, NULL, NULL);
    if (done > 0) {
        float x, y;
        xy(&V, best, &x, &y);
        ui_mark_gold_a(x, y, 1.9f * V.c, done * a);
        dot_at(&V, t_dead[!me], best, 1.3f, done * a);
    }
    float size = 1.1f * ui.unit, deg = ui_upside(me) ? 180 : 0, in = gh_go(ms, 0, GH_TAP - 120), out = gh_go(ms, last + 350, last + 750);
    float away = (1 - in + 0.6f * out) * (deg != 0 ? -0.9f : 0.9f) * size;
    gh_draw(hx + 0.5f * away, hy + away, size, down, in * (1 - out), deg);
}

/* the enemy's best next dot, if it closes a fence round live dots of ours: that point (0: none), the fence in *f */
static int threat(ds_fence *f)
{
    static int ply = -1, best;
    static ds_pos of;
    static ds_fence kept;
    static ds_fences c;
    const ds_pos *p = ds_now(&G);
    if (ply != G.ply || memcmp(&of, p, sizeof of)) {
        ply = G.ply;
        of = *p;
        best = 0;
        kept.took = 0;
        for (int q = 0; q < DS_PTS; q++) {
            if (!ds_free(p, q)) continue;
            ds_pos t = *p;
            t.side = !p->side;
            t.stops = 0;
            if (!ds_make(&t, q, &c)) continue;
            for (int i = 0; i < c.n; i++)
                if (c.f[i].who != p->side && c.f[i].took > kept.took) { kept = c.f[i]; best = q; }
        }
    }
    *f = kept;
    return best;
}

/* the second idea, once: against the device, the fence it could close now, what that would take, and the dot that stops it */
static void draw_guard(void)
{
    static ds_fence f;
    const ds_pos *p = ds_now(&G);
    int me = p->side, bots = ui_bot_seats(), pt = 0;
    int mine = G.ply > 1 && !p->over && !hold.on && !anim.on && !(bots >> me & 1) && (bots >> !me & 1);
    if (mine && !gh_known(&guard) && !p->took[!me]) pt = threat(&f);
    int ms = gh_ms(&guard, pt > 0);
    if (ms < 0) return;
    ms %= GUARD_MS;
    float x, y, size = 1.1f * ui.unit, a = 1 - gh_go(ms, 2650, 2900), done = clampf((ms - 1000) / 250.0f, 0, 1);
    chain_at(&V, f.chain, f.n, clampf(ms / 900.0f, 0, 1), DSA_INK[!me], 0.6f * a, NULL, NULL);
    for (int q = 0; q < DS_PTS && done * a > 0; q++)
        if (f.in[q] && ds_live(p, q, me)) dot_at(&V, t_dead[me], q, 1.15f, done * a);
    xy(&V, pt, &x, &y);
    dot_at(&V, t_dot[!me], pt, 1, 0.75f * clampf(ms / 200.0f, 0, 1) * a);
    if (ms >= 2050 + GH_TAP) dot_at(&V, t_dot[me], pt, 1.1f, 0.85f * (1 - gh_go(ms, 4700, 5000)));
    gh_tap(x, y, size, ms - 2050, ui_upside(me) ? 180 : 0);
}

/* no dot can go there: a grey cross that shakes its head */
static void draw_nope(void)
{
    int el = (int)(ui_ms() - nope.t0);
    if (!nope.on || el >= NOPE_MS) { nope.on = 0; return; }
    ui_animate();
    float f = el / (float)NOPE_MS, r = 0.3f * V.c, x = nope.x + 0.16f * V.c * sinf(4 * ART_PI * f) * (1 - f), y = nope.y;
    for (int k = 0; k < 2; k++) {
        pzk_rgba c = k ? (pzk_rgba){70, 66, 74, (Uint8)(255 * (1 - f * f))} : (pzk_rgba){255, 252, 242, (Uint8)(235 * (1 - f * f))};
        float w = (k ? 0.15f : 0.27f) * V.c;
        pzk_line(x - r, y - r, x + r, y + r, w, 0, c, 0);
        pzk_line(x - r, y + r, x + r, y - r, w, 0, c, 0);
    }
}

/* the count over a fence just closed */
static void draw_badge(const line *l, float t)
{
    float x = 0, y = 0, px, py, u = 0.92f * fmaxf(V.c, 0.62f * ui.unit);
    for (int i = 0; i < l->n; i++) {
        xy(&V, l->chain[i], &px, &py);
        x += px / l->n;
        y += py / l->n;
    }
    float in = clampf(t / 0.16f, 0, 1), a = clampf((1 - t) / 0.25f, 0, 1);
    float k = 0.6f + 0.4f * sinf(in * 1.9f) / sinf(1.9f);
    const uint8_t *ink = DSA_INK[l->who];
    y -= 0.35f * V.c * ui_ease(t);
    pzk_dot(x, y, 1.75f * u * k, 0, (pzk_rgba){ink[0], ink[1], ink[2], (Uint8)(255 * a)}, 0);
    pzk_dot(x, y, 1.5f * u * k, 0, (pzk_rgba){255, 252, 242, (Uint8)(255 * a)}, 0);
    ui_number_ex(x, y, 0.95f * u * k, l->took, ink, (Uint8)(255 * a), 0);
}

/* the sheet and all on it, as v places it */
static void draw_sheet(const view *v)
{
    const ds_pos *p = ds_now(&G);
    float z = v->c / V.c, x, y, pop = 1, draw = 1, fill = 1;
    if (anim.on) {
        float el = (float)(ui_ms() - anim.t0);
        pop = clampf(el / POP_MS, 0, 1);
        draw = clampf((el - POP_MS) / anim.draw, 0, 1);
        fill = clampf((el - POP_MS - anim.draw) / FILL_MS, 0, 1);
    }
    x = v->x0 - (V.x0 - bx) * z;
    y = v->y0 - (V.y0 - by) * z;
    ui_put(t_board, x, y, bw * z, bh * z);
    box in = {x + fr * z, y + fr * z, (bw - 2 * fr) * z, (bh - 2 * fr) * z};
    if (t_wash) ui_put(t_wash, in.x, in.y, in.w, in.h);
    if (t_new && fill > 0) {
        SDL_SetTextureAlphaMod(t_new, (Uint8)(255 * fill));
        ui_put(t_new, in.x, in.y, in.w, in.h);
    }
    int last = G.ply ? G.move[G.ply - 1] : 0;
    if (last) {                                 /* a yellow marker under the last dot */
        xy(v, last, &x, &y);
        pzk_dot(x, y, 1.08f * v->c * pop, 0, (pzk_rgba){255, 222, 60, 190}, 0);
    }
    for (int i = 0; i < anim.newest; i++)
        chain_at(v, fence[i].chain, fence[i].n, 1, DSA_INK[fence[i].who], fallen(p, &fence[i]) ? 0.3f : 1, NULL, NULL);
    float tip[DS_FENCES][2];
    for (int i = anim.newest; i < fences && draw > 0; i++)
        chain_at(v, fence[i].chain, fence[i].n, ui_ease(draw), DSA_INK[fence[i].who], 1, &tip[i - anim.newest][0],
                 &tip[i - anim.newest][1]);
    const ds_pos *was = fill < 0.5f && G.ply ? &G.pos[G.ply - 1] : p;   /* taken once the inside is coloured in */
    for (int q = 0; q < DS_PTS; q++) {
        int d = p->dot[q];
        if (!d || d == DS_OFF) continue;
        int live = q == last && fill < 0.5f ? 1 : ds_live(was, q, d - 1);
        dot_at(v, live ? t_dot[d - 1] : t_dead[d - 1], q, q == last ? 1.35f * pop - 0.35f * pop * pop : 1, 1);
    }
    draw_ghost(v);
    if (anim.on && v == &V)                     /* the crayon that draws */
        for (int i = anim.newest; i < fences && draw > 0; i++) {
            float *t = tip[i - anim.newest], k = crayon_px * (0.5f - DSA_TIP), a = 1 - fill;
            SDL_Texture *c = t_crayon[fence[i].who];
            SDL_SetTextureAlphaMod(c, (Uint8)(255 * a));
            ui_put_c(c, t[0] + k, t[1] - k, (float)crayon_px, (float)crayon_px);
            SDL_SetTextureAlphaMod(c, 255);
        }
}

/* the crayon of the one who has stopped, laid down on the paper's margin by their side */
static void draw_stopped(void)
{
    const ds_pos *p = ds_now(&G);
    if (!p->stops) return;
    for (int s = 0; s < 2; s++) {
        if (s == p->side && p->stops < 2) continue;
        int low = s == ui_bottom();
        float x = bx + bw / 2.0f, y = low ? by + bh - fr - 0.2f * V.c : by + fr + 0.2f * V.c;
        if (V.lie) { x = low ? bx + fr + 0.2f * V.c : bx + bw - fr - 0.2f * V.c; y = by + bh / 2.0f; }
        ui_put_rot(t_crayon[s], x + 0.05f * V.c, y + 0.07f * V.c, (float)crayon_px, (float)crayon_px, V.lie ? 135 : 45);
    }
}

static void draw(void)
{
    V.flip = ui.flipped != 0;
    Uint32 el = ui_ms() - anim.t0, len = anim_len();
    if (anim.on) {
        if (el >= len + (anim.newest < fences ? BADGE_MS : 0)) {
            anim.on = 0;
            anim.newest = fences;               /* (the newest one joins the others' picture) */
        } else ui_animate();
    }
    wash();
    draw_sheet(&V);
    draw_lesson();
    draw_guard();
    draw_nope();
    draw_stopped();
    if (anim.on && el >= len - FILL_MS)
        for (int i = anim.newest; i < fences; i++)
            draw_badge(&fence[i], (el - (len - FILL_MS)) / (float)(BADGE_MS + FILL_MS));
    if (hold.on && hold.pt && V.c < LOUPE * fminf((float)ui.w, (float)ui.h)) {
        float x, y;
        xy(&V, hold.pt, &x, &y);
        ui_loupe l = ui_loupe_at(x, y, V.c, LOUPE_PTS, ui_upside(turn()), room);
        view z = V;
        z.c *= l.z;
        ui_loupe_map(&l, V.x0, V.y0, &z.x0, &z.y0);
        ui_loupe_begin(&l);
        draw_sheet(&z);
        ui_loupe_end();
    }
}

/* ---- the pointer ------------------------------------------------------------------------------------------------- */
static int nearest(float x, float y)            /* the free point under the finger, 0: none */
{
    int best = 0;
    float bd = REACH * V.c, px, py;
    for (int q = 0; q < DS_PTS; q++) {
        if (ds_now(&G)->dot[q] == DS_OFF) continue;
        xy(&V, q, &px, &py);
        /* a dot already there counts as nearer to itself: a tap on it is not a tap beside it */
        float d = hypotf(x - px, y - py) + (ds_free(ds_now(&G), q) ? 0 : 0.2f * V.c);
        if (d < bd) { bd = d; best = ds_free(ds_now(&G), q) ? q : -1; }
    }
    return best > 0 ? best : 0;
}

static void look(int pt)                        /* the finger on another point: what a dot there would do */
{
    if (pt == hold.pt) return;
    hold.pt = pt;
    hold.f.n = 0;
    if (!pt) return;
    ds_pos p = *ds_now(&G);
    ds_make(&p, pt, &hold.f);
}

static void press(float x, float y)
{
    if (status() != GS_PLAY || (anim.bot && moving())) return;
    hold.on = 1;
    hold.pt = -1;
    look(nearest(x, y));
    if (hold.pt) return;
    ui_sound(SND_DENY);
    float bd = REACH * V.c, px, py;
    for (int q = 0; q < DS_PTS; q++) {          /* the point that was meant */
        if (ds_now(&G)->dot[q] == DS_OFF) continue;
        xy(&V, q, &px, &py);
        float d = hypotf(x - px, y - py);
        if (d >= bd) continue;
        bd = d;
        nope.on = 1;
        nope.t0 = ui_ms();
        nope.x = px;
        nope.y = py;
    }
}

static void motion(float x, float y)
{
    if (!hold.on || status() != GS_PLAY) return;
    ui_animate();
    look(nearest(x, y));
}

static void release(float x, float y)
{
    if (!hold.on) return;
    hold.on = 0;
    if (status() != GS_PLAY) return;
    int pt = nearest(x, y);
    ds_fence f;
    const ds_pos *p = ds_now(&G);
    int seen = p->took[!p->side] > 0 || (pt && !gh_known(&guard) && threat(&f) == pt);   /* lost some, or stopped it */
    if (!pt || !play(pt, 0)) return;
    gh_learnt(&hint);
    if (seen && (ui_bot_seats() >> turn() & 1)) gh_learnt(&guard);
}

/* ---- the shell's pictures ---------------------------------------------------------------------------------------- */
static void bar(int player, box b)              /* the dots taken; in gold light, who wins as it stands (once a dot is taken) */
{
    const ds_pos *p = &G.pos[G.ply - (moving() && anim.newest < fences)];   /* counted once the fence is drawn */
    if ((p->over || p->took[0] || p->took[1]) && ds_winner(p) == player)
        ui_mark_gold_a(b.x + 0.3f * ui.unit, b.y + b.h / 2, 1.1f * ui.unit, 0.9f);
    ui_bar_number(b, t_small[!player], p->took[player]);
}

static void token(int player, int size, uint8_t *rgba) { dsa_tower(player, size, rgba); }

/* a game's sheet into a picture: the paper in its frame, the fences, the dots; big: the menu's, seen from close */
static void paint_game(const ds_game *g, uint8_t *o, int W, int H, int f, const view *v)
{
    uint8_t *paper = malloc((size_t)(W - 2 * f) * (H - 2 * f) * 4);   /* cut at the frame */
    ds_fences *c = malloc(sizeof *c);
    int w = W - 2 * f, h = H - 2 * f;
    art_plank(w, h, f, o);
    if (paper && c) {
        view u = *v;
        u.x0 -= f;
        u.y0 -= f;
        paint_paper(paper, w, h, 0, 0, w, h, u.x0, u.y0, u.c);
        for (int pass = 0; pass < 2; pass++)
            for (int i = 0; i < g->ply; i++) {
                ds_pos p = g->pos[i];
                ds_make(&p, g->move[i], c);
                for (int k = 0; k < c->n; k++) {
                    line l = {.who = c->f[k].who, .n = c->f[k].n};
                    memcpy(l.chain, c->f[k].chain, l.n);
                    if (!pass) { paint_inside(paper, w, h, &u, &l, 1); continue; }
                    for (int j = 0; j < l.n; j++) {
                        float x0, y0, x1, y1;
                        xy(&u, l.chain[j], &x0, &y0);
                        xy(&u, l.chain[(j + 1) % l.n], &x1, &y1);
                        paper_crayon(paper, w, h, x0, y0, x1, y1, fmaxf(1, LINE_W * u.c / 2), DSA_INK[l.who], 1, j);
                    }
                }
            }
        const ds_pos *p = &g->pos[g->ply];
        for (int q = 0; q < DS_PTS; q++) {
            float x, y;
            if (!p->dot[q] || p->dot[q] == DS_OFF) continue;
            xy(&u, q, &x, &y);
            int live = ds_live(p, q, p->dot[q] - 1);
            dsa_dot(paper, w, h, x, y, (live ? 1.1f : 0.95f) * DOT * u.c, p->dot[q] - 1, live ? 1 : 0.6f);
            if (!live) dsa_cross(paper, w, h, x, y, DOT * u.c);
        }
        art_blend(o, W, H, paper, w, h, f, f);
    }
    free(paper);
    free(c);
}

/* the cards' games in the notation: the menu's, close by its fence; the picker's, a sheet each */
static const char *const CARD[4] = {
    "e9 e8 c7 d7 d6 g6 d8 g8 g5 c9 f8",
    "i2 d6 e5 c3 d9 b4 f9 c5 a10 a6 b12 b1 d7 f5 e8 c7 c10 g12 g3 b2 b7 c1 d11 e10 c8 c6 d2 f11 a8 i1 f2 d1 "
    "e12 g4 h3 e2 f4 e3 h6 d4 g5 g6 g7 h4 i4 i5 h5 i6 i7 b6 a3 g8 c12 b9 a9 a11 a5 b11",
    "g5 d9 j8 a6 f6 g7 e9 d8 d14 f9 g8 b6 b7 i11 e10 g10 h7 h6 g6 c11 j3 b4 b9 c14 f10 g9 f2 d10 b10 e11 f11 "
    "g12 c7 f12 h11 g11 i9 g4 h5 g13 a4 i6 g3 c13 a3 e4 c2 c12 i10 d13 h4 f4 d4 e3 e2 e14 d3 f1 c5 d6 e5 h10 "
    "h12 i13 b5 h14 j6 b14 j12 i12 c8 j2 a11 a13 c3 b2",
    "k7 a4 e10 a7 h15 a10 f10 e9 d11 g10 h9 b7 g11 h10 b3 d10 d9 e8 i10 h11 f7 c10 g1 f11 e11 g12 c8 e7 g6 "
    "d12 h7 i8 j14 e12 c11 h8 i9 e4 b10 c9 b9 b8 k9 b12 j8 i7 i6 j7 j6 f4 e6 d7 l7 k15 d5 e14 c7 c6 d6 g15 k1 "
    "e5 k10 h14 c5 i13 b6 h5 f5 d16 l3 h16 i15 b15 l6 c13 i16 c15 k4 i1 b14 a12 g14 a13 a16 a14 c2 l9 k11 j3 "
    "g5 l11 k12 c14 l10 k16 f15 g16 g13 h13 j13 f12 a8 f14 j2 e13 d2 f16"};

static void thumb(int variant, int size, uint8_t *rgba)
{
    ds_game *g = malloc(sizeof *g);
    int menu = variant < 0, s = menu ? 0 : variant > 2 ? 2 : variant;
    if (!g) return;
    ds_new(g, SIZE[s][0], SIZE[s][1]);
    ds_script(g, CARD[menu ? 0 : 1 + s]);
    int f = (int)fmaxf(2, 0.045f * size), W = size, H = size;
    view v = {.w = SIZE[s][0], .h = SIZE[s][1]};
    if (menu) {
        v.c = (size - 2 * f) / 6.2f;
        v.x0 = size / 2.0f - 4.1f * v.c;
        v.y0 = size / 2.0f - 4.35f * v.c;
    } else {
        v.c = (size - 2 * f) / (v.h - 1 + 2 * SIDE);
        W = (int)(v.c * (v.w - 1 + 2 * SIDE)) + 2 * f;
        v.x0 = v.y0 = f + SIDE * v.c;
    }
    uint8_t *o = malloc((size_t)W * H * 4);
    if (o) {
        paint_game(g, o, W, H, f, &v);
        art_blend(rgba, size, size, o, W, H, (size - W) / 2, 0);
        if (menu) {                             /* the crayon at the fence's last dot */
            int d = (int)(3.4f * v.c);
            uint8_t *c = malloc((size_t)d * d * 4);
            float x, y;
            xy(&v, g->move[g->ply - 1], &x, &y);
            if (c) {
                dsa_crayon(0, d, c);
                art_blend(rgba, size, size, c, d, d, (int)(x - DSA_TIP * d), (int)(y - (1 - DSA_TIP) * d));
            }
            free(c);
        }
    }
    free(o);
    free(g);
}

static int busy(void) { return moving(); }

static const game dotsiege_game = {
    .id = "dotsiege", .order = 81, .variants = 3, .variant_first = 1, .fill = 1,
    .thumb = thumb, .token = token, .start = start, .layout = layout, .draw = draw,
    .press = press, .motion = motion, .release = release, .undo = undo, .turn = turn, .status = status,
    .bar = bar, .can_pass = can_pass, .pass = pass, .script = script, .busy = busy, .history = history,
};
REGISTER_GAME(dotsiege_game)
