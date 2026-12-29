/*
 * Smuggler's Night in RetroStone Board: the bay at night, a boat only its smuggler sees, the lighthouse's beam, the
 * patrol boat (the rules and the notation: smugglers_rules.c, smugglers.h; the pictures: smugglers_art.c).
 * Secrets: everything on the screen is drawn from V, the game as whoever holds the device may see it (look()), never
 * from the game itself. Only the smuggler's own turn is covered (hidden()): the keeper's side has no secrets, so with
 * two people the device is covered once a round, when it goes back to the smuggler. The smuggler's boat is gone from
 * the screen before the device leaves their hands, a row sounds and lasts the same whatever it was, and a crate landed
 * tells nobody until the keeper may know.
 * The bay fills the room (game.fill): the open sea at the top, or at the left on a wide screen.
 * The smuggler taps a square (a dot; with ripples: two squares, a wake), then the same again or the tick; or drags the
 * boat. The keeper taps a square by the patrol boat, or anywhere else: the beam looks that way; the same again or the
 * tick. The lamp shows or hides the mist: the squares where the boat may be, as far as anybody could work out (at first
 * shown to the keeper, hidden from the smuggler). The boat carries a crate and throws it on the jetty; a smuggler alone
 * against the device sees a red sign over the boat while the light is on it.
 * At dawn the boat's whole way is drawn: a tap, and the other player smuggles: a short show tells who is what now (the
 * keeper's boat turns into the lighthouse, the patrol boat comes out of it, the smuggler's slips into the dark); the same
 * when the first night begins with a person at the light. Until a person has done each once, a hand shows how to come in,
 * to row, to turn the beam (ghosthand.h).
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "games/ghosthand.h"
#include "games/pzkit.h"
#include "games/smugglers.h"
#include "games/smugglers_art.h"
#include "shell.h"

#define SIDE 0.5f                               /* the coast round the squares: left and right, sea above, land below */
#define TOP 0.25f
#define FOOT 0.6f
#define FRAME 0.16f
#define TOWER 1.25f                             /* the lighthouse's picture, and its lamp over its square's middle */
#define LAMP_UP 0.4f
#define ROW_MS 520                              /* a row, whatever it was */
#define BEAM_MS 620
#define SAIL_MS 460
#define REST_MS 330                             /* the result looked at before the device passes */
#define SEEN_MS 900                             /* the same with the boat in the light */
#define CAUGHT_MS 1300
#define DAWN_MS 700                             /* the sun coming up, then the boat's way drawn, a round at a time */
#define TRAIL_MS 130
#define NIGHT_MS 2900                           /* nightfall: who is what (draw_roles) */

static smg_game G;
static const smg_bay *B = &G.bay;
static const smg_pos *P = &G.pos;
static smg_pos V;                                /* the game as it is shown now */
static int secret;                              /* V holds the smuggler's secrets */

static struct { float x, y, bx, by; int c, bw, bh, lying, fr; } T;   /* the squares' corner, the picture, a square */
static SDL_Texture *t_bay, *t_light[8], *t_pic[SMA_KINDS], *t_big[SMA_KINDS], *t_small[2], *t_glass;
static int made, made_v = -1, made_lying, made_small;

enum { FX_NONE, FX_ROW, FX_BEAM, FX_SAIL, FX_NIGHT };
static struct {
    int kind, from, mid, to;                    /* squares, or the beam's ways */
    int rest, dawn;                             /* ms after it; the night ended with it */
    int seen;                                   /* the boat came into the light */
    Uint32 t0;
} fx;
static int pick = -1;                           /* the move chosen, not played yet */
static struct { int on, moved; float x0, y0, x, y; } drag;   /* on: 1 the boat, 2 the patrol boat, 3 the beam */
static int mist[2] = {0, 1};                    /* the mist shown: to the smuggler, to the keeper */
static Uint32 nudge;                            /* a tap where nothing can go: the choices light up */
#define NUDGE_MS 600
#define HOP_AT (ROW_MS * 7 / 10)                /* the crate thrown on the jetty, as the boat comes in */
#define HOP_MS 480
#define ROW_SHOWN (HOP_AT + HOP_MS + 60)        /* two people: the smuggler's view so long, a crate thrown or not */
static float chance[SM_CELLS];                  /* what it is drawn from */
static int chance_n = -1;                       /* (the moves played then) */

/* ---- the position ------------------------------------------------------------------------------------------------ */
static void calm(void)
{
    fx.kind = FX_NONE;
    pick = -1;
    drag.on = 0;
    chance_n = -1;
    nudge = 0;
}

static void nightfall(void)                     /* the show of who is what: for the people (a record played again has it
                                                 * too: the same taps fall into it) */
{
    if (ui_bot_seats() == 3) return;
    fx.kind = FX_NIGHT;
    fx.rest = fx.dawn = fx.seen = 0;
    fx.t0 = ui_ms();
    ui_animate();
}

static void start(int variant)
{
    smg_new(&G, variant);
    mist[0] = 0;
    mist[1] = 1;
    calm();
    if (ui_bot_seats() == 1) nightfall();       /* a person keeps the light first */
}

static int over(void) { return P->phase == SM_OVER; }
static int status(void) { return !over() ? GS_PLAY : P->over == 3 ? GS_DRAW : gs_win(P->over - 1); }
static int turn(void) { return smg_side(P); }

static int hidden(void)                         /* the hand-off to come is covered: the smuggler's turn */
{
    return P->phase == SM_ENTER || P->phase == SM_ROW;
}

static int fx_ms(void) { return fx.kind == FX_ROW ? ROW_MS : fx.kind == FX_BEAM ? BEAM_MS : fx.kind == FX_NIGHT ? NIGHT_MS : SAIL_MS; }
static int trail_ms(void) { return DAWN_MS + TRAIL_MS * P->round + 500; }
static int fx_all(void) { return fx_ms() + fx.rest + (fx.dawn ? trail_ms() : 0); }
static int since(void) { return (int)(ui_ms() - fx.t0); }
static int busy(void) { return fx.kind && since() < fx_all(); }
static int moving(void) { return fx.kind && since() < fx_ms(); }

/* two people, or more: the bots' seats */
static int bot_at(int player) { return ui_bot_seats() >> player & 1; }

/* the smuggler is a person, the keeper is the device: nobody to hide a sign or a sound from */
static int hunted(void) { return bot_at(!P->night) && !bot_at(P->night); }
static int watching(void) { return ui.viewer != P->night; }   /* the view is the keeper's */

/* the game as whoever looks at the screen may see it */
static void look(void)
{
    int s = P->night, two = !bot_at(0) && !bot_at(1);
    if (P->phase >= SM_DAWN) secret = 1;        /* the night over: all is told */
    else if (bot_at(0) && bot_at(1)) secret = 1;   /* nobody to hide it from */
    else if (ui.viewer != s) secret = 0;
    else secret = !two || hidden() || (fx.kind == FX_ROW && since() < ROW_SHOWN);   /* two people: then gone */
    if (secret) V = *P;
    else smg_view(P, !s, &V);
}

/* plays a move with its animation and its sounds */
static int act(int m)
{
    int was_beam = P->beam, was_patrol = P->patrol, was_boat = P->boat, phase = P->phase, i = P->round;
    int keeper_bot = bot_at(!P->night);
    if (!smg_play(&G, m)) return 0;
    pick = -1;
    drag.on = 0;
    fx.t0 = ui_ms();
    fx.seen = 0;
    fx.dawn = P->phase == SM_DAWN || over();
    ui_animate();
    if (phase == SM_DAWN) {                     /* the second night falls */
        fx.kind = FX_NONE;
        ui_sound(SND_TAP);
        nightfall();
        ui_handoff(turn());
        return 1;
    }
    if (phase != SM_KEEP) {
        const smg_round *r = &P->log[i];
        fx.kind = FX_ROW;
        fx.from = was_boat;
        fx.to = r->to;
        fx.mid = r->fast ? smg_between(B, r->beam, r->patrol, r->from, r->to) : -1;
        fx.seen = r->seen >= 0 || r->glimpse >= 0;
        fx.rest = fx.seen ? SEEN_MS : bot_at(0) || bot_at(1) ? REST_MS : REST_MS + ROW_SHOWN - ROW_MS;
        ui_sound(SND_MOVE);                     /* the same sound for every row: the other player hears it */
        if (fx.seen) ui_sound_later(hunted() ? SND_DENY : SND_CHECK, ROW_MS - 60);
        if (i && P->log[i - 1].cove >= 0) ui_sound_later(SND_DROP, ROW_MS / 2);   /* the crate of the row before: known */
        if (r->cove >= 0 && (keeper_bot || fx.dawn)) ui_sound_later(SND_DROP, HOP_AT + HOP_MS - 80);
        if (r->cove >= 0 && hunted()) ui_sound_later(SND_CHECK, HOP_AT + HOP_MS);   /* one's own crate ashore: a chime */
    } else {
        const smg_round *r = &P->log[i - 1];
        int caught = fx.dawn && smg_near(B, P->patrol, P->boat);
        fx.kind = m >= SM_BEAM ? FX_BEAM : FX_SAIL;
        fx.from = m >= SM_BEAM ? was_beam : was_patrol;
        fx.to = m >= SM_BEAM ? P->beam : P->patrol;
        fx.mid = -1;
        if (fx.kind == FX_SAIL && B->dist[fx.from][fx.to] == 2)
            for (int k = 0; k < 4; k++) {
                int q = B->next[fx.from][k];
                if (q >= 0 && B->dist[q][fx.to] == 1) fx.mid = q;
            }
        fx.seen = r->seen2 >= 0;
        fx.rest = caught ? CAUGHT_MS : fx.seen ? SEEN_MS : REST_MS;
        ui_sound(fx.kind == FX_BEAM ? SND_TAP : SND_MOVE);
        if (caught) {
            ui_sound_later(SND_CAPTURE, SAIL_MS);
            if (keeper_bot != bot_at(P->night)) ui_sound_later(SND_CHECK, SAIL_MS + 180);
        } else if (fx.seen) ui_sound_later(hunted() ? SND_DENY : SND_CHECK, fx_ms() - 60);
    }
    if (!fx.dawn) ui_handoff(turn());           /* once it has landed (busy()) */
    return 1;
}

static int script(const char *s)
{
    int ok = smg_script(&G, s);
    calm();
    if (P->phase < SM_DAWN) ui_handoff(turn());
    return ok;
}

static int history(int i, char *move, int cap)
{
    if (move && cap >= 4 && i >= 0 && i < G.n) smg_write(B, G.move[i], move);
    return G.n;
}

/* the bot's side (bots.h) */
const smg_game *smugglers_live(void) { return &G; }
int smugglers_show(const char *move) { return act(smg_read(B, move, (int)strlen(move))); }

/* ---- the places on the screen ------------------------------------------------------------------------------------ */
static void xy(float u, float v, float *x, float *y)
{
    *x = T.x + T.c * (T.lying ? v : u);
    *y = T.y + T.c * (T.lying ? u : v);
}

static void mid_of(int c, float *x, float *y) { xy(c % B->w + 0.5f, c / B->w + 0.5f, x, y); }

static int dry(int i, int j) { return i < 0 || i >= B->w || j >= B->h || (j >= 0 && B->kind[j * B->w + i] != SM_SEA); }

static void jetty(int k, float *x, float *y)    /* the end of cove k's jetty (as sma_bay() draws it): a crate there */
{
    int q = B->at[k], i = q % B->w, j = q / B->w, du = 0, dv = 0;
    if (i == 0) du = -1;
    else if (i == B->w - 1) du = 1;
    else if (dry(i, j + 1)) dv = 1;
    else if (dry(i - 1, j)) du = -1;
    else if (dry(i + 1, j)) du = 1;
    else dv = -1;
    xy(i + 0.5f + 0.42f * du, j + 0.5f + 0.42f * dv, x, y);
}

static int cell_at(float x, float y)            /* -1: none */
{
    float a = (x - T.x) / T.c, b = (y - T.y) / T.c, u = T.lying ? b : a, v = T.lying ? a : b;
    if (u < 0 || v < 0 || u >= B->w || v >= B->h) return -1;
    return (int)v * B->w + (int)u;
}

static float way_deg(float way)                 /* a way of the beam (0 north, eighths clockwise) on the screen: degrees,
                                                 * 0 right, 90 down */
{
    return T.lying ? 180 - 45 * way : 45 * way - 90;
}

/* the beam's way towards (x, y), as far as it turns in one go; -1: it looks there already */
static int way_to(float x, float y)
{
    float lx, ly;
    mid_of(B->light, &lx, &ly);
    float dx = T.lying ? y - ly : x - lx, dy = T.lying ? x - lx : y - ly;
    int way = (int)floorf(atan2f(dx, -dy) * 4 / ART_PI + 0.5f) & 7, d = (way - P->beam) & 7;
    if (!d || hypotf(dx, dy) < 0.3f * T.c) return -1;
    if (d <= 4) d = d > SM_TURN ? SM_TURN : d;
    else d = d < 8 - SM_TURN ? 8 - SM_TURN : d;
    return (P->beam + d) & 7;
}

static int can(int m)
{
    uint8_t mv[SM_MOVES];
    int n = smg_moves(B, P, mv);
    for (int i = 0; i < n; i++)
        if (mv[i] == m) return 1;
    return 0;
}

/* ---- the pictures' making ---------------------------------------------------------------------------------------- */
static void tex(SDL_Texture **t, int w, int h, const uint8_t *o)
{
    ui_free(t);
    *t = ui_tex(w, h, o);
}

static void layout(box b)
{
    float across = B->w + 2 * (SIDE + FRAME), along = B->h + TOP + FOOT + 2 * FRAME;
    float up = fminf(b.w / across, b.h / along), lie = fminf(b.w / along, b.h / across);
    T.lying = lie > 1.02f * up;
    T.c = (int)fmaxf(10, floorf(fmaxf(up, lie)));
    T.fr = (int)fmaxf(3, FRAME * T.c);
    int side = (int)(SIDE * T.c), top = (int)(TOP * T.c), foot = (int)(FOOT * T.c);
    int pw = B->w * T.c + 2 * side, ph = B->h * T.c + top + foot;
    T.bw = (T.lying ? ph : pw) + 2 * T.fr;
    T.bh = (T.lying ? pw : ph) + 2 * T.fr;
    T.bx = floorf(b.x + (b.w - T.bw) / 2);
    T.by = floorf(b.y + (b.h - T.bh) / 2);
    T.x = T.bx + T.fr + (T.lying ? top : side);
    T.y = T.by + T.fr + (T.lying ? side : top);
    ui_board_used(T.bx, T.by, (float)T.bw, (float)T.bh);
    if (made == T.c && made_v == G.variant && made_lying == T.lying) return;
    if (made != T.c)
        for (int k = 0; k < SMA_KINDS; k++) {
            static const float SIZE[SMA_KINDS] = {0.92f, 0.92f, 0.98f, TOWER, 0.6f, 0.95f, 1.5f, 1};
            int d = (int)fmaxf(8, SIZE[k] * T.c);
            sma_paint(k, d, ui_buf(d, d));
            tex(&t_pic[k], d, d, ui_buf(d, d));
            ui_free(&t_big[k]);
        }
    if (made != T.c) {
        art_icon(ICON_HOURGLASS, T.c, ui_buf(T.c, T.c));
        tex(&t_glass, T.c, T.c, ui_buf(T.c, T.c));
    }
    made = T.c;
    made_v = G.variant;
    made_lying = T.lying;
    uint8_t *o = ui_buf(T.bw, T.bh);
    art_plank(T.bw - 2 * T.fr, T.bh - 2 * T.fr, T.fr, o);
    sma_sheet s = {o, T.bw, T.bh, T.x - T.bx, T.y - T.by, (float)T.c, T.lying};
    sma_bay(&s, B, T.fr, T.fr, T.bw - T.fr, T.bh - T.fr);
    tex(&t_bay, T.bw, T.bh, o);
    for (int k = 0; k < 8; k++) ui_free(&t_light[k]);
}

/* the light's fall when the beam looks that way, over the whole picture (at half its size, made when first needed) */
static SDL_Texture *light(int way)
{
    if (t_light[way]) return t_light[way];
    int w = T.bw / 2, h = T.bh / 2;
    uint8_t *o = ui_buf(w, h);
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            uint8_t *p = o + 4 * (y * w + x);
            float sx = (x + 0.5f) * T.bw / w, sy = (y + 0.5f) * T.bh / h, a = 0;
            if (sx > T.fr && sy > T.fr && sx < T.bw - T.fr && sy < T.bh - T.fr) {
                float px = (sx + T.bx - T.x) / T.c, py = (sy + T.by - T.y) / T.c;
                a = sma_light(B, way, T.lying ? py : px, T.lying ? px : py);
            }
            p[0] = 255;
            p[1] = 222;
            p[2] = 128;
            p[3] = (uint8_t)(255 * clampf(0.46f * a, 0, 1));
        }
    t_light[way] = ui_tex(w, h, o);
    if (t_light[way]) SDL_SetTextureBlendMode(t_light[way], SDL_BLENDMODE_ADD);
    return t_light[way];
}

/* ---- drawing ----------------------------------------------------------------------------------------------------- */
static void tint(SDL_Texture *t, int r, int g, int b, float a)
{
    SDL_SetTextureColorMod(t, (Uint8)r, (Uint8)g, (Uint8)b);
    SDL_SetTextureAlphaMod(t, (Uint8)(255 * clampf(a, 0, 1)));
}

static void put(int kind, float x, float y, float k, float a)   /* one of the pieces, k times its size */
{
    int w = 0;
    SDL_Texture *t = t_pic[kind];
    if (!t || a <= 0) return;
    SDL_QueryTexture(t, NULL, NULL, &w, NULL);
    tint(t, 255, 255, 255, a);
    ui_put_c(t, x, y, k * w, k * w);
}

static void lamp(float *x, float *y)            /* the lighthouse's lamp */
{
    mid_of(B->light, x, y);
    *y -= LAMP_UP * T.c;
}

/* the beam itself, a cone of light from the lamp, clipped to the bay; way: in eighths, between two as it turns */
static void cone(float way, float a)
{
    float x, y, mx, my, r = 5.2f * T.c;
    lamp(&x, &y);
    mid_of(B->light, &mx, &my);
    SDL_Rect clip = {(int)T.bx + T.fr, (int)T.by + T.fr, T.bw - 2 * T.fr, T.bh - 2 * T.fr}, was;
    int clipped = SDL_RenderIsClipEnabled(ui.r);
    SDL_RenderGetClipRect(ui.r, &was);
    SDL_RenderSetClipRect(ui.r, &clip);
    enum { N = 16 };
    SDL_Vertex v[3 * N];                        /* slices, each as bright as it is near the middle of the beam */
    memset(v, 0, sizeof v);
    a = clampf(a, 0, 1);
    for (int i = 0; i < N; i++)
        for (int k = 0; k < 3; k++) {
            float f = (i + (k == 2)) / (float)N, e = 1 - fabsf(2 * f - 1), t = (way_deg(way) + (f - 0.5f) * 45) * ART_PI / 180;
            if (!k) e = 1 - fabsf(2 * (i + 0.5f) / N - 1);
            e = ui_ease(e);
            v[3 * i + k].position = k ? (SDL_FPoint){mx + r * cosf(t), my + r * sinf(t)} : (SDL_FPoint){x, y};
            v[3 * i + k].color = (SDL_Color){255, 230, 146, (Uint8)((k ? 0 : 250) * a * e)};
        }
    SDL_SetRenderDrawBlendMode(ui.r, SDL_BLENDMODE_ADD);
    SDL_RenderGeometry(ui.r, NULL, v, 3 * N, NULL, 0);
    SDL_SetRenderDrawBlendMode(ui.r, SDL_BLENDMODE_BLEND);
    SDL_RenderSetClipRect(ui.r, clipped ? &was : NULL);
}

static void fall(int way, float a)              /* the lit squares */
{
    SDL_Texture *t = light(way);
    if (!t || a <= 0) return;
    SDL_SetTextureAlphaMod(t, (Uint8)(255 * clampf(a, 0, 1)));
    ui_put(t, T.bx, T.by, (float)T.bw, (float)T.bh);
}

static void draw_beam(int way, float dim)
{
    if (fx.kind == FX_BEAM && moving()) {
        float t = since() / (float)BEAM_MS, k = ui_ease(t);
        int d = (fx.to - fx.from) & 7;
        if (d > 4) d -= 8;
        fall(fx.from, dim * (1 - 3 * t));
        fall(fx.to, dim * (3 * t - 2));
        cone(fx.from + d * k, 0.75f * dim);
        return;
    }
    fall(way, dim);
    cone((float)way, 0.55f * dim);
    if (pick >= SM_BEAM && pick < SM_GO) {      /* where it would look */
        fall(pick - SM_BEAM, 0.5f * dim);
        cone((float)(pick - SM_BEAM), 0.3f * dim);
    }
}

/* the squares the patrol boat's lantern lights */
static void draw_lantern(int c, float x, float y, float a)
{
    SDL_Texture *t = t_pic[SMA_LAMPLIGHT];
    float cx, cy;
    mid_of(c, &cx, &cy);
    tint(t, 255, 120, 40, a);
    SDL_SetTextureBlendMode(t, SDL_BLENDMODE_ADD);
    ui_put_c(t, x, y, 0.97f * T.c, 0.97f * T.c);
    for (int k = 0; k < 4; k++) {
        float qx, qy;
        if (B->next[c][k] < 0) continue;
        mid_of(B->next[c][k], &qx, &qy);
        ui_put_c(t, x + qx - cx, y + qy - cy, 0.97f * T.c, 0.97f * T.c);
    }
}

static void along(int a, int m, int b, float t, float *x, float *y)   /* from a to b, by m when there is one */
{
    float x0, y0, x1, y1;
    if (m >= 0) {
        if (t < 0.5f) { b = m; t *= 2; }
        else { a = m; t = 2 * t - 1; }
    }
    mid_of(a, &x0, &y0);
    mid_of(b, &x1, &y1);
    *x = x0 + (x1 - x0) * t;
    *y = y0 + (y1 - y0) * t;
}

static void draw_eye(float x, float y, float a) /* the boat was seen: a gold ring opening round it */
{
    float t = 1 - a;
    ui_mark_gold_a(x, y, (1.3f + 0.9f * t) * T.c, clampf(1.4f * a, 0, 1));
}

/* the smuggler's way through the night, up to n rounds and a part */
static void draw_trail(float n)
{
    const uint8_t *s = SMA_SAIL[P->night];
    pzk_rgba c = {s[0], s[1], s[2], 230}, dark = {8, 16, 34, 150};
    for (int pass = 0; pass < 2; pass++)
        for (int i = 0; i < P->round && i < n; i++) {
            const smg_round *r = &P->log[i];
            float t = clampf(n - i, 0, 1), x0, y0, x1, y1;
            int m = r->fast ? smg_between(B, r->beam, r->patrol, r->from, r->to) : -1;
            mid_of(r->to, &x1, &y1);
            float w = (pass ? 0.09f : 0.17f) * T.c;
            pzk_rgba k = pass ? c : dark;
            if (r->from < 0) { pzk_dot(x1, y1, 2.2f * w, 0, k, 0); continue; }
            mid_of(r->from, &x0, &y0);
            if (m >= 0) {
                float mx, my, t1 = clampf(2 * t, 0, 1), t2 = clampf(2 * t - 1, 0, 1);
                mid_of(m, &mx, &my);
                pzk_line(x0, y0, x0 + (mx - x0) * t1, y0 + (my - y0) * t1, w, 0, k, 0);
                if (t2 > 0) {
                    pzk_dot(mx, my, w, 0, k, 0);
                    pzk_line(mx, my, mx + (x1 - mx) * t2, my + (y1 - my) * t2, w, 0, k, 0);
                }
            } else if (r->from != r->to) pzk_line(x0, y0, x0 + (x1 - x0) * t, y0 + (y1 - y0) * t, w, 0, k, 0);
            if (t >= 1) pzk_dot(x1, y1, 2.0f * w, 0, k, 0);
        }
}

static void draw_mist(void)
{
    if (!mist[watching()] || V.phase >= SM_DAWN || moving()) return;
    if (chance_n != G.n) {                      /* (smg_chart reads only what everybody saw) */
        chance_n = G.n;
        smg_chart(B, P, chance);
    }
    if (V.phase == SM_ENTER) return;            /* nothing to know yet: the whole top row */
    SDL_Texture *t = t_pic[SMA_MIST];
    for (int c = 0; c < B->n; c++) {
        if (chance[c] <= 0) continue;
        float x, y;
        mid_of(c, &x, &y);
        tint(t, 186, 206, 236, 0.30f);
        ui_put_c(t, x + 0.05f * T.c * (art_hash(c, 1) - 0.5f), y + 0.05f * T.c * (art_hash(c, 2) - 0.5f), 1.18f * T.c,
                 1.12f * T.c);
    }
}

static void dot(int c, int rings, float a)      /* a square to go to; rings: two squares, a wake */
{
    float x, y;
    mid_of(c, &x, &y);
    pzk_rgba cream = {255, 246, 214, (Uint8)(250 * a)}, ink = {10, 22, 46, (Uint8)(170 * a)};
    if (rings) put(SMA_FOAM, x, y, 1, 0.75f * a);
    pzk_dot(x, y, 0.31f * T.c, 0, ink, 0);
    pzk_dot(x, y, 0.22f * T.c, 0, cream, 0);
}

static float nudged(void)                       /* 1..0 after a tap where nothing can go */
{
    int t = nudge ? (int)(ui_ms() - nudge) : NUDGE_MS;
    if (t >= NUDGE_MS) return 0;
    ui_animate();
    return 1 - t / (float)NUDGE_MS;
}

/* seen: a red sign over the boat, as long as the light is on it; new 1..0: it has just come */
static void draw_alarm(float x, float y, float new)
{
    float beat = 0.5f + 0.5f * sinf(ui_play_ms() / 170.0f), d = (0.44f + 0.05f * beat + 0.3f * new) * T.c;
    x += 0.34f * T.c;
    y -= 0.44f * T.c;
    pzk_dot(x, y, d + fmaxf(3, 0.07f * T.c), 0, (pzk_rgba){255, 246, 230, 255}, 0);
    pzk_dot(x, y, d, 0, (pzk_rgba){214, 40, 30, 255}, 0);
    pzk_line(x, y - 0.26f * d, x, y + 0.04f * d, 0.15f * d, 0, (pzk_rgba){255, 255, 255, 255}, 0);
    pzk_dot(x, y + 0.27f * d, 0.17f * d, 0, (pzk_rgba){255, 255, 255, 255}, 0);
    ui_animate();
}

static void draw_heads(void)                    /* the beam: the ways it can turn, arrow heads round the lamp */
{
    float x, y;
    lamp(&x, &y);
    for (int d = -SM_TURN; d <= SM_TURN; d++) {
        if (!d) continue;
        int way = (V.beam + d) & 7;
        float t = way_deg((float)way) * ART_PI / 180, r = 0.68f * T.c, q = 0.13f * T.c;
        float px = x + r * cosf(t), py = y + r * sinf(t), ux = cosf(t), uy = sinf(t);
        for (int pass = 0; pass < 2; pass++) {
            pzk_rgba c = pass ? (pzk_rgba){255, 226, 120, 255} : (pzk_rgba){10, 22, 46, 190};
            float w = (pass ? 0.075f : 0.15f) * T.c;
            for (int e = -1; e <= 1; e += 2)
                pzk_line(px + q * ux, py + q * uy, px - q * ux * 0.5f - e * q * uy, py - q * uy * 0.5f + e * q * ux, w, 0, c, 0);
            pzk_dot(px + q * ux, py + q * uy, w, 0, c, 0);
        }
    }
}

static void draw_choices(void)                  /* the person to move: where they can go */
{
    uint8_t mv[SM_MOVES];
    int n = smg_moves(B, &V, mv);
    float x, y, lit = nudged(), beat = 0.5f + 0.5f * sinf(ui_play_ms() / 330.0f);
    for (int i = 0; i < n; i++) {
        int m = mv[i];
        if (m >= SM_BEAM || m == pick || m == (V.phase == SM_KEEP ? V.patrol : V.boat)) continue;
        if (V.phase == SM_ENTER) {              /* no boat on the water yet: one on each square it can come in on */
            mid_of(m, &x, &y);
            ui_mark_gold_a(x, y, 1.15f * T.c, clampf(0.25f + 0.4f * beat + lit, 0, 1));
            put(SMA_BOAT0 + V.night, x, y, 0.72f + 0.08f * beat, pick >= 0 ? 0.35f : 0.6f);   /* pale: places, not boats */
            ui_animate();
            continue;
        }
        if (lit > 0) {
            mid_of(m, &x, &y);
            ui_mark_gold_a(x, y, 1.1f * T.c, lit);
        }
        dot(m, V.phase == SM_ROW && B->dist[V.boat][m] == 2, 1);
    }
    if (pick < 0 || pick >= SM_BEAM) return;
    mid_of(pick, &x, &y);                       /* the piece shown where it would go */
    int me = V.phase == SM_KEEP ? SMA_PATROL : SMA_BOAT0 + V.night, home = V.phase == SM_KEEP ? V.patrol : V.boat;
    if (me == SMA_PATROL) draw_lantern(pick, x, y, 0.3f);
    if (me != SMA_PATROL && home >= 0 && B->dist[home][pick] == 2) {
        float hx, hy;
        mid_of(home, &hx, &hy);
        put(SMA_FOAM, hx, hy + 0.12f * T.c, 1.05f, 1);
    }
    ui_mark_gold(x, y, 1.45f * T.c);
    if (!(drag.on && drag.moved)) put(me, x, y, pick == home ? 1.1f : 1, pick == home ? 1 : 0.85f);
}

/* ---- who is what: nightfall, and the hand ------------------------------------------------------------------------ */
#define BIG 2.6f                                /* the pieces of the show, in squares */
static void put_big(int kind, float x, float y, float k, float flat, float a)   /* flat: as it turns over, 0..1 */
{
    int d = (int)(BIG * T.c);
    if (a <= 0 || k <= 0) return;
    if (!t_big[kind]) {
        sma_paint(kind, d, ui_buf(d, d));
        tex(&t_big[kind], d, d, ui_buf(d, d));
    }
    tint(t_big[kind], 255, 255, 255, a);
    ui_put_c(t_big[kind], x, y, k * d * flat, k * d);
}

/* The keeper's own boat, big; it turns over: the lighthouse, and the patrol boat out from behind it; both go to their
 * places. Meanwhile the smuggler's boat, at the open sea, slips away into the dark. */
static void draw_roles(int t)
{
    float in = ui_ease(clampf(t / 300.0f, 0, 1)), turn = clampf((t - 950) / 400.0f, 0, 1), veil = in * (1 - ui_ease(clampf((t - 1900) / 600.0f, 0, 1)));
    float out = ui_ease(clampf((t - 1300) / 300.0f, 0, 1)), go = ui_ease(clampf((t - 1950) / 600.0f, 0, 1)), x, y, x1, y1, x2, y2;
    float ring = clampf((t - 2550) / (float)(NIGHT_MS - 2550), 0, 1);
    ui_fill(T.bx + T.fr, T.by + T.fr, (float)(T.bw - 2 * T.fr), (float)(T.bh - 2 * T.fr), 4, 10, 26, (Uint8)(150 * veil));
    xy(B->w / 2.0f, 0.60f * B->h, &x, &y);
    if (turn < 0.5f) {
        ui_mark_gold_a(x, y, 1.5f * BIG * T.c, 0.7f * in);
        put_big(SMA_BOAT0 + !P->night, x, y, 0.7f + 0.3f * in, cosf(turn * ART_PI), in);
    } else {
        mid_of(P->patrol, &x2, &y2);
        x1 = x + 1.35f * T.c * out, y1 = y + 0.75f * T.c * out;
        x1 += (x2 - x1) * go, y1 += (y2 - y1) * go;
        put_big(SMA_PATROL, x1, y1, (0.75f + (0.98f / BIG - 0.75f) * go), 1, out);
        if (ring > 0) ui_mark_gold_a(x2, y2, (1.2f + 1.2f * ring) * T.c, 1 - ring);
        mid_of(B->light, &x2, &y2);
        if (ring > 0) ui_mark_gold_a(x2, y2, (1.5f + 1.2f * ring) * T.c, 1 - ring);
        y2 += ((0.5f - SMA_LAMP) * TOWER - LAMP_UP) * T.c;
        x1 = x - 0.5f * T.c * out, y1 = y;
        put_big(SMA_TOWER, x1 + (x2 - x1) * go, y1 + (y2 - y1) * go, 1 + (TOWER / BIG - 1) * go, sinf((turn - 0.5f) * ART_PI), 1);
    }
    float off = ui_ease(clampf((t - 900) / 1300.0f, 0, 1));
    xy(B->w / 2.0f + 1.6f * off, 1.1f - 0.4f * off, &x, &y);
    put_big(SMA_BOAT0 + P->night, x, y, 0.62f - 0.2f * off, 1, in * (1 - off));
}

/* the hand: the coming in, a row, the beam: each until a person has done it once */
static ghost_hand hint[3] = {{.key = "smugglers/enter"}, {.key = "smugglers/row"}, {.key = "smugglers/keep"}};
static int job(void) { return P->phase == SM_ENTER ? 0 : P->phase == SM_ROW ? 1 : 2; }

static int hint_cell(void)                      /* a dark square: to come in on; the one nearest to a free cove */
{
    uint8_t mv[SM_MOVES];
    int n = smg_moves(B, P, mv), best = -1, least = 1000;
    for (int i = 0; i < n; i++) {
        int m = mv[i], d = 99;
        if (m >= SM_BEAM || m == P->boat) continue;
        for (int k = 0; k < B->coves; k++)
            if (!(P->landed >> k & 1) && B->dist[m][B->at[k]] < d) d = B->dist[m][B->at[k]];
        d = 2 * d + 20 * smg_lit(B, P->beam, m);
        if (d < least) least = d, best = m;
    }
    return best;
}

static int hint_beam(float *x, float *y)        /* a way to turn the beam, and a square to tap for it; -1 none */
{
    for (int d = 1; d < 8; d += 6) {            /* an eighth of a turn, the one way or the other */
        int way = (P->beam + d) & 7, best = -1;
        float far = 0, lx, ly;
        mid_of(B->light, &lx, &ly);
        for (int c = 0; c < B->n; c++) {
            float cx, cy;
            if (!smg_lit(B, way, c) || can(c)) continue;
            mid_of(c, &cx, &cy);
            float r = hypotf(cx - lx, cy - ly);
            if (way_to(cx, cy) == way && r < 3.2f * T.c && r > far) far = r, best = c;
        }
        if (best >= 0) { mid_of(best, x, y); return way; }
    }
    return -1;
}

static void show_how(int mine)
{
    int j = job();
    for (int i = 0; i < 3; i++) if (i != j) gh_ms(&hint[i], 0);
    int ms = gh_ms(&hint[j], mine && pick < 0 && !drag.on && !ui_covered() && !ui_replaying());
    if (ms < 0) return;
    ms %= GH_TWICE + 1400;
    float x, y, a = clampf((ms - GH_TAP) / 200.0f, 0, 1) * clampf((GH_TWICE - ms) / 300.0f, 0, 1);
    if (j == 2) {
        int way = hint_beam(&x, &y);
        if (way < 0) return;
        fall(way, 0.55f * a);
        cone((float)way, 0.4f * a);
    } else {
        int c = hint_cell();
        if (c < 0) return;
        mid_of(c, &x, &y);
        ui_mark_gold_a(x, y, 1.45f * T.c, a);
        put(SMA_BOAT0 + P->night, x, y, 1, 0.8f * a);
    }
    gh_tap_twice(x, y + 0.1f * T.c, 1.5f * T.c, ms, 0);
}

/* the end card's table: each smuggler's crates, and the round the last one was landed in (it settles a tie) */
static void draw_result(void)
{
    if (!ui_over()) return;
    float u = ui.unit;
    box r = ui_end_room(5.2f * u, 2.1f * u);
    if (r.w <= 0) return;
    float h = r.h / 2, k = fminf(h, r.w / 5);
    for (int p = 0; p < 2; p++) {
        float y = r.y + h * (p + 0.5f), x = r.x + (r.w - 5 * k) / 2;
        SDL_Texture *boat = t_pic[SMA_BOAT0 + p], *crate = t_pic[SMA_CRATE], *glass = t_glass;
        const uint8_t *ink = ui_table_ink();
        tint(boat, 255, 255, 255, 1);
        tint(crate, 255, 255, 255, 1);
        ui_put_c(boat, x + 0.5f * k, y, 0.85f * k, 0.85f * k);
        ui_put_c(crate, x + 1.6f * k, y, 0.62f * k, 0.62f * k);
        ui_number(x + 2.35f * k, y, 0.55f * k, P->crates[p], 1);
        if (!P->crates[p] || !glass) continue;
        tint(glass, ink[0], ink[1], ink[2], 0.75f);
        ui_put_c(glass, x + 3.6f * k, y, 0.5f * k, 0.5f * k);
        ui_number(x + 4.4f * k, y, 0.45f * k, P->last[p], 1);
    }
}

static void draw(void)
{
    look();
    if (!ui_replaying() && !ui_handing() && !busy() && P->phase < SM_DAWN && ui.viewer != turn() && !bot_at(turn()))
        ui_handoff(turn());                     /* (the app closed between a move and its hand-off) */
    int roles = fx.kind == FX_NIGHT && moving() ? since() : -1;   /* the show of who is what */
    float x, y, dawn = 0, t = fx.kind ? clampf(since() / (float)fx_ms(), 0, 1) : 1, trail = -1;
    int now = moving(), after = fx.kind ? since() - fx_ms() : 100000;
    if (fx.kind && busy()) ui_animate();
    if (P->phase >= SM_DAWN) {                  /* the sun comes up, then the trail */
        int e = fx.kind && fx.dawn ? after - fx.rest : 100000;
        dawn = ui_ease(clampf(e / (float)DAWN_MS, 0, 1));
        trail = fmaxf(0, (e - DAWN_MS) / (float)TRAIL_MS);
    }
    ui_put(t_bay, T.bx, T.by, (float)T.bw, (float)T.bh);
    if (dawn > 0)
        ui_fill(T.bx + T.fr, T.by + T.fr, (float)(T.bw - 2 * T.fr), (float)(T.bh - 2 * T.fr), 255, 168, 120,
                (Uint8)(64 * dawn));
    draw_beam(V.beam, 1 - 0.8f * dawn);
    draw_mist();

    /* the foam everybody sees; the smuggler's own, not known yet, fainter */
    int wake = smg_wake(&V), last = V.round - 1, hop = 0;   /* hop: a crate in the air, at hx, hy, hk its size */
    float hx = 0, hy = 0, hk = 1;
    if (dawn < 1) {
        if (wake >= 0) {
            mid_of(wake, &x, &y);
            put(SMA_FOAM, x, y, 1.05f, (fx.kind == FX_ROW ? t : 1) * (1 - dawn));
        }
        if (secret && last >= 0 && V.log[last].fast) {
            mid_of(V.log[last].from, &x, &y);
            put(SMA_FOAM, x, y, 0.85f, 0.45f * (1 - dawn));
        }
    }
    for (int k = 0; k < B->coves; k++) {        /* the crates ashore, a lantern on each */
        if (!(V.landed >> k & 1)) {             /* a cove still free: the crate it waits for, faint */
            mid_of(B->at[k], &x, &y);
            put(SMA_CRATE, x, y, 0.78f, 0.34f * (1 - dawn));
            continue;
        }
        float a = 1, x0, y0;
        int fresh = -1;                         /* the round it was landed in */
        for (int i = 0; i < V.round; i++) if (V.log[i].cove == k) fresh = i;
        if (now && fx.kind == FX_ROW && !secret && fresh == last - 1) a = t;
        int told = !secret || fresh < last || P->phase >= SM_DAWN;   /* the keeper knows */
        jetty(k, &x, &y);
        if (secret && fresh == last && fx.kind == FX_ROW && since() < HOP_AT + 2 * HOP_MS) {   /* out of the boat */
            float h = clampf((since() - HOP_AT) / (float)HOP_MS, 0, 1), g = clampf((since() - HOP_AT) / (float)HOP_MS - 1, 0, 1);
            ui_animate();
            if (h <= 0) continue;
            hop = h < 1;
            mid_of(B->at[k], &x0, &y0);
            hx = x0 + (x - x0) * h;
            hy = y0 + (y - y0) * h - 0.75f * T.c * sinf(ART_PI * h);
            hk = 0.62f + 0.38f * h + 0.45f * sinf(ART_PI * h);
            if (h >= 1) ui_mark_gold_a(x, y, (1.2f + 1.2f * g) * T.c, 1 - g);
            if (hop) continue;                  /* (over the boat) */
        }
        if (told) ui_mark_gold_a(x, y, 1.25f * T.c, 0.75f * a);
        put(SMA_CRATE, x, y, 1 + 0.5f * (1 - a), told ? a : 0.85f);
    }

    if (now && fx.kind == FX_SAIL) along(fx.from, fx.mid, fx.to, ui_ease(t), &x, &y);
    else mid_of(V.patrol, &x, &y);
    float px = x, py = y;
    float glide = now && fx.kind == FX_SAIL ? t : 1;   /* as it sails: out, then on again round its new place */
    if (roles < 0) draw_lantern(glide < 0.5f ? fx.from : V.patrol, px, py,
                 (V.phase == SM_ENTER && secret ? 0.25f : 0.5f) * (1 - dawn) * fabsf(2 * glide - 1));

    int mine = !busy() && !ui_handing() && P->phase < SM_DAWN && ui.viewer == turn() && !bot_at(turn());
    if (mine && V.phase == SM_KEEP) {           /* the keeper's own boat */
        ui_mark_gold_a(px, py, 1.35f * T.c, 0.35f + 0.25f * sinf(ui_play_ms() / 330.0f));
        ui_animate();
    }
    if (mine) draw_choices();

    /* where the keeper last saw it, gone since */
    if (!secret && last >= 0 && (V.log[last].kept ? V.log[last].seen2 : V.log[last].seen) < 0) {
        const smg_round *r = &V.log[last];
        int ghost = r->glimpse >= 0 ? r->glimpse : r->seen >= 0 && r->kept && r->seen2 < 0 ? r->seen : -1;
        if (ghost < 0 && r->seen < 0 && last && !r->kept) ghost = V.log[last - 1].seen2;
        if (ghost >= 0 && (!now || fx.kind != FX_ROW)) {
            mid_of(ghost, &x, &y);
            put(SMA_BOAT0 + V.night, x, y, 0.95f, 0.32f);
        }
    }
    if (trail >= 0) draw_trail(trail);
    /* the boat: the smuggler's own, or in the light */
    int lit = -1;
    if (last >= 0) {
        const smg_round *r = &V.log[last];
        lit = V.phase >= SM_DAWN ? V.boat : r->kept ? r->seen2 : r->seen;
    }
    int boat = secret ? V.boat : lit;
    if (boat >= 0) {
        float a = 1;
        if (now && fx.kind == FX_ROW && secret) {
            if (fx.from < 0) { mid_of(fx.to, &x, &y); a = t; y -= 0.5f * T.c * (1 - ui_ease(t)); }
            else {
                along(fx.from, fx.mid, fx.to, ui_ease(t), &x, &y);
                y -= 0.05f * T.c * fabsf(sinf(3 * ART_PI * t));   /* the oars' strokes */
            }
        } else {
            mid_of(boat, &x, &y);
            if (now && !secret) a = clampf(6 * t - 5, 0, 1);   /* it comes out of the dark as the light lands */
        }
        if (drag.on == 1 && drag.moved) { x = drag.x; y = drag.y - 0.35f * T.c; }
        int alarm = lit >= 0 && V.phase < SM_DAWN && !now && secret && hunted();
        float new = fx.kind && fx.seen ? 1 - clampf(after / 350.0f, 0, 1) : 0;
        if (alarm) ui_mark_glow(x, y, 1.7f * T.c);
        else if (lit >= 0 && V.phase < SM_DAWN && (!now || a < 1)) ui_mark_gold_a(x, y, 1.5f * T.c, 0.8f * a);
        if (fx.kind && fx.seen && after >= 0 && after < SEEN_MS && dawn <= 0 && !hunted()) {
            draw_eye(x, y, 1 - after / (float)SEEN_MS);
            ui_animate();
        }
        if (P->phase >= SM_DAWN && P->caught[P->night] && after >= 0) ui_mark_glow(x, y, 1.9f * T.c);
        if (trail >= 0 && !P->caught[P->night]) a = clampf(trail - P->round + 1, 0, 1);   /* at the trail's end */
        put(SMA_BOAT0 + V.night, x, y, 1, a);
        int ashore = secret && last >= 0 && V.log[last].cove >= 0 && since() < HOP_AT + 2 * HOP_MS && fx.kind == FX_ROW;
        if (P->phase < SM_DAWN && (!ashore || since() < HOP_AT))   /* the next crate, on its deck */
            put(SMA_CRATE, x + 0.2f * T.c, y + 0.2f * T.c, 0.5f, a);
        if (hop) put(SMA_CRATE, hx, hy, hk, 1);
        if (alarm) draw_alarm(x, y, new);
    }
    if (drag.on == 2 && drag.moved) { px = drag.x; py = drag.y - 0.35f * T.c; }
    if (roles < 0) put(SMA_PATROL, px, py, 1, 1);
    mid_of(B->light, &x, &y);                   /* the lighthouse stands before its beam */
    if (roles < 0) put(SMA_TOWER, x, y + ((0.5f - SMA_LAMP) * TOWER - LAMP_UP) * T.c, 1, 1);
    lamp(&x, &y);
    if (roles < 0) ui_mark_gold_a(x, y, 1.1f * T.c, 0.9f * (1 - 0.6f * dawn));
    if (roles >= 0) draw_roles(roles);

    if (mine && V.phase == SM_KEEP) draw_heads();
    if (P->phase == SM_DAWN && !busy()) {       /* on to the second night */
        xy(B->w / 2.0f, B->h - 1.5f, &x, &y);
        ui_button(x, y, 1.25f * ui.unit, ICON_ARROW, UI_ON | UI_LIT);
    }
    show_how(mine);
    draw_result();
    ui_tool(0, ICON_TICK, mine && pick >= 0 ? UI_ON | UI_LIT : UI_DIM);
    ui_tool(1, ICON_HINT, mist[watching()] ? UI_ON : 0);
}

/* ---- the pointer ------------------------------------------------------------------------------------------------- */
static void own(int m)                          /* a person's own move: the hand has nothing more to show there */
{
    int j = job();
    if (act(m)) gh_learnt(&hint[j]);
}

static void choose(int m)                       /* a move under the finger: shown, or played the second time */
{
    if (m < 0 || !can(m)) {
        ui_sound(SND_DENY);
        nudge = ui_ms() ? ui_ms() : 1;
        ui_animate();
        return;
    }
    if (pick == m) { own(m); return; }
    pick = m;
    ui_sound(SND_TAP);
}

static void press(float x, float y)
{
    drag.on = 0;
    int tool = ui_tool_hit(x, y);
    if (tool == 1) {
        mist[watching()] ^= 1;
        ui_sound(SND_TAP);
        return;
    }
    if (over() || busy()) return;
    if (P->phase == SM_DAWN) { act(SM_GO); return; }
    if (ui.viewer != turn()) return;
    if (tool == 0) {
        if (pick >= 0) own(pick);
        else ui_sound(SND_DENY);
        return;
    }
    int c = cell_at(x, y), keep = P->phase == SM_KEEP;
    drag.x0 = drag.x = x;
    drag.y0 = drag.y = y;
    drag.moved = 0;
    if (c >= 0 && c == (keep ? P->patrol : P->boat)) drag.on = keep ? 2 : 1;
    else if (keep && c == B->light) drag.on = 3;
    else if (keep && (c < 0 || !can(c))) {      /* anywhere else in the bay: the beam */
        if (x < T.bx || y < T.by || x > T.bx + T.bw || y > T.by + T.bh) return;
        int w = way_to(x, y);
        choose(w < 0 ? -1 : SM_BEAM + w);
    } else if (c >= 0) choose(c);
}

static void motion(float x, float y)
{
    if (!drag.on) return;
    drag.x = x;
    drag.y = y;
    if (hypotf(x - drag.x0, y - drag.y0) > 0.3f * T.c) drag.moved = 1;
    if (drag.moved) {
        int w = drag.on == 3 ? way_to(x, y) : -1, c = drag.on == 3 ? (w < 0 ? -1 : SM_BEAM + w) : cell_at(x, y);
        pick = c >= 0 && can(c) ? c : -1;
    }
    ui_animate();
}

static void release(float x, float y)
{
    if (!drag.on) return;
    motion(x, y);
    int on = drag.on;
    drag.on = 0;
    if (!drag.moved) {                          /* a tap on the piece itself: to stay there */
        if (on == 3) ui_sound(SND_DENY);
        else choose(on == 2 ? P->patrol : P->boat);
        return;
    }
    int home = on == 2 ? P->patrol : on == 1 ? P->boat : -1;
    if (pick >= 0 && pick != home) own(pick);
    else pick = -1;                             /* put back */
}

/* ---- the shell's pictures ---------------------------------------------------------------------------------------- */
static void bar(int player, box b)              /* the crates ashore; the smuggler: the rounds left; the keeper: a
                                                 * lighthouse */
{
    int s = (int)(0.62f * ui.unit);
    if (made_small != s) {
        made_small = s;
        for (int k = 0; k < 2; k++) {
            sma_paint(k ? SMA_TOWER : SMA_CRATE, s, ui_buf(s, s));
            tex(&t_small[k], s, s, ui_buf(s, s));
        }
    }
    look();
    if (V.phase < SM_DAWN && player == V.night) b = ui_bar_countdown(b, B->rounds - V.round + (V.phase == SM_KEEP));
    int n = V.crates[player], r = V.round - 1;  /* (a crate still in the air is not counted yet) */
    if (secret && player == V.night && fx.kind == FX_ROW && since() < HOP_AT + HOP_MS && r >= 0 && V.log[r].cove >= 0) n--;
    float x = ui_bar_number(b, t_small[0], n);
    if (V.phase < SM_DAWN && player != V.night && x + 1.3f * s < b.x + b.w)
        ui_put(t_small[1], x + 0.35f * s, b.y + (b.h - s) / 2, (float)s, (float)s);
}

static void token(int player, int size, uint8_t *rgba) { sma_paint(SMA_BOAT0 + (player & 1), size, rgba); }

static void piece(uint8_t *o, int W, int H, int kind, float x, float y, float size)   /* into a picture */
{
    int d = (int)size;
    uint8_t *p = d > 3 ? malloc((size_t)d * d * 4) : NULL;
    if (!p) return;
    sma_paint(kind, d, p);
    art_blend(o, W, H, p, d, d, (int)(x - d / 2.0f), (int)(y - d / 2.0f));
    free(p);
}

/* the picker's cards: each bay whole; the menu's: the lighthouse from close, the boat slipping past its beam */
static void thumb(int variant, int size, uint8_t *rgba)
{
    smg_bay *b = malloc(sizeof *b);
    if (!b) return;
    int menu = variant < 0, v = menu ? 0 : variant, f = (int)fmaxf(2, 0.045f * size), W = size, H = size;
    static const int BEAM[SM_VARIANTS] = {1, 7, 3};
    smg_bay_make(b, v);
    float c, lx = b->light % b->w + 0.5f, ly = b->light / b->w + 0.5f, x0, y0;
    if (menu) {
        c = (size - 2 * f) / 4.6f;
        x0 = f + 1.75f * c - lx * c;
        y0 = f + 2.6f * c - ly * c;
    } else {
        c = (size - 2 * f) / (b->h + TOP + FOOT);
        W = (int)(c * (b->w + 2 * SIDE)) + 2 * f;
        x0 = f + SIDE * c;
        y0 = f + TOP * c;
    }
    uint8_t *o = malloc((size_t)W * H * 4);
    if (!o) { free(b); return; }
    art_plank(W - 2 * f, H - 2 * f, f, o);
    sma_sheet s = {o, W, H, x0, y0, c, 0};
    sma_bay(&s, b, f, f, W - f, H - f);
    int way = menu ? 1 : BEAM[v];
    float ax = x0 + lx * c, ay = y0 + (ly - LAMP_UP) * c;
    for (int y = f; y < H - f; y++)             /* the light: its fall and its cone */
        for (int x = f; x < W - f; x++) {
            float dx = x + 0.5f - ax, dy = y + 0.5f - ay, a = 0;
            if (!menu) a = 0.46f * sma_light(b, way, (x + 0.5f - x0) / c, (y + 0.5f - y0) / c);
            float off = fabsf(remainderf(atan2f(dx, -dy) * 180 / ART_PI - 45 * way, 360)), r = hypotf(dx, dy) / c;
            a += (menu ? 1.15f : 0.6f) * ui_ease(clampf(1 - off / (menu ? 25 : 22.5f), 0, 1)) / (1 + (menu ? 0.45f : 0.8f) * r);
            uint8_t *p = o + 4 * (y * W + x);
            p[0] = (uint8_t)fminf(255, p[0] + 255 * a);
            p[1] = (uint8_t)fminf(255, p[1] + 222 * a);
            p[2] = (uint8_t)fminf(255, p[2] + 128 * a);
        }
    if (menu) {
        piece(o, W, H, SMA_FOAM, x0 + (lx + 0.55f) * c, y0 + (ly + 1.25f) * c, 1.0f * c);
        piece(o, W, H, SMA_BOAT1, x0 + (lx + 1.75f) * c, y0 + (ly + 0.95f) * c, 1.6f * c);
        piece(o, W, H, SMA_PATROL, x0 + (lx + 1.9f) * c, y0 + (ly - 1.75f) * c, 1.15f * c);
    } else {
        for (int k = 0; k < b->coves; k += 2)
            piece(o, W, H, SMA_CRATE, x0 + (b->at[k] % b->w + 0.5f) * c, y0 + (b->at[k] / b->w + 0.5f) * c, 0.75f * c);
        piece(o, W, H, SMA_PATROL, x0 + (b->patrol % b->w + 0.5f) * c, y0 + (b->patrol / b->w + 0.5f) * c, 1.15f * c);
    }
    float d = (menu ? 1.75f : 1.45f) * c;
    piece(o, W, H, SMA_TOWER, x0 + lx * c, ay + (0.5f - SMA_LAMP) * d, d);
    uint8_t *wood = malloc((size_t)W * H * 4);  /* what ran over the frame: the frame again */
    if (wood) {
        art_plank(W - 2 * f, H - 2 * f, f, wood);
        for (int y = 0; y < H; y++)
            for (int x = 0; x < W; x++)
                if (x < f || y < f || x >= W - f || y >= H - f)
                    memcpy(o + 4 * (y * W + x), wood + 4 * (y * W + x), 4);
    }
    free(wood);
    art_blend(rgba, size, size, o, W, H, (size - W) / 2, 0);
    free(o);
    free(b);
}

static const game smugglers_game = {
    .id = "smugglers", .order = 371, .variants = SM_VARIANTS, .fill = 1, .tools = 2, .view = VIEW_OPEN, .hidden = hidden,
    .thumb = thumb, .token = token, .start = start, .layout = layout, .draw = draw,
    .press = press, .motion = motion, .release = release, .turn = turn, .status = status,
    .bar = bar, .script = script, .busy = busy, .history = history,
};
REGISTER_GAME(smugglers_game)
