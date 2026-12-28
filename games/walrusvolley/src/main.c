/*
 * Walrus Volley: the game flow (the title with the rival to meet and players 2-4 joining, play, game over, pause), input,
 * sound, save RAM, options, save states and the test hooks.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/walrusvolley/LICENSE.
 *
 * The house flow (docs/art-direction.md, "Title and players"): the title is the only menu. Pads 2-4 join with A
 * (B leaves); P1 starts at once with A (or an extra START INPUT); one press on the game-over panel (hu_over_back)
 * goes BACK TO THE TITLE, with the same players. Alone, Left and Right on the title choose the rival, up to the first one
 * not beaten yet: the ladder is remembered.
 *
 * Touch (rs_game.touch_native, docs/spec.md "Touch"; DESIGN.md "Controls"): a tap on the title starts (on its sides: the
 * rival; on the second place: a friend plays on the same phone), a tap on the game-over panel goes back. In a match the
 * game draws its own buttons: left and right under one thumb, jump under the other; two friends have three each.
 *
 * Options (--opt key=value on the desktop runners):
 *   bot=N          the bot plays players 1..N (bot.c); botlevel=0..2; botruns=N runs; botstop=S: it stands still from S on
 *   seed=N         a fixed run (default: from the frame of the first press)
 *   players=N      start with N players joined (1..4);  ready=1  skip the title;  touch=1  the touch buttons
 *   rung=N         a run starts at rival N (from 0; 8: the endless rally);  couch=1  player 2 plays on this phone
 *   title=1        stay on the title whatever bot and ready say (the launcher's card)
 *   dump=1         log the final state at exit (tests); music=0, sound=0
 */
#include "game.h"
#include "assets.h"
#include "house_ui.h"
#include "house_audio.h"
#include <stdio.h>
#include <string.h>

/* A (and B, X, Y, Up) jumps, Left and Right run; Select (or Start in a run) pauses */
#define ACT_BUTTONS   (RS_BTN_A | RS_BTN_B | RS_BTN_X | RS_BTN_Y | RS_BTN_UP)
#define START_INPUTS  (ACT_BUTTONS | RS_BTN_START)

static int opt_bot, opt_botlevel, opt_botstop, opt_botruns, opt_rung, opt_seed_fixed, opt_music, opt_sound;
static uint32_t opt_seed;
static world W;
static int st, st_t, paused, new_best, runs_done;
static int run_best;                          /* the record when the run started (a replay never sees a newer one) */
static int rung, reached;                     /* the title's rival, the last one it offers */
static int touch, couch;                      /* player 1 last used a finger, not a pad; player 2 plays on this phone */
static int finger[RS_TOUCH_MAX];              /* a finger that went down in play: it counts */
static int learnt, moved, jumps;              /* the hints: bit 0 it has run, bit 1 it has smashed; frames it ran, its jumps */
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
    uint16_t best_rally;
    uint16_t sum;
} save_data;
#define SAVE_VERSION 2
static save_data SV;
static const char MAGIC[5] = "WALV";      /* 4 letters of the game (tools/new_game.py) */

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
    if (SV.version == 1) {                      /* matches to seven, another score: the bests do not compare, the ladder stays */
        SV.best = SV.best_multi = 0;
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
/* a voice without high notes: kept at half the rate (sample memory) */
static void store_low(ha_synth *s, int slot, int ms)
{
    int n = ha_ms(ms) / 2;
    if (n * 2 > s->len) n = s->len / 2;
    for (int i = 0; i < n; i++) s->buf[i] = (int16_t)((s->buf[2 * i] + s->buf[2 * i + 1]) / 2);
    rs_sample_pcm16(slot, s->buf, n, HA_RATE / 2, -1);
    memset(s->buf, 0, (size_t)s->len * sizeof *s->buf);
}

static void sound_init(void)
{
    ha_synth s;
    ha_begin(&s, snd_buf, HA_RATE / 2, 0x5eed1234u);
    ha_tone(&s, 0, 210, 420, 110, 60, 40);              /* a belly: a round, rubbery boing */
    ha_tone(&s, ha_ms(6), 420, 800, 80, 24, 26);
    ha_store(&s, SFX_BUMP, 125);
    ha_hiss(&s, 0, 90, 46, 1);                          /* a smash: a slap, a deep thump under it */
    ha_tone(&s, 0, 300, 90, 170, 72, 60);
    ha_tone(&s, 0, 1300, 500, 60, 26, 16);
    ha_store(&s, SFX_SMASH, 190);
    ha_tone(&s, 0, 180, 150, 120, 44, 40);              /* the net: a loose string */
    ha_hiss(&s, 0, 60, 18, 2);
    ha_store(&s, SFX_NET, 135);
    ha_tone(&s, 0, 1568, 1540, 160, 34, 40);            /* the ice pillar: a clink */
    ha_tone(&s, 0, 2637, 2600, 120, 22, 26);
    ha_store(&s, SFX_ICE, 170);
    ha_hiss(&s, 0, 190, 58, 3);                         /* the ball in the sand */
    ha_tone(&s, 0, 150, 70, 130, 50, 50);
    ha_store(&s, SFX_SAND, 195);
    ha_tone(&s, 0, 260, 520, 90, 30, 60);               /* a jump: a small whoop */
    ha_store(&s, SFX_JUMP, 105);
    for (int k = 0; k < 17; k++)                        /* the audience: many flippers clapping */
        ha_hiss(&s, ha_ms(6 + k * 17 + (k * 7) % 11), 26, 20 + (k * 5) % 14, 1);
    ha_store(&s, SFX_CLAP, 330);
    ha_tone(&s, 0, 1250, 900, 120, 30, 0);              /* the gull */
    ha_tone(&s, ha_ms(140), 1350, 850, 140, 32, 0);
    store_low(&s, SFX_GULL, 290);
    for (int k = 0; k < 5; k++)                         /* the referee's whistle, its pea */
        ha_tone(&s, ha_ms(k * 34), k & 1 ? 2150 : 2300, k & 1 ? 2300 : 2150, 34, 24, 0);
    store_low(&s, SFX_WHISTLE, 205);
    ha_tone(&s, ha_ms(180), 392, 330, 130, 46, 30);     /* the point is lost: after the whistle, two falling notes */
    ha_tone(&s, ha_ms(325), 294, 185, 160, 52, 60);
    store_low(&s, SFX_AWW, 495);
    ha_init(SFX_HOUSE);                                 /* HA_CONFIRM, HA_PAUSE, HA_MEDAL, HA_GAMEOVER... */
    ha_sound_on(opt_sound);
}

static void sfx_at(int id, int x)
{
    static const uint8_t vol[SFX_COUNT] = {HA_VOL_ACTION, HA_VOL_CRASH, 60, 56, 90, 40, 70, 36, 54, 80};
    ha_play_slot(id, vol[id], x, id == SFX_ICE || id == SFX_GULL);
}

/* the tune: the relaxed one; the hurried one (the same melody, faster, with drums) for a match point, the King, the
 * endless rally. It never changes in the middle of a rally. */
static void music_update(void)
{
    int want = 1;
    if (st == ST_PLAY) {
        int close = W.score[0] == WIN_POINTS - 1 || W.score[1] == WIN_POINTS - 1;
        want = W.phase == PH_MATCH || W.phase == PH_ENTER ? 1 : close || (W.ladder && W.rung >= RIVALS - 1) ? 2 : 1;
        if (W.phase == PH_RALLY || W.phase == PH_POINT || W.phase == PH_OVER) want = music ? music : want;
    }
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

#define HINT_RUNS   3                           /* the first runs show the buttons */
#define JUMPS_KNOWN 6                           /* so many jumps: it knows that button, smash or not */
static int is_bot(int p) { return p < opt_bot; }

/* ---- the touch buttons: where they are on this screen, who presses them ------------------------------------------------ */
static void add_pad(int x, int y, int jump, int flip)
{
    pads *b = &V.pad;
    if (b->n == 6) return;
    hu_button_at(&b->b[b->n], x, y);
    hu_button_drop(&b->b[b->n]);
    b->jump[b->n] = jump, b->flip[b->n++] = flip;
}

/* left, right, jump for player 1; the same for the second one on this phone. Upright: on the beach under the court.
 * Lying: in the screen's bottom corners, beside the court when the screen is wide enough; else as low as they go, behind the
 * walruses, their arrows below the feet; the jumps of two friends stand before the pillars then. */
static void pads_layout(void)
{
    int o = rs_screen_origin_x(), x0 = rs_screen_visible_x0() - o, x1 = rs_screen_visible_x1() - o;
    int up = rs_screen_height() > RS_SCREEN_H, wide = rs_screen_margin() >= 90;
    int y = rs_screen_bottom() - (up ? 74 : wide ? HU_BUTTON_DY : HU_BUTTON_R);
    if (up && y < 262) y = 262;
    V.pad.n = 0;
    if (!couch) {
        add_pad(x0 + HU_BUTTON_DX, y, 0, 1), add_pad(x0 + 90, y, 0, 0), add_pad(x1 - HU_BUTTON_DX, y, 1, 0);
        return;
    }
    int w = up ? (x1 - x0) / 2 : wide ? rs_screen_margin() : 104;
    for (int p = 0; p < 2; p++) {
        int mid = p ? x1 - w / 2 : x0 + w / 2;
        if (up) y = rs_screen_bottom() - 58;
        add_pad(mid - 27, y, 0, 1), add_pad(mid + 27, y, 0, 0);
        add_pad(up || wide ? mid : p ? x1 - 24 : x0 + 24, y - 48, 1, 0);
    }
}

/* the fingers, every update: in[0], and in[1] when two play on this phone */
static void touch_update(input in[2])
{
    pads *b = &V.pad;
    pads_layout();
    for (int i = 0; i < RS_TOUCH_MAX; i++) {
        const rs_touch_point *t = rs_touch(i);
        if (t && t->pressed) touch = 1;
        if (!t || !t->down || (!t->pressed && !finger[i]) || st != ST_PLAY || paused) {
            finger[i] = 0;
            continue;
        }
        finger[i] = 1;
        int x = t->x - rs_screen_origin_x(), y = t->y - rs_screen_origin_y();
        int p = couch && x >= RS_SCREEN_W / 2, k = p * 3, jump;     /* the zones are much larger than the buttons */
        if (couch) jump = y < b->b[k + 2].y + HU_BUTTON_R;
        else jump = x > (rs_screen_height() > RS_SCREEN_H ? (b->b[1].x + b->b[2].x) / 2 : RS_SCREEN_W / 2);
        if (jump) {
            in[p].jump = 1;
            b->b[k + 2].fingers = 1;
        } else {
            int right = x > (b->b[k].x + b->b[k + 1].x) / 2;
            in[p].dx = right ? 1 : -1;
            b->b[k + right].fingers = 1;
        }
    }
    if (rs_pad(0)) touch = 0;
}

static void read_input(int p, input *in)
{
    if (is_bot(p)) {
        in->dx = in->jump = 0;
        if (opt_botstop && (W.ladder ? W.total : W.score[0]) >= opt_botstop) return;
        bot_decide(&W, p, &bot_players[opt_botlevel], in);
        return;
    }
    uint16_t b = rs_pad(hu_player_pad(p));
    in->dx += ((b & RS_BTN_RIGHT) != 0) - ((b & RS_BTN_LEFT) != 0);
    in->dx = in->dx > 0 ? 1 : in->dx < 0 ? -1 : 0;
    in->jump |= (b & ACT_BUTTONS) != 0;
}

static void game_over(void)
{
    static const int medals[4] = MEDAL_SCORES;
    int m = W.ladder && world_beaten(&W) ? hu_medal_of(W.total, medals) : 0;
    SV.runs++;
    if (m) SV.medals[m - 1]++;
    if (W.ladder && W.total > run_best) { run_best = W.total; new_best = 1; }
    if (W.ladder && W.total > SV.best) SV.best = (uint16_t)(W.total > 9999 ? 9999 : W.total);
    if (W.best_rally > SV.best_rally) SV.best_rally = (uint16_t)W.best_rally;
    save_store();
    if (W.ladder) rung = W.rung;                /* the title offers the same rival again */
    runs_done++;
    rs_log("run %d over at frame %u: score %d (best %d), rung %d, %d-%d, longest rally %d, %d s", runs_done, rs_frame_count(),
           W.total, SV.best, W.rung, W.score[0], W.score[1], W.best_rally, W.t / SEC);
    ha_play(W.ladder ? HA_GAMEOVER : HA_CONFIRM);
    if (m || !W.ladder) ha_play(HA_MEDAL);
    go(ST_OVER);
}

static void sounds(void)
{
    int x = W.ev_x, more = W.rally > 24 ? 24 : W.rally;
    if (W.ev & EV_BUMP) ha_play_pitched(SFX_BUMP, HA_VOL_ACTION, x, 0x1000 + more * 0x50, 0);   /* a rally climbs */
    if (W.ev & EV_SMASH) { sfx_at(SFX_SMASH, x); hu_shake(2, 8); }
    if (W.ev & EV_NET) sfx_at(SFX_NET, NET_X);
    if (W.ev & EV_WALL) sfx_at(SFX_ICE, x);
    if (W.ev & EV_JUMP) sfx_at(SFX_JUMP, x);
    if (W.ev & EV_GULL) sfx_at(SFX_GULL, W.serve ? 260 : 60);
    if (W.ev & EV_CROSS && W.rally >= 6 && W.rally % 2 == 0) ha_play_slot(SFX_CLAP, 30 + more * 2, NET_X, 0);
    if (W.ev & EV_SAND) {                       /* in the player's sand: a jolt; the match with it: the house's thud */
        sfx_at(SFX_SAND, x);
        if (!W.ladder || W.ev & EV_LOST) hu_shake(3, 12);
        if (W.ladder && W.ev & EV_LOST && (W.score[1] >= WIN_POINTS || W.rung == RIVALS)) ha_play_slot(SFX_HOUSE + HA_THUD, HA_VOL_CRASH, x, 0);
    }
    if (W.ev & EV_POINT) {
        ha_play_slot(SFX_WHISTLE, 54, NET_X, 0);
        sfx_at(W.ev & EV_LOST ? SFX_AWW : SFX_CLAP, NET_X);
        rs_log("point to %s at frame %u: %d-%d, rally %d", W.won ? "right" : "left", rs_frame_count(), W.score[0], W.score[1], W.rally);
    }
    if (W.ev & EV_ENTER) ha_play(HA_SWISH);
    if (W.phase == PH_MATCH && (W.pt == 1 || W.pt == 24 || W.pt == 48)) sfx_at(SFX_CLAP, NET_X);
}

static void play_update(input in[MAX_PLAYERS])
{
    for (int p = 0; p < W.n; p++)
        if (p < W.players) read_input(p, &in[p]);
        else bot_decide(&W, p, &rivals[W.h[p].rival], &in[p]);
    if (in[0].dx && (W.phase == PH_SERVE || W.phase == PH_RALLY)) {     /* it runs to where the ball comes down */
        int to = W.phase == PH_SERVE ? W.serve_x : W.land_x, off = to - PX(W.h[0].x);
        if (to < NET_X && off * in[0].dx > 14 && ++moved > 24) learnt |= 1;
    }
    world_step(&W, in);
    if ((W.ev & EV_JUMP) && W.h[0].air_t == 1 && ++jumps >= JUMPS_KNOWN) learnt |= 2;
    if ((W.ev & EV_SMASH) && !W.h[0].hit_t) learnt |= 2;
    if ((W.ev & EV_LOST) && !is_bot(0) && SV.runs < HINT_RUNS) {        /* nowhere near the ball: where to run, once more */
        int off = W.ev_x - PX(W.h[0].x);
        if (off > REACH || off < -REACH) learnt &= ~1, moved = 0;
    }
    sounds();
    if (W.ev & EV_MATCH) {                      /* one rival beaten: the ladder remembers it at once */
        ha_play(HA_MEDAL);
        if (W.rung + 1 > SV.reached) SV.reached = (uint16_t)(W.rung + 1);
        if (W.total > SV.best) SV.best = (uint16_t)W.total;
        reached = SV.reached > reached ? SV.reached : reached;
        save_store();
        rs_log("rival %d (%s) beaten at frame %u: %d-%d, %d s", W.rung, rivals[W.rung].name, rs_frame_count(), W.score[0], W.score[1], W.t / SEC);
    }
    for (int p = 0; p < W.n; p++) {
        state_hash = (state_hash ^ (uint32_t)W.h[p].x) * 16777619u;
        state_hash = (state_hash ^ (uint32_t)W.h[p].y) * 16777619u;
    }
    state_hash = (state_hash ^ (uint32_t)(W.b.x + W.b.y + W.total * 77 + W.score[0] * 7 + W.score[1])) * 16777619u;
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
        if (tap == 2 && hu_players() == 1) { hu_players_set(2); couch = 1; ev |= HU_TITLE_JOINED; }
        else if (tap == 2 && hu_players() == 2 && couch) { hu_players_set(1); couch = 0; ev |= HU_TITLE_LEFT; }
    }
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
    input in[MAX_PLAYERS] = {{0, 0}};
    if (st == ST_PLAY && W.phase != PH_OVER && (rs_pad_pressed(0) & (RS_BTN_SELECT | RS_BTN_START))) {
        paused = !paused;
        ha_play(HA_PAUSE);
    }
    touch_update(in);
    music_update();
    if (paused) return;
    hu_shake_step();
    switch (st) {
    case ST_TITLE:
        title_update();
        break;
    case ST_PLAY:
        play_update(in);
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
    V.pad.on = touch && !is_bot(0) && st == ST_PLAY && W.phase != PH_OVER;
    V.hint = !is_bot(0) && st == ST_PLAY && W.players == 1 && W.phase != PH_MATCH && W.phase != PH_OVER ? 3 & ~learnt : 0;
    draw_frame(&W, &V);
}

static void game_init(void)
{
    rs_screen_zoom(ZOOM_H);                     /* a phone held upright: zoomed, the buttons on the beach (DESIGN.md) */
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
    if (opt_rung > RIVALS) opt_rung = RIVALS;
    touch = rs_option_int("touch", rs_screen_height() > RS_SCREEN_H);
    opt_botruns = rs_option_int("botruns", 1);
    opt_botstop = rs_option_int("botstop", 0);
    opt_seed_fixed = rs_option("seed") != NULL;
    opt_seed = (uint32_t)rs_option_int("seed", 0x5eed);
    reached = SV.reached > RIVALS ? RIVALS : SV.reached;
    if (opt_rung > reached) reached = opt_rung;
    rung = opt_rung >= 0 ? opt_rung : reached;
    learnt = SV.runs >= HINT_RUNS ? 3 : 0;              /* the first runs show the buttons */
    int n = rs_option_int("players", 1);
    couch = rs_option_int("couch", 0);
    if (couch) n = 2;
    hu_players_set(n > opt_bot ? n : opt_bot > 0 ? opt_bot : 1);
    if (rs_option_int("title", 0)) opt_bot = 0;
    new_run(rs_option_int("ready", 0) && !rs_option_int("title", 0) ? ST_PLAY : ST_TITLE);
}

static void game_shutdown(void)
{
    if (!rs_option_int("dump", 0)) return;
    rs_log("state: st=%d players=%d score=%d left=%d right=%d best=%d runs=%d rung=%d pick=%d reached=%d phase=%d x=%d y=%d x2=%d "
           "t=%d rally=%d long=%d touches=%d paused=%d couch=%d learnt=%d hash=%08x",
           st, W.players, W.total, W.score[0], W.score[1], SV.best, runs_done, W.rung, rung, reached, W.phase, PX(W.h[0].x),
           PX(W.h[0].y), PX(W.h[1].x), W.t, W.rally, W.best_rally, W.touches, paused, couch, learnt, state_hash);
}

/* ---- save states: the SDK saves the console; here are the game's objects (tools/state_audit.py checks them) ---- */
#define S(v) rs_state_var("main." #v, &(v), sizeof(v))
static void game_state(void)
{
    S(W); S(st); S(st_t); S(paused); S(new_best); S(runs_done); S(run_best); S(rung); S(reached); S(touch); S(couch);
    S(finger); S(learnt); S(moved); S(jumps); S(V); S(music); S(state_hash);
    S(opt_bot); S(opt_botlevel); S(opt_rung); S(opt_botstop); S(opt_botruns); S(opt_seed_fixed); S(opt_seed); S(opt_music); S(opt_sound);
    draw_state();
    hu_state();                                 /* the kit, with the title's lobby (who plays, on which pad) */
    ha_state();
}
#undef S

const rs_game *rs_game_main(void)
{
    static const rs_game g = {"Walrus Volley", "walrusvolley", "0.1.0", game_init, game_update, game_draw,
                              game_shutdown, gm_assets, game_state, draw_state_loaded, 2,
                              RS_SCREEN_W_MAX,      /* widescreen: any width (docs/spec.md "Widescreen") */
                              1};                   /* touch_native: the game's own buttons, the title's taps */
    return &g;
}
