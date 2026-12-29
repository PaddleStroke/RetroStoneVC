/*
 * Tipping Tide (id lastplank) in RetroStone Board: a plank across a barrel, the sea coming up under it, two
 * crews climbing aboard one by one (the rules and the notation: lastplank_rules.c, lastplank.h; the pictures and the
 * sounds: lastplank_art.c).
 * What the screen shows is the rules' own arithmetic: the plank's end is as low as lp_dip() says, the sea as high as
 * lp_sea(), in the same measure, and the plank comes to its lean without ever swinging past it. The dotted line is
 * where the sea will stand after this turn: an end under it is wet.
 * A turn: tap one of your crew, then a place; or drag it there. While a finger holds it over a place the plank leans
 * as it would, with the points it would score. A place that would tip the plank asks for a second tap: the plank dips,
 * nobody falls, and it comes back level with all the places to choose from again.
 * Before a first move, untouched: a hand taps one of the crew, then a dry place, and the plank leans under a pale one.
 * A plank that touches the sea goes over with all hands: they fly, splash, and come up in lifebuoys.
 * The fill room (game.fill): the bay, a tray of those still ashore above and below it.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "games/lastplank.h"
#include "games/lastplank_art.h"
#include "games/ghosthand.h"
#include "games/pzkit.h"
#include "shell.h"

#define WARN_MS 1000                            /* a place that would tip the plank: it dips so long, then comes back */
#define FLY_MS 430                              /* a member's jump from its tray; from the finger: */
#define DROP_MS 130
#define SLIDE_MS 95                             /* the penguin: a place */
#define SWAY_MS 520                             /* the plank finding its lean */
#define RISE_MS 620                             /* the sea coming up */
#define TIP_MS 430                              /* going over: the plank up on its end */
#define FLOAT_MS 950                            /* then down and afloat */
#define FALL_MS 2700                            /* all of it */
#define SHOW_MS 5400                            /* the hand's show: the member tapped, then, from HOP_MS on, the place */
#define HOP_MS 1200
#define SUN_X 0.78f                             /* it sinks here, turn by turn */
#define STEEPEST 0.60f                          /* the plank's sine, at most (long under any sea) */

static lp_game G;
static lp_view V;
static box all, tray[2];                        /* the board without its frame; a player's tray */
static int fr;                                  /* the frame, pixels */
static float slot_w, big;                       /* a tray's slot; a member's picture in it */
static int slots, slot_kind[LP_CREW];
static uint32_t made;                           /* the pictures are made for this size, this variant */
static SDL_Texture *t_board, *t_bay[2], *t_sun, *t_water, *t_rock, *t_barrel, *t_plank, *t_member[LP_KINDS][2][2], *t_crate[5],
                   *t_ring, *t_fin, *t_stink, *t_pill;
/* the member chosen (kind 0: none), the place it is tried on (-1: none); down: a finger holds it, from its tray or
 * not, moved far enough to be a drag; sure: a second tap on a place that tips the plank */
static struct { int kind, place, down, tray, drag, sure; float x, y, x0, y0; Uint32 warned; } sel = {.place = -1};
static struct { int on, kind, who, from, to, fly, slide, wet, fall, all; float x, y; Uint32 t0; } anim;   /* the last move */
static struct { float from, to; Uint32 t0; } tilt;   /* the lean shown, on its way */
static ghost_hand hint = {.key = "lastplank/place"};
static struct { int ms, kind, place; } how = {.ms = -1};     /* the hand's show: ms into it (-1: none), who is tapped, and where */

/* ---- the game ---------------------------------------------------------------------------------------------------- */
static void calm(void)
{
    memset(&sel, 0, sizeof sel);
    sel.place = -1;
    anim.on = 0;
    tilt.from = tilt.to = lp_now(&G)->lean;
}

static void start(int variant)
{
    lp_new(&G, variant, (uint32_t)ui_random(1 << 30));
    calm();
}

static int status(void)
{
    int r = lp_result(lp_now(&G));
    return r < 0 ? GS_PLAY : r == 2 ? GS_DRAW : gs_win(r);
}

static int turn(void) { return lp_now(&G)->side; }
static int elapsed(void) { return anim.on ? (int)(ui_ms() - anim.t0) : 1 << 20; }
static int busy(void) { return anim.on && elapsed() < anim.all; }

static int undo(void)
{
    if (!lp_undo(&G)) return 0;
    calm();
    return 1;
}

static int script(const char *s)
{
    int ok = lp_script(&G, s);
    calm();
    return ok;
}

static int history(int i, char *move, int cap)
{
    if (move && cap > 3 && i >= 0 && i < G.ply) lp_write(G.move[i], move);
    return G.ply;
}

static float sine(float lean) { return clampf(lean * V.slope, -STEEPEST, STEEPEST); }

/* ---- a move ------------------------------------------------------------------------------------------------------ */
static void slot_at(int player, int kind, float *x, float *y)   /* a member's feet in its tray */
{
    box t = tray[player];
    int i = 0;
    while (i < slots - 1 && slot_kind[i] != kind) i++;
    if (ui_upside(player)) i = slots - 1 - i;
    *x = t.x + (i + 0.5f) * slot_w;
    *y = ui_upside(player) ? t.y + 0.05f * t.h : t.y + 0.95f * t.h;
}

static void sounds(const lp_pos *p)             /* of the move just made */
{
    int land = anim.fly, w = abs(lp_weight(anim.kind)), v = p->variant;
    float near = lp_dip(v, p->lean) / (float)lp_sea(v, p->ply);
    if (anim.fly == FLY_MS) lp_sound(LP_SND_WHOOSH, 0.25f, 1.5f, 0);
    lp_sound(LP_SND_KNOCK, 0.55f + 0.09f * w, 1.35f - 0.11f * w, land);
    lp_sound(LP_SND_VOICE + anim.kind, 0.38f, anim.who ? 0.92f : 1.06f, land + 60);
    if (anim.slide) lp_sound(LP_SND_WHOOSH, 0.35f, 2.2f, land);
    land += anim.slide;
    lp_sound(LP_SND_CREAK, 0.16f + 0.45f * clampf(near, 0, 1), 1.25f - 0.4f * clampf(near, 0, 1), land + 60);
    if (lp_sea(v, p->ply) != lp_sea(v, p->ply - 1)) lp_sound(LP_SND_WAVE, 0.45f, 1.1f, land + 200);
    if (!anim.wet) return;
    lp_sound(LP_SND_CREAK, 0.75f, 0.62f, anim.fall - 420);
    lp_sound(LP_SND_SNAP, 1.0f, 0.9f, anim.fall);
    lp_sound(LP_SND_WHOOSH, 0.6f, 0.9f, anim.fall + 120);
    lp_sound(LP_SND_SPLASH, 0.9f, 0.62f, anim.fall + TIP_MS + 120);
    lp_sound(LP_SND_WAVE, 0.7f, 0.8f, anim.fall + TIP_MS + 200);
}

/* where a body goes when the plank tips: i of n along it; when it lets go, how long it flies, how high, where to */
typedef struct { int go, fly, high; float x; } leap;
static leap leap_of(const lp_pos *p, int place)
{
    const lp_board *b = lp_board_of(p->variant);
    int n = 0, i = 0, dir = p->lean > 0 ? 1 : -1, far = (place - b->mid) * dir;    /* far > 0: on the end going down */
    for (int k = 0; k < b->n; k++)
        if (p->who[k] != LP_FREE) { n++; i += k < place; }
    leap l;
    l.high = far <= 0;
    l.go = far > 0 ? 330 - 34 * far : 300 + 12 * -far;
    l.fly = far > 0 ? 430 + 30 * (6 - far) : 800 + 55 * -far + (int)(190 * art_hash(place, 61));
    l.x = V.x0 + V.w * (0.045f + 0.91f * (i + 0.5f) / n);
    return l;
}

static int play(int move, int held)
{
    lp_pos was = *lp_now(&G);
    int from = lp_place(move), to = lp_can(&was, move) ? lp_stop(&was, move) : 0;
    float x, y;
    slot_at(was.side, lp_kind(move), &x, &y);
    if (!lp_play(&G, move)) return 0;
    const lp_pos *p = lp_now(&G);
    calm();
    tilt.from = tilt.to = was.lean;
    memset(&anim, 0, sizeof anim);
    anim.on = 1;
    anim.t0 = ui_ms();
    anim.kind = lp_kind(move);
    anim.who = was.side;
    anim.from = from;
    anim.to = to;
    anim.x = x;
    anim.y = y;
    anim.fly = held ? DROP_MS : FLY_MS;
    anim.slide = SLIDE_MS * abs(to - from);
    anim.wet = p->wet >= 0;
    if (held) {
        tilt.from = tilt.to = (float)p->lean;   /* the plank has felt it already */
        anim.x = -1;
    }
    anim.fall = anim.fly + anim.slide + SWAY_MS + RISE_MS / 2;
    anim.all = anim.wet ? anim.fall + FALL_MS : anim.fly + anim.slide + SWAY_MS + 80;
    if (lp_result(p) >= 0 && !anim.wet) {
        int who = lp_result(p);
        for (int i = 0, k = 0; i < lp_board_of(p->variant)->n; i++)
            if (p->who[i] == who) lp_sound(LP_SND_VOICE + p->kind[i], 0.35f, 1.15f, anim.all + 190 * k++);
    }
    sounds(p);
    if (anim.wet)
        for (int i = 0; i < lp_board_of(p->variant)->n; i++) {
            if (p->who[i] == LP_FREE) continue;
            leap l = leap_of(p, i);
            int crate = p->who[i] == LP_CARGO, w = crate ? p->kind[i] : abs(lp_weight(p->kind[i]));
            if (!crate) lp_sound(LP_SND_VOICE + p->kind[i], 0.4f, l.high ? 1.35f : 1.15f, anim.fall + l.go);
            if (crate || p->kind[i] != LP_GULL) lp_sound(LP_SND_SPLASH, 0.35f + 0.08f * w, 1.55f - 0.13f * w, anim.fall + l.go + l.fly);
        }
    return 1;
}

/* the bot's side (bots.h): the game, read-only; its move in the notation */
const lp_game *lastplank_live(void) { return &G; }

int lastplank_show(const char *move)
{
    const char *s = move;
    int m = lp_read(&s);
    return m >= 0 && !*s && play(m, 0);
}

/* ---- the pictures ------------------------------------------------------------------------------------------------ */
static void tex(SDL_Texture **t, int w, int h, const uint8_t *o)
{
    ui_free(t);
    *t = ui_tex(w, h, o);
}

static float shore(void) { return lp_sea_y(&V, (float)lp_sea(V.variant, 0)) - V.y0 + 0.02f * V.h; }
static float plank_w(void) { return lp_board_of(V.variant)->n * V.pitch; }

static void make_pictures(void)
{
    int k[7] = {(int)all.w, (int)all.h, fr, (int)V.w, (int)V.h, V.variant, (int)(8 * V.pitch)};
    uint32_t key = 2166136261u;
    for (int i = 0; i < 7; i++) key = (key ^ (uint32_t)k[i]) * 16777619u;
    if (key == made && t_board) return;
    made = key;
    int W = (int)all.w + 2 * fr, H = (int)all.h + 2 * fr, w = (int)V.w, h = (int)V.h;
    uint8_t *o = ui_buf(W, H);
    art_plank((int)all.w, (int)all.h, fr, o);
    static const uint8_t NIGHT[3] = {24, 14, 10};
    float y0 = V.y0 - all.y + fr, seam = fmaxf(2, 0.3f * fr);
    art_tint_rect(o, W, H, (float)fr, y0 - seam, (float)(W - fr), y0 + h + seam, NIGHT, 0.85f);
    for (int i = 0; i < 4; i++) {               /* the frame's shade on the trays */
        float d = i * 0.12f * fr, a = 0.22f * (1 - i / 4.0f);
        art_tint_rect(o, W, H, (float)fr, fr + d, (float)(W - fr), fr + d + 0.12f * fr, NIGHT, a);
        art_tint_rect(o, W, H, (float)fr, y0 + h + seam + d, (float)(W - fr), y0 + h + seam + d + 0.12f * fr, NIGHT, a);
    }
    tex(&t_board, W, H, o);
    for (int d = 0; d < 2; d++) {
        o = ui_buf(w, h);
        lp_paint_bay(o, w, h, shore(), d, SUN_X, 0);
        tex(&t_bay[d], w, h, o);
    }
    o = ui_buf(w, h);
    lp_paint_water(o, w, h);
    tex(&t_water, w, h, o);
    int sun = (int)(0.2f * fminf(V.w, V.h)) + 2;
    o = ui_buf(sun, sun);
    lp_paint_sun(sun, o);
    tex(&t_sun, sun, sun, o);
    int q = (int)(2.3f * V.pitch), rw = (int)(5.4f * V.pitch), rh = (int)(V.y0 + V.h - V.py - 1.95f * V.pitch) + 2;
    o = ui_buf(q, q);
    lp_paint_barrel(o, q);
    tex(&t_barrel, q, q, o);
    if (rh < 4) rh = 4;
    o = ui_buf(rw, rh);
    lp_paint_rock(o, rw, rh);
    tex(&t_rock, rw, rh, o);
    w = (int)(plank_w() + 0.5f);
    h = (int)(V.thick + 0.5f);
    uint8_t *bare = malloc((size_t)w * h * 4);
    if (bare) {                                 /* a clear edge round it: smooth when it is turned */
        lp_paint_plank(bare, w, h, lp_board_of(V.variant)->n);
        o = ui_buf(w + 4, h + 4);
        memset(o, 0, (size_t)(w + 4) * (h + 4) * 4);
        for (int y = 0; y < h; y++) memcpy(o + 4 * ((size_t)(y + 2) * (w + 4) + 2), bare + 4 * (size_t)y * w, (size_t)w * 4);
        tex(&t_plank, w + 4, h + 4, o);
        free(bare);
    }
    int s = (int)fmaxf(big, V.tall);
    for (int k2 = 1; k2 < LP_KINDS; k2++)
        for (int p = 0; p < 2; p++)
            for (int a = 0; a < 2; a++) {
                ui_free(&t_member[k2][p][a]);
                if (!(G.pos[0].hand[0] >> k2 & 1)) continue;
                o = ui_buf(s, s);
                lp_paint_member(k2, p, a, s, o);
                tex(&t_member[k2][p][a], s, s, o);
            }
    s = (int)V.tall;
    for (int c = 1; c < 5; c++) {
        o = ui_buf(s, s);
        lp_paint_crate(c, s, o);
        tex(&t_crate[c], s, s, o);
    }
    o = ui_buf(s, s);
    lp_paint_ring(s, o);
    tex(&t_ring, s, s, o);
    q = (int)(1.3f * V.pitch);
    o = ui_buf(q, q);
    lp_paint_fin(q, o);
    tex(&t_fin, q, q, o);
    q = (int)(1.5f * V.pitch);
    o = ui_buf(q, q);
    lp_paint_stink(q, o);
    tex(&t_stink, q, q, o);
    static const uint8_t PILL[4] = {34, 24, 22, 255};
    w = (int)(1.8f * V.pitch);
    h = (int)(1.08f * V.pitch);
    o = ui_buf(w, h);
    art_roundrect(w, h, h / 2.0f, PILL, o);
    tex(&t_pill, w, h, o);
}

static void layout(box b)
{
    fr = (int)fmaxf(4, 0.018f * fmaxf(b.w, b.h));
    float w = floorf(b.w - 2 * fr), h = floorf(b.h - 2 * fr);
    if (h > w) h = fminf(h, 1.72f * w);
    else w = fminf(w, 1.7f * h);
    all = (box){floorf(b.x + (b.w - w) / 2), floorf(b.y + (b.h - h) / 2), w, h};
    float th = floorf(h > w ? fminf(0.165f * h, 0.27f * w) : 0.155f * h);
    int low = ui_bottom();
    tray[low] = (box){all.x, all.y + h - th, w, th};
    tray[!low] = (box){all.x, all.y, w, th};
    memset(&V, 0, sizeof V);
    V.variant = G.pos[0].variant;
    V.x0 = all.x;
    V.y0 = all.y + th;
    V.w = w;
    V.h = h - 2 * th;
    lp_view_fit(&V);
    slots = 0;
    for (int k = 1; k < LP_KINDS && slots < LP_CREW; k++)
        if (G.pos[0].hand[0] >> k & 1) slot_kind[slots++] = k;
    slot_w = w / slots;
    big = fminf(1.12f * th, 1.6f * slot_w);
    ui_board_used(all.x - fr, all.y - fr, w + 2 * fr, h + 2 * fr);
    make_pictures();
}

/* ---- the plank as it is shown now -------------------------------------------------------------------------------- */
/* where the last member stands: before it lands -1, sliding, then its place */
static float sliding(int el)
{
    if (el < anim.fly) return -1;
    float f = anim.slide ? clampf((el - anim.fly) / (float)anim.slide, 0, 1) : 1;
    return anim.from + (anim.to - anim.from) * f * f;
}

static int trying(void) { return sel.kind && sel.place >= 0; }
static int tried(void) { return lp_move(sel.kind, sel.place); }
static int doomed(const lp_pos *p);
/* the warning given: the plank is back, the place still asks for its second tap (no dry place at all: it stays down) */
static int back(void)
{
    return trying() && !sel.down && !lp_dry(lp_now(&G), tried()) && !doomed(lp_now(&G)) && ui_ms() - sel.warned >= WARN_MS;
}
static int dipping(void) { return trying() && !back(); }

/* the hand's show, once a frame: a middling member, out where it scores most (a member chosen already: only the place) */
static void show_how(void)
{
    const lp_pos *p = lp_now(&G);
    int still = status() == GS_PLAY && !busy() && !(ui_bot_seats() >> p->side & 1) && !sel.down && sel.place < 0;
    int ms = gh_ms(&hint, still), top = 0;
    how.ms = -1;
    if (ms < 0) return;
    how.kind = sel.kind;
    static const uint8_t PICK[LP_KINDS - 1] = {LP_CAT, LP_HEN, LP_PIG, LP_MOUSE, LP_BEAR, LP_SKUNK, LP_PENGUIN, LP_GULL};
    for (int k = 0; k < LP_KINDS - 1 && !how.kind; k++)
        if (p->hand[p->side] >> PICK[k] & 1) how.kind = PICK[k];
    how.place = -1;
    for (int i = 0; how.kind && i < lp_board_of(p->variant)->n; i++) {
        lp_pos q = *p;
        int m = lp_move(how.kind, i);
        if (!lp_can(p, m) || !lp_dry(p, m) || !lp_make(&q, m)) continue;
        int n = lp_score(&q, p->side) - lp_score(p, p->side) + 1;
        if (n > top) { top = n; how.place = i; }
    }
    if (how.place >= 0) how.ms = sel.kind ? HOP_MS + ms % (SHOW_MS - HOP_MS) : ms % SHOW_MS;
}
static int how_stands(void) { return how.ms >= HOP_MS + 850 && how.ms < 4500; }   /* the pale one is aboard */

static float lean_now(int el)                   /* on its way to the lean the rules say, never past it */
{
    const lp_pos *p = lp_now(&G);
    float want = p->lean;
    if (dipping()) want = (float)lp_lean(p, tried());
    else if (how_stands()) want = (float)lp_lean(p, lp_move(how.kind, how.place));
    else if (anim.on && el < anim.fly && anim.x >= 0) want = G.pos[G.ply - 1].lean;
    else if (anim.on && el < anim.fly + anim.slide && anim.x >= 0)
        want = G.pos[G.ply - 1].lean + lp_weight(anim.kind) * (sliding(el) - lp_board_of(p->variant)->mid);
    Uint32 now = ui_ms();
    float e = (float)(now - tilt.t0) / 85, at = tilt.to + (tilt.from - tilt.to) * (e < 30 ? (1 + e) * expf(-e) : 0);
    if (want != tilt.to) {
        tilt.from = at;
        tilt.to = want;
        tilt.t0 = now;
    }
    return at;
}

static float sea_now(int el)
{
    const lp_pos *p = lp_now(&G);
    if (!anim.on) return (float)lp_sea(p->variant, p->ply);
    float f = ui_ease(clampf((el - anim.fly - anim.slide - 200) / (float)RISE_MS, 0, 1));
    float a = (float)lp_sea(p->variant, p->ply - 1), b = (float)lp_sea(p->variant, p->ply);
    return a + (b - a) * f;
}

/* ---- drawing ----------------------------------------------------------------------------------------------------- */
/* a member (or a crate) d across, its feet at (x, y), turned by deg about them */
static void stand(int who, int kind, int afraid, float x, float y, float deg, float d, float alpha)
{
    int crate = who == LP_CARGO;
    SDL_Texture *t = crate ? t_crate[kind] : t_member[kind][who][afraid];
    if (!t) return;
    float a = deg * ART_PI / 180, sx = sinf(a), cx = -cosf(a), up = (LP_FOOT - 0.5f) * d, high;
    SDL_SetTextureAlphaMod(t, (Uint8)(255 * alpha));
    ui_put_rot(t, x + sx * up, y + cx * up, d, d, deg);
    if (crate) up = (0.135f + 0.015f * kind) * d, high = 0.15f * d;
    else {
        lp_belly(kind, &up, &high);
        up *= d;
        high *= d;
    }
    if (alpha > 0.6f) ui_number_rot(x + sx * up, y + cx * up, high, crate ? kind : abs(lp_weight(kind)), who == 1, deg);
}

static void on_plank(float s, float d, float up, float *x, float *y) { lp_on(&V, s, d, up, x, y); }

static float degrees(float s) { return asinf(s) * 180 / ART_PI; }

static void draw_plank(float ox, float oy, float deg)   /* its lower edge at the barrel's place on (ox, oy) */
{
    const lp_board *b = lp_board_of(V.variant);
    float a = deg * ART_PI / 180, c = cosf(a), s = sinf(a), along = ((b->n - 1) / 2.0f - b->mid) * V.pitch, up = V.thick / 2;
    ui_put_rot(t_plank, ox + c * along + s * up, oy + s * along - c * up, plank_w() + 4, V.thick + 4, deg);
    static const uint8_t INK[3] = {74, 44, 26};
    for (int i = 0; i < b->n; i++) {            /* what each place is worth */
        along = (i - b->mid) * V.pitch;
        up = 0.41f * V.thick;
        float x = ox + c * along + s * up, y = oy + s * along - c * up, h = 0.76f * V.thick;
        if (deg < 0.5f && deg > -0.5f) ui_number_ex(x, y, h, abs(i - b->mid), INK, 235, 0);
        else ui_number_rot(x, y, h, abs(i - b->mid), 0, deg);
    }
}

static void water(float y, int front)
{
    float k = lp_now(&G)->ply / (float)lp_total(V.variant);   /* darker as the evening comes */
    SDL_SetTextureColorMod(t_water, (Uint8)(255 - 40 * k), (Uint8)(255 - 90 * k), (Uint8)(255 - 60 * k));
    SDL_SetTextureAlphaMod(t_water, front ? 120 : 255);
    ui_put(t_water, V.x0, y, V.w, V.h);
}

static void surface(float y)                    /* the edge of the sea: a straight bright line, ripples only below it */
{
    float t = (ui_ms() % 1000000) / 1000.0f, u = V.pitch;
    ui_fill(V.x0, y, V.w, fmaxf(1.5f, 0.055f * u), 232, 250, 246, 235);
    for (int i = 0; i < 26; i++) {
        float ph = art_hash(i, 31), row = 0.14f + 0.9f * art_hash(i, 32), l = (0.4f + 0.9f * art_hash(i, 33)) * u;
        float x = V.x0 + fmodf(ph * V.w * 1.2f + (8 + 9 * art_hash(i, 34)) * t * u / 30, V.w + l) - l;
        float a = 0.5f + 0.5f * sinf(1.7f * t + 6 * ph);
        ui_fill(x, y + row * u, l, fmaxf(1, 0.05f * u), 226, 248, 244, (Uint8)(120 * a * (1.1f - row)));
    }
}

/* the posts at the sides: a mark for the sea after each turn, those to come lit */
static void posts(void)
{
    int n = lp_total(V.variant), ply = lp_now(&G)->ply;
    float w = 0.34f * V.pitch, top = lp_sea_y(&V, (float)lp_sea(V.variant, n)) - 0.5f * V.pitch;
    for (int side = 0; side < 2; side++) {
        float x = side ? V.x0 + V.w - 1.35f * w : V.x0 + 0.35f * w;
        ui_fill(x - 1, top - 1, w + 2, V.y0 + V.h - top, 54, 34, 24, 255);
        ui_fill(x, top, w, V.y0 + V.h - top, 178, 128, 80, 255);
        ui_fill(x, top, 0.3f * w, V.y0 + V.h - top, 214, 168, 112, 255);
        ui_fill(x - 0.12f * w, top - 0.3f * w, 1.24f * w, 0.36f * w, 54, 34, 24, 255);
        for (int k = 1; k <= n; k++) {
            float y = lp_sea_y(&V, (float)lp_sea(V.variant, k)), h = fmaxf(1.5f, 0.05f * V.pitch);
            if (k > ply) ui_fill(x, y - h / 2, w, h, 255, 250, 236, 255);
            else ui_fill(x, y - h / 2, w, h, 120, 80, 50, 255);
        }
    }
}

static void next_sea(int wet)                   /* where the sea will stand after this turn */
{
    const lp_pos *p = lp_now(&G);
    float y = lp_sea_y(&V, (float)lp_sea(p->variant, p->ply + 1)), l = 0.30f * V.pitch, h = fmaxf(2, 0.075f * V.pitch);
    float run = fmodf((ui_ms() % 100000) * 0.00035f, 1) * 2 * l;
    for (float x = V.x0 - 2 * l + run; x < V.x0 + V.w; x += 2 * l) {
        ui_fill(x - 1, y - h / 2 - 1, l + 2, h + 2, 20, 44, 62, 90);
        if (wet) ui_fill(x, y - h / 2, l, h, 255, 84, 60, 255);
        else ui_fill(x, y - h / 2, l, h, 255, 246, 214, 245);
    }
}

static void splash(float x, float y, int age, float size, int id)   /* age: ms since it fell in */
{
    if (age < 0 || age > 760) return;
    float t = age / 760.0f, u = 1.45f * V.pitch * size, a = 1 - t;
    for (int i = 0; i < 16; i++) {
        float vx = (art_hash(id * 17 + i, 41) - 0.5f) * 2.8f, vy = 2.2f + 3.0f * art_hash(id * 17 + i, 42) * (1 - 0.5f * fabsf(vx));
        float dx = vx * t * u, dy = (vy * t - 5.2f * t * t) * u, r = (0.06f + 0.11f * art_hash(i, 43)) * u * (1 - 0.5f * t);
        if (dy < -0.1f * u) continue;
        pzk_dot(x + dx, y - dy, 1.25f * r, 0, (pzk_rgba){70, 150, 176, (Uint8)(200 * a)}, 0);
        pzk_dot(x + dx, y - dy, r, 0, (pzk_rgba){236, 250, 250, (Uint8)(255 * a)}, 0);
    }
    float w = (0.5f + 2.4f * t) * u;
    ui_fill(x - w / 2, y - 0.03f * u, w, fmaxf(2, 0.05f * u * a), 255, 255, 255, (Uint8)(200 * a));
}

/* everybody overboard; el: ms since the plank let go (long ago: all afloat) */
static void draw_fall(int el, float sy)
{
    const lp_pos *p = lp_now(&G);
    const lp_board *b = lp_board_of(p->variant);
    int dir = p->lean > 0 ? 1 : -1;
    float t = (ui_ms() % 1000000) / 1000.0f, u = V.pitch, s0 = degrees(sine(p->lean));
    float tip = clampf(el / (float)TIP_MS, 0, 1), down = ui_ease(clampf((el - TIP_MS) / (float)FLOAT_MS, 0, 1));
    float deg = s0 + (dir * 57 - s0) * tip * tip * (1 - down) - s0 * down + dir * 2 * down * sinf(1.3f * t);
    float mid = ((b->n - 1) / 2.0f - b->mid) * u;   /* afloat, in the middle of the bay */
    float ox = V.px + (V.x0 + V.w / 2 - mid + dir * 0.5f * u - V.px) * down;
    float oy = V.py + (sy + 0.45f * V.thick + 0.05f * u * sinf(1.7f * t) - V.py) * down + 2.4f * u * sinf(ART_PI * down);
    /* the barrel rolls off its rock the other way, and floats too */
    float roll = clampf((el - 380) / 1000.0f, 0, 1), re = ui_ease(roll), q = 2.3f * u;
    float bx = V.px - dir * 3.3f * u * re, by = V.py + q / 2;
    by += (sy + 0.12f * q + 0.05f * u * sinf(1.5f * t + 2) - by) * roll * roll - 1.1f * u * sinf(ART_PI * roll);
    ui_put_rot(t_barrel, bx, by, q, q, -dir * 260 * re);
    draw_plank(ox, oy, deg);
    float a = deg * ART_PI / 180;
    struct { float x, y, d; int pop, ring, i; } wet[LP_PLACES];
    int nw = 0;
    for (int i = 0; i < b->n; i++) {
        if (p->who[i] == LP_FREE) continue;
        leap l = leap_of(p, i);
        int who = p->who[i], kind = p->kind[i], e = el - l.go, gull = who != LP_CARGO && kind == LP_GULL;
        float along = (i - b->mid) * u, x, y;
        if (e < 0) {                            /* still hanging on */
            stand(who, kind, 1, ox + cosf(a) * along + sinf(a) * V.thick, oy + sinf(a) * along - cosf(a) * V.thick, deg, V.tall, 1);
            continue;
        }
        float g = (s0 + (dir * 57 - s0) * (l.go / (float)TIP_MS) * (l.go / (float)TIP_MS)) * ART_PI / 180;
        float x0 = V.px + cosf(g) * along + sinf(g) * V.thick, y0 = V.py + sinf(g) * along - cosf(g) * V.thick;
        float f = clampf(e / (float)l.fly, 0, 1);
        if (gull) {                             /* it lets go, and looks on from above */
            x = x0 + (l.x - x0) * ui_ease(f);
            y = y0 + (sy - 1.75f * V.tall - y0) * ui_ease(f) + 0.07f * V.tall * sinf(3 * t + i);
            stand(who, kind, el < FALL_MS, x, y, 7 * sinf(2.2f * t + i), V.tall, 1);
            continue;
        }
        float high = (l.high ? 2.4f + 0.3f * abs(i - b->mid) + 1.6f * art_hash(i, 62) : 0.7f) * u;
        x = x0 + (l.x - x0) * f;
        y = y0 + (sy - y0) * f - 4 * high * f * (1 - f);
        if (f < 1) {
            stand(who, kind, 1, x, y, g * 180 / ART_PI + (l.high ? -dir * (260 + 300 * art_hash(i, 63)) : dir * 170) * f, V.tall, 1);
            continue;
        }
        /* under, then up again: the coat in the water */
        float up = clampf((e - l.fly - 160) / 420.0f, 0, 1), bob = 0.05f * u * sinf(2.1f * t + 1.7f * i);
        float deep = who == LP_CARGO ? 0.16f : 0.52f * (kind == LP_BEAR ? 0.44f : kind == LP_PIG ? 0.39f : 0.33f);
        y = sy + deep * V.tall + (1 - up) * 0.8f * V.tall - 0.22f * u * sinf(ART_PI * up) + bob;
        stand(who, kind, el < FALL_MS, l.x, y, 6 * sinf(1.6f * t + i), V.tall, 1);
        wet[nw].x = l.x;
        wet[nw].y = sy + bob;
        wet[nw].d = V.tall * (kind == LP_BEAR ? 0.86f : kind == LP_PIG ? 0.76f : 0.64f);
        wet[nw].pop = up > 0.7f;
        wet[nw].ring = who != LP_CARGO;
        wet[nw++].i = i;
    }
    water(sy, 1);
    surface(sy);
    for (int i = 0; i < nw; i++)
        if (wet[i].ring && wet[i].pop) ui_put_c(t_ring, wet[i].x, wet[i].y, wet[i].d, wet[i].d);
    for (int i = 0; i < b->n; i++) {
        if (p->who[i] == LP_FREE || (p->who[i] != LP_CARGO && p->kind[i] == LP_GULL)) continue;
        leap l = leap_of(p, i);
        splash(l.x, sy, el - l.go - l.fly, 0.8f + 0.11f * abs(p->who[i] == LP_CARGO ? p->kind[i] : lp_weight(p->kind[i])), i);
    }
    float end = (dir > 0 ? b->n - 0.5f - b->mid : -0.5f - b->mid) * u;
    splash(V.px + 0.75f * end, sy, el - TIP_MS + 160, 2.1f, 50);
    splash(bx, sy, el - 1250, 1.7f, 51);
}

static int doomed(const lp_pos *p)              /* the player to move has no dry move */
{
    int m[128];
    return lp_result(p) < 0 && !lp_moves(p, 1, m);
}

static void draw_crews(int el, float s)         /* those aboard */
{
    const lp_pos *p = lp_now(&G);
    const lp_board *b = lp_board_of(p->variant);
    int landing = anim.on && el < anim.fly + anim.slide, r = lp_result(p);
    int fear = (dipping() && !lp_dry(p, tried())) || (anim.on && anim.wet && el > anim.fly + anim.slide) || (!landing && doomed(p));
    int party = r >= 0 && p->wet < 0 && !landing;
    float deg = degrees(s), x, y, t = (ui_ms() % 1000000) / 1000.0f;
    if (G.ply && !landing && !party) {          /* the last one aboard: the mark behind it (at its feet alone it is
                                                 * lost on the yellow wood) */
        int m = G.move[G.ply - 1];
        on_plank(s, (float)(lp_stop(p - 1, m) - b->mid), 0.42f * V.tall, &x, &y);
        for (int i = 0; i < 2; i++) ui_mark_last_round(x, y, 1.02f * V.tall);
    }
    for (int i = 0; i < b->n; i++) {
        int who = p->who[i], kind = p->kind[i];
        if (who == LP_FREE || (landing && i == anim.to)) continue;
        float hop = 0;
        if (party && (who == r || r == 2) && who < 2) {     /* the winners jump for joy */
            on_plank(s, (float)(i - b->mid), 0.35f * V.tall, &x, &y);
            ui_mark_gold_a(x, y, 1.0f * V.tall, 0.75f);
            hop = 0.16f * V.tall * fabsf(sinf(4.6f * t + 0.8f * i));
        }
        on_plank(s, (float)(i - b->mid), hop, &x, &y);
        stand(who, kind, fear && who < 2, x, y, deg + (who < 2 && kind == LP_GULL ? 4 * sinf(2.4f * t + i) : 0), V.tall, 1);
    }
    for (int i = 0; i < b->n; i++) {            /* the skunk's neighbours of the other crew */
        int who = p->who[i];
        if ((who != 0 && who != 1) || i == b->mid || lp_worth(p, i) || (landing && i == anim.to)) continue;
        on_plank(s, (float)(i - b->mid), (0.62f + 0.03f * sinf(2.6f * t + i)) * V.tall, &x, &y);
        SDL_SetTextureAlphaMod(t_stink, 235);
        ui_put_rot(t_stink, x, y, 1.25f * V.pitch, 1.25f * V.pitch, deg);
    }
    if (landing) {                              /* the one coming aboard */
        float at = sliding(el);
        if (at < 0) return;
        on_plank(s, at - b->mid, 0, &x, &y);
        stand(anim.who, anim.kind, 0, x, y, deg + (anim.slide ? (anim.to > anim.from ? 14 : -14) : 0), V.tall, 1);
    }
}

static void draw_flight(int el, float s)        /* from its tray, or from the finger, to the plank */
{
    int mid = lp_board_of(V.variant)->mid;
    float f = clampf(el / (float)anim.fly, 0, 1), x, y, x1, y1, d = V.tall, turned = 0;
    on_plank(s, (float)(anim.from - mid), 0, &x1, &y1);
    if (anim.x < 0) on_plank(s, (float)(anim.from - mid), 0.22f * V.pitch * (1 - f * f), &x, &y);   /* let go just over it */
    else {
        float e = ui_ease(f);
        x = anim.x + (x1 - anim.x) * e;
        y = anim.y + (y1 - anim.y) * e - 2.2f * V.pitch * sinf(ART_PI * f);
        d = big + (V.tall - big) * e;
        turned = ui_upside(anim.who) ? 180 * (1 - e) : 0;
    }
    stand(anim.who, anim.kind, 0, x, y, degrees(s) * f + turned, d, 1);
}

static void rising(float x, float y, float h, int n, float a, int wet)   /* points, on a dark pill */
{
    static const uint8_t GOLD[3] = {255, 222, 116}, RED[3] = {255, 140, 120};
    SDL_SetTextureAlphaMod(t_pill, (Uint8)(225 * a));
    ui_put_c(t_pill, x, y, 2.5f * h, 1.5f * h);
    ui_number_ex(x, y, h, n, wet ? RED : GOLD, (Uint8)(255 * a), 0);
}

static int gain(const lp_pos *p, int move)      /* the points the move would add to its player's score */
{
    lp_pos q = *p;
    return lp_make(&q, move) ? lp_score(&q, p->side) - lp_score(p, p->side) : 0;
}

/* the member chosen: where it can go, or the plank leaning under it */
static void draw_choice(float s)
{
    const lp_pos *p = lp_now(&G);
    const lp_board *b = lp_board_of(p->variant);
    float x, y, deg = degrees(s), t = (ui_ms() % 1000000) / 1000.0f;
    int me = p->side;
    if (!dipping()) {
        for (int i = 0; i < b->n; i++) {
            int m = lp_move(sel.kind ? sel.kind : how.kind, i);
            if (!lp_can(p, m)) continue;
            on_plank(s, (float)(i - b->mid), 0.48f * V.pitch, &x, &y);
            int dry = lp_dry(p, m);             /* green, large; one that would tip the plank: red, small */
            float d = (dry ? 0.62f + 0.03f * sinf(4 * t) : 0.34f) * V.pitch;
            if (i == sel.place) {               /* the one that has just warned */
                d = 0.5f * V.pitch;
                ui_mark_glow(x, y, (1.5f + 0.25f * sinf(6 * t)) * V.pitch);
            }
            pzk_dot(x, y, d, 0, (pzk_rgba){255, 248, 232, 240}, 0);
            pzk_dot(x, y, 0.74f * d, 0, dry ? (pzk_rgba){34, 146, 104, 255} : (pzk_rgba){214, 50, 38, 255}, 0);
        }
        return;
    }
    int m = tried(), wet = !lp_dry(p, m), stop = lp_stop(p, m), n = gain(p, m);
    if (stop != sel.place) {                    /* the penguin: from here, along there */
        on_plank(s, (float)(sel.place - b->mid), 0, &x, &y);
        stand(me, sel.kind, 0, x, y, deg, V.tall, 0.4f);
    }
    on_plank(s, (float)(stop - b->mid), (0.22f + 0.03f * sinf(5 * t)) * V.pitch, &x, &y);
    ui_mark_gold_a(x, y - 0.35f * V.tall, 1.1f * V.tall, wet ? 0.15f : 0.6f);
    stand(me, sel.kind, wet, x, y, deg, V.tall, 1);
    if (wet) {                                  /* the end that goes under */
        int right = lp_lean(p, m) > 0;
        float e = (right ? b->n - 1 - b->mid + 0.5f : -b->mid - 0.5f), pulse = 0.75f + 0.25f * sinf(9 * t);
        on_plank(s, e, -V.thick, &x, &y);
        ui_mark_glow(x, y, 2.6f * V.pitch * pulse);
    }
    on_plank(s, (float)(stop - b->mid), V.tall + 0.75f * V.pitch, &x, &y);
    rising(clampf(x, V.x0 + V.pitch, V.x0 + V.w - V.pitch), fmaxf(y, V.y0 + 0.7f * V.pitch), 0.72f * V.pitch, n, 1, wet);
}

/* the show's pale member aboard, with its points; then the hand itself, over all */
static void draw_how(float s)
{
    const lp_pos *p = lp_now(&G);
    int m = lp_move(how.kind, how.place), mid = lp_board_of(p->variant)->mid, stop = lp_stop(p, m);
    float x, y;
    if (!how_stands()) return;
    on_plank(s, (float)(stop - mid), 0, &x, &y);
    stand(p->side, how.kind, 0, x, y, degrees(s), V.tall, 0.6f);
    on_plank(s, (float)(stop - mid), V.tall + 0.75f * V.pitch, &x, &y);
    rising(clampf(x, V.x0 + V.pitch, V.x0 + V.w - V.pitch), fmaxf(y, V.y0 + 0.7f * V.pitch), 0.72f * V.pitch, gain(p, m), 0.85f, 0);
}

static void draw_hand(float s)
{
    const lp_pos *p = lp_now(&G);
    int ms = how.ms, t0 = sel.kind ? HOP_MS : 0;
    float x, y, x1, y1, up = ui_upside(p->side) ? -1 : 1, size = 0.8f * tray[0].h;
    slot_at(p->side, how.kind, &x, &y);
    y -= up * 0.35f * big;
    on_plank(s, (float)(how.place - lp_board_of(p->variant)->mid), 0.3f * V.pitch, &x1, &y1);
    float go = sel.kind ? 1 : gh_go(ms, HOP_MS, HOP_MS + 650), in = gh_go(ms, t0, t0 + 500), out = gh_go(ms, 3000, 3400);
    float down = (t0 ? 0 : gh_go(ms, 520, 620) * (1 - gh_go(ms, 900, 1050))) + gh_go(ms, HOP_MS + 720, HOP_MS + 820) * (1 - gh_go(ms, 2500, 2650));
    float far = (1 - in + 0.6f * out) * size * up;
    gh_draw(x + (x1 - x) * go + 0.5f * far, y + (y1 - y) * go + far, size, down, in * (1 - out), up < 0 ? 180 : 0);
}

static int mine(void) { return status() == GS_PLAY && !busy() && !(ui_bot_seats() >> turn() & 1); }

static void draw_trays(int el, int crews)           /* their boards; those ashore, whose hats reach over the edge */
{
    const lp_pos *p = lp_now(&G);
    for (int q = 0; q < 2; q++) {
        int on = lp_result(p) < 0 && q == p->side && !(anim.on && el < anim.fly);
        if (!crews && !on) ui_fill(tray[q].x, tray[q].y + (q == ui_bottom() ? 0.3f * fr : 0), tray[q].w, tray[q].h - 0.3f * fr, 20, 12, 8, 84);
        for (int i = 0; crews && i < slots; i++) {
            int k = slot_kind[i];
            float x, y, up = ui_upside(q) ? -1 : 1;
            slot_at(q, k, &x, &y);
            float gx = x, gy = y - up * 0.03f * tray[q].h;
            ui_shadow_flat(gx, gy, 0.36f * big, 0.10f * big, 0.8f);
            if (!(p->hand[q] >> k & 1)) continue;
            int chosen = on && (sel.kind ? sel.kind == k : how.ms >= GH_TAP && how.ms < 4500 && how.kind == k);
            if (chosen && (dipping() || (sel.down && sel.drag))) continue;
            if (chosen) {
                y -= up * 0.05f * big;
                ui_mark_gold(x, y - up * 0.36f * big, 1.05f * big);
            }
            stand(q, k, on && !chosen && doomed(p), x, y, up < 0 ? 180 : 0, big, on ? 1 : 0.86f);
        }
    }
}

static void draw(void)
{
    make_pictures();
    ui_animate();                               /* the sea */
    show_how();
    const lp_pos *p = lp_now(&G);
    int el = elapsed();
    float lean = lean_now(el), s = sine(lean), sy = lp_sea_y(&V, sea_now(el)), t = (ui_ms() % 1000000) / 1000.0f;
    int over = p->wet >= 0 && el >= anim.fall;
    ui_put(t_board, all.x - fr, all.y - fr, all.w + 2 * fr, all.h + 2 * fr);
    draw_trays(el, 0);
    SDL_Rect clip = {(int)V.x0, (int)V.y0, (int)V.w, (int)V.h};
    SDL_RenderSetClipRect(ui.r, &clip);
    float jolt = over && anim.on ? expf(-(el - anim.fall) / 260.0f) * 0.16f * V.pitch * sinf(0.055f * (el - anim.fall)) : 0;
    ui_put(t_bay[0], V.x0, V.y0 + jolt, V.w, V.h);
    float dusk = clampf((p->ply - (anim.on ? 1 - clampf(el / 900.0f, 0, 1) : 0)) / lp_total(p->variant), 0, 1);
    SDL_SetTextureAlphaMod(t_bay[1], (Uint8)(255 * dusk));
    ui_put(t_bay[1], V.x0, V.y0 + jolt, V.w, V.h);
    float sun_y, sun_r;
    lp_sun((int)V.w, (int)V.h, shore(), dusk, &sun_y, &sun_r);
    SDL_SetTextureColorMod(t_sun, 255, (Uint8)(250 - 40 * dusk), (Uint8)(214 - 92 * dusk));
    ui_put_c(t_sun, V.x0 + SUN_X * V.w, V.y0 + sun_y + jolt, 2 * sun_r, 2 * sun_r);
    posts();
    if (p->ply * 2 >= lp_total(p->variant)) {   /* somebody waits */
        float w = V.w + 3 * V.pitch, f = fmodf(t * 0.045f, 2), go = f < 1 ? f : 2 - f, d = 1.3f * V.pitch;
        SDL_SetTextureAlphaMod(t_fin, 235);
        SDL_RendererFlip flip = f < 1 ? SDL_FLIP_NONE : SDL_FLIP_HORIZONTAL;
        SDL_FRect r = {V.x0 - 2 * V.pitch + go * w, sy - (0.62f + 0.06f * sinf(2 * t)) * d, d, d};
        SDL_RenderCopyExF(ui.r, t_fin, NULL, &r, 0, NULL, flip);
    }
    water(sy, 0);
    float q = 2.3f * V.pitch, rw = 5.4f * V.pitch, ry = V.py + 1.95f * V.pitch;
    ui_put(t_rock, V.px - rw / 2, ry, rw, V.y0 + V.h - ry + 1);
    if (over) draw_fall(anim.on ? el - anim.fall : 1 << 20, sy);
    else {
        ui_put_rot(t_barrel, V.px, V.py + q / 2, q, q, 0.6f * degrees(s));
        draw_plank(V.px, V.py, degrees(s));
        draw_crews(el, s);
        water(sy, 1);
        surface(sy);
        if (lp_result(p) < 0 && !busy()) next_sea(dipping() && !lp_dry(p, tried()));
        if (mine() && (sel.kind ? !how_stands() : how.ms >= GH_TAP && !how_stands() && how.ms < 4500)) draw_choice(s);
        if (how.ms >= 0) draw_how(s);
        int land = anim.fly + anim.slide;       /* the points of the last move go up */
        if (anim.on && !anim.wet && el >= land && el < land + 1100 && !sel.kind) {
            float x, y, f = (el - land) / 1100.0f;
            int n = lp_worth(p, anim.to);
            on_plank(s, (float)(anim.to - lp_board_of(p->variant)->mid), V.tall + (0.6f + 0.9f * f) * V.pitch, &x, &y);
            rising(clampf(x, V.x0 + V.pitch, V.x0 + V.w - V.pitch), fmaxf(y, V.y0 + 0.7f * V.pitch), 0.72f * V.pitch, n, clampf(3 * (1 - f), 0, 1), 0);
        }
    }
    SDL_RenderSetClipRect(ui.r, NULL);
    draw_trays(el, 1);
    if (anim.on && el < anim.fly) draw_flight(el, s);
    if (sel.kind && sel.down && sel.drag && !trying() && mine()) {    /* carried */
        int up = ui_upside(turn());
        stand(turn(), sel.kind, 0, sel.x, sel.y + (up ? 0.3f : -0.3f) * V.tall, up ? 180 : 0, V.tall, 1);
    }
    if (how.ms >= 0) draw_hand(s);
}

/* ---- the finger -------------------------------------------------------------------------------------------------- */
static int in_bay(float x, float y) { return x >= V.x0 && x < V.x0 + V.w && y >= V.y0 && y < V.y0 + V.h; }

/* the free place under x, or beside it: -1 none */
static int place_near(float x, float s)
{
    const lp_pos *p = lp_now(&G);
    const lp_board *b = lp_board_of(p->variant);
    float d = (x - V.px) / (V.pitch * sqrtf(1 - s * s)) + b->mid, top = 1.3f;
    int best = -1;
    for (int i = 0; i < b->n; i++)
        if (p->who[i] == LP_FREE && fabsf(d - i) < top) { top = fabsf(d - i); best = i; }
    return best;
}

static void feel(float x, float y)              /* the chosen member over the bay: which place it tries */
{
    int was = sel.place;
    sel.place = in_bay(x, y) ? place_near(x, sine(lp_now(&G)->lean)) : -1;
    if (sel.place == was) return;
    sel.sure = 0;
    lean_now(elapsed());                        /* the plank starts at once */
    if (sel.place < 0) return;
    int m = tried(), v = V.variant, wet = !lp_dry(lp_now(&G), m);
    float near = clampf(lp_dip(v, lp_lean(lp_now(&G), m)) / (float)lp_sea(v, G.ply + 1), 0, 1);
    lp_sound(LP_SND_CREAK, wet ? 0.5f : 0.08f + 0.22f * near, wet ? 0.8f : 1.5f - 0.5f * near, 0);
}

static void press(float x, float y)
{
    if (!mine()) return;
    const lp_pos *p = lp_now(&G);
    int me = p->side;
    box t = tray[me];
    sel.x = sel.x0 = x;
    sel.y = sel.y0 = y;
    if (x >= t.x && x < t.x + t.w && y >= t.y && y < t.y + t.h) {
        int i = (int)((x - t.x) / slot_w);
        if (ui_upside(me)) i = slots - 1 - i;
        int k = slot_kind[i < 0 ? 0 : i >= slots ? slots - 1 : i];
        if (!(p->hand[me] >> k & 1)) { ui_sound(SND_DENY); return; }
        sel.kind = k;
        sel.place = -1;
        sel.sure = sel.drag = 0;
        sel.down = sel.tray = 1;
        lp_sound(LP_SND_VOICE + k, 0.3f, me ? 0.92f : 1.06f, 0);
        return;
    }
    if (!in_bay(x, y)) return;
    if (!sel.kind) { ui_sound(SND_DENY); return; }
    int level = back();
    sel.down = 1;
    sel.tray = 0;
    sel.drag = 0;
    if (trying()) {                             /* a second tap on it: where it stands now, or where the dot was */
        float s = sine(lp_lean(p, tried())), fx, fy;
        on_plank(s, (float)(lp_stop(p, tried()) - lp_board_of(p->variant)->mid), 0.4f * V.tall, &fx, &fy);
        if ((!level && hypotf(x - fx, y - fy) < 1.5f * V.pitch) || place_near(x, sine(p->lean)) == sel.place) { sel.sure = 1; return; }
    }
    feel(x, y);
}

static void motion(float x, float y)
{
    if (!sel.down) return;
    if (!sel.drag && hypotf(x - sel.x0, y - sel.y0) < 0.35f * V.pitch) return;
    sel.drag = 1;
    sel.x = x;
    sel.y = y;
    feel(x, y);
}

static void release(float x, float y)
{
    if (!sel.down) return;
    motion(x, y);
    sel.down = sel.drag = 0;
    if (!trying() || !mine()) return;
    int m = tried(), dry = lp_dry(lp_now(&G), m);
    if (dry || sel.sure) {
        gh_learnt(&hint);
        play(m, 1);
    }
    else {                                      /* sure? */
        sel.warned = ui_ms();
        ui_sound(SND_CHECK);
    }
}

/* ---- the shell's pictures ---------------------------------------------------------------------------------------- */
static void bar(int player, box b)
{
    int el = elapsed();
    const lp_pos *p = lp_now(&G);
    if (p->wet >= 0 || (anim.on && el < anim.fly + anim.slide)) p = &G.pos[G.ply - 1];   /* the one who tipped it: no points */
    ui_bar_number(b, NULL, lp_score(p, player));
}

static void token(int player, int size, uint8_t *rgba) { lp_paint_token(player, size, rgba); }

/* a picture of the bay: the plank of a variant leaning by s, `who` aboard: "place kind player" in threes */
static void paint_scene(uint8_t *o, int S, const lp_view *v, float s, float sea, int dusk, const int8_t *who, int n)
{
    int m = (int)fmaxf(v->tall, 5.4f * v->pitch) + 2, pw = (int)(lp_board_of(v->variant)->n * v->pitch), ph = (int)fmaxf(3, v->thick);
    size_t most = (size_t)(pw > m ? pw : m) * (size_t)(m > S ? m : S) * 4;
    uint8_t *t = malloc(most);
    if (!t) return;
    const lp_board *b = lp_board_of(v->variant);
    float deg = asinf(s) * 180 / ART_PI, c = sqrtf(1 - s * s), sy = sea;
    lp_paint_bay(o, S, S, sy + 0.05f * S, dusk, dusk ? 0.24f : SUN_X, 1);
    uint8_t *w = malloc((size_t)S * S * 4);
    int y0 = (int)sy;
    if (w && y0 < S) {
        lp_paint_water(w, S, S);
        art_blend(o, S, S, w, S, S, 0, y0);
    }
    int rw = (int)(5.4f * v->pitch), rh = (int)(S - v->py - 1.95f * v->pitch) + 2;
    if (rh > 3) {
        if (rh > m) rh = m;
        lp_paint_rock(t, rw, rh);
        art_blend(o, S, S, t, rw, rh, (int)(v->px - rw / 2.0f), S - rh + 1);
    }
    int q = (int)(2.3f * v->pitch);
    lp_paint_barrel(t, q);
    art_blend(o, S, S, t, q, q, (int)(v->px - q / 2.0f), (int)v->py);
    lp_paint_plank(t, pw, ph, b->n);
    float along = ((b->n - 1) / 2.0f - b->mid) * v->pitch;
    art_blend_rot(o, S, S, t, pw, ph, v->px + c * along + s * ph / 2, v->py + s * along - c * ph / 2, deg);
    int d = (int)v->tall;
    for (int i = 0; i < n; i++) {
        const int8_t *a = who + 3 * i;
        float x, y;
        if (a[2] == LP_CARGO) lp_paint_crate(a[1], d, t);
        else lp_paint_member(a[1], a[2], 0, d, t);
        lp_on(v, s, (float)(a[0] - b->mid), (LP_FOOT - 0.5f) * d, &x, &y);
        art_blend_rot(o, S, S, t, d, d, x, y, deg);
    }
    if (w && y0 < S) {                          /* the sea in front, thin; its bright edge */
        for (int i = 0; i < S * S; i++) w[4 * i + 3] = 110;
        art_blend(o, S, S, w, S, S, 0, y0);
        static const uint8_t EDGE[3] = {232, 250, 246};
        art_tint_rect(o, S, S, 0, (float)y0, (float)S, y0 + fmaxf(1.2f, 0.008f * S), EDGE, 0.9f);
    }
    free(w);
    free(t);
}

static void framed(int size, uint8_t *rgba, const lp_view *v, float s, float sea, int dusk, const int8_t *who, int n)
{
    int f = (int)fmaxf(2, 0.045f * size), S = size - 2 * f;
    uint8_t *in = malloc((size_t)S * S * 4);
    art_plank(S, S, f, rgba);
    if (in) {
        lp_view w = *v;
        w.px *= S; w.py *= S; w.pitch *= S; w.thick *= S; w.tall *= S;
        paint_scene(in, S, &w, s, sea * S, dusk, who, n);
        art_blend(rgba, size, size, in, S, S, f, f);
    }
    free(in);
}

static void board_pic(int board, int crew, int size, uint8_t *rgba)     /* a whole plank, a few aboard */
{
    const lp_board *b = lp_board_of(board * LP_CREWS);
    int a = b->mid;
    float q = 0.93f / b->n;
    lp_view v = {.px = 0.5f - ((b->n - 1) / 2.0f - a) * q, .py = 0.56f, .pitch = q, .thick = 0.62f * q, .tall = 3.2f * q, .variant = board * LP_CREWS};
    const int8_t plain[] = {(int8_t)(b->n - 1), LP_CAT, 1, 0, LP_PIG, 0}, odd[] = {(int8_t)(b->n - 1), LP_PENGUIN, 1, 0, LP_SKUNK, 0};
    framed(size, rgba, &v, board == 1 ? 0.13f : board ? -0.10f : 0.07f, 0.80f, 0, crew == 1 ? odd : plain, crew < 0 ? 0 : 2);
}

static void thumb(int variant, int size, uint8_t *rgba)
{
    if (variant >= 0) { board_pic(variant / LP_CREWS, variant % LP_CREWS, size, rgba); return; }
    /* the menu's: a short plank from close, a bear too many on its end, the evening */
    lp_view v = {.px = 0.38f, .py = 0.545f, .pitch = 0.118f, .thick = 0.075f, .tall = 0.40f, .variant = 4};
    static const int8_t WHO[] = {2, LP_HEN, 0, 3, LP_CAT, 1, 5, LP_MOUSE, 0, 7, LP_PIG, 1, 9, LP_BEAR, 0};
    framed(size, rgba, &v, 0.27f, 0.735f, 1, WHO, 5);
}

static void plank_pic(int board, int size, uint8_t *rgba) { board_pic(board, -1, size, rgba); }

static void crew_pic(int crew, int size, uint8_t *rgba)     /* three of them */
{
    static const int8_t KIND[LP_CREWS][3] = {{LP_HEN, LP_BEAR, LP_MOUSE}, {LP_SKUNK, LP_GULL, LP_PENGUIN}};
    int f = (int)fmaxf(2, 0.045f * size), S = size - 2 * f, d = (int)(0.86f * S);
    uint8_t *m = malloc((size_t)d * d * 4);
    art_plank(S, S, f, rgba);
    for (int pass = 0; m && pass < 3; pass++) {     /* the middle one behind */
        int i = pass ? 2 * (pass - 1) : 1;
        lp_paint_member(KIND[crew][i], pass == 2, 0, d, m);
        art_blend(rgba, size, size, m, d, d, (int)(size * (0.5f + 0.25f * (i - 1)) - d / 2.0f), size - f - d - (i == 1 ? (int)(0.13f * S) : 0));
    }
    free(m);
}

static const game lastplank_game = {
    .id = "lastplank", .order = 88, .variants = LP_VARIANTS, .fill = 1,
    .axes = {LP_BOARDS, LP_CREWS}, .axis_pic = {plank_pic, crew_pic},
    .thumb = thumb, .token = token, .start = start, .layout = layout, .draw = draw,
    .press = press, .motion = motion, .release = release, .undo = undo, .turn = turn, .status = status,
    .bar = bar, .script = script, .busy = busy, .history = history,
};
REGISTER_GAME(lastplank_game)
