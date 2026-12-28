/*
 * Toucan Tempo: the beat of the game against the beat that is heard. The whole game runs (linked like the headless runner) with
 * a drummer that never misses, so the concert goes through every tempo and round its loop for as long as asked; only the
 * song's beat is audible (--opt solo=1, no sound effects). In the samples that go to the loudspeaker the test finds each
 * knock, and compares its place with the place where the game's own clock (world.now, which places the berries and judges
 * the presses) says that the beat is. The clock comes from the mixer, so the difference must stay the same, within a
 * millisecond or two, from the first beat to the last one; the test also says how far a clock counted in frames at the
 * song's written tempo would have drifted.
 * Then: a pause and its count, and a state saved in the middle of a row and loaded, leave the clock on the beat.
 *   toucantempo_sync [minutes]        default 12
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/toucantempo/LICENSE.
 */
#include "rs_desktop.h"
#include "game.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int fails;
static void check(int ok, const char *what)
{
    printf("  %s %s\n", ok ? "ok  " : "FAIL", what);
    fails += !ok;
}

#define KEEP  8192                      /* the last samples heard */
#define REACH 960                       /* 30 ms around the beat */
#define STEP  32                        /* a millisecond */
static int heard[KEEP];
static int64_t total;                   /* samples since the run began */
static uint16_t pad;

static void frame(void)
{
    int n;
    rs_host_set_pad(0, pad, 1);
    rs_host_frame();
    const int16_t *a = rs_host_audio(&n);
    for (int i = 0; i < n; i++) heard[(total + i) % KEEP] = a[i * 2] + a[i * 2 + 1];
    total += n;
}

/* the knock around sample `at`: where the sound's change grows the most in a millisecond; samples from `at`, or REACH */
static int onset(int64_t at)
{
    int64_t before = 0, best = 0;
    int where = REACH;
    for (int o = -REACH; o < REACH; o += STEP) {
        int64_t e = 0;
        for (int i = 0; i < STEP; i++) {
            int d = heard[(at + o + i + KEEP) % KEEP] - heard[(at + o + i - 1 + KEEP) % KEEP];
            e += (int64_t)d * d;
        }
        if (o > -REACH && e - before * 4 > best) best = e - before * 4, where = o;
        before = e;
    }
    return where;
}

typedef struct beats { int n, lost, low, high; double first, last, sum; } beats;

/* plays n frames, compares each beat */
static beats play(int frames, int *backwards)
{
    beats b = {0, 0, 100000, -100000, 0, 0, 0};
    int64_t wait[8];
    int nwait = 0, *off = malloc(sizeof(int) * (size_t)(frames / 10 + 10));
    for (int f = 0; f < frames; f++) {
        int32_t was = game_world()->now;
        int64_t start = total;                          /* this frame's sound begins here, as the clock is read */
        frame();
        const world *w = game_world();
        if (w->now < was) ++*backwards;
        /* a beat between here and the next frame: rows 1, 5, 9 ... of the song */
        int next = ((w->now - ROW + 4 * ROW - 1) / (4 * ROW)) * 4 * ROW + ROW;
        int64_t in = (int64_t)(next - w->now) * w->row_us * 32 / (ROW * 1000);
        if (in < total - start && w->now > ROW && nwait < 8 && (!nwait || wait[nwait - 1] < start + in - 2000)) wait[nwait++] = start + in;
        while (nwait && wait[0] + REACH + STEP < total) {
            int o = onset(wait[0]);
            if (o == REACH || abs(o) > REACH - 2 * STEP) b.lost++;
            else {
                if (o < b.low) b.low = o;
                if (o > b.high) b.high = o;
                off[b.n++] = o;
                b.sum += o;
            }
            memmove(wait, wait + 1, sizeof wait[0] * (size_t)--nwait);
        }
    }
    int part = b.n < 200 ? b.n / 2 : 100;
    for (int i = 0; i < part; i++) b.first += off[i], b.last += off[b.n - 1 - i];
    if (part) b.first /= part * 32.0, b.last /= part * 32.0;
    free(off);
    return b;
}

static void show(const char *what, const beats *b)
{
    printf("       %s: %d beats, %d not found; the knock is %.1f ms after the clock's beat (from %.1f to %.1f)\n", what, b->n, b->lost,
           b->n ? b->sum / b->n / 32 : 0, b->low / 32.0, b->high / 32.0);
}

int main(int argc, char **argv)
{
    int minutes = argc > 1 ? atoi(argv[1]) : 12, back = 0;
    static const char *const opts[] = {"bot=1", "botlevel=3", "ready=1", "seed=5", "solo=1", "sound=0"};
    for (size_t i = 0; i < sizeof opts / sizeof *opts; i++) rsd_option(opts[i]);
    const rs_game *g = rs_game_main();
    rs_host_init(g);

    beats b = play(minutes * 60 * SEC, &back);
    const world *w = game_world();
    show("the long run", &b);
    printf("       %d minutes, round %d, %d greats, %d misses, score %d\n", minutes, w->round, w->p[0].greats, w->p[0].misses, w->p[0].score);
    check(b.n > minutes * 90 && b.lost * 100 <= b.n, "a knock at every beat");
    check(!back, "the clock never goes back (every tempo, the loop)");
    check(b.high - b.low <= 4 * 32, "every knock within 4 ms of the same place beside its beat");
    double drift = b.last - b.first;
    printf("       the last 100 beats against the first 100: %.2f ms\n", drift);
    check(drift < 1 && drift > -1, "no drift: less than 1 ms from the first minute to the last");
    check(!w->p[0].misses && !w->p[0].goods, "an exact player is judged great on every note, to the end");
    /* what a parallel counter would do: the written tempo, frames of 1/60 s */
    double ms = 0;
    for (int r = 0; r < w->now / ROW; r++) {
        int round = (r - SONG_INTRO + 1) / ROUND_ROWS;
        ms += 15000.0 / song_bpm[r < SONG_INTRO ? 0 : round_tier(round)];
    }
    printf("       (a clock counted in frames at the written tempo would be %.0f ms away by now)\n", ms - total / 32.0);

    /* a pause: held, then three to four beats counted */
    pad = RS_BTN_SELECT; frame(); pad = 0;
    int32_t held = game_world()->now;
    for (int i = 0; i < 100; i++) frame();
    check(game_world()->now == held, "a pause holds the clock");
    pad = RS_BTN_SELECT; frame(); pad = 0;
    int count = 0;
    while (game_world()->now == held && count < 400) frame(), count++;
    printf("       (it goes on after %d frames)\n", count);
    check(count > 60 && count < 200, "... and the count before it goes on is three to four beats");
    for (int i = 0; i < 20; i++) frame();
    b = play(20 * SEC, &back);
    show("after the pause", &b);
    check(b.n > 30 && b.lost == 0 && b.high - b.low <= 4 * 32, "after a pause the knocks are on the clock's beats");

    /* a state, saved off any row, loaded 10 s later: the same times again, the same sound's place */
    size_t size = rs_host_state_size(g);
    void *s = malloc(size);
    int32_t then[600];
    for (int i = 0; i < 7; i++) frame();
    rs_host_state_save(s, size);
    for (int i = 0; i < 600; i++) { frame(); then[i] = game_world()->now; }
    check(!rs_host_state_load(s, size), "a state loads");
    int same = 1;
    for (int i = 0; i < 600; i++) { frame(); same &= then[i] == game_world()->now; }
    check(same, "... and the clock is the same frame by frame for 10 s, to 1/256 of a row");
    b = play(20 * SEC, &back);
    show("after the state", &b);
    check(b.n > 30 && b.lost == 0 && b.high - b.low <= 4 * 32, "after a state the knocks are on the clock's beats");
    free(s);
    rs_host_shutdown();
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
