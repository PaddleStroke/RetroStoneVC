/*
 * Firefly Lasso: video. A glade at night (DESIGN.md "Screen and layers"):
 *   BG1 the UI (the house kit), BG2 the trails and BG3 the light in a loop (glow.c: added to what is behind them), BG4 the
 *   night: stars, the moon, the wood, the trees round the glade, the grass; the sky's gradient is the backdrop.
 *   Sprites: the heroes (OBJ 0, 1), the pests and the props (2), the kit's (3), and light, added too: the fireflies and the
 *   heroes' halos (4), the rose one (5), player 2's (6).
 * The night is as bright as the light that is left; a big catch lights up the whole glade.
 * Widescreen: the glade is centred, more wood on both sides. A phone held upright: a zoomed screen of 512 lines and a tall
 * glade. A run saved on the other shape keeps its glade: the camera follows the hero.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/fireflylasso/LICENSE.
 */
#include "game.h"
#include "assets.h"
#include "house_ui.h"
#define HT_PIN_SLIDES 1          /* the panel slides in once and whole on an upright phone */
#include "house_tall.h"
#include <stdlib.h>
#include <string.h>

/* the title logo: one 3-shade ramp per word (light, mid, dark) */
static const rs_color title_ramps[2][3] = {
    {RS_RGB8(255, 255, 206), RS_RGB8(255, 214, 82), RS_RGB8(222, 134, 38)},
    {RS_RGB8(255, 178, 140), RS_RGB8(236, 84, 60), RS_RGB8(164, 34, 58)}};
#define FIELD_Y     26          /* the glade's first line, stage y (4:3) */
#define HUD_TALL    48          /* ... below the screen's top, on a phone held upright */
#define WOOD_H      56

static int shown_state = -1, shown_best = -1;
static int shown_shape = -1;    /* what BG4 shows: 2 the tall glade, 1 with the moon */
static int cam_x, cam_y;        /* the camera (stage px): eased when the glade is larger than the screen */
static int amb;                 /* how bright the night is (256ths), eased */
/* what the raster callback needs of this frame */
static rs_color sky[RS_SCREEN_H_MAX];           /* by screen line */
static int16_t iris[RS_SCREEN_H_MAX];           /* half the light's width, -1: none */
static int iris_x, win_l, win_r;
static int night_y, night_h;    /* the lines BG4 has a picture for */
static int glow_y;              /* the glade's first line; NO_GLOW: no light layers in this picture */
#define NO_GLOW (-9999)

int draw_tall(void) { return rs_screen_height() > RS_SCREEN_H; }
static int field_x(const world *w) { return (RS_SCREEN_W - w->w) / 2; }
static int field_y(const world *w) { (void)w; return draw_tall() ? rs_screen_top() + HUD_TALL : FIELD_Y; }
static int q(int32_t v) { return (int)(v >> 8); }

/* ---- the night (BG4), in the glade's own pixels ------------------------------------------------------------------------ */
static uint32_t hash(int a, int b, int c)
{
    uint32_t h = (uint32_t)a * 73856093u ^ (uint32_t)b * 19349663u ^ (uint32_t)c * 83492791u;
    h ^= h >> 13, h *= 0x5bd1e995u;
    return h ^ h >> 15;
}
static void put(int x, int y, uint16_t e) { rs_bg_put(RS_BG4, (x >> 3) & 63, (y >> 3) & (rs_bg_map_h(RS_BG4) - 1), e); }
/* a block at (x, y), or its mirror image */
static void put_block(int id, int x, int y, int flip)
{
    const gm_block *b = &gm_blocks[id];
    for (int j = 0; j < b->h; j++)
        for (int i = 0; i < b->w; i++) {
            uint16_t e = gm_block_map[b->first + j * b->w + (flip ? b->w - 1 - i : i)];
            if (RS_MAP_TILE(e)) put(x + i * 8, y + j * 8, RS_MAP(RS_MAP_TILE(e), 6 + RS_MAP_PAL(e), 0, flip, 0));
        }
}
static int grass_y(const world *w) { return (w->h - 8) & ~7; }

static void night_show(const world *w, int title)
{
    int moon = w->tall || !title;                       /* (it would shine through the wide title's logo) */
    if (shown_shape == w->tall * 2 + moon) return;
    shown_shape = w->tall * 2 + moon;
    int top = w->tall ? -HUD_TALL : -32, gy = grass_y(w), bottom = top + (w->tall ? 512 : 256);
    rs_bg_setup(RS_BG4, 64, w->tall ? 64 : 32, VR_BG4);
    rs_bg_enable(RS_BG4, 1);
    for (int y = top; y < gy - 40; y += 8)              /* stars, fewer near the wood */
        for (int x = 0; x < 512; x += 8) {
            uint32_t h = hash(x, y, 3);
            int tile = RS_MAP_TILE(gm_block_map[gm_blocks[BLK_STARS].first + (h >> 9) % 4]);
            if (h % 100 < (uint32_t)(y < gy - 100 ? 15 : 7)) put(x, y, RS_MAP(tile, 6, 0, h >> 12 & 1, h >> 13 & 1));
        }
    if (moon) put_block(BLK_MOON, w->w - (w->tall ? 72 : 80), w->tall ? 8 : 0, 0);
    for (int x = -104; x < 408; x += 128) put_block(BLK_WOOD, x, gy - WOOD_H + 8, 0);
    for (int side = 0; side < 2; side++) {              /* the trees: the glade's two, then the wood round it */
        for (int k = 0; k < 2; k++) {
            int x = side ? w->w + k * 72 : -24 - k * 72;
            for (int y = top; y < gy; y += 32) put_block(BLK_TRUNK, x, y > gy - 32 ? gy - 32 : y, side);
            put_block(BLK_BUSH, side ? w->w + 24 + k * 56 : -72 - k * 56, gy - 32, side);
        }
        for (int k = 0; k < 3; k++) put_block(BLK_CANOPY, side ? w->w - 48 + k * 72 : -24 - k * 72, top, side ^ (k & 1));
    }
    for (int x = -104; x < 408; x += 64) put_block(BLK_GRASS, x, gy, 0);
    for (int y = gy + 24; y < bottom; y += 8)
        for (int x = 0; x < 512; x += 32) put_block(BLK_GROUND, x, y, y >> 3 & 1);
    if (w->tall) {
        static const int16_t at[7][4] = {{BLK_SHROOM, 16, 32, 0}, {BLK_BELLS, 56, 24, 0}, {BLK_BELLS, 72, 32, 1}, {BLK_SHROOM, 144, 24, 1},
                                         {BLK_BELLS, 184, 32, 0}, {BLK_SHROOM, 112, 48, 0}, {BLK_BELLS, 24, 40, 1}};
        for (int i = 0; i < 7; i++) put_block(at[i][0], at[i][1], gy + at[i][2], at[i][3]);
    }
}

/* ---- its light ---------------------------------------------------------------------------------------------------------- */
static rs_color shade(rs_color c, int k, int warm)      /* k: 256 as painted; warm: 0 .. 256, a catch lights it */
{
    int r = (c & 31) * k / 256, g = (c >> 5 & 31) * k / 256, b = (c >> 10 & 31) * k / 256;
    r += (r * 2 + 9) * warm / 256, g += (g * 3 / 2 + 6) * warm / 256, b += (b / 2 + 1) * warm / 256;
    return RS_RGB(r > 31 ? 31 : r, g > 31 ? 31 : g, b > 31 ? 31 : b);
}
static void light_show(const world *w, int state, int oy)
{
    static const uint8_t stop[5][4] = {{0, 9, 11, 40}, {60, 14, 24, 66}, {120, 24, 48, 96}, {176, 46, 84, 122}, {200, 58, 104, 132}};
    int most = 0, warm = 0, to = 256, play = state == ST_PLAY || state == ST_DEAD;
    for (int p = 0; p < w->players; p++) if (w->p[p].light > most) most = w->p[p].light;
    if (play) to = 118 + most / (LIGHT_MAX / 138);
    else if (state == ST_OVER) to = 150;
    if (shown_state < 0 && !play) amb = to;
    amb += to > amb ? (to - amb + 7) / 8 : -((amb - to + 15) / 16);
    if (play && w->lp.t < 60 && w->lp.n) {              /* a catch: the more, the brighter */
        int n = w->lp.n > 12 ? 12 : w->lp.n, left = 60 - w->lp.t;
        warm = (w->lp.big ? 30 + n * 16 : n * 9) * left / 60 * left / 60;
        if (w->lp.t < 4) warm = warm * (w->lp.t + 1) / 4;
    }
    for (int i = 0; i < 32; i++)
        if (i & 15) rs_pal_set(RS_PAL_BG(6) + i, shade(gm_glade_pals[i], amb, warm));
    int top = rs_screen_top(), gy = oy + grass_y(w), y0 = oy - 30, span = gy - 24 - y0;
    rs_color wood = shade(RS_RGB8(16, 34, 64), amb, warm), sod = shade(RS_RGB8(18, 42, 52), amb, warm);
    for (int l = 0; l < rs_screen_height(); l++) {
        int y = top + l, u = (y - y0) * 200 / (span > 0 ? span : 1), i = 0, c[3];
        if (y >= gy + 16) { sky[l] = sod; continue; }
        if (y >= gy - 34) { sky[l] = wood; continue; }
        u = u < 0 ? 0 : u > 199 ? 199 : u;
        while (u >= stop[i + 1][0]) i++;
        int a = u - stop[i][0], b = stop[i + 1][0] - stop[i][0], dither = y & 1 ? 4 : 0;
        for (int k = 0; k < 3; k++) c[k] = stop[i][k + 1] + (stop[i + 1][k + 1] - stop[i][k + 1]) * a / b + (k == 1 ? dither / 2 : dither);
        sky[l] = shade(RS_RGB8(c[0], c[1], c[2]), amb, warm * 3 / 4);
    }
}

static void raster(int line, void *user)
{
    (void)user;
    if (ht_narrow() && shown_state == ST_OVER) rs_bg_enable(RS_BG1, ht_pin_line(HT_PIN_PANEL, line));   /* (the panel slides in: once, not twice) */
    int l = line - rs_screen_top();
    if (l < 0 || l >= RS_SCREEN_H_MAX) return;
    rs_backdrop(sky[l]);
    rs_bg_enable(RS_BG4, line >= night_y && line < night_y + night_h);  /* (a wide glade on a tall screen: only once) */
    if (glow_y == NO_GLOW) return;                      /* the light: its layers only where there is some */
    int trail = glow_lit(0, line - glow_y), loop = glow_lit(1, line - glow_y);
    rs_bg_enable(RS_BG2, trail);
    rs_bg_enable(RS_BG3, loop);
    if (!trail && !loop) return;
    rs_window(1, win_l, win_r);
    if (iris[l] < 0) rs_window(0, 0, 0);
    else rs_window(0, iris_x - iris[l], iris_x + iris[l] + 1);
}

void draw_init(void)
{
    rs_screen_origin(rs_screen_margin());               /* widescreen: the 320-px stage centred */
    hu_config hc = hu_defaults();       /* BG1 at VRAM 0, the kit at 0 on palette 0, the logo at 320 on palette 5 */
    hc.obj_tile = KIT_OBJ_TILE;         /* the kit sprites after the game's */
    hc.obj_vram = VR_OBJ;
    hc.obj_pal = 3;
    rs_bg_setup(RS_BG1, 64, 64, VR_BG1);                /* (64 rows: the panels slide in from under the screen) */
    rs_bg_enable(RS_BG1, 1);
    hu_init(&hc);
    rs_tiles_load(VR_BG4, gm_bg_tiles, gm_bg_tile_count);
    rs_obj_base(VR_OBJ);
    rs_tiles_load(VR_OBJ, gm_obj_tiles, gm_obj_tile_count);
    rs_pal_load(RS_PAL_OBJ(0), gm_obj_pals, 48);        /* (the kit loaded OBJ 3) */
    rs_pal_load(RS_PAL_OBJ(4), gm_obj_pals + 64, 64);
    cam_y = field_y(NULL);
    cam_x = RS_SCREEN_W / 2;
    rs_raster(raster, NULL);
}

/* ---- the camera ------------------------------------------------------------------------------------------------------- */
void draw_view(const world *w, int *x, int *y) { *x = field_x(w), *y = cam_y; }

/* the glade fits the screen, or the camera follows the first hero */
void draw_camera(const world *w, int state)
{
    int home = field_y(w), to_y = home, to_x = RS_SCREEN_W / 2, top = rs_screen_top(), bottom = rs_screen_bottom();
    int cols = rs_screen_visible_x1() - rs_screen_visible_x0(), play = state == ST_PLAY || state == ST_DEAD;
    if (w->h + 20 + home > bottom) {
        int low = bottom - w->h - 20;
        to_y = play ? (top + bottom) / 2 - q(w->p[0].y) : low;
        to_y = to_y < low ? low : to_y > home ? home : to_y;
    }
    if (play && w->w + 8 > cols) {
        int half = cols / 2, l = field_x(w) - 8 + half, r = field_x(w) + w->w + 8 - half;
        to_x = field_x(w) + q(w->p[0].x);
        to_x = to_x < l ? l : to_x > r ? r : to_x;
    }
    int dx = to_x - cam_x, dy = to_y - cam_y;
    if (!play) dx = dy = 0, cam_x = to_x, cam_y = to_y;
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
/* its middle at (x, y) */
static void spr_c(int id, int x, int y, int prio, int pal, int flags) { spr(id, x - gm_spr[id].w / 2, y - gm_spr[id].h / 2, prio, pal, flags); }
static int light_pal(int p) { return p ? PAL_AQUA : -1; }

/* +N, gold, its middle at cx */
static void points(int n, int cx, int y)
{
    char s[8];
    int k = 0, m = n > 999 ? 999 : n;
    do s[k++] = (char)(m % 10); while ((m /= 10) > 0);
    int x = cx - (k + 1) * 7 / 2;
    spr(SPR_NUM, x, y, 3, -1, 0);
    while (k > 0) spr(SPR_NUM + 1 + s[--k], x += 7, y, 3, -1, 0);
}

static int slope(int a)         /* 0 up .. 4 down */
{
    int s = isin(a);
    return s < -11000 ? 0 : s < -4200 ? 1 : s < 4200 ? 2 : s < 11000 ? 3 : 4;
}

static void draw_hero(const world *w, int p, int ox, int oy)
{
    const hero *h = &w->p[p];
    int x = ox + q(h->x) - 12, y = oy + q(h->y) - 12, beat = (w->t / 3 + p) & 1, id, flip = h->face < 0;
    if (h->out) {
        int down = h->y >= Q8(w->h - 2);
        id = down ? SPR_HERO_SLEEP + (w->t / 40 & 1) : SPR_HERO_DIZZY + (w->t / 10 & 1);
        if (down) y -= 4;
        flip = down ? flip : w->t / 16 & 1;
    } else if (h->dizzy) {
        id = SPR_HERO_DIZZY + (w->t / 4 & 1);
        flip = w->t / 8 & 1;
        for (int k = 0; k < 2; k++) spr(SPR_STAR + (w->t / 6 + k) % 2, x + 8 + hu_bob(w->t + k * 16, 32, 9), y - 3 + hu_bob(w->t + 8 + k * 16, 32, 2), 2, -1, 0);
    } else {
        id = SPR_HERO_FLY + slope(h->a) * 2 + beat;
        if (h->still) id = SPR_HERO_FLY + 4 + beat, y += hu_bob(w->t, 32, 1);
        if (h->safe && (h->safe & 4)) return;           /* (it blinks: nothing touches it) */
        if (h->ember && (w->t & 2)) spr_c(SPR_MOTE + 2, x + 12 - h->face * 6, y + 14, 2, light_pal(p), 0);
    }
    spr(id, x, y, 2, p ? hu_player_pal(p) : -1, flip ? RS_SPR_HFLIP : 0);
}
static void draw_halo(const world *w, int p, int ox, int oy)
{
    const hero *h = &w->p[p];
    if (h->out || (!h->light && (w->t & 6) < 4)) return;
    int big = h->light > LIGHT_MAX / 3 || h->glad;
    spr_c(big ? SPR_HALO : SPR_HALO_S, ox + q(h->x), oy + q(h->y), 1, light_pal(p), 0);
}

/* a firefly; pass 0 its body, 1 the light round it (all the bodies are in front of all the light) */
static void draw_fly(const world *w, const firefly *f, int ox, int oy, int pass)
{
    int x = ox + q(f->x), y = oy + q(f->y), t = w->t + f->ph * 11, pal = f->rose ? PAL_ROSE : -1;
    if (f->state == FF_EATEN) {
        if (!pass && f->t < 24) spr_c(SPR_MOTE + f->t / 6, x, y - f->t / 3, 2, pal, 0);
        return;
    }
    if (f->state == FF_CAUGHT) {                        /* it dances, then flies to the hero */
        int k = f->wait > 0 ? 0 : f->t;
        x += isin(k * 2600 + f->k * 9000) * k / 16384 * 3 / 5, y += icos(k * 2600 + f->k * 9000) * k / 16384 * 3 / 5 - (f->wait > 0 ? hu_bob(t * 3, 24, 2) : 0);
        spr_c(pass ? SPR_AURA : SPR_FLY + (t / 2 & 1), x, y, pass ? 1 : 2, pal, 0);
        return;
    }
    if (f->state == FF_IN) {
        if (f->t < 0) return;
        if (f->t < 16) { if (!pass) spr_c(SPR_MOTE + 3 - f->t / 4, x, y, 2, pal, 0); return; }
    }
    int dim = f->state == FF_IN || (!f->rose && t % 130 > 104), flip = isin(t * 300) < 0 ? RS_SPR_HFLIP : 0;
    if (f->rose && f->t > ROSE_STAY - 100 && f->state == FF_FREE) dim = f->t / 6 & 1;
    y += hu_bob(t, 40, 1);
    if (pass) spr_c(SPR_AURA + dim, x, y, 1, pal, 0);
    else {
        spr_c(SPR_FLY + dim * 2 + (t / 4 & 1), x, y, 2, pal, flip);
        if (f->rose) spr_c(SPR_MOTE + 1 + (t / 5) % 3, x + isin(t * 1300) * 11 / 16384, y + icos(t * 1300) * 9 / 16384, 2, pal, 0);
    }
}

static void draw_pests(const world *w, int ox, int oy)
{
    for (int i = 0; i < MAX_WASPS; i++) {
        const wasp *s = &w->ws[i];
        int x = ox + q(s->x), y = oy + q(s->y), left = icos(s->a) < 0;
        if (s->state == WS_WARN) spr(SPR_SIGN + (s->t / 8 & 1), q(s->x) < 0 ? ox + 4 : ox + w->w - 20, y - 8, 2, -1, 0);
        else if (s->state == WS_FLY) spr_c(SPR_WASP + (w->t / 2 & 1), x, y, 2, -1, left ? RS_SPR_HFLIP : 0);
        else if (s->state == WS_SPUN) {
            spr_c(SPR_WASP, x, y, 2, -1, (s->t / 5 & 1 ? RS_SPR_HFLIP : 0) | (s->t / 10 & 1 ? RS_SPR_VFLIP : 0));
            spr_c(SPR_STAR + (s->t / 6 & 1), x + hu_bob(s->t, 24, 8), y - 10, 2, -1, 0);
        }
    }
    const moth *m = &w->mo;
    if (m->state) {
        static const uint8_t beat[4] = {0, 1, 2, 1};
        int fl = m->state == MO_SPUN && (m->t / 10 & 1) ? RS_SPR_VFLIP : 0;
        spr_c(SPR_MOTH + beat[m->t / (m->state == MO_EAT ? 6 : 3) & 3], ox + q(m->x), oy + q(m->y), 2, -1, fl);
    }
    const toad *d = &w->td;
    if (d->state) {
        int x = ox + d->x, y = oy + w->h - 14, f = d->t / 26 & 1, fl = d->dir < 0 ? RS_SPR_HFLIP : 0;
        if (d->state == TD_HOP) f = 4, y -= d->t * (30 - d->t) / 12;
        if (d->state == TD_AIM) f = 2, x += d->t > TOAD_AIM - TOAD_LATE ? (d->t & 2) - 1 : 0;
        if (d->state == TD_SNAP) {
            int k = d->t <= TOAD_OUT ? d->t : 2 * TOAD_OUT - d->t, mx = x + d->dir * 9, my = oy + w->h - 12;
            f = 3;
            int tx = (ox + d->tx - mx) * k / TOAD_OUT, ty = (oy + d->ty - my) * k / TOAD_OUT, n = isqrt32((uint32_t)(tx * tx + ty * ty)) / 6 + 1;
            spr_c(SPR_TONGUE + 1, mx + tx, my + ty, 2, -1, 0);
            for (int i = 0; i < n; i++) spr_c(SPR_TONGUE, mx + tx * i / n, my + ty * i / n, 2, -1, 0);
        }
        if (d->state == TD_AIM && d->prey >= MAX_FLIES) spr(SPR_SIGN + (d->t / 4 & 1), x - 8, y - 32, 2, -1, 0);
        spr(SPR_TOAD + f, x - 16, y - 10, 2, -1, fl);
    }
}

/* sparks where the trail was cut, round a big catch, behind a caught firefly */
static void draw_sparks(const world *w, int ox, int oy)
{
    if (w->cut_t < 24)
        for (int k = 0; k < 6; k++) {
            int a = k * 10923 + 3000, r = 4 + w->cut_t * 2 / 3;
            spr_c(SPR_MOTE + w->cut_t / 6, ox + w->cut_x + r * icos(a) / 16384, oy + w->cut_y + r * isin(a) / 16384 + w->cut_t * w->cut_t / 40, 2, -1, 0);
        }
    const loop *l = &w->lp;
    if (l->big && l->t < 44)                            /* from the line, outward */
        for (int k = 0; k < 14; k++) {
            pt a = l->p[(k * l->np + l->np / 2) / 14 % l->np];
            int x = a.x / 16, y = a.y / 16, dx = x - l->cx, dy = y - l->cy, r = 256 + l->t * 9 - l->t * l->t / 10;
            spr_c(SPR_MOTE + (l->t / 11 + (k & 1)) % 4, ox + l->cx + dx * r / 256, oy + l->cy + dy * r / 256 + l->t * l->t / 60, 2,
                  l->rose && (k & 1) ? PAL_ROSE : light_pal(l->who), 0);
        }
}

/* the line a finger drew, still to fly: a dot every few px, however quick the finger was; no line from one loop to the next */
static void draw_path(const world *w, int ox, int oy)
{
    for (int p = 0; p < w->players; p++) {
        const hero *h = &w->p[p];
        int all = 0, gap, left = 0;
        for (int i = 1; i < h->path_n; i++)
            if (h->path[i].y > 0) all += isqrt32((uint32_t)((h->path[i].x - h->path[i - 1].x) * (h->path[i].x - h->path[i - 1].x) +
                                                             (h->path[i].y - abs(h->path[i - 1].y)) * (h->path[i].y - abs(h->path[i - 1].y))));
        gap = (all < 400 * 16 ? 10 : all < 700 * 16 ? 16 : 24) * 16;
        for (int i = h->path_n - 1; i > 0; i--) {       /* from its end: the dots stay where they are while the hero eats them */
            pt a = h->path[i], b = h->path[i - 1];
            if (a.y < 0) { left = 0; continue; }
            b.y = (int16_t)abs(b.y);
            int dx = b.x - a.x, dy = b.y - a.y, d = isqrt32((uint32_t)(dx * dx + dy * dy));
            for (; left < d; left += gap) spr_c(SPR_RING, ox + (a.x + dx * left / d) / 16, oy + (a.y + dy * left / d) / 16, 2, light_pal(p), 0);
            left -= d;
        }
    }
}

/* the light left, the score */
static void draw_light(const world *w, int p, int x, int y, int bars, int icon)
{
    const hero *h = &w->p[p];
    int left = h->light / 100 * bars * 16 / (LIGHT_MAX / 100), low = h->light < LIGHT_MAX / 4;
    if (h->light && !left) left = 1;
    if (h->dizzy) low = h->dizzy & 4;                   /* a sting costs light: the bar flashes red */
    if (h->glad && !h->dizzy) {                         /* a caught one brings some: the lamp hops, a spark where the bar grows */
        spr_c(SPR_MOTE + (20 - h->glad) / 5, x + 18 + left, y + 9, 3, light_pal(p), 0);
        y -= h->glad > 12 ? 2 : h->glad > 4 ? 1 : 0;
    }
    if (icon) spr(SPR_HERO_ICON, x, y, 3, p ? hu_player_pal(p) : -1, 0);
    else spr(SPR_LAMP + (h->out || (low && (h->dizzy || (w->t & 8)))), x, y, 3, -1, 0);
    if (low && !h->out && !h->dizzy && (w->t & 15) < 3) return;      /* it flickers */
    for (int k = 0; k < bars; k++) {
        int f = (left - k * 16 + 1) / 2;
        spr((low ? SPR_BARRED : SPR_BAR) + (f < 0 ? 0 : f > 8 ? 8 : f), x + 17 + k * 16, y + 5, 3, -1, 0);
    }
    spr(SPR_BAREND, x + 17 + bars * 16, y + 5, 3, -1, 0);
}
static void draw_hud(const world *w)
{
    int tall = draw_tall(), top = rs_screen_top(), a = rs_screen_visible_x0() - rs_screen_origin_x(), b = rs_screen_visible_x1() - rs_screen_origin_x();
    int mid = (a + b) / 2;
    if (w->players == 1) {
        int bump = w->p[0].glad > 14 ? 1 : 0;
        hu_number_at(w->p[0].score, mid, top + 10 - bump, 0, 3);
        draw_light(w, 0, mid - 41, top + 27, 4, 0);     /* under it: the corners are the app's */
    } else
        for (int p = 0; p < 2; p++) {
            int x = tall ? mid - 88 + p * 94 : hu_score_chip(2, p, 0).x - 41;
            draw_light(w, p, x, top + 27, tall ? 3 : 4, 1);
            hu_number_at(w->p[p].score, x + (tall ? 42 : 41), top + 10, 0, 3);
        }
}

/* the first loop, shown without a word: a spark flies round the fireflies, with a finger or the D-pad. The first ones are
 * waited for; a player who has not caught any by then is still shown how, round the largest swarm. Not while a finger's own
 * line is there: two dotted lines are one too many */
static void draw_hint(const world *w, int ox, int oy, int touch)
{
    static const int margin = 40;
    int k0 = 0, n = w->t % 150, r = 34;
    if (w->phase != PH_PLAY || w->t < 20 || w->loops || w->clock > w->t || (touch && w->p[0].path_n)) return;
    for (int k = 1; k < MAX_SWARMS; k++)
        if (!w->hint && w->s[k].n > w->s[k0].n) k0 = k;
    if (!w->s[k0].n) return;
    int cx = q(w->s[k0].x), cy = q(w->s[k0].y);
    cx = ox + (cx < margin ? margin : cx > w->w - margin ? w->w - margin : cx);
    cy = oy + (cy < margin ? margin : cy > w->h - margin ? w->h - margin : cy);
    if (n > 112) n = 112;
#define AT(k) (22000 - (k) * 65536 / 112)
    int a = AT(n), x = cx + r * icos(a) / 16384, y = cy + r * isin(a) / 16384;
    if (touch) spr(SPR_HAND, x - 5, y, 3, -1, 0);
    else {                                              /* the arm that is down now: right, down, left, up */
        int way = (iatan2(-icos(a), isin(a)) + 8192) >> 14 & 3;
        spr(SPR_DPAD + way, ox + q(w->p[0].x) - 8, oy + q(w->p[0].y) - 30, 3, -1, 0);
        spr_c(SPR_MOTE, x, y, 2, -1, 0);
    }
    for (int k = 3; k <= n; k += 6)
        if (n < 112 || (w->t & 4)) spr_c(SPR_MOTE + (n - k > 72 ? 3 : n - k > 36 ? 2 : 1), cx + r * icos(AT(k)) / 16384, cy + r * isin(AT(k)) / 16384, 2, -1, 0);
#undef AT
}

static void slot_icon(int p, int cx, int cy, int t, void *user)
{
    (void)user;
    spr(SPR_HERO_ICON, cx - 8, cy - 8 + hu_bob(t + p * 16, 64, 1), 3, p ? hu_player_pal(p) : -1, 0);
}

/* the title: the hero flies round its fireflies; each time round, they shine */
static void draw_lasso(int cx, int cy, int t, int rx, int ry)
{
    enum { ROUND = 132 };
    int a = t * (65536 / ROUND), glad = t % ROUND < 26 && t > ROUND;
#define X(a_) (cx + rx * icos(a_) / 16384)
#define Y(a_) (cy + ry * isin(a_) / 16384 + 5 * isin((a_) * 2) / 16384)
    int way = iatan2(Y(a + 900) - Y(a), X(a + 900) - X(a)), n = t < 40 ? t : 40;
    spr_c(SPR_HERO_FLY + slope(way) * 2 + (t / 3 & 1), X(a), Y(a), 3, -1, icos(way) < 0 ? RS_SPR_HFLIP : 0);
    for (int k = 0; k < 5; k++) {
        int b = k * 13107 + t * 130, x = cx + rx * 2 / 5 * icos(b) / 16384, y = cy + ry * 2 / 5 * isin(b + b / 3) / 16384 + hu_bob(t + k * 13, 40, 2);
        int dim = !glad && (t + k * 37) % 130 > 96;
        spr_c(SPR_FLY + dim * 2 + ((t / 4 + k) & 1), x, y, 3, k == 2 ? PAL_ROSE : -1, 0);
        if (glad) spr_c(SPR_MOTE + (t % ROUND) / 7, x, y - 9 - t % ROUND / 3, 3, k == 2 ? PAL_ROSE : -1, 0);
    }
    for (int k = 2; k < n; k++) {                       /* the trail */
        int b = a - k * 1200;
        spr_c(SPR_MOTE + (k < 10 ? 1 : k < 24 ? 2 : 3), X(b), Y(b), 1, -1, 0);
    }
    spr_c(SPR_HALO, X(a), Y(a), 1, -1, 0);
#undef X
#undef Y
}

/* ---- the UI ------------------------------------------------------------------------------------------------------------------- */
static void draw_title(int t, int best)
{
    static const char title[] = "FIREFLY LASSO";
    if (!ht_narrow()) {
        if (shown_state != ST_TITLE) hu_logo(title, title_ramps, 2, 2, 0);
        hu_title_draw(t, best);
        hu_title_sprites(t, slot_icon, NULL);
        draw_lasso(RS_SCREEN_W / 2, 108, t, 84, 20);
        return;
    }
    ht_title tc = {HTR(PLAY), MAX_PLAYERS, HT_ROW_SLOTS, 0, NULL, 1};
    ht_title_out o;
    if (shown_state != ST_TITLE) ht_logo(title, title_ramps, 2, HT_ROW_LOGO, 0);
    ht_title_draw(&tc, t, best, &o);
    ht_title_sprites(&tc, &o, t, slot_icon, NULL);
    draw_lasso(ht_mid_x(), (o.gap_y0 + o.gap_y1) / 2, t, 66, (o.gap_y1 - o.gap_y0) / 2 - 12 > 34 ? 34 : (o.gap_y1 - o.gap_y0) / 2 - 12);
}

/* returns the player whose hero it took from the glade */
static int draw_over(const world *w, int t, int best, int new_best, int slide, int ox, int oy)
{
    static const int medals[4] = MEDAL_SCORES;
    int first = shown_state != ST_OVER || t == RETRY_LOCK, one = w->players == 1, score[HU_MAX_PLAYERS] = {0};
    const char *back = HTR(BACK_TITLE);
    hu_standing rs;
    for (int p = 0; p < w->players; p++) score[p] = w->p[p].score;
    hu_rank(&rs, w->players, score, score);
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
        slot_icon(rs.order[i], cx, cy + slide, 0, NULL);
    }
    /* the (best) hero wakes up beside the panel and is glad, or sleeps on */
    int who = one ? 0 : rs.order[0], glad = !one || medal || new_best;
    if (!glad) return -1;
    int x0 = ox + q(w->p[who].x), y0 = oy + q(w->p[who].y) - 4, k = hu_ease_inout(t, 44, 256);
    int x1 = ht_narrow() ? RS_SCREEN_W / 2 : 40, y1 = ht_narrow() ? rs_screen_bottom() - 56 : 200, x = x0 + (x1 - x0) * k / 256, y = y0 + (y1 - y0) * k / 256;
    spr_c(SPR_HERO_CHEER + (t / 10) % 2, x, y, 3, who ? hu_player_pal(who) : -1, 0);
    spr_c(SPR_HALO, x, y, 1, light_pal(who), 0);
    return who;
}

void draw_frame(const world *w, int state, int st_t, int best, int new_best, int paused, int touch)
{
    int play = state == ST_PLAY || state == ST_DEAD, sx = hu_shake_x(), sy = hu_shake_y(), ox, oy;
    int slide = state == ST_OVER ? hu_slide_in(st_t, 20, 200) : 0, pin = state == ST_TITLE ? HT_PIN_TITLE : HT_PIN_PANEL;
    draw_view(w, &ox, &oy);
    rs_screen_focus_x(play && cam_x != RS_SCREEN_W / 2 ? cam_x + rs_screen_origin_x() : -1);
    ht_pin(play ? HT_PIN_OFF : pin);                    /* a phone: the title and the panels where every game has them */
    night_show(w, state == ST_TITLE);
    if ((play ? ST_PLAY : state) != shown_state || best != shown_best) {
        hu_clear();
        if (play && shown_state != ST_PLAY) glow_reset(w);      /* (the logo's tiles are the light's now) */
        shown_state = -1;
    }
    light_show(w, state, oy);
    if (play) glow_update(w, 1);
    else rs_bg_enable(RS_BG2, 0), rs_bg_enable(RS_BG3, 0);
    if (play) glow_palettes(w);
    ox += sx, oy += sy;
    rs_bg_scroll(RS_BG1, 0, -slide);
    rs_bg_scroll(RS_BG4, -ox, -oy);
    rs_bg_scroll(RS_BG2, GLOW_M - ox, GLOW_M - oy);
    rs_bg_scroll(RS_BG3, GLOW_M - ox, GLOW_M - oy);
    /* (the maps are only as large as the glade: on a screen of the other shape they would repeat beside it) */
    int side = rs_screen_width() > (w->tall ? 256 : 512) - 16 ? RS_WIN2_OUT : 0;
    rs_bg_window(RS_BG2, side);
    rs_bg_window(RS_BG3, side | (w->lp.t <= 20 ? RS_WIN1_OUT : 0));
    rs_bg_enable(RS_BG1, !play || paused);              /* (nothing in it in a run: the HUD is sprites) */
    rs_math(RS_MATH_ADD, RS_MATH_BG2 | RS_MATH_BG3 | RS_MATH_OBJ, 0);
    win_l = ox - GLOW_M, win_r = ox + w->w + GLOW_M, glow_y = play ? oy : NO_GLOW;
    night_y = oy - (w->tall ? HUD_TALL : 32), night_h = rs_bg_map_h(RS_BG4) * 8;
    rs_bg_enable(RS_BG4, 1);
    iris_x = ox + (w->lp.np ? w->lp.p[w->lp.np - 1].x / 16 : 0);
    for (int l = 0; l < rs_screen_height(); l++) iris[l] = (int16_t)(play ? glow_iris(w, rs_screen_top() + l - oy) : -1);

    rs_oam_clear();
    if (state == ST_TITLE) draw_title(st_t, best);
    int away = state == ST_OVER ? draw_over(w, st_t, best, new_best, slide, ox - sx, oy - sy) : -1;
    shown_state = play ? ST_PLAY : state;
    shown_best = best;
    ht_pause(paused, 13);
    if (state == ST_TITLE) return;

    if (play) {
        draw_hud(w);
        draw_hint(w, ox, oy, touch);
        if (w->lp.t < 64 && w->lp.total) {
            int y = w->lp.cy - 8 - w->lp.t / 4 - (w->lp.t < 6 ? 6 - w->lp.t : 0);
            points(w->lp.total, ox + (w->lp.cx < 18 ? 18 : w->lp.cx > w->w - 18 ? w->w - 18 : w->lp.cx), oy + (y < 2 ? 2 : y));
        }
    }
    for (int p = 0; p < w->players; p++) if (p != away) draw_hero(w, p, ox, oy);
    draw_pests(w, ox, oy);
    for (int i = 0; i < MAX_FLIES; i++) if (w->f[i].state != FF_OFF) draw_fly(w, &w->f[i], ox, oy, 0);
    draw_sparks(w, ox, oy);
    draw_path(w, ox, oy);
    for (int p = 0; p < w->players; p++) if (p != away) draw_halo(w, p, ox, oy);
    for (int i = 0; i < MAX_FLIES; i++) if (w->f[i].state != FF_OFF) draw_fly(w, &w->f[i], ox, oy, 1);
}

/* ---- save states (main.c) ---- */
/* a state saved on a screen of another size: the UI redrawn, the camera and the raster for this one */
void draw_state_loaded(void)
{
    int shape = ht_shape_reset();
    if (!shape) return;
    shown_state = -1;
    shown_shape = -1;
}

#define S(v) rs_state_var("draw." #v, &(v), sizeof(v))
void draw_state(void)
{
    S(shown_state); S(shown_best); S(shown_shape); S(cam_x); S(cam_y); S(amb); S(sky); S(iris); S(iris_x);
    S(win_l); S(win_r); S(night_y); S(night_h); S(glow_y);
    rs_state_raster("draw.raster", raster);
    glow_state();
}
#undef S
