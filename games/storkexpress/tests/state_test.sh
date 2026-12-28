#!/bin/sh
# Stork Softly save states: at the title (with players joining), in a run, 2 players, 4 players, paused, and on the
# game-over panel and the 4-player results: save, play on, load, play the same frames again: the state and the
# picture must be the same frame by frame, in this process and in a fresh one; bad states are refused
# (sdk/tests/test_states.c).
#   state_test.sh <storkexpress_test_states> <out dir>
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/storkexpress/LICENSE.
T=$1
O=${2:-/tmp/states}
mkdir -p "$O"
fail=0
scenario() {
    name=$1; n=$2; m=$3; shift 3
    opts=""
    for o in "$@"; do opts="$opts --opt $o"; done
    out=$($T $opts --input "$O/storkexpress-$name.input" --frames "$n" --after "$m" --out "$O/storkexpress-$name" --shot "$O/storkexpress-$name.png" 2>&1)
    if echo "$out" | grep -q "all passed"; then echo "  ok   $name: saved at frame $n, $m frames replayed the same, bad states refused"
    else echo "  FAIL $name:"; echo "$out" | grep -v "^\[rs\]" | grep "FAIL\|first\|states:"; fail=1; fi
    out=$($T $opts --input "$O/storkexpress-$name.input" --resume "$O/storkexpress-$name" 2>&1)
    if echo "$out" | grep -q "all passed"; then echo "  ok   $name: a fresh process resumes from it the same"
    else echo "  FAIL $name (fresh process):"; echo "$out" | grep "FAIL\|first"; fail=1; fi
}

printf "150 tap A\n" > "$O/storkexpress-title.input"
scenario title 60 200
# the title's lobby is saved: players join before and after the save, then P1 starts
printf "20 P2 tap A\n50 P3 tap A\n90 P4 tap A\n110 P3 tap B\n150 tap A\n" > "$O/storkexpress-lobby.input"
scenario lobby 60 200
: > "$O/storkexpress-run.input"
scenario run 1500 700 bot=1 ready=1
printf "20 P2 tap A\n40 tap A\n" > "$O/storkexpress-race.input"
i=60
while [ $i -lt 900 ]; do
    { echo "$i A"; echo "$((i + 22)) -"; echo "$((i + 7)) P2 A"; echo "$((i + 28)) P2 -"; } >> "$O/storkexpress-race.input"
    i=$((i + 50))
done
scenario race 300 400
: > "$O/storkexpress-run4.input"
scenario run4 1500 500 bot=4 ready=1
printf "400 tap SELECT\n520 tap SELECT\n" > "$O/storkexpress-paused.input"
scenario paused 450 300 bot=1 ready=1
# a finger down across the save (frame 450)
printf "20 tap-at 50%% 50%%\n440 touch 50%% 50%%\n462 up\n500 touch 50%% 50%%\n530 up\n" > "$O/storkexpress-touch.input"
scenario touch 450 300 seed=4
# the stork down, then the panel (seed 5, the bot stops at 10: it crashes at 1490, the panel shows from frame 1567), then the next run
: > "$O/storkexpress-down.input"
scenario down 1520 300 bot=1 seed=5 botstop=10 ready=1 botruns=2
: > "$O/storkexpress-over.input"
scenario over 1600 400 bot=1 seed=5 botstop=10 ready=1 botruns=2
# saved on the results (after the game over: the battery save is not part of a state): from frame 1613, then the next run
: > "$O/storkexpress-results4.input"
scenario results4 1650 300 bot=4 seed=5 botstop=5 ready=1 botruns=2
# in the third land, a wind over it: two lands' tiles, the sprites' slots
: > "$O/storkexpress-far.input"
scenario far 4300 300 bot=1 botlevel=2 seed=7 ready=1 god=1
exit $fail
