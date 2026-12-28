#!/bin/sh
# Panda Plates save states: at the title (with players joining), in a run, 2 players, 4 players, paused, and on the
# game-over panel and the 4-player results: save, play on, load, play the same frames again: the state and the
# picture must be the same frame by frame, in this process and in a fresh one; bad states are refused
# (sdk/tests/test_states.c).
#   state_test.sh <pandaplates_test_states> <out dir>
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/pandaplates/LICENSE.
T=$1
O=${2:-/tmp/states}
mkdir -p "$O"
fail=0
scenario() {
    name=$1; n=$2; m=$3; shift 3
    opts=""
    for o in "$@"; do opts="$opts --opt $o"; done
    out=$($T $opts --input "$O/pandaplates-$name.input" --frames "$n" --after "$m" --out "$O/pandaplates-$name" --shot "$O/pandaplates-$name.png" 2>&1)
    if echo "$out" | grep -q "all passed"; then echo "  ok   $name: saved at frame $n, $m frames replayed the same, bad states refused"
    else echo "  FAIL $name:"; echo "$out" | grep -v "^\[rs\]" | grep "FAIL\|first\|states:"; fail=1; fi
    out=$($T $opts --input "$O/pandaplates-$name.input" --resume "$O/pandaplates-$name" 2>&1)
    if echo "$out" | grep -q "all passed"; then echo "  ok   $name: a fresh process resumes from it the same"
    else echo "  FAIL $name (fresh process):"; echo "$out" | grep "FAIL\|first"; fail=1; fi
}

printf "150 tap A\n" > "$O/pandaplates-title.input"
scenario title 60 200
# the title's lobby is saved: players join before and after the save, then P1 starts
printf "20 P2 tap A\n50 P3 tap A\n90 P4 tap A\n110 P3 tap B\n150 tap A\n" > "$O/pandaplates-lobby.input"
scenario lobby 60 200
: > "$O/pandaplates-run.input"
scenario run 1500 700 bot=1 ready=1
printf "20 P2 tap A\n40 tap A\n" > "$O/pandaplates-race.input"
i=60
while [ $i -lt 900 ]; do
    { echo "$i LEFT"; echo "$((i + 20)) A"; echo "$((i + 90)) -"
      echo "$((i + 7)) P2 RIGHT"; echo "$((i + 27)) P2 A"; echo "$((i + 97)) P2 -"; } >> "$O/pandaplates-race.input"
    i=$((i + 110))
done
scenario race 300 400
: > "$O/pandaplates-run4.input"
scenario run4 1500 500 bot=4 ready=1
# player 2 is out (frame 458), its plates leave, player 1 goes on and is out at 689
: > "$O/pandaplates-out.input"
scenario out 475 330 players=2 seed=3 ready=1
printf "400 tap SELECT\n520 tap SELECT\n" > "$O/pandaplates-paused.input"
scenario paused 450 300 bot=1 ready=1
# a finger down across the save
printf "20 tap-at 50%% 50%%\n400 touch @118 @120\n470 move @174 @120\n600 up\n" > "$O/pandaplates-touch.input"
scenario touch 450 300 seed=4
# the curtain closing, the panel (seed 5, the bot stops at 20: the panel shows from frame 2711), then the next run
: > "$O/pandaplates-curtain.input"
scenario curtain 2690 300 bot=1 seed=5 botstop=20 ready=1 botruns=2
: > "$O/pandaplates-over.input"
scenario over 2740 400 bot=1 seed=5 botstop=20 ready=1 botruns=2
# saved on the results (after the game over: the battery save is not part of a state): from frame 3308, then the next run
: > "$O/pandaplates-results4.input"
scenario results4 3343 300 bot=4 seed=5 botstop=20 ready=1 botruns=2
exit $fail
