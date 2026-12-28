/*
 * Bunny Bedlam: what main.c and draw.c share. The rules are in rules.h.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/mazeherd/LICENSE.
 */
#ifndef GAME_H
#define GAME_H

#include "rules.h"
#include "rs.h"
#include "house_touch.h"

#define RETRY_LOCK     36       /* frames the panel ignores the button */
#define BOT_START      30
#define ZOOM_H         496      /* a phone held upright: the zoomed screen's lines (rs_screen_zoom) */
#define MEDAL_SCORES   {25, 100, 250, 450}      /* bronze .. pearl: DESIGN.md "Balance" */

typedef struct mh_touch {       /* player 1's fingers: the kit's stick, a button for each thing to build (BT_*) */
    hu_stick stick;
    hu_button b[4];
} mh_touch;

enum { ST_TITLE, ST_PLAY, ST_OVER };
enum { BT_NONE, BT_PILLOW, BT_BRICK, BT_BOX, BT_COUNT };
enum { SFX_STAR, SFX_BIG, SFX_PILLOW, SFX_BRICK, SFX_BOX, SFX_POOR, SFX_BLOW, SFX_TEAR, SFX_STAMP, SFX_CRASH, SFX_CAUGHT, SFX_BED, SFX_FREED,
       SFX_LULL, SFX_DOOR, SFX_STEP, SFX_BELL, SFX_HOLD, SFX_FOOLED, SFX_COUNT, SFX_HOUSE = SFX_COUNT };

typedef struct mh_view {        /* what the picture needs besides the world */
    int state, st_t, best, new_best, paused, touch;
    const mh_touch *fingers;
    int moved, built;           /* player 1 has steered, has built: no more hints */
    int pick, open;             /* the title: the night, how many there are to choose from */
    int bear;                   /* the player who is a bear + 1 */
} mh_view;

/* draw.c */
void mh_draw_init(void);
void mh_draw_frame(const mh_world *w, const mh_view *v);
void mh_place_buttons(const mh_world *w, mh_touch *t);          /* where they are on this screen; radius 0: not there (yet) */
int  mh_draw_arrow_at(int x, int y);                            /* the title: -1, 1 on the arrows of the night, 0 */
void mh_draw_state(void);
void mh_draw_state_loaded(void);

#endif
