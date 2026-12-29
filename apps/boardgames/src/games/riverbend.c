/*
 * River Bend (id riverbend) in RetroStone Board: a meadow in its walnut frame, a spring in each player's edge, the
 * river tiles and the water that runs on through them, the mills it turns (the rules and the notation:
 * riverbend_rules.c, riverbend.h; the pictures and the sounds: riverbend_art.c).
 * Under the board (beside it on a wide screen; a second one over it face to face) the player to move has a tray: the
 * three tiles, each with the water in the bed it would run through and what the move gives, "+3" in the colour of the
 * player who gets it; the crossings and the mills left. A tap on a tile lays it out in the mouth's square (the gold
 * frame) and shows the water all the way it would run; a second tap, on it or on the square, plays it. A tap on the
 * other mouth goes there. Or the tile dragged to a mouth; or the river drawn from its mouth with a finger. The mill:
 * a tap, then a tap on a free corner (the points of the bends there already shown), or dragged there.
 * Untouched before a first tile was ever laid: a hand carries one from the tray to a mouth, then one to the other mouth,
 * and the water runs. A tap on the board with nothing chosen makes the tray's tiles stir: they come first.
 * The fill room (game.fill): the board and its tray as big as they go.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "games/ghosthand.h"
#include "games/pzkit.h"
#include "games/riverbend.h"
#include "games/riverbend_art.h"
#include "shell.h"

#define FRAME 0.30f                             /* the walnut frame, in squares: the springs lie in it */
#define TRAY 1.72f                              /* the tray's depth under the board, its frame included */
#define TRAY_MOST 2.0f
#define TRAY_LEAST 1.52f                      /* two of them, face to face */
#define TRAY_SIDE 1.5f                          /* and beside it */
#define GAP 0.12f
#define MILL 0.72f                              /* a mill, in squares */
#define LAY_MS 170                              /* a tile laid, a mill built */
#define TAIL_MS 780                             /* after the last bend, the points still rising */
#define OUT_MS 620                              /* a river let out */
#define POP_MS 870                              /* "+2" over a mill */
#define SLOTS 4
#define SLOT_MILL 3

static const uint8_t KIND[3] = {RIV_NW, RIV_X, RIV_NE};   /* the tray's tiles, from the left */

static riv_game G;
static int cell, fr, tile_px;                   /* the pictures' sizes: a square, the frame, a tile in the tray */
static float ox, oy, oys[2];                    /* the meadow's top left corner; its height alone or face to face */
static struct { float x, y, w, h; int fr; } tray[2];   /* its picture, its frame around; [1] over the board (w 0: no) */
static uint32_t made;                           /* the pictures are made for this deal, these sizes */
static SDL_Texture *t_field, *t_tile[2][4], *t_flume[2], *t_water[2][4][2], *t_wheel, *t_roof[2], *t_mill[2], *t_tray,
    *t_drop;
static int chosen = -1, at_river;               /* the tray's slot chosen (-1), the mouth it is for */
/* the finger: from a slot, or from a mouth (-1) */
static struct { int on, slot, was, drag, ok; float x0, y0, x, y; } hold;
static ghost_hand hint = {.key = "riverbend/lay"}, mill_hint = {.key = "riverbend/mill"};
static Uint32 stir;                             /* the tray's tiles stir from then on (0: no) */
static struct { int on, bot, dropped; Uint32 t0; } anim;   /* the last move, played before our eyes */

/* ---- the game ---------------------------------------------------------------------------------------------------- */
static void calm(void)
{
    anim.on = 0;
    hold.on = 0;
    chosen = -1;
    const riv_pos *p = riv_now(&G);
    if (p->mouth[at_river] < 0 && p->mouth[!at_river] >= 0) at_river = !at_river;
}

static void start(int variant)
{
    riv_new(&G, variant, (uint32_t)ui_random(1 << 30));
    at_river = 0;
    calm();
}

static int status(void)
{
    const riv_pos *p = riv_now(&G);
    if (!riv_over(p)) return GS_PLAY;
    return gs_win(riv_winner(p));
}

static int turn(void) { return riv_now(&G)->side; }

static int undo(void)
{
    if (!riv_undo(&G)) return 0;
    calm();
    return 1;
}

static int script(const char *s)
{
    int ok = riv_script(&G, s);
    calm();
    return ok;
}

static int history(int i, char *move, int cap)
{
    if (move && cap >= 4 && i >= 0 && i < G.ply) riv_write(&G.pos[i], G.move[i], move);
    return G.ply;
}

/* the move a slot stands for, at a mouth; -1: none (no crossing left) */
static int slot_move_at(int slot, int river)
{
    const riv_pos *p = riv_now(&G);
    if (slot < 0 || slot >= SLOT_MILL || p->mouth[river] < 0) return -1;
    int r = p->mouth[0] == p->mouth[1] ? 0 : river, m = RIV_LAY(r, KIND[slot]);
    return riv_legal(p, m) ? m : -1;
}
static int slot_move(int slot) { return slot_move_at(slot, at_river); }

/* ---- the last move's time ---------------------------------------------------------------------------------------- */
static riv_step run_s[RIV_STEPS];               /* its water, bed by bed */
static int run_n;

static int step_ms(void) { return run_n <= 3 ? 190 : run_n <= 7 ? 150 : 115; }
static int lay_ms(void) { return anim.dropped ? 40 : anim.bot ? 2 * LAY_MS : LAY_MS; }

static int move_ms(void)                        /* all of it */
{
    int out = 0;
    for (int i = 0; i < run_n; i++) out |= run_s[i].out;
    return lay_ms() + run_n * step_ms() + (out ? OUT_MS : run_n || G.move[G.ply - 1] >= RIV_BUILD ? TAIL_MS : 0);
}

static int moving(void) { return anim.on && G.ply && (Sint32)(ui_ms() - anim.t0) < move_ms(); }
static int busy(void) { return moving(); }

/* the device's, against a person: its points sound lower and lower, the person's higher and higher */
static int rival(int player) { return (ui_bot_seats() >> player & 1) && !(ui_bot_seats() >> !player & 1); }
static void knock(int player, int nth, float volume, int at)
{
    riv_sound(RIV_SND_WHEEL, volume, rival(player) ? 0.74f - 0.05f * (nth < 6 ? nth : 6) : 1 + 0.11f * (nth < 8 ? nth : 8), at);
}

static void anim_start(int bot, int dropped)    /* the move just played; its sounds, each at its time */
{
    riv_pos p = G.pos[G.ply - 1];
    int m = G.move[G.ply - 1], won = 0;
    run_n = riv_run(&p, m, run_s);
    anim.on = 1;
    anim.bot = bot;
    anim.dropped = dropped;
    anim.t0 = ui_ms();
    int at = lay_ms(), ms = step_ms();
    if (m >= RIV_BUILD) {
        riv_sound(RIV_SND_BUILD, 0.8f, 1, at / 2);
        int b = p.bends[m - RIV_BUILD];
        for (int i = 0; i < b; i++) knock(p.mill[m - RIV_BUILD] - 1, i, 0.6f, at + 110 * i);
        return;
    }
    ui_sound(SND_PLACE);
    for (int i = 0; i < run_n; i++) {
        if (i % 2 == 0) riv_sound(RIV_SND_WATER, 0.7f, 1 + 0.03f * (i % 5), at + ms * i);
        if (run_s[i].points) {
            knock(run_s[i].player, won++, 0.75f, at + ms * i + ms / 2);
        }
        if (run_s[i].out) riv_sound(RIV_SND_SPLASH, 0.9f, run_s[i].out == 2 ? 1.4f : 1, at + ms * (i + 1));
        for (int k = 0; run_s[i].out == 1 && k < RIV_LOST; k++) knock(p.side, k, 0.6f, at + ms * (i + 1) + 260 + 110 * k);
    }
}

static int play(int m, int bot, int dropped)
{
    if (m < 0 || !riv_play(&G, m)) return 0;
    if (m < RIV_BUILD) at_river = m >> 2;       /* the mouth just moved: the next player's first thought */
    calm();
    anim_start(bot, dropped);
    return 1;
}

/* the bot's side (bots.h): the game, read-only; its move in the notation */
const riv_game *riverbend_live(void) { return &G; }

int riverbend_show(const char *move)
{
    const char *s = move;
    int m = riv_read(riv_now(&G), &s);
    return m >= 0 && !*s && play(m, 1, 0);
}

/* ---- the pictures ------------------------------------------------------------------------------------------------ */
static uint8_t *clear(int w, int h)
{
    uint8_t *o = ui_buf(w, h);
    memset(o, 0, (size_t)w * h * 4);
    return o;
}

static void tex(SDL_Texture **t, int w, int h, const uint8_t *o)
{
    ui_free(t);
    *t = ui_tex(w, h, o);
}

/* the meadow in its frame, the springs */
static void paint_board(uint8_t *o, int S, const riv_pos *p, float c, int f)
{
    int n = p->n;
    riv_paint_meadow(o, S, S, (float)f, (float)f, c, n);
    float r = 0.62f * f;
    riv_paint_spring(o, S, S, f + (p->spring + 0.5f) * c, S - 0.52f * f, r);
    riv_paint_spring(o, S, S, f + (n - 0.5f - p->spring) * c, 0.52f * f, r);
}

static void make_pictures(void)
{
    const riv_pos *p = &G.pos[0];
    int v[6] = {cell, fr, tile_px, (int)tray[0].w, (int)tray[0].h, p->n * 8 + p->spring};
    uint32_t key = 2166136261u;
    for (int i = 0; i < 6; i++) key = (key ^ (uint32_t)v[i]) * 16777619u;
    if (!key) key = 1;
    if (key == made && t_field) return;
    made = key;
    int side = p->n * cell, S = side + 2 * fr;
    uint8_t *o = ui_buf(S, S);
    art_plank(side, side, fr, o);
    paint_board(o, S, p, (float)cell, fr);
    tex(&t_field, S, S, o);
    for (int k = 0; k < 2; k++) {               /* on the board, in the tray */
        int c = k ? tile_px : cell;
        for (int t = RIV_NW; t <= RIV_X; t++) {
            o = clear(c, c);
            riv_paint_tile(o, c, c, 0, 0, (float)c, t);
            tex(&t_tile[k][t], c, c, o);
            for (int b = 0; b < 2; b++) {
                o = clear(c, c);
                riv_paint_water(o, c, c, 0, 0, (float)c, t, b);
                tex(&t_water[k][t][b], c, c, o);
            }
        }
        o = clear(c, c);
        riv_paint_flume(o, c, c, 0, 0, (float)c);
        tex(&t_flume[k], c, c, o);
    }
    int d = (int)(MILL * cell);
    o = clear(d, d);
    riv_paint_wheel(d, o);
    tex(&t_wheel, d, d, o);
    for (int i = 0; i < 2; i++) {
        o = clear(d, d);
        riv_paint_roof(i, d, o);
        tex(&t_roof[i], d, d, o);
        int e = (int)(0.92f * tile_px);
        o = clear(e, e);
        riv_paint_mill(i, e, o);
        tex(&t_mill[i], e, e, o);
    }
    d = (int)fmaxf(8, 0.62f * ui.unit);         /* the bars' points: a wheel */
    o = clear(d, d);
    riv_paint_wheel(d, o);
    tex(&t_drop, d, d, o);
    int w = (int)tray[0].w, h = (int)tray[0].h, f = tray[0].fr, lie = w > h;
    float iw = (float)(w - 2 * f), ih = (float)(h - 2 * f), pitch = (lie ? iw : ih) / SLOTS, gap = 0.05f * cell;
    static const float TONE[3] = {0.62f, 0.58f, 0.55f};
    o = ui_buf(w, h);
    art_plank(w - 2 * f, h - 2 * f, f, o);
    for (int i = 0; i < SLOTS; i++)
        art_inlay(o, w, h, f + gap + (lie ? i * pitch : 0), f + gap + (lie ? 0 : i * pitch),
                  (lie ? pitch : iw) - 2 * gap, (lie ? ih : pitch) - 2 * gap, 0.1f * cell, TONE,
                  fmaxf(1, 0.02f * cell));
    tex(&t_tray, w, h, o);
}

static void layout(box b)
{
    int n = riv_now(&G)->n;
    float side = n + 2 * FRAME, up = fminf(b.w / side, b.h / (side + GAP + TRAY));
    float lie = fminf(b.h / side, b.w / (side + GAP + TRAY_SIDE));
    int beside = lie > up;
    cell = (int)fmaxf(8, floorf(beside ? lie : up));
    fr = (int)fmaxf(3, FRAME * cell);
    float S = (float)(n * cell + 2 * fr), gap = floorf(GAP * cell), bx, by, room = (beside ? b.w : b.h) - S;
    int two = !beside && room >= 2 * (TRAY_LEAST * cell + gap);
    float deep = floorf(fminf((beside ? TRAY_SIDE * 1.1f : TRAY_MOST) * cell, (two ? room / 2 : room) - gap));
    memset(tray, 0, sizeof tray);
    if (beside) {
        bx = floorf(b.x + (b.w - S - gap - deep) / 2);
        by = floorf(b.y + (b.h - S) / 2);
        tray[0].x = bx + S + gap;
        tray[0].y = by;
        tray[0].w = deep;
        tray[0].h = S;
        ui_board_used(bx, by, S + gap + deep, S);
    } else {
        bx = floorf(b.x + (b.w - S) / 2);
        by = floorf(b.y + (b.h - S - gap - deep) / 2);
        tray[0].x = bx;
        tray[0].w = S;
        tray[0].h = deep;
        ui_board_used(bx, by, S, S + gap + deep);
        if (two) tray[1] = tray[0];
    }
    tray[0].fr = tray[1].fr = (int)fmaxf(3, 0.11f * cell);
    tile_px = (int)fminf(1.08f * cell, (beside ? S / SLOTS : deep) - 2 * tray[0].fr - 0.5f * cell);
    ox = bx + fr;
    oys[0] = by + fr;
    oys[1] = two ? floorf(b.y + (b.h - S) / 2) + fr : oys[0];
    make_pictures();
}

/* where the board lies now: with its tray under it, or between the two of face to face */
static void place(void)
{
    oy = oys[ui.f2f != 0];
    if (tray[0].w < tray[0].h) return;          /* beside it */
    float S = (float)(G.pos[0].n * cell + 2 * fr), gap = floorf(GAP * cell);
    tray[0].y = oy - fr + S + gap;
    tray[1].y = oy - fr - gap - tray[1].h;
}

/* ---- the board on the screen ------------------------------------------------------------------------------------- */
/* a point of the valley (in squares from its bottom left corner) on the screen */
static void at_point(float gx, float gy, float *x, float *y)
{
    int n = G.pos[0].n;
    *x = ox + (ui.flipped ? n - gx : gx) * cell;
    *y = oy + (ui.flipped ? gy : n - gy) * cell;
}

static void at_cell(int c, float *x, float *y)  /* a square's centre */
{
    int n = G.pos[0].n;
    at_point(c % n + 0.5f, c / n + 0.5f, x, y);
}

static void at_corner(int k, float *x, float *y) { at_point((float)(k % 8), (float)(k / 8), x, y); }

static void at_way(const riv_step *s, int out, float f, float *x, float *y)   /* a point of the water in a square */
{
    float u, v;
    int n = G.pos[0].n;
    riv_along(s->in, out, f, &u, &v);
    at_point(s->cell % n + u, s->cell / n + 1 - v, x, y);
}

static void to_valley(float x, float y, float *gx, float *gy)
{
    int n = G.pos[0].n;
    *gx = (x - ox) / cell;
    *gy = n - (y - oy) / cell;
    if (ui.flipped) { *gx = n - *gx; *gy = n - *gy; }
}

static int hit_mouth(float x, float y, float slack)   /* the river whose mouth is there (the nearest); -1 */
{
    const riv_pos *p = riv_now(&G);
    int best = -1;
    float least = slack * cell;
    for (int i = 0; i < 2; i++) {
        int r = i ? !at_river : at_river;       /* one square for both: the one chosen */
        if (p->mouth[r] < 0) continue;
        float cx, cy;
        at_cell(p->mouth[r], &cx, &cy);
        float d = fmaxf(fabsf(x - cx), fabsf(y - cy));
        if (d < least) { least = d; best = r; }
    }
    return best;
}

static int hit_corner(float x, float y)         /* the inner corner nearest to it; -1 */
{
    float gx, gy;
    int n = G.pos[0].n;
    to_valley(x, y, &gx, &gy);
    int cx = (int)lroundf(gx), cy = (int)lroundf(gy);
    if (cx < 1 || cy < 1 || cx >= n || cy >= n || hypotf(gx - cx, gy - cy) > 0.55f) return -1;
    return riv_corner(cx, cy);
}

static int bots_turn(void) { return ui_bot_seats() >> turn() & 1; }
/* whose tray it is: the player to move's; while the device moves, the person's */
static int tray_player(void) { return bots_turn() && !(ui_bot_seats() >> !turn() & 1) ? !turn() : turn(); }
static double reading(void) { return ui.f2f && ui_upside(turn()) ? 180 : 0; }   /* which way up the digits stand */

/* the tray drawn or touched now: the upper one for the upper player face to face, when there is one */
static int tray_now(void) { return ui.f2f && ui_upside(tray_player()) && tray[1].w > 0; }
static int tray_turned(void) { return ui.f2f && ui_upside(tray_player()); }

static void slot_at(int i, float *x, float *y, float *w, float *h)   /* a slot's centre and size */
{
    int k = tray_now(), f = tray[k].fr, lie = tray[k].w > tray[k].h;
    float iw = tray[k].w - 2 * f, ih = tray[k].h - 2 * f;
    if (tray_turned()) i = SLOTS - 1 - i;
    *w = lie ? iw / SLOTS : iw;
    *h = lie ? ih : ih / SLOTS;
    *x = tray[k].x + f + *w * (lie ? i + 0.5f : 0.5f);
    *y = tray[k].y + f + *h * (lie ? 0.5f : i + 0.5f);
}

static int hit_slot(float x, float y)
{
    for (int i = 0; i < SLOTS; i++) {
        float cx, cy, w, h;
        slot_at(i, &cx, &cy, &w, &h);
        if (fabsf(x - cx) <= w / 2 && fabsf(y - cy) <= h / 2 + 0.1f * cell) return i;
    }
    return -1;
}

/* "+3" on a pill in the player's colour, h its digits' height; a: 0..1 */
static void gain(float x, float y, float h, int n, int player, float a, double deg)
{
    float s = deg != 0 ? -1.0f : 1.0f, w = ui_number_w(n, h), arm = 0.52f * h, t = fmaxf(1.5f, 0.15f * h);
    float gap = 0.12f * h, full = arm + gap + w, d = 1.42f * h, half = fmaxf(0, full / 2 - 0.12f * h);
    const uint8_t *k = RIV_INK[player];
    static const uint8_t CREAM[3] = {255, 250, 236};
    pzk_rgba rim = {255, 250, 236, (Uint8)(255 * a)}, in = {k[0], k[1], k[2], (Uint8)(255 * a)};
    for (int i = 0; i < 2; i++) {
        float e = i ? d : d + fmaxf(2, 0.2f * h);
        pzk_dot(x - half, y, e, 0, i ? in : rim, 0);
        pzk_dot(x + half, y, e, 0, i ? in : rim, 0);
        pzk_line(x - half, y, x + half, y, e, 0, i ? in : rim, 0);
    }
    float px = x - s * (full - arm) / 2;        /* the plus: the same either way up */
    ui_fill(px - arm / 2, y - t / 2, arm, t, 255, 250, 236, (Uint8)(255 * a));
    ui_fill(px - t / 2, y - arm / 2, t, arm, 255, 250, 236, (Uint8)(255 * a));
    float nx = x + s * (full - w) / 2;
    if (deg != 0) ui_number_rot(nx, y, h, n, 1, deg);
    else ui_number_ex(nx, y, h, n, CREAM, (Uint8)(255 * a), 0);
}

static void put_alpha(SDL_Texture *t, float x, float y, float d, float a)
{
    SDL_SetTextureAlphaMod(t, (Uint8)(255 * clampf(a, 0, 1)));
    ui_put_c(t, x, y, d, d);
    SDL_SetTextureAlphaMod(t, 255);
}

/* a mill: its wheel turning (n bends of water round it), its roof */
static void mill_at(int player, float x, float y, float d, int n, float push, float a)
{
    ui_shadow_flat(x, y, 0.8f * d, 0.8f * d, a);
    float deg = n ? fmodf(ui_ms() * 0.022f * n, 360) : 0;
    SDL_SetTextureAlphaMod(t_wheel, (Uint8)(255 * a));
    ui_put_rot(t_wheel, x, y, d, d, deg + push);
    SDL_SetTextureAlphaMod(t_wheel, 255);
    put_alpha(t_roof[player], x, y, d, a);
}

/* a tile looks the same turned half round, but its bends change places: the one to paint on a flipped board */
static int bed_shown(int tile, int bed) { return ui.flipped && tile != RIV_X ? !bed : bed; }

/* ---- the water --------------------------------------------------------------------------------------------------- */
static void water_bed(const riv_pos *p, const riv_step *s, float a)   /* a bed full */
{
    float x, y;
    int t = p->tile[s->cell];
    at_cell(s->cell, &x, &y);
    put_alpha(t_water[0][t][bed_shown(t, riv_bed(t, s->in))], x, y, (float)cell, a);
}

/* the water on its way through a square: from its side to f of the way, a white head */
static void water_part(const riv_pos *p, const riv_step *s, float f)
{
    int t = p->tile[s->cell], out = riv_out(t, s->in);
    float wd = 2 * (t == RIV_X && riv_bed(t, s->in) ? RIV_FLUME_R : RIV_WATER_R) * cell, x, y, x1, y1;
    pzk_rgba c = {RIV_BLUE[0], RIV_BLUE[1], RIV_BLUE[2], 255}, foam = {RIV_FOAM[0], RIV_FOAM[1], RIV_FOAM[2], 235};
    const int K = 8;
    at_way(s, out, 0, &x, &y);
    for (int i = 1; i <= K; i++) {
        at_way(s, out, f * i / K, &x1, &y1);
        pzk_line(x, y, x1, y1, wd, 0, c, 0);
        pzk_dot(x1, y1, wd, 0, i == K ? foam : c, 0);
        x = x1;
        y = y1;
    }
    at_way(s, out, f * 0.94f, &x, &y);
    pzk_dot(x, y, 0.8f * wd, 0, c, 0);
    if (t == RIV_X && !riv_bed(t, s->in)) {     /* it goes under the flume */
        at_cell(s->cell, &x, &y);
        ui_put_c(t_flume[0], x, y, (float)cell, (float)cell);
        if (p->wet[s->cell] >> 1 & 1) ui_put_c(t_water[0][t][1], x, y, (float)cell, (float)cell);
    }
}

/* small lights that go down the river: which way it runs */
static void glints(const riv_pos *p, const riv_step *s, int k, float a)
{
    int t = p->tile[s->cell], out = riv_out(t, s->in), under = t == RIV_X && !riv_bed(t, s->in);
    float x, y, x1, y1, go = ui_ms() / 1100.0f;
    for (int i = 0; i < 2; i++) {
        float f = fmodf(go + 0.5f * i + 0.31f * (k % 7), 1), off = (i ? 0.045f : -0.04f) * cell;
        if (f > 0.86f || (under && f > 0.18f && f < 0.7f)) continue;
        at_way(s, out, f, &x, &y);
        at_way(s, out, f + 0.13f, &x1, &y1);
        float l = hypotf(x1 - x, y1 - y), nx = l > 0 ? -(y1 - y) / l * off : 0, ny = l > 0 ? (x1 - x) / l * off : 0;
        float e = a * 0.75f * sinf(ART_PI * f / 0.86f);
        pzk_line(x + nx, y + ny, x1 + nx, y1 + ny, fmaxf(1.4f, 0.032f * cell), 0,
                 (pzk_rgba){255, 255, 255, (Uint8)(255 * e)}, 0);
    }
}

/* a river let out: over the frame, off the board */
static void spill(const riv_pos *p, const riv_step *s, float a)
{
    float x, y, x0, y0;
    int out = riv_out(p->tile[s->cell], s->in);
    at_way(s, out, 1, &x, &y);
    at_way(s, out, 0.9f, &x0, &y0);
    float l = hypotf(x - x0, y - y0), dx = l > 0 ? (x - x0) / l : 0, dy = l > 0 ? (y - y0) / l : 0;
    float wd = 2 * RIV_WATER_R * cell;
    if (fabsf(dx) > fabsf(dy)) dy = 0; else dx = 0;
    float L = 0.92f * fr;
    pzk_rgba c = {RIV_BLUE[0], RIV_BLUE[1], RIV_BLUE[2], (Uint8)(255 * a)},
             foam = {RIV_FOAM[0], RIV_FOAM[1], RIV_FOAM[2], (Uint8)(230 * a)};
    pzk_line(x, y, x + dx * L, y + dy * L, wd * 1.12f, 0, foam, 0);
    pzk_line(x, y, x + dx * L, y + dy * L, wd * 0.9f, 0, c, 0);
    for (int i = -2; i <= 2; i++)               /* spray at the brink */
        pzk_dot(x + dx * L + dy * i * 0.3f * wd, y + dy * L + dx * i * 0.3f * wd,
                wd * (0.34f + 0.08f * sinf(ui_ms() / 130.0f + 2 * i)), 0, foam, 0);
}

/* the tiles, then the rivers as far as they have come: `skip` a tile still in the air (-1), the move's own steps
 * [0, done) full, the next one `part` of the way (done < 0: all as it stands) */
static void draw_rivers(const riv_pos *now, const riv_pos *was, int skip, int done, float part)
{
    float x, y;
    int cells = now->n * now->n;
    for (int c = 0; c < cells; c++) {
        if (!now->tile[c] || c == skip) continue;
        at_cell(c, &x, &y);
        ui_put_c(t_tile[0][now->tile[c]], x, y, (float)cell, (float)cell);
    }
    riv_step s[RIV_STEPS];
    const riv_pos *p = done < 0 ? now : was;
    for (int over = 0; over < 2; over++) {      /* the beds, the flumes, then what runs in the flumes */
        for (int r = 0; r < 2 - p->met; r++) {   /* met: one river from spring to spring */
            int k = riv_course(p, r, s);
            for (int i = 0; i < k; i++) {
                int t = now->tile[s[i].cell], high = t == RIV_X && riv_bed(t, s[i].in);
                if (high == over) { water_bed(now, &s[i], 1); glints(now, &s[i], i, 1); }
                if (s[i].out && !over) spill(now, &s[i], 1);
            }
        }
        for (int i = 0; i < done; i++) {
            int t = now->tile[run_s[i].cell], high = t == RIV_X && riv_bed(t, run_s[i].in);
            if (high == over) { water_bed(now, &run_s[i], 1); glints(now, &run_s[i], i, 1); }
            if (run_s[i].out == 1 && !over) spill(now, &run_s[i], 1);
        }
        for (int c = 0; !over && c < cells; c++) {
            if (now->tile[c] != RIV_X || c == skip) continue;
            at_cell(c, &x, &y);
            ui_put_c(t_flume[0], x, y, (float)cell, (float)cell);
        }
    }
    if (done >= 0 && done < run_n && part > 0) water_part(was->tile[run_s[done].cell] ? was : now, &run_s[done], part);
}

/* round the square the tray's tiles go to */
static void gold_frame(float x, float y, float pulse)
{
    float g = fmaxf(2, 0.055f * cell), h = 0.5f * cell - g / 2;
    for (int k = 0; k < 2; k++) {
        float w = k ? g : g + 2;
        pzk_rgba c = k ? (pzk_rgba){255, (Uint8)(196 + 34 * pulse), 60, 255} : (pzk_rgba){70, 40, 10, 190};
        for (int e = -1; e <= 1; e += 2) {
            pzk_line(x - h - g / 2, y + e * h, x + h + g / 2, y + e * h, w, 0, c, 0);
            pzk_line(x + e * h, y - h - g / 2, x + e * h, y + h + g / 2, w, 0, c, 0);
        }
    }
}

/* a mouth: the water waiting at the side of its empty square, an arrow into it */
static void draw_mouth(const riv_pos *p, int r, int lit)
{
    if (p->mouth[r] < 0) return;
    float x, y, x0, y0, x1, y1, pulse = 0.5f + 0.5f * sinf(ui_ms() / 260.0f);
    riv_step s = {(int8_t)r, p->mouth[r], (int8_t)p->in[r], -1, 0, 0, 0};
    at_cell(p->mouth[r], &x, &y);
    if (lit) gold_frame(x, y, pulse);
    at_way(&s, s.in ^ 2, 0, &x0, &y0);
    float d = 2 * RIV_WATER_R * cell * (1.05f + 0.1f * pulse);
    at_way(&s, s.in ^ 2, 0.07f, &x1, &y1);
    pzk_dot(x1, y1, d + fmaxf(2, 0.06f * cell), 0, (pzk_rgba){RIV_FOAM[0], RIV_FOAM[1], RIV_FOAM[2], 235}, 0);
    pzk_dot(x1, y1, d, 0, (pzk_rgba){RIV_BLUE[0], RIV_BLUE[1], RIV_BLUE[2], 255}, 0);
    float dx = (x - x0) * 2 / cell, dy = (y - y0) * 2 / cell, q = 0.11f * cell, w = fmaxf(2, 0.05f * cell);
    float tip = (0.40f + 0.05f * pulse) * cell; /* the arrow: this way */
    pzk_rgba c = {255, 255, 255, lit ? 245 : 170};
    x1 = x0 + dx * tip;
    y1 = y0 + dy * tip;
    pzk_line(x1, y1, x1 - dx * q + dy * q, y1 - dy * q + dx * q, w, 0, c, 0);
    pzk_line(x1, y1, x1 - dx * q - dy * q, y1 - dy * q - dx * q, w, 0, c, 0);
    pzk_dot(x1, y1, w, 0, c, 0);
}

/* what a move gives each player */
static void gives(int m, int v[2])
{
    riv_pos p = *riv_now(&G);
    v[0] = -p.points[0];
    v[1] = -p.points[1];
    riv_make(&p, m);
    v[0] += p.points[0];
    v[1] += p.points[1];
}

/* the tile chosen, laid out in its square, and the water all the way it would run; what each mill gets */
static void draw_ghost(int m)
{
    riv_pos p = *riv_now(&G);
    riv_step s[RIV_STEPS];
    int c = p.mouth[m >> 2], k;
    float x, y, a = 0.80f + 0.14f * sinf(ui_ms() / 210.0f);
    k = riv_run(&p, m, s);
    at_cell(c, &x, &y);
    ui_put_c(t_tile[0][p.tile[c]], x, y, (float)cell, (float)cell);
    if (p.tile[c] == RIV_X) ui_put_c(t_flume[0], x, y, (float)cell, (float)cell);
    for (int i = 0; i < k; i++) {
        water_bed(&p, &s[i], a);
        glints(&p, &s[i], i, 1);
        if (s[i].out == 1) spill(&p, &s[i], a);
    }
    gold_frame(x, y, 1);
}

static void draw_ghost_gains(int m)             /* over the mills */
{
    riv_pos p = *riv_now(&G);
    riv_step s[RIV_STEPS];
    int me = p.side, k = riv_run(&p, m, s), sum[RIV_CORNERS] = {0};
    float x, y, h = 0.27f * cell;
    for (int i = 0; i < k; i++) {
        if (s[i].corner >= 0) sum[s[i].corner] += s[i].points;
        if (s[i].out != 1) continue;
        int out = riv_out(p.tile[s[i].cell], s[i].in);
        at_way(&s[i], out, 1, &x, &y);
        gain(x, y, h, RIV_LOST, !me, 1, reading());
    }
    for (int i = 0; i < RIV_CORNERS; i++)
        if (sum[i]) {
            at_corner(i, &x, &y);
            gain(x, y, h, sum[i], p.mill[i] - 1, 1, reading());
        }
}

/* ---- the tray ---------------------------------------------------------------------------------------------------- */
static void badge(float x, float y, float d, int n, double deg)   /* how many are left, on a dark disc */
{
    pzk_dot(x, y, d + 2, 0, (pzk_rgba){236, 214, 170, 255}, 0);
    pzk_dot(x, y, d, 0, (pzk_rgba){52, 34, 22, 255}, 0);
    ui_number_rot(x, y, 0.64f * d, n, 1, deg);
}

static void draw_tray(void)
{
    const riv_pos *p = riv_now(&G);
    int k = tray_now(), who = tray_player(), live = !moving() && status() == GS_PLAY && !bots_turn();
    double deg = tray_turned() ? 180 : 0;
    float s = deg != 0 ? -1.0f : 1.0f, x, y, w, h;
    ui_put_rot(t_tray, tray[k].x + tray[k].w / 2, tray[k].y + tray[k].h / 2, tray[k].w, tray[k].h, deg);
    for (int i = 0; i < SLOTS; i++) {
        slot_at(i, &x, &y, &w, &h);
        float d = (float)tile_px, room = h - d, ty = y - s * (room / 2 - fminf(0.11f * cell, room / 4));
        float by = y + s * (h / 2 - fminf(0.27f * cell, (room - 0.04f * cell) / 2));   /* the badges' row */
        int left = i == SLOT_MILL ? p->hand[who] : KIND[i] == RIV_X ? p->flumes[who] : 1, m = -1;
        float a = left && live ? 1 : live ? 0.35f : 0.6f;
        int st = stir ? (int)(ui_ms() - stir) - 70 * i : -1;
        if (live && left && st >= 0 && st < 420) d *= 1 + 0.16f * sinf(ART_PI * st / 420);
        if (chosen == i && live) {              /* chosen: in gold */
            pzk_rgba gold = {255, 206, 70, 255};
            float q = d / 2 + 0.06f * cell, g = fmaxf(2, 0.07f * cell);
            for (int e = -1; e <= 1; e += 2) {
                pzk_line(x - q - g / 2, ty + e * q, x + q + g / 2, ty + e * q, g, 0, gold, 0);
                pzk_line(x + e * q, ty - q - g / 2, x + e * q, ty + q + g / 2, g, 0, gold, 0);
            }
        }
        if (i == SLOT_MILL) put_alpha(t_mill[who], x, ty, 0.92f * d, a);
        else {
            int t = KIND[i];
            put_alpha(t_tile[1][t], x, ty, d, a);
            m = live ? slot_move(i) : -1;
            int bed = m >= 0 ? bed_shown(t, riv_bed(t, p->in[m >> 2])) : -1;   /* the bed the river would take */
            if (bed == 0) put_alpha(t_water[1][t][0], x, ty, d, a);
            if (t == RIV_X) put_alpha(t_flume[1], x, ty, d, a);
            if (bed == 1) put_alpha(t_water[1][t][1], x, ty, d, a);
        }
        if (i == SLOT_MILL || KIND[i] == RIV_X)
            badge(x + s * (d / 2 - 0.04f * cell), ty - s * (d / 2 - 0.06f * cell), 0.4f * cell, left, deg);
        if (m < 0) continue;
        int v[2];
        gives(m, v);
        float g = 0.25f * cell, dx = v[0] && v[1] ? 0.36f * cell : 0;
        if (v[who]) gain(x - s * dx, by, g, v[who], who, 1, deg);
        if (v[!who]) gain(x + s * dx, by, g, v[!who], !who, 1, deg);
    }
}

/* ---- the hand that shows how ------------------------------------------------------------------------------------- */
#define SHOW_MS 4300
#define LATER 2600
/* what it lays at that mouth: the tile that gives its player most, the river kept in the valley; -1 none */
static int show_slot(int river)
{
    int best = -1, top = -99;
    for (int i = 0; i < SLOT_MILL; i++) {
        int v[2], m = slot_move_at(i, river), me = turn();
        if (m < 0) continue;
        gives(m, v);
        int worth = 2 * (v[me] - v[!me]) + (KIND[i] != RIV_X);   /* (a bend rather than a scarce crossing) */
        if (worth > top) { top = worth; best = i; }
    }
    return best;
}

/* before the mills are drawn (over 0): the tile in its square; after everything (1): the hand */
static void show_how(int ms, int over)
{
    int k = ms / SHOW_MS, river = k & 1 ? !at_river : at_river, slot = show_slot(river);
    if (slot < 0) slot = show_slot(river = !river);
    if (slot < 0) return;
    ms %= SHOW_MS;
    int m = slot_move_at(slot, river), lies = ms >= 1700 && ms < 3500;
    float x0, y0, x1, y1, w, h, deg = ui_upside(turn()) ? 180 : 0, size = 0.95f * cell;
    if (!over) {
        if (lies) draw_ghost(m);
        return;
    }
    if (lies) draw_ghost_gains(m);
    slot_at(slot, &x0, &y0, &w, &h);
    at_cell(riv_now(&G)->mouth[river], &x1, &y1);
    float go = gh_go(ms, 850, 1700), in = gh_go(ms, 0, 500), out = gh_go(ms, 1950, 2350);
    float down = gh_go(ms, 520, 640) * (1 - gh_go(ms, 1750, 1880)), e = deg != 0 ? -1.0f : 1.0f;
    float x = x0 + (x1 - x0) * go, y = y0 + (y1 - y0) * go, away = (1 - in + 0.7f * out) * size;
    if (ms >= 640 && ms < 1700) {
        put_alpha(t_tile[1][KIND[slot]], x, y, (float)tile_px, 0.85f);
        if (KIND[slot] == RIV_X) put_alpha(t_flume[1], x, y, (float)tile_px, 0.85f);
    }
    gh_draw(x + e * 0.4f * away, y + e * away, size, down, in * (1 - out), deg);
}

/* later, once: a mill can be built where the water bends already. The corner that gives most at once; -1: none, or the
 * person has built one */
static int show_corner(void)
{
    const riv_pos *p = riv_now(&G);
    int best = -1, v[RIV_MOVES], n;
    if (G.ply < 4 || p->hand[p->side] < RIV_HAND || gh_known(&mill_hint) || !gh_known(&hint)) return -1;
    n = riv_moves(p, v);
    for (int i = 0; i < n; i++)
        if (v[i] >= RIV_BUILD && p->bends[v[i] - RIV_BUILD] > (best < 0 ? 0 : p->bends[best])) best = v[i] - RIV_BUILD;
    return best;
}

static void ring_of(int k, const riv_step *s, int n, int *nth, int all, float f, float a);

static void show_mill(int k, int ms)
{
    float x0, y0, x1, y1, w, h, deg = ui_upside(turn()) ? 180 : 0, size = 0.95f * cell;
    ms %= SHOW_MS;
    slot_at(SLOT_MILL, &x0, &y0, &w, &h);
    at_corner(k, &x1, &y1);
    float go = gh_go(ms, 850, 1700), in = gh_go(ms, 0, 500), out = gh_go(ms, 1950, 2350), a = 1 - gh_go(ms, 3300, 3600);
    float down = gh_go(ms, 520, 640) * (1 - gh_go(ms, 1750, 1880)), e = deg != 0 ? -1.0f : 1.0f;
    float x = x0 + (x1 - x0) * go, y = y0 + (y1 - y0) * go, away = (1 - in + 0.7f * out) * size;
    int b = riv_now(&G)->bends[k];
    if (ms >= 640 && ms < 1700) put_alpha(t_mill[turn()], x, y, 0.92f * tile_px, 0.9f);
    if (ms >= 1700 && a > 0) {
        riv_step s[RIV_STEPS];
        int nth = 0;
        for (int r = 0; r < 2 - riv_now(&G)->met; r++) ring_of(k, s, riv_course(riv_now(&G), r, s), &nth, b, (ms - 1900) / 700.0f, a);
        mill_at(turn(), x1, y1, MILL * cell, b, 0, 0.9f * a);
        if (ms >= 2000) gain(x1, y1 - 0.42f * cell * e, 0.3f * cell, b * (b + 1) / 2, turn(), a, reading());
    }
    gh_draw(x + e * 0.4f * away, y + e * away, size, down, in * (1 - out), deg);
}

/* why so many points: gold on each bend of water round a mill, one after the other (the third bend: three). Those of
 * the steps s that go round corner k, *nth of `all` drawn already; f: 0..1 the show's time */
static void ring_of(int k, const riv_step *s, int n, int *nth, int all, float f, float a)
{
    for (int i = 0; i < n && *nth < all; i++) {
        if (s[i].corner != k) continue;
        float to = clampf((f - 0.14f * (*nth)++) / 0.16f, 0, 1), x, y, x1, y1;
        int t = riv_now(&G)->tile[s[i].cell], out = riv_out(t, s[i].in);
        const int K = 7;
        for (int over = 0; over < 2 && to > 0; over++) {
            float wd = (over ? 0.13f : 0.21f) * cell;
            pzk_rgba c = over ? (pzk_rgba){255, 214, 78, (Uint8)(255 * a)} : (pzk_rgba){92, 52, 8, (Uint8)(150 * a)};
            at_way(&s[i], out, 0.14f, &x, &y);
            pzk_dot(x, y, wd, 0, c, 0);
            for (int j = 1; j <= K; j++) {
                at_way(&s[i], out, 0.14f + 0.72f * to * j / K, &x1, &y1);
                pzk_line(x, y, x1, y1, wd, 0, c, 0);
                pzk_dot(x1, y1, wd, 0, c, 0);
                x = x1;
                y = y1;
            }
        }
    }
}

/* ---- a frame ----------------------------------------------------------------------------------------------------- */
static void draw(void)
{
    ui_animate();                               /* the rivers run, the wheels turn */
    if (!moving()) anim.on = 0;
    make_pictures();
    place();
    const riv_pos *now = riv_now(&G), *was = anim.on ? now - 1 : now;
    float x, y, S = (float)(now->n * cell + 2 * fr), part = 0;
    int m = G.ply ? G.move[G.ply - 1] : -1, el = anim.on ? (int)(ui_ms() - anim.t0) : 0, done = -1, skip = -1;
    int laid = m >= 0 && m < RIV_BUILD ? (now - 1)->mouth[m >> 2] : -1, live = !anim.on && status() == GS_PLAY;
    float lay = anim.on ? clampf(el / (float)lay_ms(), 0, 1) : 1;
    if (anim.on) {
        done = el < lay_ms() ? 0 : (el - lay_ms()) / step_ms();
        part = el < lay_ms() ? 0 : (el - lay_ms()) % step_ms() / (float)step_ms();
        if (done >= run_n) { done = run_n; part = 0; }
        if (lay < 1) skip = laid;
    }
    ui_put_rot(t_field, ox - fr + S / 2, oy - fr + S / 2, S, S, ui.flipped ? 180 : 0);
    draw_rivers(now, was, skip, done, part);
    if (chosen == SLOT_MILL && live)            /* where a mill can stand */
        for (int k = 0; k < RIV_CORNERS; k++)
            if (riv_legal(now, RIV_BUILD + k)) {
                at_corner(k, &x, &y);
                pzk_dot(x, y, 0.27f * cell, 0, (pzk_rgba){52, 34, 22, 230}, 0);
                pzk_dot(x, y, 0.19f * cell, 0, (pzk_rgba){255, 240, 200, 255}, 0);
            }
    if (laid >= 0 && skip < 0 && !riv_over(now)) {   /* the last tile */
        at_cell(laid, &x, &y);
        ui_mark_last(x - 0.5f * cell, y - 0.5f * cell, cell, cell);
    }
    int mine = live && !bots_turn(), ghost = mine && chosen >= 0 ? slot_move(chosen) : -1;
    if (hold.on && hold.drag && !hold.ok) ghost = -1;
    if (live) {
        draw_mouth(now, !at_river, 0);
        draw_mouth(now, at_river, mine && chosen != SLOT_MILL);
    } else if (anim.on)                         /* the mouth played at goes, the other one stays */
        for (int r = 0; r < 2; r++)
            if (lay < 1 || (was->mouth[r] == now->mouth[r] && was->mouth[r] != laid)) draw_mouth(was, r, 0);
    if (ghost >= 0) draw_ghost(ghost);
    int show = gh_ms(&hint, mine && chosen < 0 && !hold.on && !ui_over());
    if (show >= 0) show_how(show, 0);
    int corner = mine && chosen < 0 && !hold.on && !ui_over() ? show_corner() : -1;
    int show2 = gh_ms(&mill_hint, corner >= 0) - LATER;   /* (a second idea waits for one who thinks) */
    if (skip >= 0) {                            /* the tile coming down on its square */
        at_cell(skip, &x, &y);
        float k = 1 + 0.35f * (1 - ui_ease(lay));
        ui_shadow_flat(x, y, cell * k, cell * k, 0.8f * lay);
        put_alpha(t_tile[0][now->tile[skip]], x, y, cell * k, 0.3f + 0.7f * lay);
        if (now->tile[skip] == RIV_X) put_alpha(t_flume[0], x, y, cell * k, 0.3f + 0.7f * lay);
    }

    int bends[RIV_CORNERS], built = m >= RIV_BUILD ? m - RIV_BUILD : -1;
    for (int k = 0; k < RIV_CORNERS; k++) bends[k] = was->bends[k];
    float push[RIV_CORNERS] = {0};
    for (int i = 0; i < run_n && anim.on; i++) {
        if (run_s[i].corner < 0) continue;
        float f = (el - lay_ms() - i * step_ms()) / (1.6f * step_ms());
        if (f > 0) bends[run_s[i].corner]++;
        push[run_s[i].corner] += 150 * ui_ease(clampf(f, 0, 1));
    }
    for (int k = 0; k < RIV_CORNERS; k++) {
        if (!now->mill[k]) continue;
        at_corner(k, &x, &y);
        float d = MILL * cell, a = 1;
        if (k == built && anim.on) { d *= 1.4f - 0.4f * ui_ease(lay); a = lay; }
        if (k == built && !riv_over(now)) ui_mark_last_round(x, y, 1.25f * d);   /* the last move: a mill */
        mill_at(now->mill[k] - 1, x, y, d, bends[k], push[k], a);
    }
    if (chosen == SLOT_MILL && live) {          /* the points a mill gets at once, over the river */
        int n = 0, v[RIV_MOVES];
        n = riv_moves(now, v);
        for (int i = 0; i < n; i++) {
            if (v[i] < RIV_BUILD) continue;
            int b = now->bends[v[i] - RIV_BUILD];
            if (!b) continue;
            at_corner(v[i] - RIV_BUILD, &x, &y);
            gain(x, y, 0.25f * cell, b * (b + 1) / 2, now->side, 1, reading());
        }
    }
    if (ghost >= 0) draw_ghost_gains(ghost);
    if (anim.on) {                              /* under the points: the bends they are for */
        riv_step s[RIV_STEPS];
        for (int i = 0; i < run_n || (!i && built >= 0); i++) {
            int k = built >= 0 ? built : run_s[i].corner, all = built >= 0 ? now->bends[built] : run_s[i].points, nth = 0;
            float f = (el - lay_ms() - (built >= 0 ? 0 : i * step_ms() + step_ms() / 2)) / (float)(built >= 0 ? TAIL_MS : POP_MS);
            if (k < 0 || !all || f <= 0 || f >= 1) continue;
            float a = f > 0.75f ? (1 - f) / 0.25f : 1;
            for (int r = 0; r < 2; r++) ring_of(k, s, riv_course(was, r, s), &nth, all, f, a);
            ring_of(k, run_s, run_n ? i + 1 : 0, &nth, all, f, a);
        }
    }
    if (anim.on) {                              /* the points rising from the mills, the river lost */
        double deg = ui.f2f && ui_upside(was->side) ? 180 : 0;
        float up = deg != 0 ? -1.0f : 1.0f;
        for (int i = 0; i < run_n; i++) {
            int t0 = lay_ms() + i * step_ms() + step_ms() / 2;
            float f = (el - t0) / (float)POP_MS, a = f > 0.6f ? (1 - f) / 0.4f : 1;
            if (run_s[i].points && f > 0 && f < 1) {
                at_corner(run_s[i].corner, &x, &y);
                gain(x, y - up * 0.42f * cell * ui_ease(f), 0.3f * cell * (1 + 0.35f * sinf(ART_PI * fminf(1, 3 * f))),
                     run_s[i].points, run_s[i].player, a, deg);
            }
            f = (el - t0 - step_ms() / 2) / (float)OUT_MS;
            if (run_s[i].out == 1 && f > 0 && f < 1) {
                at_way(&run_s[i], riv_out(now->tile[run_s[i].cell], run_s[i].in), 1, &x, &y);
                gain(x, y, 0.34f * cell * (1 + 0.3f * sinf(ART_PI * fminf(1, 2 * f))), RIV_LOST, !was->side, 1, deg);
            }
        }
        int b = built >= 0 ? now->bends[built] : 0;
        if (b && lay >= 1) {
            float f = clampf((el - lay_ms()) / (float)TAIL_MS, 0, 1);
            at_corner(built, &x, &y);
            gain(x, y - up * 0.42f * cell * ui_ease(f), 0.34f * cell, b * (b + 1) / 2, was->side, 1, deg);
        }
    }
    draw_tray();
    if (show >= 0) show_how(show, 1);
    if (show2 >= 0) show_mill(corner, show2);
    if (hold.on && hold.drag && hold.slot >= 0) {   /* what the finger carries; over its place it is there already */
        if (hold.slot == SLOT_MILL) {
            int k = hit_corner(hold.x, hold.y);
            if (k >= 0 && riv_legal(now, RIV_BUILD + k)) {
                at_corner(k, &x, &y);
                mill_at(now->side, x, y, MILL * cell, 0, 0, 0.8f);
            }
            float d = 0.92f * tile_px;
            ui_put_c(t_mill[now->side], hold.x, hold.y - (tray_turned() ? -0.5f : 0.5f) * cell, d, d);
        } else if (!hold.ok) {
            float d = (float)tile_px;
            ui_put_c(t_tile[1][KIND[hold.slot]], hold.x, hold.y, d, d);
            if (KIND[hold.slot] == RIV_X) ui_put_c(t_flume[1], hold.x, hold.y, d, d);
        }
    }
}

/* ---- the pointer ------------------------------------------------------------------------------------------------- */
static void take(int slot, float x, float y)    /* the finger down on a slot, or on a mouth (-1) */
{
    hold.on = 1;
    hold.slot = slot;
    hold.was = slot >= 0 && chosen == slot;
    hold.drag = 0;
    hold.ok = 1;
    hold.x0 = hold.x = x;
    hold.y0 = hold.y = y;
}

static void press(float x, float y)
{
    if (status() != GS_PLAY || moving()) return;
    place();
    hold.on = 0;
    int i = hit_slot(x, y);
    if (i >= 0) {
        if (i == SLOT_MILL ? !riv_now(&G)->hand[turn()] : slot_move(i) < 0) { ui_sound(SND_DENY); return; }
        take(i, x, y);
        chosen = i;
        ui_sound(SND_TAP);
        return;
    }
    if (chosen == SLOT_MILL) {                  /* its corner */
        int k = hit_corner(x, y);
        if (k >= 0 && play(RIV_BUILD + k, 0, 0)) { gh_learnt(&mill_hint); return; }
        chosen = -1;
        if (hit_mouth(x, y, 0.5f) < 0) { ui_sound(SND_DENY); return; }
    }
    int r = hit_mouth(x, y, 0.62f);
    if (r < 0) {
        ui_sound(chosen >= 0 ? SND_TAP : SND_DENY);
        if (chosen < 0) stir = ui_ms();
        chosen = -1;
        return;
    }
    int same = r == at_river;
    at_river = r;
    if (chosen >= 0 && slot_move(chosen) < 0) chosen = -1;
    take(-1, x, y);
    hold.was = same && chosen >= 0;             /* a tap on the tile laid out: played as the finger lifts */
    if (!same || chosen < 0) ui_sound(SND_TAP);
    if (chosen < 0) stir = ui_ms();             /* a tile first */
}

static void motion(float x, float y)
{
    if (!hold.on) return;
    hold.x = x;
    hold.y = y;
    float dx = x - hold.x0, dy = y - hold.y0;
    if (hypotf(dx, dy) > 0.28f * cell) hold.drag = 1;
    if (!hold.drag) return;
    if (hold.slot >= 0 && hold.slot < SLOT_MILL) {   /* a tile over a mouth lies in it */
        int r = hit_mouth(x, y, 0.95f);
        hold.ok = r >= 0;
        if (r >= 0) at_river = r;
    } else if (hold.slot < 0) {                 /* the river drawn from its mouth: out by the side the finger goes to */
        const riv_pos *p = riv_now(&G);
        float cx, cy;
        at_cell(p->mouth[at_river], &cx, &cy);
        dx = x - cx;
        dy = cy - y;
        if (ui.flipped) { dx = -dx; dy = -dy; }
        int out = fabsf(dx) > fabsf(dy) ? (dx > 0 ? RIV_E : RIV_W) : dy > 0 ? RIV_N : RIV_S;
        hold.ok = 0;
        if (out == p->in[at_river] || hypotf(dx, dy) < 0.3f * cell) return;
        for (int i = 0; i < SLOT_MILL; i++)
            if (KIND[i] == riv_tile(p->in[at_river], out) && slot_move(i) >= 0) { chosen = i; hold.ok = 1; }
    }
}

static void release(float x, float y)
{
    if (!hold.on) return;
    motion(x, y);
    int slot = hold.slot, drag = hold.drag, ok = hold.ok;
    hold.on = hold.drag = 0;
    if (status() != GS_PLAY || moving()) return;
    if (!drag) {
        if (hold.was && slot == SLOT_MILL) chosen = -1;   /* a second tap on the mill: put back */
        else if (hold.was && play(slot_move(chosen), 0, 0)) gh_learnt(&hint);
        return;
    }
    if (slot == SLOT_MILL) {
        int k = hit_corner(x, y);
        if (k >= 0 && play(RIV_BUILD + k, 0, 1)) { gh_learnt(&mill_hint); return; }
        if (hit_slot(x, y) != slot) ui_sound(SND_DENY);   /* it goes back, still chosen */
    } else if (ok && chosen >= 0) { if (play(slot_move(chosen), 0, 1)) gh_learnt(&hint); }
    else if (slot < 0) chosen = -1;             /* drawn back to where it comes from: nothing */
}

/* ---- the shell's pictures ---------------------------------------------------------------------------------------- */
/* the points (each as its mill has turned), then the mills still to build */
static void bar(int player, box b)
{
    const riv_pos *p = riv_now(&G);
    int points = p->points[player], hand = p->hand[player];
    if (moving()) {
        const riv_pos *was = p - 1;
        int el = (int)(ui_ms() - anim.t0) - lay_ms(), m = G.move[G.ply - 1];
        points = was->points[player];
        if (m >= RIV_BUILD) { if (el >= 0) points = p->points[player]; else hand = was->hand[player]; }
        else
            for (int i = 0; i < run_n; i++) {
                if (run_s[i].points && run_s[i].player == player && el > i * step_ms() + step_ms() / 2)
                    points += run_s[i].points;
                if (run_s[i].out == 1 && player != was->side && el > (i + 1) * step_ms()) points += RIV_LOST;
            }
    }
    float x = ui_bar_number(b, t_drop, points), d = 0.62f * ui.unit, gap = 0.08f * ui.unit;
    for (int i = 0; i < hand; i++) {
        float cx = x + 0.45f * ui.unit + d / 2 + i * (d + gap);
        if (cx + d / 2 > b.x + b.w + 1) break;
        ui_put_c(t_mill[player], cx, b.y + b.h / 2, d, d);
    }
}

static void token(int player, int size, uint8_t *rgba) { riv_paint_mill(player, size, rgba); }

/* the pictures' river: a position painted, its square (sx, sy from the top left) at the picture's corner */
static void paint_valley(uint8_t *o, int W, float x0, float y0, float c, const riv_pos *p)
{
    int n = p->n;
#define AT(k) x0 + (k) % n * c, y0 + (n - 1 - (k) / n) * c, c
    for (int k = 0; k < n * n; k++)
        if (p->tile[k]) riv_paint_tile(o, W, W, AT(k), p->tile[k]);
    for (int over = 0; over < 2; over++)
        for (int k = 0; k < n * n; k++) {
            if (over && p->tile[k] == RIV_X) riv_paint_flume(o, W, W, AT(k));
            for (int b = 0; b < 2; b++)
                if (p->tile[k] && (p->wet[k] >> b & 1) && over == (p->tile[k] == RIV_X && b))
                    riv_paint_water(o, W, W, AT(k), p->tile[k], b);
        }
#undef AT
    int d = (int)(MILL * c);
    uint8_t *pic = malloc((size_t)d * d * 4 + 4);
    if (!pic) return;
    for (int k = 0; k < RIV_CORNERS; k++) {
        if (!p->mill[k]) continue;
        riv_paint_mill(p->mill[k] - 1, d, pic);
        art_flat_put(o, W, W, pic, d, x0 + k % 8 * c, y0 + (n - k / 8) * c);
    }
    free(pic);
}

/* the picker's cards: each valley whole, a few moves played; the menu's: a river round two mills, seen from close */
static void thumb(int variant, int size, uint8_t *rgba)
{
    int menu = variant < 0, f = (int)fmaxf(2, (menu ? 0.045f : 0.05f) * size), S = size - 2 * f;
    riv_game *g = malloc(sizeof *g);
    uint8_t *in = malloc((size_t)S * S * 4), *o = malloc((size_t)size * size * 4);
    if (g && in && o) {
        art_plank(S, S, f, o);
        riv_new(g, menu ? 0 : variant, 5);
        riv_pos *p = &g->pos[0];
        float c = S / (float)p->n, x0 = 0, y0 = 0;
        if (menu) {                             /* a staged moment: out of c1, three times round the red mill */
            memset(p->mill, 0, sizeof p->mill);
            p->spring = 2;
            p->mouth[0] = 2;
            p->mouth[1] = 33;
            p->mill[riv_corner(2, 2)] = 1;
            p->mill[riv_corner(3, 3)] = 2;
            p->mill[riv_corner(4, 1)] = 1;
            p->flumes[0] = p->flumes[1] = 9;
            riv_script(g, "c1n c2n c3w b3s b2e d2n d3w d6w c6s c5e");
            p = riv_now(g);
            c = S / 3.7f;
            x0 = -0.72f * c;
            y0 = -1.85f * c;
        } else {
            for (int i = 0; i < 9; i++) {       /* any game's start: straight for the middle, then round */
                int mv[RIV_MOVES], n = riv_moves(riv_now(g), mv);
                static const uint8_t PICK[9] = {2, 5, 1, 3, 0, 4, 1, 3, 0};
                riv_pos q = *riv_now(g);
                int m = mv[PICK[i] % (n < 6 ? n : 6)];
                riv_make(&q, m);
                if (m < RIV_BUILD && q.mouth[0] >= 0 && q.mouth[1] >= 0) riv_play(g, m);
            }
            p = riv_now(g);
        }
        riv_paint_meadow(in, S, S, x0, y0, c, p->n);
        paint_valley(in, S, x0, y0, c, p);
        art_blend(o, size, size, in, S, S, f, f);
        memcpy(rgba, o, (size_t)size * size * 4);
    }
    free(g);
    free(in);
    free(o);
}

static const game riverbend_game = {
    .id = "riverbend", .order = 87, .variants = RIV_VALLEYS, .fill = 1,
    .thumb = thumb, .token = token, .start = start, .layout = layout, .draw = draw,
    .press = press, .motion = motion, .release = release, .undo = undo, .turn = turn, .status = status,
    .bar = bar, .script = script, .busy = busy, .history = history,
};
REGISTER_GAME(riverbend_game)
