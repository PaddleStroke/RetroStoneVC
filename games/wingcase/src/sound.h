/*
 * Wingcase: the sounds and the music (sound.c). The effects are synthesised at start-up with the house kit
 * (games/common house_audio.h), the tunes are tools/make_music.py's MODs.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/wingcase/LICENSE.
 */
#ifndef SOUND_H
#define SOUND_H

/* What goes well rises and is bright, what goes wrong falls and is dull. The ids are the sample slots. */
enum {
    SND_STEP,           /* a foot in the grass (two feet: every other one is lower) */
    SND_TALK,           /* a blip per line of talk */
    SND_PAGE,           /* a page turned */
    SND_SELECT, SND_CONFIRM, SND_BACK,
    SND_ALARM,          /* an insect gets nervous */
    SND_FLEE,           /* it flutters away */
    SND_LEAF,           /* leaves brushed */
    SND_RING_IN, SND_RING_OUT,      /* the insect enters, leaves the net's ring */
    SND_PETAL,          /* a petal falls */
    SND_BEAD,           /* a bead of the ring lights: sound_play_pitched(), rising */
    SND_CAUGHT, SND_ESCAPED,
    SND_NEWPAGE,        /* a new page in the notebook */
    SND_TOCK,           /* a round of the show begins */
    SND_BEATS, SND_FIZZLE,          /* my move beats theirs; a beaten move */
    SND_HIT_STRENGTH, SND_HIT_DISPLAY, SND_HIT_SPEED,
    SND_WARM, SND_GUARD,
    SND_FLYOFF,         /* an insect gives up and whirrs away */
    SND_SWAP,
    SND_EAT,            /* a caterpillar munches */
    SND_EMERGE,         /* a pupa opens */
    SND_SIGN,           /* a pen on paper */
    SND_DOOR, SND_STONE, SND_SPLASH,
    SND_SAVE, SND_NO, SND_SLEEP,
    SND_COUNT
};

/* Makes the samples (slots 0..SND_COUNT-1) and sets the echo; on = 0: no effects. The kit's own sounds (ha_play) are not
 * loaded: they would take half of the sample memory, and SND_CONFIRM, SND_SELECT, SND_BACK... stand for them. */
void sound_init(int on);
/* x: the stage pixel 0..319 it comes from; -1: the middle */
void sound_play(int id, int x);
/* pitch: RS_PITCH_1 (0x1000) as it is, 0x2000 an octave up */
void sound_play_pitched(int id, int x, int pitch);

/* 1 = music. After a change call sound_music() again (calling it every frame is fine). */
extern int sound_music_on;
/* The tune that shall play ("music/day.mod"; NULL: silence). Nothing happens when it already plays; a tune with loop 0 plays
 * once and then stays silent until another one, or NULL, was asked for. */
void sound_music(const char *asset, int loop);
/* the tune last asked for, "" for silence */
const char *sound_music_name(void);

/* save states: call it in the game's rs_game.state (with ha_state()) */
void sound_state(void);

#endif
