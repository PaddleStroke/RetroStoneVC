/*
 * Moose Curling: the game flow (the title with the rival to meet and players 2-4 joining, play, game over, pause), input,
 * sound, save RAM, options, save states and the test hooks.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/moosecurling/LICENSE.
 *
 * The house flow (docs/art-direction.md, "Title and players"): the title is the only menu. Pads 2-4 join with A
 * (B leaves); P1 starts at once with A (or an extra START INPUT); one press on the game-over panel (hu_over_back)
 * goes BACK TO THE TITLE, with the same players. Alone, Left and Right on the title choose the rival, up to the first one
 * not beaten yet: the ladder is remembered.
 *
 * Touch (rs_game.touch_native, docs/spec.md "Touch"; DESIGN.md "Controls"): a tap on the title starts (on its sides: the
 * rival; on a free place: a friend plays on the same phone, each in turn), a tap on the game-over panel goes back. In play
 * a finger drags the target (a tap puts it there), the round button on the left turns the curl over, the one on the right
 * (or the stone itself) is held for the throw; while the stone slides, a finger that rubs or taps anywhere sweeps.
 *
 * Options (--opt key=value on the desktop runners):
 *   bot=N          the bot plays players 1..N (bot.c); botlevel=0..2; botruns=N runs; botstop=S: from S points on it throws short
 *   seed=N         a fixed run (default: from the frame of the first press)
 *   players=N      start with N players joined (1..4);  ready=1  skip the title;  touch=1  the touch buttons
 *   rung=N         a run starts at rival N (from 0);  couch=1  the friends share this phone (with players=N)
 *   title=1        stay on the title whatever bot and ready say (the launcher's card)
 *   dump=1         log the final state at exit (tests); music=0, sound=0
 */
#include "game.h"
#include "assets.h"
#include "house_ui.h"
#include "house_audio.h"
#include <stdio.h>
#include <string.h>

/* A held is the throw, then A (or B, Left, Right) sweeps; B, X, Y, L, R turn the curl over; Select (or Start in a run) pauses */
#define FLIP_BUTTONS  (RS_BTN_B | RS_BTN_X | RS_BTN_Y | RS_BTN_L | RS_BTN_R)
#define SWEEP_BUTTONS (RS_BTN_A | RS_BTN_B | RS_BTN_X | RS_BTN_Y | RS_BTN_LEFT | RS_BTN_RIGHT)
#define START_INPUTS  (RS_BTN_B | RS_BTN_Y | RS_BTN_UP | RS_BTN_START)       /* (X: a friend more) */

static int opt_bot, opt_botlevel, opt_botstop, opt_botruns, opt_rung, opt_seed_fixed, opt_music, opt_sound;
static uint32_t opt_seed;
static world W;
static int st, st_t, paused, new_best, runs_done;
static int run_best;                          /* the record when the run started (a replay never sees a newer one) */
static int rung, reached;                     /* the title's rival, the last one it offers */
static int touch, couch;                      /* player 1 last used a finger, not a pad; the friends share this phone */
enum { F_NONE, F_AIM, F_THROW, F_RUB };
static int finger[RS_TOUCH_MAX];              /* what each finger does (F_*) */
static int fx0[RS_TOUCH_MAX], fy0[RS_TOUCH_MAX];    /* the target when it went down; or where it last made a stroke */
static int learnt, fast_t;                    /* the hints: HINT_* no longer needed; frames of the rival's throws run faster */
static int hurry_t;                           /* frames since the rival was last hurried (large: long ago) */
static view V;                                /* what draw.c shows; its buttons */
static int music;                             /* the tune playing: 0 none, 1 the calm one, 2 the hurried one */
static uint32_t state_hash = 2166136261u;
static int16_t snd_buf[HA_RATE / 2];          /* start-up scratch (state_audit.txt) */

/* ---- save RAM: the best score, the ladder (house convention: checked, versioned, committed at each game over) -------------- */
typedef struct save_data {
    char magic[4];
    uint8_t version, pad[3];
    uint16_t best, best_multi;
    uint32_t runs;
    uint16_t medals[4];
    uint16_t reached;                         /* the first rival not beaten yet (RIVALS: all beaten) */
    uint16_t ends_won;
    uint16_t sum;
} save_data;
#define SAVE_VERSION 2
static save_data SV;
static const char MAGIC[5] = "MOOS";      /* 4 letters of the game (tools/new_game.py) */

static uint16_t save_sum(const save_data *s)
{
    const uint8_t *p = (const uint8_t *)s;
    uint16_t sum = 0x5153;
    for (size_t i = 0; i < offsetof(save_data, sum); i++) sum = (uint16_t)(sum * 31 + p[i]);
    return sum;
}

static void save_load(void)
{
    memcpy(&SV, rs_sram(), sizeof SV);
    if (memcmp(SV.magic, MAGIC, 4) || (SV.version != 1 && SV.version != SAVE_VERSION) || SV.sum != save_sum(&SV)) {
        memset(&SV, 0, sizeof SV);
        memcpy(SV.magic, MAGIC, 4);
    }
    if (SV.version == 1) {                      /* two ends could be lost: the bests do not compare, the ladder stays */
        SV.best = 0;
        memset(SV.medals, 0, sizeof SV.medals);
    }
    SV.version = SAVE_VERSION;
}

static void save_store(void)
{
    SV.sum = save_sum(&SV);
    memcpy(rs_sram(), &SV, sizeof SV);
    rs_sram_commit();
}

/* ---- sound: the game's own sounds (the house synthesiser), then the house set -------------------------------------- */
static void sound_init(void)
{
    ha_synth s;
    ha_begin(&s, snd_buf, HA_RATE / 2, 0x5eed1234u);
    ha_hiss(&s, 0, 220, 40, 4);                         /* granite on pebbled ice: a long low growl, played over itself */
    ha_tone(&s, 0, 92, 84, 220, 16, 0);
    ha_store(&s, SFX_RUMBLE, 220);
    ha_hiss(&s, 0, 70, 52, 1);                          /* the broom: there and back */
    ha_hiss(&s, ha_ms(74), 60, 34, 2);
    ha_store(&s, SFX_BROOM, 140);
    ha_tone(&s, 0, 1250, 1180, 90, 60, 14);             /* two stones: a hard, bright clack, the weight under it */
    ha_tone(&s, 0, 2140, 2050, 60, 34, 9);
    ha_tone(&s, 0, 240, 170, 120, 52, 30);
    ha_hiss(&s, 0, 14, 40, 0);
    ha_store(&s, SFX_KNOCK, 130);
    ha_hiss(&s, 0, 220, 60, 3);                         /* into the snowbank */
    ha_tone(&s, 0, 140, 70, 140, 44, 50);
    ha_store(&s, SFX_BANK, 225);
    ha_tone(&s, 0, 1568, 1568, 300, 40, 90);            /* a stone counts: a cow bell far away */
    ha_tone(&s, 0, 2349, 2349, 200, 20, 50);
    ha_store(&s, SFX_BELL, 280);
    for (int k = 0; k < 14; k++)                        /* the audience: mittens */
        ha_hiss(&s, ha_ms(6 + k * 17 + (k * 7) % 11), 26, 20 + (k * 5) % 14, 2);
    ha_store(&s, SFX_CLAP, 262);
    ha_tone(&s, 0, 150, 215, 170, 58, 0);               /* the moose: a proud, silly honk */
    ha_tone(&s, 0, 300, 430, 170, 30, 0);
    ha_tone(&s, ha_ms(150), 215, 165, 210, 58, 130);
    ha_tone(&s, ha_ms(150), 430, 330, 210, 30, 100);
    ha_store(&s, SFX_MOOSE, 340);
    ha_tone(&s, 0, 660, 660, 26, 34, 10);               /* the mark climbs: ticks, higher and higher */
    ha_store(&s, SFX_TICK, 30);
    ha_tone(&s, 0, 420, 300, 110, 60, 24);              /* the fisherman's tub */
    ha_tone(&s, 0, 840, 640, 50, 26, 10);
    ha_store(&s, SFX_WOOD, 120);
    ha_init(SFX_HOUSE);                                 /* HA_CONFIRM, HA_PAUSE, HA_MEDAL, HA_GAMEOVER... */
    ha_sound_on(opt_sound);
}

/* the tune: the calm waltz; faster, with brushes, for the last rivals */
static void music_update(void)
{
    int want = st != ST_PLAY || !W.ladder || W.rung < RIVALS - 2 ? 1 : 2;
    if (!opt_music) want = 0;
    if (want == music) return;
    if (music) ha_music(NULL, 0);
    if (want) ha_music(want == 2 ? "music/hurry.mod" : "music/tune.mod", 1);
    music = want;
}

/* ---- flow ----------------------------------------------------------------------------------------------------------- */
static void go(int s) { st = s; st_t = 0; }

static void new_run(int state)
{
    uint32_t seed = opt_seed_fixed ? opt_seed : opt_seed ^ (uint32_t)rs_frame_count() * 2654435761u;
    world_init(&W, hu_players(), rung, seed);
    new_best = 0;
    run_best = SV.best;
    go(state);
}

static int is_bot(int p) { return p < opt_bot; }

/* ---- the fingers --------------------------------------------------------------------------------------------------------- */
static void buttons_layout(void)
{
    int o = rs_screen_origin_x(), x0 = rs_screen_visible_x0() - o, x1 = rs_screen_visible_x1() - o;
    int y = rs_screen_bottom() - (rs_screen_height() > RS_SCREEN_H ? 62 : HU_BUTTON_DY);
    hu_button_at(&V.turn, x0 + HU_BUTTON_DX, y);
    hu_button_at(&V.push, x1 - HU_BUTTON_DX, y);
}

#define HURRY_SLIP 30                           /* frames after it: a press that still meant the rival does not throw */
static int near(int x, int y, int cx, int cy, int r) { return x > cx - r && x < cx + r && y > cy - r && y < cy + r; }

/* the fingers, every update, whoever's turn it is; 1: a finger is down */
static int touch_update(input *in)
{
    int down = 0, aim = st == ST_PLAY && !paused && W.phase == PH_AIM;
    unsigned taken = 0;
    buttons_layout();
    V.curl = !W.ladder || W.rung > 0 || (learnt & HINT_THROW);
    if (!aim || !V.curl) hu_button_drop(&V.turn);
    else if (hu_button_update(&V.turn, 0, &taken)) in->flip = 1;
    if (!aim) hu_button_drop(&V.push);
    else hu_button_update(&V.push, 0, &taken);
    for (int i = 0; i < RS_TOUCH_MAX; i++) {
        const rs_touch_point *t = rs_touch(i);
        if (t && t->pressed) touch = 1;
        if (!t || st != ST_PLAY || paused) { finger[i] = F_NONE; continue; }
        int x = t->x - rs_screen_origin_x(), y = t->y - rs_screen_origin_y();
        down |= t->down;
        if (t->pressed) {
            finger[i] = F_NONE;
            if (W.phase == PH_ENTER) in->a = 1;
            if (W.phase == PH_AIM) {
                finger[i] = F_AIM, fx0[i] = W.tx, fy0[i] = W.ty;
                if (V.turn.fingers >> i & 1 || (world_human(&W) && hurry_t < HURRY_SLIP)) finger[i] = F_NONE;
                else if (V.push.fingers >> i & 1 || near(x, y + draw_cam(), TEE_X, START_Y + 16, 38)) finger[i] = F_THROW;   /* (or the stone itself) */
            }
            if (W.phase == PH_SLIDE || W.phase == PH_WINDUP) finger[i] = F_RUB, in->stroke = 1, fx0[i] = x, fy0[i] = y;
        } else if (finger[i] == F_AIM && W.phase == PH_AIM) {
            if (t->moved) in->set = 1, in->tx = fx0[i] + t->x - t->x0, in->ty = fy0[i] + t->y - t->y0;
            else if (t->tap && x >= LANE_L && x <= LANE_R) in->set = 1, in->tx = x, in->ty = y + draw_cam();
        } else if (t->down && W.phase == PH_SLIDE) {            /* it rubs: a stroke every 16 px of its way */
            int dx = x - fx0[i], dy = y - fy0[i];
            if (finger[i] != F_RUB) finger[i] = F_RUB, fx0[i] = x, fy0[i] = y;
            else if (dx * dx + dy * dy > 16 * 16) in->stroke = 1, fx0[i] = x, fy0[i] = y;
        }
        if (finger[i] == F_THROW && t->down && W.phase == PH_AIM) in->a = 1;
        if (!t->down) finger[i] = F_NONE;
    }
    if (rs_pad(0)) touch = 0;
    return down;
}

/* the pad of the one whose turn it is (friends on one phone: the first pad is everybody's) */
static void pad_input(int p, input *in)
{
    int port = hu_player_pad(p);
    uint16_t b = rs_pad(port) | (couch ? rs_pad(0) : 0), pr = rs_pad_pressed(port) | (couch ? rs_pad_pressed(0) : 0);
    in->dx = ((b & RS_BTN_RIGHT) != 0) - ((b & RS_BTN_LEFT) != 0);
    in->dy = ((b & RS_BTN_DOWN) != 0) - ((b & RS_BTN_UP) != 0);
    in->a |= W.phase == PH_ENTER ? (pr & (RS_BTN_A | RS_BTN_B)) != 0 : (b & RS_BTN_A) != 0;
    in->flip |= (pr & FLIP_BUTTONS) != 0;
    in->stroke |= (pr & SWEEP_BUTTONS) != 0;
}

static void game_over(void)
{
    static const int medals[4] = MEDAL_SCORES;
    int m = W.ladder && world_beaten(&W) ? hu_medal_of(W.total, medals) : 0;
    SV.runs++;
    if (m) SV.medals[m - 1]++;
    if (W.ladder && W.total > run_best) { run_best = W.total; new_best = 1; }
    if (W.ladder && W.total > SV.best) SV.best = (uint16_t)(W.total > 9999 ? 9999 : W.total);
    save_store();
    if (W.ladder) rung = W.rung < reached ? W.rung : reached;   /* the title offers the same rival again */
    runs_done++;
    rs_log("run %d over at frame %u: score %d (best %d), rung %d, %d s", runs_done, rs_frame_count(), W.total, SV.best, W.rung, W.t / SEC);
    ha_play(W.ladder ? HA_GAMEOVER : HA_CONFIRM);
    if (m || !W.ladder) ha_play(HA_MEDAL);
    go(ST_OVER);
}

static void sounds(void)
{
    const stone *c = W.cur >= 0 ? &W.k.s[W.cur] : NULL;
    int x = W.k.ev_x;
    if (W.phase == PH_SLIDE && c && c->state == SS_MOVE && W.pt % 9 == 1) {
        int v = (int)(-(c->vy + (c->vy >> 1)) >> 16);           /* the growl: louder when it is fast */
        ha_play_slot(SFX_RUMBLE, v > 50 ? 50 : v < 8 ? 8 : v, PX(c->x), 0);
    }
    if (W.ev & EV_CHARGE && W.charge % 8 == 1 && world_human(&W))
        ha_play_pitched(SFX_TICK, 44, TEE_X, 0x0c00 + charge_dist(W.charge) * 6, 0);
    if (W.ev & EV_FLIP && world_human(&W)) ha_play(HA_SELECT);
    if (W.ev & EV_THROW) ha_play_slot(SFX_HOUSE + HA_SWISH, 40, TEE_X, 0);
    if (W.ev & EV_STROKE) ha_play_pitched(SFX_BROOM, 56, x ? PX(c->x) : TEE_X, W.strokes & 1 ? 0x1000 : 0x1180, 0);
    if (W.ev & EV_KNOCK) {
        int v = W.k.ev_v * 2 + 34;
        ha_play_slot(SFX_KNOCK, v > HA_VOL_CRASH ? HA_VOL_CRASH : v, x, 1);
        if (W.k.ev_v > 36) hu_shake(2, 8);
    }
    if (W.ev & EV_POST) ha_play_slot(SFX_WOOD, 80, x, 0);
    if (W.ev & (EV_BANK | EV_OUT)) ha_play_slot(SFX_BANK, 70, x, 0);
    if (W.ev & EV_COUNT) {
        static const uint16_t pitch[5] = {0x1000, 0x11f6, 0x142a, 0x17f9, 0x1ae9};
        ha_play_pitched(SFX_BELL, HA_VOL_ACTION, TEE_X, W.ladder && W.count_side ? 0x0800 : pitch[(W.count_i - 1) % 5], 1);
    }
    if (W.ev & EV_BULL) ha_play(HA_MEDAL);
    if (W.ev & EV_WIN) { ha_play_slot(SFX_MOOSE, 76, TEE_X, 1); ha_play_slot(SFX_CLAP, 80, TEE_X, 0); }
    if (W.ev & EV_LOSE) { ha_play(HA_THUD); hu_shake(3, 12); }
}

static void one_step(const input *in)
{
    world_step(&W, in);
    draw_events(&W);
    sounds();
    if (W.ev & EV_WIN && W.ladder) {            /* one rival beaten: the ladder remembers it at once */
        if (W.rung + 1 > SV.reached) SV.reached = (uint16_t)(W.rung + 1 > RIVALS - 1 ? RIVALS - 1 : W.rung + 1);
        if (W.total > SV.best) SV.best = (uint16_t)W.total;
        if (SV.ends_won < 65535) SV.ends_won++;
        reached = SV.reached > reached ? SV.reached : reached;
        save_store();
    }
    if (W.ev & EV_END) rs_log("end over at frame %u: rung %d, won by %d, %d stones, score %d", rs_frame_count(), W.rung, W.won, W.count_n, W.total);
    for (int i = 0; i < W.k.n; i++) {
        state_hash = (state_hash ^ (uint32_t)W.k.s[i].x) * 16777619u;
        state_hash = (state_hash ^ (uint32_t)W.k.s[i].y) * 16777619u;
    }
    state_hash = (state_hash ^ (uint32_t)(W.total * 77 + W.phase * 7 + W.tx * 3 + W.ty + W.spin)) * 16777619u;
}

static void play_update(input *in, int fingers)
{
    int side = world_side(&W), human = world_human(&W);
    V.fast = 0;
    if (W.phase == PH_COUNT || W.phase == PH_OVER) memset(in, 0, sizeof *in);
    else if (human && !is_bot(side)) {
        pad_input(side, in);
    } else if (W.phase == PH_ENTER && !is_bot(0)) {
        pad_input(0, in);
    } else {
        /* the rival's throw runs three times as fast while a finger is down or A is held */
        V.fast = !human && !is_bot(0) && (fingers || (rs_pad(0) & RS_BTN_A)) && W.pt > 6;
        memset(in, 0, sizeof *in);
    }
    int tx = W.tx, ty = W.ty;
    for (int n = V.fast ? 3 : 1; n > 0 && world_side(&W) == side; n--) {
        if (W.phase != PH_ENTER && W.phase != PH_COUNT && W.phase != PH_OVER) {
            if (!human) bot_decide(&W, &rivals[W.rung < RIVALS ? W.rung : RIVALS - 1], in);
            else if (is_bot(side)) {
                bot_decide(&W, &bot_players[opt_botlevel], in);
                if (opt_botstop && W.total >= opt_botstop) in->a = W.phase == PH_AIM && W.charge < CHARGE_MIN;
            }
        }
        int phase = W.phase;
        one_step(in);
        if (!human) memset(in, 0, sizeof *in);
        if (W.phase != phase && n > 1) break;
    }
    if (human && !is_bot(side)) {
        if (W.phase == PH_AIM && (W.tx != tx || W.ty != ty) && W.pt > 1) learnt |= HINT_AIM;
        if (W.ev & EV_THROW) {                              /* the hold first (a throw far off: once more), then the target */
            int off = W.dist - (START_Y - W.ty);
            if (learnt & HINT_THROW) learnt |= HINT_AIM;
            else if ((off > -60 && off < 40) || W.turn > 0) learnt |= HINT_THROW;
        }
        if (W.strokes >= 5) learnt |= HINT_SWEEP;
    }
    if (V.fast && ++fast_t >= 30) learnt |= HINT_FAST;
    hurry_t = V.fast ? 0 : hurry_t < 1000 ? hurry_t + 1 : hurry_t;
    if (V.fast && W.phase == PH_AIM && world_human(&W)) W.skip = 1;     /* one's own turn now: the A still held does not throw */
    V.stroke_t = W.ev & EV_STROKE ? 0 : V.stroke_t + 1;
    if (W.phase == PH_OVER && W.pt >= PANEL_DELAY) game_over();
}

/* the title: players join and leave (the kit's lobby), P1 chooses the rival and starts */
static void pick(int d)
{
    int to = rung + d;
    if (hu_players() > 1 || to < 0 || to > reached) return;
    rung = to;
    ha_play(HA_SELECT);
}

static void title_update(void)
{
    int ev = hu_title_update(), tx, ty, tap = 0;
    if (rs_touch_tap(&tx, &ty)) {
        tap = draw_title_pick(tx - rs_screen_origin_x(), ty - rs_screen_origin_y());
        if (!tap) ev |= HU_TITLE_START;
        if (tap == 1 || tap == -1) pick(tap);
        if (tap > 1 && tap == hu_players() + 1) { hu_players_set(tap); couch = 1; ev |= HU_TITLE_JOINED; }
        else if (tap > 1 && tap == hu_players() && couch) { hu_players_set(tap - 1); ev |= HU_TITLE_LEFT; }
    }
    ev = hu_title_share(ev, &couch, MAX_PLAYERS);       /* one pad for all: X adds a friend, B takes one away */
    if (hu_players() < 2) couch = 0;
    if (rs_pad_pressed(0) & RS_BTN_LEFT) pick(-1);
    if (rs_pad_pressed(0) & RS_BTN_RIGHT) pick(1);
    if (ev & HU_TITLE_JOINED) ha_play(HA_CONFIRM);
    if (ev & HU_TITLE_LEFT) ha_play(HA_SELECT);
    if (ev & (HU_TITLE_JOINED | HU_TITLE_LEFT)) {
        int t = st_t;
        new_run(ST_TITLE);                      /* the world follows the players */
        st_t = t;
    }
    if ((ev & HU_TITLE_START) || (opt_bot && st_t >= BOT_START)) {
        ha_play(HA_CONFIRM);
        new_run(ST_PLAY);
    }
}

static void game_update(void)
{
    input in = {0};
    if (st == ST_PLAY && W.phase != PH_OVER && (rs_pad_pressed(0) & (RS_BTN_SELECT | RS_BTN_START))) {
        paused = !paused;
        W.charge = 0;                           /* a throw being made is not lost: it starts again */
        ha_play(HA_PAUSE);
    }
    int fingers = touch_update(&in);
    music_update();
    if (paused) return;
    hu_shake_step();
    switch (st) {
    case ST_TITLE:
        title_update();
        break;
    case ST_PLAY:
        play_update(&in, fingers);
        break;
    default: {
        int back = 0;
        if (st_t >= RETRY_LOCK) {
            back = hu_over_back() || rs_touch_tap(NULL, NULL);     /* house rule: back to the title, the only menu */
            if (opt_bot && runs_done < opt_botruns && st_t == RETRY_LOCK + 10) back = 1;
        }
        if (back) {
            ha_play(HA_SELECT);
            new_run(ST_TITLE);
        }
        break;
    }
    }
    st_t++;
}

static void game_draw(void)
{
    V.state = st, V.st_t = st_t, V.best = run_best, V.new_best = new_best, V.paused = paused;
    V.rung = rung, V.reached = reached, V.touch = touch, V.couch = couch;
    int mine = st == ST_PLAY && world_human(&W) && !is_bot(world_side(&W));
    V.hint = mine ? (HINT_AIM | HINT_THROW | HINT_SWEEP) & ~learnt : 0;
    V.rival = !is_bot(0) && (W.turn > 1 || W.rung > W.from);     /* (its first throw is worth watching) */
    if (st == ST_PLAY && !mine && !is_bot(0) && W.ladder && V.rival) V.hint = HINT_FAST & ~learnt;
    draw_frame(&W, &V);
}

static void game_init(void)
{
    rs_screen_zoom(ZOOM_H);                     /* a phone held upright: zoomed, the whole sheet (DESIGN.md) */
    save_load();
    opt_music = rs_option_int("music", 1);
    opt_sound = rs_option_int("sound", 1);
    sound_init();
    draw_init();                                /* hu_init (draw.c) */
    /* the title: P1's start inputs, up to 4 players */
    hu_title_cfg tc = {START_INPUTS, MAX_PLAYERS, HTR(PLAY), NULL, 0};
    hu_title_setup(&tc);
    opt_bot = rs_option_int("bot", 0);
    if (opt_bot > MAX_PLAYERS) opt_bot = MAX_PLAYERS;
    opt_botlevel = rs_option_int("botlevel", 1);
    if (opt_botlevel < 0 || opt_botlevel >= BOT_LEVELS) opt_botlevel = 1;
    opt_rung = rs_option_int("rung", -1);
    if (opt_rung >= RIVALS) opt_rung = RIVALS - 1;
    touch = rs_option_int("touch", rs_screen_height() > RS_SCREEN_H);
    opt_botruns = rs_option_int("botruns", 1);
    opt_botstop = rs_option_int("botstop", 0);
    opt_seed_fixed = rs_option("seed") != NULL;
    opt_seed = (uint32_t)rs_option_int("seed", 0x5eed);
    reached = SV.reached >= RIVALS ? RIVALS - 1 : SV.reached;
    if (opt_rung > reached) reached = opt_rung;
    rung = opt_rung >= 0 ? opt_rung : reached;
    learnt = SV.runs >= 3 ? HINT_AIM | HINT_THROW | HINT_SWEEP | HINT_FAST : 0;    /* the first runs show how */
    hurry_t = 1000;
    int n = rs_option_int("players", 1);
    couch = rs_option_int("couch", 0);
    if (couch && n < 2) n = 2;
    hu_players_set(n > opt_bot ? n : opt_bot > 0 ? opt_bot : 1);
    if (rs_option_int("title", 0)) opt_bot = 0;
    new_run(rs_option_int("ready", 0) && !rs_option_int("title", 0) ? ST_PLAY : ST_TITLE);
}

static void game_shutdown(void)
{
    if (!rs_option_int("dump", 0)) return;
    rs_log("state: st=%d players=%d score=%d pts=%d,%d,%d,%d best=%d runs=%d rung=%d pick=%d reached=%d phase=%d turn=%d "
           "side=%d tx=%d ty=%d spin=%d strokes=%d stones=%d end=%d paused=%d couch=%d learnt=%d t=%d hash=%08x",
           st, W.players, W.total, W.pts[0], W.pts[1], W.pts[2], W.pts[3], SV.best, runs_done, W.rung, rung, reached,
           W.phase, W.turn, world_side(&W), W.tx, W.ty, W.spin, W.strokes, W.turns, W.end, paused, couch, learnt, W.t, state_hash);
}

/* ---- save states: the SDK saves the console; here are the game's objects (tools/state_audit.py checks them) ---- */
#define S(v) rs_state_var("main." #v, &(v), sizeof(v))
static void game_state(void)
{
    S(W); S(st); S(st_t); S(paused); S(new_best); S(runs_done); S(run_best); S(rung); S(reached); S(touch); S(couch);
    S(finger); S(fx0); S(fy0); S(learnt); S(fast_t); S(hurry_t); S(V); S(music); S(state_hash);
    S(opt_bot); S(opt_botlevel); S(opt_rung); S(opt_botstop); S(opt_botruns); S(opt_seed_fixed); S(opt_seed); S(opt_music); S(opt_sound);
    draw_state();
    hu_state();                                 /* the kit, with the title's lobby (who plays, on which pad) */
    ha_state();
}
#undef S

const rs_game *rs_game_main(void)
{
    static const rs_game g = {"Moose Curling", "moosecurling", "0.1.0", game_init, game_update, game_draw,
                              game_shutdown, gm_assets, game_state, draw_state_loaded, 2,
                              RS_SCREEN_W_MAX,      /* widescreen: any width (docs/spec.md "Widescreen") */
                              1};                   /* touch_native: the target, the buttons, the broom, the title's taps */
    return &g;
}
