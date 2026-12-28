#!/bin/sh
# Weasel, Again smoke tests: scripted runs through the headless runner (the title, the first room by hand, again and fresh,
# the end of a run, pause, save RAM), the bot hook and determinism.
#   smoke_test.sh <headless binary> <tmp dir>
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/weaselagain/LICENSE.
H=$1
T=${2:-/tmp}/weaselagain-tests
mkdir -p "$T"
fail=0
ok() { echo "  ok   $1"; }
ko() { echo "  FAIL $1"; fail=1; }
check() {   # check <name> <expected regexp> <output>
    if echo "$3" | grep -q "$2"; then ok "$1"; else ko "$1: expected '$2' in: $(echo "$3" | grep 'state:\|strict')"; fi
}
strict() { if echo "$2" | grep -q "rs strict"; then ko "$1: strict mode: $(echo "$2" | grep 'rs strict' | head -3)"; else ok "$1: no strict-mode warning"; fi; }
run() { $H --opt music=0 --opt dump=1 "$@" 2>&1; }

out=$(run --frames 500 --opt strict=1)
check "title: nothing happens without input" "state: st=0 .*score=0 .*runs=0 " "$out"
strict "title" "$out"

printf "20 tap A\n" > "$T/start.input"
out=$(run --frames 400 --input "$T/start.input")
check "A on the title enters the room at once; the clock waits for the first step" "state: st=1 room=1 .*phase=1 self=0 beat=0 .*stock=6 " "$out"

# room 1 by hand, as a first-time player: to the plate, again, then through the gate to the sandwich
ONE="20 tap A\n70 UP\n100 -\n104 RIGHT\n122 -\n190 tap A\n"
printf "$ONE" > "$T/one.input"
out=$(run --frames 260 --input "$T/one.input")
check "again: the tape goes back, one weasel more, one less in stock" "state: st=1 room=1 .*phase=1 self=1 beat=0 .*stock=5 " "$out"
printf "${ONE}260 RIGHT\n400 -\n" > "$T/two.input"
out=$(run --frames 420 --input "$T/two.input" --opt strict=1)
check "the past self opens the gate: the sandwich, at par" "state: .* score=2[0-9] .*won=1 stars=1 " "$out"
strict "the first room" "$out"
printf "${ONE}260 tap B\n" > "$T/fresh.input"
out=$(run --frames 340 --input "$T/fresh.input")
check "fresh: the past selves go home" "state: st=1 room=1 .*phase=1 self=0 " "$out"

# the bot gives up at once: every loop ends as soon as it may, until no weasel is left
out=$(run --frames 6000 --opt bot=1 --opt botstop=1 --opt seed=3)
check "no weasel left: game over, and the next room opens on the title" "state: st=2 .*runs=1 .*open=[2-9]" "$out"
over=$(echo "$out" | sed -n 's/.*run 1 over at frame \([0-9]*\).*/\1/p')
printf "$((over + 60)) tap A\n" > "$T/back.input"
out=$(run --frames $((over + 65)) --opt bot=1 --opt botstop=1 --opt seed=3 --input "$T/back.input")
check "game over: one press goes back to the title (the only menu)" "state: st=0 .*runs=1 " "$out"

printf "20 tap A\n70 UP\n90 tap SELECT\n" > "$T/pause.input"
a=$(run --frames 120 --input "$T/pause.input" | sed -n 's/.*beat=\([0-9]*\) .*paused=\([0-9]\).*/\1 \2/p')
b=$(run --frames 300 --input "$T/pause.input" | sed -n 's/.*beat=\([0-9]*\) .*paused=\([0-9]\).*/\1 \2/p')
if [ "$a" = "$b" ] && [ "${a#* }" = "1" ]; then ok "Select pauses (the clock too: beat ${a% *})"; else ko "pause: '$a' vs '$b'"; fi

rm -f "${T:?}/save.srm"
out=$(run --frames 9000 --opt bot=1 --opt seed=8 --opt botstop=60 --sram "$T/save.srm")
s=$(echo "$out" | sed -n 's/.*state: .* score=\([0-9]*\) .*/\1/p')
out=$(run --frames 10 --sram "$T/save.srm")
check "save RAM: the best score ($s) and the rooms opened persist" "score=0 best=$s .*open=[3-9]" "$out"
printf "20 tap LEFT\n40 tap A\n" > "$T/pick.input"
p=$(echo "$out" | sed -n 's/.* pick=\([0-9]*\) .*/\1/p')
out=$(run --frames 70 --sram "$T/save.srm" --input "$T/pick.input")
check "Left on the title: a run from the room before (room $((p - 1)))" "state: st=1 room=$((p - 1)) " "$out"

# the bot hook (bot.c): it must reach 100 with the default settings
out=$(run --frames 12000 --opt bot=1 --opt seed=2 --opt strict=1)
s=$(echo "$out" | sed -n 's/.*state: .* score=\([0-9]*\) .*/\1/p')
if [ "${s:-0}" -ge 100 ]; then ok "the bot reaches $s (>= 100)"; else ko "the bot only reached $s: $(echo "$out" | grep state)"; fi
strict "the bot's run" "$out"
out=$(run --frames 24000 --opt bot=1 --opt botlevel=2 --opt ready=1 --opt strict=1)
check "a perfect bot goes round the whole house, and again mirrored" "state: st=1 .* lap=[1-9]" "$out"
strict "the whole house" "$out"

# determinism: the same inputs, the same run (state hash and picture), twice
for k in 1 2; do
    run --frames 420 --input "$T/two.input" --png "$T/det$k.png" | grep "state:" > "$T/det$k.txt"
    run --frames 5000 --opt bot=1 --opt seed=5 --png "$T/bot$k.png" | grep "state:" > "$T/bot$k.txt"
done
if cmp -s "$T/det1.txt" "$T/det2.txt" && cmp -s "$T/det1.png" "$T/det2.png"; then ok "determinism: a scripted run twice, same state and picture"
else ko "determinism (script)"; fi
if cmp -s "$T/bot1.txt" "$T/bot2.txt" && cmp -s "$T/bot1.png" "$T/bot2.png"; then ok "determinism: a bot run twice, same state and picture"
else ko "determinism (bot)"; fi
exit $fail
