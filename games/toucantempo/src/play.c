/*
 * Toucan Tempo: the rules (no drawing, no sound).
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/toucantempo/LICENSE.
 *
 * A round is six and six beats of the song: two of pick-up and a bar in which the jaguar plays a phrase on its two logs, two of
 * pick-up and a bar in which the toucans play it back. Everything is placed and judged in the song's time (game.h); frames only age the pictures.
 */
#include "game.h"
#include <string.h>

int32_t round_start(int round) { return (SONG_INTRO + round * ROUND_ROWS) * ROW; }
int32_t bar_start(const world *w) { return round_start(w->round < 0 ? 0 : w->round) + (w->turn * HALF + LEAD) * ROW; }

int round_tier(int round)
{
    int t = 0;
    if (round >= SONG_ROUNDS) round = SONG_LOOP_ROUND + (round - SONG_LOOP_ROUND) % (SONG_ROUNDS - SONG_LOOP_ROUND);
    while (t + 1 < SONG_TIERS && round >= song_tier_round[t + 1]) t++;
    return t;
}

int tier_len(int tier) { return (tier + 1 < SONG_TIERS ? song_tier_round[tier + 1] : SONG_ROUNDS) - song_tier_round[tier]; }

int tier_first(int round)
{
    int loop = SONG_ROUNDS - SONG_LOOP_ROUND, times = round >= SONG_ROUNDS ? (round - SONG_LOOP_ROUND) / loop : 0;
    return song_tier_round[round_tier(round)] + times * loop;
}

int has_guest(const world *w) { return w->round >= SONG_LOOP_ROUND; }

int ms_q8(const world *w, int ms) { return w->row_us > 0 ? (int)((int64_t)ms * 1000 * ROW / w->row_us) : 0; }
static int q8_ms(const world *w, int32_t q) { return (int)((int64_t)q * w->row_us / (1000 * ROW)); }

int32_t note_time(const world *w, int i) { return round_start(w->round) + (HALF + LEAD + w->ph.step[i]) * ROW; }
int phrase_limit(int round, int n) { return (n >= LONG && round < STRICT ? 3 : 2) + (round < GENTLE); }

/* the way from note i to its nearest neighbour on the same log, ms */
static int note_gap(const world *w, int i)
{
    int gap = STEPS;
    for (int k = 0; k < w->ph.n; k++) {
        int d = w->ph.step[k] > w->ph.step[i] ? w->ph.step[k] - w->ph.step[i] : w->ph.step[i] - w->ph.step[k];
        if (k != i && w->ph.lane[k] == w->ph.lane[i] && d < gap) gap = d;
    }
    return gap * w->row_us / 1000;
}

int note_window(const world *w, int i)
{
    static const uint8_t good[SONG_TIERS] = GOOD_MS;
    int tier = round_tier(w->round), ms = good[tier], room = note_gap(w, i) * (i ? GOOD_GAP : 50) / 100;     /* (nothing comes before the first) */
    int late = w->round - SONG_LOOP_ROUND;
    if (late > 0) ms -= late * GOOD_LATE;
    if (!i && ms < GOOD_FIRST) ms = GOOD_FIRST;
    if (ms > room) ms = room;
    return ms < GOOD_LEAST ? GOOD_LEAST : ms;
}

/* a press this far from note i is still taken for it (a mistake, past note_window) */
static int note_reach(const world *w, int i)
{
    int reach = note_gap(w, i) / 2, good = note_window(w, i);
    if (reach > REACH_MS) reach = REACH_MS;
    return reach > good ? reach : good;
}

/* ---- the phrases ------------------------------------------------------------------------------------------------- */
/* a beat's rhythms: bit s = a note on its s-th 16th */
enum { C_REST = 0, C_ONE = 1, C_TWO = 5, C_OFF = 4, C_LONG = 9, C_GALLOP = 13, C_PAIR = 3, C_CROSS = 10, C_ROLL = 15 };
static const uint8_t cells[9] = {C_REST, C_ONE, C_TWO, C_OFF, C_LONG, C_GALLOP, C_PAIR, C_CROSS, C_ROLL};
/* by tier: how often each one comes, and the notes of a phrase */
static const struct { uint8_t weight[9], least, most; } tiers[SONG_TIERS] = {
    {{3, 9, 0, 0, 0, 0, 0, 0, 0}, 3, 4},
    {{3, 7, 5, 0, 0, 0, 0, 0, 0}, 3, 5},
    {{2, 6, 6, 3, 0, 0, 0, 0, 0}, 4, 6},
    {{2, 5, 6, 3, 3, 0, 1, 0, 0}, 5, 7},
    {{2, 4, 6, 3, 4, 2, 2, 0, 0}, 5, 8},
    {{1, 3, 6, 3, 4, 3, 3, 1, 0}, 6, 8},
    {{1, 2, 5, 3, 4, 4, 3, 2, 1}, 7, 10},               /* the dawn */
    {{0, 2, 5, 2, 4, 5, 3, 2, 3}, 7, 10},               /* the solo: rolls */
    {{0, 1, 5, 3, 4, 6, 4, 4, 3}, 8, 10}};              /* the finale: across the beat */

static void lanes(phrase *ph, int level, rs_rng *r)
{
    int style = rs_rng_range(r, level < 1 ? 2 : 3), lane = rs_rng_range(r, 2);
    for (int i = 0; i < ph->n; i++) {
        int gap = i ? ph->step[i] - ph->step[i - 1] : 0;
        if (i && gap == 1) lane ^= 1;                                   /* two quick ones: always one hand each */
        else if (i && style == 0) lane ^= ph->step[i] / 8 != ph->step[i - 1] / 8;       /* half a bar on each log */
        else if (i && style == 1) lane ^= ph->step[i] / 4 != ph->step[i - 1] / 4;       /* a beat on each */
        else if (i) lane ^= rs_rng_range(r, 100) < 45;
        ph->lane[i] = (uint8_t)lane;
    }
}

void phrase_make(phrase *ph, int round, rs_rng *r, const phrase *before)
{
    /* the opening is always the same: one log, the other, then both */
    static const phrase opening[4] = {{PH_PLAIN, 3, {0, 4, 8}, {LOW, LOW, LOW}}, {PH_PLAIN, 3, {0, 4, 8}, {HIGH, HIGH, HIGH}},
                                      {PH_PLAIN, 3, {0, 4, 8}, {LOW, LOW, HIGH}}, {PH_PLAIN, 4, {0, 4, 8, 12}, {LOW, HIGH, LOW, HIGH}}};
    if (round < 4) { *ph = opening[round]; return; }
    int level = round_tier(round);
    int total = 0;
    for (int c = 0; c < 9; c++) total += tiers[level].weight[c];
    for (int tries = 0; tries < 200; tries++) {
        memset(ph, 0, sizeof *ph);
        for (int beat = 0; beat < 4; beat++) {
            int k = rs_rng_range(r, total), c = 0;
            while (k >= tiers[level].weight[c]) k -= tiers[level].weight[c++];
            if (beat == 3 && cells[c] != C_REST && cells[c] != C_ONE && cells[c] != C_PAIR) c = 1;      /* LAST_STEP */
            for (int s = 0; s < 4; s++)
                if (cells[c] >> s & 1 && ph->n < NOTES_MAX) ph->step[ph->n++] = (uint8_t)(beat * 4 + s);
        }
        if (ph->n < tiers[level].least || ph->n > tiers[level].most) continue;
        if (level < 4 && ph->step[0] != 0) continue;                    /* the first tiers start on the beat */
        lanes(ph, level, r);
        int both = 0;
        for (int i = 0; i < ph->n; i++) both |= 1 << ph->lane[i];
        if (both != 3) continue;
        if (before && before->n == ph->n && !memcmp(before->step, ph->step, sizeof ph->step)) continue;
        break;
    }
    if (round >= GOLD_FROM && (round - GOLD_FROM) % GOLD_EVERY == 0) ph->kind = PH_GOLD;
    else if (round >= ECHO_FROM && (round - ECHO_FROM) % (round < SONG_LOOP_ROUND ? ECHO_EVERY : ECHO_LATE) == 0) ph->kind = PH_ECHO;
}

/* ---- a run --------------------------------------------------------------------------------------------------------- */
void world_init(world *w, int players, uint32_t seed)
{
    memset(w, 0, sizeof *w);
    w->players = players;
    w->seed = seed;
    rs_rng_seed(&w->rng, seed ^ 0x70ca4u);
    w->round = -1;
    w->row_us = 60000000 / 4 / song_bpm[0];
    w->band_t = w->result_t = w->guest_t = 1000;
    for (int p = 0; p < MAX_PLAYERS; p++) {
        w->p[p].in = p < players;
        w->p[p].hit_t = w->p[p].pop_t = 1000;
        w->p[p].lag = (p ? LAG_PAD : LAG_TOUCH) * 16;
    }
}

static void mood(player *q, int m) { q->mood = m; q->mood_t = 0; }

static void score(player *q, int n)
{
    q->score += n;
    q->pop = n;
    q->pop_t = 0;
}

static void learn(player *q, int late)
{
    int k = LAG_FAST + q->presses / 2;
    if (k > LAG_SLOW) k = LAG_SLOW;
    q->lag += (late * 16 - q->lag) / k;
    if (q->lag < LAG_MIN * 16) q->lag = LAG_MIN * 16;
    if (q->lag > LAG_MAX * 16) q->lag = LAG_MAX * 16;
    q->presses++;
}

int on_the_brink(const world *w, int p)
{
    return w->p[p].in && w->round >= PRACTICE && !w->closed && w->p[p].errors > 0 && w->p[p].errors == phrase_limit(w->round, w->ph.n) - 1;
}

/* a mistake of player p. One too many: the phrase breaks there and then, on the note that did it, and the concert is over for
 * this player; for everybody when nobody is left. The last slip that is forgiven cracks the logs, and what goes wrong in the
 * same stumble, before that can be seen, is still that slip */
static void mistake(world *w, int p)
{
    player *q = &w->p[p];
    int left = 0;
    mood(q, MD_OOPS);
    if (on_the_brink(w, p) && q->crack_t < SEE_CRACK) return;
    q->errors++;
    if (on_the_brink(w, p)) { q->crack_t = 0; w->ev[p] |= EV_CRACK; }
    if (w->round < PRACTICE || q->errors < phrase_limit(w->round, w->ph.n)) return;
    q->in = 0;
    w->ev[p] |= EV_BROKEN;
    mood(q, MD_OUT);
    for (int k = 0; k < w->players; k++) left += w->p[k].in;
    if (!left) { w->over_t = 1; w->events |= EV_OVER; }
}

/* player p strikes a log: the note it was for, how good it was (mild: in the count after a pause a blow is never a mistake) */
static void strike(world *w, int p, int lane, int mild)
{
    player *q = &w->p[p];
    int32_t at = w->now - ms_q8(w, q->lag / 16);        /* when it was meant */
    int best = -1, near = 0, wrong = 0, cost = 0, again = q->judged && q->hit_lane == lane && q->hit_t < AGAIN;
    q->hit_lane = lane;
    q->hit_t = 0;
    w->ev[p] |= lane == LOW ? EV_LOW : EV_HIGH;
    if (again) return;
    q->judged = 0;
    if (w->round < 0 || w->closed) return;              /* nobody listens yet: play along */
    for (int i = 0; i < w->ph.n; i++) {
        int d = q8_ms(w, at - note_time(w, i)), a = d < 0 ? -d : d, own = w->ph.lane[i] == lane, good = note_window(w, i);
        int reach = own ? note_reach(w, i) : good;
        int c = own && a <= good ? a : 1000 + a;        /* a note it plays well first, else the nearest one */
        if (q->note[i] != NS_WAIT || a > reach || (best >= 0 && c >= cost)) continue;
        best = i, cost = c, near = a, wrong = !own;
    }
    if (mild && (best < 0 || wrong || near > note_window(w, best))) return;
    if (best < 0) {
        /* a press for nothing, between the first note and the last one */
        if (at > note_time(w, 0) - ms_q8(w, note_window(w, 0)) && at < note_time(w, w->ph.n - 1)) {
            w->ev[p] |= EV_WRONG;
            mistake(w, p);
        }
        return;
    }
    q->off = q8_ms(w, at - note_time(w, best));
    q->judged = 1;
    /* (a press that misses in a dense phrase may be the next note's: only a plain one teaches the delay) */
    if (!wrong && (near <= note_window(w, best) || note_gap(w, best) >= 2 * REACH_MS)) learn(q, q8_ms(w, w->now - note_time(w, best)));
    if (wrong || near > note_window(w, best)) {
        q->note[best] = NS_MISS;
        q->misses++;
        w->ev[p] |= EV_WRONG;
        w->note_t[best] = 0;
        mistake(w, p);
        return;
    }
    int great = near <= GREAT_MS;
    q->note[best] = great ? NS_GREAT : NS_GOOD;
    great ? q->greats++ : q->goods++;
    w->ev[p] |= great ? EV_GREAT : EV_GOOD;
    w->note_t[best] = 0;
    score(q, (great ? PTS_GREAT : PTS_GOOD) * (w->ph.kind == PH_ECHO ? 2 : 1));
}

/* the answer is over: each player's phrase, the band */
static void answer_end(world *w)
{
    int top = 0;
    for (int p = 0; p < w->players; p++)
        for (int i = 0; i < w->ph.n && w->p[p].in; i++)
            if (w->p[p].note[i] == NS_WAIT) { w->p[p].note[i] = NS_MISS; w->p[p].misses++; w->note_t[i] = 0; w->ev[p] |= EV_MISS; mistake(w, p); }
    if (w->over_t) return;
    w->closed = 1;
    for (int p = 0; p < w->players; p++) {
        const player *q = &w->p[p];
        if (!q->in) continue;
        if (!q->errors) top = 2;
        else if (q->errors < phrase_limit(w->round, w->ph.n) && !top) top = 1;
    }
    if (top == 2 && w->band < BAND) {
        w->band++, w->band_t = 0;
        w->events |= EV_JOIN;
    }
    for (int p = 0; p < w->players; p++) {
        player *q = &w->p[p];
        if (!q->in) continue;
        if (!q->errors) {
            q->flawless++;
            w->ev[p] |= EV_FLAWLESS;
            score(q, (w->band + has_guest(w)) * (w->ph.kind == PH_ECHO ? 2 : 1) + (w->ph.kind == PH_GOLD ? GOLD_BONUS : 0));
            mood(q, MD_PROUD);
        } else {
            w->ev[p] |= EV_FINE;
            if (q->errors < phrase_limit(w->round, w->ph.n)) mood(q, MD_HAPPY);
        }
    }
    w->result = top;
    w->result_t = 0;
}

static void round_begin(world *w)
{
    phrase before = w->ph;
    w->round++;
    phrase_make(&w->ph, w->round, &w->rng, w->round ? &before : NULL);
    w->called = w->closed = w->turn = 0;
    for (int p = 0; p < w->players; p++) {
        memset(w->p[p].note, NS_WAIT, sizeof w->p[p].note);
        w->p[p].errors = 0;
    }
    if (w->round == SONG_LOOP_ROUND) { w->guest_t = 0; w->events |= EV_GUEST; }
    w->events |= EV_ROUND;
}

/* a frame more for the pictures */
static void ages(world *w)
{
    w->t++;
    w->events = 0;
    w->band_t++, w->result_t++, w->guest_t++;
    for (int i = 0; i < NOTES_MAX; i++) w->note_t[i]++;
    for (int p = 0; p < MAX_PLAYERS; p++) {
        w->ev[p] = 0;
        w->p[p].hit_t++, w->p[p].mood_t++, w->p[p].pop_t++, w->p[p].crack_t++;
        if (w->p[p].mood && w->p[p].mood != MD_OUT && w->p[p].mood_t > (w->p[p].mood == MD_OOPS ? 16 : 44)) w->p[p].mood = MD_NONE;
    }
}

void world_count(world *w, int32_t shown, const uint8_t hits[MAX_PLAYERS])
{
    int32_t now = w->now;
    ages(w);
    w->now = shown;
    for (int p = 0; p < w->players; p++)
        for (int lane = LOW; lane <= HIGH; lane++)
            if (w->p[p].in && hits[p] >> lane & 1) strike(w, p, lane, 1);
    w->now = now;
}

void world_step(world *w, int32_t now, int row_us, const uint8_t hits[MAX_PLAYERS])
{
    ages(w);
    if (w->over_t) { w->over_t++; return; }
    w->prev = w->now;
    w->now = now;
    if (row_us > 0) w->row_us = row_us;

    while (!w->over_t && now >= round_start(w->round + 1)) {
        if (w->round >= 0 && !w->closed) answer_end(w);
        if (!w->over_t) round_begin(w);
    }
    if (w->over_t) return;
    if (w->round >= 0) {
        /* the call: each note on the frame nearest to it */
        int32_t half = ms_q8(w, 8), s = round_start(w->round) + LEAD * ROW;
        w->turn = now >= round_start(w->round) + HALF * ROW;
        while (w->called < w->ph.n && now + half >= s + w->ph.step[w->called] * ROW) {
            w->events |= w->ph.lane[w->called] == LOW ? EV_CALL_LOW : EV_CALL_HIGH;
            w->note_t[w->called++] = 0;
        }
    }
    for (int p = 0; p < w->players; p++)
        for (int lane = LOW; lane <= HIGH; lane++)
            if (w->p[p].in && hits[p] >> lane & 1) strike(w, p, lane, 0);
    if (w->round < 0 || w->closed || w->over_t) return;

    int open = 0;                                       /* the notes that can no longer be played */
    for (int p = 0; p < w->players; p++) {
        player *q = &w->p[p];
        if (!q->in) continue;
        int32_t at = now - ms_q8(w, q->lag / 16);
        for (int i = 0; i < w->ph.n && q->in; i++) {
            if (q->note[i] == NS_WAIT && at > note_time(w, i) + ms_q8(w, note_reach(w, i))) {
                q->note[i] = NS_MISS;
                q->misses++;
                w->ev[p] |= EV_MISS;
                w->note_t[i] = 0;
                mistake(w, p);
            }
            open += q->note[i] == NS_WAIT;
        }
    }
    if (!w->over_t && !open && now > note_time(w, w->ph.n - 1) + ROW) answer_end(w);
}
