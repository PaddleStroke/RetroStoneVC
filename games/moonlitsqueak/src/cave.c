/*
 * Moonlit Squeak: the cave, made by lot a beat at a time as the bat flies on. A beat is a place the bat can always reach
 * from the one before ("way"); rock, stalactites and stalagmites leave it free. Every few beats there is something that hears:
 * an owl, a loose stone, a crystal, a golden moth. Each cave ends in a hall with a hole in its roof, full of moonlight.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/moonlitsqueak/LICENSE.
 */
#include "game.h"

#define HALL_BEATS  6
#define HARD_BEATS  150         /* the cave is at its narrowest from this beat on */

static int rnd(world *w, int n) { return n > 0 ? rs_rng_range(&w->rng, n) : 0; }
static int clampi(int v, int a, int b) { return v < a ? a : v > b ? b : v; }

obj *obj_add(world *w, int kind, int32_t x, int y)
{
    for (int i = 0; i < OBJS; i++) {
        obj *o = &w->o[i];
        if (o->kind) continue;
        *o = (obj){0};
        o->kind = (uint8_t)kind;
        o->x = x * Q8, o->y = y * Q8;
        o->id = ++w->next_id;
        return o;
    }
    return NULL;
}

/* rough rock: a wave of a few px without a period one would notice */
static int rough(int32_t x, int salt)
{
    int32_t k = x >> 3;
    int f = (int)(x & 7);
    uint32_t a = ((uint32_t)(k + salt) * 2654435761u) >> 29, b = ((uint32_t)(k + 1 + salt) * 2654435761u) >> 29;
    return ((int)a * (8 - f) + (int)b * f) / 8 - 3;
}

static int lerp(int a, int b, int f) { return a + (b - a) * f / 256; }

/* the rock between b0 and b1 */
static void emit(world *w)
{
    const beat *a = &w->b0, *b = &w->b1;
    int len = (int)(b->x - a->x);
    for (int i = 0; i < len; i++) {
        int32_t x = a->x + i;
        int f = i * 256 / len, s = f * f / 256 * (768 - 2 * f) / 256, k = (int)(x & (RINGW - 1));
        int mid = lerp(a->mid, b->mid, s), half = lerp(a->half, b->half, s), way = lerp(a->way, b->way, f), pass = lerp(a->pass, b->pass, f);
        int up = mid - half + rough(x, 0), down = mid + half + rough(x, 7777);
        if (up > way - pass) up = way - pass;
        if (down < way + pass) down = way + pass;
        up = clampi(up, CAVE_TOP, 200), down = clampi(down, 60, CAVE_BOT);
        int wall_up = up + 3, wall_down = down - 3;     /* (a spike's foot is still smooth rock) */
        for (int e = 0; e < 2; e++) {                   /* the stalactites and stalagmites of both ends */
            const beat *q = e ? b : a;
            int d = e ? len - i : i;
            if (q->up && d < q->hw_up) {
                int y = up + (q->up - up) * (q->hw_up - d) / q->hw_up;
                if (y > up) up = y;
            }
            if (q->down && d < q->hw_down) {
                int y = down + (q->down - down) * (q->hw_down - d) / q->hw_down;
                if (y < down) down = y;
            }
        }
        for (int h = 0; h < HALLS; h++)                 /* the hole in a hall's roof */
            if (w->hall_x[h] && x >= w->hall_x[h] - 22 && x < w->hall_x[h] + 22) up = 24;
        w->spike[k] = (uint8_t)((up > wall_up) | (down < wall_down) << 1);
        w->roof[k] = (uint8_t)up, w->floor[k] = (uint8_t)down, w->way[k] = (uint8_t)way;
        if (!(x & 7)) for (int r = 0; r < LROWS; r++) w->light[(x >> 3) & (LCOLS - 1)][r] = 0;
    }
    w->gen_x = b->x;
}

/* what lives at b0: the rock on both sides of it is there now */
static void furnish(world *w, int hard)
{
    const beat *a = &w->b0;
    int len = (int)(w->b1.x - a->x), way = a->way, off;
    obj *o;
    int32_t x = a->x;
    if (a->up && (o = obj_add(w, O_SPIKE, x, cave_roof(w, x)))) o->flip = 1;
    if (a->down) obj_add(w, O_SPIKE, x, cave_floor(w, x));
    switch (a->feat) {
    case F_GOLD:
        off = rnd(w, 2) ? 1 : -1;
        obj_add(w, O_GOLD, x, clampi(way + off * rnd(w, a->pass / 2), cave_roof(w, x) + 14, cave_floor(w, x) - 14));
        break;
    case F_CRYSTAL: {
        int up = rnd(w, 2);
        o = obj_add(w, O_CRYSTAL, x, up ? cave_roof(w, x) + 7 : cave_floor(w, x) - 7);
        if (o) o->flip = (uint8_t)up;
        break;
    }
    case F_OWL:
    case F_PAIR:
        obj_add(w, O_OWL, x, cave_floor(w, x) - 9);
        break;
    case F_STONE:
        for (int i = -1; i < 2; i++) obj_add(w, O_STONE, x + i * 26, cave_roof(w, x + i * 26) + 5);
        break;
    case F_FIG:
        obj_add(w, O_FIG, x, way);
        break;
    default:
        break;
    }
    /* moths: on the way, later beside it; a small arc of them in the halls and over an owl */
    int owl = a->feat == F_OWL || a->feat == F_PAIR, many = a->hall ? 2 : owl ? 2 : rnd(w, 100) < 48 ? 1 : 0;
    if (w->beats < 5 || a->feat == F_GOLD) many = 0;
    for (int i = 0; i < 2; i++) {
        int32_t mx = x + (i ? len / 2 : 0);
        if (i == 0 && (a->feat == F_FIG || !many)) continue;
        if (i == 1 && many < 2 && rnd(w, 100) >= 24) continue;
        if (i == 1 && w->beats < 5) continue;
        int y = w->way[mx & (RINGW - 1)], s = 6 + hard * 14 / 256;
        y += a->hall ? 0 : rnd(w, 2 * s + 1) - s;
        y = clampi(y, cave_roof(w, mx) + 13, cave_floor(w, mx) - (owl && !i ? 40 : 13));
        obj_add(w, O_MOTH, mx, y);
    }
}

/* which of the things that hear comes next: each cave brings a new one first */
static int draw_feat(world *w)
{
    static const uint8_t first[4][4] = {{F_CRYSTAL, F_GOLD, F_OWL, F_GOLD}, {F_STONE, F_OWL, F_CRYSTAL, F_GOLD}, {F_PAIR, F_GOLD, F_STONE, F_CRYSTAL}, {F_PAIR, F_CRYSTAL, F_GOLD, F_STONE}};
    int n = w->next_feat++, c = w->cave_no < 3 ? w->cave_no : 3, f;
    if (n < (c < 3 ? 4 : 0)) f = first[c][n];
    else {
        static const uint8_t bag[4][8] = {{F_GOLD, F_OWL, F_CRYSTAL, F_GOLD, F_OWL, F_CRYSTAL, F_GOLD, F_OWL}, {F_GOLD, F_OWL, F_STONE, F_CRYSTAL, F_GOLD, F_OWL, F_GOLD, F_OWL},
                                          {F_GOLD, F_OWL, F_STONE, F_CRYSTAL, F_PAIR, F_OWL, F_PAIR, F_GOLD}, {F_GOLD, F_PAIR, F_STONE, F_CRYSTAL, F_PAIR, F_OWL, F_GOLD, F_GOLD}};
        do f = bag[c][rnd(w, 8)]; while (f == w->last_feat);
    }
    w->last_feat = f;
    return f;
}

static void next_beat(world *w)
{
    beat *a = &w->b0, *b = &w->b1;
    int hard = w->beats * 256 / HARD_BEATS;
    if (hard > 256) hard = 256;
    if (w->beats) *a = *b;
    int cave_len = w->cave_no == 0 ? 17 : 25 + (w->cave_no > 3 ? 6 : w->cave_no * 2);
    int len = 92 - 18 * hard / 256, shift = len * (50 + 40 * hard / 256) / 100, k = w->in_cave++;
    int v = world_speed(w) > Q8 ? world_speed(w) : Q8;      /* (after the knock it goes down to 0) */
    int most = len * (PAD_V * 11 / 20) / v;                  /* always less than the d-pad can fly */
    if (shift > most) shift = most;
    *b = (beat){0};
    b->x = a->x + len;
    if (w->demo) {
        static const uint8_t feat[4] = {F_NONE, F_GOLD, F_NONE, F_CRYSTAL};
        b->way = (int16_t)(DEMO_Y - 4 + rnd(w, 9)), b->pass = 26;
        b->mid = (int16_t)(130 + rnd(w, 9)), b->half = (int16_t)(72 + rnd(w, 11));
        b->feat = feat[k & 3];
        w->beats++;
        return;
    }
    if (k >= cave_len) {                                /* the moonlit hall */
        int h = k - cave_len;
        b->hall = 1;
        b->mid = 128, b->half = 84;
        b->pass = 40;
        b->way = (int16_t)(a->way + clampi((h & 1 ? 104 : 148) - a->way, -shift, shift));
        if (h == 0) {
            int32_t mid = b->x + len * (HALL_BEATS - 1) / 2;
            for (int i = 0; i < HALLS - 1; i++) w->hall_x[i] = w->hall_x[i + 1];
            w->hall_x[HALLS - 1] = mid;
        }
        if (h == 3) b->feat = F_FIG;
        if (h == HALL_BEATS - 1) w->in_cave = 0, w->next_feat = 0, w->open = 1, w->cave_no++;
        w->beats++;
        return;
    }
    int d = shift / 3 + rnd(w, shift - shift / 3 + 1);
    if (rnd(w, 2)) d = -d;
    if (a->way + d < CAVE_TOP + 32 || a->way + d > CAVE_BOT - 36) d = -d;
    b->way = (int16_t)(a->way + d);
    b->pass = (int16_t)(38 - 12 * hard / 256);
    b->half = (int16_t)(76 - 28 * hard / 256 - rnd(w, 10));
    b->mid = (int16_t)(a->mid + clampi(b->way - a->mid + rnd(w, 41) - 20, -shift, shift));
    /* every third beat or so: something that hears */
    int every = 3;
    if (w->open > 0) {
        w->open--;
        b->half = (int16_t)(b->half < 60 ? 60 : b->half);
        if (w->last_feat == F_PAIR && w->open == 1) b->feat = F_PAIR, w->last_feat = F_OWL, w->open = 3;        /* the second owl of a pair */
    } else if (k >= 2 && k % every == 2) {
        b->feat = (uint8_t)draw_feat(w);
        if (b->feat == F_OWL || b->feat == F_PAIR) w->open = 3;
    }
    if (b->feat == F_OWL || b->feat == F_PAIR) {        /* room to fly over it, and to get out of its way */
        b->half = 66, b->pass = 40;
        if (b->way > 152) b->way = (int16_t)(a->way - clampi(a->way - 152, 0, shift));
        b->mid = (int16_t)(b->way + 18);
    }
    b->mid = (int16_t)clampi(b->mid, CAVE_TOP + b->half - 6, CAVE_BOT - b->half + 6);
    /* stalactites, stalagmites: they come down to the free room round the way */
    int roof = b->mid - b->half, floor = b->mid + b->half, quiet = w->open || b->feat == F_OWL || b->feat == F_PAIR || b->feat == F_STONE || b->feat == F_CRYSTAL;
    if (!quiet && rnd(w, 256) < (w->beats < 7 ? 0 : w->beats < 14 ? 110 : 130 + hard * 130 / 256)) {
        int up = b->way - b->pass, down = b->way + b->pass, can_up = up - roof >= 14, can_down = floor - down >= 14;
        int both = rnd(w, 256) < 50 + hard / 3, which = rnd(w, 2);
        if (can_up && (both || !can_down || which)) b->up = (int16_t)up;
        if (can_down && (both || !b->up)) b->down = (int16_t)down;
        b->hw_up = (uint8_t)clampi((up - roof) / 4 + 6, 9, 17), b->hw_down = (uint8_t)clampi((floor - down) / 4 + 6, 9, 17);
    }
    w->beats++;
}

void cave_gen(world *w)
{
    while (w->gen_x < w->cam / Q8 + GEN_AHEAD) {
        next_beat(w);
        emit(w);
        furnish(w, w->beats * 256 / HARD_BEATS > 256 ? 256 : w->beats * 256 / HARD_BEATS);
    }
}

/* a run starts in moonlight: the mouth of the cave, wide and empty */
void cave_init(world *w)
{
    int32_t x0 = w->cam / Q8 - KEEP_BEHIND;
    w->b0 = (beat){.x = x0, .way = (int16_t)(w->demo ? DEMO_Y : 128), .pass = 40, .mid = 128, .half = 82, .hall = 1};
    w->b1 = w->b0;
    w->b1.x = w->cam / Q8 + BAT_X + 230;
    w->hall_x[HALLS - 1] = w->cam / Q8 + BAT_X + 30;
    emit(w);
    w->beats = 1;
    w->b0 = w->b1;
    cave_gen(w);
}
