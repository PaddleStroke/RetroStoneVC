/*
 * Pinball Pond: the game flow (the title with players 2-4 joining, play in turn, the results, pause), input, sound, save
 * RAM, options, save states and the test hooks.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/pinballpond/LICENSE.
 *
 * The house flow (docs/art-direction.md, "Title and players"): the title is the only menu. Pads 2-4 join with A (B leaves);
 * with one pad, or on a phone, Right (or a tap on the next free place) adds a player who plays on it in his turn, Left
 * takes him away. P1 starts the run at once with A; one press on the results goes BACK TO THE TITLE, with the same players.
 *
 * Controls: the left flipper is Left, Down, L or Y; the right one Right, Up, R, A, B or X; the ball is launched by either
 * one, held and let go. Touch (rs_game.touch_native, docs/spec.md "Touch"): the two halves of the screen are the two
 * flippers, held as long as the finger; a finger counts only if it went down in this run (not one left from the title).
 *
 * Options (--opt key=value on the desktop runners):
 *   bot=N          the bot plays players 1..N (bot.c); botlevel=0..2; botruns=N runs; botstop=S lets the balls go from S on
 *   seed=N         a fixed game (default: from the frame of the first press)
 *   players=N      start with N players joined (1..4);  ready=1  skip the title;  touch=1  the hints for a finger
 *   quest=N        a run starts at that step of the first round: 1 the heron, 2 the whirlpool (screenshots, tests)
 *   title=1        stay on the title whatever bot and ready say (the launcher's card)
 *   dump=1         log the final state at exit (tests); music=0, sound=0
 */
#include "game.h"
#include "assets.h"
#include "house_ui.h"
#include "house_audio.h"
#include <stdio.h>
#include <string.h>

#define LEFT_BUTTONS  (RS_BTN_LEFT | RS_BTN_DOWN | RS_BTN_L | RS_BTN_Y)
#define RIGHT_BUTTONS (RS_BTN_RIGHT | RS_BTN_UP | RS_BTN_R | RS_BTN_A | RS_BTN_B | RS_BTN_X)
#define START_INPUTS  (RS_BTN_A | RS_BTN_B | RS_BTN_START)

static int opt_bot, opt_botlevel, opt_botstop, opt_botruns, opt_quest, opt_seed_fixed, opt_music, opt_sound;
static uint32_t opt_seed;
static world W;
static bot B;
static int st, st_t, paused, new_best, runs_done;
static int run_best;                          /* the record when the run started (a replay never sees a newer one) */
static int touch, learn, couch;               /* game.h view */
static int finger[RS_TOUCH_MAX];              /* this finger went down in play: it holds a flipper */
static int music;                             /* the tune playing: TUNE_* */
static int flips;                             /* the state line's */
static uint32_t state_hash = 2166136261u;
static int16_t snd_buf[HA_RATE / 2];          /* start-up scratch (state_audit.txt) */
enum { TUNE_NONE, TUNE_DAY, TUNE_NIGHT, TUNE_MULTI };

/* ---- save RAM: the best score (house convention: checked, versioned, committed at each game over) -------------- */
typedef struct save_data {
    char magic[4];
    uint8_t version, pad[3];
    uint16_t best16, best_multi16;            /* what the app's shelf reads (65535 at most) */
    uint32_t best, best_multi, runs;
    uint16_t medals[4];
    uint16_t sum;
} save_data;
static save_data SV;
static const char MAGIC[5] = "PINB";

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
    if (memcmp(SV.magic, MAGIC, 4) || SV.version < 1 || SV.version > 2 || SV.sum != save_sum(&SV)) {
        memset(&SV, 0, sizeof SV);
        memcpy(SV.magic, MAGIC, 4);
    }
    if (SV.version == 1) {                      /* the runs of three balls: their records and medals mean nothing now */
        SV.best = SV.best_multi = 0, SV.best16 = SV.best_multi16 = 0;
        memset(SV.medals, 0, sizeof SV.medals);
    }
    SV.version = 2;
}

static void save_store(void)
{
    SV.best16 = (uint16_t)(SV.best > 65535 ? 65535 : SV.best);
    SV.best_multi16 = (uint16_t)(SV.best_multi > 65535 ? 65535 : SV.best_multi);
    SV.sum = save_sum(&SV);
    memcpy(rs_sram(), &SV, sizeof SV);
    rs_sram_commit();
}

/* ---- sound: the game's own sounds (the house synthesiser), then the house set -------------------------------------- */
/* a dull sound is stored at half the rate: half the memory (the console's guideline is 64 KiB for them all) */
static void store_half(ha_synth *s, int slot, int ms)
{
    int n = ha_ms(ms) / 2;
    for (int i = 0; i < n; i++) s->buf[i] = (int16_t)((s->buf[2 * i] + s->buf[2 * i + 1]) / 2);
    rs_sample_pcm16(slot, s->buf, n, HA_RATE / 2, -1);
    memset(s->buf, 0, (size_t)s->len * sizeof *s->buf);
}

static void sound_init(void)
{
    ha_synth s;
    ha_begin(&s, snd_buf, HA_RATE / 2, 0x5eed1234u);
    ha_hiss(&s, 0, 18, 40, 1);                          /* a flipper: a short bamboo clack */
    ha_tone(&s, 0, 420, 250, 36, 46, 10);
    ha_store(&s, SFX_FLIP, 50);
    ha_tone(&s, 0, 210, 420, 55, 52, 50);               /* a frog: "ribbit", two quick croaks going up */
    ha_tone(&s, 0, 420, 840, 55, 20, 40);
    ha_tone(&s, ha_ms(62), 260, 620, 70, 50, 50);
    ha_tone(&s, ha_ms(62), 520, 1240, 70, 18, 40);
    store_half(&s, SFX_FROG, 145);
    ha_tone(&s, 0, 190, 330, 90, 56, 34);               /* a sling: a twang */
    ha_tone(&s, 0, 570, 700, 70, 20, 24);
    store_half(&s, SFX_SLING, 105);
    ha_tone(&s, 0, 784, 784, 200, 36, 60);              /* a lily opens: a soft chime (pitched up by the flowers) */
    ha_tone(&s, ha_ms(60), 1175, 1175, 165, 34, 80);
    ha_store(&s, SFX_LILY, 230);
    ha_tone(&s, 0, 980, 520, 140, 34, 80);              /* the heron: a hoarse squawk */
    ha_tone(&s, 0, 1040, 560, 140, 30, 80);
    ha_hiss(&s, 0, 130, 26, 1);
    store_half(&s, SFX_SQUAWK, 160);
    for (int k = 0; k < 6; k++) ha_tone(&s, ha_ms(k * 46), 260 + (k & 1) * 90 + k * 40, 420 + k * 60, 70, 30, 60);
    ha_hiss(&s, 0, 320, 18, 3);                         /* the whirlpool: water turning, faster and higher */
    store_half(&s, SFX_WHIRL, 330);
    for (int k = 0; k < 5; k++) ha_tone(&s, ha_ms(k * 48), 330 + k * 70, 560 + k * 90, 36, 34, 20);
    store_half(&s, SFX_LOG, 230);                         /* the log: bubbles going away */
    ha_tone(&s, 0, 300, 90, 170, 60, 80);               /* the carp's gulp */
    ha_tone(&s, ha_ms(150), 120, 210, 80, 40, 40);
    store_half(&s, SFX_GULP, 230);
    ha_hiss(&s, 0, 90, 40, 1);                          /* it blows the ball back: a pop and a splash */
    ha_tone(&s, 0, 220, 900, 90, 44, 40);
    ha_store(&s, SFX_SPIT, 120);
    ha_hiss(&s, 0, 170, 24, 2);                         /* the launch: a whoosh going up */
    ha_tone(&s, 0, 240, 980, 185, 40, 0);
    store_half(&s, SFX_LAUNCH, 200);
    ha_tone(&s, 0, 660, 330, 50, 44, 24);               /* a berry: a plop */
    ha_tone(&s, ha_ms(28), 900, 1350, 70, 30, 30);
    ha_store(&s, SFX_BERRY, 110);
    ha_tone(&s, 0, 300, 210, 34, 40, 9);                /* a knock on wood or bamboo */
    ha_store(&s, SFX_KNOCK, 45);
    static const int j[6] = {784, 988, 1175, 1568, 1976, 2349};
    for (int k = 0; k < 6; k++) ha_tone(&s, ha_ms(k * 40), j[k], j[k], 125, 30, 60);
    ha_store(&s, SFX_JACKPOT, 330);                     /* a jackpot: a run of bells up a G chord */
    ha_hiss(&s, 0, 205, 26, 2);                         /* a ball goes round the loop */
    ha_tone(&s, 0, 500, 1300, 205, 20, 0);
    store_half(&s, SFX_RUSH, 215);
    ha_init(SFX_HOUSE);                                 /* HA_CONFIRM, HA_PAUSE, HA_MEDAL, HA_GAMEOVER... */
    ha_sound_on(opt_sound);
}

/* the ball just eaten was the last on the table */
static int lost(void)
{
    for (int i = 0; i < BALLS; i++)
        if (W.b[i].state != B_OFF && W.b[i].state != B_GULP) return 0;
    return !W.multi_left;
}

static void events_play(void)
{
    static const struct { int ev, id, vol, echo; } SND[] = {
        {EV_SLING, SFX_SLING, 62, 0}, {EV_FROG, SFX_FROG, HA_VOL_FEEDBACK, 0}, {EV_WAKE, SFX_SQUAWK, 92, 1},
        {EV_HERON, SFX_SQUAWK, 92, 1}, {EV_AWAY, SFX_SQUAWK, 92, 1}, {EV_POOL, SFX_WHIRL, 92, 1}, {EV_JACKPOT, SFX_JACKPOT, 92, 1},
        {EV_SUPER, SFX_JACKPOT, 110, 1}, {EV_LOG, SFX_LOG, 84, 1}, {EV_OUT, SFX_BERRY, 40, 0}, {EV_BERRY, SFX_BERRY, 80, 0},
        {EV_SPIT, SFX_SPIT, 84, 0}, {EV_LAUNCH, SFX_LAUNCH, 84, 0}, {EV_ORBIT, SFX_RUSH, 74, 1},
        {EV_GOLD, SFX_JACKPOT, 80, 1}, {EV_SNORE, SFX_KNOCK, 60, 0}, {EV_WAVE, SFX_SPIT, 50, 0},
        {EV_LANE, SFX_HOUSE + HA_SELECT, 80, 0}, {EV_LANES, SFX_HOUSE + HA_DING, 70, 1}, {EV_LEAF, SFX_HOUSE + HA_DING, 80, 1},
        {EV_GUARD, SFX_HOUSE + HA_SELECT, 80, 0}};
    int ev = W.ev, x = W.ev_x + RS_SCREEN_W / 2 - 108;  /* (the table's middle) */
    for (unsigned i = 0; i < sizeof SND / sizeof SND[0]; i++)
        if (ev & SND[i].ev) ha_play_slot(SND[i].id, SND[i].vol, x, SND[i].echo);
    if (ev & EV_FLIP) {                                 /* a flipper: the clack, lower and softer from a tired one (not one that is only held up) */
        int force = 256;
        for (int i = 0; i < 2; i++) if (W.up[i] && !W.held[i] && W.force[i] < force) force = W.force[i];
        ha_play_pitched(SFX_FLIP, 26 + force * 24 / 256, x, 0x0900 + force * 7, 0);
    }
    if (ev & EV_LILY) {                                 /* a scale: do re mi sol la do */
        static const uint16_t pitch[LILY_COUNT] = {0x1000, 0x11f6, 0x142a, 0x17f9, 0x1ae8, 0x2000};
        int n = 0;
        for (int i = 0; i < LILY_COUNT; i++) n += W.s[W.cur].lilies >> i & 1;
        ha_play_pitched(SFX_LILY, HA_VOL_ACTION, x, pitch[n ? n - 1 : 0], 1);
    }
    if (ev & EV_KICK) ha_play_pitched(SFX_FROG, HA_VOL_ACTION, x, 0x1a00, 0);           /* a froglet: the frogs' croak, higher */
    if (ev & (EV_TURN | EV_DAWN)) ha_play(HA_CONFIRM);
    if ((ev & EV_KNOCK) && !(ev & (EV_FROG | EV_SLING | EV_BERRY))) ha_play_slot(SFX_KNOCK, 44, x, 0);
    /* a ball the leaf stops: a light, high gulp; an eaten one: the deep one; the last one is the mistake, the house's thud
     * and shake in its frame */
    if (ev & EV_GULP) ha_play_pitched(SFX_GULP, W.carp == CARP_GULP ? 84 : 70, x, W.carp == CARP_GULP ? 0x1000 : 0x1e00, 1);
    if (ev & EV_GULP && W.carp == CARP_GULP && lost()) {
        ha_play_slot(SFX_HOUSE + HA_THUD, HA_VOL_CRASH, x, 0);
        hu_shake(3, 12);
    }
}

/* the tune: the day's, the night's (slower, from the heron on), the three balls' */
static void music_update(void)
{
    static const char *const tune[4] = {NULL, "music/tune.mod", "music/night.mod", "music/multi.mod"};
    int want = TUNE_DAY;
    if (st == ST_PLAY) want = W.s[W.cur].phase == Q_MULTI && !W.end_t ? TUNE_MULTI : W.s[W.cur].phase != Q_LILIES ? TUNE_NIGHT : TUNE_DAY;
    if (!opt_music) want = TUNE_NONE;
    if (want == music) return;
    if (music) ha_music(NULL, 0);
    if (want) ha_music(tune[want], 1);
    music = want;
}

/* ---- flow ----------------------------------------------------------------------------------------------------------- */
static void go(int s) { st = s; st_t = 0; }

static void new_run(int state)
{
    uint32_t seed = opt_seed_fixed ? opt_seed : opt_seed ^ (uint32_t)rs_frame_count() * 2654435761u;
    world_init(&W, hu_players(), seed);
    bot_init(&B, seed);
    for (int p = 0; p < W.players && opt_quest > 0; p++) W.s[p].phase = opt_quest, W.s[p].lilies = (1 << LILY_COUNT) - 1;
    new_best = 0;
    learn = 3;
    run_best = (int)SV.best;
    go(state);
}

/* the fingers, every update: bit 0 the left half held, bit 1 the right half */
static int touch_update(void)
{
    int held = 0;
    for (int i = 0; i < RS_TOUCH_MAX; i++) {
        const rs_touch_point *t = rs_touch(i);
        if (t && t->pressed) touch = 1;
        if (!t || !t->down || st != ST_PLAY || paused) { finger[i] = 0; continue; }
        if (t->pressed) finger[i] = 1;
        if (finger[i]) held |= t->x - rs_screen_origin_x() < RS_SCREEN_W / 2 ? 1 : 2;
    }
    if (rs_pad(0)) touch = 0;
    return held;
}

static void read_input(input *in, int held)
{
    int p = W.cur;
    in->l = in->r = 0;
    if (p < opt_bot) {
        if (opt_botstop && W.s[p].score >= opt_botstop * (p + 2) / 2) {     /* enough: launch, and let it go */
            in->l = W.b[0].state == B_LANE && W.b[0].t > 40 && W.b[0].t < 60;
            return;
        }
        bot_decide(&B, &W, opt_botlevel, in);
        return;
    }
    uint16_t b = rs_pad(hu_player_pad(p));
    if (couch) b |= rs_pad(0);                  /* they pass the pad round */
    in->l = (b & LEFT_BUTTONS) != 0 || (held & 1);
    in->r = (b & RIGHT_BUTTONS) != 0 || (held & 2);
}

static void game_over(void)
{
    static const int medals[4] = MEDAL_SCORES;
    int best_now = 0;
    for (int p = 0; p < W.players; p++)
        if (W.s[p].score > best_now) best_now = W.s[p].score;
    SV.runs++;
    int m = W.players == 1 ? hu_medal_of(W.s[0].score, medals) : 0;
    if (m) SV.medals[m - 1]++;
    if (best_now > run_best) { run_best = best_now; new_best = 1; }
    if (best_now > (int)SV.best) SV.best = (uint32_t)best_now;
    if (W.players >= 2 && best_now > (int)SV.best_multi) SV.best_multi = (uint32_t)best_now;
    save_store();
    runs_done++;
    rs_log("run %d over at frame %u: score %d (best %d), %d s", runs_done, rs_frame_count(), W.s[0].score, (int)SV.best, W.t / SEC);
    ha_play(HA_GAMEOVER);
    if (m) ha_play(HA_MEDAL);
    go(ST_OVER);
}

static void mix(uint32_t v) { state_hash = (state_hash ^ v) * 16777619u; }

static void play_update(int held)
{
    input in;
    read_input(&in, held);
    world_step(&W, &in);
    events_play();
    if (W.ev & EV_FLIP) {
        flips++;
        if (W.b[0].state != B_LANE) learn &= ~(W.up[0] | W.up[1] << 1);
    }
    if (W.ev & EV_WAKE) rs_log("the heron wakes at frame %u", rs_frame_count());
    if (W.ev & EV_MULTI) rs_log("three balls at frame %u", rs_frame_count());
    if (W.ev & EV_TURN) rs_log("player %d's turn at frame %u", W.cur + 1, rs_frame_count());
    for (int i = 0; i < BALLS; i++) mix((uint32_t)(W.b[i].x + W.b[i].y * 7 + W.b[i].state));
    mix((uint32_t)(W.s[W.cur].score * 131 + W.flip[0] + W.flip[1] * 64));
    if (W.ev & EV_OVER) game_over();
}

/* the title: players join and leave (the kit's lobby; Right and Left for the ones without a pad), P1 starts */
static void title_update(void)
{
    int ev = hu_title_update(), n = hu_players(), x, y, add = 0;
    if (rs_touch_tap(&x, &y)) {
        if (draw_title_tap(x - rs_screen_origin_x(), y - rs_screen_origin_y()) == 2) add = 1;
        else ev |= HU_TITLE_START;
    }
    if ((rs_pad_pressed(0) & RS_BTN_RIGHT) && (n == 1 || couch)) add = 1;
    if ((rs_pad_pressed(0) & RS_BTN_LEFT) && couch) add = -1;
    if (add > 0 && n < MAX_PLAYERS) { hu_players_set(n + 1); couch = 1; ev |= HU_TITLE_JOINED; }
    if (add < 0 && n > 1) { hu_players_set(n - 1); ev |= HU_TITLE_LEFT; }
    ev = hu_title_share(ev, &couch, MAX_PLAYERS);       /* X adds one too (the title shows it), B takes one away */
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
        ha_play(HA_PAUSE);
    }
    int held = touch_update();
    music_update();
    if (paused) return;
    hu_shake_step();
    switch (st) {
    case ST_TITLE:
        title_update();
        break;
    case ST_PLAY:
        play_update(held);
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
    view v = {st, st_t, run_best, new_best, paused, touch, W.cur < opt_bot ? 0 : learn, couch};
    draw_frame(&W, &v);
}

static void game_init(void)
{
    rs_screen_zoom(ZOOM_H);                     /* a phone held upright: the whole table (draw.c, DESIGN.md) */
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
    opt_quest = rs_option_int("quest", 0);
    if (opt_quest < 0 || opt_quest > Q_POOL) opt_quest = 0;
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
    char sc[48] = "";
    for (int p = 0; p < W.players; p++) {
        size_t a = strlen(sc);
        snprintf(sc + a, sizeof sc - a, "%s%d", p ? "," : "", W.s[p].score);
    }
    const seat *s = &W.s[W.cur];
    rs_log("state: st=%d players=%d cur=%d score=%d best=%d runs=%d ball=%d x=%d y=%d out=%d leaf=%d guards=%d phase=%d round=%d t=%d flips=%d "
           "up=%d%d waves=%d escapes=%d couch=%d paused=%d hash=%08x scores=%s",
           st, W.players, W.cur, W.s[0].score, (int)SV.best, runs_done, W.b[0].state, W.b[0].x / ONE, W.b[0].y / ONE, s->out, s->leaf, s->guards,
           s->phase, s->round, W.t, flips, W.up[0], W.up[1], W.waves, W.escapes, couch, paused, state_hash, sc);
}

/* ---- save states: the SDK saves the console; here are the game's objects (tools/state_audit.py checks them) ---- */
#define S(v) rs_state_var("main." #v, &(v), sizeof(v))
static void game_state(void)
{
    S(W); S(B); S(st); S(st_t); S(paused); S(new_best); S(runs_done); S(run_best); S(touch); S(learn); S(couch); S(finger);
    S(music); S(flips); S(state_hash);
    S(opt_bot); S(opt_botlevel); S(opt_quest); S(opt_botstop); S(opt_botruns); S(opt_seed_fixed); S(opt_seed); S(opt_music); S(opt_sound);
    draw_state();
    hu_state();                                 /* the kit, with the title's lobby (who plays, on which pad) */
    ha_state();
}
#undef S

const rs_game *rs_game_main(void)
{
    static const rs_game g = {"Pinball Pond", "pinballpond", "0.1.0", game_init, game_update, game_draw,
                              game_shutdown, gm_assets, game_state, draw_state_loaded, 3,
                              RS_SCREEN_W_MAX,      /* widescreen: any width (docs/spec.md "Widescreen") */
                              1};                   /* touch_native: the two halves of the screen, menus included */
    return &g;
}
