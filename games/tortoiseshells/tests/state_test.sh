#!/bin/sh
# Tortoise Shells save states: at the title (with players joining), in a run, 2 players, 4 players, with the big
# tortoise, paused, with fingers down, on the game-over panel and before the 4-player results: save, play on, load, play the same frames again: the state and the
# picture must be the same frame by frame, in this process and in a fresh one; bad states are refused
# (sdk/tests/test_states.c).
#   state_test.sh <tortoiseshells_test_states> <out dir>
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/tortoiseshells/LICENSE.
T=$1
O=${2:-/tmp/states}
mkdir -p "$O"
fail=0
scenario() {
    name=$1; n=$2; m=$3; shift 3
    opts=""
    for o in "$@"; do opts="$opts --opt $o"; done
    out=$($T $opts --input "$O/tortoiseshells-$name.input" --frames "$n" --after "$m" --out "$O/tortoiseshells-$name" --shot "$O/tortoiseshells-$name.png" 2>&1)
    if echo "$out" | grep -q "all passed"; then echo "  ok   $name: saved at frame $n, $m frames replayed the same, bad states refused"
    else echo "  FAIL $name:"; echo "$out" | grep -v "^\[rs\]" | grep "FAIL\|first\|states:"; fail=1; fi
    out=$($T $opts --input "$O/tortoiseshells-$name.input" --resume "$O/tortoiseshells-$name" 2>&1)
    if echo "$out" | grep -q "all passed"; then echo "  ok   $name: a fresh process resumes from it the same"
    else echo "  FAIL $name (fresh process):"; echo "$out" | grep "FAIL\|first"; fail=1; fi
}

printf "150 tap A\n" > "$O/tortoiseshells-title.input"
scenario title 60 200
# the title's lobby is saved: players join before and after the save, then P1 starts
printf "20 P2 tap A\n50 P3 tap A\n90 P4 tap A\n110 P3 tap B\n150 tap A\n" > "$O/tortoiseshells-lobby.input"
scenario lobby 60 200
: > "$O/tortoiseshells-run.input"
scenario run 1500 700 bot=1 ready=1
printf "20 P2 tap A\n40 tap A\n" > "$O/tortoiseshells-race.input"
i=110
while [ $i -lt 900 ]; do
    { echo "$i RIGHT"; echo "$((i + 30)) A"; echo "$((i + 36)) -"
      echo "$((i + 7)) P2 LEFT"; echo "$((i + 37)) P2 A"; echo "$((i + 77)) P2 -"; } >> "$O/tortoiseshells-race.input"
    i=$((i + 90))
done
scenario race 300 400
: > "$O/tortoiseshells-run4.input"
scenario run4 1500 500 bot=4 ready=1
# the big tortoise (its tiles take the logo's place), into the next garden
: > "$O/tortoiseshells-king.input"
scenario king 300 900 bot=1 botlevel=2 ready=1 garden=5
printf "400 tap SELECT\n520 tap SELECT\n" > "$O/tortoiseshells-paused.input"
scenario paused 450 300 bot=1 ready=1
# two fingers down across the save
printf "20 tap-at 50%% 50%%\n100 touch @60 @150\n110 move @80 @140\n145 T2 touch @260 @180\n180 T2 up\n260 up\n" > "$O/tortoiseshells-touch.input"
scenario touch 150 300 seed=4
# hit, the panel (seed 5, the bot stops at 6: found by a first run), then the title and the next run
: > "$O/tortoiseshells-over.input"
f=$($T --opt bot=1 --opt seed=5 --opt botstop=6 --opt ready=1 --opt botruns=2 --input "$O/tortoiseshells-over.input" --frames 6000 \
    --after 1 --out "$O/tortoiseshells-over" 2>&1 | sed -n 's/.*run 1 over at frame \([0-9]*\).*/\1/p' | head -1)
cp "$O/tortoiseshells-over.input" "$O/tortoiseshells-dead.input"
scenario dead $((${f:-3000} - 30)) 300 bot=1 seed=5 botstop=6 ready=1 botruns=2
scenario over $((${f:-3000} + 25)) 400 bot=1 seed=5 botstop=6 ready=1 botruns=2
# saved in the middle of a match's last round, on to the results and the title
: > "$O/tortoiseshells-results4.input"
scenario results4 200 1800 bot=4 seed=5 ready=1 garden=5 botruns=2
exit $fail
