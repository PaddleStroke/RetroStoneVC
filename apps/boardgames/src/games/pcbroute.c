/*
 * Trace Route in RetroStone Board, for one player: a printed circuit board to route, as in a CAD program (the rules:
 * pcbroute_rules.c; the levels: pcbroute_levels.h; how it is drawn: a look, pcbroute_look_*.c). The board fills the
 * room, turned a quarter on a tall screen when its cells grow so (drawn into a picture of its own, then turned).
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 *
 * The finger: down on copper of a net on the layer drawn on (a pad, a wire, a via), then slid: the stroke follows it
 * cell by cell in 8 ways. The finger's cell is read with some slack (it must clearly leave a cell for the next), the
 * way from the stroke's end to it walks straight then at 45 degrees as a CAD router does (the other bend first when
 * that one is blocked, round a small obstacle when both are), back over the stroke takes it back, a refused piece is
 * shown as such and goes no further. Reaching a pad of the net ends the stroke there. Lifted: laid, one move. Down on
 * a cell where the net's copper is on another layer only (a wire's end, a pad on the other side): a via is dropped
 * there as the stroke sets off. Held still half a second (the stroke's end, or where the finger went down): what is
 * drawn is laid, a via dropped there (none on a through-hole pad or a via) and the next layer taken, the stroke going
 * on on it; held on, the layers come round in turn. A tap on a wire of the layer: ripped up; on a pad: its net shown;
 * on a wire of another layer only: that layer taken. Tools: a button a layer (in its colour, the one drawn on lit),
 * the hint (the designer's routing of the next open net; it costs a star). Keys: 1..4 a layer, space the next, L the
 * next look (PCB_LOOK=<name> in the environment picks the first).
 * The bar: the vias, the cost (the length, 10 straight and 14 across, and 40 a via) beside the par's flag, the stars
 * the board would get as it stands. Solved: the look's current runs along every net, then the shell's card.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "games/pcbroute.h"
#include "games/pcbroute_look.h"
#include "games/pzkit.h"
#include "games/pztools.h"
#include "shell.h"


#define MARGIN 0.7f                             /* room round the board, cells (the outline, a part over its edge) */
#define SLACK 0.2f                              /* how far past a cell's edge the finger goes to take the next */
#define HOLD_MS 520                             /* a hold: a via and the next layer */
#define HOLD_SHOW 160                           /* the hold's light shows after this */
#define TAP_MS 450
#define BAD_MS 800
#define SOLVED_MS 1500                          /* the solved board's current, before the card */
#define FOCUS_MS 1400
#define GROUPS 1024

/* the skins the player chooses from (kept as "pcbroute/skin"): a look, and the fab look's palette (-1: none) */
void pcb_fab_palette(int p);                    /* pcbroute_look_fab.c: 0 green, 1 purple, 2 black, 3 blue */
static const struct { const pcb_look *look; int pal; } SKINS[] = {
    {&pcb_look_eagle, -1}, {&pcb_look_fab, 0}, {&pcb_look_fab, 1}, {&pcb_look_fab, 2}, {&pcb_look_fab, 3},
    {&pcb_look_paper, -1}, {&pcb_look_neon, -1},
};
#define NSKINS ((int)(sizeof SKINS / sizeof SKINS[0]))
static int skin = -1, skin_env;                 /* skin_env: PCB_LOOK chose it (the screenshots: PCB_FAB too) */
static int picking, card_w;                     /* the skins' picker shows; its cards' width */
static int card_hit(float px, float py);

static pcb_game G;
static int layer, hints, serial, made_serial = -1, own_text;
static int grp[GROUPS], ngrp;                   /* the moves of the rules each move of the player made (undo) */
static Uint32 solved_at, bad_at, burst_at, focus_at;
static int bad = -1, burst_cell = -1, burst_layer, focus_net = -1;

/* the room, the board's picture and where it is */
static box room;
static int turned, mx, my, pic_w, pic_h;        /* the margins, the picture's size (unturned) */
int pcb_turned;                                 /* the same for the looks: names kept upright on a turned board */
static float cell, scx, scy;                    /* a cell's side, the picture's centre on the screen */
static SDL_Texture *t_board, *t_via, *t_trace, *t_flag;
static int tb_w, tb_h, made_small = -1;

/* the stroke under the finger */
static struct {
    int on, drawing, moved;                     /* down on the board; a stroke begun on copper; it has moved off */
    int net, tgt;                               /* its net, the cell the finger is taken to be on */
    int16_t cells[PCB_CELLS];
    int n, ok, ended;                           /* ok 0: its last piece refused; ended: it reached a pad of the net */
    int via_pending, via_made, moves;           /* a via to drop at its start; the rules' moves made meanwhile */
    Uint32 t0, still_t;
    float sx, sy;                               /* where the finger was last still (cells) */
} D;

static void skin_set(int k, int keep)
{
    skin = k < 0 || k >= NSKINS ? 0 : k;
    if (SKINS[skin].pal >= 0 && !skin_env) pcb_fab_palette(SKINS[skin].pal);
    if (keep) {
        uint8_t v = (uint8_t)skin;
        ui_save_set("pcbroute/skin", &v, 1);
    }
}

static void skin_pick(void)                     /* PCB_LOOK=<name> first (the screenshots), else the one kept */
{
    if (skin >= 0) return;
    const char *e = getenv("PCB_LOOK");
    if (e && *e) {
        skin_env = 1;
        skin = 0;
        for (int i = NSKINS - 1; i >= 0; i--)
            if (SKINS[i].look->name && !strcmp(SKINS[i].look->name, e)) skin = i;
        return;
    }
    uint8_t v = 0;
    skin_set(ui_save_get("pcbroute/skin", &v, 1) == 1 ? v : 0, 0);
}

static const pcb_look *look(void) { skin_pick(); return SKINS[skin].look; }

static int W(void) { return G.b.w; }
static int solved(void) { return G.b.w > 0 && pcb_solved(&G); }
static int nlt(void) { return G.b.layers > 1 ? G.b.layers : 0; }   /* the layer buttons (none for one layer) */

/* ---- where things are ------------------------------------------------------------------------------------------- */
static void to_cells(float x, float y, float *fx, float *fy)   /* the screen to the board (cells from its corner) */
{
    float tx, ty;
    if (turned) {
        tx = pic_w / 2.0f + (y - scy);
        ty = pic_h / 2.0f + (scx - x);
    } else {
        tx = x - (scx - pic_w / 2.0f);
        ty = y - (scy - pic_h / 2.0f);
    }
    *fx = (tx - mx) / cell;
    *fy = (ty - my) / cell;
}

static void to_screen(float fx, float fy, float *x, float *y)
{
    float tx = mx + fx * cell, ty = my + fy * cell;
    if (turned) {
        *x = scx - (ty - pic_h / 2.0f);
        *y = scy + (tx - pic_w / 2.0f);
    } else {
        *x = scx - pic_w / 2.0f + tx;
        *y = scy - pic_h / 2.0f + ty;
    }
}

static void cell_screen(int c, float *x, float *y) { to_screen(c % W() + 0.5f, c / W() + 0.5f, x, y); }

static void layout(box b)
{
    room = b;
    made_serial = serial;
    int w = G.b.w > 0 ? G.b.w : 8, h = G.b.h > 0 ? G.b.h : 8;
    float c0 = fminf(b.w / (w + 2 * MARGIN), b.h / (h + 2 * MARGIN));
    float c1 = fminf(b.w / (h + 2 * MARGIN), b.h / (w + 2 * MARGIN));
    pcb_turned = turned = c1 > c0 * 1.04f;
    cell = floorf(fminf(turned ? c1 : c0, 1.7f * ui.unit));
    if (cell < 4) cell = 4;
    int m = (int)ceilf(MARGIN * cell), bw = (int)(w * cell), bh = (int)(h * cell);
    mx = my = m;
    pic_w = bw + 2 * m + (bw & 1);                 /* even: the picture turns about a whole pixel */
    pic_h = bh + 2 * m + (bh & 1);
    scx = floorf(b.x + b.w / 2);
    scy = floorf(b.y + b.h / 2);
    float sw = (float)(turned ? pic_h : pic_w), sh = (float)(turned ? pic_w : pic_h);
    ui_board_used(scx - sw / 2, scy - sh / 2, sw, sh);
    ui_tools_shown(nlt() + 2);
    if (getenv("PCB_DEBUG"))                    /* where the cells are (the screenshots' gestures) */
        fprintf(stderr, "pcbroute: room %g %g %g %g cell %g turned %d centre %g %g picture %d %d margin %d\n", b.x, b.y,
                b.w, b.h, cell, turned, scx, scy, pic_w, pic_h, mx);
}

/* ---- the moves -------------------------------------------------------------------------------------------------- */
static void push(int moves)
{
    if (moves <= 0) return;
    if (ngrp == GROUPS) {                       /* the oldest forgotten */
        memmove(grp, grp + 1, (GROUPS - 1) * sizeof grp[0]);
        ngrp--;
    }
    grp[ngrp++] = moves;
}

static void deny(int c)
{
    bad = c;
    bad_at = ui_ms();
    ui_sound(SND_DENY);
}

/* after a move: a net newly joined rings, the board solved starts its current */
static void after(uint16_t was, int sound)
{
    if (pcb_solved(&G)) {
        if (!solved_at) solved_at = ui_ms() ? ui_ms() : 1;
        return;
    }
    solved_at = 0;
    if (!sound) return;
    if (G.joined & ~was) ui_sound(SND_MOVE);
    else ui_sound(SND_PLACE);
}

static void stroke_reset(void)
{
    D.on = D.drawing = D.moved = D.n = D.ended = D.via_pending = D.via_made = D.moves = 0;
    D.ok = 1;
    D.net = D.tgt = -1;
}

static void begin(void)
{
    layer = hints = ngrp = picking = 0;
    solved_at = 0;
    bad = burst_cell = focus_net = -1;
    stroke_reset();
    serial++;
}

static void start(int level)
{
    const char *own = getenv("PCB_LEVEL_TEXT");   /* a level of one's own to try (the designer's) */
    own_text = 0;
    if (own && *own && pcb_parse(&G.b, own)) {
        pcb_begin(&G);
        own_text = 1;
    } else if (!pcb_level(&G, level)) {
        memset(&G, 0, sizeof G);
    }
    begin();
}

static int undo_moves(int k)
{
    int done = 0;
    while (k-- > 0)
        if (pcb_undo(&G)) done++;
    return done;
}

static int undo(void)
{
    if (D.on) {                                 /* a stroke under way: dropped */
        undo_moves(D.moves);
        stroke_reset();
    }
    if (!ngrp) return 0;
    int back = undo_moves(grp[--ngrp]);
    if (!back) ngrp = 0;                        /* further back than the rules remember: nothing older either */
    if (!pcb_solved(&G)) solved_at = 0;
    return back > 0;
}

static int status(void) { return solved() ? GS_WIN0 : GS_PLAY; }
static int turn(void) { return 0; }
static int score(void) { return G.cost; }
static int par(void) { return G.b.par; }
static int level_stars(void) { return solved() ? pzk_stars(pcb_stars(&G), hints, 0) : 0; }
static int busy(void) { return solved_at && ui_ms() - solved_at < SOLVED_MS; }

/* the stars the board would get at its cost now (the hints counted) */
static int stars_now(void)
{
    int p = G.b.par, c = G.cost, k = !p || c <= p ? 3 : c * 100 <= p * (100 + PCB_STAR2) ? 2 : 1;
    return pzk_stars(k, hints, 0);
}

/* ---- the stroke ------------------------------------------------------------------------------------------------- */
static int way_of(int a, int b)
{
    int dx = b % W() - a % W(), dy = b / W() - a / W();
    for (int d = 0; d < 8; d++) {
        static const int DX[8] = {1, 1, 0, -1, -1, -1, 0, 1}, DY[8] = {0, 1, 1, 1, 0, -1, -1, -1};
        if (DX[d] == dx && DY[d] == dy) return d;
    }
    return -1;
}

static int net_pad_here(int c, int net, int l)  /* a pad of the net with copper on that layer */
{
    int p = pcb_pad_at(&G.b, c);
    return p >= 0 && G.b.pad[p].net == net && pcb_pad_on(&G.b, p, l);
}

static int through(int c)                       /* the layers joined there already: a via, a through-hole pad */
{
    if (G.c.via[c]) return 1;
    int p = pcb_pad_at(&G.b, c);
    return p >= 0 && G.b.pad[p].kind == PCB_PAD_TH;
}

static int in_stroke(int c)
{
    for (int i = 0; i < D.n; i++)
        if (D.cells[i] == c) return i;
    return -1;
}

/* the cells from a (not in it) to b: straight first then across, or across first */
static int walk(int a, int b, int across_first, int16_t *out)
{
    int x = a % W(), y = a / W(), tx = b % W(), ty = b / W(), n = 0;
    int dx = tx - x, dy = ty - y, ax = abs(dx), ay = abs(dy), sx = (dx > 0) - (dx < 0), sy = (dy > 0) - (dy < 0);
    int dg = ax < ay ? ax : ay, st = (ax > ay ? ax : ay) - dg;
    for (int ph = 0; ph < 2; ph++) {
        int diag = across_first ? ph == 0 : ph == 1;
        for (int k = 0; k < (diag ? dg : st); k++) {
            if (diag) { x += sx; y += sy; }
            else if (ax > ay) x += sx;
            else y += sy;
            out[n++] = (int16_t)(x + y * W());
        }
    }
    return n;
}

/* can the stroke step from c the way w (c taken as the net's copper: the stroke's cells are not laid yet)? */
static int step_ok(int c, int w)
{
    uint8_t was = G.c.cu[layer][c];
    if (!was) G.c.cu[layer][c] = (uint8_t)(D.net + 1);   /* for the check only, put back at once */
    int ok = pcb_check_cu(&G.b, &G.c, D.net, layer, c, w) == PCB_OK;
    G.c.cu[layer][c] = was;
    return ok;
}

/* how many of the path's cells can be laid one after another from a (a pad of the net reached: up to it) */
static int good_part(int a, const int16_t *p, int n, int *end)
{
    *end = 0;
    for (int i = 0; i < n; i++) {
        int w = way_of(a, p[i]);
        if (w < 0 || in_stroke(p[i]) >= 0 || !step_ok(a, w)) return i;
        if (net_pad_here(p[i], D.net, layer)) { *end = 1; return i + 1; }
        a = p[i];
    }
    return n;
}

/* round a small obstacle: the cheapest way from a to b that the rules take (10 straight, 14 across, 4 a bend), no
 * longer than half again the straight way; 0: none */
static int around(int a, int b, int16_t *out)
{
    enum { MAXN = PCB_CELLS * 8 };
    static int cost[MAXN], from[MAXN];
    static unsigned char done[MAXN];
    int n = G.b.w * G.b.h, ax = a % W(), ay = a / W(), bx = b % W(), by = b / W();
    int ddx = abs(bx - ax), ddy = abs(by - ay);
    if (ddx > 5 || ddy > 5) return 0;
    int oct = 10 * (ddx > ddy ? ddx : ddy) + 4 * (ddx < ddy ? ddx : ddy), limit = oct * 3 / 2 + 30;
    /* a window round the two cells: the search stays in it */
    int wx0 = (ax < bx ? ax : bx) - 3, wx1 = (ax > bx ? ax : bx) + 3, wy0 = (ay < by ? ay : by) - 3,
        wy1 = (ay > by ? ay : by) + 3;
    if (wx0 < 0) wx0 = 0;
    if (wy0 < 0) wy0 = 0;
    if (wx1 >= G.b.w) wx1 = G.b.w - 1;
    if (wy1 >= G.b.h) wy1 = G.b.h - 1;
    (void)n;
    for (int y = wy0; y <= wy1; y++)
        for (int x = wx0; x <= wx1; x++)
            for (int d = 0; d < 8; d++) {
                int i = (x + y * W()) * 8 + d;
                cost[i] = 1 << 28;
                done[i] = 0;
                from[i] = -1;
            }
    int best = -1;
    for (int d = 0; d < 8; d++) {               /* the first steps */
        static const int DX[8] = {1, 1, 0, -1, -1, -1, 0, 1}, DY[8] = {0, 1, 1, 1, 0, -1, -1, -1};
        int x = ax + DX[d], y = ay + DY[d];
        if (x < wx0 || y < wy0 || x > wx1 || y > wy1) continue;
        int c = x + y * W();
        if (in_stroke(c) >= 0 || !step_ok(a, d)) continue;
        if (c != b && net_pad_here(c, D.net, layer)) continue;
        cost[c * 8 + d] = d & 1 ? 14 : 10;
    }
    for (int it = 0; it < 2000; it++) {
        int v = -1, vc = 1 << 28;
        for (int y = wy0; y <= wy1; y++)        /* the cheapest open state, with the way left to go */
            for (int x = wx0; x <= wx1; x++)
                for (int d = 0; d < 8; d++) {
                    int i = (x + y * W()) * 8 + d;
                    if (done[i] || cost[i] >= (1 << 28)) continue;
                    int ex = abs(bx - x), ey = abs(by - y), h = 10 * (ex > ey ? ex : ey) + 4 * (ex < ey ? ex : ey);
                    if (cost[i] + h < vc) { vc = cost[i] + h; v = i; }
                }
        if (v < 0 || vc > limit) break;
        done[v] = 1;
        int c = v / 8, dir = v % 8;
        if (c == b) { best = v; break; }
        for (int d = 0; d < 8; d++) {
            static const int DX[8] = {1, 1, 0, -1, -1, -1, 0, 1}, DY[8] = {0, 1, 1, 1, 0, -1, -1, -1};
            int x = c % W() + DX[d], y = c / W() + DY[d];
            if (x < wx0 || y < wy0 || x > wx1 || y > wy1 || ((d - dir) & 7) == 4) continue;
            int o = x + y * W();
            if (o == a || in_stroke(o) >= 0) continue;
            if (o != b && net_pad_here(o, D.net, layer)) continue;
            if (!step_ok(c, d)) continue;
            int k = cost[v] + (d & 1 ? 14 : 10) + (d != dir ? 4 : 0);
            if (k < cost[o * 8 + d]) { cost[o * 8 + d] = k; from[o * 8 + d] = v; }
        }
    }
    if (best < 0) return 0;
    int16_t rev[64];
    int m = 0;
    for (int v = best; v >= 0 && m < 64; v = from[v]) rev[m++] = (int16_t)(v / 8);
    for (int i = 0; i < m; i++) out[i] = rev[m - 1 - i];
    return m;
}

static void ensure_via_failed(void)
{
    deny(D.cells[0]);
    D.drawing = 0;
}

static int ensure_via(void)                     /* the via a stroke from another layer's copper sets off from */
{
    if (!D.via_pending) return 1;
    int c = D.cells[0];
    if (pcb_check_via(&G, D.net, c) != PCB_OK || !pcb_via(&G, D.net, c)) {
        ensure_via_failed();
        return 0;
    }
    D.moves++;
    D.via_pending = 0;
    D.via_made = 1;
    ui_sound_soft(SND_PLACE, 0.6f);
    return 1;
}

static void append(const int16_t *p, int n, int good, int end)
{
    for (int i = 0; i < good && D.n < PCB_CELLS; i++) D.cells[D.n++] = p[i];
    if (good < n && D.n < PCB_CELLS) {          /* the refused piece, shown as such */
        D.cells[D.n++] = p[good];
        D.ok = 0;
    }
    if (end && good > 0) {
        D.ended = 1;
        ui_sound_soft(SND_TAP, 0.7f);
    }
}

static void steer(int T)                        /* the stroke on to the cell T */
{
    int i = in_stroke(T);
    if (i >= 0) {                               /* back over the stroke: taken back */
        if (i + 1 < D.n) {
            D.n = i + 1;
            D.ok = 1;
            D.ended = i > 0 && net_pad_here(T, D.net, layer);
        }
        return;
    }
    if (!D.ok) {                                /* the refused piece goes: try again from the last good cell */
        D.n--;
        D.ok = 1;
    }
    if (D.ended) return;
    if (!ensure_via()) return;
    int a = D.cells[D.n - 1];
    static int16_t pa[PCB_MAXW + PCB_MAXH], pb[PCB_MAXW + PCB_MAXH], pc[64];
    int na = walk(a, T, 0, pa), nb = walk(a, T, 1, pb), ea, eb;
    if (!na) return;
    int ga = good_part(a, pa, na, &ea), gb = good_part(a, pb, nb, &eb);
    /* straight first, unless the stroke runs across and goes on so */
    int last = D.n >= 2 ? way_of(D.cells[D.n - 2], a) : -1, first_b = way_of(a, pb[0]);
    int pref_b = last >= 0 && (last & 1) && last == first_b;
    if (pref_b && (gb == nb || eb)) { append(pb, nb, gb, eb); return; }
    if (ga == na || ea) { append(pa, na, ga, ea); return; }
    if (gb == nb || eb) { append(pb, nb, gb, eb); return; }
    int nc = around(a, T, pc);
    if (nc) {
        int ec, gc = good_part(a, pc, nc, &ec);
        append(pc, nc, gc, ec);
        return;
    }
    if (gb > ga) append(pb, nb, gb, eb);
    else append(pa, na, ga, ea);
}

/* the stroke so far laid (one move of the rules); the cell it ends at */
static int lay(void)
{
    int n = D.ok ? D.n : D.n - 1, end = D.cells[0];
    if (n >= 2) {
        int why, go = pcb_check_stroke(&G, D.net, layer, D.cells, n, &why);   /* how far it goes (pcb_route: the
                                                 * pieces laid, fewer along the net's own copper) */
        if (pcb_route(&G, D.net, layer, D.cells, n) > 0) D.moves++;
        end = D.cells[go];
        if (go < n - 1) deny(D.cells[go + 1]);
    }
    return end;
}

/* the finger held still long enough: what is drawn laid, a via, the next layer */
static void hold_step(void)
{
    if (!ensure_via()) return;
    D.via_made = 0;                             /* (held there: wanted, kept when the finger lifts) */
    if (!D.ok) {
        D.n--;
        D.ok = 1;
    }
    uint16_t was = G.joined;
    int e = lay();
    D.cells[0] = (int16_t)e;
    D.n = 1;
    D.tgt = e;
    D.moved = 1;
    if (!through(e)) {
        if (pcb_check_via(&G, D.net, e) != PCB_OK || !pcb_via(&G, D.net, e)) {
            deny(e);
            return;
        }
        D.moves++;
    }
    layer = (layer + 1) % G.b.layers;
    burst_cell = e;
    burst_layer = layer;
    burst_at = ui_ms() ? ui_ms() : 1;
    ui_sound(SND_PLACE);
    after(was, 0);
}

/* held on: a step each HOLD_MS, at its own instant (not at the frame that sees it: a game played again from its record
 * draws fewer frames, and must take as many steps) */
static void hold_tick(void)
{
    Uint32 now = ui_play_ms();
    if (D.on && now - D.still_t > 60000) {      /* a leap (a game played again that was left in a stroke): its lifting
                                                 * was not heard, what it laid stays */
        push(D.moves);
        stroke_reset();
    }
    while (D.on && D.drawing && G.b.layers > 1 && !D.ended && !solved() && now - D.still_t >= HOLD_MS) {
        D.still_t += HOLD_MS;
        hold_step();
    }
}

/* the cell a finger at (fx, fy) means: its own, or a neighbour's copper close by (the layer drawn on first) */
static int pick(float fx, float fy, int *net, int *here)
{
    int bx = (int)floorf(fx), by = (int)floorf(fy), best = -1;
    float bd = 1e9f;
    *net = -1;
    *here = 0;
    for (int oy = -1; oy <= 1; oy++)
        for (int ox = -1; ox <= 1; ox++) {
            int x = bx + ox, y = by + oy;
            if (x < 0 || y < 0 || x >= G.b.w || y >= G.b.h) continue;
            float d = hypotf(fx - x - 0.5f, fy - y - 0.5f);
            if ((ox || oy) && d > 0.85f) continue;
            int c = x + y * W(), n = G.c.cu[layer][c] - 1, h = n >= 0;
            if (n < 0)
                for (int l = 0; l < G.b.layers && n < 0; l++) n = G.c.cu[l][c] - 1;
            if (n < 0) continue;
            float s = d + (h ? 0 : 0.6f);
            if (s < bd) { bd = s; best = c; *net = n; *here = h; }
        }
    return best;
}

/* ---- the hint: the designer's routing of the next open net ------------------------------------------------------- */
static int parse_cell(const char *s)
{
    if (!s || *s < 'a' || *s > 'z') return -1;
    int x = *s - 'a', y = atoi(s + 1) - 1;
    if (x >= G.b.w || y < 0 || y >= G.b.h) return -1;
    return x + y * W();
}

static int token_net(const pcb_game *t, const char *tok)
{
    const char *p = strchr(tok, ':');
    if (!p) return -1;
    if (tok[0] >= '0' && tok[0] <= '9') return p[1] >= 'a' && p[1] <= 'p' ? p[1] - 'a' : -1;
    if (tok[0] == 'v') {
        int l = tok[1] - '0', c = parse_cell(p + 1);
        if (l < 0 || l >= PCB_LAYERS || c < 0) return -1;
        return t->c.cu[l][c] - 1;
    }
    return -1;
}

static int play_tokens(char (*tok)[PCB_TOKEN], const int *tnet, int nt, int net, int *moves)
{
    for (int i = 0; i < nt; i++) {
        if (tnet[i] != net) continue;
        if (!pcb_script(&G, tok[i])) return 0;
        (*moves)++;
    }
    return 1;
}

static void hint(void)
{
    if (solved()) return;
    int lv = ui.level;
    if (own_text || lv < 0 || lv >= PCB_LEVELS || !pcb_solutions[lv]) { deny(-1); return; }
    pcb_game *t = malloc(sizeof *t);
    char (*tok)[PCB_TOKEN] = malloc(256 * sizeof *tok);
    int *tnet = malloc(256 * sizeof *tnet), nt = 0;
    if (!t || !tok || !tnet || !pcb_level(t, lv)) goto out;
    for (const char *s = pcb_solutions[lv]; *s && nt < 256;) {   /* the solution played on a bare board: each
                                                                  * piece's net */
        int n = 0;
        while (*s == ' ') s++;
        while (s[n] && s[n] != ' ') n++;
        if (!n) break;
        if (n < PCB_TOKEN) {
            memcpy(tok[nt], s, (size_t)n);
            tok[nt][n] = 0;
            tnet[nt] = token_net(t, tok[nt]);
            pcb_script(t, tok[nt]);
            nt++;
        }
        s += n;
    }
    int net = -1;
    for (int i = 0; i < nt && net < 0; i++)
        if (tnet[i] >= 0 && !pcb_joined(&G, tnet[i])) net = tnet[i];
    if (net < 0) { deny(-1); goto out; }
    uint16_t was = G.joined;
    int moves = 0;
    if (pcb_rip_net(&G, net)) moves++;
    if (!play_tokens(tok, tnet, nt, net, &moves)) {
        /* in the way: the other nets' copper where the designer's goes (or beside it), ripped up; then again */
        int all = 0;
        for (int l = 0; l < t->b.layers; l++)
            for (int c = 0; c < t->b.w * t->b.h; c++) {
                if (t->c.cu[l][c] != net + 1) continue;
                for (int oy = -1; oy <= 1; oy++)
                    for (int ox = -1; ox <= 1; ox++) {
                        int x = c % W() + ox, y = c / W() + oy;
                        if (x < 0 || y < 0 || x >= G.b.w || y >= G.b.h) continue;
                        for (int l2 = 0; l2 < G.b.layers; l2++) {
                            int o = G.c.cu[l2][x + y * W()] - 1;
                            if (o >= 0 && o != net && (l2 == l || t->c.via[c])) all |= 1 << o;
                        }
                    }
            }
        for (int o = 0; o < PCB_NETS; o++)
            if (all >> o & 1 && pcb_rip_net(&G, o)) moves++;
        if (pcb_rip_net(&G, net)) moves++;
        if (!play_tokens(tok, tnet, nt, net, &moves)) {
            undo_moves(moves);
            deny(-1);
            goto out;
        }
    }
    hints++;
    push(moves);
    focus_net = net;
    focus_at = ui_ms() ? ui_ms() : 1;
    after(was, 1);
out:
    free(t);
    free(tok);
    free(tnet);
}

/* ---- the pointer ------------------------------------------------------------------------------------------------ */
static void tap(int c)
{
    int n = G.c.cu[layer][c] - 1, p = pcb_pad_at(&G.b, c);
    uint16_t was = G.joined;
    if (n >= 0 && p < 0 && (G.c.link[layer][c] || G.c.via[c])) {   /* a wire of this layer, a via: ripped up */
        if (pcb_rip(&G, layer, c)) {
            push(1);
            ui_sound_soft(SND_CAPTURE, 0.7f);
            after(was, 0);
        } else deny(c);
        return;
    }
    if (n >= 0) {                               /* a pad, a via: its net shown */
        focus_net = n;
        focus_at = ui_ms() ? ui_ms() : 1;
        ui_sound_soft(SND_TAP, 0.6f);
        return;
    }
    for (int k = 1; k < G.b.layers; k++) {      /* another layer's wire only: that layer */
        int l = (layer + k) % G.b.layers;
        if (G.c.cu[l][c] && G.c.link[l][c]) {
            layer = l;
            ui_sound(SND_TAP);
            return;
        }
    }
}

static void use_tool(int t)
{
    if (t < nlt()) {
        if (layer != t) {
            layer = t;
            ui_sound(SND_TAP);
        }
        return;
    }
    if (t == nlt()) hint();
    if (t == nlt() + 1) {
        picking = !picking;
        card_w = 0;                             /* the cards drawn again (a target's pixels may be lost) */
        ui_sound(SND_TAP);
    }
}

static void press(float x, float y)
{
    int t = ui_tool_hit(x, y);
    if (t >= 0) {
        if (picking && t != nlt() + 1) picking = 0;
        if (!solved()) use_tool(t);             /* (solved: the shell hears no tap but the tools', no card's) */
        ui_animate();
        return;
    }
    if (picking) {                              /* a card: that skin, kept; elsewhere: the picker goes */
        int k = card_hit(x, y);
        if (k >= 0) skin_set(k, 1);
        picking = 0;
        ui_sound(SND_TAP);
        ui_animate();
        return;
    }
    if (solved() || !G.b.w) return;
    float fx, fy;
    to_cells(x, y, &fx, &fy);
    push(D.moves);                              /* (a stroke whose lifting was not heard: what it laid stays) */
    stroke_reset();
    D.on = 1;
    D.t0 = D.still_t = ui_play_ms();
    D.sx = fx;
    D.sy = fy;
    int net, here, c = pick(fx, fy, &net, &here);
    if (c < 0) return;
    D.drawing = 1;
    D.net = net;
    D.cells[0] = (int16_t)c;
    D.n = 1;
    D.tgt = c;
    D.via_pending = !here;
    ui_animate();
}

static void motion(float x, float y)
{
    if (!D.on || !D.drawing) return;
    hold_tick();
    if (!D.drawing) return;
    float fx, fy;
    to_cells(x, y, &fx, &fy);
    if (hypotf(fx - D.sx, fy - D.sy) > 0.3f) {  /* moving: the hold starts again */
        D.sx = fx;
        D.sy = fy;
        D.still_t = ui_play_ms();
    }
    /* the finger's cell, with slack: the last one kept until the finger is clearly out of it */
    int cx = (int)floorf(clampf(fx, 0, G.b.w - 0.001f)), cy = (int)floorf(clampf(fy, 0, G.b.h - 0.001f));
    int cand = cx + cy * W();
    if (cand != D.tgt) {
        float tx = D.tgt % W() + 0.5f, ty = D.tgt / W() + 0.5f;
        if (fmaxf(fabsf(fx - tx), fabsf(fy - ty)) > 0.5f + SLACK) {
            D.tgt = cand;
            D.moved = 1;
            steer(cand);
        }
    }
    ui_animate();
}

static void release(float x, float y)
{
    (void)x;
    (void)y;
    hold_tick();                                /* (a step due since the last frame) */
    if (!D.on) return;
    if (!D.drawing) {
        push(D.moves);
        stroke_reset();
        return;
    }
    if (!D.moved && !D.moves && D.n == 1 && ui_play_ms() - D.t0 < TAP_MS) {
        tap(D.cells[0]);
        stroke_reset();
        return;
    }
    uint16_t was = G.joined;
    int before = D.moves;
    lay();
    int laid = D.moves > before;
    if (!laid && D.via_made && D.moves == 1) {  /* a via dropped for nothing: taken back */
        undo_moves(1);
        D.moves = 0;
    }
    push(D.moves);
    after(was, laid);
    stroke_reset();
}

static void key(SDL_Keycode k)
{
    if (k >= SDLK_1 && k <= SDLK_4 && k - SDLK_1 < G.b.layers) layer = k - SDLK_1;
    else if (k == SDLK_SPACE && G.b.layers > 1) layer = (layer + 1) % G.b.layers;
    else if (k == SDLK_l) {                     /* the next skin */
        skin_pick();
        skin_set((skin + 1) % NSKINS, 1);
    } else return;
    ui_sound(SND_TAP);
    ui_animate();
}

static int script(const char *moves)
{
    char tok[256];
    int n;
    while (sscanf(moves, " %255s%n", tok, &n) == 1) {
        moves += n;
        uint16_t was = G.joined;
        if (!strcmp(tok, "u")) {
            if (!undo()) return 0;
            continue;
        }
        if (!strcmp(tok, "h")) {
            hint();
            continue;
        }
        int l = tok[0] >= '0' && tok[0] <= '9' ? tok[0] - '0' : (tok[0] == 'v' || tok[0] == 'x') ? tok[1] - '0' : -1;
        if (!pcb_script(&G, tok)) return 0;
        push(1);
        if (l >= 0 && l < G.b.layers) layer = l;
        after(was, 0);
    }
    return 1;
}

/* ---- the pictures ------------------------------------------------------------------------------------------------ */
static const uint8_t E_PAD[3] = {54, 198, 62}, E_TOP[3] = {222, 54, 48}, E_BOT[3] = {62, 96, 230},
                     E_IN1[3] = {176, 84, 206}, E_IN2[3] = {40, 172, 178}, E_AIR[3] = {230, 224, 70},
                     E_DIM[3] = {170, 164, 78}, E_SILK[3] = {200, 200, 200}, E_BLACK[3] = {0, 0, 0},
                     E_PANEL[3] = {14, 14, 16};

static void unpack(uint32_t c, uint8_t o[3])
{
    o[0] = (uint8_t)(c >> 16);
    o[1] = (uint8_t)(c >> 8);
    o[2] = (uint8_t)c;
}

/* a dark rounded panel (Eagle's window) filling the picture, its edge soft */
static void panel(uint8_t *o, int size, float inset, float rad)
{
    float a = inset * size, b = size - inset * size, r = rad * size;
    for (int y = 0; y < size; y++)
        for (int x = 0; x < size; x++) {
            float px = x + 0.5f, py = y + 0.5f;
            float qx = fmaxf(fmaxf(a + r - px, px - (b - r)), 0), qy = fmaxf(fmaxf(a + r - py, py - (b - r)), 0);
            float inside = fminf(fminf(px - a, b - px), fminf(py - a, b - py));
            float d = qx > 0 && qy > 0 ? r - hypotf(qx, qy) : inside;
            pzk_over(o + 4 * (y * size + x), E_PANEL, clampf(d + 0.5f, 0, 1));
        }
}

static void st(uint8_t *o, int size, float x0, float y0, float x1, float y1, float w, const uint8_t c[3])
{
    pzk_stroke(o, size, size, x0 * size, y0 * size, x1 * size, y1 * size, w * size / 2, c, 1);
}

static void dot(uint8_t *o, int size, float x, float y, float r, const uint8_t c[3])
{
    pzk_ball(o, size, size, x * size, y * size, r * size, c, 1, 0);
}

static void pad_pic(uint8_t *o, int size, float x, float y, float r)   /* a green pad, its hole */
{
    dot(o, size, x, y, r, E_PAD);
    dot(o, size, x, y, r * 0.4f, E_BLACK);
}

/* a board in a picture: the panel, the outline, the parts' outlines faint, the pads; the airwires */
static void paint_board(const pcb_game *g, int size, uint8_t *o)
{
    const pcb_board *b = &g->b;
    panel(o, size, 0.03f, 0.1f);
    if (b->w < 1 || b->h < 1) return;
    float room = 0.82f, q = room / (b->w > b->h ? b->w : b->h), ox = 0.5f - q * b->w / 2, oy = 0.5f - q * b->h / 2;
    float lw = fmaxf(1.0f / size, 0.012f);
    st(o, size, ox, oy, ox + q * b->w, oy, lw, E_DIM);
    st(o, size, ox + q * b->w, oy, ox + q * b->w, oy + q * b->h, lw, E_DIM);
    st(o, size, ox + q * b->w, oy + q * b->h, ox, oy + q * b->h, lw, E_DIM);
    st(o, size, ox, oy + q * b->h, ox, oy, lw, E_DIM);
    static const uint8_t FAINT[3] = {110, 110, 110};
    for (int k = 0; k < b->nparts; k++) {
        const pcb_part *p = &b->part[k];
        if (p->kind == PCB_PART_HOLE) {
            dot(o, size, ox + q * (p->x + p->w / 2.0f), oy + q * (p->y + p->h / 2.0f), q * 0.5f, FAINT);
            dot(o, size, ox + q * (p->x + p->w / 2.0f), oy + q * (p->y + p->h / 2.0f), q * 0.36f, E_BLACK);
            continue;
        }
        float x0 = ox + q * (p->x + 0.2f), y0 = oy + q * (p->y + 0.2f), x1 = ox + q * (p->x + p->w - 0.2f),
              y1 = oy + q * (p->y + p->h - 0.2f);
        st(o, size, x0, y0, x1, y0, lw, FAINT);
        st(o, size, x1, y0, x1, y1, lw, FAINT);
        st(o, size, x1, y1, x0, y1, lw, FAINT);
        st(o, size, x0, y1, x0, y0, lw, FAINT);
    }
    /* the airwires: each pad to the nearest one of its net before it */
    for (int i = 0; i < b->npads; i++)
        for (int j = 0, bj = -1; j <= i; j++) {
            if (j < i && b->pad[j].net == b->pad[i].net) {
                float d = hypotf((float)(b->pad[j].x - b->pad[i].x), (float)(b->pad[j].y - b->pad[i].y));
                if (bj < 0 || d < hypotf((float)(b->pad[bj].x - b->pad[i].x), (float)(b->pad[bj].y - b->pad[i].y)))
                    bj = j;
            }
            if (j == i && bj >= 0)
                st(o, size, ox + q * (b->pad[i].x + 0.5f), oy + q * (b->pad[i].y + 0.5f),
                   ox + q * (b->pad[bj].x + 0.5f), oy + q * (b->pad[bj].y + 0.5f), lw, E_AIR);
        }
    for (int i = 0; i < b->npads; i++) {
        const pcb_pad *d = &b->pad[i];
        float x = ox + q * (d->x + 0.5f), y = oy + q * (d->y + 0.5f);
        if (d->kind == PCB_PAD_TH) pad_pic(o, size, x, y, q * 0.36f);
        else dot(o, size, x, y, q * 0.3f, d->kind == PCB_PAD_TOP ? E_TOP : E_BOT);
    }
}

static void level_thumb(int level, int size, uint8_t *rgba)
{
    memset(rgba, 0, (size_t)size * size * 4);
    pcb_game *g = malloc(sizeof *g);
    if (g && pcb_level(g, level)) paint_board(g, size, rgba);
    free(g);
}

/* the chapters: one layer; thick wires and keepouts; two layers and vias; SMD parts; three layers; four */
static void chapter_icon(int chapter, int size, uint8_t *o)
{
    memset(o, 0, (size_t)size * size * 4);
    panel(o, size, 0.06f, 0.14f);
    float t = 0.075f, T = 0.15f;
    switch (chapter) {
    case 0:
        st(o, size, 0.24f, 0.7f, 0.44f, 0.7f, t, E_TOP);
        st(o, size, 0.44f, 0.7f, 0.64f, 0.5f, t, E_TOP);
        st(o, size, 0.64f, 0.5f, 0.64f, 0.3f, t, E_TOP);
        pad_pic(o, size, 0.24f, 0.7f, 0.1f);
        pad_pic(o, size, 0.64f, 0.3f, 0.1f);
        break;
    case 1:
        for (int y = 0; y < size; y++)          /* a keepout, hatched */
            for (int x = 0; x < size; x++) {
                float fx = (x + 0.5f) / size, fy = (y + 0.5f) / size;
                if (fx > 0.52f && fx < 0.8f && fy > 0.22f && fy < 0.5f && ((x + y) % (size / 12 + 2)) < 1 + size / 64) {
                    static const uint8_t H[3] = {90, 90, 90};
                    pzk_over(o + 4 * (y * size + x), H, 1);
                }
            }
        st(o, size, 0.22f, 0.72f, 0.78f, 0.72f, T, E_TOP);
        st(o, size, 0.22f, 0.32f, 0.4f, 0.32f, t, E_TOP);
        st(o, size, 0.4f, 0.32f, 0.5f, 0.42f, t, E_TOP);
        pad_pic(o, size, 0.22f, 0.72f, 0.12f);
        pad_pic(o, size, 0.78f, 0.72f, 0.12f);
        pad_pic(o, size, 0.22f, 0.32f, 0.09f);
        break;
    case 2:
        st(o, size, 0.5f, 0.2f, 0.5f, 0.8f, t, E_BOT);
        st(o, size, 0.2f, 0.5f, 0.72f, 0.5f, t, E_TOP);
        st(o, size, 0.72f, 0.5f, 0.8f, 0.42f, t, E_TOP);
        pad_pic(o, size, 0.72f, 0.5f, 0.075f);
        pad_pic(o, size, 0.5f, 0.2f, 0.09f);
        pad_pic(o, size, 0.5f, 0.8f, 0.09f);
        pad_pic(o, size, 0.2f, 0.5f, 0.09f);
        break;
    case 3: {                                   /* an SO chip: its outline, its pads, wires off them */
        st(o, size, 0.32f, 0.38f, 0.68f, 0.38f, 0.02f, E_SILK);
        st(o, size, 0.68f, 0.38f, 0.68f, 0.62f, 0.02f, E_SILK);
        st(o, size, 0.68f, 0.62f, 0.32f, 0.62f, 0.02f, E_SILK);
        st(o, size, 0.32f, 0.62f, 0.32f, 0.38f, 0.02f, E_SILK);
        for (int i = 0; i < 3; i++) {
            float x = 0.38f + 0.12f * i;
            st(o, size, x, 0.26f, x, 0.34f, 0.07f, E_TOP);
            st(o, size, x, 0.66f, x, 0.74f, 0.07f, E_TOP);
        }
        st(o, size, 0.38f, 0.26f, 0.38f, 0.16f, t * 0.8f, E_TOP);
        st(o, size, 0.62f, 0.74f, 0.62f, 0.84f, t * 0.8f, E_TOP);
        st(o, size, 0.5f, 0.74f, 0.5f, 0.8f, t * 0.8f, E_TOP);
        st(o, size, 0.5f, 0.8f, 0.3f, 0.8f, t * 0.8f, E_TOP);
        break;
    }
    case 4:
    case 5: {                                   /* three or four layers, side by side at 45 degrees, vias */
        const uint8_t *c4[4] = {E_TOP, E_IN1, E_IN2, E_BOT}, *c3[3] = {E_TOP, E_IN1, E_BOT};
        int n = chapter == 4 ? 3 : 4;
        for (int i = 0; i < n; i++) {
            float y = 0.26f + i * (0.48f / (n - 1)), x0 = 0.2f, x1 = 0.8f;
            const uint8_t *c = n == 3 ? c3[i] : c4[i];
            st(o, size, x0, y, 0.5f, y, t, c);
            st(o, size, 0.5f, y, 0.5f + 0.1f, y - 0.1f, t, c);
            st(o, size, 0.6f, y - 0.1f, x1, y - 0.1f, t, c);
            pad_pic(o, size, x0, y, 0.065f);
        }
        break;
    }
    default:
        break;
    }
}

/* the menu's card: a little routed board, a chip and its wires on two layers */
static void thumb(int variant, int size, uint8_t *o)
{
    (void)variant;
    memset(o, 0, (size_t)size * size * 4);
    panel(o, size, 0.02f, 0.1f);
    float t = 0.05f, lw = 0.018f;
    /* the dot grid */
    for (int gy = 1; gy < 12; gy++)
        for (int gx = 1; gx < 12; gx++) {
            static const uint8_t G3[3] = {70, 70, 70};
            dot(o, size, gx / 12.0f, gy / 12.0f, 0.006f + 0.5f / size, G3);
        }
    /* the outline */
    st(o, size, 0.1f, 0.1f, 0.9f, 0.1f, lw, E_DIM);
    st(o, size, 0.9f, 0.1f, 0.9f, 0.9f, lw, E_DIM);
    st(o, size, 0.9f, 0.9f, 0.1f, 0.9f, lw, E_DIM);
    st(o, size, 0.1f, 0.9f, 0.1f, 0.1f, lw, E_DIM);
    /* wires: bottom ones first */
    st(o, size, 0.58f, 0.58f, 0.58f, 0.78f, t, E_BOT);
    st(o, size, 0.58f, 0.78f, 0.25f, 0.78f, t, E_BOT);
    st(o, size, 0.25f, 0.33f, 0.25f, 0.55f, t, E_TOP);
    st(o, size, 0.25f, 0.55f, 0.32f, 0.62f, t, E_TOP);
    st(o, size, 0.42f, 0.33f, 0.42f, 0.2f, t, E_TOP);
    st(o, size, 0.42f, 0.2f, 0.74f, 0.2f, t, E_TOP);
    st(o, size, 0.74f, 0.2f, 0.8f, 0.26f, t, E_TOP);
    st(o, size, 0.8f, 0.26f, 0.8f, 0.7f, t, E_TOP);
    st(o, size, 0.58f, 0.33f, 0.66f, 0.41f, t * 1.8f, E_TOP);
    st(o, size, 0.66f, 0.41f, 0.66f, 0.62f, t * 1.8f, E_TOP);
    /* a DIP-8: its outline, its notch, its pads */
    st(o, size, 0.2f, 0.4f, 0.64f, 0.4f, lw, E_SILK);
    st(o, size, 0.2f, 0.52f, 0.64f, 0.52f, lw, E_SILK);
    st(o, size, 0.64f, 0.4f, 0.64f, 0.52f, lw, E_SILK);
    st(o, size, 0.2f, 0.4f, 0.2f, 0.43f, lw, E_SILK);
    st(o, size, 0.2f, 0.49f, 0.2f, 0.52f, lw, E_SILK);
    pzk_arc(o, size, size, 0.2f * size, 0.46f * size, (0.03f - lw / 2) * size, (0.03f + lw / 2) * size, -90, 90,
            E_SILK, 1);
    for (int i = 0; i < 4; i++) {
        pad_pic(o, size, 0.25f + 0.11f * i, 0.33f, 0.035f);
        pad_pic(o, size, 0.25f + 0.11f * i, 0.58f, 0.035f);
    }
    pad_pic(o, size, 0.25f, 0.78f, 0.03f);      /* vias, a pad */
    pad_pic(o, size, 0.32f, 0.62f, 0.03f);
    pad_pic(o, size, 0.66f, 0.62f, 0.035f);
    pad_pic(o, size, 0.8f, 0.7f, 0.045f);
    st(o, size, 0.14f, 0.84f, 0.32f, 0.62f, lw * 0.8f, E_AIR);   /* an airwire still open */
    pad_pic(o, size, 0.14f, 0.84f, 0.035f);
}

/* the player's token: a chip */
static void token(int player, int size, uint8_t *o)
{
    (void)player;
    memset(o, 0, (size_t)size * size * 4);
    static const uint8_t BODY[3] = {38, 38, 42}, PIN[3] = {196, 198, 204}, MARK[3] = {120, 120, 126};
    for (int i = 0; i < 4; i++) {
        float x = 0.29f + 0.14f * i;
        st(o, size, x, 0.14f, x, 0.86f, 0.07f, PIN);
    }
    float r = 0.05f * size;
    for (int y = 0; y < size; y++)
        for (int x = 0; x < size; x++) {
            float px = x + 0.5f - size / 2.0f, py = y + 0.5f - size / 2.0f, hx = 0.34f * size, hy = 0.27f * size;
            float qx = fabsf(px) - (hx - r), qy = fabsf(py) - (hy - r);
            float sd = hypotf(fmaxf(qx, 0), fmaxf(qy, 0)) + fminf(fmaxf(qx, qy), 0) - r;
            float k = 1 - 0.2f * (y + 0.5f) / size;
            uint8_t c[3] = {(uint8_t)(BODY[0] * k + 18), (uint8_t)(BODY[1] * k + 18), (uint8_t)(BODY[2] * k + 20)};
            pzk_over(o + 4 * (y * size + x), c, clampf(0.5f - sd, 0, 1));
        }
    dot(o, size, 0.25f, 0.62f, 0.035f, MARK);
    pzk_arc(o, size, size, 0.16f * size, 0.5f * size, 0.04f * size, 0.065f * size, -90, 90, MARK, 1);
}

/* the bar's pictures: a via; a wire with its bend; the par's flag */
static void make_small(void)
{
    int s = (int)(0.6f * ui.unit);
    if (s < 4 || made_small == s) return;
    made_small = s;
    uint8_t *o = ui_buf(s, s);
    memset(o, 0, (size_t)s * s * 4);
    dot(o, s, 0.5f, 0.5f, 0.36f, E_PAD);
    dot(o, s, 0.5f, 0.5f, 0.15f, E_BLACK);
    ui_free(&t_via);
    t_via = ui_tex(s, s, o);
    memset(o, 0, (size_t)s * s * 4);
    st(o, s, 0.12f, 0.74f, 0.44f, 0.74f, 0.17f, E_TOP);
    st(o, s, 0.44f, 0.74f, 0.86f, 0.3f, 0.17f, E_TOP);
    ui_free(&t_trace);
    t_trace = ui_tex(s, s, o);
    memset(o, 0, (size_t)s * s * 4);
    art_icon(ICON_PAR, s, o);
    ui_free(&t_flag);
    t_flag = ui_tex(s, s, o);
}

static void bar(int player, box b)
{
    (void)player;
    if (!G.b.w) return;
    make_small();
    float u = ui.unit, cy = b.y + b.h / 2, sd = 0.4f * u, stars_w = 3 * sd + 0.5f * u;
    ui_count c[3] = {{t_via, G.vias}, {t_trace, G.cost}, {t_flag, G.b.par}};
    int n = G.b.par ? 3 : 2, show_stars = 1;
    float w = 0;
    for (int i = 0; i < n; i++) w += 0.72f * u + ui_number_w(c[i].value, 0.46f * u) + (i ? 0.35f * u : 0);
    if (w + stars_w > b.w) show_stars = 0;
    float room_w = b.w - (show_stars ? stars_w : 0) - 0.1f * u;
    float k = w > room_w ? fmaxf(0.55f, room_w / w) : 1, x = b.x, s = 0.6f * u * k;
    for (int i = 0; i < n; i++) {
        if (i) x += 0.35f * u * k;
        if (c[i].pic) {
            if (c[i].pic == t_flag) pzt_cream_ink(t_flag);
            ui_put(c[i].pic, x, cy - s / 2, s, s);
            if (c[i].pic == t_flag) pzt_cream_end(t_flag);
        }
        x += s + 0.12f * u * k;
        float nw = ui_number_w(c[i].value, 0.46f * u * k);
        ui_number(x + nw / 2, cy, 0.46f * u * k, c[i].value, 1);
        x += nw;
    }
    if (show_stars && G.b.par) {                /* the stars the board would get now */
        int k3 = stars_now();
        for (int i = 0; i < 3; i++) ui_star(b.x + b.w - (2.5f - i) * sd * 1.05f, cy, sd, i < k3);
    }
}

/* the layer buttons: a square of the layer's colour, its number on it */
static void paint_layer(int kind, int size, uint8_t *o)
{
    int l = kind & 3, layers = (kind >> 2 & 7), li = kind >> 5;
    if (li < 0 || li >= NSKINS) li = 0;
    uint8_t c[3];
    unpack(SKINS[li].look->layer_rgb(l, layers), c);
    memset(o, 0, (size_t)size * size * 4);
    float r = 0.12f * size, h = 0.4f * size;
    for (int y = 0; y < size; y++)
        for (int x = 0; x < size; x++) {
            float px = fabsf(x + 0.5f - size / 2.0f), py = fabsf(y + 0.5f - size / 2.0f);
            float qx = px - (h - r), qy = py - (h - r);
            float sd = hypotf(fmaxf(qx, 0), fmaxf(qy, 0)) + fminf(fmaxf(qx, qy), 0) - r;
            float lit = 1.08f - 0.22f * (y + 0.5f) / size;
            uint8_t cc[3] = {(uint8_t)fminf(255, c[0] * lit), (uint8_t)fminf(255, c[1] * lit),
                             (uint8_t)fminf(255, c[2] * lit)};
            pzk_over(o + 4 * (y * size + x), cc, clampf(0.5f - sd, 0, 1));
        }
    static const uint8_t WH[3] = {255, 255, 255};
    puz_digits(o, size, size, l + 1, size / 2.0f, size / 2.0f, 0.5f * size, WH, 0.95f, 1);
}

/* ---- the skins' picker: a card a skin, a little board drawn by that skin's look -------------------------------- */
#define DEMO "L2 P0 NDemo|.........|.a..b..c.|.........|.........|.c..a..b.|.........|" \
             "Uheader,1,1,7,1,0,J1|Uheader,1,4,7,1,0,J2"
#define DEMO_SOL "0:a:b2-c3-d4-e5 0:b:e2-f3-g4-h5 0:c:h2-h3 v0:h3 1:c:h3-g3-f3-e3-d3"
static SDL_Texture *t_card[NSKINS];
static int card_h;
static pcb_game *demo;

/* the tool's picture: four swatches, the skins' colours */
static void paint_skin(int kind, int size, uint8_t *o)
{
    (void)kind;
    static const uint8_t C[4][3] = {{222, 54, 48}, {38, 132, 70}, {120, 70, 168}, {240, 228, 196}};
    memset(o, 0, (size_t)size * size * 4);
    for (int i = 0; i < 4; i++) {
        float cx = (0.32f + 0.36f * (i & 1)) * size, cy = (0.32f + 0.36f * (i >> 1)) * size;
        pzk_ball(o, size, size, cx, cy, 0.16f * size, C[i], 1, 0.3f);
    }
}

static void card_spot(int k, float *x, float *y, float *w, float *h)
{
    int cols = room.w > room.h * 1.2f ? 4 : 2, rows = (NSKINS + cols - 1) / cols;
    float gap = 0.3f * ui.unit, cw = (room.w - gap * (cols + 1)) / cols, ch = cw * 0.72f;
    if (ch * rows + gap * (rows + 1) > room.h) {
        ch = (room.h - gap * (rows + 1)) / rows;
        cw = ch / 0.72f;
    }
    int r = k / cols, c = k % cols, inrow = r == rows - 1 ? NSKINS - r * cols : cols;
    float rw = inrow * cw + (inrow - 1) * gap, th = rows * ch + (rows - 1) * gap;
    *x = floorf(room.x + (room.w - rw) / 2 + c * (cw + gap));
    *y = floorf(room.y + (room.h - th) / 2 + r * (ch + gap));
    *w = floorf(cw);
    *h = floorf(ch);
}

static int card_hit(float px, float py)
{
    for (int k = 0; k < NSKINS; k++) {
        float x, y, w, h;
        card_spot(k, &x, &y, &w, &h);
        if (px >= x && py >= y && px < x + w && py < y + h) return k;
    }
    return -1;
}

static void make_cards(int w, int h)            /* each skin's look draws the little board into its card */
{
    if (card_w == w && card_h == h && t_card[0]) return;
    if (!demo) {
        demo = malloc(sizeof *demo);
        if (!demo) return;
        if (!pcb_parse(&demo->b, DEMO)) { free(demo); demo = NULL; return; }
        pcb_begin(demo);
        pcb_script(demo, DEMO_SOL);
    }
    card_w = w;
    card_h = h;
    int bw = demo->b.w, bh = demo->b.h;
    float q = floorf(fminf(w / (bw + 1.4f), h / (bh + 1.4f)));
    SDL_Texture *was = SDL_GetRenderTarget(ui.r);
    pcb_turned = 0;                             /* the cards lie flat */
    for (int k = 0; k < NSKINS; k++) {
        ui_free(&t_card[k]);
        t_card[k] = SDL_CreateTexture(ui.r, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_TARGET, w, h);
        if (!t_card[k] || SDL_SetRenderTarget(ui.r, t_card[k])) continue;
        SDL_SetTextureBlendMode(t_card[k], SDL_BLENDMODE_BLEND);
        SDL_BlendMode mode;
        SDL_GetRenderDrawBlendMode(ui.r, &mode);
        SDL_SetRenderDrawBlendMode(ui.r, SDL_BLENDMODE_NONE);
        SDL_SetRenderDrawColor(ui.r, 0, 0, 0, 0);
        SDL_RenderClear(ui.r);
        SDL_SetRenderDrawBlendMode(ui.r, mode);
        if (SKINS[k].pal >= 0) pcb_fab_palette(SKINS[k].pal);
        pcb_scene s = {demo, floorf((w - bw * q) / 2), floorf((h - bh * q) / 2), q, 0, 0, (float)w, (float)h,
                       0, -1, NULL, 0, 1, -1, 0, 0};
        if (SKINS[k].look->backdrop) SKINS[k].look->backdrop(&s);
        SKINS[k].look->board(&s);
    }
    SDL_SetRenderTarget(ui.r, was);
    if (SKINS[skin].pal >= 0) pcb_fab_palette(SKINS[skin].pal);
    pcb_turned = turned;
}

static void draw_picker(void)
{
    ui_fill(room.x, room.y, room.w, room.h, 0, 0, 0, 170);
    float x, y, w, h;
    card_spot(0, &x, &y, &w, &h);
    make_cards((int)w, (int)h);
    for (int k = 0; k < NSKINS; k++) {
        card_spot(k, &x, &y, &w, &h);
        float f = k == skin ? fmaxf(3, 0.08f * ui.unit) : 1;   /* the skin in use: a gold frame */
        if (k == skin) ui_fill(x - f, y - f, w + 2 * f, h + 2 * f, 236, 194, 96, 255);
        else ui_fill(x - f, y - f, w + 2 * f, h + 2 * f, 90, 90, 90, 255);
        ui_fill(x, y, w, h, 20, 20, 20, 255);
        if (t_card[k]) ui_put(t_card[k], x, y, w, h);
    }
}

/* ---- the screen ------------------------------------------------------------------------------------------------- */
static void draw(void)
{
    if (made_serial != serial) layout(room);
    if (!G.b.w) return;
    hold_tick();
    Uint32 now = ui_ms(), held = ui_play_ms() - D.still_t;
    const pcb_look *L = look();
    int focus = D.on && D.drawing ? D.net : focus_net >= 0 && now - focus_at < FOCUS_MS ? focus_net : -1;
    int show_bad = bad >= 0 && now - bad_at < BAD_MS;
    pcb_scene s = {&G, (float)mx, (float)my, cell, 0, 0, (float)pic_w, (float)pic_h, layer, focus,
                   D.on && D.drawing ? D.cells : NULL, D.on && D.drawing ? D.n : 0, D.ok, show_bad ? bad : -1, now,
                   solved_at ? (now - solved_at ? now - solved_at : 1) : 0};
    if (L->backdrop) {                          /* the room behind the board (the board's place: its picture's
                                                 * corner, cells as drawn) */
        pcb_scene bs = s;
        if (turned) {                           /* the corner the cells are counted from, as turned */
            bs.x0 = scx + pic_h / 2.0f - my - G.b.h * cell;
            bs.y0 = scy - pic_w / 2.0f + mx;
        } else {
            bs.x0 = scx - pic_w / 2.0f + mx;
            bs.y0 = scy - pic_h / 2.0f + my;
        }
        bs.sx = room.x;
        bs.sy = room.y;
        bs.sw = room.w;
        bs.sh = room.h;
        L->backdrop(&bs);
    }
    if (!t_board || tb_w != pic_w || tb_h != pic_h) {
        ui_free(&t_board);
        t_board = SDL_CreateTexture(ui.r, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_TARGET, pic_w, pic_h);
        if (t_board) SDL_SetTextureBlendMode(t_board, SDL_BLENDMODE_BLEND);
        tb_w = pic_w;
        tb_h = pic_h;
    }
    SDL_Texture *was = SDL_GetRenderTarget(ui.r);
    if (t_board && !SDL_SetRenderTarget(ui.r, t_board)) {
        SDL_BlendMode mode;
        SDL_GetRenderDrawBlendMode(ui.r, &mode);
        SDL_SetRenderDrawBlendMode(ui.r, SDL_BLENDMODE_NONE);
        SDL_SetRenderDrawColor(ui.r, 0, 0, 0, 0);
        SDL_RenderClear(ui.r);
        SDL_SetRenderDrawBlendMode(ui.r, mode);
        L->board(&s);
        SDL_SetRenderTarget(ui.r, was);
        if (turned) ui_put_rot(t_board, scx, scy, (float)pic_w, (float)pic_h, 90);
        else ui_put(t_board, scx - pic_w / 2.0f, scy - pic_h / 2.0f, (float)pic_w, (float)pic_h);
    } else if (!turned) {                       /* no picture to draw into: straight on the screen */
        s.x0 = scx - pic_w / 2.0f + mx;
        s.y0 = scy - pic_h / 2.0f + my;
        s.sx = scx - pic_w / 2.0f;
        s.sy = scy - pic_h / 2.0f;
        L->board(&s);
    }
    /* the hold: a light growing at the stroke's end; then the new layer's colour bursting there */
    if (D.on && D.drawing && G.b.layers > 1 && !D.ended && !solved() && held > HOLD_SHOW) {
        float p = clampf((float)(held - HOLD_SHOW) / (HOLD_MS - HOLD_SHOW), 0, 1), x, y;
        cell_screen(D.cells[D.ok ? D.n - 1 : D.n - 2 >= 0 ? D.n - 2 : 0], &x, &y);
        ui_mark_gold_a(x, y, (0.9f + 1.1f * p) * cell, 0.25f + 0.75f * p);
    }
    if (burst_cell >= 0 && now - burst_at < 450) {
        float t = (now - burst_at) / 450.0f, x, y;
        uint8_t c[3];
        unpack(L->layer_rgb(burst_layer, G.b.layers), c);
        cell_screen(burst_cell, &x, &y);
        pzk_dot(x, y, (0.8f + 2.6f * t) * cell, 0.5f * cell, (pzk_rgba){c[0], c[1], c[2], (Uint8)(220 * (1 - t))}, 1);
        ui_animate();
    }
    /* the tools: the layers, the hint */
    for (int i = 0; i < nlt(); i++) {
        float cx, cy, d;
        if (!ui_tool_at(i, &cx, &cy, &d)) continue;
        if (L->layer_button) L->layer_button(i, G.b.layers, cx, cy, d, i == layer);
        else ui_tool_paint(i, paint_layer, i | G.b.layers << 2 | skin << 5, 0.62f, i == layer ? UI_ON : 0);
    }
    ui_tool(nlt(), ICON_HINT, solved() || own_text ? UI_DIM : 0);
    ui_tool_paint(nlt() + 1, paint_skin, 0, 0.7f, picking ? UI_ON : solved() ? UI_DIM : 0);
    if (picking) draw_picker();
    if (D.on || busy() || show_bad || (focus_net >= 0 && now - focus_at < FOCUS_MS)) ui_animate();
}

static const game pcbroute_game = {
    .id = "pcbroute", .order = 487, .variants = 1,
    .thumb = thumb, .token = token, .start = start, .layout = layout, .draw = draw,
    .press = press, .motion = motion, .release = release, .undo = undo, .turn = turn, .status = status,
    .bar = bar, .script = script, .busy = busy, .players = 1u << 1, .key = key,
    .score = score, .par = par, .level_stars = level_stars,
    .levels = PCB_LEVELS, .chapters = PCB_CHAPTERS, .chapter_icon = chapter_icon, .level_thumb = level_thumb,
    .fill = 1, .tools = PCB_LAYERS + 2,
};
REGISTER_GAME(pcbroute_game)
