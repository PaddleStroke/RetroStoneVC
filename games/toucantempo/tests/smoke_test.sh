#!/bin/sh
# Toucan Tempo smoke tests: scripted runs through the headless runner (the title with players joining, play, game over,
# retry, pause, save RAM, 1-4 players), the bot hook and determinism.
#   smoke_test.sh <headless binary> <tmp dir>
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/toucantempo/LICENSE.
H=$1
T=${2:-/tmp}/toucantempo-tests
mkdir -p "$T"
fail=0
ok() { echo "  ok   $1"; }
ko() { echo "  FAIL $1"; fail=1; }
check() {   # check <name> <expected regexp> <output>
    if echo "$3" | grep -q "$2"; then ok "$1"; else ko "$1: expected '$2' in: $(echo "$3" | grep 'state:\|strict')"; fi
}
run() { $H --opt music=0 --opt dump=1 "$@" 2>&1; }
strict() { if echo "$2" | grep -q "rs strict"; then ko "$1: strict mode: $(echo "$2" | grep 'rs strict' | head -2)"; else ok "$1: no strict-mode warning"; fi; }

# screens: st=0 the title, 1 play, 2 the concert over, 3 the game-over panel (no "get ready")
out=$(run --frames 300 --opt strict=1 --opt music=1)
check "title: nothing happens without input" "state: st=0 .*score=0 .*runs=0 " "$out"
strict "title" "$out"

printf "30 tap A\n" > "$T/start.input"
out=$(run --frames 40 --input "$T/start.input")
check "A on the title starts the run at once" "state: st=1 " "$out"
printf "30 tap LEFT\n" > "$T/left.input"
out=$(run --frames 40 --input "$T/left.input")
check "Left starts it too (an extra start input)" "state: st=1 " "$out"
out=$(run --frames 2600 --input "$T/start.input" --opt seed=3)
check "no more input: the first broken phrase, game over" "state: st=3 .*score=0 .*runs=1 .*in=0 round=2 " "$out"
f=$(echo "$out" | sed -n 's/.*run 1 over at frame \([0-9]*\).*/\1/p')
if [ "${f:-0}" -ge 1200 ]; then ok "... not before 20 seconds (frame $f)"; else ko "the concert ended too early (frame $f)"; fi

for b in A SELECT; do
    printf "30 tap A\n2600 tap $b\n" > "$T/retry.input"
    out=$(run --frames 2610 --input "$T/retry.input" --opt seed=3)
    check "game over: $b goes back to the title (the only menu)" "state: st=0 .*runs=1 " "$out"
done
printf "30 tap A\n2600 tap A\n2620 tap A\n" > "$T/again.input"
out=$(run --frames 2660 --input "$T/again.input" --opt seed=3)
check "...and A on the title starts the next run" "state: st=1 .*runs=1 .*in=1 " "$out"

# play: the first phrase, three left notes, answered with the D-pad and L; the right buttons for the second one
printf "30 tap A\n402 tap LEFT\n438 tap UP\n474 tap L\n834 tap A\n870 tap X\n906 tap R\n" > "$T/phrase.input"
out=$(run --frames 956 --input "$T/phrase.input" --opt seed=3)
check "a pad script plays two phrases: the band is two" "score=1[0-9] .*band=2 .*misses=0 " "$out"
printf "30 tap A\n402 tap A\n438 tap A\n474 tap A\n" > "$T/wrong.input"
out=$(run --frames 512 --input "$T/wrong.input" --opt seed=3)
check "the wrong log does not count" "score=0 .*band=0 .*misses=3 " "$out"

printf "30 tap A\n90 tap SELECT\n" > "$T/pause.input"
a=$(run --frames 120 --input "$T/pause.input" | sed -n 's/.* now=\([0-9]*\) .*paused=\([0-9]\).*/\1 \2/p')
b=$(run --frames 300 --input "$T/pause.input" | sed -n 's/.* now=\([0-9]*\) .*paused=\([0-9]\).*/\1 \2/p')
if [ "$a" = "$b" ] && [ "${a#* }" = "1" ]; then ok "Select pauses (the song stands still at ${a% *})"; else ko "pause: '$a' vs '$b'"; fi

# on again after the count: four beats, in which the picture runs up to where it stopped; the song has not moved
printf "30 tap A\n90 tap SELECT\n130 tap SELECT\n" > "$T/again2.input"
c=$(run --frames 240 --input "$T/again2.input" | sed -n 's/.* now=\([0-9]*\) .*/\1/p')
d=$(run --frames 290 --input "$T/again2.input" | sed -n 's/.* now=\([0-9]*\) .*/\1/p')
if [ "$c" = "${a% *}" ] && [ "${d:-0}" -gt "$c" ]; then ok "... and goes on after a count of four beats"; else ko "the count: '$a', '$c' then '$d'"; fi

# a new battery save for each run of this test
sram="$T/save-$$.srm"
out=$(run --frames 9000 --opt bot=1 --opt seed=8 --opt botstop=20 --opt botruns=1 --sram "$sram")
s=$(echo "$out" | sed -n 's/.* score=\([0-9]*\) .*/\1/p')
out=$(run --frames 10 --sram "$sram")
check "save RAM: the best score ($s) persists" "best=$s runs=0" "$out"
# a save of the version before (a concert of three broken phrases): the best and the medals go, the learned delays stay
python3 - "$T/old-$$.srm" <<'PY'
import struct, sys
b = struct.pack("<4sBB2xHHI4H2h", b"TOUC", 1, 3, 321, 45, 7, 1, 2, 3, 4, 150 * 16, 200 * 16)
s = 0x5153
for c in b: s = (s * 31 + c) & 0xffff
open(sys.argv[1], "wb").write(b + struct.pack("<H", s))
PY
printf "30 tap A\n" > "$T/old.input"
out=$(run --frames 2600 --input "$T/old.input" --opt seed=3 --sram "$T/old-$$.srm")
check "a save of the old rules: the learned delay (150 ms) stays, the best goes, the runs count on" "score=0 .*best=0 runs=1 .*lag=150 " "$out"
v=$(python3 -c "import struct, sys; print(struct.unpack('<4sBB2xHHI4H2hH', open(sys.argv[1], 'rb').read()[:30])[1:-1])" "$T/old-$$.srm")
if [ "$v" = "(2, 3, 0, 0, 8, 0, 0, 0, 0, 2400, 3200)" ]; then ok "... and it is written back as version 2, without the old medals"; else ko "the migrated save: $v"; fi
# the calibration is kept too: a first run on the pad, 150 ms late, until the concert ends
{ echo "30 tap A"; for k in 411 447 483 843 879 915 1275 1311 1347; do
      [ $k -ge 800 ] && [ $k -lt 1000 ] && b=A || b=LEFT
      [ $k = 1347 ] && b=A
      echo "$k tap $b"; done; } > "$T/late.input"
sram="$T/lag-$$.srm"
out=$(run --frames 3400 --input "$T/late.input" --opt seed=3 --sram "$sram")
l=$(echo "$out" | sed -n 's/.*state: st=3 .* lag=\([-0-9]*\) .*/\1/p')
out=$(run --frames 10 --sram "$sram")
if [ "${l:-0}" -gt 80 ]; then check "a pad 150 ms late: the delay is learned and kept ($l ms)" " lag=$l " "$out"; else ko "the delay was not learned: '$l'"; fi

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

# 4 scripted pads: join on the title, P1 starts, everyone drums away
printf "20 P2 tap A\n25 P3 tap A\n30 P4 tap A\n60 tap A\n" > "$T/play4.input"
i=80; while [ $i -lt 1400 ]; do
    { echo "$i tap LEFT"; echo "$((i + 5)) P2 tap RIGHT"; echo "$((i + 9)) P3 tap A"; echo "$((i + 13)) P4 tap B"
      echo "$((i + 18)) tap A"; echo "$((i + 23)) P2 tap Y"; echo "$((i + 27)) P3 tap L"; echo "$((i + 31)) P4 tap DOWN"; } >> "$T/play4.input"
    i=$((i + 36))
done
out=$(run --frames 1400 --input "$T/play4.input" --opt seed=3 --opt strict=1)
check "4 scripted pads join and drum" "state: st=[123] players=4 " "$out"
strict "4 scripted players" "$out"
out=$(run --frames 2500 --opt bot=2 --opt seed=6 --opt players=2)
check "2 players: both toucans score" "players=2 score=[1-9][0-9]* score2=[1-9][0-9]* " "$out"
out=$(run --frames 5000 --opt bot=4 --opt seed=6 --opt strict=1 --opt music=1)
check "4 players (4 bots): all four score" "players=4 .*scores=[1-9][0-9]*,[1-9][0-9]*,[1-9][0-9]*,[1-9][0-9]*$" "$out"
strict "4 bots" "$out"

# the bot hook (bot.c): it must reach the first medal with the default settings
out=$(run --frames 24000 --opt bot=1 --opt botruns=1 --opt strict=1 --opt music=1)
s=$(echo "$out" | sed -n 's/.*state: .* score=\([0-9]*\) .*/\1/p')
if [ "${s:-0}" -ge 90 ]; then ok "the bot reaches $s (>= 90, bronze)"; else ko "the bot only reached $s: $(echo "$out" | grep state)"; fi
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
