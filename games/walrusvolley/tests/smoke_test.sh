#!/bin/sh
# Walrus Volley smoke tests: scripted runs through the headless runner (the title with the rival chosen and players
# joining, a match, game over, back to the title, pause, save RAM, 1-4 players), the bot hook and determinism.
#   smoke_test.sh <headless binary> <tmp dir>
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/walrusvolley/LICENSE.
H=$1
T=${2:-/tmp}/walrusvolley-tests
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
check "A on the title starts the run at once" "state: st=1 .*rung=0 " "$out"
out=$(run --frames 330 --input "$T/start.input" --opt seed=3)
check "nobody touches the pad: the first ball goes over the net" " rally=[1-9]" "$out"
out=$(run --frames 6000 --input "$T/start.input" --opt seed=3)
check "no more input: the match is lost, game over" "state: st=2 .*right=3 .*runs=1 " "$out"
f=$(echo "$out" | sed -n 's/.*run 1 over at frame \([0-9]*\).*/\1/p')
if [ "${f:-0}" -ge 900 ]; then ok "... not before 15 seconds (frame $f)"; else ko "the match was lost too early (frame $f)"; fi
[ -n "$f" ] || f=5000

for b in A SELECT; do
    printf "30 tap A\n$((f + 50)) tap $b\n" > "$T/retry.input"
    out=$(run --frames $((f + 70)) --input "$T/retry.input" --opt seed=3)
    check "game over: $b goes back to the title (the only menu)" "state: st=0 .*runs=1 " "$out"
done
printf "30 tap A\n$((f + 10)) tap A\n" > "$T/early.input"
out=$(run --frames $((f + 70)) --input "$T/early.input" --opt seed=3)
check "... not a press before the panel's lock" "state: st=2 " "$out"
printf "30 tap A\n$((f + 50)) tap A\n$((f + 80)) tap A\n" > "$T/again.input"
out=$(run --frames $((f + 100)) --input "$T/again.input" --opt seed=3)
check "...and A on the title starts the next run" "state: st=1 .*left=0 right=0 .*runs=1 " "$out"

printf "30 tap A\n60 LEFT\n100 -\n" > "$T/left.input"
out=$(run --frames 130 --input "$T/left.input")
check "Left runs to the pillar and no further" " x=49 y=208 " "$out"
printf "30 tap A\n60 RIGHT\n140 -\n" > "$T/right.input"
out=$(run --frames 150 --input "$T/right.input")
check "Right runs to the net and no further" " x=141 y=208 " "$out"
printf "30 tap A\n60 A\n90 -\n" > "$T/jump.input"
a=$(run --frames 88 --input "$T/jump.input" | sed -n 's/.* x=[0-9]* y=\([0-9]*\) .*/\1/p')
printf "30 tap A\n60 A\n63 -\n" > "$T/hop.input"
b=$(run --frames 88 --input "$T/hop.input" | sed -n 's/.* x=[0-9]* y=\([0-9]*\) .*/\1/p')
if [ "${a:-999}" -lt 155 ] && [ "${b:-0}" -gt 175 ]; then ok "A held jumps high ($a), a tap hops ($b)"; else ko "jumps: held $a, tap $b"; fi

printf "30 tap A\n90 tap SELECT\n" > "$T/pause.input"
a=$(run --frames 120 --input "$T/pause.input" | sed -n 's/.* t=\([0-9]*\) .*paused=\([0-9]\).*/\1 \2/p')
b=$(run --frames 300 --input "$T/pause.input" | sed -n 's/.* t=\([0-9]*\) .*paused=\([0-9]\).*/\1 \2/p')
if [ "$a" = "$b" ] && [ "${a#* }" = "1" ]; then ok "Select pauses (the world is frozen at ${a% *})"; else ko "pause: '$a' vs '$b'"; fi

# the ladder: a rival beaten is remembered; the title offers the next one, Left and Right go down and up again
rm -f "$T/save.srm"
out=$(run --frames 18000 --opt bot=1 --opt botlevel=2 --opt seed=8 --opt botstop=60 --opt botruns=1 --sram "$T/save.srm")
check "the bot beats the first rival, then stands still: game over on the second" "rival 0 (PIP) beaten" "$out"
s=$(echo "$out" | sed -n 's/.* score=\([0-9]*\) .*/\1/p')
out=$(run --frames 10 --sram "$T/save.srm")
check "save RAM: the best score ($s) and the ladder persist" "best=$s runs=0 .*pick=1 reached=1 " "$out"
printf "30 tap LEFT\n40 tap LEFT\n" > "$T/pick.input"
out=$(run --frames 60 --sram "$T/save.srm" --input "$T/pick.input")
check "Left on the title: the first rival again, and no further" "state: st=0 .*pick=0 " "$out"
printf "30 tap LEFT\n40 tap RIGHT\n50 tap RIGHT\n60 tap A\n" > "$T/pick.input"
out=$(run --frames 80 --sram "$T/save.srm" --input "$T/pick.input")
check "Right: the second one, not the third; A plays it, with the first one's points" "state: st=1 .*score=30 .*rung=1 " "$out"
out=$(run --frames 6000 --opt bot=1 --opt botlevel=0 --opt rung=8 --opt ready=1 --opt seed=2)
check "the endless rally: returns count, a miss ends it" "state: st=2 .*score=24[1-9] .*rung=8 " "$out"

# a save of the old rules (version 1): the best and the medals are let go, the ladder stays; a damaged one starts afresh
old() {     # old <file> <version> <sum's error>
    python3 - "$1" "$2" "$3" <<'PY'
import struct, sys
d = struct.pack("<4sB3xHHI4HHH", b"WALV", int(sys.argv[2]), 55, 7, 9, 1, 2, 3, 4, 5, 3)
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
printf "20 P4 tap A\n" > "$T/pad4.input"
out=$(run --frames 60 --input "$T/pad4.input")
check "any free pad joins as the next player (pad 4 -> P2)" "state: st=0 players=2 " "$out"

# 4 scripted pads: join on the title, P1 starts, everyone runs and jumps
printf "20 P2 tap A\n25 P3 tap A\n30 P4 tap A\n60 tap A\n" > "$T/play4.input"
i=80; while [ $i -lt 1400 ]; do
    { echo "$i LEFT"; echo "$((i + 20)) A"; echo "$((i + 60)) RIGHT"; echo "$((i + 90)) -"
      echo "$((i + 5)) P2 RIGHT"; echo "$((i + 25)) P2 A"; echo "$((i + 65)) P2 LEFT"; echo "$((i + 95)) P2 -"
      echo "$((i + 9)) P3 A"; echo "$((i + 69)) P3 LEFT"; echo "$((i + 80)) P3 -"
      echo "$((i + 13)) P4 B"; echo "$((i + 73)) P4 LEFT"; echo "$((i + 84)) P4 -"; } >> "$T/play4.input"
    i=$((i + 110))
done
out=$(run --frames 1400 --input "$T/play4.input" --opt seed=3 --opt strict=1)
check "4 scripted pads join and play" "state: st=1 players=4 .*long=[1-9]" "$out"
strict "4 scripted players" "$out"
for n in 2 3 4; do
    out=$(run --frames 14000 --opt bot=$n --opt botlevel=0 --opt seed=9 --opt ready=1)
    check "$n bots play a match to three" "state: st=2 players=$n .*\(left=3\|right=3\) .*runs=1 " "$out"
done

# the whole ladder with every name shown, then a finger's buttons: the video memory stays under the guideline
out=$(run --frames 30000 --opt bot=1 --opt botlevel=2 --opt seed=4 --opt rung=5 --opt botruns=6 --opt strict=1)
strict "up to the King and back to the title" "$out"
printf "30 tap-at 50%% 12%%\n" > "$T/finger.input"
out=$(run --frames 400 --input "$T/finger.input" --opt touch=1 --opt rung=7 --opt strict=1)
strict "the touch buttons after the title" "$out"

# the bot: it plays, the same way every time
a=$(run --frames 5000 --opt bot=1 --opt seed=7 --opt strict=1 --opt music=1)
check "the bot plays the ladder" "state: st=1 .*score=[1-9]" "$a"
strict "the bot's run, with music" "$a"
b=$(run --frames 5000 --opt bot=1 --opt seed=7)
ha=$(echo "$a" | sed -n 's/.*hash=\([0-9a-f]*\).*/\1/p'); hb=$(echo "$b" | sed -n 's/.*hash=\([0-9a-f]*\).*/\1/p')
if [ -n "$ha" ] && [ "$ha" = "$hb" ]; then ok "deterministic: the same seed gives the same run ($ha)"; else ko "two runs differ: $ha $hb"; fi
exit $fail
