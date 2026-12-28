#!/bin/sh
# Elephant Breeze save states: at the title (with players joining), in a run, 2 players, paused, a finger down, and on the
# game-over panel: save, play on, load, play the same frames again: the state and the
# picture must be the same frame by frame, in this process and in a fresh one; bad states are refused
# (sdk/tests/test_states.c).
#   state_test.sh <elephantbreeze_test_states> <out dir>
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/elephantbreeze/LICENSE.
T=$1
O=${2:-/tmp/states}
mkdir -p "$O"
fail=0
scenario() {
    name=$1; n=$2; m=$3; shift 3
    opts=""
    for o in "$@"; do opts="$opts --opt $o"; done
    out=$($T $opts --input "$O/elephantbreeze-$name.input" --frames "$n" --after "$m" --out "$O/elephantbreeze-$name" --shot "$O/elephantbreeze-$name.png" 2>&1)
    if echo "$out" | grep -q "all passed"; then echo "  ok   $name: saved at frame $n, $m frames replayed the same, bad states refused"
    else echo "  FAIL $name:"; echo "$out" | grep -v "^\[rs\]" | grep "FAIL\|first\|states:"; fail=1; fi
    out=$($T $opts --input "$O/elephantbreeze-$name.input" --resume "$O/elephantbreeze-$name" 2>&1)
    if echo "$out" | grep -q "all passed"; then echo "  ok   $name: a fresh process resumes from it the same"
    else echo "  FAIL $name (fresh process):"; echo "$out" | grep "FAIL\|first"; fail=1; fi
}

printf "150 tap A\n" > "$O/elephantbreeze-title.input"
scenario title 60 200
# the title's lobby is saved: player 2 joins before the save and leaves after it, then P1 starts
printf "20 P2 tap A\n110 P2 tap B\n150 tap A\n" > "$O/elephantbreeze-lobby.input"
scenario lobby 60 200
: > "$O/elephantbreeze-run.input"
scenario run 1500 700 bot=1 ready=1
# saved in the wind, among bees, beside a fountain, at dusk; just before the bubble pops for want of a breath
: > "$O/elephantbreeze-wind.input"
scenario wind 400 300 bot=1 ready=1 gate=9 garden=21 botlevel=2
: > "$O/elephantbreeze-bees.input"
scenario bees 300 300 bot=1 ready=1 gate=13 garden=22 botpad=1
: > "$O/elephantbreeze-jet.input"
scenario jet 200 300 bot=1 ready=1 gate=12 garden=8
: > "$O/elephantbreeze-pop.input"
over() { "$(dirname "$T")/elephantbreeze_headless" --frames 30000 --opt music=0 "$@" 2>&1 | sed -n 's/.*run 1 over at frame \([0-9]*\).*/\1/p' | head -1; }
f=$(over --opt ready=1)
scenario pop $((f - 70)) 300 ready=1
: > "$O/elephantbreeze-run2.input"
scenario run2 1500 500 bot=2 ready=1
printf "400 tap SELECT\n520 tap SELECT\n" > "$O/elephantbreeze-paused.input"
scenario paused 450 300 bot=1 ready=1
# a finger down across the save
printf "20 tap-at 50%% 50%%\n100 touch 200 150\n170 move 90 150\n260 up\n" > "$O/elephantbreeze-touch.input"
scenario touch 150 300 seed=4
# the bubble gone and the elephant sitting, the panel, then the next run: the frame of the panel is the headless runner's
f=$(over --opt bot=1 --opt ready=1 --opt seed=11 --opt botstop=8)
: > "$O/elephantbreeze-last.input"
scenario last $((f - 40)) 200 bot=1 ready=1 seed=11 botstop=8 botruns=2
: > "$O/elephantbreeze-over.input"
scenario over $((f + 12)) 400 bot=1 ready=1 seed=11 botstop=8 botruns=2
f=$(over --opt bot=2 --opt ready=1 --opt seed=5 --opt botstop=8)
: > "$O/elephantbreeze-over2.input"
scenario over2 $((f + 12)) 300 bot=2 ready=1 seed=5 botstop=8 botruns=2
exit $fail
