#!/bin/sh
# Moose Curling save states: at the title (with players joining), in a run, on the snowy lakes, 2 pads, 4 players, paused,
# while a finger holds the throw, as the stones are counted and the next rival comes, on the game-over panel and the
# 4-player results: save, play on, load, play the same frames again: the state and the picture must be the same frame by
# frame, in this process and in a fresh one; bad states are refused (sdk/tests/test_states.c).
#   state_test.sh <moosecurling_test_states> <out dir>
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/moosecurling/LICENSE.
T=$1
O=${2:-/tmp/states}
mkdir -p "$O"
fail=0
scenario() {
    name=$1; n=$2; m=$3; shift 3
    opts=""
    for o in "$@"; do opts="$opts --opt $o"; done
    out=$($T $opts --input "$O/moosecurling-$name.input" --frames "$n" --after "$m" --out "$O/moosecurling-$name" --shot "$O/moosecurling-$name.png" 2>&1)
    if echo "$out" | grep -q "all passed"; then echo "  ok   $name: saved at frame $n, $m frames replayed the same, bad states refused"
    else echo "  FAIL $name:"; echo "$out" | grep -v "^\[rs\]" | grep "FAIL\|first\|states:"; fail=1; fi
    out=$($T $opts --input "$O/moosecurling-$name.input" --resume "$O/moosecurling-$name" 2>&1)
    if echo "$out" | grep -q "all passed"; then echo "  ok   $name: a fresh process resumes from it the same"
    else echo "  FAIL $name (fresh process):"; echo "$out" | grep "FAIL\|first"; fail=1; fi
}

printf "150 tap A\n" > "$O/moosecurling-title.input"
scenario title 60 200
# the title's lobby is saved: players join before and after the save, then P1 starts
printf "20 P2 tap A\n50 P3 tap A\n90 P4 tap A\n110 P3 tap B\n150 tap A\n" > "$O/moosecurling-lobby.input"
scenario lobby 60 200
: > "$O/moosecurling-run.input"
scenario run 1500 700 bot=1 ready=1
: > "$O/moosecurling-snow.input"
scenario snow 700 500 bot=1 rung=6 ready=1
# two pads, a throw each
printf "20 P2 tap A\n40 tap A\n170 A\n240 -\n300 tap A\n320 tap A\n340 tap A\n360 tap A\n900 P2 A\n965 P2 -\n" > "$O/moosecurling-pads.input"
scenario pads 310 800
: > "$O/moosecurling-run4.input"
scenario run4 1500 500 bot=4 ready=1
printf "400 tap SELECT\n520 tap SELECT\n" > "$O/moosecurling-paused.input"
scenario paused 450 300 bot=1 ready=1
# a finger on the throw's button across the save, then it rubs
printf "20 tap-at 50%% 6%%\n150 touch @284 @208\n215 up\n280 touch @150 @120\n290 move @190 @120\n300 move @150 @120\n310 up\n" > "$O/moosecurling-touch.input"
scenario touch 180 300 seed=4
# the count, the winner, the next rival with its hat and its colours (seed 3: the end is over at frame 2300 or so)
: > "$O/moosecurling-next.input"
scenario next 2150 500 bot=1 botlevel=2 seed=3 ready=1
# the panel, back to the title, the next run
: > "$O/moosecurling-over.input"
scenario over 4700 400 bot=1 botlevel=2 botstop=1 seed=8 ready=1 botruns=2
# the results of four
: > "$O/moosecurling-results4.input"
scenario results4 6500 300 bot=4 seed=8 ready=1 botruns=2
exit $fail
