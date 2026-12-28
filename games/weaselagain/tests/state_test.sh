#!/bin/sh
# Weasel, Again save states: at the title, in the middle of a loop with past selves, in the rewind, paused and on the
# game-over panel: save, play on, load, play the same frames again: the state and the picture must be the same frame by
# frame, in this process and in a fresh one; bad states are refused (sdk/tests/test_states.c).
#   state_test.sh <weaselagain_test_states> <out dir>
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/weaselagain/LICENSE.
T=$1
O=${2:-/tmp/states}
mkdir -p "$O"
fail=0
scenario() {
    name=$1; n=$2; m=$3; shift 3
    opts=""
    for o in "$@"; do opts="$opts --opt $o"; done
    out=$($T $opts --input "$O/weaselagain-$name.input" --frames "$n" --after "$m" --out "$O/weaselagain-$name" --shot "$O/weaselagain-$name.png" 2>&1)
    if echo "$out" | grep -q "all passed"; then echo "  ok   $name: saved at frame $n, $m frames replayed the same, bad states refused"
    else echo "  FAIL $name:"; echo "$out" | grep -v "^\[rs\]" | grep "FAIL\|first\|states:"; fail=1; fi
    out=$($T $opts --input "$O/weaselagain-$name.input" --resume "$O/weaselagain-$name" 2>&1)
    if echo "$out" | grep -q "all passed"; then echo "  ok   $name: a fresh process resumes from it the same"
    else echo "  FAIL $name (fresh process):"; echo "$out" | grep "FAIL\|first"; fail=1; fi
}

printf "150 tap A\n" > "$O/weaselagain-title.input"
scenario title 60 200
: > "$O/weaselagain-run.input"
scenario run 700 600 bot=1 ready=1 seed=5
printf "20 tap A\n70 UP\n100 -\n104 RIGHT\n122 -\n190 tap A\n260 RIGHT\n400 -\n" > "$O/weaselagain-rewind.input"
scenario rewind 210 400
printf "400 tap SELECT\n520 tap SELECT\n" > "$O/weaselagain-paused.input"
scenario paused 450 300 bot=1 ready=1 seed=5
: > "$O/weaselagain-dog.input"
scenario dog 500 500 bot=1 botlevel=2 room=20 ready=1
: > "$O/weaselagain-over.input"
scenario over 700 400 bot=1 botstop=1 ready=1 botruns=2
exit $fail
