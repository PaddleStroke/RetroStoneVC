/*
 * Magpie Heist: the game flow (title, play, game over, pause), input, sound, save RAM, options, save states and the test
 * hooks.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/magpieheist/LICENSE.
 *
 * The house flow (docs/art-direction.md, "Title and players"): the title is the only menu; one press on the game-over
 * panel goes back to it.
 *
 * Touch (rs_game.touch_native, docs/spec.md "Touch"; DESIGN.md "Controls"): a finger that goes down anywhere is a stick
 * with its centre there: pulled a little to one side the bird hops that way, held it hops on. The drawn button, or a second
 * finger anywhere, is the flap. The title: a tap starts.
 *
 * Options (--opt key=value on the desktop runners):
 *   bot=1          the bot plays (bot.c); botlevel=0..2; botruns=N runs; botstop=S it stands still from S points on
 *   seed=N         the run's rooms (default: from the frame of the first press)
 *   room=N         start in room N (1..36);  mirror=1  in the mirror;  stage=N  after N rooms;  ready=1  skip the title
 *   touch=1        the touch buttons and hints;  title=1  stay on the title whatever bot and ready say
 *   dump=1         log the final state at exit (tests); music=0, sound=0
 */
#include "game.h"
#include "assets.h"
#include "house_ui.h"
#include "house_audio.h"
#include <stdio.h>
#include <string.h>

#define FLAP_BUTTONS (RS_BTN_A | RS_BTN_B | RS_BTN_X | RS_BTN_Y | RS_BTN_L | RS_BTN_R)

static int opt_bot, opt_botlevel, opt_botstop, opt_botruns, opt_seed_fixed, opt_music, opt_sound;
static uint32_t opt_seed, run_seed;
static world W;
static bot_mem BM;
static int st, st_t, paused, new_best, runs_done;
static int run_best;                          /* the record when the run started (a replay never sees a newer one) */
static uint32_t nest[2];                      /* the jewels brought home, a bit each */
static int touch;                             /* player 1 last used a finger, not a pad */
static int flapped;                           /* the player knows the flap */
static hu_stick stick;                        /* the finger that steers, */
static int stick_dir;                         /* ... the way it pulls */
static hu_button flap;                        /* the fingers that flap */
static int music;                             /* the tune that plays: 1 the calm one, 2 the alarm */
static uint32_t state_hash = 2166136261u;
static int16_t snd_buf[HA_RATE];              /* start-up scratch (state_audit.txt) */

/* ---- save RAM: the best score, the jewels (checked, versioned, committed at each game over) ------------------------- */
typedef struct save_data {
    char magic[4];
    uint8_t version, pad[3];
    uint16_t best, best_rooms;
    uint32_t runs;
    uint16_t medals[4];
    uint32_t nest[2];
    uint16_t sum;
} save_data;
static save_data SV;
static const char MAGIC[5] = "MAGP";      /* 4 letters of the game (tools/new_game.py) */
#define SAVE_VERSION 2                      /* 2: caught once is the end (1: three feathers) */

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
    } else if (SV.version == 1) {               /* its best was made with three feathers: it goes, the jewels stay */
        SV.best = SV.best_rooms = 0;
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
    ha_begin(&s, snd_buf, HA_RATE, 0x5eed1234u);
    ha_tone(&s, 0, 640, 880, 22, 26, 10);               /* a hop: a claw on marble */
    ha_hiss(&s, 0, 10, 16, 1);
    ha_store(&s, SFX_HOP, 34);
    for (int k = 0; k < 3; k++) {                       /* a flap: three beats of the wings */
        ha_hiss(&s, ha_ms(k * 50), 44, 58 - k * 12, 2);
        ha_tone(&s, ha_ms(k * 50), 190, 110, 50, 40 - k * 9, 22);
    }
    ha_store(&s, SFX_FLAP, 130);
    for (int k = 0; k < 5; k++) ha_tone(&s, ha_ms(k * 21), 300 + k * 34, 340 + k * 40, 22, 40, 14);     /* a board creaks */
    ha_store(&s, SFX_CREAK, 95);
    ha_tone(&s, 0, 1319, 1319, 60, 36, 26);             /* a coin */
    ha_tone(&s, ha_ms(36), 1760, 1760, 84, 38, 36);
    ha_store(&s, SFX_COIN, 120);
    for (int k = 0; k < 4; k++) {                       /* the jewel: a glitter upwards */
        static const int f[4] = {1175, 1480, 1760, 2349};
        ha_tone(&s, ha_ms(k * 40), f[k], f[k], 100, 34, 46);
        ha_tone(&s, ha_ms(k * 40), f[k] * 2, f[k] * 2, 80, 10, 30);
    }
    ha_store(&s, SFX_JEWEL, 220);
    ha_hiss(&s, 0, 40, 40, 2);                          /* the shutters: a bolt, two boards */
    ha_tone(&s, 0, 260, 170, 60, 50, 24);
    ha_tone(&s, ha_ms(62), 180, 120, 76, 50, 26);
    ha_hiss(&s, ha_ms(62), 60, 34, 2);
    ha_store(&s, SFX_OPEN, 140);
    ha_tone(&s, 0, 392, 392, 80, 44, 40);               /* "hm?" */
    ha_tone(&s, ha_ms(62), 440, 660, 86, 46, 50);
    ha_store(&s, SFX_HEAR, 150);
    ha_tone(&s, 0, 988, 988, 70, 44, 30);               /* the light has it: quick, two notes too close */
    ha_tone(&s, ha_ms(56), 1047, 1047, 80, 48, 36);
    ha_store(&s, SFX_LIT, 118);
    for (int k = 0; k < 2; k++) {                       /* the alarm's bell: it rings on, play_update() */
        ha_tone(&s, ha_ms(k * 70), k & 1 ? 1175 : 1568, k & 1 ? 1175 : 1568, 66, 46, 60);
        ha_tone(&s, ha_ms(k * 70), k & 1 ? 2360 : 3150, k & 1 ? 2360 : 3150, 60, 14, 40);
    }
    ha_store(&s, SFX_ALARM, 145);
    ha_hiss(&s, 0, 90, 56, 1);                          /* the net: a swish, a thud */
    ha_tone(&s, ha_ms(50), 160, 80, 90, 66, 36);
    ha_store(&s, SFX_NET, 140);
    ha_hiss(&s, 0, 84, 44, 1);
    ha_tone(&s, 0, 700, 300, 84, 20, 40);
    ha_store(&s, SFX_MISS, 90);
    for (int k = 0; k < 3; k++) ha_tone(&s, ha_ms(k * 58), 523 - k * 82, 470 - k * 86, 64, 50, 60);  /* caught */
    ha_store(&s, SFX_CAUGHT, 180);
    for (int k = 0; k < 3; k++) {                       /* away, into the night */
        ha_hiss(&s, ha_ms(k * 52), 44, 34 - k * 9, 2);
        ha_tone(&s, ha_ms(k * 52), 440 + k * 147, 587 + k * 147, 74, 36, 44);
    }
    ha_store(&s, SFX_OUT, 150);
    ha_tone(&s, 0, 1480, 1400, 36, 40, 12);             /* the clock, at the end */
    ha_store(&s, SFX_TICK, 30);
    ha_tone(&s, 0, 130, 80, 40, 50, 14);                /* boots that run */
    ha_hiss(&s, 0, 16, 16, 2);
    ha_store(&s, SFX_STEP, 30);
    ha_init(SFX_HOUSE);                                 /* HA_CONFIRM, HA_PAUSE, HA_MEDAL, HA_GAMEOVER... */
    ha_sound_on(opt_sound);
}

static void sfx_at(int id, int x)
{
    static const uint8_t vol[SFX_COUNT] = {26, 70, 80, HA_VOL_ACTION, 100, 60, 70, 80, 100, 90, 60, 90, 80, 50, 26};
    ha_play_slot(id, vol[id], x, id == SFX_JEWEL || id == SFX_CREAK);
}

static void music_update(void)
{
    int want = st == ST_PLAY && W.phase == PH_ALARM ? 2 : 1;
    if (!opt_music || want == music) return;
    ha_music(want == 2 ? "music/alarm.mod" : "music/tune.mod", 1);
    music = want;
}

/* ---- flow ----------------------------------------------------------------------------------------------------------- */
static void go(int s) { st = s; st_t = 0; }

static void new_run(int state)
{
    int room = rs_option_int("room", 0), stage = rs_option_int("stage", 0);
    run_seed = opt_seed_fixed ? opt_seed + (uint32_t)runs_done : opt_seed ^ (uint32_t)rs_frame_count() * 2654435761u;
    world_init(&W, run_seed, !SV.runs && !opt_seed_fixed);
    if (stage > 0 || room > 0) {
        if (room > 0) stage = stage / NIGHT_ROOMS * NIGHT_ROOMS + (room - 1) / WING_ROOMS * WING_STAY;
        W.stage = stage, W.night = stage / NIGHT_ROOMS, W.wing = stage % NIGHT_ROOMS / WING_STAY;
        world_room(&W, room > 0 ? (room - 1) % ROOMS : W.wing * WING_ROOMS, rs_option_int("mirror", 0));
    }
    memset(&BM, 0, sizeof BM);
    new_best = 0;
    run_best = SV.best;
    hu_stick_drop(&stick);
    hu_button_drop(&flap);
    go(state);
}

/* the fingers: the first steers from where it went down, the button or a second one flaps */
static void touch_update(input *in)
{
    unsigned taken = 0;
    int dx, dy, dir = D_NONE;
    hu_button_corner(&flap, HU_BUTTON_DX, HU_BUTTON_DY);
    for (int i = 0; i < RS_TOUCH_MAX; i++) if (rs_touch(i) && rs_touch(i)->pressed) touch = 1;
    if (rs_pad(0)) touch = 0;
    if (st != ST_PLAY || paused) {
        hu_stick_drop(&stick);
        hu_button_drop(&flap);
        return;
    }
    int held = stick.finger;
    if (hu_button_update(&flap, 0, &taken)) in->flap = 1;
    if (!hu_stick_update(&stick, hu_touch_left(), hu_touch_right(), &taken)) return;
    if (stick.finger != held || (taken >> (stick.finger - 1) & 1)) stick_dir = D_NONE;
    for (int i = 0; i < RS_TOUCH_MAX; i++) {            /* while one steers, another one flaps wherever it goes down */
        const rs_touch_point *t = rs_touch(i);
        if (!t || !t->down || !t->pressed || (taken & 1u << i)) continue;
        flap.fingers |= (uint8_t)(1u << i);
        in->flap = 1;
    }
    hu_stick_pull(&stick, &dx, &dy);
    int ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy, far = ax > ay ? ax : ay;
    if (far >= (stick_dir ? 7 : 10)) {                  /* a side it holds is kept until the other is clearly more */
        int side = stick_dir == D_LEFT || stick_dir == D_RIGHT ? ax + 5 >= ay : stick_dir ? ax > ay + 5 : ax > ay;
        dir = side ? (dx > 0 ? D_RIGHT : D_LEFT) : dy > 0 ? D_DOWN : D_UP;
    }
    if (dir && dir != stick_dir) in->press = dir;
    stick_dir = dir;
    in->dir = dir;
}

static void pad_update(input *in)
{
    static const uint16_t key[4] = {RS_BTN_UP, RS_BTN_RIGHT, RS_BTN_DOWN, RS_BTN_LEFT};
    uint16_t b = rs_pad(0), p = rs_pad_pressed(0);
    for (int k = 0; k < 4; k++) {
        if (p & key[k]) in->press = D_UP + k;
        if ((b & key[k]) && (!in->dir || (p & key[k]))) in->dir = D_UP + k;
    }
    if (p & FLAP_BUTTONS) in->flap = 1;
}

static void game_over(void)
{
    static const int medals[4] = MEDAL_SCORES;
    int m = hu_medal_of(W.score, medals);
    SV.runs++;
    if (m) SV.medals[m - 1]++;
    if (W.score > run_best) { run_best = W.score; new_best = 1; }
    if (W.score > SV.best) SV.best = (uint16_t)(W.score > 65535 ? 65535 : W.score);
    if (W.rooms_won > SV.best_rooms) SV.best_rooms = (uint16_t)W.rooms_won;
    for (int i = 0; i < 2; i++) nest[i] = SV.nest[i] |= nest[i];
    save_store();
    runs_done++;
    rs_log("run %d over at frame %u: score %d (best %d), %d rooms, %d alarms, %d s", runs_done, rs_frame_count(), W.score, SV.best, W.rooms_won, W.alarms, W.frames / SEC);
    ha_play(HA_GAMEOVER);
    if (m) ha_play(HA_MEDAL);
    go(ST_OVER);
}

static void play_update(input *in)
{
    static const struct { int ev, sfx; } snd[] = {
        {EV_HOP, SFX_HOP}, {EV_FLAP, SFX_FLAP}, {EV_CREAK, SFX_CREAK}, {EV_COIN, SFX_COIN}, {EV_JEWEL, SFX_JEWEL}, {EV_OPEN, SFX_OPEN},
        {EV_HEAR, SFX_HEAR}, {EV_LIT, SFX_LIT}, {EV_ALARM, SFX_ALARM}, {EV_NET, SFX_NET}, {EV_MISS, SFX_MISS}, {EV_CAUGHT, SFX_CAUGHT},
        {EV_OUT, SFX_OUT}, {EV_TICK, SFX_TICK}, {EV_STEP, SFX_STEP}, {EV_LIFT, SFX_OPEN}};
    int room = W.room, got = W.got;
    if (opt_bot) {
        bot_decide(&W, &BM, opt_botlevel, run_seed, in);
        if (opt_botstop && W.score >= opt_botstop) memset(in, 0, sizeof *in), W.moved = 1;      /* it gives up */
    }
    world_step(&W, in);
    for (size_t i = 0; i < sizeof snd / sizeof snd[0]; i++)
        if (W.events & snd[i].ev) sfx_at(snd[i].sfx, 56 + W.b.x);
    if (W.phase == PH_ALARM && W.t < 60 && W.t % 12 == 11) sfx_at(SFX_ALARM, 56 + W.b.x);
    if (W.events & EV_CAUGHT) {
        ha_play_slot(SFX_HOUSE + HA_THUD, HA_VOL_CRASH, 56 + W.b.x, 0);
        hu_shake(3, 12);
    }
    if (W.events & EV_FLAP) flapped = 1;
    if (W.events & EV_ROOM) ha_play(HA_SWISH);
    if (W.events & EV_OUT) {
        rs_log("room %d left at frame %u: %s, loot %d + %d + %d + %d", room + 1, rs_frame_count(), W.last_seen ? "seen" : "unseen", W.last_loot, W.last_all, W.last_ghost, W.last_moon);
        if (got & 1) nest[room / 32] |= 1u << (room & 31);
    }
    state_hash = (state_hash ^ (uint32_t)(W.b.x * 211 + W.b.y + W.nw * 7)) * 16777619u;
    for (int i = 0; i < W.nw; i++) state_hash = (state_hash ^ (uint32_t)(W.w[i].x * 211 + W.w[i].y * 3 + W.w[i].ang)) * 16777619u;
    state_hash = (state_hash ^ (uint32_t)(W.score * 131 + W.moon * 7 + W.phase)) * 16777619u;
    if (W.events & EV_OVER) game_over();
}

static void game_update(void)
{
    input in = {0, 0, 0};
    if (st == ST_PLAY && (rs_pad_pressed(0) & (RS_BTN_SELECT | RS_BTN_START))) {
        paused = !paused;
        ha_play(HA_PAUSE);
    }
    touch_update(&in);
    pad_update(&in);
    music_update();
    if (paused) return;
    hu_shake_step();
    switch (st) {
    case ST_TITLE:
        if ((hu_title_update() & HU_TITLE_START) || rs_touch_tap(NULL, NULL) || (opt_bot && st_t >= BOT_START)) {
            ha_play(HA_CONFIRM);
            new_run(ST_PLAY);
        }
        break;
    case ST_PLAY:
        play_update(&in);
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
    view v = {st, st_t, run_best, new_best, paused, touch, {nest[0], nest[1]}, flap, stick, flapped};
    draw_frame(&W, &v);
}

static void game_init(void)
{
    rs_screen_zoom(ZOOM_H);                     /* a phone held upright: zoomed, the controls under the room (draw.c, DESIGN.md) */
    save_load();
    nest[0] = SV.nest[0], nest[1] = SV.nest[1];
    flapped = SV.runs > 2;
    opt_music = rs_option_int("music", 1);
    opt_sound = rs_option_int("sound", 1);
    sound_init();
    draw_init();                                /* hu_init (draw.c) */
    hu_title_cfg tc = {RS_BTN_START, 1, HTR(PLAY), NULL, 0};
    hu_title_setup(&tc);
    opt_bot = rs_option_int("bot", 0);
    opt_botlevel = rs_option_int("botlevel", 1);
    if (opt_botlevel < 0 || opt_botlevel >= BOT_LEVELS) opt_botlevel = 1;
    touch = rs_option_int("touch", 0);
    opt_botruns = rs_option_int("botruns", 1);
    opt_botstop = rs_option_int("botstop", 0);
    opt_seed_fixed = rs_option("seed") != NULL;
    opt_seed = (uint32_t)rs_option_int("seed", 0x5eed);
    if (rs_option_int("title", 0)) opt_bot = 0;
    new_run(rs_option_int("ready", 0) && !rs_option_int("title", 0) ? ST_PLAY : ST_TITLE);
}

static int jewels(void)
{
    int n = 0;
    for (int i = 0; i < ROOMS; i++) n += nest[i / 32] >> (i & 31) & 1;
    return n;
}

static void game_shutdown(void)
{
    if (!rs_option_int("dump", 0)) return;
    rs_log("state: st=%d stage=%d room=%d phase=%d x=%d y=%d score=%d best=%d rooms=%d alarms=%d escapes=%d caught=%d late=%d "
           "seen=%d got=%d ghost=%d dir=%d moved=%d runs=%d jewels=%d paused=%d hash=%08x",
           st, W.stage, W.room + 1, W.phase, W.b.from % GW, W.b.from / GW, W.score, SV.best, W.rooms_won, W.alarms,
           W.escapes, W.phase == PH_CAUGHT, W.late, W.seen, W.got, W.ghost, W.b.dir, W.moved, runs_done, jewels(), paused, state_hash);
}

/* ---- save states: the SDK saves the console; here are the game's objects (tools/state_audit.py checks them) ---- */
#define S(v) rs_state_var("main." #v, &(v), sizeof(v))
static void game_state(void)
{
    S(W); S(BM); S(st); S(st_t); S(paused); S(new_best); S(runs_done); S(run_best); S(run_seed); S(nest); S(flapped);
    S(touch); S(stick); S(stick_dir); S(flap); S(music); S(state_hash);
    S(opt_bot); S(opt_botlevel); S(opt_botstop); S(opt_botruns); S(opt_seed_fixed); S(opt_seed); S(opt_music); S(opt_sound);
    draw_state();
    hu_state();
    ha_state();
}
#undef S

const rs_game *rs_game_main(void)
{
    static const rs_game g = {"Magpie Heist", "magpieheist", "0.1.0", game_init, game_update, game_draw,
                              game_shutdown, gm_assets, game_state, draw_state_loaded, 2,
                              RS_SCREEN_W_MAX,      /* widescreen: any width (docs/spec.md "Widescreen") */
                              1};                   /* touch_native: player 1's fingers, menus included */
    return &g;
}
