/*
 * Toucan Tempo: can a person see the first note coming? The whole game runs (linked like the headless runner) and a player plays
 * it from the PICTURE alone: this drummer knows neither the song's clock nor the phrase, it looks at the pixels of the track.
 *   - it sees the picture 100 ms late, finds the line that travels and the berries by their colours, and by the head on the
 *     track whose turn it is; it remembers the berries of the call (the echo phrases);
 *   - once it has watched the line for 10 frames of a sweep it works out when the line will meet a berry, and strikes then, with a
 *     hand that is unsure by 40 ms (a bell); before that it can only react. Its press comes 70 ms late, as on a phone.
 * It must hit the first note of the phrases as well as the others, in every part of the song, in the echo phrases, in the very
 * first phrase of a run, and the next note after a pause at any moment.
 *   toucantempo_eyes [runs of each kind]      default 4
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/toucantempo/LICENSE.
 */
#include "rs_desktop.h"
#include "game.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

static int fails;
static void check(int ok, const char *what)
{
    printf("  %s %s\n", ok ? "ok  " : "FAIL", what);
    fails += !ok;
}

/* ---- the eyes: the 4:3 picture's track (draw.c track_at: two lanes from line 40 on) ---------------------------------- */
#define TOP    40
#define LATE   6                        /* frames: the eye and the head */
#define WATCH  10                       /* frames of a sweep before its speed is known */
#define HAND   4                        /* frames: the phone's delay */
#define SPREAD 40                       /* ms: the hand */
#define SEEN   64
typedef struct sight { int line, toucan, n, x[2 * NOTES_MAX], lane[2 * NOTES_MAX]; } sight;     /* line: -1 none */
static sight seen[SEEN];

static int is(uint16_t c, int r, int g, int b)
{
    r -= (c >> 11) * 255 / 31, g -= (c >> 5 & 63) * 255 / 63, b -= (c & 31) * 255 / 31;
    return r * r + g * g + b * b < 300;
}

static void look(sight *s)
{
    const uint16_t *f = rs_host_framebuffer();
    int w = rs_screen_width(), fur = 0;
    memset(s, 0, sizeof *s);
    s->line = -1;
    for (int x = 16; x < 306 && x < w; x++) {
        int lit = 0;
        for (int y = TOP + 4; y < TOP + 44; y++) lit += is(f[y * w + x], 255, 240, 150);
        if (lit >= 24 && s->line < 0) s->line = x;
        for (int y = TOP - 14; y < TOP + 34; y++) fur += is(f[y * w + x], 226, 172, 92);
    }
    s->toucan = fur < 6;
    for (int lane = 0; lane < 2; lane++) {
        int run = 0, y0 = TOP + (lane == HIGH ? 18 : 34);
        for (int x = 16; x < 306 && x < w; x++) {
            int c = 0;
            for (int y = y0 - 5; y < y0 + 6; y++) {
                static const int berry[8][3] = {{255, 140, 120}, {232, 60, 62}, {156, 28, 62}, {140, 214, 255}, {56, 138, 232}, {32, 72, 164},
                                                {255, 240, 150}, {250, 196, 64}};       /* red, blue, gold */
                for (int k = 0; k < 8; k++) if (is(f[y * w + x], berry[k][0], berry[k][1], berry[k][2])) { c++; break; }
            }
            if (c >= 4) { run++; continue; }                    /* (a cross is thinner) */
            if (run >= 7 && s->n < 2 * NOTES_MAX) s->x[s->n] = x - run / 2, s->lane[s->n++] = lane;
            run = 0;
        }
    }
}

/* ---- the player --------------------------------------------------------------------------------------------------------- */
typedef struct target { int x, lane, done, err, shown; } target;     /* shown: in the answer too */
static target todo[NOTES_MAX * 2];
static int ntodo, was_toucan, frames, press[2][8];
static uint32_t rnd = 77;
static int draw(int n) { rnd ^= rnd << 13, rnd ^= rnd >> 17, rnd ^= rnd << 5; return (int)(rnd % (uint32_t)n); }
static int unsure(void) { return (draw(256) + draw(256) + draw(256) + draw(256) - 510) * SPREAD / 148; }

static void remember(const sight *s, int i)
{
    for (int k = 0; k < ntodo; k++)
        if (todo[k].lane == s->lane[i] && abs(todo[k].x - s->x[i]) < 6) { todo[k].shown |= s->toucan; return; }
    if (ntodo < NOTES_MAX * 2 && !s->toucan) todo[ntodo++] = (target){s->x[i], s->lane[i], 0, unsure(), 0};
}

static uint16_t play(void)
{
    const sight *s = &seen[(frames + SEEN - LATE) % SEEN];
    uint16_t pad = 0;
    if (frames > LATE && s->line >= 0) {
        if (!s->toucan && was_toucan) ntodo = 0;
        was_toucan = s->toucan;
        for (int i = 0; i < s->n; i++) remember(s, i);
        /* the sweep so far: how far back the line went steadily right */
        int n = 1, first = s->line;
        for (; n < 30 && n < frames - LATE; n++) {
            const sight *b = &seen[(frames + SEEN * 2 - LATE - n) % SEEN];
            if (b->line < 0 || b->line > first || first - b->line > 8 || b->toucan != s->toucan) break;
            first = b->line;
        }
        for (int k = 0; k < ntodo && s->toucan; k++) {
            int head = 1;                       /* the first berry must be seen in the answer: its moment is not to be guessed */
            for (int i = 0; i < ntodo; i++) head &= todo[i].x >= todo[k].x;
            if (todo[k].done || (head && !todo[k].shown)) continue;
            double when = 1e9;                  /* frames from now */
            if (n > WATCH && s->line > first) when = (todo[k].x - s->line) * (double)(n - 1) / (s->line - first) - LATE + todo[k].err * 0.06;
            else if (s->line >= todo[k].x) when = 0;
            if (when > 0.5) continue;
            todo[k].done = 1;
            press[todo[k].lane][(frames + HAND) % 8] = 1;
        }
    }
    for (int lane = 0; lane < 2; lane++) {
        if (press[lane][frames % 8]) pad |= lane == LOW ? RS_BTN_LEFT : RS_BTN_A;
        press[lane][frames % 8] = 0;
    }
    return pad;
}

/* ---- the runs ------------------------------------------------------------------------------------------------------------- */
typedef struct tally { int first, first_of, rest, rest_of; } tally;

static void frame(uint16_t extra)
{
    rs_host_set_pad(0, (uint16_t)(play() | extra), 1);
    rs_host_frame();
    frames++;
    look(&seen[frames % SEEN]);
}

static void start(int round, int seed)
{
    char o[32];
    snprintf(o, sizeof o, "round=%d", round), rsd_option(o);
    snprintf(o, sizeof o, "seed=%d", seed), rsd_option(o);
    rs_host_init(rs_game_main());
    memset(seen, 0, sizeof seen);
    memset(press, 0, sizeof press);
    for (int i = 0; i < SEEN; i++) seen[i].line = -1;
    ntodo = frames = was_toucan = 0;
}

/* each run in a process of its own: a game starts only once in one. The child writes its numbers, the parent adds them up */
static int child(int fd[2])
{
    fflush(stdout);
    if (pipe(fd)) exit(2);
    pid_t p = fork();
    if (p < 0) exit(2);
    close(fd[p ? 1 : 0]);
    return !p;
}
static void done(int fd, const int *v, size_t n) { if (write(fd, v, n * sizeof *v) < 0) _exit(2); _exit(0); }
static int result(int fd, int *v, size_t n)
{
    int ok = read(fd, v, n * sizeof *v) == (ssize_t)(n * sizeof *v);
    close(fd);
    wait(NULL);
    if (!ok) check(0, "a run ends well");
    return ok;
}

static int hit(int note) { return note == NS_GOOD || note == NS_GREAT; }

/* `rounds` rounds from `round` on: what became of the notes; only: the kind of phrase counted (-1: all). warm: one round
 * more before them, not counted (in the middle of the song the game has long learned the phone's delay) */
static void run(int round, int seed, int warm, int rounds, int only, tally *t)
{
    int fd[2], v[4] = {0, 0, 0, 0};
    rnd += 7919;                                                /* (another hand each time) */
    if (!child(fd)) {
        if (result(fd[0], v, 4)) t->first += v[0], t->first_of += v[1], t->rest += v[2], t->rest_of += v[3];
        return;
    }
    start(round, seed);
    round += warm;
    const world *w = game_world();
    int judged = -1;
    for (int f = 0; f < 60 * SEC && !w->over_t && judged < round + rounds - 1; f++) {
        frame(0);
        ((world *)w)->p[0].errors = -99;        /* the notes are counted here, so no phrase breaks and ends the run */
        if (w->round < 0 || !w->closed || w->round == judged || (round && w->round < round)) continue;
        judged = w->round;
        if (only >= 0 && w->ph.kind != only) continue;
        v[0] += hit(w->p[0].note[0]), v[1]++;
        for (int i = 1; i < w->ph.n; i++) v[2] += hit(w->p[0].note[i]), v[3]++;
    }
    done(fd[1], v, 4);
}

static int percent(int n, int of) { return of ? n * 100 / of : 0; }

/* a pause `at` frames into the third round or so, then on: is the next note played? -1: no note was left in that answer */
static int paused_run(int round, int seed, int at)
{
    int fd[2], ok = -1;
    rnd += 7919;
    if (!child(fd)) return result(fd[0], &ok, 1) ? ok : -1;
    start(round, seed);
    const world *w = game_world();
    for (int i = 0; i < at; i++) frame(0);
    if (!w->turn || w->closed || w->over_t) done(fd[1], &ok, 1);
    int next = -1;
    for (int i = w->ph.n - 1; i >= 0; i--) if (w->p[0].note[i] == NS_WAIT) next = i;
    int r = w->round;
    frame(RS_BTN_SELECT);
    memset(press, 0, sizeof press);
    for (int i = 0; i < 50; i++) { rs_host_set_pad(0, 0, 1); rs_host_frame(); }        /* the menu; nobody drums */
    /* it looks at the picture again: what it had meant to strike is still to be struck */
    memset(seen, 0, sizeof seen);
    for (int i = 0; i < SEEN; i++) seen[i].line = -1;
    for (int i = 0; i < ntodo; i++) todo[i].done = 0;
    for (int i = 0; i < ntodo; i++)
        for (int k = 0; k < w->ph.n; k++)                       /* (the berries picked before the pause are gone from the track) */
            if (hit(w->p[0].note[k]) && todo[i].lane == w->ph.lane[k] && abs(todo[i].x - (129 + w->ph.step[k] * 12)) < 6) todo[i].done = 1;
    frame(RS_BTN_SELECT);
    while (w->round == r && !w->closed && !w->over_t) frame(0);
    if (next >= 0) ok = hit(w->p[0].note[next]);
    done(fd[1], &ok, 1);
    return ok;
}

int main(int argc, char **argv)
{
    int runs = argc > 1 ? atoi(argv[1]) : 4;
    static const char *const opts[] = {"ready=1", "music=0", "sound=0"};
    for (size_t i = 0; i < sizeof opts / sizeof *opts; i++) rsd_option(opts[i]);
    tally t = {0, 0, 0, 0};
    for (int s = 1; s <= runs * 4; s++) run(0, s, 0, 1, -1, &t);
    printf("       the first phrase of a run: first note %d of %d, the others %d %%\n", t.first, t.first_of, percent(t.rest, t.rest_of));
    check(t.first_of == runs * 4 && percent(t.first, t.first_of) >= 95, "the very first note of a run is hit (95 in 100)");
    tally all = {0, 0, 0, 0};
    int worst = 100;
    for (int tier = 0; tier < SONG_TIERS; tier++) {
        memset(&t, 0, sizeof t);
        for (int s = 1; s <= runs; s++) run(song_tier_round[tier] + (tier == 0) - (tier > 0), s * 31, 1, 3, -1, &t);
        int p = percent(t.first, t.first_of);
        printf("       %d beats a minute: first note %3d %% of %d, the others %3d %%\n", song_bpm[tier], p, t.first_of, percent(t.rest, t.rest_of));
        if (p < worst) worst = p;
        all.first += t.first, all.first_of += t.first_of, all.rest += t.rest, all.rest_of += t.rest_of;
    }
    printf("       all: first note %d %%, the others %d %%\n", percent(all.first, all.first_of), percent(all.rest, all.rest_of));
    check(percent(all.first, all.first_of) >= 95 && worst >= 85, "the first note of a phrase is hit at every tempo (95 in 100, 85 at the worst)");
    memset(&t, 0, sizeof t);
    for (int s = 1; s <= runs * 2; s++) {
        run(ECHO_FROM - 1, s * 7, 1, 1, PH_ECHO, &t);
        run(ECHO_FROM + 5 * ECHO_EVERY - 1, s * 7, 1, 1, PH_ECHO, &t);
        run(SONG_LOOP_ROUND, s * 7, 1, 3, PH_ECHO, &t);
    }
    printf("       the echo phrases: first note %d %% of %d, the others (by heart) %d %%\n", percent(t.first, t.first_of), t.first_of, percent(t.rest, t.rest_of));
    check(t.first_of >= runs * 4 && percent(t.first, t.first_of) >= 88, "... and in the echo phrases, whose other berries hide (88 in 100)");
    int n = 0, ok = 0;
    for (int s = 1; s <= runs * 10; s++) {
        int r = paused_run(1 + s % 20, s, 230 + draw(200));
        if (r >= 0) n++, ok += r;
    }
    printf("       a pause at any moment of an answer: the next note %d of %d\n", ok, n);
    check(n >= runs * 3 && percent(ok, n) >= 88, "after a pause the next note is hit (88 in 100)");
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
