/*
 * Bud to Bud's pen (sprouts_ink.c): the drawing itself, on a sheet of INK_W x INK_H units, for a position of the rules
 * (sprouts.h). No SDL. The rules never read it; it always follows them:
 *   - any move the rules allow gets a stem that crosses nothing (ink_draw), near the way a finger went when there is one;
 *   - a finger's rough curve is read as the move it means (ink_trace_*): the way through the free paper that stays
 *     nearest to it, whatever lines it brushed over;
 *   - the drawing then relaxes (ink_relax): stems straighten and spread, the spaces where one can still draw swell, the
 *     closed ones shrink. Nothing ever moves so far in a step that two lines could cross.
 * How a stem was drawn goes in the note after the move (ink_note): '~', or '<' / '>' when the stem cuts its face (the
 * sheet's edge on its left / on its right), then points two characters each. Read back, the same stem comes out.
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#ifndef SPROUTS_INK_H
#define SPROUTS_INK_H

#include "games/sprouts.h"

#define INK_W 1000.0
#define INK_H 1300.0
#define INK_POINTS 72                           /* a line's own points, at most */
#define INK_WAY 24                              /* points of a note, at most */
#define INK_STEPS 160                           /* ink_relax()'s steps after a move */

typedef struct { double x, y; } ink_pt;
typedef struct { int n; ink_pt p[INK_POINTS]; } ink_line;   /* between its two buds, from dart 2 l's */
typedef struct {
    ink_pt bud[BUD_SPOTS];
    ink_line line[BUD_LINES];
} ink;

void ink_new(ink *k, int buds);
/* draws the move `note` (one bud_play() takes) from position p into the drawing k of p: k becomes the next position's.
 * 0: not a move. */
ink_pt ink_at(const ink *k, const bud_pos *p, int line, int i);     /* a line's points, its buds included: 0 .. n + 1 */
int  ink_draw(ink *k, const bud_pos *p, const char *note);
/* moves the whole drawing k of position p towards its rest: the steps from .. to - 1 of the INK_STEPS after a move */
void ink_relax(ink *k, const bud_pos *p, int from, int to);

/* a finger drawing from bud `from`, sample after sample (points of the sheet) */
typedef struct ink_trace ink_trace;
ink_trace *ink_trace_new(const ink *k, const bud_pos *p, int from);
void ink_trace_free(ink_trace *t);
void ink_trace_to(ink_trace *t, double x, double y);
/* the legal way so far, from the bud to the finger, smoothed: its points (at most cap); *off: how far the finger is from
 * its end */
int  ink_trace_way(ink_trace *t, ink_pt *out, int cap, double *off);
/* the stem if it ended at bud `to` now, as a note (64 characters): 1, or 0 when no way leads there; *off: the farthest
 * the finger was from it */
int  ink_trace_note(ink_trace *t, int to, char *note, double *off);
/* that note drawn in *out: what ink_draw() makes of the trace's drawing, quicker (the paper is cut already) */
int  ink_trace_draw(const ink_trace *t, const char *note, ink *out);

/* some faces (a bit each) in triangles, for filling them: six numbers each in xy, its face in face; how many (at most
 * cap) */
int  ink_fill(const ink *k, const bud_pos *p, uint32_t faces, double *xy, uint8_t *face, int cap);

#endif
