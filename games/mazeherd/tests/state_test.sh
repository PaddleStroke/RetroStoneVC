#!/bin/sh
# Bunny Bedlam save states: at the title, in a night, a hug that ends one, with four players, paused and on the results: save,
# play on, load, play the same frames again: the state and the picture must be the same frame by frame, in this process and
# in a fresh one; bad states are refused (sdk/tests/test_states.c).
#   state_test.sh <mazeherd_test_states> <out dir>
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/mazeherd/LICENSE.
T=$1
O=${2:-/tmp/states}
mkdir -p "$O"
fail=0
scenario() {
    name=$1; n=$2; m=$3; shift 3
    opts=""
    for o in "$@"; do opts="$opts --opt $o"; done
    out=$($T $opts --input "$O/mazeherd-$name.input" --frames "$n" --after "$m" --out "$O/mazeherd-$name" --shot "$O/mazeherd-$name.png" 2>&1)
    if echo "$out" | grep -q "all passed"; then echo "  ok   $name: saved at frame $n, $m frames replayed the same, bad states refused"
    else echo "  FAIL $name:"; echo "$out" | grep -v "^\[rs\]" | grep "FAIL\|first\|states:"; fail=1; fi
    out=$($T $opts --input "$O/mazeherd-$name.input" --resume "$O/mazeherd-$name" 2>&1)
    if echo "$out" | grep -q "all passed"; then echo "  ok   $name: a fresh process resumes from it the same"
    else echo "  FAIL $name (fresh process):"; echo "$out" | grep "FAIL\|first"; fail=1; fi
}

echo "150 tap A" > "$O/mazeherd-title.input"
scenario title 100 200
: > "$O/mazeherd-run.input"
scenario run 700 600 bot=1 ready=1 seed=5
: > "$O/mazeherd-hugged.input"
scenario hugged 2240 400 bot=1 botlevel=0 ready=1 seed=1 touch=1
: > "$O/mazeherd-four.input"
scenario four 2500 500 bot=2 players=4 night=3 ready=1 seed=8
printf "400 tap SELECT\n520 tap SELECT\n" > "$O/mazeherd-paused.input"
scenario paused 450 300 bot=1 ready=1 seed=5
: > "$O/mazeherd-over.input"
scenario over 10850 400 bot=1 botlevel=2 ready=1 botruns=2 seed=3
exit $fail
