# The house rules of play and screen

What every RetroStone game has in common, taken in December 2026 from the code of the 38 arcade games and the board
games on main before the new ones came. A new game follows this; a difference needs a reason, written in its DESIGN.md. How things are drawn and
sound is in `art-direction.md`; this page is about how a game runs and where its screen parts stand.

## Arcade games

### One mistake ends the run
- **The first mistake that beats you is the end.** No hearts, no lives, no spare plates. 27 of the 38 games are exactly
  so. What the others do is in the table; it is the list of allowed exceptions.
- A shield may be **picked up in play** and take one hit (Lemur Leap, Hamster Havoc). It is never given at the start.
- Something small may cost points, speed or a follower and let the run go on (Duck Parade's ducklings, Hedgehog Hills'
  apples), as long as it never looks like a life.

| Kind of game | How it ends | Existing examples |
|---|---|---|
| score game (the normal case) | the first mistake | 27 games |
| a match against a rival | the first lost match, round or race; a won one brings a harder rival and the score goes on | Seal Shove (first to 3 rounds), Jelly Jam, Snowball Siege (the critters have hearts: artillery by turns), Ladybug Laps |
| a budget | when nothing is left of it, always in sight as a number or a gauge | Gecko Golf (strokes), Gopher Dig (air) |
| only one thing can end it | that thing | Hedgehog Hills (the frost), Pancake Tower (a complete miss) |
| long adventures, levels, a saved run | health, or a free retry of the room or the level | Puffin Plunge, Prickle Patch, Goat Gorge, Bomber Mole |

### Why one mistake is fair
1. Nothing can end the run in the first 2 to 3.5 seconds; doing nothing lasts longer than that.
2. The first 20 to 30 seconds are slow and wide: one kind of danger, met alone. Then a ramp of 1 to 3 minutes up to a
   ceiling; new kinds of danger come one at a time.
3. What does not scroll into the picture is announced at the exact spot, 36 to 120 frames ahead.
4. The kill box is smaller than the picture; what is good to touch has a box larger than its picture.
5. A press is accepted a few frames early and late (a phone adds 6 to 8 frames).
6. A rule or a test proves that the next thing can always be reached or dodged.
7. One sees and hears what did it: thud, shake, the culprit stands out.

A first-time player should last about 40 to 60 seconds in the middle of ten runs, and reach the bronze medal in about
half of them; a good one 2 to 4 minutes. Measured with bots that react late and make mistakes, as people do.

### From the mistake to the title
- The same frame: a thud (volume 110, panned) and `hu_shake(3, 12)`, never on the UI. A hit-stop of 8 frames is allowed.
- The hero shows it, falls or stays; 40 frames after it has come to rest the panel comes. 30 to 80 are allowed.
- The kit's panel slides up 200 px in 20 frames (`hu_slide_in`), with `HA_GAMEOVER` (80), or `HA_MEDAL` (70).
- GAME OVER; SCORE, BEST or NEW BEST, MEDAL; at most one line more. 36 frames locked, then `A: TITLE` blinks.
- A press goes to the title with the same players. No instant restart, no other page.

### The screen in play
- One player: the score alone, the kit's 16x16 digits, centred at the top, y 10. No label, no BEST. Two players: x 80 and
  240; three and four: the kit's chips in the corners.
- At most two lines of small text or small icons under it, at y 32 and 48. No rows of hearts.
- The app draws its back button (top left) and pause button (top right), about 30 px each: nothing of the game there.
- Upright phone: the HUD is pinned to the real top (`rs_screen_top()` + 8 to 14), centred in the columns shown; titles
  and panels through `house_tall.h`, so that they stand at the same height in every game.
- Everything is readable at arm's length and nothing passes in front of the score.

### Title, pause, sound, touch
- The title is the only menu. No "get ready", no countdown, no tutorial page. A starts, and so do the game's own inputs.
  At most one line of hint. The first press may be the first move, if it cannot kill.
- Pause: `ht_pause` / `hu_pause` (dimmed to 9/15, PAUSED on row 13). The game draws no pause, back or sound button.
- Music from the title on at 56 (`HA_MUSIC_VOL`); a crash 110, the main action 88, feedback 70, soft things 50.
- Touch: the whole screen or its two halves where that is enough. Where a stick or a button is needed, the kit's
  (`games/common/src/house_touch.h`), not one of the game's own.
- 2 to 4 players: one player's mistake does not end the others' run.

### Best scores when the rules change
Raise the version of the save when scores no longer compare, and let the old best go (Ladybug Laps does); keep unlocked
rooms and rungs by a migration. Raise `state_version` too, so that a run of the old rules is not resumed. The best stays
at offset 8 of the save. Look at the medals again.

## Board games
- The shell draws the header, the players' bars, the buttons, the picker, the end card, the rules page; a game never does.
- **Bars**: the token, then what the player has won, at the left, in the game's own piece or the house digits
  (`ui_bar_number`); points of a match through `ui_bar_wins`. The right end is the countdown's.
- **The last move** is marked with `ui_mark_last` or `ui_mark_last_round`, never with a mark of the game's own.
- **The first moves** of a game that people do not know may be shown by the white glove (`games/ghosthand.h`), and only by
  it: one hand for each gesture (`yote/set`, `yote/jump`, `yote/take`), each until the person has done it once, then never
  again. At one phone it shows only what the person it is for may know.
- **The end**: `ui_mark_gold` on what won, then the shell's card after its own 900 ms. No scraps of paper, no longer wait. The
  card does not repeat what the bars say.
- **Buttons** mean the same everywhere: the circular arrow plays again, the rewind shows again.
- No words on the board. The rules page has 100 to 700 words under headings: the aim first.
- Undo where a move can be thought over; none for secrets, bids and real time.

## Known differences in the existing games
Listed, not to be copied and not to be "repaired" in passing.
- Duck Parade shows BEST in play. Radish Rascals is hard from its first second. Leady Squid neither shakes nor ramps.
- The panel's last line is `A: MAIN MENU` in six games, `A: TITLE` in the others.
- Medals stand at 100, 250, 500, 1000 in ten games; the others chose their own.
- Raccoon Recycler and Pogo Mamie have the score at y 2; older games write the scores of 2 to 4 players in small text.
- Crab Coconut's shells hide the score as they pass behind it.
- Nearly every older touch game has a stick or a button of its own, in its own size.
- At 4:3 and in landscape a scrap of the results panel shows at the top of the screen while it slides in, in the games whose UI
  layer has 32 rows (Blueberry Tumble). The newer games have 64 rows there and do not. On
  upright phones `HT_PIN_SLIDES` (`games/common/src/house_tall.h`) keeps it whole.
