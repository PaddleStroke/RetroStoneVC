/*
 * Gibbon Gongs: the test player. It imagines throws (plays them out on a copy of the world), takes the best of a few,
 * and throws it with a hand's errors. Also used by the level check (tests/test_rules.c).
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/towertoss/LICENSE.
 */
#include "game.h"
#include <string.h>

static int32_t pick(uint32_t *s, int n) { *s ^= *s << 13, *s ^= *s >> 17, *s ^= *s << 5; return (int32_t)(*s % (uint32_t)n); }

void tt_bot_init(tt_bot *b, uint32_t seed)
{
    memset(b, 0, sizeof *b);
    b->s = seed * 2654435761u | 1;
    b->best = -1;
}

tt_shot tt_bot_guess(uint32_t *s)
{
    int ang = ANG(-15) + pick(s, ANG(85)), pow = 30 + pick(s, 71);
    tt_shot k = {(int16_t)ang, (int16_t)pow, 0};
    if (pick(s, 3)) k.tap = (int16_t)(12 + pick(s, 60));
    return k;
}

tt_shot tt_bot_shake(tt_shot s, uint32_t *r)
{
    s.ang = (int16_t)(s.ang + (pick(r, 9) + pick(r, 9) - 8) / 2);        /* 1 degree at most, 0.6 as a rule */
    s.pow = (int16_t)(s.pow + pick(r, 4) + pick(r, 4) - 3);              /* 3 in a hundred */
    if (s.tap) s.tap = (int16_t)(s.tap + pick(r, 6) + pick(r, 6) - 5);   /* 5 frames */
    if (s.tap < 0) s.tap = 3;
    if (s.pow > 100) s.pow = 100;
    return s;
}

int tt_bot_try(const tt_world *w, tt_shot s, tt_world *end)
{
    static tt_world c;                                          /* (scratch: written before it is read) */
    int used = w->used, good = 0;
    c = *w;
    tt_input in = {s.ang, s.pow, 0, 1, 0};
    for (int t = 0; t < 1000; t++) {
        tt_world_step(&c, &in);
        in.let_go = 0;
        in.tap = s.tap && c.phase == PH_FLY && c.pt >= s.tap;
        if (c.phase >= PH_WON || (c.phase == PH_AIM && c.used > used)) break;
    }
    for (int g = 0; g < c.gongs; g++) {
        good += c.rung >> g & 1 ? 10000 : 0;
        if (!(c.rung >> g & 1) && c.gong[g] >= 0) {             /* not yet: but moved, or bared */
            int32_t d = c.P.b[c.gong[g]].x - w->P.b[c.gong[g]].x;
            good += (d < 0 ? -d : d) / TT_ONE * 4;
        }
    }
    for (int i = 0; i < c.P.n; i++) {
        const tt_body *a = &w->P.b[i], *b = &c.P.b[i];
        if (a->shape != TT_BOX || a->fixed) continue;
        if (b->shape == TT_NONE) good += 60;
        else if (b->y > a->y + 6 * TT_ONE) good += 50;
    }
    if (c.touched) good += 5;
    if (end) *end = c;
    return good;
}

void tt_bot_decide(tt_bot *b, const tt_world *w, int skill, tt_input *in)
{
    int tries = skill <= 0 ? 4 : skill == 1 ? 30 : 90;
    memset(in, 0, sizeof *in);
    if (w->phase == PH_FLY) {
        in->tap = b->tap && w->pt >= b->tap;
        b->tried = 0, b->best = -1, b->wait = 0;
        return;
    }
    if (w->phase != PH_AIM) return;
    if (b->wait < 20) { b->wait++; return; }
    if (b->tried < tries) {
        for (int k = 0; k < 2; k++, b->tried++) {
            tt_shot s = tt_bot_guess(&b->s);
            int g = tt_bot_try(w, s, NULL);
            if (g > b->best) b->best = g, b->ang = s.ang, b->pow = s.pow, b->tap = s.tap;
        }
        return;
    }
    in->pulling = 1, in->ang = b->ang, in->pow = b->pow;
    if (++b->wait < 60) return;
    tt_shot s = tt_bot_shake((tt_shot){b->ang, b->pow, b->tap}, &b->s);
    in->ang = s.ang, in->pow = s.pow, b->tap = s.tap;
    in->let_go = 1, in->pulling = 0;
}
