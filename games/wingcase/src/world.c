/*
 * Wingcase: the world: walking, the clock, the insects on their plants, the young ones and their jars, the people and the
 * meadow's story.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/wingcase/LICENSE.
 */
#include "game.h"
#include <stdlib.h>
#include <string.h>

static int iabs(int v) { return v < 0 ? -v : v; }
static int px(void) { return G.hx >> 8; }
static int py(void) { return G.hy >> 8; }
static int rnd(int n) { return rs_rng_range(&G.rng, n); }
/* about the distance (no square root): max + min / 2 */
static int dist(int dx, int dy)
{
    dx = iabs(dx);
    dy = iabs(dy);
    return dx > dy ? dx + dy / 2 - dx / 8 : dy + dx / 2 - dy / 8;
}

/* ---- the clock ---- */
int hour_bit(void)
{
    int h = G.sv.clock / 60;
    return h >= H_NIGHT || h < H_MORNING ? HR_NIGHT : h >= H_DUSK ? HR_DUSK : HR_DAY;
}
int is_night(void) { return hour_bit() != HR_DAY; }

void toast(int word, int sp_)
{
    G.toast = (int16_t)word;
    G.toast_sp = (int16_t)sp_;
    G.toast_t = 150;
    G.dirty = 1;
}

/* a stage more in each jar that has its leaf (or that needs none) */
void jars_tick(int frames)
{
    for (int i = 0; i < REAR_COUNT; i++) {
        int j = G.sv.jar[i];
        if (j == JAR_NONE || j >= JAR_READY || (j == JAR_LARVA && !G.sv.fed[i])) continue;
        int t = G.sv.jar_t[i] + frames;
        if (t < JAR_FRAMES) { G.sv.jar_t[i] = (uint16_t)t; continue; }
        G.sv.jar_t[i] = 0;
        G.sv.jar[i]++;
        if (G.sv.jar[i] == JAR_READY && G.scene == SC_WORLD) toast(W_JAR_READY, -1);
    }
}

static void phase_check(void)
{
    int b = hour_bit();
    if (b == G.phase_shown) return;
    if (G.phase_shown && b == HR_NIGHT) toast(W_NIGHT_FALLS, -1);
    if (G.phase_shown && b == HR_DAY) toast(W_MORNING, -1);
    G.phase_shown = (uint8_t)b;
    for (int i = 0; i < BUG_MAX; i++)                   /* those whose hour is over fly home */
        if (G.bugs[i].state == BUG_SIT && !(sp[G.bugs[i].sp].hours & b)) G.bugs[i].state = BUG_LEAVE, G.bugs[i].t = 0;
}

void world_minute(void)
{
    if (G.sv.step < ST_NIGHT && G.sv.clock == CLOCK_HOLD) return;      /* the afternoon waits for the lantern */
    if (++G.sv.clock >= 24 * 60) {
        G.sv.clock = 0;
        G.sv.days++;
    }
}

/* ---- the ground ---- */
int npc_here(int i)
{
    int day = G.sv.clock / 60 >= H_MORNING && G.sv.clock / 60 < H_DUSK;
    return AREA->npcs[i].phase >> (day ? 0 : 1) & 1;
}
int cell_solid(int cx, int cy)
{
    if (cx < 0 || cy < 0 || cx >= AREA->w || cy >= AREA->h) return 1;
    int c = cy * AREA->w + cx, v = AREA->solid[c];
    if (v & 2) { const wd_swap *q = cell_swap(c); if (q) return q->solid; }
    return v & 1;
}
/* the last one of the flags that are set wins */
const wd_swap *cell_swap(int cell)
{
    const wd_swap *q = NULL;
    for (int i = 0; i < AREA->swaps_n; i++)
        if (AREA->swaps[i].cell == cell && (G.sv.tale[G.sv.area] >> (AREA->swaps[i].flag - 1) & 1)) q = &AREA->swaps[i];
    return q;
}
int plant_on(int i) { return !AREA->plants[i].flag || !(G.sv.tale[G.sv.area] >> (AREA->plants[i].flag - 1) & 1); }
int lift_kind(int kind) { return (int)(AREA->lifts >> kind & 1); }
#define HALF_W 5
#define FOOT_H 5
static int box_free(int x, int y)                       /* the feet's box at (x, y) */
{
    for (int cy = (y - FOOT_H) >> 4; cy <= y >> 4; cy++)
        for (int cx = (x - HALF_W) >> 4; cx <= (x + HALF_W - 1) >> 4; cx++)
            if (cell_solid(cx, cy)) return 0;
    for (int i = 0; i < AREA->npcs_n; i++) {
        int nx = AREA->npcs[i].x * 16 + 8, ny = AREA->npcs[i].y * 16 + 13;
        if (!npc_here(i) || iabs(x - nx) >= 13 || iabs(y - ny) >= 9) continue;
        if (iabs(px() - nx) >= 13 || iabs(py() - ny) >= 9) return 0;       /* (one who appears where Tansy stands lets her out) */
    }
    return 1;
}

static int dist(int dx, int dy);
int way_clear(int x, int y)
{
    int dx = x - px(), dy = y - py(), d = dist(dx, dy);
    for (int k = 4; k <= d; k += 4) if (!box_free(px() + dx * k / d, py() + dy * k / d)) return 0;
    return 1;
}
int goal_lamps(int w) { return w == W_GOAL_LAMPS_A || w == W_GOAL_LAMPS_B || w == W_GOAL_LAMPS_C; }
/* she walks to what was tapped: straight when nothing is in between, round it otherwise; softly near an insect */
static void go_way(int *dx, int *dy, int *tip)
{
    target *g = &G.go;
    if (g->kind == TG_BUG) {
        const bug *b = &G.bugs[g->i];
        if (b->state != BUG_SIT) { G.go_t = 0; return; }
        g->x = b->x;
        g->y = (int16_t)(b->y + 8);
    }
    int x = g->x - px(), y = g->y - py(), d = dist(x, y), stop = g->kind ? 22 : 3;
    G.go_stuck = (int16_t)(G.moved || G.go_t == 1 ? 0 : G.go_stuck + 1);
    if ((!g->kind && d <= stop) || ++G.go_t > 900 || G.go_stuck > 30) { G.go_t = 0; return; }
    *tip = g->kind == TG_BUG && d < 84;
    if (g->kind == TG_THING && d < 90)                  /* to a door in the sand: softly too */
        for (int k = 0; k < AREA->watch_n; k++) if (AREA->things[g->i].talk == TH_STORY + AREA->watch[k][0]) *tip = 1;
    int clear = 1;
    for (int k = 4; k < d - stop && clear; k += 4) clear = box_free(px() + x * k / d, py() + y * k / d);
    if (!clear) {
        int p = -1;
        for (int n = 0; n <= 3 && p < 0; n++) p = path_step(g->x >> 4, (g->y - 2) >> 4, n);
        if (p > 0) {
            x = (!!(p & RS_BTN_RIGHT) - !!(p & RS_BTN_LEFT)) * 256;
            y = (!!(p & RS_BTN_DOWN) - !!(p & RS_BTN_UP)) * 256;
            if (x && y) { x = x * 181 / 256; y = y * 181 / 256; }
            *dx = x;
            *dy = y;
            return;
        }
        if (p < 0) { G.go_t = 0; sound_play(SND_NO, -1); return; }
    }
    if (d) { *dx = x * 256 / d; *dy = y * 256 / d; }
}

static void walk(void)
{
    int dx = 0, dy = 0, tip = 0;                        /* Q8, unit length */
    if (I.down && I.dx * I.dx + I.dy * I.dy > DRAG_DEAD * DRAG_DEAD) {
        int d2 = I.dx * I.dx + I.dy * I.dy, r = 1;
        while (r * r < d2) r++;
        dx = I.dx * 256 / r;
        dy = I.dy * 256 / r;
        tip = r < DRAG_WALK;
        G.go_t = 0;
    } else if (I.held & (RS_BTN_LEFT | RS_BTN_RIGHT | RS_BTN_UP | RS_BTN_DOWN)) {
        G.go_t = 0;
        dx = (!!(I.held & RS_BTN_RIGHT) - !!(I.held & RS_BTN_LEFT)) * 256;
        dy = (!!(I.held & RS_BTN_DOWN) - !!(I.held & RS_BTN_UP)) * 256;
        if (dx && dy) { dx = dx * 181 / 256; dy = dy * 181 / 256; }
        tip = (I.held & (RS_BTN_B | RS_BTN_L | RS_BTN_R)) != 0;
    } else if (G.go_t) go_way(&dx, &dy, &tip);
    G.tiptoe = (int16_t)tip;
    G.moved = 0;
    if (!dx && !dy) {
        if (G.still_t < 30000) G.still_t++;
        G.walk_t = 0;
        return;
    }
    G.still_t = 0;
    if (iabs(dx) > iabs(dy) * 5 / 4) G.sv.dir = dx < 0 ? DIR_LEFT : DIR_RIGHT;
    else if (iabs(dy) > iabs(dx) * 5 / 4 || (G.sv.dir < DIR_LEFT) != (iabs(dy) >= iabs(dx))) G.sv.dir = dy < 0 ? DIR_UP : DIR_DOWN;
    int sp8 = tip ? TIPTOE_Q8 : WALK_Q8, ox = G.hx, oy = G.hy;
    int32_t nx = G.hx + dx * sp8 / 256, ny = G.hy + dy * sp8 / 256;
    if (box_free(nx >> 8, py())) G.hx = nx;
    else if (iabs(dx) > 200)                            /* round a corner: a little up or down */
        for (int k = 1; k <= 10; k++) {
            if (box_free(nx >> 8, py() - k) && box_free(px(), py() - 1)) { G.hy -= 256; break; }
            if (box_free(nx >> 8, py() + k) && box_free(px(), py() + 1)) { G.hy += 256; break; }
        }
    if (box_free(px(), ny >> 8)) G.hy += ny - oy;
    else if (iabs(dy) > 200)
        for (int k = 1; k <= 10; k++) {
            if (box_free(px() - k, ny >> 8) && box_free(px() - 1, py())) { G.hx -= 256; break; }
            if (box_free(px() + k, ny >> 8) && box_free(px() + 1, py())) { G.hx += 256; break; }
        }
    if (G.hx != ox || G.hy != oy) {
        G.moved = 1;
        G.walk_t++;
        if (G.sv.walked < 200 && ++G.sv.walked == 40) G.dirty = 1;
        G.step_snd = (int16_t)(G.step_snd + (tip ? 1 : 3));
        if (G.step_snd >= 48) { G.step_snd = 0; if (!tip) sound_play(SND_STEP, -1); }
    } else {
        G.walk_t = 0;
    }
}

/* ---- the insects ---- */
static void perch(int plant, int *x, int *y)
{
    *x = AREA->plants[plant].x * 16 + wd_perch[AREA->plants[plant].kind][0];
    *y = AREA->plants[plant].y * 16 + wd_perch[AREA->plants[plant].kind][1];
}
static int taken(int plant)
{
    for (int i = 0; i < BUG_MAX; i++) if (G.bugs[i].state && G.bugs[i].plant == plant) return 1;
    return 0;
}
static int count_sp(int s)
{
    int n = 0;
    for (int i = 0; i < BUG_MAX; i++) n += G.bugs[i].state && G.bugs[i].sp == s;
    return n;
}

/* which species comes to this plant now: -1 none. Those not met yet come first. */
static int guest_for(int kind, int lift)
{
    int best = -1, bw = 0;
    for (int s = 0; s < SP_COUNT; s++) {
        if (!(sp[s].plants >> kind & 1) || !(sp[s].hours & hour_bit()) || lift_kind(kind) != lift) continue;
        if (count_sp(s) >= 2) continue;
        int w = 10 + rnd(20) + (G.sv.page[s] ? 0 : 40) + (G.sv.wish == s + 1 && !G.sv.wish_got ? 30 : 0);
        if (w > bw) { bw = w; best = s; }
    }
    return best;
}

static void bug_land(bug *b, int plant)
{
    int x, y;
    perch(plant, &x, &y);
    b->plant = (int16_t)plant;
    b->tx = (int16_t)x;
    b->ty = (int16_t)y;
}

/* the cricket of the town's story: one that sits there already is the one; 0: none */
static int singer(void)
{
    for (int i = 0; i < BUG_MAX; i++)
        if (G.bugs[i].state == BUG_SIT && G.bugs[i].sp == SP_HOUSECRICKET) { G.bugs[i].keep = 1; return 1; }
    return count_sp(SP_HOUSECRICKET);
}
static void bug_spawn(void)
{
    int slot = -1, pick = -1, pd = 1 << 30, ps = -1;
    if (G.zone || G.sv.step < ST_NETTLES) return;
    for (int i = 0; i < BUG_MAX; i++) if (!G.bugs[i].state) slot = i;
    if (slot < 0) return;
    if (G.sv.step == ST_NETTLES) {                      /* the first page: a ladybird on the garden's nettles, always */
        if (count_sp(SP_LADYBIRD)) return;
        for (int i = 0; i < AREA->plants_n; i++) {
            int d = dist(AREA->plants[i].x * 16 - 51 * 16, AREA->plants[i].y * 16 - 64 * 16);
            if (AREA->plants[i].kind == PL_NETTLE_FLY && d < pd) { pd = d; pick = i; }
        }
        ps = SP_LADYBIRD;
    } else if (goal_word() == W_GOAL_SINGER && (sp[SP_HOUSECRICKET].hours & hour_bit()) && !singer()) {      /* the singer sits where the story says */
        int gx, gy;
        if (!story_goal_pos(&gx, &gy)) return;
        for (int i = 0; i < AREA->plants_n; i++) {
            int d = dist(AREA->plants[i].x * 16 + 8 - gx, AREA->plants[i].y * 16 + 8 - gy);
            if ((sp[SP_HOUSECRICKET].plants >> AREA->plants[i].kind & 1) && !taken(i) && d < pd) { pd = d; pick = i; }
        }
        ps = SP_HOUSECRICKET;
    } else {
        for (int k = 0; k < 60; k++) {                  /* a plant near by; the best of a few tries */
            int i = rnd(AREA->plants_n), kind = AREA->plants[i].kind;
            int d = dist(AREA->plants[i].x * 16 + 8 - px(), AREA->plants[i].y * 16 + 8 - py());
            if (d > 300 || d < 70 || taken(i) || !plant_on(i)) continue;
            int s = guest_for(kind, 0);
            if (s < 0) continue;
            int v = d + rnd(120) + (G.sv.page[s] ? 260 : 0);
            if (v < pd) { pd = v; pick = i; ps = s; }
        }
    }
    if (pick < 0) return;
    bug *b = &G.bugs[slot];
    memset(b, 0, sizeof *b);
    b->sp = (uint8_t)ps;
    b->keep = G.sv.step == ST_NETTLES || (ps == SP_HOUSECRICKET && goal_word() == W_GOAL_SINGER);
    bug_land(b, pick);
    int out = iabs(b->tx - G.cam_x - V.cx) > V.w / 2 + 12 || iabs(b->ty - G.cam_y - V.h / 2) > V.h / 2 + 12;
    if (out || b->keep) {
        b->state = BUG_SIT;
        b->x = b->tx;
        b->y = b->ty;
    } else {                                            /* in sight: it comes flying in */
        b->state = BUG_FLY;
        b->sx = b->x = (int16_t)(b->tx + (rnd(2) ? 90 : -90));
        b->sy = b->y = (int16_t)(b->ty - 120);
    }
}

static void bug_flee(int i)
{
    bug *b = &G.bugs[i];
    int pick = -1, pd = 1 << 30;
    sound_play(SND_FLEE, b->x - G.cam_x);
    if (b->flights < 3 || b->keep)
        for (int k = 0; k < AREA->plants_n; k++) {         /* another plant it likes, not too far */
            if (!(sp[b->sp].plants >> AREA->plants[k].kind & 1) || k == b->plant || taken(k) || !plant_on(k) || lift_kind(AREA->plants[k].kind)) continue;
            int x, y;
            perch(k, &x, &y);
            int d = dist(x - b->x, y - b->y), me = dist(x - px(), y - py());
            if (d < 36 || d > 190 || me < 50) continue;
            d += rnd(80);
            if (d < pd) { pd = d; pick = k; }
        }
    b->sx = b->x;
    b->sy = b->y;
    b->t = 0;
    b->alarm = 0;
    b->flights++;
    if (pick < 0) {
        if (b->keep) return;                            /* nowhere to go: it stays */
        b->state = BUG_LEAVE;
        return;
    }
    b->state = BUG_FLY;
    bug_land(b, pick);
}

void bug_done(int i, int caught)
{
    bug *b = &G.bugs[i];
    if (caught) b->state = BUG_OFF;
    else if (b->state == BUG_SIT) {
        b->flights = 0;
        bug_flee(i);
    }
}

static void bugs_update(void)
{
    for (int i = 0; i < BUG_MAX; i++) {
        bug *b = &G.bugs[i];
        if (!b->state) continue;
        b->t++;
        int d = dist(b->x - px(), b->y + 6 - py());
        if (b->state == BUG_SIT) {
            int shy = sp[b->sp].shy, r = 44 + shy * 8, was = b->alarm;
            if (d < r && G.moved && !G.tiptoe) b->alarm = (int16_t)(b->alarm + 3 + shy * 2 + (r - d) / 16);
            else if (d < r && G.moved) b->alarm = (int16_t)(b->alarm + (shy > 3 ? 1 : 0) - (G.t & 1));
            else b->alarm -= 3;
            if (b->alarm < 0) b->alarm = 0;
            if (G.moved && d < r) {                     /* small steps: said until she has made some */
                if (G.tiptoe && G.walk_t > 45) G.sv.flags |= SV_TIPTOE;
                else if (!was && b->alarm && !(G.sv.flags & SV_TIPTOE)) toast(G.pad_used ? W_TIPTOE_PAD : W_TIPTOE_TOUCH, -1);
            }
            if (was < 128 && b->alarm >= 128) sound_play(SND_ALARM, b->x - G.cam_x);
            if (b->alarm >= 256) bug_flee(i);
            else if (d > 420 && !b->keep) b->state = BUG_OFF;
        } else if (b->state == BUG_FLY) {
            int n = 70, k = b->t > n ? n : b->t;
            b->x = (int16_t)(b->sx + (b->tx - b->sx) * k / n);
            b->y = (int16_t)(b->sy + (b->ty - b->sy) * k / n);
            if (sp[b->sp].flies || sp[b->sp].style == CS_HOP) b->y = (int16_t)(b->y - k * (n - k) / 40 + bob(b->t, 16, 3));
            if (b->t >= n) { b->state = BUG_SIT; b->x = b->tx; b->y = b->ty; b->t = 0; }
        } else {
            b->x = (int16_t)(b->sx ? b->sx + b->t : b->x + 1);
            if (sp[b->sp].flies) b->y = (int16_t)(b->y - 2);
            if (b->t > (sp[b->sp].flies ? 120 : 50)) b->state = BUG_OFF;
        }
    }
    if (++G.spawn_t >= 45) { G.spawn_t = 0; bug_spawn(); }
}

/* ---- what is in reach ---- */
typedef struct from { int x, y, tap; } from;            /* tap: what lies under a finger; else what Tansy reaches */
static void consider(const from *f, target *best, int *bd, int kind, int i, int x, int y, int reach, int bonus)
{
    int d = dist(x - f->x, y - f->y - (f->tap ? 6 : 0));
    if (f->tap) reach = 24, bonus = 0;
    if (d > reach || d - bonus >= *bd) return;
    *bd = d - bonus;
    best->kind = (uint8_t)kind;
    best->i = (int16_t)i;
    best->x = (int16_t)x;
    best->y = (int16_t)y;
}
static int young_here(int i)
{
    for (int r = 0; r < REAR_COUNT; r++)
        if (rear_sp[r] == AREA->youngs[i].sp) return G.sv.jar[r] == JAR_NONE && G.sv.step >= ST_COLLECT;
    return 0;
}
static target target_at(from f)
{
    target t = {0, 0, 0, 0};
    int bd = 1 << 20;
    if (!G.zone)
        for (int i = 0; i < BUG_MAX; i++)
            if (G.bugs[i].state == BUG_SIT) {
                int k = AREA->plants[G.bugs[i].plant].kind;
                consider(&f, &t, &bd, TG_BUG, i, G.bugs[i].x, G.bugs[i].y + 8, wd_far[k] ? 46 : 30, 14);
            }
    for (int i = 0; i < AREA->npcs_n; i++)
        if (npc_here(i)) consider(&f, &t, &bd, TG_NPC, i, AREA->npcs[i].x * 16 + 8, AREA->npcs[i].y * 16 + 13, 34, 4);
    for (int i = 0; i < AREA->youngs_n; i++)
        if (young_here(i)) consider(&f, &t, &bd, TG_YOUNG, i, AREA->youngs[i].x * 16 + 8, AREA->youngs[i].y * 16 + 12, AREA->youngs[i].sp == SP_DRAGONFLY ? 46 : 28, 8);
    for (int i = 0; i < AREA->things_n; i++)
        if (AREA->things[i].talk != TK_SIGN_SHUT || !(G.sv.tale[G.sv.area] & 1)) consider(&f, &t, &bd, TG_THING, i, AREA->things[i].x * 16 + 8, AREA->things[i].y * 16 + 8, 24, AREA->things[i].talk >= TH_STORY ? 8 : 0);
    if (!G.zone && G.sv.step >= ST_COLLECT)
        for (int i = 0; i < AREA->plants_n; i++)
            if (lift_kind(AREA->plants[i].kind) && !(G.stone_t && G.stone_i == i))
                consider(&f, &t, &bd, TG_STONE, i, AREA->plants[i].x * 16 + 8, AREA->plants[i].y * 16 + 8, wd_far[AREA->plants[i].kind] ? 40 : 24, i == G.live_i ? 12 : 2);
    return t;
}

/* ---- the story ---- */
static int after_word(void)                              /* the end was seen: what there is to do now */
{
    if (G.sv.wish) return G.sv.wish_got ? W_GOAL_TELL : W_GOAL_WISH;
    return pages() == SP_COUNT || G.sv.area == AREA_MEADOW ? W_GOAL_AFTER : 0;
}
int goal_word(void)
{
    if (all_done() && G.sv.step == ST_DONE && after_word()) return after_word();
    if (G.sv.area != AREA_MEADOW) {
        int w = story_goal()->word;
        return w == W_GOAL_HERE_FULL && pages() == SP_COUNT ? W_GOAL_FULL : w;
    }
    int n = pages_in(AREA_MEADOW);
    switch (G.sv.step) {
    case ST_HELLO: return W_GOAL_AUNT;
    case ST_NETTLES: return W_GOAL_NETTLE;
    case ST_FERN: return W_GOAL_FERN;
    case ST_LETTER: return W_GOAL_AUNT;
    case ST_DONE:
        if (!(G.sv.been >> AREA_WOOD & 1)) return W_GOAL_GATE;
        return pages() == SP_COUNT ? W_GOAL_FULL : n == AREA->sp_n ? W_GOAL_HERE_FULL : W_GOAL_FREE;
    default: break;
    }
    if (G.sv.step == ST_COLLECT && n >= PAGES_LANTERN && names() >= NAMES_LANTERN) return W_GOAL_AUNT;
    if (n < 2) return W_GOAL_PAGES;
    if (G.sv.step == ST_NIGHT && !(G.sv.signs & SIGN_MOSS) && is_night() && n >= 3) return W_GOAL_MOSS;
    if (!(G.sv.signs & SIGN_REED)) return W_GOAL_REED;
    if (!(G.sv.signs & SIGN_CLOVER)) return W_GOAL_CLOVER;
    if (G.sv.step == ST_NIGHT && !(G.sv.signs & SIGN_MOSS)) return W_GOAL_MOSS;
    if (n < (G.sv.step == ST_COLLECT ? PAGES_LANTERN : PAGES_MAYOR)) return W_GOAL_PAGES;
    return W_GOAL_MAYOR;
}
int goal_number(void)
{
    int n = pages_in(AREA_MEADOW);
    if (G.sv.area != AREA_MEADOW) return story_goal_number();
    return n < 2 ? 2 - n : n < PAGES_LANTERN && G.sv.step == ST_COLLECT ? PAGES_LANTERN - n : PAGES_MAYOR - n;
}
int goal_sp(void)
{
    int s = G.sv.area == AREA_MEADOW ? -1 : story_goal_sp(), any = -1;
    for (int k = AREA->sp0; k < AREA->sp0 + AREA->sp_n && s < 0; k++) {
        if (G.sv.page[k]) continue;
        if (any < 0) any = k;
        if (sp[k].hours & hour_bit()) s = k;
    }
    return s < 0 ? any : s;
}
int npc_pos(int who, int *x, int *y)
{
    for (int i = 0; i < AREA->npcs_n; i++)
        if (AREA->npcs[i].who == who && npc_here(i)) {
            *x = AREA->npcs[i].x * 16 + 8;
            *y = AREA->npcs[i].y * 16 + 14;
            return 1;
        }
    return 0;
}
int thing_pos(int th, int *x, int *y)
{
    for (int i = 0; i < AREA->things_n; i++)
        if (AREA->things[i].talk == th) { *x = AREA->things[i].x * 16 + 8; *y = AREA->things[i].y * 16 + 14; return 1; }
    return 0;
}
/* where the arrow points: 0 nowhere */
int goal_pos(int *x, int *y)
{
    int ok = 0, w = goal_word();
    if ((w == W_GOAL_AFTER || w == W_GOAL_TELL) && G.sv.area == AREA_MEADOW) return !G.zone && npc_pos(WHO_DOT, x, y);
    if (w == W_GOAL_AFTER || w == W_GOAL_TELL || w == W_GOAL_WISH) return 0;
    if (w == W_GOAL_SINGER)                             /* he hops on: the arrow goes with him */
        for (int i = 0; i < BUG_MAX; i++)
            if (G.bugs[i].state && G.bugs[i].keep && G.bugs[i].sp == SP_HOUSECRICKET) { *x = G.bugs[i].tx; *y = G.bugs[i].ty + 8; return 1; }
    if (G.sv.area != AREA_MEADOW) return story_goal_pos(x, y);
    switch (w) {
    case W_GOAL_AUNT: ok = npc_pos(WHO_SORREL, x, y); break;
    case W_GOAL_NETTLE:
        for (int i = 0; i < BUG_MAX; i++) if (G.bugs[i].state && G.bugs[i].keep) { *x = G.bugs[i].tx; *y = G.bugs[i].ty + 8; ok = 1; }
        break;
    case W_GOAL_FERN: ok = npc_pos(WHO_FERN, x, y); break;
    case W_GOAL_REED: ok = npc_pos(WHO_REED, x, y); break;
    case W_GOAL_CLOVER: ok = npc_pos(WHO_CLOVER, x, y); break;
    case W_GOAL_MOSS:
        ok = npc_pos(WHO_MOSS, x, y) || thing_pos(TH_BED, x, y);       /* by day: to bed first */
        break;
    case W_GOAL_GATE: ok = gate_pos(AREA_WOOD, x, y); break;
    case W_GOAL_MAYOR: ok = npc_pos(WHO_TEASEL, x, y); break;
    default: break;
    }
    if (ok && (*y >= AREA->zones[0].h * 16) != G.zone) {              /* the other side of the station's door */
        *x = (G.zone ? 7 : 46) * 16;
        *y = (G.zone ? 98 : 63) * 16 + 8;
    }
    return ok;
}

static void talk_npc(int i)
{
    int who = AREA->npcs[i].who, night = is_night(), step = G.sv.step, met = G.sv.met >> who & 1, n = pages_in(AREA_MEADOW);
    static const uint8_t bit[WHO_COUNT] = {0, SIGN_FERN, SIGN_REED, SIGN_CLOVER, SIGN_MOSS, 0, 0, 0, 0};
    int id = TK_AUNT_AFTER, after = AF_NONE, signed_ = G.sv.signs & bit[who];
    G.rule = 0;
    if (G.sv.area != AREA_MEADOW) { story_npc(who); return; }
    if (who == WHO_DOT && (G.sv.flags & SV_FINALE)) { wish_talk(); return; }
    G.number = (int16_t)n;
    switch (who) {
    case WHO_SORREL:
        if (step == ST_HELLO) id = TK_AUNT_HELLO;
        else if (step == ST_NETTLES) id = TK_AUNT_NETTLES;
        else if (step == ST_FERN) id = TK_AUNT_FIRST;
        else if (step == ST_LETTER) id = TK_AUNT_LETTER;
        else if (step == ST_COLLECT) id = n >= PAGES_LANTERN && names() >= NAMES_LANTERN ? TK_AUNT_LANTERN : TK_AUNT_PAGES;
        else if (step == ST_NIGHT) {
            if (!(G.sv.signs & SIGN_MOSS)) id = TK_AUNT_MOSS;
            else if (names() < 4) id = TK_AUNT_PAGES;
            else id = n < PAGES_MAYOR ? TK_AUNT_MORE_PAGES : TK_AUNT_MAYOR;
        } else {
            G.number = (int16_t)pages();
            id = pages() == SP_COUNT ? TK_AUNT_ALL : !(G.sv.been >> AREA_WOOD & 1) ? TK_AUNT_GATE : n == AREA->sp_n ? TK_AUNT_FULL : TK_AUNT_AFTER;
        }
        break;
    case WHO_FERN:
        if (step < ST_FERN) id = TK_FERN_EARLY;
        else if (!signed_) { id = met ? TK_FERN_ASK : TK_FERN_HELLO; after = AF_SHOW; }
        else if (night) id = TK_FERN_NIGHT;
        else { id = TK_FERN_AGAIN; after = AF_SHOW; }
        break;
    case WHO_REED:
    case WHO_CLOVER:
    case WHO_MOSS: {
        static const uint8_t few[3] = {TK_REED_FEW, TK_CLOVER_FEW, TK_MOSS_FEW}, hello[3] = {TK_REED_HELLO, TK_CLOVER_HELLO, TK_MOSS_HELLO},
                             again[3] = {TK_REED_AGAIN, TK_CLOVER_AGAIN, TK_MOSS_AGAIN};
        int k = who - WHO_REED;
        if (n < foes[who].n || step < ST_COLLECT) id = few[k];
        else { id = !signed_ && !met ? hello[k] : again[k]; after = AF_SHOW; }
        if (id == TK_CLOVER_AGAIN && night) id = TK_CLOVER_NIGHT;
        break;
    }
    case WHO_TEASEL:
        if (night && (G.sv.won || G.sv.signs != SIGN_ALL)) id = TK_TEASEL_NIGHT;
        else if (G.sv.won) { id = TK_TEASEL_AGAIN; after = AF_SHOW; }
        else if (G.sv.signs != SIGN_ALL) id = TK_TEASEL_EARLY;
        else if (n < PAGES_MAYOR) id = TK_TEASEL_PAGES;
        else { id = met ? TK_TEASEL_ASK : TK_TEASEL_HELLO; after = AF_SHOW; }
        break;
    case WHO_RUSK: id = night ? TK_RUSK_NIGHT : met && !G.sv.page[SP_CHAFER] ? TK_RUSK_TIP : TK_RUSK_DAY; break;
    default: id = night ? TK_DOT_NIGHT : met && !G.sv.page[SP_FROGHOPPER] ? TK_DOT_TIP : TK_DOT_DAY; break;
    }
    if (id != TK_REED_FEW && id != TK_CLOVER_FEW && id != TK_MOSS_FEW && id != TK_TEASEL_EARLY && id != TK_TEASEL_PAGES &&
        id != TK_TEASEL_NIGHT && id != TK_FERN_EARLY) G.sv.met |= 1u << who;
    talk_start(id, after, who);
}

static void next_step(int s)
{
    if (G.sv.step >= s) return;
    G.sv.step = (uint8_t)s;
    G.goal_shown = -1;
    G.goal_t = 0;
    if (s == ST_DONE) { G.sv.tale[AREA_MEADOW] |= 1; G.map_x = -999; }          /* the gate to the wood */
}

/* a talk is over (main.c): what it changes, what follows; yes: the answer, for those that ask */
void world_after(int after, int arg, int yes)
{
    int id = G.talk;
    if (id == TK_AUNT_HELLO) { next_step(ST_NETTLES); G.spawn_t = 100; }
    if (id == TK_AUNT_LETTER) next_step(ST_COLLECT);
    if (id == TK_AUNT_LANTERN) { next_step(ST_NIGHT); sound_play(SND_NEWPAGE, -1); }
    if (after == AF_END) G.sv.flags |= id == TK_FINALE ? SV_FINALE : SV_ENDED;
    story_after();
    save_store();
    G.cool = 15;                                        /* one tap too many does not send her away */
    switch (after) {
    case AF_SHOW: if (yes) pick_start(arg, foes[arg].n); break;
    case AF_SLEEP: if (yes) fade_do(FD_SLEEP, 0); break;
    case AF_ENDING: talk_start(TK_ENDING, AF_END, 0); break;
    case AF_END: G.chapter = id == TK_FINALE ? AREA_COUNT : AREA_MEADOW; fade_do(FD_SCENE, SC_END); break;
    case AF_SCENE: G.chapter = G.sv.area; fade_do(FD_SCENE, SC_END); break;
    case AF_QUIZ: quiz_answer(yes); break;
    case AF_TOUR: if (yes) { G.tour = 1; pick_start(WHO_NOBODY, 3); } break;
    default: break;
    }
}

/* back from the stump */
void show_over(int won)
{
    int who = G.pick_who, first = 0, id;
    if (who == WHO_NOBODY) { tour_over(won); return; }
    if (!won && G.sh.left) { save_store(); return; }    /* she went away: no word about it */
    if (G.sv.area != AREA_MEADOW) { story_show(who, won); return; }
    static const uint8_t bit[WHO_COUNT] = {0, SIGN_FERN, SIGN_REED, SIGN_CLOVER, SIGN_MOSS, 0, 0, 0, 0};
    static const uint8_t w[5] = {TK_FERN_WON, TK_REED_WON, TK_CLOVER_WON, TK_MOSS_WON, TK_TEASEL_WON},
                         l[5] = {TK_FERN_LOST, TK_REED_LOST, TK_CLOVER_LOST, TK_MOSS_LOST, TK_TEASEL_LOST};
    if (won) {
        if (who == WHO_TEASEL) first = !G.sv.won, G.sv.won = 1;
        else first = !(G.sv.signs & bit[who]), G.sv.signs |= bit[who];
    }
    if (won && !first) { save_store(); return; }        /* a show for fun */
    id = won ? w[who - 1] : l[who - 1];
    if (first && who == WHO_TEASEL) next_step(ST_DONE);
    if (first && who == WHO_FERN) next_step(ST_LETTER);
    save_store();                                       /* at once: who quits during the talk has won all the same */
    if (first) sound_play(SND_SIGN, -1);
    G.goal_t = 0;
    talk_start(id, !won ? AF_SHOW : first && who == WHO_TEASEL ? AF_ENDING : AF_NONE, who);
}

static void act(void)
{
    const target t = G.tg;
    G.rule = 0;
    if (t.kind == TG_NPC) { talk_npc(t.i); return; }
    if (t.kind == TG_BUG) {
        int k = AREA->plants[G.bugs[t.i].plant].kind;
        if (k == PL_LILY && !(G.sv.signs & SIGN_REED)) { talk_start(TK_NEED_PONDNET, AF_NONE, 0); return; }
        sound_play(SND_LEAF, -1);
        fade_do(FD_CATCH, t.i);
        return;
    }
    if (t.kind == TG_YOUNG) {
        int s = AREA->youngs[t.i].sp;
        if (s == SP_DRAGONFLY && !(G.sv.signs & SIGN_REED)) { talk_start(TK_NEED_PONDNET, AF_NONE, 0); return; }
        for (int r = 0; r < REAR_COUNT; r++)
            if (rear_sp[r] == s) {
                G.sv.jar[r] = (uint8_t)(sp[s].start ? JAR_LARVA : JAR_EGG);
                G.sv.fed[r] = 0;
                G.sv.jar_t[r] = 0;
            }
        sound_play(SND_CAUGHT, -1);
        G.young_sp = (int16_t)AREA->youngs[t.i].sp;
        talk_start(TK_YOUNG_FOUND, AF_NONE, 0);
        save_store();
        return;
    }
    if (t.kind == TG_STONE) {
        G.stone_i = t.i;
        G.stone_t = 70;
        G.stone_n++;
        sound_play(G.sv.area == AREA_STREAM ? SND_SPLASH : G.sv.area == AREA_WOOD ? SND_LEAF : SND_STONE, -1);
        G.map_x = -999;
        return;
    }
    if (t.kind == TG_THING) {
        int id = AREA->things[t.i].talk, any = 0, home = G.sv.area == AREA_MEADOW, r0 = AREA->rear0, r1 = r0 + AREA->rear_n;
        G.rule = 0;
        if (id >= TH_STORY) {
            for (int k = 0; k < AREA->watch_n; k++)
                if (AREA->watch[k][0] == id - TH_STORY && !(sp[AREA->watch[k][1]].hours & hour_bit())) { toast(W_DOOR_ASLEEP, -1); sound_play(SND_NO, -1); return; }
                else if (AREA->watch[k][0] == id - TH_STORY && G.door_hide[k]) { toast(G.pad_used ? W_DOOR_SHUT_PAD : W_DOOR_SHUT, -1); sound_play(SND_NO, -1); return; }
            story_thing(id - TH_STORY);
            return;
        }
        if (id == TH_TOUR) { tour_talk(); return; }
        if (id == TK_SIGN_GATE && G.sv.step == ST_DONE) id = TK_SIGN_GATE_OPEN;
        if (id == TH_JARS) {
            for (int r = r0; r < r1; r++) any |= G.sv.jar[r] != JAR_NONE && G.sv.jar[r] != JAR_OUT;
            if (any) jars_open();
            else {
                int out = 0;
                for (int r = r0; r < r1; r++) out += G.sv.jar[r] == JAR_OUT;
                talk_start(out == r1 - r0 ? (home ? TK_REAR_DONE : TK_JARS3_DONE) : home ? TK_REAR_EMPTY : TK_JARS3_EMPTY, AF_NONE, 0);
            }
            return;
        }
        if (id == TH_BED) {
            if (G.sv.step < ST_NIGHT) talk_start(TK_SLEEP_FIRST, AF_NONE, 0);
            else if (home) talk_start(hour_bit() == HR_DAY ? TK_SLEEP_ASK : TK_SLEEP_ASK_MORNING, AF_SLEEP, 0);
            else talk_start(hour_bit() == HR_DAY ? TK_TENT_SLEEP : TK_TENT_SLEEP_MORNING, AF_SLEEP, 0);
            return;
        }
        if (id == TK_SHEET_DAY && is_night()) id = TK_SHEET_NIGHT;
        talk_start(id, AF_NONE, 0);
    }
}

/* under the meadow's stones the bombardier beetle, now and then; elsewhere one sees where something moves */
static int lifted(void)
{
    int kind = AREA->plants[G.stone_i].kind;
    if (G.sv.area == AREA_MEADOW) {
        int again = 0, hot = !G.sv.page[SP_BOMBARDIER] || G.sv.wish == SP_BOMBARDIER + 1;
        for (int k = 0; k < 4; k++) again |= G.stones_past[k] == G.stone_i + 1;
        if (!again && (rnd(3) == 0 || (hot && G.stone_n >= 3))) return SP_BOMBARDIER;
        for (int k = 3; k > 0; k--) G.stones_past[k] = G.stones_past[k - 1];
        G.stones_past[0] = (int16_t)(G.stone_i + 1);
        return -1;
    }
    int s = G.stone_i == G.live_i || rnd(6) == 0 ? guest_for(kind, 1) : -1;
    if (G.stone_i == G.live_i) { G.live_i = -1; G.live_t = 300; }
    return s;
}
static void stone_update(void)
{
    if (!G.stone_t) return;
    if (--G.stone_t == 40) {
        int s = lifted();
        if (s >= 0) {
            G.stone_n = 0;
            memset(G.stones_past, 0, sizeof G.stones_past);
            G.stone_t = 0;
            G.map_x = -999;
            G.lift_sp = (int16_t)s;
            fade_do(FD_CATCH, -1);
            return;
        }
    }
    if (!G.stone_t) {
        G.map_x = -999;
        sound_play(SND_LEAF, -1);
        if (G.sv.area != AREA_MEADOW) toast(W_LIFT_EMPTY, -1);
        else if (G.stone_n == 1) talk_start(TK_STONE_EMPTY, AF_NONE, 0);
    }
}
static void live_update(void)
{
    if (G.sv.area == AREA_MEADOW || G.stone_t) return;
    if (G.live_i >= 0) {
        const wd_plant *p = &AREA->plants[G.live_i];
        if (dist(p->x * 16 + 8 - px(), p->y * 16 + 8 - py()) > 340 || (G.t % 64 == 0 && guest_for(p->kind, 1) < 0)) { G.live_i = -1; G.live_t = 30; }
        return;
    }
    if (--G.live_t > 0) return;
    G.live_t = 40;
    for (int k = 0; k < 60; k++) {
        int i = rnd(AREA->plants_n), kind = AREA->plants[i].kind, d = dist(AREA->plants[i].x * 16 + 8 - px(), AREA->plants[i].y * 16 + 8 - py());
        if (!lift_kind(kind) || !plant_on(i) || d < 40 || d > 280 || guest_for(kind, 1) < 0) continue;
        G.live_i = (int16_t)i;
        return;
    }
}
/* the owners of the doors in the sand: who hears steps goes inside */
static void doors_update(void)
{
    for (int k = 0; k < AREA->watch_n && k < 8; k++) {
        int x, y;
        if (G.door_hide[k]) G.door_hide[k]--;
        if (!(sp[AREA->watch[k][1]].hours & hour_bit())) continue;      /* asleep inside */
        if (!thing_pos(TH_STORY + AREA->watch[k][0], &x, &y) || !G.moved || G.tiptoe || dist(x - px(), y - py()) > 60) continue;
        if (!G.door_hide[k]) { sound_play(SND_LEAF, x - G.cam_x); toast(G.pad_used ? W_DOOR_SHUT_PAD : W_DOOR_SHUT, -1); }
        G.door_hide[k] = 200;
    }
}

void world_sleep(void)
{
    if (hour_bit() == HR_DAY) G.sv.clock = 20 * 60 + 30;
    else {
        if (G.sv.clock / 60 >= H_MORNING) G.sv.days++;
        G.sv.clock = 7 * 60;
    }
    jars_tick(JAR_FRAMES);
    memset(G.bugs, 0, sizeof G.bugs);
    G.sv.dir = DIR_DOWN;
    G.phase_shown = 0;
    phase_check();
    toast(hour_bit() == HR_DAY ? W_MORNING : hour_bit() == HR_DUSK ? W_EVENING : W_NIGHT_FALLS, -1);
    save_store();
}

void world_door(int i)
{
    G.hx = (AREA->doors[i].x2 * 16 + 8) * 256;
    G.hy = (AREA->doors[i].y2 * 16 + 13) * 256;
    G.sv.dir = (uint8_t)(AREA->doors[i].y2 >= AREA->zones[0].h ? DIR_UP : DIR_DOWN);
    memset(G.bugs, 0, sizeof G.bugs);
    world_enter();
    save_store();
}

/* the tent, or the station's garden */
void area_camp(int area, int *cx, int *cy)
{
    *cx = wd_areas[area].camp_x;
    *cy = wd_areas[area].camp_y;
}
void area_go(int area, int cx, int cy)
{
    int first = !(G.sv.been >> area & 1);
    G.sv.area = (uint8_t)area;
    G.sv.been |= (uint8_t)(1u << area);
    G.hx = (cx * 16 + 8) * 256;
    G.hy = (cy * 16 + 13) * 256;
    if (first && area == AREA_TOWN && !is_night()) G.sv.clock = 21 * 60 + 30;   /* it is late when one arrives in the town */
    memset(G.bugs, 0, sizeof G.bugs);
    G.goal_shown = -1;
    G.rule = 0;
    world_enter();
    save_store();
    scene_go(SC_WORLD);
    if (first && AREA->arrive) talk_start(AREA->arrive, AF_NONE, 0);
}
void world_gate(int i)
{
    const wd_gate *g = &AREA->gates[i];
    area_go(g->area, g->x2, g->y2);
}

void world_enter(void)
{
    if (G.sv.step == ST_DONE) G.sv.tale[AREA_MEADOW] |= 1;
    G.zone = AREA->zones_n > 1 && py() >= AREA->zones[0].h * 16;
    G.live_i = -1;
    G.live_t = 20;
    memset(G.door_hide, 0, sizeof G.door_hide);
    G.map_x = -999;
    G.walk_t = 0;
    G.tg.kind = TG_NONE;
    G.stone_t = 0;
    G.go_t = 0;
    G.phase_shown = (uint8_t)hour_bit();
    if (!G.zone && !G.bugs[0].state && !G.bugs[1].state)
        for (int i = 0; i < 6; i++) bug_spawn();
}

void world_new(void)
{
    memset(&G.sv, 0, sizeof G.sv);
    memset(G.bugs, 0, sizeof G.bugs);
    G.sv.clock = CLOCK_START;
    G.sv.been = 1 << AREA_MEADOW;
    G.hx = (WD_START_X * 16 + 14) * 256;
    G.hy = (WD_START_Y * 16 + 12) * 256;
    G.sv.dir = DIR_UP;
    G.goal_shown = -1;
    G.stone_n = 0;
    memset(G.stones_past, 0, sizeof G.stones_past);
}

void world_update(void)
{
    G.sv.frames++;
    if (G.cool) { G.cool--; I.tap = 0; I.press &= (uint16_t)~RS_BTN_A; }
    if (G.t % 24 == 0) {                                /* the arrow leads round water and walls */
        int gx, gy, wx = 0, wy = 0;
        G.way_ok = (int16_t)(goal_pos(&gx, &gy) ? way_ahead(gx >> 4, (gy - 2) >> 4, &wx, &wy) : 0);
        if (G.way_ok < 0) {                             /* the water is in the way: to a wheel */
            G.way_ok = 0;
            if (wheel_pos(&gx, &gy) && (G.way_ok = (int16_t)way_ahead(gx >> 4, (gy - 2) >> 4, &wx, &wy)) >= 0) {
                if (G.way_ok == 0) { G.way_ok = 1; wx = gx; wy = gy; }
                if (!G.no_way) toast(W_GOAL_WHEEL, -1);
                G.no_way = 1;
            } else G.way_ok = 0;
        } else G.no_way = 0;
        G.way_x = (int16_t)wx;
        G.way_y = (int16_t)wy;
    }
    walk();
    if (++G.clock_t >= MIN_FRAMES) {
        G.clock_t = 0;
        world_minute();
        phase_check();
    }
    jars_tick(1);
    bugs_update();
    live_update();
    doors_update();
    stone_update();
    if (G.scene != SC_WORLD || G.fade_to) return;
    G.tg = target_at((from){px(), py(), 0});
    if (G.go_t && G.go.kind && G.tg.kind == G.go.kind && G.tg.i == G.go.i && !G.stone_t) { G.go_t = 0; act(); return; }
    if (G.toast_t && !--G.toast_t) G.dirty = 1;
    /* the goal's line: when it changes, and when the player stands still */
    int gw = goal_word();
    if (gw != G.goal_shown) { G.goal_shown = (int16_t)gw; G.goal_t = 260; G.dirty = 1; }
    if (G.still_t == 150 && !G.goal_t) { G.goal_t = 1; G.dirty = 1; }
    if (G.goal_t > 1) G.goal_t--;
    else if (G.goal_t == 1 && G.walk_t > 30) { G.goal_t = 0; G.dirty = 1; }
    for (int i = 0; i < AREA->doors_n; i++)
        if (px() >> 4 == AREA->doors[i].x && (py() - 2) >> 4 == AREA->doors[i].y && G.moved) {
            sound_play(SND_DOOR, -1);
            fade_do(FD_DOOR, i);
            return;
        }
    for (int i = 0; i < AREA->gates_n; i++)
        if (px() >> 4 == AREA->gates[i].x && (py() - 2) >> 4 == AREA->gates[i].y && G.moved) {
            sound_play(SND_DOOR, -1);
            fade_do(FD_GATE, i);
            return;
        }
    if (++G.save_t >= AUTOSAVE) save_store();
    if (G.stone_t) return;
    if ((I.press & (RS_BTN_X | RS_BTN_Y | RS_BTN_START | RS_BTN_SELECT)) ||
        (I.tap && I.tx < V.x0 + 44 && I.ty > V.y1 - 48)) {
        book_open(-1);
        return;
    }
    if (I.tap) {                                        /* the round button, what is in reach, Tansy herself: act; anywhere else: a walk */
        from f = {I.tx + G.cam_x, I.ty + G.cam_y, 1};
        target q = target_at(f);
        int hand = I.tx >= V.x1 - 44 && I.ty > V.y1 - 48, me = !q.kind && dist(f.x - px(), f.y - py() + 10) < 20;
        if (G.tg.kind && (hand || me || (q.kind == G.tg.kind && q.i == G.tg.i))) { act(); return; }
        if (hand && !q.kind) return;
        if (!q.kind) { q.x = (int16_t)f.x; q.y = (int16_t)f.y; }
        G.go = q;
        G.go_t = 1;
        G.go_stuck = 0;
        return;
    }
    if ((I.press & RS_BTN_A) && G.tg.kind) act();
}

/* ---- the picture's sprites ---- */
typedef struct body { int16_t y, x, id, flags, prio; } body;
#define PERSON 1000                                     /* a body's id: + 8 * (who - who0) + the picture */
void world_draw(void)
{
    body b[2 + AREA->npcs_n];
    int n = 0, cx = G.cam_x, cy = G.cam_y;
    /* Tansy */
    int f = 0, fl = 0, dir = G.sv.dir, st = (G.walk_t / (G.tiptoe ? 14 : 8)) & 3;
    if (dir >= DIR_LEFT) { f = 4 + (st & 1); fl = dir == DIR_LEFT ? RS_SPR_HFLIP : 0; }
    else { f = (dir == DIR_UP ? 2 : 0) + (st & 1); fl = st == 3 ? RS_SPR_HFLIP : 0; }
    if (!G.walk_t) f = dir >= DIR_LEFT ? 4 : dir == DIR_UP ? 2 : 0, fl = dir == DIR_LEFT ? RS_SPR_HFLIP : 0;
    if (G.scene != SC_TITLE) b[n++] = (body){(int16_t)py(), (int16_t)px(), (int16_t)(SPR_TANSY + f), (int16_t)fl, 0};
    for (int i = 0; i < AREA->npcs_n; i++) {
        if (!npc_here(i)) continue;
        int nx = AREA->npcs[i].x * 16 + 8, ny = AREA->npcs[i].y * 16 + 14, d = AREA->npcs[i].dir, k, flip = 0;
        if (iabs(nx - px()) < 40 && iabs(ny - py()) < 40)                      /* she looks at who comes near */
            d = iabs(nx - px()) > iabs(ny - py()) ? (px() < nx ? DIR_LEFT : DIR_RIGHT) : (py() < ny ? DIR_UP : DIR_DOWN);
        k = d >= DIR_LEFT ? 4 : d == DIR_UP ? 2 : 0;
        if (d == DIR_LEFT) flip = RS_SPR_HFLIP;
        if (G.scene == SC_TALK && G.after == AF_SHOW && d == DIR_DOWN) k = 6;
        b[n++] = (body){(int16_t)ny, (int16_t)nx, (int16_t)(PERSON + (AREA->npcs[i].who - AREA->who0) * 8 + k), (int16_t)flip, 0};
    }
    int top = 0;
    /* where she is going */
    if (G.go_t && !G.go.kind) spr(SPR_RINGDOT + (G.t / 6 & 1), G.go.x - 4 - cx, G.go.y - 6 - cy, 2, 0);
    /* over everybody: the alarmed eyes, the bubble or the goal's arrow */
    for (int i = 0; i < BUG_MAX; i++) {
        bug *q = &G.bugs[i];
        if (q->state != BUG_SIT || !q->alarm) continue;
        spr(SPR_ALARM + (q->alarm * 4 / 257), q->x - 8 - cx, q->y - 22 - cy, 2, 0);
    }
    if (G.scene == SC_WORLD && G.tg.kind && !G.stone_t) {
        int tx = G.tg.x - cx, ty = G.tg.y - cy - (G.tg.kind == TG_NPC ? 40 : 28) + bob(G.t, 40, 2);
        top = 1;
        if (G.tg.kind == TG_NPC || G.tg.kind == TG_THING) spr(SPR_TALK + ((G.t / 20) & 1), tx - 8, ty, 2, 0);
        else if (G.tg.kind != TG_BUG || !G.bugs[G.tg.i].alarm) spr(G.tg.kind == TG_YOUNG ? SPR_YOUNGLEAF : SPR_NET, tx - 8, ty, 2, 0);
    }
    int gx, gy;
    if (G.scene == SC_WORLD && (G.sv.step < ST_COLLECT || G.goal_t) && goal_pos(&gx, &gy) && !(top && dist(gx - G.tg.x, gy - G.tg.y) < 24) &&
        !(goal_lamps(goal_word()) && dist(gx - px(), gy - py()) < 170)) {       /* (which lamp first: that is the question) */
        int sx = gx - cx, sy = gy - cy, o = bob(G.t, 40, 3);
        if (sx > V.x0 + 10 && sx < V.x1 - 10 && sy > 60 && sy < V.h - 20) {
            spr(SPR_GOAL, sx - 8, sy - (goal_word() == W_GOAL_NETTLE ? 34 : 46) + o, 2, RS_SPR_VFLIP);
        } else {                                        /* a ring round Tansy, the arrow on it */
            if (G.way_ok) { gx = G.way_x; gy = G.way_y; }
            int dx = gx - px(), dy = gy - py(), a = dist(dx, dy), ux = dx * 34 / (a ? a : 1), uy = dy * 34 / (a ? a : 1);
            int ax = iabs(dx), ay = iabs(dy), k = ax > ay * 5 / 2 ? 2 : ay > ax * 5 / 2 ? 0 : 1;
            int flip = (dx < 0 && k ? RS_SPR_HFLIP : 0) | (dy > 0 && k != 2 ? RS_SPR_VFLIP : 0);
            ux += ux * o / 20;
            uy += uy * o / 20;
            spr(SPR_GOAL + k, px() - cx + ux - 8, py() - 12 - cy + uy - 8, 2, flip);
        }
    }
    /* insects: those in the air over all, the sitting ones over their plant */
    for (int i = 0; i < BUG_MAX; i++) {
        bug *q = &G.bugs[i];
        if (!q->state) continue;
        int fly = q->state != BUG_SIT, fr = fly ? (q->t / 3) & 1 : (q->t / (q->alarm > 128 ? 6 : 24)) & 1;
        int side = fly && iabs(q->tx - q->sx) > iabs(q->ty - q->sy) ? 2 : 0;
        spr_field(q->sp * 4 + side + fr, q->x - 8 - cx, q->y - 8 - cy, fly || q->sp == SP_GLOWWORM ? 2 : 1,
            (side && q->tx < q->sx ? RS_SPR_HFLIP : 0) | (!side && fly && q->ty > q->sy ? RS_SPR_VFLIP : 0));
        if (q->sp == SP_GLOWWORM && !fly && (q->t / 30) % 3) spr(SPR_SPARKLE + ((q->t / 15) & 1), q->x - 4 - cx, q->y + 2 - cy, 2, 0);
    }
    for (int i = 0; i < AREA->youngs_n; i++)
        if (young_here(i)) spr(SPR_YOUNGLEAF, AREA->youngs[i].x * 16 - cx, AREA->youngs[i].y * 16 - 2 - cy + ((G.t / 24 + i) & 1), 1, 0);
    if (G.zone || G.sv.area != AREA_MEADOW)             /* who lives in the jars */
        for (int k = 0; k < AREA->rear_n; k++) {
            int r = AREA->rear0 + k;
            const uint8_t *q = G.sv.area == AREA_MEADOW ? jar_xy[k] : jar3_xy[k];
            if (G.sv.jar[r] && G.sv.jar[r] < JAR_OUT)
                spr(SPR_YOUNGLEAF, AREA->jar_x + q[0] - cx + (G.sv.jar[r] == JAR_READY ? bob(G.t, 8, 1) : 0), AREA->jar_y + q[1] - cy, 1, 0);
        }
    /* something moves there: leaves rustle, bubbles rise */
    if (G.live_i >= 0 && !G.stone_t) {
        int x = AREA->plants[G.live_i].x * 16 + 4 - cx, y = AREA->plants[G.live_i].y * 16 - cy, t = G.t % 90;
        if (G.sv.area == AREA_STREAM) spr(SPR_SKY_BUBBLES0 + (G.t / 16 & 1), x - 4, y - 2 - t / 12, 2, 0);
        else if (t < 36) spr(SPR_LEAFPUFF + (t / 6 % 3), x + ((t / 3 & 1) ? 1 : -1), y - 2, 2, 0);
    }
    for (int k = 0; k < AREA->watch_n && k < 8; k++) {   /* at home, before their doors */
        int x, y;
        if (G.door_hide[k] || !(sp[AREA->watch[k][1]].hours & hour_bit()) || !thing_pos(TH_STORY + AREA->watch[k][0], &x, &y)) continue;
        spr_field(AREA->watch[k][1] * 4 + ((G.t / 26 + k) & 1), x - 8 - cx, y - 12 - cy, 1, 0);
    }
    /* lamps: by night the ones that burn shine over the dark; at one that can be switched its neighbours blink with it */
    uint32_t bl = G.scene == SC_WORLD && G.tg.kind == TG_THING && AREA->things[G.tg.i].talk >= TH_STORY ? story_toggles(AREA->things[G.tg.i].talk - TH_STORY) : 0;
    for (int i = 0; i < AREA->heads && !G.zone && G.scene != SC_TITLE; i++) {
        const wd_lamp *q = &AREA->lamps[i];
        int x = q->x - 8 - cx, y = q->y - 8 - cy, on = !(q->flag && (G.sv.tale[G.sv.area] >> (q->flag - 1) & 1)) && hour_bit() == HR_NIGHT;
        if (q->flag && (bl >> (q->flag - 1) & 1)) on = G.t / 14 & 1;
        if (on && x > -16 && y > -16 && x < rs_screen_width() && y < rs_screen_height()) spr(SPR_SKY_GLOW, x, y, 2, 0);
    }
    /* the people, the nearest first */
    for (int i = 1; i < n; i++)
        for (int j = i; j > 0 && b[j].y > b[j - 1].y; j--) { body t = b[j]; b[j] = b[j - 1]; b[j - 1] = t; }
    for (int i = 0; i < n; i++) {
        int x = b[i].x - 8 - cx, y = b[i].y - 22 - cy, p = b[i].id - PERSON;
        if (p < 0) { spr(b[i].id, x, y, b[i].prio, b[i].flags); continue; }
        if (x > -16 && x < rs_screen_width() && y > -24 && y < rs_screen_height())
            rs_spr(x, y, PPL_TILE + p / 8 * 42 + p % 8 * 6, 16, 24, 1 + (AREA->ppl2 >> (p / 8) & 1), b[i].prio, b[i].flags);
    }
    if (G.moved && !G.tiptoe && !G.zone && (G.walk_t % 16) < 8)
        spr(SPR_DUST + ((G.walk_t / 4) & 1), px() - cx - 4 - (dir == DIR_RIGHT ? 6 : dir == DIR_LEFT ? -6 : 0), py() - cy - 4, 0, 0);
}
