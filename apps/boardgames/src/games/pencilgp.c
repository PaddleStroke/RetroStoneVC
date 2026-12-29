/*
 * Pencil Grand Prix (id pencilgp) in RetroStone Board: a circuit drawn on a sheet of squared paper, the cars' crayon
 * lines behind them (the rules, the circuits and the notation: pencilgp_rules.c, pencilgp.h).
 * The whole circuit fills the room (game.fill), upright or lying as the screen is; its squares are small, so a second
 * sheet under it (beside it on a wide screen) shows the place where the car goes next much bigger: the magnifier. The
 * nine points of a turn are in both, and a finger may use either: down on a point it shows the line and the nine points
 * of the turn after it, lifted it plays. A point in the grass or under another car is crossed out. No point left but
 * in the grass: the way there in red, and a finger anywhere drives on; then an hourglass on the car while it waits.
 * A point from which every next one is in the grass has a red rim: too fast; until a person has once driven a lap to its
 * end, every point from which the car can't stay on the road any more, however it brakes, a turn or two earlier. A car at rest shows only the points it can
 * go to. Before a person's first move ever, a glove taps the one down the road (ghosthand.h).
 * One player: against the solver's perfect lap (the flag in the bar) and a grey ghost, one's best lap of this circuit,
 * kept for the last BESTS circuits; at the end the perfect line shows in gold for a moment.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "games/ghosthand.h"
#include "games/paper.h"
#include "games/pencilgp.h"
#include "games/pzkit.h"
#include "shell.h"

#define BORDER 0.3f                             /* paper round the sheet's squares, in squares */
#define LENS_MIN 0.118f                         /* the magnifier's squares: parts of the room's short side */
#define LENS_MAX 0.155f
#define LENS_ROWS 3.5f                          /* how many it shows, that way at least */
#define BIG_PIXELS 700000.0f                    /* the magnified sheet's picture, at most */
#define MOVE_MS 240                             /* a stroke, and more for each square */
#define SQUARE_MS 45
#define SPIN_MS 650                             /* in the grass */
#define PERFECT_MS 1100                         /* the perfect line drawn, alone at the end */
#define BESTS 24                                /* the best laps kept, the last raced first */
#define BEST_MOVES 120
#define MAX_EDGES 5000

static const uint8_t GRASS[3] = {112, 176, 96}, LEAF[3] = {66, 132, 66}, WHITE[3] = {255, 255, 255},
                     KERB[3] = {208, 62, 52}, GHOST[3] = {120, 118, 128},
                     POLE[3] = {150, 122, 92};   /* (seen on the dark table and on the light one) */
static const uint8_t INK[PG_CARS][3] = {{34, 86, 178}, {206, 50, 44}, {226, 138, 14}, {122, 56, 156}};

typedef struct { float x0, y0, c; } view;       /* the sheet's top left square corner on the screen, a square's side */

static pgp_game G;
static int turned;                              /* the sheet lies: its columns run down the screen */
static int made, made_w, made_h, made_t, big_c, fr;   /* what the pictures were made for: a square, the sheet */
static uint32_t made_seed;
static view map;
static box map_box, lens_box;                   /* the two sheets on the screen, inside their frames */
static float lens_c;
static SDL_Texture *t_map, *t_big, *t_frame, *t_car[PG_CARS + 1], *t_line, *t_flag, *t_ghost, *t_wait;
static int map_w, map_h, frame_w, frame_h, line_w, line_h;
static struct { int on, bot, ms; Uint32 t0; } anim;   /* the last turn played */
static struct { int on, dir; } hold;            /* the finger is down: the point it shows (-1: none) */
static ghost_hand hint = {.key = "pencilgp/tap"}, learner = {.key = "pencilgp/lap"};   /* (the second: no show, only kept) */
static float (*edge)[4];                        /* the road's edge in short lines, sheet squares */
static int edges;
typedef struct { int8_t x[PG_ROUNDS + 2], y[PG_ROUNDS + 2]; int n; } a_lap;   /* a place a round */
static a_lap ghost, ideal;

/* ---- laps: the ghost and the perfect line ------------------------------------------------------------------------ */
/* one car's lap from its turns (dir NULL: the solver's), a place a round; n 0: they don't make a lap */
static void lap(const uint8_t *dir, int moves, a_lap *l)
{
    pgp_game *g = malloc(sizeof *g);
    l->n = 0;
    if (!g) return;
    memcpy(&g->t, &G.t, sizeof g->t);
    pgp_restart(g, 1);
    l->x[0] = g->pos[0].car[0].x;
    l->y[0] = g->pos[0].car[0].y;
    int r = 0;
    for (int k = 0; !pgp_now(g)->over; k++) {
        int i = dir ? (k < moves ? dir[k] : -1) : pgp_perfect(&g->t, pgp_now(g));
        if (i < 0 || !pgp_play(g, i)) { free(g); return; }
        for (; r < pgp_now(g)->round && r < PG_ROUNDS; ) {
            r++;
            l->x[r] = pgp_now(g)->car[0].x;
            l->y[r] = pgp_now(g)->car[0].y;
        }
    }
    l->n = r;
    free(g);
}

/* the best laps kept: a record each (the size, the seed, the rounds, the turns' number, the turns), the last first */
#define BEST_SIZE (7 + BEST_MOVES)
static const char BEST_KEY[] = "pencilgp/best";
static int find_best(uint8_t *all, int *n)      /* this circuit's record, or -1 */
{
    *n = ui_save_get(BEST_KEY, all, BESTS * BEST_SIZE) / BEST_SIZE;
    for (int i = 0; i < *n; i++) {
        const uint8_t *b = all + i * BEST_SIZE;
        uint32_t s = b[1] | (uint32_t)b[2] << 8 | (uint32_t)b[3] << 16 | (uint32_t)b[4] << 24;
        if (b[0] == G.t.size && s == G.t.seed && b[6] <= BEST_MOVES) return i;
    }
    return -1;
}

static void keep_best(void)                     /* one player home: the lap kept if it is the best one */
{
    static uint8_t all[(BESTS + 1) * BEST_SIZE];
    const pgp_pos *p = pgp_now(&G);
    int n, i;
    if (p->n != 1 || !p->car[0].past || G.ply > BEST_MOVES) return;
    i = find_best(all, &n);
    if (i >= 0 && all[i * BEST_SIZE + 5] <= p->round) return;
    if (i < 0) i = n < BESTS ? n++ : BESTS - 1;
    memmove(all + BEST_SIZE, all, (size_t)i * BEST_SIZE);
    memset(all, 0, BEST_SIZE);
    all[0] = (uint8_t)G.t.size;
    for (int k = 0; k < 4; k++) all[1 + k] = (uint8_t)(G.t.seed >> 8 * k);
    all[5] = (uint8_t)p->round;
    all[6] = (uint8_t)G.ply;
    memcpy(all + 7, G.dir, (size_t)G.ply);
    ui_save_set(BEST_KEY, all, n * BEST_SIZE);
}

static void load_ghost(void)
{
    static uint8_t all[BESTS * BEST_SIZE];
    int n, i = G.pos[0].n == 1 ? find_best(all, &n) : -1;
    ghost.n = 0;
    if (i >= 0) lap(all + i * BEST_SIZE + 7, all[i * BEST_SIZE + 6], &ghost);
}

/* ---- the position ------------------------------------------------------------------------------------------------ */
static void calm(void) { anim.on = hold.on = 0; }

static void find_edges(void);

static void start(int variant)
{
    uint32_t seed = (uint32_t)ui_random(1 << 15) << 15 | (uint32_t)ui_random(1 << 15);
    pgp_new(&G, variant < 0 || variant >= PG_SIZES ? PG_MEDIUM : variant, seed, ui.players);
    calm();
    load_ghost();
    ideal.n = 0;
    if (ui.players == 1) lap(NULL, 0, &ideal);
    find_edges();
}

static int status(void)
{
    int o = pgp_now(&G)->over;
    return !o ? GS_PLAY : o & (o - 1) ? GS_DRAW : gs_win(__builtin_ctz((unsigned)o));
}

static unsigned winners(void) { return pgp_now(&G)->over; }
static int turn(void) { return pgp_now(&G)->side; }
static int score(void) { return pgp_now(&G)->round; }
static int par(void) { return G.t.par; }

/* one player: a perfect lap or a turn more 3 stars, about an eighth more 2 */
static int level_stars(void)
{
    int over = pgp_now(&G)->round - G.t.par;
    return !pgp_now(&G)->car[0].past ? 0 : over <= 1 ? 3 : over <= 1 + G.t.par / 8 ? 2 : 1;
}

/* turn k: its stroke's end (sheet squares), PG_GRASS: where it left the road */
static int stroke_of(int k, float *x, float *y)
{
    const pgp_car *c = &G.pos[k].car[G.pos[k].side];
    int vx = c->vx + PG_DX(G.dir[k]), vy = c->vy + PG_DY(G.dir[k]), ex = 0, ey = 0;
    int what = pgp_stroke(&G.t, c->x, c->y, vx, vy, NULL, &ex, &ey);
    *x = what == PG_GRASS ? ex / (float)PG_ONE : c->x + vx;
    *y = what == PG_GRASS ? ey / (float)PG_ONE : c->y + vy;
    return what;
}

static int play(int i, int bot)
{
    if (!pgp_play(&G, i)) return 0;
    const pgp_car *c = &G.pos[G.ply - 1].car[G.pos[G.ply - 1].side];
    float x, y;
    int crash = stroke_of(G.ply - 1, &x, &y) == PG_GRASS;
    anim.on = 1;
    anim.bot = bot;
    anim.t0 = ui_ms();
    anim.ms = MOVE_MS + (int)(SQUARE_MS * hypotf(x - c->x, y - c->y));
    ui_sound_soft(SND_PLACE, 0.8f);
    if (crash) {
        ui_sound_later(SND_CAPTURE, anim.ms);
        ui_sound_later(SND_DENY, anim.ms + 160);
    }
    if (pgp_now(&G)->over) keep_best();
    return 1;
}

static int undo(void)
{
    if (!pgp_undo(&G)) return 0;
    calm();
    return 1;
}

static int script(const char *s)
{
    int ok = pgp_script(&G, s);
    calm();
    if (pgp_now(&G)->over) keep_best();
    return ok;
}

/* the turns since the start, a digit each (the shell's game.history) */
static int history(int i, char *move, int cap)
{
    if (move && cap >= 2 && i >= 0 && i < G.ply) {
        move[0] = (char)('1' + G.dir[i]);
        move[1] = 0;
    }
    return G.ply;
}

/* the bot's side (bots.h): the game, read-only; a turn in the notation, animated */
const pgp_game *pencilgp_live(void) { return &G; }

int pencilgp_show(const char *move)
{
    hold.on = 0;
    return *move >= '1' && *move <= '9' && play(*move - '1', 1);
}

/* ---- the sheet's picture ----------------------------------------------------------------------------------------- */
/* a sheet w x h squares: a place (y up, as in the rules) in a picture or on the screen */
static void to_xy(const view *v, int h, int lie, float x, float y, float *px, float *py)
{
    *px = v->x0 + v->c * (lie ? y : x);
    *py = v->y0 + v->c * (lie ? x : h - y);
}

typedef struct { uint8_t *o; int W, H; view v; const pgp_track *t; int lie; } sheet;

static void mark(const sheet *s, float x0, float y0, float x1, float y1, float r, const uint8_t rgb[3], float a,
                 int seed)
{
    float ax, ay, bx, by;
    to_xy(&s->v, s->t->h, s->lie, x0, y0, &ax, &ay);
    to_xy(&s->v, s->t->h, s->lie, x1, y1, &bx, &by);
    paper_crayon(s->o, s->W, s->H, ax, ay, bx, by, r, rgb, a, seed);
}

/* the kerbs: red and white blocks along the bends, inside and outside */
static void paint_kerbs(const sheet *s)
{
    const pgp_track *t = s->t;
    for (int in = 0; in < 2; in++) {
        float run = 0, lx = 0, ly = 0;
        int was = 0, n = 0;
        for (int i = 0; i <= t->n; i++) {
            int k = i % t->n, a = (k + t->n - 3) % t->n, b = (k + 3) % t->n;
            float ux = t->mx[k] - t->mx[a], uy = t->my[k] - t->my[a];
            float vx = t->mx[b] - t->mx[k], vy = t->my[b] - t->my[k];
            float l = hypotf(ux, uy) * hypotf(vx, vy), turn_by = l > 0 ? (ux * vy - uy * vx) / l : 0;
            float dx = t->mx[b] - t->mx[a], dy = t->my[b] - t->my[a], d = hypotf(dx, dy);
            float off = (t->half[k] + 0.1f * PG_ONE) * ((turn_by > 0) == in ? 1 : -1);
            float x = t->mx[k] - dy / d * off, y = t->my[k] + dx / d * off;
            int room = pgp_room(t, (int)x, (int)y), on = fabsf(turn_by) > (in ? 0.16f : 0.24f) && room > -20 && room < 2;
            x /= PG_ONE;
            y /= PG_ONE;
            if (on && was) {
                run += hypotf(x - lx, y - ly);
                mark(s, lx, ly, x, y, 0.13f * s->v.c, (int)(run / 0.6f) & 1 ? WHITE : KERB, 0.95f, 60 + n++ % 7);
            }
            was = on;
            lx = x;
            ly = y;
        }
    }
}

/* the sheet with the circuit, on the picture's rectangle [px0, px1) x [py0, py1); big: magnified, without what the
 * screen draws sharp over it (the squares, the points, the road's edge) */
static void paint_sheet(const sheet *s, int px0, int py0, int px1, int py1, int big)
{
    const pgp_track *t = s->t;
    float c = s->v.c, border = fmaxf(3, 0.25f * c), line = fmaxf(0.9f, 0.05f * c);
    for (int y = py0; y < py1; y++)
        for (int x = px0; x < px1; x++) {
            uint8_t *p = s->o + 4 * ((size_t)y * s->W + x);
            float d = fminf(fminf(x - px0, px1 - 1 - x), fminf(y - py0, py1 - 1 - y));
            paper_pixel(p, x, y, d, border);
            float u = (x + 0.5f - s->v.x0) / c, v = (y + 0.5f - s->v.y0) / c;
            float sx = s->lie ? v : u, sy = s->lie ? u : t->h - v;   /* its place on the sheet */
            float in = clampf(fminf(fminf(sx - 0.1f, t->w - 0.1f - sx), fminf(sy - 0.1f, t->h - 0.1f - sy)) * c, 0, 1);
            if (in <= 0) continue;
            float room = pgp_room(t, (int)(sx * PG_ONE), (int)(sy * PG_ONE)) / (float)PG_ONE;
            float g = paper_grain(x, y), out = clampf(0.5f - room * c, 0, 1) * in;
            if (out > 0) {                      /* the grass, coloured in, pressed harder along the road */
                int band = (int)floorf(sx / 3 + 40) + (int)floorf(sy / 3 + 40);
                float hatch = 0.5f + 0.5f * sinf((x + (band & 1 ? y : -y)) * 6.2831853f / fmaxf(3, 0.16f * c));
                pzk_over(p, GRASS, out * (0.3f + 0.14f * hatch + 0.3f * clampf(1 + room / 0.45f, 0, 1)) * g);
            }
            if (out < 1) {                      /* the road: a soft pencil; the start line's chequers */
                pzk_over(p, GRAPHITE, (1 - out) * 0.1f * g);
                float al = ((t->axis ? sy : sx) - t->line / (float)PG_ONE) * t->dir;
                float ac = (t->axis ? sx : sy) - t->mid / (float)PG_ONE;
                if (fabsf(al) < 0.25f && fabsf(ac) < t->half[0] / (float)PG_ONE + 0.25f) {
                    int dark = ((int)floorf(al * 4 + 8) + (int)floorf(ac * 4 + 80)) & 1;
                    pzk_over(p, dark ? GRAPHITE : WHITE, (1 - out) * (dark ? 0.95f : 0.9f));
                }
            }
            if (!big) pzk_over(p, GRAPHITE, 0.9f * in * g * clampf(line - fabsf(room) * c + 0.5f, 0, 1));
        }
    paint_kerbs(s);
    int along = t->line + t->dir * PG_ONE * 9 / 2;   /* the way to go: chevrons past the grid */
    for (int k = 0; k < 3; k++) {
        float a = along / (float)PG_ONE + 0.8f * k * t->dir, m = t->mid / (float)PG_ONE, b = a - 0.5f * t->dir;
        for (int e = -1; e <= 1; e += 2)
            mark(s, t->axis ? m + 0.6f * e : b, t->axis ? b : m + 0.6f * e, t->axis ? m : a, t->axis ? a : m,
                 fmaxf(1, 0.07f * c), GRAPHITE, 0.5f - 0.1f * k, 80 + 2 * k + e);
    }
    for (int j = 0; j < t->h; j++)              /* trees where there is room */
        for (int i = 0; i < t->w; i++) {
            float x = i + 0.3f + 0.4f * art_hash(i, j + 90), y = j + 0.3f + 0.4f * art_hash(i + 50, j), px, py;
            float room = -pgp_room(t, (int)(x * PG_ONE), (int)(y * PG_ONE)) / (float)PG_ONE, h = art_hash(i + 7, j + 3);
            float r = fminf(0.28f + 0.3f * art_hash(j, i), fminf(fminf(x, t->w - x), fminf(y, t->h - y)) - 0.2f);
            if (h > 0.34f || room < r + 0.45f || r < 0.2f) continue;
            to_xy(&s->v, t->h, s->lie, x, y, &px, &py);
            if (px + c < px0 || py + c < py0 || px - c > px1 || py - c > py1) continue;
            pzk_ball(s->o, s->W, s->H, px, py, r * c, LEAF, 0.5f, 0.35f);
            pzk_arc(s->o, s->W, s->H, px, py, r * c - fmaxf(1, 0.05f * c), r * c, 20, 330, LEAF, 0.85f);
            pzk_arc(s->o, s->W, s->H, px, py, 0.45f * r * c, 0.45f * r * c + fmaxf(1, 0.05f * c), 200, 420, LEAF, 0.7f);
        }
    if (big) return;
    paper_rule(s->o, s->W, s->H, px0, py0, px1, py1, s->v.x0, s->v.y0, c);
    for (int k = 0; k < PG_POINTS; k++) {
        float px, py;
        if (!t->on[k]) continue;
        to_xy(&s->v, t->h, s->lie, (float)(k % PG_ROW), (float)(k / PG_ROW), &px, &py);
        if (px > px0 && py > py0 && px < px1 && py < py1)
            pzk_ball(s->o, s->W, s->H, px, py, fmaxf(0.9f, 0.055f * c), GRAPHITE, 0.6f, 0);
    }
}

/* where the road's edge runs, for the magnifier: the field's zero, a short line in each of its cells */
static void find_edges(void)
{
    const pgp_track *t = &G.t;
    edges = 0;
    if (!edge) edge = malloc(MAX_EDGES * sizeof *edge);
    if (!edge) return;
    for (int j = 0; j < t->h * PG_SUB; j++)
        for (int i = 0; i < t->w * PG_SUB; i++) {
            static const int8_t CX[5] = {0, 1, 1, 0, 0}, CY[5] = {0, 0, 1, 1, 0};
            float p[4][2];
            int n = 0;
            for (int k = 0; k < 4; k++) {
                float a = t->field[j + CY[k]][i + CX[k]], b = t->field[j + CY[k + 1]][i + CX[k + 1]];
                if ((a >= 0) == (b >= 0)) continue;
                float f = a / (a - b);
                p[n][0] = (i + CX[k] + f * (CX[k + 1] - CX[k])) / PG_SUB;
                p[n++][1] = (j + CY[k] + f * (CY[k + 1] - CY[k])) / PG_SUB;
            }
            for (int k = 0; k + 1 < n && edges < MAX_EDGES; k += 2) memcpy(edge[edges++], p[k], sizeof *edge);
        }
}

/* a racing car seen from above, its nose up, size x size; player PG_CARS: the ghost */
static void paint_car(int player, int size, uint8_t *rgba)
{
    static const float BODY[] = {0.46f, 0.03f, 0.54f, 0.03f, 0.57f, 0.32f, 0.65f, 0.42f, 0.67f, 0.66f, 0.59f, 0.80f,
                                 0.58f, 0.93f, 0.42f, 0.93f, 0.41f, 0.80f, 0.33f, 0.66f, 0.35f, 0.42f, 0.43f, 0.32f};
    static const uint8_t tyre[3] = {44, 42, 48}, pale[3] = {252, 248, 236};
    const uint8_t *rgb = player >= PG_CARS ? GHOST : INK[player];
    uint8_t ink[3];
    for (int i = 0; i < 3; i++) ink[i] = (uint8_t)(rgb[i] * 0.4f);
    art_fig *f = art_fig_new();
    art_rect(f, ART_PART, 0.19f, 0.15f, 0.33f, 0.36f);
    art_rect(f, ART_PART, 0.67f, 0.15f, 0.81f, 0.36f);
    art_rect(f, ART_PART, 0.16f, 0.64f, 0.33f, 0.88f);
    art_rect(f, ART_PART, 0.67f, 0.64f, 0.84f, 0.88f);
    art_fig_paint(rgba, size, f, tyre, NULL, 0, 0.3f);
    f = art_fig_new();
    art_rect(f, ART_PART, 0.30f, 0.23f, 0.70f, 0.28f);   /* the axles */
    art_rect(f, ART_PART, 0.30f, 0.74f, 0.70f, 0.79f);
    art_fig_paint(rgba, size, f, tyre, NULL, 0, 0);
    f = art_fig_new();
    art_rect(f, ART_PART, 0.25f, 0.04f, 0.75f, 0.12f);
    art_poly(f, ART_PART, BODY, (int)(sizeof BODY / sizeof BODY[0] / 2));
    art_rect(f, ART_PART, 0.24f, 0.89f, 0.76f, 0.98f);
    art_fig_paint(rgba, size, f, rgb, ink, 0.03f, 0.5f);
    f = art_fig_new();                          /* a mark of its own (told apart without the colours) */
    if (player == 0) art_rect(f, ART_PART, 0.475f, 0.13f, 0.525f, 0.36f);
    else if (player == 1) art_rect(f, ART_PART, 0.40f, 0.66f, 0.60f, 0.73f);
    else if (player == 2) {
        art_rect(f, ART_PART, 0.28f, 0.055f, 0.40f, 0.105f);
        art_rect(f, ART_PART, 0.60f, 0.055f, 0.72f, 0.105f);
    } else art_rect(f, ART_PART, 0.30f, 0.91f, 0.70f, 0.96f);
    art_fig_paint(rgba, size, f, pale, NULL, 0, 0);
    f = art_fig_new();
    art_ellipse(f, ART_PART, 0.5f, 0.51f, 0.085f, 0.13f);
    art_fig_paint(rgba, size, f, tyre, NULL, 0, 0);
    f = art_fig_new();
    art_ellipse(f, ART_PART, 0.5f, 0.53f, 0.062f, 0.066f);
    art_fig_paint(rgba, size, f, pale, ink, 0.02f, 0.4f);
}

static void paint_flag(int size, uint8_t *o)    /* a small chequered flag */
{
    memset(o, 0, (size_t)size * size * 4);
    float q = size / 7.0f;
    pzk_stroke(o, size, size, 1.1f * q, 0.8f * q, 1.1f * q, 6.4f * q, 0.3f * q, POLE, 1);
    for (int j = 0; j < 3; j++)
        for (int i = 0; i < 4; i++) {
            float w = 0.25f * q * sinf(i * 1.3f);
            art_tint_rect(o, size, size, (1.5f + 1.2f * i) * q, (0.8f + 1.15f * j) * q + w, (2.7f + 1.2f * i) * q,
                          (1.95f + 1.15f * j) * q + w, (i + j) & 1 ? WHITE : GRAPHITE, 1);
        }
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

/* ---- the layout -------------------------------------------------------------------------------------------------- */
/* the two sheets in the room, upright or lying: a square's side on the map (0: no room) */
static float fit(box b, int lie, box *m, box *l, float *lc)
{
    float w = (lie ? G.t.h : G.t.w) + 2 * BORDER, h = (lie ? G.t.w : G.t.h) + 2 * BORDER;
    float f = 2 * fr, gap = 0.18f * ui.unit;
    int below = b.h >= b.w;
    float s = fminf(b.w, b.h), c = below ? (b.w - f) / w : (b.h - f) / h;
    float room = (below ? b.h - c * h : b.w - c * w) - 2 * f - gap;   /* what the map leaves the magnifier */
    *lc = clampf(room / LENS_ROWS, LENS_MIN * s, LENS_MAX * s);
    float side = *lc * LENS_ROWS;
    c = floorf(fminf(c, ((below ? b.h : b.w) - side - gap - 2 * f) / (below ? h : w)));
    float mw = c * w, mh = c * h;
    if (below) {
        float y = b.y + (b.h - mh - side - gap - 2 * f) / 2, lw = b.w - f;
        *m = (box){floorf(b.x + (b.w - mw) / 2), floorf(y + fr), mw, mh};
        *l = (box){floorf(b.x + (b.w - lw) / 2), floorf(y + mh + 2 * f - fr + gap), lw, side};
    } else {
        float x = b.x + (b.w - mw - side - gap - 2 * f) / 2;
        *m = (box){floorf(x + fr), floorf(b.y + (b.h - mh) / 2), mw, mh};
        *l = (box){floorf(x + mw + 2 * f - fr + gap), m->y, side, mh};
    }
    return c;
}

static void layout(box b)
{
    box m[2], l[2];
    float lc[2];
    fr = (int)fmaxf(3, 0.1f * ui.unit);
    float up = fit(b, 0, &m[0], &l[0], &lc[0]), lie = fit(b, 1, &m[1], &l[1], &lc[1]);
    turned = lie > 1.02f * up;
    int c = (int)fmaxf(4, turned ? lie : up);
    map_box = m[turned];
    lens_box = l[turned];
    lens_c = lc[turned];
    map = (view){map_box.x + BORDER * c, map_box.y + BORDER * c, (float)c};
    ui_board_used(map_box.x - fr, map_box.y - fr, map_box.w + 2 * fr, map_box.h + 2 * fr);
    ui_board_used(lens_box.x - fr, lens_box.y - fr, lens_box.w + 2 * fr, lens_box.h + 2 * fr);
    int fw = (int)lens_box.w + 2 * fr, fh = (int)lens_box.h + 2 * fr;
    if (made == c && made_w == G.t.w && made_h == G.t.h && made_t == turned && made_seed == G.t.seed &&
        frame_w == fw && frame_h == fh) return;
    made = c;
    made_w = G.t.w;
    made_h = G.t.h;
    made_t = turned;
    made_seed = G.t.seed;
    frame_w = fw;
    frame_h = fh;
    int pw = (int)map_box.w, ph = (int)map_box.h;
    map_w = pw + 2 * fr;
    map_h = ph + 2 * fr;
    uint8_t *o = ui_buf(map_w, map_h);
    art_plank(pw, ph, fr, o);
    sheet s = {o, map_w, map_h, {fr + BORDER * c, fr + BORDER * c, (float)c}, &G.t, turned};
    paint_sheet(&s, fr, fr, fr + pw, fr + ph, 0);
    tex(&t_map, map_w, map_h, o);
    big_c = (int)clampf(sqrtf(BIG_PIXELS / (G.t.w * G.t.h)), 8, lens_c);
    int bw = (int)(G.t.w * big_c), bh = (int)(G.t.h * big_c);
    if (turned) { int k = bw; bw = bh; bh = k; }
    o = ui_buf(bw, bh);
    s = (sheet){o, bw, bh, {0, 0, (float)big_c}, &G.t, turned};
    paint_sheet(&s, 0, 0, bw, bh, 1);
    tex(&t_big, bw, bh, o);
    o = ui_buf(fw, fh);
    art_plank((int)lens_box.w, (int)lens_box.h, fr, o);
    tex(&t_frame, fw, fh, o);
    int d = (int)(1.35f * lens_c) | 1;
    for (int p = 0; p <= PG_CARS; p++) {
        o = clear(d, d);
        paint_car(p, d, o);
        tex(&t_car[p], d, d, o);
    }
    float r = fmaxf(1.4f, 0.075f * lens_c);     /* a crayon's stroke, white (tinted, cut to length and laid) */
    line_w = (int)(9 * lens_c);
    line_h = (int)ceilf(2 * r) + 4;
    o = clear(line_w, line_h);
    paper_crayon(o, line_w, line_h, r + 1, line_h / 2.0f, line_w - r - 1, line_h / 2.0f, r, WHITE, 1, 5);
    tex(&t_line, line_w, line_h, o);
    d = (int)(0.6f * ui.unit) | 1;
    o = ui_buf(d, d);
    paint_flag(d, o);
    tex(&t_flag, d, d, o);
    o = clear(d, d);
    paint_car(PG_CARS, d, o);
    tex(&t_ghost, d, d, o);
    d = (int)(0.7f * 0.9f * lens_c) | 1;
    art_icon(ICON_HOURGLASS, d, ui_buf(d, d));
    tex(&t_wait, d, d, ui_buf(d, d));
}

/* ---- the race on the screen -------------------------------------------------------------------------------------- */
static void xy(const view *v, float x, float y, float *px, float *py) { to_xy(v, G.t.h, turned, x, y, px, py); }

/* a crayon's line, wd wide, from one place of the sheet to another */
static void crayon(const view *v, float x0, float y0, float x1, float y1, float wd, const uint8_t rgb[3], float a)
{
    float ax, ay, bx, by;
    xy(v, x0, y0, &ax, &ay);
    xy(v, x1, y1, &bx, &by);
    float l = hypotf(bx - ax, by - ay), k = wd / (line_h - 4);
    if (l < 0.5f || !t_line) return;
    int w = (int)fminf((float)line_w, l / k + line_h);
    SDL_Rect src = {0, 0, w, line_h};
    float len = l + 0.6f * wd;
    SDL_FRect dst = {(ax + bx - len) / 2, (ay + by - line_h * k) / 2, len, line_h * k};
    SDL_SetTextureColorMod(t_line, rgb[0], rgb[1], rgb[2]);
    SDL_SetTextureAlphaMod(t_line, (Uint8)(255 * clampf(a, 0, 1)));
    SDL_RenderCopyExF(ui.r, t_line, &src, &dst, atan2f(by - ay, bx - ax) * 180 / ART_PI, NULL, SDL_FLIP_NONE);
}

/* dashes from one place to another, the ends left free (parts of a square) */
static void dashes(const view *v, float x0, float y0, float x1, float y1, float from, float to, pzk_rgba c)
{
    float l = hypotf(x1 - x0, y1 - y0), ax, ay, bx, by;
    for (float d = from; d < l - to - 0.1f; d += 0.42f) {
        float e = fminf(d + 0.24f, l - to);
        xy(v, x0 + (x1 - x0) * d / l, y0 + (y1 - y0) * d / l, &ax, &ay);
        xy(v, x0 + (x1 - x0) * e / l, y0 + (y1 - y0) * e / l, &bx, &by);
        pzk_line(ax, ay, bx, by, fmaxf(1.5f, 0.07f * v->c), 0, c, 0);
    }
}

/* the way car p looks after `ply` turns: its last move, else the start's way (degrees, for a nose drawn upwards) */
static double heading(int ply, int p)
{
    int dx = G.t.axis ? 0 : G.t.dir, dy = G.t.axis ? G.t.dir : 0;
    for (int k = ply; k >= 0; k--) {
        const pgp_car *c = &G.pos[k].car[p];
        if (c->vx || c->vy) { dx = c->vx; dy = c->vy; break; }
    }
    float a = turned ? atan2f((float)dx, (float)dy) : atan2f((float)-dy, (float)dx);
    return a * 180 / ART_PI + 90;
}

static void car_at(const view *v, int p, float x, float y, double deg, float k, float a)
{
    float px, py, d = (v->c < 0.8f * lens_c ? 1.75f : 1.3f) * v->c * k;
    xy(v, x, y, &px, &py);
    if (p < PG_CARS) ui_shadow_flat(px, py, 0.8f * d, 0.8f * d, 0.7f * a);
    SDL_SetTextureAlphaMod(t_car[p], (Uint8)(255 * a));
    ui_put_rot(t_car[p], px, py, d, d, deg);
}

static float part_of(Uint32 el, int from, int ms) { return clampf(((float)el - from) / ms, 0, 1); }

/* the turn being shown: how far along its stroke (0..1), and out of the grass after it */
static void phase(float *go, float *spin)
{
    Uint32 el = ui_ms() - anim.t0;
    *go = anim.on ? ui_ease(part_of(el, 0, anim.ms)) : 1;
    *spin = anim.on ? part_of(el, anim.ms, SPIN_MS) : 1;
}

static int crashed(int k) { return G.pos[k + 1].car[G.pos[k].side].crashes > G.pos[k].car[G.pos[k].side].crashes; }

static int rest_ms(void)                        /* what follows the last stroke: the spin, the perfect line */
{
    const pgp_pos *p = pgp_now(&G);
    int ms = G.ply && crashed(G.ply - 1) ? SPIN_MS : 0;
    if (p->over && p->n == 1 && ideal.n) ms += PERFECT_MS;
    return ms;
}

static int moving(void) { return anim.on && (Sint32)(ui_ms() - anim.t0 - (Uint32)(anim.ms + rest_ms())) < 0; }
static int landed(void)                         /* the car is where it goes: the next to play may look and choose */
{
    int spin = G.ply && crashed(G.ply - 1) ? SPIN_MS : 0;
    return !anim.on || (Sint32)(ui_ms() - anim.t0 - (Uint32)(anim.ms + spin)) >= 0;
}

static int bots_turn(void) { return ui_bot_seats() >> pgp_now(&G)->side & 1; }

/* the car to play can only leave the road: the point it takes (straight on if it can), -1 when it has a better one;
 * where it leaves the road (sheet squares) */
static int crash_dir(const pgp_pos *p, float *x, float *y)
{
    static const uint8_t TRY[9] = {4, 1, 3, 5, 7, 0, 2, 6, 8};
    const pgp_car *c = &p->car[p->side];
    if (p->over || !pgp_must_crash(&G.t, p)) return -1;
    for (int k = 0; k < 9; k++) {
        int i = TRY[k], ex, ey;
        if (pgp_dot(&G.t, p, i) != PG_OFF) continue;
        pgp_stroke(&G.t, c->x, c->y, c->vx + PG_DX(i), c->vy + PG_DY(i), NULL, &ex, &ey);
        *x = ex / (float)PG_ONE;
        *y = ey / (float)PG_ONE;
        return i;
    }
    return -1;
}

/* the car to play at rest: it could stay where it is, but there is a point to go to (then its own is not shown, and
 * a finger on the car plays nothing: one touches it to see what it does) */
static int parked(const pgp_pos *p)
{
    const pgp_car *c = &p->car[p->side];
    if (c->vx || c->vy) return 0;
    for (int i = 0; i < 9; i++)
        if (i != 4 && pgp_dot(&G.t, p, i) == PG_FREE) return 1;
    return 0;
}

/* the point down the road for a car at rest, as the circuit begins; -1 */
static int down_road(const pgp_pos *p)
{
    int i = 4 + (G.t.axis ? 3 : 1) * G.t.dir;
    return parked(p) && pgp_dot(&G.t, p, i) == PG_FREE ? i : -1;
}

/* point i leads to a place from where the car, that fast, can only leave the road */
static int too_fast(const pgp_pos *p, int i)
{
    const pgp_car *c = &p->car[p->side];
    int vx = c->vx + PG_DX(i), vy = c->vy + PG_DY(i);
    if (pgp_dot(&G.t, p, i) != PG_FREE) return 0;
    if (!gh_known(&learner)) return pgp_best(&G.t, c->x + vx, c->y + vy, vx, vy) == PG_NEVER;
    for (int k = 0; k < 9; k++) {
        int ux = vx + PG_DX(k), uy = vy + PG_DY(k);
        if (abs(ux) <= PG_V && abs(uy) <= PG_V && pgp_stroke(&G.t, c->x + vx, c->y + vy, ux, uy, NULL, NULL, NULL) != PG_GRASS)
            return 0;
    }
    return 1;
}

/* the car the magnifier follows after `ply` turns: the person's to play, or who plays next; the winner's at the end */
static void lens_goal(int ply, float *x, float *y)
{
    const pgp_pos *p = &G.pos[ply];
    unsigned people = ((1u << p->n) - 1) & ~ui_bot_seats();
    int s = p->side;
    float ex, ey;
    if (p->over) s = __builtin_ctz(p->over);
    else if (people)
        for (int k = 0; k < p->n && !(people >> s & 1); k++) s = (s + 1) % p->n;
    const pgp_car *c = &p->car[s];
    *x = c->x + (p->over ? 0 : c->vx);
    *y = c->y + (p->over ? 0 : c->vy);
    if (s == p->side && crash_dir(p, &ex, &ey) >= 0) {   /* no way on: the car, and where it leaves the road */
        *x = (c->x + ex) / 2;
        *y = (c->y + ey) / 2;
    }
}

/* the magnifier's middle on one axis, half as long as `h`, for a place at `at` of a sheet `all` long: no more paper
 * than there is, but the nine points always in it (those on the sheet) */
static float along(float at, float h, float all)
{
    float mid = 2 * h >= all ? all / 2 : clampf(at, h, all - h), slack = fmaxf(0, h - 1.4f);
    at = clampf(at, 1, all - 1);
    return clampf(mid, at - slack, at + slack);
}

static view lens_view(void)
{
    float x, y, go = 1, spin, w = lens_box.w / lens_c / 2, h = lens_box.h / lens_c / 2, px, py;
    lens_goal(G.ply, &x, &y);
    phase(&go, &spin);
    if (go < 1 && G.ply) {
        float x0, y0;
        lens_goal(G.ply - 1, &x0, &y0);
        x = x0 + (x - x0) * go;
        y = y0 + (y - y0) * go;
    }
    px = turned ? y : x;
    py = turned ? x : G.t.h - y;
    float W = (float)(turned ? G.t.h : G.t.w), H = (float)(turned ? G.t.w : G.t.h);
    px = along(px, w, W);
    py = along(py, h, H);
    return (view){floorf(lens_box.x + lens_box.w / 2 - px * lens_c), floorf(lens_box.y + lens_box.h / 2 - py * lens_c),
                  lens_c};
}

/* one of the nine points: kind PG_FREE.., in the car's colour, k its size */
static void dot(const view *v, float x, float y, int kind, const uint8_t *ink, float k, float a, int must)
{
    float px, py, big = v->c < 0.8f * lens_c ? 1.25f : 1, d = floorf(k * big * v->c);
    Uint8 al = (Uint8)(255 * a);
    xy(v, x, y, &px, &py);
    if (kind == PG_FINISH) ui_mark_gold_a(px, py, 3 * d, a);
    if (kind == PG_FREE || kind == PG_FINISH) {
        pzk_dot(px, py, d + fmaxf(3, 0.16f * d), 0, (pzk_rgba){255, 255, 255, al}, 0);
        pzk_dot(px, py, d, 0, (pzk_rgba){ink[0], ink[1], ink[2], al}, 0);
        return;
    }
    pzk_rgba red = {204, 44, 36, al}, grey = {110, 106, 112, (Uint8)(0.8f * al)};
    if (must) ui_mark_glow(px, py, 2.2f * d);
    float q = 0.32f * d, w = fmaxf(1.5f, 0.2f * d);
    pzk_line(px - q, py - q, px + q, py + q, w, 0, kind == PG_OFF ? red : grey, 0);
    pzk_line(px - q, py + q, px + q, py - q, w, 0, kind == PG_OFF ? red : grey, 0);
}

/* a car out of the grass misses its turns: an hourglass on it */
static void draw_wait(const view *v, float x, float y)
{
    float px, py, d = floorf((v->c < 0.8f * lens_c ? 1.2f : 0.7f) * v->c);
    xy(v, x, y, &px, &py);
    pzk_dot(px, py, d + 4, 0, (pzk_rgba){255, 255, 255, 235}, 0);
    pzk_dot(px, py, d, 0, (pzk_rgba){60, 58, 66, 255}, 0);
    ui_put_c(t_wait, px, py, 0.7f * d, 0.7f * d);
}

/* everything that moves, on one of the two sheets */
static void draw_race(const view *v, int big)
{
    const pgp_pos *p = pgp_now(&G);
    float go, spin, wd = big ? 0.13f * v->c : fmaxf(2, 0.17f * v->c), x, y;
    int last = G.ply - 1;
    phase(&go, &spin);
    int run = !landed();                        /* the last car still on its way */
    if (ghost.n) {                              /* the ghost's lap, and its car at the same round */
        for (int k = 0; k < ghost.n; k++) {
            float px, py;
            crayon(v, ghost.x[k], ghost.y[k], ghost.x[k + 1], ghost.y[k + 1], 0.7f * wd, GHOST, 0.6f);
            xy(v, ghost.x[k + 1], ghost.y[k + 1], &px, &py);
            pzk_dot(px, py, floorf(1.4f * wd), 0, (pzk_rgba){GHOST[0], GHOST[1], GHOST[2], 170}, 0);
        }
    }
    for (int k = 0; k < G.ply; k++) {
        const pgp_car *c = &G.pos[k].car[G.pos[k].side], *n = &G.pos[k + 1].car[G.pos[k].side];
        float t = k == last ? go : 1;
        int what = stroke_of(k, &x, &y);
        crayon(v, c->x, c->y, c->x + (x - c->x) * t, c->y + (y - c->y) * t, wd, INK[G.pos[k].side], 0.9f);
        if (what == PG_GRASS && t >= 1) {       /* the skid, and back to the road */
            float px, py, r = 0.34f * v->c, s = k == last ? spin : 1;
            static const pzk_rgba mud = {126, 84, 44, 230};
            xy(v, x, y, &px, &py);
            for (int i = 0; i < 4; i++) {
                float a = (45 * i + 20) * ART_PI / 180;
                pzk_line(px - r * cosf(a), py - r * sinf(a), px + r * cosf(a), py + r * sinf(a),
                         fmaxf(1.5f, 0.07f * v->c), 0, mud, 0);
            }
            if (s > 0) crayon(v, x, y, x + (n->x - x) * s, y + (n->y - y) * s, 0.5f * wd, INK[G.pos[k].side], 0.6f);
        }
        if (k != last || t >= 1) {              /* each turn's end: a dot */
            float px, py;
            if (what == PG_GRASS) continue;
            xy(v, x, y, &px, &py);
            const uint8_t *i = INK[G.pos[k].side];
            pzk_dot(px, py, floorf(1.9f * wd), 0, (pzk_rgba){i[0], i[1], i[2], 255}, 0);
        }
    }
    float since = anim.on ? (float)(ui_ms() - anim.t0) - anim.ms - (rest_ms() - PERFECT_MS) : 1e6f;
    if (p->over && ideal.n && p->n == 1) {      /* the perfect lap, drawn in gold */
        static const uint8_t gold[3] = {240, 176, 24};
        float at = (anim.on ? clampf(since / PERFECT_MS, 0, 1) : 1) * ideal.n;
        for (int k = 0; k < ideal.n && k < at; k++) {
            float t = clampf(at - k, 0, 1), px, py;
            crayon(v, ideal.x[k], ideal.y[k], ideal.x[k] + (ideal.x[k + 1] - ideal.x[k]) * t,
                   ideal.y[k] + (ideal.y[k + 1] - ideal.y[k]) * t, 0.6f * wd, gold, 1);
            if (t < 1) continue;
            xy(v, ideal.x[k + 1], ideal.y[k + 1], &px, &py);
            pzk_dot(px, py, floorf(1.4f * wd), 0, (pzk_rgba){gold[0], gold[1], gold[2], 255}, 0);
        }
    }
    int choose = !p->over && landed() && !bots_turn(), must = 0;
    float beat = 0.5f + 0.5f * sinf(ui_play_ms() / 160.0f), ex = 0, ey = 0;
    const pgp_car *me = &p->car[p->side];
    if (choose && (me->vx || me->vy)) {         /* the arrow: the last move again */
        const uint8_t *i = INK[p->side];
        must = crash_dir(p, &ex, &ey) >= 0;
        if (!must)
            dashes(v, me->x, me->y, me->x + me->vx, me->y + me->vy, 0.75f, 0.35f, (pzk_rgba){i[0], i[1], i[2], 170});
    }
    if (ghost.n) {
        int r1 = p->round, r0 = G.ply ? G.pos[last].round : 0;
        if (r1 > ghost.n) r1 = ghost.n;
        if (r0 > ghost.n) r0 = ghost.n;
        float gx = ghost.x[r0] + (ghost.x[r1] - ghost.x[r0]) * go, gy = ghost.y[r0] + (ghost.y[r1] - ghost.y[r0]) * go;
        int a = r1 > 0 ? r1 - 1 : 0, b = r1 > 0 ? r1 : ghost.n > 0;
        float dx = ghost.x[b] - ghost.x[a], dy = ghost.y[b] - ghost.y[a];
        double deg = (turned ? atan2f(dx, dy) : atan2f(-dy, dx)) * 180 / ART_PI + 90;
        car_at(v, PG_CARS, gx, gy, deg, 0.95f, 0.6f);
    }
    for (int i = 0; i < p->n; i++) {            /* the cars, the one that moves last */
        int s = G.ply ? (G.pos[last].side + 1 + i) % p->n : i;
        const pgp_car *c = &p->car[s];
        float cx = c->x, cy = c->y;
        double deg = heading(G.ply, s);
        if (G.ply && s == G.pos[last].side && run) {
            const pgp_car *o = &G.pos[last].car[s];
            int what = stroke_of(last, &x, &y);
            double d0 = heading(last, s), turn_by = deg - d0;
            while (turn_by > 180) turn_by -= 360;
            while (turn_by < -180) turn_by += 360;
            cx = o->x + (x - o->x) * go;
            cy = o->y + (y - o->y) * go;
            deg = d0 + turn_by * clampf(3 * go, 0, 1);
            if (what == PG_GRASS && spin > 0) {
                float e = 1 - (1 - spin) * (1 - spin);
                cx = x + (c->x - x) * e;
                cy = y + (c->y - y) * e;
                deg += 720 * e;
            }
        }
        if (p->over >> s & 1 && !run) {
            float px, py;
            xy(v, cx, cy, &px, &py);
            ui_mark_gold(px, py, 3 * v->c);
        }
        if (choose && s == p->side) {           /* whose turn it is: a ring of light */
            float px, py;
            xy(v, cx, cy, &px, &py);
            if (must) ui_mark_glow(px, py, ((big ? 2.1f : 3.2f) + 0.5f * beat) * v->c);
            else ui_mark_gold_a(px, py, (big ? 2.1f : 3) * v->c, 0.8f);
        }
        car_at(v, s, cx, cy, deg, c->skip && !run ? 0.92f : 1, 1);
        if (c->skip && !run && !p->over) draw_wait(v, cx, cy);
    }
    if (choose) {                               /* the nine points; under a finger, the nine after them */
        const uint8_t *ink = INK[p->side];
        int still = parked(p), d = hold.on ? hold.dir : -1, can = d >= 0 && pgp_can(&G.t, p, d);
        if (can && !must) {
            int vx = me->vx + PG_DX(d), vy = me->vy + PG_DY(d), nx = me->x + vx, ny = me->y + vy;
            crayon(v, me->x, me->y, (float)nx, (float)ny, wd, ink, 0.6f);
            for (int i = 0; i < 9 && pgp_dot(&G.t, p, d) == PG_FREE; i++) {
                int ux = vx + PG_DX(i), uy = vy + PG_DY(i);
                if (abs(ux) > PG_V || abs(uy) > PG_V) continue;
                int k = pgp_stroke(&G.t, nx, ny, ux, uy, NULL, NULL, NULL);
                if (abs(nx + ux - me->x - me->vx) < 2 && abs(ny + uy - me->y - me->vy) < 2)
                    continue;                   /* (under the nine) */
                dot(v, (float)(nx + ux), (float)(ny + uy), k == PG_LINE ? PG_FINISH : k == PG_GRASS ? PG_OFF : PG_FREE,
                    ink, 0.26f, 0.6f, 0);
            }
        }
        for (int i = 0; i < 9; i++) {
            float dx = (float)(me->x + me->vx + PG_DX(i)), dy = (float)(me->y + me->vy + PG_DY(i));
            float k = d == i ? 0.56f : i != 4 ? 0.36f : me->vx || me->vy ? 0.42f : 0.24f;   /* (staying put: small) */
            int kind = pgp_dot(&G.t, p, i);
            if (still && (i == 4 || kind == PG_OFF)) continue;
            if (too_fast(p, i)) {               /* its rim red */
                float px, py, w = k * (v->c < 0.8f * lens_c ? 1.25f : 1) * v->c;
                xy(v, dx, dy, &px, &py);
                pzk_dot(px, py, w + fmaxf(5, 0.62f * w), 0, (pzk_rgba){214, 34, 26, 255}, 0);
            }
            dot(v, dx, dy, kind, ink, k, 1, must);
        }
        if (must) {                             /* too fast: off the road there, whatever one does */
            float px, py, d0 = (big ? 0.65f : 1.15f) * (1 + 0.18f * beat);
            xy(v, ex, ey, &px, &py);
            pzk_dot(px, py, floorf(1.25f * d0 * v->c), 0, (pzk_rgba){255, 255, 255, 235}, 0);
            dot(v, ex, ey, PG_OFF, ink, big ? 1.1f * d0 : 0.88f * d0, 1, 0);
            ui_animate();
        }
    }
}

static void clip(const box *b)
{
    SDL_Rect r = {(int)b->x, (int)b->y, (int)b->w, (int)b->h};
    SDL_RenderSetClipRect(ui.r, b->w > 0 ? &r : NULL);
}

static void draw(void)
{
    if (anim.on) {
        if (ui_ms() - anim.t0 < (Uint32)(anim.ms + rest_ms())) ui_animate();
        else anim.on = 0;
    }
    ui_put(t_map, map_box.x - fr, map_box.y - fr, (float)map_w, (float)map_h);
    clip(&map_box);
    draw_race(&map, 0);
    clip(&(box){0, 0, 0, 0});

    ui_put(t_frame, lens_box.x - fr, lens_box.y - fr, (float)frame_w, (float)frame_h);
    clip(&lens_box);                            /* the magnifier: its ground; the squares, the points, the edge sharp */
    view v = lens_view();
    float W = (float)(turned ? G.t.h : G.t.w), H = (float)(turned ? G.t.w : G.t.h), c = lens_c;
    ui_fill(lens_box.x, lens_box.y, lens_box.w, lens_box.h, PAPER[0], PAPER[1], PAPER[2], 255);
    ui_put(t_big, v.x0, v.y0, W * c, H * c);
    float x0 = lens_box.x, y0 = lens_box.y, x1 = x0 + lens_box.w, y1 = y0 + lens_box.h;
    float th = fmaxf(1, floorf(0.03f * c));
    for (float x = v.x0 + c * ceilf((x0 - v.x0) / c); x < x1; x += c)
        ui_fill(floorf(x), y0, th, y1 - y0, RULE[0], RULE[1], RULE[2], 120);
    for (float y = v.y0 + c * ceilf((y0 - v.y0) / c); y < y1; y += c)
        ui_fill(x0, floorf(y), x1 - x0, th, RULE[0], RULE[1], RULE[2], 120);
    static const pzk_rgba pencil = {66, 64, 70, 235}, faint = {66, 64, 70, 150};
    float ew = fmaxf(2, floorf(0.09f * c));
    for (int i = 0; i < edges; i++) {
        float ax, ay, bx, by;
        xy(&v, edge[i][0], edge[i][1], &ax, &ay);
        if (ax < x0 - c || ay < y0 - c || ax > x1 + c || ay > y1 + c) continue;
        xy(&v, edge[i][2], edge[i][3], &bx, &by);
        float l = hypotf(bx - ax, by - ay), k = l > 0 ? 0.3f * ew / l : 0;   /* a little over, so that they join */
        pzk_line(ax - (bx - ax) * k, ay - (by - ay) * k, bx + (bx - ax) * k, by + (by - ay) * k, ew, 0, pencil, 0);
    }
    for (int k = 0; k < PG_POINTS; k++) {
        float px, py;
        if (!G.t.on[k]) continue;
        xy(&v, (float)(k % PG_ROW), (float)(k / PG_ROW), &px, &py);
        if (px > x0 - 9 && py > y0 - 9 && px < x1 + 9 && py < y1 + 9) pzk_dot(px, py, floorf(0.13f * c), 0, faint, 0);
    }
    draw_race(&v, 1);
    clip(&(box){0, 0, 0, 0});

    const pgp_pos *p = pgp_now(&G);               /* the glove, in the magnifier */
    int go = p->over || !landed() || bots_turn() || hold.on ? -1 : down_road(p), show = gh_ms(&hint, go >= 0);
    if (show >= 0) {
        float x, y;
        xy(&v, (float)(p->car[p->side].x + PG_DX(go)), (float)(p->car[p->side].y + PG_DY(go)), &x, &y);
        gh_tap(x, y, 1.1f * ui.unit, show % (GH_TAPPED + 900), ui_upside(p->side) ? 180 : 0);
    }
}

/* ---- the pointer ------------------------------------------------------------------------------------------------- */
static int inside(const box *b, float x, float y)
{
    return x >= b->x && y >= b->y && x < b->x + b->w && y < b->y + b->h;
}

/* the point of the nine a finger is on, in the sheet it is over; -1 */
static int point_at(float x, float y)
{
    const pgp_pos *p = pgp_now(&G);
    const pgp_car *c = &p->car[p->side];
    int lens = inside(&lens_box, x, y), best = -1;
    if (!lens && !inside(&map_box, x, y)) return -1;
    view v = lens ? lens_view() : map;
    float bd = lens ? 0.95f * v.c : fmaxf(1.2f * v.c, 0.35f * ui.unit), px, py;
    for (int i = 0; i < 9; i++) {
        xy(&v, (float)(c->x + c->vx + PG_DX(i)), (float)(c->y + c->vy + PG_DY(i)), &px, &py);
        float d = hypotf(px - x, py - y);
        if (d < bd) { bd = d; best = i; }
    }
    return best;
}

static void press(float x, float y)
{
    if (status() != GS_PLAY || !landed()) return;
    hold.on = 1;
    hold.dir = point_at(x, y);
    if (hold.dir >= 0) ui_sound_soft(SND_TAP, 0.6f);
}

static void motion(float x, float y)
{
    if (!hold.on) return;
    hold.dir = point_at(x, y);
    ui_animate();
}

static void release(float x, float y)
{
    if (!hold.on) return;
    hold.on = 0;
    int i = status() == GS_PLAY ? point_at(x, y) : -1, out;
    float ex, ey;
    if (i == 4 && parked(pgp_now(&G))) i = -1;
    if (status() == GS_PLAY && (out = crash_dir(pgp_now(&G), &ex, &ey)) >= 0 && (i < 0 || !pgp_can(&G.t, pgp_now(&G), i)))
        i = out;                                /* no point to choose: anywhere */
    if (i < 0) return;
    int me = pgp_now(&G)->side;
    if (!play(i, 0)) { ui_sound(SND_DENY); return; }
    gh_learnt(&hint);
    if (pgp_now(&G)->car[me].past) gh_learnt(&learner);
}

/* ---- the shell's pictures ---------------------------------------------------------------------------------------- */
static void home(int player, float *fx, float *fy)   /* the first at the bottom; four: two on each side */
{
    *fx = player == 0 || player == 1 ? 0.25f : 0.75f;
    *fy = player == 0 || player == 3 ? 1 : 0;
}

/* one player: the turns so far, the perfect lap's after a flag, the ghost's; else how far round the lap the car is */
static void bar(int player, box b)
{
    const pgp_pos *p = pgp_now(&G);
    if (p->n == 1) {
        ui_count c[3] = {{NULL, p->round}, {t_flag, G.t.par}, {t_ghost, ghost.n}};
        ui_bar_fit(b, c, ghost.n ? 3 : 2, 0);
        return;
    }
    if (p->car[player].skip && !moving()) b = ui_bar_countdown(b, p->car[player].skip);   /* the turns it misses */
    float u = ui.unit, y = b.y + b.h / 2, x0 = b.x + 0.1f * u, fl = fminf(0.5f * u, 0.3f * b.w), at = 1, go, spin;
    float x1 = fminf(b.x + b.w - 0.2f * u - fl, x0 + 4.2f * u), th = fmaxf(3, floorf(0.1f * u));
    const uint8_t *i = INK[player];
    if (x1 < x0 + 0.4f * u) return;
    at = clampf(pgp_place(&G.t, p, player) / 1000.0f, 0, 1);
    phase(&go, &spin);
    if (go < 1 && G.ply) {
        float was = clampf(pgp_place(&G.t, &G.pos[G.ply - 1], player) / 1000.0f, 0, 1);
        at = was + (at - was) * go;
    }
    ui_fill(x0, floorf(y - th / 2), x1 - x0, th, 122, 122, 116, 255);
    float xc = x0 + (x1 - x0) * at;
    ui_fill(x0, floorf(y - th / 2), xc - x0, th, i[0], i[1], i[2], 255);
    pzk_dot(xc, y, floorf(0.3f * u), 0, (pzk_rgba){255, 255, 255, 255}, 0);
    pzk_dot(xc, y, floorf(0.22f * u), 0, (pzk_rgba){i[0], i[1], i[2], 255}, 0);
    ui_put(t_flag, x1 + 0.12f * u, y - fl / 2, fl, fl);
}

static void token(int player, int size, uint8_t *rgba) { paint_car(player, size, rgba); }

/* a race's lines and cars into a picture */
static void paint_race(const sheet *s, const pgp_game *g, float wd, float car)
{
    for (int k = 0; k < g->ply; k++) {
        int p = g->pos[k].side;
        const pgp_car *a = &g->pos[k].car[p], *b = &g->pos[k + 1].car[p];
        float x, y;
        mark(s, a->x, a->y, b->x, b->y, wd / 2, INK[p], 1, 40 + k);
        to_xy(&s->v, s->t->h, s->lie, b->x, b->y, &x, &y);
        pzk_ball(s->o, s->W, s->H, x, y, 0.95f * wd, INK[p], 1, 0);
    }
    int d = (int)(car * s->v.c) | 1;
    uint8_t *pic = malloc((size_t)d * d * 4);
    for (int p = 0; pic && p < pgp_now(g)->n; p++) {
        const pgp_car *c = &pgp_now(g)->car[p];
        float x, y;
        memset(pic, 0, (size_t)d * d * 4);
        paint_car(p, d, pic);
        to_xy(&s->v, s->t->h, s->lie, c->x, c->y, &x, &y);
        art_blend_rot(s->o, s->W, s->H, pic, d, d, x, y, atan2f((float)-c->vy, (float)c->vx) * 180 / ART_PI + 90);
    }
    free(pic);
}

static void thumb(int variant, int size, uint8_t *rgba)
{
    static const struct { uint32_t seed; int cars, plies; } CARD[1 + PG_SIZES] = {
        {3, 3, 27}, {5, 2, 17}, {3, 2, 25}, {6, 2, 35}};
    pgp_game *g = malloc(sizeof *g);
    int menu = variant < 0, v = variant >= PG_SIZES ? PG_LONG : variant;
    if (!g) return;
    pgp_new(g, menu ? PG_MEDIUM : v, CARD[v + 1].seed, CARD[v + 1].cars);
    for (int k = 0; k < CARD[v + 1].plies && !pgp_now(g)->over; k++) {
        int i = pgp_perfect(&g->t, pgp_now(g));
        if (i < 0 || !pgp_play(g, i)) break;
    }
    int f = (int)fmaxf(2, 0.045f * size), W = size, H = size;
    int most = g->t.h > g->t.w ? g->t.h : g->t.w;
    float c = (size - 2 * f) / (menu ? 11 : most + 2 * BORDER);
    if (!menu) {
        W = (int)(c * (g->t.w + 2 * BORDER)) + 2 * f;
        H = (int)(c * (g->t.h + 2 * BORDER)) + 2 * f;
    }
    uint8_t *o = malloc((size_t)W * H * 4), *wood = malloc((size_t)W * H * 4);
    if (o && wood) {
        art_plank(W - 2 * f, H - 2 * f, f, o);
        memcpy(wood, o, (size_t)W * H * 4);
        sheet s = {o, W, H, {f + BORDER * c, f + BORDER * c, c}, &g->t, 0};
        if (menu) {                             /* the cars from close, in a bend */
            const pgp_car *a = &pgp_now(g)->car[0];
            float x = clampf(a->x, 5.5f - BORDER, g->t.w - 5.5f + BORDER);
            float y = clampf(a->y, 5.5f - BORDER, g->t.h - 5.5f + BORDER);
            s.v.x0 = size / 2.0f - c * x;
            s.v.y0 = size / 2.0f - c * (g->t.h - y);
        }
        paint_sheet(&s, f, f, W - f, H - f, 0);
        paint_race(&s, g, fmaxf(1.8f, (menu ? 0.15f : 0.24f) * c), menu ? 1.9f : 2.6f);
        for (int y = 0; y < H; y++)             /* what ran over the frame: the frame again */
            for (int x = 0; x < W; x++)
                if (x < f || y < f || x >= W - f || y >= H - f)
                    memcpy(o + 4 * ((size_t)y * W + x), wood + 4 * ((size_t)y * W + x), 4);
        art_blend(rgba, size, size, o, W, H, (size - W) / 2, (size - H) / 2);
    }
    free(o);
    free(wood);
    free(g);
}

static int busy(void) { return moving(); }

static const game pencilgp_game = {
    .id = "pencilgp", .order = 83, .variants = PG_SIZES, .variant_first = PG_SHORT, .fill = 1,
    .players = 1 << 1 | 1 << 2 | 1 << 3 | 1 << 4, .home = home, .winners = winners,
    .thumb = thumb, .token = token, .start = start, .layout = layout, .draw = draw,
    .press = press, .motion = motion, .release = release, .undo = undo, .turn = turn, .status = status,
    .bar = bar, .script = script, .busy = busy, .history = history,
    .score = score, .par = par, .level_stars = level_stars,
};
REGISTER_GAME(pencilgp_game)
