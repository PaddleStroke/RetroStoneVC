#!/bin/sh
# Moonlit Squeak smoke tests: scripted runs through the headless runner (the title, steering and squeaking, the end of a run
# and past it, pause, save RAM), the bot hook, strict mode in every cave, determinism.
#   smoke_test.sh <headless binary> <tmp dir>
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/moonlitsqueak/LICENSE.
H=$1
T=${2:-/tmp}/moonlitsqueak-tests
mkdir -p "$T"
fail=0
ok() { echo "  ok   $1"; }
ko() { echo "  FAIL $1"; fail=1; }
check() {   # check <name> <expected regexp> <output>
    if echo "$3" | grep -q "$2"; then ok "$1"; else ko "$1: expected '$2' in: $(echo "$3" | grep 'state:\|strict')"; fi
}
strict() { if echo "$2" | grep -q "rs strict"; then ko "$1: strict mode: $(echo "$2" | grep 'rs strict' | head -3)"; else ok "$1: no strict-mode warning"; fi; }
run() { $H --opt music=0 --opt dump=1 --opt seed=5 "$@" 2>&1; }
field() { echo "$1" | sed -n "s/.*state:.* $2=\([^ ]*\).*/\1/p"; }

# screens: st=0 the title, 1 play, 2 the knock, 3 the game-over panel
out=$(run --frames 3300 --opt strict=1)
check "title: nothing happens without input" "state: st=0 .*best=0 runs=0 " "$out"
strict "a minute of title" "$out"

echo "20 tap A" > "$T/start.input"
out=$(run --frames 100 --input "$T/start.input")
check "A on the title starts at once, and is not a squeak" "state: st=1 .*over=0 y=128 .*squeaks=0 .*steered=0 " "$out"
printf "20 tap A\n60 UP\n75 -\n" > "$T/up.input"
out=$(run --frames 100 --input "$T/up.input")
y=$(field "$out" y); if [ "$y" -lt 110 ] && [ "$y" -gt 70 ]; then ok "Up flies up ($y)"; else ko "Up: y=$y"; fi
printf "20 tap A\n60 tap A\n" > "$T/squeak.input"
out=$(run --frames 70 --input "$T/squeak.input")
check "A squeaks: a thin moon" "state: st=1 .*squeaks=1 .*moon=1 " "$out"
printf "20 tap A\n60 tap A\n70 tap B\n90 tap X\n" > "$T/early.input"
out=$(run --frames 130 --input "$T/early.input")
check "too early is nothing, a little too early is kept" "state: st=1 .*squeaks=2 " "$out"
out=$(run --frames 240 --input "$T/squeak.input")
check "silence: the moon is full again" "state: st=1 .*moon=4 " "$out"

# nobody flies: the bat scrapes along the rock, a spike, the end, the panel, back
out=$(run --frames 6000 --input "$T/start.input")
check "no more input: one knock, game over" "state: st=3 .*runs=1 .*knocks=1,0,0 " "$out"
over=$(echo "$out" | sed -n 's/.*run 1 over at frame \([0-9]*\).*/\1/p')
if [ "${over:-0}" -ge 600 ]; then ok "... not before 10 seconds (the panel at frame $over)"; else ko "over too early ($over)"; fi
{ echo "20 tap A"; echo "$((over + 60)) tap A"; } > "$T/back.input"
out=$(run --frames $((over + 70)) --input "$T/back.input")
check "game over: one press goes back to the title (the only menu)" "state: st=0 .*runs=1 " "$out"
{ echo "20 tap A"; echo "$((over + 10)) tap A"; } > "$T/locked.input"
out=$(run --frames $((over + 30)) --input "$T/locked.input")
check "... but not one still meant for the bat" "state: st=3 " "$out"
# a bot that is still at it when its run ends (it once divided by the speed, 0 then)
out=$(run --frames 12000 --opt bot=1 --opt botlevel=0 --opt botruns=9)
if [ "$(field "$out" runs)" -ge 1 ]; then ok "the bot plays on past its end ($(field "$out" runs) runs)"; else ko "the bot's end: $(echo "$out" | tail -1)"; fi

printf "20 tap A\n60 tap A\n90 tap SELECT\n" > "$T/pause.input"
a=$(run --frames 120 --input "$T/pause.input" | sed -n 's/.*paused=\([0-9]\) hash=\(.*\)/\1 \2/p')
b=$(run --frames 300 --input "$T/pause.input" | sed -n 's/.*paused=\([0-9]\) hash=\(.*\)/\1 \2/p')
if [ "$a" = "$b" ] && [ "${a% *}" = "1" ]; then ok "Select pauses (the dark too)"; else ko "pause: '$a' vs '$b'"; fi

rm -f "${T:?}/save.srm"
out=$(run --frames 20000 --opt bot=1 --sram "$T/save.srm")
s=$(field "$out" score)
if [ "${s:-0}" -ge 100 ] && [ "$(field "$out" runs)" = 1 ]; then ok "the bot plays a run: $s points"; else ko "the bot: $(echo "$out" | grep state:)"; fi
out=$(run --frames 10 --sram "$T/save.srm")
check "save RAM: the best score ($s) persists" "best=$s " "$out"
# a save of the old rules (version 1, its sum right): its best does not compare, the next run starts a new one
old_save() {    # old_save <file>: made from the save of now
    python3 - "$1" <<'E'
import sys
b = bytearray(open(sys.argv[1], "rb").read())
b[4], b[8:10] = 1, (999).to_bytes(2, "little")      # its version, its best
s = 0x5153
for v in b[:24]: s = (s * 31 + v) & 0xffff
b[24:26] = s.to_bytes(2, "little")
open(sys.argv[1], "wb").write(b)
E
}
old_save "$T/save.srm"
check "a save of the three hearts: its best is let go" "best=0 " "$(run --frames 10 --sram "$T/save.srm")"
run --frames 20000 --opt bot=1 --sram "$T/save.srm" > /dev/null
check "... and the next run sets a new one" "best=$s " "$(run --frames 10 --sram "$T/save.srm")"

# every cave's tricks, unhurt, late in a run: the picture stays within the console
for l in 1 3; do
    out=$(run --frames 9000 --opt bot=1 --opt botlevel=$l --opt ready=1 --opt god=1 --opt time=60 --opt touch=1 --opt strict=1)
    strict "caves 0-$(field "$out" stage), bot $l ($(field "$out" wakes) owls awake)" "$out"
done

# determinism: the same inputs, the same run (state hash and picture), twice
for k in 1 2; do
    run --frames 700 --input "$T/early.input" --png "$T/det$k.png" | grep "state:" > "$T/det$k.txt"
    run --frames 5000 --opt bot=1 --png "$T/bot$k.png" | grep "state:" > "$T/bot$k.txt"
done
if cmp -s "$T/det1.txt" "$T/det2.txt" && cmp -s "$T/det1.png" "$T/det2.png"; then ok "determinism: a scripted run twice, same state and picture"
else ko "determinism (script)"; fi
if cmp -s "$T/bot1.txt" "$T/bot2.txt" && cmp -s "$T/bot1.png" "$T/bot2.png"; then ok "determinism: a bot run twice, same state and picture"
else ko "determinism (bot)"; fi
exit $fail
