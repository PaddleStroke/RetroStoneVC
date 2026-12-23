/*
 * Trace Route's looks: how the board is drawn. The game (pcbroute.c) owns the input, the layout and the buttons; a
 * look draws a scene: the board, its copper, the trace being drawn, the airwires of the nets still open. Several looks
 * are made so the owner can choose one (PCB_LOOK=<name> in the environment picks it; the first one by default); the
 * others go once one is chosen.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#ifndef PCBROUTE_LOOK_H
#define PCBROUTE_LOOK_H

#include <stdint.h>
#include "pcbroute.h"
#include "pzkit.h"

typedef struct {
    const pcb_game *g;
    float x0, y0, cell;                         /* the top left corner of cell 0 on the screen, a cell's size (pixels) */
    float sx, sy, sw, sh;                       /* the screen's rectangle the look may paint (its backdrop) */
    int layer;                                  /* the layer being drawn on (the others shown behind it) */
    int focus;                                  /* the net being drawn or picked, -1 none */
    const int16_t *draft;                       /* the stroke under the finger (cells), not laid yet */
    int ndraft, draft_ok;                       /* draft_ok 0: its last piece is refused (draw it as such) */
    int bad;                                    /* a cell to flash: where a move was refused, -1 none */
    uint32_t ms;                                /* the clock (pulses, flows) */
    uint32_t solved_ms;                         /* ms since solved, 0 not solved */
} pcb_scene;

typedef struct {
    const char *name;                           /* "eagle", "fab"... */
    void (*backdrop)(const pcb_scene *s);       /* NULL: the shell's table */
    void (*board)(const pcb_scene *s);          /* the board and all on it */
    uint32_t (*layer_rgb)(int layer, int layers);   /* a layer's colour, 0xRRGGBB (the layer buttons) */
    void (*layer_button)(int layer, int layers, float cx, float cy, float d, int on);   /* NULL: the game's own */
} pcb_look;

/* shared by the looks (pcbroute_look_paper.c) */
void pcbl_open_ring(float x, float y, float c, float wd, pzk_rgba col, int add);
void pcbl_keep_hatch(const pcb_scene *s, uint32_t (*layer_rgb)(int layer, int layers), int every);

extern const pcb_look pcb_look_eagle, pcb_look_fab, pcb_look_paper, pcb_look_neon;

#endif
