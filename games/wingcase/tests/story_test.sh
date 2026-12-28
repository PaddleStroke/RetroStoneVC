#!/bin/sh
# Wingcase: the test player plays the whole story, from the first step through the five places to a full notebook: no
# dead end, every species found, every person beaten.
#   story_test.sh <wingcase_quick> <tmp dir> [seeds]
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/wingcase/LICENSE.
H=$1
T=${2:-/tmp}/wingcase-tests
mkdir -p "$T"
fail=0
for s in ${3:-1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16 17 18 19 20 21 22 23 24}; do
    d=$(case $((s % 4)) in 0) echo "--width 320";; 1) echo "--display 1080x2340";; 2) echo "--width 427";; *) echo "--display 1080x2520";; esac)
    $H $d --frames "${FRAMES:-1500000}" --opt bot=1 --opt seed="$s" --opt dump=1 --opt music=0 --opt sound=0 > "$T/story$s.txt" 2>&1
    l=$(grep "state:" "$T/story$s.txt")
    t=$(sed -n 's/.*bot: step 6 at \([0-9]*\) s/\1/p' "$T/story$s.txt")
    p=$(sed -n 's/.*bot: page 61 .* at \([0-9]*\) s.*/\1/p' "$T/story$s.txt")
    e=$(sed -n 's/.*bot: area 4: .* done at \([0-9]*\) s.*/\1/p' "$T/story$s.txt")
    if echo "$l" | grep -q "step=6 .*won=1 pages=61 .*been=1f .*paper_errors=0" && [ "${e:-0}" -gt 0 ]; then
        echo "  ok   seed $s ($d): the meadow is safe after $t s, the town is dark after $e s, 61 pages after $p s"
    else echo "  FAIL seed $s ($d): $l"; grep "bot: area" "$T/story$s.txt" | tail -4; fail=1; fi
done
# who quits while the mayor is still talking has won all the same, and sees the end on coming back
quit=$(($(sed -n 's/.*bot: step 6 at \([0-9]*\) s/\1/p' "$T/story4.txt") * 60 + 100))
X=$(mktemp -d "$T/quit.XXXXXX")
l=$($H --width 320 --frames $quit --opt bot=1 --opt seed=4 --opt dump=1 --opt music=0 --opt sound=0 --sram "$X/a.srm" 2>&1 | grep "state:")
printf "30 tap A\n60 tap A\n" > "$X/on.input"
m=$($H --width 320 --frames 100 --input "$X/on.input" --opt dump=1 --opt music=0 --opt sound=0 --sram "$X/a.srm" 2>&1 | grep "state:")
if echo "$l" | grep -q "scene=3 step=6 .*won=1" && echo "$m" | grep -q "scene=3 step=6 .*won=1"; then echo "  ok   quit after the mayor's show: won, and the end is told on the way back"
else echo "  FAIL quit after the mayor's show: $l / $m"; fail=1; fi

# a finger on the insect, but a little behind it: it catches, and the story ends too (12: quick, 24: slow)
for th in 12 24; do
    l=$($H --display 1080x2340 --frames 60000 --opt bot=1 --opt thumb=$th --opt seed=3 --opt dump=1 --opt music=0 --opt sound=0 2>&1 | grep "state:")
    c=$(echo "$l" | sed -n 's/.* catches=\([0-9]*\) .*/\1/p'); f=$(echo "$l" | sed -n 's/.* flown=\([0-9]*\) .*/\1/p')
    if echo "$l" | grep -q "step=6 .*won=1 " && [ "$f" -lt $((c / 2)) ]; then echo "  ok   a finger $th frames behind: caught $c, got away $f"
    else echo "  FAIL finger $th: $l"; fail=1; fi
done
exit $fail
