/*
 * Sheepdog Dash: video. A meadow seen from above (DESIGN.md "Screen and layers"):
 *   BG1 the UI (the house kit), BG2 what stands on the grass (fences, gates, trees, the pond, the road), BG3 the mown
 *   grass; sprites: the dogs (OBJ 0; players 2-4 OBJ 1, 4, 5), the sheep (OBJ 2, the black one 7), the props (6), the
 *   kit's (3). What is nearer (lower) is in front.
 * The maps are a ring: field n + 1 is painted above field n, and the camera goes up from one to the other; the seasons
 * change on the way (the palettes fade).
 * Widescreen: the field is centred, more meadow on both sides. A phone held upright: a zoomed screen of 520 lines and
 * tall fields. A run saved on the other shape keeps its fields: the camera follows the dog.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/sheepdogdash/LICENSE.
 */
#include "game.h"
#include "assets.h"
#include "house_ui.h"
#define HT_PIN_SLIDES 1          /* the panel slides in once and whole on an upright phone */
#include "house_tall.h"
#include <string.h>

/* the title logo: one 3-shade ramp per word (light, mid, dark) */
static const rs_color title_ramps[2][3] = {
    {RS_RGB8(255, 255, 255), RS_RGB8(232, 236, 246), RS_RGB8(164, 172, 208)},
    {RS_RGB8(255, 186, 140), RS_RGB8(236, 84, 60), RS_RGB8(172, 34, 52)}};
#define DUSK        RS_RGB8(88, 72, 24)         /* taken from the meadow behind the title and the panels */
#define STRIP       88          /* the lines of the next field that show beyond the gate */
#define SEASON      3           /* fields a season lasts */
#define ABOVE_TALL  48          /* a phone held upright: the stage's line 0 is this far down the screen */

static int shown_state = -1, shown_best = -1;
static uint32_t shown_run;      /* what the maps show: the run's seed ... */
static int shown_field = -2;    /* ... and its field; -1: the title's meadow */
static int shut_top, shut_back; /* the two gates as painted: 1 shut */
static int cam_x, cam_y;        /* the camera (stage px): eased when the field is larger than the screen */

int draw_tall(void) { return rs_screen_height() > RS_SCREEN_H; }
static int field_x(const world *w) { return (RS_SCREEN_W - w->w) / 2; }

/* ---- the maps ------------------------------------------------------------------------------------------------------- */
static int rows_of(const world *w) { return w->tall ? 128 : 64; }
static int map_w(void) { return rs_screen_width() > 512 ? 128 : 64; }
/* the map row of line y (a multiple of 8, may be < 0) of field n */
static int row_of(const world *w, int n, int y) { return (y / 8 - n * (world_pitch(w) / 8)) & (rows_of(w) - 1); }
static int theme_of(int n) { return n < 0 ? 0 : n / SEASON % THEMES; }
static uint32_t hash(int a, int b, int c)
{
    uint32_t h = (uint32_t)a * 73856093u ^ (uint32_t)b * 19349663u ^ (uint32_t)c * 83492791u;
    h ^= h >> 13, h *= 0x5bd1e995u;
    return h ^ h >> 15;
}

/* one tile of a block at (tx, ty) of it (BG palettes 1 to 3) */
static uint16_t blk(int id, int tx, int ty)
{
    const gm_block *b = &gm_blocks[id];
    uint16_t e = gm_block_map[b->first + ty * b->w + tx];
    return (uint16_t)RS_MAP(RS_MAP_TILE(e), 1 + RS_MAP_PAL(e), 0, 0, 0);
}
/* what stands at (x, y): stage x, field n's y, px (multiples of 8) */
static void put(const world *w, int n, int x, int y, uint16_t e)
{
    rs_bg_put(RS_BG2, (x >> 3) & (map_w() - 1), row_of(w, n, y), e);
}
static void put_block(const world *w, int n, int id, int x, int y)
{
    const gm_block *b = &gm_blocks[id];
    for (int j = 0; j < b->h; j++)
        for (int i = 0; i < b->w; i++) {
            uint16_t e = blk(id, i, j);
            if (RS_MAP_TILE(e)) put(w, n, x + i * 8, y + j * 8, e);
        }
}

/* field n's lines y0 .. y1 - 1: nothing on the grass; trees and stones outside its fences */
static void paint_outside(const world *w, int n, int y0, int y1)
{
    int fx = field_x(w), mw = map_w();
    for (int y = y0; y < y1; y += 8) {
        int r = row_of(w, n, y);
        for (int x = 0; x < mw; x++) rs_bg_put(RS_BG2, x, r, 0);
    }
    /* slots of 40 x 48 px, outward from the fences */
    int road = n == w->f.n ? w->f.road : n == w->next.n ? w->next.road : 0;
    for (int y = 0; y + 48 <= w->h; y += 48) {
        if (y < y0 || y + 48 > y1 || (road && y + 48 > road - 16 && y < road + 16)) continue;
        for (int k = 0; k < (mw * 8 - w->w) / 80 - 1; k++)
            for (int side = 0; side < 2; side++) {
                uint32_t h = hash(k + 7, y + side, n);
                int x = side ? fx + w->w + 8 + k * 40 : fx - 48 - k * 40, what = (int)(h & 15);
                if (what < 7) put_block(w, n, BLK_TREE, x + (int)(h >> 5 & 1) * 8, y + (int)(h >> 7 & 1) * 8);
                else if (what < 11) put_block(w, n, BLK_SHRUB, x + (int)(h >> 5 & 3) * 8, y + (int)(h >> 7 & 3) * 8);
                else if (what < 12) put_block(w, n, BLK_MOUND, x, y + (int)(h >> 7 & 3) * 8);
            }
    }
}

/* the gate of field n's top fence, open or shut */
static void paint_gate(const world *w, int n, int gx, int half, int shut)
{
    int fx = field_x(w);
    for (int x = gx - half; x < gx + half; x += 8)
        for (int j = 0; j < 2; j++) put(w, n, fx + x, -16 + j * 8, shut ? blk(BLK_GATE, 0, j) : 0);
}

/* field n's top fence, its gate at gx */
static void paint_fence(const world *w, int n, int gx, int half, int shut)
{
    int fx = field_x(w);
    for (int x = -8; x < w->w + 8; x += 8) {
        int post = x == gx - half - 8 || x == gx + half;
        for (int j = 0; j < 2; j++)
            put(w, n, fx + x, -16 + j * 8, post ? blk(BLK_POST, 0, j) : blk(BLK_FENCE, (x >> 3) & 1, j));
    }
    paint_gate(w, n, gx, half, shut);
}

static void paint_field(const world *w, const field *f)
{
    int n = f->n, fx = field_x(w);
    paint_outside(w, n, -16, w->h);
    if (f->road)                                        /* right across, past the fences */
        for (int x = 0; x < map_w(); x++)
            for (int j = 0; j < 4; j++) put(w, n, x * 8, f->road - 16 + j * 8, blk(BLK_ROAD, x & 3, j));
    for (int y = 0; y < w->h; y += 8) {
        if (f->road && y >= f->road - 16 && y < f->road + 16) continue;
        put(w, n, fx - 8, y, blk(BLK_FENCE_V, 0, (y >> 3) & 1));
        put(w, n, fx + w->w, y, blk(BLK_FENCE_V, 0, (y >> 3) & 1));
    }
    paint_fence(w, n, f->gate_x, f->gate_half, 0);
    put_block(w, n, BLK_PATH, fx + ((f->gate_x - 16) & ~7), 0);
    for (int i = 0; i < f->obs; i++)
        if (f->ob[i].kind == OB_POND) put_block(w, n, BLK_POND, fx + f->ob[i].x - 44, f->ob[i].y - 28);
}

/* the lines of the next field that show beyond the gate */
static void paint_strip(const world *w)
{
    int n = w->next.n, fx = field_x(w);
    paint_outside(w, n, w->h - STRIP, w->h);
    for (int y = w->h - STRIP; y < w->h; y += 8) {
        put(w, n, fx - 8, y, blk(BLK_FENCE_V, 0, (y >> 3) & 1));
        put(w, n, fx + w->w, y, blk(BLK_FENCE_V, 0, (y >> 3) & 1));
    }
}

/* the season's colours: they fade into the next one's on the way to its first field; the pond's ripples take turns */
static void season_show(const world *w, int state)
{
    int n = state == ST_TITLE ? 0 : w->f.n, k = w->phase == PH_MOVE && state != ST_TITLE ? w->pt * 256 / MOVE_T : 256;
    const uint16_t *a = gm_theme_pals + theme_of(n - 1) * 48, *b = gm_theme_pals + theme_of(n) * 48;
    int turn = w->t / 26 & 1;
    if (k > 256) k = 256;
    for (int i = 0; i < 48; i++) {
        int j = !turn ? i : i == 32 + GLINT_A ? 32 + GLINT_B : i == 32 + GLINT_B ? 32 + GLINT_A : i;
        if (i & 15) rs_pal_set(RS_PAL_BG(1) + i, a == b || k == 256 ? b[j] : hu_lerp_color(a[j], b[j], k));
    }
}

/* the maps for this world: everything, or the next field when the run goes on */
static void maps_show(const world *w, int state)
{
    int title = state == ST_TITLE, n = title ? -1 : w->f.n;
    if (n == shown_field && (title || shown_run == w->seed) && rs_bg_map_h(RS_BG2) == rows_of(w)) return;
    if (!title && n == shown_field + 1 && n > 0 && shown_run == w->seed) {
        paint_field(w, &w->f);                          /* (its lowest lines are there already, the same) */
        paint_strip(w);
    } else {
        rs_bg_setup(RS_BG2, map_w(), rows_of(w), VR_BG2);
        rs_bg_setup(RS_BG3, 32, 64, VR_BG2);
        rs_bg_enable(RS_BG2, 1);
        rs_bg_enable(RS_BG3, 1);
        for (int y = 0; y < 64 * 8; y += 8)             /* the grass: the same for every field */
            for (int x = 0; x < 32; x++) {
                uint32_t h = hash(x, y / 8, 99);
                int k = (h & 15) < 11 ? 0 : 1 + (int)(h >> 8) % ((h & 0x700) == 0x300 ? 7 : 4);
                rs_bg_put(RS_BG3, x, y / 8, blk(BLK_GRASS, ((x / 4 + y / 32) & 1) * 8 + k, 0));
            }
        if (title) {                                    /* trees round the clearing */
            for (int y = 0; y + 40 <= rows_of(w) * 8; y += 48)
                for (int x = 0; x + 40 <= map_w() * 8; x += 40) {
                    uint32_t h = hash(x, y, 5);
                    int sx = x < map_w() * 8 - 104 ? x : x - map_w() * 8;
                    if (sx > -40 && sx < RS_SCREEN_W) continue;         /* (the title's own place) */
                    if ((h & 7) < 5) put_block(w, 0, BLK_TREE, x + (int)(h >> 5 & 1) * 8, y);
                    else if ((h & 31) < 28) put_block(w, 0, BLK_SHRUB, x + (int)(h >> 5 & 3) * 8, y + 16);
                }
            if (draw_tall()) {                          /* above the logo and under the texts: trees, a fence, a gate */
                static const int16_t at[14][3] = {{BLK_TREE, 40, -88}, {BLK_TREE, 88, -104}, {BLK_TREE, 240, -96}, {BLK_TREE, 200, -72},
                    {BLK_SHRUB, 136, -56}, {BLK_SHRUB, 72, -24}, {BLK_SHRUB, 264, -32}, {BLK_TREE, 40, 248}, {BLK_TREE, 248, 240}, {BLK_SHRUB, 80, 272},
                    {BLK_TREE, 32, 376}, {BLK_TREE, 256, 384}, {BLK_SHRUB, 88, 400}, {BLK_MOUND, 208, 408}};
                for (int i = 0; i < 14; i++) put_block(w, 0, at[i][0], at[i][1], at[i][2]);
                for (int x = 0; x < map_w() * 8; x += 8)
                    for (int j = 0; j < 2; j++)
                        put(w, 0, x, 288 + j * 8, x == 120 || x == 192 ? blk(BLK_POST, 0, j) : x > 120 && x < 192 ? blk(BLK_GATE, 0, j)
                                                                                                                : blk(BLK_FENCE, (x >> 3) & 1, j));
            } else {
                put_block(w, 0, BLK_SHRUB, 240, 160);
                put_block(w, 0, BLK_MOUND, 184, 176);
            }
        } else {
            paint_outside(w, n - 1, 0, 96);
            for (int y = 0; y < 96; y += 8) {
                put(w, n - 1, field_x(w) - 8, y, blk(BLK_FENCE_V, 0, (y >> 3) & 1));
                put(w, n - 1, field_x(w) + w->w, y, blk(BLK_FENCE_V, 0, (y >> 3) & 1));
            }
            paint_fence(w, n - 1, w->f.enter_x, w->f.enter_half, 1);
            paint_field(w, &w->f);
            paint_strip(w);
        }
    }
    shown_field = n;
    shown_run = w->seed;
    shut_top = 0;
    shut_back = !title && w->phase != PH_MOVE;
    if (!title && !shut_back) paint_gate(w, n - 1, w->f.enter_x, w->f.enter_half, 0);
}

/* the gates open and shut */
static void gates_show(const world *w)
{
    int top = w->phase == PH_OVER || (w->phase == PH_CLEAR && w->time <= 0 && !w->perfect), back = w->phase != PH_MOVE || w->pt > MOVE_T - 10;
    if (top != shut_top) paint_gate(w, w->f.n, w->f.gate_x, w->f.gate_half, top);
    if (back != shut_back) paint_gate(w, w->f.n - 1, w->f.enter_x, w->f.enter_half, back);
    shut_top = top;
    shut_back = back;
}

static void raster(int line, void *user)
{
    (void)user;
    if (ht_narrow() && shown_state == ST_OVER) rs_bg_enable(RS_BG1, ht_pin_line(HT_PIN_PANEL, line));   /* (the panel slides in: once, not twice) */
}

void draw_init(void)
{
    rs_screen_origin(rs_screen_margin());               /* widescreen: the 320-px stage centred */
    if (draw_tall()) rs_screen_origin_v(ABOVE_TALL);
    hu_config hc = hu_defaults();       /* BG1 at VRAM 0, the kit at 0 on palette 0, the logo at 320 on palette 5 */
    hc.obj_tile = KIT_OBJ_TILE;         /* the kit sprites after the game's */
    hc.obj_vram = VR_OBJ;
    hc.obj_pal = 3;
    rs_bg_setup(RS_BG1, map_w(), 64, VR_BG1);           /* (64 rows: the panels slide in from under the screen) */
    rs_bg_enable(RS_BG1, 1);
    hu_init(&hc);
    rs_tiles_load(VR_BG2, gm_bg_tiles, gm_bg_tile_count);
    rs_obj_base(VR_OBJ);
    rs_tiles_load(VR_OBJ, gm_obj_tiles, gm_obj_tile_count);
    rs_pal_load(RS_PAL_OBJ(0), gm_obj_pals, 48);        /* (the kit loaded OBJ 3) */
    rs_pal_load(RS_PAL_OBJ(4), gm_obj_pals + 64, 64);
    cam_y = FIELD_Y;
    cam_x = RS_SCREEN_W / 2;
    rs_raster(raster, NULL);
}

/* ---- the camera ------------------------------------------------------------------------------------------------------- */
void draw_view(const world *w, int *x, int *y)
{
    *x = field_x(w);
    *y = cam_y;
    if (w->phase == PH_MOVE) {                          /* from the last field to this one */
        int p = world_pitch(w);
        *y -= p - hu_ease_inout(w->pt, MOVE_T - 8, p);
    }
}

/* the field fits the screen, or the camera follows the first dog */
void draw_camera(const world *w, int state)
{
    int to_y = FIELD_Y, to_x = RS_SCREEN_W / 2, top = rs_screen_top(), bottom = rs_screen_bottom();
    int cols = rs_screen_visible_x1() - rs_screen_visible_x0(), dogs = state == ST_PLAY || state == ST_DEAD;
    if (dogs && w->h + 16 + FIELD_Y > bottom) {
        int low = bottom - w->h - 16, dy = w->phase == PH_MOVE ? w->h - 14 : (int)(w->d[0].y / Q8_ONE);
        to_y = (top + bottom) * 9 / 16 - dy;
        if (to_y < low) to_y = low;
        if (to_y > FIELD_Y) to_y = FIELD_Y;
    }
    if (dogs && w->w + 16 > cols) {
        int half = cols / 2, l = field_x(w) - 10 + half, r = field_x(w) + w->w + 10 - half;
        to_x = field_x(w) + (int)(w->d[0].x / Q8_ONE);
        to_x = to_x < l ? l : to_x > r ? r : to_x;
    }
    int dx = to_x - cam_x, dy = to_y - cam_y;
    cam_x += dx > 8 || dx < -8 ? dx / 8 : (dx > 0) - (dx < 0);
    cam_y += dy > 8 || dy < -8 ? dy / 8 : (dy > 0) - (dy < 0);
}

/* ---- sprites -------------------------------------------------------------------------------------------------------------- */
static void spr(int id, int x, int y, int prio, int pal, int flags)
{
    const gm_sprite_def *d = &gm_spr[id];
    if (x <= rs_screen_left() - (int)d->w || x >= rs_screen_right() || y <= rs_screen_top() - (int)d->h ||
        y >= rs_screen_bottom()) return;
    rs_spr(x, y, d->tile, d->w, d->h, pal >= 0 ? pal : d->pal, prio, flags);
}
static int player_pal(int p) { return p ? hu_player_pal(p) : -1; }
static int q(int32_t v) { return (int)(v >> 8); }

/* +N, gold, rising */
static void points(int n, int cx, int y)
{
    int x = cx - (n > 9 ? 10 : 7);
    spr(SPR_NUM, x, y, 3, -1, 0);
    if (n > 9) spr(SPR_NUM + 1 + n / 10 % 10, x += 7, y, 3, -1, 0);
    spr(SPR_NUM + 1 + n % 10, x + 7, y, 3, -1, 0);
}

static int nearest_dog_x(const world *w, const sheep *s)
{
    int best = 1 << 30, x = 0;
    for (int p = 0; p < w->players; p++) {
        int dx = q(w->d[p].x - s->x), dy = q(w->d[p].y - s->y), d = dx * dx + dy * dy;
        if (d < best) best = d, x = dx;
    }
    return x;
}

static void draw_sheep(const world *w, const sheep *s, int ox, int oy)
{
    int x = ox + q(s->x) - 12, y = oy + q(s->y) - 17, id, flip = s->face == 1, t = w->t + s->mind * 23;
    int v = (s->vx < 0 ? -s->vx : s->vx) + (s->vy < 0 ? -s->vy : s->vy), pal = s->black ? PAL_BLACK : -1;
    if (s->state == SS_RIDE || s->state == SS_CARRIED) {
        id = SPR_SHEEP_LOOK;
        if (s->state == SS_CARRIED) y -= (w->t / 4) & 1;
    } else if (v > 44) {                                /* it walks or runs */
        id = s->face == 2 ? SPR_SHEEP_UP + s->step / 420 % 2 : s->face == 3 ? SPR_SHEEP_DOWN + s->step / 420 % 2
                                                             : SPR_SHEEP_SIDE + s->step / 260 % 4;
        if (s->face >= 2) flip = 0;
    } else if (s->state == SS_LOST || s->seen || s->alert || s->fear > 10) {    /* its head up, it looks at the dog */
        id = SPR_SHEEP_LOOK;
        flip = nearest_dog_x(w, s) < 0;
    } else {                                            /* it grazes; now and then it stands */
        id = s->calm < 50 || t % 420 > 330 ? SPR_SHEEP_SIDE : SPR_SHEEP_GRAZE + (t / 22) % 2;
        flip = s->face == 1 || (s->face > 1 && (s->mind & 1));
    }
    if (s->alert > ALERT_T - 14) {                      /* a bark: a start */
        int k = ALERT_T - s->alert;
        y -= k * (14 - k) / 9;
    }
    if (s->alert && s->state == SS_FIELD && (w->in < 8 || !(s->mind & 1)) && s->alert < ALERT_T - 6 && (s->alert > 24 || (s->alert & 4)))
        spr(SPR_BANG + s->scatter, x + 8, y - 11, 2, -1, 0);
    if (s->scatter && s->bolt > SCATTER_T - 30 && s->alert) {
        int k = SCATTER_T - s->bolt;
        spr(SPR_LEAF + (k / 8 & 1), x + 6 + (s->mind & 7) - k / 4, y - k / 3, 2, -1, 0);
    }
    if (s->joined) spr(SPR_HEART, x + 8, y - 8 - (JOIN_T - s->joined) / 5, 3, -1, 0);
    spr(id, x, y, 2, pal, flip ? RS_SPR_HFLIP : 0);
}

static void draw_dog(const world *w, int p, int ox, int oy)
{
    const dog *d = &w->d[p];
    int x = ox + q(d->x) - 12, y = oy + q(d->y) - 17, id, view = d->face < 2 ? 0 : d->face - 1, flip = d->face == 1, wet = 0;
    for (int i = 0; i < w->f.obs; i++) {
        const obstacle *o = &w->f.ob[i];
        int dx = (q(d->x) - o->x) * 16 / o->rx, dy = (q(d->y) - o->y) * 16 / o->ry;
        wet |= o->kind == OB_POND && dx * dx + dy * dy < 240;
    }
    if (d->dizzy) {
        id = SPR_DOG_SAD + (w->t / 12) % 2;
        for (int k = 0; k < 2; k++) spr(SPR_STAR + (w->t / 6 + k) % 2, x + 8 + hu_bob(w->t + k * 16, 32, 8), y + 2 + hu_bob(w->t + 8 + k * 16, 32, 2), 2, -1, 0);
    } else if (w->phase == PH_OVER) {
        id = SPR_DOG_SAD + (w->t / 30) % 2;
    } else if (d->bark_t < 12) {
        id = SPR_DOG_BARK + view;
        y -= d->bark_t < 5 ? 2 : 0;
    } else if (w->phase == PH_CLEAR && w->perfect && !d->moving) {
        id = SPR_DOG_CHEER + (w->t / 8) % 2;
        flip = 0;
    } else if (d->moving) {
        id = (view == 0 ? SPR_DOG_SIDE : view == 1 ? SPR_DOG_UP : SPR_DOG_DOWN) + d->step / 190 % 4;
        if (view) flip = 0;
        if (!wet && w->phase != PH_MOVE) {              /* a puff where it was */
            int age = (w->t + p * 5) % 18;
            spr(SPR_DUST + age / 6, ox + q(d->x - d->vx * (age + 5)) - 4, oy + q(d->y - d->vy * (age + 5)) - 2, 2, -1, 0);
        }
    } else {
        id = SPR_DOG_STAND + view * 2 + (w->t / 10) % 2;
    }
    if (wet) {                                          /* it swims: the splashes hide its paws */
        for (int k = 0; k < 3; k++) spr(SPR_DROP + (w->t / 5 + k) % 2, x + 2 + k * 6, y + 14 + (k & 1) * 2, 2, -1, 0);
        y += 3;
    }
    spr(id, x, y, 2, player_pal(p), flip ? RS_SPR_HFLIP : 0);
}

/* the ring of a bark: how far it reached; red when it scattered the flock */
static void draw_ring(const dog *d, int ox, int oy)
{
    static const int16_t c[4] = {256, 237, 181, 98};
    int t = d->bark_t;
    if (t >= 16) return;
    int r = 14 + (BARK_R - 14) * t / 15, cx = ox + q(d->x) - 4, cy = oy + q(d->y) - 8;
    for (int k = 0; k < 16; k++) {
        int a = k & 3, u = c[a], v = a ? c[4 - a] : 0;
        int dx = k >> 2 == 0 ? u : k >> 2 == 1 ? -v : k >> 2 == 2 ? -u : v, dy = k >> 2 == 0 ? v : k >> 2 == 1 ? u : k >> 2 == 2 ? -v : -u;
        spr(SPR_DASH + d->bad_bark, cx + dx * r / 256, cy + dy * r / 256, 2, -1, 0);
    }
}

static void draw_cart(const world *w, int ox, int oy)
{
    const cart *c = &w->ct;
    int x = ox + q(c->x), y = oy + w->f.road, f = c->dir < 0 ? RS_SPR_HFLIP : 0;
    spr(SPR_TRACTOR + (w->t / 5) % 2, x + c->dir * 14 - 16, y - 23, 2, -1, f);
    spr(SPR_TRAILER, x - c->dir * 16 - 16, y - 14, 2, -1, f);
}

enum { AC_SHEEP, AC_DOG = 32, AC_FOX = 40, AC_CART, AC_OBS };
static void draw_actors(const world *w, int ox, int oy, int away)
{
    int key[MAX_SHEEP + MAX_PLAYERS + MAX_OBS + 2], what[MAX_SHEEP + MAX_PLAYERS + MAX_OBS + 2], n = 0;
#define ACTOR(y_, id_) do { int k_ = n++, yy_ = (y_); while (k_ > 0 && key[k_ - 1] < yy_) { key[k_] = key[k_ - 1]; what[k_] = what[k_ - 1]; k_--; } \
                            key[k_] = yy_; what[k_] = (id_); } while (0)
    for (int i = 0; i < MAX_SHEEP; i++)
        if (w->s[i].state != SS_OFF) ACTOR(q(w->s[i].y) + (w->s[i].state == SS_CARRIED ? 2 : 0), AC_SHEEP + i);
    for (int p = 0; p < w->players; p++) if (p != away) ACTOR(q(w->d[p].y), AC_DOG + p);
    if (w->fx.state != FX_OFF) ACTOR(q(w->fx.y), AC_FOX);
    if (w->ct.on) ACTOR(w->f.road + 4, AC_CART);
    for (int i = 0; i < w->f.obs; i++)
        if (w->f.ob[i].kind != OB_POND) ACTOR(w->f.ob[i].y + 2, AC_OBS + i);
#undef ACTOR
    for (int k = 0; k < n; k++) {
        int id = what[k];
        if (id < AC_DOG) draw_sheep(w, &w->s[id], ox, oy);
        else if (id < AC_FOX) draw_dog(w, id - AC_DOG, ox, oy);
        else if (id == AC_FOX) {
            const fox *f = &w->fx;
            int slow = f->state == FX_FLEE ? 3 : 7;
            if (f->state == FX_SNEAK && f->t < 80 && (f->t / 8 & 1))
                spr(SPR_BANG + 1, ox + q(f->x) - 4 + (f->t < 30 ? f->dir * 12 : 0), oy + q(f->y) - 30, 2, -1, 0);
            spr(SPR_FOX + f->t / slow % 4, ox + q(f->x) - 16, oy + q(f->y) - 16, 2, -1, f->dir < 0 ? RS_SPR_HFLIP : 0);
        } else if (id == AC_CART) draw_cart(w, ox, oy);
        else spr(w->f.ob[id - AC_OBS].kind == OB_BALE ? SPR_BALE : SPR_BUSH, ox + w->f.ob[id - AC_OBS].x - 16, oy + w->f.ob[id - AC_OBS].y - 13, 2, -1, 0);
    }
}

/* the score in the middle; the bell and the time it leaves; a small sheep for each one: white through the gate, dark still
 * out. Above the field, and clear of the app's two buttons in the corners (CORNER) */
#define CORNER      34
static void draw_hud(const world *w)
{
    int tall = draw_tall(), top = rs_screen_top(), n = w->players, x, y, sheep = w->out + w->in, late = w->phase == PH_PLAY && w->time < HURRY_T(&w->f);
    int left = w->time > 0 ? w->time * 64 / (w->f.time ? w->f.time : 1) : 0;
    if (w->phase == PH_MOVE) left = w->pt * 64 / MOVE_T, sheep = w->out;
    if (left > 64) left = 64;
    /* a tablet held upright: less high, but room beside the field */
    int side = tall && rs_screen_visible_x1() - rs_screen_visible_x0() >= 300, bars = side ? 2 : 4;
    if (n == 1) {
        hu_number_at(w->d[0].score, side ? rs_screen_left() + 27 : RS_SCREEN_W / 2, top + (side ? CORNER : tall ? 8 : 6), 0, 3);
    } else {                                            /* on the fence below: nothing happens there */
        int step = tall ? 52 : 76, x0 = RS_SCREEN_W / 2 - n * step / 2 + (tall ? 0 : 10);
        y = tall ? rs_screen_bottom() - 24 : 224;
        for (int p = 0; p < n; p++) {
            spr(SPR_DOG_ICON, x0 + p * step, y, 3, player_pal(p), 0);
            hu_number_at(w->d[p].score, x0 + p * step + 17, y, -1, 3);
        }
    }
    x = side ? rs_screen_left() + 2 : tall ? RS_SCREEN_W / 2 - 41 : CORNER, y = top + (side ? CORNER + 20 : tall ? 26 : 5);
    spr(SPR_BELL + (late ? 1 + w->t / 5 % 2 : w->phase == PH_OVER || (w->phase == PH_CLEAR && !w->perfect && w->pt < 40) ? 1 + w->t / 4 % 2 : 0),
        x, y, 3, -1, 0);
    if (!late || w->t & 8)
        for (int k = 0; k < bars; k++) {
            int f = (left * bars / 4 - k * 16 + 1) / 2;
            spr(SPR_BAR + (f < 0 ? 0 : f > 8 ? 8 : f), x + 17 + k * 16, y + 4, 3, -1, 0);
        }
    if (!late || w->t & 8) spr(SPR_BAREND, x + 17 + bars * 16, y + 4, 3, -1, 0);
    int per = side ? 6 : tall ? 16 : sheep > 16 ? 12 : 8, rows = (sheep + per - 1) / per;
    for (int i = 0; i < sheep; i++) {
        int row = i / per, in_row = row == rows - 1 ? sheep - row * per : per, col = i % per;
        int fresh = i == w->out - 1 && w->gate_t < 16 ? hu_bob(w->gate_t, 16, 2) : 0;
        spr(SPR_MINI + (i >= w->out), side ? x + 1 + col * 8 : tall ? RS_SCREEN_W / 2 - in_row * 4 + col * 8 : RS_SCREEN_W - CORNER - per * 8 + col * 8,
            y + (tall ? 18 : 0) + row * 9 - fresh, 3, -1, 0);
    }
}

/* the finger's way, shown to a dog that stands still: behind the flock it pushes it to the gate; anywhere else the hand goes
 * round the flock first, to the far side of the gate. (ox, oy): the field's corner */
#define HINT_V      2           /* px per frame */
#define HINT_WAIT   40          /* frames a dog that has run stands before the hand comes back */
static void draw_way(const world *w, int ox, int oy)
{
    const dog *d = &w->d[0];
    int x[4], y[4], n = 2, len[3], sum = 0, cx, cy, t = d->still - (w->out || w->t > w->pt || d->step ? HINT_WAIT : 0);
    if (t < 0 || !w->in) return;
    flock_centre(w, &cx, &cy);
    int gx = w->f.gate_x - cx, gy = -cy, l = isqrt32((uint32_t)(gx * gx + gy * gy));
    if (l < 1) return;
    x[0] = q(d->x), y[0] = q(d->y);
    int bx = x[0] - cx, by = y[0] - cy, along = (bx * gx + by * gy) / l, side = (bx * gy - by * gx) / l;     /* the dog, seen from the flock */
    if (along < -20 && side < 40 && side > -40) {
        x[1] = x[0] + gx * 140 / l, y[1] = y[0] + gy * 140 / l;
    } else {
        int s = side ? (side < 0 ? -1 : 1) : cx < w->w / 2 ? 1 : -1, sx = cx + s * gy * 56 / l;
        if (sx < 4 || sx > w->w - 4) s = -s;                    /* no room between them and the fence: the other side */
        if (along > -20) x[1] = cx + s * gy * 56 / l, y[1] = cy - s * gx * 56 / l, n = 3;
        x[n - 1] = cx - gx * 50 / l, y[n - 1] = cy - gy * 50 / l;
    }
    for (int i = 1; i < n; i++) {
        x[i] = x[i] < 4 ? 4 : x[i] > w->w - 4 ? w->w - 4 : x[i];
        y[i] = y[i] < 4 ? 4 : y[i] > w->h - 4 ? w->h - 4 : y[i];
        int dx = x[i] - x[i - 1], dy = y[i] - y[i - 1];
        sum += len[i - 1] = isqrt32((uint32_t)(dx * dx + dy * dy)) + 1;
    }
    enum { DOWN = 14, UP = 22 };                                /* the finger comes down; it goes up, and once more */
    t %= DOWN + sum / HINT_V + UP;
    int at = (t < DOWN ? 0 : t - DOWN) * HINT_V, i = 0;
    if (at >= sum && t & 4) return;
    if (at > sum - 1) at = sum - 1;
    while (i < n - 2 && at >= len[i]) at -= len[i++];
    int hx = x[i] + (x[i + 1] - x[i]) * at / len[i], hy = y[i] + (y[i + 1] - y[i]) * at / len[i];
    spr(SPR_HAND + (t >= 6 && t < DOWN), ox + hx + 3, oy + hy - 2, 3, -1, 0);
}

/* the first field, shown without a word: up there, and what to press; the bark in the second one */
static void draw_hint(const world *w, int ox, int oy, int touch)
{
    int gx = ox + w->f.gate_x, dx = ox + q(w->d[0].x), dy = oy + q(w->d[0].y), t = w->pt;
    if (w->phase != PH_PLAY) return;
    if (w->f.n == 0) {
        if (w->gate_t > 90) spr(SPR_ARROW, gx - 8, oy - 16 + hu_bob(w->t, 32, 3), 3, -1, 0);
        if (touch) draw_way(w, ox, oy);
        else if (!w->out && (!w->d[0].moving || t <= 40)) spr(SPR_DPAD + (t / 16) % 2, dx + 14, dy - 10, 3, -1, 0);
    } else if (w->f.n == 1 && !w->barks && t > 50 && t < 420) {
        if (touch) spr(SPR_HAND + (t / 16) % 2, dx + 12, dy - 8, 3, -1, 0);
        else hu_glyph(HU_BTN_A, dx + 13, dy - 14, (t / 16) % 2, 3);
    }
}

/* time is up: the bell swings over the gate that has just shut (a wide screen: on it, the score is above) */
static void draw_time_up(const world *w, int ox, int oy)
{
    if ((w->phase != PH_CLEAR && w->phase != PH_OVER) || w->perfect || w->time > 0) return;
    int y = draw_tall() ? oy - 34 - (w->pt < 8 ? w->pt * (8 - w->pt) / 2 : 0) : oy - 13;
    spr(SPR_BELL + 1 + w->pt / 5 % 2, ox + w->f.gate_x - 8, y, 3, -1, 0);
}

static void slot_icon(int p, int cx, int cy, int t, void *user)
{
    (void)user;
    spr(SPR_DOG_ICON, cx - 8, cy - 8 + hu_bob(t + p * 16, 64, 1), 3, player_pal(p), 0);
}

/* the title: count the sheep over the fence. (cx, y): the fence's foot */
static void draw_counting(int cx, int y, int t)
{
    enum { EVERY = 84, SPAN = 190 };                    /* frames between two sheep, a sheep's way */
    int half = ht_narrow() ? 100 : SPAN;
    for (int k = 0; k < 6; k++) {
        int u = t % EVERY + k * EVERY, i = t / EVERY - k, x = -half - 16 + u * 5 / 4, z = 0;
        if (i < -3 || x > half + 16) continue;
        if (x > -30 && x < 30) z = (900 - x * x) / 34;  /* over it */
        int black = (i + 100) % 7 == 3;
        if (x > 26 && x < 74 && i >= 0) points(i % 99 + 1, cx + x, y - 42 - (x - 26) / 3);
        spr(z ? SPR_SHEEP_SIDE + 2 * (x > 0) : SPR_SHEEP_SIDE + u / 4 % 4, cx + x - 12, y - 21 - z, 3, black ? PAL_BLACK : -1, 0);
    }
    spr(SPR_HURDLE, cx - 16, y - 20, 3, -1, 0);
    spr(SPR_DOG_STAND + 4 + (t / 10) % 2, cx - 46, y - 24, 3, -1, 0);
}

/* ---- the UI ------------------------------------------------------------------------------------------------------------------- */
static void draw_title(int t, int best)
{
    static const char title[] = "SHEEPDOG DASH";
    if (!ht_narrow()) {
        if (shown_state != ST_TITLE) hu_logo(title, title_ramps, 2, 2, 0);
        hu_title_draw(t, best);
        hu_title_sprites(t, slot_icon, NULL);
        draw_counting(RS_SCREEN_W / 2, 118, t);
        return;
    }
    ht_title tc = {HTR(PLAY), MAX_PLAYERS, HT_ROW_SLOTS, 0, NULL, 1};
    ht_title_out o;
    if (shown_state != ST_TITLE) ht_logo(title, title_ramps, 2, HT_ROW_LOGO, 0);
    ht_title_draw(&tc, t, best, &o);
    ht_title_sprites(&tc, &o, t, slot_icon, NULL);
    draw_counting(ht_mid_x(), (o.gap_y0 + o.gap_y1) / 2 + 11, t);
    static const int16_t graze[7][2] = {{84, 330}, {126, 322}, {110, 346}, {166, 338}, {210, 328}, {232, 350}, {190, 358}};
    for (int i = 6; i >= 0; i--)                        /* the ones that are not asleep yet */
        spr(t / 90 % 5 == i % 5 ? SPR_SHEEP_LOOK : SPR_SHEEP_GRAZE + (t / 22 + i) % 2, graze[i][0] - 12, graze[i][1] - 17, 1,
            i == 4 ? PAL_BLACK : -1, i & 1 ? RS_SPR_HFLIP : 0);
}

/* returns the player whose dog it took from the field */
static int draw_over(const world *w, int t, int best, int new_best, int slide, int ox, int oy)
{
    static const int medals[2][4] = MEDAL_SCORES;
    int first = shown_state != ST_OVER || t == RETRY_LOCK, one = w->players == 1, score[MAX_PLAYERS];
    const char *back = HTR(BACK_TITLE);
    hu_standing rs;
    for (int p = 0; p < w->players; p++) score[p] = w->d[p].score;
    hu_rank(&rs, w->players, score, score);
    int medal = hu_medal_of(score[0], medals[w->tall]);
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
        spr(SPR_DOG_ICON, cx - 8, cy - 8 + slide, 3, player_pal(rs.order[i]), 0);
    }
    /* the (best) dog leaves the field for the panel's side: proud, or tired */
    int who = one ? 0 : rs.order[0], x0 = ox + q(w->d[who].x), y0 = oy + q(w->d[who].y), k = hu_ease_inout(t, 44, 256);
    int x1 = ht_narrow() ? RS_SCREEN_W / 2 : 40, y1 = ht_narrow() ? rs_screen_bottom() - 50 : 210;
    int id = t < 44 ? SPR_DOG_SIDE + (t / 3) % 4 : !one || medal || new_best ? SPR_DOG_CHEER + (t / 10) % 2 : SPR_DOG_SAD + (t / 30) % 2;
    spr(id, x0 + (x1 - x0) * k / 256 - 12, y0 + (y1 - y0) * k / 256 - 17, 3, player_pal(who), t < 44 && x1 < x0 ? RS_SPR_HFLIP : 0);
    return who;
}

void draw_frame(const world *w, int state, int st_t, int best, int new_best, int paused, int touch)
{
    int play = state == ST_PLAY || state == ST_DEAD, sx = hu_shake_x(), sy = hu_shake_y(), ox, oy;
    int slide = state == ST_OVER ? hu_slide_in(st_t, 20, 200) : 0, pin = state == ST_TITLE ? HT_PIN_TITLE : HT_PIN_PANEL;
    draw_view(w, &ox, &oy);
    if (state == ST_TITLE) oy = 0;
    rs_screen_focus_x(play && cam_x != RS_SCREEN_W / 2 ? cam_x + rs_screen_origin_x() : -1);
    ht_pin(play ? HT_PIN_OFF : pin);                    /* a phone: the title and the panels where every game has them */
    maps_show(w, state);
    if (state != ST_TITLE) gates_show(w);
    int line = state == ST_TITLE ? 0 : row_of(w, w->f.n, 0) * 8 - oy;
    rs_bg_scroll(RS_BG1, 0, -slide);
    rs_bg_enable(RS_BG1, 1);                            /* (raster) */
    rs_bg_scroll(RS_BG2, -sx, line - sy);
    rs_bg_scroll(RS_BG3, -sx - ox, line - sy);
    rs_math(play ? RS_MATH_OFF : RS_MATH_SUB | RS_MATH_FIXED, RS_MATH_BG2 | RS_MATH_BG3, DUSK);
    season_show(w, state);

    if ((play ? ST_PLAY : state) != shown_state || best != shown_best) {
        hu_clear();
        shown_state = -1;
    }
    rs_oam_clear();
    if (state == ST_TITLE) draw_title(st_t, best);
    int away = state == ST_OVER ? draw_over(w, st_t, best, new_best, slide, ox, oy) : -1;
    shown_state = play ? ST_PLAY : state;
    shown_best = best;
    ht_pause(paused, 13);
    if (state == ST_TITLE) return;

    ox += sx, oy += sy;
    if (play) {
        draw_hud(w);
        draw_hint(w, ox, oy, touch);
        draw_time_up(w, ox, oy);
        if (w->pop.t < 60) points(w->pop.n, ox + w->pop.x, oy + 26 - (w->pop.t < 6 ? 6 - w->pop.t : 0) - w->pop.t / 4);
    }
    if (w->f.road && !w->ct.on && w->phase == PH_PLAY && w->ct.wait < CART_WARN)       /* the tractor is coming, from there */
        spr(SPR_SIGN + (w->t / 6) % 2, w->ct.dir > 0 ? ox + 3 : ox + w->w - 19, oy + w->f.road - 8, 2, -1, 0);
    if (w->phase == PH_CLEAR && w->perfect && w->pt < 60)
        for (int k = 0; k < 6; k++)
            hu_sparkle(ox + w->f.gate_x - 40 + (k * 29) % 80, oy - 24 - (k * 17) % 20 + w->pt / 8, (w->pt / 6 + k) % 2, 2);
    draw_actors(w, ox, oy, away);
    for (int s = -1; s < 2; s += 2)                     /* the flags on the gate's posts */
        spr(SPR_BUNTING + (w->t / 12) % 2, ox + w->f.gate_x + s * (w->f.gate_half + 4) - (s < 0 ? 12 : 4), oy - 31, 2, -1, s < 0 ? RS_SPR_HFLIP : 0);
    for (int p = 0; p < w->players; p++) draw_ring(&w->d[p], ox, oy);
}

/* ---- save states (main.c) ---- */
/* a state saved on a screen of another size brings that size's maps: this screen's again, the UI redrawn */
void draw_state_loaded(void)
{
    int shape = ht_shape_reset();
    if (!shape && rs_bg_map_w(RS_BG2) == map_w()) return;
    rs_bg_setup(RS_BG1, map_w(), 64, VR_BG1);
    rs_bg_enable(RS_BG1, 1);
    rs_bg_enable(RS_BG4, 0);
    shown_state = -1;
    shown_field = -2;
}

#define S(v) rs_state_var("draw." #v, &(v), sizeof(v))
void draw_state(void)
{
    S(shown_state); S(shown_best); S(shown_run); S(shown_field); S(shut_top); S(shut_back); S(cam_x); S(cam_y);
    RS_STATE_RASTER(raster);
}
#undef S
