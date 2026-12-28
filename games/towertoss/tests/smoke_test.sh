#!/bin/sh
# Gibbon Gongs smoke tests: scripted runs through the headless runner (the title, the map, a level won and lost, what comes
# after, pause, save RAM), the pad, the bot hook and determinism.
#   smoke_test.sh <headless binary> <tmp dir>
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/towertoss/LICENSE.
H=$1
T=${2:-/tmp}/towertoss-tests
mkdir -p "$T"
fail=0
ok() { echo "  ok   $1"; }
ko() { echo "  FAIL $1"; fail=1; }
check() {   # check <name> <expected regexp> <output>
    if echo "$3" | grep -q "$2"; then ok "$1"; else ko "$1: expected '$2' in: $(echo "$3" | grep 'state:\|strict')"; fi
}
run() { $H --opt music=0 --opt dump=1 "$@" 2>&1; }
strict() { if echo "$2" | grep -q "rs strict"; then ko "$1: strict mode: $(echo "$2" | grep 'rs strict' | head -2)"; else ok "$1: no strict-mode warning"; fi; }

# screens: st=0 the title, 1 the map, 2 play, 3 the panel; phases: 0 aim, 1 swing, 2 flight, 3 won, 4 lost
out=$(run --frames 300 --opt strict=1 --opt music=1)
check "title: nothing happens without input" "state: st=0 .*runs=0 " "$out"
strict "title" "$out"
printf "30 tap A\n" > "$T/start.input"
out=$(run --frames 200 --input "$T/start.input")
check "A on the title: the first time level 1 at once, and that press throws nothing" "state: st=2 level=1 phase=0 used=0 " "$out"
out=$(run --frames 200 --input "$T/start.input" --opt stars=7)
check "... later the map, on the first level still to be won" "state: st=1 .*total=21 .*pick=7 open=10 " "$out"
printf "30 tap A\n60 tap RIGHT\n70 tap UP\n80 tap A\n" > "$T/map.input"
out=$(run --frames 200 --input "$T/map.input" --opt stars=7)
check "... Right, Up, A: level 3" "state: st=2 level=3 phase=0 " "$out"
printf "30 tap A\n60 tap DOWN\n70 tap DOWN\n80 tap RIGHT\n85 tap RIGHT\n90 tap RIGHT\n95 tap RIGHT\n" > "$T/lock.input"
out=$(run --frames 200 --input "$T/lock.input" --opt stars=7)
check "... the locked ones cannot be reached" "state: st=1 .*pick=9 " "$out"

printf "30 tap A\n60 tap UP\n70 tap UP\n80 tap RIGHT\n" > "$T/aim.input"
out=$(run --frames 100 --input "$T/aim.input")
check "the pad: two touches up, one right: two degrees, a hundredth" " ang=128 pow=61 " "$out"
printf "30 tap A\n60 UP\n100 -\n" > "$T/aim2.input"
a=$(run --frames 120 --input "$T/aim2.input" | sed -n 's/.* ang=\([-0-9]*\) .*/\1/p')
[ "${a:-0}" -ge 200 ] && ok "... held for two thirds of a second: $((a / 4)) degrees, it gets faster" || ko "a held Up only turned to $a"
printf "30 tap A\n60 tap A\n90 tap A\n" > "$T/throw.input"
out=$(run --frames 95 --input "$T/throw.input")
check "A throws, A again in flight: the coconut dives" "phase=2 used=1 .*tapped=1 " "$out"

# a level lost: three throws straight up; then again, or the map
printf "30 tap A\n40 UP\n100 -\n110 LEFT\n150 -\n160 tap A\n600 tap A\n1000 tap A\n" > "$T/lose.input"
out=$(run --frames 2400 --input "$T/lose.input" --opt strict=1)
check "every fruit thrown at nothing: lost, no star" "state: st=3 level=1 phase=4 used=3 .*total=0 .*runs=1 " "$out"
strict "a level lost" "$out"
f=$(echo "$out" | sed -n 's/.*run 1 over at frame \([0-9]*\).*/\1/p'); f=${f:-1500}
sed "\$a$((f + 60)) tap A" "$T/lose.input" > "$T/again.input"
check "... A: the same level again" "state: st=2 level=1 phase=0 used=0 " "$(run --frames $((f + 100)) --input "$T/again.input")"
sed "\$a$((f + 60)) tap B" "$T/lose.input" > "$T/tomap.input"
check "... B: the map" "state: st=1 .*pick=0 " "$(run --frames $((f + 100)) --input "$T/tomap.input")"

# won: the bot, the stars are kept, on to the next one
rm -f "$T/save.srm"
B="--opt bot=1 --opt ready=1 --opt botlevel=2 --opt seed=2"
out=$(run --frames 3000 $B --sram "$T/save.srm" --opt strict=1 --opt music=1)
check "the bot wins level 1" "state: st=3 level=1 phase=3 .*rung=1 gongs=1 stars=[123] .*runs=1 " "$out"
strict "a level won" "$out"
s=$(echo "$out" | sed -n 's/.* total=\([0-9]*\) .*/\1/p')
out=$(run --frames 10 --sram "$T/save.srm")
check "save RAM: the stars ($s) persist" "total=$s best=$s runs=0" "$out"
u=$(od -An -tu2 -j8 -N2 "$T/save.srm" | tr -d ' ')
[ "$u" = "$s" ] && ok "... where the app's shelf reads them" || ko "the shelf reads $u, not $s"
out=$(run --frames 24000 $B --opt botruns=6 --opt strict=1 --opt music=1)
t=$(echo "$out" | sed -n 's/.*state: .* total=\([0-9]*\) .*/\1/p')
if [ "${t:-0}" -ge 12 ]; then ok "six levels by the bot: $t stars, the first medal (12)"; else ko "the bot only got $t stars: $(echo "$out" | grep state)"; fi
strict "six levels" "$out"
out=$(run --frames 9000 --opt bot=1 --opt ready=1 --opt level=25 --opt botruns=4 --opt strict=1)
check "the big buildings: no body, contact or tile lost" " lost=0 " "$out"
strict "the big buildings" "$out"
bad=""
for l in $(seq 1 36); do                    # every level, every place: thrown at, nothing lost, no warning
    out=$(run --frames 420 --opt bot=1 --opt ready=1 --opt level=$l --opt strict=1)
    if echo "$out" | grep -q "rs strict\]" || ! echo "$out" | grep -q " lost=0 "; then bad="$bad $l"; fi
done
[ -z "$bad" ] && ok "all 36 levels, six places: nothing lost, no strict-mode warning" || ko "levels$bad: a strict-mode warning or something lost"

printf "30 tap A\n60 tap A\n70 tap SELECT\n" > "$T/pause.input"
a=$(run --frames 100 --input "$T/pause.input" | sed -n 's/.* t=\([0-9]*\) .*paused=\([0-9]\).*/\1 \2/p')
b=$(run --frames 300 --input "$T/pause.input" | sed -n 's/.* t=\([0-9]*\) .*paused=\([0-9]\).*/\1 \2/p')
if [ "$a" = "$b" ] && [ "${a#* }" = "1" ]; then ok "Select pauses (the fruit hangs in the air, frame ${a% *})"; else ko "pause: '$a' vs '$b'"; fi

printf "30 tap A\n60 tap UP\n70 tap A\n100 tap L\n" > "$T/restart.input"
check "L in flight: the level again, nothing thrown, the aim kept" "state: st=2 level=1 phase=0 used=0 .* ang=124 " "$(run --frames 160 --input "$T/restart.input")"
printf "30 tap A\n60 tap A\n70 tap SELECT\n80 tap LEFT\n90 tap A\n" > "$T/pause2.input"
check "the pause: Left, A: again" "state: st=2 level=1 phase=0 used=0 .*paused=0 " "$(run --frames 160 --input "$T/pause2.input")"
printf "30 tap A\n60 tap A\n70 tap SELECT\n80 tap LEFT\n85 tap LEFT\n90 tap A\n" > "$T/pause3.input"
check "... Left twice, A: the map" "state: st=1 .*paused=0 " "$(run --frames 160 --input "$T/pause3.input")"
printf "30 tap A\n60 tap A\n70 tap SELECT\n90 tap A\n" > "$T/pause4.input"
check "... A alone: on with it, and that press uses no trick" "state: st=2 level=1 phase=2 used=1 .*tapped=0 .*paused=0 " "$(run --frames 110 --input "$T/pause4.input")"

# determinism: the same inputs, the same run (state hash and picture), twice
twice() {   # twice <name> <runner arguments>
    n=$1; shift
    for k in 1 2; do run "$@" --png "$T/det$k.png" | grep "state:" > "$T/det$k.txt"; done
    if [ -s "$T/det1.txt" ] && cmp -s "$T/det1.txt" "$T/det2.txt" && cmp -s "$T/det1.png" "$T/det2.png"
    then ok "determinism: $n twice, same state and picture"; else ko "determinism ($n)"; fi
}
twice "three levels by the bot" --frames 3000 --opt bot=1 --opt level=20 --opt ready=1 --opt botruns=3
twice "a level lost" --frames 1500 --input "$T/lose.input"
exit $fail
