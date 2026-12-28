/*
 * Gibbon Gongs: a player with a person's errors, to see how hard the levels are for somebody who cannot see ahead (the test
 * player of src/bot.c plays its throws out first). He picks a sleeping gong, or what it stands on, aims a flat or a high
 * throw at it as if nothing were in between (or at a rope or a boulder, one time in three, when there is one), and misjudges the strength; each throw he sees teaches him more than half of
 * that. His hand shakes: ANGLE degrees, STRENGTH hundredths. He taps by eye. A tool, not a check:
 *
 *   gcc -O2 -Isdk/include -Igames/towertoss/src games/towertoss/tests/person.c games/towertoss/src/phys.c \
 *       games/towertoss/src/play.c -lm -o build/person && build/person [GAMES [ANGLE STRENGTH [TAPS]]]     (150 1.5 3 1)
 *
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/towertoss/LICENSE.
 */
#define TT_LEVEL_NAMES
#include "game.h"
#include "levels.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#define TRIES 12                        /* then he gives a level up */
#define MOST  200000
static tt_world W;
static uint32_t seed;
static int waits[MOST], nw;

static double some(void) { seed ^= seed << 13, seed ^= seed >> 17, seed ^= seed << 5; return (seed % 1000003) / 1000003.0; }
static double shake(void) { double s = 0; for (int i = 0; i < 12; i++) s += some(); return s - 6; }        /* spread 1 */
static int by_size(const void *a, const void *b) { return *(const int *)a - *(const int *)b; }

/* the strength that carries a fruit dx, dy px (down) at this angle; -1: none does */
static int strength(double deg, double dx, double dy)
{
    double a = deg * 3.14159265 / 180, k = 2 * cos(a) * cos(a) * (dx * tan(a) + dy);
    if (k <= 0) return -1;
    int p = (int)((sqrt(0.1 * dx * dx / k) - 2) / 5.5 * 100 + 0.5);
    return p < 1 || p > 100 ? -1 : p;
}

int main(int argc, char **argv)
{
    int games = argc > 1 ? atoi(argv[1]) : 150, taps = argc > 4 ? atoi(argv[4]) : 1;
    double da = argc > 2 ? atof(argv[2]) : 1.5, dp = argc > 3 ? atof(argv[3]) : 3, all = 0, five = 0, five3 = 0;
    int from = argc > 5 ? atoi(argv[5]) - 1 : 0, to = argc > 6 ? atoi(argv[6]) : LEVELS;
    for (int l = from; l < to && l < LEVELS; l++) {
        int first = 0, three = 0, tries = 0, never = 0, three1 = 0;
        long frames = 0;
        for (int g = 0; g < games; g++) {
            seed = (uint32_t)(l * 7919 + g * 104729 + 17);
            double wrong = shake() * (l < 5 ? 14 : 6);
            int won = 0;
            for (int k = 0; k < TRIES && !won; k++) {
                int high = some() > 0.6;
                tt_world_init(&W, l);
                while (W.phase == PH_AIM) {
                    int at[GONGS], n = 0, p = -1, tap = 0, used = W.used, rung = W.rung, t = 0, kind = LEVEL[l].fruits[W.used];
                    double deg = 30;
                    for (int i = 0; i < W.gongs; i++) if (!(W.rung >> i & 1) && W.gong[i] >= 0) at[n++] = W.gong[i];
                    if (!n) break;
                    const tt_body *b = &W.P.b[at[(int)(some() * n)]];
                    double x = b->x / 65536.0 - HAND_X, y = b->y / 65536.0 - HAND_Y;
                    int stone = -1;
                    for (int i = 0; i < W.P.n; i++) if (W.P.b[i].kind == M_BOULDER && W.P.b[i].shape == TT_BALL && (stone < 0 || some() < 0.5)) stone = i;
                    if (some() < 0.25) y = (y + GROUND_Y - HAND_Y) / 2;
                    if (stone >= 0 && some() < 0.33) x = W.P.b[stone].x / 65536.0 - HAND_X, y = W.P.b[stone].y / 65536.0 - HAND_Y;
                    else if (W.P.nr && some() < 0.33) {              /* a rope: the middle of it */
                        int32_t e[4];
                        tt_rope_ends(&W.P, (int)(some() * W.P.nr), e);
                        x = (e[0] / 2 + e[2] / 2) / 65536.0 - HAND_X, y = (e[1] / 2 + e[3] / 2) / 65536.0 - HAND_Y;
                    }
                    for (int i = 0; i < 20 && p < 0; i++) deg = high ? 45 + some() * 25 : 5 + some() * 30, p = strength(deg, x, y);
                    int dive = taps && kind == F_COCO && some() < 0.45;
                    if (dive) {                                 /* over it, then down on it */
                        deg = 30 + some() * 20, p = strength(deg, x + 50, y - 60);
                        if (p < 0) deg = 50, p = strength(deg, x + 50, y);
                    }
                    if (p < 0) deg = 30, p = 100;
                    int pow = (int)(p + wrong + shake() * dp), ang = (int)((deg + shake() * da) * 4);
                    pow = pow < 1 ? 1 : pow > 100 ? 100 : pow;
                    double v = (2 + 5.5 * pow / 100) * cos(ang / 720.0 * 3.14159265);
                    int there = (int)(x / (v > 0.1 ? v : 0.1));
                    if (dive) tap = there + (int)(shake() * 5);
                    else if (taps && kind == F_DURIAN && some() < 0.6) tap = there + (int)(shake() * 6);
                    else if (taps && kind == F_STAR && some() < 0.25) tap = there * 7 / 10 + (int)(shake() * 6);
                    if (tap < 0) tap = 3;
                    tt_input in = {(int16_t)ang, (int16_t)pow, 0, 1, 0};
                    for (; t < 3000 && W.phase < PH_WON && !(W.phase == PH_AIM && W.used > used); t++) {
                        tt_world_step(&W, &in);
                        in.let_go = 0;
                        in.tap = tap && W.phase == PH_FLY && W.pt >= tap;
                    }
                    if (nw < MOST) waits[nw++] = t;
                    frames += t + 150;                          /* (he looks and aims) */
                    wrong *= 0.45;
                    if (rung == W.rung && some() < 0.6) high = !high;
                }
                tries++, frames += 130;
                won = W.phase == PH_WON;
                first += won && !k, three1 += won && !k && W.stars == 3, three += won && W.stars == 3;
            }
            never += !won;
        }
        printf("%2d %-22s won at once %3d%% (three stars %3d%%)  tries %4.1f  not in %d %3d%%  three stars %3d%%  %3.0f s\n", l + 1, LEVEL_NAME[l],
               first * 100 / games, three1 * 100 / games, (double)tries / games, TRIES, never * 100 / games, three * 100 / games, frames / 60.0 / games);
        all += frames / 60.0 / games;
        five += first * 100.0 / games, five3 += three1 * 100.0 / games;
        if (l % 5 == 4 || l == LEVELS - 1) printf("   levels %d to %d: won at once %.0f%%, with three stars %.0f%%\n", l / 5 * 5 + 1, l + 1, five / (l % 5 + 1), five3 / (l % 5 + 1)), five = five3 = 0;
    }
    qsort(waits, (size_t)nw, sizeof waits[0], by_size);
    printf("from a throw to the next: %d frames, one in ten %d, at most %d; all levels won once: %.0f min\n", waits[nw / 2], waits[nw * 9 / 10], waits[nw - 1], all / 60);
    return 0;
}
