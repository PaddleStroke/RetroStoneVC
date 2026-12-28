/*
 * Magpie Heist: the rules, without a picture or a sound (tests/test_rooms.c plays them alone).
 *
 * The watchers walk their rounds by the clock: where each one is, and looks, is a function of the time alone (route_at), so
 * a room can be proved: the way through it that the solver finds is there every time. A noise draws a guard away from his
 * round; when he has looked, he goes back to it and waits until the clock comes by: the room is again the one proved.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/magpieheist/LICENSE.
 */
#include "game.h"
#include <string.h>

static int mid_x(int c) { return c % GW * CELL + CELL / 2; }
static int mid_y(int c) { return c / GW * CELL + CELL / 2; }

int dir_step(int c, int dir)
{
    int x = c % GW, y = c / GW;
    switch (dir) {
    case D_UP: return y > 0 ? c - GW : -1;
    case D_RIGHT: return x < GW - 1 ? c + 1 : -1;
    case D_DOWN: return y < GH - 1 ? c + GW : -1;
    case D_LEFT: return x > 0 ? c - 1 : -1;
    default: return -1;
    }
}

void flood(const grid *g, int from, int fly, uint8_t dist[CELLS])
{
    uint8_t queue[CELLS];
    int head = 0, tail = 0;
    memset(dist, 255, CELLS);
    dist[from] = 0;
    queue[tail++] = (uint8_t)from;
    while (head < tail) {
        int c = queue[head++];
        for (int d = D_UP; d <= D_LEFT; d++) {
            int n = dir_step(c, d);
            if (n < 0 || dist[n] != 255 || g->solid[n] > (fly ? C_LOW : C_FLOOR)) continue;
            dist[n] = (uint8_t)(dist[c] + 1);
            queue[tail++] = (uint8_t)n;
        }
    }
}

/* ---- a room -------------------------------------------------------------------------------------------------------------- */
static int angle_to(int from, int to)           /* the short way round, -512 .. 511 */
{
    return ((to - from + 512) & 1023) - 512;
}

static int route_put(route *r, int cell, int ang, int off)      /* the watcher is there at the next tick's start */
{
    if (r->n > NODES) return 0;
    r->cell[r->n] = (uint8_t)cell;
    r->ang[r->n] = (uint16_t)(ang & 1023);
    r->off[r->n++] = (uint8_t)off;
    return 1;
}

/* the ticks of a turn: a guard makes a quarter in one, a camera an eighth */
static int route_turn(route *r, int cell, int from, int to, int slow)
{
    int d = angle_to(from, to), k = (d < 0 ? -d : d), n = (k + (slow ? 127 : 255)) / (slow ? 128 : 256);
    for (int i = 1; i <= n; i++) if (!route_put(r, cell, from + d * i / n, 0)) return 0;
    return 1;
}

static int route_make(const grid *g, route *r, const char *s, int cell, int mirror, int kind)
{
    static const char walk[] = "eswn", turn[] = "ESWNBCDA", mwalk[] = "wsen", mturn[] = "WSENCBAD";
    int ang = -1, first = 0, start = cell, spot = kind == WK_SPOT;
    memset(r, 0, sizeof *r);
    for (const char *p = s; *p && ang < 0; p++) {       /* it starts looking where its first order says */
        const char *a = strchr(mirror ? mwalk : walk, *p), *b = strchr(mirror ? mturn : turn, *p);
        if (a) ang = (int)(a - (mirror ? mwalk : walk)) * 256;
        else if (b) ang = (int)(b - (mirror ? mturn : turn)) % 4 * 256 + (b - (mirror ? mturn : turn) > 3 ? 128 : 0);
    }
    if (ang < 0) ang = 0;
    first = ang;
    if (!route_put(r, cell, ang, 0)) return 0;
    while (*s) {
        char c = *s++;
        int n = 0;
        while (*s >= '0' && *s <= '9') n = n * 10 + *s++ - '0';
        if (!n) n = 1;
        const char *a = strchr(mirror ? mwalk : walk, c), *b = strchr(mirror ? mturn : turn, c);
        int to = a ? (int)(a - (mirror ? mwalk : walk)) * 256 : b ? (int)(b - (mirror ? mturn : turn)) % 4 * 256 + (b - (mirror ? mturn : turn) > 3 ? 128 : 0) : ang;
        if ((a || b) && !spot && !route_turn(r, cell, ang, to, kind == WK_CAMERA)) return 0;
        ang = to;
        if (b) continue;
        if (!a && c != '.' && c != 'x') return 0;
        for (int i = 0; i < n; i++) {
            if (c == 'x') r->off[r->n - 1] = 1;
            if (a) {
                cell = dir_step(cell, to == 0 ? D_RIGHT : to == 256 ? D_DOWN : to == 512 ? D_LEFT : D_UP);
                if (cell < 0 || (!spot && g->solid[cell])) return 0;
            }
            if (!route_put(r, cell, ang, 0)) return 0;
        }
    }
    if (cell != start || (!spot && !route_turn(r, cell, ang, first, kind == WK_CAMERA))) return 0;
    r->n--;                                             /* the last one is the first again */
    if (!r->n) r->n = 1, r->cell[1] = r->cell[0], r->ang[1] = r->ang[0];
    return 1;
}

static void shades_make(grid *g)        /* the solid cells as few boxes: runs along the rows, equal ones joined downwards */
{
    uint8_t done[CELLS] = {0};
    g->boxes = 0;
    for (int c = 0; c < CELLS; c++) {
        if (!g->solid[c] || done[c]) continue;
        int x = c % GW, y = c / GW, w = 1, h = 1;
        while (x + w < GW && g->solid[c + w] && !done[c + w]) w++;
        for (; y + h < GH; h++) {
            int all = 1;
            for (int i = 0; i < w; i++) all &= g->solid[c + h * GW + i] && !done[c + h * GW + i];
            if (!all) break;
        }
        for (int j = 0; j < h; j++) memset(done + c + j * GW, 1, (size_t)w);
        if (g->boxes < 40) {
            box b = {(int16_t)(x * CELL), (int16_t)(y * CELL), (int16_t)((x + w) * CELL), (int16_t)((y + h) * CELL)};
            g->shade[g->boxes++] = b;
        }
    }
}

int grid_load(grid *g, int room, int mirror)
{
    const room_def *d = &rooms[room];
    int at[4] = {-1, -1, -1, -1}, start = -1, exit = -1, jewel = -1;
    uint8_t dist[CELLS];
    memset(g, 0, sizeof *g);
    g->loots = 1;
    for (int y = 0; y < GH; y++) {
        if (strlen(d->map[y]) != GW) return 1;
        for (int x = 0; x < GW; x++) {
            char k = d->map[y][mirror ? GW - 1 - x : x];
            int c = y * GW + x;
            if (k == '#') g->solid[c] = C_TALL;
            else if (k == 'o') g->solid[c] = C_LOW;
            else if (k == '~') g->creak[c] = 1;
            else if (k == 'S') start = c;
            else if (k == 'h') { if (g->holes >= 5) return 7; g->hole[++g->holes] = (uint8_t)c; }
            else if (k == 'X') exit = c;
            else if (k == 'J') jewel = c;
            else if (k == '*') { if (g->loots >= LOOT_MAX) return 2; g->loot[g->loots++] = (uint8_t)c; }
            else if (k >= '1' && k <= '4') at[k - '1'] = c;
            else if (k != '.') return 3;
        }
    }
    if (start < 0 || jewel < 0 || exit < 0 || exit >= GW) return 4;
    g->hole[0] = (uint8_t)start, g->holes++;
    g->start = (uint8_t)start, g->exit = (uint8_t)exit, g->loot[0] = (uint8_t)jewel;
    for (int i = 0; i < 4 && d->watch[i].kind; i++) {
        if (at[i] < 0) return 5;
        if (d->watch[i].kind == WK_CAMERA) g->solid[at[i]] = C_TALL;
    }
    for (int i = 0; i < 4 && d->watch[i].kind; i++) {
        g->kind[i] = d->watch[i].kind;
        if (!route_make(g, &g->way[i], d->watch[i].route, at[i], mirror, g->kind[i])) return 10 + i;
        g->watchers++;
    }
    shades_make(g);
    flood(g, start, 0, dist);
    for (int c = 0; c < CELLS; c++) if (!g->solid[c] && dist[c] == 255) return 6;
    return 0;
}

int route_at(const grid *g, int i, int frame, int *x, int *y, int *ang)
{
    const route *r = &g->way[i];
    int k = frame / TICK % r->n, f = frame % TICK, a = r->cell[k], b = r->cell[k + 1];
    *x = mid_x(a) + (mid_x(b) - mid_x(a)) * f / TICK;
    *y = mid_y(a) + (mid_y(b) - mid_y(a)) * f / TICK;
    *ang = (r->ang[k] + angle_to(r->ang[k], r->ang[k + 1]) * f / TICK) & 1023;
    return !r->off[k];
}

int flap_to(const grid *g, int cell, int dir)
{
    int best = cell, c = cell;
    for (int i = 0; i < FLAP_CELLS; i++) {
        c = dir_step(c, dir);
        if (c < 0 || g->solid[c] == C_TALL) break;
        if (!g->solid[c]) best = c;
    }
    return best;
}

/* ---- the watchers ---------------------------------------------------------------------------------------------------------- */
static int is_guard(const watcher *v) { return v->kind == WK_GUARD || v->kind == WK_LANTERN; }
static void mode(watcher *v, int m) { v->mode = (uint8_t)m; v->t = 0; }

static int ease(const world *w) { return w->stage < EASE_ROOMS ? EASE_ROOMS - w->stage : 0; }
int world_seen_most(const world *w) { return SEEN_T + EASE_SEEN * ease(w); }
int world_rate(const world *w)
{
    static const int r[NIGHTS] = NIGHT_RATE;
    int n = w->night, room = w->stage % NIGHT_ROOMS;    /* a little faster with every room, up to the next night's */
    if (n >= NIGHTS - 1) return r[NIGHTS - 1];
    return r[n] + (r[n + 1] - r[n]) * room / NIGHT_ROOMS - EASE_RATE * ease(w);
}

/* turns towards an angle, `v` at most: 1 when it is there */
static int turn_to(watcher *g, int ang, int v)
{
    int d = angle_to(g->ang, ang);
    g->ang = (int16_t)((g->ang + (d > v ? v : d < -v ? -v : d)) & 1023);
    return d <= v && d >= -v;
}

/* one frame on the way to a cell, `dur` frames a step; 1: it is there (or can get no nearer) */
static int walk_to(world *w, watcher *v, int goal, int dur, int turn, int apart)
{
    if (v->from == v->to || v->step >= dur) {
        uint8_t dist[CELLS];
        int best = -1;
        v->from = v->to, v->step = 0;
        if (v->from == goal) return 1;
        flood(&w->g, goal, 0, dist);
        for (int d = D_UP; d <= D_LEFT; d++) {
            int n = dir_step(v->from, d), taken = 0;
            if (n < 0 || w->g.solid[n] || dist[n] >= dist[v->from]) continue;
            for (int i = 0; apart && i < w->nw; i++) taken |= &w->w[i] != v && is_guard(&w->w[i]) && w->w[i].to == n;
            if (!taken && (best < 0 || dist[n] < dist[best])) best = n;
        }
        if (best < 0) return 1;
        v->to = (uint8_t)best;
    }
    int dx = mid_x(v->to) - mid_x(v->from), dy = mid_y(v->to) - mid_y(v->from), want = dx > 0 ? 0 : dy > 0 ? 256 : dx < 0 ? 512 : 768;
    int d = angle_to(v->ang, want);
    turn_to(v, want, turn);
    if (d > 150 || d < -150) return 0;                  /* first the turn, then the step */
    v->step++, v->walk++;
    v->x = (int16_t)(mid_x(v->from) + dx * v->step / dur);
    v->y = (int16_t)(mid_y(v->from) + dy * v->step / dur);
    return 0;
}

static int angle_of(int dx, int dy)     /* the direction of a vector, to a sixteenth of a turn or so: enough to look there */
{
    int best = 0, most = -(1 << 30);
    for (int a = 0; a < 1024; a += 32) {
        int k = isin(a + 256) * dx + isin(a) * dy;
        if (k > most) most = k, best = a;
    }
    return best;
}

static void noise(world *w, int x, int y, int r)
{
    w->noise_x = x, w->noise_y = y, w->noise_r = r, w->noise_t = 0;
    for (int i = 0; i < w->nw; i++) {
        watcher *v = &w->w[i];
        int dx = v->x - x, dy = v->y - y;
        if (!is_guard(v) || v->mode >= M_CHASE || dx * dx + dy * dy > r * r) continue;
        if (v->mode == M_ROUTE) v->step = (int16_t)(v->step * GO_T / TICK);
        v->goal = (uint8_t)(y / CELL * GW + x / CELL);
        if (v->mode != M_HEAR) w->events |= EV_HEAR;
        mode(v, M_HEAR);
    }
}

static void watcher_step(world *w, int i)
{
    watcher *v = &w->w[i];
    const route *r = i < w->g.watchers ? &w->g.way[i] : NULL;
    int frame = w->clock >> 8, tick = r ? frame / TICK % r->n : 0;
    v->t++;
    switch (v->mode) {
    case M_ROUTE: {
        int x, y, a, ox = v->x, oy = v->y;
        if (!r) break;
        v->off = !route_at(&w->g, i, frame, &x, &y, &a);
        v->x = (int16_t)x, v->y = (int16_t)y, v->ang = (int16_t)a;
        v->from = r->cell[tick], v->to = r->cell[tick + 1], v->step = (int16_t)(v->from == v->to ? 0 : frame % TICK);
        if (ox != x || oy != y) v->walk++;
        break;
    }
    case M_HEAR:
        turn_to(v, angle_of(mid_x(v->goal) - v->x, mid_y(v->goal) - v->y), TURN_V);
        if (v->t >= HEAR_T) mode(v, M_GO);
        break;
    case M_GO:
        if (walk_to(w, v, v->goal, GO_T, TURN_V, 0)) { mode(v, M_LOOK); v->step = v->ang; }
        break;
    case M_LOOK:
        turn_to(v, v->step + isin(v->t * 1536 / LOOK_T) * 190 / 4096, TURN_V);
        if (v->t >= LOOK_T) {                           /* nothing. Back to the nearest place of his round */
            uint8_t dist[CELLS];
            flood(&w->g, v->from, 0, dist);
            v->goal = r ? r->cell[0] : v->from, v->step = 0;
            for (int k = 0; r && k < r->n; k++) if (dist[r->cell[k]] < dist[v->goal]) v->goal = r->cell[k];
            mode(v, M_BACK);
        }
        break;
    case M_BACK:
        if (walk_to(w, v, v->goal, GO_T, TURN_V, 0)) mode(v, M_WAIT);
        break;
    case M_WAIT: {                                      /* until the clock has his round pass here */
        int next = 1, was = ((w->clock - world_rate(w)) >> 8) / TICK % (r ? r->n : 1);
        if (!r) break;
        if (was != tick && r->cell[tick] == v->from && turn_to(v, r->ang[tick], TURN_V)) {
            v->ang = (int16_t)r->ang[tick];
            mode(v, M_ROUTE);
            break;
        }
        while (next < r->n && r->cell[(tick + next) % r->n] != v->from) next++;
        turn_to(v, r->ang[(tick + next) % r->n], TURN_V);
        break;
    }
    case M_CHASE: {
        int step = CHASE_T - w->wing / 2 - w->night, dx = v->x - w->b.x, dy = v->y - w->b.y;
        if (!is_guard(v) || v->t < SURPRISE_T + EASE_FRIGHT * ease(w)) break;
        if (dx * dx + dy * dy <= TOUCH_R * TOUCH_R) { mode(v, M_NET); v->t = NET_T, v->net_hit = 1; w->events |= EV_NET; break; }
        if (dx * dx + dy * dy <= NET_R * NET_R) { mode(v, M_NET); v->net_hit = 0; break; }
        if (step < CHASE_MIN) step = CHASE_MIN;
        if (!v->bar || dx * dx + dy * dy < BAR_NEAR * BAR_NEAR) walk_to(w, v, w->b.to, step, 60, 1);
        else if (walk_to(w, v, w->g.exit + GW, step, 60, 1)) turn_to(v, angle_of(-dx, -dy), TURN_V);
        break;
    }
    case M_NET: {                                       /* the net goes up, and comes down where he stands */
        int dx = v->x - w->b.x, dy = v->y - w->b.y, in = dx * dx + dy * dy <= NET_R * NET_R;
        if (v->t < NET_T) turn_to(v, angle_of(-dx, -dy), 60);
        if (v->t < NET_T && dx * dx + dy * dy <= TOUCH_R * TOUCH_R) v->t = NET_T;
        if (v->t == NET_T) {
            v->net_hit = (uint8_t)in;
            w->events |= in ? EV_NET : EV_MISS;
        }
        if (v->t >= NET_T + NET_REST) mode(v, M_CHASE), v->t = SURPRISE_T + EASE_FRIGHT * EASE_ROOMS;
        break;
    }
    default: break;
    }
}

/* ---- the bird ---------------------------------------------------------------------------------------------------------------- */
#define WANT_FLAP 8

int world_open(const world *w) { return w->phase == PH_ALARM ? !w->grille : (w->got & 1) && !w->late; }

static void bird_go(world *w, int to, int state, int dur)
{
    bird *b = &w->b;
    b->to = (uint8_t)to, b->state = (uint8_t)state, b->t = 0, b->dur = (int16_t)dur;
}

static void bird_step(world *w, const input *in)
{
    bird *b = &w->b;
    int fly = w->phase == PH_ALARM, moving = b->state == B_HOP || b->state == B_FLAP;
    if (b->wait) b->wait--;
    b->held = (int16_t)(!in->dir ? 0 : in->press ? 1 : b->held < 99 ? b->held + 1 : 99);
    if (!in->dir) b->run = 0;
    if (in->press) b->want = (uint8_t)((b->want & WANT_FLAP) | in->press);
    if (in->flap) b->want |= WANT_FLAP;
    if (moving) {
        int fx = mid_x(b->from), fy = mid_y(b->from), k;
        b->t++;
        k = b->t;
        b->x = (int16_t)(fx + (mid_x(b->to) - fx) * k / b->dur);
        b->y = (int16_t)(fy + (mid_y(b->to) - fy) * k / b->dur);
        b->z = (int16_t)((b->state == B_FLAP ? 13 : fly ? 6 : 5) * 4 * k * (b->dur - k) / (b->dur * b->dur) + (fly ? 4 : 0));
        if (b->t < b->dur) return;
        b->from = b->to;
        b->state = B_IDLE;
        if (!fly && w->g.creak[b->from]) {
            w->events |= EV_CREAK;
            noise(w, b->x, b->y, CREAK_NOISE);
        }
        if (b->from == w->g.exit && world_open(w)) return;
    }
    int dir = b->want & 7, on = !dir && in->dir && (fly || b->run || b->held >= REPEAT_T);
    if (on) dir = in->dir, b->run = 1;
    if (dir) b->dir = (uint8_t)dir;
    if ((b->want & WANT_FLAP) && !b->wait) {
        int to = flap_to(&w->g, b->from, b->dir);
        if (to == w->g.exit && w->grille) to = b->from;
        int n = to == b->from ? 2 : (to > b->from ? to - b->from : b->from - to);
        if (n >= GW) n /= GW;
        b->want = 0;
        b->wait = (int16_t)(n * FLAP_T + FLAP_WAIT);
        w->events |= EV_FLAP;
        w->moved = 1;
        if (!fly) noise(w, b->x, b->y, FLAP_NOISE);
        else w->noise_t = 99;
        bird_go(w, to, B_FLAP, n * FLAP_T);
        return;
    }
    b->want &= WANT_FLAP;
    if (!dir) return;
    int to = dir_step(b->from, dir);
    if (to < 0 || (to == w->g.exit && fly && w->grille) || w->g.solid[to] > (fly ? C_LOW : C_FLOOR)) return;
    w->events |= EV_HOP;
    w->moved = 1;
    bird_go(w, to, B_HOP, fly ? FLY_T : HOP_T);
}

/* ---- a run ----------------------------------------------------------------------------------------------------------------------- */
static void room_start(world *w)        /* the same room, from its beginning */
{
    memset(&w->b, 0, sizeof w->b);
    memset(w->w, 0, sizeof w->w);
    w->nw = w->g.watchers;
    for (int i = 0; i < w->nw; i++) w->w[i].kind = w->g.kind[i];
    w->b.from = w->b.to = w->g.start;
    w->b.x = (int16_t)mid_x(w->g.start), w->b.y = (int16_t)mid_y(w->g.start);
    w->b.dir = w->g.start % GW < GW / 2 ? D_RIGHT : D_LEFT;
    w->phase = PH_ENTER, w->t = 0;
    w->clock = 0, w->moon = w->moon_all = MOON_T - MOON_LESS * (w->night < NIGHTS ? w->night : NIGHTS - 1), w->moved = w->seen = w->got = w->coins = w->grille = 0;
    w->noise_t = 99;
}

void world_room(world *w, int room, int mirror)
{
    w->room = room, w->mirror = mirror;
    grid_load(&w->g, room, mirror);
    room_start(w);
}

/* the next room: one of the wing's that this run has not seen (once it has seen them all, any but the last one) */
static void room_draw(world *w, int first)
{
    static const uint8_t easy[3] = EASY_ROOMS, soft[WINGS] = FIRST_NIGHT;
    int at = w->stage % NIGHT_ROOMS, free = 0, pick;
    if (!w->stage) {
        int r = first ? 0 : easy[rs_rng_range(&w->rng, 3)];
        w->used[0] |= 1u << r;
        world_room(w, r, first ? 0 : rs_rng_range(&w->rng, 2));
        return;
    }
    w->night = w->stage / NIGHT_ROOMS;
    w->wing = at / WING_STAY;
    int may = w->night ? 0x3f : soft[w->wing];
    for (int turn = 0; turn < 2 && !free; turn++) {
        for (int i = 0; i < WING_ROOMS; i++) {
            int r = w->wing * WING_ROOMS + i;
            if (turn) w->used[r / 32] &= ~(1u << (r & 31));
            free += (may >> i & 1) && !(w->used[r / 32] >> (r & 31) & 1);
        }
    }
    pick = rs_rng_range(&w->rng, free);
    for (int i = 0; i < WING_ROOMS; i++) {
        int r = w->wing * WING_ROOMS + i;
        if (!(may >> i & 1) || (w->used[r / 32] >> (r & 31) & 1)) continue;
        if (pick-- == 0) {
            w->used[r / 32] |= 1u << (r & 31);
            world_room(w, r, rs_rng_range(&w->rng, 2));
            return;
        }
    }
}

void world_init(world *w, uint32_t seed, int first)
{
    memset(w, 0, sizeof *w);
    rs_rng_seed(&w->rng, seed ? seed : 1);
    room_draw(w, first);
}

static void phase(world *w, int p) { w->phase = p, w->t = 0; }

static void alarm(world *w)
{
    phase(w, PH_ALARM);
    w->events |= EV_ALARM;
    w->alarms++;
    w->ghost = 0;
    for (int i = 0; i < w->nw; i++) {
        if (w->w[i].mode == M_ROUTE) w->w[i].step = (int16_t)(w->w[i].step * CHASE_MIN / TICK);
        if (w->w[i].mode == M_LOOK) w->w[i].step = 0;
        mode(&w->w[i], M_CHASE);
    }
    w->grille = w->wing == 3 || w->wing == 4 ? GRILLE_T : w->night ? GRILLE_LATE : 0;
    if (w->wing < BAR_WING && !w->night) return;
    uint8_t dist[CELLS];
    int bar = -1;
    flood(&w->g, w->g.exit, 0, dist);
    for (int i = 0; i < w->nw; i++)
        if (is_guard(&w->w[i]) && (bar < 0 || dist[w->w[i].to] < dist[w->w[bar].to])) bar = i;
    if (bar >= 0) w->w[bar].bar = 1;
}

static void out(world *w)
{
    int seen = w->phase == PH_ALARM;
    w->last_seen = seen;
    w->last_loot = w->coins;
    w->last_all = w->got == (1 << w->g.loots) - 1 ? ALL_POINTS : 0;
    if (!seen && w->ghost < GHOST_MAX) w->ghost++;
    w->last_ghost = seen ? 0 : w->ghost * GHOST_POINTS;
    w->last_moon = seen ? 0 : w->moon / MOON_POINT;
    w->score += w->last_loot + w->last_all + w->last_ghost + w->last_moon;
    w->rooms_won++;
    w->escapes += seen;
    w->stage++;
    w->b.state = B_GONE;
    w->events |= EV_OUT;
    phase(w, PH_OUT);
}

static void take(world *w)
{
    for (int i = 0; i < w->g.loots; i++) {
        int dx = mid_x(w->g.loot[i]) - w->b.x, dy = mid_y(w->g.loot[i]) - w->b.y;
        if ((w->got >> i & 1) || dx * dx + dy * dy > 49) continue;
        w->got |= 1 << i;
        w->coins += i ? COIN_POINTS : JEWEL_POINTS;
        w->events |= i ? EV_COIN : EV_JEWEL | (w->phase == PH_PLAY ? EV_OPEN : 0);
    }
}

void world_step(world *w, const input *in)
{
    int was = w->phase;
    w->events = 0;
    w->t++, w->frames++;
    if (w->noise_t < 99) w->noise_t++;
    if (was != PH_OUT && was != PH_CAUGHT) {
        w->clock += world_rate(w);
        for (int i = 0; i < w->nw; i++) watcher_step(w, i);
    }
    light_clear(w->lit[0]);
    light_clear(w->lit[1]);
    if (was <= PH_PLAY || (was == PH_OUT && !w->last_seen))
        for (int i = 0; i < w->nw; i++)
            if (!w->w[i].off) light_watcher(&w->g, w->lit, w->w[i].kind, w->w[i].x, w->w[i].y, w->w[i].ang);
    light_holes(&w->g, w->lit);
    switch (was) {
    case PH_ENTER:
        if (in->press && w->t > ENTER_T - 12) w->b.want = (uint8_t)in->press;      /* (an eager thumb) */
        if (w->t >= ENTER_T) phase(w, PH_PLAY);
        break;
    case PH_PLAY:
        bird_step(w, in);
        take(w);
        if (w->b.state == B_IDLE && w->b.from == w->g.exit && world_open(w)) { out(w); break; }
        if (light_at(w->lit[0], w->b.x, w->b.y) || light_at(w->lit[1], w->b.x, w->b.y)) {
            if (!w->seen) w->events |= EV_LIT;
            w->seen++;
        } else if (w->seen && (w->t & 1)) {
            w->seen--;
        }
        if (w->moved && w->moon > 0) w->moon--;
        if (w->moon > 0 && w->moon <= 5 * SEC && w->moon % 30 == 0) w->events |= EV_TICK;
        if (w->seen >= world_seen_most(w) || !w->moon) alarm(w);
        break;
    case PH_ALARM:
        if (w->grille && !--w->grille) w->events |= EV_LIFT;
        bird_step(w, in);
        take(w);
        if (w->b.state == B_IDLE && w->b.from == w->g.exit && world_open(w)) { out(w); break; }
        for (int i = 0; i < w->nw; i++) if (w->w[i].mode == M_CHASE && w->w[i].t > SURPRISE_T + EASE_FRIGHT * ease(w) && w->t % 9 == i) w->events |= EV_STEP;
        /* one guard more comes in where the bird did, but never on top of it */
        if (w->t == 80 && w->stage >= WING_STAY && w->nw < WATCH_MAX) {
            uint8_t dist[CELLS];
            flood(&w->g, w->g.start, 1, dist);
            if (dist[w->b.to] > 3) {
                watcher *v = &w->w[w->nw++];
                memset(v, 0, sizeof *v);
                v->kind = WK_GUARD, v->from = v->to = w->g.start, v->ang = 768;
                v->x = (int16_t)mid_x(w->g.start), v->y = (int16_t)mid_y(w->g.start);
                mode(v, M_CHASE);
            }
        }
        if (ALARM_T - w->t <= 5 * SEC && (ALARM_T - w->t) % SEC == 0) w->events |= EV_TICK;
        if ((w->events & EV_NET) || w->t >= ALARM_T) {
            w->events |= EV_CAUGHT;                     /* one is caught once: the run is over */
            w->late = !(w->events & EV_NET);
            w->b.state = B_CAUGHT;
            w->b.z = 0;
            phase(w, PH_CAUGHT);
        }
        break;
    case PH_OUT:
        if (w->t >= OUT_T) {
            room_draw(w, 0);
            w->events |= EV_ROOM;
        }
        break;
    case PH_CAUGHT:
        if (w->t == CAUGHT_T) w->events |= EV_OVER;
        break;
    default:
        break;
    }
}
