#!/bin/sh
# Capybara Ferry smoke tests: scripted runs through the headless runner (the title with player 2 joining, play, game over,
# retry, pause, save RAM, 1 and 2 players), the bot hook and determinism.
#   smoke_test.sh <headless binary> <tmp dir>
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/capybaraferry/LICENSE.
H=$1
T=${2:-/tmp}/capybaraferry-tests
mkdir -p "$T"
fail=0
ok() { echo "  ok   $1"; }
ko() { echo "  FAIL $1"; fail=1; }
check() {   # check <name> <expected regexp> <output>
    if echo "$3" | grep -q "$2"; then ok "$1"; else ko "$1: expected '$2' in: $(echo "$3" | grep 'state:\|strict')"; fi
}
run() { $H --opt music=0 --opt dump=1 "$@" 2>&1; }
strict() { if echo "$2" | grep -q "rs strict"; then ko "$1: strict mode: $(echo "$2" | grep 'rs strict' | head -2)"; else ok "$1: no strict-mode warning"; fi; }

# screens: st=0 the title, 1 play, 2 the raft drifts to a stop, 3 the game-over panel (no "get ready")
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
check "no more input: a passenger falls in, game over" "state: st=3 .*runs=1 .*over=1 " "$out"
f=$(echo "$out" | sed -n 's/.*run 1 over at frame \([0-9]*\).*/\1/p')
if [ "${f:-0}" -ge 900 ]; then ok "... not before 15 seconds (frame $f)"; else ko "the trip ended too early (frame $f)"; fi
e=$((${f:-3000} + 60))

for b in A SELECT; do
    printf "30 tap A\n$e tap $b\n" > "$T/retry.input"
    out=$(run --frames $((e + 10)) --input "$T/retry.input" --opt seed=3)
    check "game over: $b goes back to the title (the only menu)" "state: st=0 .*runs=1 " "$out"
done
printf "30 tap A\n$e tap A\n$((e + 20)) tap A\n" > "$T/again.input"
out=$(run --frames $((e + 60)) --input "$T/again.input" --opt seed=3)
check "...and A on the title starts the next run" "state: st=1 .*runs=1 .*over=0" "$out"

# play: held to the right edge, the capybara takes the first fruit there
printf "30 tap A\n200 RIGHT\n420 -\n" > "$T/fruit.input"
out=$(run --frames 420 --input "$T/fruit.input" --opt seed=3)
check "a pad script walks to the edge and takes the first fruit" " x=54 .* fruit=[1-9] " "$out"

printf "30 tap A\n90 tap SELECT\n" > "$T/pause.input"
a=$(run --frames 120 --input "$T/pause.input" | sed -n 's/.* t=\([0-9]*\) .*paused=\([0-9]\).*/\1 \2/p')
b=$(run --frames 300 --input "$T/pause.input" | sed -n 's/.* t=\([0-9]*\) .*paused=\([0-9]\).*/\1 \2/p')
if [ "$a" = "$b" ] && [ "${a#* }" = "1" ]; then ok "Select pauses (the world is frozen at ${a% *})"; else ko "pause: '$a' vs '$b'"; fi

rm -f "$T/save.srm"
out=$(run --frames 20000 --opt bot=1 --opt seed=8 --opt botstop=20 --opt botruns=1 --sram "$T/save.srm")
s=$(echo "$out" | sed -n 's/.* score=\([0-9]*\) .*/\1/p')
out=$(run --frames 10 --sram "$T/save.srm")
check "save RAM: the best score ($s) persists" "best=$s runs=0" "$out"
# a save of the old rules (version 1, its sum right): its best does not compare and goes; the same bytes as version 2 stay
old_save() {    # old_save <version>: 24 bytes and their sum (main.c save_sum), the best 77
    b="67 65 80 89 $1 0 0 0 77 0 0 0 9 0 0 0 1 0 0 0 0 0 0 0"
    sum=20819; for x in $b; do sum=$(((sum * 31 + x) & 65535)); done
    for x in $b $((sum & 255)) $((sum >> 8)); do printf "\\$(printf %03o "$x")"; done > "$T/old.srm"
    run --frames 10 --sram "$T/old.srm"
}
check "a save of version 2 is read" " best=77 " "$(old_save 2)"
check "a save of the old rules (version 1) loses its best" " best=0 " "$(old_save 1)"

# player 2 joins on the title (A on its pad), leaves with B; only P1 starts
printf "20 P2 tap A\n40 P2 tap A\n60 P2 tap LEFT\n" > "$T/p2start.input"
out=$(run --frames 80 --input "$T/p2start.input")
check "player 2 joins on the title and does not start the run (P1 starts)" "state: st=0 players=2 " "$out"
printf "20 P2 tap A\n25 P3 tap A\n" > "$T/join3.input"
out=$(run --frames 60 --input "$T/join3.input")
check "a third pad finds the raft full" "state: st=0 players=2 " "$out"
printf "20 P2 tap A\n40 P2 tap B\n" > "$T/leave.input"
out=$(run --frames 60 --input "$T/leave.input")
check "B leaves" "state: st=0 players=1 " "$out"
printf "20 P4 tap A\n" > "$T/pad4.input"
out=$(run --frames 60 --input "$T/pad4.input")
check "any free pad joins as player 2" "state: st=0 players=2 " "$out"

# 2 scripted pads: join on the title, P1 starts, both walk about
printf "20 P2 tap A\n60 tap A\n" > "$T/play2.input"
i=80; while [ $i -lt 1400 ]; do                             # (the first passengers sit on the left: both stay on the right)
    { echo "$i RIGHT"; echo "$((i + 5)) P2 RIGHT"; echo "$((i + 40)) -"; echo "$((i + 45)) P2 -"
      echo "$((i + 60)) LEFT"; echo "$((i + 65)) P2 LEFT"; echo "$((i + 75)) -"; echo "$((i + 90)) P2 -"; } >> "$T/play2.input"
    i=$((i + 120))
done
out=$(run --frames 1100 --input "$T/play2.input" --opt seed=3 --opt strict=1)
check "2 scripted pads join and take the raft past two piers" "state: st=1 players=2 .*piers=[2-9]" "$out"
strict "2 scripted players" "$out"
out=$(run --frames 5000 --opt bot=2 --opt seed=6 --opt strict=1 --opt music=1)
check "2 bots: both score" "players=2 score=[1-9][0-9]* score2=[1-9][0-9]* " "$out"
strict "2 bots" "$out"

# the bot hook (bot.c): it must reach the first medal with the default settings
out=$(run --frames 20000 --opt bot=1 --opt botruns=1 --opt strict=1 --opt music=1)
s=$(echo "$out" | sed -n 's/.*state: .* score=\([0-9]*\) .*/\1/p')
if [ "${s:-0}" -ge 50 ]; then ok "the bot reaches $s (>= 50)"; else ko "the bot only reached $s: $(echo "$out" | grep state)"; fi
strict "a whole bot run" "$out"

# the one mistake: the thud's frame, then the panel 30 to 80 frames later (house rule)
a=$(echo "$out" | sed -n 's/.*overboard at frame \([0-9]*\).*/\1/p' | tail -1)
b=$(echo "$out" | sed -n 's/.*over at frame \([0-9]*\).*/\1/p' | tail -1)
if [ -n "$a" ] && [ $((b - a)) -ge 30 ] && [ $((b - a)) -le 80 ]; then ok "a passenger in the water ends the trip, the panel $((b - a)) frames later"
else ko "the end: overboard at '$a', the panel at '$b'"; fi

# determinism: the same inputs, the same run (state hash and picture), twice; also with 2 players
twice() {   # twice <name> <runner arguments>
    n=$1; shift
    for k in 1 2; do run "$@" --png "$T/det$k.png" | grep "state:" > "$T/det$k.txt"; done
    if [ -s "$T/det1.txt" ] && cmp -s "$T/det1.txt" "$T/det2.txt" && cmp -s "$T/det1.png" "$T/det2.png"
    then ok "determinism: $n twice, same state and picture"; else ko "determinism ($n)"; fi
}
twice "a bot run" --frames 3000 --opt bot=1
twice "2 scripted players" --frames 1400 --input "$T/play2.input" --opt seed=3
twice "2 bots" --frames 3000 --opt bot=2 --opt botruns=2
exit $fail
