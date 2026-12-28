# Tapir Trail: the levels

`1-1.txt` .. `5-6.txt`: a level each; `map.txt`, `map2.txt` .. `map5.txt` the worlds' maps, `title.txt` the title's land, `test.txt` a place to try the feel
(`--opt test=1`). `routes.txt` is made: `make tapirtrail-levels ROUTES=1`.

A first line of comment, then `theme=` (0 meadow, 1 orchard, 2 burrow, 3 ridge, 4 dusk; 5 river, 6 grotto, 7 lake; 8 forest, 9 hollow, 10 clearing;
11 snow, 12 icecave, 13 summit; 14 roots, 15 crown, 16 storm), `music=` (0 .. 4 as the themes; 7 river, 8 grotto, 9 forest, 10 hollow, 11 snow, 12 icecave,
13 roots, 14 crown, 15 the bosses, 16 the last one, 18 the dust), `rows=` (the
level's height; shorter parts get air on top), `deep=` (the last row again that many times). Then blocks that begin with `part`,
a blank line between them, put side by side, their last rows level. At most 320 columns, 32 rows.

| Character | What |
|---|---|
| `.` `#` | air, ground |
| `-` `=` | a branch (solid from above only), a dry leaf that falls when stood on and comes back |
| `:` | hollow ground: it looks solid until the tapir walks into it; items beside it are hollow ground too (so keep a drop that lies in the open one cell away); in a basin it is full of water like the rest |
| `^` `v` | thorns up, down |
| `S` `C` `G` | start, sapling (checkpoint), the old tree (the end) |
| `o` `g` | a dewdrop, a gourd (5) |
| `1` `2` `3` | the hidden calves |
| `a` `b` | a pod with a stalk's seed, with a bounce blossom's |
| `m` | a mound; a `'` above it sets how high a stalk grows there (else five cells). For a wall to be ridden up, leave **one** clear cell between the mound and the wall: a tapir that just runs on is then held on the leaf by the wall. With three cells it runs off half-way up. |
| `D` `U` | a dandelion, a bellflower |
| `H` | a puff that carries sideways, as far as the `x` on its line: it waits at the `H`, sets off with whoever stands on it, waits at the `x`, drifts home when left alone. No moment to guess |
| `V` | a puff on its way up and down all the time, as far as the `x` in its column |
| `r` `h` `t` `w` `p` | husks: burr, hopper, thistle, whirly, pitcher |
| `B` | the old burdock; the last 20 columns are its arena |

Only in a world of its own (the ground's extra tiles are the world's):

| World 2 | |
|---|---|
| `*` `~` | a basin: `*` in the row where its water stands when full, `~` in the row of its water while shut (without a `~`: dry; without a `*`: always so). One of each is enough: the water spreads down and to the sides as far as the ground (`#`) holds it; where it would leak, level.c says so. No branches or thorns in a basin (their tiles do not know water). |
| `s` | the spring: stepped on, the nearest basin fills (a pixel a frame); stepped on again, it drains |
| `l` | a lily pad, 44 px wide: it rides on the water of its basin, or lies on the dry bottom |
| `k` `c` | husks: the skipper on the water; the caltrop in it, to and fro as far as the `x` in its row or column |

In the water: the jump held swims up, let go sinks slowly; at the surface a press leaps four cells high. A tapir out of water that is lower than
four cells under the rim cannot get out: give steps, a lily pad, or a way on.

| World 3 | |
|---|---|
| `n` | a bell: touched, day turns into night, night into day. At jumping height one can pass under it: a choice. `night=1`: the level begins by night |
| `u` `j` | leaves that hold by day, by night (from above only) |
| `[` `]` | doors shut by day, shut by night; never within two cells of a bell |
| `e` | the moth: a pod by day, by night it comes after the tapir |

By night burrs, hoppers, whirlies and pitchers sleep: harmless, still something to step on. Thistles never sleep. A tapir that comes back to life finds the level's first
time of day again.

| World 4 | |
|---|---|
| `frost=1` | all ground is slippery until the tapir has walked on it (branches never are) |
| `d` | the pod with the vine's seed: planted, it grows sideways, the way the tapir looks, ten cells from the mound's middle; so the mound one or two cells before the edge |
| `%` | an ice block: solid, slippery, melts under the tapir after 46 frames, comes back |
| `q` `i` | the cone (slides at whoever stands at its height within eight cells); the icicle, in the cell under a ceiling |

| World 5 | |
|---|---|
| `|` | rising air: a column that lifts (340; with the dandelion open 640), as high as it is drawn |
| `chase=300` `climb=150` `!` | the dust from the left, from below, its speed (the tapir walks 400, runs 660); it ends at the `!`'s column (row) |
| `z` | the diver: hangs, and swoops at whoever passes under it |

After a change: `make tapirtrail-levels ROUTES=1`. It says what cannot be reached and where the tapir would be stuck.
`python3 games/tapirtrail/tools/level_view.py games/tapirtrail/levels/1-1.txt out.png` draws a level.
