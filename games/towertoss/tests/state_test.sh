#!/bin/sh
# Gibbon Gongs save states: at the title, on the map, in the middle of a fall, with a finger pulling, paused, and on the
# panel after a level: save, play on, load, play the same frames again: the state and the picture must be the same frame
# by frame, in this process and in a fresh one; bad states are refused (sdk/tests/test_states.c).
#   state_test.sh <towertoss_test_states> <out dir>
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/towertoss/LICENSE.
T=$1
O=${2:-/tmp/states}
mkdir -p "$O"
fail=0
scenario() {
    name=$1; n=$2; m=$3; shift 3
    opts=""
    for o in "$@"; do opts="$opts --opt $o"; done
    out=$($T $opts --input "$O/towertoss-$name.input" --frames "$n" --after "$m" --out "$O/towertoss-$name" --shot "$O/towertoss-$name.png" 2>&1)
    if echo "$out" | grep -q "all passed"; then echo "  ok   $name: saved at frame $n, $m frames replayed the same, bad states refused"
    else echo "  FAIL $name:"; echo "$out" | grep -v "^\[rs\]" | grep "FAIL\|first\|states:"; fail=1; fi
    out=$($T $opts --input "$O/towertoss-$name.input" --resume "$O/towertoss-$name" 2>&1)
    if echo "$out" | grep -q "all passed"; then echo "  ok   $name: a fresh process resumes from it the same"
    else echo "  FAIL $name (fresh process):"; echo "$out" | grep "FAIL\|first"; fail=1; fi
}

printf "150 tap A\n" > "$O/towertoss-title.input"
scenario title 60 200
printf "30 tap A\n90 tap RIGHT\n120 tap A\n" > "$O/towertoss-map.input"
scenario map 80 200 stars=9
: > "$O/towertoss-run.input"
scenario run 700 500 bot=1 ready=1 level=22 botruns=4
# in the middle of a fall: the durian has just burst at the mill, everything turns
printf "20 touch @200 @120\n24 move @190 @118\n28 move @140 @104\n40 up\n82 tap-at @200 @120\n" > "$O/towertoss-fall.input"
scenario fall 100 400 ready=1 level=21
cp "$O/towertoss-fall.input" "$O/towertoss-fall2.input"
scenario fall2 124 400 ready=1 level=21
# a finger down across the save
printf "20 touch @200 @120\n24 move @190 @118\n28 move @159 @110\n70 move @150 @130\n90 up\n" > "$O/towertoss-pull.input"
scenario pull 50 300 ready=1 level=12
# a rope cut and its load falling, the water
printf "60 tap A\n" > "$O/towertoss-rope.input"
scenario rope 130 300 bot=1 ready=1 level=9 botlevel=2
: > "$O/towertoss-boulder.input"
scenario boulder 130 300 bot=1 ready=1 level=28 botlevel=2
printf "100 tap SELECT\n220 tap SELECT\n" > "$O/towertoss-paused.input"
scenario paused 150 300 bot=1 ready=1
f=$($T --opt bot=1 --opt ready=1 --opt seed=2 --opt botlevel=2 --input "$O/towertoss-run.input" --frames 3000 --after 1 2>&1 |
    sed -n 's/.*run 1 over at frame \([0-9]*\).*/\1/p' | head -1); f=${f:-500}
: > "$O/towertoss-over.input"
scenario over $((f + 20)) 300 bot=1 ready=1 seed=2 botlevel=2 botruns=2
exit $fail
