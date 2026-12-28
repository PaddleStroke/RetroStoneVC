#!/bin/sh
# Meerkat Freeze smoke tests: scripted runs through the headless runner (the title with players joining, play, game over,
# retry, pause, save RAM, 1-4 players), the bot hook and determinism.
#   smoke_test.sh <headless binary> <tmp dir>
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/meerkatfreeze/LICENSE.
H=$1
T=${2:-/tmp}/meerkatfreeze-tests
mkdir -p "$T"
fail=0
ok() { echo "  ok   $1"; }
ko() { echo "  FAIL $1"; fail=1; }
check() {   # check <name> <expected regexp> <output>
    if echo "$3" | grep -q "$2"; then ok "$1"; else ko "$1: expected '$2' in: $(echo "$3" | grep 'state:\|strict')"; fi
}
run() { $H --opt music=0 --opt dump=1 "$@" 2>&1; }
strict() { if echo "$2" | grep -q "rs strict"; then ko "$1: strict mode: $(echo "$2" | grep 'rs strict' | head -2)"; else ok "$1: no strict-mode warning"; fi; }

# screens: st=0 the title, 1 play, 2 the run is over, 3 the game-over panel (no "get ready")
out=$(run --frames 300 --opt strict=1 --opt music=1)
check "title: nothing happens without input" "state: st=0 .*score=0 .*runs=0 " "$out"
strict "title" "$out"

printf "30 tap A\n" > "$T/start.input"
out=$(run --frames 40 --input "$T/start.input")
check "A on the title starts the run at once" "state: st=1 " "$out"
out=$(run --frames 2600 --input "$T/start.input" --opt seed=3)
check "no more input: the sun goes down, game over" "state: st=3 .*score=0 .*runs=1 .*sun=0 seen=0 " "$out"
f=$(echo "$out" | sed -n 's/.*run 1 over at frame \([0-9]*\).*/\1/p')
if [ "${f:-0}" -ge 2400 ]; then ok "... after its 40 seconds (frame $f)"; else ko "the sun went down too early (frame $f)"; fi

for b in A SELECT; do
    printf "30 tap A\n2600 tap $b\n" > "$T/retry.input"
    out=$(run --frames 2610 --input "$T/retry.input" --opt seed=3)
    check "game over: $b goes back to the title (the only menu)" "state: st=0 .*runs=1 " "$out"
done
printf "30 tap A\n2600 tap A\n2620 tap A\n" > "$T/again.input"
out=$(run --frames 2660 --input "$T/again.input" --opt seed=3)
check "...and A on the title starts the next run" "state: st=1 .*score=0 .*runs=1 " "$out"

# play: A held runs, A up under the red "!" (the eagle wakes at frame 179, looks at 245): the points are safe. Held on, it is seen: the end
printf "30 tap A\n40 A\n210 -\n" > "$T/dash.input"
out=$(run --frames 300 --input "$T/dash.input" --opt seed=3)
check "a dash ended at the red \"!\" pays" "score=[1-9].* seen=0 " "$out"
printf "30 tap A\n40 A\n" > "$T/seen.input"
out=$(run --frames 340 --input "$T/seen.input" --opt seed=3 --opt field=1)
check "a dash that goes on is seen and pays nothing" "score=0 .* seen=1" "$out"
out=$(run --frames 400 --input "$T/seen.input" --opt seed=3)
check "... and ends the run, in the first field too" "state: st=3 .*score=0 .*runs=1 .*field=0 .*seen=1 " "$out"
check "... by the bird, not by the night" "run 1 over at frame 3[0-9][0-9]: seen" "$out"

printf "30 tap A\n90 tap SELECT\n" > "$T/pause.input"
a=$(run --frames 120 --input "$T/pause.input" | sed -n 's/.* t=\([0-9]*\) .*paused=\([0-9]\).*/\1 \2/p')
b=$(run --frames 300 --input "$T/pause.input" | sed -n 's/.* t=\([0-9]*\) .*paused=\([0-9]\).*/\1 \2/p')
if [ "$a" = "$b" ] && [ "${a#* }" = "1" ]; then ok "Select pauses (the world is frozen at ${a% *})"; else ko "pause: '$a' vs '$b'"; fi

rm -f "$T/save.srm"
out=$(run --frames 9000 --opt bot=1 --opt seed=8 --opt botstop=300 --opt botruns=1 --sram "$T/save.srm")
s=$(echo "$out" | sed -n 's/.* score=\([0-9]*\) .*/\1/p')
out=$(run --frames 10 --sram "$T/save.srm")
check "save RAM: the best score ($s) persists" "best=$s runs=0" "$out"
# a save of the old rules (version 1: being seen cost only daylight): its best score is let go
python3 - "$T/save.srm" <<'PY'
import sys
b = bytearray(open(sys.argv[1], "rb").read())
b[4] = 1                                                # save_data: magic 4, version, pad 3, best ... medals (16 .. 23), sum
s = 0x5153
for v in b[:24]:
    s = (s * 31 + v) & 0xffff
b[24:26] = s.to_bytes(2, "little")
open(sys.argv[1], "wb").write(b)
PY
out=$(run --frames 10 --sram "$T/save.srm")
check "a best score of the old rules is not kept" "best=0 runs=0" "$out"

# players 2-4 join on the title (A on their pad), leave with B; only P1 starts
printf "20 P2 tap A\n40 P2 tap A\n60 P2 tap LEFT\n" > "$T/p2start.input"
out=$(run --frames 80 --input "$T/p2start.input")
check "player 2 joins on the title and does not start the run (P1 starts)" "state: st=0 players=2 " "$out"
printf "20 P2 tap A\n25 P3 tap A\n30 P4 tap A\n" > "$T/join4.input"
out=$(run --frames 60 --input "$T/join4.input")
check "4 players join on the title" "state: st=0 players=4 " "$out"
printf "20 P2 tap A\n25 P3 tap A\n30 P4 tap A\n40 P2 tap B\n" > "$T/leave.input"
out=$(run --frames 60 --input "$T/leave.input")
check "B leaves (4 -> 3 players)" "state: st=0 players=3 " "$out"
printf "20 P4 tap A\n" > "$T/pad4.input"
out=$(run --frames 60 --input "$T/pad4.input")
check "any free pad joins as the next player (pad 4 -> P2)" "state: st=0 players=2 " "$out"

# 4 scripted pads: join on the title, P1 starts, everyone runs and stops
printf "20 P2 tap A\n25 P3 tap A\n30 P4 tap A\n60 tap A\n" > "$T/play4.input"
i=80; while [ $i -lt 1400 ]; do
    { echo "$i A"; echo "$((i + 70)) -"; echo "$((i + 5)) P2 B"; echo "$((i + 50)) P2 -"
      echo "$((i + 9)) P3 RIGHT"; echo "$((i + 90)) P3 -"; echo "$((i + 13)) P4 Y"; echo "$((i + 40)) P4 -"; } >> "$T/play4.input"
    i=$((i + 110))
done
out=$(run --frames 1400 --input "$T/play4.input" --opt seed=3 --opt strict=1)
check "4 scripted pads join, run and score" "state: st=[123] players=4 score=[1-9]" "$out"
strict "4 scripted players" "$out"
out=$(run --frames 2500 --opt bot=2 --opt seed=6 --opt players=2)
check "2 players: both meerkats score" "players=2 score=[1-9][0-9]* score2=[1-9][0-9]* " "$out"
out=$(run --frames 5000 --opt bot=4 --opt seed=6 --opt strict=1 --opt music=1)
check "4 players (4 bots): all four score" "players=4 .*scores=[1-9][0-9]*,[1-9][0-9]*,[1-9][0-9]*,[1-9][0-9]*$" "$out"
strict "4 bots" "$out"

# the bot hook (bot.c): it must reach the first medal with the default settings
out=$(run --frames 16000 --opt bot=1 --opt botruns=1 --opt strict=1 --opt music=1)
s=$(echo "$out" | sed -n 's/.*state: .* score=\([0-9]*\) .*/\1/p')
if [ "${s:-0}" -ge 800 ]; then ok "the bot reaches $s (>= 800)"; else ko "the bot only reached $s: $(echo "$out" | grep state)"; fi
strict "a whole bot run" "$out"

# determinism: the same inputs, the same run (state hash and picture), twice; also with 4 players
twice() {   # twice <name> <runner arguments>
    n=$1; shift
    for k in 1 2; do run "$@" --png "$T/det$k.png" | grep "state:" > "$T/det$k.txt"; done
    if [ -s "$T/det1.txt" ] && cmp -s "$T/det1.txt" "$T/det2.txt" && cmp -s "$T/det1.png" "$T/det2.png"
    then ok "determinism: $n twice, same state and picture"; else ko "determinism ($n)"; fi
}
twice "a bot run" --frames 2000 --opt bot=1
twice "4 scripted players" --frames 1400 --input "$T/play4.input" --opt seed=3
twice "a pair of birds, widened fields" --frames 2000 --opt bot=2 --opt field=8 --opt seed=5
twice "4 bots" --frames 3000 --opt bot=4 --opt botruns=2
exit $fail
