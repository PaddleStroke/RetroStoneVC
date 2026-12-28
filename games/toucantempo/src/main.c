/*
 * Toucan Tempo: the game flow (the title with players 2-4 joining, play, game over, pause), the song's clock, input, sound,
 * save RAM, options, save states and the test hooks.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/toucantempo/LICENSE.
 *
 * The house flow (docs/art-direction.md, "Title and players"): the title is the only menu. Pads 2-4 join with A
 * (B leaves); P1 starts the run at once with A (or an extra START INPUT); one press on the game-over panel (hu_over_back)
 * goes BACK TO THE TITLE, with the same players.
 *
 * The clock (clock_read): the rules live in the time of the music itself, rs_music_clock(), the row and the sample that
 * the mixer has reached: no drift is possible, however long the run. A pause holds the music, so it holds the game; the
 * count after it (four beats, the last one the song's next) runs in frames and in step with the song: meanwhile the picture
 * runs up from four beats before to the point where it stopped, then both go on from the same sample. Nobody is dropped
 * onto a note, and one that was due as the pause came can still be played.
 *
 * Touch (rs_game.touch_native, docs/spec.md "Touch"; player 1, DESIGN.md "Controls"): a tap on the title starts, a tap on
 * the game-over panel goes back. In a run every finger put down strikes: the left half of the screen the left log, the
 * right half the right log.
 *
 * Options (--opt key=value on the desktop runners):
 *   bot=N          the bot plays players 1..N (bot.c); botlevel=0..3; botruns=N runs; botstop=S stops at S (P2-P4: S+2..)
 *   botlag=MS      the bot's presses come so much late (a phone's delay: the calibration's test)
 *   seed=N         a fixed concert (default: from the frame of the first press)
 *   players=N      start with N players joined (1..4);  ready=1  skip the title;  touch=1  the hints for a finger
 *   round=N        a run starts at round N (screenshots, tests);  band=N  with N animals playing
 *   title=1        stay on the title whatever bot and ready say (the launcher's card)
 *   dump=1         log the final state at exit (tests); music=0 (it runs on, silent: it is the clock), sound=0
 *   solo=1         only the song's beat is heard (tests/test_sync.c)
 */
#include "game.h"
#include "assets.h"
#include "house_ui.h"
#include "house_audio.h"
#include <stdio.h>
#include <string.h>

/* the left log: the D-pad, L; the right one: the round buttons, R. They all start; Select (or Start in a run) pauses */
#define LEFT_BUTTONS  (HU_IN_DPAD | RS_BTN_L)
#define RIGHT_BUTTONS (RS_BTN_A | RS_BTN_B | RS_BTN_X | RS_BTN_Y | RS_BTN_R)
#define START_INPUTS  (RS_BTN_A | RS_BTN_B | RS_BTN_X | RS_BTN_Y | HU_IN_LR | RS_BTN_START)

static int opt_bot, opt_botlevel, opt_botlag, opt_botstop, opt_botruns, opt_round, opt_band, opt_seed_fixed, opt_music, opt_sound, opt_solo;
static uint32_t opt_seed;
static world W;
static int st, st_t, paused, new_best, runs_done;
static int count_us, count, count_t;         /* the count after a pause: what is left of it (us, 0: none), its number 1 .. 4, frames since */
static int run_best;                          /* the record when the run started (a replay never sees a newer one) */
static int touch;                             /* player 1 last used a finger (the hints, the calibration), not a pad */
static int music;                             /* the tune playing: 0 none, 1 the title's, 2 the concert's */
static rs_music_time mtime;                   /* the song's place where this frame's sound begins (for a state) */
static int held;                              /* ... and it stands still there (a pause) */
static int last_row, loops;                   /* the clock: the last row read, the times the song has gone round */
static int other_lag, other_presses;          /* player 1's calibration for the other device (touch or pad) */
static uint32_t state_hash = 2166136261u;
static int16_t snd_buf[HA_RATE / 2];          /* start-up scratch (state_audit.txt) */

/* ---- save RAM: the best score, the calibration (house convention: checked, versioned, committed at each game over) ---- */
typedef struct save_data {
    char magic[4];
    uint8_t version, lag_known, pad[2];
    uint16_t best, best_multi;
    uint32_t runs;
    uint16_t medals[4];
    int16_t lag[2];             /* how late the presses of a pad, of a finger come (ms * 16); lag_known: bit 0, bit 1 */
    uint16_t sum;
} save_data;
static save_data SV;
#define SAVE_VERSION 2                    /* 2: the first broken phrase ends the concert */
static const char MAGIC[5] = "TOUC";      /* 4 letters of the game (tools/new_game.py) */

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
    int good = !memcmp(SV.magic, MAGIC, 4) && SV.sum == save_sum(&SV);
    if (!good || (SV.version != 1 && SV.version != SAVE_VERSION)) {
        memset(&SV, 0, sizeof SV);
        memcpy(SV.magic, MAGIC, 4);
    } else if (SV.version == 1) {               /* a concert ended with the third broken phrase: its scores do not compare, the learned delays stay */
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
static void sound_init(void)
{
    ha_synth s;
    ha_begin(&s, snd_buf, HA_RATE / 2, 0x5eed1234u);
    ha_tone(&s, 0, 300, 196, 150, 62, 45);              /* the low log: a round knock (G3) */
    ha_tone(&s, 0, 640, 590, 60, 26, 14);
    ha_hiss(&s, 0, 14, 30, 1);
    ha_store(&s, SFX_LOW, 160);
    ha_tone(&s, 0, 560, 440, 110, 58, 32);              /* the high log: shorter, brighter (A4) */
    ha_tone(&s, 0, 1240, 1180, 45, 28, 11);
    ha_hiss(&s, 0, 10, 30, 0);
    ha_store(&s, SFX_HIGH, 120);
    ha_tone(&s, 0, 150, 110, 70, 52, 20);               /* the count after a pause (played an octave up): a knock */
    ha_hiss(&s, 0, 40, 30, 3);
    ha_store(&s, SFX_TOK, 90);
    ha_tone(&s, 0, 185, 78, 150, 56, 30);               /* beside the beat, the wrong log: a sour groan going down, no log rings */
    ha_tone(&s, 0, 262, 104, 130, 34, 30);
    ha_hiss(&s, 0, 50, 34, 3);
    ha_store(&s, SFX_WRONG, 160);
    ha_tone(&s, 0, 560, 170, 110, 44, 0);               /* nobody played it: the berry falls */
    ha_tone(&s, ha_ms(110), 130, 90, 40, 44, 20);
    ha_store(&s, SFX_MISS, 150);
    ha_tone(&s, 0, 880, 1320, 60, 30, 0);               /* a berry picked just right */
    ha_store(&s, SFX_SPLAT, 70);
    for (int k = 0; k < 3; k++)                         /* no mistake: the toucan's call, three hoots up */
        ha_tone(&s, ha_ms(k * 75), 700 + k * 180, 940 + k * 230, 70, 40, 60);
    ha_store(&s, SFX_CHEER, 240);
    ha_tone(&s, 0, 420, 130, 330, 50, 0);               /* a log splits: a boing going down, a crack */
    ha_tone(&s, ha_ms(20), 210, 66, 300, 34, 0);
    ha_hiss(&s, 0, 90, 46, 1);
    ha_store(&s, SFX_BREAK, 350);
    ha_tone(&s, 0, 392, 392, 110, 40, 60);              /* an animal comes: G B D G, plucked */
    ha_tone(&s, ha_ms(60), 494, 494, 110, 40, 60);
    ha_tone(&s, ha_ms(120), 587, 587, 110, 40, 60);
    ha_tone(&s, ha_ms(180), 784, 784, 180, 42, 70);
    ha_store(&s, SFX_JOIN, 370);
    ha_init(SFX_HOUSE);                                 /* HA_CONFIRM, HA_PAUSE, HA_MEDAL, HA_GAMEOVER... */
    ha_sound_on(opt_sound);
}

/* in a run the song has five voices and the sounds three of their own, so that no blow is ever cut: 0, 1 the logs, 2 the rest */
static void blow(int voice, int slot, int vol, int x, int pitch, int echo)
{
    if (!opt_sound) return;
    int pan = 24 + (x + rs_screen_origin_x()) * 80 / rs_screen_width();
    rs_voice_play(voice, slot, pitch, vol, pan < 0 ? 0 : pan > 127 ? 127 : pan, NULL);
    rs_voice_echo(voice, echo);
}

static void hold(int on)
{
    held = on;
    rs_music_hold(on);
}

static void music_update(void)
{
    int want = st == ST_PLAY || st == ST_DEAD ? 2 : 1;
    if (want != music) {
        if (music) ha_music(NULL, 0);
        if (want) ha_music(want == 2 ? "music/run.mod" : "music/title.mod", 1);
        if (want == 2) {                                /* from its first sample, or further on */
            rs_music_time at = {0, 0, 0, 0};
            int32_t row = opt_round > 0 ? round_start(opt_round) / ROW : 0;
            while (at.order + 1 < SONG_ORDERS && song_start[at.order + 1] <= row) at.order++;
            at.row = (int)row - song_start[at.order];
            if (row) rs_music_seek(&at);
        }
        music = want;
    }
    if (!opt_music) rs_music_volume(0);
    if (music != 2) return;
    /* the band's animals that are not there are silent, and all of them for a moment after a mistake: they stumble */
    int oops = 0, alive = 0;
    for (int p = 0; p < W.players; p++) {
        alive += W.p[p].in;
        oops += W.p[p].mood == MD_OOPS && W.p[p].mood_t < 14;
    }
    uint32_t mute = ~((2u << W.band) - 1) & 31;
    if (has_guest(&W)) mute &= 15;                      /* the armadillo has the tune */
    if (oops && oops * 2 >= alive) mute = 30;
    rs_music_mute(opt_solo ? 30 : mute);
    hold(paused || count_us || W.over_t);          /* (the concert breaks off: silence, then the title's tune) */
    rs_music_clock(&mtime);
}

/* the song's time now, Q8 rows from its start with the loop unrolled, and a row's length */
static int32_t clock_read(int *row_us)
{
    rs_music_time t;
    if (!rs_music_clock(&t) || !t.row_samples) { *row_us = W.row_us; return W.now; }
    int row = song_start[t.order < SONG_ORDERS ? t.order : SONG_ORDERS - 1] + t.row;
    if (row < last_row) loops++;
    last_row = row;
    *row_us = (int)((int64_t)t.row_samples * 1000000 / RS_AUDIO_RATE);
    return (row + loops * SONG_LOOP_ROWS) * ROW + t.sample * ROW / t.row_samples;
}

/* ---- flow ----------------------------------------------------------------------------------------------------------- */
static void go(int s) { st = s; st_t = 0; }

static void lag_load(int device, int *lag, int *presses)
{
    int known = SV.lag_known >> device & 1;
    *lag = known ? SV.lag[device] : (device ? LAG_TOUCH : LAG_PAD) * 16;
    *presses = known ? 4 : 0;           /* another phone, other headphones: the first presses of a run still weigh more */
}

static void new_run(int state)
{
    uint32_t seed = opt_seed_fixed ? opt_seed : opt_seed ^ (uint32_t)rs_frame_count() * 2654435761u;
    world_init(&W, hu_players(), seed);
    for (int p = 0; p < MAX_PLAYERS; p++) lag_load(p ? 0 : touch, &W.p[p].lag, &W.p[p].presses);
    lag_load(!touch, &other_lag, &other_presses);
    last_row = loops = 0;
    count_us = count = count_t = paused = 0;
    if (opt_round > 0) {
        W.round = opt_round - 1;
        W.closed = 1;
        W.now = round_start(opt_round) - 1;             /* (its pick-up comes first) */
        W.band = opt_band > BAND ? BAND : opt_band;
    }
    new_best = 0;
    run_best = SV.best;
    go(state);
}

/* player 1 changes from a pad to a finger, or back: each has its own delay */
static void device_set(int finger)
{
    if (finger == touch) return;
    touch = finger;
    int l = W.p[0].lag, n = W.p[0].presses;
    W.p[0].lag = other_lag, W.p[0].presses = other_presses;
    other_lag = l, other_presses = n;
}

static int is_bot(int p) { return p < opt_bot; }

/* the logs player 1's fingers strike in this frame */
static uint8_t touch_hits(void)
{
    uint8_t hit = 0;
    for (int i = 0; i < RS_TOUCH_MAX; i++) {
        const rs_touch_point *t = rs_touch(i);
        if (!t || !t->pressed) continue;
        device_set(1);
        hit |= (uint8_t)(1 << (t->x - rs_screen_origin_x() < RS_SCREEN_W / 2 ? LOW : HIGH));
    }
    if (rs_pad(0)) device_set(0);
    return hit;
}

static void game_over(void)
{
    static const int medals[4] = MEDAL_SCORES;
    int best_now = 0;
    for (int p = 0; p < W.players; p++)
        if (W.p[p].score > best_now) best_now = W.p[p].score;
    SV.runs++;
    int m = W.players == 1 ? hu_medal_of(W.p[0].score, medals) : 0;
    if (m) SV.medals[m - 1]++;
    if (best_now > run_best) { run_best = best_now; new_best = 1; }
    if (best_now > SV.best) SV.best = (uint16_t)best_now;
    if (W.players >= 2 && best_now > SV.best_multi) SV.best_multi = (uint16_t)best_now;
    /* (a bot's hand is not the owner's, and wild drumming teaches nothing: most presses near a note were good ones) */
    int hits = W.p[0].greats + W.p[0].goods;
    if (!is_bot(0) && hits * 3 >= W.p[0].presses * 2) {
        if (W.p[0].presses >= 8) SV.lag[touch] = (int16_t)W.p[0].lag, SV.lag_known |= (uint8_t)(1 << touch);
        if (other_presses >= 8) SV.lag[!touch] = (int16_t)other_lag, SV.lag_known |= (uint8_t)(1 << !touch);
    }
    save_store();
    runs_done++;
    rs_log("run %d over at frame %u: score %d (best %d), round %d, %d s", runs_done, rs_frame_count(), W.p[0].score, SV.best,
           W.round, W.t / SEC);
    ha_play(HA_GAMEOVER);
    if (m) ha_play(HA_MEDAL);
    go(ST_OVER);
}

static void play_sounds(void)
{
    if (W.events & EV_CALL_LOW) blow(0, SFX_LOW, 62, RS_SCREEN_W / 2 - 24, 0x0e00, 1);
    if (W.events & EV_CALL_HIGH) blow(1, SFX_HIGH, 62, RS_SCREEN_W / 2 + 24, 0x0e00, 1);
    int cheer = 0, broken = 0;
    for (int p = 0; p < W.players; p++) {
        static const uint16_t pitch[MAX_PLAYERS] = {0x1000, 0x1200, 0x1400, 0x1800};    /* each toucan its own logs */
        int ev = W.ev[p], x = RS_SCREEN_W / 2 + (p * 2 - (W.players - 1)) * 36;
        /* a mistake never sounds like a hit: the log is mute */
        if (ev & EV_LOW && !(ev & EV_WRONG)) blow(0, SFX_LOW, 72, x - 24, pitch[p], 0);
        if (ev & EV_HIGH && !(ev & EV_WRONG)) blow(1, SFX_HIGH, 72, x + 24, pitch[p], 0);
        if (ev & EV_WRONG) blow(2, SFX_WRONG, 84, x, RS_PITCH_1, 0);
        else if (ev & EV_MISS) blow(2, SFX_MISS, 54, x, RS_PITCH_1, 0);
        else if (ev & EV_GREAT) blow(2, SFX_SPLAT, 40, x, W.ev[p] & EV_LOW ? 0x1000 : 0x1400, 1);
        if (ev & EV_CRACK) blow(p ? 1 : 0, SFX_BREAK, 72, x, 0x1c00, 0);        /* a short, high crack: once more and it splits */
        cheer |= (ev & EV_FLAWLESS) != 0;
        broken |= (ev & EV_BROKEN) != 0;
        if (ev & EV_BROKEN) rs_log("phrase %d broken by player %d at frame %u", W.round, p + 1, rs_frame_count());
        state_hash = (state_hash ^ (uint32_t)(W.p[p].score * 131 + W.p[p].in * 7 + W.p[p].lag)) * 16777619u;
    }
    if (W.events & (EV_JOIN | EV_GUEST)) blow(2, SFX_JOIN, 74, RS_SCREEN_W / 2, RS_PITCH_1, 1);
    else if (cheer) blow(2, SFX_CHEER, 64, RS_SCREEN_W / 2, RS_PITCH_1, 1);
    if (broken) {
        blow(0, SFX_HOUSE + HA_THUD, HA_VOL_CRASH, RS_SCREEN_W / 2, RS_PITCH_1, 0);
        blow(2, SFX_BREAK, 88, RS_SCREEN_W / 2, RS_PITCH_1, 0);
        hu_shake(3, 12);                                /* house rule: shake on a hit only, <= 4 px, <= 16 frames */
    }
    state_hash = (state_hash ^ (uint32_t)(W.now + W.round)) * 16777619u;
}

/* the logs the people struck in this frame */
static void hands(uint8_t hits[MAX_PLAYERS])
{
    uint8_t finger = touch_hits();
    for (int p = 0; p < W.players; p++) {
        uint16_t b = rs_pad_pressed(hu_player_pad(p));
        hits[p] = (uint8_t)(is_bot(p) ? 0 : (b & LEFT_BUTTONS ? 1 << LOW : 0) | (b & RIGHT_BUTTONS ? 1 << HIGH : 0) | (p ? 0 : finger));
    }
}

/* the count after a pause: the song's time in the picture, a run-up of three to four beats to the point where it stands; the
 * beats counted are the song's own, so that its next one comes in time */
static int32_t next_beat(void) { return W.now > ROW ? ROW + (W.now - ROW + 4 * ROW - 1) / (4 * ROW) * (4 * ROW) : ROW; }
static int32_t shown_now(void) { return W.now - (int32_t)((int64_t)count_us * ROW / W.row_us); }

static void count_start(void)
{
    count_us = (int)((int64_t)(W.now - next_beat() + 16 * ROW) * W.row_us / ROW);
    count = count_t = 0;
}

static void count_update(void)
{
    uint8_t hits[MAX_PLAYERS] = {0, 0, 0, 0};
    int n = 4 - (int)((next_beat() - shown_now() - 1) / (4 * ROW));
    count_t++;
    if (n != count) {
        count = n, count_t = 0;
        if (opt_sound) blow(2, SFX_TOK, 100, RS_SCREEN_W / 2, 0x2000, 0);
    }
    hands(hits);
    world_count(&W, shown_now(), hits);
    play_sounds();
    count_us -= 1000000 / SEC;
    if (count_us <= 0) count_us = count = 0;
}

static void play_update(void)
{
    uint8_t hits[MAX_PLAYERS];
    int us;
    int32_t now = clock_read(&us);
    hands(hits);
    for (int p = 0; p < W.players; p++)
        if (is_bot(p) && (!opt_botstop || W.p[p].score < opt_botstop + 2 * p)) hits[p] = bot_decide(&W, p, opt_botlevel, opt_botlag, now, us);
    if (st == ST_PLAY && !st_t) memset(hits, 0, sizeof hits);           /* the press that started the run */
    world_step(&W, now, us, hits);
    play_sounds();
    if (st == ST_PLAY && W.over_t) go(ST_DEAD);
    if (st == ST_DEAD && W.over_t >= OVER_WAIT) game_over();
}

/* the title: players join and leave (the kit's lobby), P1 starts */
static void title_update(void)
{
    int ev = hu_title_update(), tap = rs_touch_tap(NULL, NULL);
    if (ev & HU_TITLE_JOINED) ha_play(HA_CONFIRM);
    if (ev & HU_TITLE_LEFT) ha_play(HA_SELECT);
    if (ev & (HU_TITLE_JOINED | HU_TITLE_LEFT)) {
        int t = st_t;
        new_run(ST_TITLE);                      /* the world follows the players */
        st_t = t;
    }
    if ((ev & HU_TITLE_START) || tap || (opt_bot && st_t >= BOT_START)) {
        if (tap || (ev & HU_TITLE_START)) touch = tap;
        ha_play(HA_CONFIRM);
        new_run(ST_PLAY);
    }
}

static void game_update(void)
{
    if (st == ST_PLAY && (rs_pad_pressed(0) & (RS_BTN_SELECT | RS_BTN_START)) && st_t > 0) {
        paused = !paused;
        count_us = count = 0;
        if (!paused) count_start();
        ha_play(HA_PAUSE);
    }
    music_update();
    if (paused) return;
    hu_shake_step();
    if (count_us) {
        count_update();
        if (!count_us) hold(0);                 /* (the sound that starts now is the next frame's) */
        return;
    }
    switch (st) {
    case ST_TITLE:
        title_update();
        if (st == ST_PLAY) { music_update(); play_update(); }
        break;
    case ST_PLAY:
    case ST_DEAD:
        play_update();
        break;
    case ST_OVER: {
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
    view v = {st, st_t, run_best, new_best, paused, touch, count, count_t};
    world s = W;
    if (count_us) s.now = shown_now();
    draw_frame(&s, &v);
}

static void game_init(void)
{
    rs_screen_zoom(ZOOM_H);                     /* a phone held upright: zoomed (draw.c, DESIGN.md "Tall screen") */
    save_load();
    opt_music = rs_option_int("music", 1);
    opt_sound = rs_option_int("sound", 1);
    opt_solo = rs_option_int("solo", 0);
    sound_init();
    draw_init();                                /* hu_init (draw.c) */
    /* the title: P1's start inputs (the game's natural play inputs: the prompt shows them), up to 4 players */
    hu_title_cfg tc = {START_INPUTS, MAX_PLAYERS, HTR(PLAY), NULL, 0};
    hu_title_setup(&tc);
    opt_bot = rs_option_int("bot", 0);
    if (opt_bot > MAX_PLAYERS) opt_bot = MAX_PLAYERS;
    opt_botlevel = rs_option_int("botlevel", 1);
    opt_botlag = rs_option_int("botlag", 0);
    opt_round = rs_option_int("round", 0);
    opt_band = rs_option_int("band", 0);
    touch = rs_option_int("touch", 0) != 0;
    opt_botruns = rs_option_int("botruns", 1);
    opt_botstop = rs_option_int("botstop", 0);
    opt_seed_fixed = rs_option("seed") != NULL;
    opt_seed = (uint32_t)rs_option_int("seed", 0x5eed);
    int n = rs_option_int("players", 1);
    hu_players_set(n > opt_bot ? n : opt_bot > 0 ? opt_bot : 1);
    if (rs_option_int("title", 0)) opt_bot = 0;
    new_run(rs_option_int("ready", 0) && !rs_option_int("title", 0) ? ST_PLAY : ST_TITLE);
}

const world *game_world(void) { return &W; }

static void game_shutdown(void)
{
    if (!rs_option_int("dump", 0)) return;
    char sc[48] = "", hs[48] = "";
    for (int p = 0; p < W.players; p++) {
        size_t a = strlen(sc), b = strlen(hs);
        snprintf(sc + a, sizeof sc - a, "%s%d", p ? "," : "", W.p[p].score);
        snprintf(hs + b, sizeof hs - b, "%s%d", p ? "," : "", W.p[p].in);
    }
    rs_log("state: st=%d players=%d score=%d score2=%d best=%d runs=%d in=%s round=%d band=%d now=%d t=%d lag=%d touch=%d "
           "greats=%d goods=%d misses=%d errors=%d paused=%d hash=%08x scores=%s",
           st, W.players, W.p[0].score, W.p[1].score, SV.best, runs_done, hs, W.round, W.band, (int)W.now, W.t, W.p[0].lag / 16,
           touch, W.p[0].greats, W.p[0].goods, W.p[0].misses, W.p[0].errors, paused, state_hash, sc);
}

/* ---- save states: the SDK saves the console; here are the game's objects (tools/state_audit.py checks them) ---- */
#define S(v) rs_state_var("main." #v, &(v), sizeof(v))
static void game_state(void)
{
    S(W); S(st); S(st_t); S(paused); S(count_us); S(count); S(count_t); S(new_best); S(runs_done); S(run_best); S(touch);
    S(music); S(mtime); S(held); S(last_row); S(loops); S(other_lag); S(other_presses); S(state_hash);
    S(opt_bot); S(opt_botlevel); S(opt_botlag); S(opt_botstop); S(opt_botruns); S(opt_round); S(opt_band); S(opt_seed_fixed);
    S(opt_seed); S(opt_music); S(opt_sound); S(opt_solo);
    draw_state();
    hu_state();                                 /* the kit, with the title's lobby (who plays, on which pad) */
    ha_state();
}
#undef S

/* the SDK restarts the song on the state's row; the game's clock needs its very sample: where the last frame's sound began,
 * and that sound's length further */
static void game_state_loaded(void)
{
    uint64_t f = rs_frame_count();
    rs_music_time at = mtime;
    if (!held && f) at.sample += (int)(f * RS_AUDIO_RATE / RS_FPS - (f - 1) * RS_AUDIO_RATE / RS_FPS);
    if (music == 2) rs_music_seek(&at);
    draw_state_loaded();
}

const rs_game *rs_game_main(void)
{
    static const rs_game g = {"Toucan Tempo", "toucantempo", "0.1.0", game_init, game_update, game_draw,
                              game_shutdown, gm_assets, game_state, game_state_loaded, 2,
                              RS_SCREEN_W_MAX,      /* widescreen: any width (docs/spec.md "Widescreen") */
                              1};                   /* touch_native: player 1's fingers, menus included */
    return &g;
}
