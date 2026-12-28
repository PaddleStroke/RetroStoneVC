#!/bin/sh
# Badger Junction save states: at the title, with one train, with four, in the crash, paused and on the game-over panel: save,
# play on, load, play the same frames again: the state and the picture must be the same frame by frame, in this process and in a
# fresh one; bad states are refused (sdk/tests/test_states.c).
#   state_test.sh <badgerjunction_test_states> <out dir>
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/badgerjunction/LICENSE.
T=$1
O=${2:-/tmp/states}
mkdir -p "$O"
fail=0
scenario() {
    name=$1; n=$2; m=$3; shift 3
    opts=""
    for o in "$@"; do opts="$opts --opt $o"; done
    out=$($T $opts --input "$O/badgerjunction-$name.input" --frames "$n" --after "$m" --out "$O/badgerjunction-$name" --shot "$O/badgerjunction-$name.png" 2>&1)
    if echo "$out" | grep -q "all passed"; then echo "  ok   $name: saved at frame $n, $m frames replayed the same, bad states refused"
    else echo "  FAIL $name:"; echo "$out" | grep -v "^\[rs\]" | grep "FAIL\|first\|states:"; fail=1; fi
    out=$($T $opts --input "$O/badgerjunction-$name.input" --resume "$O/badgerjunction-$name" 2>&1)
    if echo "$out" | grep -q "all passed"; then echo "  ok   $name: a fresh process resumes from it the same"
    else echo "  FAIL $name (fresh process):"; echo "$out" | grep "FAIL\|first"; fail=1; fi
}

echo "150 tap A" > "$O/badgerjunction-title.input"
scenario title 100 300
printf "20 tap A\n60 tap A\n" > "$O/badgerjunction-first.input"
scenario first 200 500
: > "$O/badgerjunction-run.input"
scenario run 900 900 bot=1 ready=1 botlevel=2 sent=40 seed=5
: > "$O/badgerjunction-crash.input"
scenario crash 610 300 bot=1 botlevel=4 ready=1 seed=5 botruns=2
printf "400 tap SELECT\n520 tap SELECT\n" > "$O/badgerjunction-paused.input"
scenario paused 450 300 bot=1 ready=1 seed=5
: > "$O/badgerjunction-over.input"
scenario over 700 300 bot=1 botlevel=4 ready=1 botruns=2 seed=5
exit $fail
