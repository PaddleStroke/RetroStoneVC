#!/bin/sh
# Magpie Heist save states: at the title, in a run, in the alarm, on the way out of a room, paused and on the
# game-over panel: save, play on, load, play the same frames again: the state and the picture must be the same frame by
# frame, in this process and in a fresh one; bad states are refused (sdk/tests/test_states.c).
#   state_test.sh <magpieheist_test_states> <out dir>
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/magpieheist/LICENSE.
T=$1
O=${2:-/tmp/states}
. "$(dirname "$0")/way.sh"
mkdir -p "$O"
fail=0
scenario() {
    name=$1; n=$2; m=$3; shift 3
    opts=""
    for o in "$@"; do opts="$opts --opt $o"; done
    out=$($T $opts --input "$O/magpieheist-$name.input" --frames "$n" --after "$m" --out "$O/magpieheist-$name" --shot "$O/magpieheist-$name.png" 2>&1)
    if echo "$out" | grep -q "all passed"; then echo "  ok   $name: saved at frame $n, $m frames replayed the same, bad states refused"
    else echo "  FAIL $name:"; echo "$out" | grep -v "^\[rs\]" | grep "FAIL\|first\|states:"; fail=1; fi
    out=$($T $opts --input "$O/magpieheist-$name.input" --resume "$O/magpieheist-$name" 2>&1)
    if echo "$out" | grep -q "all passed"; then echo "  ok   $name: a fresh process resumes from it the same"
    else echo "  FAIL $name (fresh process):"; echo "$out" | grep "FAIL\|first"; fail=1; fi
}

echo "150 tap A" > "$O/magpieheist-title.input"
scenario title 100 200
: > "$O/magpieheist-run.input"
scenario run 700 600 bot=1 ready=1 seed=5
{ echo "20 tap A"; way 55 uuuuu; } > "$O/magpieheist-alarm.input"
scenario alarm 200 400
{ echo "20 tap A"; way 55 $JEWEL; } > "$O/magpieheist-out.input"
scenario out 190 300
printf "400 tap SELECT\n520 tap SELECT\n" > "$O/magpieheist-paused.input"
scenario paused 450 300 bot=1 ready=1 seed=5
: > "$O/magpieheist-lamps.input"
scenario lamps 300 500 bot=1 botlevel=0 room=36 ready=1 touch=1
: > "$O/magpieheist-over.input"
f=$($T --opt bot=1 --opt botstop=1 --opt ready=1 --opt seed=3 --input "$O/magpieheist-over.input" --frames 6000 --after 1 2>&1 | sed -n 's/.*run 1 over at frame \([0-9]*\).*/\1/p' | head -1)
scenario over $((${f:-3500} + 20)) 400 bot=1 botstop=1 ready=1 botruns=2 seed=3
exit $fail
