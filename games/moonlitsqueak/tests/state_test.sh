#!/bin/sh
# Moonlit Squeak save states: at the title, in the dark, in the ring, with owls awake, a finger down, paused, after the
# knock and on the game-over panel: save, play on, load, play the same frames again: the state and the picture must be the
# same frame by frame, in this process and in a fresh one; bad states are refused (sdk/tests/test_states.c).
#   state_test.sh <moonlitsqueak_test_states> <out dir>
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/moonlitsqueak/LICENSE.
T=$1
O=${2:-/tmp/states}
mkdir -p "$O"
fail=0
scenario() {
    name=$1; n=$2; m=$3; shift 3
    opts=""
    for o in "$@"; do opts="$opts --opt $o"; done
    out=$($T $opts --input "$O/moonlitsqueak-$name.input" --frames "$n" --after "$m" --out "$O/moonlitsqueak-$name" --shot "$O/moonlitsqueak-$name.png" 2>&1)
    if echo "$out" | grep -q "all passed"; then echo "  ok   $name: saved at frame $n, $m frames replayed the same, bad states refused"
    else echo "  FAIL $name:"; echo "$out" | grep -v "^\[rs\]" | grep "FAIL\|first\|states:"; fail=1; fi
    out=$($T $opts --input "$O/moonlitsqueak-$name.input" --resume "$O/moonlitsqueak-$name" 2>&1)
    if echo "$out" | grep -q "all passed"; then echo "  ok   $name: a fresh process resumes from it the same"
    else echo "  FAIL $name (fresh process):"; echo "$out" | grep "FAIL\|first"; fail=1; fi
}

echo "150 tap A" > "$O/moonlitsqueak-title.input"
scenario title 100 200
: > "$O/moonlitsqueak-run.input"
scenario run 700 600 bot=1 ready=1
: > "$O/moonlitsqueak-owls.input"
scenario owls 1500 600 bot=1 botlevel=3 ready=1 time=100 god=1 seed=9
printf "40 touch @150 @120\n60 move @150 @140\n110 move @150 @100\n150 up\n" > "$O/moonlitsqueak-finger.input"
scenario finger 80 200 ready=1 seed=5
printf "400 tap SELECT\n520 tap SELECT\n" > "$O/moonlitsqueak-paused.input"
scenario paused 450 300 bot=1 ready=1 seed=5
: > "$O/moonlitsqueak-end.input"
: > "$O/moonlitsqueak-panel.input"
# (after the knock: found by a first run)
f=$($T --opt ready=1 --opt seed=5 --input "$O/moonlitsqueak-end.input" --frames 6000 --after 1 --out "$O/moonlitsqueak-end" 2>&1 |
    sed -n 's/.*run 1 over at frame \([0-9]*\).*/\1/p' | head -1)
scenario end $((${f:-900} - 60)) 400 ready=1 seed=5
scenario panel $((${f:-900} + 12)) 300 ready=1 seed=5
exit $fail
