#!/bin/sh
# Wingcase smoke tests: scripted runs through the headless runner: the title, the first minute, the save (kept, damaged, foreign), every
# text and page (--opt sweep=1), the test player's first minutes, determinism.
#   smoke_test.sh <headless binary> <tmp dir>
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/wingcase/LICENSE.
H=$1
mkdir -p "${2:-/tmp}/wingcase-tests"
T=$(mktemp -d "${2:-/tmp}/wingcase-tests/smoke.XXXXXX")   # a new folder each time: no save is left from the last run
fail=0
ok() { echo "  ok   $1"; }
ko() { echo "  FAIL $1"; fail=1; }
check() {   # check <name> <expected regexp> <output>
    if echo "$3" | grep -q "$2"; then ok "$1"; else ko "$1: expected '$2' in: $(echo "$3" | grep 'state:\|strict')"; fi
}
run() { $H --opt music=0 --opt seed=5 --opt dump=1 "$@" 2>&1; }

# scenes: 0 title, 1 go on or new, 2 meadow, 3 talk, 4 close-up, 5 a new page, 6 notebook, 7 friends, 8 stump, 9 jars, 11 the end
out=$(run --frames 300 --opt strict=1)
check "title: nothing happens without input" "state: scene=0 " "$out"
# more than 2048 different tiles on purpose (DESIGN.md "Picture memory"): no other strict-mode warning
if echo "$out" | grep "rs strict" | grep -vq "VRAM"; then ko "strict mode: $(echo "$out" | grep 'rs strict' | grep -v VRAM | head -2)"; else ok "no strict-mode warning but the known one (VRAM)"; fi
for sc in free night show catch book room; do
    out=$(run --frames 400 --opt strict=1 --opt scene=$sc)
    if echo "$out" | grep "rs strict" | grep -vq "VRAM"; then ko "strict mode, $sc: $(echo "$out" | grep 'rs strict' | grep -v VRAM | head -2)"; else ok "strict mode, scene $sc"; fi
done

printf "30 tap A\n" > "$T/start.input"
out=$(run --frames 70 --input "$T/start.input")
check "A on the title: the meadow, no menu" "state: scene=2 step=0 " "$out"
printf "30 tap A\n70 UP+RIGHT\n108 -\n116 tap A\n" > "$T/talk.input"
out=$(run --frames 130 --input "$T/talk.input")
check "a few steps and A: Aunt Sorrel talks" "state: scene=3 step=0 " "$out"
printf "30 tap A\n70 tap X\n" > "$T/book.input"
check "X opens the notebook" "state: scene=6 " "$(run --frames 90 --input "$T/book.input")"
printf "30 tap A\n70 tap X\n100 tap B\n" > "$T/bookb.input"
check "B closes it" "state: scene=2 " "$(run --frames 120 --input "$T/bookb.input")"

out=$(run --frames 4000 --opt sweep=1)
check "every line of talk and every page fits" "sweep: [0-9]* screens, 0 errors" "$out"

# the test player: the first page within a minute, the first show won, the letter
a=$(run --frames 9000 --opt bot=1 --sram "$T/a.srm")
check "the test player: page 1 in the first minute" "bot: page 1 .* at [1-5]*[0-9] s" "$a"
check "... and collects by itself after two and a half minutes" "state: .*step=4 signs=[137] .*paper_errors=0" "$a"
b=$(run --frames 9000 --opt bot=1)
if [ "$(echo "$a" | sed -n 's/.*hash=//p')" = "$(echo "$b" | sed -n 's/.*hash=//p')" ]; then ok "the same input, the same game"; else ko "two runs differ"; fi

# the save: go on where one was
p=$(echo "$a" | sed -n 's/.*state: .* pages=\([0-9]*\) .*/\1/p')
printf "30 tap A\n60 tap A\n" > "$T/on.input"
out=$(run --frames 100 --sram "$T/a.srm" --input "$T/on.input")
check "the notebook is kept: $p pages, the meadow again" "state: scene=2 step=4 .*pages=$p .*save=1" "$out"
printf "30 tap A\n60 tap DOWN\n70 tap A\n90 tap DOWN\n100 tap A\n" > "$T/new.input"
cp "$T/a.srm" "$T/n.srm"
out=$(run --frames 160 --sram "$T/n.srm" --input "$T/new.input")
check "a new summer asks first, then starts empty" "state: scene=2 step=0 .*pages=0 " "$out"
cp "$T/a.srm" "$T/bad.srm"
printf 'X' | dd of="$T/bad.srm" bs=1 seek=22 conv=notrunc 2> /dev/null
out=$(run --frames 70 --sram "$T/bad.srm" --input "$T/start.input")
check "a damaged save is not used" "state: scene=2 step=0 .*pages=0 .*save=0" "$out"
head -c 32768 /dev/urandom > "$T/noise.srm"
out=$(run --frames 70 --sram "$T/noise.srm" --input "$T/start.input")
check "noise in the save memory does no harm" "state: scene=2 step=0 .*pages=0 .*save=0" "$out"

# the notebook of the meadow alone (saves of version 1): read and kept, the way to the wood opens when it was done
D=$(dirname "$0")
old() { head -c 32768 /dev/zero > "$T/old.srm"; dd if="$D/$1" of="$T/old.srm" conv=notrunc 2> /dev/null; }
old save_v1_1.bin
out=$(run --frames 100 --sram "$T/old.srm" --input "$T/on.input")
check "a save of version 1, before the mayor: 12 pages, 4 names" "state: scene=2 step=5 signs=15 won=0 pages=12 area=0 been=1 tale=0 .* x=1285 y=573 .*save=1" "$out"
old save_v1_2.bin
out=$(run --frames 100 --sram "$T/old.srm" --input "$T/on.input")
check "a save of version 1, the meadow done: 14 pages, the gate is open" "state: scene=2 step=6 signs=15 won=1 pages=14 area=0 been=1 tale=1 .*save=1" "$out"
out=$(run --frames 70 --sram "$T/old.srm" --input "$T/start.input")
check "... and it is kept in the new form" "state: scene=1 step=6 .*pages=14 .*save=1" "$out"
exit $fail
