/*
 * Wingcase: the layers, the palettes, the night, the sprites.
 *   BG1 the paper screens (ui.c; on the title the house kit's logo and letters), BG2 the night's veil, BG3 the plants, trees and houses
 *   (their upper parts over the people: the priority bit), BG4 the ground; a big picture stands on BG4 (the close-up) or BG3 (the stump).
 *   Sprites: OBJ 0 Tansy, 1-2 the people, 3 the kit, 4 the insects in the field, 5 signs and tools, 6-7 the two big pictures.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/wingcase/LICENSE.
 */
#include "game.h"
#include "house_ui.h"
#define HT_PIN_SLIDES 1          /* the panel slides in once and whole on an upright phone */
#include "house_tall.h"
#include <string.h>

static const rs_color title_ramps[2][3] = {
    {RS_RGB8(255, 176, 120), RS_RGB8(236, 92, 60), RS_RGB8(172, 44, 48)},
    {RS_RGB8(255, 244, 150), RS_RGB8(252, 214, 64), RS_RGB8(226, 164, 28)}};
#define VEIL       RS_RGB(3, 6, 17)                     /* half of it over everything at night */
#define PAL_VEIL   5                                    /* the logo's palette: the title has no use for the veil's colour (entry 15) */
#define LANTERN_R  58
#define LAMP_R     44

static int16_t win_l[2][RS_SCREEN_H_MAX], win_r[2][RS_SCREEN_H_MAX];        /* the lights' spans per line */
static int16_t shown_scene, shown_tint, shown_pic, title_up, shown_cursor;
static uint8_t veil_on;

view V;

int bob(int t, int period, int ampl) { return hu_bob(t, period, ampl); }

void view_update(void)
{
    rs_screen_fill(1);
    rs_screen_focus_x(-1);
    V.x0 = rs_screen_visible_x0();
    V.x1 = rs_screen_visible_x1();
    V.y0 = 0;
    V.y1 = V.h = rs_screen_height();
    V.w = V.x1 - V.x0;
    V.cx = (V.x0 + V.x1) / 2;
    V.tall = V.h >= 380;
    int m = rs_screen_height() > RS_SCREEN_H && V.w < rs_screen_width() ? 3 : 4;    /* the phone may crop a column more */
    V.ux0 = (V.x0 + m + 7) & ~7;
    V.ux1 = (V.x1 - m) & ~7;
    if (!V.tall && V.w >= 400) { V.ux0 += 32; V.ux1 -= 32; }    /* a phone on its side: the app's buttons in the top corners */
    V.uw = V.ux1 - V.ux0;
}

static void raster(int line, void *user)
{
    (void)user;
    if (!veil_on || line < 0 || line >= RS_SCREEN_H_MAX) return;
    rs_window(0, win_l[0][line], win_r[0][line]);
    rs_window(1, win_l[1][line], win_r[1][line]);
}

/* ---- layers ---- */
static int map_w(void) { return rs_screen_width() > 496 ? 128 : 64; }
static void layers(void)
{
    rs_bg_setup(RS_BG1, map_w(), rs_screen_height() > 256 ? 64 : 32, VR_UI);
    rs_bg_setup(RS_BG2, 64, 32, VR_UI);
    rs_bg_setup(RS_BG3, map_w(), 64, VR_OBJS);
    rs_bg_setup(RS_BG4, map_w(), 64, VR_GROUND);
    rs_bg_fill(RS_BG2, RS_MAP(VR_VEIL, PAL_VEIL, 0, 0, 0));
    for (int l = 0; l < 4; l++) rs_bg_enable(l, l != RS_BG2);
    rs_bg_window(RS_BG2, RS_WIN1 | RS_WIN2);
}

/* the world's palettes, tinted by the hour */
static rs_color tinted(rs_color c, int r, int g, int b)
{
    return (rs_color)RS_RGB((c & 31) * r >> 8, (c >> 5 & 31) * g >> 8, (c >> 10 & 31) * b >> 8);
}
static void tint(int force)
{
    static const uint8_t slot[4] = {3, 4, 6, 7};
    int m = G.sv.clock, k = 0, r = 256, g = 256, b = 256;       /* k: 0 day, 1..8 the dusk growing */
    if (G.scene == SC_TITLE) m = 12 * 60;
    if (!G.zone) {
        if (m >= H_DUSK * 60 - 40 && m < H_NIGHT * 60) k = 1 + (m - H_DUSK * 60 + 40) * 7 / 160;
        else if (m >= H_NIGHT * 60 || m < H_MORNING * 60) k = 9;
        else if (m < H_MORNING * 60 + 60) k = 10;
    }
    if (k > 8 && k < 10) { r = 210; g = 220; b = 256; }
    else if (k == 10) { r = 256; g = 236; b = 216; }
    else if (k) { r = 256 - k * 3; g = 256 - k * 9; b = 256 - k * 10; }
    k += G.zone * 20 + G.sv.area * 40;
    if (k == shown_tint && !force) return;
    shown_tint = (int16_t)k;
    for (int i = 0; i < 16; i++) {
        rs_pal_set(RS_PAL_BG(PAL_GROUND) + i, tinted(AREA->gpal[i], r, g, b));
        for (int p = 0; p < 4; p++) rs_pal_set(RS_PAL_BG(slot[p]) + i, tinted(AREA->opal[p][i], r, g, b));
        int R = (r + 256) / 2, Gr = (g + 256) / 2, B = (b + 256) / 2;
        rs_pal_set(RS_PAL_OBJ(0) + i, tinted(pal_hero[i], R, Gr, B));
        rs_pal_set(RS_PAL_OBJ(1) + i, tinted(AREA->ppl_pal[0][i], R, Gr, B));
        rs_pal_set(RS_PAL_OBJ(2) + i, tinted(AREA->ppl_pal[1][i], R, Gr, B));
        rs_pal_set(RS_PAL_OBJ(4) + i, tinted(pal_field[i], R, Gr, B));
    }
    rs_backdrop(G.zone ? RS_RGB8(44, 34, 40) : tinted(RS_RGB8(48, 96, 60), r, g, b));
}

/* the last picture of a chapter: 176 x 96, once, in a hole of the paper */
static int scene_x(void) { return (V.cx - 88) & ~7; }
static int scene_y(void) { return V.tall ? 88 : 24; }

/* what belongs to an area: its ground, its objects, its people; the insects in the field */
static void area_load(void)
{
    const wd_area *a = AREA;
    if (G.tiles_area == G.sv.area + 1) return;
    G.tiles_area = (int16_t)(G.sv.area + 1);
    rs_tiles_load(VR_OBJS, a->otiles, a->otiles_n);
    if (G.ppl_area == G.tiles_area) return;
    G.ppl_area = G.tiles_area;
    rs_tiles_load(VR_GROUND, a->gtiles, a->gtiles_n);
    rs_tiles_load(VR_OBJ + PPL_TILE, a->ppl_tiles, a->who_n * 42);
    G.map_x = -999;
    tint(1);
}
void field_load(int area)
{
    const wd_area *a = &wd_areas[area];
    if (G.field_area == area + 1) return;
    G.field_area = (int16_t)(area + 1);
    for (int k = 0; k < a->sp_n; k++) rs_tiles_load(VR_OBJ + FIELD_TILE + k * 16, in_field[a->sp0 + k], 16);
}
void spr_field(int code, int x, int y, int prio, int flags)
{
    int s = code >> 2, slot = -1;
    if (x <= -16 || x >= rs_screen_width() || y <= -16 || y >= rs_screen_height()) return;
    if (G.field_area) {
        const wd_area *a = &wd_areas[G.field_area - 1];
        if (s >= a->sp0 && s < a->sp0 + a->sp_n) slot = s - a->sp0;
    }
    for (int k = 0; k < 3 && slot < 0; k++) if (G.guest[k] == s + 1) slot = 15 + k;
    if (slot < 0) {                                     /* a guest from elsewhere: a friend in a show */
        slot = 15 + G.guest_next;
        G.guest[G.guest_next] = (int16_t)(s + 1);
        G.guest_next = (int16_t)((G.guest_next + 1) % 3);
        rs_tiles_load(VR_OBJ + FIELD_TILE + slot * 16, in_field[s], 16);
    }
    rs_spr(x, y, FIELD_TILE + slot * 16 + (code & 3) * 4, 16, 16, 4, prio, flags);
}

/* the picture behind: -1 the world, BD_*, 100 the stump */
void pic_set(int pic)
{
    if (pic == G.pic && pic == shown_pic) return;
    G.pic = shown_pic = (int16_t)pic;
    if (pic < 0) {
        G.tiles_area = 0;                               /* the picture stood in the objects' place */
        rs_bg_setup(RS_BG3, map_w(), 64, VR_OBJS);
        rs_bg_setup(RS_BG4, map_w(), 64, VR_GROUND);
        rs_bg_enable(RS_BG3, 1);
        G.map_x = -999;
        tint(1);
        return;
    }
    int mw = map_w();
    rs_bg_setup(RS_BG4, mw, 64, VR_PIC);
    rs_bg_scroll(RS_BG4, 0, 0);
    if (pic < BD_COUNT) {
        const bd_def *d = &bd[pic];
        rs_tiles_load(VR_PIC, d->tiles, d->n);
        rs_pal_load(RS_PAL_BG(PAL_GROUND), d->pal, 16);
        int once = pic >= BD_SCENE_WOOD, x0 = once ? scene_x() / 8 : 0, y0 = once ? scene_y() / 8 : 0;
        for (int y = 0; y < 64; y++)
            for (int x = 0; x < mw; x++) {
                int i = x - x0, j = y - y0, in = !once || (i >= 0 && j >= 0 && i < d->w && j < d->h);
                rs_bg_put(RS_BG4, x, y, in ? d->map[(j % d->h) * d->w + i % d->w] : 0);
            }
        rs_bg_enable(RS_BG3, 0);
        return;
    }
    rs_tiles_load(VR_PIC, ar_tiles, AR_TILES_N);
    for (int i = 0; i < 16; i++)                        /* a show at night: the grass is dark, the stump in the lantern's light */
        rs_pal_set(RS_PAL_BG(PAL_GROUND) + i, is_night() ? tinted(ar_pal[i], 150, 170, 236) : ar_pal[i]);
    for (int y = 0; y < 64; y++)
        for (int x = 0; x < mw; x++) rs_bg_put(RS_BG4, x, y, ar_ground[(y & 7) * 8 + (x & 7)]);
    rs_bg_setup(RS_BG3, mw, 64, VR_PIC);
    rs_bg_enable(RS_BG3, 1);
    rs_bg_fill(RS_BG3, 0);
    for (int y = 0; y < 28; y++)
        for (int x = 0; x < 28; x++) rs_bg_put(RS_BG3, x, y, ar_map[y * 28 + x]);
}

/* ---- the world's maps: only what comes into sight is written ---- */
static int cell_at(int cx, int cy)                      /* -1: nothing there */
{
    if (G.zone) return cx < 0 || cx >= AREA->zones[1].w || cy < AREA->zones[1].y || cy >= AREA->zones[1].y + AREA->zones[1].h ? -1 : cy * AREA->w + cx;
    if (cx < 0) cx &= 1;
    if (cx >= AREA->w) cx = AREA->w - 2 + (cx & 1);
    if (cy < 0) cy &= 1;
    if (cy >= AREA->zones[0].h) cy = AREA->zones[0].h - 2 + (cy & 1);
    return cy * AREA->w + cx;
}
static void put_tile(int tx, int ty)
{
    int c = cell_at(tx >> 1, ty >> 1), q = (ty & 1) * 2 + (tx & 1), mw = rs_bg_map_w(RS_BG3);
    int o = c < 0 ? 0 : AREA->objs[c];
    if (c >= 0 && (AREA->solid[c] & 2)) { const wd_swap *s = cell_swap(c); if (s) o = s->objs; }
    if (G.stone_t && G.stone_t < 62 && c >= 0 && AREA->lift_w && c == AREA->plants[G.stone_i].y * AREA->w + AREA->plants[G.stone_i].x) {
        int k = 0;                                      /* turned over: its own picture */
        for (int p = 0; p < AREA->plants[G.stone_i].kind; p++) k += lift_kind(p);
        o = AREA->lift[k];
    }
    rs_bg_put(RS_BG4, tx & (mw - 1), ty & 63, c < 0 ? 0 : AREA->gmeta[AREA->ground[c]][q]);
    rs_bg_put(RS_BG3, tx & (mw - 1), ty & 63, AREA->ometa[o][q]);
}
static void maps_follow(void)
{
    int nx = rs_screen_width() / 8 + 2, ny = rs_screen_height() / 8 + 2, tx = G.cam_x >> 3, ty = G.cam_y >> 3;
    int dx = tx - G.map_x, dy = ty - G.map_y;
    if (dx || dy) {
        if (G.map_x == -999 || dx > 4 || dx < -4 || dy > 4 || dy < -4) {
            for (int y = 0; y < ny; y++) for (int x = 0; x < nx; x++) put_tile(tx + x, ty + y);
        } else {
            for (int k = 0; k < (dx < 0 ? -dx : dx); k++)
                for (int y = 0; y < ny; y++) put_tile(dx > 0 ? tx + nx - 1 - k : tx + k, ty + y);
            for (int k = 0; k < (dy < 0 ? -dy : dy); k++)
                for (int x = 0; x < nx; x++) put_tile(tx + x, dy > 0 ? ty + ny - 1 - k : ty + k);
        }
        G.map_x = (int16_t)tx;
        G.map_y = (int16_t)ty;
    }
    rs_bg_scroll(RS_BG3, G.cam_x, G.cam_y);
    rs_bg_scroll(RS_BG4, G.cam_x, G.cam_y);
}

static int clamp_cam(int want, int z0, int z1, int seen)        /* the first seen px of a zone's axis */
{
    if (z1 - z0 <= seen) return z0 - (seen - (z1 - z0)) / 2;
    return want < z0 ? z0 : want > z1 - seen ? z1 - seen : want;
}
static void camera(void)
{
    int hx = G.hx >> 8, hy = (G.hy >> 8) - 10;
    const wd_zone *z = &AREA->zones[G.zone];
    if (G.scene == SC_TITLE) {
        int m = G.sv.area == AREA_MEADOW;
        hx = AREA->title_x * 16 + (m ? 0 : 8) + hu_bob(G.t, 1600, V.tall ? 24 : 60);
        hy = AREA->title_y * 16 + (!m ? 0 : V.tall ? 10 : -48);
    }
    int zy0 = z->y * 16, zh = z->h * 16;
    G.cam_x = (int16_t)(clamp_cam(hx - V.w / 2, z->x * 16, (z->x + z->w) * 16, V.w) - V.x0);
    G.cam_y = (int16_t)clamp_cam(hy - V.h / 2, zy0, zy0 + zh, V.h);
}

/* the lights in the night: Tansy's lantern and the nearest lamp */
static void lights(void)
{
    int title = G.scene == SC_TITLE, on = title || (!G.zone && hour_bit() == HR_NIGHT && G.pic < 0);
    if (on != veil_on) {
        veil_on = (uint8_t)on;
        rs_bg_enable(RS_BG2, on);
        rs_math(on ? RS_MATH_ADD | RS_MATH_HALF : RS_MATH_OFF, on ? RS_MATH_BG2 : 0, 0);
    }
    if (!on) return;
    rs_pal_set(RS_PAL_BG(PAL_VEIL) + 15, title ? RS_RGB(2, 7, 6) : VEIL);
    if (title) {                                        /* a shade under the title's lines, nothing else */
        int y0 = ht_narrow() ? ht_pin_dy(HT_PIN_TITLE) + 21 * 8 - 6 : 160, y1 = ht_narrow() ? y0 + 11 * 8 : 240;
        for (int l = 0; l < rs_screen_height(); l++) {
            int in = l >= y0 && l < y1 && !(l < y0 + 6 && (l & 1)) && !(l >= y1 - 6 && (l & 1));
            win_l[0][l] = win_l[1][l] = win_r[1][l] = 0;
            win_r[0][l] = (int16_t)(in ? 0 : rs_screen_width());
        }
        return;
    }
    int cx[2], cy[2], r[2] = {LANTERN_R + hu_bob(G.t, 90, 1), 0}, bd = 1 << 30;
    cx[0] = (G.hx >> 8) - G.cam_x;
    cy[0] = (G.hy >> 8) - 10 - G.cam_y;
    cx[1] = cy[1] = -400;
    for (int i = 0; i < AREA->lamps_n; i++) {
        if (AREA->lamps[i].flag && (G.sv.tale[G.sv.area] >> (AREA->lamps[i].flag - 1) & 1)) continue;      /* put out */
        int x = AREA->lamps[i].x - G.cam_x, y = AREA->lamps[i].y - G.cam_y, dx = x - cx[0], dy = y - cy[0], d = dx * dx + dy * dy;
        if (d < bd) { bd = d; cx[1] = x; cy[1] = y; r[1] = G.sv.area == AREA_TOWN ? LAMP_R * 2 : LAMP_R; }
    }
    for (int w = 0; w < 2; w++) {
        int rr = r[w] * r[w], half = 0;
        for (int l = 0; l < rs_screen_height(); l++) win_l[w][l] = win_r[w][l] = -1;
        for (int d = r[w]; d >= 0; d--) {
            while ((half + 1) * (half + 1) + d * d <= rr) half++;
            int h = half - ((d & 1) ? 3 : 0);           /* a soft rim: every other line shorter */
            if (h <= 0) continue;
            for (int s = -1; s <= 1; s += 2) {
                int l = cy[w] + s * d;
                if (l >= 0 && l < rs_screen_height()) { win_l[w][l] = (int16_t)(cx[w] - h); win_r[w][l] = (int16_t)(cx[w] + h); }
            }
        }
    }
}

/* ---- sprites ---- */
void spr_pal(int id, int x, int y, int prio, int flags, int pal)
{
    const gm_sprite_def *d = &gm_spr[id];
    if (x <= -(int)d->w || x >= rs_screen_width() || y <= -(int)d->h || y >= rs_screen_height()) return;
    rs_spr(x, y, d->tile, d->w, d->h, pal, prio, flags);
}
void spr(int id, int x, int y, int prio, int flags) { spr_pal(id, x, y, prio, flags, gm_spr[id].pal); }

static int dyn_tile(int slot) { return DYN_OBJ_TILE + slot * 192; }
void big_load(int slot, int s)
{
    int16_t *k = slot ? &G.vram_b : &G.vram_a;
    if (*k == 100 + s) return;
    *k = (int16_t)(100 + s);
    for (int f = 0; f < 3; f++) rs_tiles_load(VR_OBJ + dyn_tile(slot) + f * 64, in_big[s][f], 64);
    rs_pal_load(RS_PAL_OBJ(6 + slot), in_pal[s], 16);
}
void mid_load(int s)
{
    if (G.vram_a == 200 + s) return;
    G.vram_a = (int16_t)(200 + s);
    for (int f = 0; f < 2; f++) rs_tiles_load(VR_OBJ + dyn_tile(0) + f * 16, in_mid[s][f], 16);
    rs_pal_load(RS_PAL_OBJ(6), in_pal[s], 16);
}
void stage_load(int jar)
{
    if (G.vram_b == 300 + jar) return;
    G.vram_b = (int16_t)(300 + jar);
    for (int f = 0; f < 3; f++) rs_tiles_load(VR_OBJ + dyn_tile(1) + f * 16, in_stage[jar][f], 16);
    rs_pal_load(RS_PAL_OBJ(7), in_pal[rear_sp[jar]], 16);
}
void portrait_load(int who)
{
    if (G.vram_b == 400 + who) return;
    G.vram_b = (int16_t)(400 + who);
    rs_tiles_load(VR_OBJ + dyn_tile(1), pt_tiles[who], 36);
    rs_pal_load(RS_PAL_OBJ(7), pt_pal[who], 16);
}
void dyn(int slot, int off, int x, int y, int w, int h, int prio, int flags)
{
    if (x <= -w || x >= rs_screen_width() || y <= -h || y >= rs_screen_height()) return;
    rs_spr(x, y, dyn_tile(slot) + off, w, h, 6 + slot, prio, flags);
}
void nerve_pips(int x, int y, int n, int max, int blink)
{
    for (int i = 0; i < max; i++) spr(SPR_NERVE + (i < n ? blink ? 1 : 0 : 2), x + i * 9, y, 3, 0);
}
void warm_pips(int x, int y, int n, int max)
{
    for (int i = 0; i < max; i++) spr(SPR_WARM + (i < n ? 0 : 1), x + i * 9, y, 3, 0);
}
void heart_pips(int x, int y, int half)
{
    for (int i = 0; i < SH_HEARTS; i++) {
        if (half == i * 2 + 1) spr(SPR_SKY_HALFHEART, x + i * 10, y, 3, 0);
        else spr(SPR_HEART + (half >= i * 2 + 2 ? 0 : 1), x + i * 10, y, 3, 0);
    }
}

/* ---- the paper over the world: a line of talk, the goal, a toast ---- */
int talk_asks(void)
{
    return tk_first[G.talk] + G.line + 1 == tk_first[G.talk + 1] &&
           (G.after == AF_SHOW || G.after == AF_SLEEP || G.after == AF_TOUR || (G.after == AF_QUIZ && quiz_ready()));
}
static int quiz_y;                                      /* where the names stand */
static void talk_render(void)
{
    const tk_line *l = &tk_lines[tk_first[G.talk] + G.line];
    int ask = talk_asks(), quiz = ask && G.after == AF_QUIZ;
    int face = l->who < WHO_NOBODY, w = V.uw, tw = w - 20, h, y;
    const char *s = ui_fmt(l->text, G.number);
    int n = ui_lines(tw, s);
    h = (n * PITCH + 20 + 7) & ~7;
    if (n < 3) h = (3 * PITCH + 20 + 7) & ~7;
    y = (V.h - h - (V.tall ? 24 : 4)) & ~7;
    if (ask) y -= !quiz ? 32 : V.tall ? 136 : 64;
    ui_nine(UT_BOX_TL, V.ux0, y, w, h);
    ui_wrap(V.ux0 + 10, y + 11, tw, s, UC_INK, PITCH);
    if (quiz) {                                         /* three names, and a way out */
        const st_rule *r = quiz_rule();
        int bw = V.tall ? w : (w / 2) & ~7, x0 = V.ux0;
        quiz_y = y + h + (V.tall ? 0 : 0);
        for (int i = 0; i < 4; i++) {
            int bx = V.tall ? x0 : x0 + (i & 1) * bw, by = quiz_y + (V.tall ? i : i / 2) * 32;
            ui_button(bx, by, bw, 32, 5, i == 3 ? wd[W_QUIZ_OFF] : sp[r->quiz[quiz_at(i)]].name, 1 + i);
        }
    } else if (ask) {
        int bw = (w / 2 - 4) & ~7;
        ui_button(V.ux0, y + h + 4 - ((y + h + 4) & 7), bw, 32, 3, wd[W_YES], 1);
        ui_button(V.ux1 - bw, y + h + 4 - ((y + h + 4) & 7), bw, 32, 5, wd[W_NO], 0);
    }
    G.want = (int16_t)(face ? y : -1);                  /* where the portrait stands */
}
static void world_render(void)
{
    int y = 8;
    if (G.goal_t && G.scene == SC_WORLD) {
        const char *s = ui_fmt(wd[goal_word()], goal_number());
        int w = (ui_width(s) + 16 + 7) & ~7, x, room = V.tall ? V.uw - 48 : V.uw - 48;     /* clear of the corners */
        if (w > room) w = room & ~7;
        x = (V.cx - w / 2) & ~7;
        int n = ui_lines(w - 14, s), h = (n * PITCH + 12 + 7) & ~7;
        ui_nine(UT_CARD_TL, x, y, w, h);
        ui_wrap(x + 8, y + (h - n * PITCH) / 2 + 1, w - 14, s, UC_INK, PITCH);
        y += h + 8;
    }
    if (G.toast_t && G.scene == SC_WORLD) {
        const char *s = wd[G.toast];
        int w = (ui_width(s) + 16 + 7) & ~7;
        if (w > V.uw - 48) w = (V.uw - 48) & ~7;
        int x = (V.cx - w / 2) & ~7, n = ui_lines(w - 14, s), h = (n * PITCH + 12 + 7) & ~7;
        ui_nine(UT_CARD_TL, x, y, w, h);
        ui_wrap(x + 8, y + (h - n * PITCH) / 2 + 1, w - 14, s, UC_B2, PITCH);
    }
    if (G.scene == SC_WORLD && G.sv.step == ST_HELLO && G.sv.walked < 40) {
        const char *s = wd[G.pad_used ? W_WALK_PAD : W_WALK_TOUCH];
        int w = (ui_width(s) + 16 + 7) & ~7, x = (V.cx - w / 2) & ~7, yy = (V.h * 5 / 8) & ~7;
        ui_nine(UT_CARD_TL, x, yy, w, 24);
        ui_textc(x + w / 2, yy + 8, s, UC_INK);
    }
}
static void start_render(void)
{
    int w = V.uw < 224 ? V.uw : 224, x = (V.cx - w / 2) & ~7, y = (V.h / 2 - 72) & ~7;
    ui_nine(UT_CARD_TL, x, y, w, 144);
    if (G.sub) {
        ui_wrap(x + 12, y + 20, w - 24, wd[W_SURE], UC_INK, PITCH);
        ui_button(x + 16, y + 56, w - 32, 32, 3, wd[W_NO], 3);
        ui_button(x + 16, y + 96, w - 32, 32, 5, wd[W_YES], 4);
        return;
    }
    char b[40];
    snprintf(b, sizeof b, "%s: %d / %d", wd[W_PAGES], pages(), SP_COUNT);
    ui_textc(x + w / 2, y + 24, b, UC_INK);
    ui_button(x + 16, y + 48, w - 32, 32, 3, wd[W_CONTINUE], 1);
    ui_button(x + 16, y + 96, w - 32, 32, 5, wd[W_NEW_GAME], 2);
}
static void end_render(void)
{
    int w = V.uw, x = V.ux0, y = (V.h / 2 - 80) & ~7, end = G.chapter == AREA_COUNT;
    static const uint8_t head[5] = {W_CHAPTER_MEADOW, W_CHAPTER_WOOD, W_CHAPTER_STREAM, W_CHAPTER_HEATH, W_CHAPTER_TOWN};
    const char *t = wd[end ? W_THE_END : head[G.chapter]];
    if (G.chapter) {                                    /* a page with a picture in it */
        ui_fill(0, 0, rs_screen_width(), V.h, UC_PAPER);
        ui_fill(scene_x() - 3, scene_y() - 3, 182, 102, UC_INK2);
        ui_fill(scene_x(), scene_y(), 176, 96, 0);
        y = scene_y() + 104;
    } else ui_nine(UT_CARD_TL, x, y, w, 160);
    if (ui_width(t) * 2 <= w - 16) ui_text2(x + w / 2, y + 16, t, UC_G2);
    else ui_textc(x + w / 2, y + 20, t, UC_G2);
    if (!end) {
        ui_textc(x + w / 2, y + 48, wd[G.chapter == AREA_TOWN ? W_CHAPTER_STARS : W_CHAPTER_GO], UC_INK);
        return;
    }
    ui_textc(x + w / 2, y + 44, wd[W_END_1], UC_INK2);
    ui_textc(x + w / 2, y + 62, wd[W_END_2], UC_INK);
    ui_textc(x + w / 2, y + 78, wd[W_END_3], UC_INK);
}

/* ---- the title: the house kit's logo and lines over the meadow ---- */
static void title_draw(void)
{
    int first = !title_up;
    if (first) {
        rs_bg_fill(RS_BG1, 0);
        hu_clear();
        title_up = 1;
    }
    rs_bg_scroll(RS_BG1, -hu_ui_x(), 0);
    ht_pin(HT_PIN_TITLE);
    if (!ht_narrow()) {
        if (first) hu_logo("WINGCASE", title_ramps, 2, 2, 0);
        hu_title_draw((int)G.t, 0);
        hu_title_sprites((int)G.t, NULL, NULL);
        return;
    }
    ht_title tc = {wd[W_VERB], 1, HT_ROW_SLOTS, 0, NULL, 1};
    ht_title_out o;
    if (first) ht_logo("WINGCASE", title_ramps, 2, HT_ROW_LOGO, 0);
    ht_title_draw(&tc, (int)G.t, 0, &o);
    ht_title_sprites(&tc, &o, (int)G.t, NULL, NULL);
}

static void hud(void)
{
    int b = hour_bit();
    if (G.scene == SC_WORLD) {
        int glow = G.note && (G.t / 24 & 1);
        spr(SPR_BTN_BOOK, V.x0 + 8, V.h - 34 - glow, 3, 0);
        if (glow) spr(SPR_SPARKLE + ((G.t / 8) & 1), V.x0 + 28, V.h - 38, 3, 0);
        if (G.sv.step == ST_HELLO && G.sv.walked < 40 && G.pad_used) hu_glyph(HU_BTN_DPAD, V.cx - 40 - hu_ui_x(), ((V.h * 5 / 8) & ~7) + 4, (G.t / 16) & 1, 3);
        if (G.sv.step == ST_HELLO && G.sv.walked < 40 && !G.pad_used && !I.down) {      /* a hand drags: that is how one walks */
            int k = G.t % 90 < 50 ? G.t % 90 : 50;
            spr(SPR_FINGER, V.cx - 6 + 14 * k / 50, ((V.h * 5 / 8) & ~7) + 54 - 24 * k / 50, 3, 0);
        }
        if (G.pad_used) hu_glyph(HU_BTN_X, V.x0 + 34 - hu_ui_x(), V.h - 30, 0, 3);
        if (G.tg.kind && !G.stone_t) {
            if (G.pad_used) hu_glyph(HU_BTN_A, V.x1 - 26 - hu_ui_x(), V.h - 30, (G.t / 16) & 1, 3);
            else spr(SPR_BTN_HAND + (G.tg.kind == TG_NPC || G.tg.kind == TG_THING ? 1 : 0), V.x1 - 32, V.h - 34 + hu_bob(G.t, 30, 1), 3, 0);
        }
    }
    if (!G.zone) spr(b == HR_NIGHT ? SPR_MOON : b == HR_DUSK ? SPR_DUSK : SPR_SUN, V.x0 + 7, 38, 3, 0);
}

void draw_frame(void)
{
    int s = G.scene, page = s == SC_END && G.chapter, over = s == SC_WORLD || s == SC_TALK || s == SC_TITLE || s == SC_START || (s == SC_END && !page);
    view_update();
    if (s != shown_scene) { G.dirty = 1; shown_scene = (int16_t)s; }
    if (over) {
        pic_set(-1);
        area_load();
        field_load(G.sv.area);
        camera();
        maps_follow();
        tint(0);
    } else if (page) pic_set(BD_SCENE_WOOD + G.chapter - 1);
    lights();
    if (G.pad_used && G.cursor != shown_cursor) G.dirty = 1;       /* the frame round the chosen button */
    shown_cursor = G.cursor;
    if (s != SC_TITLE) {
        if (title_up) { title_up = 0; ht_pin(HT_PIN_OFF); G.dirty = 1; }
        rs_bg_scroll(RS_BG1, 0, 0);
        if (G.dirty) {
            G.dirty = 0;
            ui_begin();
            if (s == SC_WORLD) world_render();
            else if (s == SC_TALK) talk_render();
            else if (s == SC_START) start_render();
            else if (s == SC_END) end_render();
            else if (s == SC_SHOW) stump_render();
            else if (s == SC_CATCH) catch_render();
            else book_render();
            ui_end();
        }
    }
    rs_oam_clear();
    if (s == SC_TITLE) { title_draw(); world_draw(); }
    else {
        ui_cursor();
        if (over) {
            if (s != SC_END && s != SC_START) hud();
            if (s == SC_TALK && G.line_t > 20 && !talk_asks()) spr(SPR_GOAL, V.x1 - 20, ((V.h - (V.tall ? 24 : 4)) & ~7) - 13 + bob(G.t, 40, 1), 3, RS_SPR_VFLIP);     /* go on */
            if (s == SC_TALK && G.want >= 0) {
                int who = tk_lines[tk_first[G.talk] + G.line].who;
                portrait_load(who);
                dyn(1, 0, V.ux0 + 8, G.want - 44 + (G.line_t < 6 ? 6 - G.line_t : 0), 48, 48, 3, 0);
            }
            if (s == SC_TALK && talk_asks() && G.after == AF_QUIZ) {      /* the three, beside their names */
                const st_rule *r = quiz_rule();
                int bw = (V.uw / 2) & ~7;
                for (int i = 0; i < 3; i++)
                    spr_field(r->quiz[quiz_at(i)] * 4 + (G.t / 24 & 1), V.tall ? V.ux0 + 8 : V.ux0 + (i & 1) * bw + 4, quiz_y + (V.tall ? i : i / 2) * 32 + 8, 3, 0);
            }
            world_draw();
        } else if (page) {
            if (G.t > 90) spr(SPR_TICK, V.x1 - 28, V.h - 28 + bob(G.t, 30, 1), 3, 0);
        } else if (s == SC_CATCH) catch_draw();
        else if (s == SC_SHOW) stump_draw();
        else book_draw();
    }
    int lv = G.fade ? 15 - (G.fade > 15 ? 15 : G.fade) : 15;
    rs_brightness(lv);
}

void draw_init(void)
{
    rs_screen_origin(0);
    rs_screen_origin_v(0);
    hu_config hc = hu_defaults();
    hc.obj_tile = KIT_OBJ_TILE;
    hc.obj_vram = VR_OBJ;
    hc.obj_pal = 3;
    hc.box_glyphs = "";
    hu_init(&hc);
    uint8_t solid[32];
    memset(solid, 0xff, sizeof solid);
    rs_tiles_load(VR_UI + VR_VEIL, solid, 1);
    rs_obj_base(VR_OBJ);
    rs_tiles_load(VR_OBJ, gm_obj_tiles, GM_OBJ_TILES_N);
    rs_pal_load(RS_PAL_BG(PAL_UI), ui_pal, 16);
    rs_pal_load(RS_PAL_BG(1) - 16 + 0, hu_ui_palette, 16);
    rs_pal_load(RS_PAL_OBJ(5), pal_props, 16);
    layers();
    G.pic = shown_pic = -2;
    shown_scene = shown_tint = -1;
    pic_set(-1);
    rs_raster(raster, NULL);
}

void draw_state_loaded(void)
{
    int shape = ht_shape_reset(), pic = G.pic;
    if (!shape && rs_bg_map_w(RS_BG1) == map_w()) return;
    view_update();
    layers();
    veil_on = 0;
    rs_bg_enable(RS_BG2, 0);
    rs_math(RS_MATH_OFF, 0, 0);
    shown_pic = -2;
    pic_set(pic);
    title_up = 0;
    G.dirty = 1;
}

#define S(v) rs_state_var("draw." #v, &(v), sizeof(v))
void draw_state(void)
{
    S(win_l); S(win_r); S(shown_scene); S(shown_tint); S(shown_pic); S(title_up); S(shown_cursor); S(quiz_y); S(veil_on); S(V);
    RS_STATE_RASTER(raster);
}
#undef S
