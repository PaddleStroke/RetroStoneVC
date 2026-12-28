/*
 * Bunny Bedlam: the rules. Four bunnies want to stay up until dawn, the bears want them in bed. Falling stars buy pillows,
 * bricks and music boxes. A friend who is caught is carried to the cot; who reaches it wakes everybody in it.
 * One player: his own first hug ends the night. Two to four: the night is lost when everybody is in bed.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/mazeherd/LICENSE.
 */
#include "rules.h"
#include <string.h>

static int iabs(int v) { return v < 0 ? -v : v; }
static int px(int32_t v) { return (int)(v / ONE); }
static int open_cell(const mh_world *w, int c) { return c >= 0 && c < CELLS && !SOLID(w->ground[c]); }

int mh_bear_v(const mh_world *w)
{
    static const int16_t v[LEVELS] = BEAR_V;
    if (mh_solo(w) && w->t < CALM_T && CALM_V(w->night) < v[w->level < LEVELS ? w->level : LEVELS - 1]) return CALM_V(w->night);
    return v[w->level < LEVELS ? w->level : LEVELS - 1];
}

int mh_awake(const mh_world *w)
{
    int n = 0;
    for (int i = 0; i < RUNNERS; i++) n += w->bear_player != i + 1 && w->r[i].state == R_RUN;
    return n;
}

static void puff(mh_world *w, int c, int kind)
{
    w->puff[w->puff_at].c = (uint16_t)c, w->puff[w->puff_at].kind = (uint8_t)kind, w->puff[w->puff_at].t = 0;
    w->puff_at = (uint8_t)((w->puff_at + 1) % 8);
}

/* ---- the blocks ----------------------------------------------------------------------------------------------------- */
static void block_gone(mh_world *w, int c)
{
    w->block[c] = B_NONE, w->hp[c] = 0;
    w->blocks--, w->changed++;
    puff(w, c, 2);
    w->events |= EV_BREAK;
}

static void block_hurt(mh_world *w, int c, int blows)
{
    if (!w->block[c]) return;
    if (mh_blows(w, c) <= blows) { block_gone(w, c); return; }
    w->hp[c] = (uint8_t)(w->hp[c] - blows);
    w->changed++;
    puff(w, c, 1);
    w->events |= EV_BLOW;
}

/* can p build on this cell? */
static int may_build(const mh_world *w, const mh_runner *r, int c)
{
    if (!open_cell(w, c) || w->ground[c] == G_DOOR || w->block[c] || w->blocks >= BLOCK_MAX || c == mh_cell(r->x, r->y)) return 0;
    int cx = c % GW * CELL + 8, cy = c / GW * CELL + 8;
    for (int i = 0; i < w->bears; i++) {
        const mh_bear *b = &w->b[i];
        if (b->mode == M_HOME) continue;
        for (int k = 0; k < 2; k++) {                   /* not under a bear, nor where it is about to step */
            int ax = k ? b->bx : b->ax, ay = k ? b->by : b->ay;
            if (iabs(ax * CELL + CELL - cx) < 16 && iabs(ay * CELL + CELL - cy) < 16) return 0;
        }
    }
    return 1;
}

/* who runs, or has only just stopped, drops it behind; who stands puts it down in front. A thumb is not that exact: if a cell
   beside that one, or one step further back, shuts a gap, the block goes there */
int mh_build_cell(const mh_world *w, int p)
{
    const mh_runner *r = &w->r[p];
    int back = r->moving || (r->human && r->ran), d = r->moving ? -14 : !r->human ? 14 : r->ran ? -CELL : CELL;     /* (nobody's bunny taps no button) */
    int c = mh_cell(r->x + mh_dx[r->dir] * d * ONE, r->y + mh_dy[r->dir] * d * ONE), side = r->dir & 1 ? 1 : GW;
    if (r->state != R_RUN) return -1;
    if (SNAP >= 0 && (r->human || w->think[p] != THINK_FRIEND) && !(may_build(w, r, c) && mh_shuts(w, c)))
        for (int k = 0; k <= SNAP * back; k++) {
            int o = c - k * (mh_dy[r->dir] * GW + mh_dx[r->dir]);
            if (!open_cell(w, o)) break;                /* (never through a hedge) */
            for (int s = 0; s < 3; s++) {
                int n = o + (s == 1 ? side : s == 2 ? -side : 0);
                if (may_build(w, r, n) && mh_shuts(w, n)) return n;
            }
        }
    return may_build(w, r, c) ? c : -1;
}

int mh_gap_now(const mh_world *w, int p)
{
    int c = w->r[p].human && w->r[p].stars >= PILLOW_COST && w->phase == P_PLAY ? mh_build_cell(w, p) : -1;
    return c >= 0 && mh_shuts(w, c) ? c : -1;
}

static void mode(mh_bear *b, int m) { b->mode = (uint8_t)m; b->t = 0; }
static int way(const mh_world *w, const mh_bear *b, int which);

int mh_trail(const mh_world *w, const mh_bear *b, uint16_t *to, int most)
{
    mh_bear g = *b;
    int n = 0, dir, a;
    g.ax = g.bx, g.ay = g.by;
    while (n < most && (dir = way(w, &g, F_HUNT)) != 0) {
        g.dir = (uint8_t)dir, g.ax = (uint8_t)(g.ax + mh_dx[dir]), g.ay = (uint8_t)(g.ay + mh_dy[dir]);
        a = g.ay * GW + g.ax;
        to[n++] = (uint16_t)a;
        if ((a = mh_enter_block(w, a, dir)) >= 0 && mh_plugs(w, a)) break;
    }
    return n;
}

/* does this bear's way lead over cell c? */
static int over(const mh_world *w, const mh_bear *b, int c)
{
    uint16_t to[TRAIL];
    for (int i = mh_trail(w, b, to, TRAIL) - 1; i >= 0; i--) if (c == to[i] || c == to[i] + 1 || c == to[i] + GW || c == to[i] + GW + 1) return 1;
    return 0;
}

/* the bears have searched since: who goes another way now has been fooled */
static void fooled(mh_world *w)
{
    for (int i = 0; i < w->bears; i++) {
        mh_bear *b = &w->b[i];
        if (!b->shut || (int16_t)(w->hunts - b->shut_at) < 0) continue;
        int c = b->shut - 1;
        b->shut = 0;
        if ((b->mode != M_WALK && b->mode != M_HIT) || !w->block[c] || over(w, b, c)) continue;
        if (b->mode == M_HIT) mode(b, M_HUH);           /* (it had begun to knock) */
        else b->huh = 1;
        w->r[b->shut_by].glad = HUH_T;
        puff(w, c, 5);
        w->events |= EV_FOOLED;
    }
}

static void build(mh_world *w, int p, int act)
{
    static const uint8_t cost[4] = {0, PILLOW_COST, BRICK_COST, MUSIC_COST}, hp[4] = {0, PILLOW_HP, BRICK_HP, MUSIC_HP};
    mh_runner *r = &w->r[p];
    int kind = act & ACT_MUSIC ? B_MUSIC : act & ACT_BRICK ? B_BRICK : act & ACT_PILLOW ? B_PILLOW : 0, held = 0, c;
    if (!kind) held = kind = act & ACT_BRICK_HELD ? B_BRICK : act & ACT_PILLOW_HELD ? B_PILLOW : 0;
    if (!kind) { r->trail = FAR; return; }
    c = mh_build_cell(w, p);
    if (held && (c < 0 || c == r->trail || !r->moving || r->stars < cost[kind])) return;
    if (c < 0 || r->stars < cost[kind]) {
        r->made = 1, r->made_t = 0;
        w->events |= EV_POOR;
        return;
    }
    r->stars = (int16_t)(r->stars - cost[kind]);
    r->made = 2, r->made_t = 0, r->trail = (uint16_t)c;
    int before = 0, on = 0;
    static const int8_t near[8] = {-1, 1, -2, 2, -GW, GW, -2 * GW, 2 * GW};
    for (int i = 0; i < w->bears; i++) on |= (w->b[i].mode == M_WALK && !w->b[i].human && over(w, &w->b[i], c)) << i;
    for (int k = 0; k < 8; k++) before |= (c + near[k] >= 0 && c + near[k] < CELLS && mh_plugs(w, c + near[k])) << k;
    w->block[c] = (uint8_t)kind, w->hp[c] = hp[kind];
    w->blocks++, w->changed++;
    if (mh_plugs(w, c)) {                               /* it holds; and what it joins may hold now, too */
        puff(w, c, 4);
        for (int k = 0; k < 8; k++) if (!(before >> k & 1) && c + near[k] >= 0 && c + near[k] < CELLS && w->block[c + near[k]] && mh_plugs(w, c + near[k])) puff(w, c + near[k], 4);
        for (int i = 0; i < w->bears; i++) if (on >> i & 1) w->b[i].shut = (uint16_t)(c + 1), w->b[i].shut_by = (uint8_t)p, w->b[i].shut_at = (uint16_t)(w->hunts + 2);
        w->events |= EV_HOLD;
    }
    w->events |= kind == B_PILLOW ? EV_PILLOW : kind == B_BRICK ? EV_BRICK : EV_MUSIC;
}

/* ---- the bunnies ----------------------------------------------------------------------------------------------------- */
/* friends don't run inside each other: who comes second (or is not the player) is slower, or steps aside */
int mh_inside(const mh_world *w, int p)
{
    const mh_runner *r = &w->r[p];
    if (r->human) return 0;
    for (int i = 0; i < RUNNERS; i++) {
        const mh_runner *o = &w->r[i];
        if (i != p && (i < p || o->human) && o->state == R_RUN && w->bear_player != i + 1 && iabs(px(o->x - r->x)) < 11 && iabs(px(o->y - r->y)) < 11) return o->moving && o->dir == r->dir ? 1 : 2;
    }
    return 0;
}

static int free_at(const mh_world *w, int32_t x, int32_t y)
{
    for (int k = 0; k < 4; k++)
        if (!open_cell(w, mh_cell(x + (k & 1 ? BODY : -BODY) * ONE, y + (k & 2 ? BODY : -BODY) * ONE))) return 0;
    return 1;
}

int mh_near_cot(const mh_runner *r)
{
    int x = px(r->x), y = px(r->y), x0 = COT_X * CELL, y0 = COT_Y * CELL, x1 = x0 + COT_W * CELL, y1 = y0 + COT_H * CELL;
    int dx = x < x0 ? x0 - x : x > x1 ? x - x1 : 0, dy = y < y0 ? y0 - y : y > y1 ? y - y1 : 0;
    return dx * dx + dy * dy <= FREE_R * FREE_R;
}

static void runner_walk(mh_world *w, mh_runner *r, const mh_input *in)
{
    int dx = in->dx < 0 ? -1 : in->dx > 0, dy = in->dy < 0 ? -1 : in->dy > 0;
    int v = w->block[mh_cell(r->x, r->y)] ? CLIMB_V : RUN_V;
    if (mh_inside(w, (int)(r - w->r)) == 1) v = v * CLOSE_V / 256;
    r->moving = 0;
    if (r->ran) r->ran--;
    if (!dx && !dy) return;
    /* on a diagonal it goes on looking where it looked */
    if (!(dx && dy) || !((r->dir == 2 && dx > 0) || (r->dir == 4 && dx < 0) || (r->dir == 1 && dy < 0) || (r->dir == 3 && dy > 0)))
        r->dir = (uint8_t)(dx ? (dx > 0 ? 2 : 4) : dy > 0 ? 3 : 1);
    if (dx && dy) v = v * 181 / 256;
    int32_t nx = r->x + dx * v, ny = r->y + dy * v, ox = r->x, oy = r->y;
    if (dx && free_at(w, nx, r->y)) r->x = nx;
    else if (dx && !dy)                                 /* a corner: it slides round */
        for (int s = -1; s <= 1; s += 2) if (free_at(w, nx, r->y + s * 7 * ONE) && free_at(w, r->x, r->y + s * v)) { r->y += s * v; break; }
    if (dy && free_at(w, r->x, ny)) r->y = ny;
    else if (dy && !dx)
        for (int s = -1; s <= 1; s += 2) if (free_at(w, r->x + s * 7 * ONE, ny) && free_at(w, r->x + s * v, r->y)) { r->x += s * v; break; }
    r->moving = r->x != ox || r->y != oy;
    if (r->moving) r->walk++, r->ran = BEHIND_T;
}

static void wake(mh_runner *r, int i)
{
    static const int8_t at[4][2] = {{-1, -1}, {COT_W, -1}, {-1, COT_H}, {COT_W, COT_H}};
    r->state = R_RUN, r->t = 0, r->fresh = FRESH_T, r->dir = 3, r->wriggle = 0;
    r->x = ((COT_X + at[i][0]) * CELL + 8) * ONE, r->y = ((COT_Y + at[i][1]) * CELL + 8) * ONE;
}

static void wake_all(mh_world *w, int by)
{
    for (int i = 0; i < RUNNERS; i++) {
        mh_runner *r = &w->r[i];
        if (r->state != R_BED || w->bear_player == i + 1) continue;
        wake(r, i);
        r->glad = HUH_T;
        w->r[by].score += FREE_POINTS, w->r[by].freed++;
    }
    w->r[by].glad = HUH_T;                              /* everybody hops, the cot sparkles */
    puff(w, (COT_Y + 1) * GW + COT_X, 5), puff(w, (COT_Y + 1) * GW + COT_X + COT_W - 1, 5);
    w->events |= EV_FREED;
}

static void runner_step(mh_world *w, int p, const mh_input *in)
{
    mh_runner *r = &w->r[p];
    int asleep = 0;
    r->t++, r->made_t++;
    if (r->state == R_BED && (r->human ? (in->act & (ACT_PILLOW | ACT_BRICK | ACT_MUSIC)) != 0 : w->think[p] != THINK_FRIEND && r->t % 15 == 0) && ++r->wriggle >= WRIGGLE) {
        wake(r, p);
        w->events |= EV_FREED;
        return;                                         /* (this press was the last wriggle, not a pillow) */
    }
    if (r->state != R_RUN) return;
    if (r->fresh) r->fresh--;
    if (r->glad) r->glad--;
    runner_walk(w, r, in);
    build(w, p, in->act);
    for (int i = 0; i < STARS; i++) {
        mh_star *s = &w->star[i];
        if (!s->kind || s->t < -6 || iabs(px(r->x) - s->x * CELL - 8) > 13 || iabs(px(r->y) - s->y * CELL - 8) > 13) continue;
        int n = s->kind == 2 ? BIG_WORTH : 1;
        r->stars = (int16_t)(r->stars + n > 99 ? 99 : r->stars + n), r->picked = (int16_t)(r->picked + n), r->score += n;
        w->events |= s->kind == 2 ? EV_BIG : EV_STAR;
        s->kind = 0;
    }
    for (int i = 0; i < RUNNERS; i++) asleep += w->r[i].state == R_BED && w->bear_player != i + 1;
    if (asleep && mh_near_cot(r)) {
        if (++r->free_t >= FREE_T) wake_all(w, p), r->free_t = 0;
    } else if (r->free_t) r->free_t--;
}

/* ---- the bears ------------------------------------------------------------------------------------------------------- */
static mh_runner *nearest(mh_world *w, const mh_bear *b, int *far)
{
    mh_runner *best = NULL;
    int bd = 1 << 30;
    for (int i = 0; i < RUNNERS; i++) {
        mh_runner *r = &w->r[i];
        int dx = px(r->x - b->x), dy = px(r->y - b->y), d = dx * dx + dy * dy;
        if (r->state != R_RUN || w->bear_player == i + 1 || r->fresh) continue;
        if (d < bd) bd = d, best = r;
    }
    if (far) *far = bd;
    return best;
}


/* the next anchor: down the field, straight on if that is as good; 0: nowhere better */
static int way(const mh_world *w, const mh_bear *b, int which)
{
    int a = b->ay * GW + b->ax, best = 0, bd = w->field[which][a];
    for (int k = 0; k < 4; k++) {
        int dir = (b->dir - 1 + k) % 4 + 1, n = a + mh_dy[dir] * GW + mh_dx[dir], d, c;
        if (n < 0 || n >= CELLS || !w->fit[n]) continue;
        d = w->field[which][n];
        c = mh_enter_block(w, n, dir);
        if (d != FAR && c >= 0) d += mh_blows(w, c) * BLOW_COST;
        if (d < bd) bd = d, best = dir;
    }
    if (!best && bd && bd != FAR)                       /* shut in on every side: through the wall the field came by */
        for (int dir = 1; dir <= 4; dir++) {
            int n = a + mh_dy[dir] * GW + mh_dx[dir];
            if (n >= 0 && n < CELLS && w->fit[n] && w->field[which][n] < bd) bd = w->field[which][n], best = dir;
        }
    return best;
}

/* it stands on an anchor and wants to the next one in direction dir: it goes, or strikes what is in the way */
static void step_to(mh_world *w, mh_bear *b, int dir)
{
    int n = (b->ay + mh_dy[dir]) * GW + b->ax + mh_dx[dir], c;
    b->dir = (uint8_t)dir;
    if (n < 0 || n >= CELLS || !w->fit[n]) return;
    c = mh_enter_block(w, n, dir);
    if (c >= 0) { b->hit = (uint16_t)c; mode(b, M_HIT); return; }
    b->bx = (uint8_t)(n % GW), b->by = (uint8_t)(n / GW);
}

static int in_step(const mh_bear *b) { return b->ax != b->bx || b->ay != b->by; }

/* on towards b; 1: it is there */
static int move(mh_bear *b, int v)
{
    b->step = (int16_t)(b->step + v);
    b->walk++;
    if (b->step >= CELL * ONE) {
        b->ax = b->bx, b->ay = b->by, b->step = (int16_t)(b->step - CELL * ONE);
        b->x = (b->ax + 1) * CELL * ONE, b->y = (b->ay + 1) * CELL * ONE;
        return 1;
    }
    b->x = (b->ax + 1) * CELL * ONE + (b->bx - b->ax) * b->step;
    b->y = (b->ay + 1) * CELL * ONE + (b->by - b->ay) * b->step;
    return 0;
}

static int side_of(int dx, int dy, int second)
{
    int across = (iabs(dx) > iabs(dy)) != second;
    return across ? (dx > 0 ? 2 : 4) : dy > 0 ? 3 : 1;
}

/* a bunny straight ahead and nothing between: it will charge */
static int sees(const mh_world *w, const mh_bear *b, const mh_runner *r)
{
    int dx = px(r->x - b->x), dy = px(r->y - b->y), across = iabs(dx) > iabs(dy), far = across ? iabs(dx) : iabs(dy);
    int dir = side_of(dx, dy, 0), a = b->ay * GW + b->ax;
    if ((across ? iabs(dy) : iabs(dx)) > 13 || far < CHARGE_MIN || far > CHARGE_MAX) return 0;
    for (int k = 0; k < far / CELL; k++) {
        a += mh_dy[dir] * GW + mh_dx[dir];
        int c = a >= 0 && a < CELLS && w->fit[a] ? mh_enter_block(w, a, dir) : 0;
        if (!c || (c > 0 && mh_plugs(w, c))) return 0;
    }
    return dir;
}

static void drop_bunny(mh_world *w, mh_bear *b)
{
    if (!b->has) return;
    mh_runner *r = &w->r[b->has - 1];
    r->state = R_RUN, r->t = 0, r->fresh = FRESH_T, r->bear = 0;
    r->x = b->x, r->y = b->y + 10 * ONE;
    b->has = 0;
    w->events |= EV_FREED;
}

static void catch_one(mh_world *w, mh_bear *b)
{
    int far;
    mh_runner *r = nearest(w, b, &far);
    if (!r || far > CATCH_R * CATCH_R) return;
    r->state = R_CAUGHT, r->t = 0, r->bear = (uint8_t)(b - w->b + 1), r->caught++, r->free_t = 0, r->moving = 0, r->ran = 0;
    b->has = (uint8_t)(r - w->r + 1), b->huh = 0;
    b->score += CATCH_POINTS;
    w->catches++;
    mode(b, M_HUG);
    w->events |= EV_CAUGHT;
}

static int open_way(const mh_world *w, const mh_bear *b, int dir)
{
    int n = (b->ay + mh_dy[dir]) * GW + b->ax + mh_dx[dir];
    return dir && n >= 0 && n < CELLS && w->fit[n] && mh_enter_block(w, n, dir) < 0;
}

/* a player's bear: it walks where the stick says, any button charges */
static void bear_played(mh_world *w, mh_bear *b, int v, const mh_input *in)
{
    if (in_step(b) && !move(b, v + 20)) return;
    int a = in->dx ? (in->dx > 0 ? 2 : 4) : 0, c = in->dy ? (in->dy > 0 ? 3 : 1) : 0, dir = a ? a : c;
    if (a && c && (!open_way(w, b, a) || (b->dir == a && open_way(w, b, c)))) dir = c;
    if ((in->act & (ACT_PILLOW | ACT_BRICK | ACT_MUSIC)) && !b->wait) {
        if (dir) b->dir = (uint8_t)dir;
        mode(b, M_WIND);
        b->t = WIND_T / 3;
        w->events |= EV_WIND;
    } else if (dir) step_to(w, b, dir);
}

static void bear_hunts(mh_world *w, mh_bear *b, int v)
{
    mh_runner *r = nearest(w, b, NULL);
    int dir;
    if (in_step(b) && !move(b, v)) return;
    if (b->huh) { b->huh = 0; mode(b, M_HUH); return; }
    if (r && !b->wait && !(mh_solo(w) && w->t < CALM_T) && (dir = sees(w, b, r)) != 0) {
        b->dir = (uint8_t)dir;
        mode(b, M_WIND);
        w->events |= EV_WIND;
        return;
    }
    dir = way(w, b, F_HUNT);
    if (!dir && r) {                                    /* where the bunny was: straight on to where it is */
        int dx = px(r->x - b->x), dy = px(r->y - b->y);
        if (iabs(dx) > 7 || iabs(dy) > 7) dir = open_way(w, b, side_of(dx, dy, 0)) ? side_of(dx, dy, 0) : side_of(dx, dy, 1);
    }
    if (dir) step_to(w, b, dir);
}

static void bear_charges(mh_world *w, mh_bear *b)
{
    if (in_step(b) && !move(b, CHARGE_V)) return;
    int n = (b->ay + mh_dy[b->dir]) * GW + b->ax + mh_dx[b->dir], fits = n >= 0 && n < CELLS && w->fit[n], c = fits ? mh_enter_block(w, n, b->dir) : -1;
    for (; c >= 0 && !mh_plugs(w, c); c = mh_enter_block(w, n, b->dir)) block_gone(w, c);    /* a loose one just flies */
    if (c >= 0) {                                       /* into one that holds: that hurts both */
        block_hurt(w, c, CRASH_HP);
        for (int k = 0; k < 2; k++) {
            int o = b->dir == 1 || b->dir == 3 ? c + 1 : c + GW;
            if (!k && mh_enter_block(w, n, b->dir) == c && o < CELLS && !w->block[c]) block_hurt(w, o, CRASH_HP);
        }
        b->step = 0;
        mode(b, M_DIZZY);
        w->events |= EV_CRASH;
    } else if (!fits || !b->left--) {
        b->step = 0;
        mode(b, M_PANT);
    } else b->bx = (uint8_t)(n % GW), b->by = (uint8_t)(n / GW);
}

static void bear_step(mh_world *w, mh_bear *b, const mh_input *in)
{
    int v = mh_bear_v(w), dir;
    b->t++;
    if (b->wait) b->wait--;
    if (b->idle) b->idle--;
    switch (b->mode) {
    case M_HOME: return;
    case M_WALK:
        if (b->human) bear_played(w, b, v, in);
        else bear_hunts(w, b, v);
        break;
    case M_HIT:
        if (w->block[b->hit] && !mh_plugs(w, b->hit) && b->t < HIT_T * 2 / 3 - KICK_T) b->t = HIT_T * 2 / 3 - KICK_T;     /* a loose one: a kick */
        if (b->t % HIT_T == HIT_T * 2 / 3) block_hurt(w, b->hit, 1);
        /* open; or there is a better way by now */
        if (!w->block[b->hit] ? b->t % HIT_T >= HIT_T * 2 / 3 + KICK_T : b->t % HIT_T == HIT_T - 1 && (!w->block[b->hit] || b->human || way(w, b, b->has ? F_HOME : F_HUNT) != b->dir)) mode(b, b->has ? M_CARRY : M_WALK);
        break;
    case M_WIND:
        if (b->t >= (mh_solo(w) ? WIND_SOLO(w->level) : WIND_T)) { mode(b, M_CHARGE); b->left = CHARGE_CELLS; b->wait = (int16_t)(CHARGE_WAIT - 20 * w->level); }
        break;
    case M_CHARGE: bear_charges(w, b); break;
    case M_HUH: if (b->t >= HUH_T) mode(b, M_WALK); break;
    case M_PANT: if (b->t >= PANT_T) mode(b, M_WALK); break;
    case M_DIZZY: if (b->t >= DIZZY_T) mode(b, M_WALK); break;
    case M_DOZE: if (b->t >= MUSIC_T - MUSIC_LESS * w->level) mode(b, M_WALK); break;
    case M_HUG: if (b->t >= HUG_T) mode(b, M_CARRY); break;
    case M_CARRY:
        if (in_step(b) && !move(b, v)) break;
        if (w->field[F_HOME][b->ay * GW + b->ax] == 0) { mode(b, M_TUCK); break; }
        if ((dir = way(w, b, F_HOME)) != 0) step_to(w, b, dir);
        break;
    case M_TUCK:
        if (b->t == TUCK_T && b->has) {
            mh_runner *r = &w->r[b->has - 1];
            r->state = R_BED, r->t = 0, r->bear = 0, r->wriggle = 0;
            r->x = (COT_X * CELL + 8 + (b->has - 1) * CELL) * ONE, r->y = (COT_Y * CELL + 24) * ONE;
            b->has = 0;
            w->events |= EV_BED;
        }
        if (b->t >= TUCK_T + 30) mode(b, M_WALK);
        break;
    }
    if (b->mode == M_WALK || b->mode == M_CHARGE) catch_one(w, b);
    if (b->has) w->r[b->has - 1].x = b->x, w->r[b->has - 1].y = b->y;
    if ((b->mode == M_WALK || b->mode == M_CARRY) && b->walk % 24 == 1) w->events |= EV_STEP;
}

/* a music box plays when a bear comes near: every bear round it dozes off, and lets go of whom it carries */
static int from_box(const mh_bear *b, int c)
{
    int dx = c % GW * CELL + 8 - px(b->x), dy = c / GW * CELL + 8 - px(b->y);
    return dx * dx + dy * dy;
}

static void music_step(mh_world *w)
{
    for (int i = 0; i < w->bears; i++) {
        const mh_bear *b = &w->b[i];
        int box = -1;
        if (b->mode == M_HOME || b->mode == M_DOZE || b->idle) continue;
        for (int y = b->ay - 4; y <= b->ay + 5 && box < 0; y++)
            for (int x = b->ax - 4; x <= b->ax + 5; x++)
                if (x >= 0 && y >= 0 && x < GW && y < GH && w->block[y * GW + x] == B_MUSIC && from_box(b, y * GW + x) <= MUSIC_R * MUSIC_R) { box = y * GW + x; break; }
        if (box < 0) continue;
        puff(w, box, 3);
        for (int k = 0; k < w->bears; k++) {
            mh_bear *o = &w->b[k];
            if (o->mode == M_HOME || o->mode == M_DOZE || o->idle || from_box(o, box) > (MUSIC_R + 24) * (MUSIC_R + 24)) continue;
            if (o->step > CELL * ONE / 2) o->ax = o->bx, o->ay = o->by;
            o->bx = o->ax, o->by = o->ay, o->step = 0;
            o->x = (o->ax + 1) * CELL * ONE, o->y = (o->ay + 1) * CELL * ONE;
            drop_bunny(w, o);
            mode(o, M_DOZE);
            o->idle = MUSIC_WAIT;
        }
        w->events |= EV_DOZE;
        w->changed++;
        if (w->hp[box] > 1) w->hp[box]--;
        else block_gone(w, box);
    }
}

/* ---- the stars --------------------------------------------------------------------------------------------------------- */
static int star_at(mh_world *w, int x, int y, int kind, int t)
{
    int at = -1;
    if (x < 1 || y < 1 || x >= GW - 1 || y >= GH - 1 || SOLID(w->ground[y * GW + x]) || w->block[y * GW + x]) return 0;
    for (int i = 0; i < STARS; i++) {
        if (w->star[i].kind && w->star[i].x == x && w->star[i].y == y) return 0;
        if (!w->star[i].kind) at = i;
    }
    if (at < 0) return 0;
    w->star[at] = (mh_star){(uint8_t)x, (uint8_t)y, (uint8_t)kind, (int16_t)t};
    return 1;
}

static void sky_step(mh_world *w)
{
    for (int i = 0; i < STARS; i++) if (w->star[i].kind && w->star[i].t < 30000) w->star[i].t++;
    if (--w->shower <= 0) {
        int x = 2 + mh_dice(&w->rng, GW - 4), y = 2 + mh_dice(&w->rng, GH - 4), n = 3 + mh_dice(&w->rng, 3);
        for (int i = 0; i < 12 && n; i++) {
            int dy = mh_dice(&w->rng, 5) - 2, dx = mh_dice(&w->rng, 7) - 3;   /* one draw a statement: the same stars on every machine */
            n -= star_at(w, x + dx, y + dy, 1, -STAR_FALL - i * 5);
        }
        w->shower = SHOWER_T;
        w->events |= EV_FALL;
    }
    if (--w->big <= 0) {
        for (int k = 0; k < 8; k++) {
            int y = 4 + mh_dice(&w->rng, GH - 8), x = 4 + mh_dice(&w->rng, GW - 8);
            if (star_at(w, x, y, 2, -STAR_FALL)) break;
        }
        w->big = BIG_T;
    }
}

/* ---- the night --------------------------------------------------------------------------------------------------------- */
void mh_world_init(mh_world *w, uint32_t seed, int night, int players, int bear_player)
{
    memset(w, 0, sizeof *w);
    w->rng = seed * 2654435761u ^ 0x9e3779b9u;
    if (!w->rng) w->rng = 1;
    w->night = (uint8_t)night, w->players = (uint8_t)players, w->bear_player = (uint8_t)bear_player;
    w->bears = (uint8_t)(NIGHT_BEARS + night > BEARS ? BEARS : NIGHT_BEARS + night);
    w->level = (uint8_t)night;
    for (int c = 0; c < CELLS; c++) {                   /* every other night the garden is mirrored */
        int x = c % GW, y = c / GW;
        char k = mh_garden[y][night & 1 ? GW - 1 - x : x];
        w->ground[c] = k == '#' ? G_HEDGE : k == ',' ? G_PATH : k == '~' ? G_POND : k == 'h' ? G_HOUSE : k == 'C' ? G_COT : k == 'D' ? G_DOOR : G_GRASS;
        if (k >= 'a' && k <= 'd') w->r[k - 'a'].x = (x * CELL + 8) * ONE, w->r[k - 'a'].y = (y * CELL + 8) * ONE;
    }
    for (int i = 0; i < RUNNERS; i++) {
        mh_runner *r = &w->r[i];
        r->human = i < players && bear_player != i + 1, r->dir = 1, r->trail = FAR;
        if (bear_player == i + 1) r->state = R_BED;
        w->think[i] = THINK_FRIEND;
        w->brain[i].rng = seed * 7919u + (uint32_t)i * 104729u + 1;
        w->brain[i].back = w->brain[i].cell = FAR;
    }
    for (int i = 0; i < BEARS; i++) {
        mh_bear *b = &w->b[i];
        b->ax = b->bx = DOOR_X, b->ay = b->by = DOOR_Y, b->dir = 3;
        b->x = (DOOR_X + 1) * CELL * ONE, b->y = (DOOR_Y + 1) * CELL * ONE;
        b->human = i == 0 && bear_player;
        b->wait = 120;
    }
    mh_field_init(w);
    for (int k = 0; k < 5; k++) star_at(w, w->r[0].x / (CELL * ONE) + (k + 1) / 2 * (k & 1 ? 1 : -1), 27 - k / 2, 1, 0);     /* the first ones: before its nose */
    for (int k = 0; k < 14; k++) {
        int y = 6 + mh_dice(&w->rng, GH - 8), x = 2 + mh_dice(&w->rng, GW - 4);
        star_at(w, x, y, 1, 0);
    }
    w->shower = SHOWER_T, w->big = 20 * SEC;
    w->awake = (uint8_t)mh_awake(w);
}

void mh_world_step(mh_world *w, const mh_input in[RUNNERS])
{
    static const int16_t many[BEARS] = WAKE_T, one[BEARS] = WAKE_SOLO;
    const int16_t *come = mh_solo(w) ? one : many;
    w->events = 0;
    for (int i = 0; i < 8; i++) w->puff[i].t++;
    if (w->phase != P_PLAY) {
        if (++w->over_t < HIT_STOP && w->phase == P_LOST && mh_solo(w)) return;     /* that was it: everything stands still */
        for (int i = 0; i < RUNNERS; i++) w->r[i].t++;
        for (int i = 0; i < BEARS; i++) w->b[i].t++;
        return;
    }
    w->t++;
    for (int i = 0; i < w->bears && !w->quiet; i++)
        if (w->b[i].mode == M_HOME && w->t >= come[i] - w->night * (mh_solo(w) ? 4 : 8) * SEC * (i > 0)) {
            mode(&w->b[i], M_PANT);
            w->events |= EV_WAKE;
        }
    int level = w->night + w->t / LEVEL_T;
    if (level >= LEVELS) level = LEVELS - 1;
    if (level > w->level) w->level = (uint8_t)level, w->events |= EV_LEVEL;
    mh_field_step(w, FIELD_STEPS);
    fooled(w);
    sky_step(w);
    for (int i = 0; i < RUNNERS; i++) {
        mh_input own = {0, 0, 0};
        if (w->bear_player == i + 1) continue;
        if (!w->r[i].human) mh_think(w, i, &own);
        runner_step(w, i, w->r[i].human ? &in[i] : &own);
    }
    for (int i = 0; i < w->bears; i++) bear_step(w, &w->b[i], &in[w->bear_player ? w->bear_player - 1 : 0]);
    music_step(w);
    if (w->t % (NIGHT_T(w->night) / HOURS) == 0) {
        w->hour++;
        w->events |= EV_HOUR;
        for (int i = 0; i < RUNNERS; i++) if (w->r[i].state == R_RUN) w->r[i].score += HOUR_POINTS;
    }
    w->awake = (uint8_t)mh_awake(w);
    if (mh_solo(w) ? w->r[0].state != R_RUN : !w->awake) {
        w->phase = P_LOST;
        w->events |= EV_LOST;
        w->b[0].score += w->bear_player ? BEAR_WINS : 0;
    } else if (w->t >= NIGHT_T(w->night)) {
        w->phase = P_DAWN;
        w->events |= EV_DAWN;
        for (int i = 0; i < RUNNERS; i++) w->r[i].score += DAWN_POINTS * (w->night + 1) + AWAKE_POINTS * w->awake;
        for (int i = 0; i < w->bears; i++)              /* now it is the bears who sleep, and everybody else is up */
            if (w->b[i].mode != M_HOME) {
                drop_bunny(w, &w->b[i]);
                mode(&w->b[i], M_DOZE);
            }
        for (int i = 0; i < RUNNERS; i++) if (w->r[i].state == R_BED && w->bear_player != i + 1) wake(&w->r[i], i);
    }
}
