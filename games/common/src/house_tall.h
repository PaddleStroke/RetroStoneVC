/*
 * The house kit's screens in a zoomed tall screen's visible columns (docs/spec.md "Tall screen"; a phone held upright).
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 *
 * A zoomed game keeps ONE look in portrait: the title, the panels and the pause stay in the zoomed view of the play
 * (rs_screen_fill(1), never the full-width letterboxed picture). The kit's layouts are 40 columns wide; these helpers
 * lay the same things out inside the columns the phone shows (rs_screen_visible_x0 .. x1): the title's lines wrapped
 * and stacked, the slots closer, the banners and panels narrower, the game-over values under their labels.
 * Header-only (static inline), built on the kit's public calls: a game includes it beside house_ui.h. Every helper
 * draws in the kit's UI coordinates (tiles 0..39 x 0..29, the UI layer scrolled by -hu_ui_x()), like the kit.
 *
 * ht_narrow() says when to use them: a tall screen whose visible columns are fewer than the kit's 320 (then the game
 * keeps rs_screen_fill(1) and calls ht_*), else the kit's own calls, unchanged (landscape, 4:3: the same pixels).
 * Call them after rs_screen_fill(1) and rs_screen_focus_x() of the frame (the visible columns follow the focus).
 * The title and the panels are anchored on the screen, the same height in every game (ht_pin, below): one family.
 * Nothing here is saved in states (no statics): the helpers draw from their arguments.
 */
#ifndef HOUSE_TALL_H
#define HOUSE_TALL_H

#include <stdio.h>
#include <string.h>
#include "house_ui.h"
#include "rs_i18n.h"

/* the visible columns, in UI pixels [x0, x1) and whole UI tiles [c0, c1); 4 px in from each side (the phone may show a
 * few columns fewer than rs_screen_visible_x0 .. x1 says: it scales the height and crops the rest).
 * ht_view_px: the columns the phone shows now (they follow rs_screen_focus_x). ht_px: as many columns, centred on the
 * screen's middle, whatever the focus: the title and the panels are laid out there, so that they stay put when a
 * game moves its camera (a game keeps its view centred, rs_screen_focus_x(-1), while they show). */
static inline int ht_fdiv8(int v) { return v >= 0 ? v / 8 : -((7 - v) / 8); }
static inline void ht_view_px(int *x0, int *x1)
{
    int o = rs_screen_origin_x() + hu_ui_x();
    if (x0) *x0 = rs_screen_visible_x0() - o + 4;
    if (x1) *x1 = rs_screen_visible_x1() - o - 4;
}
static inline void ht_px(int *x0, int *x1)
{
    int a, b;
    ht_view_px(&a, &b);
    int mid = rs_screen_width() / 2 - rs_screen_origin_x() - hu_ui_x(), h = (b - a) / 2;
    if (x0) *x0 = mid - h;
    if (x1) *x1 = mid + h;
}
static inline void ht_cols(int *c0, int *c1)
{
    int x0, x1;
    ht_px(&x0, &x1);
    int a = ht_fdiv8(x0 + 7), b = ht_fdiv8(x1);
    if (a < 0) a = 0;
    if (b > 40) b = 40;
    if (c0) *c0 = a;
    if (c1) *c1 = b;
}
static inline int ht_ncols(void) { int a, b; ht_cols(&a, &b); return b - a; }
/* a tall screen (a phone held upright): the house_tall.h layouts, on every phone alike (whether the zoomed view shows
 * 188 columns or all 320: one look, no switch between two phones); landscape, 4:3: the kit's own */
static inline int ht_narrow(void) { return rs_screen_height() > RS_SCREEN_H; }

/* ---- anchored on the screen ------------------------------------------------------------------------------------
 * Every game places its 240-line stage at its own height (rs_screen_origin_v), so the UI layer's rows land at another
 * height in each game. The title and the panels are anchored on the SCREEN instead, the same in every game: the
 * logo's top at HT_LOGO_AT % of the screen's height, the banner's (GAME OVER, P1 WINS!) at HT_PANEL_AT %. The game
 * pins its whole UI layer there while they show (ht_pin: rs_bg_pin of the layer's 240 lines) and keeps the layer
 * visible on those lines in its raster (ht_pin_line: stage lines ht_pin_dy() .. + 239 instead of 0 .. 239); the
 * helpers' sprites (the digits, medals, glyph, slots, icon positions) follow by themselves. The scene and the mascots
 * stay where the game draws them (stage coordinates). Landscape, 4:3: no pin, the same pixels. */
#define HT_ROW_LOGO  2          /* the logo's row (ht_logo's ty): two lines, glyph rows 3..7 and 9..13 */
#define HT_ROW_SLOTS 15         /* the title's slots (ht_title.top), right under it */
#define HT_LOGO_AT   20         /* the logo's top (row HT_ROW_LOGO), % of the screen's height */
#define HT_PANEL_AT  24         /* the banner's top (row 4), % of the screen's height */
#define HT_LOGO_LINE_PX 152     /* a logo at most this wide at 4x stays on one line (ht_logo; the narrowest view) */
enum { HT_PIN_OFF, HT_PIN_TITLE, HT_PIN_PANEL };
/* the screen line of the UI layer's row 0 when pinned as `which` */
static inline int ht_pin_screen_y(int which)
{
    int h = rs_screen_height();
    return which == HT_PIN_TITLE ? h * HT_LOGO_AT / 100 - HT_ROW_LOGO * 8 : h * HT_PANEL_AT / 100 - 4 * 8;
}
/* what the pin moves the UI layer by (stage lines; 0: not pinned, or a 240-line screen): the stage line where the
 * pinned UI's row 0 shows; the helpers add it to their sprites (a game adds it to its own sprites at UI positions) */
static inline int ht_pin_dy(int which)
{
    return which && ht_narrow() ? ht_pin_screen_y(which) - rs_screen_origin_y() : 0;
}
/* the UI layer pinned as `which` (HT_PIN_OFF: no pin; a game with its own HUD pin sets that one instead); every
 * frame, after the game's own rs_bg_pin of the layer. Nothing on a 240-line screen. With HT_PIN_SLIDES defined before
 * this header a panel that slides in (the layer scrolled by -slide) shows whole and once on its way, the game does
 * nothing more; without it the game's raster sees to that (or its map has empty rows under the panel). */
static inline void ht_pin(int which)
{
    if (!ht_narrow()) return;
#ifdef HT_PIN_SLIDES
    if (which) { rs_bg_pin_whole(hu_cfg()->layer, ht_pin_screen_y(which)); return; }
#endif
    rs_bg_pin(hu_cfg()->layer, 0, which ? RS_SCREEN_H : 0, which ? ht_pin_screen_y(which) : 0);
}
/* in a raster: does the UI layer show on stage line `line`, pinned as `which` (HT_PIN_OFF: the stage's 240 lines);
 * while a panel slides in (HT_PIN_SLIDES), also on the lines below that it still comes through (rs_bg_pin_slide) */
static inline int ht_pin_line(int which, int line)
{
    int t = ht_pin_dy(which);
#ifdef HT_PIN_SLIDES
    if (which) return line >= t && line < t + RS_SCREEN_H + rs_bg_pin_slide(hu_cfg()->layer);
#endif
    return line >= t && line < t + RS_SCREEN_H;
}

/* ---- a state from a screen of another height ---------------------------------------------------------------------
 * Turning the phone (upright <-> landscape) restarts the game from a save state (rs_host_change_size), and the app
 * resumes a game from the state it saved when the player left, maybe in the other orientation. Such a state brings
 * what the raster left after the other screen's last line (a layer hidden past the stage, the pinned UI's window, a
 * palette) and the UI laid out for that screen. Call ht_shape_reset() first in the game's state_loaded: on a change
 * it shows the four layers again with no window (as a game's set-up leaves them; a game that sets up otherwise puts
 * its own back) and returns 1: the game then sets up its maps and redraws its UI as after a state of another width.
 * 0: a state of this screen's height, nothing done (the same pixels). */
static inline int ht_shape_reset(void)
{
    if (!hu_shape_changed()) return 0;
    for (int l = 0; l < RS_BG_COUNT; l++) {
        rs_bg_enable(l, 1);
        rs_bg_window(l, 0);
    }
    rs_obj_window(0);
    return 1;
}
/* the column that centres w columns in the visible ones; the UI x of their centre */
static inline int ht_center_w(int w) { int a, b; ht_cols(&a, &b); return a + (b - a - w) / 2; }
static inline int ht_center(const char *s, int big) { return ht_center_w(hu_width(s, big)); }
static inline int ht_mid_x(void) { int a, b; ht_px(&a, &b); return (a + b) / 2; }

/* ---- wrapped text ------------------------------------------------------------------------------------------------ */
#define HT_LINE 128
#define HT_MAXL 4
/* a character no line may start with (Japanese line breaking: small kana, the long vowel mark, closing punctuation) */
static inline int ht_nostart(uint32_t cp)
{
    static const char *const no = "ぁぃぅぇぉっゃゅょゎゕゖァィゥェォッャュョヮヵヶーゝゞヽヾ、。，．！？：；）」』】〕〉》・…";
    const char *p = no;
    uint32_t c;
    while ((c = rs_utf8_next(&p)) != 0)
        if (c == cp) return 1;
    return cp == '!' || cp == '?' || cp == ')' || cp == ',' || cp == '.';
}
/* splits s into lines of at most maxw columns (at spaces; CJK between any two characters, but never before a
 * character ht_nostart refuses); returns the count */
static inline int ht_wrap(const char *s, int maxw, char out[][HT_LINE], int maxl)
{
    int n = 0;
    while (*s == ' ') s++;
    while (*s && n < maxl) {
        char buf[HT_LINE];
        const char *p = s, *brk = NULL;
        int len = 0;
        while (*p) {                                        /* as many characters as fit */
            const char *q = p;
            uint32_t cp = rs_utf8_next(&q);
            int clen = (int)(q - p), wide = rs_glyph_wide(cp);
            if (len + clen >= HT_LINE) break;
            memcpy(buf + len, p, (size_t)clen);
            buf[len + clen] = 0;
            if (len > 0 && hu_width(buf, 0) > maxw) break;
            if (cp == ' ' || (wide && len > 0 && !ht_nostart(cp))) brk = p;   /* a break before a space or a CJK glyph ... */
            len += clen;
            p = q;
            if (wide) {                                     /* ... and after a CJK glyph */
                const char *r = q;
                uint32_t nx = rs_utf8_next(&r);
                if (!ht_nostart(nx)) brk = p;
            }
        }
        if (*p && *p != ' ' && brk && brk > s) p = brk;     /* inside a word: back to the last break */
        len = (int)(p - s);
        while (len > 0 && s[len - 1] == ' ') len--;
        memcpy(out[n], s, (size_t)len);
        out[n][len] = 0;
        n++;
        s = p;
        while (*s == ' ') s++;
    }
    return n;
}
/* the same, the lines balanced: the narrowest width that keeps their count (no lone last word) */
static inline int ht_wrap_bal(const char *s, int maxw, char out[][HT_LINE], int maxl)
{
    int n = ht_wrap(s, maxw, out, HT_MAXL), b = maxw;
    if (n < 2 || n > maxl) return ht_wrap(s, maxw, out, maxl);
    while (b > 1 && ht_wrap(s, b - 1, out, HT_MAXL) == n) b--;
    return ht_wrap(s, b, out, maxl);
}
/* s has a 16x16 (CJK) glyph */
static inline int ht_wide(const char *s)
{
    uint32_t c;
    while ((c = rs_utf8_next(&s)) != 0)
        if (rs_glyph_wide(c)) return 1;
    return 0;
}
/* the rows a line of s takes: 2 when its accents or CJK glyphs take the row above */
static inline int ht_line_rows(const char *s) { return hu_tall(s) ? 2 : 1; }
/* the row step before wrapped line l: 1 + gap, at least 2 when the line takes the row above */
static inline int ht_step(const char *l, int gap) { int k = 1 + gap; return hu_tall(l) && k < 2 ? 2 : k; }
/* s centred in the visible columns from row `row` down, wrapped (balanced lines), `gap` blank rows between them;
 * box: on a panel (hu_box_text); returns the last row used */
static inline int ht_text_gap(int row, const char *s, int box, int gap)
{
    char l[HT_MAXL][HT_LINE];
    int n = ht_wrap_bal(s, ht_ncols() - (box ? 2 : 0), l, HT_MAXL), r = row;
    for (int i = 0; i < n; i++) {
        if (i) r += ht_step(l[i], gap);
        int x = ht_center(l[i], 0);
        if (box) hu_box_text(x, r, l[i]);
        else hu_text(x, r, l[i]);
    }
    return r;
}
static inline int ht_text(int row, const char *s, int box) { return ht_text_gap(row, s, box, 0); }
/* the rows ht_text_gap would take */
static inline int ht_text_rows_gap(const char *s, int box, int gap)
{
    char l[HT_MAXL][HT_LINE];
    int n = ht_wrap_bal(s, ht_ncols() - (box ? 2 : 0), l, HT_MAXL), r = 1;
    for (int i = 1; i < n; i++) r += ht_step(l[i], gap);
    return r;
}
static inline int ht_text_rows(const char *s, int box) { return ht_text_rows_gap(s, box, 0); }
/* a 2x line centred in the visible columns (1x when 2x does not fit) */
static inline void ht_big(int row, const char *s, int style)
{
    if (hu_width(s, 1) <= ht_ncols()) hu_big(ht_center(s, 1), row, s, style);
    else ht_text(row + 1, s, 0);
}

/* ---- banners and panels -------------------------------------------------------------------------------------- */
/* hu_banner in the visible columns: as wide as the title + 2 (at least 20 when they fit); a title too wide for 2x
 * glyphs on a panel: 1x on a 3-row panel (never 2x without the panel) */
static inline void ht_banner(int y, const char *title)
{
    int cols = ht_ncols(), w = hu_width(title, 1) + 2, acc = hu_tall(title);
    if (w <= cols) {
        if (w < 20) w = 20 < cols ? 20 : cols;
        hu_panel(ht_center_w(w), y - acc, w, 4 + acc);
        hu_big(ht_center(title, 1), y + 1, title, HU_BIG_BANNER);
        return;
    }
    w = hu_width(title, 0) + 2;
    if (w > cols) w = cols;
    hu_panel(ht_center_w(w), y - acc, w, 3 + acc);
    hu_box_text(ht_center(title, 0), y + 1, title);
}

/* the game-over panel for 1 player (the banner on row 4 above it, ht_banner): the labels SCORE, BEST (NEW BEST),
 * MEDAL each over its value (ht_gameover_pos), then `note` if not NULL (hu_gameover_note's line), wrapped; the
 * panel from row 9; returns the retry line's row (ht_retry_line_at) */
static inline int ht_over_w(int new_best, const char *note)
{
    int l = hu_width(hu_str(HS_SCORE), 0), cols = ht_ncols();
    if (hu_width(hu_str(new_best ? HS_NEW_BEST : HS_BEST), 0) > l) l = hu_width(hu_str(new_best ? HS_NEW_BEST : HS_BEST), 0);
    if (hu_width(hu_str(HS_MEDAL), 0) > l) l = hu_width(hu_str(HS_MEDAL), 0);
    if (note && hu_width(note, 0) > l) l = hu_width(note, 0);
    int w = l + 4 > 16 ? l + 4 : 16;
    return w > cols ? cols : w;
}
/* the labels' rows from row 10: 4 apart (5 when a label's accents or CJK glyphs take the row above; the panel then
 * from row 8, so that the accents of the first label stay inside it); the note right under the medal; the panel
 * ends on row 29 at the latest (the retry line then right under a long note) */
static inline int ht_over_tall(void)
{
    return hu_tall(hu_str(HS_SCORE)) || hu_tall(hu_str(HS_BEST)) || hu_tall(hu_str(HS_NEW_BEST)) || hu_tall(hu_str(HS_MEDAL));
}
static inline int ht_over_label_row(int i) { return ht_over_tall() ? 10 + 5 * i : 10 + 4 * i; }
static inline int ht_over_top(void) { return ht_over_tall() ? 8 : 9; }
static inline int ht_over_note_row(void) { return ht_over_label_row(2) + 4; }
static inline int ht_gameover_retry_row(const char *note)
{
    if (!note) return ht_over_label_row(2) + 5;
    int r = ht_over_note_row() + ht_text_rows(note, 1);
    return r + 2 > 29 ? r : r + 1;                     /* (a blank row before it when the panel fits) */
}
/* the same with another first label than SCORE (label0: e.g. DISTANCE, the value a game ranks and medals by) */
static inline int ht_gameover_panel_ex(const char *label0, int new_best, const char *note, const char *retry)
{
    int w = ht_over_w(new_best, note), x, r = ht_gameover_retry_row(note);
    if (label0 && hu_width(label0, 0) + 4 > w) w = hu_width(label0, 0) + 4;
    if (retry && hu_width(retry, 0) + 2 > w) w = hu_width(retry, 0) + 2;   /* the retry line inside it too */
    if (w > ht_ncols()) w = ht_ncols();
    x = ht_center_w(w);
    int bottom = r + (retry ? ht_text_rows(retry, 1) : 1) + 1;
    if (bottom > 29) bottom = 29;
    hu_panel(x, ht_over_top(), w, bottom - ht_over_top() + 1);
    const char *lab[3] = {label0 ? label0 : hu_str(HS_SCORE), hu_str(new_best ? HS_NEW_BEST : HS_BEST), hu_str(HS_MEDAL)};
    for (int i = 0; i < 3; i++) hu_box_text(ht_center(lab[i], 0), ht_over_label_row(i), lab[i]);
    if (note) ht_text(ht_over_note_row(), note, 1);
    return r;
}
static inline int ht_gameover_panel(int new_best, const char *note, const char *retry)
{
    return ht_gameover_panel_ex(NULL, new_best, note, retry);
}
/* the value of label i (0 score, 1 best, 2 medal): the digits' centre x and top y (UI pixels, before the slide) */
static inline void ht_gameover_pos(int i, int *cx, int *y)
{
    int r = ht_over_label_row(i);
    if (cx) *cx = ht_mid_x();
    if (y) *y = (i < 2 ? (r + 2) * 8 - 4 : (r + 1) * 8) + ht_pin_dy(HT_PIN_PANEL);   /* (pinned: on the screen) */
}
static inline void ht_gameover_sprites(int score, int best, int medal, int t, int slide_px)
{
    int cx, y;
    ht_gameover_pos(0, &cx, &y);
    hu_number(score, cx, y + slide_px, 3);
    ht_gameover_pos(1, &cx, &y);
    hu_number(best, cx, y + slide_px, 3);
    ht_gameover_pos(2, &cx, &y);
    if (medal) {
        hu_medal(medal, cx - 12, y + slide_px, 3);
        if ((t / 20) % 3 == 0) hu_sparkle(cx + 14, y + slide_px, (t / 10) % 2, 3);
    } else {
        hu_box_text((cx - 4) / 8, (y - ht_pin_dy(HT_PIN_PANEL)) / 8 + 1, "-");   /* (BG: the UI's own row) */
    }
}
/* the blinking retry line (hu_retry_line_at) centred in the visible columns, wrapped on the panel */
static inline void ht_retry_line_at(int row, int t, int lock, const char *text)
{
    if (t < lock) return;
    char l[HT_MAXL][HT_LINE], blank[HT_LINE], tap[HT_LINE];
    int touch = hu_touch();                             /* a touch screen: the finger, and the word that blinks */
    if (touch) text = hu_tap_text(tap, sizeof tap, text, t, 1);
    if (hu_blink(t)) { ht_text(row, text, 1); return; }
    int n = ht_wrap_bal(text, ht_ncols() - 2, l, HT_MAXL), r = row;
    for (int i = 0; i < n; i++) {
        if (i) r += ht_step(l[i], 0);
        int k = hu_width(l[i], 0);
        if (k >= HT_LINE) k = HT_LINE - 1;
        memset(blank, ' ', (size_t)k);
        blank[k] = 0;
        hu_box_text(ht_center(l[i], 0), r, blank);
    }
    if (touch) hu_box_text(ht_center(l[0], 0), row, hu_tap_text(blank, sizeof blank, "", t, 0));
}

/* the ranking for 2-4 players (hu_results_*): the banner on row 3, the panel from row 8, one row per place 3 rows
 * apart: the rank (when it fits) and the tag, the hero icon, the value, the medal; the retry line on
 * ht_results_retry_row() (ht_retry_line_at), inside the panel even wrapped (the panel is sized for the longer of the
 * kit's two retry lines, A: TITLE and A: MAIN MENU, in the player's language) */
static inline int ht_retry_rows(void)
{
    int a = ht_text_rows(hu_str(HS_BACK_TITLE), 1), b = ht_text_rows(hu_str(HS_BACK_MENU), 1);
    return a > b ? a : b;
}
static inline int ht_results_w(void)
{
    int c = ht_ncols(), w = 24, a = hu_width(hu_str(HS_BACK_TITLE), 0) + 2, b = hu_width(hu_str(HS_BACK_MENU), 0) + 2;
    if (a > w) w = a;
    if (b > w) w = b;
    return c < w ? c : w;
}
static inline int ht_results_rank(void) { return ht_results_w() >= 21; }
static inline int ht_results_retry_row(const hu_standing *s) { return hu_results_retry_row(s); }
/* (extra: more rows at the panel's bottom, for ht_round_panel) */
static inline void ht_results_panel_ex(const hu_standing *s, const char *title, int extra)
{
    char t[96];
    if (!title) {
        int w = hu_winner(s);
        if (w >= 0) rs_strf(t, sizeof t, hu_str(HS_WINS), w + 1);
        else snprintf(t, sizeof t, "%s", hu_str(HS_DRAW));
        title = t;
    }
    ht_banner(3, title);
    int w = ht_results_w(), x = ht_center_w(w), rk = ht_results_rank();
    hu_panel(x, 8, w, 3 * s->n + 4 + extra + ht_retry_rows() - 1);
    for (int i = 0; i < s->n; i++) {
        char tag[16];
        int row = hu_results_row(s, i);
        if (rk) hu_box_text(x + 1, row, hu_str(HS_RANK_1 + (s->rank[i] & 3)));
        rs_strf(tag, sizeof tag, hu_str(HS_PLAYER_TAG), (s->order[i] & 3) + 1);
        hu_box_text(x + (rk ? 5 : 1), row, tag);
    }
}
static inline void ht_results_panel(const hu_standing *s, const char *title) { ht_results_panel_ex(s, title, 0); }
/* between two rounds (a race, a set, a level): the standings so far as ht_results_panel (ht_results_sprites for the
 * values) and a note under them inside the panel (e.g. RACE 2 / 5, wrapped); returns the row of the line under it
 * (the continue line: ht_retry_line_at) */
static inline int ht_round_panel(const hu_standing *s, const char *title, const char *note)
{
    int r = hu_results_retry_row(s), k = note ? ht_text_rows(note, 1) + 1 : 0;
    ht_results_panel_ex(s, title, k);
    if (note) ht_text(r, note, 1);
    return r + k;
}
/* place i's icon centre, value centre x, medal x (UI pixels) */
static inline void ht_results_cols(int *icon_cx, int *value_cx, int *medal_x)
{
    int w = ht_results_w(), x = ht_center_w(w) * 8, rk = ht_results_rank();
    int ic = x + (rk ? 8 : 4) * 8 + 4, mx = x + w * 8 - 8 - 26;
    if (icon_cx) *icon_cx = ic;
    if (medal_x) *medal_x = mx;
    if (value_cx) *value_cx = (ic + 8 + mx) / 2 + 2;
}
static inline void ht_results_icon_pos(const hu_standing *s, int place, int *cx, int *cy)
{
    ht_results_cols(cx, NULL, NULL);
    if (cy) *cy = hu_results_row(s, place) * 8 + 4 + ht_pin_dy(HT_PIN_PANEL);
}
static inline void ht_results_sprites(const hu_standing *s, int t, int slide_px)
{
    int vx, mx;
    ht_results_cols(NULL, &vx, &mx);
    for (int i = 0; i < s->n; i++) {
        int y = hu_results_row(s, i) * 8 + slide_px + ht_pin_dy(HT_PIN_PANEL), m = hu_results_medal(s, i);
        hu_number(s->value[s->order[i]], vx, y - 4, 3);
        if (m) {
            hu_medal(m, mx, y - 8, 3);
            if (s->rank[i] == 0 && (t / 20) % 3 == 0) hu_sparkle(mx + 18, y - 8, (t / 10) % 2, 3);
        }
    }
}

/* ---- the title ----------------------------------------------------------------------------------------------------- */
/* The title's logo on two lines (one word each, the kit's logo font at 4x, 3x for a word too wide for the columns
 * shown), the first at row ty (HT_ROW_LOGO), the second 6 rows lower: the second word's tiles follow the first's (the
 * kit's logo area, HU_LOGO_TILES in all). ramps as hu_logo (one per word). The same rule in every game, whatever its
 * columns: two words always stack (a title on one line only when it is at most HT_LOGO_LINE_PX wide at 4x: none of
 * today's); a one-word title: one line. Returns the rows the logo takes (its glyphs: ty + 1 .. ty + 5 or 11). */
/* (the logo rows ty .. ty + 7 moved d tiles right, d < 0: left) */
static inline void ht_logo_shift(int ty, int d)
{
    if (!d) return;
    int layer = hu_cfg()->layer;
    uint16_t row[40], blank = rs_bg_get(layer, 0, ty);
    for (int y = ty; y < ty + 8 && y < 32; y++) {
        for (int x = 0; x < 40; x++) row[x] = rs_bg_get(layer, x, y);
        for (int x = 0; x < 40; x++) rs_bg_put(layer, x, y, x - d >= 0 && x - d < 40 ? row[x - d] : blank);
    }
}
/* the tiles that move the kit's logo (centred on UI x 160) by px pixels, rounded */
static inline int ht_logo_d(int px) { return px >= 0 ? (px + 4) / 8 : -((4 - px) / 8); }
/* one word of a stacked logo in ramp slot `slot` (for hu_logo the slot-th word: as many spaces before it, and as many
 * after so that it stays centred), at 3x when 4x is wider than fit_px (spaces after it to reach hu_logo's 3x, the
 * logo moved back), centred on the visible columns; the call sets the slots below too (ramps[0] stays the first
 * word's). Returns the tiles used. */
static inline int ht_logo_word(const char *word, int wlen, const rs_color (*ramps)[3], int nramps, int slot,
                               int ty, int rivets, int fit_px)
{
    char s[64];
    rs_color tmp[4][3];
    int lead = slot, trail = slot;
    if (wlen > 40) wlen = 40;
    if (wlen * 22 - 2 > fit_px)
        while ((wlen + lead + trail) * 22 - 2 <= 304) trail++;
    int len = wlen + lead + trail, adv = len * 22 - 2 <= 304 ? 22 : 17;
    snprintf(s, sizeof s, "%*s%.*s%*s", lead, "", wlen, word, trail, "");
    for (int i = 0; i <= slot && i < 4; i++)
        for (int k = 0; k < 3; k++) tmp[i][k] = ramps[i < nramps ? i : nramps - 1][k];
    int used = hu_logo(s, (const rs_color (*)[3])tmp, slot + 1, ty, rivets);
    ht_logo_shift(ty, ht_logo_d((trail - lead) * adv / 2 + ht_mid_x() - RS_SCREEN_W / 2));
    return used;
}
static inline int ht_logo(const char *title, const rs_color (*ramps)[3], int nramps, int ty, int rivets)
{
    const char *sp = strchr(title, ' ');
    int len = (int)strlen(title), fit = ht_ncols() * 8;
    if (!sp || len * 22 - 2 <= HT_LOGO_LINE_PX) {      /* one line only when short at 4x: the same rule in every game */
        hu_logo(title, ramps, nramps, ty, rivets);
        ht_logo_shift(ty, ht_logo_d(ht_mid_x() - RS_SCREEN_W / 2));     /* centred on the view (a panned view) */
        return 6;
    }
    hu_config *c = (hu_config *)hu_cfg();               /* the second word after the first's tiles */
    int base = c->logo_tile;
    int used = ht_logo_word(title, (int)(sp - title), ramps, nramps, 0, ty, rivets, fit);
    c->logo_tile = base + used;
    ht_logo_word(sp + 1, (int)strlen(sp + 1), ramps, nramps, nramps > 1 ? 1 : 0, ty + 6, 0, fit);
    c->logo_tile = base;
    return 12;
}

/* hu_pause on a zoomed tall screen: PAUSED drawn again every frame while paused (games that clear their UI layer each
 * frame keep it), in 2x letters when they fit in the visible columns, else in the small ones, centred on the visible
 * columns. dx: the game's own shift of its UI layer (it scrolls it by -hu_ui_x() - dx: a UI centred on a panned
 * view), 0 for none. Every column shown (landscape, 4:3): hu_pause alone, the same pixels. */
static inline void ht_pause_dx(int paused, int y, int dx)
{
    hu_pause(paused, y);
    if (!paused || !ht_narrow()) return;
    const char *s = hu_str(HS_PAUSED);
    int a, b;
    ht_view_px(&a, &b);                                 /* the columns shown now (a panned view) */
    int big = hu_width(s, 1) * 8 <= b - a, w = hu_width(s, big) * 8, x = ht_fdiv8((a + b) / 2 - w / 2 - dx + 4);
    hu_clear_rows(y, 2);
    if (big) hu_big(x, y, s, HU_BIG_FREE);
    else hu_text(x, y + 1, s);
}
static inline void ht_pause(int paused, int y) { ht_pause_dx(paused, y, 0); }

/* What the title shows below the logo (hu_title_draw), laid out from row `top` down to row 29 in the visible
 * columns: the slots (2-4 players, their icons closer), the prompt PRESS A TO <VERB> (the A glyph left of it, the
 * line wrapped), BEST n, the join line (wrapped), the credits on two lines. Wrapped lines (balanced) have a blank row between
 * them; an optional hint goes above the prompt. Rows: slots on `top`, then the rest
 * spread over the rows left, bottom-aligned on row 29. */
typedef struct ht_title {
    const char *verb;           /* the hu_title_cfg verb (NULL: PLAY) */
    int max_players;            /* the hu_title_cfg max_players */
    int top;                    /* the slots' row (or the first row when max_players is 1) */
    int prompt_row;             /* 0: placed with the rest; else the prompt's own row */
    const char *hint;           /* NULL, or a game's short hint (its controls): wrapped above the prompt */
    int airy;                   /* 1: a blank row between the credits' two lines, which touch without it (the rest one
                                 * row higher). 0 (a game that does not name it): the rows as they always were */
} ht_title;
typedef struct ht_title_out {
    int glyph_x, glyph_y;       /* the prompt's A glyph (UI pixels) */
    int slot_cx[HU_MAX_PLAYERS], slot_cy;   /* the slots' icon centres */
    int gap_y0, gap_y1;         /* the free lines between the slots and the text under them (hint or prompt), UI y: a
                                 * game's title mascot goes there, centred, the same place in every game */
} ht_title_out;
static inline void ht_slots(const ht_title *c, ht_title_out *o)
{
    int x0, x1, m = c->max_players < 1 ? 1 : c->max_players;
    ht_px(&x0, &x1);
    int sp = (x1 - x0) / m;
    for (int p = 0; p < HU_MAX_PLAYERS; p++) o->slot_cx[p] = x0 + sp * (2 * (p % m) + 1) / 2 + (sp >= 44 ? 10 : 0);
    o->slot_cy = c->top * 8 + 4 + ht_pin_dy(HT_PIN_TITLE);
}
static inline void ht_title_draw(const ht_title *c, int t, int best, ht_title_out *o)
{
    char s[160], prompt[96], who[64];
    int m = c->max_players, n = hu_players(), top = c->top;
    memset(o, 0, sizeof *o);
    ht_slots(c, o);
    rs_strf(prompt, sizeof prompt, hu_str(HS_PRESS_TO), c->verb ? c->verb : hu_str(HS_PLAY));
    int touch = hu_touch();                             /* a touch screen: the finger and the verb */
    if (touch) snprintf(prompt, sizeof prompt, "%s", hu_tap_text(s, sizeof s, prompt, t, 1));
    hu_clear_rows(top, 30 - top);
    int x0, x1;
    ht_px(&x0, &x1);
    if (m > 1 && (x1 - x0) / m >= 44)                   /* the slot tags, when there is room beside the icons */
        for (int p = 0; p < n; p++) {
            rs_strf(s, sizeof s, hu_str(HS_PLAYER_TAG), p + 1);
            hu_text(ht_fdiv8(o->slot_cx[p] - 28), top, s);
        }
    /* the rows from the bottom: the credits (2), the join line, BEST, the prompt */
    const char *cr1 = "(C) 2026 8BCRAFT", *cr2 = "RETROSTONE VC";
    int r = 29;
    hu_text(ht_center(cr2, 0), r, cr2);
    int air = c->airy != 0;
    hu_text(ht_center(cr1, 0), r - 1 - air, cr1);
    r -= 3 + air;
    if (m > 1 && hu_join_shown()) {
        if (n < m) {
            who[0] = 0;
            for (int p = n; p < m; p++) {
                size_t k = strlen(who);
                if (p > n) k += (size_t)snprintf(who + k, sizeof who - k, " / ");
                if (k < sizeof who) rs_strf(who + k, sizeof who - k, hu_str(HS_PLAYER_TAG), p + 1);
            }
            rs_strf(s, sizeof s, hu_str(n > 1 ? HS_JOIN_LEAVE : HS_JOIN), who);
        } else {
            rs_strf(s, sizeof s, hu_strn(HS_FULL, n), n);
        }
        int k = ht_text_rows_gap(s, 0, 1);
        ht_text_gap(r - k + 1, s, 0, 1);
        r -= k + (hu_tall(s) ? 2 : 1);
    }
    if (best > 0) {
        rs_strf(s, sizeof s, hu_str(HS_BEST_N), best);
        hu_text(ht_center(s, 0), r, s);
        r -= 1 + (hu_tall(s) ? 2 : 1);
    }
    /* the prompt: the glyph (16 px) and a space left of the text */
    char l[HT_MAXL][HT_LINE];
    int cols = ht_ncols(), nl = ht_wrap_bal(prompt, touch ? cols : cols - 3, l, HT_MAXL), k = 1;
    for (int i = 1; i < nl; i++) k += ht_step(l[i], 1);
    int pr = c->prompt_row ? c->prompt_row : r - k + 1;
    if (pr <= top) pr = top + 1;
    int pw = hu_width(l[0], 0) + 2, px = ht_center_w(pw);
    o->glyph_x = px * 8 - 4;                            /* as the kit: the glyph's right edge 4 px left of the text */
    o->glyph_y = pr * 8 - 4 + ht_pin_dy(HT_PIN_TITLE);
    if (touch) {                                        /* (the finger is in the text) */
        px = ht_center(l[0], 0) - 2;
        o->glyph_x = (px + 2) * 8;
    } else if (ht_wide(l[0])) {                         /* a line of 16-px glyphs (CJK): the glyph on its middle, 2 px */
        o->glyph_x -= 2;                                /* more room before it */
        o->glyph_y -= 4;
    }
    if (hu_blink(t)) {
        int rr = pr;
        for (int i = 0; i < nl; i++) {
            if (i) rr += ht_step(l[i], 1);
            hu_text(i ? ht_center(l[i], 0) : px + 2, rr, l[i]);
        }
    } else if (touch) {
        hu_text(px + 2, pr, hu_tap_text(s, sizeof s, "", t, 0));
    }
    int first = pr - (hu_tall(l[0]) ? 1 : 0);           /* the first row of text under the slots */
    if (c->hint) {                                      /* the hint above the prompt, a blank row between */
        int kh = ht_text_rows_gap(c->hint, 0, 1), hr = pr - 1 - (hu_tall(l[0]) ? 1 : 0) - kh;
        if (hr > top) {
            ht_text_gap(hr, c->hint, 0, 1);
            first = hr - (hu_tall(c->hint) ? 1 : 0);
        }
    }
    o->gap_y0 = (m > 1 ? top + 1 : top) * 8 + 4 + ht_pin_dy(HT_PIN_TITLE);
    o->gap_y1 = first * 8 - 2 + ht_pin_dy(HT_PIN_TITLE);
}
/* the title's sprites (hu_title_sprites): the A glyph, each joined player's icon at its slot, popping in */
static inline void ht_title_sprites(const ht_title *c, const ht_title_out *o, int t, hu_icon_fn icon, void *user)
{
    int gx, gy, g = hu_title_glyph(&gx, &gy);
    if (g >= 0) hu_glyph(g, o->glyph_x, o->glyph_y, (t / 30) % 2, 3);
    if (c->max_players < 2) return;
    for (int p = 0; p < hu_players(); p++) {
        int cx = o->slot_cx[p], cy = o->slot_cy, a = hu_player_age(p);
        if (a < 24) {
            hu_sparkle(cx + 8, cy - 14, (a / 6) & 1, 3);
            hu_sparkle(cx - 14, cy - 2, (a / 6 + 1) & 1, 3);
        }
        if (icon) icon(p, cx, cy + (a < 16 ? 12 - hu_ease_back(a, 16, 12) : 0), t, user);
    }
}

#endif
