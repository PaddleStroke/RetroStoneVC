# RetroStone Board

Board games for two players on one device, in **one app**: chess, draughts, reversi, four in a row, nine men's
morris, go. Plain C + SDL2 (not the RetroStone VC SDK: board games want the screen's full resolution). Windows
`.exe` now, Android later (the same SDL2 code, the Arcade app's Android build).

```
make -f apps/boardgames/Makefile                 # build/boardgames/host/retrostoneboard (Linux)
make -f apps/boardgames/Makefile test            # every game's rules test
make -f apps/boardgames/Makefile shots           # build/boardgames/shots/*.png
make -f apps/boardgames/Makefile win64           # dist/windows/RetroStoneBoard.exe
```

`EDITION=boardfree` builds **RetroStone Board Free** instead of the paid app (see "The free edition");
`GAMES="chess go"` builds only these games; `B=build/boardgames-go` another build directory (parallel work). A game
built on another one's rules names them in the Makefile (`NEEDS_chesspuzzles := .../chess.c`), so `GAMES="id"` alone
links. `DEMO=1` adds `tests/levels_demo.c` (five tiny games: the level screen, the keys, the score,
the solved puzzle's card, levels with random play; never shipped).

## The pieces

| | |
|---|---|
| `src/shell.c` `shell.h` | the app: the menu, the variant picker, the players' bars, the game's header (back, its name, i: the rules), the buttons (undo, flip, face to face), the end-of-game card, the level screen, the picture mode. Everything the games share, written once. |
| `src/save.c` | what the app keeps between two runs (`ui_save_get` / `ui_save_set`): one small file on the device (see "What the app keeps"). |
| `src/edition.h`, `tools/gen_edition.py` | the edition: the paid app, or RetroStone Board Free (see "The free edition"). |
| `src/art.c` `art.h` | the pictures, drawn by code at the screen's resolution: shapes (`art_fig`; strokes `art_band`, arrow heads `art_head`, one-colour styles `art_flat`, a figure into a picture `art_fig_blend` / `art_fig_paint`), the house pieces (`art_piece` for chess, `art_counter` for discs, go stones, draughts men and kings, `art_die`), the wooden boards (`art_board_n`), carved holes (`art_recess`), inlaid tiles (`art_inlay`), the dice games' felt (`art_felt`) and cups (`art_cup`), tinted shapes in a picture (`art_tint_rect`, `art_roundrect_put`), the house inks (`ART_INK`, `ART_PALE`), a steady hash (`art_hash`), a flat piece and its shadow in a thumbnail (`art_flat_put`), icons. |
| `src/cards.c` `cards.h` | the card and tile kit: the house's decks drawn by code (and a game's own, `cards_deck_add`), a texture cache, cards drawn and moved, hands, piles (see "Card and tile games"). |
| `src/cards_italian.c` | the Italian pack of 40 (`DECK_ITALIAN`), drawn by code. |
| `src/cards_spanish.c` | the Spanish pack of 40 or 48 (`DECK_SPANISH`), drawn by code. |
| `src/cards_families.c` | the family deck's animals (`games/families_deck.h`, `fam_deck()`: a deck of the kit's own), drawn by code. |
| `src/cards_table.c` `cards_table.h` | the shared card table (prefix `ct_`): what card games draw round their cards, written once (see "Card and tile games"). |
| `src/sound.c` | the sounds, made by code: `ui_sound(SND_MOVE / CAPTURE / PLACE / DROP / CHECK / END / TAP / DENY)`; `snd_play_own()`: a game's own samples in the same mix. |
| `src/text.c` `text.h`, `help/<lang>/<id>.txt`, `tools/gen_text.py` | the texts: each game's rules (the ? button) and name (the menu card) in 22 languages (the newest 20 board games: English so far), the device's language; Noto Sans CJK (and DejaVu Sans for the letters it lacks) cut down at build time to the characters used, drawn with stb_truetype. `help/<lang>/_app.txt`: how the app plays (Settings, How to play). |
| `src/ai.c` `ai.h` | the AI kit, without SDL: alpha-beta (`ai_ab`, `ai_expecti` with dice), Monte Carlo tree search (`ai_mcts`, hidden hands too), the levels' budgets (see "Bots"). |
| `src/bots.c` `bots.h`, `src/ai_worker.c` | the bots' registry (`REGISTER_BOT`) and the worker thread that runs one while the screen draws (see "Bots"). |
| `src/games/<id>.c` | a game: its board on the screen, its input; registers itself (`REGISTER_GAME`). |
| `src/games/<id>_rules.c` `<id>.h` | its rules, without SDL (tested by `tests/<id>_test.c`). Chess: `chess.c` / `chess_ui.c`, `tests/perft.c`. |
| `src/games/<id>_bot.c` | its bot, if it has one (`REGISTER_BOT`; tested by `tests/ai_<id>_test.c`). |

## A game (the house rules)

One look across the app, like the Arcade games' house kit:

- **Players** 0 and 1. Player 0 moves first and sits at the bottom (unless flipped). Their colours are the house's
  ivory and ebony (`art_player[]`), whichever plays first by the game's tradition (reversi: ebony first).
- **More players, or one**: `players` (bit n: n can play; ludo `1 << 2 | 1 << 3 | 1 << 4`) makes the picker ask how
  many; the game reads `ui.players` in `start()`. Players 2..5 are red lacquer, jade, amber, lapis (`art_player[]`,
  pieces, counters and dice all follow). `home(player)` says where each one sits (a point of the board, 0..1): their
  bar goes on that side, top or bottom; `gs_win(player)` / `gs_winner(status)` for the status. One player (a puzzle,
  a code to find): `GS_WIN0` solved, `GS_WIN1` failed; the shell hides flip and face to face. `players_usual`: the
  count the picker offers first (tarot 4; else two if it can, else the fewest).
- **Sharing the win**: `winners()` (optional) gives the players who share it once the game is over (bit n: player n):
  partners (pachisi, belote: both of the team), a tie for the best score (`GS_DRAW`: the tied players). The end card
  stands them all in gold light together (a draw: standing, no gold) and lays the others down, dimmed; their bars all
  glow. The status stays `gs_win(any winner)` or `GS_DRAW`. Without it: `gs_winner(status)` alone (a draw: everyone
  stands).
- **The menu's sections**, one tab each (a picture: a jigsaw piece, a grid and its pencil, a man, a knight, a die, a
  card, a question; tap, swipe sideways or the arrow keys): puzzles (the casual ones; peg solitaire too), logic (the
  logic grids and the number puzzles), strategy, chess family, dice & race, cards & tiles (the patiences too), guessing
  games (their names in `help/<lang>/_menu.txt`, a line each by section number, over the games). The shell's
  `SECTION_OF` table files a game by its id (unlisted: strategy); in Puzzles and Logic the games go in the table's
  order, in the other sections by `order`. The section numbers never change (the tab and the stats are kept by them):
  a new one takes the next number, `SEC_SHOWN` places its tab. `--tab n` (a section number) in the picture mode. The
  tabs make one row: centred when they all fit, else at least `TAB_MIN` times as wide as high, the row scrolling
  sideways (dragged, flung, the mouse wheel; the tab chosen slid into view), half a tab and a fade at an edge with
  more past it.
- **The app's pages** (`src/pages.c`, `pages.h`): a ribbon at the bottom (a rail at the left on a wide screen) with
  Stats, Games and Settings, each page its big title (`text_title`: bold capitals, condensed). Games (the start page)
  is the menu: the day streak at its top left (a tap: Stats), a search at its top right (`SDL_StartTextInput`: the
  soft keyboard; the games' names in the language, folded by `text_fold`: no accents, small letters; every tab's
  finds, by section). Settings: Support us (Leave a review `REVIEW_URL`, Leave a tip: the store's tips,
  `iap_tip_*`, else `SUPPORT_URL`, else no row; Star on GitHub `SOURCE_URL`; Report a problem `REPORT_URL`; all from
  the .conf, `tools/gen_edition.py`), Appearance (light, dark, as the device: `shell/theme`), Language (the device's
  or one of the 22, switched at once: `shell/lang`), Gameplay (the screen kept on `shell/awake`, the sound
  `shell/mute`), System and legal (`help/<lang>/_privacy.txt`, `_terms.txt`, `_licences.txt` in the rules page's
  look), the version. Stats (`src/stats.c`): the week, today, the level, the XP, the sections' progress, the
  achievements. The words: `help/<lang>/_ui.txt` (a line a string, in pages.c's `U_*` order), the languages' own
  names `help/en/_langs.txt`. The theme colours the pages, the menu and the rules page (`TH`), never a board.
  Picture mode: `--page stats|settings`, `--theme light|dark`, `--search "words"`, `--stats-demo`, `--tips-demo`.
- **XP and the streak** (`src/stats.h`): a level solved 10 + 5 a star the first time, then 5 a star gained; a puzzle
  at random 10 + 5 a star; a game finished 5, won by a person against the device 20 more a bot level (1..3); an
  Arcade game (the RetroStone app) 5 for a session of 30 s or more (`stats_finish`: the day counts, the game counts
  as played), 20 for a new best score (`stats_award(STATS_ARCADE, 20)`). A day counts once a game or a level is
  finished; a game ends in the
  stats once (an undo and the same end give nothing more); the device playing alone counts for nobody.
- **The picker's names** (optional): `help/<lang>/<id>_variants.txt`, a line a picker card in its order (no title
  line: the first line names card 0), shown in cream under each card's picture, shrunk or split in two lines to fit
  (two axes: the sizes' names, then the levels'; a game of levels: its random play's variants). An empty or missing
  line in a language: the English one; no file: the pictures alone.
- **Wood**: every board is the house wood (`art_board_n`: checkered squares, or one plain plank with lines drawn on
  it), in its walnut frame, on the shell's green table. The shared headers draw the boards of a kind: `grid.h` (go's
  points; `grid_lines` and `grid_ink` for any plank ruled in squares: makruk, shogi), `lines.h` (lines and points,
  square or wider than tall, `lines_arc` for round lines: morris, alquerque, fanorona, surakarta), `palace.h`
  (xiangqi, janggi), `dicecup.h` (the felt's dice games), `paper.h` (the pencil games' squared paper and crayons); inlays and hops are `art_inlay`, `ui_ease`, `ui_hop`.
- **Pieces** from `art.c` (`art_piece`, `art_counter`), with `ui_shadow()` under the standing ones and
  `ui_shadow_flat()` under the flat ones (discs, stones, men); `ui_flat_at()` draws a flat piece with its shadow,
  faded or turned round.
- **Marks** from the shell: `ui_mark_last` (the last move), `ui_mark_select` (and `_round` for round holes and
  points), `ui_mark_dot` (where a piece can go: a dark dot in a thin cream rim, readable on light wood, dark wood and
  a dark point), `ui_mark_ring` (a capture), `ui_mark_glow` (danger), `ui_mark_gold` (a success: a mill, a winning
  line; `ui_mark_gold_a` fainter, a light coming or pulsing).
- **The first move** of a game people do not know: the white glove of `games/ghosthand.h` shows it (a tap, a tap that
  looks and one that plays, a drag), and never comes back once a person has made it. No other demonstration.
- **Numbers**: `ui_number()` (cream or dark), `ui_number_rot`, `ui_number_signed`; `ui_number_ex` in any colour and
  alpha, regular or bold, set tight (a number in a cell); `ui_number_w` its width. `ui_number_table` for digits on
  the table itself (beside the board, not on it): cream on the dark theme's green, the dark ink on the light theme's
  ivory; `ui_table_ink()` that colour, for the game's own marks there.
- **The bars**: `ui_bar_count(box, piece, n)` for a small piece and how many (the pieces taken; 0 shows nothing),
  `ui_bar_number` the same showing 0 too, the piece optional (a move counter; it returns the x after the number).
  `ui_bar_box(player, &upside)`: where a player's bar is (something flying to it). `ui_bar_fit(box, counts, n,
  buttons)`: counts (`ui_count`: a small picture or NULL, a number) and room for round buttons at the right end, fitted
  to a narrow bar (the first picture goes, then all is set smaller); it returns the buttons' size, `ui_bar_spot` each
  one's centre. `ui_bar_wins(box, piece, won, goal)`: a match's rounds or points won, in the game's own piece beside the
  token, those still to win dim (`ui_bar_win_at`: where one of them is). `ui_bar_countdown(box, left)`: the turns left before a draw (an hourglass, the number) at the bar's
  right end; it returns the room left of it. `ui_tokens_changed()`: `token()` now paints other pictures (banqi's
  colours, given at the first flip).
- **Buttons** of a game's own (on its table, in its bar): `ui_button(cx, cy, d, ICON_*, how)` the shell's disc with
  one of its icons (`ICON_TICK` done, `ICON_ARROW` next, `ICON_HINT` a lamp, `ICON_DEVICE`...), or
  `ui_button_paint(cx, cy, d, paint, kind, k, how)` with the game's picture (a painter: `paint(kind, size, rgba)`, k
  of the disc across; the shell makes it at the size shown and keeps it). `how`: `UI_LIT` (a gold light: press me),
  `UI_DIM` (not now), `UI_ON` (the gold disc: a mode on, the action ready), `UI_IVORY` (an ivory medallion, a picture
  in its own colours), `UI_TINT` (a white picture tinted cream), `UI_UPSIDE` (the top player's). `ui_button_hit` for
  the finger; `ui_button_pic` paints one into a thumbnail. No walnut knobs, no copies of the disc.
- **Dice** from the shell: `ui_dice_throw` / `ui_dice_show` (a player's dice, up to `UI_MAX_DICE` in a row; `_each`:
  a colour each, backgammon's opening), `ui_dice_draw`, `ui_die_at` (one die at rest: waiting to be thrown, a past
  throw), `ui_random`. Dice laid out by the game itself (kept, set aside, under a cup), one at a time: `ui_die` (turned,
  lifted, faded, darkened) and `ui_die_thrown` (tumbling `UI_DICE_MS`, then at rest); `ui_die_tumble` the same motion
  for a lot of the game's own (Ur's pyramids, pachisi's cowries); `art_die_blend` a die in a picture (a thumbnail).
- **Nothing copied**: anything two games would draw the same way belongs in `art.c` or the shell, not in each game.
- **The end waits**: `busy()` says the last move still animates; the shell shows the end of the game after it.
- **The end card**: once the game is over and its last move has landed, the shell plays the end, shows the final
  position a moment (900 ms), then its card over the board: the winners' tokens standing in gold light (`winners()`),
  the others lowered and dimmed; a score (`score()`); a solved puzzle's stars. A tap hides it. A finger still down
  when it appears is nobody's until it lifts (its moves and its lifting reach neither the card nor the game).
  A solved puzzle's stars card is big (0.7 of the screen's short side), centred on the board, and stays until its
  replay or next button (or undo): no tap hides it, and the game hears nothing meanwhile but its tools (`ui_tool`).
  Solved by a drag with the finger still down, the game gets that finger's release at once, where it solved it.
  `ui_over()`: 1 while it shows (this frame). A game with a final table (its rounds' scores) draws that table inside
  the card instead of on its own table: in `draw()`, while `ui_over()`, `box r = ui_end_room(w, h)` asks for a room w x
  h pixels; the shell veils the table, draws the card (opaque) grown round the result (the tokens above the room in
  portrait, on its left on a wide table) and returns the room (smaller when the screen is short: fit the table to
  `r.w` x `r.h`). Ask once a frame, as the last thing `draw()` draws. `ct_summary()` / `ct_summary_in()` do it by
  themselves. A `VIEW_HIDDEN` game that does not ask gets its table veiled whole under the usual card.
- **No text on the board** (pictures, and `ui_number()` for scores and counts). The words are in the rules page only:
  `help/en/<id>.txt` (the first line the game's name, then the rules: `# ` headings, `- ` list items, paragraphs),
  translated in the 21 other languages (`help/<lang>/<id>.txt`; a missing one shows the English). A game that truly
  needs a few words in play (tarot's bids) keeps them in `help/<lang>/<id>_words.txt` (a title line for the
  translators, then a word a line, in all 22 languages): `text_word(key, i, ...)` reads line i, `ui_word(key, i, px,
  maxw, rgb, &w, &h)` gives it as a texture fitted to a width (kept by the shell). Tarot's `tarot_bids.txt` is the
  first such file.
- **Characters on pieces and tiles** (xiangqi, shogi, mahjong, word tiles): add them to `help/glyphs.txt`; draw them
  with `text_glyph`. Noto Sans CJK draws them, DejaVu Sans the ones it lacks (Ą Ł Ş Є...), in every language.
- **Tap, or drag**: every move can be made with taps alone; a tap on something not allowed: `SND_DENY`.
- **The game's header**: at the top of the screen (portrait: above the top player's bar; landscape: the side column's
  top), back at the left, the game's name (`text_title`), i (the rules) at the right. Back (Esc, Android's Back too)
  goes to the game's new game screen (its picker, its level screen; a game without choices: its one card), the game
  in progress kept: the gold play button at that screen's top right (or the menu's card) picks it up; another count
  of players or another seat there leaves it. Back again: the games. The bottom row holds only undo, flip, face to
  face and the game's tools (up to six in all, one row, centred; more tools: a row of their own above the bottom
  bar). The new game button is gone (`N` still starts one).
- **Face to face** (`ui.f2f`): pieces that have a top and a bottom are drawn turned round for the top player
  (`ui_upside(player)`); the shell turns that player's bar itself.
- **Sounds**: a move `SND_MOVE`, a capture `SND_CAPTURE`, a stone or disc set down `SND_PLACE`, a disc dropped in a
  slot `SND_DROP`. The shell plays the end of the game and the buttons.
- **The board's square**: `layout(box)` gives it (side about 9 * `ui.unit`); the game fits its frame and grid in it.
  Portrait: the top bar at the top of the screen, the bottom bar and the buttons at its bottom, the square in the room
  between. **The whole room** (`fill` 1): `layout(box)` gets all of it, a rectangle (portrait: the bars' width, all the
  height between them; landscape: all the width left of the side column), as the card games' tables;
  `ui_grid_fit(box, cols, rows, frame)` fits a grid of square cells in it, turned a quarter when the cells grow
  (`ui_grid_cell`, `ui_grid_hit`); `art_plank(w, h, fr)` a plain plank of any shape. From `layout()`, a fill board
  tells all it takes (`ui_board_used(x, y, w, h)`, a call a part or one for all; `ui_grid_used(&grid, frame)` for a
  grid as `ui_grid_fit` fitted it): in landscape, narrower than the room by more than a unit, it is laid out again in
  a room cut to that width and centred with the side column, as the other boards (portrait: no change). **Tools** (`tools` n, up to
  `UI_MAX_TOOLS`): the game's own round buttons, laid out by the shell where they cost the board least (portrait: up
  to three at the right end of the bottom bar, more in a row above it; landscape: in the side column); the game draws
  them (`ui_tool(i, ICON_*, how)`, `ui_tool_paint`) and finds them in `press()` (`ui_tool_hit`); `ui_tools_shown(n)`
  the first n only. **Trays** (`ui_trays_place`, `ui_trays_slot`, `ui_trays_hit`): a two-player board placed in the
  room with a tray by each player's side (above and below it, or beside it) for the pieces they hold or took (dara,
  jungle, xiangqi). **The loupe** (`ui_loupe_small`, `ui_loupe_at`, `ui_loupe_begin` / `ui_loupe_end`): cells small for
  a finger shown magnified beside it while it is down (go 19 x 19, hex, word tiles).
- **The game's pictures for the shell**: `thumb(variant, size)` (the menu's card, -1, and the picker's cards),
  `token(player, size)` (the bars, the end-of-game card: a piece of that player).
- **Undo** goes back one move (all the way to the start; `.undo = NULL`: a game without undo, no undo button: Falling
  Notes, Map Quiz), **status** says who won, **turn** who moves,
  **can_pass / pass** if the game has a pass (go), **bar** what a player's bar shows (pieces taken, a score),
  **script** plays moves in the game's own notation (the screenshots, the tests).
- **Keys** (optional `key(k)`): a key pressed in the game (once, not its repeats) that the shell does not use itself
  (Esc, Back, M, H, F1, U, Backspace, F, T, N are the shell's): the arrows for a push puzzle. Never while the rules
  page or the hand-off cover is up, nor on another screen. No game watches SDL's events itself.
- **A score** (optional `score()`, one player): the end card shows it in big digits beside the token (the final
  score, the moves a puzzle took).
- **A puzzle solved** (one player, `level_stars()`, with levels or without): the end card shows the stars popping in,
  the moves (`score()`) beside `par()` (optional: the fewest moves; 0 not known) after a flag, a replay button (the
  same puzzle: the shell gives `start()` the random state it had) and a next one (a new puzzle of the variant; the next
  level). `ui_par_stars(moves, par)`, `ui_logic_stars(hints, mistakes)`: the house's rules for stars.
- **Variants on two axes** (`axes` {sizes, levels}, variant = size * levels + level; `axis_pic[2]` optional): the
  picker shows the sizes above a row of the levels (by default as many ebony stones) instead of a card each.
- **The first variant** (optional `variant_first`): the one the picker offers before one is chosen (0: the first;
  Havannah 1, its board of 8; a game of levels: its random play's).
- **Time** (`ui_ms()`): the clock for animations, never `SDL_GetTicks` (the picture mode has its own). `ui_real_ms()`:
  the real time, for a game's own clock (the replay jumps it where the game was off the screen, or covered: the rules
  page, a panel, the hand-off's cover). `ui_play_ms()`: `ui_ms()` less the time away or covered, for a simulation or a
  clock stepped from a start time (Pull the Pins, Fruit Drop). `ui_covered()`: 1 while an overlay covers the game.
  `ui_replaying()`: 1 while a game kept from the last run is played again from its record, silently: a setting the
  game turns as it is played is already as the record left it, don't turn it again. The replay draws its frames only
  where the record had them (and every 50 ms while `busy()`), so input gating uses `ui_ms()` arithmetic (an
  animation's end time), never a flag cleared in `draw()`.
- **Secret hands in some games only** (optional `hidden()`): asked at each hand-off instead of `VIEW_HIDDEN` (Durak
  with open hands).

## Levels

A game of designed levels (Logic Gates, Box Pusher) declares them; the shell then shows its **level screen** instead
of the picker, and keeps the progress.

- `levels` (how many), `chapters` (split evenly; or `chapter_of(level)`, never going down, for uneven ones), optional
  `chapter_icon(chapter, size, rgba)` (a tab's picture; else its number; a wide tab shows both), optional
  `level_thumb(level, size, rgba)` (a tile's picture; else its number), `level_stars()` (the level solved: 0..3; NULL:
  no stars), `levels_open` (the unsolved levels open at once; 0: 3). A build for testing opens every level: the
  Android debug APK (debuggable; never a release), the desktop with `BG_ALL_LEVELS=1`.
- The screen: back at the top left (to the games), the stars won at the right (left of the gold play button while a
  level is in progress: it picks it up), the chapters' tabs (the menu's), then the chapter's
  levels as tiles right under the tabs, numbered from the first level to the last (a second chapter of 25: 26..50):
  solved in gold with their stars, open in the house's wood, locked in dim walnut; the next level to play in gold
  light. A tap on an open tile, a swipe or the arrow keys for another chapter. It opens at the chapter of the level
  last played (else of the first one not solved).
- A tile calls `start(level)` (0..`levels`-1): a new game of that level. Solved is `status()` `GS_WIN0`: the shell asks
  `level_stars()` and keeps the best (`ui_level_best(level)` reads it: 0..3, -1 not solved). Its end card shows the
  stars, replay (the same level) and a next button (after the last level: back to the level screen). The header's
  back goes to the level screen (the level in play kept: the gold play button there picks it up).
- The game draws no level grid, keeps no progress, and has no next-level button of its own; it shows its level (a
  chapter's picture and number) and its moves as it likes.
- `ui_star(cx, cy, d, lit)`: the shell's star (gold, or a hollow), for a game's bar.
- **Levels and random play** (optional `start_random(variant)`, the game's `variants` kept): one more tab after the
  chapters, a die: the variant picker under the same tabs, and a card picked there starts `start_random(variant)`;
  `ui.level` tells the game which way it was started (the level, or -1 at random). The end card's next button: a new
  random puzzle of the variant; stars are kept per level only.

## The Arcade tab (the RetroStone app)

The RetroStone app (`apps/android/app-retrostone.conf`, `EDITION=retrostone`, `apps/android/build.sh retrostone`)
also plays the RetroStone VC games, in a last tab with a joystick (`SEC_ARCADE`). Its .conf's `ARCADE=` names the
Arcade's own .conf (`apps/android/app-full.conf`): the tab shows that app's catalogue, every game of `games/` with a
`docs/screenshots/title.png` but the ones the RetroStone .conf's own `ARCADE_HIDDEN` leaves out (bombermole: no title
picture; without `ARCADE_HIDDEN`, the Arcade's `HIDDEN_GAMES`), by name; a new game appears at the next build. Board and Board
Free have no `ARCADE`: no tab, nothing of it built (`src/arcade.c`'s stand-ins).

- **The build** (`Makefile`, the rules at its end): `tools/gen_arcade.py` writes `$(B)/arcade/gen`: each game's card
  (96 x 96 pixels at 1x around the Arcade's card, `apps/launcher/cards`; else the middle of its title screen), its
  name (the Arcade's, as text `arcade_<id>` for `gen_text.py --extra`; a `NAME =` in the game's
  `strings/<lang>.txt` would translate it), `_licences` with the Arcade's components (`gen_credits.py`), and the
  bundle's .conf. `apps/launcher/bundle.mk board-lib` (in `$(B)/arcade/<platform>`) makes the launcher's runtime, its
  catalogue and every game as a module (`modulize.py`) into `libarcade_core.a`, the SDK into `librs.a`, linked as a
  group. `src/arcade_play.c` compiles the Arcade's own SDL frontend (`apps/launcher/src/rsb_sdl.c`, its `main`
  renamed) into the app.
- **The cards** (`src/arcade.h`): each game is a game of the shell's list (`ARCADE_CARD`, registered by the generated
  `arcade_data.c`) with a picture and a name only, so the tab, its cards, the names, the search and the Stats page's
  bar come from the shell as for any game. Its picture: the 96 x 96 at a whole scale (nearest), cut to the card.
- **Playing** (`arcade_play`): a tap on a card runs the game in the app's window and renderer, as the Arcade app runs
  it: the picture on the display's height (an integer scale when it fits, nearest pixels, blurred borders), its touch
  scheme (`apps/launcher/games.cfg`, its drawn buttons), the Arcade's pause and back buttons, pads (players 2-4) and
  keys, the sound; Android turns to landscape (`setRequestedOrientation`) and back to `fullUser` after. Back, Esc or
  the back button: its state is saved and the Arcade tab comes back; a tap on its card resumes it (the play sign).
  Its files sit beside the app's save file: `arcade-<id>.state`, `arcade-<id>.srm` (the best score, `games.cfg`'s
  `best=`), `arcade-review.cfg`.
- **XP and the Stats page**: 5 XP for a session of 30 s or more (`stats_finish(STATS_ARCADE, ...)`: the day counts in
  the streak, the game counts as played: the Arcade bar is games played of all), 20 for a new best score.
- **Sound**: the game's own audio device (32 kHz stereo, the Arcade's); the app's (`sound.c`) is closed meanwhile and
  opened again after (`snd_open`): Android's audio drivers play one device at a time, and the game's was silent.
  The Settings page's Sound switch off (`snd_muted`): the game opens no device.
- **Picture mode**: `--shot out.bmp --size 1280x720 --game arcade_<id> [--at ms] [--pad "START@60 A@120"]
  [--wav out.wav]`: the game started afresh, run `--at` ms (3000) headless, those buttons pressed 6 frames each from
  those frames; `--wav`: the sound it mixed, and its peak (0: silent).

## The free edition

Two apps from the same code, like the Arcade's: **RetroStone Board** (paid, `apps/android/app-board.conf`, the
default) and **RetroStone Board Free** (`apps/android/app-boardfree.conf`; `make ... EDITION=boardfree`,
`apps/android/build.sh boardfree`, `dist/windows/RetroStoneBoardFree.exe`). `tools/gen_edition.py` reads the .conf at
build time into `$(B)/gen/edition.c` (`src/edition.h`: `ed_free`, `ed_free_games`, `ed_free_levels`, the paid app's
name, id and store page; written only when it changes). The paid app shows and plays everything as before.

- **What Free plays**: every game of the Puzzles tab (peg solitaire too), only its first `FREE_LEVELS` levels (40) and
  no random play (no die tab); a puzzle without levels whole. In the other tabs, the games of `FREE_GAMES` (ids, with
  their bots and variants). Changing the list or the number is a .conf change only (an unknown id stops the build).
- **Locked**: a locked game's menu card is dimmed, its picture still seen, a lock on a dark disc at its top right; the
  playable games come first in their tab. A locked level's tile is the dim walnut of a locked level, with the same
  lock. A tap on either (and the next button after the last free level) opens the panel.
- **The panel** (shell.c, `draw_full`): the settings' panel's look; the paid app's icon (`make_icon.py`'s gold frame
  round the table with the knight, the die and the card, drawn by the app's code) and name, two lines
  (`help/<lang>/_full.txt`: a title line for the translators, the two lines, the button's word), a gold button in gold
  light: `SDL_OpenURL("market://details?id=<PAID_APP_ID>")` on Android, `PAID_STORE_URL` when that fails and on a
  computer (the picture mode opens nothing: `store: <url>` on stderr). Its close button, a tap outside or Back close it.
- **Kept apart**: Free keeps its file under its own name (`SDL_GetPrefPath("8BCraft", EXE_NAME)`); on Android it is
  another package. The picture mode refuses a locked game or level (`--game`, `--level`) and `--random`.
- **Unlocked inside the app** (the iPhone and iPad app, `apps/ios`: one free app): the free set is decided at run time
  (shell.c `free_now()`: `ed_free` until the in-app purchase, `apps/common/iap.h`), so a purchase opens everything at
  once; `IAP_PRODUCT` in the .conf names it (`ed_iap_product`). The panel then shows this app's own icon and name,
  `help/<lang>/_unlock.txt` (a title line, two lines, "Unlock everything" with the store's price, "Restore
  purchases"); the unlock is kept as `shell/unlocked` and checked again with the store at each launch. The desktop
  and Android builds sell nothing inside (`apps/common/iap_none.c`): they behave exactly as above.

## What the app keeps

`ui_save_get(key, buf, size)` / `ui_save_set(key, data, size)` (`src/save.c`): small values under keys namespaced by
the game (`"logicgates/x"`; `"shell/..."` are the shell's), up to 4096 bytes each, written as bytes (numbers wider than
a byte little-endian). The shell keeps the sound (`shell/mute`), the menu's tab (`shell/tab`), each game's choice
(`shell/game/<id>`: its variant, the last level played, how many play; the picker then shows that count, and the
variant chosen in gold light; a game of levels with random play: also its random variant and which way it was last
played; a game with a bot: who plays each seat, a byte a seat, 0 a person, else 1 + the bot's level) and each game's
levels (`shell/levels/<id>`: a byte a level, 0 not solved, else 1 + its stars).

- **The game in progress** (`shell/run/<id>/<k>`): its input, played again when the game is opened. A game of designed
  levels gives `stamp()` (a hash of the level's data, kept with it): when a later version changed that level, the
  level starts again instead of taking moves made on another one. Changing a level then needs nothing more. A game
  that gets the hook later says itself which levels changed since the saves without a stamp (Defuse the Bomb:
  `df_was_other`).
  A real-time game with thumbs on the table for minutes gives `snapshot()` instead: its whole position, in `script()`'s
  notation, is kept as it leaves the screen, and no input at all (Ember Puck, `puckduel`).
- **Where**: `board.sav` in `SDL_GetPrefPath("8BCraft", "RetroStoneBoard")`: Windows `%APPDATA%\8BCraft\RetroStoneBoard`,
  Linux `~/.local/share/8BCraft/RetroStoneBoard`, Android the app's own files. `--save DIR` another folder.
- **The file**: 20 bytes (`RSBS`, the version 1, three zeros, the records' count, their length, their CRC-32; little-
  endian), then each record: the key's length (1 byte), the key, the value's length (2 bytes), the value. Written whole
  to `board.sav.tmp`, flushed to the disk, then renamed over `board.sav` (a crash leaves the old file or the new one).
  A file that does not read back exactly (magic, version, length, checksum, records) is ignored, with a line on
  stderr: the app starts afresh, and the next change writes a good file over it. Written only when a value changed.
- **Privacy**: nothing leaves the device. The file holds settings and progress only, no names, nothing about the
  player; the app has no network code.

## Card and tile games

Cards with secrets are played by passing the device round. `view` (`VIEW_OPEN`, `VIEW_HIDDEN`) makes the screen one
player's view at a time, `ui.viewer`'s (`ui_bottom()` too): their hand at the bottom of the table, their bar under it,
the others' bars at the top in turn order (count, score: the game's `bar()`; the player to move in gold light), no flip
nor face to face (they mean nothing here). `layout(box)` gets the table: a rectangle, all the room between the bars.

- **The hand-off**: `ui_handoff(next)` when the device passes. The shell waits for `busy()` (the card played lands),
  then turns the view. `VIEW_HIDDEN` first covers the screen: the table greyed under it, the next player's token big
  in gold light, a "pass the device" picture, a round start button; the game's header over it (back, the rules). Under the
  cover `draw()` runs with `ui.viewer` -1: it must show every hand hidden (backs, or nothing), only what all players
  see (the table, the piles, the scores). Tapping start shows that player's view. A new game covers for
  `turn()`; a game opened again from the menu covers first. `ui_handing()`: a hand-off waits (the shell sends no
  input to the game then). `VIEW_OPEN` (golf): nothing is secret, the view just turns, no cover.
- **Undo never shows another hand**: a `VIEW_HIDDEN` game's `undo()` stops at its last `ui_handoff()` (the player's
  own turn only: keep the history's length then); the shell takes no undo while a hand-off waits. A `VIEW_OPEN` game
  undoes freely and calls `ui_handoff(turn)` after an undo.
- **The kit** (`cards.h`). Cards are a byte: `CARD(suit, rank)` (`CARD_SUIT`, `CARD_RANK`). `DECK_FRENCH` (ace 1 .. king
  13; jokers `CARD(SUIT_JOKER, 0 red / 1 black)`), `DECK_TAROT` (14 a suit: jack 11, knight 12, queen 13, king 14;
  trumps `CARD(SUIT_TRUMP, 1..21)`, `TAROT_EXCUSE`), `DECK_NUMBER` (`NUMBER_CARD(-2..12)`), `DECK_TILES` (colours 0..3,
  1..13, two jokers), `DECK_ACTION` (colours 0..3: 0..9, `ACTION_SKIP`, `ACTION_REVERSE`, `ACTION_DRAW2`; `ACTION_WILD`,
  `ACTION_WILD4`), `DECK_ITALIAN` (`IT_COINS`, `IT_CUPS`, `IT_SWORDS`, `IT_CLUBS`; 1 .. 7, `IT_FANTE` 8, `IT_CAVALLO` 9,
  `IT_RE` 10; `cards_italian.c`; its notation: `games/italian.h`), `DECK_SPANISH` (`ES_OROS`, `ES_COPAS`, `ES_ESPADAS`,
  `ES_BASTOS`; 1 .. 9, `ES_SOTA` 10, `ES_CABALLO` 11, `ES_REY` 12; `cards_spanish.c`; its notation: `games/spanish.h`).
  `cards_pack(PACK_52 / 54 / 32 / TAROT / NUMBER / TILES / ACTION / 40 / ES40 / ES48, out)` and `cards_shuffle(cards, n,
  seed)` have no SDL: the rules deal from a seed (take it from `ui_random()`: tests and pictures repeat), undo replays.
  No letters on the faces: digits, pips, the courts as the house's chess figures in the suit's colour (jack a bishop,
  knight a knight, queen a queen, king a king), aces one big pip, trumps on a gold sun, the excuse a star, jokers a
  jester's cap; under about 52 px a plainer face (the index big). A 6 or 9 alone is underlined.
- **A game's own deck**: `cards_deck_add(&def)` (`{aspect, face(card, w, h, rgba), back(w, h, rgba) or NULL: the
  house's, symbol(suit, size, rgba) or NULL: its suits' signs}`, kept static) gives a deck number for every call below:
  the kit draws, flips, slides and piles its cards with its own shadow, gold light and lift (the families' animals:
  `games/families_deck.h` `fam_deck()`; the hanafuda: `hana_deck()`; Crapette's second pack with a red back; Pairs'
  pictures). Never lay a face over a kit card: give the game its deck, and the kit draws, flips and slides its faces.
- **Drawing**: `cards_draw(deck, card, cx, cy, w, deg, how)` (`CD_DOWN` its back, `CD_RAISED` chosen, `CD_GLOW` a card
  to tap, `CD_DIM` not playable, `CD_FLAT` no shadow), `cards_draw_alpha(..., alpha)` faded; `cards_draw_flip(..., t)`
  (0 back .. 1 face: scale-x); `cards_pile(deck, cx, cy, w, n, top, how)` (`top` `CARD_NONE`: face down; n 0: the empty
  place, in gold light with `CD_GLOW`); `cards_place` an empty place; `cards_aspect(deck)` the height / width. The
  textures are cached by deck, card and width. Pictures: `cards_paint_at` / `cards_paint_turned` (a card in a
  thumbnail), `cards_suit_icon(deck, suit, size)` (a French suit's pip on an ivory disc; an Italian or a Spanish suit's
  symbol; a game's own deck's `symbol`), `cards_token(player, size)` a chip in the player's colour.
- **Hands**: `cards_fan(cx, cy, width, w, aspect, n, arc, spots)` (overlapping when they must, fanned by `arc` degrees),
  `cards_hit(spots, n, w, aspect, x, y)` the top card under the finger; `cards_in` for a card lying straight.
- **Moving a card**: `cards_slide_start(&s, deck, card, A, up0, B, up1, ms, delay)` and `cards_slide_draw(&s)` each
  frame (1 while it moves: hide the card at its destination until then); a flip in place is a slide from A to A.
- **The card table** (`cards_table.h`, prefix `ct_`): what card games draw round their cards, written once.
  - Moving cards: one list, `ct_moves M = {.rest = 300}` (busy that long after each card lands), `ct_slide(&M, deck,
    card, A, up0, B, up1, ms, delay, tag, a, b, sound)` (its index), `ct_hides(&M, tag, a, b)` the cards still on their
    way there (-1: any; leave them out of their place until they land), `ct_show` (unseen at first: a card that waits),
    `ct_after` (drawn once another one has landed), `ct_rest`, `ct_hop`, `ct_until`, `ct_busy` (the game's `busy()`),
    `ct_moving`, `ct_quiet`, `ct_draw(&M)` each frame, `ct_calm` (they land at once).
  - The trick table (`ct_table`, `ct_layout(&T, box, players, viewer, max_hand)`; `T.deck` its cards): the viewer at the
    bottom, the others round the middle in turn order (`ct_draw_seats`, `ct_seat_spot` for what goes beside a chip), the
    trick (`ct_draw_trick`, `ct_gather`, `ct_draw_last`; `who`: each card's player for a lone hand, or NULL), the trick
    pile (`ct_draw_pile`, `ct_on_pile`), the viewer's hand (`ct_fan`, `ct_hand_draw`, `ct_hand_backs` under the cover,
    `ct_hand_hit` / `ct_hand_at`, `ct_deal`, `ct_play`) and the finger (`ct_touch`: a tap raises the card, a second tap,
    its place in the trick or a drag plays it: `ct_touch_hand`, `ct_touch_move / up`, `ct_tap_play`, `ct_lower`,
    `ct_dragged`, `ct_draw_target`). The hand's cards are told apart by their index in the hand as shown, never by their
    byte (a double pack holds two equal cards): `ct_is_raised(&F, i)`, the `CT_HAND_TAG` slides tagged by index. Several
    cards chosen at once (an exchange): `ct_chosen_hows`, `ct_toggle`, `ct_count`. The talon with its turned trump
    across under it: `ct_talon`. An open hand in suit columns at a seat (a dummy): `ct_columns_fit`, `ct_columns`,
    `ct_columns_hit`. The rules' side of trick games is `games/tricks.h` (no SDL).
  - Ready made (`ct_game`: the table, the moves, the finger, the points rising, undo's floor, the last trick shown):
    `ct_game_new / reset / look / draw_middle / draw_hand / draw_last / press_first / press_pile / press_card / release
    / played / float` (Doppelkopf, Schafkopf, Jass, Klaverjas).
  - The others along the top: `ct_others` (`ct_others_layout / x / end / draw / badge`: their fans, chips, counts and
    badges), or its parts `ct_seat`, `ct_seat_x`, `ct_backs` (a small fan of backs), `ct_backs_end`, `ct_label` (their
    chip and count); `ct_drag` (a finger dragging the chosen cards); `ct_bar_cards` (a back and the count in a bar). The
    viewer's hand fitted in a box (`ct_hand`) or along the table's bottom in one or two rows (`ct_rows_layout`,
    `ct_rows_hit`).
  - Pictures kept at the size they are drawn (take them each frame): `ct_token`, `ct_suit`, `ct_disc`, `ct_round`,
    `ct_icon` (tinted), `ct_picture` (a game's own painter: `ct_paint_fig / blend / card / piece / ivory` help paint
    it); `ct_pic(CT_ARROW / TICK / SLASH / MOON / DISC_* / CROSS / BOLT / CYCLE / HIGH / LOW / PAIR / FLOWER / CARD)`
    and the colours `CT_GOLD`, `CT_CREAM`, `CT_RED`; the calls' pictures `ct_call(CT_CALL_CARD / PAIR / FIG / UP / DOWN
    / ACES)`; `ct_button`, `ct_btn` rows (`ct_btn_row`, `ct_btn_hit`), `ct_step` (a stepper), `ct_amount` (a bet),
    `ct_on`, `ct_number` (nil: struck out), `ct_badge`, `ct_badge_plus / pic / icon / yes / no`, `ct_bolt`,
    `ct_red_disc`, `ct_strike`, `ct_pass`, `ct_pass_badge`, `ct_choice`, `ct_card_flat`.
  - The round's summary: `ct_summary(&T, rows, ...)` (`ct_summary_in` over a box) or `ct_panel(x, y, w, h, 255)`
    (opaque; less: a veil) over the dimmed table, rows split by `ct_rule`; `ct_chips`, `ct_total`, the deals played
    (`ct_deal_list`, `ct_dots`); `ct_number_w` a number's width; `ct_bar(b, deck, cards, score)`; points rising
    (`ct_floats`, `ct_float`, `ct_plus`).
  - Patience: `ct_column_steps` (a column fanned down, closer when long), `ct_run` (a run under the finger), `ct_leap`
    (the cards leaping off at a win); the games' rules share `games/solitaire.h`, their screen `games/solitaire_ui.h`.
- Scores below zero: `ui_number_signed`.
- **Golf** (`games/golf.c`) is the example: the view following the player to move, slides and flips (`ct_moves`), a
  round's summary, scores in the bars.

## Bots: playing against the device

Every game for two or more can let the device play some seats, at three levels, while people keep playing over the
board: hot seat, face to face, the hand-off covers between people.

- **The kit** (`src/ai.h`, no SDL): a game fills one adapter (`ai_game`: its state a plain struct copied with
  `memcpy`, its moves as ints, `make`, `side`, `over`, `eval`; optional `unmake`, `hash`, `order`, `noisy`, `chance`;
  for Monte Carlo `players`, `result`, `playout`, `estimate`, `determinise`) and calls a search: `ai_ab` (negamax
  alpha-beta: iterative deepening, PVS, a transposition table, killers, quiescence), `ai_expecti` (the same with dice:
  `chance()`), `ai_mcts` (UCT for any number of players; hidden hands through `determinise()`, which deals what the
  seat cannot see). `ai_level_budget(AI_EASY / AI_MEDIUM / AI_HARD)`: nodes (the deterministic limit), a time cap
  (the safety net: hard about 0.3 s on a PC, 1 s on a phone), a depth, a noise for the easy levels' human mistakes.
  `ai_cancel()` stops a search; `ai_session_seed()` is the shell's seed for this think.
- **A game's bot**: `games/<id>_bot.c` registers it with `REGISTER_BOT(<id>, &bot)` (kept out of the game struct):
  - `think(seat, level, move, cap)` runs on a **worker thread**: it copies the rules state at entry (`<id>_live()`,
    read-only), searches the copy with pure rules functions and the kit, never touches SDL, `ui_*`, sounds, `ui_random`
    or any static of the game's UI, never peeks at what the seat cannot see, and writes its move in the game's own
    notation (the `--moves` / `script()` one). It returns 0 when cancelled or when the seat has nothing to do.
  - `actor()` (optional, main thread): the seat that must act now (bids, passes, discards; -1 nobody); else `turn()`.
  - `play(move)` (optional, main thread): plays the move with the game's animation and sounds, as a tap would
    (`<id>_show()`); else `script()` (instant). 0: refused.
  - `realtime` (optional): a race (slaps): the move is played as soon as it is ready (the bot waits its own reaction
    time inside `think()`), the people's input is never held, and a move made stale by a person's is dropped (by
    `play()`, or by the shell when the seat to act has changed). A game played with several fingers (`finger()`) is
    taken as one too.
  - `plays(variant)` (optional): 0 for a variant the bot cannot play; the picker then dims that variant's card when
    the device has a seat, and it starts with people in every seat.
  - `bot_seats()` (`bots.h`) / `ui_bot_seats()` (`shell.h`): the seats the device plays now (bit n: player n), for
    an `actor()` that names the fastest bot (a slap on any double).
  - Its test: `tests/ai_<id>_test.c` with `tests/ai_selfplay.h` (whole games of bot against bot and against a random
    player on fixed seeds: every move legal, every game ends, the budgets hold; `--full` for 200 games).
- **The seats** (the picker): a game with a bot always opens its picker, which shows a chip a seat under the players'
  counts (one row, or two on a narrow screen): the seat's token, then a person, or the device's robot with its level
  under it as one, two or three gold lights. A tap goes round: a person, easy, medium, hard, a person again. A new
  game gives every seat to people; the choice is kept per game with the count (`shell/game/<id>`).
- **At play** (`bot_step()` each frame): a bot starts when none thinks, the game is on (`GS_PLAY`), not `busy()`, no
  hand-off waits, the rules page is shut and the seat that must act is the device's; the shell seeds it
  (`ai_set_seed` from `ui_random`: pictures and tests repeat), the worker thinks while the screen draws, and the move
  is played once it has thought at least 600 ms (900 ms when the bots play alone: watching; a real-time bot's at
  once). The bot's bar shows a small robot by its token; while it thinks, its gold light breathes and three dots rise
  on the robot's disc. A turn of several actions (Mystery Face's question, then its faces put down; a die at a time;
  melds) is a think an action, each paced, the same bot's next one sooner (350 ms, nobody acting between); the seat
  to act is always `actor()`'s (Crapette's call of a fault is the other player's). An empty or refused move is logged and that seat goes to the people for
  the rest of the game (never a loop).
- **People and bots**: the game's input (taps, drags, keys, its bar, the pass button) is held while a bot must act
  (except in a race). Undo stops the worker and goes back to the last person's move (the bots' replies taken back
  with it); a new game, home and quitting stop it too; the rules page only holds its move until it closes. Hand-off
  covers come only between two people: a hand-off to a bot's seat keeps the view on the last person; with one
  person, there is never a cover and the view stays theirs; with nobody (every seat the device's) the view follows
  the game and nothing is covered: a game to watch, where a game waiting for a tap with nobody to act (a round's score
  sheet: `actor()` -1) gets one in the middle of its table after 2.5 s, through the same path as a person's tap. Flip
  and face to face are for people: with one person they are hidden and that person sits at the bottom; face to face
  never turns a bot's pieces.

## Picture mode

```
retrostoneboard --shot out.bmp [--size 720x1280] [--game id] [--variant n] [--moves "..."] [--taps "fx,fy ..."]
                [--drag "fx0,fy0 fx1,fy1"] [--hold "fx,fy ms"] [--slide "fx0,fy0 fx1,fy1 ..."] [--flip] [--f2f] [--keep] [--pick] [--players n]
                [--lang fr] [--help [--scroll px]] [--tab n] [--seed n] [--at ms] [--reveal] [--keys "Up Left"]
                [--level n] [--solved "1-12 13-14:2 15:0"] [--random] [--icons] [--save DIR]
                [--bots "1:h,2:m"] [--steps n] [--think]
```

No window: the menu (no `--game`; `--tab n` a section), a game's picker (`--pick`), or a game after its moves
(`--moves`, the game's notation) and gestures; `--help` its rules page (in `--lang`, English by default). The app
itself takes `--lang` too (else the device's language).

- **Gestures**, in the order given, in fractions of the board's box (`0.5,0.5` its middle; on the menu, a picker or
  the level screen: of the screen): `--taps` (several), `--drag` (the finger down, slid to the second point, lifted),
  `--hold` (the finger down `ms` long; as the last gesture, the picture is taken with the finger still down),
  `--slide "fx0,fy0 fx1,fy1 ..."` (the finger down, through each point in turn; lifted at the last, unless it is the
  last gesture: then the picture with it still down, everything else at rest), `--keys`
  (keys by SDL's names: `Up`, `Left`, `Return`, `1`...). A tap `tN` taps the game's tool N (`ui_tool`) wherever the
  shell put it (`--taps "t0 0.5,0.5"`).
- **Bots**: `--bots "1:h,2:m"` gives the device those seats (players from 0; `e` easy, `m` medium, `h` hard; `all:m`
  every seat), on the picker (`--pick`) or in the game; `--steps n` lets the bots play n moves after `--moves`, each
  as in the app (the worker, the bot's `play()`; no pause), the board at rest between them, each move and its time on
  stderr, then why it stopped (a person to play, the end, nothing moving); `--at ms` then catches the last move's
  animation. `--think`: the next bot starts thinking just before the picture (its sign in its bar).
- **Levels**: `--pick` the level screen (`--tab n` its chapter, from 0) (`--tab` the chapters' count: the random tab),
  `--random` a random puzzle (`--variant n`), `--level n` level n (from 1) at once,
  `--solved` the progress first (ranges, `:k` the stars, 3 by default).
- `--icons`: every icon of the shell on its buttons (plain, in gold light, on the gold disc).
- **Nothing kept**: the picture mode reads and writes no file; its values live in memory, empty at first, so the
  same picture comes out every time. `--save DIR` uses that folder's `board.sav` (read first, written at the end): the
  tests of what the app keeps.
- **The clock** is the picture mode's own: it stands still, so the same picture comes out every time. Before each
  gesture it moves on until the game's animations have ended (`busy()`, the dice: a deal, a slide), so no tap is
  lost; at the end it moves on until everything is at rest, or to `--at ms` after the last gesture (a slide, a flip,
  a throw on its way).
- **Card games**: `--reveal` lifts the hand-off cover (as if start were tapped: before the taps, between them and at
  the end), so a picture shows either the cover or the hand; between taps the device has passed.
