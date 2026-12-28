/*
 * Gibbon Gongs: the game flow (the title, the map of the levels, play, the panel, pause), input, sound, save RAM, options,
 * save states and the test hooks.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/towertoss/LICENSE.
 *
 * The title's A starts: at the very first time level 1 at once, later the map, on the first level still to be won. After a
 * level: the map, again, or on.
 *
 * Controls. Touch (rs_game.touch_native): put a finger down anywhere, pull back, let go; back where it was: no throw. A tap
 * while the fruit flies uses it; the arrow at the top starts the level again. Pad: Up and Down turn the aim, Left and Right the strength (faster when held), A throws;
 * A again while it flies; L or R: the level again. Start or Select: pause, with the map, again, on.
 *
 * Options (--opt key=value on the desktop runners):
 *   bot=1          the bot plays; botlevel=0..2 how well; botruns=N levels, then it stops on the panel
 *   level=N        play starts there (1 .. 36);  ready=1  skip the title;  touch=1  the hints for a finger
 *   stars=N        a map with N levels won, three stars each (screenshots, tests; not saved)
 *   title=1        stay on the title whatever bot and ready say (the launcher's card)
 *   seed=N         the bot's throws;  dump=1  log the final state at exit (tests);  music=0, sound=0
 */
#include "game.h"
#include "assets.h"
#include "house_ui.h"
#include "house_audio.h"
#include <stdio.h>
#include <string.h>

#define MAX_LEVELS  64
#define LIFT_T      4                         /* a thumb rolls as it lifts: what it did in its last frames does not count ... */
#define LIFT_R      10                        /* ... if it was no more than this (px) */
#define THROW_BUTTONS (RS_BTN_A | RS_BTN_B | RS_BTN_X | RS_BTN_Y)

static int opt_bot, opt_botlevel, opt_botruns, opt_level, opt_music, opt_sound;
static uint32_t opt_seed;
static tt_world W;
static tt_bot B;
static int st, st_t, paused, runs_done, tries;
static uint8_t prog[MAX_LEVELS];              /* the stars of each level, as the player sees them */
static int learn;                             /* what is still to be shown: LEARN_* */
static int slow_t, slowed[F_COUNT];           /* frames this throw was slowed down for it; throws of each fruit that were */
static int pick, new_best, touch;
static int pause_pick;                        /* 0 the map, 1 again, 2 on */
static int aim_ang, aim_pow, held;            /* the pad's aim (kept from throw to throw); frames it has been turned */
static int finger;                            /* 1: a finger that went down while aiming is pulling */
static int finger_ang, finger_pow, finger_on;
static int16_t way_x[LIFT_T], way_y[LIFT_T];  /* where it was in the last frames */
static int way_n;
static int music;                             /* the tune playing: TUNE_* */
static uint32_t state_hash = 2166136261u;
static int16_t snd_buf[HA_RATE / 2];          /* start-up scratch (state_audit.txt) */
enum { TUNE_NONE, TUNE_MAP, TUNE_PLAY };

/* ---- save RAM: the stars of each level, what has been learnt (house convention: checked, versioned) ------------------------ */
typedef struct save_data {
    char magic[4];
    uint8_t version, pad[3];
    uint16_t best;                            /* the stars in all: what the app's shelf reads */
    uint8_t learnt, pad2;
    uint8_t stars[MAX_LEVELS];
    uint32_t throws;
    uint16_t sum;
} save_data;
static save_data SV;
static const char MAGIC[5] = "GBGO";

static uint16_t save_sum(const save_data *s)
{
    const uint8_t *p = (const uint8_t *)s;
    uint16_t sum = 0x4747;
    for (size_t i = 0; i < offsetof(save_data, sum); i++) sum = (uint16_t)(sum * 31 + p[i]);
    return sum;
}

static void save_load(void)
{
    memcpy(&SV, rs_sram(), sizeof SV);
    if (memcmp(SV.magic, MAGIC, 4) || SV.version != 2 || SV.sum != save_sum(&SV)) {
        memset(&SV, 0, sizeof SV);
        memcpy(SV.magic, MAGIC, 4);
        SV.version = 2;                       /* (2: other levels) */
    }
}

static int total(void)
{
    int n = 0;
    for (int i = 0; i < tt_level_count(); i++) n += prog[i];
    return n;
}

static void save_store(void)
{
    SV.best = 0;
    for (int i = 0; i < tt_level_count(); i++) {
        if (prog[i] > SV.stars[i]) SV.stars[i] = prog[i];
        SV.best = (uint16_t)(SV.best + SV.stars[i]);
    }
    SV.learnt |= (uint8_t)(~learn & 15);
    SV.sum = save_sum(&SV);
    memcpy(rs_sram(), &SV, sizeof SV);
    rs_sram_commit();
}

/* two levels may be left for later: the map is open up to the third one not won */
static int open_levels(void)
{
    int n = 0, i = 0;
    for (; i < tt_level_count(); i++)
        if (!prog[i] && ++n == 3) return i + 1;
    return i;
}
static int next_level(void)
{
    for (int i = 0; i < tt_level_count(); i++)
        if (!prog[i]) return i;
    return 0;
}

/* ---- sound ------------------------------------------------------------------------------------------------------------------------ */
static void store_half(ha_synth *s, int slot, int ms)           /* a dull sound at half the rate: half the memory */
{
    int n = ha_ms(ms) / 2;
    for (int i = 0; i < n; i++) s->buf[i] = (int16_t)((s->buf[2 * i] + s->buf[2 * i + 1]) / 2);
    rs_sample_pcm16(slot, s->buf, n, HA_RATE / 2, -1);
    memset(s->buf, 0, (size_t)s->len * sizeof *s->buf);
}

static void sound_init(void)
{
    ha_synth s;
    ha_begin(&s, snd_buf, HA_RATE / 2, 0x606e6eedu);
    ha_hiss(&s, 0, 150, 30, 2);                         /* the throw: a swish going up */
    ha_tone(&s, 0, 260, 620, 150, 26, 0);
    store_half(&s, SFX_THROW, 160);
    static const int P[6] = {294, 440, 587, 811, 1180, 1590};   /* a gong: not quite harmonic, it shimmers */
    for (int k = 0; k < 6; k++) ha_tone(&s, 0, P[k], P[k], 490, 30 - k * 4, 150 - k * 18);
    ha_tone(&s, 0, 296, 296, 490, 20, 160);
    ha_hiss(&s, 0, 14, 30, 1);
    store_half(&s, SFX_GONG, 495);
    ha_tone(&s, 0, 260, 170, 42, 54, 10);               /* a knock on wood */
    ha_hiss(&s, 0, 14, 30, 2);
    store_half(&s, SFX_KNOCK, 50);
    ha_hiss(&s, 0, 60, 44, 0);                          /* clay: a crack, then bits */
    static const int C[5] = {2100, 1500, 2600, 1800, 2300};
    for (int k = 0; k < 5; k++) ha_tone(&s, ha_ms(10 + k * 26), C[k], C[k] * 9 / 10, 34, 24, 10);
    ha_store(&s, SFX_BREAK, 150);
    ha_tone(&s, 0, 900, 220, 170, 44, 0);               /* the coconut dives: a falling whistle */
    store_half(&s, SFX_DIVE, 175);
    ha_tone(&s, 0, 360, 980, 90, 44, 50);               /* the star fruit hops: a spring */
    ha_tone(&s, ha_ms(60), 720, 1500, 70, 24, 40);
    ha_store(&s, SFX_HOP, 130);
    ha_hiss(&s, 0, 260, 70, 2);                         /* the durian bursts */
    ha_tone(&s, 0, 190, 50, 240, 64, 90);
    store_half(&s, SFX_BURST, 265);
    ha_tone(&s, 0, 660, 494, 90, 34, 50);               /* a star lost: two small notes down */
    ha_tone(&s, ha_ms(90), 440, 330, 120, 32, 60);
    store_half(&s, SFX_STARLOST, 210);
    ha_tone(&s, 0, 150, 176, 60, 30, 0);                /* the bough creaks as it pulls */
    store_half(&s, SFX_CREAK, 62);
    ha_tone(&s, 0, 1175, 1175, 160, 36, 70);            /* a star won */
    ha_tone(&s, ha_ms(30), 1760, 1760, 130, 26, 70);
    ha_store(&s, SFX_STAR, 165);
    ha_tone(&s, 0, 294, 294, 150, 40, 90);              /* they sleep on: three soft notes down */
    ha_tone(&s, ha_ms(150), 247, 247, 150, 40, 90);
    ha_tone(&s, ha_ms(300), 196, 185, 190, 40, 120);
    store_half(&s, SFX_SAD, 495);
    ha_init(SFX_HOUSE);
    ha_sound_on(opt_sound);
}

static void events_play(void)
{
    int ev = W.ev, x = W.ev_x;
    if (ev & EV_THROW) ha_play_slot(SFX_THROW, HA_VOL_ACTION, HAND_X, 0);
    if (ev & EV_RING) {                                 /* each gong higher than the last: the five notes */
        static const uint16_t pitch[GONGS] = {0x1000, 0x11f6, 0x1557, 0x17f9, 0x1ae8};
        int n = 0;
        for (int g = 0; g < W.gongs; g++) n += W.rung >> g & 1;
        ha_play_pitched(SFX_GONG, HA_VOL_CRASH, x, (int)pitch[n ? n - 1 : 0] * (W.gongs == 1 ? 5 : 4) / 4, 1);
    }
    if (ev & EV_BREAK) ha_play_slot(SFX_BREAK, 84, x, 0);
    if (ev & EV_KNOCK && !(ev & EV_BREAK)) {
        int v = 26 + W.knock / 20;
        ha_play_pitched(SFX_KNOCK, v > 80 ? 80 : v, x, W.knock > 1100 ? 0x0c00 : W.knock > 500 ? 0x1000 : 0x1500, 0);
    }
    if (ev & EV_DIVE) ha_play_slot(SFX_DIVE, HA_VOL_ACTION, x, 0);
    if (ev & EV_HOP) ha_play_slot(SFX_HOP, HA_VOL_ACTION, x, 0);
    if (ev & EV_BURST) ha_play_slot(SFX_BURST, HA_VOL_CRASH, x, 1), hu_shake(3, 12);
    if (ev & EV_SNAP) ha_play_pitched(SFX_HOP, 80, x, 0x1500, 0);
    if (ev & EV_SPLASH) ha_play_pitched(SFX_THROW, 90, x, 0x0a00, 0);
    if (ev & EV_STAR) ha_play_slot(SFX_STARLOST, 60, 160, 0);
    if (ev & EV_LOST) ha_play_slot(SFX_SAD, 90, 160, 1);
}

static void music_update(void)
{
    static const char *const tune[3] = {NULL, "music/map.mod", "music/tune.mod"};
    int want = !opt_music ? TUNE_NONE : st == ST_TITLE || st == ST_MAP ? TUNE_MAP : TUNE_PLAY;
    if (want == music) return;
    if (music) ha_music(NULL, 0);
    if (want) ha_music(tune[want], 1);
    music = want;
}

/* ---- flow ------------------------------------------------------------------------------------------------------------------------------- */
static void go(int s) { st = s; st_t = 0; }

static void level_start(int level)
{
    int again = level == W.level && (st == ST_OVER || st == ST_PLAY), nt = W.nt, tap_dot = W.tap_dot;
    int16_t tx[TRAIL], ty[TRAIL];
    memcpy(tx, W.tx, sizeof tx), memcpy(ty, W.ty, sizeof ty);
    tries = again ? tries + 1 : 1;
    tt_world_init(&W, level);
    if (again) memcpy(W.tx, tx, sizeof tx), memcpy(W.ty, ty, sizeof ty), W.nt = nt, W.tap_dot = tap_dot;   /* he learns from it */
    else aim_ang = ANG_START, aim_pow = POW_START;
    tt_bot_init(&B, opt_seed + (uint32_t)(level * 100 + tries));
    finger = finger_on = held = 0;
    new_best = 0;
    go(ST_PLAY);
}

static void to_map(int level) { pick = level; go(ST_MAP); }

static int medal(void)
{
    static const int stars[4] = MEDAL_STARS;
    return hu_medal_of(total(), stars);
}

static void level_over(void)
{
    int won = W.phase == PH_WON, was = medal();
    if (won && W.stars > prog[W.level]) prog[W.level] = (uint8_t)W.stars;
    new_best = medal() > was;
    SV.throws += (uint32_t)W.used;
    save_store();
    runs_done++;
    rs_log("run %d over at frame %u: level %d %s, %d thrown, %d stars (%d in all)", runs_done, rs_frame_count(), W.level + 1,
           won ? "won" : "lost", W.used, W.stars, total());
    pick = won ? 2 : 1;
    ha_play(HA_SWISH);
    go(ST_OVER);
}

static void mix(uint32_t v) { state_hash = (state_hash ^ v) * 16777619u; }

/* the finger: it pulls from wherever it went down */
static void read_touch(tt_input *in)
{
    const rs_touch_point *t = rs_touch_first();
    finger_on = 0;
    for (int i = 0; i < RS_TOUCH_MAX; i++) {
        const rs_touch_point *p = rs_touch(i);
        if (p && p->pressed) {
            touch = 1;
            int spent = W.phase == PH_FLY && (W.ball < 0 || W.tapped || W.touch_t >= TAP_AFTER);    /* (nothing left to tap: it pulls already) */
            if (W.phase == PH_FLY && !spent) in->tap = 1;
            if ((W.phase == PH_AIM || spent) && t == p) finger = 1, way_n = 0;
        }
        if (p && p->released && finger) {
            int x = p->x, y = p->y, k = way_n % LIFT_T;         /* (the oldest one kept) */
            if (way_n >= LIFT_T && (x - way_x[k]) * (x - way_x[k]) + (y - way_y[k]) * (y - way_y[k]) <= LIFT_R * LIFT_R) x = way_x[k], y = way_y[k];
            finger = 0;
            if (W.phase == PH_AIM && tt_aim_of(x - p->x0, y - p->y0, &finger_ang, &finger_pow))
                in->ang = (int16_t)finger_ang, in->pow = (int16_t)finger_pow, in->let_go = 1;
        }
    }
    if (!t || !t->down) finger = 0;
    if (finger) way_x[way_n % LIFT_T] = (int16_t)t->x, way_y[way_n % LIFT_T] = (int16_t)t->y, way_n = way_n % LIFT_T + LIFT_T + 1;
    if (finger && W.phase == PH_AIM && tt_aim_of(t->x - t->x0, t->y - t->y0, &finger_ang, &finger_pow)) {
        int was = W.pulling ? W.pow / 12 : -1;
        in->pulling = 1, in->ang = (int16_t)finger_ang, in->pow = (int16_t)finger_pow;
        if (finger_pow / 12 > was) ha_play_pitched(SFX_CREAK, 34, HAND_X, 0x0e00 + finger_pow * 24, 0);
    }
}

static void read_pad(tt_input *in)
{
    uint16_t b = rs_pad(0), hit = rs_pad_pressed(0);
    if (b) touch = 0;
    if (W.phase == PH_FLY) { in->tap |= (hit & THROW_BUTTONS) != 0; return; }
    if (W.phase != PH_AIM || touch) return;
    int turn = b & (RS_BTN_UP | RS_BTN_DOWN | RS_BTN_LEFT | RS_BTN_RIGHT);
    held = turn ? held + 1 : 0;
    if (turn) {                                         /* a touch: a degree, a hundredth; held: faster and faster */
        int k = held < 14 ? (held == 1 ? 4 : 0) : held < 34 ? 3 : 7, q = held < 14 ? held == 1 : held < 34 ? 1 : 2;
        if (b & RS_BTN_UP) aim_ang += k;
        if (b & RS_BTN_DOWN) aim_ang -= k;
        if (b & RS_BTN_RIGHT) aim_pow += q;
        if (b & RS_BTN_LEFT) aim_pow -= q;
        aim_ang = aim_ang < ANG_MIN ? ANG_MIN : aim_ang > ANG_MAX ? ANG_MAX : aim_ang;
        aim_pow = aim_pow < 5 ? 5 : aim_pow > 100 ? 100 : aim_pow;
    }
    in->pulling = held > 0 || !(learn & LEARN_PULL) || W.pt > 0;
    in->ang = (int16_t)aim_ang, in->pow = (int16_t)aim_pow;
    if (hit & THROW_BUTTONS) in->let_go = 1;
}

/* "again" in the middle of a level: its icon under a finger, or L or R */
static int again_asked(void)
{
    if (st_t < 20) return 0;
    for (int i = 0; i < RS_TOUCH_MAX; i++) {
        const rs_touch_point *p = rs_touch(i);
        if (p && p->pressed && tt_draw_tap(ST_PLAY, p->x - rs_screen_origin_x(), p->y - rs_screen_origin_y(), 0)) return 1;
    }
    return (rs_pad_pressed(0) & (RS_BTN_L | RS_BTN_R)) != 0;
}

/* the pause: on, unless the map or "again" is chosen */
static void pause_update(void)
{
    uint16_t hit = rs_pad_pressed(0);
    int x, y, was = pause_pick, act = 0;
    if (hit) touch = 0;
    if (hit & RS_BTN_RIGHT && pause_pick < 2) pause_pick++;
    if (hit & RS_BTN_LEFT && pause_pick > 0) pause_pick--;
    if (pause_pick != was) ha_play(HA_SELECT);
    if (hit & RS_BTN_A) act = 1;
    if (hit & RS_BTN_B) pause_pick = 2, act = 1;
    if (rs_touch_tap(&x, &y)) {
        int k = tt_draw_tap(ST_PLAY, x - rs_screen_origin_x(), y - rs_screen_origin_y(), 1);
        if (k) pause_pick = k - 1, act = 1;
    }
    if (!act) return;
    ha_play(HA_CONFIRM);
    paused = 0;
    if (pause_pick == 0) to_map(W.level);
    else if (pause_pick == 1) level_start(W.level);
}

static void play_update(void)
{
    tt_input in = {0, 0, 0, 0, 0};
    if (opt_bot) tt_bot_decide(&B, &W, opt_botlevel, &in);
    else if (W.phase < PH_WON && again_asked()) { ha_play(HA_SELECT); level_start(W.level); return; }
    else { read_touch(&in); read_pad(&in); }
    /* a fruit's trick, not done yet, would help now: the world slows down till the thumb has seen it (draw.c moves the fruit on
     * between the steps) */
    if (!opt_bot && !in.tap && (learn & LEARN_TAP(W.fruit)) && slow_t < LEARN_LONG && (slow_t || slowed[W.fruit] < LEARN_TIMES) && tt_tap_helps(&W)) {
        if (!slow_t) slowed[W.fruit]++;
        if (++slow_t % LEARN_SLOW) return;
    }
    tt_world_step(&W, &in);
    events_play();
    if (W.ev & EV_THROW) slow_t = 0;
    if (W.ev & EV_THROW) learn &= ~LEARN_PULL;
    if (W.ev & (EV_DIVE | EV_HOP | EV_BURST)) learn &= ~LEARN_TAP(W.fruit);
    if (W.ev & EV_RING) rs_log("gong at frame %u", rs_frame_count());
    mix((uint32_t)(W.ang * 7 + W.pow + W.phase * 1000 + W.rung * 77));
    if (W.t % 8 == 0)
        for (int i = 0; i < W.P.n; i++) mix((uint32_t)W.P.b[i].x), mix((uint32_t)W.P.b[i].y), mix(W.P.b[i].a);
    if ((W.phase == PH_WON && W.pt >= END_T) || (W.phase == PH_LOST && W.pt >= END_T)) level_over();
}

static void title_update(void)
{
    int ev = hu_title_update();
    if (rs_touch_tap(NULL, NULL)) ev |= HU_TITLE_START, touch = 1;
    if (!(ev & HU_TITLE_START) && !(opt_bot && st_t >= BOT_START)) return;
    ha_play(HA_CONFIRM);
    if (!total() || opt_bot || opt_level) level_start(opt_level ? opt_level - 1 : next_level());
    else to_map(next_level());
}

static void map_update(void)
{
    int n = open_levels(), was = pick, x, y, start = 0;
    uint16_t hit = rs_pad_pressed(0);
    if (hit) touch = 0;
    if (hit & RS_BTN_RIGHT) pick++;
    if (hit & RS_BTN_LEFT) pick--;
    if (hit & RS_BTN_DOWN && pick + 6 < n) pick += 6;
    if (hit & RS_BTN_UP && pick >= 6) pick -= 6;
    pick = pick < 0 ? 0 : pick >= n ? n - 1 : pick;
    if (st_t > 10 && rs_touch_tap(&x, &y)) {
        int k = tt_draw_tap(ST_MAP, x - rs_screen_origin_x(), y - rs_screen_origin_y(), 0);
        if (k && k <= n) pick = k - 1, start = 1;
    }
    if (st_t > 10 && hit & (RS_BTN_A | RS_BTN_START)) start = 1;
    if (pick != was) ha_play(HA_SELECT);
    if (start) { ha_play(HA_CONFIRM); level_start(pick); return; }
    if (hit & (RS_BTN_B | RS_BTN_SELECT)) { ha_play(HA_SELECT); go(ST_TITLE); }
}

static void over_update(void)
{
    int won = W.phase == PH_WON, x, y, was = pick, act = 0;
    if (won)
        for (int i = 0; i < W.stars; i++)
            if (st_t == 24 + i * 16) ha_play_pitched(SFX_STAR, 84, 160, 0x1000 + i * 0x380, 0);
    if (new_best && st_t == 77) ha_play(HA_MEDAL);
    if (st_t < RETRY_LOCK) return;
    uint16_t hit = rs_pad_pressed(0);
    if (hit) touch = 0;
    if (hit & RS_BTN_RIGHT && pick < 1 + won) pick++;
    if (hit & RS_BTN_LEFT && pick > 0) pick--;
    if (pick != was) ha_play(HA_SELECT);
    if (rs_touch_tap(&x, &y)) {
        int k = tt_draw_tap(ST_OVER, x - rs_screen_origin_x(), y - rs_screen_origin_y(), won);
        if (k) pick = k - 1, act = 1;
    }
    if (hit & (RS_BTN_A | RS_BTN_START)) act = 1;
    if (hit & (RS_BTN_B | RS_BTN_SELECT)) pick = 0, act = 1;
    if (opt_bot && runs_done < opt_botruns && st_t == RETRY_LOCK + 50) act = 1, pick = won || tries >= 3 ? 2 : 1;
    if (!act) return;
    ha_play(HA_CONFIRM);
    int next = W.level + 1 < tt_level_count() ? W.level + 1 : 0;
    if (pick == 0) to_map(won ? next : W.level);
    else if (pick == 1) level_start(W.level);
    else if (W.level + 1 >= tt_level_count() && !opt_bot) to_map(next_level());
    else level_start(next);
}

static void game_update(void)
{
    if (st == ST_PLAY && (rs_pad_pressed(0) & (RS_BTN_SELECT | RS_BTN_START))) {
        paused = !paused;
        finger = 0, pause_pick = 2;
        ha_play(HA_PAUSE);
    } else if (paused) {
        pause_update();                         /* (the frame that ends it does not throw) */
        return;
    }
    music_update();
    if (paused) return;
    hu_shake_step();
    st_t++;
    switch (st) {
    case ST_TITLE: title_update(); break;
    case ST_MAP: map_update(); break;
    case ST_PLAY: play_update(); break;
    default: over_update(); break;
    }
}

static void game_draw(void)
{
    tt_view v = {st, st_t, total(), paused, touch, opt_bot ? 0 : learn, paused ? pause_pick : pick, open_levels(), medal(), new_best, prog, slow_t % LEARN_SLOW};
    tt_draw_frame(&W, &v);
}

static void game_init(void)
{
    save_load();
    opt_music = rs_option_int("music", 1);
    opt_sound = rs_option_int("sound", 1);
    sound_init();
    tt_draw_init();                             /* the zoom of a phone held upright, hu_init (draw.c) */
    hu_title_cfg tc = {RS_BTN_A | RS_BTN_B | RS_BTN_START, 1, HTR(PLAY), NULL, 0};
    hu_title_setup(&tc);
    opt_bot = rs_option_int("bot", 0) > 0;
    opt_botlevel = rs_option_int("botlevel", 1);
    opt_botruns = rs_option_int("botruns", 1);
    opt_seed = (uint32_t)rs_option_int("seed", 1);
    opt_level = rs_option_int("level", 0);
    if (opt_level < 0 || opt_level > tt_level_count()) opt_level = 0;
    touch = rs_option_int("touch", 0);
    memcpy(prog, SV.stars, sizeof prog);
    for (int i = 0; i < rs_option_int("stars", 0) && i < tt_level_count(); i++) prog[i] = 3;
    learn = ~SV.learnt & 15;
    int stay = rs_option_int("title", 0);
    if (stay) opt_bot = 0;
    tt_world_init(&W, 0);
    go(ST_TITLE);
    if (rs_option_int("ready", 0) && !stay) level_start(opt_level ? opt_level - 1 : next_level());
}

static void game_shutdown(void)
{
    if (!rs_option_int("dump", 0)) return;
    rs_log("state: st=%d level=%d phase=%d used=%d rung=%d gongs=%d stars=%d total=%d best=%d runs=%d ang=%d pow=%d pulling=%d tapped=%d t=%d "
           "pick=%d open=%d learn=%d touch=%d paused=%d lost=%d hash=%08x",
           st, W.level + 1, W.phase, W.used, W.rung, W.gongs, W.stars, total(), SV.best, runs_done, W.ang, W.pow, W.pulling, W.tapped, W.t,
           pick, open_levels(), learn, touch, paused, W.P.lost + tt_canvas_lost, state_hash);
}

/* ---- save states: the SDK saves the console; here are the game's objects (tools/state_audit.py checks them) ---- */
#define S(v) rs_state_var("main." #v, &(v), sizeof(v))
static void game_state(void)
{
    S(W); S(B); S(st); S(st_t); S(paused); S(runs_done); S(tries); S(prog); S(learn); S(slow_t); S(slowed); S(pick); S(pause_pick); S(new_best); S(touch); S(aim_ang); S(aim_pow);
    S(held); S(finger); S(finger_ang); S(finger_pow); S(finger_on); S(way_x); S(way_y); S(way_n); S(music); S(state_hash);
    S(opt_bot); S(opt_botlevel); S(opt_botruns); S(opt_level); S(opt_seed); S(opt_music); S(opt_sound);
    tt_draw_state();
    hu_state();
    ha_state();
}
#undef S

const rs_game *rs_game_main(void)
{
    static const rs_game g = {"Gibbon Gongs", "towertoss", "0.1.0", game_init, game_update, game_draw,
                              game_shutdown, gm_assets, game_state, tt_draw_state_loaded, 2,
                              RS_SCREEN_W_MAX,      /* widescreen: any width (docs/spec.md "Widescreen") */
                              1};                   /* touch_native: pull anywhere, menus included */
    return &g;
}
