/*
 * Wingcase: the shared types and every tuning number.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/wingcase/LICENSE.
 *
 * main.c the scenes, the save, the options; world.c walking, the clock, the insects on their plants, the meadow's story; story.c the
 * other areas' stories; catch.c the close-up;
 * show.c the contest's rules, stump.c its screen; book.c the notebook, the choice of a team, the jars; ui.c the paper screens;
 * draw.c the layers and the sprites; bot.c the test player. Everything that changes is in one struct, G (saved whole in a save state).
 * All positions on the screen are screen pixels (the stage's origin is the screen's corner); V says what the player sees of it.
 */
#ifndef GAME_H
#define GAME_H
#include <stdint.h>
#include "rs.h"
#include "assets.h"
#include "show.h"
#include "sound.h"

/* ---- tuning ----------------------------------------------------------------------------------------------------------- */
#define ZOOM_H        480       /* a phone held upright: 480 lines, about 206..221 of the 320 columns seen */
#define WALK_Q8       410       /* px/256 per frame */
#define TIPTOE_Q8     150
#define DRAG_DEAD     5         /* px of thumb travel: nothing, then small steps, then walking */
#define DRAG_WALK     24
#define MIN_FRAMES    24        /* frames per minute of the game's clock (an hour: 24 s) */
#define CLOCK_START   (8 * 60)
#define CLOCK_HOLD    (17 * 60) /* the afternoon does not end before the lantern is there */
#define H_MORNING     6
#define H_DUSK        20
#define H_NIGHT       22
#define BUG_MAX       7
#define JAR_FRAMES    (70 * 60) /* a stage in the jar, awake; a sleep does the same */
#define AUTOSAVE      (25 * 60)
#define CATCH_W       184       /* the close-up's field, the same on every screen */
#define CATCH_H       176
#define CATCH_BEADS   24
#define CATCH_BEAD_T  11        /* frames in the ring per bead */
#define CATCH_PETALS  6
#define CATCH_PETAL_T 42        /* frames outside the ring per petal */
#define CATCH_RING    30        /* px */
#define PAGES_LANTERN 5         /* pages and names before the aunt gives the lantern */
#define NAMES_LANTERN 2
#define PAGES_MAYOR   12        /* (the talk says it in words) */
#define HALF_MAX      6         /* half hearts */

/* ---- the save ---------------------------------------------------------------------------------------------------------- */
enum { SIGN_FERN = 1, SIGN_REED = 2, SIGN_CLOVER = 4, SIGN_MOSS = 8, SIGN_ALL = 15 };
enum { ST_HELLO, ST_NETTLES, ST_FERN, ST_LETTER, ST_COLLECT, ST_NIGHT, ST_DONE };       /* the story's steps */
enum { SV_ENDED = 1, SV_TIPTOE = 2, SV_FINALE = 4 };     /* the meadow's ending was seen; she has learnt to tiptoe; the last ending was seen */
#define SP_ROOM   96                                    /* the save's room for species, jars, areas: larger than what there is */
#define REAR_ROOM 24
#define AREA_ROOM 8
enum { JAR_NONE, JAR_EGG, JAR_LARVA, JAR_PUPA, JAR_READY, JAR_OUT };
typedef struct save {
    char magic[4];
    uint8_t version, step, signs, won;                  /* won: the mayor */
    uint16_t x, y;                                      /* the feet, world px */
    uint16_t clock;                                     /* minutes of the day */
    uint16_t days;
    uint8_t dir, flags;                                 /* flags: SV_* */
    uint8_t area, been;                                 /* AREA_*: where Tansy is; bits: where she has been */
    uint8_t page[SP_ROOM];                              /* 1: in the notebook, 2: reared */
    uint8_t half[SP_ROOM];                              /* half hearts */
    uint8_t jar[REAR_ROOM], fed[REAR_ROOM];
    uint16_t jar_t[REAR_ROOM];
    uint8_t team[SH_TEAM];
    uint8_t tour_best, wish, wish_got, wishes, spare1;  /* wish: 1 + the species Dot would like to see */
    uint32_t met;                                       /* bit WHO_*: talked to */
    uint32_t tale[AREA_ROOM];                           /* the flags of each area's story (data/<area>.story) */
    uint32_t seen[3];                                   /* bit: a page looked at in the notebook */
    uint32_t frames;                                    /* played */
    uint16_t shows, catches, flown;
    uint16_t walked;                                    /* px, up to 200: the first hint goes */
    uint8_t spare[64];
    uint32_t sum;
} save;

/* ---- the world ----------------------------------------------------------------------------------------------------------- */
enum { DIR_DOWN, DIR_UP, DIR_LEFT, DIR_RIGHT };
enum { BUG_OFF, BUG_SIT, BUG_FLY, BUG_LEAVE };
typedef struct bug {
    uint8_t state, sp, flights, keep;                   /* keep: the first ladybird never leaves */
    int16_t plant;
    int16_t x, y, tx, ty, sx, sy;                       /* where it sits; a flight's end and start */
    int16_t t, alarm;                                   /* 0..256 */
} bug;
enum { TG_NONE, TG_BUG, TG_NPC, TG_YOUNG, TG_THING, TG_STONE };
typedef struct target { uint8_t kind; int16_t i, x, y; } target;

enum { SC_TITLE, SC_START, SC_WORLD, SC_TALK, SC_CATCH, SC_PAGE, SC_BOOK, SC_PICK, SC_SHOW, SC_JARS, SC_EMERGE, SC_END };

/* ---- the close-up ---------------------------------------------------------------------------------------------------------- */
enum { CP_READY, CP_PLAY, CP_NET, CP_AWAY };
typedef struct catching {
    uint8_t sp, phase, in, mode;
    int16_t t, mt, beads, bead_t, petals, petal_t;
    int32_t x, y, vx, vy, tx, ty;                       /* the insect, Q8, in the field */
    int32_t rx, ry, rvx, rvy;                           /* the ring */
    int16_t face, wig, ring_r, field;                   /* field: a bug's index in the world, -1: from under a stone */
    int16_t plant;                                      /* PL_*: the picture behind */
    int16_t petal_fall, met;                            /* met: the ring has held the insect once */
} catching;

/* ---- the show's screen ------------------------------------------------------------------------------------------------------- */
enum { SP_ENTER, SP_CHOOSE, SP_PLAY, SP_OUT, SP_SWAP, SP_END };
typedef struct stump {
    show s, before;                                     /* before: what the pips show while a round plays */
    sh_round r;
    uint8_t who, phase, swapping, was;                  /* swapping: 1 who goes on?, 2 the break */
    int16_t t;
    int8_t shown_nerve[2], shown_warm[2];
    uint8_t first, time_up, left;                       /* left: the player went away */
    int16_t sky_x, sky_y;                               /* where the weather's picture stands */
    int16_t say, say_t;                                 /* why a move does not go, for a moment */
} stump;

/* ---- everything ------------------------------------------------------------------------------------------------------------- */
/* what the paper's buttons are called; below 100: a species */
enum { ID_TAB = 100, ID_CLOSE = 110, ID_PREV, ID_NEXT, ID_GO, ID_LOOK, ID_SUBS = 120, ID_FOOD = 130, ID_AREA_PREV = 140, ID_AREA_NEXT,
       ID_TRAVEL = 150 };
#define HIT_MAX 40
typedef struct hit { int16_t x, y, w, h, id; } hit;
typedef struct game {
    save sv;
    uint8_t scene, back, paused, has_save;              /* back: the scene under a talk or the notebook */
    int32_t t;                                          /* frames in the scene */
    uint8_t fade, fade_to, fade_what, dirty;
    int16_t fade_arg;
    /* the paper screens: what can be tapped, the pad's cursor */
    hit hits[HIT_MAX];
    int16_t nhits, cursor, want;
    uint8_t pad_used;                                   /* the last input came from a pad: show its cursor and its glyphs */
    /* talk */
    int16_t talk, line, line_t, after, after_arg, choice;
    int16_t number;                                     /* {n} */
    int16_t rule;                                       /* 1 + the story's line that is being said */
    /* the world */
    int32_t hx, hy;                                     /* the feet, Q8 */
    int16_t walk_t, still_t, moved, tiptoe, step_snd;
    int16_t cam_x, cam_y;
    int16_t map_x, map_y;                               /* the maps hold the cells from here (tiles); map_x -999: nothing */
    bug bugs[BUG_MAX];
    int16_t spawn_t, stone_i, stone_t, stone_n, stones_past[4];
    int16_t live_i, live_t, lift_sp;                    /* a spot where something moves (-1: none); who was under it */
    int16_t door_hide[8];                               /* the owner of a door in the sand has gone inside, frames */
    target tg;
    target go;                                          /* a tap further away: she walks there (kind 0: only a place) */
    int16_t go_t, go_stuck;
    int16_t toast, toast_t, toast_sp, goal_t, goal_shown;
    int16_t clock_t, save_t, note;                      /* note: something new to see in the notebook */
    uint8_t phase_shown, zone, lit, minutes_off;
    int16_t young_sp, pick_full, no_way;                            /* {young}: who was just taken to the jars; the pick began with a full team */
    int16_t way_x, way_y, way_ok, cool;                 /* the arrow: a place on the way to the goal; cool: frames after a talk in which A and taps rest */
    rs_rng rng;
    /* scenes */
    catching c;
    stump sh;
    int16_t tab, sel, sub, only;                        /* the notebook */
    int16_t book_area;                                  /* whose pages are shown */
    int16_t chapter;                                    /* SC_END: AREA_* its last picture, AREA_COUNT: the end */
    int16_t tour;                                       /* the guest of the stump tour, from 1 */
    int16_t pick_n, pick_who;
    uint8_t pick[SH_TEAM];
    int16_t jar, jar_msg, jar_t;
    int16_t page_sp, page_new, page_learnt, page_heart;
    int16_t vram_a, vram_b;                             /* what the big sprites' tiles hold */
    int16_t tiles_area, ppl_area, field_area;           /* 1 + the area whose objects, people, insects are in the picture memory */
    int16_t guest[3], guest_next;                       /* 1 + three more insects */
    int16_t pic;                                        /* the picture behind: -1 the world, BD_*, 100: the arena */
    /* the test player */
    int32_t bot_t, bot_goal, bot_stuck, bot_wait;
    int16_t bot_lx, bot_ly;
    uint32_t hash;
} game;
extern game G;
#define AREA (&wd_areas[G.sv.area])

typedef struct view { int x0, x1, y0, y1, w, h, cx, tall; int ux0, ux1, uw; } view;      /* what the player sees; ux: on the 8-px grid */
extern view V;

typedef struct input {
    uint16_t held, press;                               /* the pad (or the bot) */
    int tap, tx, ty;                                    /* a tap ended here */
    int down, dx, dy, x, y;                             /* a finger drags: from where it went down */
    int mx, my, pressed;                                /* its way since the frame before */
} input;
extern input I;

/* main.c */
void scene_go(int scene);
void fade_do(int what, int arg);                        /* black, then what (FD_*), then light */
enum { FD_SCENE = 1, FD_DOOR, FD_SLEEP, FD_CATCH, FD_SHOW, FD_NEW, FD_EMERGE, FD_TALK, FD_GATE, FD_TRAVEL };
void save_store(void);
void talk_start(int id, int after, int arg);
void page_start(int sp, int is_new, int learnt, int heart);
int  pages(void);
int  pages_in(int area);
int  seen_page(int s);
void seen_set(int s);
int  talk_asks(void);                                   /* this line waits for an answer */
int  names(void);
int  add_half(int sp, int n);                           /* 1: a whole heart more */
int  opt(int which);
enum { OPT_MUSIC, OPT_SOUND, OPT_BOT, OPT_FAST };

/* world.c */
void world_new(void);                                   /* a new summer */
void world_enter(void);                                 /* after a load, a door, a scene: the maps and the insects again */
void world_update(void);
void world_draw(void);
void world_after(int after, int arg, int yes);
void world_sleep(void);
void world_door(int i);
void world_minute(void);
int  hour_bit(void);                                    /* HR_* */
int  is_night(void);
int  goal_word(void);
int  goal_pos(int *x, int *y);
int  goal_number(void);
int  goal_sp(void);                                     /* {find}: one who is still missing, -1 none */
int  npc_pos(int who, int *x, int *y);
int  thing_pos(int th, int *x, int *y);
const wd_swap *cell_swap(int cell);                     /* what the story has made of this cell, NULL: as it was */
int  plant_on(int i);
int  lift_kind(int kind);                               /* a plant that is turned over */
void world_gate(int i);
void area_go(int area, int cx, int cy);
void area_camp(int area, int *cx, int *cy);
int  npc_here(int i);
int  cell_solid(int cx, int cy);
void bug_done(int i, int caught);
void toast(int word, int sp);
void show_over(int won);
void jars_tick(int frames);

/* story.c */
const st_rule *story_goal(void);
int  story_goal_number(void);
int  story_goal_sp(void);
uint32_t story_toggles(int th);                         /* the lamps this lamp would switch now */
int  place_progress(uint64_t *set, int *n, int *all);   /* what the place's big show asks for */
int  story_goal_pos(int *x, int *y);
int  gate_pos(int area, int *x, int *y);
void story_npc(int who);
void story_thing(int th);
void story_after(void);
void story_show(int who, int won);
const st_rule *quiz_rule(void);
int  quiz_ready(void);
int  quiz_at(int i);
void quiz_answer(int id);
int  all_done(void);
void tour_talk(void);
void tour_over(int won);
void wish_talk(void);
void wish_caught(int s);

/* catch.c */
void catch_start(int sp, int from);
void catch_update(void);
void catch_draw(void);
void catch_where(int *x, int *y);                      /* the insect's place on the screen */
void catch_render(void);

/* stump.c */
void stump_start(int who);
void stump_update(void);
void stump_draw(void);
void stump_render(void);

/* book.c */
void book_open(int tab);
void book_update(void);
void book_draw(void);
void book_render(void);
void pick_start(int who, int n);
void jars_open(void);
void emerge_start(int jar);

/* ui.c: the paper screens (BG1), drawn as pixels, then cut into tiles */
void ui_begin(void);
void ui_end(void);
int  ui_text(int x, int y, const char *s, int col);     /* the width */
int  ui_width(const char *s);
int  ui_textc(int cx, int y, const char *s, int col);
void ui_text2(int cx, int y, const char *s, int col);   /* twice as large, centred */
int  ui_wrap(int x, int y, int w, const char *s, int col, int pitch);    /* the lines */
int  ui_lines(int w, const char *s);
void ui_nine(int first, int x, int y, int w, int h);    /* a frame of nine tiles; multiples of 8 */
void ui_fill(int x, int y, int w, int h, int col);
void ui_pixel(int x, int y, int col);
void ui_hit(int x, int y, int w, int h, int id);
void ui_hits_clear(void);
void ui_button(int x, int y, int w, int h, int look, const char *s, int id);     /* look 0..3 the families, 4 off, 5 paper */
int  ui_input(void);                                    /* the id tapped or chosen with A; -1 nothing; -2 back (B) */
void ui_cursor(void);                                   /* the pad's cursor, sprites */
const char *ui_fmt(const char *s, int n);               /* {n} */
int  ui_errors(void);
void ui_floor(int y);                                   /* text below this line is an error (counted) */
void ui_state(void);
#define PITCH 11                                        /* px from line to line */

/* draw.c */
void draw_init(void);
void draw_frame(void);
void draw_state(void);
void draw_state_loaded(void);
void view_update(void);
void spr(int id, int x, int y, int prio, int flags);
void spr_field(int code, int x, int y, int prio, int flags);     /* code: species * 4 + the picture */
void field_load(int area);
void spr_pal(int id, int x, int y, int prio, int flags, int pal);
void big_load(int slot, int sp);                        /* slot 0 or 1: 3 pictures 64x64 */
void mid_load(int sp);                                  /* slot 0: 2 pictures 32x32 */
void stage_load(int jar);                               /* slot 1: 3 pictures 32x32 */
void portrait_load(int who);                            /* slot 1: 48x48 */
void dyn(int slot, int off, int x, int y, int w, int h, int prio, int flags);
void pic_set(int pic);
void nerve_pips(int x, int y, int n, int max, int blink);
void warm_pips(int x, int y, int n, int max);
void heart_pips(int x, int y, int half);
int  bob(int t, int period, int ampl);

/* bot.c */
uint16_t bot_pad(void);
void bot_thumb(int slow);
int  way_ahead(int gx, int gy, int *x, int *y);         /* a place in sight on the way there; 0: near, -1: no way */
int  way_clear(int x, int y);                           /* can Tansy walk straight to (x, y)? */
int  wheel_pos(int *x, int *y);                         /* a thing that opens the way when there is none */
int  goal_lamps(int word);
int  path_step(int gx, int gy, int near_);              /* the pad's direction towards a cell (or next to it); 0: there, -1: no way */
void bot_log(void);
void bot_state(void);
#endif
