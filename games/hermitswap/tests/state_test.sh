#!/bin/sh
# Hermit Swap save states: at the title, in a run (in a pool, at night, with the tide at its heels), paused, with a finger
# down, as the crab is washed away and on the game-over panel: save, play on, load, play the same frames again: the state
# and the picture must be the same frame by frame, in this process and in a fresh one; bad states are refused
# (sdk/tests/test_states.c).
#   state_test.sh <hermitswap_test_states> <out dir>
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/hermitswap/LICENSE.
T=$1
O=${2:-/tmp/states}
mkdir -p "$O"
fail=0
# scenario <name> <frames> <frames after> <input script> [options]
scenario() {
    name=$1; n=$2; m=$3; shift 3
    printf "$1" > "$O/hermitswap-$name.input"; shift
    opts=""
    for o in "$@"; do opts="$opts --opt $o"; done
    out=$($T $opts --input "$O/hermitswap-$name.input" --frames "$n" --after "$m" --out "$O/hermitswap-$name" --shot "$O/hermitswap-$name.png" 2>&1)
    if echo "$out" | grep -q "all passed"; then echo "  ok   $name: saved at frame $n, $m frames replayed the same, bad states refused"
    else echo "  FAIL $name:"; echo "$out" | grep -v "^\[rs\]" | grep "FAIL\|first\|states:"; fail=1; fi
    out=$($T $opts --input "$O/hermitswap-$name.input" --resume "$O/hermitswap-$name" 2>&1)
    if echo "$out" | grep -q "all passed"; then echo "  ok   $name: a fresh process resumes from it the same"
    else echo "  FAIL $name (fresh process):"; echo "$out" | grep "FAIL\|first"; fail=1; fi
}
scenario title 60 300 "150 tap A\n"
scenario run 1500 700 "" bot=1 ready=1
# the opening's pool (seed 7), the night of a good run (seed 11), the tide of the fifth minute behind a bell
scenario pool 640 300 "" bot=1 ready=1 seed=7 botlevel=2
scenario night 5700 300 "" bot=1 ready=1 seed=11 botlevel=3
scenario tide 280 300 "" ready=1 seed=5 worn=3 claw=2 time=300
scenario paused 450 300 "400 tap SELECT\n520 tap SELECT\n" bot=1 ready=1
# a finger down across the save
scenario touch 450 300 "20 tap-at 50%% 50%%\n400 touch 80%% 70%%\n470 up\n500 tap-at 20%% 70%%\n" seed=4
# the crab goes out to sea, the panel, then the next run: the frame of the panel is the headless runner's
E="ready=1 seed=5 worn=3 claw=2 time=300"
f=$("$(dirname "$T")/hermitswap_headless" --frames 3000 --opt music=0 $(for o in $E; do echo "--opt $o"; done) 2>&1 | sed -n 's/.*run 1 over at frame \([0-9]*\).*/\1/p' | head -1)
scenario washed $((f - 40)) 200 "" $E
scenario over $((f + 12)) 400 "$((f + 80)) tap A\n$((f + 120)) tap A\n" $E
exit $fail
