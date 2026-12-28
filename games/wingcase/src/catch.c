/*
 * Wingcase: the close-up: keep the insect inside the net's ring. Each species moves in its own way and shows what comes next.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/wingcase/LICENSE.
 */
#include "game.h"
#include "house_ui.h"
#include <string.h>

#define Q 256
static int rnd(int n) { return rs_rng_range(&G.rng, n); }
static int field_x(void) { return V.cx - CATCH_W / 2; }
static int field_y(void) { return V.tall ? V.h / 2 - CATCH_H / 2 - 10 : V.h - CATCH_H - 8; }
static int isqrt(int v)
{
    int r = 0, b = 1 << 30;
    while (b > v) b >>= 2;
    for (; b; b >>= 2) {
        if (v >= r + b) { v -= r + b; r = (r >> 1) + b; }
        else r >>= 1;
    }
    return r;
}

static void aim(catching *c, int min, int max)          /* a new place in the field, between min and max px away */
{
    int cx = c->x / Q, cy = c->y / Q;
    for (int k = 0; k < 24; k++) {
        int x = 22 + rnd(CATCH_W - 44), y = 22 + rnd(CATCH_H - 44), d = isqrt((x - cx) * (x - cx) + (y - cy) * (y - cy));
        c->tx = x * Q;
        c->ty = y * Q;
        if (d >= min && d <= max) return;
    }
}

void catch_start(int s, int from)
{
    catching *c = &G.c;
    memset(c, 0, sizeof *c);
    c->sp = (uint8_t)s;
    c->field = (int16_t)from;
    while (!(sp[s].plants >> c->plant & 1)) c->plant++;
    if (from >= 0) c->plant = AREA->plants[G.bugs[from].plant].kind;
    c->petals = CATCH_PETALS;
    c->x = c->tx = CATCH_W / 2 * Q;
    c->y = c->ty = (CATCH_H / 2 - 24) * Q;
    c->rx = CATCH_W / 2 * Q;
    c->ry = (CATCH_H / 2 + 34) * Q;
    c->ring_r = sp[s].ring > CATCH_RING ? sp[s].ring : CATCH_RING;
    c->mt = 40;
    scene_go(SC_CATCH);
}

/* the insect's own way; w: how nervous (0..2, it hurries near the end) */
static void insect_move(catching *c)
{
    const sp_def *d = &sp[c->sp];
    int hard = G.sv.page[c->sp] ? 10 : 8, speed = d->speed * Q / 16 * hard / 8;     /* one met before knows the net */
    int dx = c->tx - c->x, dy = c->ty - c->y, left = isqrt(dx / 8 * (dx / 8) + dy / 8 * (dy / 8)) * 8;
    int go = 0, warn = 16;
    c->wig = 0;
    if (c->mode == 0) {                                 /* it rests, then gets ready where all can see it */
        if (--c->mt <= warn) c->wig = (int16_t)(1 + (c->mt >> 1 & 1));
        if (c->mt > 0) {
            if (d->style == CS_HOVER) { c->y += (bob(c->t, 40, 3) - bob(c->t - 1, 40, 3)) * Q; }
            return;
        }
        c->mode = 1;
        switch (d->style) {
        case CS_CRAWL: aim(c, 30, 90); break;
        case CS_FLUTTER: aim(c, 40, 100); break;
        case CS_HOP: aim(c, 45, 95); break;
        case CS_HOVER: aim(c, 40, 90); break;
        case CS_DART: aim(c, 50, 120); break;
        case CS_PATROL: c->tx = (c->x > CATCH_W / 2 * Q ? 24 : CATCH_W - 24) * Q; c->ty = (30 + rnd(CATCH_H - 60)) * Q; break;
        default: aim(c, 24, 60); break;
        }
        c->face = c->tx < c->x;
        return;
    }
    go = speed;
    if (d->style == CS_FLUTTER) {                       /* up and down on its way */
        c->x += (bob(c->t, 34, 6) - bob(c->t - 1, 34, 6)) * Q / 2;
        c->y += (bob(c->t, 22, 8) - bob(c->t - 1, 22, 8)) * Q / 2;
    }
    if (left <= go) {
        c->x = c->tx;
        c->y = c->ty;
        c->mode = 0;
        c->mt = (int16_t)(d->rest / 2 + rnd(d->rest) + 10);
        if (d->style == CS_SCUTTLE && rnd(3)) c->mt = 17;       /* two or three short runs */
        return;
    }
    c->x += (int)((int64_t)dx * go / left);
    c->y += (int)((int64_t)dy * go / left);
}

#define RING_UP 16                                      /* px over the finger */
#define RING_GO (5 * Q)                                 /* its fastest way in a frame */
static void ring_move(catching *c)
{
    if (I.down) {                                       /* the ring glides to the finger, a little above it: so the insect stays in sight */
        int dx = (I.x - field_x()) * Q - c->rx, dy = (I.y - RING_UP - field_y()) * Q - c->ry, d = isqrt(dx / 8 * (dx / 8) + dy / 8 * (dy / 8)) * 8;
        int go = d / 3 < RING_GO ? d / 3 : RING_GO;
        if (d) { c->rx += (int)((int64_t)dx * go / d); c->ry += (int)((int64_t)dy * go / d); }
        c->rvx = c->rvy = 0;
    } else {
        int ax = !!(I.held & RS_BTN_RIGHT) - !!(I.held & RS_BTN_LEFT), ay = !!(I.held & RS_BTN_DOWN) - !!(I.held & RS_BTN_UP);
        c->rvx += ax * 72;
        c->rvy += ay * 72;
        if (!ax) c->rvx = c->rvx * 3 / 4;
        if (!ay) c->rvy = c->rvy * 3 / 4;
        int m = 3 * Q + 80;
        c->rvx = c->rvx > m ? m : c->rvx < -m ? -m : c->rvx;
        c->rvy = c->rvy > m ? m : c->rvy < -m ? -m : c->rvy;
        c->rx += c->rvx;
        c->ry += c->rvy;
    }
    if (c->rx < 30 * Q) c->rx = 30 * Q;                 /* its beads stay on the screen; the insect never comes nearer than 22 to an edge */
    if (c->ry < 20 * Q) c->ry = 20 * Q;
    if (c->rx > (CATCH_W - 30) * Q) c->rx = (CATCH_W - 30) * Q;
    if (c->ry > (CATCH_H - 32) * Q) c->ry = (CATCH_H - 32) * Q;
}

static void caught(catching *c)
{
    int s = c->sp, is_new = !G.sv.page[s], heart = 0;
    G.sv.catches++;
    if (is_new) G.sv.page[s] = 1;
    heart = add_half(s, 1);
    if (G.sv.step == ST_NETTLES && s == SP_LADYBIRD) { G.sv.step = ST_FERN; G.goal_shown = -1; }
    if (c->field >= 0) bug_done(c->field, 1);
    wish_caught(s);
    page_start(s, is_new, 0, heart);
}

void catch_where(int *x, int *y)
{
    *x = field_x() + G.c.x / Q;
    *y = field_y() + G.c.y / Q;
}

void catch_update(void)
{
    catching *c = &G.c;
    c->t++;
    int sx = field_x() + c->x / Q;
    switch (c->phase) {
    case CP_READY:                                      /* the ring comes; nothing counts yet */
        ring_move(c);
        if (c->t > 50 || I.down || I.held) { c->phase = CP_PLAY; c->t = 0; }
        break;
    case CP_PLAY: {
        ring_move(c);
        insect_move(c);
        int dx = (c->rx - c->x) / Q, dy = (c->ry - c->y) / Q, in = dx * dx + dy * dy <= c->ring_r * c->ring_r;
        if (in != c->in) { c->in = (uint8_t)in; sound_play(in ? SND_RING_IN : SND_RING_OUT, sx); }
        if (in) c->met = 1;
        if (c->petal_fall) c->petal_fall--;
        if (in) {
            if (++c->bead_t >= CATCH_BEAD_T) {
                c->bead_t = 0;
                c->beads++;
                sound_play_pitched(SND_BEAD, sx, RS_PITCH_1 + c->beads * 0x90);
            }
            if (c->beads >= CATCH_BEADS) { c->phase = CP_NET; c->t = 0; sound_play(SND_CAUGHT, sx); sound_music("music/catch.mod", 0); }
        } else if (c->t > 60 && (c->met || G.sv.catches) && ++c->petal_t >= CATCH_PETAL_T) {
            c->petal_t = 0;
            c->petals--;
            c->petal_fall = 40;
            sound_play(SND_PETAL, -1);
            if (c->petals <= 0) {
                c->phase = CP_AWAY;
                c->t = 0;
                G.sv.flown++;
                sound_play(SND_ESCAPED, -1);
            }
        }
        if (I.press & RS_BTN_B) { c->phase = CP_AWAY; c->t = 0; sound_play(SND_FLEE, sx); }
        break;
    }
    case CP_NET:
        c->rx += (c->x - c->rx) / 4;
        c->ry += (c->y - c->ry) / 4;
        if (c->t == 80) caught(c);
        break;
    default:
        if (!sp[c->sp].flies) {                         /* no wings to speak of */
            c->x += (c->x < CATCH_W / 2 * Q ? -1 : 1) * c->t * 16;
            c->y += c->t * 4;
        } else {
            c->x += (c->x < CATCH_W / 2 * Q ? -1 : 1) * c->t * 10;
            c->y -= c->t * 14;
        }
        if (c->t == 70) {
            if (c->field >= 0) bug_done(c->field, 0);
            G.back = SC_WORLD;
            toast(W_ESCAPED, -1);
            fade_do(FD_SCENE, SC_WORLD);
        }
        break;
    }
}

/* the first time: what to do, until one is caught */
void catch_render(void)
{
    if (G.sv.catches) return;
    const char *s = wd[W_KEEP_IN];
    if (G.pad_used) {                                   /* what the pad does here */
        const char *p = wd[W_MOVE_RING];
        int w = (ui_width(p) + 40 + 7) & ~7, x = V.tall ? (V.cx - w / 2) & ~7 : V.ux0, y = (V.tall ? field_y() + CATCH_H + 56 : 64) & ~7;
        if (!V.tall && w > field_x() - V.ux0) { x = (V.cx - w / 2) & ~7; y = V.h - 48; }
        ui_nine(UT_CARD_TL, x, y, w, 24);
        ui_text(x + 32, y + 8, p, UC_INK);
        G.want = (int16_t)(y);
        G.number = (int16_t)x;
    }
    int w = (ui_width(s) + 16 + 7) & ~7, x = (V.cx - w / 2) & ~7, y = (V.tall ? field_y() + CATCH_H + 24 : V.h - 24) & ~7;
    ui_nine(UT_CARD_TL, x, y, w, 24);
    ui_textc(x + w / 2, y + 8, s, UC_INK);
}

/* the 24 beads round the ring: x, y of radius 38 */
static const int8_t bead_x[24] = {0, 10, 19, 27, 33, 37, 38, 37, 33, 27, 19, 10, 0, -10, -19, -27, -33, -37, -38, -37, -33, -27, -19, -10};
void catch_draw(void)
{
    catching *c = &G.c;
    int fx = field_x(), fy = field_y(), ix = fx + c->x / Q, iy = fy + c->y / Q, rx = fx + c->rx / Q, ry = fy + c->ry / Q;
    pic_set(pl_bd[c->plant]);
    mid_load(c->sp);
    /* the flower that counts the chances, large and at the top; a petal on its way down */
    int px = V.cx - 12, py = V.tall ? fy - 56 : 10;
    int f = CATCH_PETALS - c->petals;
    spr(SPR_FLOWER + f, px, py + (c->petal_fall > 30 ? (c->t & 2) - 1 : 0), 3, 0);
    if (c->petal_fall) spr(SPR_PETAL + (c->petal_fall / 8 & 1), px + 18 + bob(c->t, 20, 4), py + 8 + (40 - c->petal_fall), 3, 0);
    if (c->phase == CP_NET) {
        int k = c->t < 8 ? 0 : c->t < 16 ? 1 : 2;
        for (int i = 0; i < 8 && c->t > 10; i++) {
            int r = 8 + (c->t - 10) * 2;
            if (r < 70) spr(SPR_SPARKLE + ((c->t / 4 + i) & 1), rx - 4 + bead_x[i * 3] * r / 38, ry - 4 - bead_x[(i * 3 + 6) % 24] * r / 38, 3, 0);
        }
        if (c->t >= 16) spr_field(c->sp * 4 + (c->t / 12 & 1), rx - 8, ry - 4 - (c->t > 24 ? bob(c->t, 24, 2) : 0), 3, 0);     /* seen through the cloth */
        spr(SPR_NETFALL + k, rx - 24, ry - 24 - (c->t > 24 ? bob(c->t, 24, 2) : 0), 3, 0);
        if (c->t < 16) dyn(0, 0, ix - 16, iy - 16, 32, 32, 2, 0);
        return;
    }
    if (c->phase != CP_AWAY) {
        int show = c->beads + (c->phase == CP_PLAY && c->in && (c->t & 8) && c->beads < CATCH_BEADS - 1 ? 1 : 0);    /* (the last one shines only when it is caught) */
        for (int i = 0; i < CATCH_BEADS; i++)
            if (i < c->beads || i == show - 1) spr(SPR_RINGDOT, rx - 4 + bead_x[i], ry - 4 - bead_x[(i + 6) % 24], 3, 0);
            else if (!(i & 1)) spr(SPR_RINGDOT + 1, rx - 4 + bead_x[i], ry - 4 - bead_x[(i + 6) % 24], 2, 0);
        spr(SPR_RING + (c->in || c->phase == CP_READY ? 1 : 0), rx - 32, ry - 32, 2, 0);
    }
    if (!G.sv.catches && G.pad_used && G.want > 0) hu_glyph(HU_BTN_DPAD, G.number + 10 - hu_ui_x(), G.want + 4, (G.t / 16) & 1, 3);
    if (!G.sv.catches && !c->met && !I.down && c->phase != CP_AWAY && !G.pad_used) {   /* a hand shows the way: from the ring to the insect */
        int k = c->t % 80 < 50 ? c->t % 80 : 50;
        spr(SPR_FINGER, rx + 8 + (ix - rx) * k / 50, ry + 14 + (iy - ry) * k / 50, 3, 0);     /* below the insect, not on it */
    }
    const sp_def *d = &sp[c->sp];
    int air = d->style == CS_FLUTTER || d->style == CS_HOVER || d->style == CS_PATROL || d->style == CS_DART || c->phase == CP_AWAY;
    int fr = c->mode || air ? c->t / (air ? 3 : 6) & 1 : 0;
    int lift = c->mode && d->style == CS_HOP ? 8 : 0;
    if (d->style == CS_DART && !d->flies) fr = c->mode ? c->t / 4 & 1 : 0;
    int wx = c->wig ? (c->wig == 1 ? -1 : 1) : 0;
    dyn(0, fr * 16, ix - 16 + wx, iy - 16 - lift, 32, 32, c->phase == CP_AWAY ? 3 : 1, c->face ? RS_SPR_HFLIP : 0);
    if (c->wig && c->phase == CP_PLAY) spr(SPR_LEAFPUFF + (c->t / 4 % 3), ix - 4, iy + 14, 2, 0);
}
