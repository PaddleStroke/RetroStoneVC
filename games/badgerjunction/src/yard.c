/*
 * Badger Junction: the painted yard (BG3): grass and trees, the hill with its four tunnels, tracks, crossings, sheds. One layer:
 * the hill and the roofs are its high-priority tiles, over the trains, the rest lies under them. What is set on a crossing is a bright road,
 * what is not lies dark under it: where a train will go is seen in the ground, also without colours.
 * The parts are stored for a wide screen (tools/make_art.py). On a phone held upright the yard is turned: a cell's row and column
 * change places, and so do the rows and columns of its pixels.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/badgerjunction/LICENSE.
 */
#include "game.h"
#include "assets.h"
#include "house_ui.h"
#include <string.h>

#define OY          40                  /* a wide stage: v = 0 (u = 0 is its left edge) */
#define TX          64                  /* a phone held upright: v = 0 */
#define PAL_GROUND  1
#define PAL_HILL    7
#define THEME_HOME  18                  /* trains home until the light changes */
#define DIM         150
#define THEME_T     90                  /* ... so slowly */

static int turned = -1;                 /* how the tiles are loaded */
static int painted = -1;                /* 0 the yard, else the title: 1 + the row of its track; -1 nothing yet */
static int painted_on;                  /* ... for a screen of this size */
static uint8_t lies[SWITCHES];          /* the crossings as they are painted */
static int theme = -1, theme_from, theme_t;
static int dim;                         /* a crash: the ground goes dark, the trains stand out (0..DIM, of 256) */

/* ---- where things are on the stage ----------------------------------------------------------------------------------------- */
int bj_tall(void) { return rs_screen_height() >= 360; }
static int tall_y(void) { return (rs_screen_top() + (rs_screen_height() - GU) * 9 / 16) & ~7; }        /* u = 0 */
int bj_sx(int u, int v) { return bj_tall() ? TX + v : u; }
int bj_sy(int u, int v) { return bj_tall() ? tall_y() + u : OY + v; }
void bj_stage_to_yard(int x, int y, int *u, int *v)
{
    if (bj_tall()) *u = y - tall_y(), *v = x - TX;
    else *u = x, *v = y - OY;
}

/* ---- the tiles ------------------------------------------------------------------------------------------------------------------ */
static int map_w(void) { return rs_screen_width() > 512 ? 128 : 64; }
static unsigned hash2(int x, int y) { unsigned h = (unsigned)x * 73856093u ^ (unsigned)y * 19349663u; return (h ^ h >> 13) * 1274126177u >> 16; }

static void tiles_load(int turn)
{
    if (turned == turn) return;
    turned = turn;
    painted = -1;
    for (int i = 0; i < YARD_TILES; i++) {
        uint8_t t[64];
        for (int k = 0; k < 64; k++) t[k] = gm_yard[i][turn ? (k & 7) * 8 + (k >> 3) : k];
        rs_tiles_load8(VR_YARD + i, t, 1);
    }
    /* the trees stand upright on every screen: their own tiles as they are */
    for (int k = 0; turn && k < YW_TREE * YH_TREE + YW_BUSH * YH_BUSH; k++) {
        int i = k < YW_TREE * YH_TREE ? gm_y_tree[k] : gm_y_bush[k - YW_TREE * YH_TREE];
        rs_tiles_load8(VR_YARD + i, gm_yard[i], 1);
    }
}

static void put(int sx, int sy, uint16_t e) { rs_bg_put(RS_BG3, (sx >> 3) & (map_w() - 1), (sy >> 3) & 63, e); }
static uint16_t grass(int sx, int sy)
{
    unsigned h = hash2(sx >> 3, sy >> 3) % 32;
    return RS_MAP(gm_y_grass[h < 12 ? 0 : h < 16 ? 7 : h < 20 ? 1 : h < 23 ? 2 : h < 26 ? 3 : h < 29 ? 4 : h < 30 ? 5 : h < 31 ? 6 : 2], PAL_GROUND, 0, 0, 0);
}
static uint16_t hill(int cu, int cv) { return RS_MAP(gm_y_hill[(cv & 1) * 2 + (cu & 1)], PAL_HILL, 1, 0, 0); }

/* what lies at a cell of the yard (its row and column, 8 px each) */
static uint16_t yard_cell(int cu, int cv, int sx, int sy)
{
    int in = cv >= 0 && cv < GV / 8, k = cv % 6;
    if (cu < 0 || (cu < YW_TUNNEL && !in)) return hill(cu, cv);
    if (!in || cu >= GU / 8) return grass(sx, sy);
    if (cu < YW_TUNNEL) return RS_MAP(gm_y_tunnel[k * YW_TUNNEL + cu], PAL_HILL, 1, 0, 0);
    if (cu >= SHED / 8) return RS_MAP(gm_y_shed[k * YW_SHED + cu - SHED / 8], gm_roof_bg[cv / 6], 1, 0, 0);
    if (k >= 1 && k <= 4) return RS_MAP(gm_y_track[k - 1], PAL_GROUND, 0, 0, 0);
    return grass(sx, sy);
}

static void crossing(int s, int crossed)
{
    const uint16_t *m = crossed ? gm_y_cross1 : gm_y_cross0;
    int cu = ZONE0(bj_switch_col(s)) / 8, cv = (LANE_V(bj_switch_lane(s)) - 16) / 8;
    for (int y = 0; y < YH_CROSS0; y++)
        for (int x = 0; x < YW_CROSS0; x++) {
            int u = (cu + x) * 8, v = (cv + y) * 8, sx = bj_sx(u, v), sy = bj_sy(u, v), t = m[y * YW_CROSS0 + x];
            put(sx, sy, t ? RS_MAP(t, PAL_GROUND, 0, 0, 0) : grass(sx, sy));
        }
    lies[s] = (uint8_t)crossed;
}

/* a tree or a bush at a stage place, where there is only grass */
static void plant(int sx, int sy, int bush)
{
    const uint16_t *m = bush ? gm_y_bush : gm_y_tree;
    int w = YW_TREE, h = bush ? YH_BUSH : YH_TREE;
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) if (m[y * w + x]) put(sx + x * 8, sy + y * 8, RS_MAP(m[y * w + x], PAL_HILL, 0, 0, 0));
}

static void paint(int title, int row)
{
    int x0 = rs_screen_left() >> 3, x1 = (rs_screen_right() + 7) >> 3, y0 = rs_screen_top() >> 3, y1 = (rs_screen_bottom() + 7) >> 3;
    for (int y = y0; y < y1; y++)
        for (int x = x0; x < x1; x++) {
            int u, v, sx = x * 8, sy = y * 8;
            bj_stage_to_yard(sx, sy, &u, &v);
            if (title) put(sx, sy, y >= row - 2 && y < row + 2 ? RS_MAP(gm_y_track[y - row + 2], PAL_GROUND, 0, 0, 0) : grass(sx, sy));
            else put(sx, sy, yard_cell(u >> 3, v >> 3, sx, sy));
        }
    if (!title) for (int s = 0; s < SWITCHES; s++) crossing(s, 0);
    for (int y = y0; y + 3 <= y1; y += 3)               /* trees where nothing else is */
        for (int x = x0; x + 2 <= x1; x += 3) {
            unsigned h = hash2(x + 7, y - 3);
            int u, v, sx = (x + (int)(h >> 4 & 1)) * 8, sy = y * 8, free;
            bj_stage_to_yard(sx, sy, &u, &v);
            if (title) free = y + 3 <= row - 2 && y > row - 9 && (sx < 112 || sx > 192);
            else free = u >= YW_TUNNEL * 8 && (bj_tall() ? u >= GU + 8 || v < -16 || v >= GV : u >= GU || (v < -16 && (sx < 116 || sx > 188)));
            if (free && h % 5 < 3) plant(sx, sy, h % 5 == 2);
        }
}

/* ---- the light -------------------------------------------------------------------------------------------------------------------- */
static rs_color lit(const uint16_t *from, const uint16_t *to, int k256)
{
    return hu_lerp_color(hu_lerp_color(*from, *to, k256), RS_RGB8(12, 10, 34), dim);
}
static void light(int k256)
{
    for (int i = 0; i < 16; i++) {
        rs_pal_set(RS_PAL_BG(PAL_GROUND) + i, lit(&gm_ground_pal[theme_from][i], &gm_ground_pal[theme][i], k256));
        rs_pal_set(RS_PAL_BG(PAL_HILL) + i, lit(&gm_hill_pal[theme_from][i], &gm_hill_pal[theme][i], k256));
    }
    rs_pal_set(0, lit(&gm_grass[theme_from], &gm_grass[theme], k256));
}

/* title: 0 the yard, else the stage line of the title's track */
void bj_yard_draw(const bj_world *w, int title)
{
    int want = title ? 1 + ((title >> 3) + 64) : 0, size = rs_screen_width() * 4096 + rs_screen_height(), now = title ? 0 : w->home / THEME_HOME % DAYS;
    tiles_load(!title && bj_tall());
    if (painted != want) {
        painted = want, painted_on = size;
        paint(title, title >> 3);
        for (int k = 0; k < 4; k++) rs_pal_load(RS_PAL_BG(gm_roof_bg[k]), gm_roof_pal[k], 16);
        theme = theme_from = now, theme_t = THEME_T, dim = 0;
        light(256);
    }
    if (painted_on != size) painted_on = size, paint(title, title >> 3);        /* (a state from a narrower screen: the rest of the ground) */
    if (now != theme) theme_from = theme, theme = now, theme_t = 0;
    int dark = !title && w->phase == PH_CRASH && w->t > 4 && dim < DIM;
    if (dark) dim += 15;
    if (theme_t < THEME_T || dark) theme_t += theme_t < THEME_T, light(theme_t * 256 / THEME_T);
    if (title) return;
    for (int s = 0; s < SWITCHES; s++) if (lies[s] != w->sw[s]) crossing(s, w->sw[s]);
}

/* ---- start-up, states ---------------------------------------------------------------------------------------------------------------- */
void bj_yard_init(void)
{
    rs_bg_setup(RS_BG3, map_w(), 64, VR_YARD);
    turned = painted = -1;
}
/* a state from a screen of another shape: painted anew for this one */
void bj_yard_reset(void) { bj_yard_init(); }

#define S(v) rs_state_var("yard." #v, &(v), sizeof(v))
void bj_yard_state(void) { S(turned); S(painted); S(painted_on); S(lies); S(theme); S(theme_from); S(theme_t); S(dim); }
#undef S
