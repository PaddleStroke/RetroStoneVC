/*
 * Defuse the Bomb's looks: how the board is drawn. The game (defuse.c) owns the input, the clock, the layout, the
 * change running along the traces, the explosion and the buttons; a look draws the board from a scene: the board
 * itself, its traces (a layer or two: the bottom one fainter, broken round the top one where they cross; a bright core
 * where a trace carries 1, the change running along them from their driver), the pads, the vias, the parts, the
 * cables arching over it, the countdown module (its display, POWER's LED beside it, A's and B's LEDs together), and
 * the big sticks of explosive the board is strapped onto, their fuses looping over to one terminal on the board, where
 * DETONATE's trace and the module's own wire end. A chosen style
 * drops in as one more file (defuse_look_<name>.c) and one line in defuse.c's list (DF_LOOK=<name> in the
 * environment picks it).
 * The kit (dfk_*: shapes, the house's part pictures at any size, the seven-segment digits) and the scene's questions
 * (dfs_*: what shows lit, where a part or a cable is) are defuse.c's: written once for every look.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#ifndef DEFUSE_LOOK_H
#define DEFUSE_LOOK_H

#include <stdint.h>
#include "games/defuse.h"
#include "shell.h"

typedef struct df_scene {
    const df_game *g;
    const df_level *D;
    float x0, y0, cell;                         /* the top left corner of cell (0, 0) on the screen, a cell's side */
    box board;                                  /* the board on the screen (its margin round the cells) */
    uint32_t ms;                                /* the clock (pulses, blinking) */
    int left_ms;                                /* the countdown */
    int won, blown;                             /* disarmed; blown (all dark, scorched) */
    float dark;                                 /* disarmed and dying: 0 alive .. 1 all dark (display, LEDs, traces) */
    float lever[DF_MAXSW];                      /* each switch's lever: 0 down (off) .. 1 up (on), moving */
    float open[DF_MAXCUT];                      /* each cable: 0 whole .. 1 cut and sprung apart */
    float spark[DF_MAXCUT];                     /* its cut's spark: 0..1 as it flies, -1 none */
    int firing[DF_MAXCAP];                      /* a capacitor firing its pulse now */
    int hint_part;                              /* the part a hint points at (a switch, a cable), -1 none */
} df_scene;

/* ---- the scene's questions (defuse.c) ---------------------------------------------------------------------------- */
int   dfs_lit(const df_scene *s, int x, int y, int layer);   /* the trace there carries 1 (as shown now) */
int   dfs_net_lit(const df_scene *s, int net, float d);     /* a net d cells from its driver carries 1 */
float dfs_dist(const df_scene *s, int x, int y, int layer); /* the cells from its driver */
float dfs_front(const df_scene *s, int net);    /* the change's front along a net (cells), -1 none running there */
int   dfs_out(const df_scene *s, int part);     /* a part's output as shown */
int   dfs_pin(const df_scene *s, int pin);      /* a module's pin (DF_PIN_*) as shown (powered and lit; D: lit) */
void  dfs_center(const df_scene *s, float x, float y, float *px, float *py);   /* cell (x, y)'s centre */
box   dfs_part_box(const df_scene *s, int part);
/* a cable's arc (t 0 at its feeding pad, 1 at the other), lifted over the board; its pads' centres */
void  dfs_cable(const df_scene *s, int k, float t, float *x, float *y);
/* the sticks of explosive behind the board: their box on the screen (the board's fit leaves room above and below) */
box   dfs_charge(const df_scene *s);

/* ---- the kit (defuse.c) ------------------------------------------------------------------------------------------ */
void dfk_line(float x0, float y0, float x1, float y1, float w, const uint8_t rgb[3], uint8_t a);
void dfk_disc(float cx, float cy, float d, const uint8_t rgb[3], uint8_t a);
void dfk_oval(float cx, float cy, float w, float h, const uint8_t rgb[3], uint8_t a);
void dfk_glow(float cx, float cy, float d, float a, const uint8_t rgb[3]);
/* the house's part pictures, made at that size and kept: */
enum { DFK_CHIP, DFK_GATE, DFK_GATE_LIT, DFK_PLATE, DFK_LEVER, DFK_BATTERY, DFK_FLIP, DFK_CAP, DFK_TIMER, DFK_POST,
       DFK_LED, DFK_DIGIT, DFK_PICS };
/* k: a gate's kind (DFK_GATE*), a plate's or a flip-flop's state, a post lit, an LED's (DF_PIN_* * 2 + lit), a digit
 * (0..9; 10: all segments) */
SDL_Texture *dfk_pic(int what, int k, int w, int h);
/* seven-segment digits: m:ss (secs >= 0) centred at (cx, cy), h high, in rgb, alpha a; the unlit segments faint (ghost:
 * their alpha; 0 none) */
void dfk_clock(float cx, float cy, float h, int secs, int colon, const uint8_t rgb[3], float a, float ghost);
void dfk_number(float cx, float cy, float h, int n, int digits, const uint8_t rgb[3], float a);

/* a gate's shape in a fill and an ink (its outline and its name), pointing up, made at that size and kept */
SDL_Texture *dfk_gate_pic(int kind, int w, int h, const uint8_t fill[3], const uint8_t ink[3]);

typedef struct {
    const char *name;                           /* "paper"... */
    void (*board)(const df_scene *s);           /* the board and all on it */
} df_look;

/* ---- the looks' shared drawing (defuse_look_kit.c): a style's colours and its board's surface ------------------
 * The traces are inked the same way in every look (Trace Route's paper look's way): each layer's strokes cell to
 * cell, round at their ends and joints, their rim a shade darker; the bottom layer fainter and broken round the top
 * one's traces; through-hole pads and vias as copper rings round their drills, outlined in the style's ink. */
typedef struct dfl_style {
    void (*surface)(const df_scene *s, const struct dfl_style *st);   /* the board under the traces, its frame */
    uint8_t bg[3];                              /* the board's colour */
    uint8_t layer[2][3];                        /* the traces' ink: the top layer, the bottom one */
    float rim;                                  /* a trace's rim darker by (0..1) */
    float bottom_a;                             /* the bottom layer's alpha */
    uint8_t core[3];                            /* a trace carrying 1: its bright core */
    uint8_t glow[3];                            /* and its halo */
    float glow_a;
    uint8_t ring[3];                            /* the pads' and vias' outlines */
    float ring_a;
    int schematic;                              /* parts as a drawing's footprints and symbols (else chips) */
    uint8_t chip[3], chip_hi[3];                /* a chip's body, its top edge */
    uint8_t gate_fill[3], gate_on[3], gate_ink[3];   /* a gate's symbol: 0, 1, its outline and name */
    uint8_t panel[3], panel_hi[3], screen[3];   /* the countdown module: its plate, its top edge, its display */
    int screws;                                 /* screws in the module's corners */
    uint8_t sw_body[3], cap_on[3], cap_off[3];  /* a slide switch: its body, its knob on, off */
    uint8_t batt[3], batt_end[3];               /* the battery */
    uint8_t can[3];                             /* a capacitor's can */
    uint8_t cab[4][3];                          /* the cables' colours */
    uint8_t ink[3];                             /* marks (an output's arrow, a footprint's outline, a gauge's frame) */
} dfl_style;

void dfl_board(const df_scene *s, const dfl_style *st);
/* surface helpers: a frame round the board; screws; a grid of lines or dots; corner marks */
void dfl_frame(box b, float w, const uint8_t rgb[3]);
void dfl_screw(float cx, float cy, float d);
void dfl_grid(box b, float step, float w, const uint8_t rgb[3], uint8_t a, int dots);
void dfl_cross(float cx, float cy, float d, float w, const uint8_t rgb[3]);

extern const df_look df_look_paper, df_look_fab, df_look_toy, df_look_eagle, df_look_neon;

#endif
