/*
 * Toucan Tempo: video. A clearing in the jungle (DESIGN.md "Screen and layers"):
 *   BG1 the UI (the house kit) and the track, BG2 the leaves at the screen's top (they sway with the beat), BG3 the trunks,
 *   the bushes and the ground, the backdrop the sky's gradient; the evening falls as the song speeds up;
 *   sprites: the toucans (OBJ 0; players 2-4 OBJ 1, 4, 5), the jaguar (OBJ 2), the band (OBJ 6), the props (OBJ 7), the kit's.
 * Everything that shows the rhythm is placed from the song's time (world.now), never from a count of frames.
 * Widescreen: the 320-px stage is centred, the band stands further out. A phone held upright: a zoomed screen of 440 lines,
 * the track higher, longer trunks above, more ground below.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/toucantempo/LICENSE.
 */
#include "game.h"
#include "assets.h"
#include "house_ui.h"
#define HT_PIN_SLIDES 1          /* the panel slides in once and whole on an upright phone */
#include "house_tall.h"
#include <string.h>

/* the title logo: one 3-shade ramp per word (light, mid, dark) */
static const rs_color title_ramps[2][3] = {
    {RS_RGB8(255, 240, 150), RS_RGB8(255, 184, 60), RS_RGB8(226, 96, 44)},
    {RS_RGB8(226, 250, 255), RS_RGB8(110, 206, 240), RS_RGB8(42, 122, 206)}};
/* the sky at each step of the song (light_at): the top of the 4:3 screen, the horizon; what is left of the clearing's colours,
 * of 256 (r, g, b). 0 .. 6: the day ends, a step a tier; 6 .. 7 the dawn, 8 broad day, 9 the sunset, 10 the night again */
#define SKIES 11
static const uint8_t SKY_TOP[SKIES][3] = {{86, 176, 222}, {104, 172, 214}, {150, 146, 196}, {132, 92, 164}, {70, 58, 128}, {34, 38, 92}, {22, 28, 72},
                                          {120, 140, 214}, {72, 170, 232}, {150, 84, 158}, {22, 28, 72}};
static const uint8_t SKY_LOW[SKIES][3] = {{206, 238, 214}, {244, 232, 180}, {255, 206, 140}, {250, 146, 116}, {186, 98, 140}, {92, 86, 160}, {64, 74, 142},
                                          {255, 190, 170}, {226, 246, 226}, {255, 140, 84}, {64, 74, 142}};
static const uint8_t LIGHT[SKIES][3] = {{255, 255, 255}, {255, 252, 236}, {255, 236, 210}, {236, 202, 206}, {186, 170, 206}, {146, 146, 200}, {126, 132, 188},
                                        {244, 214, 220}, {255, 255, 255}, {250, 204, 186}, {126, 132, 188}};
#define HORIZON_Y   150

#define HERO_Y      174         /* the toucan's cell, on the stage */
#define STUMP_Y     128
#define BRANCH_Y    114
#define ABOVE       144         /* a phone held upright: the lines above the 240 of the stage (a multiple of 8) */
#define TRUNK_ROW   5           /* the trunks' rows of the map (tools/make_art.py) that repeat upwards */
#define MAP_ROWS    37

static int shown_state = -1, shown_best = -1;
static uint8_t sky_c[2][3];     /* the gradient's ends now, set by draw_frame for the raster */

static int tall(void) { return rs_screen_height() > RS_SCREEN_H; }

/* the track, stage pixels: its panel's first cell and rows, the first step's x, a 16th's width; the run-up is left of it */
typedef struct track { int cx, cy, cw, x0, step; } track;
#define TRACK_ROWS  6
static track track_at(void)
{
    if (tall()) return (track){9, (rs_screen_top() + 96) >> 3, 22, 128, 8};
    return (track){2, 5, 36, 128, 12};
}

static void raster(int line, void *user)
{
    (void)user;
    if (ht_narrow() && shown_state == ST_OVER) rs_bg_enable(RS_BG1, ht_pin_line(HT_PIN_PANEL, line));   /* (the panel slides in: once, not twice) */
    int k = line < 0 ? 0 : line < HORIZON_Y ? line * 256 / HORIZON_Y : 256, c[3];
    for (int i = 0; i < 3; i++) {
        c[i] = (sky_c[0][i] * (256 - k) + sky_c[1][i] * k) / 256;
        if (line < 0) c[i] = c[i] * (512 + line) / 512;                 /* a phone's top: a little darker */
        c[i] += (line & 4) ? (i == 1 ? 2 : 4) : 0;                      /* the house dither step: no RGB555 bands */
        if (c[i] > 255) c[i] = 255;
    }
    rs_pal_set(0, RS_RGB8(c[0], c[1], c[2]));
}

/* The maps: 64 tiles wide, 128 on a screen wider than 512 columns; a tall screen's are 64 rows high (a line is stage
 * y & 511), its trunks' rows repeated up to its top. */
static int map_w(void) { return rs_screen_width() > 512 ? 128 : 64; }

static void maps_setup(void)
{
    int mw = map_w(), mh = tall() ? 64 : 32, top = rs_screen_top();
    rs_bg_setup(RS_BG1, mw, 64, VR_BG1);                /* (64 rows: the panels slide in from under the screen) */
    rs_bg_setup(RS_BG2, mw, mh, VR_BG2);
    rs_bg_setup(RS_BG3, mw, mh, VR_BG3);
    for (int y = 0; y < mh; y++)
        for (int x = 0; x < mw; x++) {
            int row = y < MAP_ROWS ? y : TRUNK_ROW + (y & 7);
            rs_bg_put(RS_BG3, x, y, gm_stage_map[row * 64 + (x & 63)]);
        }
    for (int r = 0; r < 5; r++)
        for (int x = 0; x < mw; x++) rs_bg_put(RS_BG2, x, ((top >> 3) + r) & (mh - 1), gm_canopy_map[r * 16 + (x & 15)]);
    for (int l = 0; l < 3; l++) rs_bg_enable(l, 1);
}

void draw_init(void)
{
    rs_screen_origin(rs_screen_margin());               /* widescreen: the 320-px stage centred */
    if (tall()) {
        int extra = rs_screen_height() - RS_SCREEN_H;   /* a shorter phone: fewer lines, the stage keeps its place */
        rs_screen_origin_v((extra * ABOVE / (ZOOM_H - RS_SCREEN_H) + 7) & ~7);      /* (up: never a line under the ground's last) */
    }
    hu_config hc = hu_defaults();       /* BG1 at VRAM 0, the kit at 0 on palette 0, the logo at 320 on palette 5 */
    hc.obj_tile = KIT_OBJ_TILE;         /* the kit sprites after the game's */
    hc.obj_vram = VR_OBJ;
    hc.obj_pal = 3;
    hu_init(&hc);
    rs_tiles_load(VR_BG1 + TRACK_TILE, gm_track_tiles, TRACK_TILES);
    rs_tiles_load(VR_BG2, gm_bg2_tiles, gm_bg2_tile_count);
    rs_tiles_load(VR_BG3, gm_bg3_tiles, gm_bg3_tile_count);
    rs_pal_load(RS_PAL_BG(PAL_TRACK), gm_track_pal, 16);
    maps_setup();
    rs_obj_base(VR_OBJ);
    rs_tiles_load(VR_OBJ, gm_obj_tiles, gm_obj_tile_count);
    rs_pal_load(RS_PAL_OBJ(0), gm_obj_pals, 48);        /* (the kit loaded OBJ 3) */
    rs_pal_load(RS_PAL_OBJ(4), gm_obj_pals + 64, 64);
    rs_raster(raster, NULL);
}

/* the hour: the sky and the clearing's colours at `at`, Q8 steps of the tables */
static void light_set(int at)
{
    int t = at >> 8, k = at & 255, l[3];
    if (t >= SKIES - 1) t = SKIES - 2, k = 256;
    for (int i = 0; i < 3; i++) {
        sky_c[0][i] = (uint8_t)((SKY_TOP[t][i] * (256 - k) + SKY_TOP[t + 1][i] * k) / 256);
        sky_c[1][i] = (uint8_t)((SKY_LOW[t][i] * (256 - k) + SKY_LOW[t + 1][i] * k) / 256);
        l[i] = (LIGHT[t][i] * (256 - k) + LIGHT[t + 1][i] * k) / 256;
    }
    for (int i = 0; i < 48; i++) {
        rs_color c = i < 32 ? gm_stage_pal[i] : gm_canopy_pal[i - 32];
        int r = (c & 31) * l[0] / 255, g = (c >> 5 & 31) * l[1] / 255, b = (c >> 10 & 31) * l[2] / 255;
        rs_pal_set((i < 32 ? RS_PAL_BG(1) : RS_PAL_BG(PAL_CANOPY) - 32) + i, (rs_color)(r | g << 5 | b << 10));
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

static int player_pal(int p) { return p ? hu_player_pal(p) : -1; }

/* +N (or xN), gold */
static void points(int n, int cx, int y, int times)
{
    int w = n > 9 ? 3 : 2, x = cx - w * 7 / 2;
    spr(SPR_NUM + (times ? 11 : 0), x, y, 3, -1, 0);
    if (n > 9) spr(SPR_NUM + 1 + n / 10 % 10, x += 7, y, 3, -1, 0);
    spr(SPR_NUM + 1 + n % 10, x + 7, y, 3, -1, 0);
}

/* the song's time: rows since the last beat (Q8, 0 .. 4 rows) */
static int beat_part(const world *w)
{
    int part = (int)((w->now - ROW) % (4 * ROW));       /* (below 0: the picture before the song, in the count after a pause) */
    return part < 0 ? part + 4 * ROW : part;
}
/* on the beat everybody dips */
static int dip(const world *w) { return !w->over_t && beat_part(w) < ROW + ROW / 2; }

/* the vines, where the eye is: green, burning while the next mistake of everybody who plays would be the end, and after it */
static void vines_light(const world *w)
{
    int brink = w->over_t > 0, in = 0, all = 1;
    for (int p = 0; p < w->players; p++)
        if (w->p[p].in) in++, all &= on_the_brink(w, p);
    brink |= in && all;
    rs_pal_set(RS_PAL_BG(PAL_TRACK) + 1, brink ? RS_RGB8(186, 62, 34) : gm_track_pal[1]);
    rs_pal_set(RS_PAL_BG(PAL_TRACK) + 2, brink ? RS_RGB8(255, 138, 48) : gm_track_pal[2]);
}

static int lane_y(const track *tr, int lane) { return tr->cy * 8 + (lane == HIGH ? 18 : 34); }

/* The time: a runner on the panel's edge, a line under it through both lanes. Its head says whose turn it is: the jaguar's, or
 * the toucans' (all who play, one behind the other). It hops from beat to beat and lands on them; two hops of run-up bring it to
 * the bar's first step, always at the song's own speed, so that the first note is as plain to see coming as the others */
static void draw_runner(const world *w, const track *tr)
{
    int32_t in = w->now - bar_start(w);
    int b = beat_part(w), hop = b * (4 * ROW - b) * (tall() ? 8 : 5) / (4 * ROW * ROW), left = tr->cx * 8, right = left + tr->cw * 8 - 6;
    if (in < -LEAD * ROW) in = -LEAD * ROW;             /* (it waits there, hopping) */
    int x = tr->x0 + 1 + (int)(in * tr->step / ROW), n = 0, y = tr->cy * 8, head = y - (tall() ? 14 : 10) - hop;     /* (4:3: clear of the score) */
    x = x < left ? left : x > right ? right : x;
    if (!w->turn) spr(SPR_JAG_ICON, x - 8, head, 3, -1, 0);
    else for (int p = 0; p < w->players; p++)
        if (w->p[p].in || w->over_t) {
            if (on_the_brink(w, p) && (w->t / 6) % 4 < 3) spr(SPR_SWEAT, x - 9 - n * 9, head - 3 + (w->t / 6) % 4 * 2, 3, -1, 0);    /* it knows */
            spr(SPR_HERO_ICON, x - 8 - n++ * 9, head, 3, player_pal(p), 0);
        }
    for (int k = 0; k < 5; k++) spr(SPR_BEAM, x - 4, y + 4 + k * 8, 3, -1, 0);
}

static void draw_track(const world *w, int counting, int best)
{
    static const int medals[4] = MEDAL_SCORES;
    track tr = track_at();
    int32_t in = w->now - bar_start(w);
    int answer = w->turn, y = tr.cy * 8;
    if (!counting && w->round <= 0 && !answer && in < 0 && in >= -4 * 4 * ROW)               /* the run's first four beats are counted */
        hu_number(4 + (int)((in + 1) / (4 * ROW)), RS_SCREEN_W / 2 + (tall() ? 28 : 44), y + 16 - (beat_part(w) < ROW ? 2 : 0), 3);
    /* the berries: they come as the jaguar plays them, they are picked as the toucans do */
    int next = 1;
    for (int i = 0; i < w->called && i < w->ph.n; i++) {
        int bx = tr.x0 + 1 + w->ph.step[i] * tr.step, by = lane_y(&tr, w->ph.lane[i]), hit = 0, wait = 0, age = w->note_t[i];
        for (int p = 0; p < w->players; p++) {
            hit |= w->p[p].note[i] == NS_GOOD || w->p[p].note[i] == NS_GREAT;
            wait |= (w->p[p].in || w->over_t) && w->p[p].note[i] == NS_WAIT;
        }
        if (hit) {
            if (age < 12) spr(SPR_SPLAT + age / 6, bx - 8, by - 8, 3, -1, 0);
            continue;
        }
        if (!wait) {                                                /* missed: a cross, the berry falls off its vine */
            if (!w->over_t || age > 40 || age / 5 & 1) spr(SPR_CROSS, bx - 8, by - 8 - (age < 6 ? 3 - age / 2 : 0), 3, -1, 0);
            if (age < 14 && age % 4 < 3) spr(SPR_BERRY + w->ph.lane[i] + (w->ph.kind == PH_GOLD ? 2 : 0), bx - 8, by - 4 + age * age / 14, 3, -1, 0);
            next = 0;
            continue;
        }
        if (w->ph.kind == PH_ECHO && answer && i && !w->over_t && (in >= -4 * ROW || w->t / 4 % 2)) {
            /* by heart, but for the first: where it starts is always seen (all at the end). They flicker for a beat, then they are gone;
             * in a run's first echo phrase, until the player has silver, a moon stands for each: when is seen, on which log is not */
            if (in >= -4 * ROW && w->round == ECHO_FROM && best < medals[1]) spr(SPR_MOON, bx - 8, (lane_y(&tr, LOW) + lane_y(&tr, HIGH)) / 2 - 8, 3, -1, 0);
            continue;
        }
        int up = !answer && age < 9 ? (9 - age) * 2 / 3 : answer && in < 0 && next && dip(w) ? 3 : 0;
        next = 0;                                                   /* (the first one hops on the beats of the run-up) */
        spr(SPR_BERRY + w->ph.lane[i] + (w->ph.kind == PH_GOLD ? 2 : 0), bx - 8, by - 8 - up, 3, -1, 0);
        if (!answer && age < 6) spr(SPR_SPLAT, bx - 8, by - 8, 3, -1, 0);
    }
    vines_light(w);
    draw_runner(w, &tr);
    if (w->round >= 0 && w->ph.kind == PH_ECHO) {                   /* (clear of the runner's hops) */
        /* (4:3: beside the score; beside four scores is no room: over the run-up) */
        int mx = tall() ? RS_SCREEN_W / 2 - 20 : w->players > 2 ? tr.cx * 8 + 4 : RS_SCREEN_W / 2 + 56, my = tall() ? y - 40 : w->players > 2 ? y : y - 32;
        spr(SPR_MOON, mx, my + hu_bob(w->t, 48, 1), 3, -1, 0);
        points(2, mx + 26, my, 1);
    }
}

/* the two beats before a bar: an arrow hops over the one who plays next */
static void turn_arrow(const world *w, int turn, int cx, int y)
{
    if (w->turn != turn || w->over_t || w->now >= bar_start(w)) return;
    int b = beat_part(w), hop = b * (4 * ROW - b) * 6 / (4 * ROW * ROW);
    spr(SPR_TURN + (b < ROW), cx - 8, y - 14 - hop, 3, -1, 0);
}

/* ---- the clearing ---------------------------------------------------------------------------------------------------- */
/* a struck log rings: frames since the blow */
static void draw_log(int lane, int x, int y, int since)
{
    spr((lane == HIGH ? SPR_LOG_HIGH : SPR_LOG_LOW) + (since < 7), x, y + (since < 3), 2, -1, 0);
}

/* a toucan's own logs: cracked while its next mistake would break the phrase, whole again with the next one; split by the
 * blow that did */
static void draw_own_log(const world *w, int p, int lane, int x, int y, int since)
{
    const player *q = &w->p[p];
    if (!q->in) {
        spr(SPR_BROKEN + lane, x, y, 2, -1, 0);
        if (q->mood_t < 10) spr(SPR_SPLAT + q->mood_t / 5, x + 4, y - 2 - q->mood_t / 2, 3, -1, 0);
        return;
    }
    if (on_the_brink(w, p)) spr(SPR_CRACK, x, y + (since < 3), 2, -1, lane == HIGH ? RS_SPR_HFLIP : 0);
    draw_log(lane, x, y, since);
}

static void draw_jaguar(const world *w, int sx, int sy)
{
    int last = -1, since = 1000, x = RS_SCREEN_W / 2 - 20 + sx, y = STUMP_Y - 34 + sy, id, flip = 0;
    int lane = -1;
    if (!w->turn && w->round >= 0 && w->called) {
        last = w->called - 1;
        since = w->note_t[last];
        lane = w->ph.lane[last];
    }
    if (w->over_t) id = SPR_JAG_IDLE + (w->t / 40) % 2;
    else if (since < 9) { id = SPR_JAG_STRIKE + since / 6; flip = lane == LOW ? RS_SPR_HFLIP : 0; }
    else if (!w->turn && !w->called) id = dip(w) ? SPR_JAG_IDLE + 1 : SPR_JAG_NOD;          /* it counts in, sticks up */
    else if (w->result && w->result_t < 40) id = SPR_JAG_NOD;
    else id = SPR_JAG_IDLE + dip(w);
    draw_log(LOW, x - 13, y + 23, lane == LOW ? since : 1000);
    draw_log(HIGH, x + 29, y + 23, lane == HIGH ? since : 1000);
    spr(id, x, y, 2, -1, flip);
    spr(SPR_STUMP, RS_SCREEN_W / 2 - 32 + sx, STUMP_Y + sy, 2, -1, 0);
    turn_arrow(w, 0, RS_SCREEN_W / 2 + sx, y + 1);
}

/* the band: who has come so far; the last one arrives */
static void draw_band(const world *w, int sx, int sy)
{
    int by = tall() ? 24 : BRANCH_Y, out = tall() ? 0 : rs_screen_margin() / 2, left, right;
    ht_view_px(&left, &right);
    left -= 6, right += 6;                              /* (a phone shows fewer columns than the screen has) */
    /* the cells' places: the cricket and the frog on their leaves, the sloth under its branch, the macaw on the other */
    int bl = left + out, br = right - 64 - out;
    const int px[BAND] = {(tall() ? 220 : 226) + out / 2, (tall() ? 68 : 62) - out / 2, bl + (tall() ? 22 : 24), br + (tall() ? 10 : 12)};
    const int py[BAND] = {126, 126, by + 8, by - 26};
    static const int id[BAND] = {SPR_CRICKET, SPR_FROG, SPR_SLOTH, SPR_MACAW};
    /* the step of the bar (the pick-up: the shaker, then the bass and the tune's upbeat) */
    int row = (int)((w->now - bar_start(w) + HALF * ROW) / ROW) - HALF, up = row < 0;
    int plays[BAND] = {(row & 3) != 0 && (row & 1) == 0, !up && (row & 7) >= 4 && (row & 7) < 6, up ? row >= -4 && row < -1 : (row & 7) < 3,
                       up ? row >= (w->turn ? -4 : -2) : row < 6};
    int part = has_guest(w) ? round_tier(w->round) - SONG_LOOP_TIER : -1, reply = part == 2 && w->turn;
    if (part == 0 || part == 1 || reply) plays[3] = 0;          /* the armadillo has the tune, in the last part the answers */
    for (int i = 0; i < BAND; i++) {
        int here = i < w->band, k = 0, x = px[i] + sx, y = py[i] + sy;
        if (here && i == w->band - 1 && w->band_t < 24) k = 24 - w->band_t;
        if (!here) continue;
        int go = k * k / 5;
        if (i == 2) y -= go; else x += i == 1 ? -go : go;
        if (i != 2 && k) y -= (k & 7) < 4 ? (k & 7) : 7 - (k & 7);
        int on = plays[i] && !w->over_t;
        spr(id[i] + on, x, y + (i < 2 ? !on && dip(w) : 0), 2, -1, 0);
        if (on && (row & 15) < 8 && !k) {                       /* its sound, rising */
            int f = (int)(w->now % (4 * ROW)) / 100;
            spr(SPR_TUNE, x + (i & 1 ? 26 : -10), y - 4 - f, 2, -1, 0);
        }
    }
    if (has_guest(w)) {                                         /* the armadillo rolls in along the sloth's branch and stays */
        int t = w->guest_t, roll = t < 48 ? 48 - t : 0, on = !roll && !w->over_t && (row & 3) < 2 && (part < 2 || reply || w->band < BAND);
        int x = bl + 6 - roll * 2 + sx, y = by - 25 + sy;
        spr(SPR_ARMADILLO + (roll ? 2 + (t / 4 & 1) : on), x, y, 2, -1, 0);
        if (on && (row & 15) < 8) spr(SPR_TUNE, x + 28, y - 2 - (int)(w->now % (4 * ROW)) / 100, 2, -1, 0);
    }
    spr(SPR_PERCH, px[0] + sx, 154 + sy, 2, -1, 0);
    spr(SPR_PERCH, px[1] + sx, 154 + sy, 2, -1, 0);
    spr(SPR_BRANCH, bl + sx, by + sy, 2, -1, 0);
    spr(SPR_BRANCH, br + sx, by + sy, 2, -1, RS_SPR_HFLIP);
    /* on a wide screen the branches go on to the screen's edges */
    for (int x = bl; x > left; x -= 48) spr(SPR_BRANCH, x - 48 + sx, by + sy, 2, -1, 0);
    for (int x = br; x < right - 64; x += 48) spr(SPR_BRANCH, x + 48 + sx, by + sy, 2, -1, RS_SPR_HFLIP);
}

static void hero_pos(const world *w, int p, int *cx, int *y)
{
    int two = tall() && w->players > 2;
    *cx = RS_SCREEN_W / 2 + (p * 2 - (w->players - 1)) * (two ? 20 : tall() ? 42 : 36);     /* (four on a phone: the outer logs stay in the picture) */
    *y = HERO_Y + (tall() ? 10 : 0) + (two ? (p & 1) * 36 : 0);
}

static void draw_heroes(const world *w, int sx, int sy)
{
    for (int k = 0; k < w->players; k++) {
        int p = tall() ? (k ^ 1) < w->players ? k ^ 1 : k : k;          /* (the front row first) */
        const player *q = &w->p[p];
        int cx, y, id, flip = 0;
        hero_pos(w, p, &cx, &y);
        cx += sx, y += sy;
        if (!q->in) id = q->mood_t < OVER_SIT ? SPR_HERO_OOPS : SPR_HERO_SAD;     /* it sees stars, then it sits down */
        else if (q->mood == MD_PROUD) id = SPR_HERO_CHEER + (q->mood_t / 7) % 2;
        else if (q->hit_t < 9) { id = q->mood == MD_OOPS ? SPR_HERO_OOPS : SPR_HERO_STRIKE + q->hit_t / 6; flip = q->hit_lane == LOW ? RS_SPR_HFLIP : 0; }
        else if (q->mood == MD_OOPS) id = SPR_HERO_OOPS;
        else if (w->turn && w->now < bar_start(w)) id = dip(w) ? SPR_HERO_IDLE + 1 : SPR_HERO_CHEER;    /* its turn comes: sticks up */
        else id = SPR_HERO_IDLE + dip(w);
        if (q->pop_t < 34 && q->pop) {
            points(q->pop, cx, y - 9 - q->pop_t / 5, 0);
            if (q->mood == MD_PROUD && q->pop_t < 24) {
                hu_sparkle(cx - 26, y + 4 - q->pop_t / 3, (q->pop_t / 5) & 1, 3);
                hu_sparkle(cx + 20, y - q->pop_t / 4, (q->pop_t / 5 + 1) & 1, 3);
            }
        }
        int rings = q->mood == MD_OOPS ? 1000 : q->hit_t;           /* (a blow beside the beat: the log stays dark) */
        draw_own_log(w, p, LOW, cx - 38, y + 24, q->hit_lane == LOW ? rings : 1000);
        draw_own_log(w, p, HIGH, cx + 14, y + 24, q->hit_lane == HIGH ? rings : 1000);
        if (on_the_brink(w, p) && (w->t / 6) % 4 < 3) spr(SPR_SWEAT, cx - 17, y - 1 + (w->t / 6) % 4 * 2, 3, -1, 0);        /* it knows */
        spr(id, cx - 20, y, 2, player_pal(p), flip);
        if (q->in) turn_arrow(w, 1, cx, y + 1);
    }
}

/* the score, alone; with friends each one's */
static void draw_hud(const world *w)
{
    int y = rs_screen_top() + (tall() ? 8 : 10), n = w->players;
    if (n == 1) { hu_number_at(w->p[0].score, RS_SCREEN_W / 2, y, 0, 3); return; }
    int step = tall() ? n > 2 ? 46 : 58 : 56, x0 = RS_SCREEN_W / 2 - n * step / 2;
    for (int p = 0; p < n; p++) {
        spr(SPR_HERO_ICON, x0 + p * step, y, 3, player_pal(p), 0);
        hu_number_at(w->p[p].score, x0 + p * step + 17, y, -1, 3);
    }
}

/* the first answers, shown without a word: which thumb, when. Only in the toucan's own turn, and only at a log that still has a note
 * to come; a hand goes up in the beat before its note and comes down on it, so that the blow is seen coming */
static void draw_hint(const world *w, int touch)
{
    if (w->over_t || w->round < 0 || w->round >= 6 || !w->turn || w->closed || w->p[0].flawless > 1 || (touch && !w->p[0].in)) return;
    int on[2] = {0, 0}, up[2] = {0, 0}, show[2] = {0, 0}, next[2] = {0, 0}, cx, y, lead = ms_q8(w, 30), tail = ms_q8(w, 150);
    for (int i = 0; i < w->ph.n; i++) {
        int d = (int)(w->now - note_time(w, i)), lane = w->ph.lane[i], rise = 4 * ROW - lead - tail;
        if (d >= tail) continue;
        show[lane] = 1;
        if (d > -lead) on[lane] = 1;
        else if (!next[lane]++ && d > -lead - rise) {                   /* the log's next note: slowly up, quickly down */
            int u = d + lead + rise, top = rise * 3 / 4;
            up[lane] = u < top ? u * 12 / top : (rise - u) * 12 / (rise - top);
        }
    }
    hero_pos(w, 0, &cx, &y);
    if (w->players > 1 && !touch) { cx = RS_SCREEN_W / 2; }
    int d = w->players > 1 ? 24 + w->players * (tall() ? 34 : 36) : 62;
    if (tall() && d > 66) d = 66;
    if (!touch && d > rs_screen_width() / 2 - 10) d = rs_screen_width() / 2 - 10;       /* (four at 4:3: at the picture's edges) */
    for (int lane = 0; lane < 2; lane++) {
        int x = lane == LOW ? cx - d : cx + d;
        if (!show[lane]) continue;
        if (touch) {
            spr(SPR_HAND + on[lane], x + (lane == LOW ? -10 : -6), y + 28 - (on[lane] ? 0 : up[lane]), 3, -1, lane == LOW ? RS_SPR_HFLIP : 0);
            if (on[lane]) spr(SPR_SPLAT, x - 8, y + 18, 3, -1, 0);
        } else if (lane == LOW) spr(SPR_DPAD + on[LOW], x - 8, y + 26 - (on[LOW] ? 0 : up[LOW]), 3, -1, 0);
        else hu_glyph(HU_BTN_A, x - 8, y + 26 - (on[HIGH] ? 0 : up[HIGH]), on[HIGH], 3);
    }
}

/* the night's fireflies */
static void draw_glows(const world *w)
{
    static const uint8_t many[SONG_TIERS] = {0, 0, 0, 4, 8, 12, 6, 0, 4};
    int n = many[round_tier(w->round < 0 ? 0 : w->round)];
    for (int i = 0; i < n; i++) {
        int u = w->t + i * 53, x = (i * 89) % 300 + 10 + hu_bob(u, 210, 12), y = 90 + (i * 47) % 120 + hu_bob(u, 130, 7);
        if (i >= 8) y -= tall() ? 130 : 0;
        if ((u / 24) % 5) spr(SPR_GLOW + ((u / 12) & 1), x, y, 1, -1, 0);
    }
}

static void slot_icon(int p, int cx, int cy, int t, void *user)
{
    (void)user;
    spr(SPR_HERO_ICON, cx - 8, cy - 8 + hu_bob(t + p * 16, 64, 1), 3, player_pal(p), 0);
}

/* the title's concert; y: their feet */
static void draw_concert(int x, int y, int t)
{
    int u = t % 192, side = (u / 24) & 1, hit = u < 144 ? u % 24 : 24, d = tall() ? 52 : 70;
    draw_log(LOW, x - 38, y - 16, side == LOW ? hit : 1000);
    draw_log(HIGH, x + 14, y - 16, side == HIGH ? hit : 1000);
    spr(u >= 144 ? SPR_HERO_CHEER + (t / 8) % 2 : hit < 9 ? SPR_HERO_STRIKE + hit / 6 : SPR_HERO_IDLE, x - 20, y - 40, 3, -1,
        u < 144 && hit < 9 && side == LOW ? RS_SPR_HFLIP : 0);
    spr(SPR_CRICKET + (t / 12) % 2, x + d - 8, y - 32, 3, -1, 0);
    spr(SPR_FROG + (u % 48 > 23 && u % 48 < 36), x - d - 22, y - 32, 3, -1, 0);
    if (tall()) return;
    spr(SPR_JAG_IDLE + (t / 24) % 2, x - d - 64, y - 40, 3, -1, 0);
    spr(SPR_MACAW + (u < 96 && (u / 12) % 4 == 1), x + d + 34, y - 31, 3, -1, RS_SPR_HFLIP);
}

/* ---- the UI ---------------------------------------------------------------------------------------------------------- */
static void draw_title(int t, int best)
{
    static const char title[] = "TOUCAN TEMPO";
    if (!ht_narrow()) {
        if (shown_state != ST_TITLE) hu_logo(title, title_ramps, 2, 3, 0);
        hu_title_draw(t, best);
        hu_title_sprites(t, slot_icon, NULL);
        draw_concert(RS_SCREEN_W / 2, 138, t);
        return;
    }
    ht_title tc = {HTR(PLAY), MAX_PLAYERS, HT_ROW_SLOTS, 0, NULL, 1};
    ht_title_out o;
    if (shown_state != ST_TITLE) ht_logo(title, title_ramps, 2, HT_ROW_LOGO, 0);
    ht_title_draw(&tc, t, best, &o);
    ht_title_sprites(&tc, &o, t, slot_icon, NULL);
    draw_concert(ht_mid_x(), HERO_Y + 50, t);           /* in the clearing, under the text: the slots and BEST keep their room */
}

static void draw_over(const world *w, const view *v, int slide)
{
    static const int medals[4] = MEDAL_SCORES;
    int t = v->st_t, first = shown_state != ST_OVER || t == RETRY_LOCK, one = w->players == 1, score[MAX_PLAYERS];
    const char *back = HTR(BACK_TITLE);
    hu_standing rs;
    for (int p = 0; p < w->players; p++) score[p] = w->p[p].score;
    hu_rank(&rs, w->players, score, score);
    int medal = hu_medal_of(score[0], medals);
    if (ht_narrow()) {
        if (first && one) { ht_banner(4, HTR(GAME_OVER)); ht_gameover_panel(v->new_best, NULL, back); }
        if (first && !one) ht_results_panel(&rs, NULL);
        if (one) ht_gameover_sprites(score[0], v->best, medal, t, slide);
        else ht_results_sprites(&rs, t, slide);
        ht_retry_line_at(one ? ht_gameover_retry_row(NULL) : ht_results_retry_row(&rs), t, RETRY_LOCK, back);
    } else {
        if (first && one) { hu_banner(4, HTR(GAME_OVER)); hu_gameover_panel(1, v->new_best, score[0], 0); }
        if (first && !one) hu_results_panel(&rs, NULL);
        if (one) { hu_gameover_sprites(1, score[0], 0, v->best, medal, t, slide); hu_retry_line(t, RETRY_LOCK, back); }
        else { hu_results_sprites(&rs, t, slide); hu_retry_line_at(hu_results_retry_row(&rs), t, RETRY_LOCK, back); }
    }
    for (int i = 0; i < rs.n && !one; i++) {
        int cx, cy;
        if (ht_narrow()) ht_results_icon_pos(&rs, i, &cx, &cy);
        else hu_results_icon_pos(&rs, i, &cx, &cy);
        spr(SPR_HERO_ICON, cx - 8, cy - 8 + slide, 3, player_pal(rs.order[i]), 0);
    }
    /* the toucan beside the panel (a phone: under it): proud of a medal, or sorry */
    int proud = !one || medal || v->new_best, x = ht_narrow() ? RS_SCREEN_W / 2 : 40;
    spr(proud ? SPR_HERO_CHEER + (t / 10) % 2 : SPR_HERO_SAD, x - 20, (tall() ? 236 : HERO_Y + 8) , 3, player_pal(one ? 0 : rs.order[0]), 0);
}

/* the track's panel, its two vines; drawn once when a run starts */
static void track_panel(void)
{
    track tr = track_at();
    int cy = tr.cy & 63;                                /* (the lines above the stage: the map's last rows) */
    hu_panel(tr.cx, cy, tr.cw, TRACK_ROWS);
    for (int lane = 0; lane < 2; lane++)
        for (int c = tr.cx + 1; c < tr.cx + tr.cw - 1; c++) {
            int rel = c * 8 - tr.x0, beat = rel % (4 * tr.step) == 0 && rel < STEPS * tr.step;
            int knot = rel < 0 ? 3 + beat : beat ? rel ? 1 : 2 : 0;                     /* (left of the first step: the run-up) */
            rs_bg_put(RS_BG1, c, cy + 2 + lane * 2, (uint16_t)(gm_track_map[knot] | RS_MAP_PRIO));
        }
}

void draw_frame(const world *w, const view *v)
{
    int play = v->state == ST_PLAY || v->state == ST_DEAD, sx = hu_shake_x(), sy = hu_shake_y(), at = 0;
    int slide = v->state == ST_OVER ? hu_slide_in(v->st_t, 20, 200) : 0, pin = v->state == ST_TITLE ? HT_PIN_TITLE : HT_PIN_PANEL;
    if (v->state != ST_TITLE && w->round >= 0) {
        int t = round_tier(w->round);
        int32_t in = w->now - round_start(tier_first(w->round)), all = tier_len(t) * ROUND_ROWS * ROW;
        at = (int)(in >= all ? 255 : in < 0 ? 0 : (int64_t)in * 255 / all);
        at = t * 256 + (t == SONG_TIERS - 1 ? at * 2 : at);             /* the last part: the sunset and the night */
    }
    light_set(at);
    ht_pin(play ? HT_PIN_OFF : pin);                    /* a phone: the title and the panels where every game has them */
    rs_bg_scroll(RS_BG1, 0, -slide);
    rs_bg_enable(RS_BG1, 1);                            /* (raster) */
    rs_bg_scroll(RS_BG2, hu_bob(play ? (int)(w->now / 16) : v->st_t, 256, 3) - sx, play ? dip(w) - sy : 0);
    rs_bg_scroll(RS_BG3, -sx, -sy);

    if ((play ? ST_PLAY : v->state) != shown_state || v->best != shown_best) {
        hu_clear();
        shown_state = -1;
    }
    rs_oam_clear();
    if (v->state == ST_TITLE) draw_title(v->st_t, v->best);
    if (v->state == ST_OVER) draw_over(w, v, slide);
    if (play && shown_state != ST_PLAY) track_panel();
    shown_state = play ? ST_PLAY : v->state;
    shown_best = v->best;
    ht_pause(v->paused, 13);
    if (!play) return;

    if (v->count) hu_number(v->count, RS_SCREEN_W / 2, STUMP_Y + 34 - (v->count_t < 8 ? 2 : 0), 3);
    draw_hud(w);
    draw_track(w, v->count, v->best);
    draw_hint(w, v->touch);
    draw_heroes(w, sx, sy);
    draw_jaguar(w, sx, sy);
    draw_band(w, sx, sy);
    draw_glows(w);
}

/* ---- save states (main.c) ---- */
/* a state saved on a screen of another size brings that size's maps: this screen's again, the UI redrawn */
void draw_state_loaded(void)
{
    int shape = ht_shape_reset();
    if (!shape && rs_bg_map_w(RS_BG2) == map_w() && rs_bg_map_h(RS_BG2) == (tall() ? 64 : 32)) return;
    maps_setup();
    shown_state = -1;
}

#define S(v) rs_state_var("draw." #v, &(v), sizeof(v))
void draw_state(void)
{
    S(shown_state); S(shown_best); S(sky_c);
    RS_STATE_RASTER(raster);
}
#undef S
