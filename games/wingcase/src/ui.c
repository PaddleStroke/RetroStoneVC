/*
 * Wingcase: the paper screens. A screen is drawn once, as pixels, with letters of their own width; ui_end() cuts it into 8x8 tiles, keeps
 * each different tile once and fills BG1's map. Nothing is drawn while nothing changes (G.dirty).
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/wingcase/LICENSE.
 */
#include "game.h"
#include "house_ui.h"
#include <stdio.h>
#include <string.h>

#define CV_MAX (RS_SCREEN_W * 720)
static uint8_t cv[CV_MAX];                      /* scratch (state_audit.txt) */
static int cw, ch;
static int floor_y = 9999;                      /* no text below this line: the buttons are there (scratch) */
static int errors, peak;                        /* counted for the tests */
#define POOL2 96                                /* the kit's panel letters and big letters are never shown: 201 more tiles */
#define POOL2_N (HU_BG_TILES - POOL2)
#define POOL_N (UI_POOL_N + POOL2_N)
static uint16_t hash_ix[2048];                  /* scratch: 1 + the pool's tile */
static uint32_t first_at[POOL_N];               /* scratch: where its pixels are in cv */

static void error(const char *what, const char *s)
{
    if (errors++ < 20) rs_log("ui: %s: %s", what, s);
}
int ui_errors(void) { return errors; }

void ui_begin(void)
{
    cw = rs_screen_width();
    ch = rs_screen_height();
    memset(cv, 0, (size_t)(cw * ch));
    G.nhits = 0;
    floor_y = 9999;
}

static int find_id(int id);
static int pool_tile(int i) { return i < UI_POOL_N ? UI_POOL + i : POOL2 + i - UI_POOL_N; }

void ui_end(void)
{
    int n = 0, mw = rs_bg_map_w(RS_BG1), mh = rs_bg_map_h(RS_BG1);
    memset(hash_ix, 0, sizeof hash_ix);
    int cu = G.pad_used ? find_id(G.cursor) : -1;
    if (cu >= 0) {                                      /* the chosen one: a frame all round, white inside */
        const hit *q = &G.hits[cu];
        for (int k = 0; k < 4; k++) {
            int col = k < 3 ? UC_R2 : UC_WHITE;
            ui_fill(q->x + k, q->y + k, q->w - 2 * k, 1, col);
            ui_fill(q->x + k, q->y + q->h - 1 - k, q->w - 2 * k, 1, col);
            ui_fill(q->x + k, q->y + k, 1, q->h - 2 * k, col);
            ui_fill(q->x + q->w - 1 - k, q->y + k, 1, q->h - 2 * k, col);
        }
    }
    rs_bg_fill(RS_BG1, 0);
    for (int ty = 0; ty < ch / 8 && ty < mh; ty++)
        for (int tx = 0; tx < (cw + 7) / 8 && tx < mw; tx++) {
            const uint8_t *p = cv + ty * 8 * cw + tx * 8;
            uint32_t h = 0;
            for (int y = 0; y < 8; y++) {
                uint32_t a, b;
                memcpy(&a, p + y * cw, 4);
                memcpy(&b, p + y * cw + 4, 4);
                h = (h ^ a) * 0x9E3779B1u;
                h = (h ^ (h >> 15) ^ b) * 0x85EBCA77u;
                h ^= h >> 13;
            }
            if (!h) {                               /* (an empty tile hashes to 0) */
                int any = 0;
                for (int y = 0; y < 8 && !any; y++)
                    for (int x = 0; x < 8; x++) any |= p[y * cw + x];
                if (!any) continue;
            }
            uint32_t k = h & 2047;
            int t = -1;
            while (hash_ix[k]) {
                const uint8_t *q = cv + first_at[hash_ix[k] - 1];
                int same = 1;
                for (int y = 0; y < 8 && same; y++) same = !memcmp(p + y * cw, q + y * cw, 8);
                if (same) { t = hash_ix[k] - 1; break; }
                k = (k + 1) & 2047;
            }
            if (t < 0) {
                if (n >= POOL_N) { error("no room for all the tiles", ""); return; }
                uint8_t px[64];
                for (int y = 0; y < 8; y++) memcpy(px + y * 8, p + y * cw, 8);
                t = n++;
                hash_ix[k] = (uint16_t)(t + 1);
                first_at[t] = (uint32_t)(p - cv);
                rs_tiles_load8(VR_UI + pool_tile(t), px, 1);
            }
            rs_bg_put(RS_BG1, tx, ty, RS_MAP(pool_tile(t), PAL_UI, 1, 0, 0));
        }
    if (n > peak) peak = n;
}

void ui_pixel(int x, int y, int col)
{
    if (x >= 0 && x < cw && y >= 0 && y < ch) cv[y * cw + x] = (uint8_t)col;
}
void ui_fill(int x, int y, int w, int h, int col)
{
    for (int j = y; j < y + h; j++)
        for (int i = x; i < x + w; i++) ui_pixel(i, j, col);
}

/* ---- letters ---- */
static int glyph(char c) { return c >= 32 && c < 127 ? c - 32 : '?' - 32; }
int ui_width(const char *s)
{
    int w = 0;
    for (; *s; s++) w += fn_w[glyph(*s)] + 1;
    return w ? w - 1 : 0;
}
void ui_floor(int y) { floor_y = y; }
static int text_n(int x, int y, const char *s, int n, int col)
{
    int x0 = x;
    if (n && (x < V.x0 || y < 0 || y + 7 > ch)) error("off the screen", s);
    if (n && y + 9 > floor_y) error("over the buttons", s);
    for (int k = 0; k < n && s[k]; k++) {
        const uint8_t *r = fn_rows[glyph(s[k])];
        int w = fn_w[glyph(s[k])];
        for (int j = 0; j < 9; j++)
            for (int i = 0; i < w; i++)
                if (r[j] >> i & 1) ui_pixel(x + i, y + j, col);
        x += w + 1;
    }
    if (x - 1 > V.x1) error("off the screen", s);
    return x - x0;
}
int ui_text(int x, int y, const char *s, int col) { return text_n(x, y, s, (int)strlen(s), col); }
int ui_textc(int cx, int y, const char *s, int col) { return ui_text(cx - ui_width(s) / 2, y, s, col); }

void ui_text2(int cx, int y, const char *s, int col)
{
    int x = cx - ui_width(s);
    if (x < V.x0 || x + ui_width(s) * 2 > V.x1) error("off the screen (large)", s);
    for (; *s; s++) {
        const uint8_t *r = fn_rows[glyph(*s)];
        int w = fn_w[glyph(*s)];
        for (int j = 0; j < 9; j++)
            for (int i = 0; i < w; i++)
                if (r[j] >> i & 1) ui_fill(x + i * 2, y + j * 2, 2, 2, col);
        x += (w + 1) * 2;
    }
}

static int wrap(int x, int y, int w, const char *s, int col, int pitch, int draw)
{
    int lines = 0;
    while (*s) {
        int n = 0, brk = 0, px = 0;
        while (s[n] && s[n] != '\n') {
            px += fn_w[glyph(s[n])] + 1;
            if (px - 1 > w) break;
            n++;
            if (s[n] == ' ' || !s[n] || s[n] == '\n') brk = n;
        }
        if (!brk) { error("a word too long for its line", s); brk = n ? n : 1; }
        if (draw) text_n(x, y + lines * pitch, s, brk, col);
        lines++;
        s += brk;
        while (*s == ' ' || *s == '\n') s++;
    }
    return lines;
}
int ui_wrap(int x, int y, int w, const char *s, int col, int pitch) { return wrap(x, y, w, s, col, pitch, 1); }
int ui_lines(int w, const char *s) { return wrap(0, 0, w, s, 0, 0, 0); }

const char *ui_fmt(const char *s, int n)                /* {n}; {sp}: the insect Dot wishes for; {find}: one that is missing */
{
    static char b[160];                             /* scratch */
    char num[12];
    size_t k = 0;
    snprintf(num, sizeof num, "%d", n);
    while (*s && k + 32 < sizeof b) {
        if (!strncmp(s, "{n}", 3)) {
            memcpy(b + k, num, strlen(num));
            k += strlen(num);
            s += 3;
        } else if (!strncmp(s, "{sp}", 4)) {
            const char *q = sp[G.sv.wish ? G.sv.wish - 1 : 0].name;
            memcpy(b + k, q, strlen(q));
            k += strlen(q);
            s += 4;
        } else if (!strncmp(s, "{young}", 7)) {
            const char *q = sp[G.young_sp].name;
            memcpy(b + k, q, strlen(q));
            k += strlen(q);
            s += 7;
        } else if (!strncmp(s, "{find}", 6)) {
            int f = goal_sp(), h = f < 0 || (sp[f].hours & hour_bit()) ? 0 : sp[f].hours & HR_DAY ? W_BY_DAY : sp[f].hours & HR_DUSK ? W_AT_DUSK : W_BY_NIGHT;
            const char *q = f < 0 ? "?" : sp[f].name;
            memcpy(b + k, q, strlen(q));
            k += strlen(q);
            if (h) { memcpy(b + k, wd[h], strlen(wd[h])); k += strlen(wd[h]); }        /* (not at this hour) */
            s += 6;
        } else {
            b[k++] = *s++;
        }
    }
    b[k] = 0;
    return b;
}

/* ---- frames ---- */
static void tile(int t, int x, int y)
{
    for (int j = 0; j < 8; j++)
        for (int i = 0; i < 8; i++)
            if (ui_px[t][j * 8 + i]) ui_pixel(x + i, y + j, ui_px[t][j * 8 + i]);
}
void ui_nine(int first, int x, int y, int w, int h)
{
    for (int j = 0; j < h; j += 8)
        for (int i = 0; i < w; i += 8)
            tile(first + (j == 0 ? 0 : j + 8 >= h ? 6 : 3) + (i == 0 ? 0 : i + 8 >= w ? 2 : 1), x + i, y + j);
}
void ui_button(int x, int y, int w, int h, int look, const char *s, int id)
{
    ui_nine(look == 5 ? UT_CARD_TL : look == 4 ? UT_BTNOFF_TL : UT_BTN0_TL + 9 * look, x, y, w, h);
    if (s && *s) {
        if (ui_width(s) > w - 6) error("wider than its button", s);
        ui_textc(x + w / 2, y + (h - 9) / 2, s, look == 4 ? UC_INK2 : UC_INK);
    }
    if (id >= 0) ui_hit(x, y, w, h, id);
}

/* ---- what can be tapped, or reached with the pad's cursor ---- */
void ui_hits_clear(void) { G.nhits = 0; }
void ui_hit(int x, int y, int w, int h, int id)
{
    if (G.nhits >= HIT_MAX) { error("too many buttons", ""); return; }
    hit *q = &G.hits[G.nhits++];
    q->x = (int16_t)x; q->y = (int16_t)y; q->w = (int16_t)w; q->h = (int16_t)h; q->id = (int16_t)id;
}
static int find_id(int id)
{
    for (int i = 0; i < G.nhits; i++) if (G.hits[i].id == id) return i;
    return -1;
}

int ui_input(void)
{
    if (I.tap) {
        int best = -1, bd = 14, second = 99;                     /* a thumb is wide: the nearest one within a few pixels */
        for (int i = 0; i < G.nhits; i++) {
            const hit *q = &G.hits[i];
            int dx = I.tx < q->x ? q->x - I.tx : I.tx >= q->x + q->w ? I.tx - q->x - q->w + 1 : 0;
            int dy = I.ty < q->y ? q->y - I.ty : I.ty >= q->y + q->h ? I.ty - q->y - q->h + 1 : 0;
            int d = dx > dy ? dx : dy;
            if (d < bd) { second = bd; bd = d; best = i; }
            else if (d < second) second = d;
        }
        if (best >= 0 && bd && second - bd < 3) return -1;      /* between two: neither */
        if (best >= 0) { G.cursor = G.hits[best].id; return G.hits[best].id; }
        return -1;
    }
    if (I.press & RS_BTN_B) return -2;
    if (!G.nhits) return -1;
    int c = find_id(G.cursor);
    if (c < 0) { c = 0; G.cursor = G.hits[0].id; }
    if (I.press & RS_BTN_A) return G.hits[c].id;
    int dx = !!(I.press & RS_BTN_RIGHT) - !!(I.press & RS_BTN_LEFT), dy = !!(I.press & RS_BTN_DOWN) - !!(I.press & RS_BTN_UP);
    if (dx || dy) {
        const hit *a = &G.hits[c];
        int ax = a->x + a->w / 2, ay = a->y + a->h / 2, best = -1, bd = 1 << 30;
        if (dx) dy = 0;
        for (int i = 0; i < G.nhits; i++) {
            const hit *q = &G.hits[i];
            int ox = q->x + q->w / 2 - ax, oy = q->y + q->h / 2 - ay;
            int along = ox * dx + oy * dy, off = dx ? oy : ox;
            if (i == c || along <= 2) continue;
            int lap = dx ? q->y < a->y + a->h && a->y < q->y + q->h : q->x < a->x + a->w && a->x < q->x + q->w;
            int d = along + (off < 0 ? -off : off) * 2 + (lap ? 0 : 200);
            if (d < bd) { bd = d; best = i; }
        }
        if (best >= 0) {
            G.cursor = G.hits[best].id;
            sound_play(SND_SELECT, -1);
        }
    }
    return -1;
}

/* four corners round the chosen button, breathing */
void ui_cursor(void)
{
    int c = find_id(G.cursor);
    if (!G.pad_used || c < 0) return;
    const hit *q = &G.hits[c];
    int o = 3 + ((G.t / 14) & 1);
    spr(SPR_RINGDOT, q->x - o - 1, q->y - o - 1, 3, 0);
    spr(SPR_RINGDOT, q->x + q->w + o - 7, q->y - o - 1, 3, 0);
    spr(SPR_RINGDOT, q->x - o - 1, q->y + q->h + o - 7, 3, 0);
    spr(SPR_RINGDOT, q->x + q->w + o - 7, q->y + q->h + o - 7, 3, 0);
}

#define S(v) rs_state_var("ui." #v, &(v), sizeof(v))
void ui_state(void) { S(errors); S(peak); S(cw); S(ch); }
#undef S
