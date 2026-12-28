/*
 * Elephant Breeze: shared declarations.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/elephantbreeze/LICENSE.
 *
 * play.c is the game rules (no drawing, no sound: deterministic, testable alone: tests/test_rules.c), gardens.c the
 * gardens, bot.c the test hook's players; draw.c is the video, main.c the flow (the title with player 2 joining, play,
 * game over), input, sound, save RAM, options and save states. The house style kit is games/common
 * (docs/art-direction.md).
 */
#ifndef GAME_H
#define GAME_H

#include <stdint.h>
#include "rs.h"

#define MAX_PLAYERS 2                   /* two elephants, one bubble */
#define SEC         60                  /* frames */
#define Q           4096                /* one px (places), one px a frame (speeds) */

/* ---- tuning: every gameplay number is here ------------------------------------------------------------------- */
/* The place: x runs along the course from its start (px, Q12 where it moves), y is the stage's. A garden is a drawing
 * of 16-px cells, 11 rows between the pergola's beam and the path (gardens.c). */
#define CELL          16
#define ROWS          11
#define TOP_Y         32        /* under the beam */
#define GROUND_Y      208       /* the path */
#define THORN_IN      4         /* thorns: this much smaller than their cell on each side */

/* the bubble: it sinks, it is slow, and it slows down by itself */
#define SINK          66        /* its weight, Q12 px a frame a frame: it sinks at half a px a frame */
#define SINK_MORE     3         /* ... and heavier from garden to garden, */
#define SINK_LAST     5         /* ... until this one */
#define SINK_FIRST    17        /* ... until somebody has blown for the first time: time to see what to do */
#define DRAG          30        /* bigger: it glides on for longer */
#define BUB_R         10        /* its radius, and 2 px more for every passenger inside */
#define BUB_GROW      2
#define BUB_SKIN      3         /* a touch this deep does not count yet */
#define V_MAX         (Q * 5 / 2)
#define LOAD_SINK     3         /* a passenger's weight */

/* the breath: from the trunk's root to the bubble, whatever the direction. Nearer is stronger */
#define TRUNK_Y       (GROUND_Y - 24)
#define BLOW_REACH    230       /* px: nothing is felt from here on */
#define BLOW_K        12        /* Q12/10 px a frame a frame for every px nearer than that */
#define BLOW_NEAR     26        /* ... and no stronger than from here */
#define BLOW_RAMP     12        /* frames until a breath is at its full strength: a tap is a small puff */
#define BLOW_LOAD     6         /* per cent less push for every passenger inside */
#define BLOW_LIFT     80        /* per cent of the breath that lifts: along is what one wants from it */
#define LOW_LIFT      30        /* px: a bubble lower than this over the trunk's root is blown as if it were there: never down */
#define BLOW_TWO      72        /* per cent, each, with two elephants */

/* the elephant */
#define WALK_V        (Q * 2)
#define BLOW_V        (Q * 13 / 10)     /* while it blows */
#define HEAD_R        11        /* a bubble that comes down on its head bounces off, softly */
#define HEAD_Y        (GROUND_Y - 25)
#define HEAD_KICK     (Q * 11 / 10)
#define ARRIVE        14        /* a finger: it blows when it is this close to the place, px */
#define ELE_LEFT      60        /* it stays between these stage columns (every phone shows them) */
#define ELE_RIGHT     260

#define BUB_X         146       /* the stage column the camera keeps the bubble at */

/* the skin dries: a gate, or a fountain's drops, make it like new */
#define DRY_FIRST     (30 * SEC)
#define DRY_LAST      (28 * SEC)    /* from the 9th garden on: the longest garden takes a perfect hand 19 s */
#define DRY_WARN      (6 * SEC)
#define JET_FRESH     12        /* frames of life for each frame in the drops */
#define PATH_DRY      (5 * SEC) /* the path is dry: a bubble that comes down on it bounces off and loses this much of its skin */
#define PATH_AGAIN    45        /* ... and not again for so many frames */
#define PATH_KICK     (Q * 13 / 10)
#define PATH_FREE     150       /* ... but nothing in the first garden's empty stretch, up to this x */

/* the dangers */
#define WIND_A        74        /* Q12 px a frame a frame */
#define GUST_T        260       /* from GUST_FROM on it comes and goes */
#define GUST_FROM     6
#define JET_T         200       /* a fountain: a splutter, then up, then nothing */
#define JET_WARN      40
#define JET_UP        110
#define JET_H         104       /* px over the path */
#define JET_A         170
#define JET_HALF      13
#define BEE_T         230       /* frames there and back, at first */
#define BEE_R         5
#define BEE_CELLS     3         /* how far it flies each way, if nothing grows there */
#define BEE_SPRING    40

#define PASS_R        9         /* a passenger gets in when the bubble touches it */
#define PASS_MAX      3
#define GATE_PTS      3

#define GARDENS       30
#define TIERS         4
#define BORN_T        44        /* frames to blow the bubble */
#define SIT_T         10        /* it popped: frames until the elephant sits down ... */
#define OVER_WAIT     60        /* ... and until the panel */
#define RETRY_LOCK    36        /* frames the panel ignores the button (no accidental retry) */
#define BOT_START     20        /* frames on the title before the bot starts the run */
#define MEDAL_SCORES  {20, 45, 70, 100}        /* bronze, silver, gold, pearl (DESIGN.md "Balance") */
#define HURRY_N       6         /* the music's second tune from this garden on */

#define ZOOM_H        480       /* a phone held upright: the lines asked for (rs_screen_zoom; DESIGN.md) */

/* ---- gardens.c -------------------------------------------------------------------------------------------------- */
/* one character a cell: . air   * thorns   # a hedge (soft)   b l s a butterfly, a ladybird, a snail waiting for a lift
 * V H a bee that flies up and down, to and fro   F a fountain   > < A v the wind */
typedef struct garden { int8_t tier; const char *row[ROWS]; } garden;
extern const garden gardens[GARDENS];

/* ---- play.c: the rules ------------------------------------------------------------------------------------------ */
enum pass_kind { P_BUTTERFLY, P_LADYBIRD, P_SNAIL, P_KINDS };
enum pass_state { PS_WAIT, PS_IN, PS_HOME };
typedef struct passenger { int kind, x, y, state, t; } passenger;       /* t: frames in this state */
typedef struct bee {
    int ax, ay, bx, by;         /* it flies between these, px */
    int32_t ox, oy, vx, vy;     /* ... and this far from there, blown away (Q12) */
    int x, y;                   /* where it is, px */
    int dizzy;
} bee;
#define BEES 3
#define JETS 2
typedef struct plot {           /* a garden of the course */
    int n, id;                  /* the how-manieth, which one (n < 0: none) */
    int x0, w;                  /* px */
    int passes, bees, jets;
    passenger p[PASS_MAX];
    bee b[BEES];
    int jet[JETS];              /* its middle, px */
} plot;
#define PLOTS 5

typedef struct elephant {
    int32_t x, v;               /* the trunk's root (Q12): the body is behind it */
    int dir;                    /* it looks right 1, left -1 */
    int walk;                   /* frames it has been walking, 0: it stands */
    int blow;                   /* the breath's strength, 0 .. BLOW_RAMP */
    int keep;                   /* a pad's breath without a direction: the stage column it holds, as a finger's does (0: none) */
} elephant;

typedef struct pop { int n, x, y, t; } pop;     /* "+n" at a place of the course, frames since (t large: over) */
#define POPS 5

enum phase { PH_BORN, PH_FLY, PH_POP };
typedef struct world {
    elephant e[MAX_PLAYERS];
    plot g[PLOTS];              /* by n % PLOTS */
    pop pops[POPS];
    int players, t, phase, pt;  /* pt: frames in this phase */
    int32_t bx, by, vx, vy;     /* the bubble (Q12) */
    int aboard, r10;            /* passengers inside; its radius now, tenths of a px (it grows) */
    int blown;                  /* somebody has blown in this run */
    int fresh, wobble;          /* frames until it dries out; > 0: it shakes */
    int path_x, path_t;         /* where it last came down on the path, px; frames since */
    int hit_x, hit_y;           /* where the end came: the thorn, the bee, the path; dried out: the bubble's own place */
    int n, made;                /* the garden it is in; gardens laid out so far */
    uint32_t used;              /* bit id: this garden has been laid out (until its tier has run out) */
    int32_t cam;                /* the course's x at stage column 0 (Q12) */
    int score, over_t;          /* over_t: frames since the bubble popped, 0: the run goes on */
    int why;                    /* what popped it: WHY_* */
    int homes, gates;
    int gust;                   /* the wind now, 0 .. 256 */
    rs_rng rng;
    uint32_t seed;
    int events, ev_x, ev_n;     /* EV_* of the last step, the stage x and the number that go with them */
} world;
enum { EV_BORN = 1, EV_POP = 2, EV_IN = 4, EV_GATE = 8, EV_HOME = 16, EV_BOUNCE = 32, EV_JET = 64, EV_BEE = 128,
       EV_HEAD = 256, EV_PATH = 512 };
enum { WHY_NONE, WHY_THORN, WHY_PATH, WHY_BEE, WHY_DRY, WHYS };

/* dx and blow: the pad (blowing without a direction it goes along with the bubble, like the finger). go: a finger, at this stage column: the elephant walks there and blows when it is there */
typedef struct input { int dx, blow, go, at; } input;

extern const int pass_pts[P_KINDS];
void world_init(world *w, int players, uint32_t seed);
void world_start_at(world *w, int n, int id);   /* tests, --opt garden=: at gate n, garden id behind it */
void world_step(world *w, const input in[MAX_PLAYERS]);
char world_cell(const world *w, int col, int row);      /* the course's cell (col: x / CELL), '.' outside */
const plot *world_plot(const world *w, int x);  /* the garden at this x (NULL: none laid out) */
int  world_radius(const world *w);              /* px, as the rules count it */
int  world_jet(const world *w, int k);          /* 0 nothing, 1 it splutters, 2 up */
int  world_dry(int n);                          /* a new skin's life in garden n */
int  isqrt(int v);
int  touches(const world *w, int x, int y, int r, char kind);  /* a circle on a cell of that kind (thorns, hedges) */

/* ---- bot.c: the test hook ----------------------------------------------------------------------------------------- */
#define BOT_LEVELS 4            /* 0: a first-time player, 1: a good one, 2: a very good one, 3: the proof (perfect timing) */
typedef struct bot {
    int next, wait;             /* the world's time of its next look; frames until the hand does what the eye has decided */
    int at, puff;               /* where the finger is; frames still to blow */
    int at2, puff2;             /* ... the new plan */
    int goal;                   /* the passenger it wants, -1: the gate */
    int skip, skip_n;           /* passengers it has given up on in garden skip_n */
    int style;                  /* the proof only: other habits, when the first ones do not get through */
    rs_rng rng;
    int seeded;
} bot;
void bot_decide(bot *b, const world *w, int player, int level, int pad, input *in);
int  bot_way(const world *w, int gx, int gy, int r);    /* is there a way from the bubble to there for this radius? */

/* ---- draw.c -------------------------------------------------------------------------------------------------------- */
enum { ST_TITLE, ST_PLAY, ST_OVER };      /* no "get ready": the title is the only menu */
void draw_init(void);
void draw_frame(const world *w, int state, int st_t, int best, int new_best, int paused, int touch);
void draw_state(void);
void draw_state_loaded(void);       /* after a state saved on a screen of another size */

/* ---- sound (main.c) ------------------------------------------------------------------------------------------------ */
enum { SFX_BREATH, SFX_POP, SFX_IN, SFX_GATE, SFX_BOING, SFX_JET, SFX_BEE, SFX_BORN, SFX_TICK, SFX_TOOT, SFX_COUNT };
#define SFX_HOUSE SFX_COUNT                                    /* first slot of the house sounds (ha_init) */

#endif
