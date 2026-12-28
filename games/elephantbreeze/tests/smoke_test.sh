#!/bin/sh
# Elephant Breeze smoke tests: scripted runs through the headless runner (the title with player 2 joining, play, game over,
# retry, pause, save RAM, 1 and 2 players), the bot hook and determinism.
#   smoke_test.sh <headless binary> <tmp dir>
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/elephantbreeze/LICENSE.
H=$1
T=${2:-/tmp}/elephantbreeze-tests
mkdir -p "$T"
fail=0
ok() { echo "  ok   $1"; }
ko() { echo "  FAIL $1"; fail=1; }
check() {   # check <name> <expected regexp> <output>
    if echo "$3" | grep -q "$2"; then ok "$1"; else ko "$1: expected '$2' in: $(echo "$3" | grep 'state:\|strict')"; fi
}
run() { $H --opt music=0 --opt dump=1 "$@" 2>&1; }
strict() { if echo "$2" | grep -q "rs strict"; then ko "$1: strict mode: $(echo "$2" | grep 'rs strict' | head -2)"; else ok "$1: no strict-mode warning"; fi; }

# screens: st=0 the title, 1 play, 2 the game-over panel (no "get ready")
out=$(run --frames 300 --opt strict=1 --opt music=1)
check "title: nothing happens without input" "state: st=0 .*score=0 .*runs=0 " "$out"
strict "title" "$out"

printf "30 tap A\n" > "$T/start.input"
out=$(run --frames 40 --input "$T/start.input")
check "A on the title starts the run at once" "state: st=1 " "$out"
printf "30 tap LEFT\n" > "$T/left.input"
out=$(run --frames 40 --input "$T/left.input")
check "Left starts it too (an extra start input)" "state: st=1 " "$out"
out=$(run --frames 6000 --input "$T/start.input" --opt seed=3)
check "no more input: the bubble bounces along the path until its skin is dry, game over" "state: st=2 .*score=0 .*runs=1 " "$out"
n=$(echo "$out" | grep -c "pop at frame")
if [ "$n" = 1 ]; then ok "... at the first pop"; else ko "$n pops in a run"; fi
f=$(echo "$out" | sed -n 's/.*run 1 over at frame \([0-9]*\).*/\1/p')
if [ "${f:-0}" -ge 700 ]; then ok "... not before 12 seconds (frame $f)"; else ko "the run ended too early (frame $f)"; fi
e=$((${f:-3000} + 60))

for b in A SELECT; do
    printf "30 tap A\n$e tap $b\n" > "$T/retry.input"
    out=$(run --frames $((e + 10)) --input "$T/retry.input" --opt seed=3)
    check "game over: $b goes back to the title (the only menu)" "state: st=0 .*runs=1 " "$out"
done
printf "30 tap A\n$e tap A\n$((e + 20)) tap A\n" > "$T/again.input"
out=$(run --frames $((e + 60)) --input "$T/again.input" --opt seed=3)
check "...and A on the title starts the next run" "state: st=1 .*score=0 .*runs=1 " "$out"

# play: behind the bubble with A held, it goes up and along, over the first bush, its butterfly inside; the same hand
# without A leaves it there
printf "30 tap A\n80 LEFT\n95 -\n96 A\n200 -\n" > "$T/blow.input"
out=$(run --frames 215 --input "$T/blow.input" --opt seed=3)
y1=$(echo "$out" | sed -n 's/.* by=\([0-9]*\) .*/\1/p'); x1=$(echo "$out" | sed -n 's/.* bx=\([0-9]*\) .*/\1/p')
printf "30 tap A\n80 LEFT\n95 -\n" > "$T/noblow.input"
out=$(run --frames 215 --input "$T/noblow.input" --opt seed=3)
y0=$(echo "$out" | sed -n 's/.* by=\([0-9]*\) .*/\1/p'); x0=$(echo "$out" | sed -n 's/.* bx=\([0-9]*\) .*/\1/p')
if [ "$x1" -gt $((x0 + 25)) ] && [ "$y1" -lt $((y0 - 8)) ]; then ok "a held button blows the bubble along and up ($x0,$y0 -> $x1,$y1)"; else ko "the breath: $x0,$y0 -> $x1,$y1"; fi

printf "30 tap A\n90 tap SELECT\n" > "$T/pause.input"
a=$(run --frames 120 --input "$T/pause.input" | sed -n 's/.* t=\([0-9]*\) .*paused=\([0-9]\).*/\1 \2/p')
b=$(run --frames 300 --input "$T/pause.input" | sed -n 's/.* t=\([0-9]*\) .*paused=\([0-9]\).*/\1 \2/p')
if [ "$a" = "$b" ] && [ "${a#* }" = "1" ]; then ok "Select pauses (the world is frozen at ${a% *})"; else ko "pause: '$a' vs '$b'"; fi

rm -f "$T/save.srm"
out=$(run --frames 20000 --opt bot=1 --opt seed=8 --opt botstop=10 --opt botruns=1 --sram "$T/save.srm")
s=$(echo "$out" | sed -n 's/.* score=\([0-9]*\) .*/\1/p')
out=$(run --frames 10 --sram "$T/save.srm")
check "save RAM: the best score ($s) persists" "best=$s best2=0 runs=0" "$out"

# the same save (best 77, two players 55) as version 1, of the three bubbles, and as version 2: only the scores of today's rules count
printf '\105\114\102\122\001\000\000\000\115\000\067\000\011\000\000\000\001\000\001\000\000\000\000\000\172\303\000\000' > "$T/v1.srm"
out=$(run --frames 10 --sram "$T/v1.srm")
check "a save of the old rules: its best is let go" "best=0 best2=0 runs=0" "$out"
printf '\105\114\102\122\002\000\000\000\115\000\067\000\011\000\000\000\001\000\001\000\000\000\000\000\331\231\000\000' > "$T/v2.srm"
out=$(run --frames 10 --sram "$T/v2.srm")
check "... and one of today's is kept" "best=77 best2=55 runs=0" "$out"

# player 2 joins on the title (A on its pad), leaves with B; only P1 starts
printf "20 P2 tap A\n40 P2 tap A\n60 P2 tap LEFT\n" > "$T/p2start.input"
out=$(run --frames 80 --input "$T/p2start.input")
check "player 2 joins on the title and does not start the run (P1 starts)" "state: st=0 players=2 " "$out"
printf "20 P2 tap A\n25 P3 tap A\n" > "$T/join3.input"
out=$(run --frames 60 --input "$T/join3.input")
check "a third pad finds no elephant left" "state: st=0 players=2 " "$out"
printf "20 P2 tap A\n40 P2 tap B\n" > "$T/leave.input"
out=$(run --frames 60 --input "$T/leave.input")
check "B leaves" "state: st=0 players=1 " "$out"
printf "20 P4 tap A\n" > "$T/pad4.input"
out=$(run --frames 60 --input "$T/pad4.input")
check "any free pad joins as player 2" "state: st=0 players=2 " "$out"

# 2 scripted pads: join on the title, P1 starts, both walk about and blow
printf "20 P2 tap A\n60 tap A\n" > "$T/play2.input"
i=110; while [ $i -lt 1400 ]; do
    { echo "$i A"; echo "$((i + 20)) P2 LEFT"; echo "$((i + 40)) -"; echo "$((i + 45)) P2 B"
      echo "$((i + 60)) RIGHT"; echo "$((i + 75)) P2 -"; echo "$((i + 90)) -"; } >> "$T/play2.input"
    i=$((i + 120))
done
out=$(run --frames 700 --input "$T/play2.input" --opt seed=3 --opt strict=1)
check "2 scripted pads join and share a bubble" "state: st=1 players=2 " "$out"
strict "2 scripted players" "$out"
out=$(run --frames 5000 --opt bot=2 --opt seed=6 --opt strict=1 --opt music=1)
check "2 bots: they score together" "players=2 score=[1-9][0-9]* " "$out"
strict "2 bots" "$out"
rm -f "$T/two.srm"
out=$(run --frames 30000 --opt bot=2 --opt seed=6 --opt botstop=10 --sram "$T/two.srm")
check "two elephants have a record of their own" "best=0 best2=[1-9]" "$out"

# the bot hook (bot.c): it must reach the first medal with the default settings
out=$(run --frames 20000 --opt bot=1 --opt botruns=1 --opt strict=1 --opt music=1)
s=$(echo "$out" | sed -n 's/.*state: .* score=\([0-9]*\) .*/\1/p')
if [ "${s:-0}" -ge 20 ]; then ok "the bot reaches $s (>= 20)"; else ko "the bot only reached $s: $(echo "$out" | grep state)"; fi
strict "a whole bot run" "$out"

# determinism: the same inputs, the same run (state hash and picture), twice; also with 2 players
twice() {   # twice <name> <runner arguments>
    n=$1; shift
    for k in 1 2; do run "$@" --png "$T/det$k.png" | grep "state:" > "$T/det$k.txt"; done
    if [ -s "$T/det1.txt" ] && cmp -s "$T/det1.txt" "$T/det2.txt" && cmp -s "$T/det1.png" "$T/det2.png"
    then ok "determinism: $n twice, same state and picture"; else ko "determinism ($n)"; fi
}
twice "a bot run" --frames 3000 --opt bot=1
twice "a bot with a pad" --frames 3000 --opt bot=1 --opt botpad=1
twice "2 scripted players" --frames 1400 --input "$T/play2.input" --opt seed=3
twice "2 bots" --frames 3000 --opt bot=2 --opt botruns=2
exit $fail
