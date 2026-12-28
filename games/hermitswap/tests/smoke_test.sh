#!/bin/sh
# Hermit Swap smoke tests: scripted runs through the headless runner (the title, play, the swap, game over, retry, pause,
# save RAM), the bot hook and determinism.
#   smoke_test.sh <headless binary> <tmp dir>
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/hermitswap/LICENSE.
H=$1
T=${2:-/tmp}/hermitswap-tests
mkdir -p "$T"
fail=0
ok() { echo "  ok   $1"; }
ko() { echo "  FAIL $1"; fail=1; }
check() {   # check <name> <expected regexp> <output>
    if echo "$3" | grep -q "$2"; then ok "$1"; else ko "$1: expected '$2' in: $(echo "$3" | grep 'state:\|strict')"; fi
}
run() { $H --opt music=0 --opt dump=1 "$@" 2>&1; }
strict() { if echo "$2" | grep -q "rs strict\]"; then ko "$1: strict mode: $(echo "$2" | grep 'rs strict\]' | head -2)"; else ok "$1: no strict-mode warning"; fi; }
field() { echo "$1" | sed -n "s/.*state: .* $2=\([^ ]*\).*/\1/p"; }

# screens: st=0 the title, 1 play, 2 the end of a run, 3 the game-over panel
out=$(run --frames 300 --opt strict=1 --opt music=1)
check "title: nothing happens without input" "state: st=0 .*score=0 .*runs=0 " "$out"
strict "title" "$out"
for b in A B UP START; do
    printf "30 tap $b\n" > "$T/start.input"
    out=$(run --frames 40 --input "$T/start.input" --opt seed=3)
    check "$b on the title starts the run at once" "state: st=1 .*worn=0 .*swaps=0 " "$out"
done
printf "30 tap A\n" > "$T/start.input"
out=$(run --frames 6000 --input "$T/start.input" --opt seed=3)
check "no more input: the run ends" "state: st=3 .*runs=1 " "$out"
f=$(echo "$out" | sed -n 's/.*run 1 over at frame \([0-9]*\).*/\1/p')
if [ "${f:-0}" -ge 1200 ]; then ok "... not before 20 seconds (frame $f)"; else ko "the run ended too early (frame $f)"; fi
if [ "$(field "$out" score)" -lt 200 ]; then ok "... and without a medal ($(field "$out" score))"; else ko "a medal for no button: $out"; fi
e=$((${f:-3000} + 60))
for b in A SELECT; do
    printf "30 tap A\n$e tap $b\n" > "$T/retry.input"
    out=$(run --frames $((e + 10)) --input "$T/retry.input" --opt seed=3)
    check "game over: $b goes back to the title (the only menu)" "state: st=0 .*runs=1 " "$out"
done
printf "30 tap A\n$e tap A\n$((e + 20)) tap A\n" > "$T/again.input"
out=$(run --frames $((e + 60)) --input "$T/again.input" --opt seed=3)
check "...and A on the title starts the next run" "state: st=1 score=[0-9] .*runs=1 " "$out"

# play: the two buttons
printf "60 A\n75 -\n" > "$T/jump.input"
out=$(run --frames 70 --input "$T/jump.input" --opt seed=3 --opt ready=1)
y=$(field "$out" y); if [ "${y:-184}" -lt 170 ]; then ok "A jumps (y $y)"; else ko "A does not jump: y $y"; fi
printf "60 tap B\n" > "$T/swap.input"
out=$(run --frames 90 --input "$T/swap.input" --opt seed=3 --opt ready=1 --opt worn=1 --opt claw=3)
check "B swaps the shells" " worn=3 claw=1 swaps=1 " "$out"
printf "60 B\n150 -\n" > "$T/swap2.input"
out=$(run --frames 200 --input "$T/swap2.input" --opt seed=3 --opt ready=1 --opt worn=1 --opt claw=3)
check "... once for a press, however long" " swaps=1 " "$out"

printf "30 tap A\n90 tap SELECT\n" > "$T/pause.input"
a=$(run --frames 120 --input "$T/pause.input" | sed -n 's/.* t=\([0-9]*\) .*paused=\([0-9]\).*/\1 \2/p')
b=$(run --frames 300 --input "$T/pause.input" | sed -n 's/.* t=\([0-9]*\) .*paused=\([0-9]\).*/\1 \2/p')
if [ "$a" = "$b" ] && [ "${a#* }" = "1" ]; then ok "Select pauses (the world is frozen at ${a% *})"; else ko "pause: '$a' vs '$b'"; fi

: > "$T/save.srm"
out=$(run --frames 20000 --opt bot=1 --opt seed=8 --opt ready=1 --opt botstop=100 --opt botruns=1 --sram "$T/save.srm")
s=$(field "$out" best)
out=$(run --frames 10 --sram "$T/save.srm")
check "save RAM: the best score ($s) and its place persist" "best=$s far=[1-9][0-9]* runs=0" "$out"

# the bot hook (bot.c): it must reach the first medal, on three beaches
for seed in 1 2 3; do
    out=$(run --frames 16000 --opt bot=1 --opt botlevel=2 --opt botruns=1 --opt strict=1 --opt music=1 --opt seed=$seed)
    s=$(field "$out" best)
    if [ "${s:-0}" -ge 200 ]; then ok "the bot reaches $s (>= 200)"; else ko "the bot only reached $s: $(echo "$out" | grep state)"; fi
    strict "a whole bot run" "$out"
done
out=$(run --frames 700 --opt strict=1 --opt ready=1 --opt seed=5 --opt worn=3 --opt claw=2 --opt time=300)
strict "the tide" "$out"

# determinism: the same inputs, the same run (state hash and picture), twice
twice() {   # twice <name> <runner arguments>
    n=$1; shift
    for k in 1 2; do run "$@" --png "$T/det$k.png" | grep "state:" > "$T/det$k.txt"; done
    if [ -s "$T/det1.txt" ] && cmp -s "$T/det1.txt" "$T/det2.txt" && cmp -s "$T/det1.png" "$T/det2.png"
    then ok "determinism: $n twice, same state and picture"; else ko "determinism ($n)"; fi
}
twice "a bot run" --frames 3000 --opt bot=1
twice "a scripted run" --frames 300 --input "$T/swap.input" --opt seed=3 --opt ready=1 --opt worn=1 --opt claw=3
exit $fail
