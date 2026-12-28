#!/bin/sh
# Kangaroo Rounds smoke tests: scripted runs through the headless runner (the title with the rival chosen and player 2
# joining, the first lesson, a bout, game over, back to the title, pause, save RAM, 2 players), the bot hook and determinism.
#   smoke_test.sh <headless binary> <tmp dir>
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/kangaroorounds/LICENSE.
H=$1
T=${2:-/tmp}/kangaroorounds-tests
mkdir -p "$T"
fail=0
ok() { echo "  ok   $1"; }
ko() { echo "  FAIL $1"; fail=1; }
check() {   # check <name> <expected regexp> <output>
    if echo "$3" | grep -q "$2"; then ok "$1"; else ko "$1: expected '$2' in: $(echo "$3" | grep 'state:\|strict')"; fi
}
run() { $H --opt music=0 --opt dump=1 "$@" 2>&1; }
strict() { if echo "$2" | grep -q "rs strict"; then ko "$1: strict mode: $(echo "$2" | grep 'rs strict' | head -2)"; else ok "$1: no strict-mode warning"; fi; }
val() { echo "$1" | sed -n "s/.* $2=\([^ ]*\).*/\1/p" | tail -1; }

# screens: st=0 the title, 1 play, 2 the game-over panel (no "get ready")
out=$(run --frames 300 --opt strict=1 --opt music=1)
check "title: nothing happens without input" "state: st=0 .*score=0 .*runs=0 " "$out"
strict "title" "$out"

printf "30 tap A\n" > "$T/start.input"
out=$(run --frames 40 --input "$T/start.input")
check "A on the title starts the run at once" "state: st=1 .*rung=0 .*teach=3 " "$out"
out=$(run --frames 300 --input "$T/start.input" --opt seed=3)
check "the first lesson waits for the hop" "state: st=1 .*pts=0 pts2=0 .*phase=1 act=0 act2=9 .*teach=3 " "$out"

# the lesson, played as the signs say: a hop when the ring stands still, then a boop in the air
printf "30 tap A\n240 tap B\n" > "$T/hop.input"
out=$(run --frames 268 --input "$T/hop.input" --opt seed=3)
check "... B hops, the punch misses, then it waits for the boop" "pts=0 pts2=0 .*act=1 act2=11 .*teach=2 " "$out"
printf "30 tap A\n240 tap B\n300 tap A\n" > "$T/kick.input"
out=$(run --frames 330 --input "$T/kick.input" --opt seed=3)
check "... A kicks: the first points" "score=[23] pts=[23] pts2=0 .*teach=0 " "$out"
printf "30 tap A\n240 tap A\n" > "$T/wrong.input"
out=$(run --frames 300 --input "$T/wrong.input" --opt seed=3)
check "... the wrong button changes nothing" "score=0 pts=0 pts2=0 .*act=0 act2=9 .*teach=3 " "$out"

out=$(run --frames 6000 --input "$T/start.input" --opt seed=3)
check "no more input: the bout is lost, game over" "state: st=2 .*pts=0 pts2=6 .*runs=1 " "$out"
f=$(echo "$out" | sed -n 's/.*run 1 over at frame \([0-9]*\).*/\1/p')
if [ "${f:-0}" -ge 900 ]; then ok "... not before 15 seconds (frame $f)"; else ko "the bout was lost too early (frame $f)"; fi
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
check "...and A on the title starts the next run" "state: st=1 .*score=0 pts=0 pts2=0 .*runs=1 " "$out"

# every button of a pad does one of the two things (a bout in progress, no lesson)
for b in A X R; do
    printf "30 tap A\n140 tap $b\n" > "$T/b.input"
    out=$(run --frames 144 --input "$T/b.input" --opt teach=0)
    check "$b boops" " act=2 " "$out"
done
for b in B Y L LEFT RIGHT UP DOWN; do
    printf "30 tap A\n140 tap $b\n" > "$T/b.input"
    out=$(run --frames 144 --input "$T/b.input" --opt teach=0)
    check "$b hops" " act=1 " "$out"
done

printf "30 tap A\n190 tap SELECT\n" > "$T/pause.input"
a=$(run --frames 220 --input "$T/pause.input" | sed -n 's/.* t=\([0-9]*\) .*paused=\([0-9]\).*/\1 \2/p')
b=$(run --frames 400 --input "$T/pause.input" | sed -n 's/.* t=\([0-9]*\) .*paused=\([0-9]\).*/\1 \2/p')
if [ "$a" = "$b" ] && [ "${a#* }" = "1" ]; then ok "Select pauses (the world is frozen at ${a% *})"; else ko "pause: '$a' vs '$b'"; fi

# the ladder: a rival beaten is remembered; the title offers the next one, Left and Right go down and up again
S="$T/save.$$.srm"
out=$(run --frames 9000 --opt bot=1 --opt botlevel=2 --opt seed=8 --opt botstop=7 --opt botruns=1 --opt ready=1 --sram "$S")
check "the bot beats the first rival, then stands still: game over on the second" "rival 0 (DUSTY) beaten" "$out"
s=$(val "$out" score)
out=$(run --frames 10 --sram "$S")
check "save RAM: the best score ($s) and the ladder persist" "best=$s runs=0 .*pick=1 reached=1 " "$out"
printf "30 tap LEFT\n40 tap LEFT\n" > "$T/pick.input"
out=$(run --frames 60 --sram "$S" --input "$T/pick.input")
check "Left on the title: the first rival again, and no further" "state: st=0 .*pick=0 " "$out"
printf "30 tap LEFT\n40 tap RIGHT\n50 tap RIGHT\n60 tap A\n" > "$T/pick.input"
out=$(run --frames 80 --sram "$S" --input "$T/pick.input")
check "Right: the second one, not the third; A plays it, with the first one's points" "state: st=1 .*score=8 .*rung=1 .*teach=0 " "$out"
out=$(run --frames 12000 --opt bot=1 --opt botlevel=1 --opt rung=8 --opt ready=1 --opt seed=2)
check "the lap of honour: rivals come until one of them wins" "defence [1-9].*" "$out"
check "... and the run ends" "state: st=2 .*rung=8 " "$out"

# a save of the old rules (version 1): the best and the medals are let go, the ladder stays; a damaged one starts afresh
old() {     # old <file> <version> <sum's error>
    python3 - "$1" "$2" "$3" <<'PY'
import struct, sys
d = struct.pack("<4sB3xHHI4HHH", b"KROO", int(sys.argv[2]), 55, 7, 9, 1, 2, 3, 4, 5, 3)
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

# player 2 joins on the title (A on its pad), leaves with B; only P1 starts
printf "20 P2 tap A\n40 P2 tap A\n60 P2 tap LEFT\n" > "$T/p2start.input"
out=$(run --frames 80 --input "$T/p2start.input")
check "player 2 joins on the title and does not start the run (P1 starts)" "state: st=0 players=2 " "$out"
printf "20 P2 tap A\n40 P2 tap B\n" > "$T/leave.input"
out=$(run --frames 60 --input "$T/leave.input")
check "B leaves (2 -> 1 player)" "state: st=0 players=1 " "$out"
printf "20 P4 tap A\n" > "$T/pad4.input"
out=$(run --frames 60 --input "$T/pad4.input")
check "any free pad joins as player 2 (pad 4)" "state: st=0 players=2 " "$out"
printf "20 P2 tap A\n25 P3 tap A\n30 P4 tap A\n" > "$T/full.input"
out=$(run --frames 60 --input "$T/full.input")
check "a third pad finds no place" "state: st=0 players=2 " "$out"

# 2 scripted pads: join on the title, P1 starts, both hop and boop
printf "20 P2 tap A\n60 tap A\n" > "$T/play2.input"
i=160; while [ $i -lt 1400 ]; do
    { echo "$i tap B"; echo "$((i + 14)) tap A"; echo "$((i + 60)) tap A"
      echo "$((i - 10)) P2 tap A"; echo "$((i + 85)) P2 tap Y"; } >> "$T/play2.input"
    i=$((i + 110))
done
out=$(run --frames 400 --input "$T/play2.input" --opt seed=3 --opt strict=1)
check "2 scripted pads join and box" "state: st=[12] players=2 .*hits=[1-9][0-9]* hits2=[1-9]" "$out"
strict "2 scripted players" "$out"
out=$(run --frames 14000 --opt bot=2 --opt botlevel=0 --opt seed=9 --opt ready=1)
check "2 bots box to the end of the match" "state: st=2 players=2 .*runs=1 " "$out"

# the bot: it plays, the same way every time
a=$(run --frames 5000 --opt bot=1 --opt seed=7 --opt strict=1 --opt music=1)
check "the bot plays the ladder" "state: st=[12] .*score=[1-9]" "$a"
strict "the bot's run, with music" "$a"
b=$(run --frames 5000 --opt bot=1 --opt seed=7)
ha=$(val "$a" hash); hb=$(val "$b" hash)
if [ -n "$ha" ] && [ "$ha" = "$hb" ]; then ok "deterministic: the same seed gives the same run ($ha)"; else ko "two runs differ: $ha $hb"; fi
exit $fail
