#!/bin/sh
# Pinball Pond save states: at the title (with players joining), in a run, with three balls, 4 players, paused, and on
# the game-over panel and the 4-player results: save, play on, load, play the same frames again: the state and the
# picture must be the same frame by frame, in this process and in a fresh one; bad states are refused
# (sdk/tests/test_states.c).
#   state_test.sh <pinballpond_test_states> <out dir>
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/pinballpond/LICENSE.
T=$1
O=${2:-/tmp/states}
mkdir -p "$O"
fail=0
scenario() {
    name=$1; n=$2; m=$3; shift 3
    opts=""
    for o in "$@"; do opts="$opts --opt $o"; done
    out=$($T $opts --input "$O/pinballpond-$name.input" --frames "$n" --after "$m" --out "$O/pinballpond-$name" --shot "$O/pinballpond-$name.png" 2>&1)
    if echo "$out" | grep -q "all passed"; then echo "  ok   $name: saved at frame $n, $m frames replayed the same, bad states refused"
    else echo "  FAIL $name:"; echo "$out" | grep -v "^\[rs\]" | grep "FAIL\|first\|states:"; fail=1; fi
    out=$($T $opts --input "$O/pinballpond-$name.input" --resume "$O/pinballpond-$name" 2>&1)
    if echo "$out" | grep -q "all passed"; then echo "  ok   $name: a fresh process resumes from it the same"
    else echo "  FAIL $name (fresh process):"; echo "$out" | grep "FAIL\|first"; fail=1; fi
}

printf "150 tap A\n" > "$O/pinballpond-title.input"
scenario title 60 200
# the title's lobby is saved: players join before and after the save, then P1 starts
printf "20 P2 tap A\n50 P3 tap A\n90 P4 tap A\n110 P3 tap B\n150 tap A\n" > "$O/pinballpond-lobby.input"
scenario lobby 60 200
: > "$O/pinballpond-run.input"
scenario run 1500 700 bot=1 ready=1
: > "$O/pinballpond-multi.input"
scenario multi 900 700 bot=1 ready=1 quest=2 seed=7 botlevel=2
: > "$O/pinballpond-run4.input"
scenario run4 1500 500 bot=4 ready=1
printf "400 tap SELECT\n520 tap SELECT\n" > "$O/pinballpond-paused.input"
scenario paused 450 300 bot=1 ready=1
# a finger down across the save: the ball caught on the flipper, let go after it
printf "20 tap-at 50%% 50%%\n60 touch @60 @200\n80 up\n400 touch @60 @120\n600 up\n" > "$O/pinballpond-touch.input"
scenario touch 450 300 seed=4
# the last ball eaten, the panel, then the next run
over() { $T --opt bot=$1 --opt seed=5 --opt botstop=60 --opt ready=1 --opt botruns=2 --input "$O/pinballpond-run.input" --frames 20000 --after 1 2>&1 |
         sed -n 's/.*run 1 over at frame \([0-9]*\).*/\1/p' | head -1; }
f=$(over 1); f=${f:-2000}
: > "$O/pinballpond-end.input"
scenario end $((f - 30)) 300 bot=1 seed=5 botstop=60 ready=1 botruns=2
: > "$O/pinballpond-over.input"
scenario over $((f + 20)) 400 bot=1 seed=5 botstop=60 ready=1 botruns=2
f=$(over 4); f=${f:-2000}
: > "$O/pinballpond-results4.input"
scenario results4 $((f + 20)) 300 bot=4 seed=5 botstop=60 ready=1 botruns=2
exit $fail
