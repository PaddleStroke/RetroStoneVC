/*
 * Attic Auction (Goofspiel) in RetroStone Board: 2 to 4 players, one device (the rules and the notation:
 * goofspiel_rules.c, goofspiel.h; the pictures and the knocks: goofspiel_art.c).
 * On the table: the cards each other player has left, in their colour (spent: a faint number); the lots, a coin each,
 * and whose they are once sold (that player's chip); the lot up for bids, big, those carried over beside it, a place
 * for each player's bid; the viewer's cards at the bottom, each always at its own place.
 * All of that is open to everyone. The only secret is the bid face down: until the bids are turned over, the bidder's
 * row still shows it among their cards (gf_hand_at), to all but the bidder. So the cover only has to hide the choice as
 * it is made. The last to bid sees the hammer fall, then bids first on the next lot: the device changes hands once a
 * lot (gf_turn). The bots bid while the people think (goofspiel_bot.c).
 * A sale (sale_at): the hammer knocks, once to three times by what is at stake; the bids turn over together; the
 * highest lights up, the lot flies to its winner (tied: it moves aside, or it is gone), the next one is turned up. A
 * tap hurries it along. The last card is bid by itself: the last two sales run on.
 * No undo: a bid is a word given.
 * Until a person has bid once, a hand shows it (ghosthand.h): a card tapped, tapped again, and it goes to its place.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "cards_table.h"
#include "games/endtable.h"
#include "games/goofspiel.h"
#include "games/goofspiel_art.h"
#include "games/ghosthand.h"

#define BID_MS 260                              /* a card on its way to its place */
#define KNOCK_MS 340                            /* between two knocks */
#define FLIP_MS 240
#define LOOK_MS 900                             /* the bids looked at */
#define FLY_MS 430
#define NEXT_MS 280                             /* the next lot turned up */
#define LAST_MS 450                             /* before the last cards go by themselves */

static gf_game G;
static const gf_pos *P = &G.pos;
static ct_moves MV;
enum { H_BID = 1 };                             /* the moving cards: a player's bid (a: the player) */

static struct { int from; Uint32 t0, end; } sale;   /* the sales shown: from round `from` on; t0: its last bid made */
static int heard_round, heard;                  /* the sounds played of round heard_round (bits) */
static int raised;                              /* the viewer's card chosen (0: none) */
static struct { int card, moved, was; float x0, y0, x, y; } drag;

/* ---- a sale's times (ms after its last bid was made) --------------------------------------------------------------- */
typedef struct { int knocks, flip, told, go, gone, next; } times;

static times times_of(int r)
{
    const gf_round *l = &P->log[r];
    times t;
    t.knocks = l->stake >= 12 ? 3 : l->stake >= 6 ? 2 : 1;
    t.flip = BID_MS + 160 + (t.knocks - 1) * KNOCK_MS;
    t.told = t.flip + FLIP_MS;
    t.go = t.told + LOOK_MS;
    t.gone = t.go + FLY_MS;
    t.next = t.gone + (r + 1 < P->round || !P->over ? NEXT_MS : 0);
    return t;
}

/* the round on the table now and the time in its sale (-1: its bids are being made, or the game is over) */
static int sale_at(int *t)
{
    Uint32 now = ui_ms(), t0 = sale.t0;
    *t = -1;
    if (now >= sale.end) return P->round;
    for (int r = sale.from; r < P->round; r++) {
        times k = times_of(r);
        int last = r + 1 == P->round, e = k.next + (last ? 0 : LAST_MS);
        if (last || now < t0 + (Uint32)e) { *t = (int)(now - t0); return r; }
        t0 += (Uint32)e;
    }
    return P->round;
}

static void sale_end(void)                      /* when it is all over */
{
    sale.end = sale.t0;
    for (int r = sale.from; r < P->round; r++) sale.end += (Uint32)(times_of(r).next + (r + 1 < P->round ? LAST_MS : 0));
}

static int busy(void) { return ct_busy(&MV) || ui_ms() < sale.end; }

static void hurry(void)                         /* a tap: on to what comes next in the sale */
{
    int t, r = sale_at(&t);
    if (t < 0) return;
    times k = times_of(r);
    const int stop[] = {k.flip, k.go, k.next};
    for (int i = 0; i < 3; i++)
        if (t < stop[i]) {
            sale.t0 -= (Uint32)(stop[i] - t);
            sale.end -= (Uint32)(stop[i] - t);
            ct_calm(&MV);
            return;
        }
}

/* ---- the table --------------------------------------------------------------------------------------------------- */
static struct {
    box b, rows, coins, stage, hand;
    int me, land;
    float asp;
    float rw, rh, rx, tok;                      /* the others' rows: a card's step, a row's height, the first card */
    float cd;                                   /* a coin's step */
    float hw;                                   /* the hand: a card's step (its width 0.92 of it) */
    float lw, lx, ly, bw, by, bs;               /* the lot's width and centre; the bids' width, height, step */
} T;

static void layout(box b)
{
    float u = ui.unit;
    int n = P->n, k = P->players - 1, two = n > 7 ? 2 : 1;
    T.b = b;
    T.asp = cards_aspect(gfa_deck());
    T.land = b.w > b.h * 1.05f;
    float sw = T.land ? floorf(b.w * 0.58f) : b.w, sx = b.x + b.w - sw;   /* the players' side of the table */
    T.tok = fminf(0.62f * u, 0.09f * sw);
    T.rw = fminf((sw - 1.2f * T.tok) / n, fminf(0.95f * u, b.h * (T.land ? 0.42f : 0.26f) / k / 1.45f));
    T.rh = T.rw * 1.4f;
    T.rows = (box){sx, b.y, sw, k * T.rh};
    T.rx = sx + (sw - n * T.rw - 1.2f * T.tok) / 2 + 1.2f * T.tok;
    T.cd = fminf(sw / n, 0.95f * u);
    T.coins = (box){sx, b.y + T.rows.h + 0.12f * u, sw, 1.1f * T.cd};
    float top = T.coins.y + T.coins.h - b.y;
    T.hw = floorf(fminf(sw / 7, fminf(2.1f * u, (b.h - (T.land ? top + 0.2f * u : 0)) * (T.land ? 0.95f : k > 1 ? 0.3f : 0.33f) / two /
                                                 (T.asp + 0.02f))));
    float hh = two * T.hw * (T.asp + 0.02f);
    T.hand = (box){sx, b.y + b.h - hh, sw, hh};
    if (T.land) T.stage = (box){b.x, b.y, b.w - sw - 0.3f * u, b.h};
    else T.stage = (box){b.x, b.y + top, b.w, b.h - hh - top};
    box s = T.stage;                            /* the lot over a row of bids */
    float kb = 0.58f, room = s.h - 0.62f * u;
    T.lw = fminf(room / (T.asp * (1 + kb) + 0.2f), fminf(s.w / 2.15f, 3.6f * u));
    T.bw = kb * T.lw;
    if (P->players * 1.16f * T.bw > s.w) T.bw = s.w / (1.16f * P->players);
    T.lw = floorf(T.lw), T.bw = floorf(T.bw);
    T.bs = fminf(1.3f * T.bw, (s.w - T.bw) / fmaxf(1, P->players - 1));
    float all = T.asp * (T.lw + T.bw) + 0.2f * T.lw, y = s.y + (s.h - all) / 2 - 0.12f * u;
    T.lx = s.x + s.w / 2;
    T.ly = y + T.asp * T.lw / 2;
    T.by = y + all - T.asp * T.bw / 2;
}

static void bid_at(int q, float *x, float *y)   /* a bid's place: the viewer's on the left, then in turn order */
{
    int i = (q - T.me + P->players) % P->players;
    *x = T.stage.x + T.stage.w / 2 + (i - (P->players - 1) / 2.0f) * T.bs;
    *y = T.by;
}

static void row_at(int q, float *y)             /* another player's row: its middle */
{
    *y = T.rows.y + (ct_seat(q, T.me, P->players) + 0.5f) * T.rh;
}

static void card_at(int c, float *x, float *y)  /* a card's own place in the hand */
{
    int two = P->n > 7, row = two && c > 7, in = !two ? P->n : row ? P->n - 7 : 7, i = row ? c - 8 : c - 1;
    *x = T.hand.x + T.hand.w / 2 + (i - (in - 1) / 2.0f) * T.hw;
    *y = T.hand.y + (row + 0.5f) * T.hw * (T.asp + 0.02f);
}

static void pile_at(float *x, float *y, float *w)     /* the lots to come, at the lot's left */
{
    *w = floorf(0.44f * T.lw);
    *x = T.lx - 0.5f * T.lw - fminf(0.78f * *w, (T.stage.w / 2 - 0.5f * T.lw) / 2);
    *y = T.ly - 0.16f * T.lw;
}

static void aside_at(int i, float *x, float *y, float *w)   /* a lot carried over, at the lot's right */
{
    float px, py;
    pile_at(&px, &py, w);
    *x = 2 * T.lx - px;
    *y = T.ly - 0.4f * T.lw + i * fminf(0.44f * *w, 0.75f * T.lw / (P->carried > 1 ? P->carried : 1));
}

/* ---- a bid ------------------------------------------------------------------------------------------------------- */
static void place(int q, int c)
{
    int r = P->round, mine = q == ui.viewer;
    int alone = __builtin_popcount(((1u << P->players) - 1) & ~ui_bot_seats()) < 2;   /* else face down at once */
    float x0, y0, w0 = 0.9f * T.rw, x1, y1;
    T.me = ui_bottom();
    if (mine && drag.card && drag.moved) x0 = drag.x, y0 = drag.y, w0 = 0.92f * T.hw;
    else if (mine) card_at(c, &x0, &y0), w0 = 0.92f * T.hw, y0 -= raised == c ? 0.2f * T.hw : 0;
    else if (q == T.me) x0 = T.hand.x + T.hand.w / 2, y0 = T.hand.y + T.hand.h / 2;
    else row_at(q, &y0), x0 = T.rx - 0.7f * T.tok;   /* from their chip: nothing told of the card */
    if (!gf_play(&G, q, c)) { ui_sound(SND_DENY); return; }
    bid_at(q, &x1, &y1);
    ct_slide(&MV, gfa_deck(), GFA_BID(q, c), x0, y0, w0, 0, mine && alone, x1, y1, T.bw, 0, 0, BID_MS, 0, H_BID, q, 0, SND_PLACE);
    if (P->round != r) {
        sale.from = r;
        sale.t0 = ui_ms();
        sale_end();
        heard = 0;
    }
    raised = drag.card = 0;
    unsigned bots = ui_bot_seats();
    int next = gf_turn(P, bots);
    if (next >= 0 && !(bots >> next & 1)) ui_handoff(next);   /* once the hammer has fallen (busy()) */
}

/* the bot (goofspiel_bot.c) */
const gf_game *goofspiel_live(void) { return &G; }

int goofspiel_show(const char *m)
{
    int q = m[0] - 'a', c = atoi(m[0] ? m + 1 : m);
    if (!gf_legal(P, q, c)) return 0;
    int r = raised, card = drag.card;           /* the viewer's choice in progress is left alone */
    place(q, c);
    if (q != ui.viewer) raised = r, drag.card = card;
    return 1;
}

/* ---- the game ---------------------------------------------------------------------------------------------------- */
static void at_rest(void)
{
    ct_calm(&MV);
    sale.end = 0;
    raised = drag.card = 0;
}

static void start(int v)
{
    gf_new(&G, v, ui.players, (uint32_t)ui_random(1 << 30));
    at_rest();
}

static int turn(void)
{
    int q = gf_turn(P, ui_bot_seats());
    return q < 0 ? 0 : q;
}

static unsigned winners(void) { return gf_winners(P); }

static int status(void)
{
    unsigned w = winners();
    return !w ? GS_PLAY : w & (w - 1) ? GS_DRAW : gs_win(__builtin_ctz(w));
}

static int script(const char *s)
{
    int r = P->round, ok = gf_script(&G, s);
    at_rest();
    if (P->round > r) {                         /* the last sale shown again (--at) */
        sale.from = P->over && P->round == P->n && P->round > 1 && P->round - r > 1 ? P->round - 2 : P->round - 1;
        sale.t0 = ui_ms();
        sale_end();
        heard = 0;
    }
    if (!P->over && ui_bot_seats() != (1u << P->players) - 1) ui_handoff(turn());
    return ok;
}

static int history(int i, char *m, int cap)
{
    if (m && cap >= 4 && i >= 0 && i < G.n) SDL_snprintf(m, (size_t)cap, "%c%d", 'a' + (G.act[i] >> 4), G.act[i] & 15);
    return G.n;
}

/* ---- drawing ----------------------------------------------------------------------------------------------------- */
static const uint8_t DARK[3] = {52, 36, 28}, PALE[3] = {250, 244, 230},
                     ON_CHIP[3] = {206, 200, 190};   /* (not so light that a white card turns it to ink) */

static void coin(int kind, float x, float y, float d, int v)
{
    SDL_Texture *t = ct_picture(gfa_paint, kind, (int)d);
    ui_put_c(t, x, y, floorf(d), floorf(d));
    ui_number_ex(x, y, 0.5f * d, v, kind == GFA_COIN ? DARK : PALE, kind == GFA_COIN ? 255 : 130, 0);
}

static void chip_number(int q, float x, float y, float d, int v)   /* a player's chip and a number on it */
{
    ui_put_c(ct_token(q, (int)d), x, y, floorf(d), floorf(d));
    ui_number_ex(x, y, 0.5f * d, v, art_player_dark(q) ? ON_CHIP : DARK, 255, 0);
}

/* the lots: a coin each, in gold light the one up and those that go with it; sold, the chip of whoever has it; out of
 * the sale, grey */
static void draw_coins(int r, int t)
{
    int n = P->n, done = t >= 0 && t >= times_of(r).gone ? r + 1 : r, up = done < P->round ? P->log[done].lot : P->lot;
    float d = 0.92f * T.cd, y = T.coins.y + T.coins.h / 2;
    for (int v = 1; v <= n; v++) {
        float x = T.coins.x + T.coins.w / 2 + (v - 1 - (n - 1) / 2.0f) * T.cd;
        int i = 0;
        while (i < done && P->log[i].lot != v) i++;
        while (i < done && P->log[i].stays) i++;   /* (carried over: the round that settled it) */
        int seen = i < done, carried = 0;
        for (int j = done - 1; j >= 0 && P->log[j].stays; j--) carried |= P->log[j].lot == v;
        if (v == up || carried) ui_mark_gold(x, y, 1.7f * T.cd);
        if (!seen) coin(GFA_COIN, x, y, d, v);
        else if (P->log[i].winner == GF_NOBODY) coin(GFA_GONE, x, y, d, v);
        else chip_number(P->log[i].winner, x, y, d, v);
    }
}

/* the cards everybody knows a player still has; spent: the number, faint */
static void draw_row(int q, int r, int spent)
{
    float y;
    row_at(q, &y);
    unsigned h = gf_hand_at(P, q, r + spent);
    ui_put_c(ct_token(q, (int)T.tok), T.rx - 0.75f * T.tok, y, floorf(T.tok), floorf(T.tok));
    for (int c = 1; c <= P->n; c++) {
        float x = T.rx + (c - 0.5f) * T.rw;
        if (h >> c & 1) cards_draw(gfa_deck(), GFA_BID(q, c), x, y, floorf(0.9f * T.rw), 0, CD_FLAT);
        else ui_number_ex(x, y, 0.42f * T.rw, c, ui_table_ink(), 60, 0);
    }
}

static void draw_hand(int r, int t, int spent)
{
    int me = T.me, mine = ui.viewer == me && t < 0 && !P->over;
    unsigned h = gf_hand_at(P, me, r + spent);
    if (ui.viewer == me && r < P->round && !spent) h &= ~(1u << P->log[r].bid[me]);   /* the bidder sees it gone */
    if (mine) h = P->hand[me];
    int can = mine && !P->bid[me] && !ui_handing();
    for (int k = 0; k < 2; k++)                 /* the raised one over the others */
        for (int c = 1; c <= P->n; c++) {
            float x, y, w = floorf(0.92f * T.hw);
            int up = can && raised == c;
            if (up != k) continue;
            card_at(c, &x, &y);
            if (!(h >> c & 1)) { ui_number_ex(x, y, 0.34f * T.hw, c, ui_table_ink(), 50, 0); continue; }
            if (drag.card == c && drag.moved) continue;
            cards_draw(gfa_deck(), GFA_BID(me, c), x, y - (up ? 0.2f * T.hw : 0), w, 0, up ? CD_RAISED : 0);
        }
}

/* the hammer beside the lot: up, then down on each knock */
static void draw_hammer(int t, const times *k)
{
    if (t < BID_MS || t > k->told + 260) return;
    float d = 0.95f * T.lw, a = clampf((t - BID_MS) / 120.0f, 0, 1) * clampf((k->told + 260 - t) / 200.0f, 0, 1), up = 1;
    for (int i = 0; i < k->knocks; i++) {
        float s = (float)(t - (k->flip - i * KNOCK_MS));
        if (s > -110 && s <= 0) up = fminf(up, -s / 110);
        else if (s > 0 && s < 150) up = fminf(up, s / 150);
    }
    SDL_Texture *tex = ct_picture(gfa_paint, GFA_HAMMER, (int)d);
    SDL_SetTextureAlphaMod(tex, (Uint8)(255 * a));
    float deg = 40 * ui_ease(up), g = deg * ART_PI / 180;   /* it turns round the hand, at its lower right */
    float hx = T.lx + 0.95f * T.lw, hy = T.ly + 0.62f * T.lw, r = 0.44f * d * 1.414f, at = -0.75f * ART_PI + g;
    ui_put_rot(tex, hx + r * cosf(at), hy + r * sinf(at), floorf(d), floorf(d), deg);
    SDL_SetTextureAlphaMod(tex, 255);
}

static void sounds(int r, int t, const times *k)
{
    if (heard_round != r) heard_round = r, heard = 0;
    const gf_round *l = &P->log[r];
    for (int i = 0; i < k->knocks; i++)         /* (i: the knocks still to come after it) */
        if (t >= k->flip - i * KNOCK_MS && !(heard >> i & 1)) {
            heard |= 7 & ~((1 << i) - 1);       /* and those before it, hurried past */
            gfa_sound(i ? GFA_KNOCK : GFA_BANG, i ? 0.7f : 1, 0);
        }
    if (t >= k->told && !(heard & 16)) {
        heard |= 16;
        unsigned people = ((1u << P->players) - 1) & ~ui_bot_seats();   /* one person alone: a lot lost sounds so */
        int lost = l->winner != GF_NOBODY && __builtin_popcount(people) == 1 && !(people >> l->winner & 1);
        gfa_sound(l->winner == GF_NOBODY ? GFA_TIE : lost ? GFA_LOSE : GFA_WIN, 0.8f, 0);
    }
    if (t >= k->go && !(heard & 32)) heard |= 32, ui_sound(SND_MOVE);
}

static void draw_lot(int v, float x, float y, float w, float alpha)
{
    if (alpha >= 1) cards_draw(gfa_deck(), GFA_LOT(v), x, y, floorf(w), 0, 0);
    else if (alpha > 0) cards_draw_alpha(gfa_deck(), GFA_LOT(v), x, y, floorf(w), 0, 0, alpha);
}

/* the lots at stake in round r: flown f of the way to their winner (or aside; or fading: gone) */
static void draw_stake(int r, float f)
{
    int sold = r < P->round, v = sold ? P->log[r].lot : P->lot, n = sold ? P->log[r].carried : P->carried;
    int who = sold ? P->log[r].winner : GF_NOBODY, stays = sold && P->log[r].stays;
    float e = ui_ease(clampf(f, 0, 1)), tx = T.lx, ty = T.ly, a = 1;
    if (who != GF_NOBODY) {
        box to = ui_bar_box(who, NULL);
        tx = to.x + 0.5f * to.h, ty = to.y + to.h / 2;
    } else if (!stays) a = 1 - e;
    if (f >= 1 && !stays) return;
    for (int i = 0; i <= n; i++) {              /* the first carried at the back; the lot itself last */
        float x, y, w, x1, y1, w1;
        aside_at(i, &x, &y, &w);
        x1 = tx, y1 = ty, w1 = who != GF_NOBODY ? 0.12f * T.lw : w;
        if (stays) x1 = x, y1 = y, w1 = w;
        if (i == n) x = T.lx, y = T.ly, w = T.lw;
        if (!stays && who == GF_NOBODY) x1 = x, y1 = y, w1 = w;
        draw_lot(i == n ? v : P->log[r - n + i].lot, x + (x1 - x) * e, y + (y1 - y) * e, w + (w1 - w) * e, a);
    }
    if (n && f <= 0) {                          /* what it all comes to */
        float x, y, w;
        aside_at(0, &x, &y, &w);
        float d = 0.42f * T.lw, by = T.ly + 0.5f * T.asp * T.lw - 0.35f * d;
        coin(GFA_COIN, x, by, d, sold ? P->log[r].stake : P->lot + P->carry);
    }
}

static void draw_stage(int r, int t)
{
    int deck = gfa_deck(), sold = t >= 0, end = P->over && r + (sold ? 1 : 0) >= P->round, np = P->players;
    times k = {0};
    float x, y, w;
    if (sold) k = times_of(r), sounds(r, t, &k);
    if (P->over && !sold) {                     /* the last bids stay on the table */
        r = P->round - 1, sold = 1, k = times_of(r), t = k.next;
    }
    int left = P->n - r - 1 - (sold && t >= k.gone && !end);   /* the lots still in the pile */
    pile_at(&x, &y, &w);
    if (left > 0) cards_pile(deck, x, y, w, left, CARD_NONE, 0);
    else cards_place(deck, x, y, w);
    cards_place(deck, T.lx, T.ly, T.lw);
    if (sold && t >= k.gone && P->log[r].stays) draw_stake(r, 1);

    float shake = 0;                            /* the table jumps under the hammer */
    if (sold)
        for (int i = 0; i < k.knocks; i++) {
            int s = t - (k.flip - i * KNOCK_MS);
            if (s >= 0 && s < 140) shake = (i ? 0.02f : 0.045f) * T.lw * sinf(s * ART_PI / 140);
        }
    T.ly -= shake;
    if (!sold) draw_stake(r, 0);
    else if (t < k.gone) draw_stake(r, (t - k.go) / (float)FLY_MS);
    T.ly += shake;
    if (sold && !end && t >= k.gone) {          /* the next one, from the pile */
        float f = clampf((t - k.gone) / (float)NEXT_MS, 0, 1), e = ui_ease(f);
        int v = r + 1 < P->round ? P->log[r + 1].lot : P->lot;
        cards_draw_flip(deck, GFA_LOT(v), x + (T.lx - x) * e, y + (T.ly - y) * e, floorf(w + (T.lw - w) * e), 0, f, 0);
    }
    for (int q = 0; q < np; q++) {              /* the bids */
        float cy;
        bid_at(q, &x, &cy);
        y = cy;
        int me = q == ui.viewer, c = sold ? P->log[r].bid[q] : P->bid[q];
        int here = sold ? !(t >= k.gone && !end) : c > 0 && !ct_hides(&MV, H_BID, q, -1);
        if (sold && t < BID_MS && ct_hides(&MV, H_BID, q, -1)) here = 0;
        if (!here) {
            if (!end) cards_pile(deck, x, y, T.bw, 0, CARD_NONE, me && raised && !c ? CD_GLOW : 0);
        } else if (!sold || t < k.flip) {
            float in = 0;                       /* the last cards of all go by themselves */
            if (sold && r == P->n - 1 && t < BID_MS) in = 1 - ui_ease(t / (float)BID_MS);
            if (in > 0) cards_draw_alpha(deck, CARD_NONE, x, y + in * T.bw, T.bw, 0, CD_DOWN, 1 - in);
            else cards_draw(deck, CARD_NONE, x, y - shake, T.bw, 0, CD_DOWN);
        } else if (t < k.told) {
            float f = (t - k.flip) / (float)FLIP_MS;
            cards_draw_flip(deck, GFA_BID(q, c), x, y - 0.18f * T.bw * sinf(f * ART_PI), T.bw, 0, f, 0);
        } else {
            int won = P->log[r].winner == q, tied = P->log[r].tied >> q & 1;
            float a = end ? 1 : 1 - clampf((t - k.go) / (float)FLY_MS, 0, 1);
            if (won) {
                float pop = clampf((t - k.told) / 160.0f, 0, 1);
                ui_mark_gold_a(x, y - 0.1f * T.bw * pop, 2.5f * T.bw, a * pop);
                y -= 0.1f * T.bw * pop;
            } else if (tied && a > 0.5f) ui_mark_glow(x, y, 2.1f * T.bw);
            cards_draw_alpha(deck, GFA_BID(q, c), x, y, T.bw, 0, won || tied ? 0 : CD_DIM, a);
        }
        float d = floorf(0.36f * T.bw);
        ui_put_c(ct_token(q, (int)d), x, cy + 0.5f * T.asp * T.bw + 0.1f * d, d, d);
    }
    if (sold && P->log[r].winner != GF_NOBODY && t >= k.told && t < k.gone) {   /* what the lot brings */
        int q = P->log[r].winner;
        float f = clampf((t - k.told) / 700.0f, 0, 1), h = 0.42f * T.bw;
        bid_at(q, &x, &y);
        y -= 0.5f * T.asp * T.bw + (0.26f * ui_ease(f) - 0.02f) * T.bw;   /* clear of the number that won */
        float nw = ct_number_w(P->log[r].stake, h, 1) + 0.5f * h, nh = 1.5f * h;
        static const uint8_t pill[4] = {24, 30, 28, 225};
        ui_put_c(ct_round((int)nw, (int)nh, nh / 2, pill), x, y, floorf(nw), floorf(nh));
        ui_number_signed(x, y, h, P->log[r].stake, 1, 1);
    }
    if (sold) draw_hammer(t, &k);
    if (sold && ui_ms() < sale.end) ui_animate();
}

/* the end: every lot in the order it was sold, what each player bid for it, who took it (tied and carried: nobody),
 * the points; down the card on an upright screen, across it on a wide one */
static void draw_ledger(void)
{
    int np = P->players, nr = P->round;
    float u = ui.unit, c = 0.62f * u, wide = T.land ? c * 1.08f : 1.35f * u, tall = T.land ? 0.8f * u : c;
    float w = T.land ? (nr + 2.4f) * wide : (np + 1.15f) * wide, h = T.land ? (np + 1.1f) * tall : (nr + 2.3f) * tall, x0, y0;
    endt_begin(T.b, w, h, 0, &x0, &y0);
    for (int i = -1; i <= nr; i++) {            /* the players' chips, the rounds, the points */
        for (int j = -1; j < np; j++) {
            float a = i < 0 ? 0.55f : i == nr ? i + 1.75f : i + 1.5f, b = j + 1.55f;
            float x = x0 + (T.land ? a : b) * wide, y = y0 + (T.land ? b : a) * tall, d = 0.92f * c;
            if (j < 0) {
                if (i >= 0 && i < nr) coin(GFA_COIN, x, y, d, P->log[i].lot);
                continue;
            }
            if (i < 0) ui_put_c(ct_token(j, (int)d), x, y, floorf(d), floorf(d));
            else if (i == nr) ui_number(x, y, 0.66f * c, P->score[j], 1);
            else if (P->log[i].winner == j) chip_number(j, x, y, d, P->log[i].bid[j]);
            else ui_number_ex(x, y, 0.42f * c, P->log[i].bid[j], ui_ink_dark() ? DARK : PALE, 150, 0);
        }
    }
    endt_done();
}

/* the hand, until a person has bid once: a card worth about the lot is tapped, tapped again, a pale one goes to its
 * place; a card chosen and left there: the second tap alone */
static ghost_hand hint = {.key = "goofspiel/bid"};

static void show_how(int t)
{
    int me = T.me, can = ui.viewer == me && t < 0 && !P->over && !P->bid[me] && !(ui_bot_seats() >> me & 1) && !ui_handing() &&
                         !ct_busy(&MV) && !drag.card && !ui_covered() && !ui_replaying();
    int ms = gh_ms(&hint, can), c = raised;
    if (ms < 0) return;
    float x, y, x1, y1, size = 1.25f * T.hw;
    for (int d = 0; !c && d < P->n; d++) {
        if (P->lot - d >= 1 && P->hand[me] >> (P->lot - d) & 1) c = P->lot - d;
        else if (P->lot + d <= P->n && P->hand[me] >> (P->lot + d) & 1) c = P->lot + d;
    }
    if (!c) return;
    int second = raised ? GH_TAP : GH_TAP2, over = raised ? GH_TAPPED : GH_TWICE;
    ms %= over + 1200;
    card_at(c, &x, &y);
    bid_at(me, &x1, &y1);
    y -= raised ? 0.2f * T.hw : 0;
    if (ms > second && ms < over) {
        float f = gh_go(ms, second + 60, second + 620), a = 0.75f * (1 - gh_go(ms, over - 300, over));
        cards_draw_alpha(gfa_deck(), GFA_BID(me, c), x + (x1 - x) * f, y + (y1 - y) * f, floorf(0.92f * T.hw + (T.bw - 0.92f * T.hw) * f), 0, 0, a);
    }
    if (raised) gh_tap(x, y, size, ms, 0);
    else gh_tap_twice(x, y, size, ms, 0);
}

static void draw(void)
{
    int t, r = sale_at(&t);
    T.me = ui_bottom();
    if (T.me < 0 || T.me >= P->players) T.me = 0;
    int spent = t >= 0 && t >= times_of(r).flip;   /* the bids seen: gone from their hands */
    for (int q = 0; q < P->players; q++)
        if (q != T.me) draw_row(q, r, spent);
    draw_coins(r, t);
    draw_stage(r, t);
    draw_hand(r, t, spent);
    ct_draw(&MV);
    if (drag.card && drag.moved)
        cards_draw(gfa_deck(), GFA_BID(T.me, drag.card), drag.x, drag.y, floorf(0.92f * T.hw), 0, CD_LIFT);
    show_how(t);
    if (P->over && ui_over()) draw_ledger();
}

/* ---- the pointer ------------------------------------------------------------------------------------------------- */
static int in(box b, float x, float y) { return x >= b.x && y >= b.y && x < b.x + b.w && y < b.y + b.h; }

static void press(float x, float y)
{
    int me = ui.viewer;
    drag.card = 0;
    if (P->over || ui_ms() < sale.end) { hurry(); return; }
    if (me < 0 || me >= P->players || ui_handing()) return;
    if (P->bid[me] || (ui_bot_seats() >> me & 1)) { ui_sound(SND_DENY); return; }
    for (int c = 1; c <= P->n; c++) {
        float cx, cy;
        card_at(c, &cx, &cy);
        if (!(P->hand[me] >> c & 1) || !cards_in(cx, cy - (raised == c ? 0.1f * T.hw : 0), T.hw, T.asp, x, y)) continue;
        drag.card = c;
        drag.was = raised == c;
        drag.moved = 0;
        drag.x0 = drag.x = x, drag.y0 = drag.y = y;
        if (raised != c) ui_sound(SND_TAP);
        raised = c;
        return;
    }
    if (raised && in(T.stage, x, y)) { gh_learnt(&hint); place(me, raised); return; }   /* its place, or the lot */
    if (raised) raised = 0;
    else ui_sound(SND_DENY);
}

static void motion(float x, float y)
{
    if (!drag.card) return;
    drag.x = x, drag.y = y;
    if (hypotf(x - drag.x0, y - drag.y0) > 0.28f * T.hw) drag.moved = 1;
}

static void release(float x, float y)
{
    int c = drag.card, me = ui.viewer;
    if (!c) return;
    motion(x, y);
    if (me >= 0 && gf_legal(P, me, c) && ui_ms() >= sale.end && (drag.moved ? !in(T.hand, x, y) : drag.was)) gh_learnt(&hint), place(me, c);
    drag.card = 0;
}

/* ---- the shell's pictures ---------------------------------------------------------------------------------------- */
static void bar(int player, box b)              /* the points in the lots taken, once they have landed */
{
    int t, r = sale_at(&t), s = 0;
    for (int i = 0; i < r + (t >= 0 && t >= times_of(r).gone) && i < P->round; i++)
        if (P->log[i].winner == player) s += P->log[i].stake;
    ui_bar_number(b, ct_picture(gfa_paint, GFA_COIN, (int)(0.5f * ui.unit)), s);
}

static void token(int player, int size, uint8_t *rgba) { cards_token(player, size, rgba); }

static void put(uint8_t *o, int size, int card, float x, float y, float w, float deg)   /* a card in a picture */
{
    int cw = (int)(w * size), ch = (int)(cw * 1.36f);
    uint8_t *c = calloc((size_t)cw * ch, 4);
    if (!c) return;
    gfa_face(card, cw, ch, c);
    art_blend_rot(o, size, size, c, cw, ch, x * size, y * size, deg);
    free(c);
}

/* the menu's card: the crown under the hammer, two bids for it; the picker's: thirteen lots; two bids cancelled; seven */
static void thumb(int v, int size, uint8_t *o)
{
    memset(o, 0, (size_t)size * size * 4);
    if (v == GF_CANCEL) {
        put(o, size, GFA_LOT(11), 0.5f, 0.34f, 0.44f, 0);
        put(o, size, GFA_BID(0, 9), 0.27f, 0.68f, 0.34f, -7);
        put(o, size, GFA_BID(1, 9), 0.73f, 0.68f, 0.34f, 7);
        static const uint8_t red[3] = {206, 52, 42}, dark[3] = {70, 16, 12};
        for (int i = 0; i < 2; i++) {
            art_fig *f = art_fig_new();
            float x = i ? 0.73f : 0.27f, y = 0.82f, r = 0.075f;
            art_band(f, ART_PART, x - r, y - r, x + r, y + r, 0.042f);
            art_band(f, ART_PART, x - r, y + r, x + r, y - r, 0.042f);
            art_fig_paint(o, size, f, red, dark, 0.008f, 0.1f);
        }
        return;
    }
    if (v == GF_SHORT) {
        put(o, size, GFA_LOT(3), 0.24f, 0.46f, 0.38f, -12);
        put(o, size, GFA_LOT(5), 0.76f, 0.46f, 0.38f, 12);
        put(o, size, GFA_LOT(7), 0.5f, 0.52f, 0.46f, 0);
        return;
    }
    if (v == GF_FULL) {
        put(o, size, GFA_LOT(8), 0.24f, 0.46f, 0.38f, -12);
        put(o, size, GFA_LOT(12), 0.76f, 0.46f, 0.38f, 12);
        put(o, size, GFA_LOT(13), 0.5f, 0.52f, 0.46f, 0);
        return;
    }
    put(o, size, GFA_BID(1, 12), 0.2f, 0.66f, 0.32f, -14);
    put(o, size, GFA_BID(0, 11), 0.8f, 0.66f, 0.32f, 14);
    put(o, size, GFA_LOT(13), 0.5f, 0.48f, 0.56f, 0);
    int d = (int)(0.56f * size);
    uint8_t *h = malloc((size_t)d * d * 4);
    if (!h) return;
    gfa_paint(GFA_HAMMER, d, h);
    art_blend_rot(o, size, size, h, d, d, 0.72f * size, 0.27f * size, 0);
    free(h);
}

static const game goofspiel_game = {
    .id = "goofspiel", .order = 300, .variants = GF_VARIANTS,
    .thumb = thumb, .token = token, .start = start, .layout = layout, .draw = draw,
    .press = press, .motion = motion, .release = release, .turn = turn, .status = status,
    .bar = bar, .script = script, .busy = busy, .winners = winners, .history = history,
    .players = 1 << 2 | 1 << 3 | 1 << 4, .view = VIEW_HIDDEN,
};
REGISTER_GAME(goofspiel_game)
