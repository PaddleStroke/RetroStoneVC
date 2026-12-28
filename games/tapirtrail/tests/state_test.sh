#!/bin/sh
# Tapir Trail save states: on the title, on the map, in a level (the bot: seeds, plants, husks), in a fall, paused, in the cave
# with the water, gliding, in the boss's fight, on the end panel: save, play on, load, play the same frames again: the state and
# the picture must be the same frame by frame, in this process and in a fresh one; bad states are refused (sdk/tests/test_states.c).
#   state_test.sh <tapirtrail_test_states> <out dir> [quick]
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/tapirtrail/LICENSE.
T=$1
O=${2:-/tmp/states}
Q=$3
mkdir -p "$O"
fail=0
scenario() {
    name=$1; n=$2; m=$3; shift 3
    opts=""
    for o in "$@"; do opts="$opts --opt $o"; done
    out=$($T $opts --input "$O/tapirtrail-$name.input" --frames "$n" --after "$m" --out "$O/tapirtrail-$name" --shot "$O/tapirtrail-$name.png" 2>&1)
    if echo "$out" | grep -q "all passed"; then echo "  ok   $name: saved at frame $n, $m frames replayed the same, bad states refused"
    else echo "  FAIL $name:"; echo "$out" | grep -v "^\[rs\]" | grep "FAIL\|first\|states:"; fail=1; fi
    out=$($T $opts --input "$O/tapirtrail-$name.input" --resume "$O/tapirtrail-$name" 2>&1)
    if echo "$out" | grep -q "all passed"; then echo "  ok   $name: a fresh process resumes from it the same"
    else echo "  FAIL $name (fresh process):"; echo "$out" | grep "FAIL\|first"; fail=1; fi
}
printf "100 tap A\n" > "$O/tapirtrail-title.input"
scenario title 60 200
: > "$O/tapirtrail-run.input"
scenario run 800 500 bot=1 ready=1
printf "150 tap START\n220 tap START\n" > "$O/tapirtrail-paused.input"
scenario paused 180 200 bot=1 ready=1
if [ -z "$Q" ]; then
    printf "30 tap RIGHT\n90 tap RIGHT\n150 tap A\n" > "$O/tapirtrail-map.input"
    scenario map 50 250 map=1 unlock=1
    printf "0 RIGHT\n60 A+RIGHT\n66 RIGHT\n120 A+RIGHT\n126 RIGHT\n180 A+RIGHT\n186 RIGHT\n240 A+RIGHT\n246 RIGHT\n" > "$O/tapirtrail-fall.input"
    scenario fall 300 300 ready=1 level=5
    : > "$O/tapirtrail-cave.input"
    scenario cave 900 500 bot=1 ready=1 level=4
    : > "$O/tapirtrail-glide.input"
    scenario glide 210 500 bot=1 ready=1 level=5
    : > "$O/tapirtrail-boss.input"
    scenario boss 700 600 bot=1 ready=1 level=6
    for s in water:900 bells:1000 frost:900 dust:1100 ; do
        case $s in water*) l=8;; bells*) l=17;; frost*) l=20;; dust*) l=27;; esac
        : > "$O/tapirtrail-${s%:*}.input"
        scenario "${s%:*}" "${s#*:}" 400 bot=1 ready=1 level=$l
    done
    for l in 12 18 24 30; do
        : > "$O/tapirtrail-boss$l.input"
        scenario "boss$l" 1000 500 bot=1 ready=1 level=$l
    done
    : > "$O/tapirtrail-ending.input"
    scenario ending 700 300 end=1
    : > "$O/tapirtrail-end.input"
    scenario end 2530 300 bot=1 ready=1 level=4
fi
exit $fail
