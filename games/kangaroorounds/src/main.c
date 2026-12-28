/*
 * Kangaroo Rounds: the game flow (the title with the rival to meet and player 2 joining, play, game over, pause), input,
 * sound, save RAM, options, save states and the test hooks.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/kangaroorounds/LICENSE.
 *
 * The house flow (docs/art-direction.md, "Title and players"): the title is the only menu. Pad 2 joins with A (B leaves);
 * P1 starts at once with A (or an extra START INPUT); one press on the game-over panel (hu_over_back) goes BACK TO THE
 * TITLE, with the same players. Alone, Left and Right on the title choose the rival, up to the first one not beaten yet:
 * the ladder is remembered.
 *
 * Touch (rs_game.touch_native, docs/spec.md "Touch"; DESIGN.md "Controls"): a tap on the title starts (beside the rival's
 * name: another rival; on the second place: a friend plays on the same phone), a tap on the game-over panel goes back. In a
 * bout the left half of the screen hops, the right half boops, wherever the thumb is; two friends have a half each, boop
 * above and hop below.
 *
 * Options (--opt key=value on the desktop runners):
 *   bot=N          the bot plays players 1..N (bot.c); botlevel=0..3; botruns=N runs; botstop=S: it stands still from S on
 *   seed=N         a fixed run (default: from the frame of the first press)
 *   players=2      start with two players joined;  ready=1  skip the title;  touch=1  the touch buttons
 *   rung=N         a run starts at rival N (from 0; 8: the lap of honour);  couch=1  player 2 plays on this phone
 *   teach=0|1      without or with the first lesson, whatever the save says
 *   title=1        stay on the title whatever bot and ready say (the launcher's card)
 *   dump=1         log the final state at exit (tests); music=0, sound=0
 */
#include "game.h"
#include "assets.h"
#include "house_ui.h"
#include "house_audio.h"
#include <stdio.h>
#include <string.h>

/* A boops, B and the pad's arrows hop; Select (or Start in a run) pauses */
#define BOOP_BUTTONS  (RS_BTN_A | RS_BTN_X | RS_BTN_R)
#define HOP_BUTTONS   (RS_BTN_B | RS_BTN_Y | RS_BTN_L | RS_BTN_LEFT | RS_BTN_RIGHT | RS_BTN_UP | RS_BTN_DOWN)
#define START_INPUTS  (RS_BTN_A | RS_BTN_B | RS_BTN_X | RS_BTN_Y | RS_BTN_START)

static int opt_bot, opt_botlevel, opt_botstop, opt_botruns, opt_rung, opt_teach, opt_seed_fixed, opt_music, opt_sound;
static uint32_t opt_seed;
static world W;
static int st, st_t, paused, new_best, runs_done;
static int run_best;                          /* the record when the run started (a replay never sees a newer one) */
static int rung, reached;                     /* the title's rival, the last one it offers */
static int known;                             /* the rivals' moves that need no sign any more (world.known) */
static int touch, couch;                      /* player 1 last used a finger, not a pad; player 2 plays on this phone */
static int press_t[4];                        /* the drawn buttons: frames they still look pressed */
static view V;                                /* what draw.c shows; its buttons */
static int music;                             /* the tune playing: 0 none, 1 the calm one, 2 the hurried one */
static uint32_t state_hash = 2166136261u;
static int16_t snd_buf[HA_RATE / 2];          /* start-up scratch (state_audit.txt) */

/* ---- save RAM: the best score, the ladder (house convention: checked, versioned, committed at each game over) -------------- */
typedef struct save_data {
    char magic[4];
    uint8_t version, pad[3];
    uint16_t best, defence;                   /* defence: rivals beaten in the longest lap of honour */
    uint32_t runs;
    uint16_t medals[4];
    uint16_t reached;                         /* the first rival not beaten yet (RIVALS: all beaten) */
    uint16_t known;
    uint16_t sum;
} save_data;
#define SAVE_VERSION 2
static save_data SV;
static const char MAGIC[5] = "KROO";      /* 4 letters of the game (tools/new_game.py) */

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
    if (SV.version == 1) {                      /* three hearts, another score: the bests do not compare, the ladder stays */
        SV.best = SV.defence = 0;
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
    ha_tone(&s, 0, 300, 560, 70, 62, 40);               /* a jab: a round, rubbery boop */
    ha_tone(&s, ha_ms(4), 900, 1300, 40, 20, 20);
    ha_store(&s, SFX_BOOP, 85);
    ha_hiss(&s, 0, 60, 40, 1);                          /* two feet: a drum with a spring in it */
    ha_tone(&s, 0, 240, 80, 160, 74, 60);
    ha_tone(&s, ha_ms(45), 320, 900, 110, 26, 50);
    ha_store(&s, SFX_KICK, 160);
    ha_tone(&s, 0, 170, 130, 70, 52, 30);               /* on two gloves: a pillow */
    ha_hiss(&s, 0, 50, 26, 3);
    ha_store(&s, SFX_BLOCK, 75);
    ha_tone(&s, 0, 240, 560, 76, 32, 50);               /* a hop */
    ha_store(&s, SFX_HOP, 80);
    for (int k = 0; k < 2; k++)                         /* a glove drawn back: a creak up */
        ha_tone(&s, ha_ms(k * 55), 480 + k * 160, 600 + k * 180, 50, 30, 30);
    ha_store(&s, SFX_TELL_UP, 105);
    for (int k = 0; k < 3; k++)                         /* arms like a windmill: whup whup whup */
        ha_tone(&s, ha_ms(k * 62), 210 + k * 26, 320 + k * 30, 46, 34, 30);
    ha_store(&s, SFX_TELL_BIG, 205);
    ha_tone(&s, 0, 140, 420, 145, 44, 0);               /* a tail that rises */
    ha_tone(&s, 0, 282, 846, 145, 14, 0);
    ha_store(&s, SFX_TELL_SWEEP, 150);
    ha_tone(&s, 0, 420, 110, 120, 60, 60);              /* down on one's tail */
    ha_tone(&s, ha_ms(90), 130, 240, 72, 40, 45);
    ha_hiss(&s, 0, 40, 30, 2);
    ha_store(&s, SFX_HURT, 165);
    for (int k = 0; k < 3; k++)                         /* a laugh: ha ha ha */
        ha_tone(&s, ha_ms(k * 66), 520 - k * 26, 400 - k * 20, 48, 34, 30);
    ha_store(&s, SFX_LAUGH, 200);
    for (int k = 0; k < 8; k++)                         /* the audience: many paws clapping */
        ha_hiss(&s, ha_ms(6 + k * 17 + (k * 7) % 11), 26, 20 + (k * 5) % 14, 1);
    ha_store(&s, SFX_CLAP, 150);
    ha_hiss(&s, 0, 100, 26, 3);                         /* a snore: in ... and a whistle out */
    ha_tone(&s, 0, 82, 96, 100, 40, 0);
    ha_tone(&s, ha_ms(108), 900, 620, 88, 16, 0);
    ha_store(&s, SFX_NAP, 200);
    ha_init(SFX_HOUSE);                                 /* HA_CONFIRM, HA_PAUSE, HA_MEDAL, HA_GAMEOVER... */
    ha_sound_on(opt_sound);
}

static void sfx_at(int id, int x)
{
    static const uint8_t vol[SFX_COUNT] = {HA_VOL_ACTION, HA_VOL_CRASH, 74, 46, 62, 60, 66, HA_VOL_CRASH, 64, 50, 60};
    ha_play_slot(id, vol[id], x, 0);
}

/* the tune: the relaxed one; the hurried one (the same melody, faster, with drums) when the rival is one blow from the
 * bout, for the champion and the lap of honour */
static void music_update(void)
{
    int want = 1;
    if (st == ST_PLAY) {
        int last = W.players == 2 ? W.h[0].rounds + W.h[1].rounds >= 2 * VS_ROUNDS - 2 : W.h[1].pts + rivals[W.who].blow >= GOAL || W.rung >= RIVALS - 1;
        want = last && W.phase != PH_WON ? 2 : 1;
        if (W.phase == PH_OVER) want = music ? music : want;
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
    int first = !SV.reached && SV.runs < 2 && !opt_bot;     /* the lesson: before anybody was beaten */
    world_init(&W, hu_players(), rung, seed);
    W.known = known;
    W.teach = W.players == 1 && rung == 0 && (opt_teach < 0 ? first : opt_teach) ? 3 : 0;
    new_best = 0;
    run_best = SV.best;
    go(state);
}

static int is_bot(int p) { return p < opt_bot; }

/* ---- the touch buttons: where they are on this screen, who presses them ------------------------------------------------ */
static void add_pad(int x, int y, int boop)
{
    pads *b = &V.pad;
    if (b->n == 4) return;
    hu_button_at(&b->b[b->n], x, y);
    b->boop[b->n++] = boop;
}

/* hop under the left thumb, boop under the right one. Two friends on this phone: a side each, boop above hop. Upright: under
 * the ring. Lying: in the screen's bottom corners. */
static void pads_layout(void)
{
    int o = rs_screen_origin_x(), x0 = rs_screen_visible_x0() - o, x1 = rs_screen_visible_x1() - o;
    int up = rs_screen_height() > RS_SCREEN_H, y = rs_screen_bottom() - (up ? 42 : HU_BUTTON_DY);
    int in = up ? (x1 - x0) / 4 : rs_screen_margin() >= 60 ? rs_screen_margin() / 2 + 4 : HU_BUTTON_DX;
    if (in < HU_BUTTON_DX) in = HU_BUTTON_DX;
    V.pad.n = 0;
    if (!couch) {
        add_pad(x0 + in, y, 0), add_pad(x1 - in, y, 1);
        return;
    }
    if (up) y = rs_screen_bottom() - HU_BUTTON_DY;
    for (int p = 0; p < 2; p++) add_pad(p ? x1 - in : x0 + in, y, 0), add_pad(p ? x1 - in : x0 + in, y - 60, 1);
}

/* the fingers, every update: a press counts where it goes down, wherever that is in its half (or quarter) of the screen */
static void touch_update(input in[2])
{
    for (int i = 0; i < 4; i++) if (press_t[i]) press_t[i]--;
    pads_layout();
    for (int i = 0; i < RS_TOUCH_MAX; i++) {
        const rs_touch_point *t = rs_touch(i);
        if (!t || !t->pressed) continue;
        touch = 1;
        if (st != ST_PLAY || paused) continue;
        int x = t->x - rs_screen_origin_x(), y = t->y - rs_screen_origin_y(), right = x >= RS_SCREEN_W / 2;
        int p = couch && right, boop = couch ? y < (V.pad.b[0].y + V.pad.b[1].y) / 2 : right;
        if (boop) in[p].boop = 1;
        else in[p].hop = 1;
        press_t[couch ? p * 2 + boop : boop] = 9;
    }
    for (int i = 0; i < V.pad.n; i++) V.pad.b[i].fingers = press_t[i] > 0;     /* (long enough to be seen) */
    if (rs_pad(0)) touch = 0;
}

static void read_input(int p, input *in)
{
    if (is_bot(p)) {
        in->hop = in->boop = 0;
        if (opt_botstop && (W.players == 1 ? W.total : W.h[0].rounds + W.h[1].rounds) >= opt_botstop) return;
        bot_decide(&W, p, opt_botlevel, in);
        return;
    }
    uint16_t b = rs_pad_pressed(hu_player_pad(p));
    in->boop |= (b & BOOP_BUTTONS) != 0;
    in->hop |= (b & HOP_BUTTONS) != 0;
}

static void game_over(void)
{
    static const int medals[4] = MEDAL_SCORES;
    int solo = W.players == 1, m = solo && world_beaten(&W) ? hu_medal_of(W.total, medals) : 0;
    SV.runs++;
    if (m) SV.medals[m - 1]++;
    if (solo && W.total > run_best) { run_best = W.total; new_best = 1; }
    if (solo && W.total > SV.best) SV.best = (uint16_t)(W.total > 9999 ? 9999 : W.total);
    if (W.defence > SV.defence) SV.defence = (uint16_t)W.defence;
    if (solo) rung = W.rung;                    /* the title offers the same rival again */
    SV.known = (uint16_t)known;
    save_store();
    runs_done++;
    rs_log("run %d over at frame %u: score %d (best %d), rung %d, defence %d, rounds %d-%d, %d s", runs_done, rs_frame_count(),
           W.total, SV.best, W.rung, W.defence, W.h[0].rounds, W.h[1].rounds, W.t / SEC);
    ha_play(solo ? HA_GAMEOVER : HA_CONFIRM);
    if (m || !solo) ha_play(HA_MEDAL);
    go(ST_OVER);
}

static void sounds(void)
{
    int me = W.ev_side ? PLACE_R : PLACE_L, it = W.ev_side ? PLACE_L : PLACE_R;
    if (W.ev & EV_HOP) sfx_at(SFX_HOP, me);
    if (W.ev & (EV_JAB | EV_KICK)) ha_play_pitched(SFX_HOUSE + HA_SWISH, 34, me, 0x1a00, 0);
    if (W.ev & EV_SWING) ha_play_pitched(SFX_HOUSE + HA_SWISH, 60, PLACE_R, 0x1500, 0);
    if (W.ev & EV_TELL) sfx_at(W.h[1].kind == K_BIG ? SFX_TELL_BIG : W.h[1].kind == K_SWEEP ? SFX_TELL_SWEEP : SFX_TELL_UP, PLACE_R);
    if (W.ev & EV_NAP) sfx_at(SFX_NAP, PLACE_R);
    if (W.ev & EV_LAUGH) sfx_at(SFX_LAUGH, PLACE_R);
    if (W.ev & EV_HIT) {
        sfx_at(W.stop > 6 ? SFX_KICK : SFX_BOOP, it);
        if (W.stop > 6) hu_shake(2, 8);
    }
    if (W.ev & EV_LATE) ha_play(HA_DING);
    if (W.ev & (EV_BLOCK | EV_CLINK)) sfx_at(SFX_BLOCK, it);
    if (W.ev & EV_HURT) { sfx_at(SFX_HURT, PLACE_L); hu_shake(3, 12); }
    if (W.ev & EV_LOST) ha_play(HA_THUD);
    if (W.ev & EV_BELL) ha_play_pitched(SFX_HOUSE + HA_DING, 84, RS_SCREEN_W / 2, 0xb00, 1);    /* the ring's bell */
    if (W.ev & (EV_WON | EV_LOST)) sfx_at(SFX_CLAP, RS_SCREEN_W / 2);
    if (W.ev & EV_MARGIN) ha_play_pitched(SFX_BOOP, HA_VOL_FEEDBACK, PLACE_L, 0x1000 + W.ev_side * 0x300, 0);
    if (W.ev & EV_ENTER) ha_play(HA_SWISH);
    if ((W.phase == PH_WON || W.phase == PH_ROUND) && (W.pt == 26 || W.pt == 54)) sfx_at(SFX_CLAP, RS_SCREEN_W / 2);
}

static void hash(int v) { state_hash = (state_hash ^ (uint32_t)v) * 16777619u; }

static void play_update(input in[MAX_PLAYERS])
{
    int before = W.phase;
    for (int p = 0; p < W.players; p++) read_input(p, &in[p]);
    world_step(&W, in);
    sounds();
    known = W.known;
    if (W.ev & EV_HURT)
        rs_log("hurt by %s (move %d) at frame %u: %d-%d", rivals[W.who].name, W.h[1].kind, rs_frame_count(), W.h[0].pts, W.h[1].pts);
    if (before == PH_FIGHT && W.phase == PH_WON) {          /* one rival beaten: the ladder remembers it at once */
        ha_play(HA_MEDAL);
        if (W.rung < RIVALS && W.rung + 1 > SV.reached) SV.reached = (uint16_t)(W.rung + 1);
        reached = SV.reached > reached ? SV.reached : reached;
        if (W.total > SV.best) SV.best = (uint16_t)(W.total > 9999 ? 9999 : W.total);   /* (who leaves now keeps it) */
        SV.known = (uint16_t)known;
        save_store();
        rs_log("rival %d (%s) beaten at frame %u: score %d, %d-%d, %d s", W.rung, rivals[W.who].name, rs_frame_count(), W.total,
               W.h[0].pts, W.h[1].pts, W.t / SEC);
    }
    for (int p = 0; p < 2; p++) hash(W.h[p].act * 1000 + W.h[p].t), hash(W.h[p].pts * 100 + W.h[p].kind);
    hash(W.total * 77 + W.phase);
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
    draw_frame(&W, &V);
}

static void game_init(void)
{
    rs_screen_zoom(ZOOM_H);                     /* a phone held upright: zoomed, the buttons under the ring (DESIGN.md) */
    save_load();
    opt_music = rs_option_int("music", 1);
    opt_sound = rs_option_int("sound", 1);
    sound_init();
    draw_init();                                /* hu_init (draw.c) */
    /* the title: P1's start inputs, up to 2 players */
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
    known = SV.known;
    opt_teach = rs_option_int("teach", -1);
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
    rs_log("state: st=%d players=%d score=%d pts=%d pts2=%d best=%d runs=%d rung=%d pick=%d reached=%d phase=%d act=%d act2=%d "
           "t=%d teach=%d known=%d hits=%d hits2=%d paused=%d couch=%d hash=%08x",
           st, W.players, W.total, W.h[0].pts, W.h[1].pts, SV.best, runs_done, W.rung, rung, reached, W.phase, W.h[0].act,
           W.h[1].act, W.t, W.teach, known, W.h[0].hits, W.h[1].hits, paused, couch, state_hash);
}

/* ---- save states: the SDK saves the console; here are the game's objects (tools/state_audit.py checks them) ---- */
#define S(v) rs_state_var("main." #v, &(v), sizeof(v))
static void game_state(void)
{
    S(W); S(st); S(st_t); S(paused); S(new_best); S(runs_done); S(run_best); S(rung); S(reached); S(touch); S(couch);
    S(known); S(press_t); S(V); S(music); S(state_hash);
    S(opt_bot); S(opt_botlevel); S(opt_rung); S(opt_teach); S(opt_botstop); S(opt_botruns); S(opt_seed_fixed); S(opt_seed); S(opt_music); S(opt_sound);
    draw_state();
    hu_state();                                 /* the kit, with the title's lobby (who plays, on which pad) */
    ha_state();
}
#undef S

const rs_game *rs_game_main(void)
{
    static const rs_game g = {"Kangaroo Rounds", "kangaroorounds", "0.1.0", game_init, game_update, game_draw,
                              game_shutdown, gm_assets, game_state, draw_state_loaded, 2,
                              RS_SCREEN_W_MAX,      /* widescreen: any width (docs/spec.md "Widescreen") */
                              1};                   /* touch_native: the game's own buttons, the title's taps */
    return &g;
}
