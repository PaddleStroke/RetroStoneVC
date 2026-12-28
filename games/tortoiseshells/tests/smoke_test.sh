#!/bin/sh
# Tortoise Shells smoke tests: scripted runs through the headless runner (the title with players joining, play, game over,
# retry, pause, save RAM, 1-4 players), the bot hook and determinism.
#   smoke_test.sh <headless binary> <tmp dir>
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/tortoiseshells/LICENSE.
H=$1
T=${2:-/tmp}/tortoiseshells-tests
mkdir -p "$T"
fail=0
ok() { echo "  ok   $1"; }
ko() { echo "  FAIL $1"; fail=1; }
check() {   # check <name> <expected regexp> <output>
    if echo "$3" | grep -q "$2"; then ok "$1"; else ko "$1: expected '$2' in: $(echo "$3" | grep 'state:\|strict')"; fi
}
run() { $H --opt music=0 --opt dump=1 "$@" 2>&1; }
strict() { if echo "$2" | grep -q "rs strict"; then ko "$1: strict mode: $(echo "$2" | grep 'rs strict' | head -2)"; else ok "$1: no strict-mode warning"; fi; }

# screens: st=0 the title, 1 play, 2 hit, on its back, 3 the panel (no "get ready"). ts: 2 up, 3 in the shell, 4 dizzy, 5 on its back
out=$(run --frames 600 --opt strict=1 --opt music=1)
check "title: nothing happens without input" "state: st=0 .*score=0 .*runs=0 " "$out"
strict "title" "$out"

printf "30 tap A\n" > "$T/start.input"
out=$(run --frames 40 --input "$T/start.input")
check "A on the title starts the run at once" "state: st=1 " "$out"
printf "30 tap LEFT\n" > "$T/left.input"
out=$(run --frames 40 --input "$T/left.input")
check "Left starts it too (an extra start input)" "state: st=1 " "$out"
out=$(run --frames 4000 --input "$T/start.input" --opt seed=3)
check "no more input: one pea, game over" "state: st=3 .*runs=1 .*hp=0 " "$out"
f=$(echo "$out" | sed -n 's/.*run 1 over at frame \([0-9]*\).*/\1/p')
if [ "${f:-0}" -ge 300 ]; then ok "... not before 5 seconds (frame $f)"; else ko "over too early (frame $f)"; fi

for b in A SELECT; do
    printf "30 tap A\n4000 tap $b\n" > "$T/retry.input"
    out=$(run --frames 4010 --input "$T/retry.input" --opt seed=3)
    check "game over: $b goes back to the title (the only menu)" "state: st=0 .*runs=1 " "$out"
done
printf "30 tap A\n4000 tap A\n4020 tap A\n" > "$T/again.input"
out=$(run --frames 4060 --input "$T/again.input" --opt seed=3)
check "...and A on the title starts the next run" "state: st=1 .*runs=1 garden=1 hp=1 " "$out"

# play: from frame 90 the tortoise walks, hides while A is held, spits a pea when A is only tapped; B hides, no pea
printf "30 tap A\n100 RIGHT\n140 -\n" > "$T/walk.input"
out=$(run --frames 145 --input "$T/walk.input" --opt seed=3)
x=$(echo "$out" | sed -n 's/.* x=\([0-9]*\) .*/\1/p')
if [ "${x:-0}" -ge 60 ]; then ok "Right walks (x $x)"; else ko "walk: x $x"; fi
printf "30 tap A\n100 A\n130 -\n" > "$T/hide.input"
out=$(run --frames 125 --input "$T/hide.input" --opt seed=3)
check "A held: into the shell" "ts=3 .*peas=0" "$out"
out=$(run --frames 140 --input "$T/hide.input" --opt seed=3)
check "...out again when it is let go, no pea" "ts=2 .*peas=0" "$out"
printf "30 tap A\n100 tap A\n" > "$T/spit.input"
out=$(run --frames 125 --input "$T/spit.input" --opt seed=3)
check "a tap: a pea flies" "ts=2 .*peas=1" "$out"
printf "30 tap A\n100 tap B\n" > "$T/b.input"
out=$(run --frames 125 --input "$T/b.input" --opt seed=3)
check "B is the shell alone: no pea" "ts=2 .*peas=0" "$out"

printf "30 tap A\n90 tap SELECT\n" > "$T/pause.input"
a=$(run --frames 120 --input "$T/pause.input" | sed -n 's/.* total=\([0-9]*\) paused=\([0-9]\).*/\1 \2/p')
b=$(run --frames 300 --input "$T/pause.input" | sed -n 's/.* total=\([0-9]*\) paused=\([0-9]\).*/\1 \2/p')
if [ "$a" = "$b" ] && [ "${a#* }" = "1" ]; then ok "Select pauses (the world is frozen at ${a% *})"; else ko "pause: '$a' vs '$b'"; fi

rm -f "$T/save.srm"
out=$(run --frames 12000 --opt bot=1 --opt seed=8 --opt botstop=15 --opt botruns=1 --sram "$T/save.srm")
s=$(echo "$out" | sed -n 's/.* score=\([0-9]*\) .*/\1/p')
out=$(run --frames 10 --sram "$T/save.srm")
check "save RAM: the best score ($s) persists" "best=$s runs=0" "$out"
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
check "a save of the three leaves: its best is let go" "best=0 runs=0" "$(run --frames 10 --sram "$T/save.srm")"
out=$(run --frames 12000 --opt bot=1 --opt seed=8 --opt botstop=15 --opt botruns=1 --sram "$T/save.srm")
check "... and the next run sets a new one" "best=$s runs=0" "$(run --frames 10 --sram "$T/save.srm")"

# players 2-4 join on the title (A on their pad), leave with B; only P1 starts
printf "20 P2 tap A\n40 P2 tap A\n60 P2 tap LEFT\n" > "$T/p2start.input"
out=$(run --frames 80 --input "$T/p2start.input")
check "player 2 joins on the title and does not start the run (P1 starts)" "state: st=0 " "$out"
START4="20 P2 tap A\n25 P3 tap A\n30 P4 tap A\n"
printf "${START4}60 tap A\n" > "$T/join4.input"
out=$(run --frames 80 --input "$T/join4.input")
check "4 players join on the title" "state: st=1 players=4 " "$out"
printf "${START4}40 P2 tap B\n60 tap A\n" > "$T/leave.input"
out=$(run --frames 80 --input "$T/leave.input")
check "B leaves (4 -> 3 players)" "state: st=1 players=3 " "$out"
printf "20 P4 tap A\n60 tap A\n" > "$T/pad4.input"
out=$(run --frames 80 --input "$T/pad4.input")
check "any free pad joins as the next player (pad 4 -> P2)" "state: st=1 players=2 " "$out"

# 4 scripted pads: join on the title, P1 starts, everyone walks and spits
printf "${START4}60 tap A\n" > "$T/play4.input"
i=130; while [ $i -lt 1400 ]; do
    { echo "$i RIGHT"; echo "$((i + 30)) A"; echo "$((i + 36)) -"
      echo "$((i + 5)) P2 LEFT"; echo "$((i + 25)) P2 A"; echo "$((i + 31)) P2 -"
      echo "$((i + 9)) P3 UP"; echo "$((i + 39)) P3 A"; echo "$((i + 45)) P3 -"
      echo "$((i + 13)) P4 DOWN"; echo "$((i + 43)) P4 A"; echo "$((i + 80)) P4 -"; } >> "$T/play4.input"
    i=$((i + 110))
done
out=$(run --frames 1400 --input "$T/play4.input" --opt seed=3 --opt strict=1)
check "4 scripted pads join and play" "state: st=1 players=4 " "$out"
strict "4 scripted players" "$out"
out=$(run --frames 9000 --opt bot=2 --opt seed=6 --opt players=2)
check "2 players and 2 rivals: a match of five rounds ends" "state: st=3 players=2 .*runs=1 garden=5 " "$out"
out=$(run --frames 9000 --opt bot=4 --opt seed=6 --opt strict=1 --opt music=1)
check "4 players (4 bots): the match ends" "state: st=3 players=4 .*runs=1 garden=5 " "$out"
strict "4 bots" "$out"

# the bot hook (bot.c): it must reach the first medal with the default settings
out=$(run --frames 14000 --opt bot=1 --opt seed=7 --opt botruns=1 --opt strict=1 --opt music=1)
s=$(echo "$out" | sed -n 's/.*state: .* score=\([0-9]*\) .*/\1/p')
if [ "${s:-0}" -ge 20 ]; then ok "the bot reaches $s (>= 20)"; else ko "the bot only reached $s: $(echo "$out" | grep state)"; fi
strict "a whole bot run" "$out"
out=$(run --frames 1500 --opt bot=1 --opt ready=1 --opt garden=15 --opt strict=1 --opt music=1)
strict "garden 15, the big tortoise and its friends" "$out"

# determinism: the same inputs, the same run (state hash and picture), twice; also with 4 players
twice() {   # twice <name> <runner arguments>
    n=$1; shift
    for k in 1 2; do run "$@" --png "$T/det$k.png" | grep "state:" > "$T/det$k.txt"; done
    if [ -s "$T/det1.txt" ] && cmp -s "$T/det1.txt" "$T/det2.txt" && cmp -s "$T/det1.png" "$T/det2.png"
    then ok "determinism: $n twice, same state and picture"; else ko "determinism ($n)"; fi
}
twice "a bot run" --frames 2000 --opt bot=1
twice "4 scripted players" --frames 1400 --input "$T/play4.input" --opt seed=3
twice "4 bots" --frames 3000 --opt bot=4 --opt botruns=2
exit $fail
