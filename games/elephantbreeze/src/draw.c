/*
 * Elephant Breeze: video. Gardens seen from the side, one after the other (DESIGN.md "Screen and layers"):
 *   BG1 the UI (the house kit; off in a run: the HUD is sprites), BG2 the garden (thorns, hedges, the pergola, the gates,
 *   the path; its columns are drawn as the camera comes to them), BG3 what is behind it (hills and trees at a quarter of
 *   the speed, the far flower beds at half of it), the backdrop the sky;
 *   sprites: the elephants (OBJ 0, 1), the passengers and signs (2), the kit's (3), bees, air and water (4), the bubble (5).
 * The bubble's rim turns through its eight colours, and loses them as its skin dries. The day goes by with the gardens:
 * the sky's colours and a tint over the two layers, eased from one light to the next.
 * Widescreen: the 320-px stage is centred, more garden on both sides. A phone held upright: a zoomed screen of 480 lines,
 * sky above the pergola, flower beds under the path, the score at the screen's top.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/elephantbreeze/LICENSE.
 */
#include "game.h"
#include "assets.h"
#include "house_ui.h"
#define HT_PIN_SLIDES 1          /* the panel slides in once and whole on an upright phone */
#include "house_tall.h"
#include <stdlib.h>

/* the title logo: one 3-shade ramp per word (light, mid, dark) */
static const rs_color title_ramps[2][3] = {
    {RS_RGB8(214, 224, 255), RS_RGB8(146, 164, 236), RS_RGB8(92, 98, 186)},
    {RS_RGB8(255, 214, 226), RS_RGB8(246, 138, 170), RS_RGB8(186, 70, 124)}};

/* a light: the sky's top, the sky over the hills (RGB), the garden's tint (256: as drawn) */
#define TONES 9
#define LIGHTS 4
#define LIGHT_EVERY 4           /* gardens */
static const int16_t LIGHT[LIGHTS][TONES] = {
    {92, 178, 236, 206, 238, 244, 256, 256, 256},       /* the morning */
    {58, 140, 226, 170, 222, 246, 262, 260, 244},       /* noon */
    {236, 138, 112, 255, 218, 150, 278, 236, 196},      /* the evening */
    {46, 48, 112, 132, 112, 176, 176, 186, 250}};       /* dusk, fireflies */

#define ABOVE       120         /* a phone held upright: the lines above the 240 of the stage */
#define FAR_Y       32          /* the far layer's first line, stage y */
#define FAR_TOP     (FAR_Y + 48)        /* nothing in it above this */
#define BEAM_Y      8
#define BUB_TOP     (TRUNK_Y - 30)      /* a new bubble's place */

static int shown_state = -1, shown_best = -1;
static int32_t tone[TONES];     /* the light now (Q4), eased to the garden's */
static int cols[128];           /* the garden's column in each column of BG2's map, -9999: none */
static int plots_made = -1;     /* w->made when they were drawn (a new course: all of them again) */
static uint32_t plots_seed;
static int view;                /* px the scene is lower than the rules' stage (the title) */
static int far_x;               /* the camera, for the far layer (the raster) */
static int anim;                /* frames: the air's own time */

static int tall(void) { return rs_screen_height() > RS_SCREEN_H; }
static int map_w(void) { return rs_screen_width() > 496 ? 128 : 64; }

static void light(int k, int snap)
{
    int moved = snap;
    for (int i = 0; i < TONES; i++) {
        int to = LIGHT[k][i] * 16, d = to - (int)tone[i];
        if (d) moved = 1;
        tone[i] = snap ? to : tone[i] + (d > 40 || d < -40 ? d / 40 : d > 0 ? 1 : d < 0 ? -1 : 0);
    }
    if (!moved) return;
    for (int i = 0; i < 96; i++) {                      /* the garden's four palettes, the far layer's two */
        int g = i < 64, v[3];
        rs_color c = g ? gm_garden_pal[i] : gm_far_pal[i - 64];
        if (!(i & 15)) continue;
        v[0] = c & 31, v[1] = (c >> 5) & 31, v[2] = (c >> 10) & 31;
        for (int j = 0; j < 3; j++) {
            v[j] = v[j] * (int)(tone[6 + j] / 16) / 256;
            if (v[j] > 31) v[j] = 31;
        }
        rs_pal_set((g ? PAL_GARDEN * 16 : PAL_FAR * 16 - 64) + i, RS_RGB(v[0], v[1], v[2]));
    }
}

static void raster(int line, void *user)
{
    int beam = view > 0 ? BEAM_Y + 32 : BEAM_Y;         /* (a phone's title: its texts are there, no pergola) */
    int top = rs_screen_top(), y = line - view, sky = FAR_Y + 96 + view, k = (line - top) * 256 / (sky - top);
    (void)user;
    if (line <= sky) {
        int c[3];
        for (int i = 0; i < 3; i++) c[i] = (int)((tone[i] * (256 - k) + tone[3 + i] * k) >> 12) + ((line & 4) ? 3 : 0);
        for (int i = 0; i < 3; i++) c[i] = c[i] > 255 ? 255 : c[i];
        rs_pal_set(0, RS_RGB8(c[0], c[1], c[2]));
    }
    if (tall() && shown_state == ST_OVER) rs_bg_enable(RS_BG1, ht_pin_line(HT_PIN_PANEL, line));  /* (the panel slides in: once, not twice) */
    if (line == top || y == beam) rs_bg_enable(RS_BG2, y >= beam);
    if (!tall() && y >= 256 && !(y & 15))               /* (a map of 32 rows: the plain lawn again and again) */
        rs_bg_scroll(RS_BG2, far_x, -view - hu_shake_y() - (y - 240));
    if (line == top || y == FAR_TOP || y == GROUND_Y) rs_bg_enable(RS_BG3, y >= FAR_TOP && y < GROUND_Y);
    if (line == top || y == FAR_Y + FAR_CUT)
        rs_bg_scroll(RS_BG3, far_x / (y >= FAR_Y + FAR_CUT ? 2 : 4) - hu_shake_x(), -FAR_Y - view - hu_shake_y());
}

static void maps_setup(void)
{
    rs_bg_setup(RS_BG1, rs_screen_width() > 512 ? 128 : 64, 64, VR_BG1);    /* (64 rows: the panels slide in) */
    rs_bg_setup(RS_BG2, map_w(), tall() ? 64 : 32, VR_BG2);
    rs_bg_setup(RS_BG3, 64, 32, VR_BG3);
    for (int y = 0; y < 22; y++)
        for (int x = 0; x < 64; x++) rs_bg_put(RS_BG3, x, y, gm_far_map[y * 64 + x]);
    for (int i = 0; i < 128; i++) cols[i] = -9999;
    for (int l = 0; l < RS_BG_COUNT; l++) rs_bg_enable(l, l != RS_BG4);
}

void draw_init(void)
{
    rs_screen_origin(rs_screen_margin());               /* widescreen: the 320-px stage centred */
    if (tall()) {
        int extra = rs_screen_height() - RS_SCREEN_H;   /* a shorter phone: fewer lines */
        rs_screen_origin_v(extra * ABOVE / (ZOOM_H - RS_SCREEN_H) & ~7);
    }
    hu_config hc = hu_defaults();       /* BG1 at VRAM 0, the kit at 0 on palette 0, the logo at 320 on palette 5 */
    hc.obj_tile = KIT_OBJ_TILE;         /* the kit sprites after the game's */
    hc.obj_vram = VR_OBJ;
    hc.obj_pal = 3;
    hu_init(&hc);
    rs_tiles_load(VR_BG2, gm_bg2_tiles, gm_bg2_tile_count);
    rs_tiles_load(VR_BG3, gm_bg3_tiles, gm_bg3_tile_count);
    maps_setup();
    rs_obj_base(VR_OBJ);
    rs_tiles_load(VR_OBJ, gm_obj_tiles, gm_obj_tile_count);
    rs_pal_load(RS_PAL_OBJ(0), gm_obj_pals, 48);        /* (the kit loaded OBJ 3) */
    rs_pal_load(RS_PAL_OBJ(4), gm_obj_pals + 64, 32);
    light(0, 1);
    rs_raster(raster, NULL);
}

/* ---- the garden's columns ------------------------------------------------------------------------------------------------ */
static uint32_t mix(int a, int b) { uint32_t h = (uint32_t)a * 2654435761u ^ (uint32_t)b * 40503u; return h ^ h >> 13; }

/* a cell of this kind? The rows above the beam and under the path go on as their neighbours */
static int is(const world *w, int col, int row, char k)
{
    return world_cell(w, col, row < 0 ? 0 : row >= ROWS ? ROWS - 1 : row) == k;
}

/* the quarter (qx, qy) of a cell of thorns or hedge: which neighbours are the same decides its corner */
static uint16_t plant(const world *w, int col, int row, int qx, int qy, char k)
{
    int sx = qx ? 1 : -1, sy = qy ? 1 : -1;
    int h = is(w, col + sx, row, k), v = is(w, col, row + sy, k), d = is(w, col + sx, row + sy, k);
    int state = h && v ? 3 + d : v ? 2 : h, look = mix(col, row) % (k == '*' ? 4 : 3) == 0;
    return gm_garden_map[(k == '*' ? BLOB_THORN : BLOB_HEDGE) + (look * 5 + state) * 2 + qx + qy * 32];
}

static void draw_col(const world *w, int tx)
{
    int slot = tx & (map_w() - 1), x = tx * 8, col = tx >= 0 ? tx / 2 : (tx - 1) / 2, qx = tx & 1, post = -1;
    for (int i = 0; i < PLOTS; i++)                     /* a gate's post stands on the line between two gardens */
        if (w->g[i].n >= 0 && (x == w->g[i].x0 || x == w->g[i].x0 - 8)) post = x < w->g[i].x0 ? 0 : 1;
    for (int ty = BEAM_Y / 8; ty < (tall() ? 48 : 32); ty++) {
        uint16_t t = 0;
        if (ty < 5) t = gm_garden_map[G_BEAM + (ty - 1) * 32 + (tx & 15)];
        if (ty >= 4 && ty < 26) {
            int row = (ty - 4) / 2, qy = ty & 1;
            char c = world_cell(w, col, row);
            if (c == '*' || c == '#') t = plant(w, col, row, qx, qy, c);
            else if (c == 'F' && row == ROWS - 1) t = gm_garden_map[G_BASIN + qx + qy * 32];
            else if (post >= 0) t = gm_garden_map[(row == 0 ? G_POSTTOP : row == ROWS - 1 ? G_POSTFOOT : G_POST) + post + qy * 32];
        } else if (ty >= 26) t = gm_garden_map[G_GROUND + (ty - 26) * 32 + (tx & 31)];
        rs_bg_put(RS_BG2, slot, ty, t);
    }
    cols[slot] = tx;
}

/* the columns the screen shows, those that are not there yet */
static void draw_cols(const world *w, int cam)
{
    int a = cam + rs_screen_left() - 8, b = cam + rs_screen_right() + 8;
    if (plots_seed != w->seed || w->made < plots_made) for (int i = 0; i < 128; i++) cols[i] = -9999;
    plots_seed = w->seed;
    plots_made = w->made;
    for (int tx = a >= 0 ? a / 8 : -((7 - a) / 8); tx * 8 < b; tx++)
        if (cols[tx & (map_w() - 1)] != tx) draw_col(w, tx);
}

/* ---- sprites -------------------------------------------------------------------------------------------------------- */
static void spr(int id, int x, int y, int prio, int pal, int flags)
{
    const gm_sprite_def *d = &gm_spr[id];
    if (x <= rs_screen_left() - (int)d->w || x >= rs_screen_right() || y <= rs_screen_top() - (int)d->h ||
        y >= rs_screen_bottom()) return;
    rs_spr(x, y, d->tile, d->w, d->h, pal >= 0 ? pal : d->pal, prio, flags);
}
/* ... by its middle */
static void mid(int id, int x, int y, int prio, int flags)
{
    spr(id, x - gm_spr[id].w / 2, y - gm_spr[id].h / 2, prio, -1, flags);
}

static int player_pal(int p) { return p ? hu_player_pal(p) : -1; }

/* a number in gold digits, with its "+" or without */
static void points(int n, int cx, int y, int plus)
{
    int w = (n > 9 ? 2 : 1) + plus, x = cx - w * 7 / 2;
    if (plus) spr(SPR_NUM, x, y, 3, -1, 0), x += 7;
    if (n > 9) spr(SPR_NUM + 1 + n / 10 % 10, x, y, 3, -1, 0), x += 7;
    spr(SPR_NUM + 1 + n % 10, x, y, 3, -1, 0);
}

/* the rim's colours turn round it, and fade as the skin dries; at the end it flashes red, with the ticks (main.c) */
static void bubble_pal(int fresh, int full)
{
    int k = fresh >= full ? 0 : (full - (fresh > 0 ? fresh : 0)) * 250 / full, turn = anim / 5, beat = fresh < DRY_WARN / 2 ? 15 : 30;
    for (int i = 0; i < 8; i++)
        rs_pal_set(RS_PAL_OBJ(PAL_BUBBLE) + 1 + i, hu_lerp_color(gm_obj_pals[PAL_BUBBLE * 16 + 1 + (i + turn) % 8], RS_RGB8(206, 206, 214), k));
    for (int i = 0; i < 4; i++)
        rs_pal_set(RS_PAL_OBJ(PAL_BUBBLE) + 9 + i, hu_lerp_color(gm_obj_pals[PAL_BUBBLE * 16 + 9 + (i + turn / 2) % 4], RS_RGB8(236, 236, 238), k));
    if (fresh < DRY_WARN && fresh > 0 && fresh % beat > beat / 2)
        for (int i = 0; i < 12; i++) rs_pal_set(RS_PAL_OBJ(PAL_BUBBLE) + 1 + i, i < 8 ? RS_RGB8(228, 62, 66) : RS_RGB8(255, 190, 180));
}

/* ---- the elephant ---------------------------------------------------------------------------------------------------------- */
static const int8_t TIP[6][2] = TRUNK_TIPS;

static int trunk_frame(int dx, int dy, int blow)
{
    dx = abs(dx);
    if (!blow) return 0;
    if (dy < 0 || dy * 4 < dx) return 1;
    if (dy * 3 < dx * 2) return 2;
    if (dy * 2 < dx * 3) return 3;
    return dy < dx * 5 ? 4 : 5;
}

/* its trunk's root at x (stage); tx, ty: what it blows at */
static void draw_elephant(const elephant *e, int p, int x, int y, int tx, int ty, int t, int prio)
{
    int left = e->dir < 0, f = trunk_frame(tx - x, y + TRUNK_Y - GROUND_Y - ty, e->blow);
    int id = e->walk ? SPR_ELE_WALK + (e->walk / 6) % 4 : SPR_ELE_IDLE + ((t + p * 60) % 150 > 143), up = e->blow && !e->walk ? (t / 8) & 1 : 0;
    spr(SPR_TRUNK + f, left ? x - 17 : x - 6, y - 44 + up, prio, player_pal(p), left ? RS_SPR_HFLIP : 0);
    spr(id, left ? x - 7 : x - 32, y - 40, prio, player_pal(p), left ? RS_SPR_HFLIP : 0);
}

/* the breath: rings that leave the trunk large and get lost on their way, as its strength does */
static void draw_breath(const elephant *e, int x, int y, int tx, int ty)
{
    int f = trunk_frame(tx - x, y - 24 - ty, 1), sx = x + e->dir * TIP[f][0], sy = y - 24 + TIP[f][1];
    int dx = tx - sx, dy = ty - sy, d = isqrt(dx * dx + dy * dy);
    if (e->blow < 2 || d < 14) return;
    int reach = d < BLOW_REACH - 20 ? d - 8 : BLOW_REACH - 20;
    for (int k = 0; k < 11; k++) {
        int q = (anim * 4 + k * 19) % 209, side = (k & 1 ? 3 : -3) + hu_bob(anim + k * 11, 30, 2);
        if (q > reach) continue;
        mid(SPR_PUFF + q * 4 / 209, sx + dx * q / d - dy * side / d, sy + dy * q / d + dx * side / d, 2, 0);
    }
}

/* ---- the bubble and who is in it ----------------------------------------------------------------------------------------------- */
static int kind_spr(int kind) { static const uint8_t s[P_KINDS] = {SPR_BUTTERFLY, SPR_LADYBIRD, SPR_SNAIL_IN}; return s[kind]; }

static void draw_inside(int kind, int x, int y, int k, int prio)
{
    mid(kind_spr(kind) + (kind == P_SNAIL ? 0 : (anim / (kind == P_BUTTERFLY ? 9 : 5) + k) & 1), x, y, prio, 0);
}

static void draw_bubble(const world *w, int x, int y)
{
    static const int8_t at[3][3][2] = {{{0, 0}}, {{-6, 2}, {6, -2}}, {{-7, 4}, {7, 3}, {0, -7}}};
    const plot *g = &w->g[w->n % PLOTS];
    int f = w->wobble ? (w->wobble / 4) % 2 : (anim / 40) % 4 == 1;
    int n = w->aboard > 3 ? 3 : w->aboard, k = 0;
    if (w->fresh < DRY_WARN) {                          /* about to dry out: it trembles */
        x += (anim / 2) & 1;
        if (w->fresh < DRY_WARN / 2) y += (anim / 3) & 1;
    }
    mid(SPR_BUB0 + n * 2 + f, x, y, 2, 0);
    for (int i = 0; i < g->passes && n; i++)
        if (g->p[i].state == PS_IN && k < n) {
            draw_inside(g->p[i].kind, x + at[n - 1][k][0], y + at[n - 1][k][1] + hu_bob(anim + k * 17, 40, 1), k, 2);
            k++;
        }
}

/* ---- what lives in the gardens ---------------------------------------------------------------------------------------------------- */
static void draw_plot(const world *w, const plot *g, int cam, int y0)
{
    for (int i = 0; i < g->passes; i++) {
        const passenger *p = &g->p[i];
        int x = p->x - cam, y = p->y + y0;
        if (p->state == PS_WAIT) {
            int bob = hu_bob(w->t + i * 23, 70, 3);
            if (p->kind == P_SNAIL) mid(SPR_SNAIL + ((w->t / 24) & 1), x, y - 4 + bob, 1, 0);
            else mid(kind_spr(p->kind) + ((w->t / (p->kind == P_BUTTERFLY ? 8 : 5) + i) & 1), x, y + bob, 1, 0);
        } else if (p->state == PS_IN && w->phase == PH_POP && w->pt > 3) {      /* it popped: back to where it sat, unhurt */
            int k = hu_ease_inout(w->pt - 3, OVER_WAIT - 13, 256), sx = (int)(w->bx / Q) - cam + (i - 1) * 6, sy = (int)(w->by / Q) + y0;
            mid(p->kind == P_SNAIL ? SPR_SNAIL : kind_spr(p->kind) + ((w->t / 3 + i) & 1), sx + (x - sx) * k / 256 + hu_bob(w->t + i * 9, 16, 3), sy + (y - sy) * k / 256 - (k < 128 ? k : 256 - k) / 8, 2, 0);
        } else if (p->state == PS_HOME && p->t < 80) {  /* out at the gate, and away */
            int up = p->t * p->t / 60 + p->t / 3;
            mid(p->kind == P_SNAIL ? SPR_SNAIL : kind_spr(p->kind) + ((w->t / 5 + i) & 1), x + (i - 1) * p->t / 2 + p->t / 3, y - up, 2, 0);
        }
    }
    for (int i = 0; i < g->bees; i++) {
        const bee *b = &g->b[i];
        int x = b->x - cam, y = b->y + y0, left = b->bx == b->ax ? w->bx / Q < b->x : ((w->t + i * 97) / (BEE_T / 2)) & 1;
        if (b->dizzy) mid(SPR_STAR + ((w->t / 5) & 1), x + hu_bob(w->t, 20, 7), y - 10, 2, 0);
        mid(SPR_BEE + ((w->t / 3 + i) & 1), x, y - 1, 2, left ? RS_SPR_HFLIP : 0);
    }
    for (int k = 0; k < g->jets; k++) {
        int x = g->jet[k] - cam, s = world_jet(w, k), t = (w->t + k * JET_T / 2) % JET_T - JET_WARN, foot = GROUND_Y - 10 + y0;
        if (s == 1) mid(SPR_SPLUTTER + ((w->t / 5) & 1), x, foot - 6, 1, 0);
        if (s != 2) continue;
        int h = t < 10 ? JET_H * t / 10 : t > JET_UP - 10 ? JET_H * (JET_UP - t) / 10 : JET_H, top = GROUND_Y + y0 - h + hu_bob(w->t, 12, 2);
        spr(SPR_JETTOP + ((w->t / 5) & 1), x - 12, top - 4, 2, -1, 0);
        for (int y = top + 10; y < foot; y += 16) spr(SPR_JET + ((w->t / 4) & 1), x - 8, y + 16 > foot ? foot - 16 : y, 1, -1, 0);
        for (int j = 0; j < 3; j++) {
            int q = (w->t * 2 + j * 23) % 70;
            mid(SPR_DROP + (j & 1), x + (j & 1 ? 1 : -1) * (8 + q / 8), top + 4 + q * q / 50, 1, 0);
        }
    }
    /* the gate at its end: a bell that rings, a sign with the next garden's number */
    int x = g->x0 + g->w - cam, ring = w->n == g->n + 1 && w->gates;
    if (x > rs_screen_left() - 40 && x < rs_screen_right() + 40) {
        int rung = 1000;
        for (int i = 0; i < POPS && ring; i++)
            if (w->pops[i].x == g->x0 + g->w && w->pops[i].t < rung) rung = w->pops[i].t;
        mid(SPR_BELL, x - 15, TOP_Y + 6 + y0, 1, rung < 60 && (rung / 12) & 1 ? RS_SPR_HFLIP : 0);
        points(g->n + 2, x + 22, GROUND_Y - 25 + y0, 0);
        spr(SPR_SIGN, x + 10, GROUND_Y - 24 + y0, 1, -1, 0);
    }
    /* the wind: a streak now and then in each of its cells */
    if (w->gust > 40)
        for (int col = (cam + rs_screen_left()) / CELL; col * CELL < cam + rs_screen_right(); col++) {
            if (col * CELL < g->x0 || col * CELL >= g->x0 + g->w) continue;
            for (int row = 0; row < ROWS; row++) {
                char c = world_cell(w, col, row);
                uint32_t h = mix(col, row);
                int q = (int)((unsigned)anim + (h >> 4) % 64) % 64;
                if ((c != '<' && c != '>' && c != 'A' && c != 'v') || h % 5 > 2 || q > 44) continue;
                int along = q - 22, cx = col * CELL + 8 - cam, cy = TOP_Y + row * CELL + 8 + y0, f = q < 7 || q > 37;
                if (h % 10 == 1) mid(SPR_LEAF + ((anim / 6) & 1), cx + (c == '>' ? along : c == '<' ? -along : 0), cy + (c == 'v' ? along : c == 'A' ? -along : 0), 2, 0);
                else if (c == '<' || c == '>') mid(SPR_GUSTH + f, cx + (c == '>' ? along : -along), cy, 1, c == '<' ? RS_SPR_HFLIP : 0);
                else mid(SPR_GUSTV + f, cx, cy + (c == 'v' ? along : -along), 1, c == 'v' ? RS_SPR_VFLIP : 0);
            }
        }
}

/* the clouds, and at dusk the fireflies */
static void draw_sky(int cam, int lamp, int y0)
{
    int L = rs_screen_left() - 48, W = rs_screen_width() + 96, T = rs_screen_top(), n = tall() ? 5 : 2;
    for (int i = 0; i < n; i++) {
        int x = (i * 137 + 60 - cam / 8 + anim / 24) % W, y = tall() ? T + 44 + i * 47 % 104 : 44 + i * 26 + y0;
        spr(SPR_CLOUD, L + (x < 0 ? x + W : x), y, 0, -1, 0);
    }
    if (!lamp) return;
    for (int i = 0; i < 9; i++) {
        int x = (i * 89 - cam / 2 + hu_bob(anim + i * 31, 160, 14)) % W, y = 90 + i * 53 % 104 + y0 + hu_bob(anim + i * 47, 120, 9);
        if ((anim + i * 29) % 120 < 84) mid(SPR_GLOW + ((anim + i * 29) % 120 > 60), L + (x < 0 ? x + W : x), y, 1, 0);
    }
}

/* ---- the HUD --------------------------------------------------------------------------------------------------------------------- */
/* the score alone (one bubble, one score, with two elephants too). Where the pergola's leaves are behind it, a board */
static void draw_hud(const world *w)
{
    int cx = RS_SCREEN_W / 2, y = rs_screen_top() + (tall() ? 14 : 10), half = 14;
    hu_number_at(w->score, cx, y, 0, 3);
    if (tall()) return;
    for (int v = w->score; v > 9; v /= 10) half += 6;
    spr(SPR_PLATE, cx - half, y - 4, 3, -1, 0);
    spr(SPR_PLATE, cx + half - 8, y - 4, 3, -1, RS_SPR_HFLIP);
    for (int x = cx - half + 8; x < cx + half - 8; x += 8) spr(SPR_PLATE + 1, x > cx + half - 16 ? cx + half - 16 : x, y - 4, 3, -1, 0);
}

/* it came down on the path: the drops the stones take from its skin */
static void draw_drops(const world *w, int cam, int y0)
{
    int t = w->path_t;
    if (t >= 30) return;
    for (int k = 0; k < 6; k++) {
        int side = k & 1 ? 1 : -1, far = 5 + k / 2 * 7;
        mid(SPR_DROP + (k & 1), w->path_x - cam + side * (6 + far * t / 20), GROUND_Y - 4 + y0 - (5 + k % 3 * 2) * t / 4 + t * t / 9, 2, 0);
    }
}

/* the skin is nearly dry: that way, to the gate, where it is made new (it beckons as the skin ticks) */
static void draw_hurry(const world *w, int cam)
{
    const plot *g = world_plot(w, (int)(w->bx / Q));
    if (!g || w->phase != PH_FLY || w->over_t || w->fresh >= DRY_WARN) return;
    int bx = (int)(w->bx / Q) - cam, x = g->x0 + g->w - cam - 16, edge = rs_screen_visible_x1() - 14;
    if (x > edge) x = edge;
    x -= w->fresh % 15 > 7 ? 3 : 0;
    for (int k = 0; k < 4 && x > bx + 26; k++)          /* two chevrons */
        spr(SPR_AHEAD, x - 8 + (k & 1) * 7, (int)(w->by / Q) - 8 + (k & 2) * 4, 3, -1, k & 2 ? RS_SPR_VFLIP : 0);
}

/* the first garden's lesson, without a word: stand behind the bubble, and hold */
static void draw_hint(const world *w, int touch, int cam)
{
    const elephant *e = &w->e[0];
    int bx = (int)(w->bx / Q) - cam, x = (int)(e->x / Q) - cam, at = bx - 34, down = w->t % 84 > 13;     /* ("hold": down for a good second, then up) */
    if (w->n || w->phase != PH_FLY || (w->blown && w->t > 22 * SEC) || (e->blow == BLOW_RAMP && bx - x > 8)) return;
    if (at < ELE_LEFT) at = ELE_LEFT;
    int near = abs(x - at) < 18, y = tall() ? GROUND_Y + 34 : GROUND_Y + 11;
    if (!near) mid(SPR_ARROW, at, GROUND_Y - 58 + hu_bob(w->t, 32, 3), 3, 0);
    if (touch) {                                        /* the finger stays on the glass: ring after ring round its tip */
        mid(SPR_HAND, at + 2, y + (down ? 3 : -2), 3, 0);
        for (int k = 0; k < 4 && down && w->t / 8 % 2; k++)
            spr(SPR_PRESS, at - 7 + (k & 1) * 8, y - 10 + (k & 2) * 4, 3, -1, (k & 1 ? RS_SPR_HFLIP : 0) | (k & 2 ? RS_SPR_VFLIP : 0));
        return;
    }
    if (near) hu_glyph(HU_BTN_A, at - 8, y - 8, down, 3);
    else mid(SPR_DPAD + down, at, y, 3, at < x ? RS_SPR_HFLIP : 0);
}

/* ---- the UI ---------------------------------------------------------------------------------------------------------------------- */
static void slot_icon(int p, int cx, int cy, int t, void *user)
{
    (void)user;
    spr(SPR_ELE_ICON, cx - 8, cy - 8 + hu_bob(t + p * 16, 64, 1), 3, player_pal(p), 0);
}

static void draw_title(int t, int best)
{
    static const char title[] = "ELEPHANT BREEZE";
    if (!ht_narrow()) {
        if (shown_state != ST_TITLE) hu_logo(title, title_ramps, 2, 1, 0);
        hu_title_draw(t, best);
        hu_title_sprites(t, slot_icon, NULL);
        return;
    }
    ht_title tc = {HTR(PLAY), MAX_PLAYERS, HT_ROW_SLOTS, 0, NULL, 1};
    ht_title_out o;
    if (shown_state != ST_TITLE) ht_logo(title, title_ramps, 2, HT_ROW_LOGO, 0);
    ht_title_draw(&tc, t, best, &o);
    ht_title_sprites(&tc, &o, t, slot_icon, NULL);
}

static void draw_over(const world *w, int t, int best, int new_best, int slide)
{
    static const int medals[4] = MEDAL_SCORES;
    int first = shown_state != ST_OVER || t == RETRY_LOCK, medal = hu_medal_of(w->score, medals);
    const char *back = HTR(BACK_TITLE);                 /* two elephants, one bubble: one score, the same panel */
    if (ht_narrow()) {
        if (first) { ht_banner(4, HTR(GAME_OVER)); ht_gameover_panel(new_best, NULL, back); }
        ht_gameover_sprites(w->score, best, medal, t, slide);
        ht_retry_line_at(ht_gameover_retry_row(NULL), t, RETRY_LOCK, back);
    } else {
        if (first) { hu_banner(4, HTR(GAME_OVER)); hu_gameover_panel(1, new_best, w->score, 0); }
        hu_gameover_sprites(1, w->score, 0, best, medal, t, slide);
        hu_retry_line(t, RETRY_LOCK, back);
    }
}

/* the title: the first garden, the elephant keeps the bubble up */
static void title_world(world *v, int t)
{
    int cam = ht_narrow() ? 16 : -8;                    /* (a phone: no gate without its pergola) */
    int by = ht_narrow() ? RS_SCREEN_H + ht_pin_dy(HT_PIN_TITLE) + 28 - view : 128;     /* under the texts */
    v->cam = cam * Q;
    v->bx = (cam + 148 + hu_bob(t, 230, 8)) * Q;
    v->by = (by + hu_bob(t, 150, 9)) * Q;
    v->phase = PH_FLY;
    v->fresh = DRY_FIRST;
    v->t = t;
    v->wobble = 0;
    v->aboard = 1;
    for (int i = 0; i < PLOTS; i++) v->g[i].passes = 0;         /* (the butterfly is in the bubble) */
    for (int p = 0; p < v->players; p++) {
        v->e[p].x = (cam + (p ? 212 : v->players > 1 ? 104 : 114)) * Q;
        v->e[p].dir = p ? -1 : 1;
        v->e[p].walk = 0;
        v->e[p].blow = (t / 75 + p) % 2 ? BLOW_RAMP : 0;
    }
}

static void draw_scene(const world *w, int state)
{
    int sx = hu_shake_x(), sy = hu_shake_y(), cam = (int)(w->cam / Q) - sx, y0 = view + sy, title = state == ST_TITLE;
    int bx = (int)(w->bx / Q) - cam, by = (int)(w->by / Q) + y0, over = w->over_t > 0;
    far_x = cam;
    draw_cols(w, cam);
    rs_bg_scroll(RS_BG2, cam, -y0);
    for (int i = 0; i < POPS; i++) {
        const pop *q = &w->pops[i];
        int x = q->x - cam, y = q->y + y0 - hu_ease_out(q->t, 30, 18);
        if (q->t >= 60 || title) continue;
        points(q->n, x, y < 34 + y0 ? 34 + y0 : y, 1);
        if (q->t < 24) { hu_sparkle(x - 20, y + 4 - q->t / 3, (q->t / 5) & 1, 3); hu_sparkle(x + 14, y - q->t / 4, (q->t / 5 + 1) & 1, 3); }
    }
    if (w->phase == PH_FLY && !over) {
        draw_bubble(w, bx, by);
        if (title) draw_inside(P_BUTTERFLY, bx, by, 0, 2);
        if (!title) draw_drops(w, cam, y0);
        for (int p = 0; p < w->players; p++)
            if (w->e[p].blow) draw_breath(&w->e[p], (int)(w->e[p].x / Q) - cam, GROUND_Y + y0, bx, by);
    } else if (w->phase == PH_POP) {
        if (state != ST_OVER) mid(SPR_OUCH + (w->pt / 5 & 1), w->hit_x - cam, w->hit_y + y0 - (w->hit_y >= GROUND_Y ? 3 : 0), 3, 0);  /* what did it (or where it dried out), until the panel */
        if (w->pt < 21) mid(SPR_BURST + w->pt / 7, bx, by, 2, 0);
    } else if (w->phase == PH_BORN) {
        int k = w->pt * 3 / BORN_T, ex = (int)(w->e[0].x / Q) - cam + 13;
        int x = ex + (bx - ex) * w->pt / BORN_T, y = GROUND_Y + y0 - 28 + (by - (GROUND_Y + y0 - 28)) * w->pt / BORN_T;
        mid(k < 2 ? SPR_BORN + k : SPR_BUB0, x, y, 2, 0);
    }
    for (int p = 0; p < w->players; p++) {
        elephant e = w->e[p];
        int x = (int)(e.x / Q) - cam;
        if (w->phase == PH_BORN && !p) e.blow = 1;
        if (over && w->pt > SIT_T) spr(SPR_ELE_SIT, e.dir < 0 ? x - 7 : x - 32, GROUND_Y + y0 - 40, 2, player_pal(p), e.dir < 0 ? RS_SPR_HFLIP : 0);
        else draw_elephant(&e, p, x, GROUND_Y + y0, bx, by, w->t, 2);
    }
    for (int i = 0; i < PLOTS; i++)
        if (w->g[i].n >= 0 && w->g[i].x0 - cam < rs_screen_right() + 40 && w->g[i].x0 + w->g[i].w - cam > rs_screen_left() - 40)
            draw_plot(w, &w->g[i], cam, y0);
    draw_sky(cam, tone[0] < 100 * 16 && tone[2] < 170 * 16, y0);
}

void draw_frame(const world *w, int state, int st_t, int best, int new_best, int paused, int touch)
{
    static world stroll;                                /* (scratch: state_audit.txt) */
    int play = state == ST_PLAY, title = state == ST_TITLE;
    int slide = state == ST_OVER ? hu_slide_in(st_t, 20, 200) : 0;
    if (!paused) {
        anim++;
        light(title ? 0 : w->n / LIGHT_EVERY % LIGHTS, 0);
    }
    /* the title: on a phone the garden is lower, under the texts; elsewhere it is higher, between them */
    ht_pin(play ? HT_PIN_OFF : title ? HT_PIN_TITLE : HT_PIN_PANEL);
    view = 0;
    if (title && !ht_narrow()) view = -52;
    else if (title) {
        view = RS_SCREEN_H + ht_pin_dy(HT_PIN_TITLE) + 28 - 128;
        if (view > rs_screen_bottom() - GROUND_Y - 24) view = rs_screen_bottom() - GROUND_Y - 24;
    }
    rs_bg_scroll(RS_BG1, 0, -slide);
    if (state != shown_state || best != shown_best) {
        hu_clear();
        shown_state = -1;
    }
    rs_oam_clear();
    if (title) draw_title(st_t, best);
    if (state == ST_OVER) draw_over(w, st_t, best, new_best, slide);
    shown_state = state;
    shown_best = best;
    ht_pause(paused, 13);
    rs_bg_enable(RS_BG1, !play || paused);              /* (nothing in it in a run: the HUD is sprites) */
    bubble_pal(title ? DRY_FIRST : w->fresh, title ? DRY_FIRST : world_dry(w->n));
    if (title) {
        stroll = *w;
        title_world(&stroll, st_t);
        draw_scene(&stroll, state);
        return;
    }
    if (play) {
        draw_hud(w);
        draw_hurry(w, (int)(w->cam / Q));
        draw_hint(w, touch, (int)(w->cam / Q));
    }
    draw_scene(w, state);
}

/* ---- save states (main.c) ---- */
/* a state saved on a screen of another size brings that size's maps: this screen's again, the UI redrawn */
void draw_state_loaded(void)
{
    int shape = ht_shape_reset();
    if (!shape && rs_bg_map_w(RS_BG1) == (rs_screen_width() > 512 ? 128 : 64) && rs_bg_map_w(RS_BG2) == map_w()) return;
    maps_setup();
    shown_state = -1;
}

#define S(v) rs_state_var("draw." #v, &(v), sizeof(v))
void draw_state(void)
{
    S(shown_state); S(shown_best); S(tone); S(cols); S(plots_made); S(plots_seed); S(view); S(far_x); S(anim);
    RS_STATE_RASTER(raster);
}
#undef S
