/*
 * Crokinole in RetroStone Board: the round board on the table, its rings, its pegs and the sunk hole, the ditch
 * round it where the lost discs lie, the discs sliding as the rules' physics runs them (cuetable.h). The disc slides
 * along the line in its player's quarter (drag it, or tap the line). To shoot: pull back from anywhere on the board
 * and let go, as a sling (a long pull is a strong shot), or tap where to aim and tap the power gauge; a gold mark on
 * the power shows what rolls to the middle. A push towards the board shoots that way too: backwards there is only the
 * ditch. Until a player has shot, a ghost finger shows the pull; until a shot of theirs has touched a disc of the other
 * side, the aim starts on one, and the finger pulls that way. A hand is never quite still: the aim sways a little, and the power held
 * with it; what is seen when the finger lifts is what is shot, so the moment counts too. What the shot is for glows:
 * the other side's discs, or the ring to reach when there are none; the same in red when a shot missed it, before the
 * disc is taken off. The points of both sides stand in the board's
 * corners. A round over, its discs are counted one by one. Two players, or four in teams. The rules:
 * crokinole_rules.c.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 *
 * The moves' notation (script, history, the bots): "pos:angle:power" (crokinole.h), shots separated by spaces.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "games/crokinole.h"
#include "games/cuetable_ui.h"
#include "games/ghosthand.h"
#include "games/pzkit.h"
#include "shell.h"

#define OUT (2 * CRK_OUTER + 1)                 /* the board across, units */
#define PULL_FULL 40.0f                         /* a pull this long: full power */
#define PULL_LEAST 0.07f                        /* shorter: no shot */
#define INTRO_MS 750                            /* a bot's shot: the disc set, its aim seen */
#define FOUL_MS 760                             /* a disc lost by the rules: crossed out, what it had to touch in red */
#define GONE_MS (FOUL_MS + 380)                 /* ... then it goes to the ditch */
#define POP_MS 900                              /* the points of a shot, rising from its disc */
#define HINT_ALL 3400                           /* the glove's pull (ghosthand.h), again and again */
#define HINT_PULL 15.0f                         /* how far it pulls, units */
#define HINT_UP 1900                            /* it lets go */
#define TWENTY_MS 800                           /* a disc in the hole: its gold */
#define HOLD_MS 1100                            /* the round counted, looked at */
#define SWEEP_MS 350
#define FALL_MS 230

static crk_game G;
static cue_table T;
static cue_view V;
static cue_gauge Gg;
static cue_replay R;
static SDL_Texture *t_board, *t_disc[2], *t_small[3], *t_ring;
static int made_s = -1, made_small = -1;

enum { F_NONE, F_TAP, F_PULL, F_GAUGE, F_SLIDE, F_PENDING };
#define TRAIL 8
#define AIM 50.0f                               /* how far the aim is drawn, units */
static struct {
    int mode;
    float ang, power, pull;
    float tx, ty;                               /* the point aimed at (the board's): kept as the disc slides */
    int pos;                                    /* the disc's place along the line (-1000..1000) */
    int touch;                                  /* the aim was set on a disc of the other side (`touching`) */
    float x0, y0;
    int moved;
    struct { Uint32 t; float ang, pull; } was[TRAIL];   /* the pull a moment ago: a finger slips as it lifts */
    int nwas;
    Uint32 t0;                                  /* the turn's beginning, on the play clock (the hand's sway) */
} A;
static struct { int on; Uint32 t0; int pos, ang, pow, from; } intro;
/* the last shot as it is shown, by the clock: it runs, the lost discs go, the hole's gold, the round's count */
static struct {
    int on;
    Uint32 t0;
    int run, gone, count, step, n, all;         /* ms: when each ends (count: when it begins); a disc's in the count */
    int round;                                  /* it ended a round */
    int order[CUE_MAX];                         /* the discs in the order they are counted */
    int ticked;                                 /* sounds made in the count */
    uint32_t rail;                              /* the pegs' knocks heard */
    int chimed;
} S;

static struct { int on; float x, y; int n; Uint32 t0; } pop;   /* the points a person's shot has just made */

/* the glove's shows: the pull before a person's first shot; the same towards a disc of the other side, once there is one,
 * until a shot has touched one */
static ghost_hand hint = {.key = "crokinole/pull"}, touching = {.key = "crokinole/touch"};
static int lesson;                              /* the aim starts on a disc of the other side: from start() until one is touched */

static const crk_pos *P(void) { return crk_now(&G); }

/* ---- the board's picture (the same seen from either side) -------------------------------------------------------- */
static float band(float d, float r, float half, float px)   /* 1 on a line at radius r, smoothed over a pixel */
{
    return clampf((half - fabsf(d - r)) / px + 0.5f, 0, 1);
}

/* n x n pixels, s a unit: pale rings of maple and cherry inked round, the pegs, the hole, the ditch, the walnut rim */
static void paint_board(float s, int n, uint8_t *o)
{
    art_plank(n - 4, n - 4, 2, o);
    static const float FIELD[3][3] = {{0.95f, 0.70f, 0.50f}, {1.10f, 1.06f, 1.00f}, {1.05f, 0.95f, 0.82f}};
    static const float DARK[3] = {0.40f, 0.29f, 0.23f}, RIM[3] = {0.62f, 0.43f, 0.32f};
    static const uint8_t steel[3] = {206, 164, 92};
    float c = n / 2.0f, px = 1 / s, lw = fmaxf(0.24f, 0.6f * px);
    for (int y = 0; y < n; y++)
        for (int x = 0; x < n; x++) {
            uint8_t *p = o + 4 * ((size_t)y * n + x);
            if (x < 2 || y < 2 || x >= n - 2 || y >= n - 2) { memset(p, 0, 4); continue; }
            float dx = (x + 0.5f - c) / s, dy = (y + 0.5f - c) / s, d = hypotf(dx, dy);
            float lit = d > 0.01f ? -(dx + dy) / (1.4142f * d) : 0;   /* 1 towards the light (the upper left) */
            float v[3];
            if (d <= CRK_EDGE) {
                const float *a = FIELD[d < CRK_RING15 ? 0 : d < CRK_RING10 ? 1 : 2];
                float gloss = 1.02f - 0.0011f * (dx + dy);
                for (int i = 0; i < 3; i++) v[i] = fminf(255, (p[i] * 0.9f + 30) * a[i]) * gloss;
                float ink = 0.85f * fmaxf(fmaxf(band(d, CRK_RING15, lw, px), band(d, CRK_RING10, lw, px)),
                                          band(d, CRK_LINE, lw, px));
                if (d > CRK_RING10 && d < CRK_LINE)   /* the quarters */
                    ink = fmaxf(ink, 0.7f * clampf((0.8f * lw - fabsf(fabsf(dx) - fabsf(dy)) * 0.7071f) / px + 0.5f, 0, 1));
                for (int i = 0; i < 3; i++) v[i] += (ART_INK[i] * 0.8f - v[i]) * ink;
                float e = clampf(1 - (CRK_EDGE - d) / 0.7f, 0, 1);   /* the edge, rounded */
                for (int i = 0; i < 3; i++) v[i] *= 1 + 0.28f * lit * e;
            } else if (d <= CRK_RIM) {          /* the ditch, in the shadow of what stands towards the light */
                float in = clampf(1 - (d - CRK_EDGE) / 2.4f, 0, 1), out = clampf(1 - (CRK_RIM - d) / 2.8f, 0, 1);
                float k = 1 - 0.45f * in * clampf(0.35f - lit, 0, 1) - 0.5f * out * clampf(0.35f + lit, 0, 1) - 0.18f * in;
                for (int i = 0; i < 3; i++) v[i] = p[i] * DARK[i] * k;
            } else {                            /* the rim, a rounded bar */
                float t = clampf((d - (CRK_RIM + CRK_OUTER) / 2) / ((CRK_OUTER - CRK_RIM) / 2), -1, 1);
                float k = 1 + 0.42f * lit * t * fabsf(t) + 0.12f * (1 - t * t);
                for (int i = 0; i < 3; i++) v[i] = p[i] * RIM[i] * k;
            }
            for (int i = 0; i < 3; i++) p[i] = (uint8_t)clampf(v[i], 0, 255);
            p[3] = (uint8_t)(255 * clampf((CRK_OUTER - d) / px + 0.5f, 0, 1));
        }
    float r = CRK_HOLE_R * s;                   /* the hole, sunk, a brass ring round it */
    int h = (int)(1.5f * r + 3);
    for (int y = (int)c - h; y <= (int)c + h; y++)
        for (int x = (int)c - h; x <= (int)c + h; x++) {
            if (x < 0 || y < 0 || x >= n || y >= n) continue;
            float dx = x + 0.5f - c, dy = y + 0.5f - c, d = hypotf(dx, dy) / s;
            uint8_t *p = o + 4 * ((size_t)y * n + x);
            pzk_over(p, steel, 0.85f * band(d, CRK_HOLE_R + 0.32f, 0.3f, px));
            float k = art_recess(dx, dy, r, 0.12f * r, 0.36f, 0.2f, 0.25f);
            for (int i = 0; i < 3; i++) p[i] = (uint8_t)clampf(p[i] * k, 0, 255);
        }
    static const uint8_t shade[3] = {40, 24, 14};
    cue_table t;
    crk_table(&t);
    for (int k = 0; k < t.nposts; k++) {
        float x = c + (t.post_x[k] - CRK_MID) * s, y = c + (t.post_y[k] - CRK_MID) * s, q = CRK_PEG_R * s;
        for (int j = 3; j > 0; j--) pzk_ball(o, n, n, x + 0.22f * j * q, y + 0.3f * j * q, q, shade, 0.22f, 0);
        pzk_ball(o, n, n, x, y, q, steel, 1, 0.55f);
        pzk_ball(o, n, n, x - 0.1f * q, y - 0.1f * q, 0.55f * q, steel, 1, 0.9f);
    }
}

static void paint_disc(int team, int d, uint8_t *o) { art_counter(COUNTER_DISC, team, d, o); }

/* the hole for the bars: its brass ring, its dark */
static void paint_hole(int d, uint8_t *o)
{
    static const uint8_t brass[3] = {222, 178, 96}, dark[3] = {46, 28, 18};
    memset(o, 0, (size_t)d * d * 4);
    pzk_ball(o, d, d, d / 2.0f, d / 2.0f, 0.46f * d, brass, 1, 0.3f);
    pzk_ball(o, d, d, d / 2.0f, d / 2.0f, 0.34f * d, dark, 1, 0);
}

/* ---- the game ---------------------------------------------------------------------------------------------------- */
static int side_now(void) { return crk_side(P(), P()->turn); }

/* the hand's sway now: added to the aim (radians), and to the power (a part of it). Slow enough to choose the moment,
 * wide enough that one has to: blindly, the open hole takes about half the shots, at a well chosen moment most. Each
 * turn begins elsewhere in it, so that no rhythm can be learnt by heart */
static float sway(float *power)
{
    float s = (float)(ui_play_ms() - A.t0) / 1000, in = 1 - expf(-6 * s), t = s + 1.7f * (float)G.ply;
    *power = in * (0.06f * sinf(2.9f * t) + 0.04f * sinf(6.7f * t + 1));
    return in * (2.1f * sinf(2.1f * t) + 1.1f * sinf(5.3f * t + 2)) * CUE_PI / 180;
}

static void aim_at(float x, float y)            /* the disc turned to a point of the board */
{
    float sx, sy;
    crk_spot(P(), P()->turn, A.pos, &sx, &sy);
    A.tx = x;
    A.ty = y;
    if (hypotf(x - sx, y - sy) > 0.5f) A.ang = atan2f(y - sy, x - sx);
}

static void aim_default(void)
{
    const crk_pos *p = P();
    float x, y, d, best = 1e9f;
    int team = crk_team(p, p->turn);
    A.pos = crk_free_pos(p, p->turn, 0);
    A.touch = 0;
    aim_at(CRK_MID, CRK_MID);
    if (!lesson || ui_bot_seats() >> p->turn & 1) return;
    crk_spot(p, p->turn, A.pos, &x, &y);
    for (int i = 1; i < p->w.n; i++) {          /* the lesson: the nearest one with nothing before it */
        const cue_ball *b = &p->w.b[i];
        float dx = b->x - x, dy = b->y - y, l = hypotf(dx, dy);
        if (p->team[i] == team || b->down != CRK_ON || l < 0.5f || l >= best) continue;
        if (crk_ray(&p->w, x, y, dx / l, dy / l, &d) != i) continue;
        best = l;
        A.touch = 1;
        aim_at(b->x, b->y);
    }
}

static void calm(void)
{
    R.on = intro.on = S.on = pop.on = 0;
    A.mode = F_NONE;
    A.t0 = ui_play_ms();
    aim_default();
}

/* Was the lesson on as this game began? Kept beside the hand's byte: a game in progress is played again from its taps,
 * and a tap on the gauge shoots where the aim started, whatever has been learnt since. */
#define LESSON_KEY "crokinole/lesson"
static void lesson_start(void)
{
    uint8_t b = 0;
    if (ui_replaying()) ui_save_get(LESSON_KEY, &b, 1);
    else {
        b = !gh_known(&touching);
        ui_save_set(LESSON_KEY, &b, 1);
    }
    lesson = b == 1;
}

static void start(int v)
{
    lesson_start();
    crk_table(&T);
    crk_game_new(&G, v, ui.players == 4 ? 4 : 2);
    A.power = 0.44f;
    calm();
}

static int turn(void) { return P()->turn; }

static int status(void)
{
    int s = P()->status;
    return s == CRK_WIN0 ? GS_WIN0 : s == CRK_WIN1 ? GS_WIN1 : s == CRK_DRAW ? GS_DRAW : GS_PLAY;
}

static unsigned winners(void)
{
    int s = P()->status, n = P()->players;
    if (s == CRK_PLAY) return 0;
    if (s == CRK_DRAW) return (1u << n) - 1;
    return n == 4 ? (s == CRK_WIN1 ? 0xAu : 0x5u) : 1u << (s == CRK_WIN1);
}

static void home(int player, float *fx, float *fy)
{
    if (P()->players != 4) { *fx = 0.5f; *fy = player ? 0 : 1; return; }
    static const float H[4][2] = {{0.3f, 1}, {1, 0.6f}, {0.7f, 0}, {0, 0.4f}};
    *fx = H[player & 3][0];
    *fy = H[player & 3][1];
}

static int shown(void)                          /* ms since the shot shown began; -1: at rest */
{
    if (!S.on) return -1;
    int ms = (int)(ui_ms() - S.t0);
    return ms < 0 ? 0 : ms < S.all ? ms : -1;
}

static int busy(void) { return intro.on || shown() >= 0; }

/* the position the last shot left, its round's discs still there */
static const crk_pos *after(void) { return S.round ? &G.end : P(); }

/* the shot rolled off the board by itself, and past the discs it had to touch */
static int astray(const crk_pos *a) { return !a->gone && a->foul == CRK_MISSED; }

/* what the shot just played (its steps) takes to be shown */
static void plan(const cue_events *e, int round)
{
    memset(&S, 0, sizeof S);
    S.on = 1;
    S.t0 = ui_ms();
    S.round = round;
    const crk_pos *a = after();
    int in = 0;
    for (int k = 0; k < e->npot; k++) {         /* a disc in the hole, and there to stay */
        int i = e->pot[k] ? e->pot[k] : a->w.n - 1;
        in |= a->w.b[i].down == CRK_TWENTY;
    }
    S.run = e->steps * 1000 / CUE_HZ + 60;
    if (e->npot) S.run += FALL_MS;
    S.gone = S.run + (a->gone ? GONE_MS : astray(a) ? FOUL_MS : 0) + (in ? TWENTY_MS : 0);
    S.count = S.all = S.gone;
    if (!round) return;
    S.count += 250;
    for (int w = 5; w <= 20; w += 5)            /* the fives first, the twenties last */
        for (int i = 1; i < a->w.n; i++)
            if (crk_worth(&a->w.b[i]) == w) S.order[S.n++] = i;
    S.step = S.n ? (int)clampf(2800.0f / (float)S.n, 110, 260) : 0;
    S.all = S.count + S.n * S.step + HOLD_MS + (P()->status == CRK_PLAY ? SWEEP_MS : 0);
}

static int shoot(int pos, int ang, int pow, int animate)
{
    cue_world w;
    cue_events e;
    int round = P()->round, person = !(ui_bot_seats() >> P()->turn & 1);
    if (!crk_ready(P(), pos, ang, pow, &w) || !crk_play(&G, pos, ang, pow, &e)) return 0;
    calm();
    if (animate) {
        plan(&e, P()->round != round);
        cue_replay_start(&R, &T, &w);
        ui_sound(SND_MOVE);
        const crk_pos *a = after();
        const cue_ball *b = &a->w.b[a->w.n - 1];
        if (a->gone || astray(a)) ui_sound_later(SND_DENY, S.run + 60);   /* taken off: a low buzz */
        else if (person && !S.round && b->down == CRK_ON) {
            pop.on = 1;                         /* it stays: its points (the hole and a round's end show their own) */
            pop.x = b->x;
            pop.y = b->y;
            pop.n = crk_worth(b);
            pop.t0 = S.t0 + (Uint32)S.run;
            ui_sound_later(SND_CHECK, S.run + 60);
        }
    }
    return 1;
}

static int undo(void)
{
    if (!crk_undo(&G)) return 0;
    calm();
    return 1;
}

static int script(const char *s)
{
    while (*s) {
        while (*s == ' ') s++;
        if (!*s) break;
        int pos, ang, pow, n;
        if (!crk_parse(s, &pos, &ang, &pow, &n) || !shoot(pos, ang, pow, 0)) return 0;
        s += n;
    }
    return 1;
}

static int history(int i, char *move, int cap)
{
    if (move && cap > 0 && i >= 0 && i < G.ply)
        snprintf(move, (size_t)cap, "%d:%d:%d", G.shot[i][0], G.shot[i][1], G.shot[i][2]);
    return G.ply;
}

const crk_game *crokinole_live(void) { return &G; }

int crokinole_show(const char *move)
{
    int pos, ang, pow, n;
    cue_world w;
    if (busy() || !crk_parse(move, &pos, &ang, &pow, &n) || !crk_ready(P(), pos, ang, pow, &w)) return 0;
    intro.on = 1;
    intro.t0 = ui_ms();
    intro.pos = pos;
    intro.ang = ang;
    intro.pow = pow;
    intro.from = A.pos;
    A.mode = F_NONE;
    return 1;
}

static void intro_tick(void)
{
    if (!intro.on) return;
    ui_animate();
    if (ui_ms() - intro.t0 < INTRO_MS) return;
    Uint32 t = intro.t0 + INTRO_MS;
    intro.on = 0;
    if (shoot(intro.pos, intro.ang, intro.pow, 1)) R.t0 = S.t0 = t;   /* on time */
}

/* ---- the pictures ------------------------------------------------------------------------------------------------ */
static void layout(box b)
{
    cue_view v = {.tw = CRK_SIZE, .th = CRK_SIZE};
    cue_fit(b, OUT, OUT, 0, ui.flipped ? 2 : 0, &v, &Gg);
    V = v;
    float side = OUT * V.s;
    ui_board_used(V.cx - side / 2, V.cy - side / 2, side, side);
    ui_board_used(Gg.gauge.x, Gg.gauge.y, Gg.gauge.w, Gg.gauge.h);
    if (made_s == (int)(V.s * 8)) return;
    made_s = (int)(V.s * 8);
    int n = (int)lroundf(side), d = (int)ceilf(2 * CRK_R * V.s);
    paint_board(V.s, n, ui_buf(n, n));
    ui_free(&t_board);
    t_board = ui_tex(n, n, ui_buf(n, n));
    for (int k = 0; k < 2; k++) {
        ui_free(&t_disc[k]);
        paint_disc(k, d, ui_buf(d, d));
        t_disc[k] = ui_tex(d, d, ui_buf(d, d));
    }
    static const uint8_t white[3] = {255, 255, 255};
    int q = (int)(2 * (CRK_RING15 + 0.9f) * V.s);
    art_ring(q, (CRK_RING15 - 0.9f) / (CRK_RING15 + 0.9f), white, 1, ui_buf(q, q));
    ui_free(&t_ring);
    t_ring = ui_tex(q, q, ui_buf(q, q));
}

/* a disc at a point of the board, k of its size, faded, shaded (1: as it is; less: in the ditch, in the hole) */
static void disc_at(int team, float x, float y, float k, float alpha, float shade)
{
    float sx, sy, d = 2 * CRK_R * V.s * k;
    if (alpha <= 0.01f) return;
    cue_to_screen(&V, x, y, &sx, &sy);
    SDL_Texture *t = t_disc[team];
    ui_shadow_flat(sx, sy, d, d, 0.9f * alpha * shade);
    Uint8 c = (Uint8)(255 * shade);
    SDL_SetTextureColorMod(t, c, c, c);
    SDL_SetTextureAlphaMod(t, (Uint8)(255 * alpha));
    ui_put_c(t, sx, sy, d, d);
    SDL_SetTextureColorMod(t, 255, 255, 255);
    SDL_SetTextureAlphaMod(t, 255);
}

#define IN_DITCH 0.62f

static void rest_disc(const crk_pos *p, int i, float alpha)
{
    const cue_ball *b = &p->w.b[i];
    if (b->down == CRK_ON) disc_at(p->team[i], b->x, b->y, 1, alpha, 1);
    else if (b->down == CRK_OUT) disc_at(p->team[i], b->x, b->y, 0.96f, alpha, IN_DITCH);
}

static float mix(float a, float b, float f) { return a + (b - a) * f; }

static void glow_at(float x, float y, float d, float a, int red)
{
    float sx, sy;
    cue_to_screen(&V, x, y, &sx, &sy);
    if (red) ui_mark_glow(sx, sy, d * V.s);
    else ui_mark_gold_a(sx, sy, d * V.s, a);
}

static int bots_turn(void) { return ui_bot_seats() >> P()->turn & 1; }

/* points won, rising from a place of the board */
static void points_at(float x, float y, int n, int since, float h)
{
    if (since < 0 || since > 900) return;
    float f = since / 900.0f, sx, sy;
    cue_to_screen(&V, x, y, &sx, &sy);
    sy -= (1.5f + 3.5f * ui_ease(f)) * V.s;
    h *= V.s * (0.6f + 0.4f * clampf(f * 6, 0, 1));
    float w = ui_number_w(n, h) + 0.9f * h;
    uint8_t a = (uint8_t)(255 * clampf((1 - f) * 3, 0, 1));
    pzk_line(sx - w / 2, sy, sx + w / 2, sy, 1.5f * h, 0, (pzk_rgba){52, 32, 20, (Uint8)(a * 0.88f)}, 0);
    pzk_dot(sx - w / 2, sy, 1.5f * h, 0, (pzk_rgba){52, 32, 20, (Uint8)(a * 0.88f)}, 0);
    pzk_dot(sx + w / 2, sy, 1.5f * h, 0, (pzk_rgba){52, 32, 20, (Uint8)(a * 0.88f)}, 0);
    static const uint8_t gold[3] = {255, 214, 110};
    pzk_rgba g = {gold[0], gold[1], gold[2], a};   /* a plus, then the number */
    float q = 0.24f * h, x0 = sx - w / 2 + 0.2f * h;
    pzk_line(x0 - q, sy, x0 + q, sy, 0.13f * h, 0, g, 0);
    pzk_line(x0, sy - q, x0, sy + q, 0.13f * h, 0, g, 0);
    ui_number_ex(sx + 0.38f * h, sy, h, n, gold, a, 0);
}

/* a ring round a disc (d: units across), dark under its colour: it shows on the pale wood */
static void ring_at(float x, float y, float d, int red, float a)
{
    float sx, sy;
    SDL_Texture *t = cue_ring_tex();
    cue_to_screen(&V, x, y, &sx, &sy);
    for (int k = 0; k < 2; k++) {
        float q = (d + (k ? 0 : 0.7f)) * V.s;
        if (k) SDL_SetTextureColorMod(t, red ? 226 : 255, red ? 40 : 214, red ? 30 : 60);
        else SDL_SetTextureColorMod(t, 70, 34, 12);
        SDL_SetTextureAlphaMod(t, (Uint8)(255 * clampf(k ? a : 0.7f * a, 0, 1)));
        ui_put_c(t, sx, sy, q, q);
    }
    SDL_SetTextureColorMod(t, 255, 255, 255);
}

/* why the last shot's discs are taken off, f 0..1: what it had to touch, or the ring it had to reach, in red */
static void draw_foul(const crk_pos *a, float f)
{
    int team = a->team[a->w.n - 1];
    float k = clampf(8 * f, 0, 1) * clampf(6 * (1 - f), 0, 1), beat = 0.5f + 0.5f * cosf(4 * CUE_PI * f);
    if (a->foul == CRK_MISSED) {
        for (int i = 1; i < a->w.n - 1; i++)
            if (a->team[i] != team && a->w.b[i].down == CRK_ON)
                ring_at(a->w.b[i].x, a->w.b[i].y, (3.2f + 0.9f * beat) * CRK_R, 1, k);
    } else if (a->foul == CRK_SHORT) {
        float d = 2 * (CRK_RING15 + 0.9f) * V.s;
        SDL_SetTextureColorMod(t_ring, 226, 40, 30);
        SDL_SetTextureAlphaMod(t_ring, (Uint8)(255 * k * (0.55f + 0.45f * beat)));
        ui_put_c(t_ring, V.cx, V.cy, d, d);
    }
}

static void cross_at(float x, float y, float a) /* a disc crossed out */
{
    float sx, sy, q = 0.62f * CRK_R * V.s, w = fmaxf(2, 0.42f * CRK_R * V.s);
    cue_to_screen(&V, x, y, &sx, &sy);
    for (int k = 0; k < 2; k++) {
        pzk_rgba c = k ? (pzk_rgba){214, 34, 26, (Uint8)(255 * a)} : (pzk_rgba){255, 246, 230, (Uint8)(255 * a)};
        float l = w * (k ? 1 : 1.7f);
        pzk_line(sx - q, sy - q, sx + q, sy + q, l, 0, c, 0);
        pzk_line(sx - q, sy + q, sx + q, sy - q, l, 0, c, 0);
    }
}

/* the shot shown, ms after it was struck */
static void draw_shot(int ms)
{
    const crk_pos *a = after();
    int last = a->w.n - 1, sweep = S.round && P()->status == CRK_PLAY;
    float alpha = sweep ? clampf((S.all - ms) / (float)SWEEP_MS, 0, 1) : 1;
    int counting = S.round && ms >= S.count;
    if ((a->gone || astray(a)) && ms > S.run && ms < S.run + FOUL_MS) draw_foul(a, (ms - S.run) / (float)FOUL_MS);
    for (int pass = 0; pass < 2; pass++)        /* the ditch, then the board */
        for (int i = 1; i <= last; i++) {
            int src = i == last ? 0 : i, team = a->team[i];
            const cue_ball *b = &R.w.b[src], *z = &a->w.b[i];
            int lost = a->gone >> i & 1;
            float x = b->x, y = b->y, k = 1, shade = 1;
            if (b->down < 0) { if (!pass) continue; }
            else if (!R.fell[src]) {            /* there before this shot */
                if (!pass) rest_disc(a, i, alpha);
                continue;
            } else {
                float f = clampf((float)((int)(ui_ms() - R.fell[src])) / FALL_MS, 0, 1);
                if (b->down == CRK_TWENTY) {    /* down in the hole */
                    if (!pass) continue;
                    x = mix(R.fx[src], CRK_MID, ui_ease(f));
                    y = mix(R.fy[src], CRK_MID, ui_ease(f));
                    k = 1 - 0.07f * f;
                    shade = 1 - 0.18f * f;
                    if (!lost) alpha *= clampf((S.gone - ms) / 250.0f, 0, 1);
                } else {
                    if (pass) continue;
                    x = mix(R.fx[src], z->x, f);
                    y = mix(R.fy[src], z->y, f);
                    k = 1 - 0.04f * f;
                    shade = mix(1, IN_DITCH, f);
                }
            }
            float g = ms - S.run, crossed = 0;
            if (lost && g > 0) {                /* lost by the rules: red, then into the ditch */
                float f = ui_ease(clampf((g - FOUL_MS) / (GONE_MS - FOUL_MS), 0, 1));
                crossed = 1 - f;
                if (f < 0.5f) glow_at(x, y, 4.4f * CRK_R, 1, 1);
                x = mix(x, z->x, f);
                y = mix(y, z->y, f);
                k = mix(k, 0.96f, f);
                shade = mix(shade, IN_DITCH, f);
            }
            if (counting && b->down < 0 && !lost)
                for (int j = 0; j < S.n; j++)
                    if (S.order[j] == i && ms >= S.count + j * S.step) glow_at(x, y, 4 * CRK_R, 0.9f * alpha, 0);
            disc_at(team, x, y, k, b->down == CRK_TWENTY || sweep ? alpha : 1, shade);
            if (crossed > 0) cross_at(x, y, crossed);
            if (b->down == CRK_TWENTY) alpha = sweep ? clampf((S.all - ms) / (float)SWEEP_MS, 0, 1) : 1;
        }
    for (int i = 1; i <= last; i++) {           /* the hole's gold, its points */
        int src = i == last ? 0 : i;
        if (R.w.b[src].down != CRK_TWENTY || !R.fell[src] || a->gone >> i & 1) continue;
        int t = (int)(ui_ms() - R.fell[src]) - FALL_MS / 2;
        if (t < 0) continue;
        if (!S.chimed) {
            S.chimed = 1;
            ui_sound(SND_DROP);
            ui_sound_later(SND_CHECK, 90);
        }
        float f = clampf(t / 800.0f, 0, 1), sx, sy;
        cue_to_screen(&V, CRK_MID, CRK_MID, &sx, &sy);
        ui_mark_gold_a(sx, sy, (8 + 12 * f) * V.s, 1 - f);
        SDL_Texture *r = cue_ring_tex();
        for (int j = 0; j < 2; j++) {
            float q = clampf(f * 1.5f - 0.3f * j, 0, 1);
            if (q <= 0 || q >= 1) continue;
            SDL_SetTextureColorMod(r, 255, 206, 96);
            SDL_SetTextureAlphaMod(r, (Uint8)(230 * (1 - q)));
            ui_put_c(r, sx, sy, (6 + 24 * ui_ease(q)) * V.s, (6 + 24 * ui_ease(q)) * V.s);
        }
        SDL_SetTextureColorMod(r, 255, 255, 255);
        if (!counting) points_at(CRK_MID, CRK_MID, 20, t, 6);
    }
    if (counting) {
        int lit = S.step ? (ms - S.count) / S.step + 1 : 0;
        if (lit > S.n) lit = S.n;
        for (; S.ticked < lit; S.ticked++) ui_sound_soft(crk_worth(&a->w.b[S.order[S.ticked]]) == 20 ? SND_CHECK : SND_PLACE, 0.6f);
        for (int j = 0; j < lit; j++) {
            const cue_ball *b = &a->w.b[S.order[j]];
            int in = b->down == CRK_TWENTY, who = a->team[S.order[j]];
            if (in && j + 1 < lit && a->team[S.order[j + 1]] == who) continue;   /* (the same side's next one over it) */
            points_at(in ? CRK_MID + (who ? 8 : -8) : b->x, in ? CRK_MID : b->y, crk_worth(b),
                      ms - S.count - j * S.step, 3.6f);
        }
    }
}

/* a side's points as they are shown now: as the shot found them, then counted again disc by disc at a round's end */
static int score_shown(int team, int ms)
{
    if (ms < 0) return crk_score(P(), team);
    const crk_pos *b = &G.pos[G.ply - 1], *a = after();
    if (ms < S.run) return crk_score(b, team);
    if (!S.round || ms < S.count) return a->total[team] + crk_points(a, team);
    int n = b->total[team];
    for (int j = 0; j < S.n && ms >= S.count + j * S.step; j++)
        if (a->team[S.order[j]] == team) n += crk_worth(&a->w.b[S.order[j]]);
    return n;
}

/* the points in the corners beside the board, each near its side (a disc, the number), and the rounds as dots */
static void draw_corners(int ms)
{
    const crk_pos *p = P();
    int light = ui_table_ink()[0] > 128;
    for (int t = 0; t < 2; t++) {
        int top = (t == 1) != (ui.flipped != 0), turn = p->players == 2 && ui_upside(t), v = score_shown(t, ms);
        float s = V.s, h = 6.4f * s, w = ui_number_w(v, h), d = 5.4f * s, q = 0.9f * s;
        float cx = V.cx - 51 * s + d / 2, cy = V.cy + 47.4f * s;
        float nx = cx + d / 2 + q + w / 2;
        if (top) {                              /* the other side's, seen from there */
            cy = 2 * V.cy - cy;
            cx = 2 * V.cx - cx;
            nx = 2 * V.cx - nx;
        }
        ui_put_c(t_disc[t], cx, cy, d, d);
        ui_number_rot(nx, cy, h, v, light, turn ? 180 : 0);
    }
    int round = p->status == CRK_PLAY && !(S.round && ms >= 0) ? p->round : p->round - 1;
    const uint8_t *ink = ui_table_ink();
    for (int k = 0; k < p->rounds; k++) {       /* the rounds: played, this one in gold, to come */
        float x = V.cx + (49 - 3.4f * (p->rounds - 1 - k)) * V.s, y = V.cy + 48.4f * V.s, d = 1.9f * V.s;
        if (k == round) {
            pzk_dot(x, y, 1.5f * d, 0, (pzk_rgba){120, 78, 20, 255}, 0);
            pzk_dot(x, y, 1.2f * d, 0, (pzk_rgba){240, 192, 88, 255}, 0);
        } else pzk_dot(x, y, d, 0, (pzk_rgba){ink[0], ink[1], ink[2], k < round ? 210 : 70}, 0);
    }
}

/* the rings' points, printed on the board on either side */
static void draw_print(void)
{
    static const struct { float r; int n; } W[3] = {{8.4f, 15}, {20, 10}, {33.4f, 5}};
    static const uint8_t ink[3] = {70, 44, 28};
    for (int k = 0; k < 3; k++) {
        float h = 3.3f * V.s, sx = V.cx - W[k].r * V.s;
        if (ui.f2f) {
            ui_number(V.cx + W[k].r * V.s, V.cy, h, W[k].n, 0);
            ui_number_rot(sx, V.cy, h, W[k].n, 0, 180);
            continue;
        }
        ui_number_ex(V.cx + W[k].r * V.s, V.cy, h, W[k].n, ink, 150, 0);
        ui_number_ex(sx, V.cy, h, W[k].n, ink, 150, 0);
    }
}

/* what a shot is for, breathing: the other side's discs, or the line to reach when there is none */
static void draw_goal(const crk_pos *p)
{
    float beat = 0.5f + 0.5f * sinf(ui_ms() / 330.0f);
    int team = crk_team(p, p->turn);
    if (crk_on(p, !team)) {
        for (int i = 1; i < p->w.n; i++)
            if (p->team[i] != team && p->w.b[i].down == CRK_ON) {
                glow_at(p->w.b[i].x, p->w.b[i].y, 4.2f * CRK_R, 0.35f + 0.4f * beat, 0);
                ring_at(p->w.b[i].x, p->w.b[i].y, (2.9f + 0.6f * beat) * CRK_R, 0, 0.75f + 0.25f * beat);
            }
        return;
    }
    float d = 2 * (CRK_RING15 + 0.9f) * V.s;
    SDL_SetTextureColorMod(t_ring, 255, 200, 70);
    SDL_SetTextureAlphaMod(t_ring, (Uint8)(70 + 110 * beat));
    ui_put_c(t_ring, V.cx, V.cy, d, d);
    glow_at(CRK_MID, CRK_MID, 9, 0.3f + 0.4f * beat, 0);
}

/* the power round the disc: beads from ivory to red, the gold one what rolls to the middle */
static void draw_power(float sx, float sy, float ang, float power)
{
    enum { BEADS = 33 };
    float r = 5.6f * V.s, mid = crk_power_for(43) / 1000.0f, a0 = ang + CUE_PI, d = fmaxf(3, 0.85f * V.s);
    float turned = V.rot * CUE_PI / 2;
    int at = (int)lroundf(mid * BEADS - 0.5f);
    for (int k = 0; k < BEADS; k++) {
        float f = (k + 0.5f) / BEADS, a = turned + a0 + (f - 0.5f) * 5.2f, x = sx + r * cosf(a), y = sy + r * sinf(a);
        int on = f <= power;
        pzk_rgba c = {(Uint8)(250 - 20 * f), (Uint8)(236 - 170 * f), (Uint8)(200 - 150 * f), on ? 255 : 80};
        if (k == at) {
            pzk_dot(x, y, 2.1f * d, 0, (pzk_rgba){92, 56, 14, 255}, 0);
            pzk_dot(x, y, 1.6f * d, 0, on ? (pzk_rgba){255, 226, 120, 255} : (pzk_rgba){222, 168, 62, 255}, 0);
        } else {
            pzk_dot(x, y, d + 2, 0, (pzk_rgba){40, 24, 14, on ? 200 : 60}, 0);
            pzk_dot(x, y, d, 0, c, 0);
        }
    }
}

/* the way the disc goes: dots fading as they go, a ring where it first meets something, the way that goes on */
static void draw_aim(const crk_pos *p, const cue_world *w, float dx, float dy)
{
    float x = w->b[0].x, y = w->b[0].y, dist, dd = fmaxf(3, 0.8f * V.s);
    int hit = crk_ray(w, x, y, dx, dy, &dist);
    float end = fminf(dist, AIM);
    SDL_Texture *t = cue_dot_tex();
    for (float s = 1.6f * CRK_R; s < end; s += 1.25f * CRK_R) {
        float sx, sy;
        cue_to_screen(&V, x + dx * s, y + dy * s, &sx, &sy);
        pzk_dot(sx, sy, dd + 2, 0, (pzk_rgba){50, 30, 18, (Uint8)(150 * clampf(1.15f - s / 62, 0.2f, 1))}, 0);
        SDL_SetTextureAlphaMod(t, (Uint8)(255 * clampf(1.2f - s / 60, 0.25f, 1)));
        ui_put_c(t, sx, sy, dd, dd);
    }
    if (hit == -1 || dist > AIM) return;
    float gx = x + dx * dist, gy = y + dy * dist, sx, sy, d = 2 * CRK_R * V.s;
    cue_to_screen(&V, gx, gy, &sx, &sy);
    SDL_Texture *ring = cue_ring_tex();
    int theirs = hit > 0 && p->team[hit] != crk_team(p, p->turn);
    SDL_SetTextureColorMod(ring, 255, theirs ? 214 : 250, theirs ? 100 : 236);
    SDL_SetTextureAlphaMod(ring, theirs ? 255 : 150);
    ui_put_c(ring, sx, sy, d, d);
    SDL_SetTextureColorMod(ring, 255, 255, 255);
    if (hit < 0) return;
    const cue_ball *o = &w->b[hit];
    float nx = o->x - gx, ny = o->y - gy, nl = hypotf(nx, ny);
    if (nl < 1e-3f) return;
    float k = (dx * nx + dy * ny) / nl, len = 5 * CRK_R * (0.4f + 0.6f * k);
    cue_dots(&V, o->x, o->y, o->x + nx / nl * len, o->y + ny / nl * len, 1.1f * CRK_R, dd, 0.8f);
}

/* the game's result on the end card: each side's points; as many: what decided, the discs in the hole, after them */
static void draw_result(void)
{
    const crk_pos *p = P();
    float u = ui.unit;
    int holes = p->total[0] == p->total[1] && p->twenties[0] != p->twenties[1];
    box r = ui_end_room((holes ? 9.4f : 6.6f) * u, 1.1f * u);
    if (r.w <= 0) return;
    float h = 0.62f * r.h, d = 0.72f * r.h, cy = r.y + r.h / 2, c = r.x + r.w / 2;
    if (holes) h = fminf(h, 0.066f * r.w), d = 1.16f * h;
    for (int t = 0; t < 2; t++) {
        float e = t ? 1 : -1, x = c + e * 0.45f * r.h, w;
        if (holes) {
            w = ui_number_w(p->twenties[t], h);
            ui_number(t ? x + d + 0.12f * r.h + w / 2 : x - w / 2, cy, h, p->twenties[t], 1);
            ui_put_c(t_small[2], t ? x + d / 2 : x - w - 0.12f * r.h - d / 2, cy, d, d);
            x += e * (w + d + 0.42f * r.h);
        }
        w = ui_number_w(p->total[t], h);
        ui_number(x + e * w / 2, cy, h, p->total[t], 1);
        ui_put_c(t_disc[t], x + e * (0.17f * r.h + w + d / 2), cy, d, d);
    }
}

/* the gauge, on the side of the player who shoots (face to face, above the board for the one sitting there) */
static cue_gauge gauge(void)
{
    cue_gauge g = Gg;
    if (!g.vertical && P()->players == 2 && ui_upside(P()->turn)) g.gauge.y = 2 * V.cy - g.gauge.y - g.gauge.h;
    return g;
}

/* the glove before a person's first shot: down on the disc, back, the power growing with it, up; the pull it holds at
 * ms of its show, 0..1 */
static float hint_pull(int ms) { return ms < HINT_UP ? HINT_PULL / PULL_FULL * gh_go(ms, GH_TAP + 60, HINT_UP - 250) : 0; }

static void draw_hint(float x, float y, float ang, int ms)
{
    float l = HINT_PULL * gh_go(ms, GH_TAP + 60, HINT_UP - 250), px, py, size = 1.1f * ui.unit, deg = ui_upside(P()->turn) ? 180 : 0;
    float in = gh_go(ms, 0, GH_TAP - 120), out = gh_go(ms, HINT_UP + 100, HINT_UP + 500), away = (1 - in + 0.6f * out) * 0.9f * size;
    cue_to_screen(&V, x - HINT_PULL * cosf(ang), y - HINT_PULL * sinf(ang), &px, &py);
    if (deg == 0 && py + size > ui.h) deg = -90;    /* no room under the board (a wide screen): from its right */
    float a = deg * ART_PI / 180, c = cosf(a), s = sinf(a);
    cue_to_screen(&V, x - l * cosf(ang), y - l * sinf(ang), &px, &py);
    gh_draw(px + away * (0.5f * c - s), py + away * (0.5f * s + c), size, gh_go(ms, GH_TAP - 100, GH_TAP) * (1 - gh_go(ms, HINT_UP - 60, HINT_UP + 60)),
            in * (1 - out), deg);
}

static void draw(void)
{
    intro_tick();
    int ms = shown();
    ui_put_c(t_board, V.cx, V.cy, OUT * V.s, OUT * V.s);
    draw_print();
    if (ms >= 0) {
        uint32_t rail = R.e.rail;
        cue_replay_tick(&R, 110);
        if (R.e.rail & ~rail) ui_sound_soft(SND_PLACE, 0.35f);   /* a peg */
        draw_shot(ms);
        if (pop.on) points_at(pop.x, pop.y, pop.n, (int)(ui_ms() - pop.t0), 4.6f);
        draw_corners(ms);
        ui_animate();
        return;
    }
    if (S.on) R.on = S.on = 0;
    const crk_pos *p = P();
    int person = !bots_turn() && !intro.on;
    for (int i = 1; i < p->w.n; i++)
        if (p->w.b[i].down == CRK_OUT) rest_disc(p, i, 1);
    if (p->status == CRK_PLAY && person) draw_goal(p);
    for (int i = 1; i < p->w.n; i++)
        if (p->w.b[i].down == CRK_ON) rest_disc(p, i, 1);
    draw_corners(-1);
    if (p->status != CRK_PLAY) {
        if (ui_over()) draw_result();
        return;
    }
    int pos = A.pos;
    float k, ang = A.ang + sway(&k), power = A.mode == F_PULL ? A.pull : A.power;
    if (A.mode == F_PULL || A.mode == F_GAUGE) power = clampf(power * (1 + k), 0, 1);
    int show = gh_ms(&hint, person && A.mode == F_NONE), other = gh_ms(&touching, person && A.mode == F_NONE && A.touch);
    if (show < 0) show = other;
    if (show >= 0) show %= HINT_ALL;
    float pulled = show >= 0 ? hint_pull(show) : 0;
    if (pulled > 0) power = pulled;
    if (intro.on) {                             /* the bot's disc goes to its place, then turns its aim there */
        float f = ui_ease(clampf((ui_ms() - intro.t0) / (INTRO_MS * 0.45f), 0, 1)), dx, dy;
        pos = (int)lroundf(mix((float)intro.from, (float)intro.pos, f));
        cue_dir(intro.ang, &dx, &dy);
        ang = atan2f(dy, dx);
    }
    cue_world w = p->w;
    crk_spot(p, p->turn, pos, &w.b[0].x, &w.b[0].y);
    w.b[0].down = CRK_ON;
    w.b[0].r = CRK_R;
    float sx, sy;
    cue_to_screen(&V, w.b[0].x, w.b[0].y, &sx, &sy);
    if (!crk_spot_free(p, p->turn, pos) && !intro.on) ui_mark_glow(sx, sy, 5.2f * CRK_R * V.s);
    if ((person && A.mode != F_SLIDE) || (intro.on && ui_ms() - intro.t0 > INTRO_MS * 0.45f))
        draw_aim(p, &w, cosf(ang), sinf(ang));
    if (person) {
        ui_mark_gold_a(sx, sy, 5.4f * CRK_R * V.s, 0.5f + 0.2f * sinf(ui_ms() / 300.0f));
        if (A.mode == F_PULL || A.mode == F_GAUGE || pulled > 0) draw_power(sx, sy, ang, power);
    }
    disc_at(crk_team(p, p->turn), w.b[0].x, w.b[0].y, A.mode == F_SLIDE ? 1.12f : 1, 1, 1);
    if (pop.on) {
        int t = (int)(ui_ms() - pop.t0);
        if (t < POP_MS) points_at(pop.x, pop.y, pop.n, t, 4.6f);
        else pop.on = 0;
        ui_animate();
    }
    if (person) {
        cue_gauge gg = gauge();
        cue_gauge_draw(&gg, power, A.mode == F_NONE || A.mode == F_GAUGE);
        float m = crk_power_for(43) / 1000.0f, e = 0.1f * ui.unit;   /* what rolls to the middle */
        box g = gg.gauge;
        if (gg.vertical) ui_fill(g.x - e, g.y + g.h * (1 - m) - e / 2, g.w + 2 * e, e, 255, 214, 110, 255);
        else ui_fill(g.x + g.w * m - e / 2, g.y - e, e, g.h + 2 * e, 255, 214, 110, 255);
        if (show >= 0) draw_hint(w.b[0].x, w.b[0].y, A.ang, show);
        ui_animate();
    }
}

/* ---- the finger -------------------------------------------------------------------------------------------------- */
/* a point of the screen from the board's middle, as the shooter sees it: its angle along the line (degrees, 0 straight
 * before them, their right above 0) and its distance */
static void polar(float x, float y, float *deg, float *r)
{
    float tx, ty, lx, ly;
    cue_from_screen(&V, x, y, &tx, &ty);
    crk_turn_pt((4 - side_now()) & 3, tx, ty, &lx, &ly);
    lx -= CRK_MID;
    ly -= CRK_MID;
    *r = hypotf(lx, ly);
    *deg = atan2f(lx, ly) * 180 / CUE_PI;
}

static void slide_to(float x, float y)
{
    float deg, r;
    polar(x, y, &deg, &r);
    if (r < 5) return;
    A.pos = (int)lroundf(clampf(deg / CRK_ARC, -1, 1) * 1000);
    aim_at(A.tx, A.ty);
}

static void fire(float power)                   /* a person's shot */
{
    gh_learnt(&hint);
    float k, a = A.ang + sway(&k);              /* as it is seen now */
    int pow = (int)lroundf(clampf(power * (1 + k), 0.01f, 1) * 1000), ang = cue_angle(cosf(a), sinf(a));
    int theirs = crk_on(P(), !crk_team(P(), P()->turn));
    if (!shoot(A.pos, ang, pow, 1)) ui_sound(SND_DENY);
    else if (theirs && after()->foul == CRK_GOOD) {
        lesson = 0;
        gh_learnt(&touching);
    }
}

static void press(float x, float y)
{
    if (busy() || P()->status != CRK_PLAY) return;
    A.x0 = x;
    A.y0 = y;
    A.moved = A.nwas = 0;
    A.pull = 0;
    cue_gauge g = gauge();
    if (cue_gauge_hit(&g, x, y)) {
        A.mode = F_GAUGE;
        A.power = cue_gauge_at(&g, x, y);
        return;
    }
    float deg, r, sx, sy, slack = 0.35f * ui.unit / V.s;
    polar(x, y, &deg, &r);
    crk_spot(P(), P()->turn, A.pos, &sx, &sy);
    cue_to_screen(&V, sx, sy, &sx, &sy);
    if (hypotf(x - sx, y - sy) < (CRK_R + slack) * V.s) A.mode = F_PENDING;
    else if (fabsf(r - CRK_LINE - 0.5f) < CRK_R + 0.6f * slack && fabsf(deg) < CRK_ARC + 4) {
        A.mode = F_SLIDE;
        slide_to(x, y);
    } else A.mode = F_TAP;
}

static void pull_to(float x, float y)
{
    float ax, ay, bx, by;
    cue_from_screen(&V, A.x0, A.y0, &ax, &ay);
    cue_from_screen(&V, x, y, &bx, &by);
    float dx = ax - bx, dy = ay - by, l = hypotf(dx, dy);
    A.pull = l < PULL_LEAST * PULL_FULL ? 0 : clampf(l / PULL_FULL, 0, 1);
    if (A.pull > 0) {
        float sx, sy;
        crk_spot(P(), P()->turn, A.pos, &sx, &sy);
        /* away from the board there is only the ditch: a push, as a real flick, shoots the way it goes */
        if (dx * (CRK_MID - sx) + dy * (CRK_MID - sy) < 0) { dx = -dx; dy = -dy; }
        A.ang = atan2f(dy, dx);
    }
    int n = A.nwas++ % TRAIL;
    A.was[n].t = ui_ms();
    A.was[n].ang = A.ang;
    A.was[n].pull = A.pull;
}

static void motion(float x, float y)
{
    if (A.mode == F_NONE) return;
    if (hypotf(x - A.x0, y - A.y0) > 0.2f * ui.unit) A.moved = 1;
    if (A.moved && A.mode == F_PENDING) {       /* along the line: it slides; else a pull */
        float d0, r0, d1, r1;
        polar(A.x0, A.y0, &d0, &r0);
        polar(x, y, &d1, &r1);
        A.mode = fabsf(d1 - d0) * CUE_PI / 180 * CRK_LINE > 1.4f * fabsf(r1 - r0) ? F_SLIDE : F_PULL;
    }
    if (A.moved && A.mode == F_TAP) A.mode = F_PULL;
    if (A.mode == F_GAUGE) {
        cue_gauge g = gauge();
        A.power = cue_gauge_at(&g, x, y);
    } else if (A.mode == F_SLIDE) slide_to(x, y);
    else if (A.mode == F_PULL) pull_to(x, y);
    ui_animate();
}

/* the pull as it was held 60 ms ago, when the finger only slipped a little since (lifting, it always does) */
static void steady(void)
{
    Uint32 now = ui_ms();
    int best = -1;
    for (int k = 0; k < TRAIL && k < A.nwas; k++) {
        Uint32 ago = now - A.was[k].t;
        if (ago >= 60 && ago < 200 && (best < 0 || A.was[k].t > A.was[best].t)) best = k;
    }
    if (best < 0) return;
    float da = remainderf(A.was[best].ang - A.ang, 2 * CUE_PI);
    if (fabsf(da) > 0.06f || fabsf(A.was[best].pull - A.pull) > 0.06f || A.was[best].pull <= 0) return;
    A.ang = A.was[best].ang;
    A.pull = A.was[best].pull;
}

static void release(float x, float y)
{
    motion(x, y);
    int m = A.mode;
    A.mode = F_NONE;
    if (m == F_GAUGE) {
        if (A.power >= PULL_LEAST) fire(A.power);
    } else if (m == F_PULL) {
        if (A.pull > 0) {
            steady();
            A.power = A.pull;
            fire(A.pull);
        }
    } else if (m == F_TAP) {
        float tx, ty;
        cue_from_screen(&V, x, y, &tx, &ty);
        if (hypotf(tx - CRK_MID, ty - CRK_MID) < CRK_OUTER) { A.touch = 0; aim_at(tx, ty); }
    } else if (m == F_SLIDE) {
        if (crk_spot_free(P(), P()->turn, A.pos)) ui_sound(SND_PLACE);
        else {
            ui_sound(SND_DENY);
            A.pos = crk_free_pos(P(), P()->turn, A.pos);
            aim_at(A.tx, A.ty);
        }
    }
}

/* ---- the shell's pictures ---------------------------------------------------------------------------------------- */
/* the side's discs still to shoot in this round, those it has in the hole */
static void bar(int player, box b)
{
    int ms = shown(), d = (int)(0.6f * ui.unit), team = crk_team(P(), player);
    const crk_pos *p = ms >= 0 ? after() : P(), *in = ms >= 0 && ms < S.run ? &G.pos[G.ply - 1] : p;
    if (d != made_small) {
        made_small = d;
        for (int k = 0; k < 3; k++) {
            ui_free(&t_small[k]);
            if (k < 2) paint_disc(k, d, ui_buf(d, d));
            else paint_hole(d, ui_buf(d, d));
            t_small[k] = ui_tex(d, d, ui_buf(d, d));
        }
    }
    int over = p->status != CRK_PLAY;
    ui_count c[2] = {{t_small[team], crk_left(p, team)}, {t_small[2], over ? p->twenties[team] : crk_holed(in, team)}};
    ui_bar_fit(b, over ? c + 1 : c, over ? 1 : 2, 0);
}

static void token(int player, int size, uint8_t *rgba) { paint_disc(P()->players == 4 ? player & 1 : player, size, rgba); }

/* discs on a board's picture: x, y (units), whose */
static void put_discs(uint8_t *o, int n, float s, const float (*D)[3], int nd, float big)
{
    int d = (int)(2 * CRK_R * s * big) | 1;
    uint8_t *c = malloc((size_t)d * d * 4);
    for (int k = 0; c && k < nd; k++) {
        paint_disc((int)D[k][2], d, c);
        art_flat_put(o, n, n, c, d, n / 2.0f + (D[k][0] - CRK_MID) * s, n / 2.0f + (D[k][1] - CRK_MID) * s);
    }
    free(c);
}

/* the menu's card: from close, a disc dropping in the hole, the board's edge; the picker's: the whole board, the more
 * discs the longer the game. Painted twice as big, then halved: the discs are small */
static void thumb(int variant, int size, uint8_t *rgba)
{
    static const float NEAR[][3] = {{50, 50, 0}, {40.5f, 44.5f, 1}, {60.5f, 54.5f, 1}, {55, 38, 0}, {46, 66, 0},
                                    {68, 63, 1}, {74, 44, 0}, {57.5f, 78.5f, 1}, {81.8f, 82.2f, 1}, {95.6f, 54, 0}};
    static const float FAR[][3] = {{50, 50, 0}, {41, 45, 1}, {60, 57, 0}, {53, 38, 1}, {34, 62, 0}, {66, 40, 1},
                                   {45, 69, 1}, {71, 58, 0}, {30, 41, 0}, {58, 74, 1}, {43, 27, 0}, {25, 52, 1},
                                   {62, 25, 1}, {76, 47, 0}, {37, 77, 0}, {70, 71, 1}};
    int menu = variant < 0, S2 = 2 * size;
    float s = S2 / (menu ? 66.0f : OUT);
    int n = (int)(OUT * s), from = menu ? (int)((36.5f + OUT / 2 - CRK_MID) * s) : (n - S2) / 2;
    uint8_t *b = malloc((size_t)n * n * 4);
    if (!b) return;
    paint_board(s, n, b);
    if (menu) put_discs(b, n, s, NEAR, 10, 1.15f);
    else put_discs(b, n, s, FAR, variant == 0 ? 6 : variant == 1 ? 11 : 16, 1.25f);
    for (int y = 0; y < size; y++)
        for (int x = 0; x < size; x++) {
            int sum[4] = {0};
            for (int k = 0; k < 4; k++) {
                int px = 2 * x + (k & 1) + from, py = 2 * y + (k >> 1) + from;
                if (px < 0 || py < 0 || px >= n || py >= n) continue;
                const uint8_t *q = b + 4 * ((size_t)py * n + px);
                for (int i = 0; i < 3; i++) sum[i] += q[i] * q[3];
                sum[3] += q[3];
            }
            uint8_t *o = rgba + 4 * ((size_t)y * size + x);
            for (int i = 0; i < 3; i++) o[i] = (uint8_t)(sum[3] ? sum[i] / sum[3] : 0);
            o[3] = (uint8_t)(sum[3] / 4);
        }
    free(b);
}

static const game crokinole_game = {
    .id = "crokinole", .order = 480, .variants = CRK_VARIANTS,
    .thumb = thumb, .token = token, .start = start, .layout = layout, .draw = draw,
    .press = press, .motion = motion, .release = release, .undo = undo, .turn = turn, .status = status,
    .bar = bar, .script = script, .busy = busy, .fill = 1, .history = history,
    .players = 1u << 2 | 1u << 4, .home = home, .winners = winners,
};
REGISTER_GAME(crokinole_game)
