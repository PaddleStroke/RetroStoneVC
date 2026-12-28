/*
 * Bunny Bedlam: the game flow (title, play, results, pause), input, sound, save RAM, options, save states and the test hooks.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/mazeherd/LICENSE.
 *
 * The house flow (docs/art-direction.md, "Title and players"): the title is the only menu (the players, the night, who is the
 * bear); one press on the results goes back to it.
 *
 * Touch (rs_game.touch_native, docs/spec.md "Touch"; DESIGN.md "Controls"): a finger that goes down anywhere is a stick with
 * its centre there; the drawn buttons build, held they go on.
 *
 * Options (--opt key=value on the desktop runners):
 *   bot=1          player 1 is played by brain.c; botlevel=0..2; botruns=N nights; bot=2: all players are
 *   seed=N         the night's luck (default: from the frame of the first press)
 *   night=N        1..5;  players=N;  bear=1  the last player is a bear;  ready=1  skip the title;  at=S  start after S seconds
 *   touch=1        the touch buttons and hints;  title=1  stay on the title whatever bot and ready say
 *   dump=1         log the final state at exit (tests); music=0, sound=0
 */
#include "game.h"
#include "assets.h"
#include "house_ui.h"
#include "house_audio.h"
#include <stdio.h>
#include <string.h>

static int opt_bot, opt_botlevel, opt_botruns, opt_seed_fixed, opt_music, opt_sound;
static uint32_t opt_seed, run_seed;
static mh_world W;
static int st, st_t, paused, new_best, runs_done;
static int run_best;                          /* the record when the night started */
static int pick, bear;                        /* the title: the night, the player who is a bear + 1 */
static int touch;                             /* player 1 last used a finger, not a pad */
static int moved, built;                      /* the player knows the stick, the button (he has shut a gap with it) */
static mh_touch T;                            /* player 1's fingers: the kit's stick and buttons */
static int stick_dx, stick_dy;                /* the way the stick is pulled: one of eight, or none */
static int music;                             /* the tune that plays: 1 the evening's, 2 the small hours' */
static uint32_t state_hash = 2166136261u;
static int16_t snd_buf[HA_RATE];              /* start-up scratch (state_audit.txt) */

/* ---- save RAM (checked, versioned, committed after each night) --------------------------------------------------------- */
typedef struct save_data {
    char magic[4];
    uint8_t version, open, pad[2];            /* open: how many nights can be chosen */
    uint16_t best, dawns;
    uint32_t runs;
    uint16_t medals[4];
    uint16_t sum;
} save_data;
#define SAVE_VERSION 2
static save_data SV;
static const char MAGIC[5] = "BUNB";      /* 4 letters of the game (tools/new_game.py) */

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
    if (!memcmp(SV.magic, MAGIC, 4) && SV.version == 1 && SV.sum == save_sum(&SV)) {
        SV.version = SAVE_VERSION;              /* version 1: a hug was not the end then. The nights stay open, its scores don't compare */
        SV.best = 0;
        memset(SV.medals, 0, sizeof SV.medals);
        SV.sum = save_sum(&SV);
    }
    if (memcmp(SV.magic, MAGIC, 4) || SV.version != SAVE_VERSION || SV.sum != save_sum(&SV)) {
        memset(&SV, 0, sizeof SV);
        memcpy(SV.magic, MAGIC, 4);
        SV.version = SAVE_VERSION;
    }
    if (SV.open < 1 || SV.open > NIGHTS) SV.open = 1;
}

static void save_store(void)
{
    SV.sum = save_sum(&SV);
    memcpy(rs_sram(), &SV, sizeof SV);
    rs_sram_commit();
}

/* ---- sound: the game's own sounds (the house synthesiser), then the house set. What is good rises and is bright, what is
 * bad falls and is dull ------------------------------------------------------------------------------------------------- */
static void sound_init(void)
{
    ha_synth s;
    ha_begin(&s, snd_buf, HA_RATE, 0x5eed1234u);
    ha_tone(&s, 0, 1319, 1319, 40, 34, 26);             /* a star */
    ha_tone(&s, ha_ms(28), 1976, 1976, 62, 36, 34);
    ha_store(&s, SFX_STAR, 80);
    for (int k = 0; k < 4; k++) ha_tone(&s, ha_ms(k * 34), 988 + k * 330, 988 + k * 330, 70, 34, 40);
    ha_store(&s, SFX_BIG, 94);
    ha_hiss(&s, 0, 60, 46, 2);                          /* a pillow: poof */
    ha_tone(&s, 0, 300, 420, 50, 44, 26);
    ha_store(&s, SFX_PILLOW, 70);
    ha_tone(&s, 0, 660, 660, 22, 46, 8);                /* it shuts the gap: click-clack, up */
    ha_tone(&s, ha_ms(26), 1175, 1175, 44, 44, 26);
    ha_store(&s, SFX_HOLD, 52);
    for (int k = 0; k < 2; k++) ha_tone(&s, ha_ms(k * 52), 880 + k * 440, 1047 + k * 520, 48, 38, 30);         /* a bear turns away: hihi */
    ha_store(&s, SFX_FOOLED, 84);
    ha_tone(&s, 0, 720, 700, 26, 50, 12);               /* bricks: clack, clack */
    ha_tone(&s, ha_ms(34), 900, 880, 30, 46, 12);
    ha_store(&s, SFX_BRICK, 66);
    for (int k = 0; k < 5; k++) ha_hiss(&s, ha_ms(k * 24), 9, 40, 1);          /* the box is wound up */
    ha_tone(&s, ha_ms(110), 1568, 1568, 60, 36, 34);
    ha_store(&s, SFX_BOX, 130);
    ha_tone(&s, 0, 210, 170, 60, 50, 30);               /* no: not here, not enough */
    ha_store(&s, SFX_POOR, 60);
    ha_tone(&s, 0, 150, 90, 56, 62, 20);                /* a paw */
    ha_hiss(&s, 0, 30, 30, 2);
    ha_store(&s, SFX_BLOW, 60);
    ha_hiss(&s, 0, 100, 50, 1);                         /* a wall gives way */
    ha_tone(&s, 0, 420, 130, 96, 42, 50);
    ha_store(&s, SFX_TEAR, 90);
    for (int k = 0; k < 3; k++) ha_tone(&s, ha_ms(k * 46), 120 + k * 34, 150 + k * 44, 44, 58, 40);  /* grrr? */
    ha_store(&s, SFX_STAMP, 120);
    ha_hiss(&s, 0, 90, 54, 2);
    ha_tone(&s, 0, 200, 60, 120, 66, 50);
    ha_store(&s, SFX_CRASH, 110);
    for (int k = 0; k < 3; k++) ha_tone(&s, ha_ms(k * 62), 494 - k * 84, 450 - k * 90, 66, 50, 60);  /* caught */
    ha_store(&s, SFX_CAUGHT, 145);
    ha_tone(&s, 0, 392, 196, 120, 40, 90);              /* a yawn */
    ha_store(&s, SFX_BED, 110);
    for (int k = 0; k < 4; k++) {                       /* up again! */
        static const int f[4] = {523, 659, 784, 1047};
        ha_tone(&s, ha_ms(k * 38), f[k], f[k] + 20, 70, 42, 50);
    }
    ha_store(&s, SFX_FREED, 140);
    for (int k = 0; k < 4; k++) {                       /* the music box */
        static const int f[4] = {1568, 1319, 1175, 1047};
        ha_tone(&s, ha_ms(k * 56), f[k], f[k], 70, 36, 60);
    }
    ha_store(&s, SFX_LULL, 150);
    ha_tone(&s, 0, 98, 82, 90, 60, 60);                 /* the bears' door */
    ha_hiss(&s, ha_ms(10), 50, 30, 3);
    ha_store(&s, SFX_DOOR, 90);
    ha_tone(&s, 0, 104, 62, 34, 52, 14);
    ha_store(&s, SFX_STEP, 34);
    ha_tone(&s, 0, 880, 880, 90, 36, 70);               /* the clock */
    ha_tone(&s, 0, 1760, 1760, 60, 12, 40);
    ha_store(&s, SFX_BELL, 100);
    ha_init(SFX_HOUSE);                                 /* HA_CONFIRM, HA_PAUSE, HA_MEDAL, HA_GAMEOVER... */
    ha_sound_on(opt_sound);
}

static void music_update(void)
{
    int want = st == ST_PLAY && W.hour >= HOURS - 3 ? 2 : 1;
    if (!opt_music || want == music) return;
    ha_music(NULL, 0);
    ha_music(want == 2 ? "music/late.mod" : "music/tune.mod", 1);
    music = want;
}

/* ---- flow ----------------------------------------------------------------------------------------------------------- */
static void go(int s) { st = s; st_t = 0; }

static void touch_drop(void)
{
    hu_stick_drop(&T.stick);
    for (int k = 0; k < BT_COUNT; k++) hu_button_drop(&T.b[k]);
    stick_dx = stick_dy = 0;
}

static void new_run(int state)
{
    int at = rs_option_int("at", 0);
    run_seed = opt_seed_fixed ? opt_seed + (uint32_t)runs_done : opt_seed ^ (uint32_t)rs_frame_count() * 2654435761u;
    mh_world_init(&W, run_seed, pick, hu_players(), bear);
    if (opt_bot) {
        W.r[0].human = 0, W.think[0] = (uint8_t)opt_botlevel;
        for (int i = 1; i < RUNNERS && opt_bot > 1; i++) if (W.r[i].human) W.r[i].human = 0, W.think[i] = (uint8_t)opt_botlevel;
    }
    if (state == ST_PLAY && at > 0) {
        static const mh_input none[RUNNERS];
        W.r[0].human = 0;
        while (W.t < at * SEC && W.phase == P_PLAY) mh_world_step(&W, none);
        W.r[0].human = !opt_bot;
    }
    new_best = 0;
    run_best = SV.best;
    touch_drop();
    go(state);
}

/* the fingers: one on a button builds, held it goes on; one anywhere else steers from where it went down */
static void touch_update(mh_input *in)
{
    static const uint8_t press[BT_COUNT] = {0, ACT_PILLOW, ACT_BRICK, ACT_MUSIC}, held[BT_COUNT] = {0, ACT_PILLOW_HELD, ACT_BRICK_HELD, 0};
    unsigned taken = 0;
    int down = 0, dx, dy, d;
    for (int i = 0; i < RS_TOUCH_MAX; i++) if (rs_touch(i) && rs_touch(i)->pressed) down = touch = 1;
    if (rs_pad(0)) touch = 0;
    if (st != ST_PLAY || paused) {
        touch_drop();
        return;
    }
    mh_place_buttons(&W, &T);
    if (down && W.r[0].state == R_BED) in->act |= ACT_PILLOW;       /* (two players and more: every tap is a wriggle) */
    for (int k = BT_PILLOW; k < BT_COUNT; k++) {
        if (!T.b[k].r) continue;
        if (hu_button_update(&T.b[k], 0, &taken)) in->act |= press[k];
        if (hu_button_down(&T.b[k])) in->act |= held[k];
    }
    hu_stick_update(&T.stick, hu_touch_left(), hu_touch_right(), &taken);
    d = hu_stick_pull(&T.stick, &dx, &dy);
    if (d >= (stick_dx || stick_dy ? HU_STICK_DEAD_DIR - 2 : HU_STICK_DEAD_DIR)) {      /* (a thumb at the edge does not stutter) */
        int ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy;
        stick_dx = ax * 5 > ay * 2 ? (dx > 0 ? 1 : -1) : 0;
        stick_dy = ay * 5 > ax * 2 ? (dy > 0 ? 1 : -1) : 0;
    } else stick_dx = stick_dy = 0;
    if (T.stick.finger) in->dx = (int8_t)stick_dx, in->dy = (int8_t)stick_dy;
}

static void pad_update(int pad, mh_input *in)
{
    uint16_t b = rs_pad(pad), p = rs_pad_pressed(pad);
    if (b & (RS_BTN_LEFT | RS_BTN_RIGHT)) in->dx = b & RS_BTN_LEFT ? -1 : 1;
    if (b & (RS_BTN_UP | RS_BTN_DOWN)) in->dy = b & RS_BTN_UP ? -1 : 1;
    if (b & RS_BTN_A) in->act |= ACT_PILLOW_HELD | (p & RS_BTN_A ? ACT_PILLOW : 0);
    if (b & RS_BTN_B) in->act |= ACT_BRICK_HELD | (p & RS_BTN_B ? ACT_BRICK : 0);
    if (p & (RS_BTN_X | RS_BTN_Y)) in->act |= ACT_MUSIC;
}

static void night_over(void)
{
    static const int medals[4] = MEDAL_SCORES;
    int best = 0, m, won = W.phase == P_DAWN;
    for (int p = 0; p < W.players; p++) if (W.bear_player != p + 1 && W.r[p].score > best) best = W.r[p].score;
    m = hu_medal_of(best, medals);
    SV.runs++;
    SV.dawns = (uint16_t)(SV.dawns + won);
    if (won && W.night + 2 > SV.open && W.night + 1 < NIGHTS) SV.open = (uint8_t)(W.night + 2);
    if (m) SV.medals[m - 1]++;
    if (best > run_best) { run_best = best; new_best = 1; }
    if (best > SV.best) SV.best = (uint16_t)(best > 65535 ? 65535 : best);
    save_store();
    runs_done++;
    rs_log("night %d over at frame %u: %s after %d s, score %d (best %d), %d awake, caught %d, freed %d", W.night + 1, rs_frame_count(), won ? "dawn" : mh_solo(&W) ? "hugged" : "all in bed",
           W.t / SEC, W.r[0].score, SV.best, W.awake, W.r[0].caught, W.r[0].freed);
    if (m) ha_play(HA_MEDAL);
    else if (mh_solo(&W) && !won) ha_play(HA_GAMEOVER);
    go(ST_OVER);
}

/* where a sound comes from: the middle, unless it is another's */
static int near_me(int32_t x, int32_t y)
{
    int32_t dx = (x - W.r[0].x) / ONE, dy = (y - W.r[0].y) / ONE;
    return dx * dx + dy * dy < 200 * 200;
}

static void sfx(int id, int vol, int echo) { ha_play_slot(id, vol, RS_SCREEN_W / 2, echo); }

static void play_sounds(int mine)
{
    uint32_t e = W.events;
    if ((e & EV_STAR) && mine) sfx(SFX_STAR, 54, 0);    /* (a friend's star is not his: it would sound like a gain) */
    if ((e & EV_BIG) && mine) sfx(SFX_BIG, 84, 1);
    for (int p = 0; p < W.players; p++) {               /* what a player did himself */
        if ((e & EV_HOLD) && W.r[p].made == 2 && !W.r[p].made_t) sfx(SFX_HOLD, 84, 0);
        if ((e & EV_FOOLED) && W.r[p].glad >= HUH_T - 1) sfx(SFX_FOOLED, 84, 1);
    }
    if (e & EV_PILLOW) sfx(SFX_PILLOW, 76, 0);
    if (e & EV_BRICK) sfx(SFX_BRICK, 76, 0);
    if (e & EV_MUSIC) sfx(SFX_BOX, 84, 0);
    if ((e & EV_POOR) && (W.r[0].human || W.players > 1)) sfx(SFX_POOR, 50, 0);
    if (e & EV_BREAK) sfx(SFX_TEAR, 76, 0);
    else if (e & EV_BLOW) sfx(SFX_BLOW, 60, 0);
    if (e & EV_WIND) sfx(SFX_STAMP, 96, 0);
    if (e & EV_CRASH) sfx(SFX_CRASH, 88, 0);
    if (e & EV_CAUGHT) {                                /* a player's own hug is the thud and the shake; a friend's is news */
        int own = 0;
        for (int p = 0; p < W.players; p++) own |= W.bear_player != p + 1 && W.r[p].state == R_CAUGHT && W.r[p].t <= 1;
        if (own) ha_play(HA_THUD), hu_shake(3, 12);
        sfx(SFX_CAUGHT, own ? 100 : 60, 1);
    }
    if (e & EV_BED) sfx(SFX_BED, 70, 1);
    if (e & EV_FREED) sfx(SFX_FREED, 96, 1);
    if (e & EV_DOZE) sfx(SFX_LULL, 90, 1);
    if (e & (EV_WAKE | EV_LEVEL)) sfx(SFX_DOOR, 96, 1);
    if ((e & EV_HOUR) && W.phase == P_PLAY) sfx(SFX_BELL, 70, 1);
    if (e & EV_STEP)
        for (int i = 0; i < W.bears; i++)
            if (W.b[i].walk % 24 == 1 && near_me(W.b[i].x, W.b[i].y)) { sfx(SFX_STEP, 46, 0); break; }
    if (e & EV_DAWN) ha_play(HA_MEDAL);
    if ((e & EV_LOST) && !mh_solo(&W)) ha_play(HA_GAMEOVER);      /* (one player: with the panel) */
}

static void play_update(mh_input in[RUNNERS])
{
    if (in[0].dx || in[0].dy) moved = 1;
    if (W.players == 1 && (W.events & EV_HOLD) && W.r[0].made == 2 && W.r[0].made_t <= 1) built = 1;
    int had = 0, has = 0;                               /* what the players have picked up */
    for (int p = 0; p < W.players; p++) had += W.r[p].picked;
    mh_world_step(&W, in);
    for (int p = 0; p < W.players; p++) has += W.r[p].picked;
    play_sounds(has > had);
    state_hash = (state_hash ^ (uint32_t)(W.r[0].x * 3 + W.r[0].y * 7 + W.r[1].x + W.b[0].x * 5 + W.b[0].y)) * 16777619u;
    state_hash = (state_hash ^ (uint32_t)(W.r[0].score * 131 + W.blocks * 7 + W.phase + W.catches * 1031)) * 16777619u;
    if (W.phase != P_PLAY && W.over_t >= (W.phase == P_LOST && mh_solo(&W) ? OVER_SOLO : OVER_T)) night_over();
}

static int title_update(void)
{
    int x, y, n, old = pick, was = hu_players(), ev = hu_title_update(), tap = rs_touch_tap(&x, &y), way = 0;
    n = hu_players();
    if (tap) way = mh_draw_arrow_at(x - rs_screen_origin_x(), y - rs_screen_origin_y());
    if (SV.open > 1 && way) tap = 0;
    else way = 0;
    if (rs_pad_pressed(0) & RS_BTN_LEFT) way = -1;
    if (rs_pad_pressed(0) & RS_BTN_RIGHT) way = 1;
    pick += way;
    if (pick < 0) pick = 0;
    if (pick >= SV.open) pick = SV.open - 1;
    if (n != was) bear = 0;
    if (n > 1 && (rs_pad_pressed(hu_player_pad(n - 1)) & (RS_BTN_LEFT | RS_BTN_RIGHT))) bear = bear ? 0 : n, ha_play(HA_SELECT);
    if (pick != old) {
        ha_play(HA_SELECT);
        new_run(ST_TITLE);
    }
    return (ev & HU_TITLE_START) || tap || (opt_bot && st_t >= BOT_START);
}

static void game_update(void)
{
    mh_input in[RUNNERS] = {{0, 0, 0}};
    int start = 0;
    for (int p = 0; p < hu_players(); p++) start |= rs_pad_pressed(hu_player_pad(p)) & (RS_BTN_SELECT | RS_BTN_START);
    if (st == ST_PLAY && W.phase == P_PLAY && start) {
        paused = !paused;
        ha_play(HA_PAUSE);
    }
    touch_update(&in[0]);
    if (st == ST_PLAY) for (int p = 0; p < W.players; p++) pad_update(hu_player_pad(p), &in[p]);
    music_update();
    if (paused) return;
    hu_shake_step();
    switch (st) {
    case ST_TITLE:
        if (title_update()) {
            ha_play(HA_CONFIRM);
            new_run(ST_PLAY);
        }
        break;
    case ST_PLAY:
        play_update(in);
        break;
    case ST_OVER: {
        int back = 0;
        if (st_t >= RETRY_LOCK) {
            back = hu_over_back() || rs_touch_tap(NULL, NULL);     /* house rule: back to the title, the only menu */
            if (opt_bot && runs_done < opt_botruns && st_t == RETRY_LOCK + 10) back = 1;
        }
        if (back) {
            ha_play(HA_SELECT);
            if (W.phase == P_DAWN && pick == W.night && pick + 1 < SV.open) pick++;     /* on to the next night */
            new_run(ST_TITLE);
        }
        break;
    }
    }
    st_t++;
}

static void game_draw(void)
{
    mh_view v = {st, st_t, run_best, new_best, paused, touch, &T, moved || opt_bot, built || opt_bot, pick, SV.open, bear};
    mh_draw_frame(&W, &v);
}

static void game_init(void)
{
    rs_screen_zoom(ZOOM_H);                     /* a phone held upright: zoomed (draw.c, DESIGN.md) */
    save_load();
    opt_music = rs_option_int("music", 1);
    opt_sound = rs_option_int("sound", 1);
    sound_init();
    mh_draw_init();                             /* hu_init (draw.c) */
    hu_title_cfg tc = {RS_BTN_START, RUNNERS, HTR(PLAY), NULL, 0};
    hu_title_setup(&tc);
    int n = rs_option_int("players", 1), night = rs_option_int("night", 0);
    if (n > 1 && n <= RUNNERS) hu_players_set(n);
    opt_bot = rs_option_int("bot", 0);
    opt_botlevel = rs_option_int("botlevel", 1);
    if (opt_botlevel < 0 || opt_botlevel >= THINK_LEVELS) opt_botlevel = 1;
    touch = rs_option_int("touch", 0);
    opt_botruns = rs_option_int("botruns", 1);
    opt_seed_fixed = rs_option("seed") != NULL;
    opt_seed = (uint32_t)rs_option_int("seed", 0x5eed);
    if (rs_option_int("title", 0)) opt_bot = 0;
    if (night > 0 && night <= NIGHTS) { if (SV.open < night) SV.open = (uint8_t)night; pick = night - 1; }
    else pick = SV.best ? SV.open - 1 : 0;      /* (a save of the old rules: from the first night again, the others a tap away) */
    if (rs_option_int("bear", 0) && n > 1) bear = n;
    moved = SV.runs > 2, built = SV.runs > 2;
    new_run(rs_option_int("ready", 0) && !rs_option_int("title", 0) ? ST_PLAY : ST_TITLE);
}

static void game_shutdown(void)
{
    if (!rs_option_int("dump", 0)) return;
    rs_log("state: st=%d night=%d players=%d phase=%d t=%d x=%d y=%d stars=%d picked=%d blocks=%d state=%d score=%d best=%d open=%d awake=%d catches=%d "
           "freed=%d moved=%d built=%d bear=%d dir=%d runs=%d paused=%d hash=%08x",
           st, W.night + 1, W.players, W.phase, W.t, W.r[0].x / ONE, W.r[0].y / ONE, W.r[0].stars, W.r[0].picked, W.blocks, W.r[0].state, W.r[0].score, SV.best,
           SV.open, mh_awake(&W), W.catches, W.r[0].freed, moved, built, bear, W.r[0].dir, runs_done, paused, state_hash);
}

/* ---- save states: the SDK saves the console; here are the game's objects (tools/state_audit.py checks them) ---- */
#define S(v) rs_state_var("main." #v, &(v), sizeof(v))
static void game_state(void)
{
    S(W); S(st); S(st_t); S(paused); S(new_best); S(runs_done); S(run_best); S(run_seed); S(pick); S(bear); S(moved); S(built);
    S(touch); S(T); S(stick_dx); S(stick_dy); S(music); S(state_hash);
    S(opt_bot); S(opt_botlevel); S(opt_botruns); S(opt_seed_fixed); S(opt_seed); S(opt_music); S(opt_sound);
    mh_draw_state();
    hu_state();
    ha_state();
}
#undef S

const rs_game *rs_game_main(void)
{
    static const rs_game g = {"Bunny Bedlam", "mazeherd", "0.1.0", game_init, game_update, game_draw,
                              game_shutdown, gm_assets, game_state, mh_draw_state_loaded,
                              5,                    /* state_version: 5, one hug ends a single player's night (the kit's stick came later: another size) */
                              RS_SCREEN_W_MAX,      /* widescreen: any width (docs/spec.md "Widescreen") */
                              1};                   /* touch_native: player 1's fingers, menus included */
    return &g;
}
