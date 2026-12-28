#!/bin/sh
# Sheepdog Dash save states: at the title (with players joining), in a run, 2 players, 4 players, paused, and on the
# game-over panel and the 4-player results: save, play on, load, play the same frames again: the state and the
# picture must be the same frame by frame, in this process and in a fresh one; bad states are refused
# (sdk/tests/test_states.c).
#   state_test.sh <sheepdogdash_test_states> <out dir>
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/sheepdogdash/LICENSE.
T=$1
O=${2:-/tmp/states}
mkdir -p "$O"
fail=0
scenario() {
    name=$1; n=$2; m=$3; shift 3
    opts=""
    for o in "$@"; do opts="$opts --opt $o"; done
    out=$($T $opts --input "$O/sheepdogdash-$name.input" --frames "$n" --after "$m" --out "$O/sheepdogdash-$name" --shot "$O/sheepdogdash-$name.png" 2>&1)
    if echo "$out" | grep -q "all passed"; then echo "  ok   $name: saved at frame $n, $m frames replayed the same, bad states refused"
    else echo "  FAIL $name:"; echo "$out" | grep -v "^\[rs\]" | grep "FAIL\|first\|states:"; fail=1; fi
    out=$($T $opts --input "$O/sheepdogdash-$name.input" --resume "$O/sheepdogdash-$name" 2>&1)
    if echo "$out" | grep -q "all passed"; then echo "  ok   $name: a fresh process resumes from it the same"
    else echo "  FAIL $name (fresh process):"; echo "$out" | grep "FAIL\|first"; fail=1; fi
}

printf "150 tap A\n" > "$O/sheepdogdash-title.input"
scenario title 60 200
# the title's lobby is saved: players join before and after the save, then P1 starts
printf "20 P2 tap A\n50 P3 tap A\n90 P4 tap A\n110 P3 tap B\n150 tap A\n" > "$O/sheepdogdash-lobby.input"
scenario lobby 60 200
: > "$O/sheepdogdash-run.input"
scenario run 1500 700 bot=1 ready=1
printf "20 P2 tap A\n40 tap A\n" > "$O/sheepdogdash-race.input"
i=60
while [ $i -lt 900 ]; do
    { echo "$i LEFT"; echo "$((i + 20)) A"; echo "$((i + 90)) -"
      echo "$((i + 7)) P2 RIGHT"; echo "$((i + 27)) P2 A"; echo "$((i + 97)) P2 -"; } >> "$O/sheepdogdash-race.input"
    i=$((i + 110))
done
scenario race 300 400
: > "$O/sheepdogdash-run4.input"
scenario run4 1500 500 bot=4 ready=1
printf "400 tap SELECT\n520 tap SELECT\n" > "$O/sheepdogdash-paused.input"
scenario paused 450 300 bot=1 ready=1
# a finger down across the save
printf "20 tap-at 50%% 50%%\n400 touch @118 @120\n470 move @174 @120\n600 up\n" > "$O/sheepdogdash-touch.input"
scenario touch 450 300 seed=4
# the way from a field to the next one; a field with a road, a fox, a black sheep
: > "$O/sheepdogdash-way.input"
scenario way 240 400 bot=1 seed=5 ready=1
: > "$O/sheepdogdash-road.input"
scenario road 300 500 bot=1 seed=6 ready=1 field=9
# the bell, the panel (seed 5, the bot stops at 60: the bell rings at frame 1608, the panel comes at 1698), then the next run
: > "$O/sheepdogdash-bell.input"
scenario bell 1640 300 bot=1 seed=5 botstop=60 ready=1 botruns=2
: > "$O/sheepdogdash-over.input"
scenario over 1760 400 bot=1 seed=5 botstop=60 ready=1 botruns=2
# saved on the results (after the game over: the battery save is not part of a state): from frame 2788, then the next run
: > "$O/sheepdogdash-results4.input"
scenario results4 2850 300 bot=4 seed=5 botstop=60 ready=1 botruns=2
exit $fail
