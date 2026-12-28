/*
 * Weasel, Again: shared declarations.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/weaselagain/LICENSE.
 *
 * play.c is the game rules (no drawing, no sound: deterministic, testable alone: tests/test_rooms.c), rooms.c the rooms,
 * solutions.h their best solutions (written by tests/test_rooms.c --write), bot.c the test hook's player; draw.c is the
 * video, main.c the flow (title, play, game over), input, sound, save RAM, options and save states. The house style kit
 * is games/common (docs/art-direction.md).
 *
 * TIME GOES IN BEATS of 8 frames: in a beat every weasel makes one step (or none), all at once. What a weasel is told on
 * each beat is written down (one byte a beat); after the rewind the same bytes are played again. That is all there is to
 * the past selves: no positions are kept, only what was asked, so a gate opened by a later weasel lets an earlier one by.
 */
#ifndef GAME_H
#define GAME_H

#include <stdint.h>
#include "rs.h"

/* ---- tuning: every gameplay number is here ------------------------------------------------------------------- */
#define SEC           60        /* frames */
#define BEAT          8         /* frames in a beat: a weasel's step, 16 px */
#define BEATS_MAX     80        /* the longest loop */
#define SELVES        6         /* weasels at once in a room, at most; then the room starts afresh */

#define STOCK_START   7         /* weasels a run starts with (each loop takes one) */
#define STOCK_PAR     1         /* a room won gives its par back, and this many more */
#define STOCK_MAX     20
#define ROOM_POINTS   10        /* a room won ... */
#define PAR_POINTS    10        /* ... with no more weasels than its par (the star) */
#define NEAR_POINTS   5         /* ... with one more */
                                /* ... and one a second left on the clock */
#define LAP_POINTS    10        /* more for each room, once the run has won all thirty (again after sixty ...) */
#define LAP_BEATS     88        /* per cent of the loop on the second lap (the rooms in a mirror), and later */

#define ENTER_T       34        /* frames a room takes to open (the iris), and the weasel to pop out */
#define EARLY_T       20        /* a cell tapped from this frame of the rewind (or the iris) on is for the next loop */
#define POP_T         14        /* a new weasel pops out of the burrow */
#define REWIND_T      44        /* the tape goes back, whatever its length */
#define WON_T         96        /* the feast, then the next room */
#define LOST_T        70        /* no weasels left: from the last rewind to the panel */
#define RETRY_LOCK    36        /* frames the panel ignores the button (no accidental retry) */
#define BOT_START     20        /* frames on the title before the bot starts the run */
#define MEDAL_SCORES  {80, 200, 400, 700}       /* bronze, silver, gold, pearl (DESIGN.md "Balance") */

#define ZOOM_H        496       /* a phone held upright: the lines asked for (rs_screen_zoom; DESIGN.md "Tall screen") */

/* ---- the rooms (rooms.c) ----------------------------------------------------------------------------------------- */
#define GW            13        /* cells */
#define GH            13
#define CELLS         (GW * GH)
#define ROOMS         30
#define FLOORS        6         /* of the house: ROOMS / FLOORS rooms each, a new trick on each */
#define FLOOR_ROOMS   (ROOMS / FLOORS)
/* A cell: '#' wall, '.' floor, 'S' the burrow, '*' a sandwich, 'a' 'b' 'c' plates, 'A' 'B' 'C' gates that are open while
 * all the plates of their colour are held, 'P' 'Q' 'R' the same gates the other way round (shut while they are held), 'd' a
 * bell, 'D' a gate that stays open for room.bell beats after it, '~' a biscuit (breaks behind whoever crossed it),
 * '<' '>' '^' 'v' a cat flap (one way), 'L' 'E' the dog, looking left or right (east) */
typedef struct room_def {
    uint8_t beats, bell, par;
    const char *map[GH];
} room_def;
extern const room_def rooms[ROOMS];

/* ---- play.c: one loop's world, a beat at a time -------------------------------------------------------------------- */
enum { O_NONE, O_UP, O_RIGHT, O_DOWN, O_LEFT, O_GOTO = 16 };    /* an order: a step, or O_GOTO + a cell to go to */

typedef struct grid {           /* a room, ready to play (mirrored on odd laps) */
    uint8_t cell[CELLS];
    uint8_t start, beats, bell, par, goals, dog, dog_dir;       /* dog: its basket's cell, 255 none */
    uint8_t goal[3];
    uint8_t plates[3];          /* how many plates of each colour */
} grid;

typedef struct sim {
    uint8_t n, beat;
    uint8_t pos[SELVES];
    uint8_t face[SELVES];       /* O_UP .. O_LEFT */
    uint8_t what[SELVES];       /* W_* of the last beat */
    uint8_t bell;               /* beats the bell's gates stay open */
    uint8_t got;                /* sandwiches taken (bits) */
    uint8_t dog, dog_has;       /* the dog's cell; the weasel under it, 255: none */
    uint8_t broken[(CELLS + 7) / 8];
} sim;
enum { W_IDLE, W_WALK, W_BUMP, W_PUSH, W_HELD };        /* W_PUSH: it waits at a shut gate */
enum { EV_STEP = 1, EV_PLATE = 2, EV_PLATE_OFF = 4, EV_OPEN = 8, EV_SHUT = 16, EV_BELL = 32, EV_CRACK = 64, EV_BARK = 128,
       EV_GRAB = 256, EV_WIN = 512, EV_LOOP = 1024, EV_POP = 2048, EV_ROOM = 4096, EV_OVER = 8192, EV_FRESH = 16384,
       EV_TICK = 32768 };

void grid_load(grid *g, int room, int lap);
void sim_start(const grid *g, sim *s, int n);
int  sim_beat(const grid *g, sim *s, const uint8_t order[SELVES]);      /* returns EV_* */
int  sim_signal(const grid *g, const sim *s, int colour);       /* 1: all the plates of colour 0..2 are held */
int  sim_open(const grid *g, const sim *s, int cell);           /* 1: a weasel may step on this cell now */
int  sim_won(const grid *g, const sim *s);
int  sim_broken(const sim *s, int cell);
int  grid_way(const grid *g, const sim *s, int from, int to);   /* the first step from one cell to another, O_NONE: none */
int  grid_near(const grid *g, int x, int y);    /* the cell a finger means at x, y (px in the room), -1 */

/* ---- play.c: a run --------------------------------------------------------------------------------------------------- */
enum { PH_ENTER, PH_READY, PH_RUN, PH_REWIND, PH_WON, PH_LOST };        /* READY: the clock waits for the first step */
typedef struct world {
    grid g;
    sim now, prev;              /* this beat's end, its start (the picture goes from one to the other) */
    sim tape[BEATS_MAX + 1];    /* the loop so far, for the rewind */
    uint8_t rec[SELVES][BEATS_MAX];     /* what each self was told, beat by beat */
    int phase, t;               /* frames in the phase */
    int sub;                    /* frames in the beat */
    int room, lap;
    int self;                   /* the live weasel: 0 the first; the ones before are past selves */
    int stock;                  /* weasels left, the live one not counted */
    int score, rooms_won, stars, loops;
    int last_pts, last_star, last_back;         /* what the last room gave */
    int next_dir, target;       /* a step pressed since the last beat; the cell the finger chose, -1 */
    int early;                  /* ... chosen while the tape went back or the room opened: for the loop to come, -1 */
    int frames;                 /* of the run */
    uint32_t won_mask, star_mask;       /* rooms won, with the star, in this run (first lap's numbering) */
    int events;                 /* EV_* of the last frame */
} world;

typedef struct input {
    int dir, press;             /* O_* held now, O_* pressed this frame */
    int target;                 /* a cell (a finger), -1 */
    int again, fresh;           /* pressed this frame */
} input;

void world_init(world *w, int room);
void world_step(world *w, const input *in);
int  world_beats_left(const world *w);

/* ---- bot.c: the test hook ----------------------------------------------------------------------------------------- */
#define BOT_LEVELS 3            /* 0: a first-time player, 1: a good one, 2: a perfect one */
typedef struct bot_mem {
    int loop;                   /* the loop it has made up its mind for */
    int part[SELVES];           /* which line of the solution each self plays, -1: a wasted loop */
    int home;                   /* it will send everybody home */
} bot_mem;
void bot_decide(const world *w, bot_mem *m, int level, uint32_t seed, input *in);

/* ---- draw.c -------------------------------------------------------------------------------------------------------- */
enum { ST_TITLE, ST_PLAY, ST_OVER };    /* no "get ready": the title is the only menu */
enum { TB_NONE, TB_UP, TB_RIGHT, TB_DOWN, TB_LEFT, TB_AGAIN, TB_FRESH, TB_PREV, TB_NEXT };     /* what a finger is on */
typedef struct view {           /* what main.c tells the picture */
    int state, st_t, best, new_best, paused, touch;
    int pick, open;             /* the title: the room chosen, how many may be */
    uint32_t stars;             /* the rooms ever won at par */
    int down;                   /* the touch button held, TB_* */
} view;
void draw_init(void);
void draw_frame(const world *w, const view *v);
int  draw_button_at(int sx, int sy, int state);         /* TB_* at a stage point */
int  draw_cell_at(const world *w, int sx, int sy);      /* the room's cell a finger means there, -1 */
void draw_state(void);
void draw_state_loaded(void);       /* after a state saved on a screen of another size */

/* ---- sound (main.c) ------------------------------------------------------------------------------------------------ */
enum { SFX_STEP, SFX_PLATE, SFX_PLATE_OFF, SFX_OPEN, SFX_SHUT, SFX_BELL, SFX_CRACK, SFX_BARK, SFX_MUNCH, SFX_REWIND,
       SFX_POP, SFX_TICK, SFX_COUNT };
#define SFX_HOUSE SFX_COUNT                                    /* first slot of the house sounds (ha_init) */

#endif
