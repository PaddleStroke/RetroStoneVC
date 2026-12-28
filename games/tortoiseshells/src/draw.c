/*
 * Tortoise Shells: video (DESIGN.md "Screen and layers"):
 *   BG1 the UI (the house kit), BG3 the garden and the lawn round it (one map), or the title's picture over a sky gradient;
 *   sprites: the tortoises (OBJ 0, 1, 4, 5; the roller OBJ 7; the big one OBJ 6), the props (OBJ 2), the kit's (OBJ 3).
 * Widescreen: the 320-px stage is centred, more lawn on both sides. A phone held upright: a zoomed screen of 460 lines, the
 * garden shown a quarter turned (view_x, view_y, view_dir: the rules never know), the thumbs' place under it.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/tortoiseshells/LICENSE.
 */
#include "game.h"
#include "assets.h"
#include "house_ui.h"
#define HT_PIN_SLIDES 1          /* the panel slides in once and whole on an upright phone */
#include "house_tall.h"
#include <string.h>

/* the title logo: one 3-shade ramp per word (light, mid, dark) */
static const rs_color title_ramps[2][3] = {
    {RS_RGB8(236, 250, 170), RS_RGB8(164, 214, 84), RS_RGB8(76, 142, 74)},
    {RS_RGB8(255, 226, 150), RS_RGB8(250, 150, 62), RS_RGB8(206, 74, 44)}};
static const uint8_t SKY_TOP[3] = {92, 160, 206}, SKY_LOW[3] = {250, 226, 178};

#define TALL_H      352         /* a screen of so many lines shows the garden upright */
#define TALL_ORIGIN 16          /* its stage starts here: the score's two rows, the garden, the thumbs' place */
#define SCENE_H     448
#define TOUCH_TILE  (KIT_OBJ_TILE + HU_OBJ_TILES)       /* the kit's stick and button, after its other sprites */
#define CLOUD_ROWS  7
#define HINT_NOW    28          /* the lesson's "!", so many frames before the pea: an eye and a thumb take 15 to 25 */

static int turned;              /* the garden is shown a quarter turned */
static int shown_state = -1, shown_best = -1;
static int scene_on;            /* the title's picture is on BG3 (its tiles, the big tortoise's), not the garden */
static int king_on;             /* the big rival's tiles are in (the logo's place) */
static int shown_theme = -1;
static uint8_t shown_cell[GH][GW];

static int tall(void) { return rs_screen_height() >= TALL_H; }
static int vis_left(void) { return rs_screen_visible_x0() - rs_screen_origin_x(); }

/* ---- the garden on the screen ---------------------------------------------------------------------------------------- */
int view_turned(void) { return turned; }
int view_dir(int d) { return turned ? (d + 64) & 255 : d; }
static int screen_dir(int d) { return turned ? (d - 64) & 255 : d; }
int view_x(int x, int y) { return turned ? (RS_SCREEN_W - FIELD_H) / 2 + y : (RS_SCREEN_W - FIELD_W) / 2 + x; }
int view_y(int x, int y) { return turned ? FIELD_Y + FIELD_W - x : FIELD_Y + y; }

/* the cell at a column and a row of the view */
static int seen_cell(const world *w, int c, int r)
{
    int x = turned ? GW - 1 - r : c, y = turned ? c : r;
    return x < 0 || y < 0 || x >= GW || y >= GH ? C_HEDGE : w->cell[y][x];
}

/* which of the field's 64 cells (tools/make_art.py field()) */
static int cell_tile(const world *w, int c, int r)
{
    int k = seen_cell(w, c, r), cols = turned ? GH : GW, rows = turned ? GW : GH, v = (c * 7 + r * 5 + c * r) & 7, m;
    if (k == C_HEDGE) {
        int top = r == 0, bottom = r == rows - 1, left = c == 0, right = c == cols - 1;
        if ((top || bottom) && (left || right)) return 48 + bottom * 2 + right;
        return 8 + (top ? 0 : bottom ? 2 : left ? 4 : 6) + ((c + r) & 1);
    }
    if (k == C_POT) return 6;
    if (k == C_SHARDS) return 7;
    if (k == C_SOIL) {
        int above = seen_cell(w, c, r - 1);
        if (above == C_WALL || above == C_HEDGE) return 4 + (v & 1);
        return v < 3 ? v + 1 : 0;
    }
    m = (seen_cell(w, c, r - 1) == k) | (seen_cell(w, c + 1, r) == k) << 1 | (seen_cell(w, c, r + 1) == k) << 2 |
        (seen_cell(w, c - 1, r) == k) << 3;
    return (k == C_WALL ? 16 : 32) + m;
}

static void put_cell(const world *w, int c, int r)
{
    const uint16_t *m = &gm_field_map[cell_tile(w, c, r) * 4];
    int x = view_x(0, 0) / 8 + c * 2, y = FIELD_Y / 8 + r * 2;
    for (int k = 0; k < 4; k++) rs_bg_put(RS_BG3, x + (k & 1), y + (k >> 1), m[k]);
}

static void show_theme(int theme)
{
    if (theme == shown_theme) return;
    shown_theme = theme;
    rs_pal_load(RS_PAL_BG(PAL_FIELD), gm_field_pal + theme * 16, 16);
    rs_pal_load(RS_PAL_BG(PAL_LAWN), gm_lawn_pal + theme * 16, 16);
}

/* the garden's tiles and map: all of it after the title, then only the cells that changed (a broken pot) */
static void show_garden(const world *w)
{
    int all = scene_on != 0;
    if (all) {
        rs_tiles_load(VR_FIELD, gm_field_tiles, gm_field_tile_count);
        rs_tiles_load(VR_FIELD + gm_field_tile_count, gm_lawn_tiles, gm_lawn_tile_count);
        for (int y = 0; y < 64; y++)
            for (int x = 0; x < 64; x++) rs_bg_put(RS_BG3, x, y, gm_lawn_map[(y & 15) * 16 + (x & 15)]);
        scene_on = 0;
    }
    if (all || memcmp(shown_cell, w->cell, sizeof shown_cell)) {
        int cols = turned ? GH : GW, rows = turned ? GW : GH;
        memcpy(shown_cell, w->cell, sizeof shown_cell);
        for (int r = 0; r < rows; r++)
            for (int c = 0; c < cols; c++) put_cell(w, c, r);
    }
    show_theme(w->theme);
    int king = 0;
    for (int i = 0; i < TORTS; i++) king |= w->tr[i].state != TS_OFF && w->tr[i].kind == K_KING;
    if (king && !king_on) {
        rs_tiles_load(VR_KING, gm_king_tiles, KING_TILES);
        king_on = 1;
    }
}

/* the title's picture: on a tall screen under the texts */
static int scene_y(void) { return tall() ? 224 : 0; }

static void show_scene(void)
{
    if (scene_on == 1) return;
    scene_on = 1;
    king_on = 0;                                        /* (the logo takes its place) */
    rs_tiles_load(VR_FIELD, gm_scene_tiles, gm_scene_tile_count);
    rs_tiles_load(VR_MASCOT, gm_mascot_tiles, MASCOT_TILES);
    rs_pal_load(RS_PAL_BG(PAL_TITLE), gm_scene_pal, 16);
    for (int y = 0; y < 64; y++) {
        int stage = y * 8 >= rs_screen_bottom() ? y * 8 - 512 : y * 8, k = (stage - scene_y()) / 8;
        while (k >= SCENE_H / 8) k -= 3;                /* (more beds) */
        int empty = stage < scene_y();
        if (tall()) {                                   /* its clouds higher, over the logo */
            empty |= k < CLOUD_ROWS;
            if (stage >= 0 && stage < CLOUD_ROWS * 8) empty = 0, k = stage / 8;
        }
        for (int x = 0; x < 64; x++) rs_bg_put(RS_BG3, x, y, empty ? 0 : gm_scene_map[k * 32 + (x & 31)]);
    }
}

/* the title's sky, with the house dither step (4 lines of 8 a little lighter: no RGB555 bands) */
static void raster(int line, void *user)
{
    int top = rs_screen_top(), low = scene_y() + 120, k = line < top ? 0 : low > line ? (line - top) * 256 / (low - top) : 256, c[3];
    (void)user;
    if (ht_narrow() && shown_state == ST_OVER) rs_bg_enable(RS_BG1, ht_pin_line(HT_PIN_PANEL, line));   /* (the panel slides in: once, not twice) */
    k = k * k >> 8;                                     /* the light only near the hills: the texts are over the blue */
    if (tall()) k = k * k >> 8;
    for (int i = 0; i < 3; i++) c[i] = (SKY_TOP[i] * (256 - k) + SKY_LOW[i] * k) / 256 + ((line & 4) ? (i == 1 ? 2 : 4) : 0);
    for (int i = 0; i < 3; i++) c[i] = c[i] > 255 ? 255 : c[i];
    rs_pal_set(0, RS_RGB8(c[0], c[1], c[2]));
}

static void origin_set(void)
{
    rs_screen_origin(rs_screen_margin());               /* widescreen: the 320-px stage centred */
    if (tall()) rs_screen_origin_v(TALL_ORIGIN);
    turned = tall();
}

static void maps_setup(void)
{
    rs_bg_setup(RS_BG1, 64, 64, VR_BG1);                /* (64 rows: the panels slide in from under the screen) */
    rs_bg_setup(RS_BG3, 64, 64, VR_FIELD);
    rs_bg_enable(RS_BG1, 1);
    rs_bg_enable(RS_BG3, 1);
    scene_on = -1;                                      /* neither */
    shown_state = shown_theme = -1;
}

void draw_init(void)
{
    origin_set();
    hu_config hc = hu_defaults();       /* BG1 at VRAM 0, the kit at 0 on palette 0, the logo at 320 on palette 5 */
    hc.obj_tile = KIT_OBJ_TILE;         /* the kit sprites after the game's (they count from tile 0: rs_obj_base) */
    hc.obj_vram = 0;
    hc.obj_pal = 3;
    hu_init(&hc);
    hu_touch_load(TOUCH_TILE);
    maps_setup();
    rs_obj_base(0);
    rs_tiles_load(VR_OBJ, gm_obj_tiles, gm_obj_tile_count);
    rs_pal_load(RS_PAL_OBJ(0), gm_obj_pals, 48);        /* (the kit loaded OBJ 3) */
    rs_pal_load(RS_PAL_OBJ(4), gm_obj_pals + 64, 64);
    rs_raster(raster, NULL);
}

/* ---- sprites -------------------------------------------------------------------------------------------------------- */
static void spr(int id, int x, int y, int prio, int pal, int flags)
{
    const gm_sprite_def *d = &gm_spr[id];
    if (x <= rs_screen_left() - (int)d->w || x >= rs_screen_right() || y <= rs_screen_top() - (int)d->h ||
        y >= rs_screen_bottom()) return;
    rs_spr(x, y, d->tile, d->w, d->h, pal >= 0 ? pal : d->pal, prio, flags);
}

static int px(int32_t v) { return (int)(v / Q8_ONE); }

/* tortoise i's colours: its player's, or in a run its kind's */
static int tort_pal(const world *w, int i)
{
    static const uint8_t kind[KINDS] = {0, 5, 4, 1, PAL_ROLLER, 6};
    if (w->tr[i].kind == K_KING) return 6;
    return w->match ? hu_player_pal(i) : kind[w->tr[i].kind];
}

/* a number in gold, from x; its width */
static int number(int n, int x, int y, int plus)
{
    int x0 = x;
    if (plus) spr(SPR_NUM, x, y, 3, -1, 0), x += 7;
    if (n > 99) spr(SPR_NUM + 1 + n / 100 % 10, x, y, 3, -1, 0), x += 7;
    if (n > 9) spr(SPR_NUM + 1 + n / 10 % 10, x, y, 3, -1, 0), x += 7;
    spr(SPR_NUM + 1 + n % 10, x, y, 3, -1, 0);
    return x + 7 - x0;
}

/* a direction's picture: 5 are drawn, the 3 to the left are mirrored */
static const uint8_t PIC[8] = {0, 1, 2, 1, 0, 3, 4, 3}, MIRROR[8] = {0, 0, 0, 1, 1, 1, 0, 0};
/* the hat's middle and bottom from the sprite's middle, for the 5 pictures */
static const int8_t HAT_X[5] = {6, 4, 0, 4, 0}, HAT_Y[5] = {-4, 0, 2, -7, -7};

static void draw_hat(const tort *t, int x, int y, int flip)
{
    if (t->leaf) spr(SPR_LETTUCE, x - 8, y - 14, 2, -1, 0);     /* the lettuce it wears: that one takes the next pea */
    if (t->kind == K_KING) spr(SPR_CROWN, x - 8, y - 11, 2, -1, 0);
    else spr(SPR_HAT + t->kind, x - 8, y - 10, 2, -1, flip ? RS_SPR_HFLIP : 0);
}

/* a button still down after the breath ran out hides nobody: only the next press does */
static int held_on(const tort *t) { return t->human && t->state == TS_UP && t->held && t->rest > REST + 9; }

static void draw_tort(const world *w, int i, int sx, int sy)
{
    const tort *t = &w->tr[i];
    if (t->state == TS_OFF) return;
    int gx = px(t->x), gy = px(t->y), king = t->kind == K_KING, h = king ? 16 : 12;
    if (t->state == TS_ROLL) {                          /* it rolls in to its place */
        int k = hu_ease_out(t->t, INTRO_T - 8, 256);
        gx = px(t->from_x) + (gx - px(t->from_x)) * k / 256;
        gy = px(t->from_y) + (gy - px(t->from_y)) * k / 256;
    }
    int x = view_x(gx, gy) + sx, y = view_y(gx, gy) - 2 + sy, pal = tort_pal(w, i), lift = 0;
    int o = ((screen_dir(t->dir) + 16) >> 5) & 7, pic = PIC[o], flip = MIRROR[o], id;
    if (t->state != TS_FLIP && t->safe > 0 && (t->safe / 4) & 1) return;        /* nothing hurts it: it blinks */
    if (t->state == TS_ROLL && t->t < INTRO_T - 8) {
        id = king ? SPR_KING_SHELL + (t->t / 4) % 2 : SPR_SHELL + (t->t / 3) % 4;
        spr(id, x - h, y - h, 2, pal, 0);
    } else if (t->state == TS_HIDE || t->state == TS_ROLL) {
        int fast = t->vx > Q8(60) || t->vx < -Q8(60) || t->vy > Q8(60) || t->vy < -Q8(60);
        int shiver = t->state == TS_HIDE && t->puffed > HIDE_WARN ? (w->t / 2) % 2 * 2 - 1 : 0;
        id = king ? SPR_KING_SHELL + (fast ? (w->t / 4) % 2 : 0)
                  : fast ? SPR_SHELL + (w->t / 3) % 4 : SPR_SHELL + (t->hide_t % 50 > 44 ? 4 : 0);
        draw_hat(t, x, y - (king ? 11 : 6), 0);
        spr(id, x - h + shiver, y - h, 2, pal, 0);
    } else if (t->state == TS_FLIP) {                   /* it flies up, its hat higher, and lands on its back */
        int u = t->t < 24 ? t->t : 24;
        lift = u * (24 - u) / 12;
        id = king ? SPR_KING_FLIP + (t->t / 8) % 2 : SPR_FLIP + (t->t / 6) % 4;
        draw_hat(t, x + (flip ? 1 : -1) * u / 2, y - 8 - lift * 2 + (t->t < 24 ? 0 : 14), 0);
        spr(id, x - h, y - h - lift, 2, pal, 0);
    } else if (t->state == TS_CHEER && !king) {
        int f = (t->t / 10) % 2;
        draw_hat(t, x, y - 10 - f, 0);
        spr(SPR_CHEER + f, x - 12, y - 13 - f * 2, 2, pal, 0);
    } else {
        int s = king ? 4 : 3, step = t->state == TS_UP ? (t->walk / 5) % 4 : 0;
        int puff = t->windup > 0, spit = t->spit_t < 12, bob = 0;
        if (t->state == TS_DIZZY) {                     /* it looks round and round */
            o = (t->t / 5) % 8;
            pic = PIC[o], flip = MIRROR[o];
        }
        if (king) id = (puff ? SPR_KING_PUFF : SPR_KING) + pic, bob = t->state == TS_CHEER ? (t->t / 8) % 2 * 3 : step & 1;
        else id = puff ? SPR_PUFF + pic : spit ? SPR_SPIT + pic : SPR_WALK + pic * 3 + (step == 1 ? 1 : step == 3 ? 2 : 0);
        if (puff && (w->t / 3) % 2) x += flip ? 1 : -1; /* it trembles: here it comes */
        draw_hat(t, x + (flip ? -1 : 1) * HAT_X[pic] * s / 3, y - bob + HAT_Y[pic] * s / 3, flip);
        spr(id, x - h, y - h - bob, 2, pal, flip ? RS_SPR_HFLIP : 0);
    }
    if (t->state == TS_DIZZY)
        for (int k = 0; k < 3; k++) {
            int a = (w->t * 6 + k * 85) & 255;
            spr(SPR_STAR + (w->t / 6 + k) % 2, x - 4 + icos(a) * 11 / 256, y - 20 + isin(a) * 4 / 256, 2, -1, 0);
        }
    if (t->state == TS_UP && (t->tired > 0 || t->puffed > HIDE_WARN || held_on(t))) spr(SPR_SWEAT, x + 8, y - 16 - (w->t / 5) % 4, 2, -1, 0);
    if (t->state == TS_HIDE && t->fresh && t->hide_t < 13) spr(SPR_RING + 1, x - 16, y - 16, 2, -1, 0);
}

static void draw_peas(const world *w, int sx, int sy)
{
    for (int k = 0; k < PEAS; k++) {
        const pea *p = &w->p[k];
        if (!p->on) continue;
        int f = p->heat < 5 ? p->heat : 5, x = px(p->x), y = px(p->y);
        if (p->brush) spr(SPR_CLINK, view_x(x, y) - 8 + sx, view_y(x, y) - 10 + sy, 2, -1, 0);      /* it touches: this one */
        spr(SPR_PEA + f, view_x(x, y) - 4 + sx, view_y(x, y) - 6 + sy, 2, -1, 0);
        for (int j = 0; j < (p->heat ? PEA_TRAIL : 2) && j < p->age / 3; j++) {
            x = px(p->tx[j]), y = px(p->ty[j]);
            spr(SPR_TRAIL + f, view_x(x, y) - 4 + sx, view_y(x, y) - 6 + sy, 2, -1, 0);
        }
    }
}

static void draw_fx(const world *w, int sx, int sy)
{
    static const int8_t dx[4] = {-9, 8, -5, 10}, up[4] = {12, 14, 20, 9};
    for (int k = 0; k < FXS; k++) {
        const fx *f = &w->f[k];
        int x = view_x(f->x, f->y) + sx, y = view_y(f->x, f->y) + sy, t = f->t;
        switch (f->kind) {
        case FX_PUFF: if (t < 15) spr(SPR_CLOUD + t / 5, x - 8, y - 9, 2, -1, 0); break;
        case FX_RING: if (t < 12) spr(SPR_RING + t / 4, x - 16, y - 18, 2, -1, 0); break;
        case FX_CLINK: if (t < 8) spr(SPR_CLINK, x - 8, y - 9, 2, -1, 0); break;
        case FX_POT:
            for (int j = 0; j < 4 && t < 22; j++)
                spr(SPR_SHARD + ((t / 3 + j) & 1), x - 4 + dx[j] * t / 11, y - 4 - up[j] * t * (22 - t) / 121, 2, -1, 0);
            break;
        case FX_LEAF:
            if (f->n) {                                 /* the one it wore: hit, up and away */
                if (t < 16 || t & 2) spr(SPR_LETTUCE, x - 8 + t / 2, y - 24 - t * (40 - t) / 16, 2, -1, 0);
                break;
            }
            for (int j = 0; j < 4; j++) hu_sparkle(x - 4 + dx[j], y - 8 - up[j] / 2 - t / 2, (t / 5 + j) & 1, 3);
            break;
        case FX_POINTS: number(f->n, x - (f->n > 9 ? 10 : 7), y - 14 - t / 3, 1); break;
        default: break;
        }
    }
}

static void draw_field(const world *w, int sx, int sy)
{
    int order[TORTS];
    draw_fx(w, sx, sy);
    draw_peas(w, sx, sy);
    if (w->pod_t > 0) {                                 /* a ripe pod in the hedge: it swells, it shakes */
        int x = view_x(w->pod_x * CELL + 8, w->pod_y * CELL + 8), y = view_y(w->pod_x * CELL + 8, w->pod_y * CELL + 8);
        int late = w->pod_t > POD_T / 2;
        spr(SPR_POD + late, x - 8 + (late ? (w->t / 2) % 2 : 0), y - 8, 2, -1, 0);
    }
    for (int i = 0; i < TORTS; i++) order[i] = i;       /* the nearest first */
    for (int i = 1; i < TORTS; i++)
        for (int j = i; j > 0; j--) {
            const tort *a = &w->tr[order[j]], *b = &w->tr[order[j - 1]];
            if (view_y(px(a->x), px(a->y)) <= view_y(px(b->x), px(b->y))) break;
            int k = order[j];
            order[j] = order[j - 1], order[j - 1] = k;
        }
    for (int i = 0; i < TORTS; i++) draw_tort(w, order[i], sx, sy);
    for (int k = 0; k < ITEMS; k++) {
        const item *it = &w->it[k];
        if (it->kind == IT_NONE || (it->t > ITEM_T - 2 * SEC && (it->t / 5) & 1)) continue;
        spr(it->kind == IT_BERRY ? SPR_BERRY : SPR_LETTUCE, view_x(it->x, it->y) - 8, view_y(it->x, it->y) - 9 + hu_bob(w->t, 40, 2),
            2, -1, 0);
    }
    for (int i = 0; i < TORTS; i++) {
        const tort *t = &w->tr[i];
        if (t->state == TS_OFF || t->state == TS_ROLL) continue;
        spr(SPR_SHADOW, view_x(px(t->x), px(t->y)) - 12 + sx, view_y(px(t->x), px(t->y)) + (t->kind == K_KING ? 7 : 4) + sy, 2, -1, 0);
    }
}

/* ---- the score: a run's points alone, a match's four scores and its rounds; clear of the app's buttons in the corners ---- */
static void draw_hud(const world *w)
{
    int top = turned ? rs_screen_top() : 0;
    if (w->match) {
        int x0 = 50, step = 60, y = 6, dy = 24;
        if (turned) {                                   /* a longer phone does not show the hedge's sides */
            x0 = view_x(0, 0) > vis_left() + 3 ? view_x(0, 0) : vis_left() + 3;
            step = (RS_SCREEN_W - x0 * 2 + 4) / 4, y = top + 30, dy = top + 14;
        }
        for (int i = 0; i < TORTS; i++) {
            const tort *t = &w->tr[i];
            int out = !tort_alive(t) && w->phase == PH_PLAY;
            for (int j = 0; j < 2 && out; j++)          /* out of this round: it sees stars */
                spr(SPR_STAR + ((w->t / 8 + j) & 1), x0 + i * step + (j ? 9 : -1), y - 1 + j * 2, 3, -1, 0);
            spr(SPR_HERO_ICON, x0 + i * step, y, 3, hu_player_pal(i), 0);
            hu_number_at(t->score, x0 + i * step + 17, y, -1, 3);
        }
        for (int k = 0; k < ROUNDS; k++) spr(SPR_DOT + (k < w->garden), RS_SCREEN_W / 2 - 20 + k * 8, dy, 3, -1, 0);
        return;
    }
    hu_number_at(w->tr[0].score, RS_SCREEN_W / 2, top + 10, 0, 3);
    if (w->phase == PH_INTRO) {                         /* the garden's number, while they roll in: a sign in its middle */
        int hop = w->t < 24 ? w->t * (24 - w->t) / 8 : 0, sx = RS_SCREEN_W / 2 - 12;
        int y = view_y(FIELD_W / 2, FIELD_H / 2) - 8 - hop;
        number(w->garden, sx + 12 - (w->garden > 9 ? 7 : 4), y - 3, 0);
        spr(SPR_SIGN, sx, y, 3, -1, 0);
    }
}

/* ---- the fingers' stick and button --------------------------------------------------------------------------------------- */
static void draw_touch(const touch_view *tv)
{
    int x, y;
    hu_button_icon(&tv->shell, &x, &y);
    spr(SPR_SHELL_ICON, x, y, 3, -1, 0);
    hu_button_draw(&tv->shell, 0, TOUCH_TILE, 3);
    hu_stick_draw(&tv->stick, TOUCH_TILE, 3);
}

/* ---- the first garden, taught without a word: how to walk, when to hide, a tap to spit ------------------------------------- */
static void draw_hint(const world *w, const touch_view *tv)
{
    const tort *t = &w->tr[0];
    if (w->match || w->garden > 2 || w->phase != PH_PLAY || w->players > 1) return;
    int x = view_x(px(t->x), px(t->y)), y = view_y(px(t->x), px(t->y)), b[2] = {tv->shell.x, tv->shell.y}, best = 999;
    for (int k = 0; k < PEAS; k++) {                    /* the pea that comes, in frames */
        const pea *p = &w->p[k];
        if (!p->on || p->owner == 0 || p->v <= 0) continue;
        int dx = px(t->x) - px(p->x), dy = px(t->y) - px(p->y);
        int d = isqrt32((uint32_t)(dx * dx + dy * dy)), off = dir_diff(dir_to(dx, dy), dir_to((int)p->vx, (int)p->vy));
        if (off > 20 || off < -20) continue;
        int n = (d - SHELL_R) * Q8_ONE / (int)p->v;
        if (n < best) best = n;
    }
    if (held_on(t)) {                                   /* let go: it hides again at the next press */
        int up = hu_bob(w->t, 32, 5) + 5;
        if (tv->on) spr(SPR_HAND, b[0] - 6, b[1] - 6 - up, 3, -1, 0);
        else hu_glyph(HU_BTN_A, x - 8, y - 38, up < 3, 3);
        return;
    }
    if (best < 56 && w->returns < 3) {                  /* wait ... now! */
        int now = best < HINT_NOW;
        if (now) spr(SPR_BANG, x + 12, y - 24 + (w->t / 2) % 2, 3, -1, 0);
        if (tv->on) {
            spr(SPR_HAND + now, b[0] - 6, b[1] - 6 + (now ? 0 : -6), 3, -1, 0);
            if (now) spr(SPR_RING + 1, b[0] - 16, b[1] - 16, 3, -1, 0);
        } else {
            hu_glyph(HU_BTN_A, x - 8, y - 40, now, 3);
        }
        return;
    }
    if (w->garden > 1) return;
    if (t->walk < 24) {                                 /* walk */
        if (tv->on && !tv->stick.finger) {              /* a stick, and a hand that pulls it */
            int sx = vis_left() + HU_BUTTON_DX, pull = hu_bob(w->t, 50, 14);
            spr(SPR_HAND, sx - 6 + pull, b[1] + 3, 3, -1, 0);
            hu_stick_show(TOUCH_TILE, sx, b[1], pull, 0, 3);
        } else if (!tv->on) spr(SPR_DPAD + (w->t / 16) % 2, x - 8, y - 38, 3, -1, 0);
        return;
    }
    if (t->score == 0 && t->state == TS_UP && t->reload <= 0) {         /* a quick tap: a pea */
        int down = w->t % 40 < 8;
        if (tv->on) spr(SPR_HAND + down, b[0] - 6, b[1] - 6 + (down ? 0 : -4), 3, -1, 0);
        else hu_glyph(HU_BTN_A, x - 8, y - 38, down, 3);
        if (down) spr(SPR_TRAIL, x - 4, y - 48, 3, -1, 0);
    }
}

/* ---- the title ------------------------------------------------------------------------------------------------------------- */
static void slot_icon(int p, int cx, int cy, int t, void *user)
{
    (void)user;
    spr(SPR_HERO_ICON, cx - 8, cy - 8 + hu_bob(t + p * 16, 64, 1), 3, hu_player_pal(p), 0);
}

/* the title's tortoise. Every few seconds a pea comes: into the shell, clink, and it goes back. y: its feet */
static void draw_mascot(int x, int y, int t)
{
    int u = t % 260, in = u >= 170 && u < 214, d = u - 184;     /* 184: the pea is there */
    if (u >= 120 && u < 240) {
        int k = d < 0 ? -d * 5 / 2 : d * 4;
        spr(SPR_PEA + (d < 0 ? 0 : 2), x - 30 - k, y - 24, 3, -1, 0);
        for (int j = 1; j < 4 && d > 2; j++) spr(SPR_TRAIL + 2, x - 30 - k + j * 9, y - 24, 3, -1, 0);
        if (d >= 0 && d < 8) spr(SPR_CLINK, x - 36, y - 28, 3, -1, 0);
    }
    spr(SPR_MASCOT + in, x - 32 + (d >= 0 && d < 6 ? 2 - (d & 1) : 0), y - 62 + (in ? 0 : hu_bob(t, 64, 1)), 3, 0, 0);
}

static void draw_title(int t, int best)
{
    static const char title[] = "TORTOISE SHELLS";
    if (!ht_narrow()) {
        if (shown_state != ST_TITLE) hu_logo(title, title_ramps, 2, 3, 0);
        hu_title_draw(t, best);
        hu_title_sprites(t, slot_icon, NULL);
        draw_mascot(RS_SCREEN_W / 2, 142, t);
        return;
    }
    ht_title tc = {HTR(PLAY), MAX_PLAYERS, HT_ROW_SLOTS, 0, NULL, 1};
    ht_title_out o;
    if (shown_state != ST_TITLE) ht_logo(title, title_ramps, 2, HT_ROW_LOGO, 0);
    ht_title_draw(&tc, t, best, &o);
    ht_title_sprites(&tc, &o, t, slot_icon, NULL);
    draw_mascot(ht_mid_x(), scene_y() + 172, t);
}

/* ---- the end ---------------------------------------------------------------------------------------------------------------- */
static void draw_over(const world *w, int t, int best, int new_best, int slide)
{
    static const int medals[4] = MEDAL_SCORES;
    int first = shown_state != ST_OVER || t == RETRY_LOCK, one = !w->match, score[MAX_PLAYERS];
    const char *back = HTR(BACK_TITLE);
    hu_standing rs;
    for (int i = 0; i < TORTS; i++) score[i] = w->tr[i].score;
    hu_rank(&rs, one ? 1 : TORTS, score, score);
    int medal = hu_medal_of(score[0], medals);
    if (ht_narrow()) {
        if (first && one) { ht_banner(4, HTR(GAME_OVER)); ht_gameover_panel(new_best, NULL, back); }
        if (first && !one) ht_results_panel(&rs, NULL);
        if (one) ht_gameover_sprites(score[0], best, medal, t, slide);
        else ht_results_sprites(&rs, t, slide);
        ht_retry_line_at(one ? ht_gameover_retry_row(NULL) : ht_results_retry_row(&rs), t, RETRY_LOCK, back);
    } else {
        if (first && one) { hu_banner(4, HTR(GAME_OVER)); hu_gameover_panel(1, new_best, score[0], 0); }
        if (first && !one) hu_results_panel(&rs, NULL);
        if (one) { hu_gameover_sprites(1, score[0], 0, best, medal, t, slide); hu_retry_line(t, RETRY_LOCK, back); }
        else { hu_results_sprites(&rs, t, slide); hu_retry_line_at(hu_results_retry_row(&rs), t, RETRY_LOCK, back); }
    }
    for (int i = 0; i < rs.n && !one; i++) {
        int cx, cy;
        if (ht_narrow()) ht_results_icon_pos(&rs, i, &cx, &cy);
        else hu_results_icon_pos(&rs, i, &cx, &cy);
        spr(SPR_HERO_ICON, cx - 8, cy - 8 + slide, 3, hu_player_pal(rs.order[i]), 0);
    }
}

void draw_frame(const world *w, int state, int st_t, int best, int new_best, int paused, const touch_view *tv)
{
    int play = state == ST_PLAY || state == ST_DEAD, sx = play ? hu_shake_x() : 0, sy = play ? hu_shake_y() : 0;
    int slide = state == ST_OVER ? hu_slide_in(st_t, 20, 200) : 0;
    ht_pin(play ? HT_PIN_OFF : state == ST_TITLE ? HT_PIN_TITLE : HT_PIN_PANEL);        /* where every game has them */
    rs_bg_scroll(RS_BG1, 0, -slide);
    rs_bg_enable(RS_BG1, 1);                            /* (raster) */
    rs_bg_scroll(RS_BG3, -sx, -sy);
    if (state == ST_TITLE) show_scene();
    else show_garden(w);

    if ((play ? ST_PLAY : state) != shown_state || best != shown_best) {
        hu_clear();
        shown_state = -1;
    }
    rs_oam_clear();
    if (state == ST_TITLE) draw_title(st_t, best);
    if (state == ST_OVER) draw_over(w, st_t, best, new_best, slide);
    shown_state = play ? ST_PLAY : state;
    shown_best = best;
    ht_pause(paused, 13);
    if (state == ST_TITLE) return;
    if (play) {
        draw_hud(w);
        if (!paused) draw_hint(w, tv);
        if (tv->on) draw_touch(tv);
    }
    draw_field(w, sx, sy);
}

/* ---- save states (main.c) ---- */
/* a state saved on a screen of another size: this screen's origin, the garden this way round, all of it drawn again */
void draw_state_loaded(void)
{
    if (!ht_shape_reset() && turned == tall()) return;
    origin_set();
    maps_setup();
}

#define S(v) rs_state_var("draw." #v, &(v), sizeof(v))
void draw_state(void)
{
    S(turned); S(shown_state); S(shown_best); S(scene_on); S(king_on); S(shown_theme); S(shown_cell);
    RS_STATE_RASTER(raster);
}
#undef S
