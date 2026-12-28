#!/bin/sh
# Toucan Tempo save states: at the title (with players joining), in a run, 2 players, 4 players, paused, and on the
# game-over panel and the 4-player results: save, play on, load, play the same frames again: the state and the
# picture must be the same frame by frame, in this process and in a fresh one; bad states are refused
# (sdk/tests/test_states.c).
#   state_test.sh <toucantempo_test_states> <out dir>
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/toucantempo/LICENSE.
T=$1
O=${2:-/tmp/states}
mkdir -p "$O"
fail=0
scenario() {
    name=$1; n=$2; m=$3; shift 3
    opts=""
    for o in "$@"; do opts="$opts --opt $o"; done
    out=$($T $opts --input "$O/toucantempo-$name.input" --frames "$n" --after "$m" --out "$O/toucantempo-$name" --shot "$O/toucantempo-$name.png" 2>&1)
    if echo "$out" | grep -q "all passed"; then echo "  ok   $name: saved at frame $n, $m frames replayed the same, bad states refused"
    else echo "  FAIL $name:"; echo "$out" | grep -v "^\[rs\]" | grep "FAIL\|first\|states:"; fail=1; fi
    out=$($T $opts --input "$O/toucantempo-$name.input" --resume "$O/toucantempo-$name" 2>&1)
    if echo "$out" | grep -q "all passed"; then echo "  ok   $name: a fresh process resumes from it the same"
    else echo "  FAIL $name (fresh process):"; echo "$out" | grep "FAIL\|first"; fail=1; fi
}

printf "150 tap A\n" > "$O/toucantempo-title.input"
scenario title 60 200
# the title's lobby is saved: players join before and after the save, then P1 starts
printf "20 P2 tap A\n50 P3 tap A\n90 P4 tap A\n110 P3 tap B\n150 tap A\n" > "$O/toucantempo-lobby.input"
scenario lobby 60 200
: > "$O/toucantempo-run.input"
scenario run 1500 700 bot=1 ready=1
# round the end of the song: the last two rounds, the loop, a new tempo
: > "$O/toucantempo-loop.input"
scenario loop 700 500 bot=1 ready=1 round=42 band=4
# the dawn: the armadillo is on its way
: > "$O/toucantempo-dawn.input"
scenario dawn 335 500 bot=1 ready=1 round=25 band=2
: > "$O/toucantempo-tempo.input"
scenario tempo 375 700 bot=1 ready=1 round=17 band=2
printf "20 P2 tap A\n40 tap A\n" > "$O/toucantempo-race.input"
i=60
while [ $i -lt 900 ]; do
    { echo "$i tap LEFT"; echo "$((i + 7)) P2 tap A"; echo "$((i + 18)) tap B"; echo "$((i + 25)) P2 tap DOWN"; } >> "$O/toucantempo-race.input"
    i=$((i + 36))
done
scenario race 300 400
: > "$O/toucantempo-run4.input"
scenario run4 1500 500 bot=4 ready=1
printf "400 tap SELECT\n520 tap SELECT\n" > "$O/toucantempo-paused.input"
scenario paused 450 300 bot=1 ready=1
# in the count after a pause
printf "400 tap SELECT\n420 tap SELECT\n" > "$O/toucantempo-count.input"
scenario count 450 300 bot=1 ready=1
# a player on the pad: the delay learned so far is in the state
printf "30 tap A\n405 tap LEFT\n441 tap LEFT\n477 tap LEFT\n837 tap A\n873 tap A\n909 tap B\n" > "$O/toucantempo-pad.input"
scenario pad 600 400 seed=4
# the end of the concert (the logs split; up to the game over, which writes the battery save), the panel, then the next run (the
# frame of the panel is the headless runner's; saved after it: the battery save is not part of a state)
over() { "$(dirname "$T")/toucantempo_headless" --frames 20000 --opt music=0 --opt ready=1 --opt seed=5 --opt botstop=20 "$@" 2>&1 | sed -n 's/.*run 1 over at frame \([0-9]*\).*/\1/p' | head -1; }
f=$(over --opt bot=1)
: > "$O/toucantempo-end.input"
scenario end $((f - 60)) 50 bot=1 seed=5 botstop=20 ready=1 botruns=2
: > "$O/toucantempo-over.input"
scenario over $((f + 30)) 400 bot=1 seed=5 botstop=20 ready=1 botruns=2
f=$(over --opt bot=4)
: > "$O/toucantempo-results4.input"
scenario results4 $((f + 30)) 300 bot=4 seed=5 botstop=20 ready=1 botruns=2
exit $fail
