#!/bin/sh
# Walrus Volley save states: at the title (with players joining), in a run, 2 players, 4 players, paused, and as the next
# rival comes, in the endless rally, on the game-over panel and the 4-player results: save, play on, load, play the same
# frames again: the state and the picture must be the same frame by frame, in this process and in a fresh one; bad
# states are refused
# (sdk/tests/test_states.c).
#   state_test.sh <walrusvolley_test_states> <out dir>
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/walrusvolley/LICENSE.
T=$1
O=${2:-/tmp/states}
mkdir -p "$O"
fail=0
scenario() {
    name=$1; n=$2; m=$3; shift 3
    opts=""
    for o in "$@"; do opts="$opts --opt $o"; done
    out=$($T $opts --input "$O/walrusvolley-$name.input" --frames "$n" --after "$m" --out "$O/walrusvolley-$name" --shot "$O/walrusvolley-$name.png" 2>&1)
    if echo "$out" | grep -q "all passed"; then echo "  ok   $name: saved at frame $n, $m frames replayed the same, bad states refused"
    else echo "  FAIL $name:"; echo "$out" | grep -v "^\[rs\]" | grep "FAIL\|first\|states:"; fail=1; fi
    out=$($T $opts --input "$O/walrusvolley-$name.input" --resume "$O/walrusvolley-$name" 2>&1)
    if echo "$out" | grep -q "all passed"; then echo "  ok   $name: a fresh process resumes from it the same"
    else echo "  FAIL $name (fresh process):"; echo "$out" | grep "FAIL\|first"; fail=1; fi
}

printf "150 tap A\n" > "$O/walrusvolley-title.input"
scenario title 60 200
# the title's lobby is saved: players join before and after the save, then P1 starts
printf "20 P2 tap A\n50 P3 tap A\n90 P4 tap A\n110 P3 tap B\n150 tap A\n" > "$O/walrusvolley-lobby.input"
scenario lobby 60 200
: > "$O/walrusvolley-run.input"
scenario run 1500 700 bot=1 ready=1
printf "20 P2 tap A\n40 tap A\n" > "$O/walrusvolley-race.input"
i=60
while [ $i -lt 900 ]; do
    { echo "$i LEFT"; echo "$((i + 20)) A"; echo "$((i + 90)) -"
      echo "$((i + 7)) P2 RIGHT"; echo "$((i + 27)) P2 A"; echo "$((i + 97)) P2 -"; } >> "$O/walrusvolley-race.input"
    i=$((i + 110))
done
scenario race 300 400
: > "$O/walrusvolley-run4.input"
scenario run4 1500 500 bot=4 ready=1
printf "400 tap SELECT\n520 tap SELECT\n" > "$O/walrusvolley-paused.input"
scenario paused 450 300 bot=1 ready=1
# a finger down across the save
printf "20 tap-at 50%% 12%%\n400 touch 30%% 88%%\n470 move 6%% 88%%\n600 up\n" > "$O/walrusvolley-touch.input"
scenario touch 450 300 seed=4
# two friends on one phone
printf "210 T1 touch 38%% 95%%\n260 T2 touch 58%% 95%%\n400 T1 up\n410 T2 up\n" > "$O/walrusvolley-couch.input"
scenario couch 300 300 couch=1 ready=1 seed=4
# a rival beaten, the next one comes in with its hat and its colours (seed 8: frame 2954)
: > "$O/walrusvolley-next.input"
scenario next 2985 500 bot=1 botlevel=2 seed=8 ready=1
: > "$O/walrusvolley-endless.input"
scenario endless 700 300 bot=1 botlevel=2 rung=8 seed=1 ready=1
# the panel (nobody plays: seed 3, from frame 2107), back to the title, the next run
printf "2217 tap A\n2277 tap A\n" > "$O/walrusvolley-over.input"
scenario over 2167 300 seed=3 ready=1
# the results of four
: > "$O/walrusvolley-results4.input"
scenario results4 2600 300 bot=4 seed=5 botstop=2 ready=1 botruns=2
exit $fail
