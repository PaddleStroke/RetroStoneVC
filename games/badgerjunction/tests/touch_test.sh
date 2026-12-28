#!/bin/sh
# Badger Junction touch controls (DESIGN.md "Controls", docs/spec.md "Touch"; rs_game.touch_native): headless runs with scripted
# fingers, checked on the final state's log line: a tap starts on the title, a tap throws the switch it is nearest to, also from beside
# it, two fingers throw two, nothing while paused, a tap on the panel goes back. The same taps are the same run at every
# width and on a phone held upright, where the yard is turned.
#   touch_test.sh <badgerjunction_headless> <out dir> [widths]
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/badgerjunction/LICENSE.
H=$1
O=${2:-/tmp}/badgerjunction-touch
WS=${3:-427 520}
. "$(dirname "$0")/way.sh"
mkdir -p "$O"
fail=0
ok() { echo "  ok   $1"; }
ko() { echo "  FAIL $1"; fail=1; }
# run <name> <frames> <script> [screen options] [options]: the final state's log line
run() {
    echo "$3" > "$O/$1.input"
    $H ${4:---width 320} --frames "$2" --input "$O/$1.input" --opt strict=1 --opt dump=1 --opt music=0 --opt seed=6 \
        $5 2> "$O/$1.log" > /dev/null
    if grep -q "rs strict\]" "$O/$1.log"; then ko "$1: strict mode"; grep "rs strict\]" "$O/$1.log" | head -3; fi
    grep "state:" "$O/$1.log" | tail -1
}
field() { echo "$1" | sed -n "s/.* $2=\([^ ]*\).*/\1/p"; }
START="20 tap-at 50% 50%"
PHONE="--display 1080x2340 --visible"

s=$(run title 60 "")
[ "$(field "$s" st)" = 0 ] && ok "the title waits (no touch)" || ko "the title did not wait: $s"
s=$(run start 100 "$START")
[ "$(field "$s" st)" = 1 ] && [ "$(field "$s" sw)" = 00000 ] && [ "$(field "$s" touch)" = 1 ] && ok "a tap on the title starts, and throws nothing" || ko "start: $s"
s=$(run paused 200 "$START
60 tap SELECT
$(at 80 2)")
[ "$(field "$s" sw)" = 00000 ] && [ "$(field "$s" paused)" = 1 ] && ok "paused: a finger does nothing" || ko "paused: $s"
s=$(run two 100 "$START
$(at 60 1 "" T1)
$(at 60 3 "" T2)")
[ "$(field "$s" sw)" = 01010 ] && ok "two fingers throw two switches" || ko "two fingers: $s"

# every switch, and the first train home, on each screen: the same run, frame for frame
first=
for w in 320 $WS phone; do
    if [ $w = phone ]; then d=$PHONE; p=phone; else d="--width $w"; p=; fi
    s=$(run each-$w 160 "$START
$(for i in 0 1 2 3 4; do at $((40 + i * 20)) $i $p; done)" "$d")
    [ "$(field "$s" sw)" = 11111 ] && ok "$w: a tap throws each of the five switches" || ko "$w: the switches: $s"
    s=$(run home-$w 800 "$START
$(at 200 2 $p)" "$d")
    [ "$(field "$s" st)" = 1 ] && [ "$(field "$s" home)" -ge 1 ] && ok "$w: the first train home with one tap" || ko "$w: the first train: $s"
    h=$(field "$s" hash); first=${first:-$h}
    [ "$h" = "$first" ] || ko "$w: not the run of 320: $h, $first"
done
s=$(run beside 100 "$START
60 tap-at @176 @160")
[ "$(field "$s" sw)" = 00100 ] && ok "a tap 28 px beside a switch still throws it" || ko "beside: $s"
s=$(run far 100 "$START
60 tap-at @160 @8")
[ "$(field "$s" sw)" = 00000 ] && ok "a tap far from all of them throws none" || ko "far: $s"

# the game over: a tap goes back to the title, not before the panel's lock
B="--opt bot=1 --opt botstop=1 --opt botruns=1"
s=$(run over 8000 "" "--width 320" "$B")
over=$(sed -n 's/.*run 1 over at frame \([0-9]*\).*/\1/p' "$O/over.log")
if [ "$(field "$s" st)" = 2 ] && [ -n "$over" ]; then ok "a run ends (the panel at frame $over)"; else ko "no game over: $s"; over=3000; fi
s=$(run back $((over + 60)) "$((over + 50)) tap-at 50% 50%" "--width 320" "$B")
[ "$(field "$s" st)" = 0 ] && ok "a tap on the game-over panel goes back to the title" || ko "back: $s"
s=$(run early $((over + 34)) "$((over + 10)) tap-at 50% 50%" "--width 320" "$B")
[ "$(field "$s" st)" = 2 ] && ok "not a tap before the panel's lock" || ko "early tap: $s"
exit $fail
