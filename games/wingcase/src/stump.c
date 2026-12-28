/*
 * Wingcase: the stump show's screen (the rules are in show.c): two insects seen from above, the player's below; the other one's posture
 * says what it will do, the buttons say what each move is and which one beats it.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/wingcase/LICENSE.
 */
#include "game.h"
#include <stdio.h>
#include <string.h>

#define CLASH_T 26                                      /* a round: the two moves meet, then mine works, then theirs */
#define MINE_T  34
#define THEIR_T 72
#define ROUND_T 112
#define FALL_T  24                                      /* the beaten move's picture falls away */

typedef struct lay { int ax, ay, fx, fy, mx, my, foe_x, foe_y, me_y, me_x, strip_y, strip_x, strip_w, strip_h, bx, by, bw, bh; } lay;
static guest *cur(int side) { return &G.sh.s.g[side][G.sh.s.cur[side]]; }

static lay layout(void)
{
    lay l;
    if (V.tall) {
        l.bw = V.uw;                                    /* a list, one move a row */
        l.bh = 32;
        l.bx = V.ux0;
        l.by = (V.h - 8 - 32 - 8 - 4 * 32 - 8) & ~7;
        l.strip_x = V.ux0;
        l.strip_w = V.uw;
        l.strip_y = l.by - 32;
        l.strip_h = 24;
        l.me_x = V.ux0;
        l.me_y = l.strip_y - 32;
        l.foe_x = V.ux0;
        l.foe_y = 32;
        l.ax = V.cx;
        l.ay = (l.foe_y + 28 + l.me_y) / 2 - 2;
    } else {
        l.bw = 104;
        l.bh = 32;
        l.bx = V.ux1 - 104;
        l.by = 48;
        l.strip_x = l.bx;
        l.strip_w = 104;
        l.strip_y = 8;
        l.strip_h = 32;
        l.me_x = V.ux0;
        l.me_y = V.h - 32;
        l.foe_x = V.ux0;
        l.foe_y = 8;
        if (V.w < 400) { l.foe_x += 24; l.strip_y = 32; l.strip_h = 24; l.by = 56; }     /* the app's buttons in the top corners */
        l.ax = (V.x0 + l.bx) / 2;
        l.ay = V.h / 2;
    }
    l.fx = l.mx = l.ax;
    l.fy = l.ay - 48;
    l.my = l.ay + 46;
    return l;
}

static int end_y(void) { return V.tall ? 240 : 136; }     /* the last card: under the one who stayed */

/* ---- going on ---- */
static void phase(int p) { G.sh.phase = (uint8_t)p; G.sh.t = 0; G.dirty = 1; }
static void pips(void)
{
    for (int k = 0; k < 2; k++) {
        G.sh.shown_nerve[k] = cur(k)->nerve;
        G.sh.shown_warm[k] = cur(k)->warm;
    }
}
/* does a move of the player's beat the posture? 1: yes; -1: yes, but the suns are short */
static int answer(void)
{
    const show *s = &G.sh.s;
    int r = 0;
    for (int i = 0; i < guest_moves(cur(0)); i++)
        if (show_beats(mv[sp[cur(0)->sp].moves[i]].fam, s->shown[0])) { if (show_can(s, 0, i)) return 1; r = -1; }
    return r;
}
static void choose(void)
{
    show_plan(&G.sh.s);
    for (int k = 0; k < 24 && G.sh.first && G.sh.s.round < 2 && answer() != 1; k++) show_plan(&G.sh.s);     /* the first show begins with ticks */
    pips();
    phase(SP_CHOOSE);
    sound_play(SND_TOCK, -1);
}

void stump_start(int who)
{
    uint8_t h[SH_TEAM];
    foe_def f = foes[who];
    int sky = AREA->sky;
    memset(&G.sh, 0, sizeof G.sh);
    G.sh.who = (uint8_t)who;
    for (int i = 0; i < G.pick_n; i++) h[i] = (uint8_t)(G.sv.half[G.pick[i]] / 2);
    if (who == WHO_NOBODY) {                            /* the stump tour: any three, each guest a little better */
        f.n = 3;
        for (int i = 0; i < 3; i++) {
            int again;
            do {
                f.team[i] = (uint8_t)rs_rng_range(&G.rng, SP_COUNT);
                again = 0;
                for (int j = 0; j < i; j++) again |= f.team[j] == f.team[i];
            } while (again);
        }
        f.hearts = (uint8_t)(G.tour > 8 ? 3 : (G.tour - 1) / 3);
        f.clever = (uint8_t)(G.tour > 6 ? 3 : (G.tour + 1) / 2 - (G.tour > 5));
        sky = SKY_ANY;
    }
    show_start(&G.sh.s, G.pick, h, G.pick_n, f.team, f.n, f.hearts, f.clever, is_night(),
               who == WHO_NOBODY || G.sv.area == AREA_MEADOW ? -1 : G.sv.area, rs_rng_next(&G.rng));
    G.sh.s.sky = (uint8_t)(sky == SKY_ANY ? SKY_RAIN + rs_rng_range(&G.rng, 3) : sky);
    G.sv.shows++;
    G.sh.first = !(G.sv.signs & SIGN_FERN);             /* a line of help each round, until the first show is won */
    for (int i = 0; i < SH_TEAM; i++) G.sv.team[i] = i < G.pick_n ? G.pick[i] : G.sv.team[i];
    scene_go(SC_SHOW);
    big_load(0, G.pick[0]);
    big_load(1, f.team[0]);
    pips();
    phase(SP_ENTER);
}

static void play(int act)
{
    G.sh.was = G.sh.s.cur[0];
    show_round(&G.sh.s, act, &G.sh.r);
    if (act >= ACT_SWAP0) {
        sound_play(SND_SWAP, -1);
        phase(SP_SWAP);
        return;
    }
    phase(SP_PLAY);
}

static void hit_sound(const sh_side *r, int x, int theirs)
{
    static const uint8_t s[4] = {SND_GUARD, SND_HIT_STRENGTH, SND_HIT_DISPLAY, SND_HIT_SPEED};
    sound_play_pitched(r->fam ? s[r->fam] : r->warm > 0 || r->mv == MV_REST ? SND_WARM : SND_GUARD, x, theirs ? RS_PITCH_1 * 11 / 16 : RS_PITCH_1);     /* the other side's: deeper */
}

static void ended(void)
{
    int won = G.sh.s.result == SHOW_WON;
    phase(SP_END);
    if (won) for (int i = 0; i < G.pick_n; i++) add_half(G.pick[i], 1);
    save_store();
    sound_music(won ? "music/win.mod" : "music/lose.mod", 0);
}

void stump_update(void)
{
    stump *S = &G.sh;
    show *s = &S->s;
    lay l = layout();
    S->t++;
    switch (S->phase) {
    case SP_ENTER:
        if (S->t >= 50) choose();
        break;
    case SP_CHOOSE: {
        int id = ui_input();
        if (S->say_t && !--S->say_t) G.dirty = 1;
        if (!S->swapping && (id == 6 || id == -2 || (I.press & (RS_BTN_START | RS_BTN_SELECT)))) {     /* a break: go on, or leave */
            S->swapping = 2;
            G.cursor = 30;
            G.dirty = 1;
            sound_play(SND_PAGE, -1);
            break;
        }
        if (S->swapping == 2) {
            if (id == 30 || id == -2 || (I.press & RS_BTN_START)) { S->swapping = 0; G.cursor = 0; G.dirty = 1; sound_play(SND_BACK, -1); }
            if (id == 31) { S->left = 1; s->result = SHOW_LOST; sound_play(SND_BACK, -1); fade_do(FD_SCENE, -1); }
            break;
        }
        if (S->swapping) {
            if (id == -2 || id == 20) {
                if (cur(0)->nerve > 0) { S->swapping = 0; G.cursor = 0; G.dirty = 1; sound_play(SND_BACK, -1); }
            } else if (id >= 10 && id < 13) {
                int i = id - 10;
                if (cur(0)->nerve <= 0) {               /* after a fly-off: the next one, no round lost */
                    show_send(s, 0, i);
                    big_load(0, cur(0)->sp);
                    S->swapping = 0;
                    G.cursor = 0;
                    sound_play(SND_SWAP, -1);
                    choose();
                } else if (show_can(s, 0, ACT_SWAP0 + i)) {
                    S->swapping = 0;
                    G.cursor = 0;
                    play(ACT_SWAP0 + i);
                }
            }
            break;
        }
        if (id >= 0 && id <= 4) {
            int act = id == 4 ? ACT_REST : id;
            if (show_can(s, 0, act)) { sound_play(SND_CONFIRM, -1); play(act); }
            else {                                      /* say why */
                sound_play(SND_NO, -1);
                S->say = s->grip[0] && mv[sp[cur(0)->sp].moves[act]].fam == FAM_SPEED ? W_HELD : W_TOO_COLD;
                S->say_t = 80;
                G.dirty = 1;
            }
        } else if (id == 5 && s->grip[0]) {
            sound_play(SND_NO, -1);
            S->say = W_HELD_FAST;
            S->say_t = 80;
            G.dirty = 1;
        } else if (id == 5) {
            S->swapping = 1;
            G.cursor = 10;
            G.dirty = 1;
            sound_play(SND_PAGE, -1);
        }
        break;
    }
    case SP_SWAP:
        if (S->t == 18) { big_load(0, cur(0)->sp); S->shown_nerve[0] = (int8_t)(cur(0)->nerve - S->r.s[0].nerve); S->shown_warm[0] = cur(0)->warm; G.dirty = 1; }
        if (S->t >= 44) phase(SP_PLAY);
        break;
    case SP_PLAY: {
        const sh_side *a = &S->r.s[0], *b = &S->r.s[1];
        if (S->t == CLASH_T) {
            if (b->beaten) sound_play(SND_BEATS, -1);
            else if (a->beaten) sound_play(SND_FIZZLE, -1);
        }
        if (S->t == MINE_T) {
            G.dirty = 1;
            if (!a->beaten && a->act < ACT_SWAP0) hit_sound(a, l.mx, 0);
        }
        if (S->t == MINE_T + 14) {
            S->shown_nerve[1] = cur(1)->nerve;
            S->shown_warm[0] = cur(0)->warm;
            if (a->power >= 3) sound_play(SND_LEAF, -1);
        }
        if (S->t == THEIR_T && !b->beaten) hit_sound(b, l.fx, 1);
        if (S->t == THEIR_T) G.dirty = 1;
        if (S->t == THEIR_T + 14) { pips(); }
        if (S->t >= ROUND_T) {
            if (a->out || b->out) { sound_play_pitched(SND_FLYOFF, -1, b->out ? RS_PITCH_1 : RS_PITCH_1 * 5 / 8); phase(SP_OUT); }
            else if (s->result != SHOW_ON) { S->time_up = 1; ended(); }     /* the last round: the calmer side has won */
            else choose();
        }
        break;
    }
    case SP_OUT:
        if (S->t == 50 && S->r.s[0].out && S->r.s[1].out) G.dirty = 1;
        if (S->t < (S->r.s[0].out && S->r.s[1].out ? 100 : 60)) break;
        if (s->result != SHOW_ON) { ended(); break; }
        if (cur(1)->nerve <= 0) {
            show_send(s, 1, show_next(s, 1));
            big_load(1, cur(1)->sp);
        }
        if (cur(0)->nerve <= 0) {
            int left = 0, last = 0;
            for (int i = 0; i < s->n[0]; i++) if (s->g[0][i].nerve > 0) { left++; last = i; }
            if (left > 1) {
                S->swapping = 1;
                G.cursor = 10 + last;
                S->shown_nerve[0] = 0;
                S->shown_nerve[1] = cur(1)->nerve;
                S->shown_warm[1] = cur(1)->warm;
                phase(SP_CHOOSE);
                break;
            }
            show_send(s, 0, last);
            big_load(0, cur(0)->sp);
        }
        choose();
        break;
    default:
        if (s->result == SHOW_WON && S->t == 10) sound_play(SND_NEWPAGE, -1);
        if (S->t > 40 && (I.tap || (I.press & (RS_BTN_A | RS_BTN_B | RS_BTN_START)))) fade_do(FD_SCENE, -1);
        break;
    }
}

/* ---- the paper: names, buttons, the line of words ---- */
static void name_card(int x, int y, int w, const guest *g)
{
    ui_nine(UT_CARD_TL, x, y, w, 24);
    ui_text(x + 6, y + 8, sp[g->sp].name, UC_INK);
}
#define ROW_COST 78                                     /* upright: where the numbers stand, from the row's right end */
static void move_button(const lay *l, int slot, int x, int y)
{
    show *s = &G.sh.s;
    int id = sp[cur(0)->sp].moves[slot], can = show_can(s, 0, slot);
    const mv_def *m = &mv[id];
    ui_nine(can ? UT_BTN0_TL + 9 * (m->fam ? m->fam - 1 : 3) : UT_BTNOFF_TL, x, y, l->bw, l->bh);
    ui_text(x + (V.tall ? 30 : 5), y + (V.tall ? 12 : 4), m->name, can ? UC_INK : UC_INK2);
    int ty = V.tall ? y + 12 : y + l->bh - 15, tx = V.tall ? x + l->bw - ROW_COST : x + 26;
    char b[8];
    int cost = show_cost(s, 0, slot);
    if (cost && !G.sh.first) { snprintf(b, sizeof b, "%d", cost); ui_text(tx, ty, b, UC_INK); }
    if (m->power && G.sh.first) ;                       /* the first show: no numbers, leaves and suns to count */
    else if (m->power) { int p = show_power(s, 0, slot); snprintf(b, sizeof b, "%d", p); ui_text(tx + 20, ty, b, p < m->power ? UC_R2 : UC_INK); }     /* red: seen that */
    else if (cur(0)->last == id + 1 && m->fx != FX_WARM && m->fx2 != FX_WARM) ui_text(tx + 16, ty, wd[W_FX_SEEN], UC_R2);      /* no trick works twice running */
    else ui_text(tx + 16, ty, wd[m->fx == FX_GUARD ? W_FX_GUARD : m->fx == FX_HIDE ? W_FX_HIDE : W_FX_WARM], UC_INK2);
    ui_hit(x, y, l->bw, l->bh, slot);
}
static int trick(const guest *g) { return tr[sp[g->sp].trait].fx == TX_WASPLIKE ? W_TRICK_WASP : W_TRICK_LEAF; }      /* why it did nothing */
/* a beaten move, upright: beside its name the pictures say which one beats it */
static int pair_shown(const sh_side *r) { return V.tall && r->beaten && !r->warded && !r->missed; }
/* the tick on the buttons is a help for the first two shows; then one reads the insect */
static int ticks(void) { return G.sh.who == WHO_FERN || (G.sh.who == WHO_REED && !(G.sv.signs & SIGN_REED)); }
static int note_word(void)
{
    static const uint8_t sky[4] = {0, W_SKY_RAIN, W_SKY_WIND, W_SKY_SUN};
    const show *s = &G.sh.s;
    if (G.sh.say_t) return G.sh.say;
    if (s->round == SH_ROUNDS - 3) return W_LAST_ROUNDS;
    if (show_sky(s, 0)) return show_sky(s, 0) == SKY_SUN && s->moon ? W_SKY_WARM : sky[show_sky(s, 0)];
    if (show_sky(s, 1)) return W_SKY_SOON;
    if (G.sh.first) {                                   /* the first show: one line a round */
        int any = answer();
        if (s->round == (any > 0)) return W_ROUND_NOTE;     /* the tick first, then why */
        if (any > 0) return s->round == 2 ? W_LEAF_NOTE : W_TICK_NOTE;
        return any ? W_SUN_NOTE : W_NOTICK_NOTE;       /* suns are spoken of when they are short */
    }
    if (G.sh.who == WHO_CLOVER && !(G.sv.signs & SIGN_CLOVER) && !s->round) return W_READ_NOTE;
    if (s->shown_n == 2 && !(G.sh.who == WHO_TEASEL ? G.sv.won : G.sv.signs & (G.sh.who == WHO_REED ? SIGN_REED : G.sh.who == WHO_CLOVER ? SIGN_CLOVER : SIGN_MOSS)))
        return W_BLUFF_NOTE;
    return 0;
}
static int sky_note(void) { return G.sh.say_t || G.sh.s.round == SH_ROUNDS - 3 ? 0 : show_sky(&G.sh.s, 0) ? show_sky(&G.sh.s, 0) : show_sky(&G.sh.s, 1); }
void stump_render(void)
{
    stump *S = &G.sh;
    lay l = layout();
    int cw = V.tall ? V.uw : 176;
    G.nhits = 0;
    if (S->phase == SP_END) {
        int won = S->s.result == SHOW_WON, still = 0;
        for (int i = 0; i < S->s.n[1]; i++) still += S->s.g[1][i].nerve > 0;
        int lost = still > 1 ? W_YOU_LOSE_FAR : W_YOU_LOSE, w = V.tall ? V.uw : 208, x = (V.cx - w / 2) & ~7, y = end_y();
        ui_nine(UT_CARD_TL, x, y, w, 96);
        if (ui_width(wd[W_YOU_WIN]) * 2 < w - 8) ui_text2(x + w / 2, y + 14, wd[won ? W_YOU_WIN : lost], won ? UC_G2 : UC_INK2);
        else ui_textc(x + w / 2, y + 16, wd[won ? W_YOU_WIN : lost], won ? UC_G2 : UC_INK2);
        if (S->time_up) ui_textc(x + w / 2, y + 34, wd[W_TIME_UP], UC_INK);
        return;
    }
    name_card(l.foe_x, l.foe_y, cw, cur(1));
    if (cur(0)->nerve > 0 || S->phase == SP_PLAY) name_card(l.me_x, l.me_y, cw, cur(0));
    if (S->phase == SP_PLAY || S->phase == SP_SWAP) {   /* what happens, in two or three words */
        const sh_side *a = &S->r.s[0], *b = &S->r.s[1];
        int me = S->t < THEIR_T && a->act < ACT_SWAP0;
        const sh_side *r = me ? a : b;
        ui_nine(UT_CARD_TL, l.strip_x, l.strip_y, l.strip_w, V.tall ? 24 : 40);
        const char *n = mv[r->mv].name, *x = r->warded ? wd[trick(cur(me ? 1 : 0))] : r->missed ? wd[W_MISSES] : r->beaten ? wd[W_BEATEN] : r->shielded ? wd[W_SHIELDED] : r->tired ? wd[W_SEEN] : (me ? b : a)->beaten && r->power ? wd[W_ONE_MORE] : "";
        int col = r->beaten ? UC_INK2 : me ? UC_G2 : UC_R2;
        if (V.tall && *x) {
            int pair = pair_shown(r) ? 22 : 0;
            char t[48];
            snprintf(t, sizeof t, "%s: %s", n, x);
            ui_textc(l.strip_x + l.strip_w / 2 + pair, l.strip_y + 8, ui_width(t) < l.strip_w - 8 - pair * 2 ? t : x, col);
            if (pair) ui_textc(l.strip_x + 27, l.strip_y + 8, ">", UC_INK2);
        } else ui_textc(l.strip_x + l.strip_w / 2, l.strip_y + 8, n, col);
        if (!V.tall && *x) ui_textc(l.strip_x + l.strip_w / 2, l.strip_y + 22, x, UC_INK2);
        return;
    }
    if (S->phase == SP_OUT) {
        const guest *g = cur(S->r.s[1].out && !(S->r.s[0].out && S->t >= 50) ? 1 : 0);        /* both: one after the other */
        char t[48];
        ui_nine(UT_CARD_TL, l.strip_x, l.strip_y, l.strip_w, V.tall ? 24 : 40);
        snprintf(t, sizeof t, "%s %s", sp[g->sp].name, wd[W_FLIES_HOME]);
        if (V.tall) ui_textc(l.strip_x + l.strip_w / 2, l.strip_y + 8, ui_width(t) < l.strip_w - 8 ? t : wd[W_FLIES_HOME], UC_INK);
        else ui_wrap(l.strip_x + 6, l.strip_y + 5, l.strip_w - 10, t, UC_INK, PITCH);
        return;
    }
    if (S->phase != SP_CHOOSE) return;
    if (S->swapping == 2) {
        ui_nine(UT_CARD_TL, l.strip_x, l.strip_y, l.strip_w, l.strip_h == 24 ? 24 : 40);
        ui_textc(l.strip_x + l.strip_w / 2, l.strip_y + 8, wd[W_PAUSED], UC_INK);
        ui_button(l.bx, l.by, l.bw, 32, 3, wd[W_GO_ON], 30);
        ui_button(l.bx, l.by + 48, l.bw, 32, 5, wd[W_GIVE_UP], 31);
        return;
    }
    if (!G.pad_used) ui_button(l.me_x + cw - 32, l.me_y, 32, 24, 5, wd[W_SHOW_MENU], 6);      /* (the pad has B and Start) */
    if (S->swapping) {
        int out = cur(0)->nerve <= 0, y = l.by;
        ui_nine(UT_CARD_TL, l.strip_x, l.strip_y, l.strip_w, l.strip_h == 24 ? 24 : 40);
        ui_textc(l.strip_x + l.strip_w / 2, l.strip_y + 8, wd[W_WHO_NEXT], UC_INK);
        for (int i = 0; i < S->s.n[0]; i++) {
            const guest *g = &S->s.g[0][i];
            int ok = g->nerve > 0 && i != S->s.cur[0];
            int w = V.tall ? V.uw : 104;
            ui_nine(ok ? UT_BTN3_TL : UT_BTNOFF_TL, l.bx, y, w, 32);
            if (V.tall) ui_text(l.bx + 24, y + 7, sp[g->sp].name, ok ? UC_INK : UC_INK2);
            if (ok) ui_hit(l.bx, y, w, 32, 10 + i);
            y += V.tall ? 32 : 40;
        }
        if (!out) ui_button(l.bx, V.tall ? (V.h - 32) & ~7 : V.h - 40, V.tall ? V.uw : 104, 24, 5, wd[W_BACK], 20);
        return;
    }
    int note = note_word();
    if (note) {                                         /* between the two insects */
        int w = (ui_width(wd[note]) + (sky_note() ? 34 : 14) + 7) & ~7, x = (l.ax - w / 2) & ~7, y = (l.ay - 12) & ~7;
        if (x < V.ux0) x = V.ux0;
        ui_nine(UT_CARD_TL, x, y, w, 24);
        ui_textc(x + w / 2 - (sky_note() ? 10 : 0), y + 8, wd[note], UC_INK);
        S->sky_x = (int16_t)(x + w - 23);
        S->sky_y = (int16_t)(y + 4);
    }
    if (V.tall) {
        ui_nine(UT_CARD_TL, l.strip_x, l.strip_y, l.strip_w, 24);
        for (int k = 0; k < 3; k++) ui_textc(l.strip_x + l.strip_w / 2 - 34 + k * 34, l.strip_y + 8, ">", UC_INK2);
    }
    if (!V.tall) {
        ui_nine(UT_CARD_TL, l.strip_x, l.strip_y, l.strip_w, l.strip_h);
        for (int k = 0; k < 3; k++) ui_textc(l.strip_x + l.strip_w / 2 - 25 + k * 25, l.strip_y + l.strip_h / 2 - 4, ">", UC_INK2);
    }
    int n = guest_moves(cur(0));
    for (int i = 0; i < n; i++)
        move_button(&l, i, l.bx, l.by + i * l.bh);
    int ry = V.tall ? l.by + 4 * l.bh + 8 : V.h - 56, others = 0, half = (V.uw / 2 - 4) & ~7;
    for (int i = 0; i < S->s.n[0]; i++) others += i != S->s.cur[0] && S->s.g[0][i].nerve > 0;      /* (held fast: it says so) */
    if (V.tall) {
        ui_button(l.bx, ry, others ? half : V.uw, 32, 3, wd[W_REST], 4);
        if (others) ui_button(V.ux1 - half, ry, half, 32, S->s.grip[0] ? 4 : 5, wd[W_SWAP], 5);
    } else {
        ui_button(l.bx, ry, 104, 24, 3, wd[W_REST], 4);
        if (others) ui_button(l.bx, ry + 24, 104, 24, S->s.grip[0] ? 4 : 5, wd[W_SWAP], 5);
    }
}

/* ---- the picture ---- */
static int fam_icon(int f) { return f == FAM_STRENGTH ? SPR_FAM_STRENGTH : f == FAM_DISPLAY ? SPR_FAM_DISPLAY : f == FAM_SPEED ? SPR_FAM_SPEED : SPR_FAM_REST; }

/* where an insect stands in frame t of its own move: a shove goes forward, a display swells, a dash runs round */
static void motion(const sh_side *r, int t, int dir, int *x, int *y, int *frame)
{
    if (t < 0 || t >= 34) return;
    int k = t < 17 ? t : 34 - t;
    if (r->beaten) { *x += (t & 2) - 1; return; }
    switch (r->fam) {
    case FAM_STRENGTH: *y -= dir * k * 2; *frame = 2; break;
    case FAM_DISPLAY: *frame = 2; *x += (t / 3 & 1); break;
    case FAM_SPEED: *x += (t < 17 ? k : -k) * 3; *y -= dir * k; *frame = t & 1; break;
    default: *y += bob(t, 12, 1); break;
    }
}
static void shaken(const sh_side *by, int t, int *x) { if (by->power && t >= 12 && t < 34) *x += (t & 2) ? 2 : -2; }

void stump_draw(void)
{
    stump *S = &G.sh;
    lay l = layout();
    pic_set(100);
    rs_bg_scroll(RS_BG3, -(l.ax - 112), -(l.ay - 112));
    rs_bg_scroll(RS_BG4, 0, 0);
    int mx = l.mx, my = l.my, fx = l.fx, fy = l.fy, mf = G.t / 30 & 1, ff = G.t / 34 & 1, t = S->t, mine = 1, theirs = 1;
    const sh_side *a = &S->r.s[0], *b = &S->r.s[1];
    if (S->phase == SP_ENTER) { my += (50 - t) * 3; fy -= (50 - t) * 3; mf = ff = t / 3 & 1; }
    if (S->phase == SP_SWAP) { my += t < 18 ? t * 8 : (44 - t) * 5; mf = t / 3 & 1; }
    if (S->phase == SP_PLAY) {
        if (a->act < ACT_SWAP0) motion(a, t - MINE_T, 1, &mx, &my, &mf);
        shaken(a, t - MINE_T, &fx);
        motion(b, t - THEIR_T, -1, &fx, &fy, &ff);
        shaken(b, t - THEIR_T, &mx);
        if (t < (a->beaten ? THEIR_T : b->beaten ? CLASH_T + FALL_T : CLASH_T + 8)) {       /* the two moves meet in the middle: the beaten one falls, the other stays */
            int k = t < 16 ? t : 16, my_i = l.my - 20 - k * 2, th_i = l.fy + 4 + k * 2, d = t < CLASH_T ? 0 : t - CLASH_T, won = t < CLASH_T ? 0 : bob(t, 16, 2);
            if (a->act < ACT_SWAP0 && (a->beaten ? d < FALL_T : t < CLASH_T + 8)) spr(fam_icon(a->fam), l.ax - 18 - (a->beaten ? d * 2 : 0), my_i + (a->beaten ? d : b->beaten ? won : 0), 3, 0);
            if (b->beaten ? d < FALL_T : a->beaten || t < CLASH_T + 8) spr(fam_icon(b->fam), l.ax + 2 + (b->beaten ? d * 2 : 0), th_i + (b->beaten ? d : a->beaten ? won : 0), 3, 0);
        }
        if (pair_shown(t < THEIR_T && a->act < ACT_SWAP0 ? a : b)) {      /* on the strip: what beat it */
            const sh_side *r = t < THEIR_T && a->act < ACT_SWAP0 ? a : b;
            spr(fam_icon((r == a ? b : a)->fam), l.strip_x + 6, l.strip_y + 3, 3, 0);
            spr(fam_icon(r->fam), l.strip_x + 32, l.strip_y + 3, 3, 0);
        }
        for (int k = 0; k < 2; k++) {                   /* sparks where a move lands, a shield where it does not */
            const sh_side *r = k ? b : a;
            int u = t - (k ? THEIR_T : MINE_T), tx = k ? l.mx : l.fx, ty = k ? l.my : l.fy;
            if (u < 10 || u > 34 || r->beaten || r->act >= ACT_SWAP0) continue;
            if (r->power) for (int i = 0; i < r->power && i < 5; i++) spr(SPR_NERVE, tx - 20 + i * 10, ty - 8 - (u - 10) - (i & 1) * 4, 3, 0);
            else if (r->fam == FAM_CALM) { for (int i = 0; i < 3; i++) spr(r->warm > 0 ? SPR_WARM : SPR_SPARKLE, (k ? l.fx : l.mx) - 18 + i * 14, (k ? l.fy : l.my) + 8 - (u - 10), 3, 0); }
        }
    }
    if (S->phase == SP_OUT) {
        if (a->out) { my += t * t / 14; mx += t * 2; mf = t / 2 & 1; }
        if (b->out) { fy -= t * t / 14; fx -= t * 2; ff = t / 2 & 1; }
    }
    if (S->phase == SP_END) {
        int won = S->s.result == SHOW_WON;
        mine = won;
        theirs = !won;
        mf = ff = (t / 20 & 1) ? 2 : 0;
        mx = fx = l.ax;                                 /* the one who stayed, in the middle of the stump; the winner's hop */
        my = (V.tall ? l.ay : 76) - (t % 40 < 16 ? bob(t % 40, 16, 6) : 0);
        fy = V.tall ? l.ay : 76;
        for (int i = 0; won && i < 8; i++) spr(SPR_PETAL + ((t / 8 + i) & 1), V.x0 + (i * 61 + t) % V.w, (i * 97 + t * 2) % V.h, 3, 0);
        int cx = V.cx - G.pick_n * 20;
        for (int i = 0; i < G.pick_n; i++) {
            int y = end_y() + 46;
            spr_field(G.pick[i] * 4 + (t / 20 & 1), cx + i * 40 + 12, y, 3, 0);
            heart_pips(cx + i * 40 + 5, y + 20, G.sv.half[G.pick[i]]);
        }
    }
    if (S->phase == SP_CHOOSE && !S->swapping && sky_note() && S->sky_x)       /* the weather: now, or coming */
        spr(SPR_SKY_SUN + (sky_note() == SKY_RAIN ? SPR_SKY_RAIN - SPR_SKY_SUN : sky_note() == SKY_WIND ? SPR_SKY_WIND - SPR_SKY_SUN : 0), S->sky_x, S->sky_y - (show_sky(&S->s, 0) ? bob(G.t, 24, 2) : 0), 3, 0);
    if (S->phase == SP_CHOOSE && !S->swapping) {        /* the posture: what it is about to do */
        const show *s = &S->s;
        int x = l.ax + 34, y = l.fy - 24 + bob(G.t, 40, 1);
        if (s->shown[0] == FAM_DISPLAY && s->shown_n == 1) ff = 2;
        if (s->shown[0] == FAM_STRENGTH && s->shown_n == 1) fy += 4 + (G.t / 8 & 1);
        if (s->shown[0] == FAM_SPEED && s->shown_n == 1) fx += (G.t / 4 & 1);
        for (int i = 0; i < s->shown_n; i++) spr(fam_icon(s->shown[i]), x + i * 18, y, 3, 0);
        /* the buttons: what each move is, what it costs, and a tick on the ones that beat the posture */
        int n = guest_moves(cur(0)), hand = S->first && !s->round && !G.pad_used && t > 30;
        for (int i = 0; i < n; i++) {
            int bx = l.bx, by = l.by + i * l.bh, nx = V.tall ? bx + l.bw - ROW_COST - 26 : bx;       /* the numbers' place */
            const mv_def *m = &mv[sp[cur(0)->sp].moves[i]];
            int iy = V.tall ? by + 8 : by + l.bh - 19;
            int here = S->first && !answer() && (m->fx == FX_GUARD || m->fx == FX_HIDE);    /* no tick: this one helps */
            spr(fam_icon(m->fam), bx + (V.tall ? 8 : 5), iy - (here ? bob(G.t, 24, 2) : 0), 3, 0);
            int cost = show_cost(s, 0, i), p = show_power(s, 0, i);
            if (S->first) {
                if (cost > cur(0)->warm) warm_pips(nx + 26, iy + 4, cur(0)->warm, cost);      /* the suns it lacks */
                else if (m->power) nerve_pips(nx + 26, iy + 4, p, p > m->power ? p : m->power, 0);
            } else {
                if (cost) spr(SPR_WARM, nx + 33, iy + 4, 3, 0);
                if (m->power) spr(SPR_NERVE, nx + 53, iy + 4, 3, 0);
            }
            if (hand && show_beats(m->fam, s->shown[0]) && show_can(s, 0, i)) {      /* the very first choice: a hand taps it */
                spr(SPR_FINGER, bx + l.bw - 44, by + 15 - (t / 20 & 1) * 3, 3, 0);
                hand = 0;
            }
            for (int k = 0; k < s->shown_n && ticks(); k++)
                if (show_beats(m->fam, s->shown[k]) && show_can(s, 0, i)) spr(SPR_TICK, bx + l.bw - 20, iy - 2 - (S->first ? bob(G.t, 24, 2) : 0), 3, 0);
        }
        {                                               /* the rule, always in sight */
            static const uint8_t f[4] = {FAM_STRENGTH, FAM_DISPLAY, FAM_SPEED, FAM_STRENGTH};
            int st = V.tall ? 34 : 25, x0 = l.strip_x + l.strip_w / 2 - st * 3 / 2 - 8;
            for (int k = 0; k < 4; k++) spr(fam_icon(f[k]), x0 + k * st, l.strip_y + l.strip_h / 2 - 9, 3, 0);
        }
    }
    if (S->phase == SP_CHOOSE && S->swapping == 1) {
        int y = l.by;
        for (int i = 0; i < S->s.n[0]; i++) {
            const guest *g = &S->s.g[0][i];
            spr_field(g->sp * 4, l.bx + 5, y + 7, 3, 0);
            nerve_pips(l.bx + 24, y + 19, g->nerve, g->nerve_max, 0);
            y += V.tall ? 32 : 40;
        }
        if (cur(0)->nerve <= 0) mine = 0;
    }
    if (S->phase != SP_END) {
        int x = l.foe_x + (V.tall ? V.uw : 176);
        int bl = S->phase == SP_PLAY && (t & 4), foe_w = (cur(1)->nerve_max > 7 ? cur(1)->nerve_max : 7) * 9, my_w = (cur(0)->nerve_max > 7 ? cur(0)->nerve_max : 7) * 9;
        nerve_pips(l.foe_x + 6, l.foe_y + 26, S->shown_nerve[1], cur(1)->nerve_max, bl && t > MINE_T && a->power);
        warm_pips(l.foe_x + 6 + foe_w + 6, l.foe_y + 26, S->shown_warm[1], SH_WARM_MAX);
        if (mine) {
            nerve_pips(l.me_x + 6, l.me_y - 10, S->shown_nerve[0], cur(0)->nerve_max, bl && t > THEIR_T && b->power);
            warm_pips(l.me_x + 6 + my_w + 6 + (S->say_t > 50 ? (S->say_t & 4) - 2 : 0), l.me_y - 10, S->shown_warm[0], SH_WARM_MAX);
        }
        for (int i = 0, k = 0; i < S->s.n[1]; i++) if (i != S->s.cur[1]) spr(S->s.g[1][i].nerve > 0 ? SPR_NERVE : SPR_NERVE + 2, x - 14 - ++k * 9, l.foe_y + 8, 3, 0);
    }
    if (mine) dyn(0, mf * 64, mx - 32, my - 32, 64, 64, 2, 0);
    if (theirs) dyn(1, ff * 64, fx - 32, fy - 32, 64, 64, 2, RS_SPR_VFLIP);
}
