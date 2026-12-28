#!/bin/sh
# Kangaroo Rounds save states: at the title (with player 2 joining), in the first lesson, in a run, 2 players, paused, with
# fingers, as the next rival comes, in the lap of honour, on the game-over panel and the results: save, play on, load, play
# the same frames again: the state and the picture must be the same frame by frame, in this process and in a fresh one; bad
# states are refused (sdk/tests/test_states.c).
#   state_test.sh <kangaroorounds_test_states> <out dir>
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/kangaroorounds/LICENSE.
T=$1
O=${2:-/tmp/states}
mkdir -p "$O"
fail=0
scenario() {
    name=$1; n=$2; m=$3; shift 3
    opts=""
    for o in "$@"; do opts="$opts --opt $o"; done
    out=$($T $opts --input "$O/kangaroorounds-$name.input" --frames "$n" --after "$m" --out "$O/kangaroorounds-$name" --shot "$O/kangaroorounds-$name.png" 2>&1)
    if echo "$out" | grep -q "all passed"; then echo "  ok   $name: saved at frame $n, $m frames replayed the same, bad states refused"
    else echo "  FAIL $name:"; echo "$out" | grep -v "^\[rs\]" | grep "FAIL\|first\|states:"; fail=1; fi
    out=$($T $opts --input "$O/kangaroorounds-$name.input" --resume "$O/kangaroorounds-$name" 2>&1)
    if echo "$out" | grep -q "all passed"; then echo "  ok   $name: a fresh process resumes from it the same"
    else echo "  FAIL $name (fresh process):"; echo "$out" | grep "FAIL\|first"; fail=1; fi
}

printf "150 tap A\n" > "$O/kangaroorounds-title.input"
scenario title 60 200
# the title's lobby is saved: player 2 joins, leaves and joins again after the save, then P1 starts
printf "20 P2 tap A\n90 P2 tap B\n110 P2 tap A\n150 tap A\n" > "$O/kangaroorounds-lobby.input"
scenario lobby 60 300
# the first lesson: the ring stands still, the sign is up; the hop comes after the save
printf "30 tap A\n320 tap B\n360 tap A\n" > "$O/kangaroorounds-lesson.input"
scenario lesson 260 300 seed=3
: > "$O/kangaroorounds-run.input"
scenario run 1500 700 bot=1 ready=1
: > "$O/kangaroorounds-versus.input"
scenario versus 500 700 bot=2 ready=1 seed=5
printf "400 tap SELECT\n520 tap SELECT\n" > "$O/kangaroorounds-paused.input"
scenario paused 450 300 bot=1 ready=1
# a finger down across the save
printf "20 tap-at 50%% 8%%\n240 touch 20%% 88%%\n262 T2 touch 80%% 88%%\n300 up\n310 T2 up\n" > "$O/kangaroorounds-touch.input"
scenario touch 250 300 seed=4
# two friends on one phone
printf "140 T1 touch 10%% 90%%\n150 T2 touch 90%% 60%%\n200 T1 up\n210 T2 up\n240 T1 touch 10%% 60%%\n250 T1 up\n" > "$O/kangaroorounds-couch.input"
scenario couch 160 300 couch=1 ready=1 seed=4
# a rival beaten, the next one comes in with its frames and its colours (seed 8: frame 384)
: > "$O/kangaroorounds-next.input"
scenario next 394 500 bot=1 botlevel=2 seed=8 ready=1
: > "$O/kangaroorounds-defence.input"
scenario defence 1400 300 bot=1 botlevel=2 rung=8 ready=1
# the panel (nobody plays: frame 1224), back to the title, the next run
printf "1340 tap A\n1400 tap A\n" > "$O/kangaroorounds-over.input"
scenario over 1240 300 seed=3 ready=1 teach=0
: > "$O/kangaroorounds-results.input"
scenario results 1980 300 bot=2 seed=5 ready=1 botruns=2
exit $fail
