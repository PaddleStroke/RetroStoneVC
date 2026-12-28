/*
 * Kangaroo Rounds: the rules (no drawing, no sound). DESIGN.md "Rules" is their summary, game.h has every number.
 *
 * A bout is a chain of acts (boxer.act): a rival stands on its guard, shows a tell, strikes, and is open for a moment when
 * it missed. A player hops or boops; what a boop does depends only on what the rival shows at that instant: two gloves up
 * and it bounces off, gloves down and it counts. Two players have the same two moves, without a guard.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/kangaroorounds/LICENSE.
 */
#include "game.h"
#include <string.h>

static int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

static void act(boxer *b, int a, int dur)
{
    b->act = a;
    b->t = 0;
    b->dur = dur;
    b->done = 0;
    b->seq++;
}

static int paced(const world *w, int frames)
{
    int p = w->pace;
    if (w->h[0].pts >= FURY_AT && w->rung) p = p * FURY_PACE / 256;
    return frames * 256 / p;
}

int rung_base(int rung) { return clampi(rung, 0, RIVALS) * RUNG_PTS; }

int world_beaten(const world *w) { return w->rung - w->from + w->defence; }

int answer_to(int kind)
{
    switch (kind) {
    case K_BIG: case K_SWEEP: case K_NAP: return SIGN_BOOP;
    case K_CURL: return SIGN_WAIT;
    case K_FEINT: return SIGN_NONE;
    default: return SIGN_HOP;
    }
}

int out_of_reach(const boxer *b)
{
    return (b->act == A_HOP && b->t >= HOP_OUT && b->t < HOP_SAFE) || (b->act == A_KICK && b->t < KICK_OUT);
}

static void guard(world *w, int wait)
{
    act(&w->h[1], A_GUARD, 0);
    w->wait = wait;
}

/* ---- the bout's frame ------------------------------------------------------------------------------------------------- */
static void bout(world *w)
{
    boxer *a = &w->h[0], *b = &w->h[1];
    int rounds[2] = {a->rounds, b->rounds}, before = w->who;
    memset(w->h, 0, sizeof w->h);
    w->phase = PH_ENTER;
    w->pt = w->stop = w->hold = w->sign = w->sign_t = w->again = 0;
    w->last = -1, w->same = 0, w->won = -1;
    w->pop_t = w->blow_t = 1000;
    act(a, A_REST, 0);
    if (w->players == 2) {
        act(b, A_REST, 0);
        a->rounds = rounds[0], b->rounds = rounds[1];
        return;
    }
    w->who = w->rung;
    w->pace = 256;
    if (w->rung >= RIVALS) {                            /* the lap of honour: anybody */
        int k = rs_rng_range(&w->rng, RIVALS - 1);      /* (never the same one twice in a row) */
        w->who = w->defence && k >= before ? k + 1 : k;
        w->pace = clampi(DEFENCE_PACE + w->defence * PACE_STEP, 256, PACE_TOP);
    }
    guard(w, 24);
    w->ev |= EV_ENTER;
}

void world_init(world *w, int players, int rung, uint32_t seed)
{
    memset(w, 0, sizeof *w);
    w->players = clampi(players, 1, 2);
    w->rung = w->players == 2 ? 0 : clampi(rung, 0, RIVALS);
    w->from = w->rung;
    seed = seed * 2654435761u ^ seed >> 7;              /* (seeds side by side: worlds that differ) */
    rs_rng_seed(&w->rng, seed);
    for (int p = 0; p < 2; p++) {
        rs_rng_seed(&w->ai[p].rng, seed * 31 + 77 + (uint32_t)p);
        w->ai[p].press_in = -1;
    }
    w->total = w->players == 2 ? 0 : rung_base(w->rung);
    bout(w);
}

/* ---- a rival's moves -------------------------------------------------------------------------------------------------------- */
static int next_move(world *w)
{
    const rival *r = &rivals[w->who];
    int n = (int)strlen(r->book), k;
    if (w->last < 0) k = kind_of(r->book[0]);
    else {
        int guarded = 0;                                /* poked: nothing that a boop would win, if it has a choice */
        for (int i = 0; i < n; i++) {
            int m = kind_of(r->book[i]);
            guarded |= !KIND_OPEN(m) && !(m == w->last && w->same >= 2);
        }
        do k = kind_of(r->book[rs_rng_range(&w->rng, n)]);
        while ((n > 1 && k == w->last && w->same >= 2) || (w->poked && guarded && KIND_OPEN(k)));
    }
    w->poked = 0;
    w->same = k == w->last ? w->same + 1 : 1;
    w->last = k;
    return k;
}

static void show_sign(world *w, int sign, int t)
{
    w->sign = sign;
    w->sign_t = sign ? t : 0;
}

static void begin_move(world *w)
{
    boxer *b = &w->h[1];
    const rival *r = &rivals[w->who];
    int k = next_move(w), t = paced(w, r->tell[k]);
    if (t < TELL_MIN) t = TELL_MIN;
    b->kind = k;
    b->blow = 0;
    b->blows = k == K_DOUBLE ? 2 : k == K_TRIPLE ? 3 : 1;
    act(b, k == K_NAP ? A_NAP : k == K_CURL ? A_CURL : A_TELL, t);
    w->ev |= k == K_NAP ? EV_NAP : EV_TELL;
    if (!(w->known >> k & 1)) show_sign(w, answer_to(k), t);
}

static void learnt(world *w, int k) { w->known |= 1 << k; }

/* the player takes one, worth n: stars, and the joey shows what would have helped; the last one: a seat on its tail, the
 * bout and the run are lost. Returns 1 if the bout goes on */
static int take(world *w, int n, int sign)
{
    boxer *a = &w->h[0], *b = &w->h[1];
    b->pts += b->got = n;
    a->buf = 0;
    w->stop = 9;
    w->blow_t = 0;
    w->again = 0;
    show_sign(w, sign, DIZZY_YOU + 20);
    w->ev |= EV_HURT;
    w->ev_side = 1;
    if (b->pts < GOAL) {
        act(a, A_DIZZY, DIZZY_YOU);
        return 1;
    }
    act(a, A_DOWN, 0);
    act(b, A_CHEER, 0);
    w->phase = PH_OVER;
    w->pt = 0;
    w->ev |= EV_LOST;
    return 0;
}

static void hurt(world *w, int spikes)
{
    boxer *b = &w->h[1];
    w->known &= ~(1 << b->kind);
    if (spikes) w->ev |= EV_SPIKE;
    if (take(w, rivals[w->who].blow, answer_to(b->kind))) act(b, A_GLOAT, GLOAT_T);
}

/* a second boop on the raised gloves, right after the first: the rival shoves back and stays on its guard. "Hands off" */
static void shove(world *w)
{
    boxer *b = &w->h[1];
    if (!take(w, SHOVE, SIGN_WAIT)) return;
    act(b, A_BLOW, BLOW_T);
    b->t = BLOW_AT;                                     /* (it has landed) */
    b->done = 1;
}

static void rival_step(world *w)
{
    boxer *a = &w->h[0], *b = &w->h[1];
    const rival *r = &rivals[w->who];
    b->t++;
    switch (b->act) {
    case A_GUARD:
        if (a->act == A_DIZZY) break;
        if (--w->wait <= 0) begin_move(w);
        break;
    case A_TELL:
        if (b->kind == K_FEINT && b->t >= b->dur * 3 / 4) {
            act(b, A_LAUGH, paced(w, r->open));
            w->ev |= EV_LAUGH;
        } else if (b->t >= b->dur) {
            act(b, A_BLOW, BLOW_T);
            w->ev |= EV_SWING;
        }
        break;
    case A_BLOW:
        if (b->t == BLOW_AT) {
            int away = out_of_reach(a) && b->kind != K_SWEEP;
            if (!away && a->act != A_DIZZY) { hurt(w, 0); return; }
            w->ev |= EV_MISS;
            a->dodged = a->act == A_HOP;
            a->late = a->dodged && a->t <= LATE_HOP + BLOW_AT;
            if (a->late) w->ev |= EV_CLOSE;
            if (b->blow + 1 == b->blows) learnt(w, b->kind);
        }
        if (b->t >= b->dur) {
            if (b->done) {                              /* only a shove: on its guard again, no opening */
                guard(w, paced(w, r->wait));
            } else if (++b->blow < b->blows) {
                int gap = paced(w, r->gap) - BLOW_T;
                act(b, A_TELL, gap < 18 ? 18 : gap);
                if (w->sign == SIGN_HOP) w->sign_t = gap;
            } else {
                act(b, A_OPEN, paced(w, r->open));
            }
        }
        break;
    case A_NAP:                                         /* nobody woke it: it wakes by itself, in a bad mood */
        if (b->t >= b->dur) {
            b->kind = K_PUNCH;
            act(b, A_TELL, clampi(paced(w, r->tell[K_PUNCH]), TELL_MIN, 200));
            w->ev |= EV_TELL;
            if (!(w->known & 1)) show_sign(w, SIGN_HOP, b->dur);
        }
        break;
    case A_CURL:
        if (b->t >= b->dur) act(b, A_OPEN, paced(w, r->open)), learnt(w, K_CURL);
        break;
    case A_OPEN: case A_LAUGH: case A_GLOAT: case A_DIZZY:
        if (b->t >= b->dur) guard(w, paced(w, r->wait + rs_rng_range(&w->rng, r->wait_more + 1)));
        break;
    default:
        break;
    }
}

/* ---- a player's blow lands ------------------------------------------------------------------------------------------------- */
static void pay(world *w, int side, int n)
{
    w->pop = n;
    w->pop_t = 0;
    w->pop_side = side;
}

static void bounce(world *w, int p)
{
    act(&w->h[p], A_BOUNCE, BOUNCE_T);
    w->ev |= EV_BLOCK;
    w->ev_side = p;
}

static void strike_rival(world *w, int kick)
{
    boxer *a = &w->h[0], *b = &w->h[1];
    int n = kick && a->dodged ? PAY_KICK : PAY_JAB, late = 0;
    if (b->act == A_CURL) { hurt(w, 1); return; }
    if (b->act == A_TELL && KIND_OPEN(b->kind)) {       /* a wind-up stopped */
        late = b->dur - b->t <= LATE_STOP;
        learnt(w, b->kind);
    } else if (b->act == A_OPEN || b->act == A_LAUGH || b->act == A_GLOAT || b->act == A_NAP) {
        late = kick && a->late;
        if (b->act == A_NAP) learnt(w, K_NAP);
    } else {
        if (b->act == A_DIZZY || b->act == A_DOWN) return;
        if (w->again) { shove(w); return; }
        bounce(w, 0);
        w->again = POKE_AGAIN;
        if (b->act == A_GUARD) {
            w->poked = 1;
            if (w->wait > POKED) w->wait = POKED;
        }
        return;
    }
    if (late) n++, w->ev |= EV_LATE;
    a->late = a->dodged = 0;
    w->again = 0;
    a->hits++;
    w->total += n;
    a->pts += a->got = n;
    w->stop = kick ? 8 : 5;
    w->blow_t = 0;
    w->sign_t = 0;
    w->teach &= ~2;
    pay(w, 1, n);
    w->ev |= EV_HIT;
    w->ev_side = 0;
    if (a->pts < GOAL) {
        act(b, A_DIZZY, kick ? DIZZY_KICK : DIZZY_JAB);
        return;
    }
    act(b, A_DOWN, 0);
    w->phase = PH_WON;
    w->pt = 0;
    w->ev |= EV_WON;
}

/* two players: the blow of p at the other one */
static void strike_player(world *w, int p, int kick)
{
    boxer *a = &w->h[p], *b = &w->h[!p];
    if (out_of_reach(b) || b->act == A_DIZZY || b->act == A_DOWN || b->up) {
        a->dur += VS_WHIFF;
        w->ev |= EV_MISS;
        if (b->act == A_HOP) b->late = b->t <= LATE_HOP;
        if (b->act == A_HOP && b->late) w->ev |= EV_CLOSE;
        return;
    }
    int meets = (b->act == A_JAB && !b->done && b->t >= JAB_HIT - 2 && !kick) || (b->act == A_KICK && !b->done && kick);
    if (meets) {                                        /* glove on glove, feet on feet */
        act(b, A_BOUNCE, BOUNCE_T);
        bounce(w, p);
        w->ev = (w->ev & ~EV_BLOCK) | EV_CLINK;
        return;
    }
    int n = (kick ? PAY_KICK : PAY_JAB) + (kick && a->late);
    if (kick && a->late) w->ev |= EV_LATE;
    a->late = 0;
    a->hits++;
    a->pts += a->got = n;
    b->buf = 0;
    w->stop = kick ? 8 : 5;
    w->blow_t = 0;
    pay(w, !p, n);
    w->ev |= EV_HIT;
    w->ev_side = p;
    if (a->pts < GOAL) { act(b, A_DIZZY, VS_DIZZY); return; }
    act(b, A_DOWN, 0);
    act(a, A_CHEER, 0);
    a->rounds++;
    w->won = p;
    w->phase = a->rounds >= VS_ROUNDS ? PH_OVER : PH_ROUND;
    w->pt = 0;
    w->ev |= EV_WON;
}

static void player_step(world *w, int p)
{
    boxer *b = &w->h[p];
    b->t++;
    if (b->up) b->up--;
    if (b->buf_t > 0 && --b->buf_t == 0) b->buf = 0;
    if ((b->act == A_JAB && b->t == JAB_HIT) || (b->act == A_KICK && b->t == KICK_HIT)) {
        int seq = b->seq;
        b->done = 1;
        if (w->players == 2) strike_player(w, p, b->act == A_KICK);
        else strike_rival(w, b->act == A_KICK);
        if (b->seq != seq || w->phase != PH_FIGHT) return;
    }
    if (b->act != A_REST && b->act != A_DOWN && b->act != A_CHEER && b->t >= b->dur) {
        if (b->act == A_DIZZY && w->players == 2) b->up = VS_UP;
        act(b, A_REST, 0);
    }
    if (b->act == A_HOP && b->buf == 2 && b->t >= KICK_FROM) {
        act(b, A_KICK, KICK_T);
        b->buf = 0;
        w->ev |= EV_KICK, w->ev_side = p;
    } else if (b->act == A_REST && b->buf) {
        int hop = b->buf == 1;
        act(b, hop ? A_HOP : A_JAB, hop ? HOP_T : JAB_T);
        b->buf = 0;
        b->late = b->dodged = 0;
        w->ev |= hop ? EV_HOP : EV_JAB, w->ev_side = p;
    }
}

/* the first lesson: when it is time to press a button nobody has pressed yet, the ring stands still until it is pressed */
static int lesson(world *w)
{
    boxer *a = &w->h[0], *b = &w->h[1];
    int want = 0;
    if (!w->teach || w->players == 2) return 0;
    if ((w->teach & 1) && b->act == A_TELL && b->dur - b->t == 15 && a->act == A_REST) want = 1;
    if (!(w->teach & 1) && (w->teach & 2) && b->act == A_OPEN && b->t >= 2 && (a->act == A_REST || (a->act == A_HOP && a->t >= KICK_FROM)))
        want = 2;
    if (!want) return 0;
    if (a->buf == want || w->hold >= TEACH_MAX) {
        if (a->buf != want) w->teach = 0;               /* nobody there: on with it */
        else w->teach &= ~want;
        w->hold = 0;
        return 0;
    }
    a->buf = 0;
    w->hold++;
    show_sign(w, want == 1 ? SIGN_HOP : SIGN_BOOP, 30);
    return 1;
}

static void next_bout(world *w)
{
    if (w->players == 1) {
        if (w->rung >= RIVALS) w->defence++;
        else w->rung++;
    } else {
        w->round++;
    }
    bout(w);
}

void world_step(world *w, const input in[2])
{
    int pressed = 0;
    w->ev = 0;
    w->t++;
    w->pop_t++, w->blow_t++;
    for (int p = 0; p < w->players; p++) {
        int k = in[p].hop ? 1 : in[p].boop ? 2 : 0;
        if (k) w->h[p].buf = k, w->h[p].buf_t = BUFFER, pressed = 1;
    }
    if (w->stop) { w->stop--; return; }
    if (w->phase == PH_FIGHT && lesson(w)) return;
    w->pt++;
    if (w->sign_t) w->sign_t--;
    if (w->again) w->again--;
    switch (w->phase) {
    case PH_ENTER:
        w->h[0].t++, w->h[1].t++;
        w->h[0].buf = w->h[1].buf = 0;
        if (pressed && w->pt >= SKIP_FROM && w->pt < ENTER_T - 14) w->pt = ENTER_T - 14;
        if (w->pt == ENTER_T - 14) w->ev |= EV_BELL;
        if (w->pt >= ENTER_T) w->phase = PH_FIGHT, w->pt = 0;
        break;
    case PH_FIGHT:
        /* whose frame comes first matters when both land at once: they take turns */
        for (int i = 0; i < w->players && w->phase == PH_FIGHT; i++) player_step(w, w->players == 2 ? (i + w->t) & 1 : i);
        if (w->players == 1 && w->phase == PH_FIGHT && !w->stop) rival_step(w);
        break;
    case PH_WON:
        w->h[0].t++, w->h[1].t++;
        if (w->pt == 26) act(&w->h[0], A_CHEER, 0);
        for (int i = 0; w->h[1].pts + i * 2 < GOAL; i++)        /* the margin: what it still needed */
            if (w->pt == 48 + i * 12) w->total += PAY_MARGIN, w->ev |= EV_MARGIN, w->ev_side = i, pay(w, 0, PAY_MARGIN);
        if (w->pt >= WON_T) next_bout(w);
        break;
    case PH_ROUND:
        w->h[0].t++, w->h[1].t++;
        if (w->pt >= ROUND_T) next_bout(w);
        break;
    default:
        w->h[0].t++, w->h[1].t++;
        break;
    }
}
