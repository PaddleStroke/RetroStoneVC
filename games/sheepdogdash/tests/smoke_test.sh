#!/bin/sh
# Sheepdog Dash smoke tests: scripted runs through the headless runner (the title with players joining, play, game over,
# retry, pause, save RAM, 1-4 players), the bot hook and determinism.
#   smoke_test.sh <headless binary> <tmp dir>
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/sheepdogdash/LICENSE.
H=$1
T=${2:-/tmp}/sheepdogdash-tests
mkdir -p "$T"
fail=0
ok() { echo "  ok   $1"; }
ko() { echo "  FAIL $1"; fail=1; }
check() {   # check <name> <expected regexp> <output>
    if echo "$3" | grep -q "$2"; then ok "$1"; else ko "$1: expected '$2' in: $(echo "$3" | grep 'state:\|strict')"; fi
}
run() { $H --opt music=0 --opt dump=1 "$@" 2>&1; }
strict() { if echo "$2" | grep -q "rs strict"; then ko "$1: strict mode: $(echo "$2" | grep 'rs strict' | head -2)"; else ok "$1: no strict-mode warning"; fi; }

# screens: st=0 the title, 1 play, 2 the bell has rung, 3 the game-over panel (no "get ready")
out=$(run --frames 300 --opt strict=1 --opt music=1)
check "title: nothing happens without input" "state: st=0 .*score=0 .*runs=0 " "$out"
strict "title" "$out"

printf "30 tap A\n" > "$T/start.input"
out=$(run --frames 40 --input "$T/start.input")
check "A on the title starts the run at once" "state: st=1 " "$out"
printf "30 tap LEFT\n" > "$T/left.input"
out=$(run --frames 40 --input "$T/left.input")
check "Left starts it too (an extra start input)" "state: st=1 " "$out"
out=$(run --frames 2200 --input "$T/start.input" --opt seed=3)
check "no more input: the bell rings, game over" "state: st=3 .*score=0 .*runs=1 " "$out"
f=$(echo "$out" | sed -n 's/.*run 1 over at frame \([0-9]*\).*/\1/p')
if [ "${f:-0}" -ge 1500 ]; then ok "... not before 25 seconds (frame $f)"; else ko "the bell rang too early (frame $f)"; fi

for b in A SELECT; do
    printf "30 tap A\n2200 tap $b\n" > "$T/retry.input"
    out=$(run --frames 2210 --input "$T/retry.input" --opt seed=3)
    check "game over: $b goes back to the title (the only menu)" "state: st=0 .*runs=1 " "$out"
done
printf "30 tap A\n2200 tap A\n2220 tap A\n" > "$T/again.input"
out=$(run --frames 2260 --input "$T/again.input" --opt seed=3)
check "...and A on the title starts the next run" "state: st=1 .*runs=1 .*field=0 phase=0 in=6 " "$out"

# play: the flock stands above the dog, the gate is straight up: up, and the first sheep are through; A barks
printf "30 tap A\n40 UP\n70 -\n90 UP\n120 -\n140 UP\n165 -\n" > "$T/up.input"
out=$(run --frames 400 --input "$T/up.input" --opt seed=3)
check "a pad script runs up behind the flock: sheep go through the gate" "score=[1-9].* sheep=[1-9]" "$out"
printf "30 tap A\n60 tap A\n84 tap B\n" > "$T/bark.input"
out=$(run --frames 130 --input "$T/bark.input" --opt seed=3)
check "A barks, and so does B; the second one too soon scatters the flock" "barks=2 scatters=1 " "$out"

printf "30 tap A\n90 tap SELECT\n" > "$T/pause.input"
a=$(run --frames 120 --input "$T/pause.input" | sed -n 's/.* t=\([0-9]*\) .*paused=\([0-9]\).*/\1 \2/p')
b=$(run --frames 300 --input "$T/pause.input" | sed -n 's/.* t=\([0-9]*\) .*paused=\([0-9]\).*/\1 \2/p')
if [ "$a" = "$b" ] && [ "${a#* }" = "1" ]; then ok "Select pauses (the world is frozen at ${a% *})"; else ko "pause: '$a' vs '$b'"; fi

rm -f "$T/save.srm"
out=$(run --frames 9000 --opt bot=1 --opt seed=8 --opt botstop=60 --opt botruns=1 --sram "$T/save.srm")
s=$(echo "$out" | sed -n 's/.* score=\([0-9]*\) .*/\1/p')
out=$(run --frames 10 --sram "$T/save.srm")
check "save RAM: the best score ($s) persists" "best=$s runs=0" "$out"

# a best for each shape of field: a tall run (a phone held upright) does not touch the wide one's record
out=$(run --display 1080x2340 --visible --frames 9000 --opt bot=1 --opt seed=8 --opt botstop=20 --opt botruns=1 --sram "$T/save.srm")
t=$(echo "$out" | sed -n 's/.* score=\([0-9]*\) .*/\1/p')
b=$(od -An -tu2 -j24 -N4 "$T/save.srm" | tr -s ' ')
if [ "$b" = " $s $t" ]; then ok "the wide fields' best ($s) and the tall ones' ($t) are kept apart"; else ko "a best for each shape: '$b', not ' $s $t'"; fi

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

# 4 scripted pads: join on the title, P1 starts, everyone runs and barks
printf "20 P2 tap A\n25 P3 tap A\n30 P4 tap A\n60 tap A\n" > "$T/play4.input"
i=80; while [ $i -lt 1400 ]; do
    { echo "$i LEFT"; echo "$((i + 20)) A"; echo "$((i + 90)) -"
      echo "$((i + 5)) P2 RIGHT"; echo "$((i + 25)) P2 A"; echo "$((i + 95)) P2 -"
      echo "$((i + 9)) P3 A"; echo "$((i + 69)) P3 LEFT"; echo "$((i + 80)) P3 -"
      echo "$((i + 13)) P4 B"; echo "$((i + 73)) P4 LEFT"; echo "$((i + 84)) P4 -"; } >> "$T/play4.input"
    i=$((i + 110))
done
out=$(run --frames 1400 --input "$T/play4.input" --opt seed=3 --opt strict=1)
check "4 scripted pads join and play" "state: st=[123] players=4 .*barks=[1-9]" "$out"
strict "4 scripted players" "$out"
out=$(run --frames 4000 --opt bot=2 --opt seed=6 --opt players=2)
check "2 players: both dogs score" "players=2 score=[1-9][0-9]* score2=[1-9][0-9]* " "$out"
out=$(run --frames 5000 --opt bot=4 --opt seed=6 --opt strict=1 --opt music=1)
check "4 players (4 bots): all four score" "players=4 .*scores=[1-9][0-9]*,[1-9][0-9]*,[1-9][0-9]*,[1-9][0-9]*$" "$out"
strict "4 bots" "$out"

# the bot hook (bot.c): it must reach the first medal with the default settings
out=$(run --frames 12000 --opt bot=1 --opt botruns=1 --opt strict=1 --opt music=1)
s=$(echo "$out" | sed -n 's/.*state: .* score=\([0-9]*\) .*/\1/p')
if [ "${s:-0}" -ge 250 ]; then ok "the bot reaches $s (>= 250)"; else ko "the bot only reached $s: $(echo "$out" | grep state)"; fi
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
twice "4 bots" --frames 3000 --opt bot=4 --opt botruns=2
exit $fail
