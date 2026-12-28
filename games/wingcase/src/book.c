/*
 * Wingcase: the notebook (pages, the letter, the map), a new page, the choice of friends for a show, the jars and what comes out of them.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/wingcase/LICENSE.
 */
#include "game.h"
#include <stdio.h>
#include <string.h>

enum { TAB_PAGES, TAB_LETTER, TAB_MAP, TAB_N };
#define SUBS 3

/* ---- whose pages: the area that is shown, and its neighbours among those Tansy has been to ---- */
static const wd_area *shown(void) { return &wd_areas[G.book_area]; }
static int area_next(int a, int step)
{
    do a = (a + step + AREA_COUNT) % AREA_COUNT; while (!(G.sv.been >> a & 1));
    return a;
}
static int areas_been(void) { int n = 0; for (int a = 0; a < AREA_COUNT; a++) n += G.sv.been >> a & 1; return n; }
static const uint8_t area_word[AREA_COUNT] = {W_AREA_MEADOW, W_AREA_WOOD, W_AREA_STREAM, W_AREA_HEATH, W_AREA_TOWN};
static int area_input(int id)                           /* the two arrows under the pages */
{
    if ((id != ID_AREA_PREV && id != ID_AREA_NEXT) || areas_been() < 2) return 0;
    G.book_area = (int16_t)area_next(G.book_area, id == ID_AREA_NEXT ? 1 : -1);
    G.dirty = 1;
    sound_play(SND_PAGE, -1);
    return 1;
}

/* ---- the grid of an area's species (15 at most): places shared by the paper and the sprites ---- */
typedef struct grid { int x, y, cols, cw, ch; } grid;
static grid grid_of(void)
{
    grid g;
    if (V.tall) { g.cols = 3; g.cw = (V.uw / 3) & ~7; g.ch = V.h >= 460 ? 64 : 56; g.y = G.scene == SC_PICK ? 40 : 64; }
    else { g.cols = 5; g.cw = (V.uw / 5) & ~7; g.ch = 56; g.y = 32; }
    if (g.cw > 80) g.cw = 80;
    g.x = (V.cx - g.cw * g.cols / 2) & ~7;
    return g;
}
static void cell_xy(const grid *g, int i, int *x, int *y) { *x = g->x + i % g->cols * g->cw; *y = g->y + i / g->cols * g->ch; }

static int subs_of(int s) { return sp[s].reared ? 3 : 2; }

/* ---- opening ---- */
void book_open(int tab)
{
    if (tab >= 0) G.tab = (int16_t)tab;
    G.sel = -1;
    G.sub = 0;
    G.note = 0;
    G.back = SC_WORLD;
    G.book_area = G.sv.area;
    G.cursor = (int16_t)(G.tab == TAB_PAGES ? AREA->sp0 : ID_TAB + G.tab);
    scene_go(SC_BOOK);
    sound_play(SND_PAGE, -1);
    save_store();
}

void page_start(int s, int is_new, int learnt, int heart)
{
    G.page_sp = (int16_t)s;
    G.page_new = (int16_t)is_new;
    G.page_learnt = (int16_t)learnt;
    G.page_heart = (int16_t)heart;
    G.note = (int16_t)(G.note | is_new);
    save_store();
    fade_do(FD_SCENE, SC_PAGE);
}

void pick_start(int who, int n)
{
    int k = 0;
    G.pick_who = (int16_t)who;
    G.pick_n = 0;
    G.only = (int16_t)n;
    /* the friends of the last show, if they are enough */
    for (int i = 0; i < SH_TEAM && k < n; i++) {
        int s = G.sv.team[i], twice = 0;
        for (int j = 0; j < k; j++) twice |= G.pick[j] == s;
        if (s < SP_COUNT && G.sv.page[s] && !twice) G.pick[k++] = (uint8_t)s;
    }
    if (pages() <= n) {                                 /* nothing to choose */
        k = 0;
        for (int s = 0; s < SP_COUNT && k < n; s++) if (G.sv.page[s]) G.pick[k++] = (uint8_t)s;
        G.pick_n = (int16_t)k;
        fade_do(FD_SHOW, who);
        return;
    }
    G.pick_n = (int16_t)k;
    G.pick_full = (int16_t)(k == n);
    G.book_area = G.sv.area;
    if (!pages_in(G.book_area) || (who == WHO_NOBODY && G.tour > 1)) G.book_area = sp[G.pick[0]].area;
    if (k == n) G.book_area = sp[G.pick[0]].area;       /* the last team stands ready */
    G.cursor = (int16_t)(k == n ? ID_GO : wd_areas[G.book_area].sp0);
    scene_go(SC_PICK);
    sound_play(SND_PAGE, -1);
}

static int jar_used(int r) { return G.sv.jar[r] != JAR_NONE && G.sv.jar[r] != JAR_OUT; }
void jars_open(void)
{
    int r0 = AREA->rear0, r1 = r0 + AREA->rear_n;       /* the jars that stand here */
    G.jar = (int16_t)r0;
    while (G.jar < r1 - 1 && !jar_used(G.jar)) G.jar++;
    for (int r = r0; r < r1; r++) if (G.sv.jar[r] == JAR_READY || (G.sv.jar[r] == JAR_LARVA && !G.sv.fed[r])) { G.jar = (int16_t)r; break; }
    G.jar_msg = 0;
    G.jar_t = 0;
    G.cursor = ID_FOOD;
    scene_go(SC_JARS);
    sound_play(SND_PAGE, -1);
}
void emerge_start(int r)
{
    G.jar = (int16_t)r;
    scene_go(SC_EMERGE);
}

/* the three foods in an order of their own (the right one is not always first) */
static int food_at(int r, int i) { static const uint8_t o[5][3] = {{1, 0, 2}, {2, 1, 0}, {0, 2, 1}, {1, 2, 0}, {2, 0, 1}}; return o[r % 5][i]; }

/* ---- going on ---- */
static void book_input(void)
{
    int id = ui_input();
    if (G.sel >= 0) {                                   /* a species */
        int step = 0;
        if (id == ID_CLOSE || id == -2) { G.cursor = G.sel; G.sel = -1; G.sub = 0; G.dirty = 1; sound_play(SND_BACK, -1); return; }
        if (id == ID_PREV || (I.press & RS_BTN_L)) step = shown()->sp_n - 1;
        if (id == ID_NEXT || (I.press & RS_BTN_R)) step = 1;
        if (step) { G.sel = (int16_t)(shown()->sp0 + (G.sel - shown()->sp0 + step) % shown()->sp_n); G.sub = 0; G.dirty = 1; sound_play(SND_PAGE, -1); }
        if (id >= ID_SUBS && id < ID_SUBS + SUBS) { G.sub = (int16_t)(id - ID_SUBS); G.dirty = 1; sound_play(SND_SELECT, -1); }
        if (G.sel >= 0 && G.sv.page[G.sel]) seen_set(G.sel);
        return;
    }
    if (id == ID_CLOSE || id == -2 || (I.press & (RS_BTN_X | RS_BTN_START | RS_BTN_SELECT))) { sound_play(SND_BACK, -1); scene_go(SC_WORLD); return; }
    if (I.press & (RS_BTN_L | RS_BTN_R)) id = ID_TAB + (G.tab + (I.press & RS_BTN_R ? 1 : TAB_N - 1)) % TAB_N;
    if (area_input(id)) return;
    if (id >= ID_TRAVEL && id < ID_TRAVEL + AREA_COUNT) { sound_play(SND_DOOR, -1); fade_do(FD_TRAVEL, id - ID_TRAVEL); return; }
    if (id >= ID_TAB && id < ID_TAB + TAB_N) {
        G.tab = (int16_t)(id - ID_TAB);
        G.cursor = (int16_t)id;
        G.dirty = 1;
        sound_play(SND_PAGE, -1);
    } else if (G.tab == TAB_PAGES && id >= 0 && id < SP_COUNT) {
        G.sel = (int16_t)id;
        G.sub = 0;
        G.dirty = 1;
        G.cursor = ID_NEXT;
        if (G.sv.page[id]) seen_set(id);
        sound_play(SND_PAGE, -1);
    }
}
static void pick_input(void)
{
    int id = ui_input();
    if (id == -2 || id == ID_CLOSE) {
        sound_play(SND_BACK, -1);
        if (G.pick_n == G.only) for (int i = 0; i < G.pick_n; i++) G.sv.team[i] = G.pick[i];     /* the choice is kept */
        scene_go(SC_WORLD);
        if (G.tour > 1) tour_over(0);                   /* she leaves the tour: the row counts */
        G.tour = 0;
        return;
    }
    if (I.press & (RS_BTN_L | RS_BTN_R)) id = I.press & RS_BTN_R ? ID_AREA_NEXT : ID_AREA_PREV;
    if (area_input(id)) return;
    if (id == ID_GO && G.pick_n == G.only) { sound_play(SND_CONFIRM, -1); fade_do(FD_SHOW, G.pick_who); return; }
    if (id < 0 || id >= SP_COUNT) return;
    if (!G.sv.page[id]) { sound_play(SND_NO, -1); return; }
    for (int i = 0; i < G.pick_n; i++)
        if (G.pick[i] == id) {                          /* chosen before: out again */
            for (int j = i; j + 1 < G.pick_n; j++) G.pick[j] = G.pick[j + 1];
            G.pick_n--;
            G.dirty = 1;
            sound_play(SND_BACK, -1);
            return;
        }
    if (G.pick_n == G.only) {                           /* full: the first one makes room */
        for (int j = 0; j + 1 < G.pick_n; j++) G.pick[j] = G.pick[j + 1];
        G.pick_n--;
    }
    G.pick[G.pick_n++] = (uint8_t)id;
    G.dirty = 1;
    sound_play(SND_CONFIRM, -1);
    if (G.pick_n == G.only && G.pad_used && !G.pick_full) G.cursor = ID_GO;       /* (a full team is changed at leisure) */
}
static void jars_input(void)
{
    int id = ui_input(), r = G.jar;
    if (G.jar_t) G.jar_t--;
    if (id == -2 || id == ID_CLOSE) { sound_play(SND_BACK, -1); save_store(); scene_go(SC_WORLD); return; }
    if (id == ID_NEXT) {
        do G.jar = (int16_t)(AREA->rear0 + (G.jar - AREA->rear0 + 1) % AREA->rear_n); while (!jar_used(G.jar));
        G.jar_msg = 0;
        G.dirty = 1;
        sound_play(SND_PAGE, -1);
    }
    if (id == ID_LOOK && G.sv.jar[r] == JAR_READY) fade_do(FD_EMERGE, r);
    if (id >= ID_FOOD && id < ID_FOOD + 3 && G.sv.jar[r] == JAR_LARVA && !G.sv.fed[r]) {
        if (food_at(r, id - ID_FOOD) == 0) {
            G.sv.fed[r] = 1;
            G.jar_msg = W_FOOD_YES;
            G.jar_t = 60;
            sound_play(SND_EAT, -1);
            G.cursor = ID_CLOSE;
        } else {
            G.jar_msg = W_FOOD_NO;
            G.jar_t = 24;
            sound_play(SND_NO, -1);
        }
        G.dirty = 1;
    }
}
static void emerged(void)
{
    int s = rear_sp[G.jar], is_new = !G.sv.page[s], h;
    G.sv.jar[G.jar] = JAR_OUT;
    if (is_new) G.sv.page[s] = 2;
    h = add_half(s, 4);
    wish_caught(s);
    page_start(s, is_new, 1, h);
}
void book_update(void)
{
    if (G.scene == SC_BOOK) book_input();
    else if (G.scene == SC_PICK) pick_input();
    else if (G.scene == SC_JARS) jars_input();
    else if (G.scene == SC_EMERGE) {
        if (G.t == 90) sound_play(SND_EMERGE, -1);
        if (G.t == 100) sound_music("music/catch.mod", 0);
        if (G.t == 130) G.dirty = 1;
        if (G.t > 170 && (I.tap || (I.press & RS_BTN_A))) emerged();
    } else if (G.t == 12) {
        if (G.page_new) sound_play(SND_NEWPAGE, -1);
    } else if (G.t > 30 && (I.tap || (I.press & (RS_BTN_A | RS_BTN_B | RS_BTN_START)))) {
        sound_play(SND_PAGE, -1);
        fade_do(FD_SCENE, SC_WORLD);
    }
}

/* ---- the paper ---- */
static void paper(void)
{
    ui_fill(0, 0, rs_screen_width(), rs_screen_height(), UC_PAPER);
}
static int para_cut;                                    /* px kept free on the right (a picture); scratch */
static int para(int y, const char *head, const char *s)                       /* a small heading and its text; the next line's y */
{
    int x = V.ux0 + 8, w = V.uw - 16 - para_cut, hw = head ? ui_text(x, y, head, UC_R2) + 6 : 0;
    if (head && ui_width(s) + hw <= w) { ui_text(x + hw, y, s, UC_INK); return y + PITCH + 5; }
    if (head) y += PITCH;
    return y + ui_wrap(x, y, w, s, UC_INK, PITCH) * PITCH + 5;
}
static void tabs(void)
{
    static const uint8_t w[TAB_N] = {W_PAGES, W_LETTER, W_MAP};
    int in = !V.tall && V.w < 400 ? 24 : 0, tw = ((V.uw - 2 * in) / TAB_N) & ~7;       /* between the app's buttons */
    for (int i = 0; i < TAB_N; i++)
        ui_button(V.ux0 + in + i * tw, V.tall ? 32 : 8, tw, 24, G.tab == i ? 1 : 4, wd[w[i]], ID_TAB + i);
}
static int foot(void) { return (V.h - 40) & ~7; }

static void grid_render(int picking)
{
    grid g = grid_of();
    for (int s = shown()->sp0; s < shown()->sp0 + shown()->sp_n; s++) {
        int x, y, on = 0;
        cell_xy(&g, s - shown()->sp0, &x, &y);
        for (int i = 0; picking && i < G.pick_n; i++) on |= G.pick[i] == s;
        if (!G.sv.page[s]) {
            ui_nine(UT_BTNOFF_TL, x, y, g.cw, g.ch);
            ui_textc(x + g.cw / 2, y + g.ch / 2 - 4, "?", UC_GREY);
        } else {
            ui_nine(on ? UT_BTN3_TL : UT_CARD_TL, x, y, g.cw, g.ch);
            const char *n = sp[s].brief, *k = strchr(n, '|');     /* one line, or two */
            if (k) {
                char b[24];
                snprintf(b, sizeof b, "%.*s", (int)(k - n), n);
                ui_textc(x + g.cw / 2, y + g.ch - 22, b, UC_INK);
                ui_textc(x + g.cw / 2, y + g.ch - 22 + 10, k + 1, UC_INK2);
            } else ui_textc(x + g.cw / 2, y + g.ch - 18, n, UC_INK);
        }
        ui_hit(x, y, g.cw, g.ch, s);                    /* the empty ones too: the cursor's way has no holes */
    }
}

/* under the pages: which area, how many of its pages, the arrows to the others; x..x+w */
static void area_bar(int x, int y, int w, int h)
{
    char t[40];
    if (areas_been() < 2) return;
    snprintf(t, sizeof t, "%s %d/%d", wd[area_word[G.book_area]], pages_in(G.book_area), shown()->sp_n);
    ui_button(x, y, 32, h, 5, "<", ID_AREA_PREV);
    ui_button(x + w - 32, y, 32, h, 5, ">", ID_AREA_NEXT);
    ui_textc(x + w / 2, y + h / 2 - 4, t, pages_in(G.book_area) == shown()->sp_n ? UC_G2 : UC_INK);
}

/* its first plant, in the paper's colours: twice as large when it is small; the feet at y */
static void plant_draw(int s, int cx, int y)
{
    int k = 0;
    while (!(sp[s].plants >> k & 1)) k++;
    const pl_pic *p = &pl_pics[k];
    int z = p->w <= 16 ? 2 : 1, half = p->h * z > y - 38 ? 2 : 1;       /* (a tall tree: every other line) */
    if (half > 1 && z > 1) z = half = 1;
    for (int j = 0; j < p->h; j += half)
        for (int i = 0; i < p->w; i += half) {
            if (half > 1) {
                int c = pl_px[p->at + j * p->w + i];
                if (c) ui_pixel(cx + (i - p->w / 2) / 2, y - (p->h - j) / 2, c);
                continue;
            }
            int c = pl_px[p->at + j * p->w + i];
            if (c) ui_fill(cx - p->w * z / 2 + i * z, y - (p->h - j) * z, z, z, c);
        }
}
static void species_render(int s)
{
    int mid = V.cx, y, f = foot();
    if (!G.sv.page[s]) {
        ui_textc(mid, 24, wd[W_UNKNOWN], UC_INK2);
        plant_draw(s, mid, V.tall ? 130 : 104);
        para(V.tall ? 150 : 114, wd[W_TIP], sp[s].hint);
    } else {
        int n = subs_of(s), bw = (V.uw / n) & ~7;
        static const uint8_t w[SUBS] = {W_IN_NATURE, W_MOVES_HEAD, W_GROW};
        ui_floor(f - 32);
        ui_textc(mid, 10, sp[s].name, UC_INK);
        ui_textc(mid, 22, sp[s].latin, UC_INK2);
        y = V.tall ? 108 : 34;
        if (G.sub == 0) {
            if (!V.tall) {                              /* a wide screen: the picture beside the text */
                y = 36;
                para_cut = 76;
                y = para(y, wd[W_SIZE], sp[s].size);
                y = para(y, wd[W_WHERE], sp[s].where);
                y = para(y, wd[W_WHEN], sp[s].when);
                y = para(y, NULL, sp[s].fact);
                para_cut = 0;
            } else {
                y = para(y, wd[W_SIZE], sp[s].size);
                y = para(y, wd[W_WHERE], sp[s].where);
                y = para(y, wd[W_WHEN], sp[s].when);
                y = para(y, wd[W_FOOD], sp[s].food);
                y = para(y + 4, NULL, sp[s].fact);
            }
        } else if (G.sub == 1) {
            y = V.tall ? 124 : 48;
            for (int i = 0; i < 4; i++) {
                const mv_def *m = &mv[sp[s].moves[i]];
                int on = i < 3 || G.sv.half[s] >= 2;
                ui_text(V.ux0 + 28, y, on ? m->name : "?", on ? UC_INK : UC_GREY);
                if (V.tall && on) y += ui_wrap(V.ux0 + 28, y + PITCH, V.uw - 32, m->text, UC_INK2, PITCH) * PITCH;
                y += PITCH + 7;
            }
            if (sp[s].trait) {
                ui_text(V.ux0 + 8, y, tr[sp[s].trait].name, UC_B2);
                ui_wrap(V.ux0 + 8, y + PITCH, V.uw - 16, tr[sp[s].trait].text, UC_INK, PITCH);
            }
        } else {
            static const uint8_t st[3] = {W_EGG, W_LARVA, W_PUPA};
            const char *t[3] = {sp[s].egg, sp[s].larva, sp[s].pupa};
            y = V.tall ? 48 : 36;
            for (int i = 0; i < 3; i++) {
                int h = sp[s].nymph && i ? (i == 1 ? W_NYMPH : W_SKIN) : st[i], x = V.ux0 + 48, w2 = V.uw - 56;
                ui_text(x, y, wd[h], UC_R2);
                int l = ui_wrap(x, y + PITCH, w2, t[i], UC_INK, PITCH);
                y += V.tall ? (l > 4 ? l * PITCH + 24 : 72) : l * PITCH + 16 < 40 ? 40 : l * PITCH + 16;
            }
            if (V.tall) ui_textc(mid, y + 2, sp[s].time, UC_INK2);
        }
        ui_floor(9999);
        for (int i = 0; i < n; i++) ui_button(V.ux0 + i * bw, f - 32, bw, 24, G.sub == i ? 1 : 4, wd[w[i]], ID_SUBS + i);
    }
    int bw = (V.uw / 3) & ~7;
    ui_button(V.ux0, f, bw, 32, 5, "<", ID_PREV);
    ui_button(V.ux0 + bw, f, V.uw - 2 * bw, 32, 5, wd[W_BACK], ID_CLOSE);
    ui_button(V.ux1 - bw, f, bw, 32, 5, ">", ID_NEXT);
}

/* the other places: who was won over, and what the last one asks for */
static void place_render(void)
{
    static const uint8_t w[AREA_COUNT] = {0, W_PLACE_WOOD, W_PLACE_STREAM, W_PLACE_HEATH, W_PLACE_TOWN};
    int x = V.ux0 + 12, y = V.tall ? 76 : 40, n = 0, all = 0;
    uint64_t set = 0;
    char b[24];
    ui_text2(V.cx, y, wd[area_word[G.sv.area]], UC_G2);
    y += V.tall ? 34 : 24;
    ui_text(x, y, wd[W_PLACE_PEOPLE], UC_R2);
    y += PITCH + 6;
    for (int i = 0; i < AREA->who_n && i < 4; i++) {
        int on = G.sv.tale[G.sv.area] >> (AREA->beat[i] - 1) & 1, cx = V.tall ? x : x + i % 4 * 84, cy = V.tall ? y + i * 24 : y;
        ui_text(cx + 20, cy, on || (G.sv.met >> (AREA->who0 + i) & 1) ? who_name[AREA->who0 + i] : "?", on ? UC_B2 : UC_GREY);
        ui_fill(cx, cy + 11, V.tall ? 120 : 76, 1, UC_RULE);
        if (on) ui_fill(cx + 6, cy + 2, 6, 6, UC_G2);
    }
    y += V.tall ? AREA->who_n * 24 + 12 : 28;
    if (!place_progress(&set, &n, &all)) return;
    snprintf(b, sizeof b, ": %d / %d", n, all);
    ui_text(x + ui_text(x, y, wd[w[G.sv.area]], UC_INK), y, b, n == all ? UC_G2 : UC_R2);
    y += PITCH + 6;
    for (int s = 0, k = 0; s < SP_COUNT; s++) {         /* by name: what to look for */
        if (!(set >> s & 1)) continue;
        int cx = V.tall ? x : x + (k & 1) * 170, cy = V.tall ? y + k * 18 : y + k / 2 * 16;
        ui_text(cx + 20, cy, sp[s].name, G.sv.page[s] ? UC_B2 : UC_INK2);
        if (G.sv.page[s]) ui_fill(cx + 6, cy + 2, 6, 6, UC_G2);
        k++;
    }
}
static void letter_render(void)
{
    if (G.sv.area != AREA_MEADOW) { place_render(); return; }
    static const char *const n[5] = {"Sorrel", "Fern", "Reed", "Clover", "Moss"};
    int x = V.ux0 + 12, y = V.tall ? 76 : 40, w = V.uw - 24;
    char b[24];
    ui_text(x, y, wd[W_LETTER_1], UC_INK);
    y += PITCH + 4;
    y += ui_wrap(x, y, w, wd[W_LETTER_2], UC_INK, PITCH) * PITCH + (V.tall ? 12 : 6);
    int n15 = pages_in(AREA_MEADOW);
    snprintf(b, sizeof b, ": %d / %d", n15 < PAGES_MAYOR ? n15 : PAGES_MAYOR, PAGES_MAYOR);
    ui_text(x + ui_text(x, y, wd[W_LETTER_3], UC_INK), y, b, n15 >= PAGES_MAYOR ? UC_G2 : UC_R2);
    y += V.tall ? 24 : 16;
    for (int i = 0; i < 5; i++) {
        int on = !i || (G.sv.signs >> (i - 1) & 1), cx = V.tall ? x : x + (i % 3) * 90, cy = V.tall ? y + i * 26 : y + i / 3 * 26;
        if (on) ui_text(cx + 20, cy, n[i], UC_B2);
        ui_fill(cx, cy + 11, V.tall ? 120 : 80, 1, UC_RULE);
    }
    y += V.tall ? 5 * 26 + 12 : 56;
    ui_textc(V.cx, y, wd[W_LETTER_4], G.sv.won ? UC_G2 : UC_R2);
}

static int map_x(void) { return V.tall ? (V.cx - AREA->w) & ~7 : V.ux0; }
static int map_y(void) { return V.tall ? 80 : 34; }
static void map_render(void)
{
    int x0 = map_x(), y0 = map_y();
    for (int y = 0; y < AREA->zones[0].h; y++)
        for (int x = 0; x < AREA->w; x++) ui_fill(x0 + x * 2, y0 + y * 2, 2, 2, AREA->mini[y * AREA->w + x]);
    /* red: a plant where somebody not met yet sits at this hour */
    int new_ = 0, one = goal_sp();
    if (one >= 0 && !(sp[one].hours & hour_bit())) one = -1;      /* (the one the goal names; else all) */
    for (int i = 0; i < AREA->plants_n && G.sv.step >= ST_COLLECT; i++)
        for (int s = AREA->sp0; s < AREA->sp0 + AREA->sp_n && plant_on(i); s++)
            if (!G.sv.page[s] && (one < 0 || s == one) && (sp[s].plants >> AREA->plants[i].kind & 1) && (sp[s].hours & hour_bit())) {
                ui_fill(x0 + AREA->plants[i].x * 2 - 1, y0 + AREA->plants[i].y * 2 - 1, 4, 4, UC_WHITE);
                ui_fill(x0 + AREA->plants[i].x * 2, y0 + AREA->plants[i].y * 2, 2, 2, UC_R2);
                new_ = 1;
                break;
            }
    int x = V.tall ? V.ux0 + 8 : x0 + AREA->w * 2 + 12, w = V.tall ? V.uw - 16 : V.ux1 - x, y = V.tall ? y0 + AREA->zones[0].h * 2 + 10 : y0 + 4;
    y += ui_wrap(x, y, w, ui_fmt(wd[goal_word()], goal_number()), UC_INK, PITCH) * PITCH + 6;
    int others = areas_been() - 1;
    if (new_) y += ui_wrap(x, y, w, wd[W_MAP_NOTE], UC_R2, PITCH) * PITCH + 6;
    if (!others) return;
    y = V.tall ? (foot() - 80) & ~7 : (foot() - 8 - others * 24) & ~7;     /* to the tents of the other places */
    ui_text(x, y - 11, wd[W_TRAVEL], UC_B2);
    int bw = V.tall ? (V.uw / 2) & ~7 : w > 104 ? 104 : w & ~7;
    for (int a = 0, k = 0; a < AREA_COUNT; a++) {
        if (!(G.sv.been >> a & 1) || a == G.sv.area) continue;
        if (V.tall) ui_button(V.ux0 + (k & 1) * bw, y + k / 2 * 32, bw, 32, 3, wd[area_word[a]], ID_TRAVEL + a);
        else ui_button((x + 7) & ~7, y + k * 24, bw, 24, 3, wd[area_word[a]], ID_TRAVEL + a);
        k++;
    }
}

static void jar_render(void)
{
    int r = G.jar, s = rear_sp[r], j = G.sv.jar[r], cx = V.cx, f = foot(), top = V.tall ? 70 : 28;
    static const uint8_t st[5] = {0, W_EGG, W_LARVA, W_PUPA, W_PUPA};
    int h = sp[s].nymph && j >= JAR_LARVA ? W_NYMPH : st[j];
    ui_textc(cx, V.tall ? 32 : 12, wd[h], UC_INK);
    /* a glass jar */
    ui_fill(cx - 34, top, 68, 76, UC_B1);
    ui_fill(cx - 32, top + 2, 64, 72, UC_WHITE);
    ui_fill(cx - 38, top - 6, 76, 8, UC_Y2);
    ui_fill(cx - 36, top - 4, 72, 3, UC_Y1);
    ui_fill(cx - 28, top + 10, 2, 40, UC_B1);
    int y = top + 88;
    ui_floor(f);
    if (j == JAR_EGG) y = para(y, NULL, sp[s].egg);
    else if (j == JAR_LARVA) y = para(y, NULL, sp[s].larva);
    else y = para(y, NULL, sp[s].nymph ? sp[s].larva : sp[s].pupa);
    const char *m = G.jar_msg ? wd[G.jar_msg] : j == JAR_EGG ? wd[W_JAR_EGG] : j == JAR_LARVA ? wd[G.sv.fed[r] ? W_JAR_FULL : W_FOOD_ASK]
                    : j == JAR_PUPA ? wd[W_JAR_PUPA] : wd[W_JAR_READY];
    ui_wrap(V.ux0 + 8, y, V.uw - 16, m, G.jar_msg == W_FOOD_NO ? UC_R2 : G.jar_msg ? UC_G2 : UC_B2, PITCH);
    ui_floor(9999);
    y = (y + (V.tall ? 24 : 12) + 7) & ~7;
    if (j == JAR_LARVA && !G.sv.fed[r]) {
        if (V.tall) for (int i = 0; i < 3; i++) ui_button(V.ux0 + 16, y + i * 40, V.uw - 32, 32, 3, sp[s].eat[food_at(r, i)], ID_FOOD + i);
        else for (int i = 0; i < 3; i++) ui_button(V.ux0 + i * ((V.uw / 3) & ~7), y, (V.uw / 3) & ~7, 32, 3, sp[s].eat[food_at(r, i)], ID_FOOD + i);
    }
    if (j == JAR_READY) ui_button(V.ux0 + 32, y, V.uw - 64, 32, 1, wd[W_JAR_OPEN], ID_LOOK);
    int used = 0;
    for (int i = AREA->rear0; i < AREA->rear0 + AREA->rear_n; i++) used += jar_used(i);
    int bw = (V.uw / 2) & ~7;
    ui_button(V.ux0, f, used > 1 ? bw : V.uw, 32, 5, wd[W_BACK], ID_CLOSE);
    if (used > 1) ui_button(V.ux0 + bw, f, V.uw - bw, 32, 5, wd[W_JAR_NEXT], ID_NEXT);
}

void book_render(void)
{
    paper();
    int f = foot();
    if (G.scene == SC_PAGE) {
        int s = G.page_sp, y = V.tall ? 200 : 128;
        const char *t = wd[G.page_new ? W_CAUGHT : W_CAUGHT_AGAIN];
        ui_text2(V.cx, V.tall ? 60 : 12, t, UC_G2);
        ui_textc(V.cx, y, sp[s].name, UC_INK);
        ui_textc(V.cx, y + 13, sp[s].latin, UC_INK2);
        y += 48;
        if (G.page_new) y = para(y, NULL, sp[s].hello);
        if (G.page_heart) y = para(y, NULL, wd[W_HEART]);
        if (G.page_heart == 2) para(y, wd[W_LEARNT], mv[sp[s].moves[3]].name);
        return;
    }
    if (G.scene == SC_EMERGE) {
        if (G.t >= 130) ui_wrap(V.ux0 + 8, V.tall ? 300 : 170, V.uw - 16, wd[W_OUT], UC_INK, PITCH);
        return;
    }
    if (G.scene == SC_JARS) { jar_render(); return; }
    if (G.scene == SC_PICK) {
        if (G.pick_who == WHO_NOBODY && V.tall) ui_textc(V.cx, 6, ui_fmt(wd[W_TOUR_ROW], G.tour), UC_B2);
        ui_text(V.ux0 + 8, V.tall && G.pick_who == WHO_NOBODY ? 17 : 12, ui_fmt(wd[W_CHOOSE_N], G.only), UC_INK);
        if (V.tall && G.sv.area != AREA_MEADOW && G.book_area == G.sv.area && G.pick_who != WHO_NOBODY) ui_textc(V.cx, V.h - 92, wd[W_AT_HOME], UC_B2);
        grid_render(1);
        int x = V.ux0, w = V.uw;
        if (V.tall) area_bar(V.ux0, f - 40, V.uw, 32);
        else if (areas_been() > 1) { area_bar(x, f, 136, 32); x += 136; w -= 136; }
        int bw = (w / 3) & ~7;
        ui_button(x, f, bw, 32, 5, wd[W_BACK], ID_CLOSE);
        ui_button(x + bw, f, w - bw, 32, G.pick_n == G.only ? 3 : 4, wd[W_START_SHOW], ID_GO);
        return;
    }
    if (G.sel >= 0) { species_render(G.sel); return; }
    if (G.tab == TAB_PAGES) grid_render(0);
    else if (G.tab == TAB_LETTER) letter_render();
    else map_render();
    tabs();
    int side = !V.tall && (G.tab == TAB_MAP || (G.tab == TAB_PAGES && areas_been() > 1));
    if (G.tab == TAB_PAGES) area_bar(V.ux0, V.tall ? f - 40 : f, V.tall ? V.uw : 168, 32);
    ui_button(side ? V.ux1 - 96 : (V.cx - 48) & ~7, f, 96, 32, 5, wd[W_CLOSE], ID_CLOSE);
}

/* ---- the sprites on the paper ---- */
static int fam_icon(int f) { return f == FAM_STRENGTH ? SPR_FAM_STRENGTH : f == FAM_DISPLAY ? SPR_FAM_DISPLAY : f == FAM_SPEED ? SPR_FAM_SPEED : SPR_FAM_REST; }
static void grid_draw(int picking)
{
    grid g = grid_of();
    field_load(G.book_area);
    for (int s = shown()->sp0; s < shown()->sp0 + shown()->sp_n; s++) {
        int x, y;
        if (!G.sv.page[s]) continue;
        cell_xy(&g, s - shown()->sp0, &x, &y);
        spr_field(s * 4 + ((G.t / 24 + s) & 1), x + g.cw / 2 - 8, y + (V.tall ? 10 : 8), 3, 0);
        if (picking) {
            for (int i = 0; i < G.pick_n; i++) if (G.pick[i] == s) spr(SPR_TICK, x + g.cw - 18, y + 2, 3, 0);
            if (V.tall || g.cw >= 64) {                 /* what it is best at: the family of its strongest move */
                int m = 0;
                for (int i = 1; i < 3; i++) if (mv[sp[s].moves[i]].power > mv[sp[s].moves[m]].power) m = i;
                spr(fam_icon(mv[sp[s].moves[m]].fam), x + 2, y + 4, 3, 0);
            }
        } else if (!seen_page(s)) spr(SPR_SPARKLE + (G.t / 10 & 1), x + g.cw - 14, y + 6, 3, 0);
        if (V.tall && g.ch >= 64) heart_pips(x + g.cw / 2 - 14, y + 29, G.sv.half[s]);
    }
}
void book_draw(void)
{
    if (G.scene == SC_PAGE) {
        int s = G.page_sp, y = V.tall ? 108 : 52, k = (int)G.t;
        big_load(0, s);
        dyn(0, (k / 30 % 4 == 3 ? 2 : k / 30 & 1) * 64, V.cx - 32, y + (k < 12 ? 12 - k : 0), 64, 64, 3, 0);
        if (G.page_new) for (int i = 0; i < 4; i++) spr(SPR_SPARKLE + ((k / 8 + i) & 1), V.cx - 56 + i * 34 + (i > 1 ? 6 : 0), y + (i * 37) % 50, 3, 0);
        heart_pips(V.cx - 14, y + (V.tall ? 122 : 104), G.sv.half[s]);
        if (k > 30) spr(SPR_TICK, V.x1 - 28, V.h - 28 + bob(k, 30, 1), 3, 0);
        return;
    }
    if (G.scene == SC_EMERGE) {
        int s = rear_sp[G.jar], t = (int)G.t, y = V.tall ? 180 : 70;
        stage_load(G.jar);
        big_load(0, s);
        if (t < 100) dyn(1, 2 * 16, V.cx - 16 + (t > 40 ? bob(t, 8, 1) : 0), y + 16, 32, 32, 3, 0);
        else {
            dyn(0, (t < 130 ? 0 : t / 20 & 1 ? 2 : 0) * 64, V.cx - 32, y - (t > 130 ? bob(t, 50, 3) : 0), 64, 64, 3, 0);
            for (int i = 0; i < 6; i++) spr(SPR_SPARKLE + ((t / 6 + i) & 1), V.cx - 60 + i * 22, y - 6 + (i * 29 + t / 2) % 76, 3, 0);
        }
        return;
    }
    if (G.scene == SC_JARS) {
        int r = G.jar, j = G.sv.jar[r], top = V.tall ? 70 : 28, s = rear_sp[r];
        int k = j == JAR_EGG ? 0 : j == JAR_LARVA ? 1 : sp[s].nymph ? 1 : 2, x = V.cx - 16;
        stage_load(r);
        if (G.jar_t && G.jar_msg == W_FOOD_NO) x += (G.jar_t & 4) ? 2 : -2;
        if (j == JAR_READY) x += bob(G.t, 8, 1);
        dyn(1, k * 16, x, top + 34 - (G.jar_t && G.jar_msg == W_FOOD_YES ? bob(G.jar_t, 10, 2) : 0), 32, 32, 3, 0);
        if (G.jar_t && G.jar_msg == W_FOOD_YES) for (int i = 0; i < 3; i++) spr(SPR_LEAFPUFF + (G.jar_t / 5 % 3), V.cx - 14 + i * 12, top + 24 - G.jar_t / 6, 3, 0);
        if (j == JAR_LARVA && G.sv.fed[r] && s != SP_ANTLION && s != SP_MANTIS && s != SP_DRAGONFLY && s != SP_LADYBIRD) spr(SPR_YOUNGLEAF, V.cx + 10, top + 52, 3, 0);
        return;
    }
    if (G.scene == SC_PICK) {
        grid_draw(1);
        for (int i = 0; i < G.pick_n; i++) spr_field(G.pick[i] * 4 + (G.t / 24 & 1), V.ux1 - 8 - (G.only - i) * 20, V.tall ? 14 : 7, 3, 0);      /* the team */
        return;
    }
    if (G.sel >= 0) {
        int s = G.sel;
        if (!G.sv.page[s]) return;
        if (G.sub < 2) {
            big_load(0, s);
            dyn(0, (G.sub ? 2 : G.t / 30 & 1) * 64, V.tall ? V.cx - 32 : V.ux1 - 76, V.tall ? 38 : 44, 64, 64, 3, 0);
        }
        if (G.sub == 1) {
            int y = V.tall ? 124 : 48;
            heart_pips(V.tall ? V.cx + 44 : V.cx - 14, V.tall ? 66 : 36, G.sv.half[s]);
            for (int i = 0; i < 4; i++) {
                const mv_def *m = &mv[sp[s].moves[i]];
                int on = i < 3 || G.sv.half[s] >= 2;
                spr(on ? fam_icon(m->fam) : SPR_FAM_ANY, V.ux0 + 6, y - 4, 3, 0);
                if (V.tall && on) y += ui_lines(V.uw - 32, m->text) * PITCH;
                y += PITCH + 7;
            }
        }
        if (G.sub == 2) {
            const char *t[3] = {sp[s].egg, sp[s].larva, sp[s].pupa};
            int y = V.tall ? 48 : 36;
            stage_load(sp[s].reared - 1);
            for (int i = 0; i < 3; i++) {
                int l = ui_lines(V.uw - 56, t[i]);
                dyn(1, i * 16, V.ux0 + 6, y + 2, 32, 32, 3, 0);
                y += V.tall ? (l > 4 ? l * PITCH + 24 : 72) : l * PITCH + 16 < 40 ? 40 : l * PITCH + 16;
            }
        }
        return;
    }
    if (G.tab == TAB_PAGES) grid_draw(0);
    if (G.tab == TAB_MAP) {
        int gx, gy, x = (G.hx >> 8) / 8, y = (G.hy >> 8) / 8;
        if (G.zone) { x = 46 * 2; y = 62 * 2; }         /* in the station */
        spr(SPR_RINGDOT + (G.t / 16 & 1), map_x() + x - 4, map_y() + y - 4, 3, 0);
        if (goal_pos(&gx, &gy) && !G.zone) spr(SPR_GOAL, map_x() + gx / 8 - 8, map_y() + gy / 8 - 18 + bob(G.t, 30, 1), 3, RS_SPR_VFLIP);
    }
}
