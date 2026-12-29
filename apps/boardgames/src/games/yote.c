/*
 * Yoté in RetroStone Board: a patch of ochre ground under a tree, 5 rows of 6 holes scooped in it, pebbles (player 0)
 * against sticks (player 1) (the rules and the notation: yote_rules.c, yote.h). The men in the hand lie on the ground by
 * their player's side; the men taken are counted in the bars.
 * A tap on an empty hole sets a man down there (or drag one from the hand). A tap on a man picks it up and shows where it
 * can go: a tap there, or a drag, plays it; a jump's hole is in gold light, the man it takes in a ring. The men that can
 * jump are lit before that. After a jump the enemy's men glow red: a tap takes the second one.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "games/ghosthand.h"
#include "games/pzkit.h"
#include "games/yote.h"
#include "games/yote_art.h"
#include "shell.h"

#define PEBBLE 0.66f                            /* across, in cells */
#define STICK 1.02f                             /* its picture's side, in cells */
#define PAD 0.12f                               /* the ground round the holes and the hands, in cells */
#define HAND YOT_N                              /* drag.from: a man from the hand */
#define PLACE_MS 270
#define STEP_MS 190
#define JUMP_MS 340
#define FLY_MS 430                              /* a man taken, from its hole to the taker's bar */
#define AIM_MS 650                              /* a bot shows the second man it takes, then takes it */
#define WAVE_MS 1100                            /* the winner's men hop, at the end */

static yotgame G;
static yotmove legal[YOT_MAX_MOVES];
static int nlegal, sel = -1;
static int cell, frame, made, made_w, made_h, made_small;
static float ox, oy, bx, by;                    /* the first cell's corner; the picture's */
static ui_trays T;                              /* the hands: two places on the ground */
static SDL_Texture *t_board, *t_man[2][YTA_LOOKS], *t_lying[YTA_LOOKS], *t_shade, *t_small[2];
static struct { int on, from, moved; float x, y; } drag;
static struct { int on, who, rung, slid, aim; yotmove m; Uint32 t0; } anim;   /* aim: ms before it starts */

/* the glove, each until its owner has done it once: a man set down, a jump, the second man taken */
static ghost_hand hint[3] = {{.key = "yote/set"}, {.key = "yote/jump"}, {.key = "yote/take"}};

/* ---- the position ------------------------------------------------------------------------------------------------ */
static void refresh(void)
{
    nlegal = yot_over(yot_pos(&G)) == YOT_PLAY ? yot_legal(yot_pos(&G), legal) : 0;
    sel = -1;
    drag.on = 0;
}

static void start(int variant)
{
    (void)variant;
    yot_new(&G);
    anim.on = 0;
    refresh();
}

static int status(void)
{
    static const int map[] = {[YOT_PLAY] = GS_PLAY, [YOT_WIN0] = GS_WIN0, [YOT_WIN1] = GS_WIN1, [YOT_DRAW] = GS_DRAW};
    return map[yot_over(yot_pos(&G))];
}

static int turn(void) { return yot_pos(&G)->side; }

static int find(int from, int to)               /* from HAND: a man set down */
{
    for (int i = 0; i < nlegal; i++)
        if (legal[i].to == to && (from == HAND ? legal[i].kind == YOT_PLACE : legal[i].from == from)) return i;
    return -1;
}

static int move_ms(yotmove m)                   /* until the man moved is in its hole, the one taken gone */
{
    return m.kind == YOT_PLACE ? PLACE_MS : m.kind == YOT_STEP ? STEP_MS : m.kind == YOT_TAKE ? FLY_MS : JUMP_MS / 2 + FLY_MS;
}

static int is_bot(int player) { return ui_bot_seats() >> player & 1; }

static int moving(void)
{
    int won = gs_winner(status()) >= 0;
    return anim.on && (Sint32)(ui_ms() - anim.t0) < anim.aim + move_ms(anim.m) + (won ? WAVE_MS : 0);
}

/* slid: the finger brought the man there already */
static void play(yotmove m, int slid)
{
    int who = yot_pos(&G)->side;
    if (!yot_play(&G, m)) return;
    anim.on = 1;
    anim.who = who;
    anim.rung = 0;
    anim.slid = slid;
    anim.aim = m.kind == YOT_TAKE && is_bot(who) ? AIM_MS : 0;
    anim.m = m;
    anim.t0 = ui_ms();
    refresh();
    ui_animate();
}

static int undo(void)
{
    if (!yot_undo(&G)) return 0;
    anim.on = 0;
    refresh();
    return 1;
}

static int script(const char *s)
{
    int ok = yot_script(&G, s);
    anim.on = 0;
    refresh();
    return ok;
}

static int history(int i, char *move, int cap)
{
    if (move && cap >= 5 && i >= 0 && i < G.ply) yot_name(G.move[i], move);
    return G.ply;
}

/* the bot's side (bots.h): the game, read-only; one move in the notation, played as a tap would */
const yotgame *yote_live(void) { return &G; }

int yote_show(const char *move)
{
    yotmove m;
    const char *s = move;
    if (yot_over(yot_pos(&G)) != YOT_PLAY || !yot_read(yot_pos(&G), &s, &m) || *s) return 0;
    play(m, 0);
    return 1;
}

static int taken(int player)                    /* the enemy men the player took */
{
    return YOT_MEN - yot_left(yot_pos(&G), !player);
}

/* ---- the ground on the screen ------------------------------------------------------------------------------------ */
static void tex(SDL_Texture **t, int w, int h, const uint8_t *o)
{
    ui_free(t);
    *t = ui_tex(w, h, o);
}

static void paint_man(int player, int look, int planted, int size, uint8_t *o)
{
    if (player) yta_paint_stick(look, planted, size, o);
    else yta_paint_pebble(look, size, o);
}

static void token(int player, int size, uint8_t *rgba);

/* the holes as big as the room lets them be, with the hands by the players' sides (a little smaller if they need the
 * room), all of it in one frame */
static void layout(box b)
{
    float x = 0, y = 0;
    frame = (int)(0.24f * ui.unit);
    box r = {b.x + frame, b.y + frame, b.w - 2 * frame, b.h - 2 * frame};
    for (int k = 0; k < 14; k++) {              /* roomy hands first, then small ones */
        float least = (k < 7 ? 0.75f : 0.5f) * ui.unit;
        cell = (int)((1 - 0.03f * (k % 7)) * fminf(r.w / (YOT_W + 2 * PAD), r.h / (YOT_H + 2 * PAD)));
        ui_trays_place(&T, r, (YOT_W + 2 * PAD) * cell, (YOT_H + 2 * PAD) * cell, YOT_MEN, 0.8f * cell, least, &x, &y);
        if (ui_trays_on(&T)) break;
    }
    if (!ui_trays_on(&T)) cell = (int)fminf(r.w / (YOT_W + 2 * PAD), r.h / (YOT_H + 2 * PAD));
    float bw = (YOT_W + 2 * PAD) * cell, bh = (YOT_H + 2 * PAD) * cell;
    if (!ui_trays_on(&T)) ui_trays_place(&T, r, bw, bh, YOT_MEN, 0.8f * cell, 0.5f * ui.unit, &x, &y);
    ox = floorf(x + PAD * cell);
    oy = floorf(y + PAD * cell);
    float x1 = x + bw, y1 = y + bh;
    yta_ground g = {.c = (float)cell, .cols = YOT_W, .rows = YOT_H, .twigs = 14};
    if (ui_trays_on(&T)) {
        const box *hi = &T.b[!ui_bottom()], *lo = &T.b[ui_bottom()];
        float gap = 0.06f * cell;
        if (hi->y < y) {                        /* a line under the top hand, one over the bottom one */
            float a = (hi->y + hi->h + y) / 2, c = (y1 + lo->y) / 2, in = 0.3f * cell;
            g.lines = 2;
            memcpy(g.line, (float[3][4]){{x + in, a, x1 - in, a}, {x + in, c, x1 - in, c}}, sizeof g.line);
            y = hi->y - gap;
            y1 = lo->y + lo->h + gap;
        } else {                                /* beside the holes: a line down, one between the hands */
            float in0 = 0.1f * cell;            /* (a little room at the frame) */
            T.b[!ui_bottom()].y += in0;
            T.b[0].h -= in0;
            T.b[1].h -= in0;
            T.pitch *= 0.95f;
            float a = (x1 + hi->x) / 2, m = (hi->y + hi->h + lo->y) / 2, in = 0.3f * cell;
            x1 = hi->x + hi->w + gap;
            g.lines = 2;
            memcpy(g.line, (float[3][4]){{a, y + in, a, y1 - in}, {a + in, m, x1 - in, m}}, sizeof g.line);
        }
    }
    x = fmaxf(floorf(x), r.x), y = fmaxf(floorf(y), r.y);
    int w = (int)(fminf(x1, r.x + r.w) - x), h = (int)(fminf(y1, r.y + r.h) - y);
    bx = x - frame;
    by = y - frame;
    ui_board_used(bx, by, (float)(w + 2 * frame), (float)(h + 2 * frame));
    if (made != cell || made_w != w || made_h != h) {
        made = cell;
        made_w = w;
        made_h = h;
        int W = w + 2 * frame, H = h + 2 * frame;
        g.o = ui_buf(W, H);
        art_plank(w, h, frame, g.o);
        g.W = W, g.H = H;
        g.x0 = g.y0 = frame;
        g.x1 = frame + w, g.y1 = frame + h;
        g.gx = ox - bx, g.gy = oy - by;
        for (int i = 0; i < g.lines; i++)
            for (int k = 0; k < 4; k++) g.line[i][k] -= k & 1 ? by : bx;
        yta_paint_ground(&g);
        tex(&t_board, W, H, g.o);
        int e = (int)(STICK * cell) | 1;
        yta_paint_shade(e, ui_buf(e, e));
        tex(&t_shade, e, e, ui_buf(e, e));
        for (int i = 0; i < YTA_LOOKS; i++) {
            int d = (int)(1.15f * PEBBLE * cell) | 1;   /* sharp when it is up */
            paint_man(0, i, 1, d, ui_buf(d, d));
            tex(&t_man[0][i], d, d, ui_buf(d, d));
            d = (int)(1.15f * STICK * cell) | 1;
            for (int lie = 0; lie < 2; lie++) {
                paint_man(1, i, !lie, d, ui_buf(d, d));
                tex(lie ? &t_lying[i] : &t_man[1][i], d, d, ui_buf(d, d));
            }
        }
    }
    int small = (int)(0.6f * ui.unit);
    if (made_small != small) {
        made_small = small;
        for (int p = 0; p < 2; p++) {
            uint8_t *o = malloc((size_t)small * small * 4);   /* (token() uses no ui_buf) */
            if (!o) continue;
            token(p, small, o);
            tex(&t_small[p], small, small, o);
            free(o);
        }
    }
}

static void hole_xy(int h, float *x, float *y)
{
    int c = h % YOT_W, r = YOT_H - 1 - h / YOT_W;
    if (ui.flipped) c = YOT_W - 1 - c, r = YOT_H - 1 - r;
    *x = ox + (c + 0.5f) * cell;
    *y = oy + (r + 0.5f) * cell;
}

static int xy_hole(float x, float y)
{
    int c = (int)floorf((x - ox) / cell), r = (int)floorf((y - oy) / cell);
    if (c < 0 || r < 0 || c >= YOT_W || r >= YOT_H) return -1;
    if (ui.flipped) c = YOT_W - 1 - c, r = YOT_H - 1 - r;
    return YOT_AT(c, YOT_H - 1 - r);
}

static pzk_rgba dark(float a) { return (pzk_rgba){60, 30, 18, (Uint8)(255 * clampf(a, 0, 1))}; }

/* a man over the ground at (x, y), `up` high (cells: its shadow apart from it), k its size; planted: a stick in a hole;
 * look: which of them */
static void man_at(int player, int look, float x, float y, float up, float k, int planted, double deg)
{
    float d = (player ? STICK : PEBBLE) * cell * k, s = up * cell, low = 0.55f * s;   /* low: the shadow's way down */
    if (player && planted) {                    /* its shadow lies on the sand from its foot */
        float back = ui_upside(player) ? -1 : 1, fy = y + back * (YTA_FOOT - 0.62f) * d;
        ui_put_c(t_shade, x + 0.7f * low, fy + low, d, d);
        ui_put_rot(t_man[1][look], x, y - s - back * 0.12f * d, d, d, deg + (back < 0 ? 180 : 0));
        return;
    }
    if (player) {
        float a = (float)deg * ART_PI / 180, ux = 0.39f * d * sinf(a), uy = -0.39f * d * cosf(a), o = 0.05f * d + low;
        pzk_line(x - ux + 0.5f * o, y - uy + o, x + ux + 0.5f * o, y + uy + o, 0.15f * d, 0.05f * d, dark(0.40f), 0);
        ui_put_rot(t_lying[look], x, y - s, d, d, deg);
        return;
    }
    ui_shadow_flat(x + 0.7f * low, y + low, d, d, 1 - 0.4f * clampf(up, 0, 1));
    ui_put_rot(t_man[0][look], x, y - s, d, d, deg);
}

/* the look of the man in a hole: it keeps it as it goes (the hole it came from, back to where it was set down) */
static int look_of(int h)
{
    for (int i = G.ply - 1; i >= 0; i--) {
        yotmove m = G.move[i];
        if (m.to != h || m.kind == YOT_TAKE) continue;
        if (m.kind == YOT_PLACE) return G.pos[i].hand[G.pos[i].side] % YTA_LOOKS;
        h = m.from;
    }
    return h % YTA_LOOKS;
}

/* the look of a man just taken from h by move `ply` */
static int look_gone(int h, int ply)
{
    int now = G.ply;
    G.ply = ply;
    int l = look_of(h);
    G.ply = now;
    return l;
}

static void hand_xy(int player, int i, float *x, float *y, double *deg)
{
    ui_trays_slot(&T, player, i, x, y);
    if (T.rows == 2 && T.b[0].x == T.b[1].x && T.b[0].w > 5.9f * cell) {   /* above and below: in the holes' columns */
        int c = i % YOT_W, low = player == ui_bottom(), row = i / YOT_W;
        box b = T.b[player];
        *x = ox + ((ui_upside(player) ? YOT_W - 1 - c : c) + 0.5f) * cell;
        *y = b.y + b.h * (low ? 0.75f - 0.5f * row : 0.25f + 0.5f * row);
    }
    *deg = (player ? 26 : 120) * (art_hash(i, 50 + player) - 0.5f) + (ui_upside(player) ? 180 : 0);
}

/* a man's size in the hand */
static float hand_k(int player) { return fminf(1, (player ? 0.98f : 0.92f) * T.pitch / ((player ? STICK * 0.9f : PEBBLE) * cell)); }

static int bots_turn(void) { return is_bot(turn()); }

static void draw_hands(int mine)
{
    if (!ui_trays_on(&T)) return;
    const yotpos *p = yot_pos(&G);
    float x, y;
    double deg;
    for (int c = 0; c < 2; c++) {
        int n = p->hand[c], next = mine && !p->taking && c == p->side && sel < 0;
        if (drag.on && drag.moved && drag.from == HAND && c == p->side) n--, next = 0;
        for (int i = 0; i < n; i++) {
            hand_xy(c, i, &x, &y, &deg);
            if (next && i == n - 1) ui_mark_gold_a(x, y, 1.7f * T.pitch, 0.9f);   /* the next one to set down */
            man_at(c, (i + 1) % YTA_LOOKS, x, y, 0, hand_k(c), 0, deg);
        }
    }
}

/* a bright light in a hole: a jump from there, or to there (the sand is nearly gold itself: light added, a ring) */
static void light(float x, float y, float a)
{
    pzk_dot(x, y, 0.62f * cell, 0.30f * cell, (pzk_rgba){255, 214, 90, (Uint8)(150 * a)}, 1);
    pzk_dot(x, y, 0.80f * cell, 0, (pzk_rgba){255, 236, 150, (Uint8)(120 * a)}, 0);
}

/* a cross drawn in the sand where a man was taken in the last turn */
static void cross(int h)
{
    float x, y, q = 0.13f * cell;
    hole_xy(h, &x, &y);
    for (int e = -1; e <= 1; e += 2) {
        pzk_line(x - q, y - e * q + 0.03f * cell, x + q, y + e * q + 0.03f * cell, 0.075f * cell, 0,
                 (pzk_rgba){255, 226, 176, 130}, 0);
        pzk_line(x - q, y - e * q, x + q, y + e * q, 0.08f * cell, 0, dark(0.75f), 0);
    }
}

static void draw_last(int at)                   /* the last turn, `at` ms into its last move */
{
    float x, y;
    int i = G.ply - 1;
    if (i < 0) return;
    if (G.move[i].kind == YOT_TAKE) {
        if (at >= FLY_MS) cross(G.move[i].to);
        i--;
        at = 9999;
    }
    yotmove m = G.move[i];
    if (m.kind == YOT_JUMP && at >= JUMP_MS) cross((m.from + m.to) / 2);
    if (m.from != m.to) {
        hole_xy(m.from, &x, &y);
        ui_mark_last_round(x, y, 0.9f * cell);
    }
    hole_xy(m.to, &x, &y);
    ui_mark_last_round(x, y, 0.9f * cell);
}

/* a man taken flying to the taker's bar, t 0..1 */
static void draw_flying(int player, int look, int h, float t)
{
    float x, y;
    int up;
    if (t <= 0 || t >= 1) return;
    hole_xy(h, &x, &y);
    box b = ui_bar_box(!player, &up);
    float e = ui_ease(t), tx = b.x + (up ? 0.62f : 0.38f) * b.w, ty = b.y + b.h / 2;
    float k = 1 + 0.25f * sinf(ART_PI * t) - 0.45f * e;
    man_at(player, look, x + (tx - x) * e, y + (ty - y) * e, 0.5f * sinf(ART_PI * t), k, 0, 300 * e * (player ? 1 : 0.6f));
}

static void ring_out(void)                      /* the sounds of the move that starts */
{
    yotmove m = anim.m;
    int who = anim.who, land = who ? YTA_SND_STAB : YTA_SND_SAND, gone = who ? YTA_SND_STONE : YTA_SND_WOOD;
    float p = 0.94f + 0.12f * art_hash(m.to, 9);
    if (m.kind == YOT_PLACE) yta_sound(land, 0.75f, p, anim.slid ? 0 : PLACE_MS - 50);
    else if (m.kind == YOT_STEP) {
        if (!anim.slid) yta_sound(YTA_SND_SWISH, 0.45f, p, 0);
        yta_sound(land, 0.55f, p, anim.slid ? 0 : STEP_MS - 40);
    } else if (m.kind == YOT_JUMP) {
        if (!anim.slid) yta_sound(YTA_SND_SWISH, 0.5f, 1.3f, 0);
        yta_sound(gone, 0.7f, p, JUMP_MS / 2);
        yta_sound(land, 0.75f, p, anim.slid ? 0 : JUMP_MS - 40);
        yta_sound(YTA_SND_BAR, 0.5f, 1, JUMP_MS / 2);
    } else {
        yta_sound(gone, 0.75f, p, 0);
        yta_sound(YTA_SND_BAR, 0.55f, 1.5f, 40);
    }
    int won = gs_winner(status());
    static const float WIN[5] = {1, 1.125f, 1.3333f, 1.5f, 2};
    for (int i = 0; won >= 0 && i < 5; i++) yta_sound(YTA_SND_BAR, 0.5f, WIN[i], move_ms(m) + 130 * i);
}

static void draw_hint(int mine)
{
    const yotpos *p = yot_pos(&G);
    uint32_t jumpers = yot_jumpers(p, p->side), foes = p->men[!p->side];
    int free = mine && !drag.on, at = -1, ms[3], leap = sel < 0 ? jumpers != 0 : (jumpers >> sel & 1);
    ms[0] = gh_ms(&hint[0], free && !p->taking && sel < 0 && !jumpers && p->hand[p->side]);
    ms[1] = gh_ms(&hint[1], free && !p->taking && leap);
    ms[2] = gh_ms(&hint[2], free && p->taking);
    int k = ms[0] >= 0 ? 0 : ms[1] >= 0 ? 1 : 2, turn_ms = GH_TAPPED + 700, n = ms[k] / turn_ms;
    if (ms[k] < 0) return;
    if (k == 0) {                               /* an empty hole near the middle */
        float least = 1e9f;
        for (int i = 0; i < nlegal; i++) {
            float d = hypotf(legal[i].to % YOT_W - 2.4f, legal[i].to / YOT_W - 1.8f);
            if (legal[i].kind == YOT_PLACE && d < least) least = d, at = legal[i].to;
        }
    } else if (k == 1 && sel >= 0) {            /* the hole beyond */
        for (int i = 0; i < nlegal && at < 0; i++)
            if (legal[i].from == sel && legal[i].kind == YOT_JUMP) at = legal[i].to;
    } else {                                    /* the man that jumps; any of the enemy's: each in turn */
        uint32_t set = k == 1 ? jumpers : foes;
        int many = 0, i = 0;
        for (int h = 0; h < YOT_N; h++) many += set >> h & 1;
        for (int h = 0; many && h < YOT_N; h++)
            if ((set >> h & 1) && i++ == (k == 1 ? 0 : n % many)) at = h;
    }
    if (at < 0) return;
    float x, y;
    hole_xy(at, &x, &y);
    gh_tap(x, y, 1.1f * ui.unit, ms[k] % turn_ms, ui_upside(p->side) ? 180 : 0);
}

/* a person's move, by a finger */
static void played(int i, int slid)
{
    if (legal[i].kind == YOT_PLACE) gh_learnt(&hint[0]);
    else if (legal[i].kind == YOT_JUMP) gh_learnt(&hint[1]);
    else if (legal[i].kind == YOT_TAKE) gh_learnt(&hint[2]);
    play(legal[i], slid);
}

static void draw(void)
{
    const yotpos *p = yot_pos(&G);
    float x, y, x0, y0;
    double deg = 0;
    ui_put(t_board, bx, by, (float)(made_w + 2 * frame), (float)(made_h + 2 * frame));
    int at = 99999, won = gs_winner(status());
    yotmove m = anim.m;
    if (anim.on) {
        at = (int)(ui_ms() - anim.t0) - anim.aim;
        if (!anim.rung && at >= 0) { anim.rung = 1; ring_out(); }
        if (at < move_ms(m) + (won >= 0 ? WAVE_MS : 0)) ui_animate();
        else anim.on = 0;
    }
    int still = !anim.on || at >= move_ms(m), mine = still && status() == GS_PLAY && !bots_turn();
    int aimed = anim.on && m.kind == YOT_TAKE && at < FLY_MS && anim.aim;   /* the bot's second man: shown first */
    int lifted = drag.on && drag.moved;
    int ms = m.kind == YOT_PLACE ? PLACE_MS : m.kind == YOT_STEP ? STEP_MS : JUMP_MS;
    int coming = anim.on && m.kind != YOT_TAKE && !anim.slid && at < ms ? m.to : -1;   /* the man on its way there */
    draw_last(at);
    draw_hands(mine);

    uint32_t foes = p->men[!p->side], jumpers = yot_jumpers(p, p->side);
    if (aimed) {
        hole_xy(m.to, &x, &y);
        ui_mark_glow(x, y, 1.6f * cell);
        ui_mark_ring(x, y, 0.94f * cell);
    }
    if (still && status() == GS_PLAY && p->taking)   /* the second man: any of these (a bot's choice is shown too) */
        for (int h = 0; h < YOT_N; h++)
            if (foes >> h & 1) {
                hole_xy(h, &x, &y);
                ui_mark_glow(x, y, 1.35f * cell);
                ui_mark_ring(x, y, 0.94f * cell);
            }
    if (mine && !p->taking && sel < 0)          /* the men that can jump */
        for (int h = 0; h < YOT_N; h++)
            if (jumpers >> h & 1) {
                hole_xy(h, &x, &y);
                light(x, y, 1);
            }
    if (sel >= 0) {
        hole_xy(sel, &x, &y);
        ui_mark_select_round(x, y, 0.92f * cell);
        for (int i = 0; i < nlegal; i++) {
            if (legal[i].from != sel || legal[i].kind != YOT_JUMP) continue;
            hole_xy(legal[i].to, &x, &y);
            light(x, y, 0.65f);
            hole_xy((sel + legal[i].to) / 2, &x, &y);
            ui_mark_ring(x, y, 0.94f * cell);
        }
    }

    for (int row = 0; row < YOT_H; row++)       /* from the top of the screen down: a stick stands before the row above */
        for (int col = 0; col < YOT_W; col++) {
            int h = ui.flipped ? YOT_AT(col, row) : YOT_AT(col, YOT_H - 1 - row);
            int who = p->men[0] >> h & 1 ? 0 : p->men[1] >> h & 1 ? 1 : -1;
            if (who < 0 || (lifted && h == drag.from)) continue;
            hole_xy(h, &x, &y);
            float up = h == sel ? 0.12f : 0, k = h == sel ? 1.08f : 1;
            if (h == coming) continue;          /* drawn last, over the others */
            if (still && won == who && anim.on) {   /* the winner's men hop, one after the other */
                float t = (at - move_ms(m) - 45.0f * (col + row)) / 380;
                if (t > 0 && t < 1) up = 0.42f * sinf(ART_PI * t);
            }
            man_at(who, look_of(h), x, y, up, k, 1, 0);
        }

    /* the man taken: it stands until the jumper passes over it, then flies away */
    int gone = !anim.on || m.kind < YOT_JUMP ? -1 : m.kind == YOT_TAKE ? m.to : (m.from + m.to) / 2;
    int out = m.kind == YOT_JUMP ? JUMP_MS / 2 : 0;
    if (gone >= 0 && at < out) {
        hole_xy(gone, &x, &y);
        man_at(!anim.who, look_gone(gone, G.ply - 1), x, y, 0, 1, 1, 0);
    }
    if (coming >= 0) {
        float t = at / (float)ms, e = ui_ease(t), hop = sinf(ART_PI * t);
        int look = look_of(m.to), jump = m.kind == YOT_JUMP;
        hole_xy(m.to, &x, &y);
        x0 = x, y0 = y;
        if (m.kind == YOT_PLACE) {              /* from the hand (no room for the hands: from above) */
            float k = 1;
            double rest = anim.who && ui_upside(1) ? 180 : 0;
            if (ui_trays_on(&T)) {
                hand_xy(anim.who, p->hand[anim.who], &x0, &y0, &deg);
                k = hand_k(anim.who);
            }
            man_at(anim.who, look, x0 + (x - x0) * e, y0 + (y - y0) * e, 0.5f * hop + 0.1f * (1 - t), k + (1 - k) * e, 0,
                   deg + (rest - deg) * e);
        } else {
            hole_xy(m.from, &x0, &y0);
            man_at(anim.who, look, x0 + (x - x0) * e, y0 + (y - y0) * e, (jump ? 0.75f : 0.12f) * hop,
                   1 + (jump ? 0.15f : 0.05f) * hop, 1, 0);
        }
    }
    if (gone >= 0 && at >= out) draw_flying(!anim.who, look_gone(gone, G.ply - 1), gone, (at - out) / (float)FLY_MS);
    if (!mine) { draw_hint(0); return; }

    if (sel >= 0)
        for (int i = 0; i < nlegal; i++) {
            if (legal[i].from != sel || legal[i].kind == YOT_PLACE) continue;
            hole_xy(legal[i].to, &x, &y);
            ui_mark_dot(x, y, (legal[i].kind == YOT_JUMP ? 0.42f : 0.34f) * cell);
        }
    else if (!p->taking && (p->hand[p->side] == YOT_MEN || (drag.on && drag.from == HAND)))   /* the first one: anywhere */
        for (int i = 0; i < nlegal; i++) {
            if (legal[i].kind != YOT_PLACE) continue;
            hole_xy(legal[i].to, &x, &y);
            ui_mark_dot(x, y, 0.24f * cell);
        }
    if (lifted) {
        float back = ui_upside(p->side) ? -1 : 1;
        int look = drag.from == HAND ? p->hand[p->side] % YTA_LOOKS : look_of(drag.from);
        man_at(p->side, look, drag.x, drag.y - back * 0.2f * cell, 0.25f, 1.15f, 1, 0);
    }
    draw_hint(1);
}

/* ---- the pointer ------------------------------------------------------------------------------------------------- */
static void grab(int from, float x, float y)
{
    drag.on = 1;
    drag.from = from;
    drag.moved = 0;
    drag.x = x;
    drag.y = y;
}

static int in_hand(int player, float x, float y)   /* on the player's men in the hand, or near them */
{
    float px = clampf(x, T.b[player].x, T.b[player].x + T.b[player].w - 1);
    float py = clampf(y, T.b[player].y, T.b[player].y + T.b[player].h - 1);
    return ui_trays_on(&T) && hypotf(x - px, y - py) < 0.4f * cell;
}

static void press(float x, float y)
{
    if (status() != GS_PLAY || moving()) return;
    const yotpos *p = yot_pos(&G);
    int h = xy_hole(x, y), i;
    ui_animate();
    if (h < 0) {                                /* a man from the hand, to drag to a hole */
        sel = -1;
        if (!p->taking && p->hand[p->side] && in_hand(p->side, x, y)) grab(HAND, x, y);
        return;
    }
    if (p->taking) {
        if ((i = find(h, h)) >= 0) played(i, 0);
        else ui_sound(SND_DENY);
        return;
    }
    if (p->men[p->side] >> h & 1) {
        for (i = 0; i < nlegal && legal[i].from != h; i++) {}
        if (i == nlegal) { sel = -1; ui_sound(SND_DENY); return; }
        int again = sel == h;
        if (!again) ui_sound_soft(SND_TAP, 0.6f);
        sel = h;
        grab(h, x, y);
        drag.moved = 0;
        if (again) drag.on = 2;                 /* a second tap puts it back */
        return;
    }
    if (sel >= 0) {
        if ((i = find(sel, h)) >= 0) played(i, 0);
        else sel = -1;                          /* elsewhere: the man put back, nothing played */
        return;
    }
    if ((i = find(HAND, h)) >= 0) played(i, 0);
    else ui_sound(SND_DENY);
}

static void motion(float x, float y)
{
    if (!drag.on) return;
    if (!drag.moved && hypotf(x - drag.x, y - drag.y) < 0.18f * cell) return;
    drag.moved = 1;
    drag.x = x;
    drag.y = y;
    ui_animate();
}

static void release(float x, float y)
{
    if (!drag.on) return;
    int again = drag.on == 2;
    drag.on = 0;
    ui_animate();
    if (!drag.moved) {
        if (again) sel = -1;
        return;
    }
    int h = xy_hole(x, y), i = h < 0 || h == drag.from ? -1 : find(drag.from, h);
    if (i >= 0) played(i, 1);
    else if (h >= 0 && h != drag.from) ui_sound(SND_DENY);
}

/* ---- the shell's pictures ---------------------------------------------------------------------------------------- */
/* the men taken (the one on its way not yet); the men in the hand when they have no place on the ground; the steps left
 * before the men are counted once they are few, the men taken by the player who would win then in gold light */
static void bar(int player, box b)
{
    const yotpos *p = yot_pos(&G);
    int left = YOT_QUIET - p->quiet, n = taken(player);
    if (left <= YOT_SOON && status() == GS_PLAY && p->side == player) b = ui_bar_countdown(b, left);
    if (!ui_trays_on(&T) && p->hand[player]) {
        float x = ui_bar_number(b, t_small[player], p->hand[player]) + 0.35f * ui.unit;
        b.w -= x - b.x;
        b.x = x;
    }
    if (anim.on && anim.who == player && anim.m.kind >= YOT_JUMP && (Sint32)(ui_ms() - anim.t0) < anim.aim + move_ms(anim.m)) n--;
    if (left <= YOT_SOON && status() == GS_PLAY && yot_ahead(p) == player)
        ui_mark_gold_a(b.x + 0.3f * ui.unit, b.y + b.h / 2, 1.1f * ui.unit, 0.9f);
    if (b.w > 0) ui_bar_count(b, t_small[!player], n);
}

/* a pebble; two sticks crossed */
static void token(int player, int size, uint8_t *rgba)
{
    uint8_t *one = player ? malloc((size_t)size * size * 4) : NULL;
    if (!one) { paint_man(0, 2, 0, size, rgba); return; }
    memset(rgba, 0, (size_t)size * size * 4);
    for (int i = 0; i < 2; i++) {
        yta_paint_stick(i ? 2 : 5, 0, size, one);
        art_blend_rot(rgba, size, size, one, size, size, size / 2.0f, size / 2.0f, i ? 40 : -40);
    }
    free(one);
}

/* the menu's card: the holes from close, a pebble in the air over a stick, its way behind it */
static void thumb(int variant, int size, uint8_t *rgba)
{
    (void)variant;
    int f = (int)fmaxf(2, 0.05f * size), n = size - 2 * f;
    float c = n / 3.3f, gx = f + 0.15f * c, gy = f + 0.15f * c;
    uint8_t *o = malloc((size_t)size * size * 4);
    int d = (int)(1.25f * STICK * c) | 1;
    uint8_t *one = malloc((size_t)d * d * 4);
    static const uint8_t WAY[3] = {255, 240, 206};
    if (o && one) {
        art_plank(n, n, f, o);
        yta_ground g = {.o = o, .W = size, .H = size, .x0 = f, .y0 = f, .x1 = size - f, .y1 = size - f, .gx = gx, .gy = gy,
                        .c = c, .cols = 3, .rows = 3, .twigs = 5};
        yta_paint_ground(&g);
        /* {column, row, player, look}: from the top row down; the jumper last */
        static const int8_t LIE[][4] = {{0, 0, 1, 1}, {1, 1, 1, 4}, {0, 2, 0, 3}, {2, 2, 1, 3}};
        for (int i = 0; i < 4; i++) {
            int who = LIE[i][2], s = (int)((who ? 1.12f * STICK : 1.12f * PEBBLE) * c) | 1;
            float x = gx + (LIE[i][0] + 0.5f) * c, y = gy + (LIE[i][1] + 0.5f) * c;
            if (i == 1)                         /* the jump's way, under the men: from the hole on its left */
                for (int k = 0; k < 9; k++) {
                    float t = k / 8.0f * 0.62f;
                    pzk_ball(o, size, size, gx + (0.5f + 2 * t) * c, gy + (1.5f - 2.6f * t * (1 - t)) * c, 0.05f * c, WAY, 0.9f, 0);
                }
            paint_man(who, LIE[i][3], 1, s, one);
            if (who) {
                uint8_t *sh = malloc((size_t)s * s * 4);
                if (sh) {
                    yta_paint_shade(s, sh);
                    art_blend(o, size, size, sh, s, s, (int)(x - s / 2.0f), (int)(y - 0.32f * s));
                }
                free(sh);
                art_blend(o, size, size, one, s, s, (int)(x - s / 2.0f), (int)(y - 0.62f * s));
            } else art_flat_put(o, size, size, one, s, x, y);
        }
        int s = (int)(1.35f * PEBBLE * c) | 1;
        float x = gx + 1.95f * c, y = gy + 0.80f * c;
        paint_man(0, 2, 1, s, one);
        uint8_t *sh = malloc((size_t)s * s * 4);
        if (sh) {
            art_flat_shadow(s, sh);
            for (int i = 0; i < s * s; i++) sh[4 * i + 3] = (uint8_t)(0.6f * sh[4 * i + 3]);
            art_blend(o, size, size, sh, s, s, (int)(x + 0.25f * c - s / 2.0f), (int)(y + 0.62f * c - s / 2.0f));
        }
        free(sh);
        art_blend(o, size, size, one, s, s, (int)(x - s / 2.0f), (int)(y - s / 2.0f));
        memcpy(rgba, o, (size_t)size * size * 4);
    }
    free(o);
    free(one);
}

static int busy(void) { return moving(); }

static const game yote_game = {
    .id = "yote", .order = 90, .variants = 1, .fill = 1,
    .thumb = thumb, .token = token, .start = start, .layout = layout, .draw = draw,
    .press = press, .motion = motion, .release = release, .undo = undo, .turn = turn, .status = status,
    .bar = bar, .script = script, .busy = busy, .history = history,
};
REGISTER_GAME(yote_game)
