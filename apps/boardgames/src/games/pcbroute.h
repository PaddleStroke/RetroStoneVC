/*
 * Trace Route (working title) for one player: the rules. A printed circuit board to route, as in a CAD program: the
 * parts' pads sit on a grid, the pads of a net must be joined by copper traces. Copper of two nets never touches.
 * One layer at first; then two, three, four, joined by vias (a drilled hole, plated, through every layer).
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 *
 * The grid: w x h cells, cells x + y * w from the top left. Layers 0 (top) .. layers - 1 (bottom); a board has 1..4.
 * - A pad: through-hole (copper on every layer) or SMD (copper on one outer layer only: top or bottom). A pad belongs
 *   to a net; a net has 2..PCB_NETPADS pads (more than two: a tree, any shape).
 * - A trace: copper of one net on one layer, cell to cell in 8 ways (the 45-degree routing of a CAD program). A cell of
 *   a layer holds the copper of one net at most. Two diagonal pieces of two nets never cross (the X of a cell corner).
 * - A via: in a cell, through every layer: that cell is the net's copper on every layer (none may hold another net's
 *   copper, nor be a keepout on any layer). A through-hole pad joins the layers as a via does.
 * - Thin and thick nets: a thick net (power, ground) needs clearance: on its layer, a cell of thick copper (its traces,
 *   pads, vias) has no other net's copper in its 4 orthogonal neighbours. Its diagonal pieces need the clearance at
 *   both ends only.
 * - Keepouts: cells where no copper may go, per layer (a mounting hole: every layer; a part's body: a layer or two).
 * - The parts (DIP chips, resistors, capacitors, connectors...) are drawn only (the silkscreen): the rules see pads
 *   and keepouts.
 * Every move is checked: a move that breaks a rule is refused (pcb_check says why), so the board is always clean.
 * Solved: every net's pads joined (one connected piece of its copper over the layers, through vias and through-hole
 * pads).
 * The cost of a routed board: its length (10 an orthogonal piece, 14 a diagonal one) plus PCB_VIA_COST a via. The par:
 * the best cost the level's designer and the solver found. The stars: 3 at the par or under, 2 within PCB_STAR2 per
 * cent over it, 1 solved.
 *
 * The exact rules (pcb_check, pcb_check_via): a piece from a cell the way d on a layer, by a net: the cell is the net's
 * copper on that layer (else PCB_NOTNET); the cell beyond is on the board (PCB_EDGE), not a keepout of that layer
 * (PCB_KEEPOUT), not another net's copper there (PCB_TAKEN: its pads, traces, vias); a diagonal: the corner's other
 * diagonal is not another net's piece (PCB_CROSS); new copper (the cell beyond not the net's yet): no other net's copper
 * in its 4 orthogonal neighbours on that layer when either net is thick (PCB_CLEARANCE). A piece already there: fine
 * (a stroke may run along its own trace). Thin traces may run side by side and pass a corner between two others.
 * A via: in a cell holding the net's copper on some layer (PCB_NOTNET), on a board of 2 layers or more, not on a pad
 * nor on a via (PCB_NOVIA; another net's: PCB_TAKEN), every layer free of other nets there (PCB_TAKEN) and of
 * keepouts (PCB_KEEPOUT), the clearance on every layer its copper is new (PCB_CLEARANCE).
 * Rip-up (pcb_rip): on a trace cell, its trace both ways to the nearest pad, via, junction or end; on a pad, a junction
 * or an end: every trace from it to the next such node; on a via: the via alone (its traces stay). Copper left with
 * no trace, pad or via goes.
 *
 * A level as text: lines split by '|' (spaces and newlines before a line are skipped). The first line: "L<layers>"
 * then words: "T<nets>" the thick nets (letters: "Tab"), "P<par>" the par cost, "V<vias>" the par's vias,
 * "N<name>" (no spaces: '_'). Then h rows of w characters (1..24 x 1..16, all rows as long):
 *   '.' free, '#' a keepout on every layer, '1'..'4' a keepout on that layer only (1: the top),
 *   'a'..'p' a through-hole pad of net 0..15, 'A'..'P' an SMD pad of net 0..15 (on the top layer),
 *   then optional lines "S[<net letter>]x,y;x,y;..." (x, y from 0): the SMD pads of those cells (grid 'A'..'P') are on
 *   the bottom layer instead (the letter, if there, checks their net),
 *   and part lines: "U<kind>,<x>,<y>,<w>,<h>,<rot>,<ref>" (kind: a name of pcb_part_names, "dip", "res"..., or its
 *   number; x, y, w, h: the cells it covers, from 0; rot 0..3 quarter turns; ref up to 5 characters, "U1", "R3").
 *   The nets used are 0..nnets-1, each with 2..PCB_NETPADS pads. Parts are drawn only: their keepouts are in the grid.
 * The notation (script, the screenshots, the tests), moves space separated:
 *   "<layer>:<net letter>:c4-d5-e5" draws a trace on that layer (layers from 0: 0 the top; cells: a column letter
 *   a..x, a row number from 1 at the top; the first cell the net's copper on that layer, each next one step on; every
 *   step must go, else the script fails), "v<layer>:e5" drops a via at e5 (the net: that cell's copper on <layer>),
 *   "x<layer>:e5" rips up at e5 on that layer (pcb_rip), "R:<net letter>" rips up a whole net, "u" undoes.
 */
#ifndef PCBROUTE_H
#define PCBROUTE_H

#include <stdint.h>

#define PCB_MAXW 24
#define PCB_MAXH 16
#define PCB_CELLS (PCB_MAXW * PCB_MAXH)
#define PCB_LAYERS 4
#define PCB_NETS 16
#define PCB_NETPADS 6
#define PCB_PADS 64
#define PCB_PARTS 24
#define PCB_HIST 256
#define PCB_VIA_COST 40
#define PCB_STAR2 15
#define PCB_TEXT 2048

enum { PCB_E, PCB_SE, PCB_S, PCB_SW, PCB_W, PCB_NW, PCB_N, PCB_NE };      /* the 8 ways, clockwise from east */
enum { PCB_PAD_TH, PCB_PAD_TOP, PCB_PAD_BOTTOM };                         /* through-hole, SMD top, SMD bottom */
enum { PCB_THIN = 1, PCB_THICK = 2 };
/* the parts drawn on the silkscreen */
enum { PCB_PART_NONE, PCB_PART_DIP, PCB_PART_SOIC, PCB_PART_QFP, PCB_PART_RES, PCB_PART_CAP, PCB_PART_ELCAP,
       PCB_PART_LED, PCB_PART_DIODE, PCB_PART_XTAL, PCB_PART_HEADER, PCB_PART_USB, PCB_PART_TRANSISTOR,
       PCB_PART_HOLE, PCB_PART_KINDS };
/* why a move is refused */
/* why a move is refused (PCB_EDGE: off the board, or a stroke's step not to a next cell; PCB_FULL: unused;
 * PCB_NOVIA: no via there: one layer, a pad, a via already) */
enum { PCB_OK, PCB_EDGE, PCB_KEEPOUT, PCB_TAKEN, PCB_CROSS, PCB_CLEARANCE, PCB_NOTNET, PCB_FULL, PCB_NOVIA,
       PCB_REASONS };
#define PCB_AIRWIRES (PCB_NETS * (PCB_NETPADS - 1))

typedef struct { uint8_t x, y, net, kind; } pcb_pad;
typedef struct { uint8_t kind, x, y, w, h, rot; char ref[6]; } pcb_part;

typedef struct {
    int w, h, layers;
    int npads, nnets, nparts;
    pcb_pad pad[PCB_PADS];
    pcb_part part[PCB_PARTS];
    uint8_t width[PCB_NETS];                    /* PCB_THIN or PCB_THICK */
    uint8_t keep[PCB_CELLS];                    /* bit l: no copper on layer l */
    int par, par_vias;                          /* the designer's best cost, and its vias */
    char name[24];
} pcb_board;

/* the copper on the board: plain data, a picture can be drawn from it alone */
typedef struct {
    uint8_t cu[PCB_LAYERS][PCB_CELLS];          /* the net + 1 owning that cell on that layer (pads, traces, vias), 0 free */
    uint8_t link[PCB_LAYERS][PCB_CELLS];        /* bit d: a trace piece from this cell the way d (set at both ends) */
    uint8_t via[PCB_CELLS];                     /* a via's net + 1, 0 none */
} pcb_copper;

typedef struct {
    pcb_board b;
    pcb_copper c;
    pcb_copper hist[PCB_HIST];                  /* the copper before each move */
    int nh;
    uint16_t joined;                            /* bit n: net n's pads all joined */
    int length, vias, cost;
    int moves;
} pcb_game;

int  pcb_parse(pcb_board *b, const char *text);         /* 0: not a level */
void pcb_text(const pcb_board *b, char *out);           /* PCB_TEXT bytes */
int  pcb_next(const pcb_board *b, int cell, int way);   /* the cell that way, -1 off the board */
int  pcb_pad_at(const pcb_board *b, int cell);          /* the pad's index there, -1 none */
int  pcb_pad_on(const pcb_board *b, int pad, int layer);   /* 1: that pad has copper on that layer */
void pcb_begin(pcb_game *g);                            /* the bare board (the pads alone) */
/* can net lay a trace piece on layer from cell the way way? PCB_OK or why not (the cell beyond already the net's own
 * copper is fine: joining it) */
int  pcb_check(const pcb_game *g, int net, int layer, int cell, int way);
int  pcb_check_via(const pcb_game *g, int net, int cell);
/* a stroke, one move (one undo): cells[0] must be the net's copper on that layer (a pad, a trace, a via); each next
 * cell one step on. Laid as far as it can go: the new pieces laid (0: nothing, no move; steps along the net's own
 * pieces go but are not new). */
#define PCB_TOKEN 256                           /* a move's longest text, and its end (a solution's) */
int  pcb_route(pcb_game *g, int net, int layer, const int16_t *cells, int n);
int  pcb_via(pcb_game *g, int net, int cell);           /* 1: dropped (a move) */
/* rip up: the trace through that cell on that layer, from it both ways to the nearest pad, via or junction (a move) */
int  pcb_rip(pcb_game *g, int layer, int cell);
int  pcb_rip_net(pcb_game *g, int net);
int  pcb_undo(pcb_game *g);
int  pcb_joined(const pcb_game *g, int net);
int  pcb_solved(const pcb_game *g);
int  pcb_stars(const pcb_game *g);                      /* 0 unsolved, 1..3 */
int  pcb_script(pcb_game *g, const char *moves);        /* 0: a bad move */

/* helpers */
extern const char *const pcb_part_names[PCB_PART_KINDS];   /* "none", "dip", "soic"... (the level text's part kinds) */
int  pcb_way(const pcb_board *b, int from, int to);     /* the way from a cell to a next one, -1 not next */
void pcb_cell_name(const pcb_board *b, int cell, char *out);   /* "e5" (4 bytes) */
int  pcb_stars_of(int cost, int par);                   /* the stars of a solved board of that cost */
/* a stroke not laid yet (the finger's draft): how many of its steps would go (0..n-1); *why: the first refused
 * step's reason, PCB_OK if all go */
int  pcb_check_stroke(const pcb_game *g, int net, int layer, const int16_t *cells, int n, int *why);
/* the ratsnest: for each net not joined, the shortest links (as the crow flies) between its pieces holding a pad, a
 * tree joining them all (Prim); an end is any copper of its piece (a pad, a trace's tip, a via), la/lb its layer.
 * out: PCB_AIRWIRES at most; the count */
typedef struct { int16_t a, b; uint8_t la, lb, net; } pcb_airwire;
int  pcb_airwires(const pcb_game *g, pcb_airwire *out);
/* the same rules on bare copper (the solver, the tests): no history, no counts */
int  pcb_check_cu(const pcb_board *b, const pcb_copper *c, int net, int layer, int cell, int way);
int  pcb_check_via_cu(const pcb_board *b, const pcb_copper *c, int net, int cell);
int  pcb_route_cu(const pcb_board *b, pcb_copper *c, int net, int layer, const int16_t *cells, int n, int *steps,
                  int *why);                            /* the pieces laid; *steps: the steps gone */
int  pcb_rip_cu(const pcb_board *b, pcb_copper *c, int layer, int cell);
int  pcb_length_cu(const pcb_board *b, const pcb_copper *c);

#define PCB_LEVELS 48
#define PCB_CHAPTERS 6
extern const char *const pcb_levels[PCB_LEVELS];        /* pcbroute_levels.h */
extern const char *const pcb_solutions[PCB_LEVELS];     /* pcbroute_levels.h: the designer's best of each, a script */
int  pcb_level(pcb_game *g, int level);                 /* 0: none */

#endif
