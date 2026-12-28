#!/bin/sh
# Pinball Pond smoke tests: scripted runs through the headless runner (the title with players joining, play, game over,
# retry, pause, save RAM, 1-4 players in turn), the bot hook and determinism.
#   smoke_test.sh <headless binary> <tmp dir>
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/pinballpond/LICENSE.
H=$1
T=${2:-/tmp}/pinballpond-tests
mkdir -p "$T"
fail=0
ok() { echo "  ok   $1"; }
ko() { echo "  FAIL $1"; fail=1; }
check() {   # check <name> <expected regexp> <output>
    if echo "$3" | grep -q "$2"; then ok "$1"; else ko "$1: expected '$2' in: $(echo "$3" | grep 'state:\|strict')"; fi
}
run() { $H --opt music=0 --opt dump=1 "$@" 2>&1; }
strict() { if echo "$2" | grep -q "rs strict"; then ko "$1: strict mode: $(echo "$2" | grep 'rs strict' | head -2)"; else ok "$1: no strict-mode warning"; fi; }

# screens: st=0 the title, 1 play, 2 the results; balls: 1 in the launch lane, 2 in play
out=$(run --frames 300 --opt strict=1 --opt music=1)
check "title: nothing happens without input" "state: st=0 .*score=0 .*runs=0 " "$out"
strict "title" "$out"

printf "30 tap A\n" > "$T/start.input"
out=$(run --frames 300 --input "$T/start.input")
check "A on the title starts the run at once: the ball waits in its lane" "state: st=1 .* ball=1 .*out=0 leaf=0 guards=3 " "$out"
printf "30 A\n60 -\n" > "$T/held.input"
out=$(run --frames 100 --input "$T/held.input")
check "... and that press does not launch it" "state: st=1 .* ball=1 " "$out"
for b in A LEFT L R; do
    printf "30 tap A\n60 $b\n80 -\n" > "$T/launch.input"
    out=$(run --frames 130 --input "$T/launch.input" --opt seed=3)
    check "$b held and let go launches the ball" "state: st=1 .* ball=2 " "$out"
done
printf "30 tap A\n60 A\n80 -\n300 LEFT\n" > "$T/flipl.input"
check "Left raises the left flipper" " up=10 " "$(run --frames 310 --input "$T/flipl.input" --opt seed=3)"
printf "30 tap A\n60 A\n80 -\n300 A\n" > "$T/flipr.input"
check "A raises the right one" " up=01 " "$(run --frames 310 --input "$T/flipr.input" --opt seed=3)"

# one ball launched and never flipped: the end, not too soon
awk 'BEGIN { print "30 tap A"; for (t = 60; t < 9000; t += 60) print t, "A\n" t + 14, "-" }' > "$T/mash.input"
B="--opt bot=1 --opt botstop=1 --opt seed=3 --opt ready=1"
out=$(run --frames 6000 $B)
check "a ball let go: the leaf gives it back, then the carp eats it, game over" "state: st=2 .*runs=1 .*out=1 " "$out"
f=$(echo "$out" | sed -n 's/.*run 1 over at frame \([0-9]*\).*/\1/p')
if [ "${f:-0}" -ge 420 ]; then ok "... not before 7 seconds (frame $f)"; else ko "the game was over too early (frame $f)"; fi
f=${f:-3000}
for b in A SELECT; do
    printf "$((f + 60)) tap $b\n" > "$T/retry.input"
    out=$(run --frames $((f + 70)) --input "$T/retry.input" $B)
    check "game over: $b goes back to the title (the only menu)" "state: st=[01] .*runs=1 " "$out"
done
out=$(run --frames 9000 --input "$T/mash.input" --opt seed=5 --opt strict=1)
check "one button mashed: a whole game, and the next" "runs=[1-9]" "$out"
strict "one button mashed" "$out"

printf "30 tap A\n60 A\n80 -\n150 tap SELECT\n" > "$T/pause.input"
a=$(run --frames 200 --input "$T/pause.input" | sed -n 's/.* t=\([0-9]*\) .*paused=\([0-9]\).*/\1 \2/p')
b=$(run --frames 400 --input "$T/pause.input" | sed -n 's/.* t=\([0-9]*\) .*paused=\([0-9]\).*/\1 \2/p')
if [ "$a" = "$b" ] && [ "${a#* }" = "1" ]; then ok "Select pauses (the world is frozen at ${a% *})"; else ko "pause: '$a' vs '$b'"; fi

rm -f "$T/save.srm"
out=$(run --frames 6000 $B --sram "$T/save.srm")
s=$(echo "$out" | sed -n 's/.* score=\([0-9]*\) .*/\1/p')
out=$(run --frames 10 --sram "$T/save.srm")
check "save RAM: the best score ($s) persists" "best=$s runs=0" "$out"
u=$(od -An -tu2 -j8 -N2 "$T/save.srm" | tr -d ' ')
[ "$u" = "$s" ] && ok "... where the app's shelf reads it" || ko "the shelf reads $u, not $s"

# a save of the old rules (version 1, three balls a run): its records and medals go, the runs stay
python3 - "$T/save.srm" "$T/old.srm" <<'PY'
import struct, sys
d = bytearray(open(sys.argv[1], "rb").read())
d[4] = 1
struct.pack_into("<HH", d, 8, 9000, 0)
struct.pack_into("<III", d, 12, 9000, 0, 7)
struct.pack_into("<4H", d, 24, 5, 4, 1, 0)
s = 0x5153
for b in d[:32]:
    s = (s * 31 + b) & 0xffff
struct.pack_into("<H", d, 32, s)
open(sys.argv[2], "wb").write(d)
PY
out=$(run --frames 6000 $B --sram "$T/old.srm")
s=$(echo "$out" | sed -n 's/.* score=\([0-9]*\) .*/\1/p')
check "a save of the old rules: its best (9000) is gone" "best=$s runs=1" "$out"
u=$(od -An -tu4 -j20 -N4 "$T/old.srm" | tr -d ' ')
[ "$u" = 8 ] && ok "... its runs are kept (7, and this one)" || ko "the runs: $u, not 8"

# players 2-4 join on the title (A on their pad), leave with B; only P1 starts; with one pad: Right and Left
printf "20 P2 tap A\n40 P2 tap A\n60 P2 tap LEFT\n" > "$T/p2start.input"
out=$(run --frames 80 --input "$T/p2start.input")
check "player 2 joins on the title and does not start the run (P1 starts)" "state: st=0 players=2 " "$out"
printf "20 P2 tap A\n25 P3 tap A\n30 P4 tap A\n" > "$T/join4.input"
out=$(run --frames 60 --input "$T/join4.input")
check "4 players join on the title" "state: st=0 players=4 " "$out"
printf "20 P2 tap A\n25 P3 tap A\n30 P4 tap A\n40 P2 tap B\n" > "$T/leave.input"
out=$(run --frames 60 --input "$T/leave.input")
check "B leaves (4 -> 3 players)" "state: st=0 players=3 " "$out"
printf "20 tap RIGHT\n30 tap RIGHT\n40 tap LEFT\n50 tap RIGHT\n" > "$T/couch.input"
out=$(run --frames 60 --input "$T/couch.input")
check "one pad for all: Right adds a player, Left takes one away" "state: st=0 players=3 .*couch=1 " "$out"
printf "20 tap X\n30 tap X\n" > "$T/couchx.input"
check "... X, the button the title shows, adds one too" "state: st=0 players=3 .*couch=1 " "$(run --frames 40 --input "$T/couchx.input")"
printf "20 tap X\n30 tap X\n40 tap X\n50 tap X\n" > "$T/couchx4.input"
check "... after the fourth one player again" "state: st=0 players=1 .*couch=0 " "$(run --frames 60 --input "$T/couchx4.input")"
printf "20 tap X\n25 tap X\n30 tap B\n" > "$T/couchb.input"
check "... B takes one away and does not start" "state: st=0 players=2 .*couch=1 " "$(run --frames 50 --input "$T/couchb.input")"
printf "20 P2 tap A\n30 tap X\n" > "$T/couchp.input"
check "... with a friend on a pad of his own X does nothing" "state: st=0 players=2 .*couch=0 " "$(run --frames 50 --input "$T/couchp.input")"

# each his turn: player 1's ball is eaten, player 2 launches with his own pad (and player 1's does nothing)
printf "20 P2 tap A\n40 tap A\n" > "$T/turn.input"
out=$(run --frames 6000 --input "$T/turn.input" --opt bot=1 --opt botstop=1 --opt seed=3)
f=$(echo "$out" | sed -n "s/.*player 2's turn at frame \([0-9]*\).*/\1/p" | head -1)
if [ -n "$f" ]; then ok "two players: after a ball it is player 2's turn (frame $f)"; else ko "no turn: $out"; f=3000; fi
printf "20 P2 tap A\n40 tap A\n$((f + 30)) A\n$((f + 50)) -\n" > "$T/turn1.input"
out=$(run --frames $((f + 90)) --input "$T/turn1.input" --opt bot=1 --opt botstop=1 --opt seed=3)
check "... player 1's pad does not launch it" " cur=1 .* ball=1 " "$out"
printf "20 P2 tap A\n40 tap A\n$((f + 30)) P2 A\n$((f + 50)) P2 -\n" > "$T/turn2.input"
out=$(run --frames $((f + 90)) --input "$T/turn2.input" --opt bot=1 --opt botstop=1 --opt seed=3)
check "... player 2's does" " cur=1 .* ball=2 " "$out"
out=$(run --frames 24000 --opt bot=4 --opt botstop=200 --opt seed=6 --opt strict=1 --opt music=1)
check "4 players (4 bots): all four score, the results" "st=2 players=4 .*scores=[1-9][0-9]*,[1-9][0-9]*,[1-9][0-9]*,[1-9][0-9]*$" "$out"
strict "4 bots" "$out"

# the bot hook (bot.c): it must reach the first medal with the default settings
out=$(run --frames 30000 --opt bot=1 --opt botruns=1 --opt seed=2 --opt strict=1 --opt music=1)
s=$(echo "$out" | sed -n 's/.*state: .* score=\([0-9]*\) .*/\1/p')
if [ "${s:-0}" -ge 1500 ]; then ok "the bot reaches $s (>= 1500)"; else ko "the bot only reached $s: $(echo "$out" | grep state)"; fi
check "... no ball ever left the table" " escapes=0 " "$out"
strict "a whole bot run" "$out"

# determinism: the same inputs, the same run (state hash and picture), twice; also with 4 players
twice() {   # twice <name> <runner arguments>
    n=$1; shift
    for k in 1 2; do run "$@" --png "$T/det$k.png" | grep "state:" > "$T/det$k.txt"; done
    if [ -s "$T/det1.txt" ] && cmp -s "$T/det1.txt" "$T/det2.txt" && cmp -s "$T/det1.png" "$T/det2.png"
    then ok "determinism: $n twice, same state and picture"; else ko "determinism ($n)"; fi
}
twice "a bot run" --frames 3000 --opt bot=1
twice "one button mashed" --frames 3000 --input "$T/mash.input" --opt seed=5
twice "4 bots" --frames 5000 --opt bot=4 --opt botruns=2
exit $fail
