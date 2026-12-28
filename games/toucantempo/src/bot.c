/*
 * Toucan Tempo: the test hook's drummers (--opt bot=N, botlevel=0..3) and the balance's measure (tests/test_rules.c). They
 * strike with a player's limits: a hand that is early or late by a spread, and lapses (a note forgotten, the wrong log) that
 * come more often in a quick, dense phrase. No state of their own: each note's fate is drawn from the run's seed.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/toucantempo/LICENSE.
 */
#include "game.h"

/* the hand's spread (ms, about one standard deviation), the lapses in 1000 notes of the first tier */
static const struct { int spread, lapse; } skill[BOT_LEVELS + 1] = {{62, 60}, {40, 22}, {28, 9}, {0, 0}};

static uint32_t draw(const world *w, int player, int i, int k)
{
    uint32_t h = w->seed ^ (uint32_t)(w->round * 7919 + i * 104729 + player * 1299709 + k * 15485863);
    h ^= h >> 15, h *= 0x2c1b3c6du, h ^= h >> 12, h *= 0x297a2d39u, h ^= h >> 15;
    return h;
}

uint8_t bot_decide(const world *w, int player, int level, int lag_ms, int32_t now, int row_us)
{
    uint8_t hit = 0;
    level = level < 0 ? 0 : level > BOT_LEVELS ? BOT_LEVELS : level;
    if (w->round < 0 || row_us <= 0) return 0;
    int tier = w->round < SONG_LOOP_ROUND ? round_tier(w->round) : SONG_LOOP_TIER - 1;      /* (the late rounds are harder by the rules alone) */
    for (int i = 0; i < w->ph.n; i++) {
        uint32_t a = draw(w, player, i, 1), b = draw(w, player, i, 2);
        /* four throws of 0 .. 255, around 0: a bell of standard deviation 148 */
        int bell = (int)((a & 255) + (a >> 8 & 255) + (a >> 16 & 255) + (a >> 24)) - 510;
        int ms = bell * skill[level].spread / 148 + lag_ms;
        int quick = (i && w->ph.step[i] - w->ph.step[i - 1] == 1) || (i + 1 < w->ph.n && w->ph.step[i + 1] - w->ph.step[i] == 1);
        int lapse = skill[level].lapse * (10 + tier * 7 + (quick ? 15 : 0) + (w->ph.kind == PH_ECHO ? 8 : 0)) / 10;
        int32_t at = note_time(w, i) + (int32_t)((int64_t)ms * 1000 * ROW / row_us);
        if (at <= w->now || at > now) continue;         /* not in this frame */
        int fate = (int)(b % 1000);
        if (fate < lapse / 2) continue;                 /* forgotten */
        hit |= (uint8_t)(1 << (fate < lapse ? !w->ph.lane[i] : w->ph.lane[i]));
    }
    return hit;
}
