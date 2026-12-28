#!/bin/sh
# Capybara Ferry save states: at the title (with players joining), in a run, 2 players, 4 players, paused, and on the
# game-over panel and the 4-player results: save, play on, load, play the same frames again: the state and the
# picture must be the same frame by frame, in this process and in a fresh one; bad states are refused
# (sdk/tests/test_states.c).
#   state_test.sh <capybaraferry_test_states> <out dir>
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/capybaraferry/LICENSE.
T=$1
O=${2:-/tmp/states}
mkdir -p "$O"
fail=0
scenario() {
    name=$1; n=$2; m=$3; shift 3
    opts=""
    for o in "$@"; do opts="$opts --opt $o"; done
    out=$($T $opts --input "$O/capybaraferry-$name.input" --frames "$n" --after "$m" --out "$O/capybaraferry-$name" --shot "$O/capybaraferry-$name.png" 2>&1)
    if echo "$out" | grep -q "all passed"; then echo "  ok   $name: saved at frame $n, $m frames replayed the same, bad states refused"
    else echo "  FAIL $name:"; echo "$out" | grep -v "^\[rs\]" | grep "FAIL\|first\|states:"; fail=1; fi
    out=$($T $opts --input "$O/capybaraferry-$name.input" --resume "$O/capybaraferry-$name" 2>&1)
    if echo "$out" | grep -q "all passed"; then echo "  ok   $name: a fresh process resumes from it the same"
    else echo "  FAIL $name (fresh process):"; echo "$out" | grep "FAIL\|first"; fail=1; fi
}

printf "150 tap A\n" > "$O/capybaraferry-title.input"
scenario title 60 200
# the title's lobby is saved: player 2 joins before the save and leaves after it, then P1 starts
printf "20 P2 tap A\n110 P2 tap B\n150 tap A\n" > "$O/capybaraferry-lobby.input"
scenario lobby 60 200
: > "$O/capybaraferry-run.input"
scenario run 1500 700 bot=1 ready=1
# saved in the wind, in the rain (a lifebuoy is taken after the save), with passengers clinging to the raft, then in the water
: > "$O/capybaraferry-wind.input"
scenario wind 2700 300 bot=1 ready=1 seed=7 botlevel=2
: > "$O/capybaraferry-rain.input"
scenario rain 3500 300 bot=1 ready=1 seed=7 botlevel=2
: > "$O/capybaraferry-clings.input"
scenario clings 4360 200 bot=1 ready=1 seed=8
: > "$O/capybaraferry-run2.input"
scenario run2 1500 500 bot=2 ready=1
printf "400 tap SELECT\n520 tap SELECT\n" > "$O/capybaraferry-paused.input"
scenario paused 450 300 bot=1 ready=1
# a finger down across the save
printf "20 tap-at 50%% 50%%\n400 touch 80%% 70%%\n470 move 20%% 70%%\n600 up\n" > "$O/capybaraferry-touch.input"
scenario touch 450 300 seed=4
# a passenger in the water, the panel, then the next run: the frame of the panel is the headless runner's
over() { "$(dirname "$T")/capybaraferry_headless" --frames 20000 --opt music=0 "$@" 2>&1 | sed -n 's/.*run 1 over at frame \([0-9]*\).*/\1/p' | head -1; }
f=$(over --opt bot=1 --opt ready=1 --opt seed=11 --opt botlevel=0)
: > "$O/capybaraferry-sinking.input"
scenario sinking $((f - 40)) 200 bot=1 ready=1 seed=11 botlevel=0 botruns=2
: > "$O/capybaraferry-over.input"
scenario over $((f + 12)) 400 bot=1 ready=1 seed=11 botlevel=0 botruns=2
f=$(over --opt bot=2 --opt ready=1 --opt seed=5 --opt botstop=20)
: > "$O/capybaraferry-results2.input"
scenario results2 $((f + 12)) 300 bot=2 ready=1 seed=5 botstop=20 botruns=2
exit $fail
