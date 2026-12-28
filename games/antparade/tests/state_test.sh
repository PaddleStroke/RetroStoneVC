#!/bin/sh
# Crumb Parade save states: at the title, while a line is drawn, in a run, under the shoe and the rain, as a garden gives way
# to the next, paused and on the game-over panel: save, play on, load, play the same frames again: the state and the picture
# must be the same frame by frame, in this process and in a fresh one; bad states are refused (sdk/tests/test_states.c).
#   state_test.sh <antparade_test_states> <out dir>
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/antparade/LICENSE.
T=$1
O=${2:-/tmp/states}
. "$(dirname "$0")/way.sh"
mkdir -p "$O"
fail=0
scenario() {
    name=$1; n=$2; m=$3; shift 3
    opts=""
    for o in "$@"; do opts="$opts --opt $o"; done
    out=$($T $opts --input "$O/antparade-$name.input" --frames "$n" --after "$m" --out "$O/antparade-$name" --shot "$O/antparade-$name.png" 2>&1)
    if echo "$out" | grep -q "all passed"; then echo "  ok   $name: saved at frame $n, $m frames replayed the same, bad states refused"
    else echo "  FAIL $name:"; echo "$out" | grep -v "^\[rs\]" | grep "FAIL\|first\|states:"; fail=1; fi
    out=$($T $opts --input "$O/antparade-$name.input" --resume "$O/antparade-$name" 2>&1)
    if echo "$out" | grep -q "all passed"; then echo "  ok   $name: a fresh process resumes from it the same"
    else echo "  FAIL $name (fresh process):"; echo "$out" | grep "FAIL\|first"; fail=1; fi
}

echo "150 tap A" > "$O/antparade-title.input"
scenario title 100 200
{ echo "20 tap A"; finger 80 "$ROUND"; } > "$O/antparade-line.input"
scenario line 110 400
: > "$O/antparade-run.input"
scenario run 700 600 bot=1 ready=1 seed=5
: > "$O/antparade-shoe.input"
scenario shoe 420 500 bot=1 ready=1 seed=9 garden=13 stage=9
: > "$O/antparade-next.input"
scenario next 818 300 bot=1 botlevel=2 ready=1 seed=7        # in the dark: the ground is half painted
printf "400 tap SELECT\n520 tap SELECT\n" > "$O/antparade-paused.input"
scenario paused 450 300 bot=1 ready=1 seed=5
: > "$O/antparade-over.input"
scenario over 1530 400 bot=1 botstop=1 ready=1 botruns=2 seed=3
exit $fail
