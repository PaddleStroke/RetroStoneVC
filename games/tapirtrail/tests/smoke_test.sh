#!/bin/sh
# Tapir Trail smoke tests: scripted runs through the headless runner: title, map, level, pause, a fall, the way opened on the map,
# save RAM, the bot through every level to its end with every calf and no fall, the boss, determinism.
#   smoke_test.sh <headless binary> <tmp dir> [quick]
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/tapirtrail/LICENSE.
H=$1
T=${2:-/tmp}/tapirtrail-tests
Q=$3
mkdir -p "$T"
fail=0
ok() { echo "  ok   $1"; }
ko() { echo "  FAIL $1"; fail=1; }
check() {   # check <name> <expected regexp> <output>
    if echo "$3" | grep -q "$2"; then ok "$1"; else ko "$1: expected '$2' in: $(echo "$3" | grep 'state:\|strict\|done at')"; fi
}
run() { $H --opt music=0 --opt dump=1 "$@" 2>&1; }

# screens: st=0 the title, 1 the map, 2 a level, 3 its end
out=$(run --frames 700 --opt strict=1)
check "title: the tapir runs by itself, nothing begins" "state: st=0 .* x=[1-9][0-9][0-9]" "$out"
if echo "$out" | grep -q "levels/"; then ko "the title's land: $(echo "$out" | grep 'levels/' | head -1)"; else ok "the title's land is read whole"; fi
if echo "$out" | grep -q "rs strict"; then ko "strict mode: $(echo "$out" | grep 'rs strict' | head -3)"; else ok "no strict-mode warning on the title"; fi
printf "30 tap A\n" > "$T/a.input"
check "A: the map, at level 1" "state: st=1 level=1 .*done=000000" "$(run --frames 80 --input "$T/a.input")"
printf "30 tap A\n90 tap A\n" > "$T/aa.input"
check "A again: level 1" "state: st=2 level=1 .*petals=3 " "$(run --frames 140 --input "$T/aa.input")"
printf "30 tap RIGHT\n90 tap A\n" > "$T/ra.input"
check "level 2 is closed before level 1 is done" "state: st=2 level=1 " "$(run --frames 140 --opt map=1 --input "$T/ra.input")"
printf "30 tap RIGHT\n90 tap RIGHT\n150 tap LEFT\n210 tap A\n" > "$T/walk.input"
check "every level open (unlock=1): Right, Right, Left, A: level 2" "state: st=2 level=2 " "$(run --frames 260 --opt map=1 --opt unlock=1 --input "$T/walk.input")"

# a level: running right without a jump ends at the first step, unhurt; a pit is a fall, then the start again
printf "0 RIGHT\n" > "$T/right.input"
check "holding Right from the start of level 1: nothing hurts there" "state: st=2 level=1 .*petals=3 .*deaths=0 " "$(run --frames 600 --opt ready=1 --input "$T/right.input")"
printf "0 RIGHT\n60 A+RIGHT\n66 RIGHT\n120 A+RIGHT\n126 RIGHT\n180 A+RIGHT\n186 RIGHT\n240 A+RIGHT\n246 RIGHT\n" > "$T/pit.input"
check "level 5, small hops to the first gap: a fall, and on again" "state: st=2 level=5 .*deaths=[1-9]" "$(run --frames 900 --opt level=5 --opt ready=1 --input "$T/pit.input")"

# pause: the world holds still; paused, B is the map, A goes on without a jump
printf "60 tap START\n" > "$T/pause.input"
a=$(run --frames 100 --opt bot=1 --opt ready=1 --input "$T/pause.input" | sed -n 's/.*x=\([0-9]*\) y=\([0-9]*\) t=\([0-9]*\) .*paused=\([0-9]\).*/\1 \2 \3 \4/p')
b=$(run --frames 300 --opt bot=1 --opt ready=1 --input "$T/pause.input" | sed -n 's/.*x=\([0-9]*\) y=\([0-9]*\) t=\([0-9]*\) .*paused=\([0-9]\).*/\1 \2 \3 \4/p')
if [ -n "$a" ] && [ "$a" = "$b" ] && [ "${a##* }" = 1 ]; then ok "Start pauses: everything holds still ($a)"; else ko "pause: '$a' / '$b'"; fi
printf "60 tap SELECT\n90 tap B\n" > "$T/quit.input"
check "paused, B: back to the map" "state: st=1 .*paused=0 " "$(run --frames 140 --opt ready=1 --input "$T/quit.input")"
printf "60 tap START\n90 A\n" > "$T/on.input"
y=$(run --frames 50 --opt ready=1 | sed -n 's/.* y=\([0-9]*\) .*/\1/p')
check "paused, A held: on, and no jump from that press" "state: st=2 .*y=$y .*paused=0 " "$(run --frames 110 --opt ready=1 --input "$T/on.input")"

# save RAM: a level done stays done, the next one is open; a battery of nonsense is a new game
head -c 512 /dev/zero > "$T/save.srm"
out=$(run --frames 5200 --opt bot=1 --opt botruns=1 --opt ready=1 --sram "$T/save.srm")
check "the bot finishes level 1 with every calf and no fall" "level 1 done at frame .* calves 7, 0 falls" "$out"
out=$(run --frames 200 --opt map=1 --sram "$T/save.srm")
check "save RAM: level 1 done" "state: st=1 .*done=100000" "$out"
printf "150 tap RIGHT\n230 tap A\n" > "$T/two.input"
check "... and level 2 open" "state: st=2 level=2 " "$(run --frames 300 --opt map=1 --sram "$T/save.srm" --input "$T/two.input")"
head -c 512 /dev/zero > "$T/way.srm"
out=$(run --frames 2300 --opt bot=1 --opt ready=1 --sram "$T/way.srm")
printf "60 tap A\n" > "$T/go.input"
at=$(run --frames 100 --opt ready=1 --opt check=2 | sed -n 's/.* x=\([0-9]*\) .*/\1/p')
out=$(run --frames 160 --opt map=1 --sram "$T/way.srm" --input "$T/go.input")
check "closed in the middle of a level: on again from its last sapling (x=$at), the clock too" "state: st=2 level=1 x=$at .* t=[12][0-9][0-9][0-9] " "$out"
check "... never by way of another level" "state: st=2 level=5 x=[0-9][0-9] " "$(run --frames 60 --opt ready=1 --opt level=5 --sram "$T/way.srm")"
out=$(run --frames 5200 --opt bot=1 --opt botruns=1 --opt ready=1 --sram "$T/way.srm")
check "... and once the level is done, from its start again" "state: st=2 level=1 x=[0-9][0-9] " "$(run --frames 60 --opt ready=1 --opt level=1 --sram "$T/way.srm")"
head -c 512 /dev/urandom > "$T/bad.srm"
check "a save of nonsense: a new game" "state: st=1 level=1 .*done=000000" "$(run --frames 60 --opt map=1 --sram "$T/bad.srm")"

# a save of version 1 (six levels; made by that program: all done but the calves of the boss): nothing is lost
old() { printf "$1" > "$T/old.srm"; head -c 440 /dev/zero >> "$T/old.srm"; }
old '\124\101\120\122\001\000\000\000\113\000\005\001\164\015\000\000\340\012\000\000\157\011\000\000\234\012\000\000\220\013\000\000\262\005\000\000\007\007\007\007\007\000\001\001\001\001\001\001\204\237\000\000\000\000\000\000\233\314\000\000\000\000\000\000\000\000\000\000\000\000\000\000'
out=$(run --frames 200 --opt map=1 --sram "$T/old.srm")
check "a save of version 1: its six levels are done" "state: st=1 .*done=1111110000" "$out"
check "... and the way goes on into the second world" "state: st=1 .*world=2 " "$out"
check "... its score is kept" "^75$" "$(od -An -tu2 -j8 -N2 "$T/old.srm" | tr -d ' ')"
old '\124\101\120\122\001\000\000\000\034\000\002\000\164\015\000\000\340\012\000\000\000\000\000\000\000\000\000\000\000\000\000\000\000\000\000\000\007\007\003\000\000\000\001\001\000\000\000\000\343\106\003\001\056\001\000\000\152\200\000\000\000\000\000\000\000\000\000\000\000\000\000\000'
check "... in the middle of level 3: on from its sapling" "state: st=2 level=3 x=[1-9][0-9][0-9]" "$(run --frames 160 --opt map=1 --sram "$T/old.srm" --input "$T/go.input")"

# the map of five worlds: past the last place into the next world, and back
printf "60 LEFT\n" > "$T/west.input"
out=$(run --frames 200 --opt map=1 --opt unlock=1 --opt level=7 --input "$T/west.input")
check "the map: left of world 2's first place lies world 1" "state: st=1 .*world=1 " "$out"
printf "60 tap B\n" > "$T/back.input"
check "B on the map: the title" "state: st=0 " "$(run --frames 200 --opt map=1 --input "$T/back.input")"
out=$(run --frames 2200 --opt end=1 --opt strict=1)
check "the ending: it comes home" "state: st=4 " "$out"
if echo "$out" | grep -q "rs strict"; then ko "the ending: strict mode: $(echo "$out" | grep 'rs strict' | head -3)"; fi

# every level with the bot, in the game itself
if [ -z "$Q" ]; then
    for n in 2 3 4 5 7 8 9 10 11 13 14 15 16 17 19 20 21 22 23 25 26 27 28 29; do
        out=$(run --frames 6500 --opt bot=1 --opt botruns=1 --opt ready=1 --opt level=$n --opt strict=1)
        check "level $n (bot): its end, every calf, no fall" "level $n done at frame .* calves 7, 0 falls" "$out"
        if echo "$out" | grep -q "rs strict"; then ko "level $n: strict mode: $(echo "$out" | grep 'rs strict' | head -3)"; fi
    done
fi
out=$(run --frames 3000 --opt bot=1 --opt botruns=1 --opt ready=1 --opt level=6 --opt strict=1)
check "level 6 (bot): the old burdock flowers" "level 6 done at frame .* 0 falls" "$out"
check "... after three stomps" "state: st=3 level=6 .*boss=0 " "$out"
if echo "$out" | grep -q "rs strict"; then ko "level 6: strict mode: $(echo "$out" | grep 'rs strict' | head -3)"; fi
if [ -z "$Q" ]; then
    for n in 12 18 24 30; do
        out=$(run --frames 3000 --opt bot=1 --opt botruns=1 --opt ready=1 --opt level=$n --opt strict=1)
        check "level $n (bot): the boss flowers" "level $n done at frame .* 0 falls" "$out"
        if echo "$out" | grep -q "rs strict"; then ko "level $n: strict mode: $(echo "$out" | grep 'rs strict' | head -3)"; fi
    done
fi

# every sprite finds room (the kit says so when its pool of tiles is full), upright too, where more is seen
if [ -z "$Q" ]; then
    for n in 1 9 14 20 24 27 29 30; do
        for how in "--width 320" "--display 1080x2340 --visible"; do
            out=$(run --frames 3600 --opt bot=1 --opt botruns=1 --opt ready=1 --opt level=$n $how)
            if echo "$out" | grep -q "no room"; then ko "level $n ($how): $(echo "$out" | grep 'no room' | head -1)"; else ok "level $n ($how): room for every sprite"; fi
        done
    done
fi

# determinism: the same inputs, the same run (state hash and picture), twice
: > "$T/hops.input"
i=30; while [ $i -lt 1500 ]; do echo "$i A+RIGHT" >> "$T/hops.input"; echo "$((i + 14)) RIGHT" >> "$T/hops.input"; i=$((i + 41)); done
for k in 1 2; do
    run --frames 1500 --input "$T/hops.input" --opt ready=1 --png "$T/det$k.png" | grep "state:" > "$T/det$k.txt"
    run --frames 1500 --opt bot=1 --opt ready=1 --opt level=4 --png "$T/bot$k.png" | grep "state:" > "$T/bot$k.txt"
done
if cmp -s "$T/det1.txt" "$T/det2.txt" && cmp -s "$T/det1.png" "$T/det2.png"; then ok "determinism: a scripted run twice, same state and picture"; else ko "determinism (script)"; fi
if cmp -s "$T/bot1.txt" "$T/bot2.txt" && cmp -s "$T/bot1.png" "$T/bot2.png"; then ok "determinism: a bot run twice, same state and picture"; else ko "determinism (bot)"; fi
exit $fail
