/*
 * Cutlass and Choose (fairshares) in RetroStone Board: one pirate makes two piles, the other picks (the rules and the
 * notation: fairshares_rules.c, fairshares.h; the pictures and the sounds: fairshares_art.c; the bot: fairshares_bot.c).
 * The table: each pirate's hoard on a shelf by their side, six places, a kind of treasure each, laid out so that sets
 * show (a map's halves meet, the three medals in a row), and what the kind is worth; between the shelves the two chests.
 * Dividing: a tap on a treasure sends it to the other chest (or drag it), the tick is the cutlass. Choosing: a tap on a
 * chest tries it, a second one or the tick takes it. Trying a chest (the divider can too, on its velvet): the captains'
 * heads go on the chests, and both shelves show what they would hold and be worth. The divider's first treasure moved
 * tries its chest by itself, and the price list glows in the first round until it is read: the prices are learnt there.
 * Before a first treasure moved, untouched: a hand taps one, a pale one goes over, then the cutlass; a first choice: it
 * taps the one chest, the other.
 * Secrets: the shut box shows its treasure to its divider alone, G is never read for it but through seen(). Against the
 * device it lies open to him; between two people it is shut again after a look (a tap on it, or a finger kept there),
 * for the other one still sits by when the round comes. The chooser of a round divides the next: the device changes
 * hands once a round, between the cut and the choice.
 * The share (show): the box opens, then every treasure goes to its shelf; all of it is worked out from the clock and the
 * moves, so that it can be shown again (the arrow going round). A tap ends it.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "games/fairshares.h"
#include "games/fairshares_art.h"
#include "games/ghosthand.h"
#include "shell.h"

#define SHUT (FS_SIX - 1)                       /* the shut one's place among the six */
#define FIRST 0x38                              /* the piles as they come out of the sack: three and three */
#define SHIFT_MS 200                            /* a treasure to its new place */
#define CHOP_MS 260                             /* the cutlass comes down */
#define TOOK_MS 380                             /* the chest taken lights up, */
#define OPEN_MS 760                             /* the box opens, */
#define NEXT_MS 110                             /* the treasures go, one after the other */
#define FLY_MS 430
#define DEAL_MS 330
#define LOOK_MS 1700                            /* the box shut again after a look */
#define HOLD_MS 300                             /* a finger kept on it: a look */

static fs_game G;

static struct {                                 /* the piles being made, the chest being tried */
    int round, piles, sel, looked;              /* sel: -1 none, -2 put away by a tap; looked: the box has been seen
                                                 * this round */
    int past[32], n;                            /* for undo */
    Uint32 shut_at;                             /* a look lasts until then */
} D;

static struct {
    int round;                                  /* the round whose share is shown */
    Uint32 t0, end;                             /* from t0 on; over at end */
    Uint32 deal;                                /* the six on the table came out of the sack then */
    Uint32 chop;                                /* the cutlass came down then */
    uint32_t heard;
} S;

static struct { float x, y; } from[FS_SIX];     /* the treasures' places before the last change, from `moved` on */
static Uint32 moved;

static struct {
    float x, y, w, h;                           /* the inside of the frame */
    int fr;
    box shelf[2], chest[2];                     /* shelf 0: the top one, 1 the viewer's */
    float cell, tile, small, gap;               /* a treasure's place in a chest, its size, its size on a shelf; between
                                                 * the chests */
    int cols, rows;                             /* a chest's */
    float tx, ty, td;                           /* the tick */
    float px, py, pd;                           /* the rounds' marks: the first one's middle, their step */
    int wide;
    box b;
} T;
static int me;                                  /* the pirate at the bottom */
static int list_on, list_read;                  /* the price list is open; it has been, in this game */
static struct { int i, far; float x0, y0, x, y; Uint32 t; } drag = {.i = -1};   /* a treasure under the finger */

static SDL_Texture *t_board, *t_chest[2], *t_blade, *t_big[FSA_PICS], *t_small[FSA_PICS], *t_head[2], *t_page;
static int made_w, made_h, made_tile, made_small;

/* ---- who does what ------------------------------------------------------------------------------------------------------- */
static int bot_at(int q) { return ui_bot_seats() >> q & 1; }
static int showing(void) { return ui_ms() < S.end; }
static int dealing(void) { return !G.over && ui_ms() < S.deal + DEAL_MS + 60 * FS_SIX; }
static int busy(void) { return showing() || dealing() || ui_ms() < moved + SHIFT_MS || (G.cut && ui_ms() < S.chop + CHOP_MS); }

static int mine_now(void)                       /* the viewer has something to do */
{
    int q = ui.viewer;
    return !G.over && !showing() && !dealing() && q >= 0 && q == fs_turn(&G) && !bot_at(q) && !ui_handing();
}
static int dividing(void) { return mine_now() && !G.cut; }
static int choosing(void) { return mine_now() && G.cut; }

/* the round on the table: the one being shared out once more, or the one being played */
static int round_on(void) { return showing() || G.over ? (showing() ? S.round : G.rounds - 1) : G.round; }
static int piles_on(void)
{
    int r = round_on();
    return r < G.round ? G.cuts[r] : G.cut ? G.piles : D.piles;
}

static int may_look(void)                       /* the viewer made these piles, or makes them */
{
    return ui.viewer >= 0 && !G.over && !showing() && ui.viewer == fs_divider(&G) && !bot_at(ui.viewer) && !ui_covered();
}
static int alone(void) { return bot_at(!ui.viewer); }   /* nobody else to see the box */
static int looking(void)
{
    if (!may_look()) return 0;
    return alone() || ui_ms() < D.shut_at || (drag.i == SHUT && !drag.far && ui_ms() - drag.t >= HOLD_MS);
}

/* treasure i of the round on the table as the screen may show it */
static int seen(int i)
{
    int r = round_on();
    if (i < SHUT) return fs_six(&G, r)[i];
    if (r < G.round) return showing() && (int)(ui_ms() - S.t0) < OPEN_MS ? FSA_SHUT : fs_six(&G, r)[i];
    return looking() ? fs_six(&G, r)[i] : FSA_SHUT;
}

/* ---- the places ------------------------------------------------------------------------------------------------------------ */
static void place_of(int piles, int i, float *x, float *y)   /* treasure i's middle, the piles being those */
{
    int p = piles >> i & 1, n = 0, k = 0;
    for (int j = 0; j < FS_SIX; j++)
        if ((piles >> j & 1) == p) n++, k += j < i;
    const box *c = &T.chest[p];
    int rows = (n + T.cols - 1) / T.cols, row = k / T.cols, in = row == rows - 1 ? n - row * T.cols : T.cols;
    *x = c->x + c->w / 2 + (k % T.cols - (in - 1) / 2.0f) * T.cell;
    *y = c->y + c->h / 2 + (row - (rows - 1) / 2.0f) * T.cell;
}

static void at_now(int i, float *x, float *y)   /* the same while it moves there */
{
    place_of(piles_on(), i, x, y);
    float f = clampf((ui_ms() - moved) / (float)SHIFT_MS, 0, 1);
    if (moved && f < 1) {
        f = ui_ease(f);
        *x = from[i].x + (*x - from[i].x) * f;
        *y = from[i].y + (*y - from[i].y) * f;
    }
}

static void shift(void)                         /* the piles are about to change: from where they are now */
{
    for (int i = 0; i < FS_SIX; i++) at_now(i, &from[i].x, &from[i].y);
}

/* a kind's place on a shelf, and in it the middle of its treasure of that type, the k-th of them */
static box cell_box(int bottom, int kind)
{
    box s = T.shelf[bottom], c = {s.x + kind * s.w / FK_KINDS, s.y, s.w / FK_KINDS, s.h};
    return c;
}

static void spot(int bottom, int type, int k, const uint8_t *has, float *x, float *y)
{
    int kind = fs_kind(type), cols = kind == FK_MEDALS ? 3 : 2, col, row, rows = 1, n = 0;
    box c = cell_box(bottom, kind);
    if (kind == FK_MAPS || kind == FK_MEDALS) {   /* a type a column: a row whole is a set */
        int first = kind == FK_MAPS ? FS_MAPL : FS_SUN;
        col = type - first, row = k;
        for (int i = 0; i < cols; i++) n = has[first + i] > n ? has[first + i] : n;
        rows = n;
    } else {
        int at = k;
        for (int t = 0; t < FS_TYPES; t++)      /* the gold: the crown, the bars, the coins */
            if (fs_kind(t) == kind) n += has[t], at += t > type ? has[t] : 0;
        col = at % 2, row = at / 2, rows = (n + 1) / 2;
        if (n == 2 * row + 1) cols = 1, col = 0;
    }
    float w = T.wide ? c.w * 0.64f : c.w, h = T.wide ? c.h : c.h - 0.3f * c.h, d = T.small;
    float step = rows > 1 ? fminf(0.94f * d, (h - 1.12f * d) / (rows - 1)) : 0;
    float across = kind == FK_MAPS ? 0.86f * d : fminf(1.0f * d, (w - 1.06f * d) / (cols > 1 ? cols - 1 : 1));
    *x = c.x + w / 2 + (col - (cols - 1) / 2.0f) * across;
    *y = c.y + h / 2 + (row - (rows - 1) / 2.0f) * step + (T.wide ? 0 : 0.02f * c.h);
}

static void digits_at(int bottom, int kind, float *x, float *y)
{
    box c = cell_box(bottom, kind);
    *x = T.wide ? c.x + 0.79f * c.w : c.x + c.w / 2;
    *y = T.wide ? c.y + c.h / 2 : c.y + 0.84f * c.h;
}

/* ---- the share's times ------------------------------------------------------------------------------------------------------- */
static int leaves_at(int i)                     /* ms after S.t0: the taker's pile first */
{
    int p = G.cuts[S.round], a = G.picks[S.round], k = 0;
    for (int j = 0; j < FS_SIX; j++) {
        int first = (p >> j & 1) == a, mine = (p >> i & 1) == a;
        k += first == mine ? j < i : first;
    }
    return OPEN_MS + 420 + NEXT_MS * k;
}
static int goes_to(int r, int i) { return (G.cuts[r] >> i & 1) == G.picks[r] ? !(r & 1) : r & 1; }

static void hoards(int rounds, uint8_t has[2][FS_TYPES])   /* what each had after so many rounds */
{
    memset(has, 0, 2 * FS_TYPES);
    for (int r = 0; r < rounds; r++) fs_share(has, fs_six(&G, r), G.cuts[r], !(r & 1), G.picks[r], 1);
}

static void hoards_now(uint8_t has[2][FS_TYPES])   /* as the shelves show them */
{
    if (!showing()) { memcpy(has, G.has, sizeof G.has); return; }
    int t = (int)(ui_ms() - S.t0);
    hoards(S.round, has);
    for (int i = 0; i < FS_SIX; i++)
        if (t >= leaves_at(i) + FLY_MS) has[goes_to(S.round, i)][fs_six(&G, S.round)[i]]++;
}

static void show(int round)
{
    S.round = round;
    S.t0 = ui_ms();
    S.end = S.t0 + OPEN_MS + 420 + NEXT_MS * (FS_SIX - 1) + FLY_MS + 420;
    S.heard = 0;
    moved = 0;
    ui_animate();
}

static void fresh(void)                         /* a new six on the table */
{
    D.round = G.round;
    D.piles = FIRST;
    D.sel = -1;
    D.n = D.looked = 0;
    D.shut_at = 0;
    drag.i = -1;
}

/* ---- the moves --------------------------------------------------------------------------------------------------------------- */
static int cut(int piles, int far)              /* far: the device's piles, moved as they are made */
{
    if (G.cut || G.over || piles <= 0 || piles >= FS_ALL) return 0;
    if (far) shift(), moved = ui_ms();
    if (!fs_cut(&G, piles)) return 0;
    D.sel = -1;
    D.shut_at = 0;
    S.chop = ui_ms() + (far ? SHIFT_MS : 0);
    fsa_sound(FSS_CHOP, 0.8f, 1, far ? SHIFT_MS : 0);
    int next = fs_turn(&G);
    if (!bot_at(next)) ui_handoff(next);
    ui_animate();
    return 1;
}

static int pick(int pile)
{
    if (!fs_pick(&G, pile)) return 0;
    fresh();
    show(G.round - 1);
    S.deal = S.end;
    return 1;
}

static void send(int i)                         /* a treasure to the other chest */
{
    int p = D.piles ^ 1 << i;
    if (p == 0 || p == FS_ALL) { ui_sound(SND_DENY); return; }   /* (a chest is never empty) */
    shift();
    if (D.n == 32) memmove(D.past, D.past + 1, sizeof D.past - sizeof D.past[0]), D.n--;
    D.past[D.n++] = D.piles;
    D.piles = p;
    if (D.sel == -1) D.sel = p >> i & 1;        /* what the piles are worth, from the first one moved on */
    moved = ui_ms();
    fsa_sound(FSS_WOOD, 0.45f, 1.2f, 0);        /* the same for all: the other one may hear */
}

static int undo(void)
{
    if (!dividing() || !D.n) return 0;
    shift();
    D.piles = D.past[--D.n];
    moved = ui_ms();
    return 1;
}

const fs_game *fairshares_live(void) { return &G; }

int fairshares_show(const char *move)           /* the bot's */
{
    fs_game t = G;
    if (!fs_script(&t, move) || fs_moves(&t) != fs_moves(&G) + 1) return 0;
    return t.cut ? cut(t.piles, 1) : pick(t.picks[G.round]);
}

static void start(int v)
{
    fs_new(&G, v, (uint32_t)ui_random(1 << 30));
    fresh();
    memset(&S, 0, sizeof S);
    S.deal = ui_ms();
    moved = 0;
    list_on = list_read = 0;
}

static int turn(void) { int q = fs_turn(&G); return q < 0 ? 0 : q; }
static int status(void) { return G.over ? gs_win(G.over - 1) : GS_PLAY; }

static int script(const char *s)
{
    int was = G.round, ok = fs_script(&G, s);
    fresh();
    moved = 0;
    S.end = S.deal = S.chop = 0;
    if (G.round > was && !G.cut) show(G.round - 1), S.deal = S.end;   /* the last share (--at) */
    if (!G.over && ui_bot_seats() != 3 && !bot_at(turn())) ui_handoff(turn());
    return ok;
}

static int history(int i, char *move, int cap)
{
    int n = fs_moves(&G);
    if (move && cap >= FS_SIX + 2 && i >= 0 && i < n) fs_write(&G, i, move);
    return n;
}

/* ---- the layout ---------------------------------------------------------------------------------------------------------------- */
static SDL_Texture *pic(int kind, int small)
{
    SDL_Texture **t = small ? &t_small[kind] : &t_big[kind];
    int d = small ? made_small : made_tile;
    if (!*t) {
        fsa_paint(kind, d, ui_buf(d, d));
        *t = ui_tex(d, d, ui_buf(d, d));
    }
    return *t;
}

static void paint_board(uint8_t *o, int W, int H)
{
    static const float DEEP[3] = {0.62f, 0.56f, 0.52f};
    art_plank(W - 2 * T.fr, H - 2 * T.fr, T.fr, o);
    for (int b = 0; b < 2; b++)
        for (int k = 0; k < FK_KINDS; k++) {
            box c = cell_box(b, k);
            float g = 0.025f * c.w;
            art_inlay(o, W, H, c.x - T.b.x + g, c.y - T.b.y, c.w - 2 * g, c.h, 0.1f * c.w, DEEP, fmaxf(1, 0.012f * c.w));
        }
}

static void layout(box b)
{
    me = ui_bottom() == 1;
    T.fr = (int)fmaxf(4, 0.018f * fminf(b.w, b.h));
    T.b = (box){floorf(b.x), floorf(b.y), floorf(b.w), floorf(b.h)};
    T.wide = b.w > 1.05f * b.h;
    T.x = T.b.x + T.fr, T.y = T.b.y + T.fr, T.w = T.b.w - 2 * T.fr, T.h = T.b.h - 2 * T.fr;
    float m = 0.012f * T.w, sh = 0.215f * T.h, sw = T.w - 2 * m;
    float foot = T.wide ? 0 : fmaxf(0.12f * T.w, 0.09f * T.h);   /* under the chests: the tick, the rounds */
    if (!T.wide) sh = clampf((T.h - 5 * m - foot - 0.63f * T.w) / 2, 0.19f * T.h, 0.42f * T.w);   /* what the chests leave */
    if (T.wide) sw = fminf(sw, 9.2f * sh);
    T.shelf[0] = (box){T.x + (T.w - sw) / 2, T.y + m, sw, sh};
    T.shelf[1] = (box){T.x + (T.w - sw) / 2, T.y + T.h - m - sh, sw, sh};
    float top = T.y + 2 * m + sh, room = T.h - 4 * m - 2 * sh - foot, best = 0;
    T.gap = T.wide ? 0.13f * T.w : 0.085f * T.w;
    float side = T.wide ? 0.035f * T.w : 0, cw = (T.w - 2 * m - T.gap) / 2 - side;   /* side: the rounds' marks */
    for (int cols = 2; cols <= 3; cols++) {     /* a chest three high, or two */
        float rows = 6.0f / cols, c = fminf(cw / (cols + 0.34f), room / (rows + 0.34f));
        if (c > best) best = c, T.cols = cols, T.rows = (int)rows;
    }
    T.cell = floorf(best);
    T.tile = floorf(0.92f * T.cell);
    float w = floorf((T.cols + 0.34f) * T.cell), h = floorf((T.rows + 0.34f) * T.cell);
    if (T.wide) T.gap = fmaxf(T.gap, 1.1f * T.cell);
    float left = T.x + (T.w - 2 * w - T.gap) / 2, y = floorf(top + (room - h) / 2);
    for (int i = 0; i < 2; i++) T.chest[i] = (box){floorf(left + i * (w + T.gap)), y, w, h};
    if (T.wide) {
        T.td = fminf(0.78f * T.gap, 0.36f * h);
        T.tx = T.x + T.w / 2, T.ty = y + h - 0.56f * T.td;
        T.px = T.chest[1].x + w, T.px += (T.x + T.w - T.px) / 2, T.py = y + h / 2;
        T.pd = fminf(0.11f * h, 1.1f * side);
    } else {
        T.td = 0.86f * foot;
        T.tx = T.x + T.w / 2, T.ty = y + h + (T.shelf[1].y - y - h) / 2;
        T.pd = fminf(0.4f * foot, 0.4f * T.w / FS_ROUNDS), T.px = T.x + 0.05f * T.w, T.py = T.ty;
    }
    float cx = T.shelf[0].w / FK_KINDS;
    T.small = floorf(T.wide ? fminf(0.64f * cx / 2.5f, 0.42f * sh) : fminf(cx / 2.2f, 0.32f * sh));
    ui_board_used(T.b.x, T.b.y, T.b.w, T.b.h);
    int W = (int)T.b.w, H = (int)T.b.h;
    if (W != made_w || H != made_h || made_tile != (int)T.tile || made_small != (int)T.small) {
        ui_free(&t_board), ui_free(&t_blade), ui_free(&t_page);
        for (int i = 0; i < 2; i++) ui_free(&t_chest[i]), ui_free(&t_head[i]);
        for (int i = 0; i < FSA_PICS; i++) ui_free(&t_big[i]), ui_free(&t_small[i]);
        made_w = W, made_h = H, made_tile = (int)T.tile, made_small = (int)T.small;
        moved = 0;
    }
}

/* ---- drawing ------------------------------------------------------------------------------------------------------------------- */
static void put(SDL_Texture *t, float x, float y, float d, float deg, float a)
{
    if (!t || a <= 0) return;
    SDL_SetTextureAlphaMod(t, (Uint8)(255 * clampf(a, 0, 1)));
    if (deg != 0) ui_put_rot(t, x, y, d, d, deg);
    else ui_put_c(t, x, y, d, d);
    SDL_SetTextureAlphaMod(t, 255);
}

/* a treasure lying at (x, y), its value on the gold */
static void draw_treasure(int kind, float x, float y, float d, int small, float a)
{
    ui_shadow_flat(x, y + 0.04f * d, 0.8f * d, 0.8f * d, 0.8f * a);
    put(pic(kind, small), x, y, d, 0, a);
    if (small || kind > FS_CROWN) return;
    static const uint8_t DARK[3] = {92, 52, 18};
    static const float AT[3] = {0.0f, 0.12f, 0.275f}, H[3] = {0.36f, 0.27f, 0.15f};
    ui_number_ex(x, y + AT[kind] * d, H[kind] * d, kind == FS_COIN ? 2 : kind == FS_BAR ? 4 : 9, DARK, (Uint8)(255 * a), 0);
}

static SDL_Texture *head(int q)
{
    int d = (int)(0.8f * T.cell);
    if (!t_head[q]) {
        fsa_captain(q, d, ui_buf(d, d));
        t_head[q] = ui_tex(d, d, ui_buf(d, d));
    }
    return t_head[q];
}

/* what the hoards would be, the chest tried being taken; 0: none is */
static int tried(uint8_t has[2][FS_TYPES])
{
    if (D.sel < 0 || !mine_now()) return 0;
    memcpy(has, G.has, sizeof G.has);
    uint8_t six[FS_SIX];
    for (int i = 0; i < FS_SIX; i++) six[i] = (uint8_t)seen(i);
    fs_share(has, six, piles_on(), !fs_divider(&G), D.sel, 1);
    return 1;
}

static void draw_shelf(int bottom)
{
    int q = bottom ? me : !me;
    uint8_t has[2][FS_TYPES], if_so[2][FS_TYPES];
    hoards_now(has);
    int t = tried(if_so);
    if (!t) memcpy(if_so, has, sizeof has);
    for (int k = 0; k < FK_KINDS; k++) {
        static const uint8_t SIGN[FK_KINDS] = {FS_COIN, FS_PEARL, FS_MAPR, FS_STAR, FS_PARROT, FS_SKULL};
        static const uint8_t CREAM[3] = {255, 240, 208}, GOLD[3] = {255, 208, 84}, BAD[3] = {255, 122, 96}, DULL[3] = {196, 170, 138};
        box c = cell_box(bottom, k);
        int v = fs_worth(if_so, q, k), was = fs_worth(has, q, k), any = 0;
        float x, y;
        for (int j = 0; j < FS_TYPES; j++) any += fs_kind(j) == k ? if_so[q][j] : 0;
        if (t && v != was) ui_fill(c.x + 0.04f * c.w, c.y + 0.02f * c.h, 0.92f * c.w, 0.96f * c.h, 255, 214, 96, 46);
        if (!any) {                             /* nothing yet: its sign, faint */
            float w = T.wide ? c.w * 0.64f : c.w, h = T.wide ? c.h : 0.7f * c.h;
            put(pic(SIGN[k], 1), c.x + w / 2, c.y + h / 2, T.small, 0, 0.2f);
        }
        if (any && (k == FK_MAPS || k == FK_MEDALS)) {   /* what its sets still lack, faint */
            int first = k == FK_MAPS ? FS_MAPL : FS_SUN, cols = k == FK_MAPS ? 2 : 3, rows = 0;
            for (int j = first; j < first + cols; j++) rows = if_so[q][j] > rows ? if_so[q][j] : rows;
            for (int j = first; j < first + cols; j++)
                for (int i = if_so[q][j]; i < rows; i++) {
                    spot(bottom, j, i, if_so[q], &x, &y);
                    put(pic(j, 1), x, y, T.small, 0, 0.16f);
                }
        }
        for (int j = FS_TYPES - 1; j >= 0; j--)
            for (int i = 0; fs_kind(j) == k && i < if_so[q][j]; i++) {
                spot(bottom, j, i, if_so[q], &x, &y);
                draw_treasure(j, x, y, T.small, 1, i >= has[q][j] ? 0.72f : 1);
            }
        if (!any && v == was) continue;
        digits_at(bottom, k, &x, &y);
        const uint8_t *ink = t && v != was ? (v > was ? GOLD : BAD) : v < 0 ? BAD : v ? CREAM : DULL;
        float h = T.wide ? 0.26f * c.h : 0.18f * c.h;
        if (v < 0) {
            float w = ui_number_w(-v, h);
            ui_number_ex(x + 0.16f * h, y, h, -v, ink, 255, 0);
            ui_fill(x - w / 2 - 0.26f * h, y - 0.06f * h, 0.3f * h, 0.13f * h, ink[0], ink[1], ink[2], 255);
        } else ui_number_ex(x, y, h, v, ink, 255, 0);
    }
}

static void draw_chests(void)
{
    int pulse = choosing() && D.sel < 0;
    for (int i = 0; i < 2; i++) {
        box c = T.chest[i];
        if (!t_chest[i]) {
            uint8_t *o = ui_buf((int)c.w, (int)c.h);
            fsa_chest(i, (int)c.w, (int)c.h, T.cell, o);
            t_chest[i] = ui_tex((int)c.w, (int)c.h, o);
        }
        int lit = D.sel == i && mine_now();
        if (showing() && G.picks[S.round] == i && (int)(ui_ms() - S.t0) < OPEN_MS + 420) lit = 1;
        if (lit || pulse) {                     /* a gold rim */
            float e = 0.075f * T.cell, a = lit ? 255 : 120;
            ui_fill(c.x - e, c.y - e, c.w + 2 * e, c.h + 2 * e, 255, 208, 84, (Uint8)a);
        }
        ui_put(t_chest[i], c.x, c.y, c.w, c.h);
    }
}

static void draw_blade(void)                    /* the cut made: the cutlass between the piles */
{
    int r = round_on();
    box a = T.chest[0], b = T.chest[1];
    float h = T.wide ? 0.56f * a.h : 0.86f * a.h, w = fminf(0.92f * (b.x - a.x - a.w), 0.26f * h);
    float x = (a.x + a.w + b.x) / 2, y = T.wide ? a.y + 0.02f * a.h + h / 2 : a.y + a.h / 2, f = 1;
    if (!(r < G.round || G.cut)) return;
    if (r == G.round) {
        if (ui_ms() < S.chop) return;
        f = clampf((ui_ms() - S.chop) / (float)CHOP_MS, 0, 1);
    }
    if (!t_blade) {
        uint8_t *o = ui_buf((int)w, (int)h);
        fsa_cutlass((int)w, (int)h, o);
        t_blade = ui_tex((int)w, (int)h, o);
    }
    SDL_SetTextureAlphaMod(t_blade, (Uint8)(255 * clampf(3 * f, 0, 1)));
    float g = 1 - f * f, k = 1 + 0.5f * g;
    ui_put_rot(t_blade, x, y - 0.35f * h * g, w * k, h * k, f < 1 ? -38 * g : 0);
    SDL_SetTextureAlphaMod(t_blade, 255);
}

static void draw_six(void)
{
    int r = round_on(), t = (int)(ui_ms() - S.t0), sharing = showing();
    if (G.over && !sharing) return;
    for (int n = 0; n < FS_SIX; n++) {
        int i = drag.i >= 0 && drag.far ? (n < FS_SIX - 1 ? n + (n >= drag.i) : drag.i) : n;   /* the one dragged last */
        float x, y, d = T.tile, a = 1;
        int kind = seen(i);
        at_now(i, &x, &y);
        if (sharing && t >= leaves_at(i)) {     /* on its way to its shelf, or there */
            float f = (t - leaves_at(i)) / (float)FLY_MS, x1, y1;
            uint8_t has[2][FS_TYPES];
            int q = goes_to(r, i);
            if (f >= 1) continue;
            hoards_now(has);
            has[q][kind]++;
            spot(q == me, kind, has[q][kind] - 1, has[q], &x1, &y1);
            f = ui_ease(f);
            x += (x1 - x) * f, y += (y1 - y) * f - 0.5f * T.cell * sinf(ART_PI * f);
            d += (T.small - d) * f;
        }
        if (!sharing && r == G.round && dealing()) {   /* out of the sack */
            float f = clampf(((int)(ui_ms() - S.deal) - 60 * i) / (float)DEAL_MS, 0, 1), sx = T.tx, sy = T.chest[0].y + T.chest[0].h / 2;
            f = ui_ease(f);
            x = sx + (x - sx) * f, y = sy + (y - sy) * f;
            d *= 0.3f + 0.7f * f, a = clampf(3 * f, 0, 1);
        }
        if (drag.i == i && drag.far) x = drag.x, y = drag.y - 0.25f * d, d *= 1.14f;
        if (sharing && i == SHUT && t >= TOOK_MS && t < OPEN_MS + 200) {   /* the box shakes, then what was in it */
            if (t < OPEN_MS) {
                float s = (t - TOOK_MS) / (float)(OPEN_MS - TOOK_MS);
                put(pic(FSA_SHUT, 0), x, y, d * (1 + 0.12f * s), 9 * s * sinf(t / 18.0f), 1);
                continue;
            }
            float s = (t - OPEN_MS) / 200.0f;
            ui_mark_gold_a(x, y, 1.9f * d, 1 - 0.6f * s);
            put(pic(FSA_OPEN, 0), x, y, d * 1.12f, 0, 1 - s);
            d *= 0.5f + 0.5f * s;
        } else if (sharing && i == SHUT && t >= OPEN_MS && t < leaves_at(i)) ui_mark_gold_a(x, y, 1.7f * d, 0.4f);
        draw_treasure(kind, x, y, d, 0, a);
        if (i == SHUT && r == G.round && kind != FSA_SHUT) {   /* the box's treasure, for these eyes only */
            put(pic(FSA_SHUT, 0), x + 0.32f * d, y + 0.32f * d, 0.42f * d, 0, 1);
        } else if (i == SHUT && r == G.round && dividing() && !D.looked && drag.i < 0)   /* look here */
            put(pic(FSA_EYE, 0), x + 0.3f * d, y - 0.32f * d, 0.44f * d, 0, 1);
    }
}

static void draw_heads(void)                    /* who gets which chest, the one tried being taken, or taken */
{
    int taken = D.sel, r = round_on(), q = !(r & 1);
    if (showing()) taken = (int)(ui_ms() - S.t0) < OPEN_MS + 420 ? G.picks[S.round] : -1;
    else if (!mine_now()) taken = -1;
    if (taken < 0) return;
    float d = 0.6f * T.cell;
    for (int i = 0; i < 2; i++) {
        box c = T.chest[i];
        float x = i ? c.x + c.w - 0.36f * d : c.x + 0.36f * d, y = c.y + 0.32f * d;
        ui_shadow_flat(x, y, d, d, 0.9f);
        put(head(i == taken ? q : !q), x, y, d, 0, 1);
    }
}

static void draw_foot(void)
{
    int r = round_on();
    float step = T.wide ? T.pd : fminf(T.pd, (T.tx - 0.62f * T.td - T.px) / G.rounds);
    for (int i = 0; i < G.rounds; i++) {        /* the rounds: gold once shared out */
        float x = T.px + (T.wide ? 0 : i + 0.5f) * step, y = T.py + (T.wide ? (i - (G.rounds - 1) / 2.0f) * step : 0), d = 0.46f * step;
        int done = i < r || (G.over && !showing());
        SDL_Texture *t = pic(FS_COIN, 1);
        if (done) SDL_SetTextureColorMod(t, 255, 214, 92);
        else if (i > r) SDL_SetTextureColorMod(t, 70, 48, 36);
        put(t, x, y, i == r && !done ? 2.1f * d : 1.7f * d, 0, i > r ? 0.55f : 1);
        SDL_SetTextureColorMod(t, 255, 255, 255);
    }
    if (G.over && !showing()) return;
    int ready = dividing() || (choosing() && D.sel >= 0);
    if (dividing()) ui_button_paint(T.tx, T.ty, T.td, fsa_paint, FSA_BLADE, 0.76f, UI_ON | UI_LIT);
    else ui_button(T.tx, T.ty, T.td, ICON_TICK, ready ? UI_ON | UI_LIT : UI_DIM);
}

static void sounds(void)
{
    if (!showing()) return;
    int t = (int)(ui_ms() - S.t0);
    uint8_t has[2][FS_TYPES], then[2][FS_TYPES];
    if (t >= TOOK_MS && !(S.heard & 1)) {
        S.heard |= 1;
        if (t < TOOK_MS + 200 && !ui_replaying()) fsa_sound(FSS_LOCK, 0.7f, 1, 0);
    }
    for (int i = 0; i < FS_SIX; i++) {
        int at = leaves_at(i) + FLY_MS, type = fs_six(&G, S.round)[i], q = goes_to(S.round, i);
        if (t < at || S.heard >> (i + 1) & 1) continue;
        S.heard |= 2u << i;
        if (t > at + 200 || ui_replaying()) continue;
        hoards_now(then);
        memcpy(has, then, sizeof has);
        if (has[q][type]) has[q][type]--;
        int k = fs_kind(type), gain = fs_worth(then, q, k) - fs_worth(has, q, k);
        float v = q == me ? 0.7f : 0.45f;
        if (k == FK_GOLD) fsa_sound(FSS_COIN, v, type == FS_CROWN ? 0.8f : 1, 0);
        else if (k == FK_PEARLS) fsa_sound(FSS_PEARL, v, 1 + 0.09f * (then[q][FS_PEARL] - 1), 0);
        else if (k == FK_PARROTS) fsa_sound(FSS_SQUAWK, v, 1, 0);
        else if (k == FK_SKULLS && gain < 0) fsa_sound(FSS_CURSE, v, 1, 0);
        else fsa_sound(gain >= 6 ? FSS_WHOLE : FSS_WOOD, v, 1, 0);
    }
}

/* ---- the price list: what each kind is worth, and what the sack may still hold ------------------------------------------------ */
static float word(float x, float y, float h, int v)   /* a number in ink, its left at x; returns its right */
{
    static const uint8_t DARK[3] = {66, 38, 26}, BAD[3] = {186, 38, 30};
    float w = ui_number_w(abs(v), h);
    if (v < 0) ui_fill(x, y - 0.07f * h, 0.34f * h, 0.14f * h, BAD[0], BAD[1], BAD[2], 255), x += 0.44f * h;
    ui_number_ex(x + w / 2, y, h, abs(v), v < 0 ? BAD : DARK, 255, 0);
    return x + w;
}

static void draw_list(void)
{
    float W = fminf(T.w, T.wide ? 1.72f * T.h : T.w), H = fminf(T.h, 1.62f * W), x0 = T.x + (T.w - W) / 2, y0 = T.y + (T.h - H) / 2;
    ui_fill(T.b.x, T.b.y, T.b.w, T.b.h, 0, 0, 0, 120);
    if (!t_page) {
        int w = (int)W, h = (int)H;
        uint8_t *o = ui_buf(w, h);
        memset(o, 0, (size_t)w * h * 4);
        art_roundrect_put(o, w, h, 0, 0, w, h, 0.03f * W, (const uint8_t[3]){116, 78, 44}, 1);
        art_roundrect_put(o, w, h, 2, 2, w - 4, h - 4, 0.028f * W, (const uint8_t[3]){242, 224, 182}, 1);
        for (int i = 0; i < w * h; i++) {
            uint8_t *p = o + 4 * i;
            float n = 5 * art_noise(i % w, i / w);
            for (int k = 0; k < 3; k++) p[k] = (uint8_t)clampf(p[k] + n, 0, 255);
        }
        for (int i = 1; i < FK_KINDS; i++) art_tint_rect(o, w, h, 0.04f * W, i * H / FK_KINDS - 1, 0.96f * W, i * H / FK_KINDS + 1, (const uint8_t[3]){116, 78, 44}, 0.4f);
        t_page = ui_tex(w, h, o);
    }
    ui_put(t_page, x0, y0, floorf(W), floorf(H));
    uint8_t left[FS_TYPES];
    fs_game v;
    fs_view(&G, ui.viewer >= 0 && alone() ? ui.viewer : !fs_divider(&G), &v);   /* (the other one may look on) */
    fs_unseen(&v, left);
    float row = H / FK_KINDS, d = fminf(0.5f * row, 0.088f * W), n = 0.62f * d, gap = 0.55f * d, s = 0.62f * d;
    for (int k = 0; k < FK_KINDS; k++) {
        float y = y0 + (k + 0.34f) * row, x = x0 + 0.045f * W + d / 2;
#define PIC(type) (put(pic(type, 0), x, y, d, 0, 1), x += 0.8f * d)
#define WORTH(v) (x -= 0.15f * d, x = word(x, y, n, v) + gap + d / 2)
        switch (k) {
        case FK_GOLD: PIC(FS_COIN), WORTH(2), PIC(FS_BAR), WORTH(4), PIC(FS_CROWN), WORTH(9); break;
        case FK_PEARLS:                         /* one, two, three... */
            for (int i = 1; i <= 4; i++) {
                for (int j = 0; j < i; j++) put(pic(FS_PEARL, 0), x + 0.4f * d * j, y, d, 0, 1);
                x += 0.4f * d * (i - 1) + 0.8f * d;
                x -= 0.15f * d, x = word(x, y, n, i * i) + 0.36f * d + d / 2;
            }
            break;
        case FK_MAPS: PIC(FS_MAPL), x += 0.08f * d, PIC(FS_MAPR), WORTH(FS_MAP); break;
        case FK_MEDALS:
            PIC(FS_SUN), WORTH(1), PIC(FS_SUN), PIC(FS_MOON), WORTH(3), PIC(FS_SUN), PIC(FS_MOON), PIC(FS_STAR), WORTH(10);
            break;
        case FK_PARROTS:
            put(pic(FS_PARROT, 0), x + 0.4f * d, y, d, 0, 1), PIC(FS_PARROT), x += 0.5f * d;
            put(pic(FSA_MORE, 0), x, y, 0.6f * d, 0, 1), x += 0.75f * d;
            PIC(FS_PARROT), WORTH(FS_PARROTS);
            break;
        default: PIC(FS_SKULL), WORTH(FS_CURSE), PIC(FS_SKULL), PIC(FS_SKULL), WORTH(0); break;
        }
        y = y0 + (k + 0.79f) * row, x = x0 + 0.045f * W + d / 2;   /* below: the sack's, those seen faint */
        put(pic(FSA_SACK, 0), x, y, 0.8f * d, 0, 1);
        x += 0.95f * d;
        const uint8_t *all = fs_counts(G.variant);
        for (int t = 0; t < FS_TYPES; t++)
            for (int i = 0; fs_kind(t) == k && i < all[t]; i++, x += 1.04f * s) put(pic(t, 0), x, y, s, 0, i < left[t] ? 1 : 0.16f);
    }
#undef PIC
#undef WORTH
}

/* the end: both hoards kind by kind; level, the cutlass by whoever divided first */
static void draw_end(void)
{
    static const uint8_t SIGN[FK_KINDS] = {FS_COIN, FS_PEARL, FS_MAPR, FS_STAR, FS_PARROT, FS_SKULL};
    float u = ui.unit, wide = 8.6f * u, tall = 3.5f * u;
    box r = ui_end_room(wide, tall);
    float k = fminf(1, fminf(r.w / wide, r.h / tall));
    u *= k;
    float x0 = r.x + (r.w - wide * k) / 2, y0 = r.y + (r.h - tall * k) / 2;
    int level = fs_score(G.has, 0) == fs_score(G.has, 1);
    for (int i = 0; i < FK_KINDS; i++) put(pic(SIGN[i], 0), x0 + (1.55f + 0.96f * i) * u, y0 + 0.5f * u, 0.8f * u, 0, 1);
    for (int j = 0; j < 2; j++) {
        int q = j ? me : !me;
        float y = y0 + (1.62f + 1.18f * j) * u;
        put(head(q), x0 + 0.5f * u, y, u, 0, 1);
        for (int i = 0; i < FK_KINDS; i++) ui_number_signed(x0 + (1.55f + 0.96f * i) * u, y, 0.42f * u, fs_worth(G.has, q, i), 1, 0);
        ui_number(x0 + 7.75f * u, y, 0.7f * u, fs_score(G.has, q), 1);
        if (level && !q) put(pic(FSA_BLADE, 0), x0 + 7.75f * u, y + 0.5f * u, 0.8f * u, 0, 1);
    }
}

/* ---- the hand that shows how: a treasure tapped goes over to the other chest, then the cutlass; or a chest tapped ------------------ */
static ghost_hand hint[2] = {{.key = "fairshares/sort"}, {.key = "fairshares/choose"}};
#define SHOW_MS 4600

static void show_how(void)
{
    int job = choosing(), can = mine_now() && !busy() && !list_on && drag.i < 0 && D.sel == -1 && !ui_covered() && !ui_over();
    gh_ms(&hint[!job], 0);
    int ms = gh_ms(&hint[job], can);
    if (ms < 0) return;
    float size = 0.95f * T.cell, x, y;
    if (job) {                                  /* the one, the other */
        box c = T.chest[ms / 2400 & 1];
        gh_tap(c.x + c.w / 2, c.y + 0.87f * c.h, size, ms % 2400, 0);
        return;
    }
    int k = ms / SHOW_MS, i = -1, n = 0;
    ms %= SHOW_MS;
    for (int j = 0; j < SHUT; j++) n += D.piles != 1 << j && D.piles != (FS_ALL ^ 1 << j);
    k = n ? 2 * k % n : 0;
    for (int j = 0; j < SHUT; j++)
        if (D.piles != 1 << j && D.piles != (FS_ALL ^ 1 << j) && !k--) i = j;
    if (i < 0) return;
    place_of(D.piles, i, &x, &y);
    if (ms >= GH_TAP) {                         /* a pale one goes, stays a moment */
        float x1, y1, f = gh_go(ms, GH_TAP + 60, GH_TAP + 620), a = 0.75f * (1 - gh_go(ms, 2000, 2400));
        box c = T.chest[!(D.piles >> i & 1)];
        x1 = c.x + c.w / 2, y1 = c.y + c.h / 2;
        put(pic(seen(i), 0), x + (x1 - x) * f, y + (y1 - y) * f, T.tile * (1 + 0.15f * sinf(ART_PI * f)), 0, a);
    }
    gh_tap(x, y, size, ms, 0);
    gh_tap(T.tx, T.ty, size, ms - 2300, 0);
}

static void draw(void)
{
    if (!t_board) {
        uint8_t *o = ui_buf(made_w, made_h);
        paint_board(o, made_w, made_h);
        t_board = ui_tex(made_w, made_h, o);
    }
    sounds();
    ui_put(t_board, T.b.x, T.b.y, (float)made_w, (float)made_h);
    draw_shelf(0), draw_shelf(1);
    draw_chests();
    draw_foot();
    draw_blade();
    draw_six();
    draw_heads();
    ui_tool_paint(0, fsa_paint, FSA_LIST, 0.56f, UI_TINT | (list_on ? UI_ON : !G.round && !list_read ? UI_LIT : 0));
    ui_tool_paint(1, fsa_paint, FSA_REWIND, 0.5f, UI_TINT | (G.round && !showing() ? 0 : UI_DIM));
    show_how();
    if (list_on) draw_list();
    if (busy() || ui_ms() < D.shut_at || drag.i >= 0) ui_animate();
    if (G.over && ui_over()) draw_end();
}

/* ---- the finger ------------------------------------------------------------------------------------------------------------------ */
static int chest_hit(float x, float y)
{
    for (int i = 0; i < 2; i++) {
        box c = T.chest[i];
        if (x >= c.x && y >= c.y && x < c.x + c.w && y < c.y + c.h) return i;
    }
    return -1;
}

static int six_hit(float x, float y)
{
    for (int i = 0; i < FS_SIX; i++) {
        float cx, cy;
        place_of(D.piles, i, &cx, &cy);
        if (fabsf(x - cx) < T.cell / 2 && fabsf(y - cy) < T.cell / 2) return i;
    }
    return -1;
}

static void press(float x, float y)
{
    drag.i = -1;
    if (list_on) { list_on = 0, ui_sound(SND_TAP); return; }
    int tool = ui_tool_hit(x, y), c = chest_hit(x, y);
    if (tool == 0) { list_on = list_read = 1, ui_sound(SND_TAP); return; }
    if (tool == 1) {
        if (!G.round || showing() || dealing()) { ui_sound(SND_DENY); return; }
        ui_sound(SND_TAP);
        show(G.round - 1);
        return;
    }
    if (showing()) {                            /* on to the end of it */
        Uint32 late = S.end - ui_ms();
        S.t0 -= late, S.end -= late;
        if (S.deal > ui_ms()) S.deal -= late;
        return;
    }
    if (!mine_now()) return;
    if (ui_button_hit(T.tx, T.ty, T.td, x, y)) {
        if (!G.cut) cut(D.piles, 0);
        else if (D.sel < 0 || !pick(D.sel)) ui_sound(SND_DENY);
        else gh_learnt(&hint[1]);
        return;
    }
    if (c < 0) return;
    if (!G.cut) {
        int i = six_hit(x, y);
        if (i >= 0) {
            drag.i = i, drag.far = 0, drag.t = ui_ms();
            drag.x = drag.x0 = x, drag.y = drag.y0 = y;
            return;
        }
        D.sel = D.sel == c ? -2 : c;
        ui_sound(SND_TAP);
    } else if (D.sel == c) gh_learnt(&hint[1]), pick(c);
    else D.sel = c, ui_sound(SND_TAP);
}

static void motion(float x, float y)
{
    if (drag.i < 0) return;
    drag.x = x, drag.y = y;
    drag.far |= hypotf(x - drag.x0, y - drag.y0) > 0.3f * T.cell;
}

static void release(float x, float y)
{
    int i = drag.i, far = drag.far, held = ui_ms() - drag.t >= HOLD_MS;
    drag.i = -1;
    if (i < 0 || !dividing()) return;
    if (far) {                                  /* dropped: in the other chest, or back */
        int c = chest_hit(x, y), old = D.piles;
        if (c >= 0 && c != (D.piles >> i & 1)) send(i), gh_learnt(&hint[0]);
        if (old != D.piles) from[i].x = drag.x, from[i].y = drag.y - 0.25f * T.tile;
        return;
    }
    if (i == SHUT && !alone() && (held || !D.looked)) {   /* a look, not a move */
        if (!held) D.shut_at = ui_ms() + LOOK_MS;
        D.looked = 1;
        ui_sound(SND_TAP);
        return;
    }
    send(i);
    gh_learnt(&hint[0]);
}

/* ---- the shell's pictures ---------------------------------------------------------------------------------------------------------- */
static void bar(int player, box b)              /* the points; what the chest tried would bring; the cutlass: who divides */
{
    uint8_t has[2][FS_TYPES], if_so[2][FS_TYPES];
    static const uint8_t GOLD[2][3] = {{255, 208, 84}, {160, 100, 0}}, BAD[2][3] = {{255, 122, 96}, {190, 40, 30}};
    const uint8_t *ink = ui_table_ink();
    int light = ink[0] < 128;                   /* the light theme's ivory */
    hoards_now(has);
    int s = fs_score(has, player);
    float h = fminf(0.46f * ui.unit, 0.7f * b.h), x = b.x + 0.1f * ui.unit, y = b.y + b.h / 2, w = ui_number_w(abs(s), h);
    if (s < 0) ui_fill(x, y - 0.06f * h, 0.32f * h, 0.13f * h, ink[0], ink[1], ink[2], 255), x += 0.42f * h;
    ui_number_ex(x + w / 2, y, h, abs(s), ink, 255, 0);
    x += w + 0.5f * h;
    if (tried(if_so)) {
        int more = fs_score(if_so, player) - s;
        const uint8_t *c = more < 0 ? BAD[light] : GOLD[light];
        float g = 0.87f * h, l = 0.42f * g;
        ui_fill(x, y - 0.07f * g, l, 0.14f * g, c[0], c[1], c[2], 255);
        if (more >= 0) ui_fill(x + l / 2 - 0.07f * g, y - l / 2, 0.14f * g, l, c[0], c[1], c[2], 255);
        x += l + 0.12f * g;
        w = ui_number_w(abs(more), g);
        ui_number_ex(x + w / 2, y, g, abs(more), c, 255, 0);
        x += w;
    }
    float d = fminf(0.95f * ui.unit, b.h);
    if (!G.over && player == (round_on() & 1) && x + 1.2f * d < b.x + b.w) put(pic(FSA_BLADE, 0), b.x + b.w - 0.55f * d, y, d, 0, 1);
}

static void token(int player, int size, uint8_t *rgba) { fsa_captain(player & 1, size, rgba); }

static void piece(uint8_t *o, int S, int kind, float x, float y, float k, float deg)
{
    int d = (int)(k * S);
    uint8_t *p = d > 3 ? malloc((size_t)d * d * 4) : NULL;
    if (!p) return;
    fsa_paint(kind, d, p);
    art_blend_rot(o, S, S, p, d, d, x * S, y * S, deg);
    free(p);
}

/* the menu's card: the cutlass between the two chests, a pearl's glint, the box; the picker's: a hoard, small to large */
static void thumb(int variant, int size, uint8_t *o)
{
    int S = size, f = (int)fmaxf(2, 0.045f * S);
    art_plank(S - 2 * f, S - 2 * f, f, o);
    if (variant < 0) {
        int w = (int)(0.41f * S), h = (int)(0.84f * S), bw = (int)(0.17f * S), bh = (int)(0.93f * S);
        uint8_t *c = malloc((size_t)S * S * 4);
        if (!c) return;
        for (int i = 0; i < 2; i++) {
            fsa_chest(i, w, h, 0.34f * S, c);
            art_blend(o, S, S, c, w, h, i ? S - w - (int)(0.065f * S) : (int)(0.065f * S), (S - h) / 2);
        }
        piece(o, S, FS_CROWN, 0.265f, 0.27f, 0.29f, -6);
        piece(o, S, FS_PEARL, 0.25f, 0.53f, 0.25f, 8);
        piece(o, S, FS_SKULL, 0.27f, 0.77f, 0.28f, -4);
        piece(o, S, FS_PARROT, 0.745f, 0.28f, 0.33f, 0);
        piece(o, S, FSA_SHUT, 0.735f, 0.67f, 0.32f, 5);
        fsa_cutlass(bw, bh, c);
        art_blend(o, S, S, c, bw, bh, (S - bw) / 2, (S - bh) / 2);
        free(c);
        return;
    }
    static const struct { uint8_t kind; float x, y, k; int deg; } HEAP[] = {
        {FS_COIN, 0.3f, 0.66f, 0.24f, 0}, {FS_PEARL, 0.7f, 0.66f, 0.26f, 6}, {FSA_SHUT, 0.5f, 0.55f, 0.36f, -3},
        {FS_BAR, 0.5f, 0.8f, 0.26f, 4}, {FS_SUN, 0.24f, 0.44f, 0.23f, -8}, {FS_PARROT, 0.76f, 0.4f, 0.3f, 0},
        {FS_CROWN, 0.5f, 0.27f, 0.32f, -5}, {FS_SKULL, 0.24f, 0.2f, 0.22f, -10}, {FS_MOON, 0.8f, 0.17f, 0.2f, 10}, {FS_COIN, 0.8f, 0.84f, 0.2f, 0},
        {FS_STAR, 0.2f, 0.84f, 0.21f, 6},
    };
    int n = variant == FS_SHORT ? 3 : variant == FS_USUAL ? 6 : 11;
    for (int i = 0; i < n; i++) piece(o, S, HEAP[i].kind, HEAP[i].x, HEAP[i].y - (variant == FS_SHORT ? 0.08f : 0), HEAP[i].k, (float)HEAP[i].deg);
}

static const game fairshares_game = {
    .id = "fairshares", .order = 301, .variants = FS_VARIANTS, .variant_first = FS_USUAL, .fill = 1, .tools = 2, .view = VIEW_HIDDEN,
    .thumb = thumb, .token = token, .start = start, .layout = layout, .draw = draw,
    .press = press, .motion = motion, .release = release, .undo = undo, .turn = turn, .status = status,
    .bar = bar, .script = script, .busy = busy, .history = history,
};
REGISTER_GAME(fairshares_game)
