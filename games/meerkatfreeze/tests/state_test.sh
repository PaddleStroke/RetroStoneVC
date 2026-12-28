#!/bin/sh
# Meerkat Freeze save states: at the title (with players joining), in a run, 2 players, 4 players, paused, and on the
# game-over panel and the 4-player results: save, play on, load, play the same frames again: the state and the
# picture must be the same frame by frame, in this process and in a fresh one; bad states are refused
# (sdk/tests/test_states.c).
#   state_test.sh <meerkatfreeze_test_states> <out dir>
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/meerkatfreeze/LICENSE.
T=$1
O=${2:-/tmp/states}
mkdir -p "$O"
fail=0
scenario() {
    name=$1; n=$2; m=$3; shift 3
    opts=""
    for o in "$@"; do opts="$opts --opt $o"; done
    out=$($T $opts --input "$O/meerkatfreeze-$name.input" --frames "$n" --after "$m" --out "$O/meerkatfreeze-$name" --shot "$O/meerkatfreeze-$name.png" 2>&1)
    if echo "$out" | grep -q "all passed"; then echo "  ok   $name: saved at frame $n, $m frames replayed the same, bad states refused"
    else echo "  FAIL $name:"; echo "$out" | grep -v "^\[rs\]" | grep "FAIL\|first\|states:"; fail=1; fi
    out=$($T $opts --input "$O/meerkatfreeze-$name.input" --resume "$O/meerkatfreeze-$name" 2>&1)
    if echo "$out" | grep -q "all passed"; then echo "  ok   $name: a fresh process resumes from it the same"
    else echo "  FAIL $name (fresh process):"; echo "$out" | grep "FAIL\|first"; fail=1; fi
}

printf "150 tap A\n" > "$O/meerkatfreeze-title.input"
scenario title 60 200
# the title's lobby is saved: players join before and after the save, then P1 starts
printf "20 P2 tap A\n50 P3 tap A\n90 P4 tap A\n110 P3 tap B\n150 tap A\n" > "$O/meerkatfreeze-lobby.input"
scenario lobby 60 200
: > "$O/meerkatfreeze-run.input"
scenario run 1500 700 bot=1 ready=1
printf "20 P2 tap A\n40 tap A\n" > "$O/meerkatfreeze-race.input"
i=60
while [ $i -lt 900 ]; do
    { echo "$i A"; echo "$((i + 70)) -"; echo "$((i + 7)) P2 B"; echo "$((i + 60)) P2 -"; } >> "$O/meerkatfreeze-race.input"
    i=$((i + 110))
done
scenario race 300 400
: > "$O/meerkatfreeze-run4.input"
scenario run4 1500 500 bot=4 ready=1
# seen (frame 214): saved while the bird has it, then the panel
printf "2 A\n" > "$O/meerkatfreeze-seen.input"
scenario seen 246 300 seed=5 field=3 ready=1
# two birds, then under the ground to the next field
: > "$O/meerkatfreeze-pair.input"
scenario pair 400 700 bot=1 botlevel=3 seed=5 field=6 ready=1
printf "400 tap SELECT\n520 tap SELECT\n" > "$O/meerkatfreeze-paused.input"
scenario paused 450 300 bot=1 ready=1
# a finger down across the save
printf "20 tap-at 50%% 50%%\n400 touch @118 @120\n470 move @174 @120\n600 up\n" > "$O/meerkatfreeze-touch.input"
scenario touch 450 300 seed=4
# the sun goes down, the panel (seed 5, the bot stops at 300: the panel shows from frame 3072), then the next run
: > "$O/meerkatfreeze-night.input"
scenario night 3020 300 bot=1 seed=5 botstop=300 ready=1 botruns=2
: > "$O/meerkatfreeze-over.input"
scenario over 3110 400 bot=1 seed=5 botstop=300 ready=1 botruns=2
# saved on the results (from frame 2499; after the game over: the battery save is not part of a state), then the next run
: > "$O/meerkatfreeze-results4.input"
scenario results4 2560 300 bot=4 seed=5 botstop=1 ready=1 botruns=2
exit $fail
