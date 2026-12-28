#!/bin/sh
# Moose Curling smoke tests: scripted runs through the headless runner (the title with the rival chosen and players
# joining, a throw, the curl, the broom, game over, back to the title, pause, save RAM, 1-4 players), the bot hook and
# determinism.
#   smoke_test.sh <headless binary> <tmp dir>
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/moosecurling/LICENSE.
H=$1
T=${2:-/tmp}/moosecurling-tests
mkdir -p "$T"
fail=0
ok() { echo "  ok   $1"; }
ko() { echo "  FAIL $1"; fail=1; }
check() {   # check <name> <expected regexp> <output>
    if echo "$3" | grep -q "$2"; then ok "$1"; else ko "$1: expected '$2' in: $(echo "$3" | grep 'state:\|strict')"; fi
}
run() { $H --opt music=0 --opt dump=1 "$@" 2>&1; }
strict() { if echo "$2" | grep -q "rs strict\]"; then ko "$1: strict mode: $(echo "$2" | grep 'rs strict\]' | head -2)"; else ok "$1: no strict-mode warning"; fi; }
field() { echo "$1" | sed -n "s/.*state:.* $2=\([^ ]*\).*/\1/p"; }

# st: 0 the title, 1 play, 2 the results; phase: 0 the rival comes, 1 aim, 2 windup, 3 slide, 4 settle, 5 count, 6 over
out=$(run --frames 300 --opt strict=1 --opt music=1)
check "title: nothing happens without input" "state: st=0 .*score=0 .*runs=0 " "$out"
strict "title" "$out"
printf "30 tap A\n" > "$T/start.input"
out=$(run --frames 40 --input "$T/start.input")
check "A on the title starts the run at once" "state: st=1 .*rung=0 .*phase=0 " "$out"
out=$(run --frames 900 --input "$T/start.input" --opt seed=3)
check "the game waits for the player's throw, however long" "state: st=1 .*phase=1 turn=0 side=0 tx=160 ty=104 " "$out"

printf "30 tap A\n160 LEFT\n180 UP\n190 -\n" > "$T/aim.input"
out=$(run --frames 210 --input "$T/aim.input")
if [ "$(field "$out" tx)" -lt 150 ] && [ "$(field "$out" ty)" -lt 100 ]; then ok "the D-pad moves the target ($(field "$out" tx),$(field "$out" ty))"; else ko "aim: $out"; fi
printf "30 tap A\n160 LEFT\n400 UP\n700 -\n" > "$T/aim.input"
out=$(run --frames 710 --input "$T/aim.input")
check "... as far as the sheet and no further" " tx=82 ty=48 " "$out"
a=$(field "$(run --frames 170 --input "$T/start.input")" spin)
printf "30 tap A\n160 tap B\n" > "$T/flip.input"
b=$(field "$(run --frames 170 --input "$T/flip.input")" spin)
if [ "$a" = "$((-b))" ]; then ok "B turns the curl over ($a -> $b)"; else ko "curl: $a $b"; fi
printf "30 tap A\n160 A\n230 -\n" > "$T/throw.input"
out=$(run --frames 300 --input "$T/throw.input" --opt seed=3)
check "A held and let go: the stone slides" " phase=3 turn=0 .*strokes=0 " "$out"
{ cat "$T/throw.input"; i=270; while [ $i -lt 400 ]; do echo "$i tap A"; i=$((i + 12)); done; } > "$T/sweep.input"
out=$(run --frames 402 --input "$T/sweep.input" --opt seed=3)
if [ "$(field "$out" strokes)" -ge 9 ]; then ok "A tapped: the broom ($(field "$out" strokes) strokes)"; else ko "strokes: $out"; fi
out=$(run --frames 800 --input "$T/throw.input" --opt seed=3)
check "then the rival's turn" " side=1 " "$out"
printf "30 tap A\n160 A\n230 -\n640 A\n800 -\n" > "$T/fast.input"
a=$(field "$(run --frames 700 --input "$T/fast.input" --opt seed=3)" t); c=$(field "$(run --frames 700 --input "$T/throw.input" --opt seed=3)" t)
if [ "${a:-0}" -gt "$((c + 40))" ]; then ok "A held: the rival's throw runs faster ($a ticks for $c)"; else ko "fast: $a $c"; fi

printf "30 tap A\n170 tap SELECT\n" > "$T/pause.input"
a=$(run --frames 200 --input "$T/pause.input"); b=$(run --frames 400 --input "$T/pause.input")
if [ "$(field "$a" t)" = "$(field "$b" t)" ] && [ "$(field "$b" paused)" = 1 ]; then ok "Select pauses (the world is frozen at $(field "$a" t))"; else ko "pause: $a / $b"; fi
printf "30 tap A\n160 A\n200 SELECT\n205 -\n300 tap SELECT\n" > "$T/pause.input"
out=$(run --frames 340 --input "$T/pause.input" --opt seed=3)
check "a pause while the button is held: the throw is not lost" "state: st=1 .*phase=1 turn=0 .*paused=0 " "$out"
printf "30 tap A\n160 tap A\n180 A\n187 -\n" > "$T/tap.input"
out=$(run --frames 260 --input "$T/tap.input" --opt seed=3)
check "a tap on A throws nothing" " phase=1 turn=0 " "$out"

# the bot throws short: an end lost, game over
B="--opt bot=1 --opt botstop=1 --opt botlevel=2 --opt ready=1 --opt seed=8 --opt botruns=1"
out=$(run --frames 16000 $B)
check "after a rival beaten the bot throws short: the first end lost, game over" "state: st=2 .*score=[1-9][0-9]* .*runs=1 .*rung=1 " "$out"
f=$(echo "$out" | sed -n 's/.*run 1 over at frame \([0-9]*\).*/\1/p'); [ -n "$f" ] || f=9000
for b in A SELECT; do
    printf "$((f + 50)) tap $b\n" > "$T/retry.input"
    out=$(run --frames $((f + 70)) --input "$T/retry.input" $B)
    check "game over: $b goes back to the title (the only menu)" "state: st=[01] .*runs=1 " "$out"
done
printf "$((f + 10)) tap A\n" > "$T/early.input"
out=$(run --frames $((f + 30)) --input "$T/early.input" $B)
check "... not a press before the panel's lock" "state: st=2 " "$out"

# the ladder: a rival beaten is remembered; the title offers the next one, Left and Right go down and up again
[ ! -e "$T/save.srm" ] || rm -f "${T:?}/save.srm"
out=$(run --frames 16000 $B --sram "$T/save.srm")
s=$(field "$out" score)
out=$(run --frames 10 --sram "$T/save.srm")
check "save RAM: the best score ($s) and the ladder persist" "state: st=0 .*best=$s runs=0 .*pick=1 reached=1 " "$out"
printf "30 tap LEFT\n40 tap LEFT\n" > "$T/pick.input"
out=$(run --frames 60 --sram "$T/save.srm" --input "$T/pick.input")
check "Left on the title: the first rival again, and no further" "state: st=0 .*pick=0 " "$out"
printf "30 tap LEFT\n40 tap RIGHT\n50 tap RIGHT\n60 tap A\n" > "$T/pick.input"
out=$(run --frames 80 --sram "$T/save.srm" --input "$T/pick.input")
check "Right: the second one, not the third; A plays it, with the first one's points" "state: st=1 .*score=10 .*rung=1 " "$out"
dd if=/dev/urandom of="$T/bad.srm" bs=1024 count=8 2> /dev/null
out=$(run --frames 60 --sram "$T/bad.srm" --opt rung=99)
check "a damaged save is ignored, a rival that does not exist too" "state: st=0 .*best=0 .*pick=7 " "$out"

# a save of the old rules (version 1): the best and the medals are let go, the ladder stays; a damaged one starts afresh
old() {     # old <file> <version> <sum's error>
    python3 - "$1" "$2" "$3" <<'PY'
import struct, sys
d = struct.pack("<4sB3xHHI4HHH", b"MOOS", int(sys.argv[2]), 55, 7, 9, 1, 2, 3, 4, 5, 3)
s = 0x5153
for b in d:
    s = (s * 31 + b) & 0xffff
open(sys.argv[1], "wb").write((d + struct.pack("<H", s + int(sys.argv[3]) & 0xffff)).ljust(32768, b"\0"))
PY
}
old "$T/old.srm" 1 0
check "an old save: its best is let go, its ladder stays" "best=0 .*pick=5 reached=5 " "$(run --frames 10 --sram "$T/old.srm")"
old "$T/old.srm" 2 0
check "... one of these rules keeps both" "best=55 .*pick=5 reached=5 " "$(run --frames 10 --sram "$T/old.srm")"
old "$T/old.srm" 1 1
check "... a damaged one starts afresh" "best=0 .*pick=0 reached=0 " "$(run --frames 10 --sram "$T/old.srm")"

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
# one pad for all (a console with its own buttons): X adds a friend, and the same button throws for each of them
printf "20 tap X\n" > "$T/couch.input"
out=$(run --frames 40 --input "$T/couch.input")
check "X on the title adds a friend on this pad, it does not start" "state: st=0 players=2 .*couch=1 " "$out"
printf "20 tap X\n25 tap X\n30 tap X\n35 tap X\n" > "$T/couch4.input"
out=$(run --frames 50 --input "$T/couch4.input")
check "... after the fourth one player again" "state: st=0 players=1 .*couch=0 " "$out"
printf "20 tap X\n25 tap X\n30 tap B\n" > "$T/couchb.input"
check "... B takes one away and does not start" "state: st=0 players=2 .*couch=1 " "$(run --frames 50 --input "$T/couchb.input")"
printf "20 P2 tap A\n30 tap X\n" > "$T/couchp.input"
check "... with a friend on a pad of his own X does nothing" "state: st=0 players=2 .*couch=0 " "$(run --frames 50 --input "$T/couchp.input")"
printf "20 tap X\n40 tap A\n170 A\n240 -\n900 A\n970 -\n" > "$T/couch2.input"
out=$(run --frames 1010 --input "$T/couch2.input" --opt seed=3)
check "... player 1 has thrown, the same pad throws for player 2" " phase=[23] turn=1 side=1 .*couch=1 " "$out"
# two pads: each throws in its turn, the other one's button does nothing
printf "20 P2 tap A\n40 tap A\n170 P2 A\n240 P2 -\n" > "$T/turn.input"
out=$(run --frames 400 --input "$T/turn.input" --opt seed=3)
check "the first turn is player 1's: player 2's button does nothing" " phase=1 turn=0 side=0 " "$out"
printf "20 P2 tap A\n40 tap A\n170 A\n240 -\n900 P2 A\n970 P2 -\n" > "$T/turn.input"
out=$(run --frames 1010 --input "$T/turn.input" --opt seed=3)
check "then player 2 throws" " phase=3 turn=1 side=1 " "$out"
for n in 2 3 4; do
    out=$(run --frames 14000 --opt bot=$n --opt seed=9 --opt ready=1 --opt strict=1)
    check "$n bots play their rounds to the results" "state: st=2 players=$n .*runs=1 " "$out"
    strict "$n players" "$out"
done

# the bot: it plays, the same way every time
a=$(run --frames 5000 --opt bot=1 --opt botlevel=2 --opt seed=7 --opt strict=1 --opt music=1)
check "the bot plays the ladder" "state: .*score=[1-9]" "$a"
strict "the bot's run, with music" "$a"
b=$(run --frames 5000 --opt bot=1 --opt botlevel=2 --opt seed=7)
if [ -n "$(field "$a" hash)" ] && [ "$(field "$a" hash)" = "$(field "$b" hash)" ]; then ok "deterministic: the same seed gives the same run ($(field "$a" hash))"; else ko "two runs differ"; fi
out=$(run --frames 5000 --opt bot=1 --opt rung=6 --opt seed=7 --opt strict=1 --opt ready=1)
strict "the last lakes (snow, wind, the hurried tune)" "$out"
exit $fail
