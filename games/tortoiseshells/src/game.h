/*
 * Tortoise Shells: shared declarations.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/tortoiseshells/LICENSE.
 *
 * play.c is the game rules (no drawing, no sound: deterministic, testable alone: tests/test_rules.c), gardens.c the
 * gardens and who waits in them, bot.c the rivals' brain (and the test hook's players); draw.c is the video, main.c the
 * flow (the title with the players joining, play, game over), input, sound, save RAM, options and save states. The house
 * style kit is games/common (docs/art-direction.md).
 */
#ifndef GAME_H
#define GAME_H

#include <stdint.h>
#include "rs.h"
#include "house_touch.h"

#define MAX_PLAYERS 4                   /* the house kit's HU_MAX_PLAYERS: 4 pads */
#define TORTS       4                   /* tortoises in a garden: the players first, then the rivals */
#define SEC         60                  /* frames */
#define Q8_ONE      256

/* the garden: always this way round in the rules; a phone held upright shows it turned a quarter (draw.c view_*) */
#define CELL        16
#define GW          19                  /* cells, the hedge round it included */
#define GH          13
#define FIELD_W     (GW * CELL)
#define FIELD_H     (GH * CELL)

/* ---- tuning: every gameplay number is here ------------------------------------------------------------------- */
#define Q8(px100)     ((px100) * Q8_ONE / 100)          /* hundredths of a pixel (a frame) */
#define WALK_V        Q8(115)   /* a player's walk */
#define BOX           6         /* px: half the square that the walls stop (a 16-px gap is wide enough) */
#define BODY_R        9         /* px: a pea's middle this near a tortoise out of its shell hits it ... */
#define BODY_R_ME     7         /* ... a player's: well inside the picture */
#define SHELL_R       12        /* ... this near a shell, it hits that (more: a last moment's hide still counts) */
#define TOUCH_R       15        /* px between the middles of two tortoises that touch */

#define FRESH_REST    18        /* the head must have been out this long for a hide to be a FRESH one: ... */
#define PERFECT_T     13        /* ... a pea that comes within this many frames of it goes back where it came from */
#define IDLE_FREE     3         /* hides in a row that met no pea: after so many the head must have been out longer to be FRESH ... */
#define IDLE_REST     20        /* ... this much for each one more (who presses in rhythm and never looks only gets it bounced) ... */
#define IDLE_MOST     5         /* ... up to here; */
#define IDLE_OVER     58        /* the head out this long: forgotten */
#define TAP_T         14        /* the button let go this soon: a tap, the tortoise spits a pea */
#define HIDE_MIN      4         /* a hide lasts at least this long */
#define HIDE_MAX      96        /* the breath: a hide takes one a frame, and comes back one a frame outside; none left: out! */
#define HIDE_COST     14        /* ... going in takes this much */
#define HIDE_COST_HASTY 20      /* ... or this, when the head was hardly out */
#define HIDE_WIN      48        /* ... a pea sent back gives this much back */
#define HIDE_WARN     60        /* the shell trembles from here */
#define REST          7         /* the head stays out at least this long */
#define TIRED_T       48        /* out of breath: no hiding for this long */
#define RELOAD        24        /* frames between two peas of a player */
#define PEAS_EACH     3         /* its peas in the garden at once */

#define SLIDE_V       Q8(290)   /* a fresh hide while walking: the shell slides (about 45 px) */
#define SLIDE_KEEP    240       /* /256 of the speed kept each frame */
#define RAM_V         Q8(100)   /* a shell faster than this makes a tortoise dizzy */
#define DIZZY_T       54        /* dizzy: no walking, no hiding, no peas */
#define DIZZY_ME      34        /* ... a player's tortoise */

#define PEA_V         Q8(185)   /* a player's pea */
#define PEA_BACK      330       /* /256: a perfect hide sends it back this much faster ... */
#define PEA_BACK_RIVAL 296      /* ... a rival's shell a little less */
#define PEA_BACK_MIN  Q8(200)   /* ... at least this fast */
#define PEA_MAX       Q8(390)
#define PEA_BOUNCES   2         /* off the walls; the next one pops it */
#define PEA_SAFE_T    16        /* a tortoise's own pea leaves it alone for this long (or until it bounced) */
#define HEAT_MAX      5         /* returns that count (the colour, the points) */
#define ASSIST        20        /* /256 of a turn: a pea spat this close to a tortoise in sight goes to it */

/* one pea ends the run: so it is seen coming, always, and the last moment still counts */
#define GRACE_T       6         /* the world stands still this long when a pea touches a player: a press now still hides */
#define ACT_MIN       44        /* frames from a rival's full cheeks to its pea at a player, at least */
#define BACK_MIN      38        /* ... from a rival's shell, a pea sent back; */
#define BACK_NEAR     64        /* px: nearer than this a rival's shell sends nothing back, the pea only bounces off */
#define VOLLEY        92        /* frames between two rivals' breaths: they take turns; less from garden to garden ... */
#define VOLLEY_MIN    34
#define LESSON_NEAR   46        /* px: the first pea of a run comes at half speed from here, until one has met the shell */
#define LESSON_T      72        /* ... and that one flies back however early the hide: so one sees what the shell is for */

#define FLIP_T        66        /* on its back */
#define SAFE_T        90        /* then blinking: nothing hurts */
#define HIT_STOP      7
#define PTS_KO        1         /* a rival on its back: this ... */
#define PTS_HEAT      1         /* ... and this for each time that pea was sent back */
#define PTS_KING      4         /* the big one down for good */
#define PTS_CLEAR     2         /* a garden won */
#define PTS_BERRY     2
#define PTS_LEAF      3         /* a lettuce when one is worn already */
#define BERRY_ODDS    40        /* per cent: a broken pot leaves a strawberry */
#define ITEM_T        (10 * SEC)

#define INTRO_T       54        /* everyone rolls to its place */
#define CLEAR_T       64        /* a garden won */
#define ROUND_T       120       /* a round of a match over */
#define OVER_T        70        /* hit: up it goes, it lands (24), 46 more until the panel */
#define KING_EVERY    5         /* gardens: the big tortoise */
#define ROUNDS        5         /* of a match (2 to 4 players) */
#define PTS_ROUND     2         /* ... the last one on its feet */

#define POD_T         64        /* a ripe pod swells for this long, then a wild pea flies out of the hedge */
#define POD_FROM      4         /* from this garden on, now and then */
#define POD_EVERY     (8 * SEC)
#define LATE_T        (18 * SEC)        /* a garden that takes this long: the pods ripen, faster and faster */
#define LATE_T_MATCH  (11 * SEC)
#define POD_LATE      (3 * SEC)
#define POD_FAST      50

#define PANEL_DELAY   OVER_T
#define RETRY_LOCK    36        /* frames the panel ignores the button (no accidental retry) */
#define BOT_START     20        /* frames on the title before the bot starts the run */
#define MEDAL_SCORES  {20, 45, 100, 200}          /* bronze, silver, gold, pearl (DESIGN.md "Balance") */

#define ZOOM_H        460       /* a phone held upright: the lines asked for (rs_screen_zoom; DESIGN.md "Tall screen") */
#define FIELD_Y       32        /* the garden's top, stage y */

/* ---- the gardens (gardens.c) ------------------------------------------------------------------------------------- */
enum cell { C_SOIL, C_WALL, C_POT, C_POND, C_HEDGE, C_SHARDS };
enum kind { K_HERO, K_DOZY, K_SNAPPY, K_MIRROR, K_ROLLER, K_KING, KINDS };
#define GARDENS       12
#define KING_GARDEN   4

typedef struct tort {
    int state, t;               /* TS_*, frames in it */
    int32_t x, y, vx, vy;       /* Q8: its middle; what pushes it (a slide, a knock) */
    int32_t from_x, from_y;     /* the way to its place at a garden's start */
    int dir;                    /* 0..255, a turn: 0 right, 64 down */
    int walk;                   /* frames it has walked (the picture) */
    int kind, human, hp;
    int hide_t, fresh, dry, back;       /* hidden: for how long; a fresh hide; no pea when let go; a pea came off it */
    int rest, tired, want;      /* frames since the head came out; out of breath; a press kept for a moment */
    int puffed;                 /* the breath used, 0 .. HIDE_MAX */
    int reload, windup, wdir;   /* frames to the next pea; a rival takes a breath before it spits, that way */
    int breath;                 /* ... this long a breath */
    int idle;                   /* a player's hides in a row that met no pea */
    int spit_t, safe;
    int leaf;                   /* it wears a lettuce: that takes one pea */
    int score, kos;
    int held;                   /* the button, last frame */
    /* a rival's brain (bot.c) */
    int b_think, b_gx, b_gy, b_sx, b_sy, b_seen, b_plan, b_lead, b_hold, b_tap, b_dir, b_ram;
} tort;
enum { TS_OFF, TS_ROLL, TS_UP, TS_HIDE, TS_DIZZY, TS_FLIP, TS_CHEER };

#define PEAS   16
#define PEA_TRAIL 4
typedef struct pea {
    int on, owner;              /* the tortoise that sent it last, -1: a wild one */
    int32_t x, y, vx, vy, v;    /* Q8 */
    int heat, bounces, age;
    int serial, since;          /* a new number each time its way changes (the brains look at it again), frames since */
    int seen;                   /* frames since it could be seen coming: the full cheeks, the ripe pod, the shell it left */
    int brush;                  /* it touches this player (+1), the last moment (GRACE_T) */
    int32_t tx[PEA_TRAIL], ty[PEA_TRAIL];
} pea;

#define ITEMS  4
typedef struct item { int kind, x, y, t; } item;        /* px */
enum { IT_NONE, IT_BERRY, IT_LETTUCE };

#define FXS    16
typedef struct fx { int kind, x, y, t, n; } fx;         /* px; n: its heat, its points */
enum { FX_NONE, FX_PUFF, FX_RING, FX_CLINK, FX_POT, FX_POINTS, FX_LEAF };

enum phase { PH_INTRO, PH_PLAY, PH_CLEAR, PH_OVER };
typedef struct world {
    uint8_t cell[GH][GW];
    tort tr[TORTS];
    pea p[PEAS];
    item it[ITEMS];
    fx f[FXS];
    int players, match;         /* 2 to 4 players: a match, the free places for rivals */
    int garden;                 /* 1..: the garden of the run, the round of the match */
    int layout, last_layout, theme;
    int phase, t, total;        /* frames in the phase; since the start */
    int freeze;                 /* the hit stop */
    int late;                   /* the last moment: frames left to press */
    int volley;                 /* frames until another rival may take its breath */
    int met;                    /* peas that met the player's shell */
    int seen_min;               /* the shortest a pea that touched a player had been seen (tests) */
    int winner;                 /* the round's, -1 nobody; a run's end: the rival that did it */
    int culprit;                /* whose pea hit last, -1: a wild one */
    int pod_x, pod_y, pod_dir, pod_t, pod_wait;         /* a cell of the hedge; 0: no pod */
    int serial;
    int returns, best_heat;
    rs_rng rng;
    uint32_t seed;
    int events, ev_x, ev_heat;  /* EV_* of the last step, where (px), how hot */
} world;
enum { EV_SPIT = 1, EV_BACK = 2, EV_BLOCK = 4, EV_BOUNCE = 8, EV_POP = 16, EV_KO = 32, EV_HURT = 64, EV_RAM = 128, EV_POT = 256,
       EV_ITEM = 512, EV_CLEAR = 1024, EV_OVER = 2048, EV_HIDE = 4096, EV_TIRED = 8192, EV_START = 16384, EV_POD = 32768,
       EV_LEAF = 65536, EV_WINDUP = 131072, EV_LEAF_LOST = 262144 };

typedef struct input {
    int dir;                    /* 0..255, -1: stands */
    int a;                      /* held: into the shell; a tap: a pea */
    int b;                      /* held: into the shell, no pea when it is let go */
    int spit;                   /* a rival takes its breath to spit, that way (0..255), -1: no */
} input;

/* ---- play.c: the rules ------------------------------------------------------------------------------------------ */
void world_init(world *w, int players, uint32_t seed);
void world_garden(world *w, int n);             /* on to garden n (also the tests' and the screenshots' way there) */
void world_step(world *w, const input in[MAX_PLAYERS]);
int  icos(int dir);                             /* Q8 */
int  isin(int dir);
int  dir_to(int dx, int dy);                    /* 0..255 */
int  dir_diff(int a, int b);                    /* -128..127 */
int  isqrt32(uint32_t v);
int  cell_at(const world *w, int px, int py);
int  cell_stops(int c, int flying);             /* a pea flies over the pond */
int  in_sight(const world *w, int x0, int y0, int x1, int y1);  /* px: a pea gets there without a wall */
int  tort_alive(const tort *t);
int  foes(const world *w, int a, int b);

void garden_load(world *w, int layout, int flip, int spawn[TORTS][2]);  /* gardens.c; the places in cells: A B C D */
int  garden_rivals(world *w, int kinds[TORTS - 1]);

/* ---- bot.c -------------------------------------------------------------------------------------------------------- */
typedef struct skill {
    int walk;                   /* Q8 px a frame */
    int reload, windup;         /* frames */
    int react;                  /* frames before it acts on a pea it sees */
    int parry;                  /* per cent: it hides at the right moment (less for a hot pea) */
    int dodge;                  /* per cent of the others: it steps aside */
    int bank;                   /* per cent of its shots: it looks for one off the walls */
    int ram;                    /* per cent of its walks: a slide into the other one */
    int wobble;                 /* its aim, +- /256 of a turn */
    int pea_v;                  /* Q8 */
    int jitter;                 /* frames: how unsteady its timing is */
    int block;                  /* per cent of the rest: it hides much too early, which is safe; else it does nothing */
} skill;
void rival_skill(const world *w, int kind, skill *s);
#define BOT_LEVELS 3            /* 0: a first-time player, 1: a good one, 2: a very good one */
void rival_decide(world *w, int i, input *in);
void bot_decide(world *w, int i, int level, input *in);

/* ---- draw.c -------------------------------------------------------------------------------------------------------- */
enum { ST_TITLE, ST_PLAY, ST_DEAD, ST_OVER };      /* no "get ready": the title is the only menu */
typedef struct touch_view { int on; hu_stick stick; hu_button shell; } touch_view;      /* the fingers: the kit's stick and button */
void draw_init(void);
void draw_frame(const world *w, int state, int st_t, int best, int new_best, int paused, const touch_view *tv);
void draw_state(void);
void draw_state_loaded(void);       /* after a state saved on a screen of another size */
int  view_turned(void);             /* a phone held upright: the garden is shown a quarter turned */
int  view_dir(int dir);             /* a direction on the screen -> in the garden */
int  view_x(int x, int y);          /* px of the garden -> stage */
int  view_y(int x, int y);

/* ---- sound (main.c) ------------------------------------------------------------------------------------------------ */
enum { SFX_SPIT, SFX_BACK, SFX_BLOCK, SFX_BOUNCE, SFX_POP, SFX_KO, SFX_HURT, SFX_RAM, SFX_POT, SFX_HIDE, SFX_TIRED, SFX_BERRY,
       SFX_CLEAR, SFX_POD, SFX_COUNT };
#define SFX_HOUSE SFX_COUNT                                    /* first slot of the house sounds (ha_init) */

#endif
