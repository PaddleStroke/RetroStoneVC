#!/bin/sh
# Firefly Lasso save states: at the title (with player 2 joining), in a run, 2 players, paused, a finger's line half flown,
# the light just running through a loop, a late run with every pest, the last light out, the game-over panel and the
# results: save, play on, load, play the same frames again: the state and the picture must be the same frame by frame, in
# this process and in a fresh one; bad states are refused (sdk/tests/test_states.c).
#   state_test.sh <fireflylasso_test_states> <out dir>
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/fireflylasso/LICENSE.
T=$1
O=${2:-/tmp/states}
mkdir -p "$O"
fail=0
scenario() {
    name=$1; n=$2; m=$3; shift 3
    opts=""
    for o in "$@"; do opts="$opts --opt $o"; done
    out=$($T $opts --input "$O/fireflylasso-$name.input" --frames "$n" --after "$m" --out "$O/fireflylasso-$name" --shot "$O/fireflylasso-$name.png" 2>&1)
    if echo "$out" | grep -q "all passed"; then echo "  ok   $name: saved at frame $n, $m frames replayed the same, bad states refused"
    else echo "  FAIL $name:"; echo "$out" | grep -v "^\[rs\]" | grep "FAIL\|first\|states:"; fail=1; fi
    out=$($T $opts --input "$O/fireflylasso-$name.input" --resume "$O/fireflylasso-$name" 2>&1)
    if echo "$out" | grep -q "all passed"; then echo "  ok   $name: a fresh process resumes from it the same"
    else echo "  FAIL $name (fresh process):"; echo "$out" | grep "FAIL\|first"; fail=1; fi
}

printf "150 tap A\n" > "$O/fireflylasso-title.input"
scenario title 60 200
# the title's lobby is saved: player 2 joins before the save, leaves and joins after it, then P1 starts
printf "20 P2 tap A\n80 P2 tap B\n110 P2 tap A\n150 tap A\n" > "$O/fireflylasso-lobby.input"
scenario lobby 60 200
for s in run two late light out over results; do : > "$O/fireflylasso-$s.input"; done
scenario run 1500 700 bot=1 ready=1
scenario two 1500 500 bot=2 ready=1
printf "400 tap SELECT\n520 tap SELECT\n" > "$O/fireflylasso-paused.input"
scenario paused 450 300 bot=1 ready=1
# a finger down across the save, a line still to fly
printf "20 tap-at 50%% 50%%\n60 touch @200 @120\n64 move @160 @80\n68 move @120 @120\n72 move @160 @160\n82 move @200 @122\n84 up\n" > "$O/fireflylasso-touch.input"
scenario touch 74 300 seed=4
# every pest, many fireflies
scenario late 400 500 bot=2 seed=6 ready=1 time=150
# seed 7: the first loop closes at frame 115: its light is half way
scenario light 121 200 bot=1 seed=7 ready=1
# the bot stops at 30 points: the last light goes out, the panel comes, then the next run
over=$($T --opt bot=1 --opt seed=5 --opt botstop=30 --opt ready=1 --opt botruns=2 --input "$O/fireflylasso-out.input" --frames 5000 --after 1 --out "$O/fireflylasso-find" 2>&1 | sed -n 's/.*run 1 over at frame \([0-9]*\).*/\1/p' | head -1)
over=${over:-2500}
scenario out $((over - 60)) 200 bot=1 seed=5 botstop=30 ready=1 botruns=2
scenario over $((over + 30)) 300 bot=1 seed=5 botstop=30 ready=1 botruns=2
over=$($T --opt bot=2 --opt seed=5 --opt botstop=30 --opt ready=1 --opt botruns=2 --input "$O/fireflylasso-out.input" --frames 6000 --after 1 --out "$O/fireflylasso-find" 2>&1 | sed -n 's/.*run 1 over at frame \([0-9]*\).*/\1/p' | head -1)
over=${over:-2500}
scenario results $((over + 25)) 300 bot=2 seed=5 botstop=30 ready=1 botruns=2
rm -f "$O"/fireflylasso-find*
exit $fail
