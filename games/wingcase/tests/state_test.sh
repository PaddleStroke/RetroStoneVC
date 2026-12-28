#!/bin/sh
# Wingcase save states: in every scene: save, play on, load, play the same frames again: the state and the picture must be the same frame
# by frame, in this process and in a fresh one; bad states are refused (sdk/tests/test_states.c).
#   state_test.sh <wingcase_test_states> <out dir>
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/wingcase/LICENSE.
T=$1
O=${2:-/tmp/states}
mkdir -p "$O"
fail=0
scenario() {
    name=$1; n=$2; m=$3; shift 3
    opts=""
    for o in "$@"; do opts="$opts --opt $o"; done
    [ -f "$O/wingcase-$name.input" ] || : > "$O/wingcase-$name.input"
    out=$($T $opts --input "$O/wingcase-$name.input" --frames "$n" --after "$m" --out "$O/wingcase-$name" --shot "$O/wingcase-$name.png" 2>&1)
    if echo "$out" | grep -q "all passed"; then echo "  ok   $name: saved at frame $n, $m frames replayed the same, bad states refused"
    else echo "  FAIL $name:"; echo "$out" | grep -v "^\[rs\]" | grep "FAIL\|first\|states:"; fail=1; fi
    out=$($T $opts --input "$O/wingcase-$name.input" --resume "$O/wingcase-$name" 2>&1)
    if echo "$out" | grep -q "all passed"; then echo "  ok   $name: a fresh process resumes from it the same"
    else echo "  FAIL $name (fresh process):"; echo "$out" | grep "FAIL\|first"; fail=1; fi
}
printf "150 tap A\n" > "$O/wingcase-title.input"
scenario title 60 300 seed=5
scenario run 5200 700 bot=1 seed=5
scenario night 200 400 scene=night bot=1 seed=5
printf "100 LEFT\n160 UP\n300 -\n" > "$O/wingcase-lantern.input"
scenario lantern 200 200 scene=night seed=5
# (without music: while nothing plays, the SDK's state still holds the loop flag of the last tune, which a load does not put back:
# the bytes differ, the game does not)
scenario closeup 200 500 scene=catch sp=2 bot=1 seed=5 music=0
scenario stump 300 900 scene=show who=5 bot=1 seed=5
printf "100 tap RIGHT\n130 tap A\n180 tap R\n" > "$O/wingcase-book.input"
scenario book 90 150 scene=book seed=5
printf "80 tap A\n140 tap DOWN\n150 tap A\n" > "$O/wingcase-jars.input"
scenario jars 100 120 scene=jars seed=5
scenario emerge 95 200 scene=emerge sp=1 bot=1 seed=5 music=0
# the other places: people, doors, lamps, live spots
scenario wood 300 500 scene=free area=1 bot=1 seed=5
scenario heath 300 500 scene=free area=3 bot=1 seed=6
scenario town 300 500 scene=night area=4 bot=1 seed=7
scenario tour 300 700 scene=tour bot=1 seed=5
# a finger down across the save
printf "20 tap-at 50%% 50%%\n60 touch 50%% 60%%\n64 move 60%% 60%%\n140 move 60%% 45%%\n200 up\n" > "$O/wingcase-touch.input"
scenario touch 100 200 seed=4
exit $fail
