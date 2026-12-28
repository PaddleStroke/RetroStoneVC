/*
 * Wingcase: the scenes, the input, the save, the options, the save states.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/wingcase/LICENSE.
 *
 * Options (--opt key=value on the desktop runners):
 *   bot=1          the test player plays the whole story through the pad (bot.c); botstop=S stops it at the story's step S
 *   seed=N         the dice (default: the frame of the first press)
 *   scene=NAME     starts in a test scene: free (all pages, free play), night, room, book, show, bigshow, pick, jars, catch, page, end
 *   sp=N           the species of the scenes catch, page and book;  sub=N, tab=N the notebook's part
 *   dump=1         logs the state at exit;  music=0, sound=0;  touch=1 shows the touch signs
 */
#include "game.h"
#include "house_ui.h"
#include "house_audio.h"
#include <stddef.h>
#include <stdio.h>
#include <string.h>

game G;
input I;
static int opt_thumb, opt_bot, opt_music, opt_sound, opt_seed, opt_sweep, sweep_i;
static void sweep(void);
static uint16_t bot_was;                                /* the test player's buttons the frame before */
static int16_t finger_x, finger_y;                      /* where the finger went down: another one is another finger */
static int16_t stick_x, stick_y, stick_on, last_x, last_y;      /* the drag's anchor: it follows a thumb that goes far */

int opt(int which) { return which == OPT_BOT ? opt_bot : which == OPT_MUSIC ? opt_music : opt_sound; }

/* ---- the save: one notebook, written at every event and every 25 seconds ---- */
static const char MAGIC[5] = "WING";
#define SAVE_VERSION 2
typedef struct save1 {                                  /* the save of version 1 (the meadow alone): read, never written */
    char magic[4];
    uint8_t version, step, signs, won;
    uint16_t x, y, clock, days;
    uint8_t dir, flags, page[15], half[15], jar[5], fed[5];
    uint16_t jar_t[5];
    uint8_t team[3];
    uint16_t met, shows, catches, flown;
    uint32_t frames;
    uint16_t seen, walked;
    uint32_t sum;
} save1;
static uint32_t sum_of(const void *s, size_t n)
{
    const uint8_t *p = (const uint8_t *)s;
    uint32_t h = 2166136261u;
    for (size_t i = 0; i < n; i++) h = (h ^ p[i]) * 16777619u;
    return h;
}
static uint32_t save_sum(const save *s) { return sum_of(s, offsetof(save, sum)); }
static int save_old(save *s)
{
    save1 o;
    memcpy(&o, rs_sram(), sizeof o);
    if (memcmp(o.magic, MAGIC, 4) || o.version != 1 || o.sum != sum_of(&o, offsetof(save1, sum))) return 0;
    memset(s, 0, sizeof *s);
    s->step = o.step; s->signs = o.signs; s->won = o.won;
    s->x = o.x; s->y = o.y; s->clock = o.clock; s->days = o.days;
    s->dir = o.dir; s->flags = o.flags;
    s->been = 1 << AREA_MEADOW;
    memcpy(s->page, o.page, sizeof o.page);
    memcpy(s->half, o.half, sizeof o.half);
    memcpy(s->jar, o.jar, sizeof o.jar);
    memcpy(s->fed, o.fed, sizeof o.fed);
    memcpy(s->jar_t, o.jar_t, sizeof o.jar_t);
    memcpy(s->team, o.team, sizeof o.team);
    s->met = o.met; s->shows = o.shows; s->catches = o.catches; s->flown = o.flown;
    s->frames = o.frames; s->seen[0] = o.seen; s->walked = o.walked;
    return 1;
}
void save_store(void)
{
    G.save_t = 0;
    memcpy(G.sv.magic, MAGIC, 4);
    G.sv.version = SAVE_VERSION;
    G.sv.x = (uint16_t)(G.hx >> 8);
    G.sv.y = (uint16_t)(G.hy >> 8);
    G.sv.sum = save_sum(&G.sv);
    memcpy(rs_sram(), &G.sv, sizeof G.sv);
    rs_sram_commit();
    G.has_save = 1;
}
/* a save is only taken when every value in it makes sense: a broken one must not break the game */
static int save_read(save *s)
{
    memcpy(s, rs_sram(), sizeof *s);
    if ((memcmp(s->magic, MAGIC, 4) || s->version != SAVE_VERSION || s->sum != save_sum(s)) && !save_old(s)) return 0;
    if (s->step > ST_DONE || s->clock >= 24 * 60 || s->dir > DIR_RIGHT) return 0;
    for (int i = 0; i < SP_COUNT; i++) if (s->half[i] > HALF_MAX) return 0;
    for (int i = 0; i < REAR_COUNT; i++) if (s->jar[i] > JAR_OUT) return 0;
    for (int i = 0; i < SH_TEAM; i++) if (s->team[i] >= SP_COUNT) return 0;
    if (s->area >= AREA_COUNT || s->wish > SP_COUNT || !(s->been >> s->area & 1)) return 0;
    return 1;
}
static void save_use(const save *s)
{
    int cx, cy;
    G.sv = *s;
    if (cell_solid(s->x >> 4, s->y >> 4)) {             /* the map has changed since: the tent */
        area_camp(s->area, &cx, &cy);
        G.sv.x = (uint16_t)(cx * 16 + 8);
        G.sv.y = (uint16_t)(cy * 16 + 13);
    }
    s = &G.sv;
    G.hx = s->x * 256;
    G.hy = s->y * 256;
    memset(G.bugs, 0, sizeof G.bugs);
    G.goal_shown = -1;
    world_enter();
}

int pages(void)
{
    int n = 0;
    for (int i = 0; i < SP_COUNT; i++) n += G.sv.page[i] != 0;
    return n;
}
int seen_page(int s) { return G.sv.seen[s >> 5] >> (s & 31) & 1; }
void seen_set(int s) { G.sv.seen[s >> 5] |= 1u << (s & 31); }
int names(void)
{
    int n = 0;
    for (int i = 0; i < 4; i++) n += G.sv.signs >> i & 1;
    return n;
}
/* 0: no whole heart more; 1: one; 2: the first one, with the fourth move */
int add_half(int s, int n)
{
    int was = G.sv.half[s];
    G.sv.half[s] = (uint8_t)(was + n > HALF_MAX ? HALF_MAX : was + n);
    return was / 2 == G.sv.half[s] / 2 ? 0 : was < 2 ? 2 : 1;
}

/* ---- scenes ---- */
void scene_go(int s)
{
    G.scene = (uint8_t)s;
    G.t = 0;
    G.dirty = 1;
    G.nhits = 0;
    if (s == SC_WORLD) { G.still_t = 0; G.cursor = 0; G.tg.kind = TG_NONE; }
    stick_on = -1;                                      /* a finger that is down goes up before it counts again */
}
void fade_do(int what, int arg)
{
    if (G.fade_to) return;
    G.fade_to = 1;
    G.fade_what = (uint8_t)what;
    G.fade_arg = (int16_t)arg;
}
static void after_page(void)
{
    if (G.sv.step == ST_FERN && G.page_sp == SP_LADYBIRD && G.page_new) { scene_go(SC_WORLD); talk_start(TK_AUNT_FIRST, AF_NONE, 0); return; }
    scene_go(SC_WORLD);
}
static void fade_act(void)
{
    int a = G.fade_arg;
    switch (G.fade_what) {
    case FD_SCENE:
        if (a == SC_PAGE) sound_music("", 0);
        if (G.scene == SC_PAGE && a == SC_WORLD) after_page();
        else if (G.scene == SC_SHOW) { int won = G.sh.s.result == SHOW_WON; scene_go(SC_WORLD); show_over(won); }
        else if (G.scene == SC_END && a == SC_WORLD && G.chapter == AREA_TOWN) { scene_go(SC_WORLD); talk_start(TK_FINALE, AF_END, 0); }
        else scene_go(a);
        break;
    case FD_DOOR: world_door(a); scene_go(SC_WORLD); break;
    case FD_SLEEP: world_sleep(); scene_go(SC_WORLD); toast(is_night() ? W_NIGHT_FALLS : W_MORNING, -1); break;
    case FD_CATCH: catch_start(a < 0 ? G.lift_sp : G.bugs[a].sp, a); if (a < 0) G.c.plant = AREA->plants[G.stone_i].kind; break;
    case FD_GATE: world_gate(a); break;
    case FD_TRAVEL: { int x, y; area_camp(a, &x, &y); area_go(a, x, y); break; }
    case FD_SHOW: stump_start(a); break;
    case FD_EMERGE: emerge_start(a); break;
    case FD_NEW:
        world_new();
        world_enter();
        scene_go(SC_WORLD);
        break;
    default: break;
    }
}
static void fade_step(void)
{
    if (G.fade_to) {
        G.fade += 2;
        if (G.fade >= 16) { G.fade = 15; G.fade_to = 0; fade_act(); }
    } else if (G.fade) G.fade = (uint8_t)(G.fade > 2 ? G.fade - 2 : 0);
}

void talk_start(int id, int after, int arg)
{
    G.talk = (int16_t)id;
    G.line = 0;
    G.line_t = 0;
    G.after = (int16_t)after;
    G.after_arg = (int16_t)arg;
    G.cursor = 1;
    scene_go(SC_TALK);
    sound_play(SND_TALK, -1);
}
static void talk_update(void)
{
    int last = tk_first[G.talk] + G.line + 1 == tk_first[G.talk + 1], ask = talk_asks(), yes = 0;
    G.line_t++;
    if (G.line_t < 10) return;
    if (ask) {
        int id = ui_input();
        if (id == -1) return;
        yes = G.after == AF_QUIZ && id > 0 ? id : id == 1;
        if (yes && G.after == AF_QUIZ) sound_play(SND_SELECT, -1);
        else sound_play(yes ? SND_CONFIRM : SND_BACK, -1);
    } else if (!I.tap && !(I.press & (RS_BTN_A | RS_BTN_B | RS_BTN_START))) return;
    if (!last) {
        G.line++;
        G.line_t = 0;
        G.dirty = 1;
        sound_play(SND_TALK, -1);
        return;
    }
    scene_go(SC_WORLD);
    world_after(G.after, G.after_arg, yes);
}

static void start_update(void)
{
    int id = ui_input();
    if (id == -2) {
        if (G.sub) { G.sub = 0; G.dirty = 1; } else scene_go(SC_TITLE);
        sound_play(SND_BACK, -1);
        return;
    }
    if (id < 0) return;
    sound_play(SND_CONFIRM, -1);
    if (id == 1) {
        scene_go(SC_WORLD);
        world_enter();
        if (G.sv.won && !(G.sv.flags & SV_ENDED)) talk_start(TK_ENDING, AF_END, 0);     /* quit before the end: here it is */
        else if (all_done() && !(G.sv.flags & SV_FINALE)) talk_start(TK_FINALE, AF_END, 0);
    }
    else if (id == 2) { G.sub = 1; G.cursor = 3; G.dirty = 1; }
    else if (id == 3) { G.sub = 0; G.cursor = 1; G.dirty = 1; }
    else fade_do(FD_NEW, 0);
}
static void title_update(void)
{
    int ev = hu_title_update();
    if (!(ev & HU_TITLE_START) && !I.tap && !(opt_bot && G.t > 30)) return;
    if (!opt_seed) rs_rng_seed(&G.rng, G.rng.s ^ rs_frame_count() * 2654435761u);
    sound_play(SND_CONFIRM, -1);
    if (G.has_save) { G.sub = 0; G.cursor = 1; scene_go(SC_START); return; }
    fade_do(FD_NEW, 0);
}

/* ---- input: the pad (or the test player), and one thumb ---- */
static void input_read(void)
{
    memset(&I, 0, sizeof I);
    I.held = rs_pad(0);
    I.press = rs_pad_pressed(0);
    if (opt_bot && opt_thumb && G.scene == SC_CATCH) {  /* the test player with a finger: on the insect, but behind it */
        G.bot_t++;
        bot_thumb(opt_thumb);
        return;
    }
    if (opt_bot && G.scene != SC_TITLE) {
        uint16_t b = bot_pad();
        I.held = b;
        I.press = (uint16_t)(b & ~bot_was);
        bot_was = b;
        G.pad_used = 1;
        return;
    }
    if (I.press) { if (!G.pad_used) G.dirty = 1; G.pad_used = 1; }
    int x, y;
    if (rs_touch_tap(&x, &y)) { I.tap = 1; I.tx = x; I.ty = y; }
    const rs_touch_point *p = rs_touch_first();
    if (I.tap || p) { if (G.pad_used) G.dirty = 1; G.pad_used = 0; }
    if (!p) { stick_on = 0; return; }
    int other = p->x0 != finger_x || p->y0 != finger_y;
    finger_x = p->x0;
    finger_y = p->y0;
    if (p->pressed || !stick_on || (stick_on > 0 && other)) {
        if (stick_on < 0 && !p->pressed) return;
        stick_on = 1;
        stick_x = last_x = p->x;
        stick_y = last_y = p->y;
        I.pressed = 1;
    }
    if (stick_on < 0) return;
    I.down = 1;
    I.x = p->x;
    I.y = p->y;
    I.mx = p->x - last_x;
    I.my = p->y - last_y;
    last_x = p->x;
    last_y = p->y;
    /* the anchor stays within 40 px of the thumb: turning back works at once */
    int dx = p->x - stick_x, dy = p->y - stick_y;
    if (dx > 40) stick_x = (int16_t)(p->x - 40);
    if (dx < -40) stick_x = (int16_t)(p->x + 40);
    if (dy > 40) stick_y = (int16_t)(p->y - 40);
    if (dy < -40) stick_y = (int16_t)(p->y + 40);
    I.dx = p->x - stick_x;
    I.dy = p->y - stick_y;
}

/* ---- music: the place and the hour choose the tune ---- */
static void music(void)
{
    int s = G.scene;
    if (s == SC_WORLD || s == SC_TALK || s == SC_TITLE || s == SC_START || s == SC_END || s == SC_BOOK || s == SC_PICK || s == SC_JARS)
{
        static const char *const here[5] = {"music/day.mod", "music/wood.mod", "music/stream.mod", "music/heath.mod", "music/town.mod"};
        int title = s == SC_TITLE || s == SC_START, a = G.sv.area;
        if (s == SC_END && G.chapter == AREA_COUNT) sound_music("music/end.mod", 0);
        else sound_music(!title && G.zone ? "music/room.mod" : !title && hour_bit() == HR_NIGHT && a != AREA_TOWN ? "music/night.mod" : here[a], 1);
    }
    if (s == SC_SHOW && G.sh.phase != SP_END)
        sound_music(G.sh.who == WHO_NOBODY ? "music/tour.mod" : G.sh.who == AREA->boss ? "music/bigshow.mod" : "music/show.mod", 1);
}

static void game_update(void)
{
    view_update();
    input_read();
    fade_step();
    int s = G.scene;
    if (opt_sweep) { sweep(); return; }
    if (G.fade_to) { I.press = 0; I.tap = 0; I.held = 0; I.down = 0; I.mx = I.my = 0; }
    switch (s) {
    case SC_TITLE: if (!G.fade_to) title_update(); break;
    case SC_START: if (!G.fade_to) start_update(); break;
    case SC_WORLD: if (!G.fade_to) world_update(); break;
    case SC_TALK: if (!G.fade_to) talk_update(); break;
    case SC_CATCH: if (!G.fade_to) catch_update(); break;
    case SC_SHOW: if (!G.fade_to) stump_update(); break;
    case SC_END: if (!G.fade_to && G.t > 90 && (I.tap || (I.press & (RS_BTN_A | RS_BTN_START)))) fade_do(FD_SCENE, SC_WORLD); break;
    default: if (!G.fade_to) book_update(); break;
    }
    G.t++;
    music();
    uint32_t h = G.hash;
    h = (h ^ (uint32_t)G.hx) * 16777619u;
    h = (h ^ (uint32_t)G.hy) * 16777619u;
    h = (h ^ (uint32_t)(G.scene * 4096 + G.sv.clock)) * 16777619u;
    G.hash = (h ^ G.rng.s) * 16777619u;
}

/* ---- test scenes ---- */
static void test_scene(const char *n)
{
    int s = rs_option_int("sp", 0) % SP_COUNT, all = strcmp(n, "early") != 0;
    int area = rs_option_int("area", 0) % AREA_COUNT;
    world_new();
    if (area) { G.sv.been = rs_option_int("fresh", 0) ? (uint8_t)(1u << area | 1) : (1 << AREA_COUNT) - 1; G.sv.area = (uint8_t)area; int x, y; area_camp(area, &x, &y); G.hx = (x * 16 + 8) * 256; G.hy = (y * 16 + 13) * 256; }
    if (rs_option_int("tale", 0)) G.sv.tale[area] = (uint32_t)rs_option_int("tale", 0);
    G.sv.step = ST_DONE;
    G.sv.signs = SIGN_ALL;
    G.sv.won = 1;
    G.sv.walked = 200;
    for (int i = 0; i < SP_COUNT && all; i++) { G.sv.page[i] = 1; G.sv.half[i] = (uint8_t)(i % 7); }
    G.sv.seen[0] = 0x3ff;
    if (!strcmp(n, "night")) G.sv.clock = 23 * 60;
    if (!strcmp(n, "dusk")) G.sv.clock = 21 * 60;
    if (rs_option("x")) { G.hx = (rs_option_int("x", 0) * 16 + 8) * 256; G.hy = (rs_option_int("y", 0) * 16 + 12) * 256; }
    if (!strcmp(n, "room") || !strcmp(n, "jars") || !strcmp(n, "emerge")) {
        if (!area) world_door(0);
        for (int r = 0; r < REAR_COUNT; r++) G.sv.jar[r] = (uint8_t)(1 + (r + rs_option_int("stage", 1)) % 4);
    }
    if (rs_option_int("fresh", 0)) for (int i = AREA->sp0; i < SP_COUNT; i++) G.sv.page[i] = 0;
    if (rs_option_int("few", 0)) for (int i = rs_option_int("few", 0); i < SP_COUNT; i++) G.sv.page[i] = 0;
    if (!strcmp(n, "early")) { G.sv.step = ST_COLLECT; G.sv.signs = SIGN_FERN; G.sv.won = 0; G.sv.page[0] = 1; G.sv.half[0] = 1; }
    world_enter();
    scene_go(SC_WORLD);
    G.pick[0] = (uint8_t)s; G.pick[1] = (uint8_t)((s + 5) % SP_COUNT); G.pick[2] = (uint8_t)((s + 9) % SP_COUNT);
    if (!strcmp(n, "book")) { book_open(rs_option_int("tab", 0)); if (rs_option("sp")) { G.sel = (int16_t)s; G.book_area = sp[s].area; } G.sub = (int16_t)rs_option_int("sub", 0); }
    if (!strcmp(n, "show")) { G.pick_n = foes[rs_option_int("who", 3)].n; G.pick_who = (int16_t)rs_option_int("who", 3); stump_start(G.pick_who); }
    if (!strcmp(n, "tour")) { G.tour = 1; G.pick_n = 3; stump_start(WHO_NOBODY); }
    if (!strcmp(n, "pick")) pick_start(WHO_TEASEL, 3);
    if (!strcmp(n, "jars")) jars_open();
    if (!strcmp(n, "emerge")) emerge_start(rs_option_int("sp", 0) % REAR_COUNT);
    if (!strcmp(n, "catch")) catch_start(s, -1);
    if (!strcmp(n, "page")) { G.page_sp = (int16_t)s; G.page_new = 1; G.page_heart = (int16_t)rs_option_int("sub", 0); scene_go(SC_PAGE); }
    if (!strcmp(n, "talk")) { G.number = 10; talk_start(rs_option_int("sp", 0), rs_option_int("sub", 0), WHO_FERN); G.line = (int16_t)rs_option_int("tab", 0); }
    if (!strcmp(n, "end")) { G.chapter = (int16_t)rs_option_int("sub", 0); scene_go(SC_END); }
}

/* --opt sweep=1: every line of talk, every page and part of the notebook, every jar, each for one frame: the paper counts what does not
 * fit (ui.c) and the test reads the log */
static void sweep(void)
{
    int i = sweep_i++, n = tk_first[TK_COUNT];
    G.toast_t = G.goal_t = 0;
    G.dirty = 1;
    G.fade = G.fade_to = 0;
    if (i < n * 2) {
        int k = 0;
        while (tk_first[k + 1] <= i / 2) k++;
        G.scene = SC_TALK;
        G.talk = (int16_t)k;
        G.line = (int16_t)(i / 2 - tk_first[k]);
        G.after = (int16_t)(i & 1 ? AF_SHOW : AF_NONE);
        G.number = 15;
        return;
    }
    i -= n * 2;
    for (int s = 0; s < SP_COUNT; s++) { G.sv.half[s] = (uint8_t)(i & 1 ? 6 : 1); G.sv.page[s] = 1; }
    if (i < SP_COUNT * 4) {
        G.scene = SC_BOOK;
        G.sel = (int16_t)(i / 4);
        G.sub = (int16_t)(i % 4 == 3 || (i % 4 == 2 && !sp[i / 4].reared) ? 0 : i % 4);
        if (i % 4 == 3) G.sv.page[i / 4] = 0;
        G.book_area = sp[i / 4].area;
        return;
    }
    i -= SP_COUNT * 4;
    if (i < SP_COUNT * 3) { G.scene = SC_PAGE; G.page_sp = (int16_t)(i / 3); G.page_new = i % 3 < 2; G.page_heart = (int16_t)(i % 3); G.page_learnt = 1; return; }
    i -= SP_COUNT * 3;
    if (i < AREA_COUNT * 6) {                           /* the notebook's three parts, in each area */
        int x, y, a = i / 6;
        G.sv.been = (1 << AREA_COUNT) - 1;
        G.sv.area = (uint8_t)a;
        area_camp(a, &x, &y);
        G.hx = (x * 16 + 8) * 256; G.hy = (y * 16 + 13) * 256;
        G.scene = SC_BOOK; G.sel = -1; G.book_area = (int16_t)a; G.tab = (int16_t)(i % 6 / 2);
        return;
    }
    i -= AREA_COUNT * 6;
    G.sv.area = 0;
    if (i < REAR_COUNT * 6) {
        G.scene = SC_JARS;
        G.jar = (int16_t)(i / 6);
        for (int r = 0; r < REAR_COUNT; r++) { G.sv.jar[r] = (uint8_t)(i % 6 < 4 ? i % 6 + 1 : JAR_LARVA); G.sv.fed[r] = i % 6 == 4; }
        G.jar_msg = i % 6 == 5 ? W_FOOD_NO : 0;
        return;
    }
    i -= REAR_COUNT * 6;
    if (i < WHO_NOBODY * 3 && !foes[i / 3].n) { sweep(); return; }
    if (i < WHO_NOBODY * 3) {
        G.pick_n = 3;
        for (int a = 0; a < AREA_COUNT; a++) if (i / 3 >= wd_areas[a].who0) G.sv.area = (uint8_t)a;
        if (i % 3 == 0) stump_start(i / 3);
        for (int k = 0; k < 40 + i % 3 * 80 && i % 3; k++) { I.press = k % 40 == 20 ? RS_BTN_A : 0; stump_update(); }
        G.dirty = 1;
        return;
    }
    i -= WHO_NOBODY * 3;
    if (i < SP_COUNT) {                                 /* each species' buttons */
        G.pick_n = 1;
        G.pick[0] = (uint8_t)i;
        stump_start(WHO_TEASEL);
        for (int k = 0; k < 60; k++) stump_update();
        return;
    }
    i -= SP_COUNT;
    if (i < AREA_COUNT) { G.scene = SC_PICK; G.only = 3; G.pick_n = 2; G.book_area = (int16_t)i; return; }
    i -= AREA_COUNT;
    if (i <= AREA_COUNT) { G.scene = SC_END; G.chapter = (int16_t)i; return; }
    i -= AREA_COUNT + 1;
    {                                                   /* every goal's line, and the names under the marked trees */
        int n2 = 0;
        for (int a = 0; a < AREA_COUNT; a++) {
            for (int k = 0; k < wd_areas[a].goals_n; k++, n2++)
                if (n2 == i) { G.scene = SC_WORLD; toast(wd_areas[a].goals[k].word, -1); return; }
            for (int k = 0; k < wd_areas[a].rules_n; k++, n2++)
                if (n2 == i) {
                    if (wd_areas[a].rules[k].after != AF_QUIZ) { sweep(); return; }
                    G.scene = SC_TALK; G.sv.area = (uint8_t)a; G.rule = (int16_t)(k + 1); G.after = AF_QUIZ; G.talk = (int16_t)wd_areas[a].rules[k].talk;
                    G.line = (int16_t)(tk_first[G.talk + 1] - tk_first[G.talk] - 1);
                    return;
                }
        }
        i -= n2;
        G.sv.area = 0;
        G.rule = 0;
        if (i < 16) {                                   /* the words that are shown as a toast */
            static const uint8_t t[16] = {W_LIFT_EMPTY, W_WISH_GOT, W_SLUICE, W_STREET_DARK, W_DOOR_SHUT, W_NIGHT_FALLS, W_MORNING, W_ESCAPED,
                                          W_TIPTOE_PAD, W_TIPTOE_TOUCH, W_GOAL_GATE, W_GOAL_HERE_FULL, W_GOAL_FULL, W_GOAL_FREE, W_JAR_READY, W_GOAL_MAYOR};
            G.scene = SC_WORLD;
            toast(t[i], -1);
            return;
        }
        i -= 16;
        i += 2;
    }
    if (i == 2) { G.scene = SC_START; G.sub = 0; return; }
    if (i == 3) { G.scene = SC_START; G.sub = 1; return; }
    if (i < 4 + ST_DONE + 1) {
        G.scene = SC_WORLD;
        G.sv.step = (uint8_t)(i - 4);
        G.sv.walked = 0;
        G.goal_t = 100;
        toast(W_JAR_READY, -1);
        return;
    }
    if (i == 4 + ST_DONE + 1) rs_log("sweep: %d screens, %d errors", sweep_i - 1, ui_errors());
    opt_sweep = 0;
}

static void game_init(void)
{
    save s;
    rs_screen_zoom(ZOOM_H);
    opt_music = rs_option_int("music", 1);
    opt_sound = rs_option_int("sound", 1);
    opt_bot = rs_option_int("bot", 0);
    opt_thumb = rs_option_int("thumb", 0);
    opt_seed = rs_option_int("seed", 0);
    sound_init(opt_sound);
    sound_music_on = opt_music;
    memset(&G, 0, sizeof G);
    G.map_x = -999;
    G.vram_a = G.vram_b = -1;
    G.live_i = -1;
    G.want = -1;
    G.hash = 2166136261u;
    G.pad_used = (uint8_t)!rs_option_int("touch", 0);
    rs_rng_seed(&G.rng, opt_seed ? (uint32_t)opt_seed : 0x5eed1e55u);
    draw_init();
    view_update();
    hu_title_cfg tc = {RS_BTN_START, 1, wd[W_VERB], NULL, 0};
    hu_title_setup(&tc);
    hu_players_set(1);
    world_new();
    G.has_save = (uint8_t)save_read(&s);
    if (G.has_save) save_use(&s);
    else world_enter();
    scene_go(SC_TITLE);
    if (rs_option("scene")) test_scene(rs_option("scene"));
    opt_sweep = rs_option_int("sweep", 0);
    sweep_i = 0;
}

static void game_draw(void) { draw_frame(); }
static void game_shutdown(void)
{
    if (opt_bot) bot_log();
    if (!rs_option_int("dump", 0)) return;
    rs_log("state: scene=%d step=%d signs=%d won=%d pages=%d area=%d been=%x tale=%x tour=%d shows=%d catches=%d flown=%d days=%d clock=%d x=%d y=%d zone=%d "
           "phase=%d beads=%d petals=%d sel=%d tab=%d save=%d line=%d paper_errors=%d hash=%08x", G.scene, G.sv.step, G.sv.signs, G.sv.won, pages(), G.sv.area, G.sv.been, (unsigned)G.sv.tale[G.sv.area], G.tour, G.sv.shows, G.sv.catches, G.sv.flown, G.sv.days,
           G.sv.clock, (int)(G.hx >> 8), (int)(G.hy >> 8), G.zone,
           G.scene == SC_SHOW ? G.sh.phase : G.c.phase, G.c.beads, G.c.petals, G.sel, G.tab, G.has_save, G.line, ui_errors(), G.hash);
}

#define S(v) rs_state_var("main." #v, &(v), sizeof(v))
static void game_state(void)
{
    S(G); S(opt_bot); S(opt_thumb); S(opt_music); S(opt_sound); S(opt_seed);
    S(stick_x); S(stick_y); S(stick_on); S(finger_x); S(finger_y); S(last_x); S(last_y); S(bot_was); S(opt_sweep); S(sweep_i);
    draw_state();
    ui_state();
    sound_state();
    bot_state();
    hu_state();
    ha_state();
}
#undef S

const rs_game *rs_game_main(void)
{
    static const rs_game g = {"Wingcase", "wingcase", "0.2.0", game_init, game_update, game_draw, game_shutdown, gm_assets,
                              game_state, draw_state_loaded, 3, RS_SCREEN_W_MAX, 1};
    return &g;
}
