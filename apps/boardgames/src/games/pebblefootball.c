/*
 * Pebble Football (phutball) in RetroStone Board: a beach with lines traced in the sand, pebbles that belong to nobody
 * and a beach ball that hops over them (the rules and the notation: pebblefootball_rules.c, pebblefootball.h).
 * Each player keeps an end of the beach: player 0 the white shell sand with the ivory flags, player 1 the dark wet sand
 * with the ebony ones; one plays towards the other's. The beach fills the room (game.fill): upright on a phone held
 * upright, lying on a wide screen, player 0 playing to the right.
 * A pebble: a tap shows it pale on the nearest point, with where the ball could go once it lies there (red light: it
 * would let the other player score at once); a second tap lays it. A drag moves it, its release does not lay it.
 * The ball: a tap picks it up and shows every place it can come to in this turn; a tap on one (or the ball dragged
 * there) plays the whole run. Where it could hop on, the turn waits: another place, or the tick (or a tap on the ball)
 * to stop there. A ball that cannot hop yet, tapped: a pale pebble before it shows what it needs (before a
 * person's first move ever, a glove taps it there: ghosthand.h). A ball that can hop jumps on its place, its first hops
 * in dots; until a person has made it hop, the glove taps it, then the place nearest to the goal. On a player's first
 * turn chevrons point to the end to reach. A goal: gold light on the ball and the end it is in.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "games/pebblefootball.h"
#include "games/pebblefootball_art.h"
#include "games/ghosthand.h"
#include "games/pzkit.h"
#include "shell.h"

#define FRAME 0.2f                              /* the walnut frame, in cells */
#define PEBBLE 0.88f                            /* across, in cells */
#define BALL 0.9f
#define REACH 0.62f                             /* how far from a place a finger still finds it, in cells */
#define LAY_MS 190                              /* a pebble set down */
#define HOP_MS 250                              /* a hop: that, and more for each pebble hopped over */
#define HOP_MORE_MS 45
#define FLY_MS 330                              /* a pebble leaving */
#define PLACES 96
#define WAYS 12                                 /* so many places: the way to each is drawn */
#define LOUPE_PTS 4.6f                          /* the points the loupe shows across */

static const int SIZE[3][2] = {{9, 13}, {11, 17}, {15, 19}};
static const uint8_t GOLD[3] = {255, 196, 30}, CREAM[3] = {255, 252, 240}, NIGHT[3] = {58, 46, 44}, RED[3] = {214, 30, 24};

static pb_game G;
static int size_w = 11, size_h = 17;
static int cell, turned, made, made_w, made_t;  /* the pictures' sizes; lying: turned 1 */
static float ox, oy, bx, by;                    /* the top left point on the screen; the picture's corner */
static int bw, bh;
static box room;                                /* the shell's room: the beach in its middle, the loupe in it */
static SDL_Texture *t_board, *t_pebble[PBF_PEBBLES], *t_ball, *t_shine, *t_flag[2];
static struct { int on, from, rung; Uint32 t0; int bot; } anim;   /* the actions from `from` on, in turn */
static struct { int on, down, drag, over; float x, y; } lift;   /* the ball picked up; `over`: the place aimed at (-1) */
static struct { int on, pt, down, armed, moved; float x, y; } ghost;   /* x, y: the finger */
static pb_place place[PLACES];                  /* where the ball can come to, for the position of ply `places_ply` */
static int places, places_ply = -1;
static ghost_hand hint = {.key = "pebblefootball/lay"}, hint_hop = {.key = "pebblefootball/hop"};
static int show_at = -1;                        /* ms of the first one's show, this frame; -1: none */

/* ---- the position ------------------------------------------------------------------------------------------------ */
static void calm(void)
{
    anim.on = lift.on = lift.down = ghost.on = ghost.down = 0;
    lift.over = -1;
    places_ply = -1;
}

static void start(int variant)
{
    int v = variant < 0 || variant > 2 ? 1 : variant;
    size_w = SIZE[v][0];
    size_h = SIZE[v][1];
    pb_new(&G, size_w, size_h, 1 + (uint32_t)ui_random(1000000));
    calm();
}

static int status(void)
{
    int o = pb_now(&G)->over;
    return !o ? GS_PLAY : o == 3 ? GS_DRAW : gs_win(o - 1);
}

static int turn(void) { return pb_now(&G)->side; }

static int hop_cells(int ply)                   /* the pebbles action ply hops over, and one */
{
    int a = G.pos[ply].ball, b = G.pos[ply + 1].ball;
    return abs(PB_X(b) - PB_X(a)) > abs(PB_Y(b) - PB_Y(a)) ? abs(PB_X(b) - PB_X(a)) : abs(PB_Y(b) - PB_Y(a));
}

static int act_ms(int ply)
{
    return G.act[ply] >= PB_LAID ? LAY_MS : G.act[ply] == PB_STOP ? 0 : HOP_MS + HOP_MORE_MS * (hop_cells(ply) - 2);
}

static int anim_ms(void)                        /* until the last action has landed */
{
    int ms = 0;
    for (int i = anim.from; i < G.ply; i++) ms += act_ms(i);
    return ms;
}

static int is_bot(int player) { return ui_bot_seats() >> player & 1; }
static int scored(void) { return pb_now(&G)->over && pb_line(pb_now(&G), pb_now(&G)->ball) >= 0; }

static int moving(void) { return anim.on && (Sint32)(ui_ms() - anim.t0) < anim_ms(); }

static void put_down(void)
{
    lift.on = lift.down = 0;
    lift.over = -1;
}

/* one action played, its animation after those still running */
static int play(int act, int bot)
{
    int run = moving(), from = G.ply;
    if (!pb_act(&G, act)) return 0;
    ghost.on = ghost.down = 0;
    if (!run) {
        anim.on = 1;
        anim.from = anim.rung = from;
        anim.t0 = ui_ms();
        anim.bot = bot;
    }
    if (!pb_now(&G)->hops) put_down();
    return 1;
}

static int undo(void)
{
    if (!pb_undo(&G)) return 0;
    calm();
    lift.on = pb_now(&G)->hops > 0;
    return 1;
}

static int script(const char *s)
{
    int ok = pb_script(&G, s);
    calm();
    lift.on = pb_now(&G)->hops > 0;
    return ok;
}

static int history(int i, char *move, int cap)
{
    if (move && cap >= 4 && i >= 0 && i < G.ply) pb_name(G.act[i], move);
    return G.ply;
}

/* the bot's side (bots.h): the game, read-only; a whole turn in the notation, animated */
const pb_game *pebblefootball_live(void) { return &G; }

int pebblefootball_show(const char *move)
{
    pb_pos p = *pb_now(&G);
    int side = p.side;
    const char *s = move;
    while (*s) {                                /* all of it legal and one turn, or none of it played */
        int a = pb_read(&s);
        if (a < 0 || p.side != side || p.over) return 0;
        if (!(a >= PB_LAID ? pb_lay(&p, a - PB_LAID) : a == PB_STOP ? pb_stop(&p) : pb_hop(&p, a))) return 0;
    }
    if (!*move || (p.side == side && !p.over)) return 0;
    put_down();
    for (s = move; *s;) play(pb_read(&s), 1);
    return 1;
}

/* ---- the beach on the screen ------------------------------------------------------------------------------------- */
static void tex(SDL_Texture **t, int w, int h, const uint8_t *o)
{
    ui_free(t);
    *t = ui_tex(w, h, o);
}

static void layout(box b)
{
    float across = size_w - 1 + 2 * (PBF_SIDE + FRAME), along = size_h - 1 + 2 * (PBF_END + FRAME);
    float up = fminf(b.w / across, b.h / along), lie = fminf(b.w / along, b.h / across);
    turned = lie > 1.02f * up;
    cell = (int)fmaxf(8, floorf(fmaxf(up, lie)));
    room = b;
    int fr = (int)fmaxf(3, FRAME * cell), side = (int)(PBF_SIDE * cell), end = (int)(PBF_END * cell);
    int pw = (size_w - 1) * cell + 2 * side, ph = (size_h - 1) * cell + 2 * end;   /* the sand, upright */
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
    pbf_sheet s = {o, bw, bh, (float)(fr + side), (float)(fr + end), (float)cell, size_w, size_h, turned};
    pbf_paint_beach(&s, fr, fr, fr + pw, fr + ph);
    tex(&t_board, bw, bh, o);
    int d = (int)(PEBBLE * cell) | 1;
    for (int i = 0; i < PBF_PEBBLES; i++) {
        pbf_paint_pebble(i, d, ui_buf(d, d));
        tex(&t_pebble[i], d, d, ui_buf(d, d));
    }
    d = (int)(1.25f * BALL * cell) | 1;         /* sharp when it is up */
    pbf_paint_ball(d, ui_buf(d, d));
    tex(&t_ball, d, d, ui_buf(d, d));
    pbf_paint_shine(d, ui_buf(d, d));
    tex(&t_shine, d, d, ui_buf(d, d));
    d = (int)(1.25f * cell);
    for (int p = 0; p < 2; p++) {
        o = ui_buf(d, d);
        memset(o, 0, (size_t)d * d * 4);
        pbf_paint_flag(p, d, o);
        tex(&t_flag[p], d, d, o);
    }
}

static void xy(float x, float y, float *px, float *py)   /* a point of the beach (y up) on the screen */
{
    if (ui.flipped) { x = size_w - 1 - x; y = size_h - 1 - y; }
    *px = ox + cell * (turned ? y : x);
    *py = oy + cell * (turned ? x : size_h - 1 - y);
}

static void pt_xy(int p, float *px, float *py) { xy((float)PB_X(p), (float)PB_Y(p), px, py); }

static int pt_at(float x, float y)              /* the nearest point; -1 off the beach */
{
    float u = (x - ox) / cell, v = (y - oy) / cell;
    int c = (int)lroundf(turned ? v : u), r = (int)lroundf(turned ? u : size_h - 1 - v);
    if (ui.flipped) { c = size_w - 1 - c; r = size_h - 1 - r; }
    return c < 0 || r < 0 || c >= size_w || r >= size_h ? -1 : PB_PT(c, r);
}

static void find_places(void)
{
    if (places_ply == G.ply) return;
    places = pb_reach(pb_now(&G), place, PLACES);
    places_ply = G.ply;
}

/* the place nearest to (x, y) under a finger; -1 */
static int place_at(float x, float y)
{
    int best = -1;
    float bd = REACH * cell, px, py;
    find_places();
    for (int i = 0; i < places; i++) {
        pt_xy(place[i].pt, &px, &py);
        float d = hypotf(x - px, y - py);
        if (d < bd) { bd = d; best = i; }
    }
    return best;
}

/* the run to a place loses: past one's own line, or on it with no hop left */
static int own_goal(const pb_pos *p, const pb_place *l)
{
    pb_pos q = *p;
    for (int i = 0; i < l->hops; i++) pb_hop(&q, l->dir[i]);
    return q.over == 1 + !p->side;
}

static pzk_rgba ink(const uint8_t rgb[3], float a) { return (pzk_rgba){rgb[0], rgb[1], rgb[2], (Uint8)(255 * a)}; }

static void pebble(int pt, float x, float y, float k, float a)
{
    SDL_Texture *t = t_pebble[(int)(art_hash(pt, 77) * 0.999f * PBF_PEBBLES)];
    float d = PEBBLE * cell * k;
    SDL_SetTextureAlphaMod(t, (Uint8)(255 * clampf(a, 0, 1)));
    ui_put_c(t, x, y, d, d);
}

static void ball_at(float x, float y, float up, double deg)   /* up: its height, in cells */
{
    float d = BALL * cell, s = 0.35f * up * cell, k = 1 + 0.2f * up;
    ui_shadow_flat(x + s, y + s, d * (1 + 0.1f * up), d * (1 + 0.1f * up), 1 - 0.35f * clampf(up, 0, 1));
    y -= 0.35f * up * cell;
    ui_put_rot(t_ball, x, y, d * k, d * k, deg);
    ui_put_c(t_shine, x, y, d * k, d * k);
}

/* a player's end in a light: a goal's gold, danger's red */
static void end_light(int player, const uint8_t rgb[3], float a)
{
    float x0, y0, x1, y1;
    xy(-PBF_SIDE, player ? size_h - 1.5f : 0.5f, &x0, &y0);
    xy(size_w - 1 + PBF_SIDE, player ? size_h - 1 + PBF_END : -PBF_END, &x1, &y1);
    ui_fill(fminf(x0, x1), fminf(y0, y1), fabsf(x1 - x0), fabsf(y1 - y0), rgb[0], rgb[1], rgb[2], (Uint8)(255 * a));
}

/* the way of a run, traced from hop to hop: dots in the sand */
static void trace(float x0, float y0, float x1, float y1, const uint8_t rgb[3], float a)
{
    float l = hypotf(x1 - x0, y1 - y0);
    int n = (int)(l / (0.25f * cell) + 0.5f);
    for (int i = 1; i < n; i++)
        pzk_dot(x0 + (x1 - x0) * i / n, y0 + (y1 - y0) * i / n, 0.11f * cell, 0, ink(rgb, a), 0);
}

static void trace_run(const pb_pos *p, const pb_place *l, const uint8_t rgb[3], float a)
{
    pb_pos q = *p;
    float x0, y0, x1, y1;
    for (int i = 0; i < l->hops; i++) {
        pt_xy(q.ball, &x0, &y0);
        pb_hop(&q, l->dir[i]);
        pt_xy(q.ball, &x1, &y1);
        trace(x0, y0, x1, y1, rgb, a);
        if (i + 1 < l->hops) pzk_dot(x1, y1, 0.2f * cell, 0, ink(rgb, a), 0);
    }
}

/* the way to play, on each player's first turn: chevrons into the other's end, level with the ball */
static void draw_way(const pb_pos *p)
{
    float x0, y0, x1, y1;
    pt_xy(p->ball, &x0, &y0);
    xy((float)PB_X(p->ball), p->side ? 0 : size_h - 1.0f, &x1, &y1);
    float dx = x1 - x0, dy = y1 - y0, l = hypotf(dx, dy);
    if (l < 3 * cell) return;
    dx /= l;
    dy /= l;
    for (int i = 0; i < 3; i++) {
        float s = l - (1.75f - 0.55f * i) * cell, q = 0.26f * cell, x = x0 + dx * s, y = y0 + dy * s;
        for (int e = -1; e <= 1; e += 2) {
            pzk_line(x, y, x - q * dx + e * q * dy, y - q * dy - e * q * dx, 0.17f * cell, 0, ink(NIGHT, 0.45f + 0.15f * i), 0);
            pzk_line(x, y, x - q * dx + e * q * dy, y - q * dy - e * q * dx, 0.09f * cell, 0,
                     ink(p->side ? NIGHT : CREAM, 1), 0);
        }
    }
}

/* how the ball comes to each place: the last hop of its run, faint, over the pebbles it takes; with a crowd of places
 * only the first hops, else nobody could tell them apart */
static void draw_ways(const pb_pos *p, const pb_place *l, int n, float a)
{
    float x0, y0, x1, y1;
    for (int i = 0; i < n; i++) {
        if (n > WAYS && l[i].hops > 1) continue;
        pb_pos q = *p;
        for (int k = 0; k + 1 < l[i].hops; k++) pb_hop(&q, l[i].dir[k]);
        pt_xy(q.ball, &x0, &y0);
        pt_xy(l[i].pt, &x1, &y1);
        trace(x0, y0, x1, y1, NIGHT, 0.55f * a);
        int m = (int)(hypotf(x1 - x0, y1 - y0) / (0.25f * cell) + 0.5f);
        for (int j = 1; j < m; j++)
            pzk_dot(x0 + (x1 - x0) * j / m, y0 + (y1 - y0) * j / m, 0.07f * cell, 0, ink(CREAM, a), 0);
    }
}

/* the places a pebble on pt would leave the ball for the other player's turn */
static void draw_ghost(const pb_pos *p)
{
    static pb_place next[PLACES];
    float x, y;
    pb_pos q = *p;
    if (!pb_lay(&q, ghost.pt)) return;
    int n = q.over ? 0 : pb_reach(&q, next, PLACES), danger = -1;
    for (int i = 0; i < n; i++)
        if (pb_line(&q, next[i].pt) == p->side) { danger = i; break; }
    if (danger >= 0) {                          /* the other player scores next: the run, in red */
        end_light(p->side, RED, 0.24f);
        trace_run(&q, &next[danger], RED, 0.95f);
        pt_xy(next[danger].pt, &x, &y);
        ui_mark_glow(x, y, 1.5f * cell);
        pzk_dot(x, y, 0.36f * cell, 0, ink(RED, 1), 0);
    }
    draw_ways(&q, next, n, 0.8f);
    for (int i = 0; i < n; i++) {
        if (i == danger) continue;
        pt_xy(next[i].pt, &x, &y);
        pzk_dot(x, y, 0.26f * cell, 0, ink(NIGHT, 0.55f), 0);
        pzk_dot(x, y, 0.17f * cell, 0, ink(CREAM, 0.95f), 0);
    }
    pt_xy(ghost.pt, &x, &y);
    ui_mark_select_round(x, y, 1.12f * cell);
    pebble(ghost.pt, x, y, 1, 0.72f);
}

/* the glove before a person's first move: it taps the pebble the ball needs before it, sees where the ball could go
 * then, and taps again: laid. Its place, -1: nothing to show */
static int lesson(const pb_pos *p)
{
    int pt = p->ball + (p->side ? -PB_ROW : PB_ROW);
    if (p->over || moving() || is_bot(p->side) || lift.on || p->hops || ghost.on || ghost.down || p->turns > 1) return -1;
    find_places();
    return places || !pb_can_lay(p, pt) ? -1 : pt;
}

static void draw_lesson(const pb_pos *p)
{
    float x, y;
    int pt = lesson(p), was = ghost.pt;
    if (pt < 0 || show_at < GH_TAP || show_at >= GH_TWICE) return;
    if (show_at < GH_TAP2) {                    /* what a tap shows */
        ghost.pt = pt;
        draw_ghost(p);
        ghost.pt = was;
        return;
    }
    pt_xy(pt, &x, &y);
    float a = 1 - gh_go(show_at, GH_TWICE - 300, GH_TWICE);
    ui_shadow_flat(x, y, PEBBLE * cell, PEBBLE * cell, a);
    pebble(pt, x, y, 1, a);
}

/* the glove before a person's first hop: it taps the ball, then where a hop brings it nearest to the goal. The place's
 * number, -1: nothing to show */
static int hop_lesson(const pb_pos *p)
{
    int best = -1, far = p->side ? -PB_Y(p->ball) : PB_Y(p->ball);
    if (p->over || moving() || is_bot(p->side) || lift.on || p->hops || ghost.on || ghost.down) return -1;
    find_places();
    for (int i = 0; i < places; i++) {
        int y = p->side ? -PB_Y(place[i].pt) : PB_Y(place[i].pt);
        if (place[i].hops > 1 || y <= far || own_goal(p, &place[i])) continue;
        far = y;
        best = i;
    }
    return best;
}

/* nothing touched yet: where the ball could hop from its place */
static void draw_hops(const pb_pos *p)
{
    float x, y;
    find_places();
    for (int i = 0; i < places; i++) {
        if (place[i].hops > 1 || own_goal(p, &place[i])) continue;
        draw_ways(p, &place[i], 1, 0.6f);
        pt_xy(place[i].pt, &x, &y);
        pzk_dot(x, y, 0.3f * cell, 0, ink(NIGHT, 0.55f), 0);
        pzk_dot(x, y, 0.2f * cell, 0, ink(GOLD, 0.95f), 0);
    }
}

static void draw_places(const pb_pos *p)
{
    float x, y;
    find_places();
    if (lift.over < 0) draw_ways(p, place, places, 0.8f);
    if (lift.over >= 0 && lift.over < places) trace_run(p, &place[lift.over], CREAM, 0.95f);
    for (int i = 0; i < places; i++) {
        int g = pb_line(p, place[i].pt), first = place[i].hops == 1;
        pt_xy(place[i].pt, &x, &y);
        float k = (lift.over == i ? 0.5f : first ? 0.38f : 0.27f) * cell;
        if (own_goal(p, &place[i])) {           /* crossed out in red light */
            float q = 0.2f * k, w = fmaxf(1.5f, 0.15f * k);
            ui_mark_glow(x, y, 1.1f * cell);
            pzk_dot(x, y, 0.8f * k, 0, ink(NIGHT, 1), 0);
            pzk_line(x - q, y - q, x + q, y + q, w, 0, ink(CREAM, 1), 0);
            pzk_line(x - q, y + q, x + q, y - q, w, 0, ink(CREAM, 1), 0);
            continue;
        }
        ui_mark_gold(x, y, (g >= 0 ? 1.9f : 1.15f) * cell);
        pzk_dot(x, y, k + fmaxf(3, 0.13f * cell), 0, ink(NIGHT, 0.85f), 0);
        pzk_dot(x, y, k, 0, ink(g >= 0 || first ? GOLD : CREAM, 1), 0);
    }
}

static int bots_turn(void) { return is_bot(turn()); }

/* the sounds of action ply as it starts, d ms long */
static void ring(int ply, int d)
{
    if (G.act[ply] >= PB_LAID) {
        pbf_sound(PBF_SND_KNOCK, 0.6f, 0.92f + 0.16f * art_hash(G.act[ply], 9), LAY_MS - 60);
        return;
    }
    if (G.act[ply] == PB_STOP) return;
    static const float NOTE[6] = {1, 1.125f, 1.25f, 1.5f, 1.6667f, 2};   /* each hop of a run a note higher */
    int k = G.pos[ply].hops, n = hop_cells(ply);
    pbf_sound(PBF_SND_HOP, 0.6f, NOTE[k > 5 ? 5 : k], 0);
    for (int i = 1; i < n && i < 7; i++) pbf_sound(PBF_SND_KNOCK, 0.3f, 1.15f + 0.05f * i, d * i / n);
    pbf_sound(PBF_SND_LAND, 0.55f, 1, d - 20);
    const pb_pos *to = &G.pos[ply + 1];
    if (to->over && pb_line(to, to->ball) >= 0) pbf_sound(PBF_SND_GOAL, 0.7f, 1, d);
}

/* the pebbles that hop ply takes, el ms after it began: they jump aside as the ball passes, and fade */
static void draw_leaving(int ply, int el)
{
    int a = G.pos[ply].ball, d = G.act[ply], n = hop_cells(ply), ms = act_ms(ply);
    float x0, y0, x1, y1;
    pt_xy(a, &x0, &y0);
    pt_xy(a + PB_STEP[d], &x1, &y1);
    float dx = (x1 - x0) / cell, dy = (y1 - y0) / cell;
    for (int i = 1; i < n; i++) {
        int pt = a + i * PB_STEP[d];
        float t = (el - (float)ms * i / n) / FLY_MS;
        if (t >= 1) continue;
        pt_xy(pt, &x1, &y1);
        if (t < 0) t = 0;
        float s = art_hash(pt, ply) < 0.5f ? -1 : 1, u = 1 - (1 - t) * (1 - t);
        pebble(pt, x1 - s * dy * 0.7f * u * cell, y1 + s * dx * 0.7f * u * cell - 0.4f * cell * sinf(ART_PI * t),
               1 - 0.35f * t, 1 - t * t);
    }
}

static void draw_beach(void)
{
    const pb_pos *p = pb_now(&G);
    float x, y, x1, y1;
    if (ui.flipped) ui_put_rot(t_board, bx + bw / 2.0f, by + bh / 2.0f, (float)bw, (float)bh, 180);
    else ui_put(t_board, bx, by, (float)bw, (float)bh);
    int done = G.ply, el = 0, over = p->over, at_ms = 0;   /* done: the actions landed */
    float part = 0;
    if (anim.on) {
        el = (int)(ui_ms() - anim.t0);
        int all = anim_ms();
        for (done = anim.from; done < G.ply; done++) {
            int ms = act_ms(done);
            if (anim.rung == done) { ring(done, ms); anim.rung++; }
            if (el < at_ms + ms) break;
            at_ms += ms;
        }
        if (done < G.ply) part = (el - at_ms) / (float)act_ms(done);
        if (el < all + FLY_MS) ui_animate();
        else anim.on = 0;
    }
    int landed = done == G.ply, mine = landed && !over && !bots_turn(), end = pb_line(p, p->ball);
    const pb_pos *q = &G.pos[done];
    if (landed && scored()) end_light(end, GOLD, 0.55f);

    for (int e = 0; e < 2; e++)                 /* the flags, in the corners of each end, behind the last points */
        for (int s = 0; s < 2; s++) {
            float d = 1.25f * cell;
            xy(s ? size_w - 1.0f : 0, e ? size_h - 1.0f : 0, &x, &y);
            int in = x > bx + bw / 2.0f, low = y > by + bh / 2.0f;   /* its cloth blown inwards: not over the frame */
            x += (in ? 1 : -1) * (turned ? 1.15f : 0.42f) * cell;
            y += (turned ? (low ? 0.62f : 0.5f) : low ? 1.3f : -0.16f) * cell;
            SDL_FRect r = {x - (in ? 0.7f : 0.3f) * d, y - 0.92f * d, d, d};
            SDL_RenderCopyExF(ui.r, t_flag[e], NULL, &r, 0, NULL, in ? SDL_FLIP_HORIZONTAL : SDL_FLIP_NONE);
        }

    /* the last turn: the ball's way in the sand, or a ring round the pebble */
    int last = done + (part > 0);
    if (last > 0) {
        int from = pb_turn_from(&G, last);
        for (int i = from; i < last; i++) {
            if (G.act[i] >= PB_LAID) {
                pt_xy(G.act[i] - PB_LAID, &x, &y);
                if (i < done) ui_mark_last_round(x, y, 1.3f * cell);
            } else if (G.act[i] < PB_STOP) {
                pt_xy(G.pos[i].ball, &x, &y);
                pt_xy(G.pos[i + 1].ball, &x1, &y1);
                if (i == done) { x1 = x + (x1 - x) * part; y1 = y + (y1 - y) * part; }
                pzk_dot(x, y, 0.3f * cell, 0, ink(NIGHT, 0.45f), 0);
                trace(x, y, x1, y1, NIGHT, 0.5f);
            }
        }
    }

    int hop = !landed && G.act[done] < PB_STOP, taken[PB_MAX_H] = {0}, n = 0;   /* the pebbles, their shadows first */
    if (hop)
        for (int i = 1; i < hop_cells(done); i++) taken[n++] = q->ball + i * PB_STEP[G.act[done]];
    for (int pass = 0; pass < 2; pass++)
        for (int i = 0; i < PB_CELLS; i++) {
            int gone = 0;
            if (q->at[i] != PB_PEBBLE) continue;
            for (int j = 0; j < n; j++) gone |= taken[j] == i;
            if (gone) continue;
            pt_xy(i, &x, &y);
            if (pass) pebble(i, x, y, 1, 1);
            else ui_shadow_flat(x, y, PEBBLE * cell, PEBBLE * cell, 1);
        }
    if (anim.on)
        for (int i = anim.from, t = 0; i <= done && i < G.ply; t += act_ms(i++))
            if (G.act[i] < PB_STOP) draw_leaving(i, el - t);
    if (!landed && G.act[done] >= PB_LAID) {    /* a pebble coming down */
        float u = (1 - part) * (1 - part);
        pt_xy(G.act[done] - PB_LAID, &x, &y);
        ui_shadow_flat(x + 0.4f * u * cell, y + 0.4f * u * cell, PEBBLE * cell, PEBBLE * cell, 1 - 0.6f * u);
        pebble(G.act[done] - PB_LAID, x, y - 0.35f * u * cell, 1 + 0.3f * u, 1);
    }

    int show = lift.on || p->hops;
    if (mine && p->turns < 2) draw_way(p);
    if (mine && !show && !ghost.on) {
        draw_hops(p);
        draw_lesson(p);
    }
    if (mine && show) draw_places(p);
    if (mine && ghost.on && !show) draw_ghost(p);

    float up = 0, tx, ty;                       /* the ball */
    double roll = 0;
    pt_xy(q->ball, &x, &y);
    for (int i = 0; i < done; i++) roll += G.act[i] < PB_STOP ? 105 * hop_cells(i) : 0;
    if (hop) {
        pt_xy(G.pos[done + 1].ball, &x1, &y1);
        x += (x1 - x) * part;
        y += (y1 - y) * part;
        up = 4 * part * (1 - part) * (0.75f + 0.2f * hop_cells(done));
        roll += 105 * hop_cells(done) * part;
    } else if (mine && lift.on) up = 0.3f;
    tx = x;
    ty = y;
    if (mine && lift.down && lift.drag) { tx = lift.x; ty = lift.y; up = 0.5f; }
    if (mine && !show && pb_can_hop(p)) {       /* it can hop, and shows it: pick it up */
        ui_mark_gold(x, y, 2.2f * cell);
        if (!ghost.on) up = 0.7f * fmaxf(0, sinf(2 * ART_PI * (ui_ms() % 1300) / 1300.0f));
        ui_animate();
    }
    if (landed && scored()) ui_mark_gold(x, y, 2.4f * cell);    /* the goal */
    ball_at(tx, ty, up, fmod(roll, 360));
}

/* the loupe while a finger lays a pebble on small points: the beach round it, magnified */
static void draw_loupe(void)
{
    if (!ghost.down || !ui_loupe_small((float)cell)) return;
    ui_loupe l = ui_loupe_at(ghost.x, ghost.y, (float)cell, LOUPE_PTS, ui_upside(turn()), room);
    float ox0 = ox, oy0 = oy, bx0 = bx, by0 = by;
    int cell0 = cell, bw0 = bw, bh0 = bh;
    cell = (int)lroundf(cell0 * l.z);
    float k = (float)cell / cell0;
    ox = l.cx + (ox0 - ghost.x) * k;
    oy = l.cy + (oy0 - ghost.y) * k;
    bx = l.cx + (bx0 - ghost.x) * k;
    by = l.cy + (by0 - ghost.y) * k;
    bw = (int)(bw0 * k);
    bh = (int)(bh0 * k);
    ui_loupe_begin(&l);
    draw_beach();
    ui_loupe_end();
    ox = ox0, oy = oy0, bx = bx0, by = by0;
    cell = cell0, bw = bw0, bh = bh0;
}

static void draw(void)
{
    const pb_pos *p = pb_now(&G);
    int pt = lesson(p);
    float x, y;
    show_at = gh_ms(&hint, pt >= 0);
    if (show_at >= 0) show_at %= GH_TWICE + 900;
    draw_beach();
    draw_loupe();
    if (show_at >= 0) {
        pt_xy(pt, &x, &y);
        gh_tap_twice(x, y, 1.1f * ui.unit, show_at, ui_upside(p->side) ? 180 : 0);
    }
    int to = hop_lesson(p), ms = gh_ms(&hint_hop, to >= 0);
    if (ms >= 0) {                              /* down on the ball, over to the place, down there */
        float x1, y1, size = 1.1f * ui.unit, deg = ui_upside(p->side) ? 180 : 0, e = deg != 0 ? -1 : 1;
        ms %= GH_TWICE + 900;
        pt_xy(p->ball, &x, &y);
        pt_xy(place[to].pt, &x1, &y1);
        float in = gh_go(ms, 0, GH_TAP - 120), out = gh_go(ms, GH_TWICE - 400, GH_TWICE), go = gh_go(ms, 1150, GH_TAP2 - 150);
        float down = gh_go(ms, GH_TAP - 100, GH_TAP) * (1 - gh_go(ms, 920, 1070)) +
                     gh_go(ms, GH_TAP2 - 100, GH_TAP2) * (1 - gh_go(ms, GH_TAP2 + 300, GH_TAP2 + 450));
        float away = (1 - in + 0.6f * out) * 0.9f * size;
        gh_draw(x + (x1 - x) * go + e * 0.5f * away, y + (y1 - y) * go + e * away, size, down, in * (1 - out), deg);
    }
    int stop = pb_can_stop(p) && !bots_turn() && !moving();
    ui_tool(0, ICON_TICK, stop ? UI_LIT | UI_ON : UI_DIM);
}

/* ---- the pointer ------------------------------------------------------------------------------------------------- */
static int on_ball(float x, float y)
{
    float px, py;
    pt_xy(pb_now(&G)->ball, &px, &py);
    return hypotf(x - px, y - py) < REACH * cell;
}

static void run_to(int i)
{
    pb_place l = place[i];                      /* the hops played change the list */
    for (int k = 0; k < l.hops; k++) play(l.dir[k], 0);
    gh_learnt(&hint);
    gh_learnt(&hint_hop);
    lift.over = -1;
}

static void stop_here(void)
{
    if (!play(PB_STOP, 0)) { ui_sound(SND_DENY); return; }
    ui_sound(SND_TAP);
}

static int may_lay(int pt) { return pt >= 0 && pb_can_lay(pb_now(&G), pt); }

static void aim(int pt, int loud)
{
    ghost.on = may_lay(pt);
    ghost.pt = pt;
    if (!ghost.on && loud) ui_sound(SND_DENY);
}

static void press(float x, float y)
{
    const pb_pos *p = pb_now(&G);
    if (p->over || (anim.bot && moving())) return;   /* the bot's turn first: the ball isn't there yet */
    ui_animate();
    if (ui_tool_hit(x, y) == 0) {
        if (pb_can_stop(p)) stop_here();
        else ui_sound(SND_DENY);
        return;
    }
    ghost.x = x;
    ghost.y = y;
    if (ghost.on && !lift.on) {                 /* the second tap on the ghost lays it */
        float px, py;
        pt_xy(ghost.pt, &px, &py);
        if (hypotf(x - px, y - py) < REACH * cell) {
            ghost.down = ghost.armed = 1;
            ghost.moved = 0;
            return;
        }
    }
    if (on_ball(x, y) && !(lift.on && place_at(x, y) >= 0 && !p->hops)) {
        ghost.on = 0;
        if (!pb_can_hop(p)) {                   /* it needs a pebble to hop over: one shown before it, the hop with it */
            aim(p->ball + (p->side ? -PB_ROW : PB_ROW), 1);
            return;
        }
        lift.down = 1 + lift.on;                /* 2: it was up already (a tap puts it down, or stops) */
        lift.on = 1;
        lift.drag = 0;
        lift.x = x;
        lift.y = y;
        lift.over = -1;
        if (lift.down == 1) ui_sound(SND_TAP);
        return;
    }
    if (lift.on) {
        int i = place_at(x, y);
        if (i >= 0) {
            lift.down = 3;                      /* a finger on a place: played when it lifts there */
            lift.drag = 0;
            lift.over = i;
            return;
        }
        if (p->hops) { ui_sound(SND_DENY); return; }
        put_down();                             /* elsewhere: the ball back, a pebble instead */
    }
    int pt = pt_at(x, y);
    if (pt < 0) { ghost.on = 0; return; }
    ghost.down = 1;
    ghost.moved = ghost.armed = 0;
    aim(pt, 1);
}

static void motion(float x, float y)
{
    if (lift.down) {
        if (lift.down < 3 && !lift.drag && hypotf(x - lift.x, y - lift.y) > 0.4f * cell) lift.drag = 1;
        if (lift.drag) { lift.x = x; lift.y = y; }
        if (lift.drag || lift.down == 3) lift.over = place_at(x, y);
        ui_animate();
    } else if (ghost.down) {
        int pt = pt_at(x, y);
        ghost.x = x;
        ghost.y = y;
        ui_animate();
        if (pt < 0 || pt == ghost.pt) return;
        ghost.moved = 1;
        aim(pt, 0);
    }
}

static void release(float x, float y)
{
    if (lift.down) {
        int how = lift.down, drag = lift.drag, i = drag || how == 3 ? place_at(x, y) : -1;
        lift.down = lift.drag = 0;
        lift.over = -1;
        ui_animate();
        if (i >= 0) { run_to(i); return; }
        if (how == 2 && !drag) {                /* a tap on the ball already up */
            if (pb_now(&G)->hops) stop_here();
            else put_down();
        }
    } else if (ghost.down) {
        ghost.down = 0;
        if (ghost.armed && !ghost.moved && ghost.on) {
            if (play(PB_LAID + ghost.pt, 0)) gh_learnt(&hint);
        }
        else if (ghost.moved && !ghost.on) ui_sound(SND_DENY);
    }
}

/* ---- the shell's pictures ---------------------------------------------------------------------------------------- */
/* the hops of the last run on the bar of the player who made it, from two on; the turns left before full time */
static void bar(int player, box b)
{
    const pb_pos *p = pb_now(&G);
    int left = pb_time(p) - p->turns, hops = 0;
    if (!p->over && p->side == player && left <= 20) b = ui_bar_countdown(b, left);
    if (!G.ply || G.pos[G.ply - 1].side != player) return;
    for (int i = pb_turn_from(&G, G.ply); i < G.ply; i++) hops += G.act[i] < PB_STOP;
    if (hops > 1) ui_bar_count(b, t_ball, hops);
}

static void token(int player, int size, uint8_t *rgba) { pbf_paint_flag(player, size, rgba); }

static void put_piece(const pbf_sheet *s, void (*paint)(int, uint8_t *), int look, float x, float y, float d, float up)
{
    int n = (int)(d * s->c) | 1;
    float px, py;
    uint8_t *one = malloc((size_t)n * n * 4);
    if (!one) return;
    pbf_at(s, x, y, &px, &py);
    if (paint) paint(n, one);
    else pbf_paint_pebble(look, n, one);
    if (up > 0) {                               /* in the air: its shadow apart from it */
        uint8_t *sh = malloc((size_t)n * n * 4);
        if (sh) {
            art_flat_shadow(n, sh);
            art_blend(s->o, s->W, s->H, sh, n, n, (int)(px - n / 2.0f + 0.35f * up * s->c), (int)(py - n / 2.0f + 0.5f * up * s->c));
        }
        free(sh);
        py -= up * s->c;
        art_blend(s->o, s->W, s->H, one, n, n, (int)(px - n / 2.0f), (int)(py - n / 2.0f));
    } else art_flat_put(s->o, s->W, s->H, one, n, px, py);
    if (paint) {
        pbf_paint_shine(n, one);
        art_blend(s->o, s->W, s->H, one, n, n, (int)(px - n / 2.0f), (int)(py - n / 2.0f));
    }
    free(one);
}

/* the menu's card: a corner of the far end from close, the ball in the air over a line of pebbles, its way behind it;
 * the picker's: each beach whole, early in a game */
static void thumb(int variant, int size, uint8_t *rgba)
{
    int menu = variant < 0, v = menu ? 0 : variant > 2 ? 2 : variant, w = SIZE[v][0], h = SIZE[v][1];
    int f = (int)fmaxf(2, 0.045f * size), W = size, H = size;
    float c = menu ? (size - 2 * f) / 5.7f : (size - 2 * f) / (h - 1 + 2 * PBF_END);
    if (!menu) W = (int)(c * (w - 1 + 2 * PBF_SIDE)) + 2 * f;
    uint8_t *o = malloc((size_t)W * H * 4), *wood = malloc((size_t)W * H * 4);
    if (o && wood) {
        art_plank(W - 2 * f, H - 2 * f, f, o);
        memcpy(wood, o, (size_t)W * H * 4);
        pbf_sheet s = {o, W, H, menu ? f + 0.35f * c : f + PBF_SIDE * c, f + (menu ? 0.75f : PBF_END) * c, c, w, h, 0};
        pbf_paint_beach(&s, f, f, W - f, H - f);
        float x, y;
        int fl = (int)((menu ? 1.35f : 2.2f) * c);
        uint8_t *flag = malloc((size_t)fl * fl * 4);
        for (int k = 0; flag && k < (menu ? 1 : 4); k++) {
            memset(flag, 0, (size_t)fl * fl * 4);
            pbf_paint_flag(k < 2 && !menu ? 0 : 1, fl, flag);
            if (menu) pbf_at(&s, 0.35f, h - 1.62f, &x, &y);
            else pbf_at(&s, k & 1 ? w - 0.8f : -0.2f, k < 2 ? -1.1f : h - 1.55f, &x, &y);
            if (k & 1)                          /* its cloth blown inwards */
                for (int i = 0; i < fl * fl; i++) {
                    int j = i / fl * fl + fl - 1 - i % fl;
                    uint8_t t[4];
                    if (i >= j) continue;
                    memcpy(t, flag + 4 * i, 4);
                    memcpy(flag + 4 * i, flag + 4 * j, 4);
                    memcpy(flag + 4 * j, t, 4);
                }
            art_blend(o, W, H, flag, fl, fl, (int)(x - (k & 1 ? 0.7f : 0.3f) * fl), (int)(y - 0.92f * fl));
        }
        free(flag);
        if (menu) {
            static const float WAY[4][2] = {{0, 8}, {2, 8}, {2, 8}, {4, 10}};
            for (int k = 0; k < 2; k++)         /* its way: dots in the sand */
                for (int i = 0; i < 9; i++) {
                    float t = i / 9.0f * (k ? 0.62f : 1);
                    pbf_at(&s, WAY[2 * k][0] + (WAY[2 * k + 1][0] - WAY[2 * k][0]) * t,
                           WAY[2 * k][1] + (WAY[2 * k + 1][1] - WAY[2 * k][1]) * t, &x, &y);
                    pzk_ball(o, W, H, x, y, 0.07f * c, NIGHT, 0.6f, 0);
                }
            static const int8_t LIE[][3] = {{4, 11, 3}, {1, 10, 1}, {0, 9, 4}, {4, 8, 2}, {1, 7, 6}, {3, 7, 0}};
            for (unsigned i = 0; i < sizeof LIE / sizeof LIE[0]; i++)
                put_piece(&s, NULL, LIE[i][2], LIE[i][0], LIE[i][1], 0.9f, 0);
            put_piece(&s, NULL, 0, 3, 9, 0.9f, 0);
            put_piece(&s, pbf_paint_ball, 0, 2.95f, 9.0f, 1.5f, 0.75f);
        } else {
            pb_pos p;
            pb_start(&p, w, h, 5 + (uint32_t)v);
            for (int i = 0; i < PB_CELLS; i++)
                if (p.at[i] == PB_PEBBLE) put_piece(&s, NULL, i % PBF_PEBBLES, PB_X(i), PB_Y(i), 0.95f, 0);
            put_piece(&s, pbf_paint_ball, 0, w / 2, h / 2, 1.35f, 0);
        }
        for (int yy = 0; yy < H; yy++)          /* what ran over the frame: the frame again */
            for (int xx = 0; xx < W; xx++)
                if (xx < f || yy < f || xx >= W - f || yy >= H - f)
                    memcpy(o + 4 * (yy * W + xx), wood + 4 * (yy * W + xx), 4);
        art_blend(rgba, size, size, o, W, H, (size - W) / 2, 0);
    }
    free(o);
    free(wood);
}

static int busy(void) { return moving(); }      /* the end waits for the ball */

static const game pebblefootball_game = {
    .id = "pebblefootball", .order = 89, .variants = 3, .variant_first = 0, .fill = 1, .tools = 1,
    .thumb = thumb, .token = token, .start = start, .layout = layout, .draw = draw,
    .press = press, .motion = motion, .release = release, .undo = undo, .turn = turn, .status = status,
    .bar = bar, .script = script, .busy = busy, .history = history,
};
REGISTER_GAME(pebblefootball_game)
