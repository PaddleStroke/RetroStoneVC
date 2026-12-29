/*
 * Petri Duel (id petriduel) in RetroStone Board: two colonies in one glass dish (the rules and the notation:
 * petriduel_rules.c, petriduel.h; the pictures and sounds: petriduel_art.c).
 * Player 0's cells are teal with one eye, player 1's rose and hairy with two; those of a colour that touch grow into one
 * soft body. The beads round the dish count each colony along its own side, up to the gold one: the goal.
 * A tap on a free place (or a finger slid over the dish) shows the whole step the cell there would bring, and it stays:
 * the cells that would be born seen through, those that would die pale with crossed eyes, the beads won or lost, the
 * count in the bars, short lines to the neighbours that bring it about; the rival's gold bead glows red when that turn would let them win with their next one. A second
 * tap on the same place plays it; a tap off the dish, or on a cell, takes it back.
 * Then the drop falls in and the step runs outwards from it: cells burst, and new ones bud from their neighbours. After
 * a bot's drop the dish waits a moment, with the same picture of what is coming and why as a person sees before a turn.
 * Before a person's first cell ever, a glove (ghosthand.h) taps a place where it would do good, sees, and taps again.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "games/petriduel.h"
#include "games/petriduel_art.h"
#include "games/ghosthand.h"
#include "games/pzkit.h"
#include "shell.h"

#define REACH 0.72f                             /* how far from a place a finger still finds it, in pitches */
#define DROP_MS 200                             /* the cell falls in */
#define WAVE_MS 38                              /* then the step reaches a place each pitch away so much later */
#define DIE_MS 300
#define WHY_MS 800                              /* after a bot's drop: what is coming, and why */
#define LESSON_MS 4300                          /* the glove, again and again */
#define AGAIN_MS 2700                           /* and on a place looked at: once more, and it is played */
#define BIRTH_MS 340
#define PARTY_MS 1500                           /* the winners hop */
#define SOON 20                                 /* the turns left show from here */

static petri_game G;
static struct { int on, bot, len, why; Uint32 t0; } anim;   /* the last turn's step */
static struct {                                 /* the place looked at (-1: none), what it would do */
    int c, down, was;                           /* down: the finger is on the dish; was: this place was already chosen */
    int n[2], won, risk;                        /* the counts after it; risk: the rival could win at once */
    petri_pos sown, next;
} look = {.c = -1};
static ghost_hand hint = {.key = "petriduel/sow"};
static petria_view V;
static float bx, by;
static int side_px, made_px, made_dish = -1, flag_px;
#define SIZES 3
static SDL_Texture *t_board, *t_pic[PETRIA_PICS][SIZES], *t_flag, *t_ring;
static int pic_px[PETRIA_PICS][SIZES];

/* ---- the position ------------------------------------------------------------------------------------------------ */
static void calm(void) { anim.on = look.down = 0; look.c = -1; }
static void start(int variant) { petri_new(&G, variant, ui_random(PETRI_STARTS)); calm(); }
static int status(void) { return petri_now(&G)->won < 0 ? GS_PLAY : gs_win(petri_now(&G)->won); }
static int turn(void) { return petri_now(&G)->side; }
static int moving(void) { return anim.on && G.ply && (Sint32)(ui_ms() - anim.t0) < anim.len; }
static int busy(void)
{
    return anim.on && G.ply && (Sint32)(ui_ms() - anim.t0) < anim.len + (status() != GS_PLAY ? 500 : 0);
}

static float apart(int a, int b)                /* two places, in pitches */
{
    float q = (float)(PETRI_Q(a) - PETRI_Q(b)), r = (float)(PETRI_R(a) - PETRI_R(b));
    return sqrtf(q * q + q * r + r * r);
}
static int wave(int c, int from) { return DROP_MS + anim.why + (int)(WAVE_MS * apart(c, from)); }

static int play(int c, int bot)
{
    if (!petri_play(&G, c)) return 0;
    const petri_pos *now = petri_now(&G), *was = now - 1;
    int born = 0, died = 0, n = 0;
    look.c = -1;
    look.down = 0;
    anim.on = 1;
    anim.bot = bot;
    anim.t0 = ui_ms();
    for (int i = 0; i < PETRI_CELLS; i++) n += i != c && was->c[i] != now->c[i];
    anim.why = bot && n ? WHY_MS : 0;
    anim.len = DROP_MS + anim.why + 60;
    petria_sound(PETRIA_SND_SOW, 1, was->side ? 0.86f : 1, 0);
    for (int i = 0; i < PETRI_CELLS; i++) {
        int a = i == c ? PETRI_P0 + was->side : was->c[i], b = now->c[i], t = wave(i, c);
        if (a == b) continue;
        if (b == PETRI_FREE) {
            if (died++ < 5) petria_sound(PETRIA_SND_FIZZ, 0.5f, 1.15f - 0.07f * died, t);
            t += DIE_MS;
        } else {
            if (born++ < 8) petria_sound(PETRIA_SND_POP, 0.75f, (b == PETRI_P0 ? 1 : 0.8f) * (0.9f + 0.09f * born), t + 90);
            t += BIRTH_MS + 60;
        }
        if (t > anim.len) anim.len = t;
    }
    return 1;
}

static int undo(void) { calm(); return petri_undo(&G); }
static int script(const char *s) { calm(); return petri_script(&G, s); }

static int history(int i, char *move, int cap)
{
    if (move && cap >= 5 && i >= 0 && i < G.ply) petri_name(petri_now(&G), G.move[i], move);
    return G.ply;
}

/* the bot's side (bots.h): the game, read-only; a move in the notation, played as a tap does */
const petri_game *petriduel_live(void) { return &G; }

int petriduel_show(const char *move)
{
    int len = 0, c = petri_place(petri_now(&G), move, &len);
    return c >= 0 && !move[len] && play(c, 1);
}

/* ---- the pictures ------------------------------------------------------------------------------------------------ */
static void tex(SDL_Texture **t, int w, int h, const uint8_t *o)
{
    ui_free(t);
    *t = ui_tex(w, h, o);
}

/* a board S x S: the bench in its frame, the dish on it (v filled in) */
static void paint_board(uint8_t *o, int S, int dish, petria_view *v)
{
    int f = (int)fmaxf(2, 0.022f * S);
    art_plank(S - 2 * f, S - 2 * f, f, o);
    petria_fit(v, dish, S / 2.0f, S / 2.0f, 0.488f * (S - 2 * f));
    petria_dish(o, S, S, v);
}

static void layout(box b)
{
    int S = (int)fminf(b.w, b.h), dish = petri_now(&G)->dish;
    bx = floorf(b.x + (b.w - S) / 2);
    by = floorf(b.y + (b.h - S) / 2);
    side_px = S;
    int sm = (int)(0.46f * ui.unit) | 1;
    if (flag_px != sm) {
        flag_px = sm;
        uint8_t *o = ui_buf(sm, sm);
        memset(o, 0, (size_t)sm * sm * 4);
        art_icon(ICON_PAR, sm, o);
        tex(&t_flag, sm, sm, o);
    }
    if (made_px != S || made_dish != dish || !t_board) {
        made_px = S;
        made_dish = dish;
        uint8_t *o = ui_buf(S, S);
        paint_board(o, S, dish, &V);
        tex(&t_board, S, S, o);
        for (int k = 0; k < PETRIA_PICS; k++)
            for (int i = 0; i < SIZES; i++) {   /* a body, an eye, a pupil: each near the size it is shown at */
                static const float PART[SIZES] = {1, 0.42f, 0.2f};
                int px = (int)fmaxf(5, V.pitch * PART[i]) + 2;
                if (i && k != PETRIA_DISC && k != PETRIA_CROSS && k != PETRIA_SMILE) { pic_px[k][i] = 0; continue; }
                petria_pic(k, px, ui_buf(px, px));
                tex(&t_pic[k][i], px, px, ui_buf(px, px));
                pic_px[k][i] = px;
            }
        int d = (int)(1.2f * V.pitch) + 2;      /* the place looked at: a gold ring in a dark line */
        static const uint8_t GOLD[3] = {255, 210, 80}, LINE[3] = {120, 70, 10};
        uint8_t *r = malloc((size_t)d * d * 4);
        if (r) {
            art_ring(d, 0.76f, LINE, 1, ui_buf(d, d));
            art_ring(d - 2, 0.81f, GOLD, 1, r);
            art_blend(ui_buf(d, d), d, d, r, d - 2, d - 2, 1, 1);
            tex(&t_ring, d, d, ui_buf(d, d));
        }
        free(r);
    }
    petria_fit(&V, dish, bx + S / 2.0f, by + S / 2.0f, V.R);
}

static void put(void *u, int kind, float x, float y, float w, float h, float deg, const uint8_t rgb[3], float a)
{
    (void)u;
    int i = 0;
    while (i + 1 < SIZES && pic_px[kind][i + 1] && pic_px[kind][i + 1] >= 0.9f * fmaxf(w, h)) i++;
    SDL_Texture *t = t_pic[kind][i];
    if (!t || w < 0.5f || h < 0.5f || a <= 0) return;
    SDL_SetTextureColorMod(t, rgb[0], rgb[1], rgb[2]);
    SDL_SetTextureAlphaMod(t, (Uint8)(255 * clampf(a, 0, 1) + 0.5f));
    if (deg != 0) ui_put_rot(t, x, y, w, h, deg);
    else ui_put_c(t, x, y, w, h);
}

/* ---- a frame ----------------------------------------------------------------------------------------------------- */
static petria_cell L[2 * PETRI_CELLS];
static int L_n;

static void add(float x, float y, float k, float a, int who, int mood, int seed)
{
    if (k > 0.02f && a > 0) L[L_n++] = (petria_cell){x, y, k, a, who, mood, seed};
}

/* the neighbour a new cell at c buds from: one of its colour among those sown there */
static int parent(const petri_pos *sown, int c, int who)
{
    for (int i = 0; i < 6; i++)
        if (sown->c[c + PETRI_STEP[i]] == PETRI_P0 + who) return c + PETRI_STEP[i];
    return c;
}

static void live_cells(void)                    /* the dish as it is, or the last step on its way */
{
    const petri_pos *now = petri_now(&G);
    int run = moving(), el = run ? (int)(ui_ms() - anim.t0) : 0, m = G.ply ? G.move[G.ply - 1] : -1;
    int party = now->won >= 0 && !run;
    float x, y;
    static petri_pos sown;
    if (run) {
        sown = now[-1];
        sown.c[m] = (uint8_t)(PETRI_P0 + now[-1].side);
    }
    for (int c = 0; c < PETRI_CELLS; c++) {
        int b = now->c[c], a = run ? sown.c[c] : b;
        if (a > PETRI_P1 || (a == PETRI_FREE && b == PETRI_FREE)) continue;
        petria_at(&V, c, &x, &y);
        if (!run) { add(x, y, 1, 1, b - PETRI_P0, party && b - PETRI_P0 == now->won ? PETRIA_HAPPY : PETRIA_CALM, c); continue; }
        int t = el - wave(c, m);
        float in = c == m ? clampf(el / (float)DROP_MS, 0, 1) : 1;
        float k = 1;
        if (c == m) k += 0.9f * (1 - in) * (1 - in) - 0.16f * sinf(ART_PI * clampf((el - DROP_MS) / 160.0f, 0, 1));
        float drop = c == m ? 0.9f * V.pitch * (1 - in) * (1 - in) : 0;
        if (a != PETRI_FREE && b != PETRI_FREE) add(x, y - drop, k, 0.3f + 0.7f * in, a - PETRI_P0, PETRIA_CALM, c);
        else if (a != PETRI_FREE) {                /* it swells, then it is gone */
            float f = clampf(t / (float)DIE_MS, 0, 1);
            if (f < 1)
                add(x, y - drop, k * (1 + 0.18f * sinf(ART_PI * fminf(1, 2 * f)) - 0.7f * f * f),
                    (0.3f + 0.7f * in) * (1 - f * f * f), a - PETRI_P0, t > -90 ? PETRIA_DOOMED : PETRIA_CALM, c);
        } else {                                /* it buds from a neighbour */
            float f = clampf((t - 60) / (float)BIRTH_MS, 0, 1), px, py, e = ui_ease(f);
            if (f <= 0) continue;
            petria_at(&V, parent(&sown, c, b - PETRI_P0), &px, &py);
            add(px + (x - px) * e, py + (y - py) * e, 0.45f + 0.55f * f + 0.22f * sinf(ART_PI * f) * f, 1, b - PETRI_P0,
                PETRIA_CALM, c);
        }
    }
}

static void shown_cells(const petri_pos *sown, const petri_pos *next)   /* the step that a cell sown brings */
{
    float x, y, beat = 0.5f + 0.5f * sinf(ui_ms() / 230.0f);
    for (int c = 0; c < PETRI_CELLS; c++) {
        int a = sown->c[c], b = next->c[c];
        if (a > PETRI_P1 || (a == PETRI_FREE && b == PETRI_FREE)) continue;
        petria_at(&V, c, &x, &y);
        if (a == PETRI_FREE) add(x, y, 0.78f + 0.07f * beat, 0.85f, b - PETRI_P0, PETRIA_BUD, c);
        else add(x, y, b == PETRI_FREE ? 0.86f : 1, 1, a - PETRI_P0, b == PETRI_FREE ? PETRIA_DOOMED : PETRIA_CALM, c);
    }
}

/* why: a short line from each cell that would be born or die towards every neighbour that makes it so (three: a birth,
 * in its colour; four or more: too crowded, in red) */
static void draw_reasons(const petri_pos *sown, const petri_pos *next)
{
    static const uint8_t RED[3] = {206, 24, 24}, PALE[3] = {255, 250, 230};
    float x, y, x1, y1;
    for (int c = 0; c < PETRI_CELLS; c++) {
        int a = sown->c[c], b = next->c[c];
        if (a > PETRI_P1 || a == b) continue;
        const uint8_t *in = b == PETRI_FREE ? RED : PETRIA_DARK[b - PETRI_P0];
        petria_at(&V, c, &x, &y);
        for (int i = 0; i < 6; i++) {
            int n = c + PETRI_STEP[i];
            if (sown->c[n] != PETRI_P0 && sown->c[n] != PETRI_P1) continue;
            petria_at(&V, n, &x1, &y1);
            float ax = x + 0.37f * (x1 - x), ay = y + 0.37f * (y1 - y), bx1 = x + 0.63f * (x1 - x), by1 = y + 0.63f * (y1 - y);
            pzk_line(ax, ay, bx1, by1, 0.19f * V.pitch, 0, (pzk_rgba){PALE[0], PALE[1], PALE[2], 235}, 0);
            pzk_line(ax, ay, bx1, by1, 0.1f * V.pitch, 0, (pzk_rgba){in[0], in[1], in[2], 255}, 0);
        }
    }
}

static void draw_beads(int shown)
{
    const petri_pos *p = petri_now(&G);
    int goal = petri_goal(p->dish), run = moving();
    float x, y, d, beat = 0.5f + 0.5f * sinf(ui_ms() / 200.0f);
    for (int s = 0; s < 2; s++) {
        int n = petri_count(p, s), to = shown ? look.n[s] : n;
        if (run) {                              /* they follow the step */
            int was = petri_count(p - 1, s);
            float f = clampf(((int)(ui_ms() - anim.t0) - DROP_MS - anim.why) / (float)(anim.len - DROP_MS - anim.why), 0, 1);
            n = to = was + (int)lroundf((n - was) * f);
        }
        for (int i = 0; i < goal; i++) {
            int on = i < n, will = i < to, last = i == goal - 1;
            petria_bead(&V, s, i, &x, &y, &d);
            if (last && ((shown && look.risk && s != p->side) || (will && !run)))
                (will ? ui_mark_gold : ui_mark_glow)(x, y, (4.2f + beat) * d);
            if (on || will) {
                const uint8_t *c = PETRIA_INK[s];
                float k = on && will ? 1 : will ? 0.8f + 0.25f * beat : 0.62f;
                Uint8 a = on && will ? 255 : will ? 235 : 105;
                pzk_dot(x, y, d * k, 0, (pzk_rgba){PETRIA_DARK[s][0], PETRIA_DARK[s][1], PETRIA_DARK[s][2], a}, 0);
                pzk_dot(x, y, 0.8f * d * k, 0, (pzk_rgba){c[0], c[1], c[2], a}, 0);
                pzk_dot(x - 0.15f * d * k, y - 0.17f * d * k, 0.26f * d * k, 0,
                        (pzk_rgba){255, 255, 255, (Uint8)(a * 0.8f)}, 0);
            }
        }
    }
}

/* a person's first turn: where a cell would do its colony the most good (the glove shows it) */
static int lesson(void)
{
    static int ply = -1, best;
    static petri_pos of;
    const petri_pos *p = petri_now(&G);
    if (p->ply > 1 || moving() || look.c >= 0 || status() != GS_PLAY || ui_bot_seats() >> p->side & 1) return -1;
    if (ply == p->ply && !memcmp(&of, p, sizeof of)) return best;
    int most = -PETRI_CELLS;
    ply = p->ply;
    of = *p;
    best = -1;
    for (int c = 0; c < PETRI_CELLS; c++) {
        petri_pos q = *p;
        if (!petri_can(p, c) || !petri_make(&q, c, NULL)) continue;
        int v = petri_count(&q, p->side) - petri_count(&q, !p->side);
        if (v > most) { most = v; best = c; }
    }
    return best;
}

static void draw(void)
{
    ui_animate();                               /* they breathe and blink */
    if (anim.on && (Sint32)(ui_ms() - anim.t0) > anim.len + PARTY_MS) anim.on = 0;
    V.flip = ui.flipped != 0;
    int shown = look.c >= 0 && !moving() && status() == GS_PLAY, m = shown ? look.c : G.ply ? G.move[G.ply - 1] : -1;
    float x = V.cx, y = V.cy, P = V.pitch;
    ui_put(t_board, bx, by, (float)side_px, (float)side_px);
    draw_beads(shown);
    if (m >= 0) {
        petria_at(&V, m, &x, &y);
        if (shown) {                            /* here it falls */
            ui_mark_gold_a(x, y, 2.6f * P, 0.7f + 0.3f * sinf(ui_ms() / 200.0f));
        } else ui_mark_last_round(x, y, 1.8f * P);   /* the last one */
    }
    L_n = 0;
    static petri_pos sown;
    int el = (int)(ui_ms() - anim.t0), why = moving() && el >= DROP_MS && el < DROP_MS + anim.why;
    int best = lesson(), ms = gh_ms(&hint, best >= 0 || (shown && !look.down)), demo = 0;
    static petri_pos next;
    if (ms >= 0 && best >= 0) {                 /* the glove's first tap shows what a person's would */
        ms %= LESSON_MS;
        demo = ms >= GH_TAP && ms < GH_TWICE;
        petria_at(&V, best, &x, &y);
        next = *petri_now(&G);
        petri_make(&next, best, &sown);
        if (demo) ui_mark_gold_a(x, y, 2.6f * P, 0.7f + 0.3f * sinf(ui_ms() / 200.0f));
    }
    if (why) {
        sown = petri_now(&G)[-1];
        sown.c[m] = (uint8_t)(PETRI_P0 + sown.side);
        shown_cells(&sown, petri_now(&G));
    } else if (shown) shown_cells(&look.sown, &look.next);
    else if (demo) shown_cells(&sown, &next);
    else live_cells();
    int turned = (ui_upside(0) ? 1 : 0) | (ui_upside(1) ? 2 : 0);
    petria_colonies(L, L_n, P, (float)(ui_ms() % 3600000), x, y, turned, put, NULL);
    if (why) draw_reasons(&sown, petri_now(&G));
    if (shown || demo) {
        if (shown) draw_reasons(&look.sown, &look.next);
        else draw_reasons(&sown, &next);
        float d = (1.2f + 0.04f * sinf(ui_ms() / 200.0f)) * P;
        ui_put_c(t_ring, x, y, d, d);
    }
    if (ms >= 0 && best >= 0) gh_tap_twice(x, y, 1.1f * ui.unit, ms, ui_upside(turn()) ? 180 : 0);
    else if (ms >= 0) gh_tap(x, y, 1.1f * ui.unit, ms % AGAIN_MS, ui_upside(turn()) ? 180 : 0);   /* the second tap */
}

/* ---- the pointer ------------------------------------------------------------------------------------------------- */
static int nearest(float x, float y)            /* the place under the finger, -1: none */
{
    int best = -1;
    float bd = REACH * V.pitch, px, py;
    for (int c = 0; c < PETRI_CELLS; c++) {
        if (petri_now(&G)->c[c] > PETRI_P1) continue;
        petria_at(&V, c, &px, &py);
        float d = hypotf(x - px, y - py);
        if (d < bd) { bd = d; best = c; }
    }
    return best;
}

static void look_at(int c)
{
    if (c == look.c) return;
    look.c = c;
    hint.since = ui_ms();                       /* the glove waits again */
    hint.idle = 1;
    if (c < 0) return;
    look.next = *petri_now(&G);
    petri_make(&look.next, c, &look.sown);
    look.won = look.next.won;
    for (int s = 0; s < 2; s++) look.n[s] = petri_count(&look.next, s);
    look.risk = look.won == !turn();
    for (int i = 0; i < PETRI_CELLS && !look.risk && look.won < 0; i++) {
        petri_pos p = look.next;
        look.risk = petri_make(&p, i, NULL) && p.won == look.next.side;
    }
    petria_sound(PETRIA_SND_LOOK, 0.35f, 1, 0);
}

static void press(float x, float y)
{
    if (status() != GS_PLAY || moving()) return;
    int c = nearest(x, y);
    look.was = c >= 0 && c == look.c;
    look.down = 1;
    if (c >= 0 && !petri_can(petri_now(&G), c)) {
        ui_sound(SND_DENY);
        c = -1;
    }
    look_at(c);
}

static void motion(float x, float y)
{
    if (!look.down || status() != GS_PLAY) return;
    int c = nearest(x, y);
    if (c == look.c || (c >= 0 && !petri_can(petri_now(&G), c))) return;   /* over a cell: the last place stays */
    look.was = 0;
    look_at(c);
}

static void release(float x, float y)
{
    if (!look.down) return;
    look.down = 0;
    if (status() == GS_PLAY && look.was && look.c >= 0 && nearest(x, y) == look.c && play(look.c, 0)) gh_learnt(&hint);
}

/* ---- the shell's pictures ---------------------------------------------------------------------------------------- */
static void bar(int player, box b)              /* the colony, what the place looked at would change; the goal */
{
    const petri_pos *p = petri_now(&G);
    int run = moving(), shown = look.c >= 0 && !run && status() == GS_PLAY, left = PETRI_LAST - p->ply;
    int n = petri_count(run && ui_ms() - anim.t0 < (Uint32)(anim.len * 2 / 3) ? p - 1 : p, player), goal = petri_goal(p->dish);
    float u = ui.unit, cy = b.y + b.h / 2, h = 0.4f * u;
    if (left <= SOON && status() == GS_PLAY && player == p->side) b = ui_bar_countdown(b, left);
    float x = ui_bar_number(b, NULL, n) + 0.22f * u, w = ui_number_w(goal, h) + 0.5f * u;
    if (shown && look.n[player] != n) {
        int v = look.n[player] - n;
        float vw = ui_number_w(v < 0 ? -v : v, h) + 0.62f * h;
        if (x + vw <= b.x + b.w) ui_number_signed(x + vw / 2, cy, h, v, 1, 1);
        x += vw + 0.22f * u;
    } else x += 0.9f * u;                       /* (the goal keeps its place) */
    if (b.x + b.w - w < x) return;
    x = b.x + b.w - w;
    const uint8_t *ink = ui_table_ink();
    SDL_SetTextureColorMod(t_flag, ink[0], ink[1], ink[2]);
    SDL_SetTextureAlphaMod(t_flag, 200);
    ui_put(t_flag, x, cy - 0.23f * u, 0.46f * u, 0.46f * u);
    ui_number(x + 0.5f * u + ui_number_w(goal, h) / 2, cy, h, goal, 1);
}

static void token(int player, int size, uint8_t *rgba) { petria_token(player, size, rgba); }

/* the menu's card: two colonies from close by, one cell just sown; the picker's: a dish as it starts */
static void thumb(int variant, int size, uint8_t *rgba)
{
    static const struct { int c, who, mood; } CLOSE[] = {
        {PETRI_AT(3, 3), 0, 0}, {PETRI_AT(4, 3), 0, 0}, {PETRI_AT(3, 4), 0, 0}, {PETRI_AT(2, 5), 0, 0}, {PETRI_AT(1, 6), 0, 0},
        {PETRI_AT(4, 4), 0, 0}, {PETRI_AT(5, 3), 0, PETRIA_BUD}, {PETRI_AT(5, 2), 0, 0}, {PETRI_AT(6, 1), 0, 0}, {PETRI_AT(5, 5), 0, 0},
        {PETRI_AT(7, 2), 0, 0}, {PETRI_AT(2, 7), 0, PETRIA_BUD}, {PETRI_AT(8, 3), 1, 0}, {PETRI_AT(8, 4), 1, 0}, {PETRI_AT(7, 5), 1, 0},
        {PETRI_AT(6, 6), 1, 0}, {PETRI_AT(6, 7), 1, 0}, {PETRI_AT(5, 7), 1, 0}, {PETRI_AT(4, 8), 1, 0}, {PETRI_AT(7, 6), 1, PETRIA_BUD},
        {PETRI_AT(3, 9), 1, 0}, {PETRI_AT(3, 8), 1, 0}, {PETRI_AT(8, 5), 1, 0}, {PETRI_AT(2, 9), 1, PETRIA_BUD},
    };
    petria_cell l[PETRI_CELLS];
    petria_view v;
    int n = 0, f = (int)fmaxf(2, 0.045f * size), w = size - 2 * f;
    if (variant >= 0) {
        petri_game *g = malloc(sizeof *g);
        if (!g) return;
        petri_new(g, variant, 0);
        paint_board(rgba, size, g->pos[0].dish, &v);
        for (int c = 0; c < PETRI_CELLS; c++) {
            int k = g->pos[0].c[c];
            if (k != PETRI_P0 && k != PETRI_P1) continue;
            petria_at(&v, c, &l[n].x, &l[n].y);
            l[n].k = l[n].a = 1;
            l[n].who = k - PETRI_P0;
            l[n].mood = PETRIA_CALM;
            l[n++].seed = c;
        }
        petria_picture q = {rgba, size, size};
        petria_colonies(l, n, v.pitch, 1000, v.cx, v.cy, 0, petria_paint, &q);
        free(g);
        return;
    }
    uint8_t *in = malloc((size_t)w * w * 4);    /* cut at the frame */
    art_plank(w, w, f, rgba);
    if (!in) return;
    for (int y = 0; y < w; y++) memcpy(in + 4 * (size_t)y * w, rgba + 4 * ((size_t)(y + f) * size + f), (size_t)w * 4);
    petria_fit(&v, 1, 0.5f * w, 0.5f * w, 0.8f * w);
    petria_dish(in, w, w, &v);
    for (int i = 0; i < (int)(sizeof CLOSE / sizeof CLOSE[0]); i++) {
        petria_at(&v, CLOSE[i].c, &l[n].x, &l[n].y);
        l[n].k = CLOSE[i].mood == PETRIA_BUD ? 0.78f : 1.04f;
        l[n].a = 1;
        l[n].who = CLOSE[i].who;
        l[n].mood = CLOSE[i].mood;
        l[n++].seed = CLOSE[i].c;
    }
    petria_picture q = {in, w, w};
    petria_colonies(l, n, v.pitch, 1000, 0.52f * w, 0.5f * w, 0, petria_paint, &q);
    art_blend(rgba, size, size, in, w, w, f, f);
    free(in);
}

static const game petriduel_game = {
    .id = "petriduel", .order = 498, .variants = PETRI_DISHES, .variant_first = 1,
    .thumb = thumb, .token = token, .start = start, .layout = layout, .draw = draw,
    .press = press, .motion = motion, .release = release, .undo = undo, .turn = turn, .status = status,
    .bar = bar, .script = script, .busy = busy, .history = history,
};
REGISTER_GAME(petriduel_game)
