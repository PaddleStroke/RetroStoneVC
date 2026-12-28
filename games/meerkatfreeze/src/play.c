/*
 * Meerkat Freeze: the rules. A field, one or two birds that look and look away, one to four meerkats, one button each. Who
 * moves while a bird looks is out.
 * No drawing, no sound.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/meerkatfreeze/LICENSE.
 *
 * Integers only, the world's own RNG: a run is the same everywhere (the determinism tests).
 */
#include "game.h"
#include <string.h>

/* ---- the fields ----------------------------------------------------------------------------------------------------- */
const zone *zone_at(const field *f, int x, int kind)
{
    for (int i = 0; i < f->zones; i++)
        if (f->z[i].kind == kind && x >= f->z[i].x && x < f->z[i].x + f->z[i].w) return &f->z[i];
    return NULL;
}

static void put_zone(field *f, int kind, int x, int w)
{
    if (f->zones >= MAX_ZONES) return;
    zone *z = &f->z[f->zones++];
    z->kind = (int16_t)kind, z->x = (int16_t)x, z->w = (int16_t)w;
}

static void put_beetles(field *f, int x, int n, int dx, int gold)
{
    for (int i = 0; i < n && f->beetles < MAX_BEETLES; i++) {
        beetle *b = &f->b[f->beetles++];
        b->x = (int16_t)(x + i * dx), b->gone = 0;
        b->gold = (uint8_t)(i == gold);
    }
}

/* Field n: stretches of beetles in the open, of high grass, of ants (from the fourth field), a burrow about every 280 px.
 * One new thing a field: running and freezing (always the same beetles, a burrow, nothing else), the grass, the hornbill,
 * the ants, the vulture that bluffs, the owl that looks twice, two birds. */
static void field_make(field *f, int n, rs_rng *r)
{
    static const int8_t cast[][2] = {{WK_EAGLE, -1}, {WK_EAGLE, -1}, {WK_HORNBILL, -1}, {WK_EAGLE, -1}, {WK_VULTURE, -1}, {WK_OWL, -1},
                                     {WK_EAGLE, WK_HORNBILL}};
    memset(f, 0, sizeof *f);
    f->n = n;
    f->len = FIELD_LEN0 + n * FIELD_GROW;
    if (f->len > FIELD_LEN_MAX) f->len = FIELD_LEN_MAX;
    if (n < 7) {
        f->kind[0] = cast[n][0], f->kind[1] = cast[n][1];
    } else {                                            /* then two different ones, or one alone now and then */
        f->kind[0] = rs_rng_range(r, WATCHER_KINDS);
        f->kind[1] = n % 3 == 0 ? -1 : (f->kind[0] + 1 + rs_rng_range(r, WATCHER_KINDS - 1)) % WATCHER_KINDS;
    }
    f->watchers = f->kind[1] < 0 ? 1 : 2;
    put_zone(f, Z_BURROW, -14, 28);
    if (n == 0) {
        put_beetles(f, 62, 5, 20, -1);
        put_beetles(f, 190, 4, 20, -1);
        put_zone(f, Z_BURROW, 290, 28);
        put_beetles(f, 344, 6, 20, -1);
        put_beetles(f, 500, 7, 20, -1);
        return;
    }
    int x = 46, burrow = 250 + rs_rng_range(r, 60), last = -1, ants = 0, grass = 0;
    while (x < f->len - 60) {
        int left = f->len - 60 - x, what;
        if (x >= burrow && left > 90) {
            put_zone(f, Z_BURROW, x, 28);
            x += 28 + 34;
            burrow = x + 230 + rs_rng_range(r, 70);
            last = -1;
            continue;
        }
        do what = rs_rng_range(r, 10); while ((what < 3 && last == Z_GRASS) || (what > 7 && last == Z_ANTS));
        if (f->beetles && ((n == 1 && !grass) || (n == 3 && !ants))) what = n == 1 ? 0 : 9;      /* its lesson, after a first row */
        if (what < 3 && left > 100) {                   /* grass: a way to run on while a bird looks */
            int g = 48 + rs_rng_range(r, 6) * 8;
            put_zone(f, Z_GRASS, x, g);
            put_beetles(f, x + 14, (g - 16) / 20, 20, -1);
            x += g + 18;
            last = Z_GRASS;
            grass++;
        } else if (what > 7 && n >= 3 && left > 110 && ants < n / 2) {      /* ants, a gold beetle among them */
            put_beetles(f, x, 2, 18, -1);
            put_zone(f, Z_ANTS, x + 36, 40);
            put_beetles(f, x + 56, 1, 20, 0);
            put_beetles(f, x + 90, 2, 18, -1);
            x += 90 + 36 + 14;
            last = Z_ANTS;
            ants++;
        } else {                                        /* a row in the open */
            int k = 3 + rs_rng_range(r, 5);
            if (k * 20 > left) k = left / 20;
            if (k > 0) put_beetles(f, x, k, 20, rs_rng_range(r, 4) ? -1 : k - 1);
            x += k * 20 + 14 + rs_rng_range(r, 4) * 8;
            last = -1;
        }
    }
}

/* ---- the watchers --------------------------------------------------------------------------------------------------- */
static int lerp_table(const int tab[5][3], int n, rs_rng *r)
{
    int i = 0;
    while (i < 3 && n >= tab[i + 1][0]) i++;
    int a = tab[i][0], b = tab[i + 1][0], k = n > b ? b : n;
    int lo = tab[i][1] + (tab[i + 1][1] - tab[i][1]) * (k - a) / (b - a);
    int hi = tab[i][2] + (tab[i + 1][2] - tab[i][2]) * (k - a) / (b - a);
    return lo + rs_rng_range(r, hi - lo + 1);
}

static void watch_go(world *w, int state, int len)
{
    watcher *a = &w->w[w->act];
    a->nod = state == WS_AWAY && a->state != WS_AWAY;
    a->state = state;
    a->t = 0;
    a->len = len;
    if (state != WS_LOOK) a->woke = 0;
}

static int away_len(world *w)
{
    static const int tab[5][3] = AWAY_TABLE;
    return lerp_table(tab, w->f.n, &w->rng);
}

static int red_len(world *w)
{
    static const int tab[5][3] = RED_TABLE;
    int n = lerp_table(tab, w->f.n, &w->rng);
    return n < RED_MIN ? RED_MIN : n;
}

/* the field's birds arrive, asleep */
static void watch_init(world *w)
{
    memset(w->w, 0, sizeof w->w);
    for (int i = 0; i < 2; i++) w->w[i].kind = w->f.kind[i];
    w->act = rs_rng_range(&w->rng, w->f.watchers);
    w->feints = w->again = 0;
    int len = w->f.n ? away_len(w) : 150;               /* the very first dash is long enough for the first beetles */
    watch_go(w, WS_AWAY, len < AWAY_FIRST ? AWAY_FIRST : len);
}

static void watch_step(world *w)
{
    static const int half[5][3] = HALF_TABLE, look[5][3] = LOOK_TABLE, beats[3] = KNOCK_BEATS;
    watcher *a = &w->w[w->act];
    a->t++;
    a->woke++;
    if (a->state == WS_HALF && a->kind == WK_HORNBILL && a->t < a->len && a->t % (a->len / KNOCKS) == 0) w->events |= EV_KNOCK;
    if (a->t < a->len) return;
    switch (a->state) {
    case WS_AWAY:
        if (w->again) {                                 /* the owl's second look: the red "!" at once */
            w->again = 0;
            watch_go(w, WS_RED, red_len(w));
            w->events |= EV_RED;
            break;
        }
        w->act = rs_rng_range(&w->rng, w->f.watchers);
        w->turns++;
        if (w->w[w->act].kind == WK_HORNBILL) {
            watch_go(w, WS_HALF, beats[rs_rng_range(&w->rng, 3)] * KNOCKS);
            w->events |= EV_KNOCK;
        } else if (w->w[w->act].kind == WK_VULTURE) {
            watch_go(w, WS_HALF, lerp_table(half, w->f.n, &w->rng));
            w->events |= EV_HALF;
        } else {
            watch_go(w, WS_RED, red_len(w));
            w->events |= EV_RED;
        }
        break;
    case WS_HALF:
        if (a->kind == WK_VULTURE && w->feints < 2 && rs_rng_range(&w->rng, 100) < FEINT_PCT) {
            w->feints++;
            watch_go(w, WS_AWAY, away_len(w) * 2 / 3);
            w->events |= EV_AWAY;
            break;
        }
        w->feints = 0;
        watch_go(w, WS_RED, red_len(w));
        w->events |= EV_RED;
        break;
    case WS_RED:
        if (a->kind == WK_OWL && !(w->turns & 0x100)) { w->again = 1; w->turns |= 0x100; }
        else w->turns &= 0xff;
        watch_go(w, WS_LOOK, lerp_table(look, w->f.n, &w->rng));
        w->looks++;
        w->events |= EV_LOOK;
        break;
    default:
        watch_go(w, WS_AWAY, w->again ? OWL_AWAY : away_len(w));
        w->events |= EV_AWAY;
        break;
    }
}

int world_looking(const world *w)
{
    const watcher *a = &w->w[w->act];
    return w->phase == PH_PLAY && a->state == WS_LOOK && a->t >= EYES_T;
}

int world_waking(const world *w)
{
    const watcher *a = &w->w[w->act];
    if (w->phase != PH_PLAY) return 0;
    return a->state == WS_RED ? a->len - a->t + EYES_T : a->state == WS_LOOK && a->t < EYES_T ? EYES_T - a->t : 0;
}

int world_alarm(const world *w)
{
    return w->phase == PH_CAUGHT || (w->phase == PH_OVER && w->end == END_SEEN);
}

int world_over(const world *w)
{
    return w->phase == PH_OVER && w->pt >= (w->end == END_SEEN ? GONE_T : SLEEP_T);
}

/* ---- the meerkats --------------------------------------------------------------------------------------------------- */
int slide_px(int32_t v)
{
    int32_t d = 0;
    while (v > 0) { v -= RUN_SLOW; if (v > 0) d += v; }
    return (int)(d / Q8_ONE);
}

static void meerkat_go(meerkat *m, int state)
{
    if (m->state == state) return;
    m->state = state;
    m->t = 0;
}

/* the points of this dash are safe: twice as many if the bird was waking */
static void bank(world *w, meerkat *m)
{
    int red = w->f.n >= DOUBLE_FIELD && world_waking(w) > 0, pts = m->pot * (red ? 2 : 1);
    m->chain = m->pot = 0;
    if (!pts) return;
    m->score += pts;
    m->pop = pts;
    m->pop2 = red;
    m->pop_t = 0;
    m->doubles += red;
    m->ev |= EV_BANK | (red ? EV_DOUBLE : 0);
}

static void dig(meerkat *m, int32_t to)
{
    m->dig_to = to;
    m->v = 0;
    m->chain = m->pot = 0;
    m->ants = 0;
    meerkat_go(m, MS_DIG);
    m->ev |= EV_DIG;
}

static void meerkat_step(world *w, meerkat *m, const input *in)
{
    int run = in->run && !m->lock;
    m->t++;
    if (m->pop_t < 1000) m->pop_t++;
    if (!in->run) m->lock = 0;
    switch (m->state) {
    case MS_DIG: {
        int32_t d = m->dig_to - m->x;
        if (d > DIG_V) d = DIG_V;
        if (d < -DIG_V) d = -DIG_V;
        m->x += d;
        if (m->x == m->dig_to && m->t >= 16) { meerkat_go(m, MS_PEEK); m->ev |= EV_POP; }
        return;
    }
    case MS_PEEK:
        if (m->t >= PEEK_T) meerkat_go(m, MS_STAND);
        return;
    default:
        break;
    }
    int x = (int)(m->x / Q8_ONE), on_ants = 0;
    if (m->state == MS_HOP) {                           /* the ants: it cannot help it */
        if (m->t < HOP_T) goto seen;
        meerkat_go(m, MS_STAND);
        m->ants = 0;
    }
    if (run) {
        m->v += m->v < RUN_BASE ? RUN_ACC : RUN_GAIN;
        if (m->v > RUN_MAX) m->v = RUN_MAX;
        m->x += m->v;
        meerkat_go(m, MS_RUN);
    } else if (m->v > 0) {
        m->v -= RUN_SLOW;
        if (m->v < 0) m->v = 0;
        m->x += m->v;
        meerkat_go(m, MS_SLIDE);
    }
    x = (int)(m->x / Q8_ONE);
    for (int i = 0; i < w->f.beetles; i++) {
        beetle *b = &w->f.b[i];
        if (b->gone || b->x < x - EAT_R || b->x > x + EAT_R) continue;
        b->gone = 1;
        m->eaten++;
        if (m->chain < CHAIN_MAX) m->chain++;
        m->pot += m->chain * (b->gold ? GOLD_TIMES : 1);
        m->ev |= EV_EAT | (b->gold ? EV_GOLD : 0);
    }
    if (m->v == 0 && m->state != MS_STAND) {
        meerkat_go(m, MS_STAND);
        bank(w, m);
    }
    on_ants = zone_at(&w->f, x, Z_ANTS) != NULL;
    if (m->state == MS_STAND && on_ants) {
        if (++m->ants >= ANTS_T) { meerkat_go(m, MS_HOP); m->ev |= EV_HOP; }
    } else m->ants = 0;
seen:
    if (!world_looking(w)) return;
    if (m->v <= STILL_V && (m->state != MS_HOP || m->t < HOP_SEEN)) return;
    if (zone_at(&w->f, x, Z_GRASS) || zone_at(&w->f, x, Z_BURROW)) return;
    m->seen++;
    m->v = 0;
    m->lock = 1;
    m->chain = m->pot = 0;
    m->was = m->state;
    meerkat_go(m, MS_SEEN);
    m->ev |= EV_SEEN;
}

/* ---- the world ------------------------------------------------------------------------------------------------------ */
static void field_start(world *w, int32_t from)
{
    for (int p = 0; p < w->players; p++) {
        meerkat *m = &w->m[p];
        if (m->out) continue;
        m->x = from;
        m->v = 0;
        m->ants = m->chain = m->pot = 0;
    }
}

void world_init(world *w, int players, uint32_t seed)
{
    memset(w, 0, sizeof *w);
    w->seed = seed;
    rs_rng_seed(&w->rng, seed ? seed : 1);
    w->players = players < 1 ? 1 : players > MAX_PLAYERS ? MAX_PLAYERS : players;
    w->sun = SUN_FULL;
    w->winner = -1;
    field_make(&w->f, 0, &w->rng);
    for (int p = 0; p < w->players; p++) {
        w->m[p].state = MS_STAND;
        w->m[p].pop_t = 1000;
    }
    watch_init(w);
}

/* the next field, seen from the end of this one */
static void field_next(world *w)
{
    int32_t step = w->f.len + FIELD_GAP;
    w->old = w->f;
    field_make(&w->f, w->old.n + 1, &w->rng);
    w->base += step;
    w->cam -= Q8(step);
    for (int p = 0; p < w->players; p++) w->m[p].x -= Q8(step);
    w->winner = -1;
}

void world_skip(world *w, int n)
{
    while (w->f.n < n) field_next(w);
    w->cam = 0;
    field_start(w, 0);
    watch_init(w);
}

static void phase_go(world *w, int ph) { w->phase = ph; w->pt = 0; }

static void melon(world *w, int p)
{
    static const int8_t bonus[10] = SUN_BONUS;
    meerkat *m = &w->m[p];
    w->winner = p;
    for (int k = 0; k < w->players; k++) {
        meerkat *q = &w->m[k];
        if (q->out) continue;
        if (k == p) q->pot += MELON_POINTS + w->f.n;
        bank(w, q);
        q->v = 0;
        q->lock = 1;
        if (q->state != MS_DIG) meerkat_go(q, MS_CHEER);
    }
    m->x = Q8(w->f.len);
    w->sun += bonus[w->f.n > 9 ? 9 : w->f.n] * SEC;
    if (w->sun > SUN_FULL) w->sun = SUN_FULL;
    w->events |= EV_MELON;
    phase_go(w, PH_CLEAR);
}

static void camera(world *w, int32_t to)
{
    int32_t d = (to - w->cam) / 6;
    if (d > Q8(10)) d = Q8(10);
    if (d < -Q8(8)) d = -Q8(8);
    w->cam += d;
}

void world_step(world *w, const input in[MAX_PLAYERS])
{
    w->events = 0;
    for (int p = 0; p < MAX_PLAYERS; p++) w->m[p].ev = 0;
    w->t++;
    w->pt++;
    if (w->phase != PH_PLAY)
        for (int p = 0; p < w->players; p++) {
            w->m[p].t++;
            if (w->m[p].pop_t < 1000) w->m[p].pop_t++;
            if (!in[p].run) w->m[p].lock = 0;           /* let go at the melon, pressed again under the ground: it runs at once */
        }
    switch (w->phase) {
    case PH_PLAY: {
        watch_step(w);
        int first = -1;                                 /* side by side: each update another one is first at the beetle */
        for (int k = 0; k < w->players; k++) {
            int p = (w->t + k) % w->players;
            if (!w->m[p].out) meerkat_step(w, &w->m[p], &in[p]);
        }
        int seen = 0;
        for (int p = 0; p < w->players; p++) {
            const meerkat *m = &w->m[p];
            if (m->state == MS_SEEN && (!seen++ || m->x > w->catch_x)) w->catch_x = m->x;
        }
        if (seen) { phase_go(w, PH_CAUGHT); break; }
        for (int k = 0; k < w->players; k++) {
            int p = (w->t + k) % w->players;
            const meerkat *m = &w->m[p];
            if (m->out || (m->state == MS_DIG && w->players > 1)) continue;
            if (first < 0 || m->x > w->m[first].x) first = p;
        }
        if (first >= 0) camera(w, w->m[first].x);
        for (int p = 0; p < w->players && w->players > 1; p++) {        /* nobody stays behind the picture */
            meerkat *m = &w->m[p];
            if ((m->state == MS_STAND || m->state == MS_RUN || m->state == MS_SLIDE) && m->x < w->cam - Q8(LAG_PX))
                dig(m, w->cam - Q8(LAG_PX - 34));
        }
        if (--w->sun <= 0) {
            w->sun = 0;
            for (int p = 0; p < w->players; p++) {
                if (w->m[p].out) continue;
                w->m[p].v = 0;
                bank(w, &w->m[p]);
                meerkat_go(&w->m[p], MS_SLEEP);
            }
            w->events |= EV_OVER;
            w->end = END_NIGHT;
            phase_go(w, PH_OVER);
            break;
        }
        if (first >= 0 && w->m[first].x >= Q8(w->f.len)) melon(w, first);
        break;
    }
    case PH_CAUGHT: {                                   /* the bird is off with who moved; the others, if any, play on */
        int left = 0;
        if (w->pt < FRIGHT_T + SWOOP_T + LIFT_T) break;
        for (int p = 0; p < w->players; p++) {
            meerkat *m = &w->m[p];
            if (m->state == MS_SEEN) m->state = MS_OFF, m->out = 1;
            left += !m->out;
        }
        if (left) {
            int len = away_len(w);
            w->again = 0;
            watch_go(w, WS_AWAY, len < AWAY_FIRST ? AWAY_FIRST : len);
            phase_go(w, PH_PLAY);
        } else {
            w->events |= EV_OVER;
            w->end = END_SEEN;
            phase_go(w, PH_OVER);
        }
        break;
    }
    case PH_CLEAR:
        for (int p = 0; p < w->players; p++) {          /* the others come to the melon too */
            meerkat *m = &w->m[p];
            if (m->out) continue;
            int32_t to = Q8(w->f.len) - Q8(p == w->winner ? 0 : 18 + 12 * p), d = to - m->x;
            if (d > Q8(5)) d = Q8(5);
            if (d < -Q8(5)) d = -Q8(5);
            m->x += d;
            if (m->state == MS_DIG && !d) meerkat_go(m, MS_CHEER);
        }
        camera(w, Q8(w->f.len));
        if (w->pt >= CLEAR_T) {
            field_next(w);
            for (int p = 0; p < w->players; p++) if (!w->m[p].out) meerkat_go(&w->m[p], MS_DIG);
            w->events |= EV_TUNNEL;
            phase_go(w, PH_TUNNEL);
        }
        break;
    case PH_TUNNEL:                                     /* under the ground to the next field */
        for (int p = 0; p < w->players; p++) {
            int left = TUNNEL_T - w->pt;
            meerkat *m = &w->m[p];
            m->x = left > 0 ? m->x - m->x / (left + 1) : 0;
        }
        w->cam = w->pt >= TUNNEL_T ? 0 : w->cam - w->cam / (TUNNEL_T - w->pt + 1);
        if (w->pt >= TUNNEL_T) {
            field_start(w, 0);
            for (int p = 0; p < w->players; p++) {
                if (w->m[p].out) continue;
                meerkat_go(&w->m[p], MS_PEEK);
                w->m[p].ev |= EV_POP;
            }
            watch_init(w);
            w->events |= EV_FIELD;
            phase_go(w, PH_PLAY);
        }
        break;
    default:
        break;
    }
}
