/*
 * Ibex Ski Jump: the game flow (the title with friends joining, play, game over, pause), input, sound, save RAM, options,
 * save states and the test hooks.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/ibexjump/LICENSE.
 *
 * The house flow (docs/art-direction.md, "Title and players"): the title is the only menu. Pads 2-4 join with A (B leaves),
 * or friends share one phone: a tap on the "+" at the next player's place. P1 starts the run at once with A (or an extra
 * START INPUT); one press on the game-over panel (hu_over_back) goes BACK TO THE TITLE, with the same players.
 *
 * One button, all of it: any finger anywhere on the screen, or any button of the pad (rs_game.touch_native, docs/spec.md
 * "Touch"; DESIGN.md "Controls"). Select or Start pauses.
 *
 * Options (--opt key=value on the desktop runners):
 *   bot=N          the bot plays players 1..N (bot.c); botlevel=0..2; botruns=N runs; botstop=S lets go of the button at S
 *   seed=N         a fixed tour (default: from the frame of the first press)
 *   players=N      start with N players joined (1..4);  couch=1  they share this phone;  ready=1  skip the title
 *   stage=N        a run starts at hill N (from 0; 6: the second round);  touch=1  the hints for a finger
 *   title=1        stay on the title whatever bot and ready say (the launcher's card)
 *   dump=1         log the final state at exit (tests); music=0, sound=0
 */
#include "game.h"
#include "assets.h"
#include "house_ui.h"
#include "house_audio.h"
#include <stdio.h>
#include <string.h>

#define ANY_BUTTON    (RS_BTN_A | RS_BTN_B | RS_BTN_X | RS_BTN_Y | HU_IN_DPAD)
#define START_INPUTS  (RS_BTN_B | RS_BTN_Y | HU_IN_DPAD | RS_BTN_START)      /* (X: a friend more) */

static int opt_bot, opt_botlevel, opt_botstop, opt_botruns, opt_stage, opt_seed_fixed, opt_music, opt_sound;
static uint32_t opt_seed;
static world W;
static int st, st_t, paused, new_best, runs_done;
static int run_best;                          /* the record when the run started (a replay never sees a newer one) */
static int touch, couch;                      /* player 1 last used a finger (the hints), not a pad; the friends share this phone */
static int release;                           /* the press that started the run does not count before it is let go */
static int music, music_vol;                  /* the tune playing: 0 none, 1 the valley's, 2 the summit's; its volume, Q4 */
static int air_vol, sing_vol, next_voice;     /* the wind's two voices; the one the next sound takes */
static uint32_t state_hash = 2166136261u;
static int16_t snd_buf[HA_RATE / 2];          /* start-up scratch (state_audit.txt) */

/* ---- save RAM: the best score, the longest jump of each hill (house convention: checked, versioned, committed) -------- */
typedef struct save_data {
    char magic[4];
    uint8_t version, pad[3];
    uint16_t best, best_multi;
    uint32_t runs;
    uint16_t medals[4];
    uint16_t record[HILLS];
    uint16_t sum;
} save_data;
static save_data SV;
#define SAVE_VERSION 2                    /* 2: the first hill lost ends the tour */
static const char MAGIC[5] = "IBEX";      /* 4 letters of the game (tools/new_game.py) */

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
    } else if (SV.version == 1) {               /* a tour had three bells: its score does not compare; the longest jumps do */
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
#define SING_LOOP 1600                    /* frames: 40, 60 and 80 whole waves */

/* the wind: noise, hollowed out, its end faded into its beginning so that it goes round and round */
static void make_wind(void)
{
    enum { N = 7000, X = 1200, M = N - X };
    uint32_t s = 0x1be8;
    int32_t lo = 0, hi = 0;
    for (int i = 0; i < N; i++) {
        s = s * 1664525u + 1013904223u;
        int32_t n = (int32_t)(s >> 16) - 32768;
        lo += (n - lo) / 3;
        hi += (lo - hi) / 17;
        snd_buf[i] = (int16_t)((lo - hi) * 9 / 10);
    }
    for (int i = 0; i < X; i++) snd_buf[i] = (int16_t)((snd_buf[i] * i + snd_buf[M + i] * (X - i)) / X);
    rs_sample_pcm16(SFX_WIND, snd_buf, M, HA_RATE / 2, 0);
    memset(snd_buf, 0, sizeof snd_buf);
}

/* a sound of the synthesiser, kept at half its rate: ten sounds and the wind fit in the console's sample memory */
static void keep(ha_synth *s, int slot, int ms)
{
    int n = ha_ms(ms) / 2;
    for (int i = 0; i < n; i++) s->buf[i] = (int16_t)((s->buf[i * 2] + s->buf[i * 2 + 1]) / 2);
    rs_sample_pcm16(slot, s->buf, n, HA_RATE / 2, -1);
    memset(s->buf, 0, (size_t)s->len * sizeof *s->buf);
}

static void sound_init(void)
{
    ha_synth s;
    make_wind();
    for (int i = 0; i < SING_LOOP; i++) {                /* the air that carries: a chord, very soft */
        int a = (int)((int64_t)i * 40 * 360 * 256 / SING_LOOP % (360 * 256)), b = (int)((int64_t)i * 60 * 360 * 256 / SING_LOOP % (360 * 256));
        snd_buf[i] = (int16_t)(isin(a) * 2 + isin(b) * 3 / 2 + isin(a * 2 % (360 * 256)) / 2);
    }
    rs_sample_pcm16(SFX_SING, snd_buf, SING_LOOP, HA_RATE / 2, 0);
    ha_begin(&s, snd_buf, HA_RATE / 2, 0x5eed1234u);
    ha_tone(&s, 0, 523, 523, 240, 50, 80);              /* a flag of the in-run: do, mi, sol (pitched) ... */
    ha_tone(&s, 0, 1046, 1046, 160, 18, 40);
    keep(&s, SFX_FLAG, 250);
    ha_tone(&s, 0, 300, 620, 150, 40, 60);              /* ... and the push at the lip */
    ha_tone(&s, 0, 1046, 1046, 260, 36, 90);
    ha_hiss(&s, 0, 170, 40, 1);
    keep(&s, SFX_JUMP, 270);
    ha_tone(&s, 0, 340, 900, 170, 34, 90);              /* over it goes */
    ha_hiss(&s, ha_ms(20), 190, 26, 1);
    keep(&s, SFX_FLIP, 215);
    for (int k = 0; k < 4; k++) {                       /* ... and round */
        static const uint16_t f[4] = {523, 659, 784, 1046};
        ha_tone(&s, ha_ms(k * 55), f[k], f[k], 130, 34, 50);
    }
    keep(&s, SFX_TADA, 300);
    ha_tone(&s, 0, 150, 70, 130, 70, 50);               /* the skis are down: a thump, a carving hiss */
    ha_hiss(&s, 0, 370, 46, 1);
    keep(&s, SFX_LAND, 380);
    ha_tone(&s, 0, 170, 45, 220, 90, 90);               /* head over heels */
    ha_hiss(&s, 0, 370, 80, 2);
    ha_tone(&s, ha_ms(170), 140, 60, 120, 60, 50);
    keep(&s, SFX_CRASH, 380);
    for (int k = 0; k < 3; k++) {                       /* the public: bells and bleats */
        ha_tone(&s, ha_ms(k * 120), 1244 + k * 90, 1244 + k * 90, 150, 24, 40);
        ha_tone(&s, ha_ms(k * 120), 1866 + k * 60, 1866 + k * 60, 90, 14, 25);
        for (int i = 0; i < 6; i++) ha_tone(&s, ha_ms(40 + k * 130 + i * 18), i & 1 ? 430 + k * 50 : 390 + k * 50, i & 1 ? 400 + k * 50 : 420 + k * 50, 20, 20, 0);
    }
    keep(&s, SFX_CHEER, 420);
    for (int i = 0; i < 9; i++) ha_tone(&s, ha_ms(i * 34), 420 - i * 22, 400 - i * 22, 36, 30, 0);      /* a sad bleat */
    keep(&s, SFX_AWW, 330);
    ha_tone(&s, 0, 880, 872, 290, 40, 120);             /* the cow bell */
    ha_tone(&s, 0, 1330, 1322, 220, 28, 60);
    keep(&s, SFX_BELL, 300);
    ha_tone(&s, 0, 660, 660, 60, 40, 0);                /* off the bar */
    ha_hiss(&s, ha_ms(50), 165, 30, 2);
    keep(&s, SFX_GATE, 220);
    ha_init(SFX_HOUSE);                                 /* HA_CONFIRM, HA_PAUSE, HA_MEDAL, HA_GAMEOVER... */
    ha_sound_on(opt_sound);
}

/* in a run voices 2 and 3 are the wind's: the other sounds take turns on 0 and 1 */
static void sfx(int id, int vol, int pitch, int echo)
{
    if (!opt_sound) return;
    int v = !rs_voice_active(0) ? 0 : !rs_voice_active(1) ? 1 : (next_voice ^= 1);
    if (!rs_voice_play(v, id, pitch, vol, 64, NULL)) rs_voice_echo(v, echo);
}

/* the wind sings: louder and higher with the speed; a chord while the ibex lies well on the air; on the snow a hiss */
static void air_update(void)
{
    const ibex *j = &W.j;
    int on = st == ST_PLAY && !paused && opt_sound, fly = W.phase == PH_AIR, run = W.phase == PH_RUN || W.phase == PH_SLIDE;
    int v = (int)(j->vx + (fly ? W.wind + (j->vy > 0 ? j->vy : -j->vy) / 2 : 0)) / 16;              /* Q8 px a frame */
    int blow = (int)(W.wind < 0 ? -W.wind : W.wind) / 60, off = j->lean / 256 - LEAN_BEST;
    int want = !on ? 0 : fly ? 5 + v / 90 : run ? 5 + v / 48 : W.phase <= PH_GATE ? 4 + blow : 0;
    int carry = on && fly && !j->flip && !j->flare && W.ph_t > 10 && off > -30 && off < 30 ? 30 - (off < 0 ? -off : off) : 0;
    if (want > 22) want = 22;
    if (carry > 14) carry = 14;
    air_vol += (want * 16 - air_vol) / 5;
    sing_vol += (carry * 16 - sing_vol) / 7;
    int gust = W.shake / 2, pitch = fly ? 0x0a00 + v * 3 + gust : run ? 0x1a00 + v * 2 : 0x0b00 + blow * 24 + gust;
    if (air_vol < 16) rs_voice_release(3);
    else if (!rs_voice_active(3)) rs_voice_play(3, SFX_WIND, pitch, air_vol / 16, 64, NULL);
    else rs_voice_set(3, pitch, air_vol / 16, 64);
    if (sing_vol < 16) { if (rs_voice_active(2) && st == ST_PLAY) rs_voice_release(2); }
    else if (!rs_voice_active(2)) rs_voice_play(2, SFX_SING, 0x0c00 + v, sing_vol / 16, 64, NULL);
    else rs_voice_set(2, 0x0c00 + v, sing_vol / 16, 64);
}

/* the tune: the valley's, the summit's from the second round on (the same melody, faster, with a drum). In the air it steps
 * back: the wind sings there */
static void music_update(void)
{
    int want = st == ST_PLAY && world_level(&W) ? 2 : 1, vol = st == ST_PLAY && W.phase == PH_AIR ? 18 : HA_MUSIC_VOL;
    if (!opt_music) want = 0;
    if (want != music) {
        if (music) ha_music(NULL, 0);
        if (want) ha_music(want == 2 ? "music/summit.mod" : "music/tune.mod", 1);
        music = want;
    }
    music_vol += (vol * 16 - music_vol) / 10;
    if (vol * 16 > music_vol) music_vol++;
    if (music) rs_music_volume(music_vol / 16);
}

/* ---- flow ----------------------------------------------------------------------------------------------------------- */
static void go(int s) { st = s; st_t = 0; }

static void new_run(int state)
{
    uint32_t seed = opt_seed_fixed ? opt_seed : opt_seed ^ (uint32_t)rs_frame_count() * 2654435761u;
    world_init(&W, hu_players(), seed, SV.record);
    if (opt_stage) world_start(&W, opt_stage);
    new_best = 0;
    run_best = SV.best;
    release = 1;
    go(state);
}

static int is_bot(int p) { return p < opt_bot; }

/* the button of the player whose turn it is */
static int read_button(void)
{
    int p = W.who, port = hu_player_pad(p), finger = 0;
    for (int i = 0; i < RS_TOUCH_MAX; i++) {
        const rs_touch_point *t = rs_touch(i);
        if (t && t->down) finger = 1;
    }
    if (finger) touch = 1;
    else if (rs_pad(0) & ANY_BUTTON) touch = 0;
    if (is_bot(p)) return !(opt_botstop && W.p[p].score >= opt_botstop) && bot_decide(&W, opt_botlevel);
    int held = ((rs_pad(port) | (couch ? rs_pad(0) : 0)) & ANY_BUTTON) != 0 || (finger && (couch || port == 0));
    if (!held) release = 0;
    return held && !release;
}

static void game_over(void)
{
    static const int medals[4] = MEDAL_SCORES;
    int best_now = 0;
    for (int p = 0; p < W.players; p++)
        if (W.p[p].score > best_now) best_now = W.p[p].score;
    if (best_now > 65535) best_now = 65535;
    SV.runs++;
    int m = W.players == 1 ? hu_medal_of(W.p[0].score, medals) : 0;
    if (m) SV.medals[m - 1]++;
    if (W.players == 1) {                       /* friends make one tour of six hills: their record is another one */
        if (best_now > run_best) { run_best = best_now; new_best = 1; }
        if (best_now > SV.best) SV.best = (uint16_t)best_now;
    } else if (best_now > SV.best_multi) SV.best_multi = (uint16_t)best_now;
    save_store();
    runs_done++;
    rs_log("run %d over at frame %u: score %d (best %d), %d jumps, %d s", runs_done, rs_frame_count(), W.p[0].score, SV.best,
           W.p[0].jumps, W.t / SEC);
    ha_play(HA_GAMEOVER);
    if (m) ha_play(HA_MEDAL);
    go(ST_OVER);
}

static void play_update(void)
{
    world_step(&W, read_button());
    int ev = W.events;
    const ibex *j = &W.j;
    if (ev & EV_GO) sfx(SFX_GATE, 70, RS_PITCH_1, 0);
    if (ev & EV_BEAT1) sfx(SFX_FLAG, 76, 0x1000, 1);
    if (ev & EV_BEAT2) sfx(SFX_FLAG, 80, 0x142a, 1);
    if (ev & EV_BEAT3) sfx(SFX_FLAG, 84, 0x17f9, 1);
    if (ev & EV_EARLY) sfx(SFX_HOUSE + HA_THUD, 60, RS_PITCH_1, 0);
    if (ev & EV_JUMP) sfx(SFX_JUMP, 60 + W.pts_take * 6, W.pts_take >= PTS_TAKEOFF ? 0x1000 : 0x0d00 + W.pts_take * 0x60, 1);
    if (ev & EV_FLIP) sfx(SFX_FLIP, HA_VOL_ACTION, RS_PITCH_1, 0);
    if (ev & EV_FLIPPED) sfx(SFX_TADA, HA_VOL_ACTION, j->flips > 2 ? 0x17f9 : j->flips > 1 ? 0x142a : 0x1000, 1);
    if (ev & EV_MARK) sfx(SFX_BELL, HA_VOL_ACTION, 0x142a, 1);
    if (ev & EV_LAND) {
        sfx(SFX_LAND, W.land == LD_BELLY ? 100 : 84, W.land == LD_BELLY ? 0x0c00 : RS_PITCH_1, 0);
        if (W.land == LD_BELLY) hu_shake(2, 8);
    }
    if (ev & EV_CRASH) { sfx(SFX_CRASH, HA_VOL_CRASH, W.land == LD_GAP ? 0x0a00 : RS_PITCH_1, 0); hu_shake(3, 12); }
    else if (ev & EV_LOST) { sfx(SFX_HOUSE + HA_THUD, HA_VOL_CRASH, RS_PITCH_1, 0); hu_shake(3, 12); }     /* short of the flag */
    if (ev & (EV_LAND | EV_CRASH))
        rs_log("jump %d on hill %d at frame %u: %d m of %d, %s, style %d", W.p[W.who].jumps, W.hill, rs_frame_count(), W.metres, W.mark,
               W.land == LD_TELE ? "telemark" : W.land == LD_CLEAN ? "clean" : W.land == LD_BELLY ? "belly" : W.land == LD_GAP ? "gorge" : "crash",
               W.pts_take + W.pts_air + W.pts_land + W.pts_flip);
    if (W.ph_t == 26 && (W.phase == PH_SLIDE || W.phase == PH_DOWN)) {      /* the public has seen it */
        if (W.beat) sfx(SFX_CHEER, 84, RS_PITCH_1, 1);
        else if (W.players == 1 || W.phase == PH_DOWN) sfx(SFX_AWW, 80, RS_PITCH_1, 1);
    }
    if (W.ph_t == 58 && W.phase == PH_SLIDE) {
        if (W.rec || (W.beat && W.players == 1 && W.hill == HILLS - 1)) sfx(SFX_HOUSE + HA_MEDAL, 80, RS_PITCH_1, 0);
        else if (W.perfect) sfx(SFX_BELL, HA_VOL_ACTION, RS_PITCH_1, 1);
    }
    if (ev & EV_CUP) rs_log("cup at frame %u", rs_frame_count());
    state_hash = (state_hash ^ (uint32_t)(j->x + j->y * 7 + j->lean)) * 16777619u;
    state_hash = (state_hash ^ (uint32_t)(W.p[W.who].score * 131 + W.phase + W.wind * 3)) * 16777619u;
    if (ev & EV_OVER) game_over();
}

/* the title: friends join and leave (the kit's lobby; on one phone by its "+"), P1 starts */
static void title_update(void)
{
    int ev = hu_title_update(), tx, ty;
    if (rs_touch_tap(&tx, &ty)) {
        int tap = draw_title_pick(tx - rs_screen_origin_x(), ty - rs_screen_origin_y());
        if (tap > 1 && tap == hu_players() + 1) { hu_players_set(tap); couch = 1; ev |= HU_TITLE_JOINED; }
        else if (tap > 1 && tap == hu_players() && couch) { hu_players_set(tap - 1); ev |= HU_TITLE_LEFT; }
        else if (!tap) ev |= HU_TITLE_START;
    }
    ev = hu_title_share(ev, &couch, MAX_PLAYERS);       /* one pad for all: X adds a friend, B takes one away */
    if (rs_touch_count()) touch = 1;
    else if (rs_pad(0)) touch = 0;
    if (hu_players() < 2) couch = 0;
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
    if (st == ST_PLAY && (rs_pad_pressed(0) & (RS_BTN_SELECT | RS_BTN_START))) {
        paused = !paused;
        sfx(SFX_HOUSE + HA_PAUSE, 70, RS_PITCH_1, 0);
    }
    music_update();
    air_update();
    if (paused) return;
    hu_shake_step();
    switch (st) {
    case ST_TITLE:
        title_update();
        break;
    case ST_PLAY:
        play_update();
        break;
    case ST_OVER: {
        int back = 0;
        world_step(&W, 0);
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

static void game_draw(void) { draw_frame(&W, st, st_t, run_best, new_best, paused, touch, couch); }

static void game_init(void)
{
    rs_screen_zoom(ZOOM_H);                     /* a phone held upright: zoomed, more hill below (draw.c, DESIGN.md) */
    save_load();
    opt_music = rs_option_int("music", 1);
    opt_sound = rs_option_int("sound", 1);
    music_vol = HA_MUSIC_VOL * 16;
    sound_init();
    draw_init();                                /* hu_init (draw.c) */
    /* the title: P1's start inputs (the game's natural play inputs: the prompt shows them), up to 4 players */
    hu_title_cfg tc = {START_INPUTS, MAX_PLAYERS, HTR(PLAY), NULL, 0};
    hu_title_setup(&tc);
    opt_bot = rs_option_int("bot", 0);
    if (opt_bot > MAX_PLAYERS) opt_bot = MAX_PLAYERS;
    opt_botlevel = rs_option_int("botlevel", 1);
    opt_stage = rs_option_int("stage", 0);
    touch = rs_option_int("touch", 0);
    couch = rs_option_int("couch", 0);
    opt_botruns = rs_option_int("botruns", 1);
    opt_botstop = rs_option_int("botstop", 0);
    opt_seed_fixed = rs_option("seed") != NULL;
    opt_seed = (uint32_t)rs_option_int("seed", 0x5eed);
    int n = rs_option_int("players", 1);
    if (couch && n < 2) n = 2;
    hu_players_set(n > opt_bot ? n : opt_bot > 0 ? opt_bot : 1);
    if (rs_option_int("title", 0)) opt_bot = 0;
    new_run(rs_option_int("ready", 0) && !rs_option_int("title", 0) ? ST_PLAY : ST_TITLE);
}

static void game_shutdown(void)
{
    if (!rs_option_int("dump", 0)) return;
    rs_log("state: st=%d players=%d who=%d score=%d score2=%d best=%d runs=%d stage=%d phase=%d mark=%d metres=%d land=%d beat=%d "
           "jumps=%d teles=%d flips=%d jumped=%d held=%d couch=%d t=%d paused=%d hash=%08x",
           st, W.players, W.who, W.p[0].score, W.p[1].score, SV.best, runs_done, W.stage, W.phase, W.mark, W.metres, W.land,
           W.beat, W.p[0].jumps, W.p[0].teles, W.p[0].flips, W.j.jumped, W.j.held, couch, W.t, paused, state_hash);
}

/* ---- save states: the SDK saves the console; here are the game's objects (tools/state_audit.py checks them) ---- */
#define S(v) rs_state_var("main." #v, &(v), sizeof(v))
static void game_state(void)
{
    S(W); S(st); S(st_t); S(paused); S(new_best); S(runs_done); S(run_best); S(touch); S(couch); S(release);
    S(music); S(music_vol); S(air_vol); S(sing_vol); S(next_voice); S(state_hash);
    S(opt_bot); S(opt_botlevel); S(opt_stage); S(opt_botstop); S(opt_botruns); S(opt_seed_fixed); S(opt_seed); S(opt_music); S(opt_sound);
    draw_state();
    hu_state();                                 /* the kit, with the title's lobby (who plays, on which pad) */
    ha_state();
}
#undef S

const rs_game *rs_game_main(void)
{
    static const rs_game g = {"Ibex Ski Jump", "ibexjump", "0.1.0", game_init, game_update, game_draw,
                              game_shutdown, gm_assets, game_state, draw_state_loaded, 2,
                              RS_SCREEN_W_MAX,      /* widescreen: any width (docs/spec.md "Widescreen") */
                              1};                   /* touch_native: player 1's fingers, menus included */
    return &g;
}
