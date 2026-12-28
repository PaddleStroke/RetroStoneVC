#!/bin/sh
# Ibex Ski Jump smoke tests: scripted runs through the headless runner (the title with friends joining, play, game over,
# retry, pause, save RAM, 1 to 4 players), the bot hook and determinism.
#   smoke_test.sh <headless binary> <tmp dir>
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/ibexjump/LICENSE.
H=$1
T=${2:-/tmp}/ibexjump-tests
mkdir -p "$T"
fail=0
ok() { echo "  ok   $1"; }
ko() { echo "  FAIL $1"; fail=1; }
check() {   # check <name> <expected regexp> <output>
    if echo "$3" | grep -q "$2"; then ok "$1"; else ko "$1: expected '$2' in: $(echo "$3" | grep 'state:\|strict')"; fi
}
run() { $H --opt music=0 --opt dump=1 "$@" 2>&1; }
strict() { if echo "$2" | grep -q "rs strict"; then ko "$1: strict mode: $(echo "$2" | grep 'rs strict' | head -2)"; else ok "$1: no strict-mode warning"; fi; }

# screens: st=0 the title, 1 play, 2 the game-over panel (no "get ready")
out=$(run --frames 300 --opt strict=1 --opt music=1)
check "title: nothing happens without input" "state: st=0 .*score=0 .*runs=0 " "$out"
strict "title" "$out"

printf "30 tap A\n" > "$T/start.input"
out=$(run --frames 40 --input "$T/start.input")
check "A on the title starts the run at once" "state: st=1 .*phase=0 " "$out"
printf "30 tap RIGHT\n" > "$T/right.input"
out=$(run --frames 40 --input "$T/right.input")
check "so does any other button" "state: st=1 " "$out"
out=$(run --frames 6000 --input "$T/start.input" --opt seed=3)
check "no more input: the second hill is lost, game over" "state: st=2 .*runs=1 stage=1 .*beat=0 jumps=2 " "$out"
f=$(echo "$out" | sed -n 's/.*run 1 over at frame \([0-9]*\).*/\1/p')
if [ "${f:-0}" -ge 1200 ]; then ok "... not before 20 seconds (frame $f)"; else ko "the tour ended too early (frame $f)"; fi
e=$((${f:-3000} + 60))

for b in A SELECT; do
    printf "30 tap A\n$e tap $b\n" > "$T/retry.input"
    out=$(run --frames $((e + 10)) --input "$T/retry.input" --opt seed=3)
    check "game over: $b goes back to the title (the only menu)" "state: st=0 .*runs=1 " "$out"
done
printf "30 tap A\n$e tap A\n$((e + 20)) tap A\n" > "$T/again.input"
out=$(run --frames $((e + 60)) --input "$T/again.input" --opt seed=3)
check "...and A on the title starts the next run" "state: st=1 .*runs=1 stage=0 " "$out"

# play: the first hill by hand. Off the bar at 120, the lip 138 frames later, hold, let go near the snow
printf "30 tap A\n120 tap A\n257 A\n452 -\n" > "$T/jump.input"
out=$(run --frames 480 --input "$T/jump.input" --opt seed=3)
check "a pad script jumps the first hill past its mark" "jump 1 on hill 0 .* \(9\|1[0-9]\)[0-9] m of 4[0-9], \(telemark\|clean\|belly\)" "$out"
check "... and beats the marmot" " beat=1 jumps=1 .*jumped=[5-6] " "$out"
printf "30 tap A\n120 tap A\n" > "$T/lazy.input"
out=$(run --frames 700 --input "$T/lazy.input" --opt seed=3)
check "no push, no lean: a short hop, just past the first flag" "jump 1 on hill 0 .* 5[0-9] m of 4[0-9], " "$out"
out=$(run --frames 700 --input "$T/lazy.input" --opt seed=3 --opt stage=1)
check "... on the second hill it is short of the flag: the end" "state: st=2 .*runs=1 stage=1 .*beat=0 jumps=1 " "$out"
printf "30 A\n600 -\n" > "$T/held.input"
out=$(run --frames 200 --input "$T/held.input" --opt seed=3)
check "the button that started the run does not start the jump before it is let go" "phase=1 .*held=0" "$out"

printf "30 tap A\n90 tap SELECT\n" > "$T/pause.input"
a=$(run --frames 120 --input "$T/pause.input" | sed -n 's/.* t=\([0-9]*\) .*paused=\([0-9]\).*/\1 \2/p')
b=$(run --frames 300 --input "$T/pause.input" | sed -n 's/.* t=\([0-9]*\) .*paused=\([0-9]\).*/\1 \2/p')
if [ "$a" = "$b" ] && [ "${a#* }" = "1" ]; then ok "Select pauses (the world is frozen at ${a% *})"; else ko "pause: '$a' vs '$b'"; fi

rm -f "$T/save.srm"
out=$(run --frames 20000 --opt bot=1 --opt seed=8 --opt botstop=300 --opt botruns=1 --sram "$T/save.srm")
s=$(echo "$out" | sed -n 's/.* score=\([0-9]*\) .*/\1/p')
out=$(run --frames 10 --sram "$T/save.srm")
check "save RAM: the best score ($s) persists" "best=$s runs=0" "$out"
# a save of the version before (three bells): the best and the medals go, the longest jumps and the friends' best stay
python3 - "$T/old.srm" <<'PY'
import struct, sys
b = struct.pack("<4sB3xHHI4H6H", b"IBEX", 1, 4321, 777, 9, 1, 2, 3, 4, 400, 121, 122, 123, 124, 125)
s = 0x5153
for c in b: s = (s * 31 + c) & 0xffff
open(sys.argv[1], "wb").write(b + struct.pack("<H", s))
PY
printf "30 tap A\n" > "$T/old.input"
out=$(run --frames 2600 --input "$T/old.input" --opt seed=3 --sram "$T/old.srm")
v=$(python3 -c "import struct, sys; print(struct.unpack('<4sB3xHHI4H6HH', open(sys.argv[1], 'rb').read()[:38])[1:-1])" "$T/old.srm")
s=$(echo "$out" | sed -n 's/.* score=\([0-9]*\) .*/\1/p')
if [ "$v" = "(2, $s, 777, 10, 0, 0, 0, 0, 400, 121, 122, 123, 124, 125)" ]; then ok "a save of the old rules: the best goes ($s now), the longest jumps stay"; else ko "the migrated save: $v"; fi

# friends join on the title (A on their pads), leave with B; only P1 starts
printf "20 P2 tap A\n40 P2 tap A\n60 P2 tap LEFT\n" > "$T/p2start.input"
out=$(run --frames 80 --input "$T/p2start.input")
check "player 2 joins on the title and does not start the run (P1 starts)" "state: st=0 players=2 " "$out"
printf "20 P2 tap A\n25 P3 tap A\n30 P4 tap A\n" > "$T/join4.input"
out=$(run --frames 60 --input "$T/join4.input")
check "four pads join" "state: st=0 players=4 " "$out"
printf "20 P2 tap A\n40 P2 tap B\n" > "$T/leave.input"
out=$(run --frames 60 --input "$T/leave.input")
check "B leaves" "state: st=0 players=1 " "$out"

# one pad for all (a console with its own buttons): X adds a friend, and the same button jumps for each of them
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
printf "20 tap X\n60 tap A\n150 tap A\n287 A\n470 -\n765 tap A\n" > "$T/couch2.input"
out=$(run --frames 800 --input "$T/couch2.input" --opt seed=3)
check "... player 1 has jumped, the same pad jumps for player 2" "players=2 who=1 score=[1-9].*phase=2 .*couch=1 " "$out"

# 2 scripted pads: each jumps in turn, with its own pad only
printf "20 P2 tap A\n60 tap A\n150 tap A\n287 A\n470 -\n" > "$T/play2.input"
out=$(run --frames 660 --input "$T/play2.input" --opt seed=3 --opt strict=1)
check "2 pads: player 1 has jumped, it is player 2's turn" "state: st=1 players=2 who=1 score=[1-9]" "$out"
strict "2 scripted players" "$out"
printf "700 tap A\n720 tap A\n" >> "$T/play2.input"
out=$(run --frames 760 --input "$T/play2.input" --opt seed=3)
check "... player 1's button does nothing now" "who=1 .*phase=1 " "$out"
printf "765 P2 tap A\n" >> "$T/play2.input"
out=$(run --frames 800 --input "$T/play2.input" --opt seed=3)
check "... player 2's does" "who=1 .*phase=2 " "$out"
out=$(run --frames 17000 --opt bot=4 --opt botlevel=0 --opt seed=6 --opt strict=1 --opt music=1)
check "4 bots: six hills each, then the results" "st=2 players=4 .*runs=1 stage=5 .*jumps=6 " "$out"
strict "4 bots" "$out"

# the bot hook (bot.c): it must reach the first medal with the default settings
out=$(run --frames 40000 --opt bot=1 --opt botruns=1 --opt strict=1 --opt music=1)
s=$(echo "$out" | sed -n 's/.*state: .* score=\([0-9]*\) .*/\1/p')
if [ "${s:-0}" -ge 800 ]; then ok "the bot reaches $s (>= 800, bronze)"; else ko "the bot only reached $s: $(echo "$out" | grep state)"; fi
strict "a whole bot run" "$out"

# determinism: the same inputs, the same run (state hash and picture), twice; also with 2 players
twice() {   # twice <name> <runner arguments>
    n=$1; shift
    for k in 1 2; do run "$@" --png "$T/det$k.png" | grep "state:" > "$T/det$k.txt"; done
    if [ -s "$T/det1.txt" ] && cmp -s "$T/det1.txt" "$T/det2.txt" && cmp -s "$T/det1.png" "$T/det2.png"
    then ok "determinism: $n twice, same state and picture"; else ko "determinism ($n)"; fi
}
twice "a bot run" --frames 3000 --opt bot=1
twice "2 scripted players" --frames 900 --input "$T/play2.input" --opt seed=3
twice "2 bots" --frames 3000 --opt bot=2 --opt botruns=2
exit $fail
