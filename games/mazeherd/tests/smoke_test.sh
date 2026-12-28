#!/bin/sh
# Bunny Bedlam smoke tests: scripted runs through the headless runner (the title, the players, the first steps, building, the
# end of a night, pause, save RAM), the bot hook and determinism.
#   smoke_test.sh <headless binary> <tmp dir>
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/mazeherd/LICENSE.
H=$1
T=${2:-/tmp}/mazeherd-tests
mkdir -p "$T"
fail=0
ok() { echo "  ok   $1"; }
ko() { echo "  FAIL $1"; fail=1; }
check() {   # check <name> <expected regexp> <output>
    if echo "$3" | grep -q "$2"; then ok "$1"; else ko "$1: expected '$2' in: $(echo "$3" | grep 'state:\|strict')"; fi
}
strict() { if echo "$2" | grep -q "rs strict"; then ko "$1: strict mode: $(echo "$2" | grep 'rs strict' | head -3)"; else ok "$1: no strict-mode warning"; fi; }
run() { $H --opt music=0 --opt dump=1 "$@" 2>&1; }

out=$(run --frames 900 --opt strict=1)
check "title: nothing happens without input" "state: st=0 night=1 players=1 phase=0 t=0 .*score=0 .*runs=0 " "$out"
strict "title" "$out"

echo "20 tap A" > "$T/start.input"
out=$(run --frames 400 --input "$T/start.input")
check "A on the title begins the night at once; the player's bunny waits" "state: st=1 night=1 players=1 phase=0 .*x=296 y=472 .*awake=4 .*moved=0 " "$out"
printf "20 tap A\n60 UP\n100 -\n" > "$T/walk.input"
out=$(run --frames 110 --input "$T/walk.input")
check "up: it runs, and picks the first star up" "state: .* y=4[012][0-9] stars=1 picked=1 " "$out"
printf "20 tap A\n60 UP\n100 -\n110 tap A\n" > "$T/build.input"
out=$(run --frames 120 --input "$T/build.input")
check "A builds a pillow for it; beside a gap: the hint for the button stays" "state: .* stars=0 picked=1 blocks=1 .*built=0 " "$out"
printf "20 tap A\n60 UP\n88 UP+A\n94 UP\n100 -\n" > "$T/build.input"
out=$(run --frames 120 --input "$T/build.input")
check "A shuts the doorway it runs through: the hint has done its work" "state: .* stars=0 picked=1 blocks=1 .*built=1 " "$out"
printf "20 tap A\n60 tap A\n" > "$T/poor.input"
out=$(run --frames 70 --input "$T/poor.input")
check "but not for nothing" "state: .* stars=0 picked=0 blocks=0 .*built=0 " "$out"
printf "20 tap A\n60 UP\n100 -\n140 tap SELECT\n" > "$T/pause.input"
a=$(run --frames 160 --input "$T/pause.input" | sed -n 's/.*paused=\([0-9]\) hash=\(.*\)/\1 \2/p')
b=$(run --frames 400 --input "$T/pause.input" | sed -n 's/.*paused=\([0-9]\) hash=\(.*\)/\1 \2/p')
if [ "$a" = "$b" ] && [ "${a% *}" = "1" ]; then ok "Select pauses (the bears too)"; else ko "pause: '$a' vs '$b'"; fi

# the players: pad 2 joins, turns into the bear, and the bear is his
printf "20 P2 A\n24 P2 -\n60 tap A\n" > "$T/two.input"
out=$(run --frames 200 --input "$T/two.input" --opt strict=1)
check "a second pad joins" "state: st=1 night=1 players=2 .*bear=0 " "$out"
strict "two views" "$out"
printf "20 P2 A\n24 P2 -\n40 P2 RIGHT\n44 P2 -\n60 tap A\n" > "$T/bear.input"
out=$(run --frames 200 --input "$T/bear.input")
check "... and is the bear, if he likes" "state: st=1 night=1 players=2 .*awake=3 .*bear=2 " "$out"
out=$(run --frames 9000 --opt players=4 --opt bot=2 --opt ready=1 --opt night=4 --opt seed=2 --opt strict=1)
check "four players" "state: st=1 night=4 players=4 " "$out"
strict "four views" "$out"

# one hug ends a single player's night: the panel, and back on the title the same night
out=$(run --frames 2430 --opt bot=1 --opt botlevel=0 --opt seed=1 --opt ready=1 --opt strict=1)
check "one hug and the night is over" "night 1 over at frame .*: hugged after .*caught 1" "$out"
check "... though three friends are up" "state: st=2 night=1 .*awake=3 .*runs=1 " "$out"
strict "the hug" "$out"

# a whole night, to its end; then back to the title, the next night open, the best score in the save RAM
rm -f "${T:?}/save.srm"
N="--opt bot=1 --opt botlevel=2 --opt seed=3 --opt ready=1 --opt strict=1"
out=$(run --frames 18400 $N --sram "$T/save.srm")
check "the good bot lasts until dawn" "night 1 over at frame .*: dawn after 180 s" "$out"
strict "a whole night" "$out"
over=$(echo "$out" | sed -n 's/.*over at frame \([0-9]*\).*/\1/p')
s=$(echo "$out" | sed -n 's/.*state: .* score=\([0-9]*\) .*/\1/p')
if [ "${s:-0}" -ge 200 ]; then ok "it has $s points (>= 200)"; else ko "it has only $s points"; fi
out=$(run --frames 10 --sram "$T/save.srm")
check "save RAM: the best score ($s) and the second night are kept" "state: st=0 night=2 .*score=0 best=$s open=2 " "$out"
echo "$((over + 60)) tap A" > "$T/back.input"
out=$(run --frames $((over + 65)) $N --input "$T/back.input")
check "after the results one press goes back to the title (the only menu), on to night 2" "state: st=0 night=2 .*runs=1 " "$out"

# a save of version 1 (a hug was not the end): its best goes, its open nights stay
python3 - "$T/old.srm" <<'PY'
import struct, sys
b = b"BUNB" + bytes([1, 4, 0, 0]) + struct.pack("<HHI4H", 777, 3, 9, 1, 1, 1, 1)
s = 0x5153
for c in b:
    s = (s * 31 + c) & 0xffff
open(sys.argv[1], "wb").write((b + struct.pack("<H", s)).ljust(32768, b"\0"))
PY
check "a save of the old rules: no best, four nights open, the first one first" "state: st=0 night=1 .* best=0 open=4 " "$(run --frames 10 --sram "$T/old.srm")"

# determinism: the same inputs, the same run (state hash and picture), twice
for k in 1 2; do
    run --frames 330 --input "$T/build.input" --png "$T/det$k.png" | grep "state:" > "$T/det$k.txt"
    run --frames 5000 --opt bot=1 --opt seed=5 --png "$T/bot$k.png" | grep "state:" > "$T/bot$k.txt"
done
if cmp -s "$T/det1.txt" "$T/det2.txt" && cmp -s "$T/det1.png" "$T/det2.png"; then ok "determinism: a scripted run twice, same state and picture"
else ko "determinism (script)"; fi
if cmp -s "$T/bot1.txt" "$T/bot2.txt" && cmp -s "$T/bot1.png" "$T/bot2.png"; then ok "determinism: a bot run twice, same state and picture"
else ko "determinism (bot)"; fi
exit $fail
