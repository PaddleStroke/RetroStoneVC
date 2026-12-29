/*
 * Yut in RetroStone Board: the Korean race of the four sticks (the rules and the notation: yut_rules.c, yut.h; the
 * pictures and the sounds: yut_art.c).
 * The board and, under it (beside it on a wide screen), a straw mat for the sticks (game.fill). A finger put down picks
 * the sticks up and shakes them, lifted it throws them there; a tap throws them too. They fly, turn over and land one
 * after the other, side by side, so the flat sides are counted at a glance. Each throw then becomes a medallion on the
 * mat, its animal and its number: the throws waiting to be used, the one chosen in gold light. The men that can take
 * it stand in light, a golden trail showing the way each would go, short cuts and all. Men who meet ride on as a stack
 * with their number. The men waiting stand in their side's tray on the board, the men home in their player's bar.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "games/ghosthand.h"
#include "games/yut.h"
#include "games/yut_art.h"
#include "shell.h"

#define MAN 0.76f                               /* a man on the board, in steps */
#define WAITING 0.56f                           /* in its tray */
#define FLY_MS 560                              /* the first stick's flight; the others land after it */
#define NEXT_MS 95
#define SETTLE_MS 170                           /* a stick's last little hop */
#define THROW_MS (FLY_MS + 3 * NEXT_MS + SETTLE_MS)
#define POP_MS 300                              /* the medallion's way to its place */
#define SHOW_MS 850                             /* a four's, a five's: shown big first */
#define HOP_MS 190
#define GLIDE_MS 380                            /* a man sent back, or home, gliding to its place */

static ygame G;
static int step, fr, made = -1, made_trays = -1, made_mat_w, made_mat_h, made_len, made_small = -1, made_men = -1;
static float ox, oy;                            /* the board's centre */
static box mat, lay, spots;                     /* the mat; on it, where the sticks lie, where the throws wait */
static SDL_Texture *t_board, *t_mat, *t_stick[YA_FACES], *t_man[YU_SIDES], *t_small[YU_SIDES], *t_animal[YU_THROWS],
    *t_trail, *t_badge;
static float chip_d;                            /* a medallion's picture, pixels */
static uint8_t thrown[YU_MAX_EVENTS];           /* each throw's value, kept through undo: undo never throws again; a ring
                                                 * (throw k at k % its size) */
static int nthrown;
static struct { int on, k; Uint32 t0; float x, y; } roll;   /* the throw in the air: from where, its number */
static struct { int on; Uint32 t0; int value, lost; } fresh;   /* the throw just made: its medallion on its way */
static struct { int on, moved; float x, y, x0, y0, way; } hold;   /* the sticks in the hand */
static struct { int on, man, moved; float x, y; } drag;
static int sel = -1;                            /* the throw chosen among those waiting */
static ghost_hand hint[2] = {{.key = "yut/throw"}, {.key = "yut/ride"}};   /* the glove throws, then sends a man */
typedef struct { float x, y; } point;
static struct {
    int on, side, man, count, steps, heard, caught, home, met;
    point way[8];                               /* from where it stood, point by point */
    Uint32 t0;
    ypos before;
} anim;

/* ---- where things are -------------------------------------------------------------------------------------------- */
static int mover(void) { return yu_side(&G.pos, G.pos.turn); }
static int partner(int side) { return G.pos.players == 4 ? side + 2 : -1; }
static int seat_of(int side) { return yu_sides(&G.pos) == 2 ? 2 * side : side == 2 ? 3 : side; }

static point px(float u, float v)               /* steps from the board's centre to the screen */
{
    float s = ui.flipped ? -step : step;
    return (point){ox + u * s, oy + v * s};
}

static point point_px(int p)
{
    float x, y;
    ya_point(p, &x, &y);
    return px(x, y);
}

static point slot_px(int side, int man)         /* a man waiting: each its own place in the tray */
{
    float x, y;
    ya_slot(seat_of(side), man, &x, &y);
    return px(x, y);
}

static point man_px(const ypos *p, int side, int man)
{
    int at = p->at[side][man];
    return at ? point_px(at == YU_HOME ? YU_START : at) : slot_px(side, man);
}

static int upside(int side) { return ui_upside(side); }

/* the players' places round the board, for the bars: across; three, the last two on the sides; four, a corner each,
 * partners opposite */
static void home(int player, float *fx, float *fy)
{
    static const float three[3][2] = {{0.5f, 1}, {1, 0.4f}, {0, 0.4f}}, four[4][2] = {{0.9f, 1}, {0.9f, 0}, {0.1f, 0}, {0.1f, 1}};
    if (G.pos.players == 2) *fx = 0.5f, *fy = player ? 0 : 1;
    else if (G.pos.players == 3) *fx = three[player % 3][0], *fy = three[player % 3][1];
    else *fx = four[player & 3][0], *fy = four[player & 3][1];
}

/* ---- the position ------------------------------------------------------------------------------------------------ */
static void choose(void)                        /* the throw chosen: still there, else the biggest that can be used */
{
    if (sel >= 0 && G.pos.phase == YU_MOVE && G.pos.wait[sel] && yu_movable(&G.pos, sel)) return;
    sel = -1;
    if (G.pos.phase != YU_MOVE) return;
    for (int v = 0; v < YU_THROWS; v++)
        if (G.pos.wait[v] && yu_movable(&G.pos, v)) sel = v;
}

static void calm(void)
{
    anim.on = drag.on = hold.on = roll.on = fresh.on = 0;
    choose();
}

static void start(int variant)
{
    yu_new(&G, ui.players, variant == 1);
    nthrown = 0;
    sel = -1;
    calm();
}

static int status(void) { return G.pos.winner < 0 ? GS_PLAY : gs_win(G.pos.winner); }
static int turn(void) { return G.pos.turn; }
static int tumbling(void) { return roll.on && ui_ms() - roll.t0 < THROW_MS; }
static int moving(void)                         /* a man on its way */
{
    int ms = anim.steps * HOP_MS + (anim.caught || anim.home ? GLIDE_MS : 0);
    return anim.on && ui_ms() - anim.t0 < (Uint32)ms;
}
static int busy(void)                           /* (a bot's four or five is admired before it throws again) */
{
    int show = fresh.on && fresh.value >= 4 && (ui_bot_seats() >> G.pos.turn & 1);
    return moving() || tumbling() || (show && (int)(ui_ms() - fresh.t0) < SHOW_MS);
}

static unsigned winners(void)                   /* a team wins together */
{
    int w = G.pos.winner;
    return w < 0 ? 0 : G.pos.players == 4 ? 5u << (w & 1) : 1u << w;
}

/* the sticks' faces for a throw: which ones are flat side up turns with the throw's number */
static int faces(int k, int value)
{
    if (value == YU_BACK) return 1;             /* the marked one alone */
    if (value == 5) return 0;
    if (value == 1 && G.pos.back) return 2 << (k * 7 + k / 3) % 3;
    int r = (k * 5 + k / 4) % 4, m = (1 << value) - 1;
    return ((m << r) | (m >> (4 - r))) & 15;
}

static void throw_sticks(float x, float y)      /* from the hand at (x, y) */
{
    int k = G.pos.throws, v = 0;
    if (k < nthrown) v = thrown[k % YU_MAX_EVENTS];   /* thrown before an undo: the same throw again */
    else {
        for (int i = 0; i < 4; i++) v |= (ui_random(5) < 3) << i;
        v = yu_value(v, G.pos.back);
        thrown[k % YU_MAX_EVENTS] = (uint8_t)v;
        nthrown = k + 1;
    }
    int r = yu_throw(&G, v);
    if (!r) return;
    roll.on = 1;
    roll.k = k;
    roll.t0 = ui_ms();
    roll.x = x;
    roll.y = y;
    fresh.on = 1;
    fresh.t0 = roll.t0 + THROW_MS;
    fresh.value = v;
    fresh.lost = r == YT_LOST;
    drag.on = hold.on = 0;
    sel = -1;
    choose();
    for (int i = 0; i < 4; i++)                 /* the sticks land one by one */
        ya_sound(YA_CLACK, 0.75f, 0.9f + 0.09f * ((k + 3 * i) % 4), FLY_MS + i * NEXT_MS);
    if (v >= 4) ya_sound(YA_CHEER, 0.6f, v == 5 ? 1.335f : 1, THROW_MS);
    if (fresh.lost) ui_sound_later(SND_DENY, THROW_MS);
    ui_animate();
}

static void play(int man, int value, int animate)
{
    ypos before = G.pos;
    int me = mover(), from = before.at[me][man], n = 0;
    uint8_t way[8];
    int to = yu_walk(from, before.slant[me] >> man & 1, value, NULL, way, &n), r = yu_move(&G, man, value);
    if (!r) { ui_sound(SND_DENY); return; }
    memset(&anim, 0, sizeof anim);
    anim.side = me;
    anim.man = man;
    anim.before = before;
    anim.caught = r - 1;
    anim.home = to == YU_HOME;
    anim.t0 = ui_ms();
    anim.way[0] = man_px(&before, me, man);
    if (!from) anim.way[++anim.steps] = point_px(0);   /* in by the start corner */
    for (int i = 0; i < n; i++)
        if (way[i] != YU_HOME) anim.way[++anim.steps] = point_px(way[i]);
    if (!anim.steps) anim.way[++anim.steps] = point_px(YU_START);
    for (int i = 0; i < YU_MEN; i++) {
        anim.count += from ? before.at[me][i] == from : i == man;
        anim.met |= to != YU_HOME && before.at[me][i] == to;
    }
    if (!animate) {                             /* dragged there: only what follows its landing */
        anim.way[0] = anim.way[anim.steps];
        anim.steps = 0;
    }
    anim.on = 1;
    drag.on = 0;
    choose();
    ui_animate();
}

static int undo(void)
{
    if (!yu_undo(&G)) return 0;
    sel = -1;
    calm();
    return 1;
}

static int script(const char *s)
{
    int ok = yu_script(&G, s);
    for (int i = 0; i < G.n; i++)               /* its throws are the game's from now on */
        if (G.ev[i] < YU_MOVE_EV) thrown[G.past[i].throws % YU_MAX_EVENTS] = G.ev[i];
    nthrown = G.pos.throws;
    calm();
    return ok;
}

static int history(int i, char *move, int cap)
{
    if (move) yu_event_text(&G, i, move, cap);
    return G.forgot + G.n;
}

/* ---- the bot (yut_bot.c) ----------------------------------------------------------------------------------------- */
const ygame *yut_live(void) { return &G; }

int yut_show(const char *move)
{
    if (busy()) return 0;
    if (!strcmp(move, "roll")) {
        if (G.pos.phase != YU_THROW) return 0;
        throw_sticks(mat.x + mat.w / 2, mat.y + (upside(mover()) ? 0 : mat.h));
        return 1;
    }
    int man = move[0] - 'a', v = move[1] == '-' ? YU_BACK : move[1] - '0';
    if (!move[0] || move[2] || yu_dest(&G.pos, man, v) < 0) return 0;
    play(man, v, 1);
    return 1;
}

/* ---- the layout -------------------------------------------------------------------------------------------------- */
static void remake(SDL_Texture **t, int w, int h, uint8_t *o)
{
    ui_free(t);
    *t = ui_tex(w, h, o);
}

static void layout(box b)
{
    float gap = 0.2f * ui.unit, bs, bw;         /* the board's side, what both take */
    int tall = b.h >= b.w;
    if (tall) {                                 /* the mat under the board */
        float mh = clampf(b.h - b.w - gap, 0.36f * b.w, 0.56f * b.w);
        bs = fminf(b.w, b.h - mh - gap);
        bw = fminf(b.w, fmaxf(bs, 2.2f * mh));
        float y = b.y + (b.h - bs - gap - mh) / 2;
        ox = b.x + b.w / 2;
        oy = y + bs / 2;
        mat = (box){floorf(b.x + (b.w - bw) / 2), floorf(y + bs + gap), floorf(bw), floorf(mh)};
    } else {                                    /* beside it */
        float mw = clampf(b.w - b.h - gap, 0.4f * b.h, 0.62f * b.h);
        bs = fminf(b.h, b.w - mw - gap);
        float x = b.x + (b.w - bs - gap - mw) / 2;
        ox = x + bs / 2;
        oy = b.y + b.h / 2;
        mat = (box){floorf(x + bs + gap), floorf(oy - bs / 2), floorf(mw), floorf(bs)};
    }
    step = (int)(bs / (YA_SPAN + 2 * YA_FRAME));
    fr = (int)(YA_FRAME * step);
    int n = ya_board_size(step, fr), trays = yu_sides(&G.pos) == 3 ? 11 : 5;
    ox = floorf(ox - n / 2.0f) + n / 2.0f;
    oy = floorf(oy - n / 2.0f) + n / 2.0f;
    ui_board_used(ox - n / 2.0f, oy - n / 2.0f, (float)n, (float)n);
    ui_board_used(mat.x, mat.y, mat.w, mat.h);
    float in = fr + 0.075f * fminf(mat.w, mat.h);
    box m = {mat.x + in, mat.y + in, mat.w - 2 * in, mat.h - 2 * in};
    if (tall) {                                 /* the sticks at the left, the throws at the right */
        lay = (box){m.x, m.y, 0.6f * m.w, m.h};
        spots = (box){m.x + 0.6f * m.w, m.y, 0.4f * m.w, m.h};
    } else {
        lay = (box){m.x, m.y, m.w, 0.58f * m.h};
        spots = (box){m.x, m.y + 0.58f * m.h, m.w, 0.42f * m.h};
    }
    int len = (int)fminf(0.94f * lay.h, lay.w * 0.98f), men = step * 8 + ui.players;
    if (made != step || made_trays != trays) {
        uint8_t *o = malloc((size_t)n * n * 4);
        if (o) {
            ya_board(step, fr, (unsigned)trays, o);
            remake(&t_board, n, n, o);
            free(o);
        }
        int w = step < 12 ? 4 : step / 3;
        static const uint8_t gold[3] = {255, 206, 70}, edge[3] = {112, 58, 14};   /* (gold alone is lost on the wood) */
        uint8_t *q = ui_buf(w, w), *g = malloc((size_t)w * w * 4);
        art_disc(w, edge, 1, 0, q);
        if (g) {
            int e = (int)(0.7f * w) + (((int)(0.7f * w) ^ w) & 1);
            art_disc(e, gold, 1, 0, g);
            art_blend(q, w, w, g, e, e, (w - e) / 2, (w - e) / 2);
            free(g);
        }
        remake(&t_trail, w, w, q);
    }
    if (made_men != men) {
        int d = (int)(MAN * step);
        for (int s = 0; s < YU_SIDES; s++) {
            ya_man(s, partner(s), d, ui_buf(d, d));
            remake(&t_man[s], d, d, ui_buf(d, d));
        }
        d = (int)(0.42f * step) | 1;
        static const uint8_t in_c[3] = {52, 32, 22};
        static const uint8_t rim[3] = {250, 226, 170};
        uint8_t *o = ui_buf(d, d);
        art_disc(d, rim, 1, 0, o);
        int e = (int)(0.84f * d) | 1;
        uint8_t *c = malloc((size_t)e * e * 4);
        if (c) {
            art_disc(e, in_c, 1, 0, c);
            art_blend(o, d, d, c, e, e, (d - e) / 2, (d - e) / 2);
            free(c);
        }
        remake(&t_badge, d, d, o);
    }
    made = step;
    made_trays = trays;
    if (made_mat_w != (int)mat.w || made_mat_h != (int)mat.h) {
        made_mat_w = (int)mat.w;
        made_mat_h = (int)mat.h;
        uint8_t *o = malloc((size_t)made_mat_w * made_mat_h * 4);
        if (o) {
            ya_mat(made_mat_w, made_mat_h, fr, o);
            remake(&t_mat, made_mat_w, made_mat_h, o);
            free(o);
        }
        chip_d = floorf(0.92f * fminf(spots.w, spots.h));
        int d = (int)chip_d;
        for (int v = 0; v < YU_THROWS; v++) {
            ya_animal(v, d, ui_buf(d, d));
            remake(&t_animal[v], d, d, ui_buf(d, d));
        }
    }
    if (made_len != len) {
        made_len = len;
        int w = (int)(YA_STICK * len);
        for (int f = 0; f < YA_FACES; f++) {
            ya_stick(f, w, len, ui_buf(w, len));
            remake(&t_stick[f], w, len, ui_buf(w, len));
        }
    }
    int small = (int)(0.6f * ui.unit);
    if (made_small != small || made_men != men) {
        made_small = small;
        for (int s = 0; s < YU_SIDES; s++) {
            ya_man(s, partner(s), small, ui_buf(small, small));
            remake(&t_small[s], small, small, ui_buf(small, small));
        }
    }
    made_men = men;
}

/* ---- the mat ----------------------------------------------------------------------------------------------------- */
/* the latest throw: its event (-1: none yet) */
static int last_throw(void)
{
    for (int i = G.n - 1; i >= 0; i--)
        if (G.ev[i] < YU_MOVE_EV) return i;
    return -1;
}

static void put_stick(int face, float x, float y, float deg, float scale, float thin, float lift)
{
    float len = made_len * scale, w = (int)(YA_STICK * made_len) * scale * thin;
    SDL_SetTextureAlphaMod(t_stick[YA_SHADE], (Uint8)(255 * (1 - 0.45f * lift)));
    ui_put_rot(t_stick[YA_SHADE], x + (0.022f + 0.3f * lift) * made_len, y + (0.03f + 0.5f * lift) * made_len, 1.12f * w, len, deg);
    ui_put_rot(t_stick[face], x, y, w, len, deg);
}

/* where stick i of throw k lies: its place (parts of the sticks' length from the middle), its tilt */
static void stick_rest(int k, int i, float *x, float *y, float *deg)
{
    float pitch = fminf(0.235f, 0.96f * lay.w / made_len / 4);
    *deg = (art_hash(k, i) - 0.5f) * 13;
    *x = lay.x + lay.w / 2 + ((i - 1.5f) * pitch + (art_hash(k + 5, i) - 0.5f) * 0.025f) * made_len;
    *y = lay.y + lay.h / 2 + (art_hash(k + 11, i) - 0.5f) * 0.05f * made_len;
}

static int face_of(int up, int i, int flat) { return !(up >> i & 1) != !flat ? YA_ROUND : i || !G.pos.back ? YA_FLAT : YA_MARKED; }

static void draw_sticks(void)
{
    int e = last_throw(), k = e >= 0 ? G.past[e].throws : 0, up = e >= 0 ? faces(k, G.ev[e]) : 5;
    int flying = tumbling(), t = flying ? (int)(ui_ms() - roll.t0) : THROW_MS;
    if (hold.on) {                              /* in the hand: a bundle, rattling as it is shaken */
        for (int i = 0; i < 4; i++) {
            float sh = 0.05f * made_len * sinf(hold.way * 0.09f + 1.9f * i);
            put_stick(face_of(5, i, 1), hold.x + (i - 1.5f) * 0.14f * made_len + sh, hold.y - 0.16f * made_len + 0.6f * sh * (i & 1 ? 1 : -1),
                      (i - 1.5f) * 6 + 60 * sh / made_len, 1.06f, 1, 0.35f);
        }
        return;
    }
    if (flying) ui_animate();
    for (int i = 0; i < 4; i++) {
        float x, y, deg, land = FLY_MS + i * NEXT_MS, f = t / land;
        stick_rest(k, i, &x, &y, &deg);
        if (f >= 1) {                           /* down: a last little hop */
            float h = clampf((t - land) / SETTLE_MS, 0, 1), lift = 0.07f * sinf(ART_PI * h) * (1 - 0.4f * h);
            put_stick(face_of(up, i, 1), x, y - lift * made_len * 0.5f, deg + 7 * sinf(2 * ART_PI * h) * (1 - h), 1 + 0.3f * lift, 1, lift);
            continue;
        }
        float ease = 1 - (1 - f) * (1 - f), lift = sinf(ART_PI * f), phi = (1 - f) * (3 + i % 2) * ART_PI;
        float sx = roll.x + (i - 1.5f) * 0.1f * made_len, c = cosf(phi);
        float gx = sx + (x - sx) * ease, gy = roll.y + (y - roll.y) * ease - 0.42f * lift * made_len;
        put_stick(face_of(up, i, c >= 0), gx, gy, deg + (1 - ease) * (i & 1 ? 250 : -210), 1 + 0.22f * lift,
                  fmaxf(fabsf(c), 0.42f), lift);
    }
}

/* the throws waiting, the biggest first: how many; their places, their size */
static int chips(int value[YU_WAIT_MAX + 1], point at[YU_WAIT_MAX + 1], float *d)
{
    int n = 0, cols = 1;
    for (int v = YU_THROWS - 1; v >= 0; v--)
        for (int i = 0; i < G.pos.wait[v] && n < YU_WAIT_MAX; i++) value[n++] = v;
    *d = 0;
    for (int c = 1; c <= n; c++) {
        float s = fminf(spots.w / c, spots.h / ((n + c - 1) / c));
        if (s > *d + 0.5f) *d = s, cols = c;
    }
    int rows = n ? (n + cols - 1) / cols : 0;
    for (int i = 0; i < n; i++) {
        int r = i / cols, in = r == rows - 1 ? n - r * cols : cols;
        at[i].x = spots.x + spots.w / 2 + (i % cols - (in - 1) / 2.0f) * *d;
        at[i].y = spots.y + spots.h / 2 + (r - (rows - 1) / 2.0f) * *d;
    }
    *d = fminf(*d, chip_d) * 0.9f;
    return n;
}

static void put_chip(int v, float x, float y, float d, int dim)
{
    int turned = upside(mover());
    float s = turned ? -1 : 1;
    ui_shadow_flat(x, y, d, d, 0.8f);
    SDL_SetTextureColorMod(t_animal[v], dim ? 150 : 255, dim ? 150 : 255, dim ? 150 : 255);
    ui_put_rot(t_animal[v], x, y, d, d, turned ? 180 : 0);
    SDL_SetTextureColorMod(t_animal[v], 255, 255, 255);
    if (v == YU_BACK) return;
    float bx = x + s * 0.33f * d, by = y + s * 0.33f * d;
    ui_put_c(t_badge, bx, by, 0.42f * d, 0.42f * d);
    ui_number_rot(bx, by, 0.27f * d, v, 1, turned ? 180 : 0);
}

static void draw_chips(void)
{
    int value[YU_WAIT_MAX + 1], pops = fresh.on, lost = fresh.on && fresh.lost;
    point at[YU_WAIT_MAX + 1];
    float d;
    int n = chips(value, at, &d), t = fresh.on ? (int)(ui_ms() - fresh.t0) : 0;
    if (lost) {                                 /* a step back for nobody: shown, in red, then gone with the throw */
        if (t < 0) return;
        float x = spots.x + spots.w / 2, y = spots.y + spots.h / 2;
        ui_mark_glow(x, y, 1.25f * chip_d);
        put_chip(fresh.value, x, y, 0.8f * chip_d, 1);
        return;
    }
    int big = fresh.value >= 4, all = big ? SHOW_MS : POP_MS, k = -1;
    if (pops && t >= all) pops = fresh.on = 0;
    for (int i = 0; pops && i < n; i++)
        if (value[i] == fresh.value) k = i;     /* the last of its kind: the new one */
    for (int i = 0; i < n; i++) {
        if (i == k) continue;
        int first = i == 0 || value[i - 1] != value[i];
        int lit = value[i] == sel && first && !tumbling();
        if (lit) ui_mark_gold(at[i].x, at[i].y, 1.7f * d);
        put_chip(value[i], at[i].x, at[i].y, lit || n == 1 ? d : 0.84f * d, G.pos.phase == YU_MOVE && !yu_movable(&G.pos, value[i]));
    }
    if (k < 0) return;
    ui_animate();
    if (t < 0) return;
    float x0 = lay.x + lay.w / 2, y0 = lay.y + lay.h / 2, f = clampf((float)(t - (all - POP_MS)) / POP_MS, 0, 1);
    float g = ui_ease(f), s = big ? fminf(1, t / 160.0f) * (1 + 0.16f * sinf(fminf(1, t / 260.0f) * ART_PI)) * 1.25f * chip_d : 0.45f * d;
    if (big) ui_mark_gold_a(x0, y0, 2.4f * chip_d, clampf(t / 120.0f, 0, 1) * (1 - g));
    put_chip(fresh.value, x0 + (at[k].x - x0) * g, y0 + (at[k].y - y0) * g, s + (d - s) * g, 0);
}

static void draw_mat(void)
{
    ui_put(t_mat, mat.x, mat.y, (float)made_mat_w, (float)made_mat_h);
    int invite = G.pos.phase == YU_THROW && !tumbling() && !moving() && !(fresh.on && !fresh.lost) && !hold.on;
    if (invite) ui_mark_gold(lay.x + lay.w / 2, lay.y + lay.h / 2, 1.5f * fminf(lay.w, 1.15f * lay.h));
    if (fresh.on && fresh.lost && G.ev[G.n - 1] >= YU_MOVE_EV) fresh.on = 0;
    if (hold.on || (roll.on && tumbling())) {   /* the sticks above everything */
        draw_chips();
        draw_sticks();
    } else {
        draw_sticks();
        draw_chips();
        if (invite && yu_waiting(&G.pos) + (G.n && G.past[G.n - 1].turn == G.pos.turn) > 0)   /* a throw earned */
            ui_button(lay.x + lay.w / 2, lay.y + lay.h / 2, 0.42f * made_len, ICON_REPLAY, UI_LIT);
    }
}

/* ---- the board --------------------------------------------------------------------------------------------------- */
static void put_men(int side, point at, int count, float d, float lift)
{
    int up = upside(side);
    float s = up ? 1 : -1, over = 0.15f * d;
    for (int i = 0; i < count; i++)
        ui_flat_at(t_man[side], at.x, at.y + s * (lift + i * over), d, 1, up);
    if (count < 2) return;
    float x = at.x - s * 0.36f * d, y = at.y + s * (lift + (count - 1) * over + 0.34f * d), b = 0.52f * d;
    ui_put_c(t_badge, x, y, b, b);
    ui_number_rot(x, y, 0.33f * d, count, 1, up ? 180 : 0);
}

/* the men of a position but skip's (bit side * 4 + man) */
static void draw_men(const ypos *p, int skip)
{
    for (int s = 0; s < yu_sides(p); s++)
        for (int i = 0; i < YU_MEN; i++) {
            int at = p->at[s][i], n = 0;
            if (at == YU_HOME || (skip >> (s * YU_MEN + i) & 1)) continue;
            if (!at) { put_men(s, slot_px(s, i), 1, WAITING * step, 0); continue; }
            int seen = 0;
            for (int j = 0; j < YU_MEN; j++) {
                if (p->at[s][j] != at || (skip >> (s * YU_MEN + j) & 1)) continue;
                n++;
                seen |= j < i;
            }
            if (!seen) put_men(s, point_px(at), n, MAN * step, 0);
        }
}

/* the golden trail from a man to where a throw takes it, and what waits there */
static void draw_trail(int man, int value, float a)
{
    int me = mover(), n;
    uint8_t way[8];
    const ypos *p = &G.pos;
    yu_walk(p->at[me][man], p->slant[me] >> man & 1, value, NULL, way, &n);
    point q = man_px(p, me, man);
    float w = 0.16f * step;
    SDL_SetTextureAlphaMod(t_trail, (Uint8)(235 * a));
    for (int i = p->at[me][man] ? 0 : -1; i < n; i++) {
        point to = point_px(i < 0 ? 0 : way[i] == YU_HOME ? YU_START : way[i]);
        if (way[i < 0 ? 0 : i] == YU_HOME && i >= 0) {   /* out, past the corner */
            float o = ui.flipped ? -0.62f : 0.62f;
            to.x += o * step;
            to.y += o * step;
        }
        float len = hypotf(to.x - q.x, to.y - q.y);
        int dots = (int)(len / (0.19f * step) + 0.5f);
        for (int k = 1; k <= dots; k++)
            ui_put_c(t_trail, q.x + (to.x - q.x) * k / dots, q.y + (to.y - q.y) * k / dots, w, w);
        q = to;
        if (i >= 0 && way[i] == YU_HOME) break;
    }
    SDL_SetTextureAlphaMod(t_trail, 255);
}

static point target_px(int man, int value)
{
    int to = yu_dest(&G.pos, man, value);
    point q = point_px(to == YU_HOME ? YU_START : to);
    if (to == YU_HOME) {
        float o = ui.flipped ? -0.62f : 0.62f;
        q.x += o * step;
        q.y += o * step;
    }
    return q;
}

/* the men that can take the throw chosen, one for each place (bit i) */
static int choices(int value)
{
    int m = 0, all = value >= 0 && !busy() && G.pos.phase == YU_MOVE ? yu_movable(&G.pos, value) : 0;
    for (int i = 0; i < YU_MEN; i++)
        if ((all >> i & 1) && yu_first(&G.pos, mover(), i) == i) m |= 1 << i;
    return m;
}

static void draw_targets(int ch, int over)      /* over: the rings round the men sent back, above them */
{
    for (int i = 0; i < YU_MEN; i++) {
        if (!(ch >> i & 1) || (drag.on && i != drag.man)) continue;
        point q = target_px(i, sel);
        int hit = yu_takes(&G.pos, i, sel) > 0;
        if (hit && over) ui_mark_ring(q.x, q.y, 1.08f * step);
        else if (!hit && !over) ui_mark_dot(q.x, q.y, 0.44f * step);
    }
}

static void mark_last(void)                     /* where the last move began and ended */
{
    for (int i = G.n - 1; i >= 0; i--) {
        if (G.ev[i] < YU_MOVE_EV) continue;
        const ypos *b = &G.past[i];
        int man = (G.ev[i] - YU_MOVE_EV) / 8, v = (G.ev[i] - YU_MOVE_EV) % 8, from = b->at[yu_side(b, b->turn)][man];
        int to = yu_dest(b, man, v);
        point q;
        if (from) q = point_px(from), ui_mark_last_round(q.x, q.y, 1.0f * step);
        if (to != YU_HOME) q = point_px(to), ui_mark_last_round(q.x, q.y, 1.0f * step);
        return;
    }
}

/* the man on its way: point by point, then what its landing did (men sent back, or the way home to the bar) */
static void draw_anim(void)
{
    float t = (ui_ms() - anim.t0) / (float)HOP_MS;
    const ypos *b = &anim.before;
    int side = anim.side, skip = 0, from = b->at[side][anim.man];
    for (int i = 0; i < YU_MEN; i++)
        if (i == anim.man || (from && b->at[side][i] == from)) skip |= 1 << (side * YU_MEN + i);
    if (t < anim.steps) {
        int h = (int)t;
        for (; anim.heard < h; anim.heard++) ui_sound_soft(SND_MOVE, 0.5f);
        draw_men(b, skip);
        float f = t - h, e = ui_ease(f), d = MAN * step;
        point p0 = anim.way[h], p1 = anim.way[h + 1], q = {p0.x + (p1.x - p0.x) * e, p0.y + (p1.y - p0.y) * e};
        if (!from && h == 0) d *= WAITING / MAN + (1 - WAITING / MAN) * e;
        put_men(side, q, anim.count, d * (1 + 0.1f * sinf(ART_PI * f)), ui_hop(f) * step);
        ui_animate();
        return;
    }
    if (anim.heard < 100) {
        anim.heard = 100;
        ui_sound(anim.caught ? SND_CAPTURE : anim.home ? SND_PLACE : SND_MOVE);
        if (anim.met || anim.home) ya_sound(YA_JOIN, 0.5f, anim.home ? 1.335f : 1, 60);
    }
    float g = (t - anim.steps) * HOP_MS / GLIDE_MS, e = ui_ease(clampf(g, 0, 1));
    point end = anim.way[anim.steps];
    if (g >= 1 || (!anim.caught && !anim.home)) {
        anim.on = 0;
        draw_men(&G.pos, 0);
        return;
    }
    ui_animate();
    if (anim.home) {                            /* off to its player's bar (draw_homing) */
        draw_men(&G.pos, 0);
        ui_mark_gold_a(end.x, end.y, 1.6f * step, 1 - e);
        return;
    }
    for (int s = 0; s < yu_sides(b); s++)
        for (int i = 0; i < YU_MEN; i++)
            if (s != side && b->at[s][i] != G.pos.at[s][i]) skip |= 1 << (s * YU_MEN + i);
    ui_mark_gold_a(end.x, end.y, 2.1f * step, 1 - e);
    draw_men(&G.pos, skip & ~(15 << (side * YU_MEN)));
    for (int s = 0; s < yu_sides(b); s++)
        for (int i = 0; i < YU_MEN; i++) {
            if (s == side || !(skip >> (s * YU_MEN + i) & 1)) continue;
            point to = slot_px(s, i);
            put_men(s, (point){end.x + (to.x - end.x) * e, end.y + (to.y - end.y) * e}, 1, (MAN + (WAITING - MAN) * e) * step,
                    ui_hop(e) * 2.2f * step);
        }
}

static float bar_in, bar_gap;                   /* the first man home, from its bar's end; one to the next */

/* the men gone home, on their way to their player's bar: over the mat */
static void draw_homing(void)
{
    float g = ((float)(ui_ms() - anim.t0) - anim.steps * HOP_MS) / GLIDE_MS, e = ui_ease(clampf(g, 0, 1));
    if (!anim.on || !anim.home || g < 0) return;
    int up;
    box q = ui_bar_box(anim.before.turn, &up);
    float sz = 0.6f * ui.unit, d = MAN * step;  /* the hollow it fills (bar) */
    float in = bar_in + (yu_home(&G.pos, anim.side) - anim.count) * bar_gap + sz / 2;
    point end = anim.way[anim.steps], to = {up ? q.x + q.w - in : q.x + in, q.y + q.h / 2};
    put_men(anim.side, (point){end.x + (to.x - end.x) * e, end.y + (to.y - end.y) * e}, anim.count, d + (sz - d) * e,
            ui_hop(e) * 2 * step);
}

/* the glove, until its owner has done it once: a tap on the sticks; then one where the golden trail ends */
static void draw_hint(int ch)
{
    int free = status() == GS_PLAY && !busy() && !fresh.on && !(ui_bot_seats() >> G.pos.turn & 1), man = 0;
    int a = gh_ms(&hint[0], free && G.pos.phase == YU_THROW && !hold.on), b = gh_ms(&hint[1], free && ch && !drag.on);
    float deg = upside(mover()) ? 180 : 0, size = 1.1f * ui.unit;
    if (a >= 0) gh_tap(lay.x + lay.w / 2, lay.y + lay.h / 2, size, a % (GH_TAPPED + 700), deg);
    if (b < 0) return;
    while (!(ch >> man & 1)) man++;
    point q = target_px(man, sel);
    gh_tap(q.x, q.y, size, b % (GH_TAPPED + 700), deg);
}

static void draw(void)
{
    int n = ya_board_size(step, fr), me = mover(), ch = choices(sel);
    if (ui_bot_seats() >> G.pos.turn & 1) ch = 0;   /* the device's own choice */
    ui_put_rot(t_board, ox, oy, (float)n, (float)n, ui.flipped ? 180 : 0);
    if (!moving() && !ch) mark_last();         /* (the men to choose from have the light to themselves) */
    for (int i = 0; i < YU_MEN; i++)
        if ((ch >> i & 1) && (!drag.on || i == drag.man)) draw_trail(i, sel, drag.on || !(ch & (ch - 1)) ? 1 : 0.8f);
    for (int i = 0; i < YU_MEN; i++)            /* the men that can go, in light */
        if (ch >> i & 1) {
            point q = man_px(&G.pos, me, i);
            float d = G.pos.at[me][i] ? MAN : WAITING;
            if (!drag.on || drag.man == i) ui_mark_gold(q.x, q.y, 1.75f * d * step);
        }
    draw_targets(ch, 0);
    if (anim.on) draw_anim();
    else {
        int skip = 0, at = drag.on ? G.pos.at[me][drag.man] : 0, k = 0;
        if (drag.on && drag.moved)
            for (int i = 0; i < YU_MEN; i++)
                if (i == drag.man || (at && G.pos.at[me][i] == at)) skip |= 1 << (me * YU_MEN + i), k++;
        draw_men(&G.pos, skip);
        draw_targets(ch, 1);
        if (skip) put_men(me, (point){drag.x, drag.y}, k, 1.2f * MAN * step, 0.5f * step);
    }
    draw_mat();
    draw_homing();
    draw_hint(ch);
}

/* ---- the pointer ------------------------------------------------------------------------------------------------- */
static int in_box(box b, float x, float y) { return x >= b.x && y >= b.y && x < b.x + b.w && y < b.y + b.h; }

static int on_table(float x, float y)           /* the mat, or the board */
{
    float h = ya_board_size(step, fr) / 2.0f;
    return in_box(mat, x, y) || (fabsf(x - ox) < h && fabsf(y - oy) < h);
}

static int man_near(float x, float y, int value)
{
    int ch = choices(value), best = -1;
    float near = 0.62f * step;
    for (int i = 0; i < YU_MEN; i++) {          /* any of those waiting: they all start alike */
        int me = mover(), f = yu_first(&G.pos, me, i);
        if (!(ch >> f & 1)) continue;
        point q = man_px(&G.pos, me, i);
        float d = hypotf(x - q.x, y - q.y);
        if (d < near) near = d, best = G.pos.at[me][i] ? f : i;
    }
    return best;
}

static int target_near(float x, float y, int value, int man)   /* man: this one only; -1 any */
{
    int ch = man >= 0 ? 1 << man : choices(value), best = -1;
    float near = 0.62f * step;
    for (int i = 0; i < YU_MEN; i++) {
        if (!(ch >> i & 1) || yu_dest(&G.pos, i, value) < 0) continue;
        point q = target_px(i, value);
        float d = hypotf(x - q.x, y - q.y);
        if (d < near) near = d, best = i;
    }
    return best;
}

static void press(float x, float y)
{
    if (G.pos.phase == YU_OVER || busy()) return;
    if (G.pos.phase == YU_THROW) {              /* the sticks picked up */
        if (!on_table(x, y)) return;
        hold.on = 1;
        hold.moved = 0;
        hold.x = hold.x0 = x;
        hold.y = hold.y0 = y;
        hold.way = 0;
        ya_sound(YA_RATTLE, 0.35f, 1, 0);
        return;
    }
    if (in_box(mat, x, y)) {                    /* another throw chosen */
        int value[YU_WAIT_MAX + 1], best = -1;
        point at[YU_WAIT_MAX + 1];
        float d, near;
        int n = chips(value, at, &d);
        near = 0.62f * d / 0.9f;
        for (int i = 0; i < n; i++) {
            float q = hypotf(x - at[i].x, y - at[i].y);
            if (q < near) near = q, best = value[i];
        }
        if (best < 0) return;
        if (!yu_movable(&G.pos, best)) { ui_sound(SND_DENY); return; }
        sel = best;
        ui_sound(SND_TAP);
        return;
    }
    int i = man_near(x, y, sel);
    if (i >= 0) {
        drag.on = 1;
        drag.man = i;
        drag.moved = 0;
        drag.x = x;
        drag.y = y;
        return;
    }
    i = target_near(x, y, sel, -1);
    if (i >= 0) {
        gh_learnt(&hint[1]);
        play(i, sel, 1);
    } else if (on_table(x, y)) ui_sound(SND_DENY);
}

static void motion(float x, float y)
{
    if (hold.on) {
        float d = hypotf(x - hold.x, y - hold.y), beat = 0.3f * made_len;
        if ((int)((hold.way + d) / beat) != (int)(hold.way / beat))
            ya_sound(YA_RATTLE, 0.45f, 0.9f + 0.1f * ((int)(hold.way / beat) % 4), 0);
        hold.way += d;
        hold.x = x;
        hold.y = y;
        ui_animate();
        return;
    }
    if (!drag.on) return;
    if (hypotf(x - drag.x, y - drag.y) > 0.25f * step) drag.moved = 1;
    if (drag.moved) drag.x = x, drag.y = y;
    ui_animate();
}

static void release(float x, float y)
{
    if (hold.on) {                              /* thrown from there */
        hold.on = 0;
        if (G.pos.phase == YU_THROW) {
            gh_learnt(&hint[0]);
            throw_sticks(x, y);
        }
        return;
    }
    if (!drag.on) return;
    drag.on = 0;
    if (!drag.moved || target_near(x, y, sel, drag.man) >= 0) gh_learnt(&hint[1]);
    if (!drag.moved) { play(drag.man, sel, 1); return; }
    if (target_near(x, y, sel, drag.man) >= 0) { play(drag.man, sel, 0); return; }
    for (int v = 0; v < YU_THROWS; v++)         /* set down where another waiting throw takes it */
        if (v != sel && target_near(x, y, v, drag.man) >= 0) { play(drag.man, v, 0); return; }
    ui_sound(SND_DENY);
}

/* ---- the shell's pictures ---------------------------------------------------------------------------------------- */
static void bar(int player, box b)              /* its side's men: home, or the hollows they will fill */
{
    int s = yu_side(&G.pos, player), n = yu_home(&G.pos, s);
    float sz = 0.6f * ui.unit, gap = fminf(1.08f * sz, (b.w - sz) / 3), cy = b.y + b.h / 2;
    int up;
    box q = ui_bar_box(player, &up);
    if (!up) bar_in = b.x - q.x;                /* (all the bars are alike) */
    bar_gap = gap;
    if (anim.on && anim.home && anim.side == s && moving()) n -= anim.count;
    for (int i = 0; i < YU_MEN; i++) {
        SDL_SetTextureAlphaMod(t_small[s], i < n ? 255 : 64);
        ui_put(t_small[s], b.x + i * gap, cy - sz / 2, sz, sz);
    }
    SDL_SetTextureAlphaMod(t_small[s], 255);
}

/* a player's token: a man of theirs; four players: 2 and 3 have red and jade, their side's men carry both colours */
static void token(int player, int size, uint8_t *rgba) { ya_man(player % ART_PLAYERS, -1, size, rgba); }

static void thumb_man(uint8_t *o, int size, int side, int count, float x, float y, int d)
{
    uint8_t *m = malloc((size_t)d * d * 4);
    if (!m) return;
    ya_man(side, -1, d, m);
    for (int i = 0; i < count; i++) art_flat_put(o, size, size, m, d, x, y - 0.17f * d * i);
    free(m);
}

/* the menu's card and the picker's: the corner where the short cut opens, a stack on its way, the sticks just fallen,
 * the horse (with the step back: the marked stick, its arrow) */
static void thumb(int variant, int size, uint8_t *rgba)
{
    int st = (int)(size / 5.0f), f = (int)(YA_FRAME * st), n = ya_board_size(st, f), back = variant == 1;
    uint8_t *o = malloc((size_t)n * n * 4);
    if (!o) return;
    ya_board(st, f, 0, o);
    int x0 = n - size, w = size < n ? size : n;  /* its top right corner */
    if (x0 < 0) x0 = 0;
    for (int y = 0; y < w; y++) memmove(o + 4 * (size_t)y * w, o + 4 * ((size_t)y * n + x0), 4 * (size_t)w);
    art_blend(rgba, size, size, o, w, w, 0, 0);
    free(o);
    float mx = n / 2.0f - x0, my = n / 2.0f, x, y;
    int d = (int)(0.95f * st);
    static const int put[][3] = {{8, 1, 1}, {21, 0, 3}, {3, 1, 2}};
    for (int i = 0; i < 3; i++) {
        ya_point(put[i][0], &x, &y);
        thumb_man(rgba, size, put[i][1], put[i][2], mx + x * st, my + y * st, d);
    }
    int len = (int)(0.5f * size), sw = (int)(YA_STICK * len);
    uint8_t *s = malloc((size_t)sw * len * 4), *sh = calloc((size_t)sw * len, 4);
    static const float LIE[4][3] = {{0.12f, 0.70f, 12}, {0.255f, 0.69f, 3}, {0.385f, 0.71f, 14}, {0.52f, 0.71f, 6}};
    for (int i = 0; s && sh && i < 4; i++) {
        int flat = back ? i == 1 : i != 2;
        ya_stick(!flat ? YA_ROUND : back ? YA_MARKED : YA_FLAT, sw, len, s);
        for (int k = 0; k < sw * len; k++) sh[4 * k + 3] = (uint8_t)(s[4 * k + 3] * 0.4f);
        art_blend_rot(rgba, size, size, sh, sw, len, (LIE[i][0] + 0.02f) * size, (LIE[i][1] + 0.025f) * size, LIE[i][2]);
        art_blend_rot(rgba, size, size, s, sw, len, LIE[i][0] * size, LIE[i][1] * size, LIE[i][2]);
    }
    free(s);
    free(sh);
    int a = (int)(0.38f * size);
    uint8_t *m = malloc((size_t)a * a * 4);
    if (!m) return;
    ya_animal(back ? YU_BACK : 5, a, m);
    art_flat_put(rgba, size, size, m, a, 0.8f * size, 0.8f * size);
    free(m);
}

static const game yut_game = {
    .id = "yut", .order = 146, .variants = 2, .fill = 1,
    .thumb = thumb, .token = token, .start = start, .layout = layout, .draw = draw,
    .press = press, .motion = motion, .release = release, .undo = undo, .turn = turn, .status = status,
    .bar = bar, .script = script, .busy = busy, .history = history,
    .players = 1u << 2 | 1u << 3 | 1u << 4, .home = home, .winners = winners,
};
REGISTER_GAME(yut_game)
