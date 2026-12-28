/*
 * Tapir Trail: the game flow (title, map, level, its end, pause), input, sound, music, save RAM, options, save states, the bot.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/tapirtrail/LICENSE.
 *
 * Title (the only menu) -> the map of the world, which is itself a piece of land: the tapir walks from level to level, the way
 * behind it green -> a level -> its end (the calves, the time) -> the map again. No lives: a fall starts again at once from the
 * last sapling. Pad: Left / Right run, A (or X) jumps, B (or Y, L, R) uses the water, Start or Select pauses (then B: the map).
 * Touch: view.c; on the map a tap on a place goes there, a tap anywhere else begins the level.
 *
 * Options (--opt key=value on the desktop runners):
 *   level=N        the level the map stands at (1 ..), every level before it done;  ready=1  begin it at once;  check=N from its checkpoint N
 *   unlock=1       every level open;  bot=1  the bot plays the recorded routes (levels/routes.txt);  botruns=N  levels, then it stops
 *   power=N, carry=N  begin with that power (1, 2), that seed (1, 2) (tests);  touch=1  show the touch buttons (screenshots);  test=1  the feel test's level
 *   look=N, looky=N  the camera stands at that column, that row (tools/panorama.py)
 *   end=1          the ending
 *   dump=1         log the final state at exit;  music=0, sound=0
 */
#include "game.h"
#include "assets.h"
#include "house_audio.h"
#define HT_PIN_SLIDES 1          /* the panel slides in once and whole on an upright phone */
#include "house_tall.h"
#include "house_ui.h"
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ROUTE_MAX 8192

/* ---- the game's state (saved in states) ----------------------------------------------------------------------------------------- */
static level L;
static world W;
static view V;
static touchpad T;
static progress PG;                             /* what this run knows of the save RAM, and what it added */
static map_state M;
static int st, st_t, paused, lv, fade, fade_out, next_st, stop_t, idle, stuck, new_best, runs_done, music_cur, pad_was;
static uint8_t route[ROUTE_MAX];                /* the bot's: input, frames ... of this level */
static int route_n, route_i, route_f;
static int opt_look, opt_looky;
static int opt_bot, opt_botruns, opt_music, opt_sound, opt_unlock, opt_power, opt_carry, opt_check, opt_test, opt_touch;
static uint32_t state_hash = 2166136261u;
/* start-up scratch, the save's copy (state_audit.txt) */
static int16_t snd_buf[HA_RATE];
static char text_buf[1 << 17];

/* ---- save RAM (house convention: checked, versioned; never part of a state) ------------------------------------------------------------ */
typedef struct save_data {
    char magic[4];
    uint8_t version, pad[3];
    uint16_t score;                             /* offset 8 (where the arcade app looks for the best): levels * 10 + calves */
    uint8_t last, ended;
    uint32_t best[LEVELS];
    uint8_t calves[LEVELS], done[LEVELS];
    uint16_t sum;                               /* over all that stands before it */
    uint8_t in, in_check;                       /* the level under way (progress) ... */
    uint32_t in_t;
    uint16_t sum2;                              /* ... with its own sum: an older save, or a spoilt one, just has none */
} save_data;
static save_data SV;
static const char MAGIC[5] = "TAPR";
/* version 1: only the first world */
typedef struct save_v1 {
    char magic[4];
    uint8_t version, pad[3];
    uint16_t score;
    uint8_t last, ended;
    uint32_t best[WORLD_LEVELS];
    uint8_t calves[WORLD_LEVELS], done[WORLD_LEVELS];
    uint16_t sum;
    uint8_t in, in_check;
    uint32_t in_t;
    uint16_t sum2;
} save_v1;

static uint16_t bytes_sum(const void *s, size_t n)
{
    const uint8_t *p = s;
    uint16_t sum = 0x5153;
    for (size_t i = 0; i < n; i++) sum = (uint16_t)(sum * 31 + p[i]);
    return sum;
}
static uint16_t save_sum(const save_data *s) { return bytes_sum(s, offsetof(save_data, sum)); }
static uint16_t way_sum(int in, int check, uint32_t t, uint16_t sum) { return (uint16_t)(0x2d17 + in * 31 + check * 977 + (t & 0xffff) * 7 + (t >> 16) * 13 + sum); }
static uint16_t save_sum2(const save_data *s) { return way_sum(s->in, s->in_check, s->in_t, s->sum); }

/* a save of version 1: all of it is kept */
static void save_from_v1(void)
{
    save_v1 o;
    memcpy(&o, rs_sram(), sizeof o);
    if (memcmp(o.magic, MAGIC, 4) || o.version != 1 || o.sum != bytes_sum(&o, offsetof(save_v1, sum))) return;
    memcpy(SV.best, o.best, sizeof o.best);
    memcpy(SV.calves, o.calves, sizeof o.calves);
    memcpy(SV.done, o.done, sizeof o.done);
    SV.score = o.score;
    SV.last = o.last;
    if (o.done[WORLD_LEVELS - 1] && o.last == WORLD_LEVELS - 1) SV.last = WORLD_LEVELS;         /* the first world is done: on to the second */
    if (o.in && o.in <= WORLD_LEVELS && o.sum2 == way_sum(o.in, o.in_check, o.in_t, o.sum)) SV.in = o.in, SV.in_check = o.in_check, SV.in_t = o.in_t;
    SV.sum = save_sum(&SV);
    SV.sum2 = save_sum2(&SV);
}

static void save_load(void)
{
    memcpy(&SV, rs_sram(), sizeof SV);
    if (memcmp(SV.magic, MAGIC, 4) || SV.version != 2 || SV.sum != save_sum(&SV)) {
        memset(&SV, 0, sizeof SV);
        memcpy(SV.magic, MAGIC, 4);
        SV.version = 2;
        save_from_v1();
    }
    memset(&PG, 0, sizeof PG);
    if (SV.in && SV.in <= LEVELS && SV.sum2 == save_sum2(&SV)) PG.in = SV.in, PG.in_check = SV.in_check, PG.in_t = SV.in_t;
    PG.last = SV.last < LEVELS ? SV.last : 0;
    PG.ended = SV.ended;
    memcpy(PG.best, SV.best, sizeof PG.best);
    memcpy(PG.calves, SV.calves, sizeof PG.calves);
    memcpy(PG.done, SV.done, sizeof PG.done);
}

/* only ever adds: a state loaded from earlier takes nothing away */
static void save_store(void)
{
    int score = 0;
    SV.last = PG.last;
    SV.ended |= PG.ended;
    for (int i = 0; i < LEVELS; i++) {
        SV.done[i] |= PG.done[i] != 0;
        SV.calves[i] |= PG.calves[i];
        if (PG.best[i] && (!SV.best[i] || PG.best[i] < SV.best[i])) SV.best[i] = PG.best[i];
        score += SV.done[i] * 10;
        for (int c = 0; c < CALVES; c++) score += SV.calves[i] >> c & 1;
    }
    SV.score = (uint16_t)score;
    SV.sum = save_sum(&SV);
    SV.in = PG.in, SV.in_check = PG.in_check, SV.in_t = PG.in_t;
    SV.sum2 = save_sum2(&SV);
    memcpy(rs_sram(), &SV, sizeof SV);
    rs_sram_commit();
}

/* ---- the sounds: what is good rises and rings, what hurts falls and is dull ------------------------------------------------------------ */
/* a sound at half the rate: twice as many fit in the sound memory's guideline (each two samples' middle: no harsh edge) */
static void keep(ha_synth *s, int id, int ms)
{
    int n = ms * HA_RATE / 1000;
    if (n > s->len) n = s->len;
    for (int i = 0; i < n / 2; i++) s->buf[i] = (int16_t)((s->buf[2 * i] + s->buf[2 * i + 1]) / 2);
    rs_sample_pcm16(id, s->buf, n / 2, HA_RATE / 2, -1);
    memset(s->buf, 0, (size_t)s->len * sizeof *s->buf);
}

static void sound_init(void)
{
    ha_synth s;
    static const uint8_t unused[] = {HA_MEDAL, HA_GAMEOVER, HA_DING, HA_SELECT, HA_THUD};
    ha_init(SFX_HOUSE);
    for (size_t i = 0; i < sizeof unused; i++) rs_sample_pcm16(SFX_HOUSE + unused[i], snd_buf, 16, HA_RATE, -1);  /* the house's that this game never plays */
    ha_begin(&s, snd_buf, HA_RATE, 0x7a91u);
    ha_tone(&s, 0, 300, 620, 90, 50, 60);                                       /* jump: a soft hop */
    ha_tone(&s, ha_ms(20), 600, 1240, 60, 12, 30), keep(&s, SFX_JUMP, 110);
    ha_hiss(&s, 0, 50, 22, 3), ha_tone(&s, 0, 150, 95, 45, 26, 20), keep(&s, SFX_LAND, 60);
    ha_hiss(&s, 0, 95, 24, 1), keep(&s, SFX_SKID, 100);
    ha_tone(&s, 0, 240, 900, 70, 54, 40), ha_hiss(&s, 0, 40, 34, 1);            /* a husk pops: a crack, a chirp up */
    ha_tone(&s, ha_ms(60), 1046, 1568, 110, 36, 60), keep(&s, SFX_POP, 190);
    ha_tone(&s, 0, 420, 130, 260, 62, 160), ha_tone(&s, 0, 446, 138, 260, 40, 160);     /* hurt: a sour fall */
    ha_hiss(&s, 0, 90, 34, 2), keep(&s, SFX_HURT, 290);
    ha_tone(&s, 0, 700, 260, 220, 50, 120), ha_hiss(&s, 0, 120, 26, 1), keep(&s, SFX_LOSE, 250);
    ha_tone(&s, 0, 392, 370, 130, 52, 120), ha_tone(&s, ha_ms(130), 311, 290, 130, 52, 120);  /* down: three low steps */
    ha_tone(&s, ha_ms(260), 233, 150, 270, 56, 160), keep(&s, SFX_DEATH, 530);
    ha_tone(&s, 0, 1318, 1976, 60, 40, 40), ha_tone(&s, ha_ms(40), 2637, 2637, 90, 14, 50), keep(&s, SFX_DROP, 140);
    ha_tone(&s, 0, 784, 784, 90, 40, 70), ha_tone(&s, ha_ms(80), 988, 988, 90, 40, 70), ha_tone(&s, ha_ms(160), 1318, 1318, 170, 44, 90), keep(&s, SFX_HEAL, 330);
    static const uint16_t calf[5] = {784, 988, 1175, 1568, 1976};
    for (int i = 0; i < 5; i++) ha_tone(&s, ha_ms(i * 60), calf[i], calf[i], i == 4 ? 220 : 80, 42, i == 4 ? 130 : 60);
    keep(&s, SFX_CALF, 460);
    ha_tone(&s, 0, 660, 990, 80, 40, 60), ha_tone(&s, ha_ms(70), 1320, 1320, 100, 26, 60), keep(&s, SFX_SEED, 190);
    ha_hiss(&s, 0, 60, 26, 3), ha_tone(&s, ha_ms(30), 180, 1100, 360, 40, 260);         /* a plant shoots up */
    ha_tone(&s, ha_ms(60), 270, 1650, 320, 14, 260), keep(&s, SFX_PLANT, 400);
    ha_tone(&s, 0, 200, 980, 200, 58, 140), ha_tone(&s, 0, 400, 1960, 160, 16, 90), keep(&s, SFX_BOUNCE, 220);
    static const uint16_t chk[4] = {523, 659, 784, 1046};
    for (int i = 0; i < 4; i++) ha_tone(&s, ha_ms(i * 55), chk[i], chk[i], i == 3 ? 220 : 80, 40, i == 3 ? 130 : 60);
    keep(&s, SFX_CHECK, 385);
    for (int i = 0; i < 6; i++) ha_tone(&s, ha_ms(i * 45), 523 + i * 130, 560 + i * 140, 90, 40, 60);
    keep(&s, SFX_POWER, 340);
    ha_tone(&s, 0, 900, 420, 70, 40, 40), ha_hiss(&s, 0, 70, 26, 1), keep(&s, SFX_SHOT, 90);
    ha_hiss(&s, 0, 110, 34, 2), ha_tone(&s, 0, 500, 900, 50, 14, 30), keep(&s, SFX_SPLASH, 120);
    ha_hiss(&s, 0, 150, 30, 1), keep(&s, SFX_CRUMBLE, 155);
    ha_tone(&s, 0, 220, 480, 60, 46, 40), ha_hiss(&s, 0, 50, 20, 2), keep(&s, SFX_SPIT, 80);
    ha_tone(&s, 0, 1175, 1568, 120, 30, 70), keep(&s, SFX_THORN, 130);
    ha_tone(&s, 0, 170, 110, 60, 46, 30), keep(&s, SFX_BONK, 70);
    ha_hiss(&s, 0, 360, 60, 3), ha_tone(&s, 0, 130, 46, 370, 66, 220), keep(&s, SFX_CRASH, 370);
    ha_hiss(&s, 0, 300, 30, 4), ha_tone(&s, 0, 70, 110, 300, 44, 260), keep(&s, SFX_ROLL, 320);
    static const uint16_t goal[7] = {523, 659, 784, 1046, 1318, 1568, 2093};
    for (int i = 0; i < 7; i++) ha_tone(&s, ha_ms(i * 55), goal[i], goal[i], i == 6 ? 270 : 130, 34, i == 6 ? 150 : 90);
    keep(&s, SFX_GOAL, 600);
    ha_tone(&s, 0, 420, 520, 40, 26, 30), keep(&s, SFX_STEP, 50);
    ha_hiss(&s, 0, 420, 40, 2), ha_tone(&s, ha_ms(40), 160, 760, 380, 26, 260), keep(&s, SFX_SPRING, 380);      /* water breaks out */
    ha_tone(&s, 0, 1046, 1046, 420, 34, 260), ha_tone(&s, 0, 2514, 2514, 260, 16, 140), ha_tone(&s, 0, 1572, 1572, 340, 14, 200), keep(&s, SFX_BELL, 370);
    ha_tone(&s, 0, 1500, 520, 240, 30, 200), ha_hiss(&s, 0, 200, 12, 1), keep(&s, SFX_SWOOP, 250);
    ha_sound_on(opt_sound);
}

static void sfx(int id, int x, int pitch)
{
    static const uint8_t vol[SFX_COUNT] = {62, 44, 46, 88, 104, 92, 104, 58, 74, 88, 76, 80, 88, 80, 88, 62, 50, 56, 54, 50, 50, 108, 80, 84, 40, 78, 80, 60};
    int e = id == SFX_CALF || id == SFX_CHECK || id == SFX_GOAL || id == SFX_HEAL;
    ha_play_pitched(id, vol[id], x < 0 ? 0 : x > 319 ? 319 : x, pitch ? pitch : RS_PITCH_1, e);
}

enum { MU_MAP = 5, MU_CLEAR = 6, MU_ENDING = 17, MU_COUNT = 19 };
static void music(int track)
{
    static const char *const names[MU_COUNT] = {"meadow", "orchard", "burrow", "ridge", "boss", "map", "clear", "river", "grotto", "forest", "hollow",
        "snow", "icecave", "roots", "crown", "boss2", "drought", "ending", "chase"};
    if (!opt_music || track < 0 || track >= MU_COUNT) {
        if (music_cur >= 0) rs_music_stop();
        music_cur = -1;
        return;
    }
    if (track == music_cur && (rs_music_playing() || track == MU_CLEAR)) return;
    char name[32];
    snprintf(name, sizeof name, "music/%s.mod", names[track]);
    size_t n;
    const void *m = rs_asset(name, &n);
    if (m && !rs_music_play(m, n, track != MU_CLEAR)) rs_music_volume(HA_MUSIC_VOL);
    music_cur = track;
}

/* ---- the levels ------------------------------------------------------------------------------------------------------------------------------- */
static const char *text(const char *name)
{
    size_t n;
    const char *p = rs_asset(name, &n);
    if (!p) return NULL;
    if (n >= sizeof text_buf) n = sizeof text_buf - 1;
    memcpy(text_buf, p, n);
    text_buf[n] = 0;
    return text_buf;
}

static void level_open(const char *name)
{
    char err[160], file[40];
    snprintf(file, sizeof file, "levels/%s.txt", name);
    const char *s = text(file);
    if (!s) rs_log("no %s", file);
    else if (level_parse(s, &L, err, sizeof err)) rs_log("%s: %s", file, err);
}

static void route_open(const char *name)
{
    const char *s = text("levels/routes.txt");
    size_t k = strlen(name);
    route_n = route_i = route_f = 0;
    while (s && *s) {
        if (!strncmp(s, name, k) && s[k] == ' ') {
            for (s += k + 1; *s >= 'a' && *s < 'a' + 16 && route_n + 2 <= ROUTE_MAX; ) {
                route[route_n++] = (uint8_t)(*s++ - 'a');
                route[route_n++] = (uint8_t)strtol(s, (char **)&s, 10);
            }
            return;
        }
        s = strchr(s, '\n');
        if (s) s++;
    }
}

static int bot_input(void)
{
    while (route_i < route_n && route_f >= route[route_i + 1]) route_i += 2, route_f = 0;
    if (route_i >= route_n) return 0;
    route_f++;
    return route[route_i];
}

#define TITLE_Y (11 * CELL - (ht_narrow() ? 56 : 6))      /* the ground of the title: under its words */

/* ---- the flow --------------------------------------------------------------------------------------------------------------------------------------- */
static void go(int s) { st = s, st_t = 0; }
static void fade_to(int s) { if (!fade_out) fade_out = 1, next_st = s; }

static void enter_title(void)
{
    level_open("title");
    world_start(&W, &L, 0);
    draw_level(&L, &W, 0);
    view_at(&V, &L, (int)(W.h.x >> 8) + 60, TITLE_Y, 1, 0);
    music(MU_MAP);
    go(ST_TITLE);
}

static int opened_now(void)
{
    int n = 0;
    while (n < LEVELS - 1 && (PG.done[n] || opt_unlock)) n++;
    return n;
}

static void map_green(int to_x) { for (int cx = 0; cx <= to_x >> 4; cx++) for (int cy = 0; cy < L.h; cy++) draw_green(&L, cx, cy); }

static void enter_map(int came_from)            /* came_from: a level just done for the first time, or -1 */
{
    char name[16];
    int o = opened_now();
    if (came_from >= 0 && came_from % WORLD_LEVELS == WORLD_LEVELS - 1 && came_from < LEVELS - 1) PG.last = (uint8_t)(came_from + 1), came_from = -1;    /* a boss: on, to the next world */
    int now = came_from >= 0 ? came_from : PG.last <= o ? PG.last : o, wd = now / WORLD_LEVELS, base = wd * WORLD_LEVELS;
    M.world = (uint8_t)wd;
    M.more = wd < WORLDS - 1 && o >= base + WORLD_LEVELS;
    if (wd) snprintf(name, sizeof name, "map%d", wd + 1);
    level_open(wd ? name : "map");
    world_start(&W, &L, 0);
    draw_level(&L, &W, 0);
    o = o - base > WORLD_LEVELS - 1 ? WORLD_LEVELS - 1 : o - base;
    M.opened = (uint8_t)(came_from >= 0 && o > came_from - base ? came_from - base : o);
    M.at = M.to = (uint8_t)(now - base);
    M.x = L.check[M.at].x * SUB, M.y = L.check[M.at].y * SUB;
    M.spread = 0;
    PG.last = (uint8_t)now;
    map_green(L.check[M.opened].x + 8);
    view_at(&V, &L, L.check[M.at].x, L.check[M.at].y, 1, 0);
    music(MU_MAP);
    go(ST_MAP);
}

/* the end: rain, the whole land green, the tapir home with every calf it found */
static int calves_all(void)
{
    int n = 0;
    for (int i = 0; i < LEVELS; i++) for (int c = 0; c < CALVES; c++) n += PG.calves[i] >> c & 1;
    return n;
}
static void enter_end(void)
{
    level_open("end");
    world_start(&W, &L, 0);
    draw_level(&L, &W, 0);
    view_at(&V, &L, (int)(W.h.x >> 8) + 40, TITLE_Y, 1, 0);
    music(MU_ENDING);
    go(ST_END);
}
static void end_step(void)
{
    int x = (int)(W.h.x >> 8) + HERO_W / 2;
    world_step(&W, &L, x < L.goal.x - 40 && W.h.vx < 300 ? IN_RIGHT : 0);
    W.goal_t = 0;
    draw_step(&L, &W, ST_END);
    view_at(&V, &L, x + (x > L.goal.x - 200 ? (L.goal.x - 40 - x) / 4 : 40), TITLE_Y, 0, 0);
}

static void enter_level(int n)
{
    char name[16];
    lv = n;
    if (opt_test) snprintf(name, sizeof name, "test");
    else snprintf(name, sizeof name, "%d-%d", n / WORLD_LEVELS + 1, n % WORLD_LEVELS + 1);
    level_open(name);
    world_start(&W, &L, opt_bot ? 0 : PG.calves[n]);
    int from = opt_check;
    if (!from && !opt_test && !opt_bot && PG.in == n + 1) from = PG.in_check, W.t = (int32_t)PG.in_t;       /* the app was closed on the way: on from that sapling */
    if (from && from <= L.nchecks) {
        W.check = (uint8_t)from;
        W.check_seen = (uint8_t)((1 << from) - 1);
        W.h.dead_t = DIE_T;
        world_step(&W, &L, 0);
    }
    W.h.power = (uint8_t)opt_power, W.h.seed = (uint8_t)opt_carry;
    W.h.held = 0xff;                            /* what is held as it begins is no new press */
    draw_level(&L, &W, 0);
    view_start(&V, &L, &W);
    if (opt_bot) route_open(name), W.h.held = 0;
    paused = stop_t = idle = stuck = 0;
    PG.last = (uint8_t)n;
    music(L.music);
    go(ST_PLAY);
    rs_log("level %s starts at frame %u", name, rs_frame_count());
}

static void level_done(void)
{
    new_best = !PG.best[lv] || (uint32_t)W.t < PG.best[lv];
    if (!opt_test) {
        PG.calves[lv] |= W.calf_got;
        if (new_best) PG.best[lv] = (uint32_t)W.t;
        PG.last = (uint8_t)(lv < LEVELS - 1 ? lv + 1 : lv);     /* come back tomorrow: the next level */
        if (lv == LEVELS - 1) PG.ended = 1;
        PG.in = PG.in_check = 0, PG.in_t = 0;
        if (!PG.done[lv]) PG.done[lv] = 2;      /* 2: done, its way not yet shown on the map */
        save_store();
    }
    runs_done++;
    rs_log("level %d done at frame %u: %d frames, %d drops, calves %d, %d falls", lv + 1, rs_frame_count(), W.t, W.drops, W.calf_got, W.deaths);
    go(ST_CLEAR);
}

/* ---- input --------------------------------------------------------------------------------------------------------------------------------------------- */
static int pad_input(void)
{
    uint16_t p = rs_pad(0);
    int in = 0;
    if (p & RS_BTN_LEFT) in |= IN_LEFT;
    if (p & RS_BTN_RIGHT) in |= IN_RIGHT;
    if (p & RS_BTN_DOWN) in |= IN_DOWN;
    if (p & (RS_BTN_A | RS_BTN_X)) in |= IN_JUMP;
    if (p & (RS_BTN_B | RS_BTN_Y | RS_BTN_L | RS_BTN_R)) in |= IN_ACT;
    if (p && !opt_touch) T.seen = 0;            /* a pad in hand: no buttons on the screen */
    return in;
}

/* what the world's step told: sounds, a shake, a moment's stop */
static void hear(void)
{
    for (int i = 0; i < W.nev; i++) {
        int a = W.ev[i].arg, x = W.ev[i].x - (int)(V.x >> 8);
        switch (W.ev[i].kind) {
        case EV_JUMP: sfx(SFX_JUMP, x, 0); break;
        case EV_LAND: if (a) sfx(SFX_LAND, x, 0); break;
        case EV_SKID: sfx(SFX_SKID, x, 0); break;
        case EV_POP: sfx(SFX_POP, x, RS_PITCH_1 + (a > 1 ? (a - 1) * 380 : 0)); stop_t = 3; break;
        case EV_HURT: if (a) sfx(SFX_HURT, x, 0); hu_shake(3, 12); stop_t = 7; break;
        case EV_LOSE_POWER: sfx(SFX_LOSE, x, 0); hu_shake(2, 10); stop_t = 5; break;
        case EV_DEATH: sfx(SFX_DEATH, x, 0); hu_shake(4, 14); stop_t = a ? 0 : 8; break;
        case EV_DROP: sfx(SFX_DROP, x, RS_PITCH_1 + (W.drops & 3) * 240); break;
        case EV_GOURD: sfx(SFX_DROP, x, RS_PITCH_1 * 5 / 4), sfx(SFX_POP, x, RS_PITCH_1 * 3 / 2); break;
        case EV_HEAL: sfx(SFX_HEAL, x, 0); break;
        case EV_CALF:
            sfx(SFX_CALF, x, 0);
            if (!opt_test) PG.calves[lv] |= W.calf_got, save_store();       /* found is found, whatever comes after */
            break;
        case EV_SEED: sfx(SFX_SEED, x, 0); break;
        case EV_PLANT: sfx(SFX_PLANT, x, a == SEED_BLOOM ? RS_PITCH_1 * 3 / 2 : 0); break;
        case EV_BOUNCE: sfx(SFX_BOUNCE, x, 0); break;
        case EV_CHECK:
            sfx(SFX_CHECK, x, 0);
            if (!opt_test) PG.in = (uint8_t)(lv + 1), PG.in_check = W.check, PG.in_t = (uint32_t)W.t, save_store();      /* phones close games: kept at once */
            break;
        case EV_POWER: sfx(SFX_POWER, x, 0); break;
        case EV_SHOT: sfx(SFX_SHOT, x, 0); break;
        case EV_SPLASH: sfx(SFX_SPLASH, x, 0); break;
        case EV_CRUMBLE: sfx(SFX_CRUMBLE, x, 0); break;
        case EV_SPIT: if (x > -40 && x < rs_screen_width() + 40) sfx(SFX_SPIT, x, 0); break;
        case EV_THORN_BLOOM: sfx(SFX_THORN, x, RS_PITCH_1 + i * 200); break;
        case EV_BONK: sfx(SFX_BONK, x, 0); break;
        case EV_BOSS_WAKE: sfx(SFX_ROLL, x, 0); hu_shake(2, 16); break;
        case EV_BOSS_ROLL: sfx(SFX_ROLL, x, RS_PITCH_1 * 5 / 4); break;
        case EV_BOSS_TURN: sfx(SFX_LAND, x, RS_PITCH_1 / 2), sfx(SFX_BONK, x, RS_PITCH_1 / 2); hu_shake(3, 8); break;
        case EV_BOSS_CRASH: sfx(SFX_CRASH, x, 0); hu_shake(4, 16); break;
        case EV_BOSS_HIT: sfx(SFX_POP, x, RS_PITCH_1 / 2), sfx(SFX_CHECK, x, 0); hu_shake(4, 14); stop_t = 9; break;
        case EV_BOSS_OVER: music(-1); break;
        case EV_SPRING: sfx(SFX_SPRING, x, a ? 0 : RS_PITCH_1 * 2 / 3); break;
        case EV_DIVE: sfx(SFX_SPLASH, x, a ? RS_PITCH_1 * 3 / 5 : RS_PITCH_1 * 4 / 5); break;
        case EV_LEAP: sfx(SFX_SPLASH, x, RS_PITCH_1 * 5 / 4), sfx(SFX_JUMP, x, 0); break;
        case EV_BELL: sfx(SFX_BELL, x, a ? RS_PITCH_1 * 2 / 3 : 0); break;
        case EV_MELT: sfx(SFX_CRUMBLE, x, RS_PITCH_1 * 7 / 4); break;
        case EV_SHARD: if (x > -20 && x < rs_screen_width() + 20) sfx(SFX_THORN, x, RS_PITCH_1 * 3 / 2), sfx(SFX_CRUMBLE, x, RS_PITCH_1 * 2); break;
        case EV_SLIDE: sfx(SFX_SKID, x, RS_PITCH_1 * 2 / 3); break;
        case EV_SWOOP: if (x > -40 && x < rs_screen_width() + 40) sfx(SFX_SWOOP, x, a == 1 ? RS_PITCH_1 * 3 / 2 : a ? RS_PITCH_1 * 2 / 3 : 0); break;
        case EV_DUST: sfx(SFX_ROLL, x, RS_PITCH_1 * 2 / 3); hu_shake(2, 40); break;
        case EV_GOAL: sfx(SFX_GOAL, x, 0); music(MU_CLEAR); break;
        default: break;
        }
    }
}

/* the title's tapir runs by itself */
static void title_step(void)
{
    const hero *h = &W.h;
    int x = (int)(h->x >> 8), y = (int)(h->y >> 8), in = IN_RIGHT, up = 0;
    if (h->ground && (world_solid(&W, &L, x + HERO_W + 14, y, 2, HERO_H) || !world_solid(&W, &L, x + HERO_W + 4, y + HERO_H + 2, 2, 8))) up = 1;
    if (up || (h->vy < 0 && !h->ground)) in |= IN_JUMP;
    world_step(&W, &L, in);
    draw_step(&L, &W, ST_PLAY);
    view_at(&V, &L, x + 60, TITLE_Y, 1, 0);
    if (x > (L.w - 24) * CELL) fade_to(ST_TITLE);
}

static void map_step(uint16_t pressed)
{
    int tx, ty, start = (pressed & (RS_BTN_A | RS_BTN_X | RS_BTN_START)) != 0;
    int spreading = 0;
    int base = M.world * WORLD_LEVELS, over = 0;                /* over: past the world's first or last place */
    if (M.opened < WORLD_LEVELS - 1 && PG.done[base + M.opened] && !opt_unlock) {        /* the way to the next level wakes */
        int x0 = L.check[M.opened].x >> 4, x1 = L.check[M.opened + 1].x >> 4;
        spreading = 1;
        if (st_t > 20 && st_t % 5 == 0) {
            M.spread++;
            for (int cy = 0; cy < L.h; cy++) draw_green(&L, x0 + M.spread, cy);
            sfx(SFX_STEP, L.check[M.opened].x + M.spread * 16 - (int)(V.x >> 8), RS_PITCH_1 + M.spread * 300);
            if (x0 + M.spread >= x1) M.spread = 0, M.opened++, M.to = M.opened, sfx(SFX_CHECK, 160, 0);    /* and the tapir goes there */
        }
    }
    if (!spreading) {
        int d = rs_pad(0) & RS_BTN_RIGHT ? 1 : rs_pad(0) & RS_BTN_LEFT ? -1 : 0;
        if (d && M.at == M.to && M.x == L.check[M.at].x * SUB && M.at + d >= 0 && M.at + d <= M.opened) M.to = (uint8_t)(M.at + d);
        else if (rs_pad_pressed(0) & (RS_BTN_LEFT | RS_BTN_RIGHT) && M.at == M.to) over = d;
        if (rs_touch_tap(&tx, &ty)) {
            int near_ = -1, best = 40;                          /* the nearest place: its tree stands left of where the tapir does */
            for (int i = 0; i < L.nchecks; i++) {
                int x = L.check[i].x - (int)(V.x >> 8) - tx, a = abs(x), b = i < WORLD_LEVELS - 1 ? abs(x - 26) : a;
                if (b < a) a = b;
                if (a < best) best = a, near_ = i;
            }
            if (ty < L.check[M.at].y - (int)(V.y >> 8) - 90) near_ = -1;      /* above the trees: the card */
            T.seen = 1;
            (void)ty;
            if (near_ > M.opened) ha_play(HA_PAUSE);            /* not open yet */
            else if (near_ >= 0 && near_ != M.at) M.to = (uint8_t)near_;
            else if (tx > view_x1() - 34 && M.more) over = 1;
            else if (tx < view_x0() + 34 && M.world && ty > 40) over = -1;
            else if (tx > view_x1() - 34 || tx < view_x0() + 34) near_ = -1;
            else if (M.at == M.to) start = 1;
        }
    }
    int32_t goal = L.check[M.to].x * SUB, d = goal - M.x;
    if (d) {
        M.x += d > 2 * SUB ? 2 * SUB : d < -2 * SUB ? -2 * SUB : d;
        if (st_t % 14 == 0) sfx(SFX_STEP, (int)((M.x - V.x) >> 8), 0);
        for (int i = 0; i < L.nchecks; i++) if (abs((int)(L.check[i].x * SUB - M.x)) < 24 * SUB) M.at = (uint8_t)i;
    } else {
        M.at = M.to;
    }
    int cx = (int)(M.x >> 12), cy = 0;
    while (cy < L.h && world_cell(&L, cx, cy) != C_GROUND) cy++;
    int32_t dy = cy * CELL * SUB - M.y;
    M.y += dy > 4 * SUB ? 4 * SUB : dy < -4 * SUB ? -4 * SUB : dy;
    view_at(&V, &L, (int)(M.x >> 8), L.check[0].y, 0, 0);
    draw_step(&L, &W, ST_MAP);
    if (over && !fade_out && ((over > 0 && M.at == WORLD_LEVELS - 1 && M.more) || (over < 0 && !M.at && M.world) || rs_touch_tap(NULL, NULL))) {    /* to the world beside this one */
        PG.last = (uint8_t)(over > 0 ? base + WORLD_LEVELS : base - 1);
        ha_play(HA_CONFIRM);
        fade_to(ST_MAP);
        return;
    }
    if (pressed & (RS_BTN_B | RS_BTN_SELECT) && !fade_out) {    /* back to the title */
        ha_play(HA_PAUSE);
        fade_to(ST_TITLE);
        return;
    }
    if ((start || (opt_bot && st_t > 40)) && !d && !spreading) {
        PG.last = (uint8_t)(base + M.at);
        ha_play(HA_CONFIRM);
        fade_to(ST_PLAY);
    }
}

static void play_step(uint16_t pressed)
{
    if (paused) {
        int tx, ty, tap = rs_touch_tap(&tx, &ty);
        if (pressed & RS_BTN_B || (tap && tx < rs_screen_width() / 2 && ty > 128 && ty < 176)) {
            paused = 0;
            ha_play(HA_PAUSE);
            fade_to(ST_MAP);
        } else if (pressed & (RS_BTN_A | RS_BTN_START | RS_BTN_SELECT) || tap) {
            paused = 0;
            ha_play(HA_PAUSE);
            pad_was = 0xff;                     /* the press that ends the pause is no jump */
        }
        return;
    }
    if (pressed & (RS_BTN_START | RS_BTN_SELECT) && !W.goal_t && !fade_out) {
        paused = 1;
        ha_play(HA_PAUSE);
        return;
    }
    int in = pad_input() | touch_step(&T, W.h.power == POW_WATER);
    pad_was &= in;
    in &= ~pad_was;                             /* held since before: not until it is let go */
    hu_shake_step();
    if (stop_t > 0) { stop_t--; return; }
    if (opt_bot) in = bot_input();
    int was = W.h.dead_t;
    idle = in || !W.h.ground ? 0 : idle + 1;
    world_step(&W, &L, in);
    stuck = (in & (IN_LEFT | IN_RIGHT)) && !W.h.vx && W.h.ground ? stuck + 1 : W.h.ground && W.h.vx ? 0 : stuck;
    hear();
    draw_step(&L, &W, ST_PLAY);
    if (was && !W.h.dead_t) view_start(&V, &L, &W), fade = FADE_T, idle = stuck = 0;     /* (the hints begin anew, too) */
    view_step(&V, &L, &W);
    if (opt_look) V.x = (int32_t)(opt_look * CELL - view_x0()) * SUB, V.y = (int32_t)opt_looky * CELL * SUB;
    if (W.h.dead_t > DIE_T - FADE_T) fade = W.h.dead_t - (DIE_T - FADE_T);

    if (W.done) level_done();
}

static void game_update(void)
{
    uint16_t pressed = rs_pad_pressed(0);
    st_t++;
    if (fade_out) {
        if (++fade > FADE_T) {
            fade = FADE_T, fade_out = 0;
            if (next_st == ST_TITLE) enter_title();
            else if (next_st == ST_MAP) {
                if (st == ST_PLAY && PG.in == lv + 1) PG.in_t = (uint32_t)W.t, save_store();        /* the clock does not turn back */
                int fresh = -1;
                for (int i = 0; i < LEVELS; i++) if (PG.done[i] & 2) PG.done[i] = 1, fresh = i;
                if (fresh == LEVELS - 1 || (st == ST_CLEAR && lv == LEVELS - 1)) enter_end();      /* after every victory: a phone may have closed the game before the first ending */
                else enter_map(fresh);
            } else if (next_st == ST_END) {
                enter_end();
            } else {
                enter_level(PG.last);
            }
        }
    } else if (fade > 0 && !W.h.dead_t) {
        fade--;
    }
    if (st == ST_TITLE) {
        int e = hu_title_update();
        title_step();
        if (!fade_out && (e & HU_TITLE_START || rs_touch_tap(NULL, NULL) || (opt_bot && st_t > 30))) {
            if (rs_touch_count() || rs_touch_tap(NULL, NULL)) T.seen = 1;
            ha_play(HA_CONFIRM);
            fade_to(ST_MAP);
        }
    } else if (st == ST_MAP) {
        map_step(pressed);
    } else if (st == ST_END) {
        end_step();
        /* thumbs still busy from the fight skip nothing: only Start does, until it is home */
        if (st_t > 240 && !fade_out && (pressed & RS_BTN_START || (st_t > 1900 && (pressed & (RS_BTN_A | RS_BTN_B | RS_BTN_X) || rs_touch_tap(NULL, NULL))))) {
            ha_play(HA_CONFIRM);
            fade_to(ST_TITLE);
        }
    } else if (st == ST_PLAY) {
        play_step(pressed);
    } else {
        world_step(&W, &L, 0);
        draw_step(&L, &W, ST_CLEAR);
        if (st_t == 1) ha_play(HA_SWISH);
        for (int i = 0, n = 0; i < CALVES; i++)
            if (L.calf_set[i] && ++n && W.calf_got >> i & 1 && st_t == 15 + (n - 1) * 10) sfx(SFX_CALF, 160, RS_PITCH_1 + n * 300);
        if (st_t > CLEAR_LOCK && !fade_out && !(opt_botruns && runs_done >= opt_botruns) &&
            (pressed & (RS_BTN_A | RS_BTN_B | RS_BTN_X | RS_BTN_START) || rs_touch_tap(NULL, NULL) || (opt_bot && st_t > 90))) {
            ha_play(HA_CONFIRM);
            fade_to(opt_test ? ST_PLAY : ST_MAP);
        }
    }
    state_hash = (state_hash ^ world_hash(&W)) * 16777619u;
}

static void game_draw(void)
{
    scene s = {st, st_t, paused, lv, fade, new_best, idle, stuck, stop_t, &T, &PG, &M, st == ST_END ? calves_all() : 0};
    draw_frame(&L, &W, &V, &s);
}

static void game_init(void)
{
    rs_screen_zoom(TALL_LINES);
    rs_screen_origin_v(0);
    opt_bot = rs_option_int("bot", 0);
    opt_botruns = rs_option_int("botruns", 0);
    opt_music = rs_option_int("music", 1);
    opt_sound = rs_option_int("sound", 1);
    opt_unlock = rs_option_int("unlock", 0);
    opt_power = rs_option_int("power", 0);
    opt_carry = rs_option_int("carry", 0);
    opt_check = rs_option_int("check", 0);
    opt_test = rs_option_int("test", 0);
    opt_touch = rs_option_int("touch", 0);
    opt_look = rs_option_int("look", 0);
    opt_looky = rs_option_int("looky", 0);
    T.seen = (uint8_t)opt_touch;
    music_cur = -1;
    save_load();
    int n = rs_option_int("level", 0);
    if (n > 0 && n <= LEVELS) {
        PG.last = (uint8_t)(n - 1);
        for (int i = 0; i < n - 1; i++) PG.done[i] = 1;
    }
    hu_title_cfg tc = {0, 1, "RUN", NULL, 0};
    draw_init();
    hu_title_setup(&tc);
    sound_init();
    if (rs_option_int("end", 0)) enter_end();
    else if (rs_option_int("ready", 0)) enter_level(PG.last);
    else if (rs_option_int("map", 0)) enter_map(-1);
    else enter_title();
}

static void game_shutdown(void)
{
    if (!rs_option_int("dump", 0)) return;
    char done[LEVELS + 1] = "";
    for (int i = 0; i < LEVELS; i++) done[i] = PG.done[i] ? '1' : '0';
    rs_log("state: st=%d level=%d x=%d y=%d t=%d petals=%d power=%d seed=%d drops=%d calves=%d deaths=%d goal=%d runs=%d paused=%d touch=%d "
           "done=%s boss=%d world=%d hash=%08x",
           st, lv + 1, (int)(W.h.x >> 8), (int)(W.h.y >> 8), W.t, W.h.petals, W.h.power, W.h.seed, W.drops, W.calf_got, W.deaths, W.goal_t, runs_done,
           paused, T.seen, done, W.b.hp, M.world + 1, state_hash);
}

/* ---- save states: the SDK saves the console; here are the game's objects (tools/state_audit.py checks them) ------------------------------------------------ */
#define S(v) rs_state_var("main." #v, &(v), sizeof(v))
static void game_state(void)
{
    S(L); S(W); S(V); S(T); S(PG); S(M); S(st); S(st_t); S(paused); S(lv); S(fade); S(fade_out); S(next_st); S(stop_t); S(idle); S(stuck);
    S(new_best); S(runs_done); S(music_cur); S(pad_was); S(route); S(route_n); S(route_i); S(route_f); S(state_hash);
    S(opt_bot); S(opt_botruns); S(opt_music); S(opt_sound); S(opt_unlock); S(opt_power); S(opt_carry); S(opt_check); S(opt_test); S(opt_touch); S(opt_look); S(opt_looky);
    draw_state();
    hu_state();
    ha_state();
}
#undef S

static void state_loaded(void)
{
    if (!draw_state_loaded()) return;           /* another screen's: the camera finds the tapir again */
    if (st == ST_PLAY || st == ST_CLEAR) view_start(&V, &L, &W);
    else if (st == ST_END) view_at(&V, &L, (int)(W.h.x >> 8) + 40, TITLE_Y, 1, 0);
    else if (st == ST_MAP) view_at(&V, &L, (int)(M.x >> 8), L.check[0].y, 1, 0);
    else view_at(&V, &L, (int)(W.h.x >> 8) + 60, TITLE_Y, 1, 0);
}

const rs_game *rs_game_main(void)
{
    static const rs_game g = {"Tapir Trail", "tapirtrail", "0.1.0", game_init, game_update, game_draw,
                              game_shutdown, tt_assets, game_state, state_loaded, 1,
                              RS_SCREEN_W_MAX,      /* widescreen: any width (docs/spec.md "Widescreen") */
                              1};                   /* touch_native: the thumbs, menus included */
    return &g;
}
