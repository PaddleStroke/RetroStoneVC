#!/bin/sh
# Ibex Ski Jump save states: at the title (with friends joining), on the bar, in the in-run, in the air, over the gorge, 4
# players, paused, with a finger down, and on the game-over panel and the results: save, play on, load, play the same frames
# again: the state and the picture must be the same frame by frame, in this process and in a fresh one; bad states are
# refused (sdk/tests/test_states.c).
#   state_test.sh <ibexjump_test_states> <out dir>
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/ibexjump/LICENSE.
T=$1
O=${2:-/tmp/states}
mkdir -p "$O"
fail=0
scenario() {
    name=$1; n=$2; m=$3; shift 3
    opts=""
    for o in "$@"; do opts="$opts --opt $o"; done
    out=$($T $opts --input "$O/ibexjump-$name.input" --frames "$n" --after "$m" --out "$O/ibexjump-$name" --shot "$O/ibexjump-$name.png" 2>&1)
    if echo "$out" | grep -q "all passed"; then echo "  ok   $name: saved at frame $n, $m frames replayed the same, bad states refused"
    else echo "  FAIL $name:"; echo "$out" | grep -v "^\[rs\]" | grep "FAIL\|first\|states:"; fail=1; fi
    out=$($T $opts --input "$O/ibexjump-$name.input" --resume "$O/ibexjump-$name" 2>&1)
    if echo "$out" | grep -q "all passed"; then echo "  ok   $name: a fresh process resumes from it the same"
    else echo "  FAIL $name (fresh process):"; echo "$out" | grep "FAIL\|first"; fail=1; fi
}

printf "150 tap A\n" > "$O/ibexjump-title.input"
scenario title 60 200
# the title's lobby is saved: player 2 joins before the save and leaves after it, then P1 starts
printf "20 P2 tap A\n110 P2 tap B\n150 tap A\n" > "$O/ibexjump-lobby.input"
scenario lobby 60 200
: > "$O/ibexjump-run.input"
scenario run 1500 700 bot=1 ready=1
# in the air of the first hill, over the gorge, in the second round of the tour (another light, another tune)
: > "$O/ibexjump-air.input"
scenario air 330 500 bot=1 ready=1 seed=11 botlevel=2
: > "$O/ibexjump-gorge.input"
scenario gorge 360 400 bot=1 ready=1 seed=11 stage=4
: > "$O/ibexjump-round2.input"
scenario round2 420 700 bot=1 ready=1 seed=11 stage=8
: > "$O/ibexjump-run4.input"
scenario run4 1500 500 bot=4 ready=1
printf "300 tap SELECT\n420 tap SELECT\n" > "$O/ibexjump-paused.input"
scenario paused 350 300 bot=1 ready=1
# a finger down across the save
printf "20 tap-at 50%% 50%%\n110 tap-at 80%% 80%%\n247 touch 60%% 70%%\n440 up\n" > "$O/ibexjump-touch.input"
scenario touch 330 300 seed=4
# the hill lost, the panel, then the next run: the frame of the panel is the headless runner's
over() { "$(dirname "$T")/ibexjump_headless" --frames 20000 --opt music=0 "$@" 2>&1 | sed -n 's/.*run 1 over at frame \([0-9]*\).*/\1/p' | head -1; }
f=$(over --opt bot=1 --opt ready=1 --opt seed=11 --opt botlevel=0)
: > "$O/ibexjump-over.input"
scenario over $((f + 12)) 400 bot=1 ready=1 seed=11 botlevel=0 botruns=2
f=$(over --opt bot=2 --opt ready=1 --opt seed=5 --opt botlevel=0)
: > "$O/ibexjump-results2.input"
scenario results2 $((f + 12)) 300 bot=2 ready=1 seed=5 botlevel=0 botruns=2
exit $fail
