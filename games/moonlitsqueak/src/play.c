/*
 * Moonlit Squeak: the rules (no drawing, no sound). The bat flies on by itself; the player steers it up and down and chooses
 * when to squeak. A squeak's ring shows what it touches, for a while. Its first half, the gold one, is loud: owls wake, loose
 * stones fall, golden moths flee, crystals sing and shine. And the longer the silence, the fuller the moon: the more a moth
 * is worth. So look, but not now.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/moonlitsqueak/LICENSE.
 */
#include "game.h"
#include <string.h>

static int clampi(int v, int a, int b) { return v < a ? a : v > b ? b : v; }

int isqrt32(int v)
{
    int r = 0, b = 1 << 14;
    if (v <= 0) return 0;
    while (b * b > v) b >>= 1;
    for (; b; b >>= 1) if ((r + b) * (r + b) <= v) r += b;
    return r;
}

int table_at(const int16_t (*tab)[2], int n, int t)
{
    for (int i = 1; i < n; i++) {
        int a = tab[i - 1][0] * SEC, b = tab[i][0] * SEC;
        if (t < b) return tab[i - 1][1] + (tab[i][1] - tab[i - 1][1]) * (t - a) / (b - a);
    }
    return tab[n - 1][1];
}

int world_speed(const world *w)
{
    static const int16_t tab[][2] = SPEED_TABLE;
    int v = table_at(tab, (int)(sizeof tab / sizeof tab[0]), w->t);
    if (w->over_t) v = w->over_t < 40 ? v * (40 - w->over_t) / 40 : 0;
    return v;
}

int world_light_time(const world *w)
{
    static const int16_t tab[][2] = LIGHT_TABLE;
    return table_at(tab, (int)(sizeof tab / sizeof tab[0]), w->t);
}

int world_moon(const world *w)
{
    int m = 1 + (int)(w->quiet / (MOON_STEP * Q8));
    return m > MOON_MAX ? MOON_MAX : m;
}

int cave_roof(const world *w, int32_t x) { return w->roof[x & (RINGW - 1)]; }
int cave_floor(const world *w, int32_t x) { return w->floor[x & (RINGW - 1)]; }

int world_light(const world *w, int32_t x, int y)
{
    int c = (int)(x >> 3) & (LCOLS - 1), r = (y >> 3) - LROW0;
    if (r < 0) r = 0;
    if (r >= LROWS) r = LROWS - 1;
    if (w->over_t > 12) return L_FULL;                  /* the end: so that was the cave */
    int left = (int)((int32_t)w->light[c][r] - w->t);
    for (int i = 0; i < HALLS; i++) {
        int32_t dx = (x | 7) - w->hall_x[i];
        int dy = (y | 7) - 128;
        if (!w->hall_x[i] || dx > 260 || dx < -260) continue;
        int d = (int)(dx * dx / 4) + dy * dy;           /* twice as wide as high, a soft edge */
        if (d < 112 * 112) return L_MOON;
        if (d < 118 * 118 && left < 40) return L_MID;
        if (d < 124 * 124 && left < 14) return L_LOW;
    }
    int all = world_light_time(w), fx = (int)(x | 7) - 4 - (int)(w->cam / Q8 + BAT_X + FEEL_X), fy = (y | 7) - 4 - (int)(w->y / Q8);
    if (left <= all / 3 && fx * fx + fy * fy < FEEL_R * FEEL_R) return L_MID;   /* what the bat feels round it */
    if (left <= 0) return L_DARK;
    if (left > all - 7) return L_FLASH;
    return left > all / 3 ? L_FULL : left > all / 7 ? L_MID : L_LOW;
}

int world_glint(const world *w, const obj *o)
{
    int dx = (int)(o->x / Q8 - w->cam / Q8) - BAT_X;
    return o->kind == O_SPIKE && !w->over_t && dx > -GLINT_X && dx < GLINT_X + GLINT_T * world_speed(w) / Q8;
}

static void light_disc(world *w, int32_t cx, int cy, int r0, int r1, int until)
{
    int32_t c0 = (cx - r1) >> 3, c1 = (cx + r1) >> 3;
    for (int r = 0; r < LROWS; r++) {
        int dy = (r + LROW0) * 8 + 4 - cy, q = r1 * r1 - dy * dy;
        if (q <= 0) continue;
        for (int32_t c = c0; c <= c1; c++) {
            int dx = (int)(c * 8 + 4 - cx), d = dx * dx + dy * dy;
            uint32_t *l = &w->light[c & (LCOLS - 1)][r];
            if (d <= r1 * r1 && d >= r0 * r0 && (int)*l < until) *l = (uint32_t)until;
        }
    }
}

static void add_pop(world *w, int32_t x, int y, int n)
{
    int k = 0;
    for (int i = 1; i < POPS; i++) if (w->pops[i].t > w->pops[k].t) k = i;
    w->pops[k] = (pop){x, (int16_t)y, (int16_t)n, 0};
}

static void gain(world *w, int n, int32_t x, int y)
{
    w->score += n;
    w->ate = n;
    add_pop(w, x, y, n);
}

/* the knock that ends the run; o: what did it stays there to be seen */
static void knock(world *w, int by, obj *o)
{
    if (w->safe || w->over_t) return;
    int32_t bx = w->cam / Q8 + BAT_X;
    w->knocks[by]++;
    w->stop = STOP_T;
    if (o && by == 1) o->state = S_DONE, o->t = 0;
    light_disc(w, bx, (int)(w->y / Q8), 0, BUMP_R, w->t + 70);
    w->events |= EV_KNOCK | EV_OVER;
    w->over_t = 1;
    w->vy = -Q8 * 2;
}

/* the loud ring has touched it */
static void hears(world *w, obj *o)
{
    if (o->kind == O_OWL && o->state == S_REST && o->x > w->cam + (BAT_X - 6) * Q8) {
        o->state = S_HEARD, o->t = 0, o->lane = (int16_t)w->ring_y;
        w->wakes++;
        w->events |= EV_WAKE;
    } else if (o->kind == O_STONE && o->state == S_REST) {
        o->state = S_HEARD, o->t = 0;
        w->stones++;
        w->events |= EV_SHAKE;
    } else if (o->kind == O_CRYSTAL && o->state == S_REST) {
        o->state = S_HEARD, o->t = 0;
        w->sings++;
        w->events |= EV_SING;
    } else if (o->kind == O_GOLD && o->state == S_REST) {
        o->state = S_GO, o->t = 0, o->v = -Q8;
        w->events |= EV_FLEE;
    }
}

static void bat_step(world *w, const input *in)
{
    int32_t want, bx = w->cam / Q8 + BAT_X;
    if (w->over_t) {                                    /* the knock: it tumbles down to the floor */
        int fl = (cave_floor(w, bx) - 7) * Q8;
        w->vy += Q8 / 9;
        w->y += w->vy;
        if (w->y > fl) w->y = fl, w->vy = w->vy > Q8 ? -w->vy / 3 : 0;
        return;
    }
    if (in->follow) {
        w->vy = clampi((int)(in->goal - w->y) * 2 / 5, -TOUCH_V, TOUCH_V);
    } else {
        want = in->dir * PAD_V;
        int acc = (in->dir ? in->dir * w->vy < 0 : in->pad) ? PAD_BRAKE : PAD_ACC;
        w->vy += clampi((int)(want - w->vy), -acc, acc);
    }
    w->y += w->vy;
    if (w->y < (CAVE_TOP + 4) * Q8) w->y = (CAVE_TOP + 4) * Q8, w->vy = 0;
    if (w->y > (CAVE_BOT - 4) * Q8) w->y = (CAVE_BOT - 4) * Q8, w->vy = 0;
}

static void rock_step(world *w)
{
    int32_t bx = w->cam / Q8 + BAT_X;
    int up = 0, down = 255, y = (int)(w->y / Q8);
    for (int i = -BAT_RX; i <= BAT_RX; i++) {
        int far = i < 0 ? -i : i, in = far > 4 ? 2 : 0; /* a round body */
        int a = cave_roof(w, bx + i), b = cave_floor(w, bx + i), spike = w->spike[(bx + i) & (RINGW - 1)];
        if (far <= SPIKE_RX && (((spike & 1) && y - SPIKE_RY < a) || ((spike & 2) && y + SPIKE_RY >= b))) {
            w->hit_roof = (spike & 1) && y - SPIKE_RY < a;
            knock(w, 0, NULL);
            if (w->over_t) return;
        }
        if (!(spike & 1) && a + BAT_RY - in > up) up = a + BAT_RY - in;
        if (!(spike & 2) && b - BAT_RY + in < down) down = b - BAT_RY + in;
    }
    if (y >= up && y <= down) { w->scrape = 0; return; }
    /* smooth rock: the bat scrapes along it, and that is not silence */
    w->scrape_y = y < up ? -1 : 1;
    if (w->scrape++ % 10 == 0) w->events |= EV_SCRAPE;
    w->quiet = 0;
    if (up > down) up = down = (up + down) / 2;
    w->y = clampi(y, up, down) * Q8;
}

/* no spike round the bat nor so far before it */
static int no_spike(const world *w, int px)
{
    int32_t bx = w->cam / Q8 + BAT_X;
    for (int i = -10; i < px; i++) if (w->spike[(bx + i) & (RINGW - 1)]) return 0;
    return 1;
}

static void obj_step(world *w, obj *o)
{
    int32_t cam = w->cam, sx = (o->x - cam) / Q8;
    int bx = BAT_X, by = (int)(w->y / Q8), y = (int)(o->y / Q8), dx = (int)sx - bx, dy;
    o->t++;
    if (sx < -KEEP_BEHIND || (o->state == S_GO && (sx < -140 || sx > 460))) { o->kind = O_NONE; return; }
    if (w->ring_t && o->heard != (uint8_t)w->ring_id) {
        int ex = (int)(o->x / Q8 - w->ring_x), ey = y - w->ring_y, d = ex * ex + ey * ey, r = w->ring_t * RING_V;
        if (d <= r * r) {
            o->heard = (uint8_t)w->ring_id;
            if (d <= LOUD_R * LOUD_R) hears(w, o);
        }
    }
    dy = y - by;
    switch (o->kind) {
    case O_MOTH:
    case O_GOLD:
        if (o->state == S_GO) {                         /* a golden moth that heard the bat */
            o->v -= Q8 / 24;
            o->x += Q8 * 7 / 2 + world_speed(w), o->y += o->v;
            if (o->t > 60 || y < 20) o->kind = O_NONE;
            break;
        }
        if (!w->over_t && dx * dx + dy * dy < EAT_R * EAT_R) {
            int n = world_moon(w) * (o->kind == O_GOLD ? GOLD_WORTH : 1);
            if (o->kind == O_GOLD) w->golds++, w->events |= EV_GOLD;
            else w->moths++, w->events |= EV_EAT;
            if (n > w->best_moth) w->best_moth = n;
            gain(w, n, o->x / Q8, y - 8);
            w->munch = 16;
            o->kind = O_NONE;
        }
        break;
    case O_FIG:
        if (!w->over_t && dx * dx + dy * dy < (EAT_R + 3) * (EAT_R + 3)) {
            gain(w, FIG_POINTS, o->x / Q8, y - 8);
            w->events |= EV_FIG;
            w->munch = 16;
            o->kind = O_NONE;
        }
        break;
    case O_OWL:
        if (o->state == S_HEARD) {                      /* up to the height it heard, a little before the bat */
            int32_t tx = cam + (BAT_X + OWL_AHEAD) * Q8;
            o->x += clampi((int)(tx - o->x) / 8 + world_speed(w), -4 * Q8, 6 * Q8);
            o->y += clampi((int)(o->lane * Q8 - o->y) / 7, -5 * Q8, 5 * Q8);
            if (o->t >= OWL_TIRED) { o->state = S_DONE, o->t = 0, o->v = 0; break; }
            if (o->t >= OWL_WAKE_T && (o->x - tx) < 12 * Q8 && (tx - o->x) < 12 * Q8 && no_spike(w, OWL_CLEAR)) {
                o->state = S_GO, o->t = 0;
                w->events |= EV_DASH;
            }
            break;                                      /* (it only looks: nobody is hurt yet) */
        }
        if (o->state == S_DONE) {                       /* up and away; or, the one that did it, it stays */
            if (!w->over_t) o->v -= Q8 / 10, o->y += o->v, o->x += world_speed(w) + Q8;
            if (o->y < 0) o->kind = O_NONE;
            break;
        }
        if (o->state == S_GO) o->x += world_speed(w) - OWL_V, o->y += (o->lane * Q8 - o->y) / 6;
        if (dx < OWL_RX && dx > -OWL_RX && dy < OWL_RY && dy > -OWL_RY) knock(w, 1, o);
        if (o->state == S_REST && dx < -30 && o->lane == 0) o->lane = 1, w->owls++;     /* passed, still asleep */
        break;
    case O_STONE:
        if (o->state == S_HEARD && o->t >= STONE_T) o->state = S_GO, o->t = 0, o->v = 0;
        if (o->state != S_GO) break;
        o->v += STONE_G;
        o->y += o->v;
        if (dx < STONE_R && dx > -STONE_R && dy < STONE_R && dy > -STONE_R) knock(w, 2, o);
        if (o->y / Q8 >= cave_floor(w, o->x / Q8) - 5) {
            o->y = (cave_floor(w, o->x / Q8) - 4) * Q8;
            o->state = S_DONE, o->t = 0;
            w->events |= EV_CRUMBLE;
        }
        break;
    case O_CRYSTAL:
        if (o->state != S_HEARD) break;
        if (o->t < SING_T && o->t % 6 == 1) {
            int r = o->t * RING_V < SING_R ? o->t * RING_V : SING_R;
            light_disc(w, o->x / Q8, y, 0, r, w->t + 44);
        }
        if (o->t >= SING_T) o->state = S_DONE;
        break;
    default:
        break;
    }
}

void world_step(world *w, const input *in)
{
    int moon = world_moon(w);
    w->events = 0;
    if (w->stop > 0) { w->stop--; return; }
    w->t++;
    if (w->over_t) w->over_t++;
    if (w->safe > 0) w->safe--;
    if (w->wait > 0) w->wait--;
    if (w->want > 0) w->want--;
    if (in->squeak) w->want = EARLY_T;
    if (w->munch > 0) w->munch--;
    w->since++;
    w->cam += world_speed(w);
    w->quiet += world_speed(w);
    cave_gen(w);
    bat_step(w, in);
    if (w->want && !w->wait && !w->over_t) {
        w->want = 0;
        w->ring_t = 1, w->ring_id++;
        w->ring_x = w->cam / Q8 + BAT_X + 8, w->ring_y = (int)(w->y / Q8);
        w->wait = SQUEAK_WAIT;
        w->squeaks++, w->since = 0, w->quiet = 0;
        w->events |= EV_SQUEAK;
        for (int i = 0; i < OBJS; i++)                  /* an owl that looks for the bat hears it again: there! */
            if (w->o[i].kind == O_OWL && w->o[i].state == S_HEARD) {
                w->o[i].lane = (int16_t)w->ring_y;
                if (w->o[i].t > OWL_WAKE_T - OWL_NOTICE) w->o[i].t = OWL_WAKE_T - OWL_NOTICE;
                w->events |= EV_REAIM;
            }
    } else if (w->ring_t && ++w->ring_t * RING_V > RING_R + RING_V) w->ring_t = 0;
    if (w->ring_t) light_disc(w, w->ring_x, w->ring_y, (w->ring_t - 1) * RING_V, w->ring_t * RING_V, w->t + world_light_time(w));
    for (int i = 0; i < OBJS; i++) if (w->o[i].kind) obj_step(w, &w->o[i]);
    if (!w->over_t) rock_step(w);
    for (int i = 0; i < POPS; i++) if (w->pops[i].t < 1000) w->pops[i].t++;
    int in_hall = 0;
    for (int i = 0; i < HALLS; i++) {
        int32_t d = w->cam / Q8 + BAT_X - w->hall_x[i];
        in_hall |= w->hall_x[i] && d > -200 && d < 200;
    }
    if (in_hall && !w->in_hall) w->stage++, w->events |= EV_HALL;
    w->in_hall = in_hall;
    if (world_moon(w) > moon) w->events |= EV_MOON;
}

static void init(world *w, uint32_t seed, int demo)
{
    memset(w, 0, sizeof *w);
    w->demo = demo;
    w->seed = seed;
    rs_rng_seed(&w->rng, seed ? seed : 1);
    w->cam = 1024 * Q8;
    w->y = (demo ? DEMO_Y : 128) * Q8;
    w->since = 10000;
    for (int i = 0; i < POPS; i++) w->pops[i].t = 1000;
    w->in_hall = 1;
    cave_init(w);
}

void world_init(world *w, uint32_t seed) { init(w, seed, 0); }
void world_demo(world *w, uint32_t seed) { init(w, seed, 1); }
