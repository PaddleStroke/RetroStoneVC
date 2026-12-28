/*
 * Weasel, Again: the game flow (title, play, game over, pause), input, sound, save RAM, options, save states and the test
 * hooks.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/weaselagain/LICENSE.
 *
 * The house flow (docs/art-direction.md, "Title and players"): the title is the only menu; Left and Right choose the room
 * to start from (any room reached before; a run lost in the furthest one opens the next: nobody stays stuck). One press
 * on the game-over panel goes back to the title.
 *
 * Touch (rs_game.touch_native, docs/spec.md "Touch"; DESIGN.md "Controls"): a finger on a cell of the room sends the weasel
 * there (it finds the way and waits at a shut gate), a finger that slides leads it; the drawn d-pad walks step by step,
 * the big button is "again", the broom sends the past selves home. The title: a tap starts, on the arrows it chooses.
 *
 * Options (--opt key=value on the desktop runners):
 *   bot=1          the bot plays (bot.c); botlevel=0..2; botruns=N runs; botstop=S it gives up at S points
 *   seed=N         the bot's mistakes (default: from the frame of the first press)
 *   room=N         start in room N (1..30), all of them open;  lap=N  on a later lap;  ready=1  skip the title
 *   touch=1        the touch buttons and hints;  title=1  stay on the title whatever bot and ready say
 *   dump=1         log the final state at exit (tests); music=0, sound=0
 */
#include "game.h"
#include "assets.h"
#include "house_ui.h"
#include "house_audio.h"
#include <stdio.h>
#include <string.h>

#define AGAIN_BUTTONS (RS_BTN_A | RS_BTN_Y | RS_BTN_R)
#define FRESH_BUTTONS (RS_BTN_B | RS_BTN_X | RS_BTN_L)

static int opt_bot, opt_botlevel, opt_botstop, opt_botruns, opt_seed_fixed, opt_music, opt_sound;
static uint32_t opt_seed, run_seed;
static world W;
static bot_mem BM;
static int st, st_t, paused, new_best, runs_done;
static int run_best;                          /* the record when the run started (a replay never sees a newer one) */
static int pick, open_rooms;                  /* the title: the room chosen, how many are open */
static int touch;                             /* player 1 last used a finger, not a pad */
static int finger[RS_TOUCH_MAX];              /* what each finger went down on: a TB_*, FG_ROOM, or FG_NONE */
static int finger_at[RS_TOUCH_MAX];           /* ... and what it is over now: the d-pad's arrow, the room's cell */
static int down_button;                       /* the drawn button held (the picture) */
static int hold_t;                            /* the title: frames an arrow is held (it goes on) */
static int music;                             /* the tune plays */
static uint32_t state_hash = 2166136261u;
static int16_t snd_buf[HA_RATE];              /* start-up scratch (state_audit.txt) */
enum { FG_NONE = -1, FG_ROOM = 100, FG_PAD };

/* ---- save RAM: the best score, the rooms reached, the stars (checked, versioned, committed at each game over) ------- */
typedef struct save_data {
    char magic[4];
    uint8_t version, open, pad[2];
    uint16_t best, best_lap;
    uint32_t runs;
    uint16_t medals[4];
    uint32_t stars;                           /* the rooms won at par, one bit each */
    uint16_t sum;
} save_data;
static save_data SV;
static const char MAGIC[5] = "WEAS";      /* 4 letters of the game (tools/new_game.py) */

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
    if (memcmp(SV.magic, MAGIC, 4) || SV.version != 1 || SV.sum != save_sum(&SV) || SV.open > ROOMS) {
        memset(&SV, 0, sizeof SV);
        memcpy(SV.magic, MAGIC, 4);
        SV.version = 1;
    }
    if (SV.open < 1) SV.open = 1;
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
    ha_hiss(&s, 0, 16, 26, 2);                          /* a paw */
    ha_tone(&s, 0, 420, 300, 18, 16, 8);
    ha_store(&s, SFX_STEP, 32);
    ha_tone(&s, 0, 300, 420, 50, 46, 20);               /* a plate goes down: a click, a note up */
    ha_tone(&s, ha_ms(34), 784, 784, 104, 34, 34);
    ha_store(&s, SFX_PLATE, 140);
    ha_tone(&s, 0, 640, 392, 90, 34, 30);               /* ... and comes up */
    ha_store(&s, SFX_PLATE_OFF, 90);
    ha_hiss(&s, 0, 130, 30, 2);                         /* a gate sinks into the floor */
    ha_tone(&s, 0, 220, 110, 130, 40, 60);
    ha_store(&s, SFX_OPEN, 150);
    ha_tone(&s, 0, 110, 170, 60, 50, 30);               /* a gate comes up: a clank */
    ha_tone(&s, ha_ms(50), 1240, 1180, 70, 20, 16);
    ha_hiss(&s, ha_ms(46), 40, 34, 1);
    ha_store(&s, SFX_SHUT, 140);
    ha_tone(&s, 0, 2093, 2093, 240, 40, 60);            /* the desk bell */
    ha_tone(&s, 0, 5270, 5250, 160, 12, 40);
    ha_tone(&s, ha_ms(4), 3136, 3130, 236, 18, 50);
    ha_store(&s, SFX_BELL, 250);
    for (int k = 0; k < 4; k++) ha_hiss(&s, ha_ms(k * 26), 30 + k * 6, 44 - k * 8, k & 1);  /* a biscuit breaks */
    ha_store(&s, SFX_CRACK, 125);
    for (int k = 0; k < 2; k++) {                       /* the dog: two barks */
        ha_tone(&s, ha_ms(k * 108), 420, 240, 86, 60, 50);
        ha_tone(&s, ha_ms(k * 108), 640, 330, 70, 26, 40);
        ha_hiss(&s, ha_ms(k * 108), 60, 26, 2);
    }
    ha_store(&s, SFX_BARK, 200);
    for (int k = 0; k < 3; k++) ha_hiss(&s, ha_ms(k * 80), 46, 44, 1);                      /* munch, and three notes */
    for (int k = 0; k < 3; k++) ha_tone(&s, ha_ms(40 + k * 62), k == 0 ? 880 : k == 1 ? 1109 : 1319, k == 0 ? 880 : k == 1 ? 1109 : 1319, 116, 36, 40);
    ha_store(&s, SFX_MUNCH, 290);
    for (int k = 0; k < 4; k++) {                       /* the tape goes back: a chatter, played three times, higher and higher */
        ha_tone(&s, ha_ms(k * 46), 500 + k * 110, 900 + k * 150, 34, 22, 0);
        ha_hiss(&s, ha_ms(k * 46), 24, 12, 1);
    }
    ha_store(&s, SFX_REWIND, 184);
    ha_tone(&s, 0, 330, 990, 90, 50, 0);                /* a weasel pops out */
    ha_store(&s, SFX_POP, 105);
    ha_tone(&s, 0, 1480, 1400, 36, 40, 12);             /* the clock, at the end */
    ha_store(&s, SFX_TICK, 50);
    ha_init(SFX_HOUSE);                                 /* HA_CONFIRM, HA_PAUSE, HA_MEDAL, HA_GAMEOVER... */
    ha_sound_on(opt_sound);
}

static void sfx_at(int id, int x)
{
    static const uint8_t vol[SFX_COUNT] = {30, HA_VOL_FEEDBACK, 50, 60, 56, HA_VOL_ACTION, 80, 100, HA_VOL_ACTION, 56, 60, 50};
    ha_play_slot(id, vol[id], x, id == SFX_BELL || id == SFX_MUNCH);
}

/* The tune. The band is the weasels: one instrument more with each past self (the bass and the brushes, then the tune,
 * then the answers); the title, the feast and the panel have them all. */
static void music_update(void)
{
    if (!opt_music) return;
    if (!music) { ha_music("music/tune.mod", 1); music = 1; }
    int n = st != ST_PLAY || W.phase == PH_WON || W.self >= SELVES ? 3 : W.self + 1;
    rs_music_mute(n >= 3 ? 0 : n == 2 ? 1u << 2 : 1u << 1 | 1u << 2);
}

/* ---- flow ----------------------------------------------------------------------------------------------------------- */
static void go(int s) { st = s; st_t = 0; }

static void new_run(int state)
{
    run_seed = opt_seed_fixed ? opt_seed + (uint32_t)runs_done : opt_seed ^ (uint32_t)rs_frame_count() * 2654435761u;
    world_init(&W, pick);
    if (rs_option_int("lap", 0) > 0) { W.lap = rs_option_int("lap", 0); grid_load(&W.g, W.room, W.lap); sim_start(&W.g, &W.now, 1); W.prev = W.tape[0] = W.now; }
    memset(&BM, 0, sizeof BM);
    new_best = 0;
    run_best = SV.best;
    go(state);
}

/* the fingers: what they press and where they send the weasel */
static void touch_update(input *in)
{
    down_button = TB_NONE;
    for (int i = 0; i < RS_TOUCH_MAX; i++) {
        const rs_touch_point *t = rs_touch(i);
        if (t && t->pressed) touch = 1;
        if (!t || !t->down || st != ST_PLAY || paused) { finger[i] = FG_NONE; continue; }
        int x = t->x - rs_screen_origin_x(), y = t->y - rs_screen_origin_y();
        if (t->pressed) {
            int b = draw_button_at(x, y, ST_PLAY);
            finger_at[i] = -1;
            finger[i] = b >= TB_UP && b <= TB_LEFT ? FG_PAD : b ? b : draw_cell_at(&W, x, y) >= 0 ? FG_ROOM : FG_NONE;
            if (b == TB_AGAIN) in->again = 1;
            if (b == TB_FRESH) in->fresh = 1;
        }
        if (finger[i] == TB_AGAIN || finger[i] == TB_FRESH) down_button = finger[i];
        if (finger[i] == FG_ROOM) {
            int c = draw_cell_at(&W, x, y);
            if (c >= 0 && c != finger_at[i]) in->target = finger_at[i] = c;
        }
        if (finger[i] == FG_PAD) {
            int b = draw_button_at(x, y, ST_PLAY);
            if (b < TB_UP || b > TB_LEFT) b = TB_NONE;
            if (b && b != finger_at[i]) in->press = O_UP + b - TB_UP;
            if (b) in->dir = O_UP + b - TB_UP, down_button = b;
            finger_at[i] = b;
        }
    }
    if (rs_pad(0)) touch = 0;
}

static void pad_update(input *in)
{
    static const uint16_t key[4] = {RS_BTN_UP, RS_BTN_RIGHT, RS_BTN_DOWN, RS_BTN_LEFT};
    uint16_t b = rs_pad(0), p = rs_pad_pressed(0);
    for (int k = 0; k < 4; k++) {
        if (p & key[k]) in->press = O_UP + k;
        if ((b & key[k]) && (!in->dir || (p & key[k]))) in->dir = O_UP + k;
    }
    if (p & AGAIN_BUTTONS) in->again = 1;
    if (p & FRESH_BUTTONS) in->fresh = 1;
}

static void game_over(void)
{
    static const int medals[4] = MEDAL_SCORES;
    int m = hu_medal_of(W.score, medals);
    SV.runs++;
    if (m) SV.medals[m - 1]++;
    if (W.score > run_best) { run_best = W.score; new_best = 1; }
    if (W.score > SV.best) SV.best = (uint16_t)(W.score > 65535 ? 65535 : W.score);
    if (W.lap > SV.best_lap) SV.best_lap = (uint16_t)W.lap;
    if (W.room + 2 > SV.open && !W.lap) SV.open = (uint8_t)(W.room + 2 > ROOMS ? ROOMS : W.room + 2);    /* lost here: the next one opens too */
    save_store();
    if (open_rooms < SV.open) open_rooms = SV.open;
    pick = W.room;
    runs_done++;
    rs_log("run %d over at frame %u: score %d (best %d), %d rooms, %d s", runs_done, rs_frame_count(), W.score, SV.best, W.rooms_won, W.frames / SEC);
    ha_play(m ? HA_MEDAL : HA_GAMEOVER);
    go(ST_OVER);
}

static void play_update(input *in)
{
    if (opt_bot) {
        if (opt_botstop && W.score >= opt_botstop) {    /* it gives up: every loop ends as soon as it may */
            memset(in, 0, sizeof *in);
            in->target = -1;
            in->again = W.phase == PH_READY || W.now.beat > 1;
        } else {
            bot_decide(&W, &BM, opt_botlevel, run_seed, in);
        }
    }
    world_step(&W, in);
    int ev = W.events, x = 56 + W.now.pos[W.self < SELVES ? W.self : 0] % GW * 16 + 8;
    if (ev & EV_STEP) sfx_at(SFX_STEP, x);
    if (ev & EV_PLATE) sfx_at(SFX_PLATE, x);
    if (ev & EV_PLATE_OFF) sfx_at(SFX_PLATE_OFF, x);
    if (ev & EV_OPEN) sfx_at(SFX_OPEN, x);
    if (ev & EV_SHUT) sfx_at(SFX_SHUT, x);
    if (ev & EV_BELL) sfx_at(SFX_BELL, x);
    if (ev & EV_CRACK) sfx_at(SFX_CRACK, x);
    if (ev & EV_BARK) { sfx_at(SFX_BARK, x); hu_shake(2, 10); }
    if (ev & EV_GRAB) sfx_at(SFX_MUNCH, x);
    if (ev & EV_TICK) sfx_at(SFX_TICK, RS_SCREEN_W / 2);
    if (W.phase == PH_REWIND && W.t % 13 == 0 && W.t < 39)
        ha_play_pitched(SFX_REWIND, 60, RS_SCREEN_W / 2, RS_PITCH_1 + RS_PITCH_1 * (W.t / 13) / (W.stock > 0 ? 4 : -4), 0);   /* (nobody left: it runs down) */
    if (ev & EV_POP) sfx_at(SFX_POP, x);
    if (ev & EV_WIN) {
        ha_play(W.last_star ? HA_MEDAL : HA_CONFIRM);
        rs_log("room %d won at frame %u with %d (par %d): +%d", W.room + 1, rs_frame_count(), W.self + 1, W.g.par, W.last_pts);
        int next = W.room + 2 > ROOMS ? ROOMS : W.room + 2;
        if (!opt_bot && (next > SV.open || (W.star_mask & ~SV.stars))) {        /* what is won stays won, whatever happens next */
            if (next > SV.open) SV.open = (uint8_t)next;
            SV.stars |= W.star_mask;
            save_store();
        }
        if (open_rooms < next) open_rooms = next;
    }
    if (ev & EV_ROOM) ha_play(HA_SWISH);
    if (ev & EV_OVER) ha_play(HA_THUD);                  /* nobody left */
    for (int i = 0; i < W.now.n; i++) state_hash = (state_hash ^ (uint32_t)(W.now.pos[i] * 8 + W.now.what[i])) * 16777619u;
    state_hash = (state_hash ^ (uint32_t)(W.score * 131 + W.stock * 7 + W.phase + (int)W.now.bell)) * 16777619u;
    if (W.phase == PH_LOST && W.t >= LOST_T) game_over();
}

static void title_update(const input *in)
{
    int x, y, step = (rs_pad_pressed(0) & RS_BTN_RIGHT ? 1 : 0) - (rs_pad_pressed(0) & RS_BTN_LEFT ? 1 : 0);
    int start = hu_title_update() & HU_TITLE_START;
    (void)in;
    if (rs_touch_tap(&x, &y)) {
        int b = draw_button_at(x - rs_screen_origin_x(), y - rs_screen_origin_y(), ST_TITLE);
        if (open_rooms > 1 && b == TB_PREV) step = -1;
        else if (open_rooms > 1 && b == TB_NEXT) step = 1;
        else start = 1;
    }
    /* held, on a pad or with a finger, it goes on: thirty rooms are many presses */
    int held = (rs_pad(0) & RS_BTN_RIGHT ? 1 : 0) - (rs_pad(0) & RS_BTN_LEFT ? 1 : 0), late = 24;
    if (!held && open_rooms > 1 && rs_touch_hold(&x, &y)) {
        int b = draw_button_at(x - rs_screen_origin_x(), y - rs_screen_origin_y(), ST_TITLE);
        held = b == TB_NEXT ? 1 : b == TB_PREV ? -1 : 0, late = 0;
    }
    hold_t = held ? hold_t + 1 : 0;
    if (held && hold_t > late && hold_t % 5 == 0) step = held;
    if (step && pick + step >= 0 && pick + step < open_rooms) {
        pick += step;
        ha_play(HA_SELECT);
    }
    if (start || (opt_bot && st_t >= BOT_START)) {
        ha_play(HA_CONFIRM);
        new_run(ST_PLAY);
    }
}

static void game_update(void)
{
    input in = {0, 0, -1, 0, 0};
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
        title_update(&in);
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
    view v = {st, st_t, run_best, new_best, paused, touch, pick, open_rooms, SV.stars | W.star_mask, down_button};
    draw_frame(&W, &v);
}

static void game_init(void)
{
    rs_screen_zoom(ZOOM_H);                     /* a phone held upright: zoomed, the buttons under the room (draw.c, DESIGN.md) */
    save_load();
    opt_music = rs_option_int("music", 1);
    opt_sound = rs_option_int("sound", 1);
    sound_init();
    draw_init();                                /* hu_init (draw.c) */
    hu_title_cfg tc = {RS_BTN_START, 1, HTR(PLAY), NULL, 0};
    hu_title_setup(&tc);
    opt_bot = rs_option_int("bot", 0);
    opt_botlevel = rs_option_int("botlevel", 1);
    touch = rs_option_int("touch", 0);
    for (int i = 0; i < RS_TOUCH_MAX; i++) finger[i] = FG_NONE;
    opt_botruns = rs_option_int("botruns", 1);
    opt_botstop = rs_option_int("botstop", 0);
    opt_seed_fixed = rs_option("seed") != NULL;
    opt_seed = (uint32_t)rs_option_int("seed", 0x5eed);
    int room = rs_option_int("room", 0);
    open_rooms = room > 0 ? ROOMS : SV.open;
    pick = room > 0 ? (room - 1) % ROOMS : SV.open - 1;
    if (rs_option_int("title", 0)) opt_bot = 0;
    new_run(rs_option_int("ready", 0) && !rs_option_int("title", 0) ? ST_PLAY : ST_TITLE);
}

static void game_shutdown(void)
{
    if (!rs_option_int("dump", 0)) return;
    int me = W.self < SELVES ? W.self : 0;
    rs_log("state: st=%d room=%d lap=%d phase=%d self=%d beat=%d x=%d y=%d stock=%d score=%d best=%d won=%d stars=%d loops=%d "
           "runs=%d pick=%d open=%d paused=%d hash=%08x",
           st, W.room + 1, W.lap, W.phase, W.self, W.now.beat, W.now.pos[me] % GW, W.now.pos[me] / GW, W.stock, W.score, SV.best,
           W.rooms_won, W.stars, W.loops, runs_done, pick + 1, open_rooms, paused, state_hash);
}

/* ---- save states: the SDK saves the console; here are the game's objects (tools/state_audit.py checks them) ---- */
#define S(v) rs_state_var("main." #v, &(v), sizeof(v))
static void game_state(void)
{
    S(W); S(BM); S(st); S(st_t); S(paused); S(new_best); S(runs_done); S(run_best); S(run_seed); S(pick); S(open_rooms);
    S(touch); S(finger); S(finger_at); S(down_button); S(hold_t); S(music); S(state_hash);
    S(opt_bot); S(opt_botlevel); S(opt_botstop); S(opt_botruns); S(opt_seed_fixed); S(opt_seed); S(opt_music); S(opt_sound);
    draw_state();
    hu_state();
    ha_state();
}
#undef S

const rs_game *rs_game_main(void)
{
    static const rs_game g = {"Weasel, Again", "weaselagain", "0.1.0", game_init, game_update, game_draw,
                              game_shutdown, gm_assets, game_state, draw_state_loaded, 1,
                              RS_SCREEN_W_MAX,      /* widescreen: any width (docs/spec.md "Widescreen") */
                              1};                   /* touch_native: player 1's fingers, menus included */
    return &g;
}
