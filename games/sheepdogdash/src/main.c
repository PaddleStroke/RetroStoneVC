/*
 * Sheepdog Dash: the game flow (the title with players 2-4 joining, play, game over, pause), input, sound, save RAM,
 * options, save states and the test hooks.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/sheepdogdash/LICENSE.
 *
 * The house flow (docs/art-direction.md, "Title and players"): the title is the only menu. Pads 2-4 join with A
 * (B leaves); P1 starts the run at once with A (or an extra START INPUT); one press on the game-over panel (hu_over_back)
 * goes BACK TO THE TITLE, with the same players.
 *
 * Touch (rs_game.touch_native, docs/spec.md "Touch"; player 1, DESIGN.md "Controls"): a tap on the title starts, a tap on
 * the game-over panel goes back. In a run the dog runs to the finger (a little above it, so that it is seen) while it is
 * down; a quick tap barks, and so does a second finger. Only a finger that went down while the run was playing counts.
 *
 * Options (--opt key=value on the desktop runners):
 *   bot=N          the bot plays players 1..N (bot.c); botlevel=0..2; botruns=N runs; botstop=S stops at S (P2-P4: S+2..)
 *   seed=N         a fixed run (default: from the frame of the first press)
 *   players=N      start with N players joined (1..4);  ready=1  skip the title;  touch=1  the hints for a finger
 *   field=N        a run starts at field N (from 0; screenshots, tests)
 *   title=1        stay on the title whatever bot and ready say (the launcher's card)
 *   dump=1         log the final state at exit (tests); music=0, sound=0
 */
#include "game.h"
#include "assets.h"
#include "house_ui.h"
#include "house_audio.h"
#include <stdio.h>
#include <string.h>

/* the D-pad runs, A (and B, X, Y) barks; they all start; Select (or Start in a run) pauses */
#define ACT_BUTTONS   (RS_BTN_A | RS_BTN_B | RS_BTN_X | RS_BTN_Y)
#define START_INPUTS  (ACT_BUTTONS | HU_IN_DPAD | RS_BTN_START)
#define FINGER_WAIT   5         /* a finger steers after this many frames, or once it moved: a quick tap only barks */
#define FINGER_TAP    14        /* ... if it was down for less than this */
#define FINGER_UP     22        /* px: the dog keeps this far above the finger (less at the screen's bottom) */
#define JIG_FIELD     4         /* the music hurries from this field on */

static int opt_bot, opt_botlevel, opt_botstop, opt_botruns, opt_field, opt_seed_fixed, opt_music, opt_sound;
static uint32_t opt_seed;
static world W;
static int st, st_t, paused, new_best, runs_done;
static int run_best;                          /* the record when the run started (a replay never sees a newer one) */
static int touch;                             /* player 1 last used a finger (the hints), not a pad */
static int finger[RS_TOUCH_MAX];              /* each finger: 0 does not count, 1 waits, 2 steers, 3 barked */
static int music;                             /* the tune playing: 0 none, 1 the calm one, 2 the jig */
static uint32_t state_hash = 2166136261u;
static int16_t snd_buf[HA_RATE / 2];          /* start-up scratch (state_audit.txt) */

/* ---- save RAM: the best score (house convention: checked, versioned, committed at each game over) -------------- */
typedef struct save_data {
    char magic[4];
    uint8_t version, pad[3];
    uint16_t best, best_multi;              /* best: of both shapes (the launcher reads it) */
    uint32_t runs;
    uint16_t medals[4];
    uint16_t best_of[2];                    /* the wide fields' best, the tall ones' (a tall one scores less) */
    uint16_t sum;
} save_data;
static save_data SV;
static const char MAGIC[5] = "SHEP";      /* 4 letters of the game (tools/new_game.py) */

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
    if (memcmp(SV.magic, MAGIC, 4) || SV.version != 2 || SV.sum != save_sum(&SV)) {
        memset(&SV, 0, sizeof SV);
        memcpy(SV.magic, MAGIC, 4);
        SV.version = 2;
    }
}

static void save_store(void)
{
    SV.sum = save_sum(&SV);
    memcpy(rs_sram(), &SV, sizeof SV);
    rs_sram_commit();
}

/* ---- sound: the game's own sounds (the house synthesiser), then the house set -------------------------------------- */
/* a bleat: a reedy note that trembles; f: its pitch, n: how many tremors */
static void bleat(ha_synth *s, int f, int n)
{
    for (int k = 0; k < n; k++) {
        int at = ha_ms(k * 46), v = k == 0 ? 20 : 30 - k * 20 / n, g = f - k * f / 60 + (k & 1 ? f / 40 : 0);
        ha_tone(s, at, g, g - f / 30, 54, v, 40);
        ha_tone(s, at, g * 2, g * 2 - f / 15, 52, v * 9 / 10, 34);
        ha_tone(s, at, g * 3, g * 3 - f / 10, 50, v * 7 / 10, 30);
        ha_tone(s, at, g * 5, g * 5 - f / 6, 46, v * 4 / 10, 22);
    }
}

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
    ha_tone(&s, 0, 620, 240, 70, 60, 34);               /* the bark: two short woofs */
    ha_tone(&s, 0, 1240, 430, 55, 26, 24);
    ha_hiss(&s, 0, 38, 30, 1);
    ha_tone(&s, ha_ms(95), 700, 250, 90, 64, 40);
    ha_tone(&s, ha_ms(95), 1400, 460, 70, 28, 26);
    ha_hiss(&s, ha_ms(95), 44, 32, 1);
    store_low(&s, SFX_BARK, 200);
    bleat(&s, 392, 8);                                  /* baa: a sheep, a lamb */
    store_low(&s, SFX_BAA, 420);
    bleat(&s, 540, 6);
    store_low(&s, SFX_BAA2, 330);
    ha_tone(&s, 0, 1047, 1047, 200, 44, 50);            /* through the gate: a small bell (pitched up by the chain) */
    ha_tone(&s, 0, 2637, 2637, 120, 16, 30);
    ha_tone(&s, 0, 330, 520, 60, 30, 20);
    ha_store(&s, SFX_IN, 200);
    for (int k = 0; k < 3; k++) {                       /* the bell: time is up */
        ha_tone(&s, ha_ms(k * 130), 988, 984, 200, 34, 80);
        ha_tone(&s, ha_ms(k * 130), 2470, 2460, 150, 16, 50);
        ha_tone(&s, ha_ms(k * 130), 1480, 1476, 180, 14, 60);
    }
    store_low(&s, SFX_BELL, 360);
    ha_tone(&s, 0, 1760, 1740, 34, 34, 10);             /* the last seconds */
    ha_store(&s, SFX_TICK, 45);
    ha_tone(&s, 0, 311, 311, 150, 40, 0);               /* the tractor's horn: two notes */
    ha_tone(&s, 0, 392, 392, 150, 34, 0);
    ha_tone(&s, ha_ms(190), 311, 308, 210, 40, 0);
    ha_tone(&s, ha_ms(190), 392, 388, 210, 34, 0);
    store_low(&s, SFX_HORN, 415);
    ha_tone(&s, 0, 1180, 860, 60, 30, 30);              /* the fox: a yap */
    ha_tone(&s, ha_ms(80), 1320, 780, 90, 32, 40);
    store_low(&s, SFX_FOX, 185);
    ha_hiss(&s, 0, 170, 40, 2);                         /* into the pond */
    ha_tone(&s, 0, 420, 180, 90, 26, 40);
    ha_tone(&s, ha_ms(70), 520, 900, 60, 16, 30);
    store_low(&s, SFX_SPLASH, 160);
    static const int cheer[4] = {587, 740, 880, 1175};  /* the whole flock: d, f sharp, a, d */
    for (int k = 0; k < 4; k++) {
        ha_tone(&s, ha_ms(k * 75), cheer[k], cheer[k], k == 3 ? 240 : 110, 38, k == 3 ? 100 : 50);
        ha_tone(&s, ha_ms(k * 75), cheer[k] * 2, cheer[k] * 2, 90, 14, 30);
    }
    store_low(&s, SFX_CHEER, 340);
    ha_tone(&s, 0, 2093, 2093, 40, 30, 14);             /* a second paid */
    ha_store(&s, SFX_PAY, 50);
    ha_init(SFX_HOUSE);                                 /* HA_CONFIRM, HA_PAUSE, HA_MEDAL, HA_GAMEOVER... */
    ha_sound_on(opt_sound);
}

static void sfx_at(int id, int x)
{
    static const uint8_t vol[SFX_COUNT] = {HA_VOL_ACTION, 44, 40, 70, 80, 44, 56, 60, 60, HA_VOL_ACTION, 40};
    int ox = (RS_SCREEN_W - W.w) / 2 + x;
    ha_play_slot(id, vol[id], ox < 0 ? 0 : ox > 319 ? 319 : ox, id == SFX_BELL);
}

/* the tune: the calm one, the jig from JIG_FIELD of a run on (the same melody, faster, with drums) */
static void music_update(void)
{
    int want = (st == ST_PLAY || st == ST_DEAD) && W.f.n >= JIG_FIELD ? 2 : 1;
    if (!opt_music) want = 0;
    if (want == music) return;
    if (music) ha_music(NULL, 0);
    if (want) ha_music(want == 2 ? "music/jig.mod" : "music/tune.mod", 1);
    music = want;
}

/* ---- flow ----------------------------------------------------------------------------------------------------------- */
static void go(int s) { st = s; st_t = 0; }

static void new_run(int state)
{
    uint32_t seed = opt_seed_fixed ? opt_seed : opt_seed ^ (uint32_t)rs_frame_count() * 2654435761u;
    world_init(&W, hu_players(), seed, draw_tall());
    if (state != ST_TITLE) world_skip(&W, opt_field);
    new_best = 0;
    run_best = SV.best_of[W.tall];
    go(state);
}

static int is_bot(int p) { return p < opt_bot; }

/* the fingers, every update: where player 1's dog is sent, and its bark */
static void touch_update(input *in)
{
    int ox, oy, steers = 0;
    in->go = in->bark = 0;
    draw_view(&W, &ox, &oy);
    for (int i = 0; i < RS_TOUCH_MAX; i++) {
        const rs_touch_point *t = rs_touch(i);
        if (t && t->pressed) touch = 1;
        if (!t || (!t->pressed && !finger[i]) || st != ST_PLAY || paused) {
            finger[i] = 0;
            continue;
        }
        if (t->pressed) {                               /* a second finger barks at once */
            int other = 0;
            for (int k = 0; k < RS_TOUCH_MAX; k++) other |= k != i && finger[k] && finger[k] < 3;
            finger[i] = other ? 3 : 1;
            in->bark |= other;
        }
        if (!t->down) {
            if (finger[i] < 3 && t->frames < FINGER_TAP && !t->moved) in->bark = 1;
            finger[i] = 0;
            continue;
        }
        if (finger[i] == 1 && (t->frames >= FINGER_WAIT || t->moved)) finger[i] = 2;
        if (finger[i] != 2 || steers) continue;
        steers = 1;
        int left = rs_screen_height() - t->y, up = left < FINGER_UP * 2 ? left / 2 : FINGER_UP;
        in->go = 1;
        in->tx = t->x - rs_screen_origin_x() - ox;
        in->ty = t->y - rs_screen_origin_y() - oy - up;
        in->tx = in->tx < 0 ? 0 : in->tx > W.w ? W.w : in->tx;
        in->ty = in->ty < 0 ? 0 : in->ty > W.h ? W.h : in->ty;
    }
    if (rs_pad(0)) touch = 0;
}

static void read_input(int p, input *in, const input *finger_in)
{
    memset(in, 0, sizeof *in);
    if (is_bot(p)) {
        if (opt_botstop && W.d[p].score >= opt_botstop + 2 * p) return;     /* P2-P4: +2 each */
        bot_decide(&W, p, opt_botlevel, in);
        return;
    }
    int port = hu_player_pad(p);
    uint16_t b = rs_pad(port);
    if (p == 0) *in = *finger_in;
    in->dx = ((b & RS_BTN_RIGHT) != 0) - ((b & RS_BTN_LEFT) != 0);
    in->dy = ((b & RS_BTN_DOWN) != 0) - ((b & RS_BTN_UP) != 0);
    if (in->dx || in->dy) in->go = 0;
    if ((rs_pad_pressed(port) & ACT_BUTTONS) && W.t > 1) in->bark = 1;      /* (not the press that starts the run) */
}

static void game_over(void)
{
    static const int medals[2][4] = MEDAL_SCORES;
    int best_now = 0;
    for (int p = 0; p < W.players; p++)
        if (W.d[p].score > best_now) best_now = W.d[p].score;
    SV.runs++;
    int m = W.players == 1 ? hu_medal_of(W.d[0].score, medals[W.tall]) : 0;
    if (m) SV.medals[m - 1]++;
    if (best_now > run_best) { run_best = best_now; new_best = 1; }
    if (best_now > SV.best_of[W.tall]) SV.best_of[W.tall] = (uint16_t)best_now;
    if (best_now > SV.best) SV.best = (uint16_t)best_now;
    if (W.players >= 2 && best_now > SV.best_multi) SV.best_multi = (uint16_t)best_now;
    save_store();
    runs_done++;
    rs_log("run %d over at frame %u: score %d (best %d), %d s", runs_done, rs_frame_count(), W.d[0].score, SV.best, W.t / SEC);
    ha_play(HA_GAMEOVER);
    if (m) ha_play(HA_MEDAL);
    go(ST_OVER);
}

static void play_update(const input *finger_in)
{
    static const uint16_t pitch[CHAIN_MAX] = {0x1000, 0x11f6, 0x142a, 0x17f9, 0x1ae8};      /* do, re, mi, sol, la */
    input in[MAX_PLAYERS];
    int cx, cy;
    for (int p = 0; p < MAX_PLAYERS; p++) read_input(p < W.players ? p : 0, &in[p], finger_in);
    world_step(&W, in);
    int ev = W.events, dx = (int)(W.d[0].x / Q8_ONE);
    flock_centre(&W, &cx, &cy);
    if (ev & EV_BARK) sfx_at(SFX_BARK, dx);
    if (ev & EV_SCATTER) sfx_at(SFX_BAA2, cx);
    if (ev & EV_GATE) {
        int n = W.chain;
        ha_play_pitched(SFX_IN, HA_VOL_FEEDBACK, (RS_SCREEN_W - W.w) / 2 + W.ev_x, pitch[n - 1], 1);
        if (W.ev_n > CHAIN_MAX) ha_play(HA_MEDAL);      /* the black sheep */
    }
    if (ev & EV_BELL) sfx_at(SFX_BELL, W.f.gate_x);
    if (ev & EV_CLEAR) sfx_at(SFX_CHEER, W.f.gate_x);
    if (ev & EV_PAY) sfx_at(SFX_PAY, 20);
    if (ev & EV_HORN) sfx_at(SFX_HORN, W.ct.dir > 0 ? 0 : W.w);
    if (ev & EV_FOX) sfx_at(SFX_FOX, W.fx.dir > 0 ? 0 : W.w);
    if (ev & EV_FOX_FLEES) sfx_at(SFX_FOX, (int)(W.fx.x / Q8_ONE));
    if (ev & EV_GRAB) sfx_at(SFX_BAA2, cx);
    if (ev & EV_LOST) ha_play_slot(SFX_HOUSE + HA_THUD, HA_VOL_FEEDBACK, RS_SCREEN_W / 2, 0);
    if (ev & EV_SPLASH) sfx_at(SFX_SPLASH, dx);
    if (ev & EV_BUMP) {
        ha_play(HA_THUD);
        hu_shake(3, 12);                                /* house rule: shake on a hit only, <= 4 px, <= 16 frames */
    }
    if (ev & EV_STRAY) sfx_at(SFX_BAA2, W.f.stray_x);
    if (ev & EV_NEXT) ha_play(HA_SWISH);
    if (W.phase == PH_PLAY && W.time < HURRY_T(&W.f) && W.time % (W.time < HURRY_T(&W.f) / 2 ? 30 : 60) == 0) sfx_at(SFX_TICK, 20);
    if (W.phase == PH_PLAY && W.t % 230 == 90) sfx_at(W.t % 460 < 230 ? SFX_BAA : SFX_BAA2, cx);         /* a sheep, now and then */
    if ((W.phase == PH_CLEAR || W.phase == PH_OVER) && W.pt == 34 && W.gone) sfx_at(SFX_BAA, cx);         /* the ones left behind */
    if (ev & (EV_CLEAR | EV_BELL)) rs_log("field %d done at frame %u: %d through, %d lost", W.f.n, rs_frame_count(), W.out, W.gone);
    for (int i = 0; i < MAX_SHEEP; i++)
        if (W.s[i].state != SS_OFF) state_hash = (state_hash ^ (uint32_t)(W.s[i].x * 7 + W.s[i].y + W.s[i].state)) * 16777619u;
    for (int p = 0; p < W.players; p++) {
        state_hash = (state_hash ^ (uint32_t)(W.d[p].x * 5 + W.d[p].y)) * 16777619u;
        state_hash = (state_hash ^ (uint32_t)(W.d[p].score * 131 + W.d[p].face)) * 16777619u;
    }
    if (st == ST_PLAY && W.phase == PH_OVER) go(ST_DEAD);
    if (st == ST_DEAD && W.pt >= OVER_T) game_over();
}

/* the title: players join and leave (the kit's lobby), P1 starts */
static void title_update(void)
{
    if (draw_tall() != W.tall) {                /* the phone was turned: the other fields, their best */
        int t = st_t;
        new_run(ST_TITLE);
        st_t = t;
    }
    int ev = hu_title_update();
    if (ev & HU_TITLE_JOINED) ha_play(HA_CONFIRM);
    if (ev & HU_TITLE_LEFT) ha_play(HA_SELECT);
    if (ev & (HU_TITLE_JOINED | HU_TITLE_LEFT)) {
        int t = st_t;
        new_run(ST_TITLE);                      /* the world follows the players (the title shows their heroes) */
        st_t = t;
    }
    if ((ev & HU_TITLE_START) || rs_touch_tap(NULL, NULL) || (opt_bot && st_t >= BOT_START)) {
        static const input none;
        ha_play(HA_CONFIRM);
        new_run(ST_PLAY);
        play_update(&none);
    }
}

static void game_update(void)
{
    if (st == ST_PLAY && (rs_pad_pressed(0) & (RS_BTN_SELECT | RS_BTN_START))) {
        paused = !paused;
        ha_play(HA_PAUSE);
    }
    input finger_in = {0};
    touch_update(&finger_in);
    music_update();
    if (paused) return;
    hu_shake_step();
    W.t += st == ST_TITLE || st == ST_OVER;     /* (the pictures that move by themselves) */
    draw_camera(&W, st);
    switch (st) {
    case ST_TITLE:
        title_update();
        break;
    case ST_PLAY:
    case ST_DEAD:
        play_update(&finger_in);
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

static void game_draw(void) { draw_frame(&W, st, st_t, run_best, new_best, paused, touch); }

static void game_init(void)
{
    rs_screen_zoom(ZOOM_H);                     /* a phone held upright: zoomed, tall fields (draw.c, DESIGN.md) */
    save_load();
    opt_music = rs_option_int("music", 1);
    opt_sound = rs_option_int("sound", 1);
    sound_init();
    draw_init();                                /* hu_init (draw.c) */
    /* the title: P1's start inputs (the game's natural play inputs: the prompt shows them), up to 4 players */
    hu_title_cfg tc = {START_INPUTS, MAX_PLAYERS, HTR(PLAY), NULL, 0};
    hu_title_setup(&tc);
    opt_bot = rs_option_int("bot", 0);
    if (opt_bot > MAX_PLAYERS) opt_bot = MAX_PLAYERS;
    opt_botlevel = rs_option_int("botlevel", 1);
    opt_field = rs_option_int("field", 0);
    touch = rs_option_int("touch", 0);
    opt_botruns = rs_option_int("botruns", 1);
    opt_botstop = rs_option_int("botstop", 0);
    opt_seed_fixed = rs_option("seed") != NULL;
    opt_seed = (uint32_t)rs_option_int("seed", 0x5eed);
    int n = rs_option_int("players", 1);
    hu_players_set(n > opt_bot ? n : opt_bot > 0 ? opt_bot : 1);
    if (rs_option_int("title", 0)) opt_bot = 0;
    new_run(rs_option_int("ready", 0) && !rs_option_int("title", 0) ? ST_PLAY : ST_TITLE);
}

static void game_shutdown(void)
{
    if (!rs_option_int("dump", 0)) return;
    char sc[48] = "", hs[48] = "";
    for (int p = 0; p < W.players; p++) {
        size_t a = strlen(sc), b = strlen(hs);
        snprintf(sc + a, sizeof sc - a, "%s%d", p ? "," : "", W.d[p].score);
        snprintf(hs + b, sizeof hs - b, "%s%d", p ? "," : "", W.d[p].sheep);
    }
    rs_log("state: st=%d players=%d score=%d score2=%d best=%d runs=%d sheep=%s x=%d y=%d t=%d field=%d phase=%d in=%d "
           "out=%d gone=%d barks=%d scatters=%d paused=%d hash=%08x scores=%s",
           st, W.players, W.d[0].score, W.d[1].score, SV.best, runs_done, hs, (int)(W.d[0].x / Q8_ONE),
           (int)(W.d[0].y / Q8_ONE), W.t, W.f.n, W.phase, W.in, W.out, W.gone, W.barks, W.scatters, paused, state_hash, sc);
}

/* ---- save states: the SDK saves the console; here are the game's objects (tools/state_audit.py checks them) ---- */
#define S(v) rs_state_var("main." #v, &(v), sizeof(v))
static void game_state(void)
{
    S(W); S(st); S(st_t); S(paused); S(new_best); S(runs_done); S(run_best); S(touch); S(finger);
    S(music); S(state_hash);
    S(opt_bot); S(opt_botlevel); S(opt_field); S(opt_botstop); S(opt_botruns); S(opt_seed_fixed); S(opt_seed); S(opt_music); S(opt_sound);
    draw_state();
    hu_state();                                 /* the kit, with the title's lobby (who plays, on which pad) */
    ha_state();
}
#undef S

const rs_game *rs_game_main(void)
{
    static const rs_game g = {"Sheepdog Dash", "sheepdogdash", "0.1.0", game_init, game_update, game_draw,
                              game_shutdown, gm_assets, game_state, draw_state_loaded, 1,
                              RS_SCREEN_W_MAX,      /* widescreen: any width (docs/spec.md "Widescreen") */
                              1};                   /* touch_native: player 1's fingers, menus included */
    return &g;
}
