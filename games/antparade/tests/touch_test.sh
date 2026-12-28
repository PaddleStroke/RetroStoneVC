#!/bin/sh
# Crumb Parade touch controls (DESIGN.md "Controls", docs/spec.md "Touch"; rs_game.touch_native): headless runs with
# scripted fingers, checked on the final state's log line: a tap starts on the title, a finger draws the line that feeds the
# first garden, a second finger changes nothing, nothing while paused, a tap on the panel goes back. The same line is the
# same run at every width and on a phone held upright, where the garden is turned.
#   touch_test.sh <antparade_headless> <out dir> [widths]
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/antparade/LICENSE.
H=$1
O=${2:-/tmp}/antparade-touch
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
s=$(run start 200 "$START")
[ "$(field "$s" st)" = 1 ] && [ "$(field "$s" drawn)" = 0 ] && ok "a tap on the title enters the garden, and draws nothing there" || ko "start: $s"
s=$(run paused 300 "$START
60 tap SELECT
$(finger 80 "$ROUND")")
[ "$(field "$s" dots)" = 0 ] && [ "$(field "$s" paused)" = 1 ] && ok "paused: a finger does nothing" || ko "paused: $s"
one=$(run one 200 "$START
$(finger 80 "$ROUND")")
two=$(run two 200 "$START
$(finger 80 "$ROUND")
100 T2 tap-at @60 @200")
[ "$(field "$one" hash)" = "$(field "$two" hash)" ] && ok "a second finger changes nothing" || ko "two fingers: $two"

# the whole first garden with two lines, on each screen: the same run, frame for frame
first=
for w in 320 $WS phone; do
    if [ $w = phone ]; then d=$PHONE; p=phone; else d="--width $w"; p=; fi
    s=$(run garden1-$w 800 "$START
$(finger 80 "$ROUND" $p)
$(finger 500 "$ROUND" $p)" "$d")
    [ "$(field "$s" fed)" = 8 ] && [ "$(field "$s" lost)" = 0 ] && ok "$w: the first garden with one finger, $(field "$s" score) points" || ko "$w: garden 1: $s"
    h=$(field "$s" hash); first=${first:-$h}
    [ "$h" = "$first" ] || ko "$w: not the run of 320: $h, $first"
done

# the game over: a tap goes back to the title, not before the panel's lock
B="--opt bot=1 --opt botstop=1 --opt botruns=1"
s=$(run over 8000 "" "--width 320" "$B")
over=$(sed -n 's/.*run 1 over at frame \([0-9]*\).*/\1/p' "$O/over.log")
if [ "$(field "$s" st)" = 2 ] && [ -n "$over" ]; then ok "a run ends (the panel at frame $over)"; else ko "no game over: $s"; over=3000; fi
s=$(run back $((over + 60)) "$((over + 50)) tap-at 50% 50%" "--width 320" "$B")
[ "$(field "$s" st)" = 0 ] && ok "a tap on the game-over panel goes back to the title" || ko "back: $s"
s=$(run early $((over + 40)) "$((over + 10)) tap-at 50% 50%" "--width 320" "$B")
[ "$(field "$s" st)" = 2 ] && ok "not a tap before the panel's lock" || ko "early tap: $s"
exit $fail
