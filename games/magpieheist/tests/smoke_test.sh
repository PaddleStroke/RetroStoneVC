#!/bin/sh
# Magpie Heist smoke tests: scripted runs through the headless runner (the title, the first room by hand: unseen, seen,
# with a flap; the end of a run, pause, save RAM), the bot hook and determinism.
#   smoke_test.sh <headless binary> <tmp dir>
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/magpieheist/LICENSE.
H=$1
T=${2:-/tmp}/magpieheist-tests
. "$(dirname "$0")/way.sh"
mkdir -p "$T"
fail=0
ok() { echo "  ok   $1"; }
ko() { echo "  FAIL $1"; fail=1; }
check() {   # check <name> <expected regexp> <output>
    if echo "$3" | grep -q "$2"; then ok "$1"; else ko "$1: expected '$2' in: $(echo "$3" | grep 'state:\|strict')"; fi
}
strict() { if echo "$2" | grep -q "rs strict"; then ko "$1: strict mode: $(echo "$2" | grep 'rs strict' | head -3)"; else ok "$1: no strict-mode warning"; fi; }
run() { $H --opt music=0 --opt dump=1 "$@" 2>&1; }

out=$(run --frames 900 --opt strict=1)
check "title: nothing happens without input" "state: st=0 .*score=0 .*runs=0 " "$out"
strict "title" "$out"

echo "20 tap A" > "$T/start.input"
out=$(run --frames 400 --input "$T/start.input")
check "A on the title enters the first room at once; nobody finds the bird in its vent" "state: st=1 stage=0 room=1 phase=1 x=6 y=12 score=0 .*alarms=0 .*moved=0 " "$out"

# room 1 by hand
{ echo "20 tap A"; way 55 $ALL; } > "$T/all.input"
out=$(run --frames 320 --input "$T/all.input" --opt strict=1)
check "the solver's way through room 1: everything, unseen" "room 1 left at frame .*: unseen, loot 14 + 5 + 5 + 10" "$out"
strict "the first room" "$out"
{ echo "20 tap A"; way 55 $JEWEL; } > "$T/jewel.input"
out=$(run --frames 200 --input "$T/jewel.input")
check "the jewel alone opens the window" "room 1 left at frame .*: unseen, loot 10 + 0 + 5 + 10" "$out"
{ echo "20 tap A"; way 55 uuuuu; } > "$T/seen.input"
out=$(run --frames 1100 --input "$T/seen.input")
check "to stand in the watchman's way: the alarm, the net, and the run is over" "state: st=2 .*alarms=1 escapes=0 caught=1 .*runs=1 " "$out"
{ echo "20 tap A"; way 55 uuuurr; echo "120 tap A"; } > "$T/flap.input"
out=$(run --frames 138 --input "$T/flap.input")
check "a flap: three cells at once" "state: .* x=11 y=8 " "$out"
printf "20 tap A\n60 UP\n64 -\n" > "$T/flick.input"
out=$(run --frames 100 --input "$T/flick.input")
check "a flick is one hop" "state: .* x=6 y=11 " "$out"
printf "20 tap A\n60 UP\n92 -\n" > "$T/hold.input"
out=$(run --frames 130 --input "$T/hold.input")
check "a held direction hops on" "state: .* x=6 y=[789] " "$out"

# the bot stands still from the first point on: the moon sets
out=$(run --frames 11000 --opt bot=1 --opt botstop=1 --opt seed=3)
check "caught once: game over" "state: st=2 .*caught=1 .*runs=1 " "$out"
over=$(echo "$out" | sed -n 's/.*run 1 over at frame \([0-9]*\).*/\1/p')
echo "$((over + 60)) tap A" > "$T/back.input"
out=$(run --frames $((over + 65)) --opt bot=1 --opt botstop=1 --opt seed=3 --input "$T/back.input")
check "game over: one press goes back to the title (the only menu)" "state: st=0 .*runs=1 " "$out"

{ echo "20 tap A"; way 55 uu; echo "90 tap SELECT"; } > "$T/pause.input"
a=$(run --frames 120 --input "$T/pause.input" | sed -n 's/.*paused=\([0-9]\) hash=\(.*\)/\1 \2/p')
b=$(run --frames 300 --input "$T/pause.input" | sed -n 's/.*paused=\([0-9]\) hash=\(.*\)/\1 \2/p')
if [ "$a" = "$b" ] && [ "${a% *}" = "1" ]; then ok "Select pauses (the watchmen too)"; else ko "pause: '$a' vs '$b'"; fi

rm -f "${T:?}/save.srm"
out=$(run --frames 30000 --opt bot=1 --opt botlevel=0 --opt seed=8 --opt botstop=60 --sram "$T/save.srm")
s=$(echo "$out" | sed -n 's/.*state: .* score=\([0-9]*\) .*/\1/p')
out=$(run --frames 10 --sram "$T/save.srm")
if [ "${s:-0}" -ge 60 ]; then check "save RAM: the best score ($s) persists" "score=0 best=$s " "$out"; else ko "save RAM: no run of 60 points ($s)"; fi

# a save of version 1 (three feathers): the best score goes, the jewels brought home stay
awk 'BEGIN { split("77 65 71 80 1 0 0 0 200 0 9 0 4 0 0 0 3 0 0 0 0 0 0 0 5 1 0 0 0 0 0 0", b, " "); s = 20819
    for (i = 1; i <= 32; i++) { s = (s * 31 + b[i]) % 65536; printf "\\%03o", b[i] } printf "\\%03o\\%03o", s % 256, int(s / 256) }' > "$T/v1.txt"
printf "$(cat "$T/v1.txt")" > "$T/v1.srm"
out=$(run --frames 10 --sram "$T/v1.srm")
check "a save of the old rules: its best is dropped, its jewels stay" "best=0 .*jewels=3 " "$out"

# the bot hook (bot.c): it must reach 150 with the default settings
out=$(run --frames 12000 --opt bot=1 --opt seed=2 --opt strict=1)
s=$(echo "$out" | sed -n 's/.*state: .* score=\([0-9]*\) .*/\1/p')
if [ "${s:-0}" -ge 150 ]; then ok "the bot reaches $s (>= 150)"; else ko "the bot only reached $s: $(echo "$out" | grep state)"; fi
strict "the bot's run" "$out"
for r in 6 12 18 23 27 30 36; do
    out=$(run --frames 1500 --opt bot=1 --opt botlevel=0 --opt ready=1 --opt touch=1 --opt strict=1 --opt room=$r --opt seed=4)
    strict "room $r" "$out"
done

# determinism: the same inputs, the same run (state hash and picture), twice
for k in 1 2; do
    run --frames 330 --input "$T/all.input" --png "$T/det$k.png" | grep "state:" > "$T/det$k.txt"
    run --frames 5000 --opt bot=1 --opt seed=5 --png "$T/bot$k.png" | grep "state:" > "$T/bot$k.txt"
done
if cmp -s "$T/det1.txt" "$T/det2.txt" && cmp -s "$T/det1.png" "$T/det2.png"; then ok "determinism: a scripted run twice, same state and picture"
else ko "determinism (script)"; fi
if cmp -s "$T/bot1.txt" "$T/bot2.txt" && cmp -s "$T/bot1.png" "$T/bot2.png"; then ok "determinism: a bot run twice, same state and picture"
else ko "determinism (bot)"; fi
exit $fail
