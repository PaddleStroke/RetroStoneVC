/*
 * Wingcase: the test player (--opt bot=1): plays the whole story through the pad, finds its way with a search over the map's cells, and
 * logs when each thing happened: a proof that there is no dead end, and a measure of the length.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/wingcase/LICENSE.
 */
#include "game.h"
#include <string.h>

static uint16_t dist_[WD_CELLS_MAX];                     /* scratch: the search */
static uint16_t queue_[WD_CELLS_MAX];

static int blocked(int cx, int cy)
{
    if (cell_solid(cx, cy)) return 1;
    for (int i = 0; i < AREA->npcs_n; i++) if (npc_here(i) && AREA->npcs[i].x == cx && AREA->npcs[i].y == cy) return 1;
    return 0;
}

/* one step towards the cell (gx, gy), or next to it: the pad's direction; 0: there, -1: no way */
int path_step(int gx, int gy, int near_)
{
    int hx = (G.hx >> 8) >> 4, hy = ((G.hy >> 8) - 2) >> 4, h = 0, t = 0;
    memset(dist_, 0, sizeof dist_);
    for (int j = -near_; j <= near_; j++)
        for (int i = -near_; i <= near_; i++) {
            int x = gx + i, y = gy + j;
            if (x < 0 || y < 0 || x >= AREA->w || y >= AREA->h || blocked(x, y)) continue;
            dist_[y * AREA->w + x] = 1;
            queue_[t++] = (uint16_t)(y * AREA->w + x);
        }
    if (dist_[hy * AREA->w + hx] == 1) return 0;
    while (h < t) {
        int c = queue_[h++], x = c % AREA->w, y = c / AREA->w, d = dist_[c] + 1;
        static const int8_t ox[4] = {1, -1, 0, 0}, oy[4] = {0, 0, 1, -1};
        for (int k = 0; k < 4; k++) {
            int X = x + ox[k], Y = y + oy[k];
            if (X < 0 || Y < 0 || X >= AREA->w || Y >= AREA->h || dist_[Y * AREA->w + X]) continue;
            if (X == hx && Y == hy) {                   /* the first to touch Tansy is on a shortest way */
                int px = G.hx >> 8, py = G.hy >> 8, b = 0;
                if (k < 2) { b = k ? RS_BTN_RIGHT : RS_BTN_LEFT; if (((py - 2) & 15) > 12) b |= RS_BTN_UP; else if (((py - 2) & 15) < 5) b |= RS_BTN_DOWN; }
                else { b = k == 3 ? RS_BTN_DOWN : RS_BTN_UP; if ((px & 15) > 10) b |= RS_BTN_LEFT; else if ((px & 15) < 5) b |= RS_BTN_RIGHT; }
                return b;
            }
            if (blocked(X, Y)) continue;
            dist_[Y * AREA->w + X] = (uint16_t)d;
            queue_[t++] = (uint16_t)(Y * AREA->w + X);
        }
    }
    return -1;
}

int way_ahead(int gx, int gy, int *wx, int *wy)
{
    int x = (G.hx >> 8) >> 4, y = ((G.hy >> 8) - 2) >> 4, p = -1;
    for (int n = 0; n <= 2 && p < 0; n++) p = path_step(gx, gy, n);
    if (p <= 0) return p;
    for (int k = 0; k < 12; k++) {                       /* down the distances the search has left */
        static const int8_t ox[4] = {1, -1, 0, 0}, oy[4] = {0, 0, 1, -1};
        int b = 1 << 20, bx = x, by = y;
        for (int j = 0; j < 4; j++) {
            int X = x + ox[j], Y = y + oy[j];
            if (X < 0 || Y < 0 || X >= AREA->w || Y >= AREA->h) continue;
            int d = dist_[Y * AREA->w + X];
            if (d && d < b) { b = d; bx = X; by = Y; }
        }
        if (b == 1 << 20) break;
        x = bx;
        y = by;
        if (!k || way_clear(x * 16 + 8, y * 16 + 13)) { *wx = x * 16 + 8; *wy = y * 16 + 13; }      /* the furthest one she can see */
        if (b == 1) break;
    }
    return 1;
}
/* no way there: a wheel that moves the water */
int wheel_pos(int *x, int *y)
{
    for (int i = 0; i < AREA->things_n; i++) {
        int th = AREA->things[i].talk - TH_STORY;
        if (th < 0) continue;
        for (int k = 0; k < AREA->rules_n; k++) {
            const st_rule *q = &AREA->rules[k];
            if (!q->thing || q->subj != th || !q->toggle || q->whole) continue;
            *x = AREA->things[i].x * 16 + 8;
            *y = AREA->things[i].y * 16 + 14;
            for (int n = 0; n <= 2; n++) if (path_step(*x >> 4, (*y - 2) >> 4, n) >= 0) return 1;
        }
    }
    return 0;
}
static int door_first(int gy, int *x, int *y)           /* the goal is on the other side of the station's door */
{
    if (G.sv.area != AREA_MEADOW || (gy >= AREA->zones[0].h) == G.zone) return 0;
    *x = G.zone ? 6 : 45;
    *y = G.zone ? 98 : 63;
    return 1;
}
static int tap_a(void) { return G.t % 14 == 7 ? RS_BTN_A : 0; }

static int goto_px(int x, int y, int reach)
{
    int cx = x >> 4, cy = (y - 2) >> 4, dx, dy, r = 0;
    if (door_first(cy, &dx, &dy)) { r = path_step(dx, dy, 0); return r ? r : G.zone ? RS_BTN_DOWN : RS_BTN_UP; }
    for (int n = 0; n <= reach; n++) {
        r = path_step(cx, cy, n);
        if (r >= 0) break;
    }
    if (r < 0) return -1;
    if (r) return r;
    dx = x - (G.hx >> 8);
    dy = y - (G.hy >> 8);                               /* the last pixels */
    r = 0;
    if (dx > 3) r |= RS_BTN_RIGHT;
    if (dx < -3) r |= RS_BTN_LEFT;
    if (dy > 3) r |= RS_BTN_DOWN;
    if (dy < -3) r |= RS_BTN_UP;
    return r;
}

static int catch_bot(void)
{
    const catching *c = &G.c;
    int dx = (c->x - c->rx) / 256 + (c->mode ? (c->tx - c->x) / 256 / 6 : 0) - c->rvx / 90, dy = (c->y - c->ry) / 256 + (c->mode ? (c->ty - c->y) / 256 / 6 : 0) - c->rvy / 90, b = 0;
    if (c->t % 6 == 0 && c->sp % 2) return 0;           /* not a perfect hand */
    if (dx > 6) b |= RS_BTN_RIGHT;
    if (dx < -6) b |= RS_BTN_LEFT;
    if (dy > 6) b |= RS_BTN_DOWN;
    if (dy < -6) b |= RS_BTN_UP;
    return b;
}
static int cursor_to(int id)
{
    if (G.t % 8) return 0;
    if (G.cursor == id) return RS_BTN_A;
    int c = -1, g = -1;
    for (int i = 0; i < G.nhits; i++) { if (G.hits[i].id == G.cursor) c = i; if (G.hits[i].id == id) g = i; }
    if (g < 0 || c < 0) return RS_BTN_DOWN;
    int dx = G.hits[g].x + G.hits[g].w / 2 - G.hits[c].x - G.hits[c].w / 2, dy = G.hits[g].y + G.hits[g].h / 2 - G.hits[c].y - G.hits[c].h / 2;
    if ((G.t / 8) % 5 == 4) return dx > 0 ? RS_BTN_RIGHT : RS_BTN_LEFT;                 /* (a way round a gap in the rows) */
    if (dy > 10 || dy < -10) return dy > 0 ? RS_BTN_DOWN : RS_BTN_UP;
    return dx > 0 ? RS_BTN_RIGHT : RS_BTN_LEFT;
}
static int show_bot_pad(void)
{
    if (G.sh.phase == SP_END) return tap_a();
    if (G.sh.phase != SP_CHOOSE || G.sh.t < 30) return 0;
    if (G.sh.swapping == 2) return cursor_to(30);
    if (G.sh.swapping) return cursor_to(10 + show_next(&G.sh.s, 0));
    int a = show_bot(&G.sh.s, 2);
    if (a >= ACT_SWAP0) a = ACT_REST;
    return cursor_to(a == ACT_REST ? 4 : a);
}

static int16_t want_pick, want_t, at_area[AREA_ROOM][2];        /* the plant it walks to; seconds: arrived, won */
static uint32_t bot_flags;
static int16_t hunt = -1;

/* lamps that switch their neighbours: the first one of the shortest way to have them all out; -1 none */
static int lamp_next(uint32_t whole)
{
    int th[8], n = 0, best = -1, bn = 99;
    uint32_t tog[8];
    for (int i = 0; i < AREA->rules_n && n < 8; i++)
        if (AREA->rules[i].whole == whole && AREA->rules[i].toggle) { th[n] = AREA->rules[i].subj; tog[n++] = AREA->rules[i].toggle; }
    for (int m = 1; m < 1 << n; m++) {
        uint32_t v = G.sv.tale[G.sv.area];
        int k = 0, f = -1;
        for (int i = 0; i < n; i++) if (m >> i & 1) { v ^= tog[i]; k++; if (f < 0) f = i; }
        if ((v & whole) == whole && k < bn) { bn = k; best = th[f]; }
    }
    return best;
}
static int use_thing(int th)                            /* walk to a thing and press A; -1: no way */
{
    int x, y, r;
    if (G.tg.kind == TG_THING && AREA->things[G.tg.i].talk == th) return tap_a();
    if (!thing_pos(th, &x, &y)) return -1;
    r = goto_px(x, y, 2);
    return r > 0 && G.sv.area == AREA_HEATH ? r | RS_BTN_B : r;
}
/* no way there: a wheel that moves the water */
static int wheel(void)
{
    for (int i = 0; i < AREA->things_n; i++) {
        int th = AREA->things[i].talk - TH_STORY;
        if (th < 0) continue;
        for (int k = 0; k < AREA->rules_n; k++) {
            const st_rule *q = &AREA->rules[k];
            if (!q->thing || q->subj != th || !q->toggle || q->whole) continue;
            if (G.tg.kind == TG_THING && AREA->things[G.tg.i].talk == th + TH_STORY) return tap_a();
            int r = goto_px(AREA->things[i].x * 16 + 8, AREA->things[i].y * 16 + 14, 2);
            if (r >= 0) return r;
        }
    }
    return 0;
}
static int to_bed(void)
{
    int r;
    if (G.tg.kind == TG_THING && AREA->things[G.tg.i].talk == TH_BED) return tap_a();
    if (G.sv.area == AREA_MEADOW) { r = goto_px(12 * 16 + 8, 92 * 16 + 14, 1); return r > 0 ? r : RS_BTN_RIGHT; }
    r = use_thing(TH_BED);
    return r < 0 ? wheel() : r;
}

/* what to do now in the world */
static int world_bot(void)
{
    int gx, gy, gw = goal_word(), r, a = G.sv.area, meadow = a == AREA_MEADOW, left = 0;
    int dry = G.bot_stuck > 60 * 90;                    /* too long after one thing: another */
    G.bot_stuck++;
    if (G.fade || G.stone_t) return 0;
    if (pages() == SP_COUNT && all_done()) return 0;
    if (all_done())                                     /* the end was seen: the pages that are missing, place by place */
        for (int k = 0; k < AREA_COUNT; k++) if (pages_in(k) < wd_areas[k].sp_n && !left) left = k + 1;
    if (left && pages_in(a) == AREA->sp_n) { G.bot_goal = left; return G.t % 20 == 10 ? RS_BTN_X : 0; }
    /* the jars first, when something waits there */
    for (int k = AREA->rear0; k < AREA->rear0 + AREA->rear_n; k++)
        if (G.sv.jar[k] == JAR_READY || (G.sv.jar[k] == JAR_LARVA && !G.sv.fed[k])) {
            if (G.tg.kind == TG_THING && AREA->things[G.tg.i].talk == TH_JARS) return tap_a();
            if (meadow) { r = goto_px(6 * 16 + 8, 91 * 16 + 14, 1); return r > 0 ? r : RS_BTN_UP; }
            r = use_thing(TH_JARS);
            return r < 0 ? wheel() : r;
        }
    /* the young ones on the way */
    if (G.sv.step >= ST_COLLECT)
        for (int i = 0; i < AREA->youngs_n; i++) {
            int have = 0;
            for (int k = 0; k < REAR_COUNT; k++) if (rear_sp[k] == AREA->youngs[i].sp) have = G.sv.jar[k] != JAR_NONE;
            if (have || (AREA->youngs[i].sp == SP_DRAGONFLY && !(G.sv.signs & SIGN_REED)) || dry) continue;
            if (G.tg.kind == TG_YOUNG) return tap_a();
            r = goto_px(AREA->youngs[i].x * 16 + 8, AREA->youngs[i].y * 16 + 14, 2);
            if (r > 0) return r;
        }
    int hunting = gw == W_GOAL_PAGES || gw == W_GOAL_FREE || gw == W_GOAL_NETTLE || gw == W_GOAL_HERE_FULL;
    /* before a show: friends enough, and good ones */
    if ((gw == W_GOAL_REED || gw == W_GOAL_CLOVER) && pages() < 4) hunting = 1;
    if (gw == W_GOAL_MOSS && pages() < 7) hunting = 1;
    if (gw == W_GOAL_MOSS && !hunting && !is_night()) hunting = 2;
    if (!meadow) {
        const st_rule *g = story_goal();
        if (g->tkind == TGT_NONE || gw == W_GOAL_SINGER) hunting = 1;
        else if (goal_lamps(gw)) {
            for (int k = 0; k < AREA->rules_n; k++)
                if (AREA->rules[k].thing && AREA->rules[k].subj == g->targ && AREA->rules[k].whole) {
                    int th = lamp_next(AREA->rules[k].whole);
                    return th < 0 ? 0 : use_thing(TH_STORY + th);
                }
        } else if (g->tkind == TGT_NPC && !npc_pos(g->targ, &gx, &gy)) hunting = 2;
        else if ((gw == W_GOAL_DOORS || gw == W_GOAL_DOORS_NIGHT) && hour_bit() != HR_DAY) hunting = 2;      /* they sleep */
    }
    if (!hunting && goal_pos(&gx, &gy)) {
        if (G.tg.kind == TG_NPC && (gx - 8) / 16 == AREA->npcs[G.tg.i].x && (gy - 14) / 16 == AREA->npcs[G.tg.i].y) return tap_a();
        if (G.tg.kind == TG_THING && (gx - 8) / 16 == AREA->things[G.tg.i].x && (gy - 14) / 16 == AREA->things[G.tg.i].y) return tap_a();
        int gate = gw == W_GOAL_GATE || (!meadow && story_goal()->tkind == TGT_GATE);
        r = gate ? goto_px(gx, gy, 0) : goto_px(gx, gy + 12, 2);
        if (r < 0) return wheel();
        return r | (r && a == AREA_HEATH && gw == W_GOAL_DOORS ? RS_BTN_B : 0) | (!r && gate ? (a == AREA_MEADOW ? RS_BTN_UP : RS_BTN_DOWN | RS_BTN_RIGHT) : 0);
    }
    /* an insect not met yet in sight? */
    int best = -1, bd = 1 << 30;
    for (int i = 0; i < BUG_MAX; i++) {
        const bug *b = &G.bugs[i];
        if (b->state != BUG_SIT || (G.sv.page[b->sp] && !b->keep)) continue;
        if (AREA->plants[b->plant].kind == PL_LILY && !(G.sv.signs & SIGN_REED)) continue;
        int dx = b->x - (G.hx >> 8), dy = b->y - (G.hy >> 8), d = dx * dx + dy * dy;
        if (i == hunt) d = d * 2 / 3;                   /* (keeps to one: two as near as each other held it between them) */
        if (d < bd) { bd = d; best = i; }
    }
    hunt = (int16_t)best;
    if (best >= 0 && !dry) {
        const bug *b = &G.bugs[best];
        if (G.tg.kind == TG_BUG && G.tg.i == best) return tap_a();
        r = goto_px(b->x, b->y + 10, 2);
        if (r > 0) return r | (bd < 80 * 80 ? RS_BTN_B : 0);
    }
    if (G.live_i >= 0 && hunting == 1) {                /* something moves there, and somebody is missing who lives in such a place */
        const wd_plant *p = &AREA->plants[G.live_i];
        int new_ = 0;
        for (int s = AREA->sp0; s < AREA->sp0 + AREA->sp_n; s++) new_ |= !G.sv.page[s] && (sp[s].plants >> p->kind & 1) && (sp[s].hours & hour_bit());
        if (new_ && G.tg.kind == TG_STONE && G.tg.i == G.live_i) return tap_a();
        r = new_ ? goto_px(p->x * 16 + 8, p->y * 16 + 14, 2) : -1;
        if (r > 0) return r;
    }
    if (meadow && hour_bit() == HR_DAY && !G.sv.page[SP_BOMBARDIER] && G.sv.step >= ST_COLLECT && (G.bot_t / 3600) % 4 == 1) {      /* stones */
        int been = 0;
        for (int k = 0; k < 4; k++) been |= G.stones_past[k] == G.tg.i + 1;
        if (G.tg.kind == TG_STONE && !G.stone_t && !been) return tap_a();
        int k = 0, nth = (int)(G.bot_t / 500) % 9;       /* one stone after another */
        for (int n = 0; n < AREA->plants_n * 9; n++, k = (k + 1) % AREA->plants_n)
            if (AREA->plants[k].kind == PL_STONE && nth-- == 0) break;
        r = goto_px(AREA->plants[k].x * 16 + 8, AREA->plants[k].y * 16 + 12, 1);
        if (r > 0) return r;
    }
    /* none: walk to a plant of one that is missing at this hour; all found: sleep */
    int want = -1;
    for (int s = 0; s < AREA->sp_n && want < 0; s++) {
        int q = AREA->sp0 + (s + (int)(G.bot_t / 3600)) % AREA->sp_n;
        if (!G.sv.page[q] && (sp[q].hours & hour_bit()) && !(q == SP_SKATER && !(G.sv.signs & SIGN_REED))) want = q;
    }
    if (want < 0 && hour_bit() == HR_DUSK && hunting != 2)                /* somebody comes by night: waits for it (a bed at dusk is a bed till morning) */
        for (int s = AREA->sp0; s < AREA->sp0 + AREA->sp_n; s++) if (!G.sv.page[s] && (sp[s].hours & HR_NIGHT)) { G.bot_stuck = 0; return 0; }
    if (want < 0 || (dry && G.sv.step >= ST_NIGHT) || hunting == 2) {
        if (G.sv.step >= ST_NIGHT) { G.bot_stuck = 0; return to_bed(); }
        G.bot_stuck = 0;
        want = AREA->sp0;
    }
    if (want_t != (int16_t)(G.bot_t / 1200) || want_pick >= AREA->plants_n || !(sp[want].plants >> AREA->plants[want_pick].kind & 1)) {
        want_t = (int16_t)(G.bot_t / 1200);
        want_pick = 0x7fff;
        int k0 = (int)(G.bot_t / 1200) * 37 % AREA->plants_n;
        for (int n = 0, tries = 0; n < AREA->plants_n && want_pick == 0x7fff && tries < 12; n++) {
            int k = (k0 + n * 7) % AREA->plants_n;      /* (one it can walk to) */
            if (!(sp[want].plants >> AREA->plants[k].kind & 1) || !plant_on(k)) continue;
            tries++;
            for (int m = 0; m <= 2; m++) if (meadow || path_step(AREA->plants[k].x, AREA->plants[k].y + 1, m) >= 0) want_pick = (int16_t)k;
        }
    }
    if (want_pick == 0x7fff) return wheel();
    r = goto_px(AREA->plants[want_pick].x * 16 + 8, AREA->plants[want_pick].y * 16 + 28, 2);
    return r > 0 ? r : 0;
}

static int16_t at_step[8], seen_pages;                  /* seconds, for the log; a new one also resets G.bot_stuck: saved */
#define S(v) rs_state_var("bot." #v, &(v), sizeof(v))
static int thumb_x, thumb_y;                            /* 1/16 px */
void bot_state(void) { S(thumb_x); S(thumb_y); S(at_step); S(seen_pages); S(want_pick); S(want_t); S(at_area); S(bot_flags); S(hunt); }
#undef S
void bot_thumb(int slow)                                /* slow: the larger, the further behind (12: quick, 24: clumsy) */
{
    int x, y, was = G.c.t > 1;
    catch_where(&x, &y);
    if (!was) { thumb_x = V.cx * 16; thumb_y = V.h * 12; }
    thumb_x += (x * 16 - thumb_x) / slow;
    thumb_y += (y * 16 - thumb_y) / slow;
    I.down = G.c.t > 20;
    I.x = thumb_x / 16;
    I.y = thumb_y / 16;
}
uint16_t bot_pad(void)
{
    int r = 0;
    G.bot_t++;
    if (pages() != seen_pages) { seen_pages = (int16_t)pages(); G.bot_stuck = 0; rs_log("bot: page %d (species %d) at %d s, %d:%02d", seen_pages, G.page_sp, (int)(G.bot_t / 60), G.sv.clock / 60, G.sv.clock % 60); }
    if (!at_step[G.sv.step]) { at_step[G.sv.step] = (int16_t)(G.bot_t / 60 + 1); G.bot_stuck = 0; rs_log("bot: step %d at %d s", G.sv.step, (int)(G.bot_t / 60)); }
    if (!at_area[G.sv.area][0]) {
        at_area[G.sv.area][0] = (int16_t)(G.bot_t / 60 + 1);
        G.bot_stuck = 0;
        rs_log("bot: area %d at %d s with %d pages", G.sv.area, (int)(G.bot_t / 60), pages());
    }
    if (G.sv.area && G.sv.tale[G.sv.area] != bot_flags) {
        bot_flags = G.sv.tale[G.sv.area];
        G.bot_stuck = 0;
        rs_log("bot: area %d story %x at %d s, %d of its pages", G.sv.area, (unsigned)bot_flags, (int)(G.bot_t / 60), pages_in(G.sv.area));
        if ((bot_flags & 2) && !at_area[G.sv.area][1]) at_area[G.sv.area][1] = (int16_t)(G.bot_t / 60 + 1);
    }
    switch (G.scene) {
    case SC_BOOK:                                       /* it travels: the map, the other place's name */
        if (G.bot_goal && G.sv.area != G.bot_goal - 1) r = G.fade ? 0 : cursor_to(G.tab != 2 ? ID_TAB + 2 : ID_TRAVEL + G.bot_goal - 1);
        else r = G.t % 14 == 7 ? RS_BTN_B : 0;
        break;
    case SC_START: r = cursor_to(1); break;
    case SC_WORLD: r = world_bot(); break;
    case SC_TALK: r = talk_asks() && G.after == AF_QUIZ ? (G.line_t > 20 ? cursor_to(quiz_at(0) == 0 ? 1 : quiz_at(1) == 0 ? 2 : 3) : 0) : G.line_t == 40 ? RS_BTN_A : 0; break;
    case SC_CATCH: r = catch_bot(); break;
    case SC_SHOW: r = show_bot_pad(); break;
    case SC_PICK: {
        int need = -1;
        /* the ones with the most hearts */
        for (int n = 0; n < G.only && need < 0; n++) {
            int b = -1;
            for (int s = 0; s < SP_COUNT; s++) {
                int in = 0;
                for (int i = 0; i < G.pick_n; i++) in |= G.pick[i] == s;
                if (G.sv.page[s] && !in && (b < 0 || G.sv.half[s] > G.sv.half[b])) b = s;
            }
            if (G.pick_n < G.only) need = b;
        }
        r = cursor_to(need < 0 ? ID_GO : sp[need].area == G.book_area ? need : ID_AREA_NEXT);
        break;
    }
    case SC_JARS: r = G.sv.jar[G.jar] == JAR_READY ? cursor_to(ID_LOOK) : G.sv.jar[G.jar] == JAR_LARVA && !G.sv.fed[G.jar] ? cursor_to(ID_FOOD + (int)(G.t / 100) % 3) : cursor_to(ID_CLOSE); break;
    default: r = tap_a(); break;
    }
    if (rs_option_int("trace", 0) && G.bot_t % 8 == 0) rs_log("trace %d sc=%d r=%04x x=%d y=%d tg=%d/%d stuck=%d fade=%d", (int)G.bot_t, G.scene, r & 0xffff, (int)(G.hx >> 8), (int)(G.hy >> 8), G.tg.kind, G.tg.i, (int)G.bot_stuck, G.fade);
    return (uint16_t)(r < 0 ? 0 : r);
}
void bot_log(void)
{
    if (G.scene == SC_SHOW) {
        const guest *g = &G.sh.s.g[0][G.sh.s.cur[0]];
        rs_log("bot: in a show: cursor %d, wants %d, break %d, species %d, nerve %d, warm %d, held %d, round %d", G.cursor, show_bot(&G.sh.s, 2), G.sh.swapping, g->sp, g->nerve, g->warm, G.sh.s.grip[0], G.sh.s.round);
        for (int i = 0; i < G.nhits; i++) rs_log("bot:   button %d at %d,%d %dx%d", G.hits[i].id, G.hits[i].x, G.hits[i].y, G.hits[i].w, G.hits[i].h);
    }
    rs_log("bot: seconds at the steps: %d %d %d %d %d %d %d; played %d s", at_step[0], at_step[1], at_step[2], at_step[3], at_step[4], at_step[5],
           at_step[6], (int)(G.bot_t / 60));
    for (int a = 1; a < AREA_COUNT; a++) rs_log("bot: area %d: from %d s, its story done at %d s, %d of %d pages", a, at_area[a][0], at_area[a][1], pages_in(a), wd_areas[a].sp_n);
}
