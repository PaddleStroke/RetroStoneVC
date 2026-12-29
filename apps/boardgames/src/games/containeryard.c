/*
 * Container Yard (id containeryard) in RetroStone Board: a harbour in its walnut frame, three ships at the quay, six
 * stacks of containers (the rules and the notation: containeryard_rules.c, containeryard.h; the pictures and the
 * sounds: containeryard_art.c).
 * A tap on a stack lifts its top container, a tap on a ship or on another stack sets it down; or it is dragged there.
 * Each player's two order cards lie by their side, the orders filled beside them, face up. Against the device the
 * person's cards are always open, with the help that goes with them: on a card the containers already in a row on a
 * ship, on the ships the colours wanted next. With two people the cards lie face down: a finger held on them (or on
 * their eye) turns them up, as long as it stays.
 * A coin on the hull under each container: who loaded it. The number on the quay: the ships still to sail.
 * Until a person has loaded a ship once, a glove shows how, and how a card's three colours lie in a row there
 * (games/ghosthand.h); an order the device fills sounds a toll, a person's a bell.
 * The fill room (game.fill): the harbour and the cards as big as they go.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "games/containeryard.h"
#include "games/containeryard_art.h"
#include "games/ghosthand.h"
#include "games/pzkit.h"
#include "shell.h"

#define BOX 0.965f                              /* a container, in the width of its place */
#define SHIP_UP 0.38f                           /* the wheelhouse over the ship's deck */
#define ROW_LEAST 0.72f                         /* the cards' row, in places: at least, at most */
#define ROW_MOST 1.5f
#define COLUMN 3.0f                             /* the cards beside the harbour */
#define CARD 2.32f                              /* a card's width, in its height */
#define GAP 0.14f
#define LIFT 0.30f                              /* a container chosen hangs so high */

#define MOVE_MS 430                             /* a container on its way; the device's */
#define BOT_MS 620
#define FILL_MS 1250                            /* an order filled: its three in gold, its card */
#define SAIL_MS 900                             /* a ship leaving, another one coming */
#define DROP_MS 150                             /* and its colours back in the yard, one by one */
#define FALL_MS 260
#define SHOW_MS 5400                            /* the glove that shows a first load, again and again */
#define STIR_MS 340                             /* the containers that can be lifted stir, one stack after the other */
#define STIR_GAP 55

static cy_game G;
static struct { float x, y, c, bc; int fr, W, H; } B;     /* the harbour inside its frame; a place, a container */
static struct { box b; int column; float w, h; } side[2]; /* the cards: 0 the bottom player's, 1 the top one's */
static uint32_t made;
static SDL_Texture *t_board, *t_box[CY_COLOURS], *t_ship, *t_crane, *t_flag, *t_hook, *t_mini, *t_coin[2];
static struct { int order, w, h; SDL_Texture *t; } cards[14];
static int next_card;
static ghost_hand hint = {.key = "containeryard/load"};
static Uint32 stir;                             /* since when they stir (0: no) */
static int chosen = -1, peek = -1;              /* the stack whose container hangs; the player looking at their cards */
static struct { int on, was, drag; float x0, y0, x, y; } hold;
static struct { int on, bot; Uint32 t0; float x, y; cy_news news; } anim;   /* the last move, played before our eyes */

/* ---- the game ---------------------------------------------------------------------------------------------------- */
static void calm(void)
{
    anim.on = 0;
    stir = 0;
    hold.on = 0;
    chosen = peek = -1;
}

static void start(int variant)
{
    cy_new(&G, variant, (uint32_t)ui_random(1 << 30));
    calm();
}

static int status(void)
{
    int r = cy_result(cy_now(&G));
    return r < 0 ? GS_PLAY : r == 2 ? GS_DRAW : gs_win(r);
}

static int turn(void) { return cy_now(&G)->side; }

static int undo(void)
{
    if (!cy_undo(&G)) return 0;
    calm();
    return 1;
}

static int script(const char *s)
{
    int ok = cy_script(&G, s);
    calm();
    return ok;
}

static int history(int i, char *move, int cap)
{
    if (move && cap >= 4 && i >= 0 && i < G.ply) cy_write(G.move[i], move);
    return G.ply;
}

static int bot_at(int player) { return ui_bot_seats() >> player & 1; }

/* a player's cards lie open: nobody to hide them from, or the game is over, or they look */
static int open_cards(int player)
{
    int bots = bot_at(0) + bot_at(1);
    if (status() != GS_PLAY || bots == 2 || peek == player) return 1;
    return bots == 1 && !bot_at(player);
}

/* ---- the last move's time ---------------------------------------------------------------------------------------- */
static int move_ms(void) { return anim.bot ? BOT_MS : MOVE_MS; }
static int fill_ms(void) { return anim.news.ship >= 0 ? FILL_MS : 0; }
static int sail_ms(void) { return anim.news.sails >= 0 ? SAIL_MS + CY_HOLD * DROP_MS + FALL_MS : 0; }
static int moving(void)
{
    return anim.on && G.ply && (Sint32)(ui_ms() - anim.t0) < move_ms() + fill_ms() + sail_ms();
}
static int busy(void) { return moving(); }

static void anim_start(int bot, float x, float y)   /* the move just played, its container from (x, y); its sounds */
{
    cy_pos p = G.pos[G.ply - 1];
    cy_make(&p, G.move[G.ply - 1], &anim.news);
    anim.on = 1;
    anim.bot = bot;
    anim.t0 = ui_ms();
    anim.x = x;
    anim.y = y;
    int at = move_ms();
    if (bot) cya_sound(CYA_SND_LIFT, 0.5f, 1, 0);
    cya_sound(CYA_SND_LAND, 0.8f, cy_loads(G.move[G.ply - 1]) ? 1.12f : 0.95f, at - 20);
    if (anim.news.ship >= 0)                    /* an order filled: a bell; the device's, against a person: a toll, falling */
        cya_sound(bot_at(anim.news.player) && !bot_at(!anim.news.player) ? CYA_SND_TOLL : CYA_SND_BELL, 0.8f, 1, at + 120);
    if (anim.news.sails >= 0) {
        at += fill_ms();
        cya_sound(CYA_SND_HORN, 0.8f, 1, at);
        for (int i = 0; i < CY_HOLD; i++) cya_sound(CYA_SND_LAND, 0.45f, 0.9f + 0.05f * i, at + SAIL_MS + i * DROP_MS + FALL_MS - 20);
    }
}

/* ---- where things are -------------------------------------------------------------------------------------------- */
static void stack_spot(int s, int level, float *x, float *y)   /* a container's top left corner in the yard */
{
    *x = B.x + ((CYA_W - CY_STACKS) / 2 + s) * B.c + (B.c - B.bc) / 2;
    *y = B.y + (CYA_H - 0.13f) * B.c - (level * CYA_FRONT + CYA_FRONT + CYA_ROOF) * B.bc;
}

static float lane_deck(int s) { return B.y + (s * CYA_LANE + 0.46f) * B.c; }   /* the ship's deck: its top edge */
static float ship_x(void) { return B.x + (CYA_W - CYA_SHIP_W) / 2 * B.c; }

static void ship_spot(int s, int place, float *x, float *y)
{
    *x = ship_x() + (CYA_AFT + place) * B.c + (B.c - B.bc) / 2;
    *y = lane_deck(s) + CYA_DECK * B.c - 0.02f * B.c - (CYA_FRONT + CYA_ROOF) * B.bc;
}

static void to_spot(const cy_pos *p, int to, float *x, float *y)   /* where a container set down there would lie */
{
    if (to >= CY_SHIP) ship_spot(to - CY_SHIP, p->load[to - CY_SHIP], x, y);
    else stack_spot(to, p->n[to], x, y);
}

static void hang_spot(int s, float *x, float *y)   /* the chosen container on the crane */
{
    stack_spot(s, cy_now(&G)->n[s] - 1, x, y);
    *y -= LIFT * B.c;
}

static int hit(float x, float y)                /* what is under the finger: a stack, CY_SHIP + a ship; -1 */
{
    float u = (x - B.x) / B.c, v = (y - B.y) / B.c;
    if (u < -0.15f || u > CYA_W + 0.15f || v < -0.15f || v > CYA_H + 0.15f) return -1;
    if (v < CYA_SEA) return CY_SHIP + (int)clampf(v / CYA_LANE, 0, CY_SHIPS - 1);
    if (v < CYA_SEA + 0.5f * CYA_QUAY) return -1;
    return (int)clampf(u - (CYA_W - CY_STACKS) / 2, 0, CY_STACKS - 1);
}

/* the cards by a player's side: card i's centre; the orders filled: slot i's centre and size; the eye */
static int side_of(int player) { return player != ui_bottom(); }

static void card_at(int player, int i, float *x, float *y)
{
    int k = side_of(player);
    float g = GAP * B.c;
    if (side[k].column) {
        *x = side[k].b.x + side[k].w / 2;
        *y = side[k].b.y + side[k].h / 2 + i * (side[k].h + g);
    } else {
        *x = side[k].b.x + side[k].w / 2 + i * (side[k].w + g);
        *y = side[k].b.y + side[k].h / 2;
    }
}

static box rest_of(int k)                       /* the room beside the two cards (under them in a column) */
{
    box b = side[k].b;
    float g = GAP * B.c;
    if (side[k].column) {
        float d = 2 * (side[k].h + g);
        return (box){b.x, b.y + d, side[k].w, b.h - d};
    }
    float d = 2 * (side[k].w + g);
    return (box){b.x + d, b.y, b.w - d, b.h};
}

static int people(void) { return !bot_at(0) && !bot_at(1); }

static float eye_at(int player, float *x, float *y)   /* its size */
{
    box r = rest_of(side_of(player));
    float d = fminf(0.92f * r.h, fminf(0.36f * r.w, 1.1f * B.c));
    *x = r.x + r.w - d / 2;
    *y = r.y + r.h / 2;
    return d;
}

static void slot_at(int player, int i, float *x, float *y, float *h)
{
    int k = side_of(player), n = cy_shift_of(cy_now(&G)->variant)->wins, cols = 1;
    box r = rest_of(k);
    float g = 0.05f * B.c, best = 0;
    if (people()) {
        float ex, ey, d = eye_at(player, &ex, &ey);
        r.w -= d + 2 * g;
    }
    for (int c = 1; c <= n; c++) {              /* as big as they go */
        int rows = (n + c - 1) / c;
        float s = fminf((r.h - (rows - 1) * g) / rows, (r.w - (c - 1) * g) / c / CARD);
        if (s > best) { best = s; cols = c; }
    }
    best = fminf(best, 0.8f * side[k].h);
    int rows = (n + cols - 1) / cols;
    float w = CARD * best, tw = cols * w + (cols - 1) * g, th = rows * best + (rows - 1) * g;
    float x0 = side[k].column ? r.x : r.x + (r.w - tw) / 2, y0 = r.y + (r.h - th) / 2;
    *x = x0 + w / 2 + i % cols * (w + g);
    *y = y0 + best / 2 + i / cols * (best + g);
    *h = best;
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

static void make_pictures(void)
{
    uint32_t key = (uint32_t)B.c * 4096u + (uint32_t)(ui.unit * 4) + 1;
    if (key == made && t_board) return;
    made = key;
    uint8_t *o = ui_buf(B.W, B.H);
    cya_board(o, B.W, B.H, B.fr, B.c);
    tex(&t_board, B.W, B.H, o);
    int w = (int)ceilf(B.bc), h = (int)ceilf((CYA_FRONT + CYA_ROOF) * B.bc);
    for (int k = 0; k < CY_COLOURS; k++) {
        o = clear(w, h);
        cya_box(o, w, h, 0, 0, B.bc, k);
        tex(&t_box[k], w, h, o);
    }
    w = (int)ceilf(CYA_SHIP_W * B.c);
    h = (int)ceilf((SHIP_UP + CYA_SHIP_H) * B.c);
    o = clear(w, h);
    cya_ship(o, w, h, 0, SHIP_UP * B.c, B.c);
    tex(&t_ship, w, h, o);
    w = (int)B.bc;
    h = (int)(0.8f * B.c);
    o = clear(w, h);
    cya_crane(o, w, h);
    tex(&t_crane, w, h, o);
    int d = (int)(0.42f * B.c);
    o = clear(d, d);
    cya_flag(o, d);
    tex(&t_flag, d, d, o);
    d = (int)fmaxf(8, 0.8f * ui.unit);
    static const uint8_t WHITE[3] = {255, 255, 255};
    o = clear(d, d);
    cya_hook(o, d, WHITE, 1);
    tex(&t_hook, d, d, o);
    o = clear(d, d);
    cya_mini_ship(d, o);
    tex(&t_mini, d, d, o);
    d = (int)fmaxf(6, 0.21f * B.c);
    for (int i = 0; i < 2; i++) {
        o = clear(d, d);
        art_counter(0, i, d, o);
        tex(&t_coin[i], d, d, o);
    }
}

static SDL_Texture *card(int order, float w, float h)   /* an order's card at this size, kept */
{
    int iw = (int)w, ih = (int)h;
    if (iw < 4 || ih < 2) return NULL;
    const int N = (int)(sizeof cards / sizeof cards[0]);
    for (int i = 0; i < N; i++)
        if (cards[i].t && cards[i].order == order && cards[i].w == iw && cards[i].h == ih) return cards[i].t;
    int i = next_card++ % N;
    uint8_t *o = clear(iw, ih);
    cya_card(o, iw, ih, order);
    tex(&cards[i].t, iw, ih, o);
    cards[i].order = order;
    cards[i].w = iw;
    cards[i].h = ih;
    return cards[i].t;
}

static void layout(box b)
{
    float w = CYA_W + 2 * CYA_FRAME, h = CYA_H + 2 * CYA_FRAME, rows = 2 * (ROW_LEAST + GAP);
    float up = fminf(b.w / w, b.h / (h + rows)), lie = fminf(b.h / h, b.w / (w + 2 * GAP + COLUMN));
    int beside = lie > up;
    B.c = floorf(fmaxf(12, beside ? lie : up));
    B.bc = BOX * B.c;
    B.fr = (int)(CYA_FRAME * B.c);
    B.W = (int)(CYA_W * B.c) + 2 * B.fr;
    B.H = (int)(CYA_H * B.c) + 2 * B.fr;
    float g = GAP * B.c, bx, by;
    if (beside) {
        float cw = fminf(COLUMN * B.c, b.w - B.W - 2 * g), ch = 3.12f * B.c;
        bx = floorf(b.x + (b.w - B.W - 2 * g - cw) / 2);
        by = floorf(b.y + (b.h - B.H) / 2);
        for (int k = 0; k < 2; k++) {
            side[k].column = 1;
            side[k].w = cw;
            side[k].h = fminf(cw / CARD, (ch - 2 * g) * 0.355f);
            side[k].w = fminf(cw, CARD * side[k].h);
            side[k].b = (box){bx + B.W + 2 * g, k ? by : by + B.H - ch, cw, ch};
        }
        ui_board_used(bx, by, B.W + 2 * g + cw, (float)B.H);
    } else {
        float rh = clampf((b.h - B.H) / 2 - g, 0, ROW_MOST * B.c);
        rh = floorf(fminf(rh, 0.335f * B.W / CARD));
        bx = floorf(b.x + (b.w - B.W) / 2);
        by = floorf(b.y + (b.h - B.H) / 2);
        for (int k = 0; k < 2; k++) {
            side[k].column = 0;
            side[k].h = rh;
            side[k].w = CARD * rh;
            side[k].b = (box){bx, k ? by - g - rh : by + B.H + g, (float)B.W, rh};
        }
        ui_board_used(bx, by - g - rh, (float)B.W, B.H + 2 * (g + rh));
    }
    B.x = bx + B.fr;
    B.y = by + B.fr;
    make_pictures();
}

/* ---- the harbour on the screen ----------------------------------------------------------------------------------- */
static void put_box(int colour, float x, float y, float a)
{
    int w, h;
    SDL_QueryTexture(t_box[colour], NULL, NULL, &w, &h);
    SDL_SetTextureAlphaMod(t_box[colour], (Uint8)(255 * clampf(a, 0, 1)));
    ui_put(t_box[colour], x, y, (float)w, (float)h);
    SDL_SetTextureAlphaMod(t_box[colour], 255);
}

static void put_crane(float x, float y)         /* over a container whose top left corner is there */
{
    int w, h;
    SDL_QueryTexture(t_crane, NULL, NULL, &w, &h);
    ui_put(t_crane, x + (B.bc - w) / 2, y + 0.6f * CYA_ROOF * B.bc - h, (float)w, (float)h);
}

static void frame(float x, float y, float w, float h, float t, pzk_rgba c)
{
    pzk_line(x, y, x + w, y, t, 0, c, 0);
    pzk_line(x, y + h, x + w, y + h, t, 0, c, 0);
    pzk_line(x, y, x, y + h, t, 0, c, 0);
    pzk_line(x + w, y, x + w, y + h, t, 0, c, 0);
}

static void draw_ship(int s, const uint8_t *load, const uint8_t *by, int n, float dx)
{
    int w, h;
    float x, y;
    SDL_QueryTexture(t_ship, NULL, NULL, &w, &h);
    ui_put(t_ship, ship_x() + dx, lane_deck(s) - SHIP_UP * B.c, (float)w, (float)h);
    for (int i = 0; i < n; i++) {
        ship_spot(s, i, &x, &y);
        put_box(load[i], x + dx, y, 1);
        float d = 0.2f * B.c;
        ui_put_c(t_coin[by[i]], x + dx + B.bc / 2, lane_deck(s) + (CYA_DECK + 0.155f) * B.c, d, d);
    }
    if (n == CY_HOLD - 1 && dx == 0) {          /* one more and it sails */
        float d = 0.36f * B.c;
        ui_put(t_flag, ship_x() + 0.34f * B.c, lane_deck(s) - 0.44f * B.c, d, d);
    }
}

/* the colours a player's orders want next on the ships: small ones on the empty places */
static void draw_wants(const cy_pos *p, int player)
{
    for (int s = 0; s < CY_SHIPS; s++) {
        int seen = 0;
        for (int i = 0; i < CY_ORDERS; i++) {
            int o = p->order[player][i], k = o == CY_NONE ? 0 : cy_run(p, s, o);
            if (!k || k >= CY_ROW || CY_HOLD - p->load[s] < CY_ROW - k) continue;
            for (int j = k; j < CY_ROW; j++) {
                float x, y, z = 0.46f * B.bc, h = (CYA_FRONT + CYA_ROOF) * z;
                ship_spot(s, p->load[s] + j - k, &x, &y);
                x += B.bc / 2 - z / 2 + (seen ? 0.24f : 0) * B.bc;
                y += (CYA_FRONT + CYA_ROOF) * B.bc - h - 0.05f * B.c;
                SDL_Texture *t = t_box[cy_colour(o, j)];
                SDL_SetTextureAlphaMod(t, (Uint8)(j == k ? 235 : 120));
                ui_put(t, x, y - (seen ? 0.12f : 0) * B.c, z, h);
                SDL_SetTextureAlphaMod(t, 255);
            }
            seen++;
        }
    }
}

/* the load that made q out of p on ship s: it began an order of that player's there, or went on with one, and there is
 * room for the rest (a ship that has just sailed: it filled one, or it helped nobody) */
static int helps(const cy_pos *p, const cy_pos *q, int s, int player)
{
    if (q->won[player] > p->won[player]) return 1;
    for (int i = 0; i < CY_ORDERS && q->load[s]; i++) {
        int o = p->order[player][i], k = o == CY_NONE ? 0 : cy_run(q, s, o);
        if (k && CY_HOLD - q->load[s] >= CY_ROW - k) return 1;
    }
    return 0;
}

static float hop_y(float y0, float y1, float f, float over)   /* up, across, down */
{
    float top = fminf(y0, y1) - over;
    if (f < 0.35f) return y0 + (top - y0) * ui_ease(f / 0.35f);
    if (f < 0.65f) return top;
    return top + (y1 - top) * ui_ease((f - 0.65f) / 0.35f);
}

/* a card lying by a player's side: open or not; the first `lit` of its three already in a row on a ship */
static void put_card(int order, float x, float y, float w, float h, int lit, float turn_)
{
    float sx = fabsf(cosf(ART_PI * clampf(turn_, 0, 1)));   /* turning over */
    SDL_Texture *t = card(turn_ < 0.5f ? CY_NONE : order, w, h);
    if (!t || order < 0) return;
    ui_shadow_flat(x, y, w * sx, h, 0.8f);
    ui_put_c(t, x, y, (float)(int)w * fmaxf(0.02f, sx), (float)(int)h);
    if (turn_ < 1 || !lit) return;
    float c = fminf((w - 0.36f * h) / 3, 0.78f * h / (CYA_FRONT + CYA_ROOF)), x0 = x - 1.5f * c - 0.05f * h;
    for (int i = 0; i < lit; i++)               /* a gold lamp under each */
        pzk_dot(x0 + (i + 0.5f) * c, y + h / 2 - 0.13f * h, 0.15f * h, 0, (pzk_rgba){255, 206, 70, 255}, 0);
}

static void draw_side(const cy_pos *p, int player, int filled, int gone)   /* gone: the card in hand on its way (-1) */
{
    int k = side_of(player), up = open_cards(player), wins = cy_shift_of(p->variant)->wins;
    float x, y, h;
    for (int i = 0; i < CY_ORDERS; i++) {
        if (i == gone || p->order[player][i] == CY_NONE) continue;
        int o = p->order[player][i], lit = 0;
        if (up)
            for (int s = 0; s < CY_SHIPS; s++) {
                int r = cy_run(p, s, o);
                if (r > lit && r < CY_ROW && CY_HOLD - p->load[s] >= CY_ROW - r) lit = r;
            }
        card_at(player, i, &x, &y);
        put_card(o, x, y, side[k].w, side[k].h, lit, up ? 1 : 0);
    }
    for (int i = 0; i < wins; i++) {            /* the orders filled, and the places still empty */
        slot_at(player, i, &x, &y, &h);
        float w = CARD * h;
        if (i < filled) {
            SDL_Texture *t = card(p->filled[player][i] != CY_NONE ? p->filled[player][i] : 0, w, h);
            if (t) ui_put_c(t, x, y, (float)(int)w, (float)(int)h);
            continue;
        }
        const uint8_t *ink = ui_table_ink();
        ui_fill(x - w / 2, y - h / 2, w, h, 0, 0, 0, 40);
        frame(x - w / 2, y - h / 2, w, h, fmaxf(1, 0.02f * B.c), (pzk_rgba){ink[0], ink[1], ink[2], 90});
    }
    if (people() && status() == GS_PLAY) {
        float d = eye_at(player, &x, &y);
        ui_button(x, y, d, ICON_EYE, peek == player ? UI_ON : 0);
    }
}

/* ---- the hand that shows how ------------------------------------------------------------------------------------- */
/* a load that goes on with an order lying open, as far as it can (*slot: which one, *run: how much of it then); no
 * order open, or none that can begin: just a load (*slot -1) */
static int show_move(int *slot, int *run)
{
    const cy_pos *p = cy_now(&G);
    int me = p->side, best = -1;
    *slot = -1;
    *run = 0;
    for (int s = CY_SHIPS - 1; s >= 0; s--)
        for (int f = 0; f < CY_STACKS; f++) {
            int m = cy_move(f, CY_SHIP + s);
            if (!cy_can(p, m)) continue;
            if (best < 0) best = m;
            if (!open_cards(me) || p->load[s] + 1 >= CY_HOLD) continue;
            cy_pos q = *p;                      /* the container alone: no order drawn, nobody's turn over */
            q.ship[s][q.load[s]++] = p->box[f][p->n[f] - 1];
            for (int i = 0; i < CY_ORDERS; i++) {
                int k = p->order[me][i] == CY_NONE ? 0 : cy_run(&q, s, p->order[me][i]);
                if (k <= *run || CY_HOLD - q.load[s] < CY_ROW - k) continue;
                *run = k;
                *slot = i;
                best = m;
            }
        }
    return best;
}

/* the glove lifts a container onto a ship; the rest of the order follows, pale; it is the card's, in gold with it */
static void show_how(int ms)
{
    int slot, run, m = show_move(&slot, &run), me = turn();
    if (m < 0) return;
    ms %= SHOW_MS;
    const cy_pos *p = cy_now(&G);
    int from = cy_from(m), s = cy_to(m) - CY_SHIP, colour = p->box[from][p->n[from] - 1];
    float x0, y0, x1, y1, h = (CYA_FRONT + CYA_ROOF) * B.bc, deg = ui_upside(me) ? 180 : 0, size = 1.15f * B.c;
    stack_spot(from, p->n[from] - 1, &x0, &y0);
    ship_spot(s, p->load[s], &x1, &y1);
    float go = gh_go(ms, 850, 1750), in = gh_go(ms, 0, 500), out = gh_go(ms, 2050, 2450), a = 1 - gh_go(ms, 4700, 5000);
    float down = gh_go(ms, 520, 640) * (1 - gh_go(ms, 1850, 1980)), e = deg != 0 ? -1.0f : 1.0f;
    float up = 0.25f * B.c * gh_go(ms, 640, 850) * (1 - gh_go(ms, 1600, 1750));
    float x = x0 + (x1 - x0) * go, y = y0 + (y1 - y0) * go - up, away = (1 - in + 0.7f * out) * size;
    if (ms >= 640) {
        put_box(colour, x, y, 0.92f * a);
        if (ms < 1750) put_crane(x, y);
    }
    if (slot >= 0) {
        int o = p->order[me][slot], first = p->load[s] + 1 - run;
        float cx, cy, w, glow = gh_go(ms, 2900, 3200) * a;
        for (int i = run; i < CY_ROW; i++) {    /* what is still to come */
            float f = gh_go(ms, 2150 + 300 * (i - run), 2400 + 300 * (i - run));
            ship_spot(s, first + i, &cx, &cy);
            if (f > 0) put_box(cy_colour(o, i), cx, cy - 0.3f * B.c * (1 - f), 0.6f * f * a);
        }
        pzk_rgba gold = {255, 208, 74, (Uint8)(255 * glow)};
        float t = fmaxf(2, 0.06f * B.c);
        ship_spot(s, first, &cx, &cy);
        if (glow > 0) frame(cx - 0.02f * B.c, cy - 0.02f * B.c, 3 * B.c, h + 0.04f * B.c, t, gold);
        card_at(me, slot, &cx, &cy);
        w = side[side_of(me)].w + 1.5f * t;
        h = side[side_of(me)].h + 1.5f * t;
        gold.a = (Uint8)(255 * a * fmaxf(glow, in * (1 - gh_go(ms, 640, 850))));   /* the card first: that is wanted */
        if (gold.a) frame(cx - w / 2, cy - h / 2, w, h, 1.3f * t, gold);
    }
    gh_draw(x + B.bc / 2 + e * 0.4f * away, y + 0.6f * h + e * away, size, down, in * (1 - out), deg);
}

static void draw(void)
{
    const cy_pos *now = cy_now(&G), *was = G.ply ? now - 1 : now;
    int live = !moving();
    if (live) anim.on = 0;
    else ui_animate();
    int el = anim.on ? (int)(ui_ms() - anim.t0) : 0, m = G.ply ? G.move[G.ply - 1] : 0;
    int landed = !anim.on || el >= move_ms(), told = !anim.on || el >= move_ms() + fill_ms();
    int away = anim.on ? el - move_ms() - fill_ms() : 0;   /* since the ship began to leave */
    float x, y, x1, y1;
    cy_pos v = told ? *now : *was;              /* the harbour as it stands at this instant */
    if (!told) {                                /* the container off its stack; then where it lands */
        int f = cy_from(m), t = cy_to(m), c = v.box[f][--v.n[f]];
        if (landed && t < CY_STACKS) v.box[t][v.n[t]++] = (uint8_t)c;
        else if (landed) {
            v.by[t - CY_SHIP][v.load[t - CY_SHIP]] = was->side;
            v.ship[t - CY_SHIP][v.load[t - CY_SHIP]++] = (uint8_t)c;
        }
    }
    int sails = anim.on && told ? anim.news.sails : -1, drops = CY_HOLD;
    if (sails >= 0) {                           /* the colours still to come */
        drops = (int)clampf((float)(away - SAIL_MS - FALL_MS) / DROP_MS + 1, 0, CY_HOLD);
        for (int i = CY_HOLD - 1; i >= drops; i--) v.n[anim.news.to[i]]--;
    }

    ui_shadow_flat(B.x - B.fr + B.W / 2.0f, B.y - B.fr + B.H / 2.0f, (float)B.W, (float)B.H, 0.9f);
    ui_put(t_board, B.x - B.fr, B.y - B.fr, (float)B.W, (float)B.H);
    {   /* on the quay: the ships still to sail */
        int left = cy_shift_of(now->variant)->ships - (told ? now->sailed : was->sailed);
        float q = B.y + (CYA_SEA + 0.57f * CYA_QUAY) * B.c, d = 0.42f * B.c, nh = 0.23f * B.c;
        float cx = B.x + (CYA_W - 0.75f) * B.c;
        pzk_line(cx - 0.47f * B.c, q, cx + 0.42f * B.c, q, 0.27f * B.c, 0, (pzk_rgba){34, 44, 62, 235}, 0);
        ui_put_c(t_mini, cx - 0.24f * B.c, q - 0.02f * B.c, d, d);
        ui_number_rot(cx + 0.2f * B.c, q, nh, left, 1, ui.f2f && ui_upside(turn()) ? 180 : 0);
    }

    SDL_Rect clip = {(int)B.x, (int)B.y, B.W - 2 * B.fr, B.H - 2 * B.fr};
    SDL_RenderSetClipRect(ui.r, &clip);
    for (int s = 0; s < CY_SHIPS; s++) {
        if (s != sails) { draw_ship(s, v.ship[s], v.by[s], v.load[s], 0); continue; }
        float f = clampf(away / (float)SAIL_MS, 0, 1), go = f * f * 1.15f * CYA_SHIP_W * B.c;
        uint8_t load[CY_HOLD], by[CY_HOLD];
        memcpy(load, was->ship[s], sizeof load);
        memcpy(by, was->by[s], sizeof by);
        load[CY_HOLD - 1] = was->box[cy_from(m)][was->n[cy_from(m)] - 1];
        by[CY_HOLD - 1] = was->side;
        if (f < 1) draw_ship(s, load, by, CY_HOLD, go);
        float in = clampf((f - 0.35f) / 0.65f, 0, 1);
        if (in > 0) draw_ship(s, NULL, NULL, 0, -(1 - ui_ease(in)) * 1.05f * CYA_SHIP_W * B.c);
    }
    SDL_RenderSetClipRect(ui.r, NULL);

    int mine = live && status() == GS_PLAY && !bot_at(turn());
    int whose = peek >= 0 ? peek : people() || status() != GS_PLAY ? -1 : bot_at(0) ? 1 : 0;
    if (whose >= 0 && bot_at(whose)) whose = -1;
    if (whose >= 0 && told && sails < 0) draw_wants(&v, whose);

    int lifted = mine ? chosen : -1;
    if (stir && ui_ms() - stir > STIR_MS + CY_STACKS * STIR_GAP) stir = 0;
    if (stir) ui_animate();
    for (int s = 0; s < CY_STACKS; s++)
        for (int i = 0; i < v.n[s] - (s == lifted); i++) {
            int st = stir && mine && i == v.n[s] - 1 ? (int)(ui_ms() - stir) - STIR_GAP * s : -1;
            stack_spot(s, i, &x, &y);
            if (st >= 0 && st < STIR_MS) y -= 0.26f * B.c * sinf(ART_PI * st / STIR_MS);
            put_box(v.box[s][i], x, y, 1);
        }
    for (int i = 0; sails >= 0 && i < CY_HOLD; i++) {   /* coming down from the sky */
        float f = (away - SAIL_MS - i * DROP_MS) / (float)FALL_MS;
        if (f <= 0 || f >= 1) continue;
        int s = anim.news.to[i], level = now->n[s] - 1;
        for (int j = i + 1; j < CY_HOLD; j++) level -= anim.news.to[j] == s;
        stack_spot(s, level, &x, &y);
        put_box(now->box[s][level], x, y - (1 - f * f) * 1.6f * B.c, fminf(1, 3 * f));
    }

    if (live && G.ply && lifted < 0 && status() == GS_PLAY) {   /* the last move: round its container
                                                                 * (over it the wash would change its colour) */
        int t = cy_to(m), n = t < CY_STACKS ? now->n[t] : now->load[t - CY_SHIP];
        if (n && (t < CY_STACKS || was->load[t - CY_SHIP] + 1 == n)) {
            if (t < CY_STACKS) stack_spot(t, n - 1, &x, &y);
            else ship_spot(t - CY_SHIP, n - 1, &x, &y);
            float q = floorf(fmaxf(3, 0.13f * B.c)), h = (CYA_FRONT + CYA_ROOF) * B.bc;
            ui_mark_last(x - q, y - q, B.bc + 2 * q, q);
            ui_mark_last(x - q, y + h, B.bc + 2 * q, q);
            ui_mark_last(x - q, y, q, h);
            ui_mark_last(x + B.bc, y, q, h);
        }
    }
    if (lifted >= 0) {                          /* where it can go */
        for (int t = 0; t < CY_SHIP + CY_SHIPS; t++) {
            if (!cy_can(now, cy_move(lifted, t))) continue;
            to_spot(now, t, &x, &y);
            float h = (CYA_FRONT + CYA_ROOF) * B.bc;
            cy_pos q = *now;
            cy_news w;
            cy_make(&q, cy_move(lifted, t), &w);
            if (whose >= 0 && w.ship >= 0 && w.player == whose) ui_mark_gold(x + B.bc / 2, y + h / 2, 1.5f * B.c);
            if (t >= CY_SHIP) {                 /* gold where it goes on with an order that lies open, pale elsewhere */
                int on = whose < 0 || helps(now, &q, t - CY_SHIP, whose);
                frame(x, y + 0.1f * h, B.bc, 0.9f * h, fmaxf(1.5f, (on ? 0.055f : 0.03f) * B.c),
                      on ? (pzk_rgba){255, 214, 90, 255} : (pzk_rgba){255, 246, 214, 170});
            }
            else ui_mark_dot(x + B.bc / 2, y + 0.68f * h, 0.34f * B.c);
        }
        if (hold.on && hold.drag) {
            x = hold.x - B.bc / 2;
            y = hold.y - 0.75f * B.c;
        } else hang_spot(lifted, &x, &y);
        put_box(now->box[lifted][now->n[lifted] - 1], x, y, 1);
        put_crane(x, y);
    }
    if (anim.on && !landed) {                   /* on its way, on the crane */
        float f = clampf(el / (float)move_ms(), 0, 1), g = ui_ease(clampf((f - 0.12f) / 0.76f, 0, 1));
        int from = cy_from(m);
        to_spot(was, cy_to(m), &x1, &y1);
        x = anim.x + (x1 - anim.x) * g;
        y = hop_y(anim.y, y1, f, 0.35f * B.c);
        put_box(was->box[from][was->n[from] - 1], x, y, 1);
        put_crane(x, y);
    }

    int gone = -1, got = -1, fl = anim.on ? el - move_ms() : 0;
    if (anim.on && anim.news.ship >= 0 && landed && !told) {
        gone = anim.news.slot;
        got = anim.news.player;
    }
    for (int q = 0; q < 2; q++) draw_side(&v, q, v.won[q], q == got ? gone : -1);
    if (got >= 0) {                             /* an order filled: its three in gold, its card shown, then laid down */
        float f = fl / (float)FILL_MS, glow = sinf(ART_PI * clampf(f * 1.05f, 0, 1)), sx, sy, sh;
        float h = (CYA_FRONT + CYA_ROOF) * B.bc;
        ship_spot(anim.news.ship, anim.news.place, &x, &y);
        for (int i = 0; i < CY_ROW; i++) {
            ui_mark_gold_a(x + B.bc / 2 + i * B.c, y + h / 2, 1.7f * B.c, 0.75f * glow);
            float up = clampf(f * 9 - i, 0, 1);
            put_box(cy_colour(anim.news.order, i), x + i * B.c, y - 0.1f * B.c * sinf(ART_PI * up), 1);
        }
        frame(x - 0.02f * B.c, y - 0.02f * B.c, 3 * B.c, h + 0.04f * B.c, fmaxf(2, 0.05f * B.c),
              (pzk_rgba){255, 208, 74, (Uint8)(255 * glow)});
        card_at(got, gone, &x, &y);
        slot_at(got, was->won[got], &sx, &sy, &sh);
        int k = side_of(got);
        float go = ui_ease(clampf((f - 0.62f) / 0.38f, 0, 1)), size = side[k].h * (1 + 0.18f * glow) * (1 - go) + sh * go;
        put_card(anim.news.order, x + (sx - x) * go, y + (sy - y) * go, CARD * size, size, 0,
                 open_cards(got) ? 1 : clampf(f * 4, 0, 1));
    }
    int show = gh_ms(&hint, mine && chosen < 0 && !hold.on && peek < 0 && !ui_over());
    if (show >= 0) show_how(show);
}

/* ---- the pointer ------------------------------------------------------------------------------------------------- */
static int play(int from, int to, int bot, float x, float y)
{
    if (!cy_play(&G, cy_move(from, to))) return 0;
    calm();
    if (!bot && to >= CY_SHIP) gh_learnt(&hint);
    anim_start(bot, x, y);
    return 1;
}

/* the bot's side (bots.h): the game, read-only; its move in the notation */
const cy_game *containeryard_live(void) { return &G; }

int containeryard_show(const char *move)
{
    const char *s = move;
    int m = cy_read(&s);
    float x, y;
    if (m < 0 || *s || !cy_can(cy_now(&G), m)) return 0;
    stack_spot(cy_from(m), cy_now(&G)->n[cy_from(m)] - 1, &x, &y);
    return play(cy_from(m), cy_to(m), 1, x, y);
}

static int hit_cards(float x, float y)          /* whose cards are there; -1 */
{
    for (int q = 0; q < 2; q++) {
        box b = side[side_of(q)].b;
        if (x >= b.x && x < b.x + b.w && y >= b.y - 0.1f * B.c && y < b.y + b.h + 0.1f * B.c) return q;
    }
    return -1;
}

static void lift(int s, float x, float y)
{
    chosen = s;
    hold.on = 1;
    hold.was = hold.drag = 0;
    hold.x0 = hold.x = x;
    hold.y0 = hold.y = y;
    cya_sound(CYA_SND_LIFT, 0.5f, 1, 0);
}

static void press(float x, float y)
{
    hold.on = 0;
    if (status() != GS_PLAY) return;
    int q = hit_cards(x, y);
    if (q >= 0) {                               /* a look at one's cards, at any time */
        if (people()) { peek = q; ui_sound(SND_TAP); }
        return;
    }
    if (moving()) return;
    const cy_pos *p = cy_now(&G);
    int t = hit(x, y);
    if (t < 0) { chosen = -1; return; }
    if (chosen >= 0 && t != chosen && cy_can(p, cy_move(chosen, t))) {
        float hx, hy;
        hang_spot(chosen, &hx, &hy);
        play(chosen, t, 0, hx, hy);
        return;
    }
    if (t >= CY_STACKS || !p->n[t]) {           /* no container chosen: from the stacks, first; nothing there */
        ui_sound(SND_DENY);
        stir = ui_ms();
        return;
    }
    if (t == chosen) {                          /* put back, unless it is dragged from here */
        hold.on = hold.was = 1;
        hold.drag = 0;
        hold.x0 = hold.x = x;
        hold.y0 = hold.y = y;
        return;
    }
    lift(t, x, y);
}

static void motion(float x, float y)
{
    if (!hold.on) return;
    hold.x = x;
    hold.y = y;
    if (hypotf(x - hold.x0, y - hold.y0) > 0.3f * B.c) hold.drag = 1;
}

static void release(float x, float y)
{
    peek = -1;
    if (!hold.on) return;
    motion(x, y);
    int drag = hold.drag, was = hold.was;
    hold.on = hold.drag = 0;
    if (chosen < 0) return;
    if (!drag) {
        if (was) { chosen = -1; ui_sound(SND_TAP); }
        return;
    }
    int t = hit(x, y - 0.4f * B.c);             /* where the container hangs, over the finger; else the finger itself */
    if (t < 0 || t == chosen || !cy_can(cy_now(&G), cy_move(chosen, t))) t = hit(x, y);
    if (t >= 0 && t != chosen && cy_can(cy_now(&G), cy_move(chosen, t))) {
        play(chosen, t, 0, x - B.bc / 2, y - 0.75f * B.c);
        return;
    }
    if (t != chosen) ui_sound(SND_DENY);
    chosen = -1;
}

/* ---- the shell's pictures ---------------------------------------------------------------------------------------- */
/* the crane moves left in this turn; a ship beside the last one when it must load */
static void bar(int player, box b)
{
    const cy_pos *p = cy_now(&G);
    if (status() != GS_PLAY || p->side != player || (moving() && p->left == 2)) return;
    float d = 0.8f * ui.unit, x = b.x + d / 2, y = b.y + b.h / 2;
    int all = p->turn ? 2 : 1;
    const uint8_t *ink = ui_table_ink();
    SDL_SetTextureColorMod(t_hook, ink[0], ink[1], ink[2]);
    SDL_SetTextureColorMod(t_mini, ink[0], ink[1], ink[2]);
    for (int i = 0; i < all; i++, x += 0.72f * d) {
        SDL_SetTextureAlphaMod(t_hook, i < all - p->left ? 70 : 255);
        ui_put_c(t_hook, x, y, d, d);
    }
    SDL_SetTextureAlphaMod(t_hook, 255);
    if (p->left == 1 && !p->loaded && x + 0.6f * d < b.x + b.w) ui_put_c(t_mini, x + 0.18f * d, y, 0.9f * d, 0.9f * d);
    SDL_SetTextureColorMod(t_mini, 255, 255, 255);
}

static void token(int player, int size, uint8_t *rgba) { cya_token(player, size, rgba); }

/* the menu's card: the harbour from close, a red, blue and yellow row just finished; the picker's: a ship under as many
 * orders as the shift asks for */
static void thumb(int variant, int size, uint8_t *rgba)
{
    static const uint8_t ROW[5] = {3, 0, 1, 2, 4}, YARD[6][4] = {{1, 4, 3, 0}, {2, 0, 4, 9}, {3, 1, 0, 2}, {4, 2, 3, 9},
                                                                 {0, 3, 1, 4}, {2, 1, 9, 9}};
    int menu = variant < 0, f = (int)fmaxf(2, 0.045f * size), S = size - 2 * f;
    uint8_t *in = malloc((size_t)S * S * 4), *o = malloc((size_t)size * size * 4);
    if (in && o) {
        art_plank(S, S, f, o);
        float c = S / (menu ? 4.15f : 5.6f), x0 = menu ? -1.3f * c : -0.62f * c, lane = menu ? 0.5f * c : 0.55f * c;
        memset(in, 0, (size_t)S * S * 4);
        cya_harbour(in, S, S, x0 - 0.1f * c, (menu ? 1.62f : 1.9f) * c - CYA_SEA * c, c);
        if (!menu)                              /* the water all the way down */
            for (int y = (int)(1.7f * c); y < S; y++)
                memcpy(in + 4 * (size_t)S * y, in + 4 * (size_t)S * (y % (int)(1.6f * c)), (size_t)S * 4);
        cya_ship(in, S, S, x0, lane, c);
        int n = menu ? 4 : 5;
        for (int i = 0; i < n; i++) {
            float x = x0 + (CYA_AFT + i + 0.02f) * c, y = lane + (CYA_DECK - 0.02f) * c - (CYA_FRONT + CYA_ROOF) * BOX * c;
            int k = variant == 2 && i == 4 ? 5 : ROW[i];
            cya_box(in, S, S, x, y, BOX * c, k);
        }
        if (menu) {
            static const uint8_t GOLD[3] = {255, 210, 76};
            float x = x0 + (CYA_AFT + 1) * c, y = lane + (CYA_DECK - 0.02f) * c, h = (CYA_FRONT + CYA_ROOF) * BOX * c, t = 0.035f * c;
            pzk_stroke(in, S, S, x, y, x + 3 * c, y, t, GOLD, 1);
            pzk_stroke(in, S, S, x, y - h, x + 3 * c, y - h, t, GOLD, 1);
            pzk_stroke(in, S, S, x, y, x, y - h, t, GOLD, 1);
            pzk_stroke(in, S, S, x + 3 * c, y, x + 3 * c, y - h, t, GOLD, 1);
            for (int s = 0; s < 6; s++)
                for (int i = 0; i < 4 && YARD[s][i] < 9; i++)
                    cya_box(in, S, S, x0 + (0.32f + s) * c, S - 0.02f * c - (i * CYA_FRONT + CYA_FRONT + CYA_ROOF - 0.15f) * BOX * c,
                            BOX * c, YARD[s][i]);
        } else {
            int wins = cy_shift_of(variant)->wins;
            static const int ORDER[3] = {0 + 6 * 1 + 36 * 2, 3 + 6 * 4 + 36 * 0, 1 + 6 * 3 + 36 * 4};
            float h = S * (wins == 2 ? 0.25f : 0.2f), w = CARD * h, top = 1.42f * c, g = (S - top - wins * h) / (wins + 0.6f);
            uint8_t *k = malloc((size_t)((int)w + 1) * ((int)h + 1) * 4);
            for (int i = 0; k && i < wins; i++) {
                int q = variant == 2 && i == 1 ? 5 + 6 * 0 + 36 * 3 : variant == 2 && i == 2 ? 1 + 6 * 5 + 36 * 4 : ORDER[i];
                cya_card(k, (int)w, (int)h, q);
                art_blend(in, S, S, k, (int)w, (int)h, (int)((S - w) / 2), (int)(top + 0.55f * g + i * (h + g)));
            }
            free(k);
        }
        art_blend(o, size, size, in, S, S, f, f);
        memcpy(rgba, o, (size_t)size * size * 4);
    }
    free(in);
    free(o);
}

static const game containeryard_game = {
    .id = "containeryard", .order = 89, .variants = CY_VARIANTS, .variant_first = 1, .fill = 1,
    .thumb = thumb, .token = token, .start = start, .layout = layout, .draw = draw,
    .press = press, .motion = motion, .release = release, .undo = undo, .turn = turn, .status = status,
    .bar = bar, .script = script, .busy = busy, .history = history,
};
REGISTER_GAME(containeryard_game)
