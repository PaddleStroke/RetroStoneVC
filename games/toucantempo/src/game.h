/*
 * Toucan Tempo: shared declarations.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/toucantempo/LICENSE.
 *
 * play.c is the game rules (no drawing, no sound: deterministic, testable alone: tests/test_rules.c), bot.c the test
 * hook's players; draw.c is the video, main.c the flow (the title with the players joining, play, game over), input,
 * sound, save RAM, options and save states. The house style kit is games/common (docs/art-direction.md).
 *
 * TIME is the music's own: the rules are given the song's position (rs_music_clock: rows of run.mod, a row = a 16th note,
 * Q8), never a count of frames. A frame counter (world.t) only moves the pictures.
 */
#ifndef GAME_H
#define GAME_H

#include <stdint.h>
#include "rs.h"
#include "song.h"                       /* run.mod's table (tools/make_music.py) */

#define MAX_PLAYERS 4                   /* the house kit's HU_MAX_PLAYERS: 4 pads */
#define SEC         60                  /* frames */
#define ROW         256                 /* a 16th note of the song's time */
#define STEPS       16                  /* a bar: a phrase */
#define LEAD        SONG_LEAD           /* the pick-up before each phrase: two beats in which the runner comes to its first note */
#define HALF        (LEAD + STEPS)      /* a call, an answer */
#define ROUND_ROWS  (2 * HALF)

/* ---- tuning: every gameplay number is here ------------------------------------------------------------------- */
#define NOTES_MAX     10
#define LAST_STEP     13        /* no note after this one: the late presses are in before the next call */
#define GREAT_MS      55        /* a hit this close to its beat is great */
#define GOOD_MS       {180, 170, 160, 145, 132, 122, 116, 116, 116}    /* ... or good, by tier, when the notes leave the room: */
#define GOOD_LATE     4         /* from the dawn on: narrower by this much every round, down to GOOD_LEAST */
#define GOOD_GAP      46        /* ... never more than this % of the way to the next note of the same log */
#define GOOD_LEAST    72        /* ... but this at least */
#define GOOD_FIRST    112       /* ... and the first note of a phrase, which no beat before it helps to place, this, half the way to the next at most */
#define AGAIN         7         /* frames: a finger that bounces on the log it has just struck costs nothing */
#define REACH_MS      260       /* a press this far from a note is still taken for it: one mistake, not two; and a slow phone
                                 * learns from it */
/* the calibration: how late a player's presses come (the phone's touch, picture and sound delays, all in one), learned from
 * the presses themselves, all along: DESIGN.md "Timing" */
#define LAG_TOUCH     60        /* ms, before anything was learned */
#define LAG_PAD       25
#define LAG_MIN       (-60)
#define LAG_MAX       260
#define LAG_FAST      3         /* the first presses count for 1/3, then less and less ... */
#define LAG_SLOW      14        /* ... down to 1/14 */

/* the one mistake that ends a run is a BROKEN PHRASE: the first one. A phrase stands with a slip (phrase_limit), and each new
 * phrase begins without a fault */
#define PRACTICE      2         /* the first rounds break nothing */
#define GENTLE        4         /* ... and until this one (the four phrases that are always the same) one stands with a mistake more */
#define LONG          7         /* a phrase stands with one mistake, with two from this many notes on */
#define STRICT        28        /* from this one even a long phrase stands with one mistake only */
#define SEE_CRACK     30        /* frames: the crack is there to be seen this long before a mistake can break the phrase: a stumble is one slip */
#define BAND          4         /* cricket, frog, sloth, macaw: the music's channels 1 .. 4 */
/* the armadillo comes at the dawn (SONG_LOOP_ROUND), whatever the band: it stays, a flawless phrase pays one more */
#define PTS_GOOD      1
#define PTS_GREAT     2
#define ECHO_FROM     6         /* from this round on, one in ECHO_EVERY: all berries but the first hide after the call, double points */
#define ECHO_EVERY    3         /* (one in ECHO_LATE from the dawn on) */
#define ECHO_LATE     2
#define GOLD_FROM     10        /* from this one, one in GOLD_EVERY: without a mistake it pays GOLD_BONUS more */
#define GOLD_EVERY    6
#define GOLD_BONUS    5

#define OVER_SIT      24        /* frames the toucan sees stars after the blow that broke the phrase; then it sits down */
#define OVER_WAIT     72        /* frames between that blow and the results */
#define RETRY_LOCK    36        /* frames the panel ignores the button (no accidental retry) */
#define BOT_START     20        /* frames on the title before the bot starts the run */
#define MEDAL_SCORES  {90, 250, 500, 1000}       /* bronze, silver, gold, pearl (DESIGN.md "Balance") */

#define ZOOM_H        440       /* a phone held upright: the lines asked for (rs_screen_zoom; DESIGN.md "Tall screen") */

/* ---- play.c: the rules ------------------------------------------------------------------------------------------ */
enum { LOW, HIGH };                     /* the left log, the right log */
enum phrase_kind { PH_PLAIN, PH_ECHO, PH_GOLD };
typedef struct phrase {
    int kind, n;
    uint8_t step[NOTES_MAX], lane[NOTES_MAX];
} phrase;

enum note_state { NS_WAIT, NS_GOOD, NS_GREAT, NS_MISS };
enum mood { MD_NONE, MD_HAPPY, MD_PROUD, MD_OOPS, MD_OUT };
typedef struct player {
    int score, in;                      /* in: still playing (0: it broke a phrase) */
    uint8_t note[NOTES_MAX];            /* NS_*: this phrase's notes */
    int errors;                         /* notes missed, presses for nothing, in this phrase */
    int crack_t;                        /* frames since the slip that cracked the logs (on_the_brink) */
    int lag, presses;                   /* the calibration: ms * 16, the presses it was learned from */
    int off;                            /* the last press from its beat, ms (the log, the tests) */
    int hit_lane, hit_t, judged;        /* the last blow, frames since; it was for a note */
    int mood, mood_t;
    int pop, pop_t;                     /* the last points, frames since (the picture's +N) */
    int flawless, greats, goods, misses;        /* the whole run */
} player;

typedef struct world {
    player p[MAX_PLAYERS];
    int players, t;                     /* t: frames (the pictures only) */
    int32_t now, prev;                  /* the song's time, Q8 rows from its start (the loop unrolled) */
    int row_us;                         /* a row's length now */
    int round;                          /* -1: the count-in */
    int turn;                           /* 0: the call (and its pick-up), 1: the answer (and its own) */
    int called, closed;                 /* notes of the call played; the answer has been judged */
    phrase ph;
    int band, band_t;                   /* the animals playing; frames since the last one came */
    int guest_t;                        /* frames since the armadillo came */
    int result, result_t;               /* the last answer's: 0 lost (in the practice), 1 good, 2 flawless; frames since */
    int note_t[NOTES_MAX];              /* frames since each note was called, then since it was played */
    int over_t;                         /* frames since the last player was out (0: the concert goes on) */
    rs_rng rng;
    uint32_t seed;
    int ev[MAX_PLAYERS], events;        /* EV_* of the last step: each player's, everybody's */
} world;
/* a player's: a blow on a log, how it was judged, the phrase's end */
enum { EV_LOW = 1, EV_HIGH = 2, EV_GREAT = 4, EV_GOOD = 8, EV_WRONG = 16, EV_MISS = 32, EV_FLAWLESS = 64, EV_FINE = 128,
       EV_BROKEN = 256, EV_CRACK = 512 };
/* everybody's: the caller's blows, a round, the band */
enum { EV_CALL_LOW = 1, EV_CALL_HIGH = 2, EV_ROUND = 4, EV_JOIN = 8, EV_OVER = 16, EV_GUEST = 32 };

void world_init(world *w, int players, uint32_t seed);
/* one frame: the song's time now, a row's length (us), the logs each player struck since the last one (1 << LOW ...) */
void world_step(world *w, int32_t now, int row_us, const uint8_t hits[MAX_PLAYERS]);
/* a frame of the count after a pause: the song stands still at w->now, the picture runs up to it again from `shown`. A press
 * that plays a note well counts, any other is free */
void world_count(world *w, int32_t shown, const uint8_t hits[MAX_PLAYERS]);
void phrase_make(phrase *ph, int round, rs_rng *r, const phrase *before);
int32_t round_start(int round);                 /* Q8 rows: its pick-up */
int32_t bar_start(const world *w);              /* the first step of the bar whose turn it is (in the count-in: of the first call) */
int  round_tier(int round);                     /* 0 .. SONG_TIERS - 1; past the song's end, round its loop */
int  tier_first(int round);                     /* the first round of the tier that `round` is in, this time round */
int  tier_len(int tier);                        /* its rounds */
int  has_guest(const world *w);                 /* the armadillo is there */
int  ms_q8(const world *w, int ms);             /* ms -> Q8 rows, now */
int  note_window(const world *w, int i);        /* note i: how far a good press may be, ms */
int32_t note_time(const world *w, int i);       /* note i in the answer, Q8 rows */
int  phrase_limit(int round, int n);            /* the mistakes that break a phrase of n notes */
int  on_the_brink(const world *w, int p);       /* player p's next mistake in this phrase breaks it */

/* ---- bot.c: the test hook ----------------------------------------------------------------------------------------- */
#define BOT_LEVELS 3            /* 0: a first-time player, 1: a good one, 2: a very good one; 3: never wrong (the tests) */
uint8_t bot_decide(const world *w, int player, int level, int lag_ms, int32_t now, int row_us);

/* ---- draw.c -------------------------------------------------------------------------------------------------------- */
enum { ST_TITLE, ST_PLAY, ST_DEAD, ST_OVER };      /* no "get ready": the title is the only menu */
typedef struct view {
    int state, st_t, best, new_best, paused, touch;
    int count, count_t;         /* the count after a pause: 1 .. 4 (0: none), frames since that number came */
} view;
void draw_init(void);
void draw_frame(const world *w, const view *v);
void draw_state(void);
void draw_state_loaded(void);       /* after a state saved on a screen of another size */

/* ---- main.c -------------------------------------------------------------------------------------------------------- */
const world *game_world(void);          /* for tests/test_sync.c: the time the game believes, beside the sound it makes */

/* ---- sound (main.c) ------------------------------------------------------------------------------------------------ */
enum { SFX_LOW, SFX_HIGH, SFX_TOK, SFX_WRONG, SFX_MISS, SFX_SPLAT, SFX_CHEER, SFX_BREAK, SFX_JOIN, SFX_COUNT };
#define SFX_HOUSE SFX_COUNT                                    /* first slot of the house sounds (ha_init) */

#endif
