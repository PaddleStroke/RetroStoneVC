/*
 * Toucan Tempo: the rules alone (src/play.c, src/bot.c), no screen, no music: the song's clock is worked out here from
 * run.mod's table (song.h). The promises of DESIGN.md: the phrases are playable, a press is judged fairly whatever the
 * phone's delay (it is learned), one mistake counts once, the first broken phrase is the end; then the bots' runs: how long they last and
 * what they score (the medals are set on them).
 *   toucantempo_rules [runs]      runs > 0: the balance table over that many seeds
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/toucantempo/LICENSE.
 */
#include "game.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* the SDK's RNG is not linked: the same xorshift32 */
void rs_rng_seed(rs_rng *r, uint32_t seed) { r->s = seed ? seed : 0x2545F491u; }
uint32_t rs_rng_next(rs_rng *r) { r->s ^= r->s << 13; r->s ^= r->s >> 17; r->s ^= r->s << 5; return r->s; }
int rs_rng_range(rs_rng *r, int n) { return n > 0 ? (int)(((uint64_t)rs_rng_next(r) * (uint32_t)n) >> 32) : 0; }

static int fails;
static void check(int ok, const char *what)
{
    printf("  %s %s\n", ok ? "ok  " : "FAIL", what);
    fails += !ok;
}

/* the song's clock as the mixer runs it: 32000 samples a second, a row of 6 ticks of 80000 / bpm samples */
typedef struct clk { int row, sample, frame; } clk;
static int row_samples(int row)
{
    int r = (row - SONG_INTRO + 1) / ROUND_ROWS;        /* (the tempo changes on the last row of the pattern before) */
    return 6 * (80000 / song_bpm[row < SONG_INTRO ? 0 : round_tier(r)]);
}
static int32_t clk_step(clk *c, int *row_us)
{
    int32_t now = c->row * ROW + c->sample * ROW / row_samples(c->row);
    *row_us = row_samples(c->row) * 125 / 4;
    c->sample += (c->frame + 1) * 1600 / 3 - c->frame * 1600 / 3;
    c->frame++;
    while (c->sample >= row_samples(c->row)) c->sample -= row_samples(c->row), c->row++;
    return now;
}

static void test_phrases(void)
{
    int bad = 0, same = 0, kinds[3] = {0, 0, 0}, notes[SONG_TIERS] = {0}, count[SONG_TIERS] = {0};
    for (uint32_t seed = 1; seed <= 300; seed++) {
        rs_rng r;
        rs_rng_seed(&r, seed);
        phrase a, b;
        memset(&b, 0, sizeof b);
        for (int round = 0; round < SONG_ROUNDS; round++, b = a) {
            phrase_make(&a, round, &r, round ? &b : NULL);
            int both = 0;
            if (a.n < 3 || a.n > NOTES_MAX) bad++;
            for (int i = 0; i < a.n; i++) {
                both |= 1 << a.lane[i];
                if (a.step[i] > LAST_STEP || (i && a.step[i] <= a.step[i - 1])) bad++;
                if (i && a.step[i] - a.step[i - 1] == 1 && a.lane[i] == a.lane[i - 1]) bad++;
            }
            if (round >= 2 && both != 3) bad++;
            if (round >= 4 && a.n == b.n && !memcmp(a.step, b.step, sizeof a.step)) same++;
            kinds[a.kind]++;
            int l = round_tier(round);
            notes[l] += a.n, count[l]++;
        }
    }
    check(!bad, "300 songs of phrases: 3 to 10 notes in order, none after the last step, quick pairs one hand each, both logs");
    check(!same, "... never the same rhythm twice running");
    check(kinds[PH_ECHO] > 0 && kinds[PH_GOLD] > 0, "... echo and gold phrases come");
    int up = 1;
    printf("       notes a phrase by tier:");
    for (int l = 0; l < SONG_TIERS; l++) {
        printf(" %d.%d", notes[l] / count[l], notes[l] * 10 / count[l] % 10);
        if (l && notes[l] * count[l - 1] <= notes[l - 1] * count[l]) up = 0;
    }
    printf("\n");
    check(up, "... more notes in every tier");
}

/* a run of a drummer: level, a constant delay (the phone), the first calibration; until `rounds` or the end */
typedef struct result { int secs, score, rounds, flawless, greats, goods, misses, lag; } result;
static result run(int players, int level, uint32_t seed, int delay, int lag0, int rounds)
{
    world w;
    clk c = {0, 0, 0};
    world_init(&w, players, seed);
    for (int p = 0; p < players; p++) w.p[p].lag = lag0 * 16;
    while (!w.over_t && w.round < rounds && w.t < 1200 * SEC) {
        int us;
        int32_t now = clk_step(&c, &us);
        uint8_t hits[MAX_PLAYERS] = {0, 0, 0, 0};
        for (int p = 0; p < players; p++) hits[p] = bot_decide(&w, p, level, delay, now, us);
        world_step(&w, now, us, hits);
    }
    result r = {w.t / SEC, 0, w.round, w.p[0].flawless, w.p[0].greats, w.p[0].goods, w.p[0].misses, w.p[0].lag / 16};
    for (int p = 0; p < players; p++) if (w.p[p].score > r.score) r.score = w.p[p].score;
    return r;
}

static void test_judge(void)
{
    result r = run(1, 3, 5, 0, 0, 60);
    check(r.rounds == 60 && !r.misses && !r.goods, "an exact drummer: 60 rounds, every note great");
    int ok = 1;
    printf("       a constant delay, from the first run's calibration (%d ms):\n", LAG_TOUCH);
    for (int delay = -40; delay <= 240; delay += 40) {
        r = run(1, 3, 5, delay, LAG_TOUCH, 40);
        printf("       %4d ms late: learned %4d, %d great, %d good, %d missed\n", delay, r.lag, r.greats, r.goods, r.misses);
        if (r.rounds < 40 || r.misses > 1 || r.lag < delay - 16 || r.lag > delay + 16) ok = 0;
    }
    check(ok, "a phone from 40 ms early to 240 ms late: learned, no phrase broken, one miss at most");
    int late = 0, none = 0;
    for (uint32_t s = 1; s <= 40; s++) {
        late += run(1, 1, s, 180, LAG_TOUCH, 400).score;
        none += run(1, 1, s, 20, LAG_TOUCH, 400).score;
    }
    printf("       a good player's 40 runs: %d points 20 ms late, %d points 180 ms late\n", none, late);
    check(late * 10 >= none * 8, "a phone 180 ms late costs a good player less than a fifth of the points");
}

/* a round given by hand: strikes at (row in the answer, ms after it, lane) */
static world hand_round(int round, const int (*hit)[3], int n)
{
    world w;
    world_init(&w, 1, 3);
    w.p[0].lag = 0;
    w.round = round - 1;
    w.closed = 1;
    int us = 150000, frame_q = 28;
    int32_t now = round_start(round) - frame_q;
    w.now = now;
    for (int f = 0; f < 460 && w.round <= round; f++) {
        uint8_t hits[MAX_PLAYERS] = {0, 0, 0, 0};
        int32_t next = now + frame_q;
        if (next >= round_start(round + 1)) break;
        for (int k = 0; k < n; k++) {
            int32_t at = round_start(round) + (HALF + LEAD + hit[k][0]) * ROW + hit[k][1] * 1000 * ROW / us;
            if (at > now && at <= next) hits[0] |= (uint8_t)(1 << hit[k][2]);
        }
        now = next;
        world_step(&w, now, us, hits);
    }
    return w;
}

static void test_mistakes(void)
{
    /* round 2 is LOW 0, LOW 4, HIGH 8 */
    static const int good[3][3] = {{0, 0, LOW}, {4, 0, LOW}, {8, 0, HIGH}};
    static const int late[3][3] = {{0, 0, LOW}, {4, 200, LOW}, {8, 0, HIGH}};
    static const int other[3][3] = {{0, 0, LOW}, {4, 0, HIGH}, {8, 0, HIGH}};
    static const int extra[4][3] = {{0, 0, LOW}, {2, 0, HIGH}, {4, 0, LOW}, {8, 0, HIGH}};
    static const int before[6][3] = {{-13, 0, LOW}, {-8, 0, HIGH}, {-4, 0, LOW}, {0, 0, LOW}, {4, 0, LOW}, {8, 0, HIGH}};
    world w = hand_round(2, good, 3);
    check(w.p[0].score == 3 * PTS_GREAT + 1 && w.band == 1 && w.p[0].in, "a phrase without a mistake: the points, the first animal joins (+1)");
    w = hand_round(2, late, 3);
    check(w.p[0].errors == 1 && w.p[0].in && w.band == 0, "one note too late: one mistake, the phrase stands");
    w = hand_round(2, other, 3);
    check(w.p[0].errors == 1, "the wrong log: one mistake");
    w = hand_round(2, extra, 4);
    check(w.p[0].errors == 1, "a blow too many: one mistake");
    static const int bounce[6][3] = {{0, 0, LOW}, {0, 70, LOW}, {4, 0, LOW}, {4, 90, LOW}, {8, 0, HIGH}, {8, 60, HIGH}};
    w = hand_round(2, bounce, 6);
    check(w.p[0].errors == 0 && w.band == 1, "a finger that bounces on the log costs nothing");
    w = hand_round(2, before, 6);
    check(w.p[0].errors == 0 && w.band == 1, "drumming along during the call and on the beats of the pick-up costs nothing");
    w = hand_round(2, NULL, 0);
    check(!w.p[0].in && w.over_t && w.p[0].note[2] == NS_MISS, "no answer: a broken phrase, the end of the concert");
    w = hand_round(1, NULL, 0);
    check(w.p[0].in && !w.over_t && w.p[0].errors == 3, "... but not in the first two rounds");
    static const int two[1][3] = {{0, 0, LOW}};
    w = hand_round(2, two, 1);
    check(w.p[0].errors == 2 && w.p[0].in, "the first rounds are gentle: two notes of three missed, the phrase stands");
    /* round 4 has three to five notes: the first mistake cracks the logs, a later one ends the concert on the spot, not at the
     * phrase's end; but not before the crack could be seen: what goes wrong in the same half second is still the same slip */
    int warned = 0, broke = 0, soonest = 1000;
    for (uint32_t seed = 1; seed <= 50; seed++) {
        world_init(&w, 1, seed);
        w.p[0].lag = 0, w.round = GENTLE - 1, w.closed = 1, w.now = round_start(GENTLE) - 1;
        uint8_t no[MAX_PLAYERS] = {0};
        int was = 0, seen = 0;
        for (int32_t now = w.now + 28; !w.over_t && w.round <= GENTLE; now += 28) {
            was = on_the_brink(&w, 0), seen += was;
            world_step(&w, now, 138889, no);
        }
        warned += was, broke += w.over_t == 1 && w.round == GENTLE && !w.closed && w.p[0].errors == 2;
        if (seen < soonest) soonest = seen;
    }
    check(warned == 50 && broke == 50, "then the first slip cracks the logs, a later one ends the concert at once");
    check(soonest >= SEE_CRACK, "... never before the crack was there for half a second");
    int first = 1;                                      /* the last rounds' window is 72 ms; the first note's is wider wherever there is room */
    for (uint32_t seed = 1; seed <= 200; seed++) {
        world_init(&w, 1, seed);
        w.round = 40 + (int)(seed % 12), w.row_us = 101351;
        phrase_make(&w.ph, w.round, &w.rng, NULL);
        first &= note_window(&w, 0) >= 100 && note_window(&w, 1) == GOOD_LEAST;
    }
    check(first, "the first note of a late phrase has 100 ms or more on either side, the others 72");
    world_init(&w, 1, 3);                               /* the count after a pause: stopped 60 ms after the first note was due */
    w.p[0].lag = 0, w.row_us = 150000, w.round = 1, w.closed = 1, w.now = round_start(2) - 1;
    uint8_t none[MAX_PLAYERS] = {0}, low[MAX_PLAYERS] = {1 << LOW}, high[MAX_PLAYERS] = {1 << HIGH};
    world_step(&w, note_time(&w, 0) + ROUND_ROWS * ROW + 100, 150000, none);
    int32_t at = w.now;
    world_count(&w, at - 900, high), world_count(&w, at - 100, high);
    check(!w.p[0].errors && !w.p[0].misses, "in the count after a pause a stray blow costs nothing");
    world_count(&w, at - 100, low);
    check(w.p[0].note[0] == NS_GREAT && w.now == at, "... and the note that was due when the pause came can still be played");
    int gentle = 1;
    for (int n = 3; n <= NOTES_MAX; n++) gentle &= phrase_limit(GENTLE - 1, n) == phrase_limit(GENTLE, n) + 1 && phrase_limit(GENTLE - 1, 3) == 3;
    check(gentle, "... one mistake more, until round GENTLE");
    check(phrase_limit(GENTLE, LONG - 1) == 2 && phrase_limit(GENTLE, LONG) == 3 && phrase_limit(STRICT, NOTES_MAX) == 2,
          "a short phrase stands with one mistake, a long one with two, until round STRICT");
    /* every end of a player's run was announced by the crack */
    int least = 1000;
    for (uint32_t seed = 1; seed <= 200; seed++) {
        clk c = {0, 0, 0};
        int seen = 0;
        world_init(&w, 1, seed);
        while (!w.over_t && w.t < 1200 * SEC) {
            int us;
            int32_t now = clk_step(&c, &us);
            uint8_t hits[MAX_PLAYERS] = {bot_decide(&w, 0, (int)(seed % BOT_LEVELS), 70, now, us)};
            seen = on_the_brink(&w, 0) ? seen + 1 : 0;
            world_step(&w, now, us, hits);
        }
        if (w.over_t && seen < least) least = seen;
    }
    check(least >= SEE_CRACK, "200 runs of the bots: the logs were cracked for half a second before each end");
    result r = run(1, 3, 5, 100000, 0, 100);
    check(r.secs >= 15 && r.secs <= 30 && r.score == 0, "doing nothing lasts 15 to 30 seconds");
    printf("       (%d s)\n", r.secs);
}

static int cmp(const void *a, const void *b) { return *(const int *)a - *(const int *)b; }

static void table(int players, int level, int n, int *secs, int *points, int *bronze)
{
    int *s = malloc(sizeof(int) * (size_t)n), *p = malloc(sizeof(int) * (size_t)n), fl = 0, ro = 0;
    for (int i = 0; i < n; i++) {
        result r = run(players, level, 100u + (uint32_t)i * 77u, 70, LAG_TOUCH, 100000);
        s[i] = r.secs, p[i] = r.score, fl += r.flawless, ro += r.rounds;
    }
    qsort(s, (size_t)n, sizeof(int), cmp);
    qsort(p, (size_t)n, sizeof(int), cmp);
    printf("       %d player%s, level %d: %3d s (%d..%d), best score %3d (%d..%d), %d of 100 phrases without a mistake\n", players,
           players > 1 ? "s" : " ", level, s[n / 2], s[n / 10], s[n * 9 / 10], p[n / 2], p[n / 10], p[n * 9 / 10], fl * 100 / (ro ? ro : 1));
    *secs = s[n / 2], *points = p[n / 2], *bronze = 0;
    static const int medals[4] = MEDAL_SCORES;
    int got[5] = {0};
    for (int i = 0; i < n; i++) {
        int k = 0;
        while (k < 4 && p[i] >= medals[k]) k++;
        got[k]++;
    }
    *bronze = (n - got[0]) * 100 / n;
    if (players == 1) printf("                 of 100 runs: no medal %d, bronze %d, silver %d, gold %d, pearl %d\n", got[0] * 100 / n, got[1] * 100 / n, got[2] * 100 / n, got[3] * 100 / n, got[4] * 100 / n);
    free(s), free(p);
}

int main(int argc, char **argv)
{
    int n = argc > 1 ? atoi(argv[1]) : 200, secs[4][BOT_LEVELS], points[4][BOT_LEVELS];
    int bronze[4][BOT_LEVELS];
    static const int medals[4] = MEDAL_SCORES;
    test_phrases();
    test_judge();
    test_mistakes();
    for (int p = 1; p <= 4; p++)
        for (int l = 0; l < BOT_LEVELS; l++) table(p, l, n, &secs[p - 1][l], &points[p - 1][l], &bronze[p - 1][l]);
    check(secs[0][0] >= 40 && secs[0][0] <= 72, "a first-time player's run lasts about a minute (40 to 72 s)");
    check(bronze[0][0] >= 35 && bronze[0][0] <= 65, "... and about half of them reach bronze");
    check(secs[0][1] >= 120 && secs[0][1] <= 240, "a good player's lasts two to four minutes");
    check(points[0][1] >= medals[1] && points[0][1] < medals[2], "... silver, gold on a good day");
    check(secs[0][2] >= 170 && secs[0][2] <= 285 && points[0][2] >= medals[2] && points[0][2] < medals[3], "a very good player sees the dawn, and gold");
    result a = run(2, 1, 9, 70, 60, 100000), b = run(2, 1, 9, 70, 60, 100000);
    check(!memcmp(&a, &b, sizeof a), "the same seed, the same run");
    printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails != 0;
}
