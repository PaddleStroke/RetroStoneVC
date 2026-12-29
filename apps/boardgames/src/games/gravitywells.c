/*
 * Crooked Sky (id gravitywells) in RetroStone Board: a night sky in the house's walnut frame, two stations, planets
 * between them, and the trails of all the round's probes left in it as light, the older the fainter (the rules, the
 * flight: gravitywells_rules.c, gravitywells.h; the pictures: gravitywells_art.c).
 * Player 0 is amber, player 1 blue (ebony would not show on a night sky). The sky fills the room (game.fill): upright on
 * a phone held upright, lying on a wide screen, player 0 on the left.
 * To aim: a drag anywhere turns the knob before the station: the first bit of a drag is geared down (a hair's correction),
 * a long one catches up with the finger. A tap points there. The aim stays from one probe to the next, a faint knob where
 * the last one was (a tap on it: that aim again). Dots show the first stretch of the path only. The rocket button (or a
 * tap on one's station) fires.
 * The moon's turn: it is dragged, or a tap sets it down; its ring shows how far it pulls; the button ends the turn.
 * Before a first aim, and a first moon, untouched: a hand drags the knob to and fro, or the moon onto the other's last
 * trail, then taps the button; rings close in on the station to be hit.
 * No undo: a probe that missed told something, and that cannot be taken back.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "games/gravitywells.h"
#include "games/gravitywells_art.h"
#include "games/ghosthand.h"
#include "games/pzkit.h"
#include "shell.h"

#define FRAME 0.2f                              /* the frame, units of the shell */
#define KNOB_NEAR 11.0f                         /* the knob from its station: no power, full power (the sky's units) */
#define KNOB_MORE 24.0f
#define TAP_MS 350                              /* a finger down longer than that was no tap */
#define PREVIEW 62                              /* steps of the path shown */
#define PREVIEW_DOT 5
#define SLOW_MS 4000                            /* a flight is shown at its own speed so long, then twice as fast */
#define INTRO_MS 800                            /* a bot's turn: its knob turned, its moon slid */
#define BOOM_MS 1500                            /* a station hit */
#define NIGHT_MS 1000                           /* one sky goes, the next one comes */
#define FADE 0.94f                              /* the trails there dim so with each new probe, and when the moon moved */
#define FADE_MOON 0.8f

static gw_game G;
static gwa_view V, LV;                          /* the sky on the screen; in its own picture */
static box sky_box;
static float bx, by;
static int bw, bh, sw, sh, fr, made_w, made_rot = -1;
static int stale, made_since = -1, painted;     /* the pictures are to be made again; the round they show (its first turn);
                                                 * the turns whose trails are in them */
static SDL_Texture *t_frame, *t_sky, *t_trails, *t_moon, *t_station[2], *t_probe, *t_halo, *t_pip, *t_won[2];
static gwa_layer Tr;

static struct { float ang, pow; int mx, my; } A;    /* the turn's aim (tenths, 1..GW_POW), or the moon's place */
static struct { int on, moved; Uint32 t0; float x0, y0, kx, ky; } F;   /* the finger: where it came down, and the knob (or moon) */
/* the probe shown */
static struct {
    int on, who, over, night;                   /* over: it ended a round; night: another sky follows */
    Uint32 t0;
    gw_pos was;                                 /* before it */
    gw_flight f;
    int16_t path[GW_STEPS + 2][2];
    int since, ply;                             /* its round's first turn, and which turn it was */
    gw_pos begin;
    int live, drawn, landed, rung, near;        /* its trail begun, how far; the sounds made; the step nearest the station */
    int fly, all;                               /* ms */
} S;
static struct { int on; Uint32 t0; gw_move m; float ang, pow; int mx, my; } intro;

/* ---- the game ---------------------------------------------------------------------------------------------------- */
static float ahead(int who) { return who ? 900 : 2700; }

static void aim_new(void)                       /* the turn's first aim: the player's last one in this sky */
{
    const gw_pos *p = &G.p;
    F.on = 0;
    A.mx = p->sky.moon[0];
    A.my = p->sky.moon[1];
    A.ang = p->aim[p->turn][1] ? (float)p->aim[p->turn][0] : ahead(p->turn);
    A.pow = p->aim[p->turn][1] ? (float)p->aim[p->turn][1] : GW_POW / 2.0f;
}

static void calm(void)
{
    S.on = intro.on = 0;
    stale = 1;
    aim_new();
}

static void start(int variant)
{
    gw_game_new(&G, variant, (uint32_t)ui_random(1 << 30));
    calm();
}

static int status(void)
{
    int s = G.p.status;
    return s == GW_PLAY ? GS_PLAY : s == GW_DRAW ? GS_DRAW : gs_win(s - GW_WIN0);
}

static int shown(void)                          /* ms since the probe shown was fired; -1: none */
{
    if (!S.on) return -1;
    int ms = (int)(ui_ms() - S.t0);
    return ms < 0 ? 0 : ms < S.all ? ms : -1;
}
/* whose turn it is, as far as the screen has told: not who starts the next round while the probe still flies */
static int turn(void)
{
    int ms = shown();
    return ms >= 0 && S.over && ms < S.fly ? !S.who : G.p.turn;
}
static int busy(void) { return intro.on || shown() >= 0; }
static int bots_turn(void) { return ui_bot_seats() >> turn() & 1; }

static int step_at(int ms) { return ms < SLOW_MS ? ms * GW_HZ / 1000 : (2 * ms - SLOW_MS) * GW_HZ / 1000; }
static int time_of(int step)
{
    int ms = step * 1000 / GW_HZ;
    return ms <= SLOW_MS ? ms : (ms + SLOW_MS) / 2;
}

/* how much the trails dim as the next probe goes: more when the moon has moved since the last one */
static float fade_now(const gw_pos *p) { return p->ply % GW_CYCLE == 0 && p->ply ? FADE * FADE_MOON : FADE; }

static int play(gw_move m, int animate)
{
    gw_pos was = G.p;
    gw_flight f;
    S.since = G.since;
    S.begin = G.begin;
    if (!gw_game_play(&G, m, &f)) return 0;
    if (!animate) { calm(); return 1; }
    aim_new();
    if (m.moon) {
        if (painted == G.ply - 1) painted++;    /* (no trail of its own) */
        gwa_sound(GWA_SLIDE, 0.9f, 1, 0);
        return 1;
    }
    S.on = 1;
    S.t0 = ui_ms();
    S.was = was;
    S.f = f;
    S.who = was.turn;
    S.over = f.end == GW_HIT;
    S.night = G.p.round != was.round && G.p.status == GW_PLAY;
    S.ply = G.ply - 1;
    S.live = S.drawn = S.landed = S.rung = 0;
    gw_flight g;
    gw_fly(&was.sky, was.turn, m.a, m.b, gw_halo(&was), &g, S.path, GW_STEPS + 2);
    S.near = 0;
    float least = 1e9f;
    for (int i = 0; i <= f.steps; i++) {
        float d = hypotf(S.path[i][0] / 6.4f - was.sky.st[!S.who][0], S.path[i][1] / 6.4f - was.sky.st[!S.who][1]);
        if (d < least) { least = d; S.near = i; }
    }
    S.fly = time_of(f.steps);
    S.all = S.fly + (S.over ? BOOM_MS : f.end == GW_LOST ? 250 : 450) + (S.night ? NIGHT_MS : 0);
    gwa_sound(GWA_LAUNCH, 0.8f, 0.85f + 0.3f * m.b / GW_POW, 0);
    return 1;
}

static int script(const char *s)
{
    while (*s) {
        gw_move m;
        int n;
        if (*s == ' ') { s++; continue; }
        if (!gw_parse(s, &m, &n) || !play(m, 0)) return 0;
        s += n;
    }
    return 1;
}

static int history(int i, char *move, int cap)
{
    if (move && i >= 0 && i < G.ply) gw_name(G.move[i], move, cap);
    return G.ply;
}

/* the game in progress is kept as its turns, not as its input: a finger's long slow drags would be too much of it */
static int snapshot(char *out, int cap)
{
    int n = 0;
    out[0] = 0;
    for (int i = 0; i < G.ply; i++) {
        char m[16];
        gw_name(G.move[i], m, sizeof m);
        int l = (int)strlen(m);
        if (n + l + 2 > cap) return 0;
        if (n) out[n++] = ' ';
        memcpy(out + n, m, (size_t)l + 1);
        n += l;
    }
    return n;
}

const gw_game *gravitywells_live(void) { return &G; }

int gravitywells_show(const char *move)
{
    gw_move m;
    gw_pos p = G.p;
    if (busy() || !gw_parse(move, &m, NULL) || !gw_play(&p, m, NULL)) return 0;
    intro.on = 1;
    intro.t0 = ui_ms();
    intro.m = m;
    intro.ang = A.ang;
    intro.pow = A.pow;
    intro.mx = A.mx;
    intro.my = A.my;
    if (m.moon) return 1;
    if (intro.ang - m.a > 1800) intro.ang -= 3600;   /* the short way round */
    if (m.a - intro.ang > 1800) intro.ang += 3600;
    return 1;
}

static void intro_tick(void)
{
    if (!intro.on) return;
    ui_animate();
    int ms = (int)(ui_ms() - intro.t0);
    if (ms < INTRO_MS) {
        float f = ui_ease(clampf(ms / (0.75f * INTRO_MS), 0, 1));
        if (intro.m.moon) {
            A.mx = (int)(intro.mx + (intro.m.a - intro.mx) * f);
            A.my = (int)(intro.my + (intro.m.b - intro.my) * f);
        } else {
            A.ang = intro.ang + (intro.m.a - intro.ang) * f;
            A.pow = intro.pow + (intro.m.b - intro.pow) * f;
        }
        return;
    }
    intro.on = 0;
    if (play(intro.m, 1) && S.on) S.t0 = intro.t0 + INTRO_MS;   /* on time */
}

/* ---- the pictures ------------------------------------------------------------------------------------------------ */
static void tex(SDL_Texture **t, int w, int h, const uint8_t *o)
{
    ui_free(t);
    *t = ui_tex(w, h, o);
}

static const gw_pos *seen(void)                 /* the position on the screen: the round before, until its night */
{
    int ms = shown();
    return ms >= 0 && !(S.night && ms >= S.all - NIGHT_MS / 2) ? &S.was : &G.p;
}

static void sky_make(const gw_pos *p)
{
    uint8_t *o = ui_buf(sw, sh);
    gwa_sky(o, sw, sh, &LV, &p->sky, p->seed + 31u * (uint32_t)made_since);
    tex(&t_sky, sw, sh, o);
}

/* the trails of the round that began at turn since (as `begin`), up to turn `to`: from its turns, as they came */
static void trails_make(const gw_pos *begin, int since, int to)
{
    static int16_t path[GW_STEPS + 2][2];
    gw_pos p = *begin;
    if (!gwa_layer_new(&Tr, sw, sh)) { ui_free(&t_trails); return; }
    for (int i = since; i < to; i++) {
        gw_move m = G.move[i];
        gw_flight f;
        if (!m.moon) {
            gwa_layer_next(&Tr, fade_now(&p));
            gw_fly(&p.sky, p.turn, m.a, m.b, gw_halo(&p), &f, path, GW_STEPS + 2);
            gwa_trail(&Tr, &LV, path, 0, f.steps, gwa_ink[p.turn], 1);
        }
        if (!gw_play(&p, m, &f)) break;
    }
    painted = to;
    tex(&t_trails, sw, sh, Tr.out);
    if (t_trails) SDL_SetTextureBlendMode(t_trails, SDL_BLENDMODE_ADD);
}

/* the pictures brought to what is shown now: a round's sky, its trails; in a flight, its own trail as far as it is */
static void refresh(int ms, int late)
{
    int flying = ms >= 0 && !late, since = flying ? S.since : G.since, to = flying ? S.ply : G.ply;
    const gw_pos *begin = flying ? &S.begin : &G.begin;
    if (stale || made_since != since) {
        stale = S.live = 0;
        made_since = since;
        sky_make(seen());
        trails_make(begin, since, to);
    } else if (painted != to && !(flying && S.live)) trails_make(begin, since, to);
    if (!flying || !Tr.mask || !t_trails) return;
    if (!S.live) {
        S.live = 1;
        S.drawn = 0;
        gwa_layer_next(&Tr, fade_now(&S.was));
        SDL_UpdateTexture(t_trails, NULL, Tr.out, 4 * sw);
    }
    int step = ms >= S.fly ? S.f.steps : step_at(ms);
    step = step >= S.f.steps ? S.f.steps : step - step % GWA_EACH;   /* (whole stretches: the same picture as trails_make's) */
    if (step > S.drawn) {
        gwa_trail(&Tr, &LV, S.path, S.drawn, step, gwa_ink[S.who], 1);
        S.drawn = step;
        SDL_Rect r = {Tr.x0, Tr.y0, Tr.x1 - Tr.x0, Tr.y1 - Tr.y0};
        if (r.w > 0 && r.h > 0) SDL_UpdateTexture(t_trails, &r, Tr.out + 4 * ((size_t)r.y * sw + r.x), 4 * sw);
    }
    if (S.drawn == S.f.steps) painted = S.ply + 1;
}

static void layout(box b)
{
    fr = (int)fmaxf(3, FRAME * ui.unit);
    float w = b.w - 2 * fr, h = b.h - 2 * fr, up = fminf(w / GW_W, h / GW_H), lie = fminf(w / GW_H, h / GW_W);
    int turned = lie > 1.02f * up, across = (int)(GW_W * fmaxf(up, lie)), along = across * GW_H / GW_W;
    float s = (float)across / GW_W;
    sw = turned ? along : across;
    sh = turned ? across : along;
    bw = sw + 2 * fr;
    bh = sh + 2 * fr;
    bx = floorf(b.x + (b.w - bw) / 2);
    by = floorf(b.y + (b.h - bh) / 2);
    sky_box = (box){bx + fr, by + fr, (float)sw, (float)sh};
    LV = (gwa_view){sw / 2.0f, sh / 2.0f, s, turned + (ui.flipped ? 2 : 0)};
    V = LV;
    V.cx += sky_box.x;
    V.cy += sky_box.y;
    ui_board_used(bx, by, (float)bw, (float)bh);
    if (made_w == sw && made_rot == LV.rot) return;
    made_rot = LV.rot;
    stale = 1;
    if (made_w == sw) return;
    made_w = sw;
    uint8_t *o = ui_buf(bw, bh);
    art_plank(sw, sh, fr, o);
    static const uint8_t night[3] = {4, 5, 14};
    art_tint_rect(o, bw, bh, fr - 2.0f, fr - 2.0f, bw - fr + 2.0f, bh - fr + 2.0f, night, 0.85f);
    tex(&t_frame, bw, bh, o);
    int d = (int)(2 * GW_MOON_R / 10.0f * s) | 1;
    gwa_moon(d, ui_buf(d, d));
    tex(&t_moon, d, d, ui_buf(d, d));
    d = (int)(GW_HALO / 10.0f * s / 0.36f) | 1;
    for (int k = 0; k < 2; k++) {
        gwa_station(k, d, ui_buf(d, d));
        tex(&t_station[k], d, d, ui_buf(d, d));
    }
    d = (int)fmaxf(18, 5.2f * s);
    gwa_probe(d, ui_buf(d, d));
    tex(&t_probe, d, d, ui_buf(d, d));
    d = (int)(28 * s);
    gwa_halo(d, ui_buf(d, d));
    tex(&t_halo, d, d, ui_buf(d, d));
}

/* ---- drawing ----------------------------------------------------------------------------------------------------- */
static void st_xy(const gw_pos *p, int who, float *x, float *y)
{
    gwa_to(&V, p->sky.st[who][0] / 10.0f, p->sky.st[who][1] / 10.0f, x, y);
}

static void ring(float x, float y, float r, const uint8_t rgb[3], float a)   /* r: the sky's units */
{
    SDL_SetTextureColorMod(t_halo, rgb[0], rgb[1], rgb[2]);
    SDL_SetTextureAlphaMod(t_halo, (Uint8)(255 * clampf(a, 0, 1)));
    ui_put_c(t_halo, x, y, 2 * r * V.s, 2 * r * V.s);
}

static pzk_rgba ink(int who, float a)
{
    return (pzk_rgba){gwa_ink[who][0], gwa_ink[who][1], gwa_ink[who][2], (Uint8)(255 * clampf(a, 0, 1))};
}

static void draw_station(const gw_pos *p, int who, float glow)
{
    float x, y;
    st_xy(p, who, &x, &y);
    int d;
    SDL_QueryTexture(t_station[who], NULL, NULL, &d, NULL);
    pzk_dot(x, y, 2 * V.s, (4 + 3 * glow) * V.s, ink(who, 0.35f + 0.4f * glow), 1);
    ring(x, y, gw_halo(p) / 10.0f, gwa_ink[who], 0.75f + 0.25f * glow);
    ui_put_rot(t_station[who], x, y, (float)d, (float)d, 14 * (who ? -1 : 1) + 90 * (V.rot & 1) + (who ? 180 : 0));
}

static void draw_moon(float mx, float my, int lit, int bad)
{
    static const uint8_t PALE[3] = {214, 218, 236}, GOLD[3] = {255, 214, 120}, RED[3] = {255, 84, 60};
    float x, y, d = 2 * GW_MOON_R / 10.0f * V.s;
    gwa_to(&V, mx / 10, my / 10, &x, &y);
    ring(x, y, GW_REACH / 10.0f, bad ? RED : lit ? GOLD : PALE, lit ? 0.9f : 0.3f);
    if (lit && !bad) ui_mark_gold_a(x, y, 2.6f * d, 0.6f + 0.3f * sinf(ui_ms() / 280.0f));
    if (bad) ui_mark_glow(x, y, 2.4f * d);
    ui_put_c(t_moon, x, y, d, d);
}

static void knob_at(float ang, float pow, float *x, float *y)   /* in the sky's units */
{
    float r = KNOB_NEAR + KNOB_MORE * pow / GW_POW, a = ang * ART_PI / 1800;
    const int *s = G.p.sky.st[turn()];
    *x = s[0] / 10.0f + r * cosf(a);
    *y = s[1] / 10.0f + r * sinf(a);
}

/* a number near the station: tenths 1: its last digit after a point */
static void figure(float x, float y, float h, int v, int tenths, int upside)
{
    float e = upside ? -1.0f : 1.0f;
    if (!tenths) { ui_number_rot(x, y, h, v, 1, upside ? 180 : 0); return; }
    float a = ui_number_w(v / 10, h), b = ui_number_w(v % 10, h), dot = 0.32f * h, x0 = x - e * (a + b + dot) / 2;
    ui_number_rot(x0 + e * a / 2, y, h, v / 10, 1, upside ? 180 : 0);
    pzk_dot(x0 + e * (a + 0.5f * dot), y + e * 0.32f * h, 0.16f * h, 0, (pzk_rgba){246, 238, 220, 255}, 0);
    ui_number_rot(x0 + e * (a + dot + b / 2), y, h, v % 10, 1, upside ? 180 : 0);
}

static void draw_aim(const gw_pos *p, int person)
{
    int who = p->turn;
    float sx, sy, kx, ky, x, y;
    st_xy(p, who, &sx, &sy);
    if (p->aim[who][1] && person) {             /* where the last one was */
        knob_at((float)p->aim[who][0], (float)p->aim[who][1], &kx, &ky);
        gwa_to(&V, kx, ky, &x, &y);
        pzk_dot(x, y, 2.6f * V.s, 0, ink(who, 0.35f), 0);
        pzk_dot(x, y, 1.5f * V.s, 0, (pzk_rgba){12, 14, 34, 255}, 0);
    }
    knob_at(A.ang, A.pow, &kx, &ky);
    gwa_to(&V, kx, ky, &x, &y);
    float dx = x - sx, dy = y - sy, l = hypotf(dx, dy), m = GW_MUZZLE / 10.0f * V.s;
    pzk_line(sx + dx / l * m, sy + dy / l * m, x, y, 0.45f * V.s, 0, ink(who, 0.55f), 0);
    /* the path's first stretch: dots a steady time apart, so their distance is the speed */
    int16_t path[PREVIEW + 1][2];
    gw_probe q;
    gw_flight f;
    int n = 0, ang = ((int)lroundf(A.ang) % 3600 + 3600) % 3600, pow = (int)lroundf(A.pow);
    gw_launch(&q, &p->sky, who, ang, pow);
    for (; n <= PREVIEW; n++) {
        path[n][0] = (int16_t)((q.x + (int64_t)GW_W * GW_ONE / 2) / (GW_ONE / 64));
        path[n][1] = (int16_t)((q.y + (int64_t)GW_H * GW_ONE / 2) / (GW_ONE / 64));
        if (gw_step(&q, &p->sky, gw_halo(p), &f)) break;
    }
    int shift = person ? (int)(ui_ms() / 40 % PREVIEW_DOT) : 0;
    for (int i = shift; i < n; i += PREVIEW_DOT) {
        float a, b, k = 1 - (float)i / (PREVIEW + 4);
        gwa_to(&V, path[i][0] / 64.0f, path[i][1] / 64.0f, &a, &b);
        pzk_dot(a, b, fmaxf(2, (0.6f + 0.6f * k) * V.s), 0, (pzk_rgba){255, 250, 236, (Uint8)(235 * k)}, 0);
    }
    float d = (F.on ? 4.2f : 3.6f) * V.s;       /* the knob */
    if (person) ui_mark_gold_a(x, y, 2.3f * d, 0.45f + 0.25f * sinf(ui_ms() / 280.0f));
    pzk_dot(x, y, d, 0, (pzk_rgba){255, 250, 238, 255}, 0);
    pzk_dot(x, y, 0.72f * d, 0, ink(who, 1), 0);
    if (!person) return;
    /* the angle and the power, beside the station */
    float h = fmaxf(3.4f * V.s, 0.3f * ui.unit), side = 15.5f * V.s;
    int up = ui_upside(who);
    float e = up ? -1.0f : 1.0f, lx = sx - e * side, rx = sx + e * side, lo = sky_box.x + 1.5f * h, hi = sky_box.x + sky_box.w - 1.5f * h;
    if (V.rot & 1) {                            /* lying down: above and below it */
        figure(clampf(sx, lo, hi), sy - 10.5f * V.s, h, ang, 1, 0);
        figure(clampf(sx, lo, hi), sy + 10.5f * V.s, h, pow, 0, 0);
        return;
    }
    figure(clampf(lx, lo, hi), sy, h, ang, 1, up);
    figure(clampf(rx, lo, hi), sy, h, pow, 0, up);
}

/* a station struck, ms ago: a flash, rings, sparks in the winner's colour, its panels tumbling away */
static void draw_boom(float x, float y, int loser, int ms)
{
    float t = ms / 1000.0f, f = clampf(ms / (float)BOOM_MS, 0, 1);
    float flash = clampf(1 - t / 0.35f, 0, 1);
    static const uint8_t WHITE[3] = {255, 246, 224};
    pzk_dot(x, y, (3 + 8 * t) * V.s, 14 * V.s, (pzk_rgba){255, 236, 200, (Uint8)(255 * flash)}, 1);
    for (int k = 0; k < 3; k++) {
        float q = clampf((t - 0.12f * k) / 0.95f, 0, 1);
        if (q > 0 && q < 1) ring(x, y, 4 + 34 * ui_ease(q), k == 1 ? WHITE : gwa_ink[!loser], 0.85f * (1 - q));
    }
    for (int k = 0; k < 54; k++) {
        float a = 6.2832f * art_hash(k, 3), v = (8 + 30 * art_hash(k, 4)) * V.s, r = v * (1 - expf(-2.4f * t)) / 1.6f;
        float life = 1 - f / (0.55f + 0.45f * art_hash(k, 5));
        if (life <= 0) continue;
        pzk_rgba c = k % 3 ? ink(k % 3 == 1 ? !loser : loser, life) : (pzk_rgba){255, 240, 200, (Uint8)(255 * life)};
        pzk_dot(x + r * cosf(a), y + r * sinf(a), (0.7f + 0.9f * art_hash(k, 6)) * V.s, 1.1f * V.s, c, 1);
    }
}

static void draw_wreck(float x, float y, int who)   /* what is left of it */
{
    for (int k = 0; k < 11; k++) {
        float a = 6.2832f * art_hash(k, 8), r = (1 + 5.5f * art_hash(k, 9)) * V.s, q = (0.5f + 0.9f * art_hash(k, 10)) * V.s;
        float cx = x + r * cosf(a), cy = y + r * sinf(a), b = 9.42f * art_hash(k, 11);
        pzk_line(cx - q * cosf(b), cy - q * sinf(b), cx + q * cosf(b), cy + q * sinf(b), 0.7f * V.s, 0,
                 k % 2 ? ink(who, 0.55f) : (pzk_rgba){120, 124, 140, 255}, 0);
    }
}

static void draw_flight(int ms)
{
    const gw_flight *f = &S.f;
    int at = step_at(ms < S.fly ? ms : S.fly), since = ms - S.fly;
    if (at > f->steps || since >= 0) at = f->steps;
    float x, y, a, b, ox, oy;
    int p = at > 2 ? at - 2 : 0, q = p + 2 <= f->steps ? p + 2 : f->steps;
    gwa_to(&V, S.path[at][0] / 64.0f, S.path[at][1] / 64.0f, &x, &y);
    gwa_to(&V, S.path[p][0] / 64.0f, S.path[p][1] / 64.0f, &a, &b);
    gwa_to(&V, S.path[q][0] / 64.0f, S.path[q][1] / 64.0f, &ox, &oy);
    int near = !S.over && f->near < gw_halo(&S.was) + 40;
    if (near && at >= S.near) {                 /* so near: the shield rings */
        if (!S.rung) { S.rung = 1; gwa_sound(GWA_PING, 0.9f, 1, 0); }
        float t = clampf((ms - time_of(S.near)) / 600.0f, 0, 1), cx, cy;
        st_xy(&S.was, !S.who, &cx, &cy);
        if (t < 1) ring(cx, cy, gw_halo(&S.was) / 10.0f + 5 * t, gwa_ink[!S.who], 1 - t);
    }
    if (since < 0) {
        double deg = atan2f(oy - b, ox - a) * 180 / ART_PI;
        int d;
        SDL_QueryTexture(t_probe, NULL, NULL, &d, NULL);
        pzk_dot(x, y, V.s, 3.5f * V.s, ink(S.who, 0.8f), 1);
        ui_put_rot(t_probe, x, y, (float)d, (float)d, deg);
        return;
    }
    if (!S.landed) {
        S.landed = 1;
        if (S.over) {                           /* and glad notes going up; the device's hit: sad ones, down */
            int sad = !(ui_bot_seats() >> f->what & 1) && ui_bot_seats() >> !f->what & 1;
            gwa_sound(GWA_BOOM, 1, 1, 0);
            for (int k = 0; k < 3; k++)
                gwa_sound(GWA_PING, 0.6f, sad ? 0.75f - 0.13f * k : 1 + 0.25f * k, 420 + (sad ? 210 : 130) * k);
        }
        else gwa_sound(f->end == GW_CRASH || f->end == GW_ON_MOON ? GWA_CRASH : GWA_FIZZ, 0.9f, f->end == GW_ON_MOON ? 1.5f : 1, 0);
    }
    if (S.over) {
        st_xy(&S.was, f->what, &x, &y);
        draw_boom(x, y, f->what, since);
        return;
    }
    float t = clampf(since / 420.0f, 0, 1);     /* on the ground: dust; burnt out: a last glimmer */
    if (f->end == GW_LOST) return;
    pzk_dot(x, y, 1.5f * V.s, 3 * V.s, (pzk_rgba){255, 220, 160, (Uint8)(255 * (1 - t))}, 1);
    for (int k = 0; k < 9 && f->end != GW_BURNT; k++) {
        float g = 6.2832f * (k + art_hash(k, 21)) / 9, r = (2 + 4 * art_hash(k, 22)) * V.s * ui_ease(t);
        pzk_dot(x + r * cosf(g), y + r * sinf(g), 0.8f * V.s, 0, (pzk_rgba){226, 206, 176, (Uint8)(220 * (1 - t))}, 0);
    }
}

/* face to face, the top player's turn: the button in their own bar, not the one below */
static int top_acts(void) { return ui.f2f && ui_upside(turn()); }
static int can_act(void) { return !busy() && G.p.status == GW_PLAY && !bots_turn(); }

/* ---- the hand that shows how: the knob dragged to and fro, or the moon to a free place, then the button ------------- */
static ghost_hand hint[2] = {{.key = "gravitywells/aim"}, {.key = "gravitywells/moon"}};
static struct { float x, y, down, a; } hand;
#define SHOW_MS 5900

/* a way for the moon to be shown, the sky's tenths: the nearest place on the trail of the other's last probe (not too
 * near the stations); none there: any free one */
static void moon_way(const gw_sky *s, float *dx, float *dy)
{
    static int16_t path[GW_STEPS + 2][2];
    static int at = -1, to[2];
    static uint32_t of;
    if (at != G.ply || of != G.p.seed) {        /* (worked out once a turn) */
        at = G.ply;
        of = G.p.seed;
        to[0] = to[1] = 0;
        if (G.ply > G.since && !G.move[G.ply - 1].moon) {
            gw_move m = G.move[G.ply - 1];
            gw_flight f;
            gw_fly(s, !G.p.turn, m.a, m.b, gw_halo(&G.p), &f, path, GW_STEPS + 2);
            float top = 1e9f;
            for (int j = 0; j < f.steps; j += 4) {
                int x = path[j][0] * 10 / 64, y = path[j][1] * 10 / 64;
                float far = 1e9f, way = hypotf((float)(x - s->moon[0]), (float)(y - s->moon[1]));
                for (int q = 0; q < 2; q++) far = fminf(far, hypotf((float)(x - s->st[q][0]), (float)(y - s->st[q][1])));
                if (far < GW_REACH || way < 120 || way > top || !gw_moon_ok(s, x, y)) continue;
                top = way;
                to[0] = x - s->moon[0];
                to[1] = y - s->moon[1];
            }
        }
    }
    *dx = (float)to[0];
    *dy = (float)to[1];
    if (to[0] || to[1]) return;
    for (int i = 0; i < 24; i++) {
        float a = (i & 1 ? -1 : 1) * (i + 1) / 2 * ART_PI / 12 + (s->moon[0] < GW_W * 5 ? 0 : ART_PI) - 0.5f;
        int k = 1;
        while (k <= 6 && gw_moon_ok(s, s->moon[0] + (int)(k * 40 * cosf(a)), s->moon[1] + (int)(k * 40 * sinf(a)))) k++;
        *dx = 240 * cosf(a);
        *dy = 240 * sinf(a);
        if (k > 6) return;
    }
    *dx = *dy = 0;
}

static void draw_target(const gw_pos *p, int who)   /* that one is to be hit: rings close in on it */
{
    float x, y;
    st_xy(p, who, &x, &y);
    for (int k = 0; k < 2; k++) {
        float f = fmodf((float)(ui_ms() % 1600) / 1600 + 0.5f * k, 1);
        ring(x, y, gw_halo(p) / 10.0f + 16 * (1 - f) * (1 - f), gwa_ink[!who], fminf(1, 3 * f) * (f > 0.85f ? (1 - f) / 0.15f : 1));
    }
}

static void draw_shown(const gw_pos *p, int moon, int ms)   /* the aim, or the moon, as the hand would have it */
{
    float ang = A.ang, pow = A.pow, x, y, bx0, by0, d, size = 13 * V.s;
    ms %= SHOW_MS;
    float out = gh_go(ms, 700, 1500), on = gh_go(ms, 1500, 2700), home = gh_go(ms, 2700, 3400);
    if (moon) {
        float dx, dy;
        moon_way(&p->sky, &dx, &dy);
        out = gh_go(ms, 700, 2500) - gh_go(ms, 5300, 5800);   /* it stays there as the button is tapped */
        dx = A.mx + dx * out;
        dy = A.my + dy * out;
        gwa_to(&V, dx / 10, dy / 10, &x, &y);
        draw_moon(dx, dy, 1, 0);
    } else {
        float kx, ky;
        A.ang += 260 * out - 520 * on + 260 * home;
        A.pow = clampf(pow + 45 * sinf(ART_PI * on), 1, GW_POW);
        knob_at(A.ang, A.pow, &kx, &ky);
        gwa_to(&V, kx, ky, &x, &y);
        draw_aim(p, 1);
        A.ang = ang;
        A.pow = pow;
        draw_target(p, !p->turn);
    }
    hand.down = gh_go(ms, 520, 640) * (1 - gh_go(ms, 3400, 3520));
    if (!top_acts() && ui_tool_at(0, &bx0, &by0, &d)) {   /* on to the button */
        float go = gh_go(ms, 3550, 4250);
        x += (bx0 - x) * go;
        y += (by0 - y) * go;
        hand.down += gh_go(ms, 4350, 4470) * (1 - gh_go(ms, 4750, 4870));
    }
    float in = gh_go(ms, 0, 500), away = gh_go(ms, 4900, 5300), far = (1 - in + 0.6f * away) * size * (ui_upside(turn()) ? -1 : 1);
    hand.x = x + 0.5f * far;
    hand.y = y + far;
    hand.a = in * (1 - away);
}

static void draw(void)
{
    intro_tick();
    int ms = shown();
    if (S.on && ms < 0) S.on = 0;
    const gw_pos *p = seen();
    int late = ms >= 0 && S.night && ms >= S.all - NIGHT_MS / 2;   /* the next sky is up */
    refresh(ms, late);
    if (ms >= 0) ui_animate();
    ui_put(t_frame, bx, by, (float)bw, (float)bh);
    SDL_Rect clip = {(int)sky_box.x, (int)sky_box.y, sw, sh}, was;
    int had = SDL_RenderIsClipEnabled(ui.r);
    SDL_RenderGetClipRect(ui.r, &was);
    SDL_RenderSetClipRect(ui.r, &clip);
    ui_put(t_sky, sky_box.x, sky_box.y, (float)sw, (float)sh);
    if (t_trails) ui_put(t_trails, sky_box.x, sky_box.y, (float)sw, (float)sh);
    int moon = p->status == GW_PLAY && gw_moon_turn(p) && ms < 0, person = can_act();
    int still = person && ms < 0 && !F.on && !ui_over();
    gh_ms(&hint[!moon], 0);
    int show = gh_ms(&hint[moon], still);
    if (moon && show < 0) draw_moon((float)A.mx, (float)A.my, 1, !intro.on && !gw_moon_ok(&p->sky, A.mx, A.my) && (A.mx != p->sky.moon[0] || A.my != p->sky.moon[1]));
    else if (!moon) draw_moon((float)p->sky.moon[0], (float)p->sky.moon[1], 0, 0);   /* (shown: draw_shown() draws it) */
    float beat = 0.5f + 0.5f * sinf(ui_ms() / 280.0f);
    for (int k = 0; k < 2; k++) {
        float x, y;
        st_xy(p, k, &x, &y);
        int gone = (ms >= S.fly + 90 && !late && S.over && S.f.what == k) ||
                   (p->status != GW_PLAY && p->won[!k] >= p->goal);
        if (gone) draw_wreck(x, y, k);
        else draw_station(p, k, person && !moon && k == p->turn ? beat : 0);
    }
    if (show >= 0) draw_shown(p, moon, show);
    else if (p->status == GW_PLAY && ms < 0 && !moon && (person || intro.on)) draw_aim(p, person);
    if (ms >= 0 && !late) draw_flight(ms);
    if (ms >= 0 && S.night) {                   /* the night between two skies */
        float t = 1 - fabsf((float)(ms - (S.all - NIGHT_MS / 2))) / (NIGHT_MS / 2.0f);
        if (t > 0) ui_fill(sky_box.x, sky_box.y, (float)sw, (float)sh, 4, 5, 14, (Uint8)(255 * ui_ease(t)));
    }
    SDL_RenderSetClipRect(ui.r, had ? &was : NULL);
    if (G.p.status == GW_PLAY) {
        ui_tools_shown(1);
        ui_tool_paint(0, gwa_button, gw_moon_turn(&G.p) ? GWA_MOON : GWA_FIRE, 0.82f,
                      person && !top_acts() ? UI_LIT | UI_ON : UI_DIM);
    } else ui_tools_shown(0);
    if (show >= 0) gh_draw(hand.x, hand.y, 13 * V.s, hand.down, hand.a, ui_upside(turn()) ? 180 : 0);
    if (person) ui_animate();
}

/* ---- the finger -------------------------------------------------------------------------------------------------- */
static void aim_knob(float kx, float ky)        /* the knob brought to a point of the sky */
{
    const int *s = G.p.sky.st[turn()];
    float dx = kx - s[0] / 10.0f, dy = ky - s[1] / 10.0f, r = hypotf(dx, dy);
    if (r < 1) return;
    A.ang = floorf(fmodf(atan2f(dy, dx) * 1800 / ART_PI + 3600, 3600) + 0.5f);
    A.pow = floorf(clampf((r - KNOB_NEAR) / KNOB_MORE * GW_POW, 1, GW_POW) + 0.5f);
}

static void moon_settle(void)                   /* the nearest place it may stand on */
{
    for (int r = 0; r < 400; r += 4)
        for (int k = 0; k < (r ? 48 : 1); k++) {
            int x = A.mx + (int)(r * cosf(k * 0.1309f)), y = A.my + (int)(r * sinf(k * 0.1309f));
            if (!gw_moon_ok(&G.p.sky, x, y)) continue;
            A.mx = x;
            A.my = y;
            return;
        }
    A.mx = G.p.sky.moon[0];
    A.my = G.p.sky.moon[1];
}

static void act(void)                           /* the button: fire, or the moon stays there */
{
    gw_move m = {0, (int16_t)(((int)lroundf(A.ang) % 3600 + 3600) % 3600), (int16_t)lroundf(A.pow)};
    if (gw_moon_turn(&G.p)) m = (gw_move){1, (int16_t)A.mx, (int16_t)A.my};
    F.on = 0;
    if (!play(m, 1)) ui_sound(SND_DENY);
}

static int in_sky(float x, float y)
{
    return x >= sky_box.x && y >= sky_box.y && x < sky_box.x + sky_box.w && y < sky_box.y + sky_box.h;
}

static void press(float x, float y)
{
    F.on = 0;
    if (!can_act()) return;
    if (ui_tool_hit(x, y) == 0) {
        if (top_acts()) ui_sound(SND_DENY);
        else act();
        return;
    }
    if (!in_sky(x, y)) return;
    F.on = 1;
    F.moved = 0;
    F.t0 = ui_ms();
    F.x0 = x;
    F.y0 = y;
    if (gw_moon_turn(&G.p)) { F.kx = A.mx / 10.0f; F.ky = A.my / 10.0f; }
    else knob_at(A.ang, A.pow, &F.kx, &F.ky);
}

static void motion(float x, float y)
{
    if (!F.on || !can_act()) return;
    if (!F.moved && hypotf(x - F.x0, y - F.y0) < 0.12f * ui.unit) return;
    if (!F.moved) {                             /* from here, so that it does not jump */
        F.moved = 1;
        F.x0 = x;
        F.y0 = y;
    }
    float ax, ay, bx1, by1;
    gwa_from(&V, F.x0, F.y0, &ax, &ay);
    gwa_from(&V, x, y, &bx1, &by1);
    float dx = bx1 - ax, dy = by1 - ay, l = hypotf(dx, dy);
    if (gw_moon_turn(&G.p)) {
        A.mx = (int)lroundf(10 * clampf(F.kx + dx, GW_MOON_R / 10.0f, GW_W - GW_MOON_R / 10.0f));
        A.my = (int)lroundf(10 * clampf(F.ky + dy, GW_MOON_R / 10.0f, GW_H - GW_MOON_R / 10.0f));
    } else {
        float k = 0.22f + 0.78f * ui_ease(clampf((l - 1.5f) / 14, 0, 1));   /* geared down at first */
        aim_knob(F.kx + k * dx, F.ky + k * dy);
    }
    ui_animate();
}

static void release(float x, float y)
{
    if (!F.on) return;
    motion(x, y);
    F.on = 0;
    if (!can_act()) return;
    float ux, uy;
    gwa_from(&V, x, y, &ux, &uy);
    if (gw_moon_turn(&G.p)) {
        if (!F.moved) {
            A.mx = (int)lroundf(10 * ux);
            A.my = (int)lroundf(10 * uy);
        }
        moon_settle();
        gh_learnt(&hint[1]);
        ui_sound_soft(SND_PLACE, 0.5f);
        return;
    }
    gh_learnt(&hint[0]);
    if (F.moved || ui_ms() - F.t0 > TAP_MS) return;   /* (a drag too short to count must not throw the aim away) */
    const int *s = G.p.sky.st[turn()];
    float r = hypotf(ux - s[0] / 10.0f, uy - s[1] / 10.0f);
    if (r < 7) { act(); return; }               /* a tap on one's own station fires too */
    float keep = A.pow, kx, ky;
    const int *last = G.p.aim[turn()];
    if (last[1]) knob_at((float)last[0], (float)last[1], &kx, &ky);
    if (last[1] && hypotf(ux - kx, uy - ky) < 3.5f) {   /* the faint knob of the last probe: that aim again, exactly */
        A.ang = (float)last[0];
        A.pow = (float)last[1];
    } else {
        aim_knob(ux, uy);
        if (r > KNOB_NEAR + KNOB_MORE + 3) A.pow = keep;   /* far away: the way only */
    }
    ui_sound_soft(SND_TAP, 0.6f);
}

static void key(SDL_Keycode k)
{
    if (!can_act()) return;
    if (k == SDLK_RETURN || k == SDLK_KP_ENTER || k == SDLK_SPACE) { act(); return; }
    int dx = (k == SDLK_RIGHT) - (k == SDLK_LEFT), dy = (k == SDLK_DOWN) - (k == SDLK_UP);
    if (!dx && !dy) return;
    if (gw_moon_turn(&G.p)) {
        A.mx += 20 * dx;
        A.my += 20 * dy;
        moon_settle();
        return;
    }
    A.ang = fmodf(A.ang + (turn() ? -1 : 1) * (float)dx * 5 + 3600, 3600);
    A.pow = clampf(A.pow - (float)dy, 1, GW_POW);
}

/* ---- the shell's pictures ---------------------------------------------------------------------------------------- */
static void paint_pip(int size, uint8_t *o) { gwa_moon(size, o); }

static void token(int player, int size, uint8_t *rgba);
static box top_button;                          /* face to face: the top player's own button, in their bar */

/* the rounds won: the other's stations struck; whose turn it is: the turns to come until the moon's */
static void bar(int player, box b)
{
    int ms = shown();
    const gw_pos *p = ms >= 0 && ms < S.fly ? &S.was : &G.p;
    int now = (ms >= 0 && ms < S.fly ? p->ply + 1 : p->ply) % GW_CYCLE;
    float u = ui.unit, cy = b.y + b.h / 2;
    static int won_px;
    int d = (int)(0.6f * u) | 1;
    if (won_px != d || !t_won[0]) {
        won_px = d;
        for (int k = 0; k < 2; k++) {
            token(k, d, ui_buf(d, d));
            tex(&t_won[k], d, d, ui_buf(d, d));
        }
    }
    float x = ui_bar_wins((box){b.x, b.y, 0.5f * b.w, b.h}, t_won[!player], p->won[player], p->goal) + 0.25f * u;
    int mine = p->status == GW_PLAY && turn() == player, size = (int)(0.34f * u);
    float right = b.x + b.w, step = fminf(0.36f * u, (right - x) / (GW_CYCLE + 0.4f));
    int top = ui.f2f && ui_upside(player);
    if (top && p->status == GW_PLAY && !bots_turn()) {
        float c = 0.9f * u;
        top_button = (box){right - c / 2, cy, c, 0};
        ui_button_paint(right - c / 2, cy, c, gwa_button, gw_moon_turn(&G.p) ? GWA_MOON : GWA_FIRE, 0.82f,
                        mine && can_act() ? UI_LIT | UI_ON : UI_DIM);
        step = fminf(step, (right - c - x) / (GW_CYCLE + 0.4f));
    }
    if (!mine) return;
    static int pip;
    if (pip != size || !t_pip) {
        pip = size;
        paint_pip(size, ui_buf(size, size));
        tex(&t_pip, size, size, ui_buf(size, size));
    }
    const uint8_t *c = ui_table_ink();
    for (int k = 0; k < GW_CYCLE; k++) {
        float px = x + (k + 0.5f) * step, a = k < now ? 0.25f : 1;
        if (k == now) ui_mark_gold_a(px, cy, 1.7f * step, 0.9f);
        if (k == GW_CYCLE - 1) {
            SDL_SetTextureAlphaMod(t_pip, (Uint8)(255 * a));
            ui_put_c(t_pip, px, cy, fminf((float)size, 0.95f * step), fminf((float)size, 0.95f * step));
        } else pzk_dot(px, cy, 0.42f * step, 0, (pzk_rgba){c[0], c[1], c[2], (Uint8)(230 * a)}, 0);
    }
}

static int bar_press(int player, float x, float y)
{
    if (!ui.f2f || !ui_upside(player) || turn() != player || !can_act()) return 0;
    if (!ui_button_hit(top_button.x, top_button.y, top_button.w, x, y)) return 0;
    act();
    return 1;
}

static void token(int player, int size, uint8_t *rgba)   /* a station from close, aslant, so that it fills its place */
{
    int n = (int)(1.32f * size);
    uint8_t *b = malloc((size_t)n * n * 4);
    memset(rgba, 0, (size_t)size * size * 4);
    if (!b) return;
    gwa_station(player & 1, n, b);
    art_blend_rot(rgba, size, size, b, n, n, size / 2.0f, size / 2.0f, player ? 45 : -45);
    free(b);
}

/* the menu's card, the picker's: a sky with a fan of trails from both stations, one of them home */
static void thumb(int variant, int size, uint8_t *rgba)
{
    static const struct { uint8_t variant, sky, mirror; float across; } CARD[4] = {{1, 0, 0, 128}, {0, 3, 0, 134}, {1, 2, 0, 134}, {2, 1, 0, 134}};
    int k = variant < 0 ? 0 : 1 + variant % GW_VARIANTS, edge = (int)fmaxf(2, 0.035f * size), n = size - 2 * edge;
    gw_sky s;
    gwa_layer l = {0};
    gw_sky_make(&s, CARD[k].variant, CARD[k].sky, CARD[k].mirror);
    gwa_view v = {n / 2.0f, n / 2.0f, n / CARD[k].across, 0};
    uint8_t *o = malloc((size_t)n * n * 4), *b = malloc((size_t)size * size * 4);
    int16_t (*path)[2] = malloc(sizeof(int16_t) * 2 * (GW_STEPS + 2));
    if (o && b && path && gwa_layer_new(&l, n, n)) {
        gwa_sky(o, n, n, &v, &s, 7 + (uint32_t)k);
        int home[2] = {-1, -1}, power = 0;
        for (int a = 0; a < 1800 * 3 && home[0] < 0; a += 7) {   /* one that arrives, not from straight ahead */
            gw_flight f;
            power = 90 + a / 1800 * 30;
            gw_fly(&s, 0, 1800 + a % 1800, power, GW_HALO - 12, &f, NULL, 0);
            if (f.end == GW_HIT && f.what == 1 && f.steps > 260) home[0] = 1800 + a % 1800;
        }
        for (int i = 0; i <= 26; i++) {
            int who = i & 1, a = (who ? 900 : 2700) + (i / 2 - 6) * 95, p = 105 + 9 * (i % 5);
            if (i == 26) { who = 0; a = home[0]; p = power; }
            if (a < 0) continue;
            gw_flight f;
            gw_fly(&s, who, (a + 3600) % 3600, p, GW_HALO, &f, path, GW_STEPS + 2);
            gwa_layer_next(&l, i == 26 ? 0.8f : 1);
            gwa_trail(&l, &v, path, 0, f.steps, gwa_ink[who], i == 26 ? 1 : 0.62f);
        }
        for (int i = 0; i < n * n; i++)
            for (int c = 0; c < 3; c++) o[4 * i + c] = (uint8_t)clampf((float)(o[4 * i + c] + l.out[4 * i + c]), 0, 255);
        float x, y;
        int d = (int)(20 * v.s) | 1;
        for (int w = 0; w < 2; w++) {
            gwa_station(w, d, b);
            gwa_to(&v, s.st[w][0] / 10.0f, s.st[w][1] / 10.0f, &x, &y);
            art_blend(o, n, n, b, d, d, (int)(x - d / 2.0f), (int)(y - d / 2.0f));
        }
        d = (int)(2 * GW_MOON_R / 10.0f * 1.25f * v.s) | 1;
        gwa_moon(d, b);
        gwa_to(&v, s.moon[0] / 10.0f, s.moon[1] / 10.0f, &x, &y);
        art_blend(o, n, n, b, d, d, (int)(x - d / 2.0f), (int)(y - d / 2.0f));
        art_plank(n, n, edge, rgba);
        for (int j = 0; j < n; j++) memcpy(rgba + 4 * ((size_t)(j + edge) * size + edge), o + 4 * (size_t)j * n, (size_t)n * 4);
    }
    gwa_layer_free(&l);
    free(path);
    free(b);
    free(o);
}

static const game gravitywells_game = {
    .id = "gravitywells", .order = 590, .variants = GW_VARIANTS, .variant_first = 1,
    .thumb = thumb, .token = token, .start = start, .layout = layout, .draw = draw,
    .press = press, .motion = motion, .release = release, .turn = turn, .status = status,
    .bar = bar, .bar_press = bar_press, .script = script, .busy = busy, .fill = 1, .tools = 1, .key = key,
    .history = history, .snapshot = snapshot,
};
REGISTER_GAME(gravitywells_game)
