/*
 * Crumb Parade: shared declarations.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/antparade/LICENSE.
 *
 * play.c is the game rules (no drawing, no sound: deterministic, testable alone: tests/test_rules.c), gardens.c the
 * gardens, bot.c the test hook's players; draw.c is the video, ground.c the painted ground and the scent, main.c the flow
 * (title, play, game over), input, sound, save RAM, options and save states. The house style kit is games/common.
 *
 * Every place of the rules is in the garden's own coordinates: u along it, from the nest's end to the picnic's, v across.
 * A wide screen shows u to the right and v down; a phone held upright shows the same garden turned: u up, v to the right.
 */
#ifndef GAME_H
#define GAME_H

#include <stdint.h>
#include "rs.h"

#define SEC          60                 /* frames */
#define Q8           256
#define GU           296                /* the garden, px */
#define GV           184

/* ---- tuning: every gameplay number is here ------------------------------------------------------------------- */
#define DOT_STEP     4          /* px between two dots of scent */
#define DOT_RING     256        /* (a power of two) */
#define DOT_MAX      {144, 224} /* the scent there can be at once, one nest or two: 576 px, 896 px; more, and the oldest goes */
#define SCENT_LIFE   {540, 330} /* frames a dot lasts: in the first garden, from PACE_STAGES on (between them a line); */
#define SCENT_PAD    320        /* ... laid with the D-pad, whose hand is slower: /256 of it */
#define ANT_V        {158, 236} /* an ant's way in a frame, Q8 px */
#define SPAWN_GAP    {34, 19}   /* frames between two ants of a nest */
#define PACE_STAGES  8          /* the gardens after which nothing gets quicker any more, but the waiting at the edge ... */
#define EDGE_LESS    5          /* ... frames less in each garden from there on, */
#define EDGE_MIN     50         /* ... down to this */
#define ANTS         72
#define SMELL_R      11         /* px from which an ant finds a scent; */
#define SMELL_LOST_R 16         /* ... when it follows none, */
#define NEST_PEN     26         /* a line that starts this near to a nest begins in it */
#define SMELL_NEST_R 20         /* ... in its first steps out of the nest */
#define SMELL_NEST_T 36
#define ANT_TURN     13         /* 1/256 of a turn, a frame */
#define FOOD_SMELL_R 38         /* it smells the picnic itself */
#define FOOD_R       17
#define SHY          2          /* px from the water where an ant without a line stops; one with a line slips along the shore */
#define EDGE_WAIT    {170, 80}  /* so long it dares not go on (the "!"), then it falls in, or is lost in the tall grass: the end */
#define EDGE_FIRST   {300, 230} /* ... in the first two gardens */
#define EDGE_PAD     350        /* ... for a run with the D-pad, whose hand is slower: /256 of it */
#define EDGE_RED     75         /* ... the last frames of it: a red "!" */
#define SMELL_EDGE_R 28         /* meanwhile any fresh line this near fetches it, old or new */
#define SMELL_EDGE_1 48         /* ... in the first two gardens: a line drawn anew from the nest does it too */
#define QUEUE        11         /* px: those behind it wait too */
#define SHORE        5          /* a scent drawn over a puddle's edge is laid this far outside it ... */
#define SHORE_IN     16         /* ... if it was not further in than this */
#define BRIDGE_HALF  8
#define BREAK_T      150        /* frames the cross shows where water breaks a line */
#define EDGE         4          /* px inside the garden: the tall grass begins, it stops there too */

#define QUOTA_FIRST  8          /* ants to feed in the first garden, */
#define QUOTA_MORE   2          /* ... more in each one after it, */
#define QUOTA_MAX    24
#define STREAK_2     12         /* fed since the last "!": each counts 2, */
#define STREAK_3     36         /* ... 3 */
#define TREAT_BONUS  5          /* a berry carried to the picnic */
#define CLEAN_BONUS  10         /* a garden without a "!" */
#define SHOO_BONUS   3
#define WAIT_FIRST   (9 * SEC)  /* the ants wait in the nest for the first scent, at most so long */
#define WAIT_NEXT    (4 * SEC)
#define WAIT_OTHER   (3 * SEC)  /* the other nest, after the first one */
#define WAIT_STRAY   (6 * SEC)  /* a newcomer's first garden: after a "!" no more come out until he draws again, at most so long */

#define SHOE_FROM    2          /* the stage with the first shoe, */
#define SHOE_R       24         /* the scent it treads off, the shadow */
#define SHOE_KILL    15         /* ... the ants it hits: well inside it */
#define SHOE_WARN    {190, 120} /* its shadow grows for so long; ants in it run, */
#define SHOE_DODGE   58         /* ... and in its last frames no ant steps into it: they stop at its rim */
#define SHOE_WAIT    {430, 200} /* between two shoes */
#define SHOE_STAY    40
#define SHOE_LIFT    20
#define RAIN_FROM    4          /* the watering can: washes the scent off, does no harm to an ant */
#define RAIN_R       30
#define RAIN_V       320        /* Q8 px a frame */
#define RAIN_WARN    70
#define RAIN_WAIT    {760, 420}
#define BIRD_FROM    5
#define BIRD_WARN    54
#define BIRD_WAIT    {900, 480}
#define BIRD_REACH   20
#define BIRD_LOOK    {210, 130} /* frames it looks round, an arrow over it, before it eats the ant that is nearest: the end */
#define BIRD_BORED   90         /* ... nobody near for so long after that: it leaves */
#define BIRD_SHOO_R  24

#define PEN_V0       330        /* the drum major with the D-pad: Q8 px a frame at first, */
#define PEN_V1       1080       /* ... after PEN_ACC frames, */
#define PEN_VDRAW    860        /* ... at most this while he lays scent */
#define PEN_ACC      16

#define ENTER_T      26         /* the garden comes out of the dark */
#define WIN_T        120
#define LOST_T       76         /* frames from the lost ant to the panel */
#define DARK_T       18         /* ... the last frames of WIN_T: into the dark */
#define RETRY_LOCK   36         /* frames the panel ignores the button (no accidental retry) */
#define BOT_START    20
#define MEDAL_SCORES {100, 250, 500, 1000}      /* bronze, silver, gold, pearl (DESIGN.md "Balance"), */
#define MEDAL_PAD    {100, 180, 280, 450}       /* ... for a run without a finger: the D-pad's hand is slower, its lines cruder */

#define ZOOM_H       440        /* a phone held upright: the lines asked for (rs_screen_zoom) */

/* ---- the gardens (gardens.c) ------------------------------------------------------------------------------------ */
enum { SH_WATER, SH_STONE, SH_RULER, SH_FORK };        /* a ruler or a fork lies across water: a bridge */
typedef struct shape { int16_t kind, u0, v0, u1, v1, r; } shape;       /* a line u0, v0 .. u1, v1, r px thick each way */
typedef struct nest { int16_t u, v, ang; } nest;       /* its ants go straight on at ang (256: a turn, 64: down v) */
#define SHAPES       12
#define TREATS       3
#define NESTS        2
typedef struct garden {
    int16_t tier;                       /* 0 the first one, 1 easy, 2, 3 */
    int16_t food_u, food_v;
    int16_t nests, shapes, treats;
    nest n[NESTS];
    shape s[SHAPES];
    int16_t treat[TREATS][2];
} garden;
#define GARDENS      18
extern const garden gardens[GARDENS];
void garden_get(garden *g, int id, int mirror);        /* mirror: v turned round */

/* ---- play.c: the rules ------------------------------------------------------------------------------------------ */
typedef struct dot {
    int16_t u, v;                       /* px */
    uint16_t stroke;                    /* the line it belongs to */
    uint8_t ang, on;                    /* where the line goes; 0: washed off, trodden on; 2: laid with the D-pad */
    int32_t born;
} dot;

enum { AS_NONE, AS_WALK, AS_FED, AS_WET, AS_FLAT, AS_GONE, AS_EATEN };
typedef struct ant {
    uint8_t st, ang, carry, nest;       /* carry: a berry + 1 */
    int16_t t, age;
    int32_t u, v;                       /* Q8 */
    int32_t on;                         /* the dot it follows (its number since the garden began), -1: straight on */
    int32_t left;                       /* the last dot of the line it left, -1 */
    int16_t wait, edge;                 /* 1 it stops at the water or the grass, 2 behind one that does; frames it has stood at the edge */
    uint16_t line, left_line;
} ant;

enum { HZ_WAIT, HZ_WARN, HZ_ON, HZ_OFF };
typedef struct hazard { int16_t st, t, u, v, n, dv; int32_t pos; } hazard;

enum { PH_ENTER, PH_PLAY, PH_WIN, PH_LOST };
typedef struct world {
    garden g;
    int id, mirror, stage;              /* gardens fed so far */
    int phase, t;
    int first;                          /* the player's first garden: the hand shows the way until he draws */
    int score, need, quota, scares_here, streak, fed, lost, scares;     /* scares: ants that stood at an edge */
    int drawn;                          /* the first scent of this garden is down */
    int since;                          /* frames since the first ant set out */
    int stray;                          /* ... since one stopped at an edge, with no line begun and no ant fed after it; 0: none */
    int spawn[NESTS], open[NESTS];      /* frames to a nest's next ant; its ants are on their way */
    dot d[DOT_RING];
    int32_t head, tail;                 /* the dots' numbers: tail .. head - 1 */
    uint16_t stroke;
    ant a[ANTS];
    int32_t pen_u, pen_v;               /* Q8: the drum major */
    int fingered;                       /* a finger has drawn in this run (the medals) */
    int pen_down, pen_run, pen_pad, pen_nest;    /* laying scent; frames he has been running; with the D-pad; the nest B takes him to */
    int32_t raw_u, raw_v;               /* where the line is, before the shores push it */
    int32_t soft_u, soft_v;             /* a finger, steadied */
    int gap;                            /* the line was broken (water, a stone): the next dot begins another */
    int treat_st[TREATS];               /* 0 lies there, 1 carried, 2 eaten */
    int16_t treat_u[TREATS], treat_v[TREATS];
    hazard shoe, rain, bird;
    int bird_dir;
    uint32_t bagged;                    /* the gardens seen, a bit each: none comes twice before all have */
    int pop, pop_t, clean;              /* the last points, frames since; the last garden was fed without a "!" */
    int events;                         /* EV_* of the last step */
    int ev_u, ev_v;
    uint32_t frames;
    rs_rng rng;
} world;
enum { EV_FED = 1, EV_BERRY = 2, EV_WET = 4, EV_FLAT = 8, EV_GONE = 16, EV_EATEN = 32, EV_WIN = 64, EV_NEXT = 128, EV_SHADOW = 256,
       EV_STOMP = 512, EV_RAIN = 1024, EV_BIRD = 2048, EV_SHOO = 4096, EV_LINE = 8192, EV_OUT = 16384, EV_PICK = 32768,
       EV_STREAK = 65536, EV_OVER = 131072, EV_SCARE = 262144 };

typedef struct input {
    int du, dv, a, home;                /* the D-pad (garden's sides), A, and B: back to the nest at once */
    int touch, tu, tv;                  /* a finger is down, where (px) */
} input;

void world_init(world *w, uint32_t seed, int first);
void world_garden(world *w, int id, int mirror);       /* into this one, at the pace of w->stage */
void world_step(world *w, const input *in);
int  pace(const world *w, const int range[2]);         /* between range[0] and range[1], by the stage */
int  water_depth(const garden *g, int u, int v);       /* Q3 px inside water (> 0), outside (< 0); on a bridge: far outside */
int  stone_depth(const garden *g, int u, int v, int *nu, int *nv);     /* the same; the way out, Q8 */
int  shape_dist(const shape *s, int u, int v, int *nu, int *nv);       /* Q3 px from its edge (< 0: inside); Q8 normal */
int  scent_life(const world *w);
int  scent_left(const world *w, const dot *p);         /* 0 .. 256: how fresh it is */
int  scent_max(const world *w);
int  edge_left(const world *w, const ant *a);           /* the frames an ant at the edge still waits */
int  nest_thirsty(const world *w, int n);              /* its line has all but faded, and more ants are needed than follow one */
int  run_medal(const world *w);                        /* 0 none .. 4 */
int  isqrt(int v);
int  isin(int a);                                       /* 256: a turn; -4096 .. 4096 */
int  iatan(int dv, int du);                             /* 0 .. 255 */

/* ---- bot.c: the test hook ----------------------------------------------------------------------------------------- */
#define BOT_LEVELS   3                                  /* 0 a first-time player, 1 a good one, 2 a very good one */
#define WAY_MAX      64
typedef struct bot_mem {
    int16_t way[WAY_MAX][2];                            /* the line it draws now, corner by corner */
    int ways, at, down, mode, t;
    int think, next[NESTS];                             /* frames until it acts; when each nest's line needs it again */
    int patch;                                          /* a short line round a shoe: the food does not end it */
    int which, redo, shoe_t, hole_t, bird_t, lost_t, garden, fetch;     /* the nest it draws for; what it has seen, and since when */
    int wob_u, wob_v, to_u, to_v;                       /* its shaking hand */
    int pad, du, dv, hold;                              /* with a D-pad */
    int32_t hu, hv;                                     /* the finger, Q8 */
    rs_rng rng;
} bot_mem;
int  bot_route(const world *w, int u, int v, int avoid, int16_t way[][2], int max);    /* corners from u, v to the picnic; 0: none */
void bot_decide(const world *w, bot_mem *m, int level, int pad, input *in);

/* ---- ground.c: the ground and the scent --------------------------------------------------------------------------- */
int  tall(void);                                        /* a phone held upright */
int  sx_of(int u, int v);                               /* the garden's places on the stage */
int  sy_of(int u, int v);
int  sang_of(int ang);
void stage_to_garden(int x, int y, int *u, int *v);
void ground_init(void);
void ground_begin(const garden *g, int theme);          /* paints it, a few rows each ground_step */
void ground_step(int all);
int  ground_ready(void);
void scent_draw(const world *w);
void scent_clear(void);
void scent_repaint(const world *w);
void ground_state(void);
void ground_shape_changed(void);

/* ---- draw.c -------------------------------------------------------------------------------------------------------- */
enum { ST_TITLE, ST_PLAY, ST_OVER };
typedef struct view { int state, st_t, best, new_best, paused, touch, finger, shoo; } view;       /* shoo: the hand on the robin */
void draw_init(void);
void draw_frame(const world *w, const view *v);
void draw_state(void);
void draw_state_loaded(void);

/* ---- sound (main.c) ------------------------------------------------------------------------------------------------ */
enum { SFX_FED, SFX_BERRY, SFX_WET, SFX_FLAT, SFX_GONE, SFX_CHIRP, SFX_PECK, SFX_SHOO, SFX_LINE, SFX_FALL, SFX_RAIN, SFX_OUT,
       SFX_PICK, SFX_WIN, SFX_STREAK, SFX_COUNT };
#define SFX_HOUSE SFX_COUNT                             /* first slot of the house sounds (ha_init) */

#endif
