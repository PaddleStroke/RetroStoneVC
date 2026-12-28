/*
 * Weasel, Again: the rules. No drawing, no sound, no allocation: the same orders give the same loop, always
 * (tests/test_rooms.c plays and solves every room with these very functions).
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/weaselagain/LICENSE.
 */
#include "game.h"
#include <string.h>

static const int8_t DX[5] = {0, 0, 1, 0, -1}, DY[5] = {0, -1, 0, 1, 0};

/* ---- a room ----------------------------------------------------------------------------------------------------------- */
void grid_load(grid *g, int room, int lap)
{
    const room_def *r = &rooms[room];
    int mirror = lap & 1;
    memset(g, 0, sizeof *g);
    g->dog = 255;
    g->bell = r->bell;
    g->par = r->par;
    g->beats = (uint8_t)(lap ? r->beats * LAP_BEATS / 100 : r->beats);
    for (int y = 0; y < GH; y++)
        for (int x = 0; x < GW; x++) {
            int i = y * GW + x, c = r->map[y][mirror ? GW - 1 - x : x];
            if (mirror) c = c == '<' ? '>' : c == '>' ? '<' : c == 'L' ? 'E' : c == 'E' ? 'L' : c;
            g->cell[i] = (uint8_t)c;
            if (c == 'S') g->start = (uint8_t)i;
            if (c == '*' && g->goals < 3) g->goal[g->goals++] = (uint8_t)i;
            if (c >= 'a' && c <= 'c') g->plates[c - 'a']++;
            if (c == 'L' || c == 'E') { g->dog = (uint8_t)i; g->dog_dir = c == 'L' ? O_LEFT : O_RIGHT; }
        }
}

void sim_start(const grid *g, sim *s, int n)
{
    memset(s, 0, sizeof *s);
    s->n = (uint8_t)n;
    for (int i = 0; i < SELVES; i++) { s->pos[i] = g->start; s->face[i] = O_DOWN; }
    s->dog = g->dog;
    s->dog_has = 255;
}

int sim_broken(const sim *s, int cell) { return s->broken[cell >> 3] >> (cell & 7) & 1; }

int sim_signal(const grid *g, const sim *s, int colour)
{
    int n = 0;
    if (!g->plates[colour]) return 0;
    for (int i = 0; i < s->n; i++) {
        int dup = 0;
        for (int k = 0; k < i; k++) dup |= s->pos[k] == s->pos[i];
        n += !dup && g->cell[s->pos[i]] == 'a' + colour;
    }
    return n == g->plates[colour];
}

int sim_open(const grid *g, const sim *s, int cell)
{
    int c = g->cell[cell];
    if (c == '#') return 0;
    if (c >= 'A' && c <= 'C') return sim_signal(g, s, c - 'A');
    if (c >= 'P' && c <= 'R') return !sim_signal(g, s, c - 'P');
    if (c == 'D') return s->bell > 0;
    if (c == '~') return !sim_broken(s, cell);
    return 1;
}

int sim_won(const grid *g, const sim *s) { return s->got == (1 << g->goals) - 1; }

/* the way a cat flap lets through, O_NONE for any other cell */
static int flap(int c) { return c == '^' ? O_UP : c == '>' ? O_RIGHT : c == 'v' ? O_DOWN : c == '<' ? O_LEFT : O_NONE; }
static int back(int d) { return d ? (d + 1) % 4 + 1 : 0; }

/* the walls and the flaps let a weasel step from cell a in direction d (the gates and biscuits are sim_open's) */
static int passage(const grid *g, int a, int d)
{
    int b = a + DX[d] + DY[d] * GW;
    if (b < 0 || b >= CELLS || g->cell[b] == '#') return -1;
    int fa = flap(g->cell[a]), fb = flap(g->cell[b]);
    if ((fa && d == back(fa)) || (fb && d != fb)) return -1;
    return b;
}

/* The way to a cell. It does not look at what is open now: a gate costs a detour's length, a biscuit less, so that a self
 * always takes the same way, whatever the later ones do (it waits at a shut gate). A broken biscuit is a hole. */
int grid_way(const grid *g, const sim *s, int from, int to)
{
    uint16_t dist[CELLS];
    uint8_t queue[4 * CELLS];           /* (a cell comes back at most once per neighbour that shortens it) */
    int head = 0, tail = 0;
    if (from == to || to < 0 || to >= CELLS) return O_NONE;
    for (int i = 0; i < CELLS; i++) dist[i] = 9999;
    dist[to] = 0;
    queue[tail++] = (uint8_t)to;
    while (head != tail) {
        int b = queue[head++];
        if (head == (int)sizeof queue) head = 0;
        int c = g->cell[b], cost = 1;
        if (c == '#' || (c == '~' && sim_broken(s, b))) continue;
        if (c != '.' && c != '*') cost += c >= 'A' && c <= 'R' && c != 'L' && c != 'E' ? 14 : c == '~' ? 5 : c == 'L' || c == 'E' ? 40 : 0;
        for (int d = 1; d <= 4; d++) {
            int a = b - DX[d] - DY[d] * GW;
            if (a < 0 || a >= CELLS || passage(g, a, d) != b || dist[b] + cost >= dist[a]) continue;
            dist[a] = (uint16_t)(dist[b] + cost);
            queue[tail++] = (uint8_t)a;
            if (tail == (int)sizeof queue) tail = 0;
        }
    }
    int best = O_NONE, bd = 9999;
    for (int d = 1; d <= 4; d++) {
        int b = passage(g, from, d);
        if (b < 0 || dist[b] == 9999) continue;
        int c = g->cell[b], cost = c >= 'A' && c <= 'R' && c != 'L' && c != 'E' ? 14 : c == '~' ? 5 : c == 'L' || c == 'E' ? 40 : 0;
        if (c == '~' && sim_broken(s, b)) continue;
        if (dist[b] + cost < bd) { bd = dist[b] + cost; best = d; }
    }
    return best;
}

int grid_near(const grid *g, int x, int y)
{
    int best = -1, bd = 15 * 15;        /* a finger beside a wall means the floor next to it */
    for (int i = 0; i < CELLS; i++) {
        if (g->cell[i] == '#') continue;
        int dx = x - (i % GW * 16 + 8), dy = y - (i / GW * 16 + 8);
        dx = dx < 0 ? -dx : dx, dy = dy < 0 ? -dy : dy;
        if (dx <= 8 && dy <= 8) return i;
        if (dx * dx + dy * dy < bd) { bd = dx * dx + dy * dy; best = i; }
    }
    return best;
}

/* the dog: what it sees in front of it, it has, at once; then it is busy until the end of the loop */
static int dog_beat(const grid *g, sim *s)
{
    if (s->dog == 255 || s->dog_has != 255) return 0;
    for (int c = s->dog;; c += DX[g->dog_dir]) {
        if (c != s->dog && !sim_open(g, s, c) && g->cell[c] != '~') return 0;
        for (int i = 0; i < s->n; i++)
            if (s->pos[i] == c) {
                s->dog = (uint8_t)c;
                s->dog_has = (uint8_t)i;
                s->what[i] = W_HELD;
                return EV_BARK;
            }
    }
}

int sim_beat(const grid *g, sim *s, const uint8_t order[SELVES])
{
    uint8_t next[SELVES];
    int ev = 0, sig = 0, was = 0;
    for (int k = 0; k < 3; k++) was |= sim_signal(g, s, k) << k;
    int bell = s->bell;
    for (int i = 0; i < s->n; i++) {
        int o = order[i], d = o >= O_GOTO ? grid_way(g, s, s->pos[i], o - O_GOTO) : o;
        next[i] = s->pos[i];
        if (s->dog_has == i) continue;
        s->what[i] = W_IDLE;
        if (!d) continue;
        int b = passage(g, s->pos[i], d);
        s->face[i] = (uint8_t)d;
        if (b < 0) { s->what[i] = o < O_GOTO ? W_BUMP : W_IDLE; continue; }
        if (!sim_open(g, s, b)) { s->what[i] = W_PUSH; continue; }
        next[i] = (uint8_t)b;
        s->what[i] = W_WALK;
        ev |= EV_STEP;
    }
    for (int i = 0; i < s->n; i++) {                    /* a biscuit breaks behind the last one to leave it */
        int a = s->pos[i], stay = 0;
        if (g->cell[a] != '~' || next[i] == a) continue;
        for (int k = 0; k < s->n; k++) stay |= next[k] == a;
        if (!stay && !sim_broken(s, a)) { s->broken[a >> 3] |= (uint8_t)(1 << (a & 7)); ev |= EV_CRACK; }
    }
    if (s->bell) s->bell--;
    for (int i = 0; i < s->n; i++) {
        if (g->cell[next[i]] == 'd' && next[i] != s->pos[i]) {  /* stepped on: it rings once */
            ev |= EV_BELL;
            s->bell = g->bell;
        }
        s->pos[i] = next[i];
    }
    ev |= dog_beat(g, s);
    for (int k = 0; k < g->goals; k++)
        for (int i = 0; i < s->n; i++)
            if (s->pos[i] == g->goal[k] && !(s->got >> k & 1) && s->dog_has != i) { s->got |= (uint8_t)(1 << k); ev |= EV_GRAB; }
    for (int k = 0; k < 3; k++) sig |= sim_signal(g, s, k) << k;
    if (sig & ~was) ev |= EV_PLATE | EV_OPEN;
    if (was & ~sig) ev |= EV_PLATE_OFF | EV_SHUT;
    if (bell && !s->bell) ev |= EV_SHUT;
    if (s->bell && !bell) ev |= EV_OPEN;
    s->beat++;
    return ev;
}

/* ---- a run ------------------------------------------------------------------------------------------------------------ */
static void go(world *w, int phase) { w->phase = phase; w->t = 0; w->sub = 0; }

/* a loop starts: every self is in the burrow, the clock waits for the live one's first step */
static void loop_start(world *w, int phase)
{
    sim_start(&w->g, &w->now, w->self + 1);
    w->prev = w->tape[0] = w->now;
    memset(w->rec[w->self], O_NONE, sizeof w->rec[w->self]);
    w->next_dir = O_NONE;
    w->target = w->early = -1;
    go(w, phase);
}

static void room_start(world *w)
{
    grid_load(&w->g, w->room, w->lap);
    w->self = 0;
    loop_start(w, PH_ENTER);
}

void world_init(world *w, int room)
{
    memset(w, 0, sizeof *w);
    w->room = room < 0 ? 0 : room % ROOMS;
    w->stock = STOCK_START - 1;
    w->loops = 1;
    room_start(w);
}

int world_beats_left(const world *w) { return w->g.beats - w->now.beat; }

/* the live self is told what to do on this beat; a target reached is forgotten */
static int live_order(world *w, const input *in)
{
    int o = w->next_dir ? w->next_dir : in->dir;
    w->next_dir = O_NONE;
    if (o) { w->target = -1; return o; }
    if (w->target >= 0 && w->now.pos[w->self] == w->target) w->target = -1;
    return w->target >= 0 ? O_GOTO + w->target : O_NONE;
}

static void won(world *w)
{
    int used = w->self + 1, par = w->g.par;
    w->last_star = used <= par;
    w->last_pts = ROOM_POINTS + (used <= par ? PAR_POINTS : used == par + 1 ? NEAR_POINTS : 0) + w->rooms_won / ROOMS * LAP_POINTS +
                  world_beats_left(w) * BEAT / SEC;
    w->last_back = par + STOCK_PAR;
    if (w->stock + w->last_back > STOCK_MAX) w->last_back = STOCK_MAX > w->stock ? STOCK_MAX - w->stock : 0;
    w->score += w->last_pts;
    w->stock += w->last_back;
    w->stars += w->last_star;
    w->rooms_won++;
    w->won_mask |= 1u << w->room;
    if (w->last_star) w->star_mask |= 1u << w->room;
    w->events |= EV_WIN;
    go(w, PH_WON);
}

static void beat(world *w, const input *in)
{
    uint8_t order[SELVES] = {0};
    int b = w->now.beat;
    w->rec[w->self][b] = (uint8_t)live_order(w, in);
    for (int i = 0; i <= w->self; i++) order[i] = w->rec[i][b];
    w->prev = w->now;
    w->events |= sim_beat(&w->g, &w->now, order);
    w->tape[w->now.beat] = w->now;
    int left = world_beats_left(w);
    if (left > 0 && left <= 3 * SEC / BEAT && left % 4 == 0) w->events |= EV_TICK;
}

/* The loop is over, the tape goes back. Called early (again): the live self stays where it is for the rest of the loop, or
 * goes on with what it was doing if it was on its way to a cell or waiting at a gate. */
static void loop_end(world *w, int fresh)
{
    int b = w->now.beat, i = w->self, last = O_NONE;
    if (b && w->now.what[i] == W_PUSH) last = w->rec[i][b - 1];
    if (w->target >= 0) last = O_GOTO + w->target;
    for (; b < w->g.beats; b++) w->rec[i][b] = (uint8_t)last;
    w->events |= fresh ? EV_FRESH : EV_LOOP;
    if (fresh) w->self = SELVES;        /* rewind_done: afresh */
    w->early = -1;
    go(w, PH_REWIND);
}

static void rewind_done(world *w)
{
    if (w->stock <= 0) {
        if (w->self >= SELVES) w->self = 0;
        sim_start(&w->g, &w->now, w->self + 1);
        w->prev = w->now;
        w->events |= EV_OVER;
        go(w, PH_LOST);
        return;
    }
    w->stock--;
    w->loops++;
    if (++w->self >= SELVES) w->self = 0;       /* six and no sandwich: the room starts afresh */
    w->events |= EV_POP;
    int early = w->early;
    loop_start(w, PH_READY);
    w->target = early;
}

void world_step(world *w, const input *in)
{
    w->events = 0;
    w->t++;
    if (w->phase != PH_LOST) w->frames++;
    if (w->phase == PH_READY || w->phase == PH_RUN) {
        if (in->press) { w->next_dir = in->press; w->target = -1; }
        if (in->target >= 0) { w->target = in->target; w->next_dir = O_NONE; }
    }
    if ((w->phase == PH_REWIND || w->phase == PH_ENTER) && w->t > EARLY_T && in->target >= 0) w->early = in->target;
    switch (w->phase) {
    case PH_ENTER:
        if (w->t >= ENTER_T) { w->target = w->early; go(w, PH_READY); }
        break;
    case PH_READY:
        if (in->fresh && w->self) {             /* the past selves go home: nothing was spent on this loop yet */
            w->self = 0;
            w->events |= EV_FRESH;
            loop_start(w, PH_READY);
            break;
        }
        if (w->t < POP_T && w->self) break;
        if (!w->next_dir && !in->dir && w->target < 0 && !in->again) break;
        go(w, PH_RUN);
        beat(w, in);
        break;
    case PH_RUN:
        if (!sim_won(&w->g, &w->now)) {         /* (a press as the last sandwich is reached changes nothing) */
            if (in->fresh) { loop_end(w, 1); break; }
            if (in->again && w->now.beat > 1) { loop_end(w, 0); break; }
        }
        if (++w->sub < BEAT) break;
        w->sub = 0;
        if (sim_won(&w->g, &w->now)) { won(w); break; }
        if (world_beats_left(w) <= 0) { loop_end(w, 0); break; }
        beat(w, in);
        break;
    case PH_REWIND:
        if (w->t >= REWIND_T) rewind_done(w);
        break;
    case PH_WON:
        if (w->t < WON_T) break;
        if (++w->room >= ROOMS) { w->room = 0; w->lap++; }
        w->events |= EV_ROOM;
        room_start(w);
        w->loops++;
        if (w->stock > 0) w->stock--;
        break;
    default:
        break;
    }
}
