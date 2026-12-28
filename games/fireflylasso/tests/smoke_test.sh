#!/bin/sh
# Firefly Lasso smoke tests: scripted runs through the headless runner (the title with player 2 joining, play, game over,
# retry, pause, save RAM, 1-2 players), the bot hook and determinism.
#   smoke_test.sh <headless binary> <tmp dir>
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/fireflylasso/LICENSE.
H=$1
T=${2:-/tmp}/fireflylasso-tests
mkdir -p "$T"
fail=0
ok() { echo "  ok   $1"; }
ko() { echo "  FAIL $1"; fail=1; }
check() {   # check <name> <expected regexp> <output>
    if echo "$3" | grep -q "$2"; then ok "$1"; else ko "$1: expected '$2' in: $(echo "$3" | grep 'state:\|strict')"; fi
}
run() { $H --opt music=0 --opt dump=1 "$@" 2>&1; }
strict() { if echo "$2" | grep -q "rs strict"; then ko "$1: strict mode: $(echo "$2" | grep 'rs strict' | head -2)"; else ok "$1: no strict-mode warning"; fi; }

# screens: st=0 the title, 1 play, 2 the last light is out, 3 the game-over panel (no "get ready")
out=$(run --frames 300 --opt strict=1 --opt music=1)
check "title: nothing happens without input" "state: st=0 .*score=0 .*runs=0 " "$out"
strict "title" "$out"

printf "30 tap A\n" > "$T/start.input"
out=$(run --frames 40 --input "$T/start.input")
check "A on the title starts the run at once" "state: st=1 " "$out"
printf "30 tap LEFT\n" > "$T/left.input"
out=$(run --frames 40 --input "$T/left.input")
check "Left starts it too (an extra start input)" "state: st=1 " "$out"
out=$(run --frames 4000 --input "$T/start.input" --opt seed=3)
check "no more input: the light goes out, game over" "state: st=3 .*score=0 .*runs=1 " "$out"
f=$(echo "$out" | sed -n 's/.*run 1 over at frame \([0-9]*\).*/\1/p')
if [ "${f:-0}" -ge 1500 ]; then ok "... not before 25 seconds (frame $f)"; else ko "the light was out too early (frame $f)"; fi
f=${f:-3000}

for b in A SELECT; do
    printf "30 tap A\n$((f + 60)) tap $b\n" > "$T/retry.input"
    out=$(run --frames $((f + 70)) --input "$T/retry.input" --opt seed=3)
    check "game over: $b goes back to the title (the only menu)" "state: st=0 .*runs=1 " "$out"
done
printf "30 tap A\n$((f + 60)) tap A\n$((f + 80)) tap A\n" > "$T/again.input"
out=$(run --frames $((f + 120)) --input "$T/again.input" --opt seed=3)
check "...and A on the title starts the next run" "state: st=1 .*runs=1 .*loops=0 .*hint=1 phase=0 " "$out"

# play: the first three fireflies wait in the middle, the hero starts under them, flying right: round them it goes
printf "30 tap A\n55 UP\n75 LEFT\n95 DOWN\n115 RIGHT\n135 -\n" > "$T/round.input"
out=$(run --frames 260 --input "$T/round.input" --opt seed=3)
check "a pad script flies round the first three fireflies: caught" "state: st=1 .*score=6 .*caught=3 loops=1 most=3 .*hint=0" "$out"

printf "30 tap A\n90 tap SELECT\n" > "$T/pause.input"
a=$(run --frames 120 --input "$T/pause.input" | sed -n 's/.* t=\([0-9]*\) .*paused=\([0-9]\).*/\1 \2/p')
b=$(run --frames 300 --input "$T/pause.input" | sed -n 's/.* t=\([0-9]*\) .*paused=\([0-9]\).*/\1 \2/p')
if [ "$a" = "$b" ] && [ "${a#* }" = "1" ]; then ok "Select pauses (the world is frozen at ${a% *})"; else ko "pause: '$a' vs '$b'"; fi

rm -f "$T/save.srm"
out=$(run --frames 9000 --opt bot=1 --opt seed=8 --opt botstop=60 --opt botruns=1 --sram "$T/save.srm")
s=$(echo "$out" | sed -n 's/.*state: .* score=\([0-9]*\) .*/\1/p')
out=$(run --frames 10 --sram "$T/save.srm")
check "save RAM: the best score ($s) persists" "best=$s runs=0" "$out"

# player 2 joins on the title (A on its pad), leaves with B; only P1 starts
printf "20 P2 tap A\n40 P2 tap A\n60 P2 tap LEFT\n" > "$T/p2start.input"
out=$(run --frames 80 --input "$T/p2start.input")
check "player 2 joins on the title and does not start the run (P1 starts)" "state: st=0 players=2 " "$out"
printf "20 P2 tap A\n25 P3 tap A\n30 P4 tap A\n" > "$T/join4.input"
out=$(run --frames 60 --input "$T/join4.input")
check "two players at most" "state: st=0 players=2 " "$out"
printf "20 P2 tap A\n40 P2 tap B\n" > "$T/leave.input"
out=$(run --frames 60 --input "$T/leave.input")
check "B leaves (2 -> 1 player)" "state: st=0 players=1 " "$out"
printf "20 P4 tap A\n" > "$T/pad4.input"
out=$(run --frames 60 --input "$T/pad4.input")
check "any free pad joins as the next player (pad 4 -> P2)" "state: st=0 players=2 " "$out"

# 2 scripted pads: join on the title, P1 starts, both fly circles
printf "20 P2 tap A\n60 tap A\n" > "$T/play2.input"
i=80; while [ $i -lt 1400 ]; do
    k=0; for d in UP LEFT DOWN RIGHT; do echo "$((i + k * 16)) $d"; k=$((k + 1)); done >> "$T/play2.input"
    k=0; for d in UP RIGHT DOWN LEFT; do echo "$((i + 5 + k * 19)) P2 $d"; k=$((k + 1)); done >> "$T/play2.input"
    { echo "$((i + 80)) -"; echo "$((i + 90)) P2 -"; } >> "$T/play2.input"
    i=$((i + 110))
done
out=$(run --frames 1400 --input "$T/play2.input" --opt seed=3 --opt strict=1)
check "2 scripted pads join and play" "state: st=[123] players=2 .*loops=[1-9]" "$out"
strict "2 scripted players" "$out"
out=$(run --frames 5000 --opt bot=2 --opt seed=6 --opt strict=1 --opt music=1)
check "2 players: both score" "players=2 score=[1-9][0-9]* score2=[1-9][0-9]* " "$out"
strict "2 bots" "$out"
out=$(run --frames 3000 --opt bot=2 --opt botlevel=2 --opt seed=7 --opt time=150 --opt ready=1 --opt strict=1)
strict "2 bots, late: twenty fireflies, three wasps, the moth, the toad" "$out"

# the bot hook (bot.c): it must reach the first medal with the default settings
out=$(run --frames 14000 --opt bot=1 --opt botruns=1 --opt strict=1 --opt music=1)
s=$(echo "$out" | sed -n 's/.*state: .* score=\([0-9]*\) .*/\1/p')
if [ "${s:-0}" -ge 90 ]; then ok "the bot reaches $s (>= 90)"; else ko "the bot only reached $s: $(echo "$out" | grep state)"; fi
strict "a whole bot run" "$out"

# determinism: the same inputs, the same run (state hash and picture), twice; also with 2 players
twice() {   # twice <name> <runner arguments>
    n=$1; shift
    for k in 1 2; do run "$@" --png "$T/det$k.png" | grep "state:" > "$T/det$k.txt"; done
    if [ -s "$T/det1.txt" ] && cmp -s "$T/det1.txt" "$T/det2.txt" && cmp -s "$T/det1.png" "$T/det2.png"
    then ok "determinism: $n twice, same state and picture"; else ko "determinism ($n)"; fi
}
twice "a bot run" --frames 2000 --opt bot=1
twice "2 scripted players" --frames 1400 --input "$T/play2.input" --opt seed=3
twice "2 bots" --frames 3000 --opt bot=2 --opt botruns=2
exit $fail
