/*
 * Wingcase: the sounds and the music (sound.h). The notes of the effects are those of the tunes: F, A, C, D (a MOD's notes
 * are 17 cents flat: so are they).
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/wingcase/LICENSE.
 */
#include "sound.h"
#include <stdlib.h>
#include <string.h>
#include "house_audio.h"

#define LONGEST 1000            /* ms: the synthesis buffer */
enum { C4 = 259, F4 = 346, G4 = 388, A4 = 436, C5 = 518, D5 = 582, F5 = 692, G5 = 776, A5 = 871, C6 = 1036, D6 = 1163,
       F6 = 1383, G6 = 1553, A6 = 1743, C7 = 2072, F7 = 2766, A7 = 3485 };

int sound_music_on = 1;
static char tune[32];           /* the tune asked for */
static uint8_t tune_loop, tune_started;
static uint8_t foot;            /* the next step's */

/* the volumes, at the house's targets: an action 88, feedback 70, small things 50 and less */
enum { ECHO = 1, MINOR = 2 };   /* MINOR: not worth cutting another sound off */
static const struct { uint8_t vol, flags; } mix[SND_COUNT] = {
    [SND_STEP] = {52, MINOR}, [SND_TALK] = {40, MINOR}, [SND_PAGE] = {74, 0},
    [SND_SELECT] = {50, MINOR}, [SND_CONFIRM] = {70, 0}, [SND_BACK] = {62, 0},
    [SND_ALARM] = {66, 0}, [SND_FLEE] = {70, 0}, [SND_LEAF] = {70, MINOR},
    [SND_RING_IN] = {56, ECHO}, [SND_RING_OUT] = {40, 0}, [SND_PETAL] = {70, ECHO}, [SND_BEAD] = {72, ECHO},
    [SND_CAUGHT] = {88, ECHO}, [SND_ESCAPED] = {60, 0}, [SND_NEWPAGE] = {80, ECHO},
    [SND_TOCK] = {70, 0}, [SND_BEATS] = {88, 0}, [SND_FIZZLE] = {56, 0},
    [SND_HIT_STRENGTH] = {88, 0}, [SND_HIT_DISPLAY] = {80, ECHO}, [SND_HIT_SPEED] = {80, 0},
    [SND_WARM] = {56, 0}, [SND_GUARD] = {74, 0}, [SND_FLYOFF] = {52, 0}, [SND_SWAP] = {64, 0},
    [SND_EAT] = {56, 0}, [SND_EMERGE] = {70, ECHO}, [SND_SIGN] = {56, 0},
    [SND_DOOR] = {70, 0}, [SND_STONE] = {74, 0}, [SND_SPLASH] = {70, ECHO},
    [SND_SAVE] = {40, ECHO}, [SND_NO] = {60, 0}, [SND_SLEEP] = {42, ECHO},
};

/* ---- the effects ------------------------------------------------------------------------------------------------------- */
/* ha_store at a lower rate, 32 kHz >> shift: a sound without high tones needs no more, and takes less memory */
static void keep(ha_synth *s, int id, int ms, int shift)
{
    int n = ha_ms(ms), w = 1 << shift;
    if (n > s->len) n = s->len;
    for (int i = 0; i < n >> shift; i++) {
        int sum = 0;
        for (int k = 0; k < w; k++) sum += s->buf[i * w + k];
        s->buf[i] = (int16_t)(sum / w);
    }
    rs_sample_pcm16(id, s->buf, n >> shift, HA_RATE >> shift, -1);
    memset(s->buf, 0, (size_t)s->len * sizeof *s->buf);
}

/* a plucked or struck note with a little of its octave */
static void bell(ha_synth *s, int at, int f, int ms, int vol, int decay)
{
    ha_tone(s, ha_ms(at), f, f, ms, vol, decay);
    ha_tone(s, ha_ms(at), f * 2, f * 2, ms * 2 / 3, vol / 4, decay / 2);
}

static void make_ui(ha_synth *s)
{
    ha_hiss(s, 0, 55, 95, 3);                               /* step: the grass gives, a blade springs back */
    ha_hiss(s, ha_ms(30), 35, 40, 2);
    keep(s, SND_STEP, 66, 1);
    ha_tone(s, 0, C5, C5 - 30, 26, 34, 14);
    keep(s, SND_TALK, 30, 1);
    for (int k = 0; k < 6; k++)                             /* page: it lifts, brushes over, and drops flat */
        ha_hiss(s, ha_ms(k * 18), 40, 12 + k * 5, 1);
    ha_hiss(s, ha_ms(120), 60, 46, 2);
    keep(s, SND_PAGE, 180, 1);
    ha_tone(s, 0, A6, A6 - 60, 28, 28, 12);
    keep(s, SND_SELECT, 34, 0);
    bell(s, 0, F5, 100, 38, 50);
    bell(s, 75, C6, 150, 40, 60);
    keep(s, SND_CONFIRM, 226, 1);
    ha_tone(s, 0, G5, G5, 60, 34, 30);
    ha_tone(s, ha_ms(50), C5, C5 - 20, 90, 34, 40);
    keep(s, SND_BACK, 142, 1);
    bell(s, 0, C6, 90, 30, 40);                             /* saved: two bells far away */
    bell(s, 80, G6, 120, 30, 40);
    keep(s, SND_SAVE, 200, 1);
    ha_tone(s, 0, 208, 200, 70, 60, 60);                    /* no: a shake of the head */
    ha_tone(s, 0, 416, 400, 50, 16, 30);
    ha_tone(s, ha_ms(85), 185, 175, 90, 60, 50);
    ha_tone(s, ha_ms(85), 370, 350, 60, 16, 30);
    keep(s, SND_NO, 178, 2);
}

static void make_meadow(ha_synth *s)
{
    for (int k = 0; k < 3; k++)                             /* alarm: three ticks, each higher */
        ha_tone(s, ha_ms(k * 42), 1500 + k * 420, 1640 + k * 480, 20, 34 + k * 6, 14);
    keep(s, SND_ALARM, 106, 1);
    for (int k = 0; k < 9; k++) {                           /* flee: wing beats, quicker and further off */
        int at = ha_ms(k * 27 - k * k);
        ha_hiss(s, at, 24, 60 - k * 5, 2);
        ha_tone(s, at, 260 + k * 24, 340 + k * 28, 18, 36 - k * 3, 0);
    }
    keep(s, SND_FLEE, 180, 1);
    ha_hiss(s, 0, 40, 34, 1);
    ha_hiss(s, ha_ms(34), 30, 22, 1);
    ha_hiss(s, ha_ms(62), 48, 30, 2);
    keep(s, SND_LEAF, 110, 1);
    ha_tone(s, 0, C6, F6, 50, 30, 0);                       /* in the ring: up a fourth, clear */
    ha_tone(s, ha_ms(42), F6, F6, 80, 30, 30);
    ha_tone(s, ha_ms(42), F7, F7, 60, 9, 20);
    keep(s, SND_RING_IN, 122, 1);
    ha_tone(s, 0, 392, 262, 100, 54, 0);                    /* out of it: down, no edge */
    keep(s, SND_RING_OUT, 104, 2);
    ha_tone(s, 0, 622, 415, 210, 44, 90);                   /* a petal: a hollow note (the odd overtones) sinks */
    ha_tone(s, 0, 1866, 1245, 120, 12, 40);
    keep(s, SND_PETAL, 214, 1);
    ha_tone(s, 0, F6, F6, 170, 40, 45);                     /* a bead: a glass bell */
    ha_tone(s, 0, 3818, 3818, 80, 14, 20);
    keep(s, SND_BEAD, 172, 0);
    bell(s, 0, F5, 90, 36, 70);                             /* caught: F A C F, and a sparkle on top */
    bell(s, 65, A5, 90, 36, 70);
    bell(s, 130, C6, 90, 38, 70);
    bell(s, 195, F6, 270, 42, 100);
    ha_tone(s, ha_ms(195), A5, A5, 260, 16, 100);
    ha_tone(s, ha_ms(260), F7, F7, 60, 14, 30);
    ha_tone(s, ha_ms(320), A7, A7, 120, 13, 40);
    keep(s, SND_CAUGHT, 470, 1);
    ha_tone(s, 0, 330, 294, 120, 60, 90);                   /* escaped: two dull steps down, the second sags */
    ha_tone(s, ha_ms(115), 247, 165, 230, 64, 160);
    ha_hiss(s, ha_ms(110), 160, 90, 4);
    keep(s, SND_ESCAPED, 346, 2);
    for (int k = 0; k < 3; k++) {                           /* a stone: it grates, tips, and lies */
        ha_hiss(s, ha_ms(k * 55), 70, 120, 4);
        ha_tone(s, ha_ms(k * 55), 130 + k * 12, 118 + k * 12, 45, 22, 0);
    }
    ha_tone(s, ha_ms(175), 150, 82, 100, 80, 60);
    keep(s, SND_STONE, 276, 2);
    ha_hiss(s, 0, 60, 60, 1);                               /* a splash: the slap, the drops, a bubble up */
    ha_hiss(s, ha_ms(20), 230, 80, 2);
    ha_tone(s, ha_ms(50), 320, 860, 70, 34, 0);
    ha_tone(s, ha_ms(135), 480, 1150, 50, 20, 0);
    keep(s, SND_SPLASH, 252, 1);
}

static void make_show(ha_synth *s)
{
    ha_tone(s, 0, 880, 830, 70, 62, 16);                    /* tock: a stick on the stump */
    ha_tone(s, 0, 2210, 2130, 28, 26, 7);
    ha_tone(s, 0, 300, 260, 60, 30, 20);
    keep(s, SND_TOCK, 76, 1);
    ha_hiss(s, 0, 14, 60, 0);                               /* beats theirs: a clack, and it leaps up */
    ha_tone(s, 0, C7, C7, 60, 44, 14);
    ha_tone(s, ha_ms(50), C6, F6, 45, 36, 0);
    ha_tone(s, ha_ms(92), F6, F6, 110, 42, 40);
    ha_tone(s, ha_ms(92), F7, F7, 90, 18, 30);
    keep(s, SND_BEATS, 204, 1);
    ha_tone(s, 0, 311, 98, 300, 60, 260);                   /* beaten: the air goes out */
    ha_tone(s, 0, 318, 104, 300, 24, 260);
    ha_hiss(s, 0, 300, 110, 4);
    keep(s, SND_FIZZLE, 304, 2);
    ha_tone(s, 0, 190, 58, 190, 92, 110);                   /* strength: a shove, wing cases knock */
    ha_hiss(s, 0, 70, 90, 2);
    ha_tone(s, 0, 540, 430, 45, 34, 14);
    keep(s, SND_HIT_STRENGTH, 194, 1);
    for (int k = 0; k < 5; k++)                             /* display: a fan of colours opens */
        ha_tone(s, ha_ms(k * 24), (int[]){A5, C6, D6, F6, A6}[k], (int[]){A5, C6, D6, F6, A6}[k], 130, 26, 50);
    ha_hiss(s, 0, 110, 22, 1);
    keep(s, SND_HIT_DISPLAY, 228, 1);
    ha_hiss(s, 0, 50, 34, 1);                               /* speed: a zip, a nip */
    ha_tone(s, 0, 420, 1900, 75, 40, 0);
    ha_tone(s, ha_ms(78), 1500, 1300, 40, 46, 12);
    ha_hiss(s, ha_ms(78), 22, 50, 1);
    keep(s, SND_HIT_SPEED, 122, 1);
    ha_tone(s, 0, F4, C5, 170, 38, 0);                      /* warmth: a glow that swells upwards */
    ha_tone(s, ha_ms(70), A4, F5, 190, 32, 0);
    ha_tone(s, ha_ms(140), C6, C6, 150, 16, 70);
    keep(s, SND_WARM, 292, 1);
    ha_tone(s, 0, 262, 250, 130, 60, 40);                   /* guard: the wing cases shut */
    ha_tone(s, 0, 705, 690, 80, 34, 22);
    ha_tone(s, ha_ms(34), 1180, 1150, 40, 26, 10);
    keep(s, SND_GUARD, 134, 1);
    for (int k = 0; k < 12; k++) {                          /* gives up: a whirr, higher and thinner, gone */
        int f = 170 + k * 20, v = 50 - k * 4;
        ha_tone(s, ha_ms(k * 30), f, f + 20, 36, v, 0);
        ha_tone(s, ha_ms(k * 30), f * 2, f * 2 + 40, 34, v / 2, 0);
        ha_tone(s, ha_ms(k * 30), f * 3, f * 3 + 60, 32, v / 2, 0);
        ha_hiss(s, ha_ms(k * 30), 20, v / 2, 2);
    }
    keep(s, SND_FLYOFF, 372, 1);
    ha_hiss(s, 0, 80, 60, 2);                               /* swap: one down, one up */
    ha_tone(s, 0, G5, C5, 70, 26, 0);
    ha_hiss(s, ha_ms(80), 80, 60, 2);
    ha_tone(s, ha_ms(80), C5, G5, 80, 32, 0);
    keep(s, SND_SWAP, 166, 1);
}

static void make_station(ha_synth *s)
{
    bell(s, 0, C5, 130, 32, 90);                            /* a new page: C F, then the chord, warm */
    bell(s, 110, F5, 130, 32, 90);
    bell(s, 220, A5, 340, 32, 150);
    ha_tone(s, ha_ms(220), F5, F5, 340, 20, 150);
    ha_tone(s, ha_ms(220), F4, F4, 340, 22, 150);
    ha_tone(s, ha_ms(300), C6, C6, 260, 24, 130);
    keep(s, SND_NEWPAGE, 564, 1);
    for (int k = 0; k < 3; k++) {                           /* a caterpillar at its leaf */
        ha_hiss(s, ha_ms(k * 78), 26, 50, 1);
        ha_hiss(s, ha_ms(k * 78 + 20), 24, 60, 2);
        ha_tone(s, ha_ms(k * 78), 300 - k * 20, 210, 30, 22, 0);
    }
    keep(s, SND_EAT, 206, 1);
    static const int16_t up[9] = {F5, G5, A5, C6, D6, F6, G6, A6, C7};
    for (int k = 0; k < 9; k++) {                           /* a pupa opens: light runs slowly up the scale */
        ha_tone(s, ha_ms(k * 66), up[k], up[k], 220, 22, 90);
        ha_tone(s, ha_ms(k * 66 + 12), up[k] + 7, up[k] + 7, 200, 14, 80);
    }
    ha_tone(s, 0, F4, F4, 740, 7, 0);
    keep(s, SND_EMERGE, 760, 1);
    static const uint8_t stroke[6][2] = {{0, 60}, {66, 34}, {104, 50}, {160, 28}, {192, 40}, {240, 80}};
    for (int k = 0; k < 6; k++) {                           /* a name, and the line under it */
        ha_hiss(s, ha_ms(stroke[k][0]), stroke[k][1], 34 + k % 2 * 14, 1);
        ha_tone(s, ha_ms(stroke[k][0]), 1900 + k % 3 * 260, 2300 - k % 2 * 300, stroke[k][1] * 3 / 4, 4, 0);
    }
    keep(s, SND_SIGN, 322, 1);
    ha_tone(s, 0, 640, 560, 24, 34, 8);                     /* a door: the latch, the leaf falls to */
    ha_hiss(s, 0, 30, 60, 2);
    ha_tone(s, ha_ms(110), 150, 90, 130, 86, 60);
    ha_hiss(s, ha_ms(110), 70, 110, 3);
    keep(s, SND_DOOR, 244, 1);
    ha_tone(s, 0, A4, A4, 260, 44, 160);                    /* sleep: a cradle, up, back, and down home */
    ha_tone(s, ha_ms(190), C5, C5, 260, 40, 160);
    ha_tone(s, ha_ms(380), F4, F4, 380, 46, 200);
    ha_tone(s, ha_ms(380), C4, C4, 380, 26, 200);
    keep(s, SND_SLEEP, 764, 2);
}

void sound_init(int on)
{
    int len = ha_ms(LONGEST);
    int16_t *buf = malloc((size_t)len * sizeof *buf);
    if (buf) {
        ha_synth s;
        ha_begin(&s, buf, len, 0x5eed1234u);
        make_ui(&s);
        make_meadow(&s);
        make_show(&s);
        make_station(&s);
        free(buf);
    }
    rs_echo(HA_ECHO_DELAY, HA_ECHO_FB, HA_ECHO_VOL);
    ha_sound_on(on);
}

void sound_play_pitched(int id, int x, int pitch)
{
    if (id < 0 || id >= SND_COUNT) return;
    if (mix[id].flags & MINOR) {
        int active = 0;
        for (int i = 0; i < RS_VOICES; i++) active += rs_voice_active(i);
        if (active >= RS_VOICES - 4) return;
    }
    if (x < 0) x = rs_screen_width() / 2 - rs_screen_origin_x();
    ha_play_pitched(id, mix[id].vol, x, pitch, mix[id].flags & ECHO);
}

void sound_play(int id, int x)
{
    int pitch = RS_PITCH_1;
    if (id == SND_STEP && (foot ^= 1)) pitch = RS_PITCH_1 * 7 / 8;
    sound_play_pitched(id, x, pitch);
}

/* ---- the music ------------------------------------------------------------------------------------------------------------- */
void sound_music(const char *asset, int loop)
{
    if (!asset) asset = "";
    int same = !strcmp(asset, tune);
    if (same && tune_started && sound_music_on && (rs_music_playing() || !tune_loop)) return;
    if (!same) {
        strncpy(tune, asset, sizeof tune - 1);
        tune[sizeof tune - 1] = 0;
    }
    tune_loop = loop != 0;
    tune_started = 0;
    if (rs_music_playing()) rs_music_stop();
    if (!sound_music_on || !tune[0]) return;
    size_t n = 0;
    const void *mod = rs_asset(tune, &n);
    tune_started = 1;
    if (mod && !rs_music_play(mod, n, loop)) rs_music_volume(HA_MUSIC_VOL);
    else tune_loop = 0;                                     /* it is not there: do not try again every frame */
}

const char *sound_music_name(void) { return tune; }

/* the SDK saves the module and its place itself; this is what the game believes */
#define S(v) rs_state_var("sound." #v, &(v), sizeof(v))
void sound_state(void) { S(sound_music_on); S(tune); S(tune_loop); S(tune_started); S(foot); }
#undef S
