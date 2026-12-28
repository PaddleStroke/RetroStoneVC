/*
 * Free Cells in RetroStone Board, for one player (the rules: freecells_rules.c, freecells.h; the table, the finger, the
 * hint and the win: solitaire_ui.h). The four free cells and the four foundations in a row at the top, the eight
 * columns under them. A tap sends a card or a run to its best place (a foundation, a column, an empty column, a free
 * cell), a quick second tap only to a foundation; a drag carries a run where it is dropped. A new game deals a
 * numbered deal at random (1 to 32000); the bar shows its number by a small card back, then the moves; the hint is
 * the shell's tool.
 * Levels: 150 deals of our own in six chapters (freecells_levels.h, made and proved winnable by tools/freecells_gen.c),
 * the level screen's die for a deal at random; the stars count the hints and undos (solitaire_ui.h).
 * MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
 */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "cards.h"
#include "games/freecells.h"
#include "games/freecells_levels.h"
#include "games/solitaire_ui.h"
#include "shell.h"

static solrec G;
static solui U = {.R = &fc_rules, .rec = &G, .deck = DECK_FRENCH, .waste_fan = 1, .down_step = 0.13f,
                  .up_step = 0.4f, .pile = -1, .made_bar = -1};
static int dealing;

/* ---- the table --------------------------------------------------------------------------------------------------- */
static void place(solui *u, box b)
{
    soltable t = solui_table(u, b, 8, 2.4f, 15);
    float w = t.w, gap = fminf(0.3f * w, (b.w - 1.1f * w - 7 * t.pitch) / 2);   /* the cells and the foundations a
                                                                                 * little apart */
    for (int i = 0; i < FC_PILES; i++) {
        solspot *s = &u->at[i];
        int col = i < FC_CELL ? i : i - FC_CELL;
        s->x = t.x0 + col * t.pitch + (i >= FC_CELL ? (col < 4 ? -gap : gap) : 0);
        s->y = i < FC_CELL ? t.cy : t.ty;
        s->fan = i < FC_CELL ? SF_COLUMN : SF_PILE;
        s->room = t.room;
        s->first = 0;
    }
}

static void layout(box b)
{
    U.b = b;
    place(&U, b);
}

static void begin(void)
{
    solui_new(&U);
    dealing = 1;
}

static void start(int level)                    /* a designed level (freecells_levels.h) */
{
    uint8_t deck[52];
    int v = solui_level(fc_levels, FC_LEVELS, level, deck, 52);
    fc_deal_cards(&G, v, deck);
    begin();
}

static void start_random(int v)                 /* the level screen's die: a deal at random */
{
    (void)v;
    fc_new(&G, 1 + ui_random(FC_DEALS));
    begin();
}

static int status(void) { return fc_won(&G.pos) ? GS_WIN0 : GS_PLAY; }
static int turn(void) { return 0; }
static int busy(void) { return dealing || solui_busy(&U); }

static int undo(void) { dealing = 0; return solui_undo(&U); }

static int script(const char *s)
{
    int ok = fc_script(&G, s);
    solui_calm(&U);
    dealing = 0;
    solui_check_win(&U, ui_ms());
    return ok;
}

static void draw(void)
{
    if (dealing) {
        dealing = 0;
        solui_deal(&U, U.b.x + U.b.w / 2, U.at[FC_CELL].y, 22);
    }
    solui_draw(&U);
}

static void press(float x, float y) { solui_press(&U, x, y); }
static void motion(float x, float y) { solui_motion(&U, x, y); }
static void release(float x, float y) { solui_release(&U, x, y); }

/* ---- the shell's pictures ---------------------------------------------------------------------------------------- */
static void bar(int player, box b)
{
    (void)player;
    solui_bar(&U, b, (int)G.seed);
}

static int level_stars(void) { return solui_stars(&U); }
static int score(void) { return G.moves; }

static void token(int player, int size, uint8_t *rgba)
{
    (void)player;
    solui_token(size, rgba, CARD(SUIT_CLUBS, RANK_QUEEN), CARD(SUIT_DIAMONDS, RANK_JACK));
}

/* two free cells, one of them holding a card; three columns of runs under them */
static void thumb(int v, int size, uint8_t *rgba)
{
    (void)v;
    memset(rgba, 0, (size_t)size * size * 4);
    const float w = 0.25f, top = 0.2f;
    static const int c0[] = {CARD(SUIT_SPADES, 12), CARD(SUIT_HEARTS, 11)},
                     c1[] = {CARD(SUIT_DIAMONDS, 13), CARD(SUIT_CLUBS, 12)},
                     c2[] = {CARD(SUIT_CLUBS, 7), CARD(SUIT_HEARTS, 6)};
    int pw = (int)(w * size), ph = (int)(pw * 1.4f);
    uint8_t *place = malloc((size_t)pw * ph * 4);
    const uint8_t edge[4] = {246, 238, 220, 60};
    if (place) {                                /* the empty cell: a faint place */
        art_roundrect(pw, ph, 0.075f * pw, edge, place);
        art_blend(rgba, size, size, place, pw, ph, (int)(0.17f * size - pw / 2.0f), (int)(top * size - ph / 2.0f));
        free(place);
    }
    cards_paint_at(rgba, size, DECK_FRENCH, CARD(SUIT_DIAMONDS, 4), 0.5f * size, top * size, pw);
    cards_paint_at(rgba, size, DECK_FRENCH, CARD(SUIT_CLUBS, RANK_ACE), 0.83f * size, top * size, pw);
    solui_paint_column(rgba, size, DECK_FRENCH, 0.17f, 0.6f, w, 0, c0, 2, 0, 0.17f);
    solui_paint_column(rgba, size, DECK_FRENCH, 0.5f, 0.6f, w, 0, c1, 2, 0, 0.17f);
    solui_paint_column(rgba, size, DECK_FRENCH, 0.83f, 0.6f, w, 0, c2, 2, 0, 0.17f);
}

/* a level's tile: its deal on the table */
static void level_thumb(int level, int size, uint8_t *rgba)
{
    static solrec r;
    uint8_t deck[52];
    int v = solui_level(fc_levels, FC_LEVELS, level, deck, 52);
    fc_deal_cards(&r, v, deck);
    solui_level_thumb(&U, place, &r, 1.35f, size, rgba);
}

static const game freecells_game = {
    .id = "freecells", .order = 330, .variants = 1,
    .thumb = thumb, .token = token, .start = start, .layout = layout, .draw = draw,
    .press = press, .motion = motion, .release = release, .undo = undo, .turn = turn, .status = status,
    .bar = bar, .script = script, .busy = busy, .players = 1u << 1, .view = VIEW_OPEN,
    .tools = 1, .level_stars = level_stars, .score = score,
    .level_thumb = level_thumb,
    .levels = FC_LEVELS, .chapters = FC_CHAPTERS, .start_random = start_random,
};
REGISTER_GAME(freecells_game)
