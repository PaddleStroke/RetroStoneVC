/*
 * Weasel, Again: video. A room of a house at night, seen from above (DESIGN.md "Screen and layers"):
 *   BG1 the UI (the house kit), BG2 the room (13 x 13 cells of 16 px: its floor, walls, plates, gates), BG3 the wallpaper
 *   around it; sprites: the weasel (OBJ 0), its past selves (OBJ 4..7: washed by the moon), the dog
 *   (OBJ 1), the props and the touch buttons (OBJ 2), the kit's (OBJ 3).
 * The picture goes from the world's last beat to this one; the rewind shows the tape, backwards.
 * Widescreen: more wallpaper, the same room. A phone held upright: a zoomed screen of 496 lines, the score over the room,
 * the buttons under it. The play is the same everywhere.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/weaselagain/LICENSE.
 */
#include "game.h"
#include "assets.h"
#include "house_ui.h"
#define HT_PIN_SLIDES 1          /* the panel slides in once and whole on an upright phone */
#include "house_tall.h"
#include <stdio.h>
#include <string.h>

/* the title logo: one 3-shade ramp per word (light, mid, dark) */
static const rs_color title_ramps[2][3] = {
    {RS_RGB8(255, 226, 160), RS_RGB8(240, 160, 78), RS_RGB8(186, 98, 52)},
    {RS_RGB8(214, 234, 255), RS_RGB8(142, 186, 250), RS_RGB8(84, 118, 210)}};
static const char TITLE[] = "WEASEL, AGAIN";

#define ROOM_X      56          /* the room's place on the stage */
#define ROOM_Y      16
#define ROOM_PX     (GW * 16)
#define ABOVE       56          /* a phone held upright: the lines above the 240 of the stage (a multiple of 8) */
#define PAL_ROOM    1
#define PAL_DEV     2           /* 2, 3, 4: red, blue, green */
#define PAL_GOLD    6
#define PAL_PAPER   7
#define PAL_PAST    4           /* OBJ 4..7 */
#define OBJ_PROPS   2

static int shown_state = -1, shown_best = -1, shown_room = -1, shown_pick = -1;
static int shown_floor = -1, shown_tint = -1;   /* the floor of the house whose colours are loaded, 1: turned blue (rewind), 2: dark (lost) */
static uint8_t shown_cell[CELLS];               /* the tile (T_*) on each of the room's cells, 255: none */
static int spark_t[4];                          /* frames since a colour's plates went down (the bell: 3): sparks to its gates */
static int iris_r, iris_x, iris_y;              /* the picture is black out of this circle; r < 0: no iris (for the raster) */
static int tear;                                /* the rewind's torn lines: a phase, -1 none (for the raster) */
static int pick_y = 148;                        /* the title: the middle of the room's number (a finger's place) */

static int tall(void) { return rs_screen_height() > RS_SCREEN_H; }

static int isqrt(int v)
{
    int r = 0;
    for (int b = 1 << 10; b; b >>= 1) if ((r + b) * (r + b) <= v) r += b;
    return r;
}

static void raster(int line, void *user)
{
    (void)user;
    if (ht_narrow() && shown_state == ST_OVER) rs_bg_enable(RS_BG1, ht_pin_line(HT_PIN_PANEL, line));   /* (the panel slides in: once, not twice) */
    if (iris_r >= 0) {
        int dy = line - iris_y, w = dy * dy < iris_r * iris_r ? isqrt(iris_r * iris_r - dy * dy) : 0;
        rs_window(0, iris_x - w, iris_x + w);
    }
    if (tear >= 0) {
        int y = (line + 512 - tear * 7) % 74;
        rs_bg_scroll(RS_BG2, y < 5 ? (y & 1 ? 5 : -4) : y > 40 && y < 43 ? 3 : 0, 0);
    }
}

/* ---- the maps ----------------------------------------------------------------------------------------------------------- */
static int map_w(void) { return rs_screen_width() > 512 ? 128 : 64; }

static void maps_setup(void)
{
    rs_bg_setup(RS_BG1, map_w(), 64, VR_BG1);           /* (64 rows: the panels slide in from under the screen) */
    rs_bg_setup(RS_BG2, map_w(), 64, VR_BG2);
    rs_bg_setup(RS_BG3, 32, 32, VR_BG3);
    memset(shown_cell, 255, sizeof shown_cell);
    for (int l = 0; l < 3; l++) rs_bg_enable(l, 1);
    shown_floor = -1;
}

void draw_init(void)
{
    rs_screen_origin(rs_screen_margin());               /* widescreen: the 320-px stage centred */
    if (tall()) {
        int extra = rs_screen_height() - RS_SCREEN_H;   /* a shorter phone: fewer lines, the stage keeps its place */
        rs_screen_origin_v(extra * ABOVE / (ZOOM_H - RS_SCREEN_H) & ~7);
    }
    hu_config hc = hu_defaults();       /* BG1 at VRAM 0, the kit at 0 on palette 0, the logo at 320 on palette 5 */
    hc.obj_tile = KIT_OBJ_TILE;         /* the kit sprites after the game's */
    hc.obj_vram = VR_OBJ;
    hc.obj_pal = 3;
    hu_init(&hc);
    rs_tiles_load(VR_BG2, gm_bg2_tiles, gm_bg2_tile_count);
    maps_setup();
    rs_obj_base(VR_OBJ);
    rs_tiles_load(VR_OBJ, gm_obj_tiles, gm_obj_tile_count);
    rs_pal_load(RS_PAL_OBJ(0), gm_obj_pals, 48);        /* (the kit loaded OBJ 3) */
    rs_pal_load(RS_PAL_OBJ(4), gm_obj_pals + 64, 64);
    for (int i = 0; i < 4; i++) spark_t[i] = 99;
    iris_r = tear = -1;
    rs_raster(raster, NULL);
}

/* a floor's colours; tint 1: the blue of the tape going back, 2: the lights go out (no weasel left) */
static void floor_load(int f, int tint)
{
    if (f == shown_floor && tint == shown_tint) return;
    rs_color blue = tint == 2 ? RS_RGB8(18, 18, 52) : RS_RGB8(70, 110, 220);
    if (f != shown_floor) {
        rs_tiles_load(VR_BG3, gm_paper_tiles + f * 16 * RS_TILE_BYTES, 16);
        for (int y = 0; y < 32; y++)
            for (int x = 0; x < 32; x++) rs_bg_put(RS_BG3, x, y, RS_MAP((y & 3) * 4 + (x & 3), PAL_PAPER, 0, 0, 0));
    }
    for (int i = 1; i < 16; i++) {
        int k = tint == 2 ? 150 : tint ? 104 : 0;
        rs_pal_set(RS_PAL_BG(PAL_ROOM) + i, hu_lerp_color(gm_floor_pal[f][i], blue, k));
        for (int d = 0; d < 4; d++)                     /* the plates and gates stand on the same floor */
            rs_pal_set(RS_PAL_BG(d < 3 ? PAL_DEV + d : PAL_GOLD) + i,
                       hu_lerp_color(i <= 4 ? gm_floor_pal[f][i] : gm_dev_pals[d * 16 + i], blue, k));
        if (i <= 3) rs_pal_set(RS_PAL_BG(PAL_PAPER) + i, hu_lerp_color(gm_paper_pal[f][i - 1], blue, k / 2));
    }
    rs_pal_set(0, gm_paper_pal[f][2]);
    shown_floor = f;
    shown_tint = tint;
}

/* ---- the room ------------------------------------------------------------------------------------------------------------ */
static int cell_x(int c) { return ROOM_X + c % GW * 16 + 8; }   /* a cell's centre, on the stage */
static int cell_y(int c) { return ROOM_Y + c / GW * 16 + 8; }

static int is_wall(const grid *g, int x, int y) { return x >= 0 && x < GW && y >= 0 && y < GH && g->cell[y * GW + x] == '#'; }
static int is_face(const grid *g, int x, int y) { return is_wall(g, x, y) && y + 1 < GH && !is_wall(g, x, y + 1); }

/* does the dog look over this cell? (while it is in its basket, up to a wall or a shut gate) */
static int in_lane(const grid *g, const sim *s, int c)
{
    int d = g->dog_dir == O_LEFT ? -1 : 1;
    if (g->dog == 255 || s->dog_has != 255 || c / GW != g->dog / GW || (c - g->dog) * d <= 0) return 0;
    for (int i = g->dog + d; i != c; i += d)
        if (g->cell[i] == '#' || (g->cell[i] != '~' && !sim_open(g, s, i))) return 0;
    return 1;
}

static int gate_tile(const grid *g, const sim *a, const sim *b, int sub, int c, int shut)
{
    int was = sim_open(g, a, c), is = sim_open(g, b, c);
    if (was != is && sub < 5) return shut + 1;
    return is ? shut + 2 : shut;
}

static int cell_tile(const world *w, const sim *a, const sim *b, int sub, int c)
{
    const grid *g = &w->g;
    int x = c % GW, y = c / GW, k = g->cell[c], f = w->room / FLOOR_ROOMS, on = 0;
    unsigned h = (unsigned)(x * 5 + y * 11 + w->room * 3);
    for (int i = 0; i < b->n; i++) on |= b->pos[i] == c;
    if (k == '#') {
        if (is_face(g, x, y)) return T_FACE0A + f * 4 + (h % 7 == 0 ? 1 : h % 7 == 3 ? 2 : h % 7 == 5 ? 3 : 0);
        return T_TOP0 + !is_wall(g, x, y - 1) + 2 * (!is_wall(g, x + 1, y) || is_face(g, x + 1, y)) +
               4 * !is_wall(g, x, y + 1) + 8 * (!is_wall(g, x - 1, y) || is_face(g, x - 1, y));
    }
    if (k >= 'a' && k <= 'c') return T_PLATE0 + (k - 'a') * 5 + on;
    if (k >= 'A' && k <= 'C') return gate_tile(g, a, b, sub, c, T_SHUT0 + (k - 'A') * 5);
    if (k >= 'P' && k <= 'R') return gate_tile(g, a, b, sub, c, T_SHUT0 + (k - 'P') * 5);
    if (k == 'd') return on ? T_RUNG : T_BELL;
    if (k == 'D') return b->bell && b->bell <= 3 && sub >= BEAT / 2 ? T_HALF3 : gate_tile(g, a, b, sub, c, T_SHUT3);     /* it warns */
    if (k == '~') return sim_broken(b, c) ? T_HOLE : on ? T_CRUMBLING : T_BISCUIT;
    if (k == 'L' || k == 'E') return T_BASKET;
    if (k == 'S') return T_BURROW;
    if (in_lane(g, b, c)) return T_LANE;
    return T_FLOOR0A + f * 2 + (f == 1 || f == 2 || f == 5 ? (x + y) & 1 : (int)(h >> 1 & 1));
}

static void draw_room(const world *w, const sim *a, const sim *b, int sub)
{
    for (int c = 0; c < CELLS; c++) {
        int t = cell_tile(w, a, b, sub, c);
        if (t == shown_cell[c]) continue;
        shown_cell[c] = (uint8_t)t;
        for (int q = 0; q < 4; q++) rs_bg_put(RS_BG2, ROOM_X / 8 + c % GW * 2 + (q & 1), ROOM_Y / 8 + c / GW * 2 + (q >> 1), gm_meta[t][q]);
    }
}

/* ---- sprites -------------------------------------------------------------------------------------------------------- */
static void spr(int id, int x, int y, int prio, int pal, int flags)
{
    const gm_sprite_def *d = &gm_spr[id];
    if (x <= rs_screen_left() - (int)d->w || x >= rs_screen_right() || y <= rs_screen_top() - (int)d->h ||
        y >= rs_screen_bottom()) return;
    rs_spr(x, y, d->tile, d->w, d->h, pal >= 0 ? pal : d->pal, prio, flags);
}

static int past_pal(int i) { return PAL_PAST + i % 4; }

typedef struct place { int x, y, id, flip; } place;     /* a weasel's picture, its cell's centre */

static place weasel_at(const sim *a, const sim *b, int sub, int i, int t, int feast)
{
    int k = sub > BEAT ? BEAT : sub, f = (t / 3 + i) & 3, face = b->face[i];
    place p;
    p.x = cell_x(a->pos[i]) + (cell_x(b->pos[i]) - cell_x(a->pos[i])) * k / BEAT;
    p.y = cell_y(a->pos[i]) + (cell_y(b->pos[i]) - cell_y(a->pos[i])) * k / BEAT;
    p.flip = face == O_LEFT ? RS_SPR_HFLIP : 0;
    if (b->dog_has == i && (a->dog_has == i || k > 4)) p.id = SPR_W_HELD + (t / 12) % 2;
    else if (feast) { p.id = SPR_W_FEAST + (t / 8 + i) % 2; p.flip = i & 1 ? RS_SPR_HFLIP : 0; }
    else if (a->pos[i] != b->pos[i]) p.id = face == O_UP ? SPR_W_UP + f / 2 : face == O_DOWN ? SPR_W_DOWN + f / 2 : SPR_W_SIDE + f;
    else if (b->what[i] == W_PUSH) p.id = SPR_W_PUSH + (t / 6) % 2;
    else p.id = SPR_W_STAND + ((t + i * 37) % 150 < 8);
    return p;
}

/* everybody, the lowest on the screen in front, the live one before the others */
static void draw_weasels(const world *w, const sim *a, const sim *b, int sub, int live, int feast)
{
    static const int8_t shift[SELVES] = {0, -3, 3, -2, 2, 0};
    place p[SELVES];
    int order[SELVES], n = b->n;
    for (int i = 0; i < n; i++) {
        p[i] = weasel_at(a, b, sub, i, w->phase == PH_RUN ? b->beat * BEAT + sub : w->t, feast);
        if (i != live) p[i].x += shift[i];
        order[i] = i;
    }
    for (int i = 1; i < n; i++)
        for (int j = i; j > 0; j--) {
            int u = order[j - 1], v = order[j];
            if (p[u].y * 2 + (u == live) >= p[v].y * 2 + (v == live)) break;
            order[j - 1] = v, order[j] = u;
        }
    for (int j = 0; j < n; j++) {
        int i = order[j], held = p[i].id >= SPR_W_HELD && p[i].id < SPR_W_HELD + 2;
        spr(p[i].id, p[i].x - 12, p[i].y - (held ? 5 : 15), 2, i == live ? -1 : past_pal(i), p[i].flip);
    }
}

static void draw_dog(const world *w, const sim *a, const sim *b, int sub)
{
    if (w->g.dog == 255) return;
    int k = sub > BEAT ? BEAT : sub, x = cell_x(a->dog) + (cell_x(b->dog) - cell_x(a->dog)) * k / BEAT, y = cell_y(b->dog);
    int id = a->dog != b->dog && k < BEAT ? SPR_DOG_RUN + (w->t / 2) % 2 : b->dog_has != 255 ? SPR_DOG_HOLD + (w->t / 14) % 2 : SPR_DOG_SIT + (w->t / 40) % 2;
    int left = w->g.dog_dir == O_LEFT;
    if (a->dog_has == 255 && b->dog_has != 255 && k < BEAT) spr(SPR_BANG, x + (left ? 6 : -14), y - 28, 3, -1, 0);
    spr(id, x - 16, y - (b->dog_has != 255 ? 20 : 16), 2, -1, left ? RS_SPR_HFLIP : 0);
}

static void draw_food(const world *w, const sim *a, const sim *b, int sub)
{
    for (int i = 0; i < w->g.goals; i++) {
        int x = cell_x(w->g.goal[i]), y = cell_y(w->g.goal[i]);
        if (!(b->got >> i & 1) || (!(a->got >> i & 1) && sub < 6)) {
            spr(SPR_SANDWICH, x - 8, y - 10 + hu_bob(w->frames + i * 20, 48, 1), 2, -1, 0);
            if ((w->frames / 8 + i * 5) % 12 < 2) hu_sparkle(x + 2, y - 12, (w->frames / 8) & 1, 2);
        } else if (!(a->got >> i & 1)) {
            for (int k = 0; k < 3; k++) spr(SPR_CRUMB + (k & 1), x - 4 + (k - 1) * sub, y - 8 - sub / 2, 3, -1, 0);
        }
    }
}

/* the sparks that run from a plate to its gates (or from the bell): who opened this? */
static void draw_sparks(const grid *g, const sim *a, const sim *b, int fresh_beat)
{
    for (int k = 0; k < 4; k++) {
        int was = k < 3 ? sim_signal(g, a, k) : a->bell > 0, is = k < 3 ? sim_signal(g, b, k) : b->bell > a->bell;
        if (fresh_beat && is && (k == 3 || !was)) spark_t[k] = 0;
        int t = spark_t[k];
        if (t >= 22) continue;
        spark_t[k]++;
        for (int c = 0; c < CELLS; c++) {
            int from = g->cell[c];
            if (from != (k < 3 ? 'a' + k : 'd')) continue;
            if (k == 3) {                               /* only the bell that somebody is on */
                int on = 0;
                for (int i = 0; i < b->n; i++) on |= b->pos[i] == c || a->pos[i] == c;
                if (!on) continue;
            }
            for (int e = 0; e < CELLS; e++) {
                int to = g->cell[e];
                if (to != (k < 3 ? 'A' + k : 'D') && !(k < 3 && to == 'P' + k)) continue;
                for (int j = 0; j < 4; j++) {
                    int u = t - j * 2, x, y;
                    if (u < 0 || u > 15) continue;
                    x = cell_x(c) + (cell_x(e) - cell_x(c)) * u / 15;
                    y = cell_y(c) + (cell_y(e) - cell_y(c)) * u / 15;
                    spr(SPR_PIP + 3, x - 4, y - 4, 3, -1, 0);
                }
            }
        }
    }
}

/* ---- the HUD: the clock's bar over the room, the weasels left and the par on the left, the score on the right (a phone
 * held upright: over the room) ------------------------------------------------------------------------------------------ */
static int hud_lx(void) { int l = rs_screen_left(); return tall() ? 96 : (l + ROOM_X) / 2; }
static int hud_rx(void) { int r = rs_screen_right(); return tall() ? 224 : (ROOM_X + ROOM_PX + r) / 2; }

/* The weasels left, the live one among them. Every loop takes one: while the tape goes back a head leaves the counter for
 * the burrow, where the next weasel pops out; with nobody left the counter says 0. */
#define FLY_T 30
static void draw_stock(const world *w, int hx, int hy, int nx, int ny, int align)
{
    int u = w->phase == PH_REWIND ? w->t - (REWIND_T - FLY_T) : -1, gone = u >= 0 || w->phase == PH_LOST, n = w->stock + !gone;
    int pop = u >= 0 && u < 8 ? -3 : 0;
    if (n != 1 || (w->t / 10) % 3) spr(SPR_W_HEAD, hx, hy + pop, 3, n ? -1 : 4, 0);      /* (the last one blinks; nobody left: a pale head) */
    if (align) hu_number_at(n, nx, ny + pop, align, 3);
    else hu_number(n, nx, ny + pop, 3);
    if (u >= 0 && w->stock > 0) {
        int x1 = cell_x(w->g.start) - 8, y1 = cell_y(w->g.start) - 8, k = hu_ease_inout(u, FLY_T, 256);
        spr(SPR_W_HEAD, hx + (x1 - hx) * k / 256, hy + (y1 - hy) * k / 256 - u * (FLY_T - u) / 14, 3, -1, 0);
    }
}

static void draw_hud(const world *w, const sim *b)
{
    int lx = hud_lx(), rx = hud_rx(), top = rs_screen_top(), par = w->g.par, used = w->self >= SELVES ? 0 : w->self + 1;
    int left = w->g.beats - b->beat, blocks = 24, on = (left * blocks + w->g.beats - 1) / w->g.beats, hurry = left <= 3 * SEC / BEAT;
    int bx = ROOM_X + ROOM_PX - blocks * 8;
    spr(SPR_CLOCK, ROOM_X - 1, 0 - (hurry && w->phase == PH_RUN ? (w->t / 3) % 2 : 0), 3, -1, 0);
    for (int i = 0; i < on; i++)
        if (!hurry || w->phase != PH_RUN || (w->t / 4) % 3) spr(SPR_LAMP + hurry, bx + i * 8, 4, 3, -1, 0);
    if (tall()) {
        hu_number(w->score, RS_SCREEN_W / 2, top + 8, 3);
        int y = top + 29 < -20 ? top + 29 : -20;        /* (a tablet has less room over the clock) */
        draw_stock(w, lx - 26, y, lx - 6, y + 1, -1);
        rx -= par * 5 - 10;
        spr(SPR_STAR + (used > par), rx - 16, y, 3, -1, 0);
        for (int i = 0; i < par || i < used; i++) spr(SPR_PIP + (i >= par ? 2 : i < used), rx + 3 + i * 9, y + 5, 3, -1, 0);
        return;
    }
    draw_stock(w, lx - 8, 34, lx, 53, 0);                 /* (above them the app's back and pause buttons) */
    hu_number(w->score, rx, 34, 3);
    spr(SPR_STAR + (used > par), rx - 8, 56, 3, -1, 0);
    int n = used > par ? used : par;
    for (int i = 0; i < n; i++) spr(SPR_PIP + (i >= par ? 2 : i < used), rx - 13 + i % 3 * 9 + (n < 3 ? 4 : 0), 75 + i / 3 * 9, 3, -1, 0);
}

/* ---- the touch buttons ------------------------------------------------------------------------------------------------------ */
typedef struct pads { int pad, px, py, bx, by, fx, fy; } pads;      /* the d-pad (if it fits), again, fresh: their centres */
static pads pads_at(void)
{
    pads p = {1, 104, 338, 226, 352, 226, 290};
    if (tall()) {
        int b = rs_screen_bottom();
        if (b < 400) p.py = p.by = 232 + (b - 232) / 2, p.fy = p.by - 50;       /* a shorter phone */
        return p;
    }
    p.pad = rs_screen_left() <= -40;
    p.px = (rs_screen_left() + ROOM_X) / 2, p.py = 164;
    p.bx = (ROOM_X + ROOM_PX + rs_screen_right()) / 2, p.by = 184, p.fx = p.bx, p.fy = 126;
    return p;
}

static int within(int x, int y, int cx, int cy, int r) { return (x - cx) * (x - cx) + (y - cy) * (y - cy) <= r * r; }

int draw_button_at(int sx, int sy, int state)
{
    pads p = pads_at();
    if (state == ST_TITLE) {                            /* the arrows of the room's number */
        if (sy < pick_y - 14 || sy > pick_y + 14) return TB_NONE;
        return sx < RS_SCREEN_W / 2 - 24 ? TB_PREV : sx > RS_SCREEN_W / 2 + 24 ? TB_NEXT : TB_NONE;
    }
    if (within(sx, sy, p.bx, p.by, 34)) return TB_AGAIN;
    if (within(sx, sy, p.fx, p.fy, 24)) return TB_FRESH;
    if (!p.pad || !within(sx, sy, p.px, p.py, 66) || within(sx, sy, p.px, p.py, 7)) return TB_NONE;
    int dx = sx - p.px, dy = sy - p.py;
    if ((dx < 0 ? -dx : dx) > (dy < 0 ? -dy : dy)) return dx > 0 ? TB_RIGHT : TB_LEFT;
    return dy > 0 ? TB_DOWN : TB_UP;
}

int draw_cell_at(const world *w, int sx, int sy)
{
    if (sx < ROOM_X || sx >= ROOM_X + ROOM_PX || sy < ROOM_Y || sy >= ROOM_Y + ROOM_PX) return -1;
    return grid_near(&w->g, sx - ROOM_X, sy - ROOM_Y);
}

static void draw_buttons(const world *w, const view *v)
{
    pads p = pads_at();
    if (!v->touch) {                                    /* a pad: what A and B do, beside the room */
        if (tall() || rs_screen_width() < 320) return;
        int x = hud_lx();
        hu_glyph(HU_BTN_A, x - 24, 150, (w->t / 24) % 2 && w->self == 0 && w->room == 0, 3);
        rs_spr(x - 6, 146, gm_spr[SPR_REW].tile, 32, 24, OBJ_PROPS, 3, 0);
        if (w->self && w->self < SELVES) {
            hu_glyph(HU_BTN_B, x - 24, 178, 0, 3);
            spr(SPR_FRESH, x - 6, 170, 3, -1, 0);
        }
        return;
    }
    int down = v->down;
    if (p.pad) {
        spr(SPR_PAD + (down == TB_UP), p.px - 16, p.py - 46, 3, -1, 0);
        spr(SPR_PAD + (down == TB_DOWN), p.px - 16, p.py + 14, 3, -1, RS_SPR_VFLIP);
        spr(SPR_PADR + (down == TB_LEFT), p.px - 46, p.py - 16, 3, -1, RS_SPR_HFLIP);
        spr(SPR_PADR + (down == TB_RIGHT), p.px + 14, p.py - 16, 3, -1, 0);
    }
    spr(SPR_BACK + (down == TB_AGAIN), p.bx - 24, p.by - 24, 3, -1, 0);
    if (w->self && w->self < SELVES) spr(SPR_FRESH + (down == TB_FRESH), p.fx - 16, p.fy - 16, 3, -1, 0);
}

/* do the past selves hold the first plate at the end of the loop they left? (their orders, played once more) */
static int past_holds(const world *w)
{
    uint8_t order[SELVES];
    sim s;
    if (!w->self) return 0;
    sim_start(&w->g, &s, w->self);
    for (int b = 0; b < w->g.beats; b++) {
        for (int i = 0; i < SELVES; i++) order[i] = i < w->self ? w->rec[i][b] : O_NONE;
        sim_beat(&w->g, &s, order);
    }
    return sim_signal(&w->g, &s, 0);
}

/* the first room, without a word: the plate, then "again", then the sandwich */
static void draw_hint(const world *w, const sim *b, int touch)
{
    if (w->rooms_won || w->room || w->lap || (w->phase != PH_READY && w->phase != PH_RUN)) return;
    int plate = -1, bob = hu_bob(w->t, 32, 3), held = sim_signal(&w->g, b, 0), me = b->pos[w->self], tap = (w->t / 16) % 2;
    pads p = pads_at();
    for (int c = 0; c < CELLS; c++) if (w->g.cell[c] == 'a') plate = c;
    if (w->self && w->phase == PH_READY && w->t < 20) return;
    if (!past_holds(w)) {
        if (me == plate) {                              /* there it is: now again (not while a past self is on its way) */
            for (int i = 0; i < w->self; i++) if (b->what[i] == W_WALK || b->what[i] == W_PUSH) return;
            if (touch) spr(SPR_HAND + tap, p.bx + 2, p.by + 4, 3, -1, 0);
            else {
                hu_glyph(HU_BTN_A, cell_x(me) + 14, cell_y(me) - 26, tap, 3);
                rs_spr(cell_x(me) + 30, cell_y(me) - 30, gm_spr[SPR_REW].tile, 32, 24, OBJ_PROPS, 3, 0);
            }
            return;
        }
        spr(SPR_ARROW, cell_x(plate) - 8, cell_y(plate) - 26 + bob, 3, -1, 0);
        if (touch) spr(SPR_HAND + tap, cell_x(plate) - 6, cell_y(plate) + 4, 3, -1, 0);
        else if (w->phase == PH_READY) hu_glyph(HU_BTN_DPAD, cell_x(me) + 14, cell_y(me) - 20, tap, 3);
        return;
    }
    if (held || w->phase == PH_READY) {
        int c = w->g.goal[0];
        spr(SPR_ARROW, cell_x(c) - 8, cell_y(c) - 30 + bob, 3, -1, 0);
        if (touch) spr(SPR_HAND + tap, cell_x(c) - 6, cell_y(c) + 4, 3, -1, 0);
    }
}

/* It pushes at a shut gate: arrows on what opens it, the plates of its colour that nobody holds (or the bells). After the first floor
 * only while the past selves are too few for them: who waits for a helper on its way knows. */
static void draw_shut(const world *w, const sim *b)
{
    static const int8_t step[5] = {0, -GW, 1, GW, -1};
    if (w->phase != PH_RUN || b->what[w->self] != W_PUSH) return;
    int gate = w->g.cell[b->pos[w->self] + step[b->face[w->self]]], opens = gate == 'D' ? 'd' : gate >= 'A' && gate <= 'C' ? gate - 'A' + 'a' : 0;
    int need = gate == 'D' ? 1 : opens ? w->g.plates[gate - 'A'] : 0;
    if ((w->room >= FLOOR_ROOMS || w->lap) && w->self >= need) return;
    for (int c = 0; opens && c < CELLS; c++) {
        int on = 0;
        if (w->g.cell[c] != opens) continue;
        for (int i = 0; i < b->n; i++) on |= b->pos[i] == c;
        if (!on) spr(SPR_ARROW, cell_x(c) - 8, cell_y(c) - 26 + hu_bob(w->t, 32, 3), 3, -1, 0);
    }
}

/* nobody left: what the counter says, large, in the middle of the dark room (where the points of a won one stand) */
static void draw_lost(const world *w)
{
    int cx = ROOM_X + ROOM_PX / 2, cy = ROOM_Y + ROOM_PX / 2 - 20, in = w->t < 16 ? 24 - hu_ease_back(w->t, 16, 24) : 0;
    spr(SPR_W_HEAD, cx - 18, cy - in, 3, PAL_PAST, 0);
    hu_number(0, cx + 10, cy + 1 - in, 3);
}

/* the room is won: the star, the points, the weasels that come back */
static void draw_won(const world *w)
{
    int t = w->t - 14, cx = ROOM_X + ROOM_PX / 2, cy = ROOM_Y + ROOM_PX / 2, in = 0;
    if (t < 0) return;
    in = t < 16 ? 24 - hu_ease_back(t, 16, 24) : 0;
    if (w->last_star) {
        spr(SPR_STAR, cx - 8, cy - 44 - in, 3, -1, 0);
        if (t > 12) {
            hu_sparkle(cx - 18, cy - 46 + (t / 6) % 3, (t / 5) & 1, 3);
            hu_sparkle(cx + 10, cy - 38 - (t / 7) % 3, (t / 5 + 1) & 1, 3);
        }
    }
    int n = w->last_pts, d = n > 99 ? 3 : n > 9 ? 2 : 1;
    spr(SPR_PLUS, cx - d * 6 - 8, cy - 18 + in, 3, -1, 0);
    hu_number(n, cx + 3, cy - 22 + in, 3);
    if (t > 20) {
        for (int i = 0; i < w->last_back; i++)
            if (t > 20 + i * 6) spr(SPR_W_HEAD, cx - w->last_back * 8 + i * 16, cy + 2 - (t < 26 + i * 6 ? 3 : 0), 3, -1, 0);
    }
}

/* ---- the UI ---------------------------------------------------------------------------------------------------------- */
static void level_text(char *s, size_t n, int room) { snprintf(s, n, "%s %d", HTR(LEVEL), room + 1); }

/* the title's little play on a shelf: a weasel runs to a sandwich too high for it; the tape goes back; there it is again,
 * and its earlier self gives it a leg up ... three of them, and lunch. up1: how much higher each one stands (on a phone
 * less, and the shelf further right: the logo is right above) */
static void draw_mascots(int cx, int y, int t, int up1)
{
    enum { LOOP = 110, BACK = 24 };
    int k = t / LOOP % 4, u = t % LOOP, n = k < 3 ? k + 1 : 3, rew = u >= LOOP - BACK && k < 2;
    int v = rew ? (LOOP - 1 - u) * (LOOP - BACK) / BACK : u;
    if (k == 3) v = LOOP;
    for (int i = 0; i < 6; i++) spr(SPR_PLANK, cx - 96 + i * 32, y, 2, -1, 0);
    int eaten = (k == 2 && u > 84) || k == 3;
    for (int i = n - 1; i >= 0; i--) {
        int x0 = -112, x1 = 28, w0 = v - i * 12, run = x0 + w0 * 3, up = 0, live = i == n - 1, id;
        if (w0 < 0) continue;
        if (run > x1) run = x1;
        if (run == x1) up = i * up1;
        int since = w0 - (x1 - x0) / 3;
        if (up && since < 8) up = up * (since < 0 ? 0 : since) / 8;
        id = run < x1 ? SPR_W_SIDE + (t / 3 + i) % 4 : eaten ? SPR_W_FEAST + (t / 9 + i) % 2 : SPR_W_PUSH + (t / 7 + i) % 2;
        spr(id, cx + run - 12, y - 22 - up, 3, live ? -1 : past_pal(i), 0);
    }
    int sx = cx + 48 + (15 - up1) * 2, sy = y - 18 - 2 * up1;
    spr(SPR_PLANK, sx, sy, 2, -1, 0);
    if (!eaten) spr(SPR_SANDWICH, sx + 2, sy - 14, 3, -1, 0);
    else if ((t / 8) % 3 == 0) hu_sparkle(sx + 6, sy - 10, (t / 4) & 1, 3);
    if (rew && (t / 6) % 2) spr(SPR_REW, cx - 16, y - 44, 3, -1, 0);
}

static void draw_title(const world *w, const view *v)
{
    char n[40], s[56];
    int t = v->st_t;
    (void)w;
    level_text(n, sizeof n, v->pick);
    if (v->open < 2) snprintf(s, sizeof s, "%s", n);
    else snprintf(s, sizeof s, "%s %s %s", v->pick > 0 ? HU_ARROW_LEFT : " ", n, v->pick < v->open - 1 ? HU_ARROW_RIGHT : " ");
    int star = v->stars >> v->pick & 1;
    if (!ht_narrow()) {
        if (shown_state != ST_TITLE) hu_logo(TITLE, title_ramps, 2, 2, 0);
        hu_title_draw(t, v->best);
        hu_title_sprites(t, NULL, NULL);
        hu_clear_rows(18, 1);
        hu_text(hu_center(s, 0), 18, s);
        if (star) spr(SPR_STAR, RS_SCREEN_W / 2 + hu_width(s, 0) * 4 + 4, 139, 3, -1, 0);
        draw_mascots(RS_SCREEN_W / 2, 130, t, 15);
        pick_y = 148;
        return;
    }
    ht_title tc = {HTR(PLAY), 1, HT_ROW_SLOTS, 0, s, 1};
    ht_title_out o;
    if (shown_state != ST_TITLE) ht_logo(TITLE, title_ramps, 2, HT_ROW_LOGO, 0);
    ht_title_draw(&tc, t, v->best, &o);
    ht_title_sprites(&tc, &o, t, NULL, NULL);
    if (star) spr(SPR_STAR, ht_mid_x() + hu_width(s, 0) * 4 + 4, o.gap_y1 - 2, 3, -1, 0);
    draw_mascots(ht_mid_x(), o.gap_y1 - 10, t, 12);
    pick_y = o.gap_y1 + 6;                              /* (higher when there is a best score under it) */
}

static void draw_over(const world *w, const view *v, int slide)
{
    static const int medals[4] = MEDAL_SCORES;
    int t = v->st_t, first = shown_state != ST_OVER || t == RETRY_LOCK, medal = hu_medal_of(w->score, medals);
    const char *back = HTR(BACK_TITLE);
    if (ht_narrow()) {
        if (first) { ht_banner(4, HTR(GAME_OVER)); ht_gameover_panel(v->new_best, NULL, back); }
        ht_gameover_sprites(w->score, v->best, medal, t, slide);
        ht_retry_line_at(ht_gameover_retry_row(NULL), t, RETRY_LOCK, back);
    } else {
        if (first) { hu_banner(4, HTR(GAME_OVER)); hu_gameover_panel(1, v->new_best, w->score, 0); }
        hu_gameover_sprites(1, w->score, 0, v->best, medal, t, slide);
        hu_retry_line(t, RETRY_LOCK, back);
    }
}

void draw_frame(const world *w, const view *v)
{
    int play = v->state == ST_PLAY, slide = v->state == ST_OVER ? hu_slide_in(v->st_t, 20, 200) : 0;
    int phase = w->phase, sub = w->sub, live = w->self, rewind = play && phase == PH_REWIND;
    const sim *a = &w->prev, *b = &w->now;
    ht_pin(play ? HT_PIN_OFF : v->state == ST_TITLE ? HT_PIN_TITLE : HT_PIN_PANEL);
    rs_bg_scroll(RS_BG1, 0, -slide);
    rs_bg_enable(RS_BG1, 1);                            /* (raster) */
    rs_bg_scroll(RS_BG2, -hu_shake_x(), -hu_shake_y());
    rs_bg_scroll(RS_BG3, 0, 0);
    rs_bg_enable(RS_BG2, v->state != ST_TITLE);

    if (v->state != shown_state || v->best != shown_best || (play && w->room != shown_room) || (v->state == ST_TITLE && v->pick != shown_pick)) {
        hu_clear();
        shown_state = -1;
    }
    rs_oam_clear();
    tear = rewind ? w->t : -1;
    iris_r = -1;
    if (play && phase == PH_ENTER) iris_r = hu_ease_in(w->t, ENTER_T, 330), iris_x = cell_x(w->g.start), iris_y = cell_y(w->g.start);
    if (play && phase == PH_WON && w->t > WON_T - 26) {
        int c = w->now.pos[w->self];
        iris_r = 330 - hu_ease_out(w->t - WON_T + 26, 25, 330), iris_x = cell_x(c), iris_y = cell_y(c);
    }
    rs_clip_black(iris_r >= 0 ? RS_WIN1_OUT : 0);
    floor_load((v->state == ST_TITLE ? v->pick : w->room) / FLOOR_ROOMS, rewind ? 1 : v->state == ST_OVER || (play && phase == PH_LOST) ? 2 : 0);

    if (v->state == ST_TITLE) draw_title(w, v);
    if (v->state == ST_OVER) draw_over(w, v, slide);
    if (play && shown_state != ST_PLAY) {
        char s[40];
        level_text(s, sizeof s, w->room);
        hu_text(ht_narrow() ? ht_center(s, 0) : hu_center(s, 0), 29, s);
    }
    shown_state = v->state;
    shown_best = v->best;
    shown_room = w->room;
    shown_pick = v->pick;
    if (v->state == ST_TITLE) { ht_pause(0, 13); return; }

    if (rewind) {                                       /* the tape, from its end to its start */
        int all = w->now.beat * BEAT, s = all - hu_ease_inout(w->t, REWIND_T, all), i = s / BEAT;
        if (i >= w->now.beat) i = w->now.beat ? w->now.beat - 1 : 0, s = i * BEAT + BEAT;
        a = &w->tape[i], b = &w->tape[w->now.beat ? i + 1 : 0], sub = s - i * BEAT;
        live = b->n - 1;
    }
    if (phase == PH_WON) sub = w->t < BEAT ? w->t : BEAT;       /* the last step, onto the last sandwich */
    if (play && v->paused) draw_hud(w, b);              /* (it stays, dimmed) */
    if (play && !v->paused) {
        if (phase != PH_RUN && phase != PH_WON) for (int i = 0; i < 4; i++) spark_t[i] = 99;
        draw_hint(w, b, v->touch);                      /* (first: the hand over the button) */
        if (w->rooms_won || w->room || w->lap) draw_shut(w, b);     /* (the first room has its own) */
        draw_hud(w, b);
        if (phase != PH_LOST) draw_buttons(w, v);
        if (phase == PH_WON) draw_won(w);
        if (phase == PH_LOST) draw_lost(w);
        if (rewind && (w->t / 5) % 3 < 2) spr(SPR_REW, ROOM_X + ROOM_PX / 2 - 16, ROOM_Y + ROOM_PX / 2 - 12, 3, -1, 0);
        draw_sparks(&w->g, a, b, phase == PH_RUN && sub == 0);
        if ((phase == PH_READY || phase == PH_ENTER) && w->t < 12 && (phase == PH_READY && w->self))
            for (int k = 0; k < 4; k++) spr(SPR_PUFF + w->t / 4, cell_x(b->pos[live]) - 4 + (k & 1 ? 1 : -1) * (4 + w->t / 2), cell_y(b->pos[live]) - 4 + (k & 2 ? 1 : -1) * (2 + w->t / 3), 3, -1, 0);
    }
    draw_room(w, a, b, sub);
    if (phase == PH_LOST || v->state == ST_OVER) {
        int c = w->now.pos[0];
        spr(SPR_W_SAD, cell_x(c) - 12, cell_y(c) - 15, 2, PAL_PAST, 0);     /* (pale, like the counter's head) */
    } else if (phase == PH_READY || phase == PH_ENTER) {        /* the others are still down the burrow */
        int c = b->pos[live], hop = w->t < POP_T && phase == PH_READY && w->self ? 10 - hu_ease_out(w->t, POP_T, 10) : 0;
        spr(SPR_W_STAND + (w->t % 150 < 8), cell_x(c) - 12, cell_y(c) - 15 + hop, 2, -1, 0);
    } else {
        draw_dog(w, a, b, sub);
        draw_weasels(w, a, b, sub, live, phase == PH_WON);
    }
    if (phase == PH_LOST || v->state == ST_OVER || phase == PH_READY || phase == PH_ENTER) draw_dog(w, b, b, BEAT);
    draw_food(w, a, b, sub);
    ht_pause(v->paused, 13);
}

/* ---- save states (main.c) ---- */
/* a state saved on a screen of another size brings that size's maps: this screen's again, the UI redrawn */
void draw_state_loaded(void)
{
    if (!ht_shape_reset() && rs_bg_map_w(RS_BG2) == map_w()) return;
    maps_setup();
    shown_state = -1;
}

#define S(v) rs_state_var("draw." #v, &(v), sizeof(v))
void draw_state(void)
{
    S(shown_state); S(shown_best); S(shown_room); S(shown_pick); S(shown_floor); S(shown_tint); S(shown_cell); S(spark_t);
    S(iris_r); S(iris_x); S(iris_y); S(tear); S(pick_y);
    RS_STATE_RASTER(raster);
}
#undef S
