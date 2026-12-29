/*
 * Ember Puck (id puckduel) in RetroStone Board: table hockey, in real time, a thumb each (the rules and the physics:
 * puckduel_rules.c, puckduel.h; the pictures and the sounds: puckduel_art.c). The table fills the room (game.fill): on
 * a phone held upright a goal by each player's bar, on a wide screen seat 0's end at the left.
 * The hands: every finger on the table comes with its id (finger()); it belongs to the player on whose half it came
 * down (one person against the device: anywhere), to its lifting; the mallet follows a player's last finger down, a
 * little ahead of the thumb so that it is seen. The mouse is a finger too (press()).
 * The time: ui_play_ms() turned into the physics' steps, whatever the screen's rate; what is drawn lies between the
 * last two. The match waits for its hands (a ring breathes round each mallet that has none): at the start, and
 * whenever it was away (the rules page, the menu, a call): three lamps, and it goes on from the very same puck. It is
 * kept so too (game.snapshot: the whole position, no input). No undo: a real-time game has none.
 * Until the device's owner has once slid the mallet: the glove (ghosthand.h) takes a pale one through the puck, which
 * flies into the far goal; at the start, and in play while no finger is down (tapped, not held: the match goes on).
 * The lamps round the table: gold running round for a goal; a player's half fills with red while the puck stays there
 * too long (then it hops over); at match point the goal in danger beats.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "bots.h"
#include "games/ghosthand.h"
#include "games/puckduel.h"
#include "games/puckduel_art.h"
#include "shell.h"

#define GAP_MS 250                              /* no frame for so long: the match waits */
#define AHEAD 42.0f                             /* the mallet before the thumb */
#define PARTY (3 * PD_HZ)                       /* the lamps running round at the end */
#define LANDED (PD_HZ / 4)                      /* the last goal's digit has come up: the shell's end may begin */

#define SLID 110.0f                             /* a finger so far from where it came down: it has slid the mallet */

static pd_game G;
static ghost_hand hint = {.key = "puckduel/slide"};
static int table_shown = -1;

/* ---- the lights -------------------------------------------------------------------------------------------------- */
#define SPARKS 160
#define RINGS 10
#define TRAIL 26
typedef struct { float x, y, vx, vy, t0, life, size; uint8_t c[3]; } spark;   /* t0, life: steps */
static spark sp[SPARKS];
static int sp_next;
static struct { float x, y, t0, r; uint8_t c[3]; } ring[RINGS];
static int ring_next;
static struct { float x, y, heat; } trail[TRAIL];   /* the puck, every third step, the newest first */
static int ntrail;
static float lit_mallet[2], lit_bumper[2], lit_go;  /* when each was last hit, steps */
static struct { float t0, x, y; int who; } cheer;   /* the last goal */
static struct { float t0, a; } quake;
static struct { pd_mallet m[2]; float px, py; } was;   /* the step before */
static uint32_t dust = 1;                       /* the sparks' own chance: not the match's */

static float rnd(void)
{
    dust = dust * 1664525u + 1013904223u;
    return (float)(dust >> 8) / 16777216.0f;
}

static void heat_colour(float h, uint8_t c[3])  /* 0..1: ember red to yellow-white */
{
    c[0] = 255;
    c[1] = (uint8_t)(112 + 118 * h);
    c[2] = (uint8_t)(48 + 92 * h * h);
}

static void add_spark(float x, float y, float vx, float vy, float life, float size, const uint8_t c[3])
{
    spark *s = &sp[sp_next++ % SPARKS];
    *s = (spark){x, y, vx, vy, (float)G.tick, life * PD_HZ, size, {c[0], c[1], c[2]}};
}

static void add_ring(float x, float y, float r, const uint8_t c[3])
{
    int i = ring_next++ % RINGS;
    ring[i].x = x, ring[i].y = y, ring[i].r = r, ring[i].t0 = (float)G.tick;
    memcpy(ring[i].c, c, 3);
}

static void burst(const pd_event *e, int n, float speed, const uint8_t c[3])   /* fanned round the way it bounces */
{
    float a = atan2f(e->ny, e->nx);
    for (int i = 0; i < n; i++) {
        float b = a + (rnd() + rnd() - 1) * 1.5f, v = speed * (0.35f + 0.65f * rnd());
        add_spark(e->x, e->y, v * cosf(b), v * sinf(b), 0.2f + 0.3f * rnd(), 13 + 11 * rnd(), c);
    }
}

static void clear_lights(void)
{
    memset(sp, 0, sizeof sp);
    memset(ring, 0, sizeof ring);
    ntrail = 0;
    lit_mallet[0] = lit_mallet[1] = lit_bumper[0] = lit_bumper[1] = lit_go = cheer.t0 = quake.t0 = -1e6f;
}

static int alone(void)                          /* the one person's seat against the device, else -1 */
{
    unsigned b = ui_bot_seats() & 3;
    return b == 1 ? 1 : b == 2 ? 0 : -1;
}

/* what the last steps did, shown and heard */
static void take_events(void)
{
    static const uint8_t PALE[3] = {255, 236, 196}, GOLD[3] = {255, 206, 96}, WHITE[3] = {255, 255, 255};
    float heat = pd_glow(&G.p);
    uint8_t hot[3];
    heat_colour(heat, hot);
    for (int i = 0; i < G.nev; i++) {
        const pd_event *e = &G.ev[i];
        float f = clampf(e->force / 3800, 0, 1), loud = 0.12f + 0.88f * f;
        switch (e->kind) {
        case PD_E_HIT:
            pda_sound(PDS_HIT, loud, 0.92f + 0.3f * heat + 0.06f * rnd(), 0);
            lit_mallet[e->who] = f > 0.12f ? (float)e->at : lit_mallet[e->who];
            burst(e, (int)(2 + 18 * f), 700 + 2200 * f, hot);
            if (f > 0.3f) add_ring(e->x, e->y, 70 + 130 * f, PDA_LIGHT[e->who]);
            if (f > 0.75f) quake.t0 = (float)e->at, quake.a = 3.5f * f;
            break;
        case PD_E_WALL:
            pda_sound(PDS_WALL, 0.85f * loud, 0.95f + 0.1f * rnd(), 0);
            burst(e, (int)(1 + 11 * f), 500 + 1500 * f, hot);
            if (f > 0.15f) add_ring(e->x, e->y, 40 + 60 * f, PALE);
            break;
        case PD_E_BUMP:
            pda_sound(PDS_BUMP, 0.35f + 0.65f * f, e->who ? 1.122f : 1, 0);
            lit_bumper[e->who & 1] = (float)e->at;
            burst(e, 10, 1100, GOLD);
            break;
        case PD_E_GOAL: {
            cheer.t0 = (float)e->at, cheer.x = e->x, cheer.y = e->y, cheer.who = e->who;
            quake.t0 = (float)e->at, quake.a = 11;
            pda_sound(PDS_GOAL, 0.9f, 1, 0);
            pda_sound(PDS_CHEER, G.p.phase == PD_OVER ? 1 : 0.5f + 0.4f * heat, 1, 60);
            pd_event out = *e;
            burst(&out, 34, 2300, PDA_LIGHT[e->who]);
            burst(&out, 14, 1500, WHITE);
            ntrail = 0;
            break;
        }
        case PD_E_LAMP: pda_sound(PDS_LAMP, 0.7f, 1, 0); break;
        case PD_E_GO:
            pda_sound(PDS_GO, 0.7f, 1, 0);
            lit_go = (float)e->at;
            add_ring(e->x, e->y, 150, PALE);
            break;
        case PD_E_HOP:
            pda_sound(PDS_HOP, 0.8f, 1, 0);
            add_ring(e->x, e->y, 160, hot);
            ntrail = 0;
            break;
        case PD_E_LAND:
            pda_sound(PDS_LAND, 0.8f, 1, 0);
            add_ring(e->x, e->y, 120, PALE);
            break;
        }
    }
    G.nev = 0;
}

/* ---- the hands --------------------------------------------------------------------------------------------------- */
#define FINGERS 10
static struct { int id, seat; float x, y, x0, y0; } fing[FINGERS];   /* in the table's units, the last one down last */
static int nfing;
static float ahead[2][2];                       /* from the finger to the mallet it holds */

static int finger_of(int seat)                  /* the seat's last finger down; -1 */
{
    for (int i = nfing - 1; i >= 0; i--)
        if (fing[i].seat == seat) return i;
    return -1;
}

static void hands(void)                         /* the mallets follow */
{
    for (int s = 0; s < 2; s++) {
        int i = finger_of(s);
        if (i >= 0) pd_hand(&G, s, fing[i].x + ahead[s][0], fing[i].y + ahead[s][1]);
        else if (G.p.m[s].held && G.p.b[s].level == PD_PERSON) pd_lift(&G, s);
    }
}

/* ---- the time ---------------------------------------------------------------------------------------------------- */
static Uint32 last_ms, last_off;                /* the play clock at the last frame; the time away until then */
static int part;                                /* what is left of a step, in thousandths of it */

static void one_step(void)
{
    memcpy(was.m, G.p.m, sizeof was.m);
    was.px = G.p.px, was.py = G.p.py;
    pd_step(&G);
    take_events();
    if (G.p.phase == PD_PLAY && G.tick % 3 == 0) {
        memmove(trail + 1, trail, (TRAIL - 1) * sizeof trail[0]);
        trail[0].x = G.p.px, trail[0].y = G.p.py, trail[0].heat = pd_glow(&G.p);
        if (ntrail < TRAIL) ntrail++;
    }
    for (int s = 0; s < 2; s++) {               /* a mallet taken off its middle comes under the thumb by and by */
        int i = finger_of(s);
        float want = i < 0 || fing[i].id == -1 ? 0 : s ? AHEAD : -AHEAD;
        ahead[s][0] *= 0.992f;
        ahead[s][1] += (want - ahead[s][1]) * 0.008f;
    }
}

static void steady(void)                        /* nothing between two steps to show */
{
    memcpy(was.m, G.p.m, sizeof was.m);
    was.px = G.p.px, was.py = G.p.py;
    part = 0;
    last_ms = ui_play_ms();
    last_off = ui_ms() - last_ms;
}

static void advance(void)
{
    if (ui_replaying()) { steady(); return; }
    Uint32 now = ui_play_ms(), off = ui_ms() - now, dt = now - last_ms;
    if (off - last_off + 5 > 10) {              /* it was away: it waits for its hands, new ones (within 5 ms: only
                                                 * the clock going on between the two readings) */
        pd_pause(&G);
        nfing = 0;
        steady();
        return;
    }
    if (dt > GAP_MS) {                          /* the device was: it waits (a finger still down takes it up) */
        pd_pause(&G);
        if (G.p.phase == PD_OVER) G.tick += PARTY, G.p.timer += PARTY;
        steady();
        hands();
        return;
    }
    last_ms = now;
    for (part += (int)dt * PD_HZ; part >= 1000; part -= 1000) {
        hands();
        one_step();
    }
}

/* ---- the shell's bot --------------------------------------------------------------------------------------------- */
int puckduel_unknown(void)
{
    for (int s = 0; s < 2; s++)
        if (ui_bot_seats() >> s & 1 && G.p.b[s].level == PD_PERSON) return s;
    return -1;
}

int puckduel_show(const char *move) { return move[0] == 'b' && pd_script(&G, move); }

/* ---- the position ------------------------------------------------------------------------------------------------ */
static void start(int v)
{
    G.brain = pd_brain;
    pd_new(&G, v, (uint32_t)ui_random(1 << 30), ui_bot_seats());
    nfing = 0;
    memset(ahead, 0, sizeof ahead);
    clear_lights();
    steady();
}

static int status(void)
{
    int w = pd_winner(&G.p);
    return w >= 0 ? gs_win(w) : GS_PLAY;
}

static int turn(void) { return -1; }            /* nobody's: both play */
static int busy(void) { return G.p.phase == PD_OVER && G.p.timer < LANDED; }

/* pd_script's words; the time that goes by (r) as on the screen, lights and all */
static int script(const char *s)
{
    int ok = 1;
    while (ok && *s) {
        while (*s == ' ') s++;
        if (*s == 'r' && s[1] >= '0' && s[1] <= '9') {
            int ms = atoi(s + 1);
            if (ms > 3600000) ms = 3600000;
            for (int i = (int)((int64_t)ms * PD_HZ / 1000); i > 0; i--) one_step();
            while (*s && *s != ' ') s++;
            continue;
        }
        const char *e = s;
        while (*e && *e != ' ') e++;
        size_t n = (size_t)(e - s);
        char *w = malloc(n + 1);
        if (!w) return 0;
        memcpy(w, s, n);
        w[n] = 0;
        ok = pd_script(&G, w);
        free(w);
        s = e;
    }
    steady();
    return ok;
}

static int snapshot(char *out, int cap)
{
    static pd_game g;
    g = G;
    pd_pause(&g);                               /* it comes back waiting for its hands */
    return pd_write(&g.p, out, cap);
}

/* ---- the layout -------------------------------------------------------------------------------------------------- */
static pda_view V;                              /* the table on the screen, before it shakes */
static float bx, by, sx0, sy0;                  /* the picture's corner; the shake, pixels */
static int bw, bh, made_v = -1, dm, dp, db, mw, mh;
static float made_k;
static SDL_Texture *t_table, *t_mouth, *t_mallet[2], *t_puck[2], *t_bumper, *t_glow, *t_ring, *t_streak, *t_bulb[2];

static void tex(SDL_Texture **t, int w, int h, const uint8_t *o)
{
    ui_free(t);
    *t = ui_tex(w, h, o);
}

static void paint_bulb(int on, int size, uint8_t *o)   /* a lamp in the bars and the frame */
{
    art_disc(size, on ? (const uint8_t[3]){255, 206, 96} : (const uint8_t[3]){52, 38, 28}, 1, 0, o);
    float r = size / 2.0f;
    for (int y = 0; y < size; y++)
        for (int x = 0; x < size; x++) {
            float d = hypotf(x + 0.5f - 0.72f * r, y + 0.5f - 0.66f * r) / r, k = on ? 1.12f - 0.3f * d : 0.7f + 0.5f * d;
            uint8_t *p = o + 4 * (y * size + x);
            for (int i = 0; i < 3; i++) p[i] = (uint8_t)clampf(p[i] * k + (on ? 90 * clampf(0.5f - d, 0, 1) : 0), 0, 255);
        }
}

static void layout(box b)
{
    float across = PD_W + 2 * PDA_FRAME, along = PD_H + 2 * PDA_FRAME;
    float up = fminf(b.w / across, b.h / along), lie = fminf(b.w / along, b.h / across);
    V.lying = lie > 1.02f * up;
    V.k = fmaxf(up, lie);
    bw = (int)(V.k * (V.lying ? along : across));
    bh = (int)(V.k * (V.lying ? across : along));
    bx = floorf(b.x + (b.w - bw) / 2);
    by = floorf(b.y + (b.h - bh) / 2);
    V.ox = bx + PDA_FRAME * V.k;
    V.oy = by + PDA_FRAME * V.k;
    ui_board_used(bx, by, (float)bw, (float)bh);
    int sig = G.p.table * 2 + V.lying;
    if (made_k != V.k || made_v != sig) {
        pda_view v = {PDA_FRAME * V.k, PDA_FRAME * V.k, V.k, V.lying};
        uint8_t *o = ui_buf(bw, bh);
        pda_table(G.p.table, &v, bw, bh, o);
        tex(&t_table, bw, bh, o);
    }
    if (made_k != V.k) {
        dm = (int)(2 * PD_MALLET * V.k) | 1;
        for (int s = 0; s < 2; s++) {
            pda_mallet(s, dm, ui_buf(dm, dm));
            tex(&t_mallet[s], dm, dm, ui_buf(dm, dm));
        }
        dp = (int)(2 * PD_PUCK * V.k) | 1;
        for (int s = 0; s < 2; s++) {
            pda_puck((float)s, dp, ui_buf(dp, dp));
            tex(&t_puck[s], dp, dp, ui_buf(dp, dp));
        }
        db = (int)(2 * PD_BUMPER * V.k) | 1;
        pda_bumper(db, ui_buf(db, db));
        tex(&t_bumper, db, db, ui_buf(db, db));
        mw = (int)(2 * (PD_GOAL + 12) * V.k);
        mh = (int)(0.86f * PDA_FRAME * V.k);
        pda_mouth(V.k, mw, mh, ui_buf(mw, mh));
        tex(&t_mouth, mw, mh, ui_buf(mw, mh));
        int g = (int)clampf(200 * V.k, 32, 256);
        pda_glow(g, ui_buf(g, g));
        tex(&t_glow, g, g, ui_buf(g, g));
        g = (int)clampf(320 * V.k, 48, 320);
        pda_ring(g, ui_buf(g, g));
        tex(&t_ring, g, g, ui_buf(g, g));
        pda_streak(48, 12, ui_buf(48, 12));
        tex(&t_streak, 48, 12, ui_buf(48, 12));
        for (int i = 0; i < 2; i++) {
            g = (int)fmaxf(6, 0.36f * ui.unit);
            paint_bulb(i, g, ui_buf(g, g));
            tex(&t_bulb[i], g, g, ui_buf(g, g));
        }
    }
    made_k = V.k;
    made_v = sig;
    table_shown = G.p.table;
}

static void xy(float x, float y, float *px, float *py)   /* a point of the table on the screen */
{
    if (ui.flipped) x = PD_W - x, y = PD_H - y;
    pda_at(&V, x, y, px, py);
    *px += sx0;
    *py += sy0;
}

static void back(float px, float py, float *x, float *y)   /* and the other way */
{
    float a = (px - V.ox) / V.k, b = (py - V.oy) / V.k;
    *x = V.lying ? b : a;
    *y = V.lying ? PD_H - a : b;
    if (ui.flipped) *x = PD_W - *x, *y = PD_H - *y;
}

static float angle(float vx, float vy)          /* a direction of the table's on the screen, degrees */
{
    if (ui.flipped) vx = -vx, vy = -vy;
    return (V.lying ? atan2f(vx, -vy) : atan2f(vy, vx)) * 180 / ART_PI;
}

/* ---- drawing ----------------------------------------------------------------------------------------------------- */
static void tint(SDL_Texture *t, const uint8_t c[3], float a, int add)
{
    SDL_SetTextureBlendMode(t, add ? SDL_BLENDMODE_ADD : SDL_BLENDMODE_BLEND);
    SDL_SetTextureColorMod(t, c[0], c[1], c[2]);
    SDL_SetTextureAlphaMod(t, (Uint8)(255 * clampf(a, 0, 1)));
}

static void glow(float x, float y, float r, const uint8_t c[3], float a)   /* light added, r units wide */
{
    if (a <= 0.004f) return;
    float px, py;
    xy(x, y, &px, &py);
    tint(t_glow, c, a, 1);
    ui_put_c(t_glow, px, py, 2 * r * V.k, 2 * r * V.k);
}

static void ring_at(float x, float y, float r, const uint8_t c[3], float a)
{
    if (a <= 0.004f) return;
    float px, py;
    xy(x, y, &px, &py);
    tint(t_ring, c, a, 1);
    ui_put_c(t_ring, px, py, 2 * r * V.k, 2 * r * V.k);
}

static const uint8_t RED[3] = {255, 62, 36}, AMBER[3] = {255, 190, 90}, CREAM[3] = {255, 240, 208}, DARK[3] = {0, 0, 0};

static void draw_mouths(float now)
{
    for (int s = 0; s < 2; s++) {
        float gx = pd_goal_x(&G.p, s), px, py, y = s ? -0.43f * PDA_FRAME : PD_H + 0.43f * PDA_FRAME;
        xy(gx, y, &px, &py);
        int far = s ^ ui.flipped;               /* at the top of the screen (lying: at the right) */
        ui_put_rot(t_mouth, px, py, (float)mw, (float)mh, (V.lying ? 90 : 0) + (far ? 0 : 180));
        float dy = s ? 0 : PD_H;
        glow(gx, dy + (s ? -20 : 20), 190, PDA_LIGHT[s], 0.16f);   /* its keeper's light, faint */
        if (G.p.score[!s] == PD_WINS - 1 && G.p.phase != PD_OVER) {   /* match point: it beats */
            float b = 0.5f + 0.5f * sinf(now * 6.2831853f / (0.8f * PD_HZ));
            glow(gx, dy, 330, RED, 0.25f + 0.4f * b * b);
        }
    }
}

/* the lamps set in the frame, all round: LAMPS of them, 0 the middle of the top, clockwise */
#define LAMPS 44
static void lamp_at(int i, float *x, float *y)
{
    float e = PDA_FRAME * 0.5f, w = PD_W + 2 * e, h = PD_H + 2 * e, d = (i + 0.5f) / LAMPS * 2 * (w + h) + w / 2;
    d = fmodf(d, 2 * (w + h));
    if (d < w) *x = d, *y = 0;
    else if (d < w + h) *x = w, *y = d - w;
    else if (d < 2 * w + h) *x = 2 * w + h - d, *y = h;
    else *x = 0, *y = 2 * (w + h) - d;
    *x -= e;
    *y -= e;
}

static void draw_lamps(float now)
{
    const pd_pos *p = &G.p;
    float since = now - cheer.t0, party = p->phase == PD_OVER ? PARTY : PD_GOAL_ON;
    float burn = p->phase == PD_PLAY ? clampf((float)(p->side_t - PD_BURN_SOON) / (PD_BURN - PD_BURN_SOON), 0, 1) : 0;
    for (int i = 0; i < LAMPS; i++) {
        float x, y, px, py;
        lamp_at(i, &x, &y);
        if ((y < 0 || y > PD_H) && fabsf(x - pd_goal_x(p, y < 0)) < PD_GOAL + 25) continue;   /* the goal is there */
        const uint8_t *c = AMBER;
        float a = 0.10f, d = 15;
        if (since >= 0 && since < party) {      /* running round from the goal, both ways */
            float t = since / PD_HZ, k = fabsf(y - cheer.y) / PD_H, w = sinf((k * 5 - t * 3.2f) * 6.2831853f);
            c = PDA_LIGHT[cheer.who];
            if (t * 2.6f > k) a = (0.35f + 0.65f * clampf(w * 2, 0, 1)) * clampf((party - since) / 60, 0, 1);
        } else if (burn > 0 && (y > PD_H / 2) == (p->side == 0) && fabsf(y - PD_H / 2) / (PD_H / 2 + 30) < burn * 1.05f) {
            c = RED;
            a = 0.75f + 0.25f * sinf(now * 0.12f);
        }
        xy(x, y, &px, &py);
        tint(t_glow, DARK, 0.45f, 0);
        ui_put_c(t_glow, px, py, 34 * V.k, 34 * V.k);
        tint(t_glow, c, 0.35f + 0.65f * a, 0);
        ui_put_c(t_glow, px, py, 1.7f * d * V.k, 1.7f * d * V.k);
        if (a > 0.12f) glow(x, y, 62, c, 0.75f * a);
    }
}

static void shadow(float px, float py, float d, float lift, float a)
{
    tint(t_glow, DARK, a, 0);
    ui_put_c(t_glow, px + 0.07f * d + lift * 0.5f, py + 0.10f * d + lift, 1.5f * d, 1.5f * d);
}

static void draw_trail(float x, float y)
{
    uint8_t c[3];
    for (int i = ntrail - 1; i >= 0; i--) {
        float k = 1 - (float)(i + 1) / (TRAIL + 1), nx = i ? trail[i - 1].x : x, ny = i ? trail[i - 1].y : y;
        float l = hypotf(nx - trail[i].x, ny - trail[i].y), px, py, qx, qy;
        if (l < 2 || l > 160) continue;         /* as long as it is fast */
        heat_colour(trail[i].heat, c);
        xy(trail[i].x, trail[i].y, &px, &py);
        xy(nx, ny, &qx, &qy);
        float w = 2 * PD_PUCK * V.k * (0.35f + 0.75f * k), sl = clampf(l / 28, 0, 1);
        tint(t_glow, c, (0.16f + 0.34f * trail[i].heat) * k * sl, 0);   /* (laid on: added to blue it is green) */
        ui_put_rot(t_glow, (px + qx) / 2, (py + qy) / 2, w + 1.6f * l * V.k, w, angle(nx - trail[i].x, ny - trail[i].y));
    }
}

static void draw_puck(float x, float y, float now)
{
    const pd_pos *p = &G.p;
    float heat = pd_glow(p), px, py, lift = 0, size = 1, a = 1;
    uint8_t c[3];
    if (p->phase == PD_OVER || p->phase == PD_SCORED) {   /* it slides into the goal and is gone */
        a = 1 - (float)p->timer / 40;
        if (a <= 0) return;
    }
    if (p->phase == PD_HOP) {
        float f = clampf(((float)p->timer + part / 1000.0f) / PD_HOP_ON, 0, 1);
        x = p->fx + (p->px - p->fx) * f;
        y = p->fy + (p->py - p->fy) * f;
        size = 1 + 0.75f * sinf(ART_PI * f);
        lift = (size - 1) * 90 * V.k;
        if (p->fx == p->px && p->fy == p->py) a = clampf((f - 0.5f) * 8, 0, 1);   /* (a face-off: out of the air) */
    }
    float burn = p->phase == PD_PLAY && p->side_t > PD_BURN_SOON ? 0.5f + 0.5f * sinf(now * 0.13f) : 0;
    heat_colour(heat, c);
    draw_trail(x, y);
    xy(x, y, &px, &py);
    float d = dp * size;
    shadow(px, py, d, lift, 0.55f * a);
    float gr = 100 + 90 * heat + 40 * burn, ga = (0.22f + 0.45f * heat + 0.4f * burn) * a;
    tint(t_glow, c, 0.8f * ga, 0);
    ui_put_c(t_glow, px, py, 2 * gr * V.k, 2 * gr * V.k);
    glow(x, y, gr, c, 0.4f * ga);
    for (int i = 0; i < 2; i++) {
        float k = i ? fmaxf(heat, 0.8f * burn) : 1;
        if (k <= 0) continue;
        SDL_SetTextureAlphaMod(t_puck[i], (Uint8)(255 * k * a));
        ui_put_c(t_puck[i], px, py - lift * 0.4f, d, d);
    }
}

static void draw_mallet(int s, float x, float y, float now)
{
    float px, py, hit = 1 - (now - lit_mallet[s]) / 42;
    xy(x, y, &px, &py);
    shadow(px, py, (float)dm, 0, 0.6f);
    if (hit > 0 && hit <= 1) glow(x, y, 190, PDA_LIGHT[s], 0.55f * hit);
    ui_put_c(t_mallet[s], px, py, (float)dm, (float)dm);
    if (hit > 0 && hit <= 1) ring_at(x, y, PD_MALLET * 1.12f, PDA_LIGHT[s], hit);
}

static void draw_sparks(float now)
{
    for (int i = 0; i < SPARKS; i++) {
        const spark *s = &sp[i];
        float t = now - s->t0;
        if (s->life <= 0 || t < 0 || t >= s->life) continue;
        float sec = t / PD_HZ, drag = 5, k = expf(-drag * sec), f = 1 - t / s->life, px, py;
        float x = s->x + s->vx * (1 - k) / drag, y = s->y + s->vy * (1 - k) / drag;
        xy(x, y, &px, &py);
        float v = hypotf(s->vx, s->vy) * k, l = clampf(v * 0.03f, s->size, 90) * V.k;
        tint(t_streak, s->c, 1.2f * f, 1);
        ui_put_rot(t_streak, px, py, l, fmaxf(2, s->size * V.k * 0.8f), angle(s->vx, s->vy));
    }
    for (int i = 0; i < RINGS; i++) {
        float f = (now - ring[i].t0) / 60;
        if (ring[i].r <= 0 || f < 0 || f >= 1) continue;
        ring_at(ring[i].x, ring[i].y, ring[i].r * (0.35f + 0.65f * sqrtf(f)), ring[i].c, 0.8f * (1 - f) * (1 - f));
    }
}

/* which way up a player reads the table */
static double reads(int s)
{
    int far = s ^ ui.flipped, people = !(ui_bot_seats() & 3);
    if (V.lying) return people ? (far ? -90 : 90) : 0;
    return far && (people || ui.f2f) ? 180 : 0;
}

static void draw_score(float since)             /* after a goal: each player's, on their half */
{
    float in = clampf(since / 24, 0, 1), out = clampf((PD_GOAL_ON - since) / 50, 0, 1);
    if (G.p.phase == PD_OVER) out = 1;
    float h = floorf(330 * V.k);
    for (int s = 0; s < 2; s++) {
        float px, py, x = PD_W / 2, y = PD_H / 2 + (s ? -330 : 330), pop = s == cheer.who ? 1 : 0;
        if (pop) glow(x, y, 330, PDA_LIGHT[s], 0.6f * out * in);
        xy(x, y, &px, &py);
        float jump = pop ? -26 * V.k * sinf(ART_PI * clampf(since / 40, 0, 1)) : 0;
        int n = G.p.score[s] - (pop && in < 0.5f);
        if (in * out < 0.35f) continue;         /* (the digits have no fading when turned) */
        double deg = reads(s);
        ui_number_rot(px + 0.02f * h, py + jump + 0.03f * h, h, n, 0, deg);
        ui_number_rot(px, py + jump, h, n, 1, deg);
    }
}

/* the hands awaited (the table in half light: draw()): a ring breathing round each mallet that has no thumb on it */
static void draw_waiting(void)
{
    float t = (float)(ui_ms() % 1500) / 1500;
    for (int s = 0; s < 2; s++) {
        if (G.p.b[s].level != PD_PERSON || ui_bot_seats() >> s & 1) continue;
        const pd_mallet *m = &G.p.m[s];
        float px, py;
        xy(m->x, m->y, &px, &py);
        ui_put_c(t_mallet[s], px, py, (float)dm, (float)dm);
        if (m->held) { ring_at(m->x, m->y, 1.25f * PD_MALLET, PDA_LIGHT[s], 0.9f); continue; }
        for (int i = 0; i < 2; i++) {
            float f = fmodf(t + 0.5f * i, 1);
            ring_at(m->x, m->y, (1.05f + 1.15f * f) * PD_MALLET, CREAM, 0.95f * (1 - f));
        }
        float b = 0.5f + 0.5f * sinf(t * 6.2831853f);   /* a fingertip on the knob */
        tint(t_glow, CREAM, 0.55f + 0.45f * b, 0);
        ui_put_c(t_glow, px, py, 1.05f * PD_MALLET * V.k * (1 + 0.12f * b), 1.05f * PD_MALLET * V.k * (1 + 0.12f * b));
    }
}

/* the glove: down on the mallet, a slide through the puck, the puck into the far goal (all of it pale) */
static void show_how(void)
{
    enum { CYCLE = 3100, SLIDE = 380, AWAY = 520 };
    const pd_pos *p = &G.p;
    int free[2], ms;
    for (int s = 0; s < 2; s++)
        free[s] = !(ui_bot_seats() >> s & 1) && finger_of(s) < 0 && (p->phase == PD_READY || p->phase == PD_PLAY);
    ms = gh_ms(&hint, (free[0] || free[1]) && !ui_over());
    if (ms < 0) return;
    ms %= CYCLE;
    float on = gh_go(ms, 0, 400) * (1 - gh_go(ms, 1900, 2300)), down = gh_go(ms, GH_TAP - 100, GH_TAP) * (1 - gh_go(ms, 1700, 1850));
    float go = gh_go(ms, GH_TAP + 180, GH_TAP + 180 + SLIDE);
    for (int s = 0; s < 2; s++) {
        if (!free[s]) continue;
        float up = s ? 1 : -1, x = p->m[s].x, y = p->m[s].y, dx = 0, dy = 260 * up, px, py;
        int lies = (p->py > PD_H / 2) == !s && hypotf(p->pvx, p->pvy) < 40 && (p->py - y) * up > 60;   /* there to be hit */
        if (lies) {
            float l = hypotf(p->px - x, p->py - y);
            dx = (p->px - x) / l * 260;
            dy = (p->py - y) / l * 260;
            float f = (ms - GH_TAP - 180 - SLIDE / 2) / (float)AWAY;
            if (f > 0 && f < 1) {
                xy(p->px + (pd_goal_x(p, !s) - p->px) * f, p->py + ((s ? PD_H : 0) - p->py) * f, &px, &py);
                SDL_SetTextureAlphaMod(t_puck[0], (Uint8)(190 * (1 - f * f)));
                ui_put_c(t_puck[0], px, py, (float)dp, (float)dp);
            }
        }
        xy(x + dx * go, y + dy * go, &px, &py);
        if (go > 0) {
            SDL_SetTextureAlphaMod(t_mallet[s], (Uint8)(120 * on));
            ui_put_c(t_mallet[s], px, py, (float)dm, (float)dm);
            SDL_SetTextureAlphaMod(t_mallet[s], 255);
        }
        gh_draw(px, py, 2.5f * PD_MALLET * V.k, down, on, (float)reads(s));
    }
}

static void draw_count(void)
{
    int on = G.p.timer / PD_COUNT_ON;
    for (int i = 0; i < 3; i++) {
        float x = PD_W / 2 + (i - 1) * 105.0f, px, py;
        xy(x, PD_H / 2, &px, &py);
        tint(t_glow, DARK, 0.6f, 0);
        ui_put_c(t_glow, px, py, 120 * V.k, 120 * V.k);
        SDL_Texture *b = t_bulb[i <= on];
        ui_put_c(b, px, py, 62 * V.k, 62 * V.k);
        if (i <= on) glow(x, PD_H / 2, 110, AMBER, 0.7f);
    }
}

static void draw(void)
{
    if (table_shown != G.p.table) layout((box){bx, by, (float)bw, (float)bh});   /* (a match kept on another one) */
    advance();
    const pd_pos *p = &G.p;
    float f = part / 1000.0f, now = (float)G.tick + f, q = (now - quake.t0) / 60;
    sx0 = sy0 = 0;
    if (q >= 0 && q < 1) {                      /* a hard knock, a goal: the table shakes */
        float a = quake.a * V.k * (1 - q) * (1 - q);
        sx0 = a * sinf(now * 0.55f);
        sy0 = a * cosf(now * 0.71f);
    }
    SDL_Rect all = {(int)bx, (int)by, bw, bh};
    Uint8 light = p->phase == PD_READY ? 150 : 255;
    SDL_SetTextureColorMod(t_table, light, light, light);
    ui_put(t_table, bx + sx0, by + sy0, (float)bw, (float)bh);
    SDL_RenderSetClipRect(ui.r, &all);          /* no light on the players' bars */
    draw_mouths(now);
    draw_lamps(now);
    float since = now - cheer.t0;
    if (since >= 0 && since < 150) {            /* the goal's own light */
        float a = 1 - since / 150;
        glow(cheer.x, cheer.y, 620, PDA_LIGHT[cheer.who], 0.8f * a);
        glow(cheer.x, cheer.y, 260, CREAM, 0.9f * a * a);
    }
    if (p->phase == PD_OVER && pd_winner(p) >= 0) {   /* the winner's mallet (the goal it scored in is the loser's) */
        const pd_mallet *m = &p->m[pd_winner(p)];
        float gx, gy;
        xy(m->x, m->y, &gx, &gy);
        ui_mark_gold(gx, gy, 5 * PD_MALLET * V.k);
    }
    float x = p->px, y = p->py;                 /* between the last two steps */
    if (hypotf(x - was.px, y - was.py) < 80) x = was.px + (x - was.px) * f, y = was.py + (y - was.py) * f;
    int air = p->phase == PD_HOP;
    if (!air) draw_puck(x, y, now);
    float bmx, bmy;
    for (int i = 0; pd_bumper(p->table, i, &bmx, &bmy); i++) {
        float px, py, hit = 1 - (now - lit_bumper[i]) / 50, k = hit > 0 && hit <= 1 ? hit : 0;
        xy(bmx, bmy, &px, &py);
        shadow(px, py, (float)db, 0, 0.6f);
        ui_put_c(t_bumper, px, py, db * (1 + 0.14f * k), db * (1 + 0.14f * k));
        glow(bmx, bmy, 210, AMBER, 0.9f * k);
    }
    for (int s = 0; s < 2; s++) {
        const pd_mallet *m = &p->m[s];
        draw_mallet(s, was.m[s].x + (m->x - was.m[s].x) * f, was.m[s].y + (m->y - was.m[s].y) * f, now);
    }
    if (air) draw_puck(x, y, now);
    draw_sparks(now);
    if (p->phase == PD_SCORED || (p->phase == PD_OVER && since < PARTY)) draw_score(since);
    if (p->phase == PD_READY) draw_waiting();
    if (p->phase == PD_COUNT) draw_count();
    show_how();
    SDL_RenderSetClipRect(ui.r, NULL);
    if (p->phase != PD_OVER || since < PARTY) ui_animate();
}

/* ---- the fingers ------------------------------------------------------------------------------------------------- */
static void finger(int id, int phase, float px, float py)
{
    int i = 0;
    float x, y;
    sx0 = sy0 = 0;
    back(px, py, &x, &y);
    while (i < nfing && fing[i].id != id) i++;
    if (phase == FINGER_UP || (phase == FINGER_DOWN && i < nfing)) {
        if (i < nfing) {
            memmove(fing + i, fing + i + 1, (size_t)(nfing - i - 1) * sizeof fing[0]);
            nfing--;
        }
        i = nfing;
    }
    if (phase == FINGER_UP) { hands(); return; }
    if (i == nfing) {                           /* down (or still down since before a pause) */
        int me = alone(), s = me >= 0 ? me : y > PD_H / 2 ? 0 : 1;
        if (nfing == FINGERS || ui_bot_seats() >> s & 1) return;
        fing[nfing].id = id;
        fing[nfing].x0 = x;
        fing[nfing].y0 = y;
        fing[nfing++].seat = s;
        float dx = G.p.m[s].x - x, dy = G.p.m[s].y - y;   /* on the mallet: taken where it was touched */
        int on = hypotf(dx, dy) < 1.35f * PD_MALLET;
        ahead[s][0] = on ? dx : 0;
        ahead[s][1] = on ? dy : id == -1 ? 0 : s ? AHEAD : -AHEAD;
    }
    fing[i].x = x;
    fing[i].y = y;
    if (hypotf(x - fing[i].x0, y - fing[i].y0) > SLID) gh_learnt(&hint);
    hands();
}

static void press(float x, float y) { finger(-1, FINGER_DOWN, x, y); }
static void motion(float x, float y)
{
    for (int i = 0; i < nfing; i++)             /* (a mouse with no button down: nothing) */
        if (fing[i].id == -1) { finger(-1, FINGER_MOVE, x, y); return; }
}
static void release(float x, float y) { finger(-1, FINGER_UP, x, y); }

/* ---- the shell's pictures ---------------------------------------------------------------------------------------- */
static void bar(int player, box b)              /* seven lamps, one lit a goal */
{
    ui_bar_wins(b, t_bulb[1], G.p.score[player], PD_WINS);
}

static void token(int player, int size, uint8_t *rgba)
{
    int d = (int)(0.92f * size) | 1;
    uint8_t *m = malloc((size_t)d * d * 4);
    memset(rgba, 0, (size_t)size * size * 4);
    if (!m) return;
    pda_mallet(player & 1, d, m);
    art_flat_put(rgba, size, size, m, d, size / 2.0f, size / 2.0f);
    free(m);
}

static void put(uint8_t *o, int w, int h, const pda_view *v, float x, float y, float r, int what, float heat)
{
    int d = (int)(2 * r * v->k) | 1;            /* what: 0, 1 a mallet, 2 the puck, 3 a bumper */
    uint8_t *m = malloc((size_t)d * d * 4);
    if (!m) return;
    if (what < 2) pda_mallet(what, d, m);
    else if (what == 2) pda_puck(heat, d, m);
    else pda_bumper(d, m);
    float px, py;
    pda_at(v, x, y, &px, &py);
    art_flat_put(o, w, h, m, d, px, py);
    free(m);
}

static void put_mouth(uint8_t *o, int w, int h, const pda_view *v, float gx, int top)
{
    int gw = (int)(2 * (PD_GOAL + 12) * v->k), gh = (int)(0.86f * PDA_FRAME * v->k);
    if (gw < 2 || gh < 2) return;
    uint8_t *m = malloc((size_t)gw * gh * 4);
    if (!m) return;
    pda_mouth(v->k, gw, gh, m);
    float px, py;
    pda_at(v, gx, top ? 0 : PD_H, &px, &py);
    art_blend_rot(o, w, h, m, gw, gh, px, py + (top ? -gh / 2.0f : gh / 2.0f), top ? 0 : 180);
    free(m);
}

/* the menu's card: a shot at the top goal, seen from close; the picker's: each table whole */
static void thumb(int variant, int size, uint8_t *rgba)
{
    int menu = variant < 0, t = menu ? PD_PLAIN : variant >= PD_TABLES ? 0 : variant;
    float tall = PD_H + 2 * PDA_FRAME, wide = PD_W + 2 * PDA_FRAME;
    pda_view v = {0, 0, menu ? size / wide : size / tall, 0};
    int w = menu ? size : (int)(wide * v.k), h = size;
    v.ox = v.oy = PDA_FRAME * v.k;
    uint8_t *o = malloc((size_t)w * h * 4);
    if (!o) return;
    memset(rgba, 0, (size_t)size * size * 4);
    if (menu) {                                 /* the picture taller than the card, cut at its foot */
        int all = (int)(tall * v.k);
        uint8_t *whole = malloc((size_t)w * all * 4);
        if (!whole) { free(o); return; }
        pda_table(t, &v, w, all, whole);
        memcpy(o, whole, (size_t)w * h * 4);
        free(whole);
    } else pda_table(t, &v, w, h, o);
    float s = t == PD_SLIDING ? 120 : 0;
    put_mouth(o, w, h, &v, PD_W / 2 + s, 1);
    if (!menu) put_mouth(o, w, h, &v, PD_W / 2 - s, 0);
    float x, y;
    for (int i = 0; pd_bumper(t, i, &x, &y); i++) put(o, w, h, &v, x, y, PD_BUMPER, 3, 0);
    uint8_t c[3];
    if (menu) {
        float px, py, ux = -0.42f, uy = -0.907f;   /* the puck just struck, its trail and its sparks */
        heat_colour(0.75f, c);
        for (int i = 14; i >= 0; i--) {
            pda_at(&v, 500 - ux * i * 22, 440 - uy * i * 22, &px, &py);
            pda_shine(o, w, h, px, py, (75 - 3 * i) * v.k * 1.2f, c, 0.42f * (1 - i / 15.0f));
        }
        pda_at(&v, 500, 440, &px, &py);
        pda_shine(o, w, h, px, py, 230 * v.k, c, 0.75f);
        put(o, w, h, &v, 300, 190, PD_MALLET * 1.15f, 1, 0);
        put(o, w, h, &v, 640, 800, PD_MALLET * 1.3f, 0, 0);
        put(o, w, h, &v, 500, 440, PD_PUCK * 1.35f, 2, 0.75f);
        for (int i = 0; i < 16; i++) {
            float a = -1.9f + 1.9f * (art_hash(i, 1) - 0.5f) + (i & 1 ? 2.6f : 0), d = 95 + 150 * art_hash(i, 2);
            pda_at(&v, 540 + d * cosf(a), 530 + d * sinf(a), &px, &py);
            pda_shine(o, w, h, px, py, fmaxf(1.6f, 17 * v.k), (const uint8_t[3]){255, 226, 140}, 1.2f);
        }
    } else {
        heat_colour(0.4f, c);
        float px, py;
        pda_at(&v, 430, 1010, &px, &py);
        pda_shine(o, w, h, px, py, 150 * v.k, c, 0.6f);
        put(o, w, h, &v, 500 + s * 0.8f, 230, PD_MALLET * 1.15f, 1, 0);
        put(o, w, h, &v, 500 - s * 0.8f, 1330, PD_MALLET * 1.15f, 0, 0);
        put(o, w, h, &v, 430, 1010, PD_PUCK * 1.3f, 2, 0.4f);
    }
    art_blend(rgba, size, size, o, w, h, (size - w) / 2, 0);
    free(o);
}

static const game puckduel_game = {
    .id = "puckduel", .order = 483, .variants = PD_TABLES, .fill = 1,
    .thumb = thumb, .token = token, .start = start, .layout = layout, .draw = draw,
    .press = press, .motion = motion, .release = release, .turn = turn, .status = status,
    .bar = bar, .script = script, .busy = busy, .finger = finger, .snapshot = snapshot,
};
REGISTER_GAME(puckduel_game)
