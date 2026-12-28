#!/bin/sh
# Magpie Heist touch controls (DESIGN.md "Controls", docs/spec.md "Touch"; rs_game.touch_native): headless runs with
# scripted fingers, checked on the final state's log line: a tap starts on the title, one finger anywhere steers, the drawn
# button and a second finger flap, a plain tap does nothing, nothing while paused, a tap on the panel goes back. The same
# fingers play the same at every width and on a phone held upright.
#   touch_test.sh <magpieheist_headless> <out dir> [widths]
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/magpieheist/LICENSE.
H=$1
O=${2:-/tmp}/magpieheist-touch
WS=${3:-427 520}
. "$(dirname "$0")/way.sh"
mkdir -p "$O"
fail=0
ok() { echo "  ok   $1"; }
ko() { echo "  FAIL $1"; fail=1; }
# run <name> <frames> <script> [screen options] [options]: the final state's log line
run() {
    echo "$3" > "$O/$1.input"
    $H ${4:---width 320} --frames "$2" --input "$O/$1.input" --opt strict=1 --opt dump=1 --opt music=0 \
        $5 2> "$O/$1.log" > /dev/null
    if grep -q "rs strict\]" "$O/$1.log"; then ko "$1: strict mode"; grep "rs strict\]" "$O/$1.log" | head -3; fi
    grep "state:" "$O/$1.log" | tail -1
}
field() { echo "$1" | sed -n "s/.* $2=\([^ ]*\).*/\1/p"; }
at() { echo "$(field "$1" x),$(field "$1" y)"; }
START="20 tap-at 50% 50%"
PHONE="--display 1080x2340 --visible"

s=$(run title 60 "")
[ "$(field "$s" st)" = 0 ] && ok "the title waits (no touch)" || ko "the title did not wait: $s"
s=$(run start 200 "$START")
[ "$(field "$s" st)" = 1 ] && [ "$(at "$s")" = 6,12 ] && ok "a tap on the title enters the room" || ko "start: $s"
s=$(run tap 200 "$START
80 tap-at @150 @100")
[ "$(field "$s" moved)" = 0 ] && ok "a plain tap in the room does nothing" || ko "tap: $s"
s=$(run paused 200 "$START
60 tap SELECT
$(swipe 80 uu 150 120)
120 tap SELECT")
[ "$(at "$s")" = 6,12 ] && [ "$(field "$s" paused)" = 0 ] && ok "paused: a finger does nothing" || ko "paused: $s"

# the whole first room with one finger, on each screen: the same run, frame for frame
first=
for w in 320 $WS phone; do
    if [ $w = phone ]; then d=$PHONE; y=330; else d="--width $w"; y=150; fi
    s=$(run room1-$w 320 "$START
$(swipe 58 $ALL 110 $y)" "$d")
    [ "$(field "$s" rooms)" = 1 ] && [ "$(field "$s" alarms)" = 0 ] && ok "$w: the first room with one finger, $(field "$s" score) points" || ko "$w: room 1: $s"
    h=$(field "$s" hash); first=${first:-$h}
    [ "$h" = "$first" ] || ko "$w: not the run of 320: $h, $first"
done

# the flap: the drawn button, and a second finger
for w in 320 427 520 phone; do
    if [ $w = phone ]; then d=$PHONE; b="@262 @404"; y=330
    else d="--width $w"; b="@$((160 + w / 2 - 36)) @204"; y=150; fi
    s=$(run button-$w 100 "$START
$(swipe 58 ur 110 $y)
82 tap-at $b" "$d")
    [ "$(at "$s")" = 10,11 ] && ok "$w: the drawn button flaps" || ko "$w: the button: $s"
    s=$(run second-$w 100 "$START
56 T1 touch @110 @$y
58 T1 move @130 @$y
72 T2 tap-at @150 @$((y - 40))
74 T1 up" "$d")
    [ "$(field "$s" x)" -ge 10 ] && ok "$w: so does a second finger" || ko "$w: a second finger: $s"
done

# the game over: a tap goes back to the title, not before the panel's lock
B="--opt bot=1 --opt botstop=1 --opt botruns=1 --opt seed=3"
s=$(run over 14000 "" "--width 320" "$B")
over=$(sed -n 's/.*run 1 over at frame \([0-9]*\).*/\1/p' "$O/over.log")
if [ "$(field "$s" st)" = 2 ] && [ -n "$over" ]; then ok "a run ends (the panel at frame $over)"; else ko "no game over: $s"; over=3000; fi
s=$(run back $((over + 60)) "$((over + 50)) tap-at 50% 50%" "--width 320" "$B")
[ "$(field "$s" st)" = 0 ] && ok "a tap on the game-over panel goes back to the title" || ko "back: $s"
s=$(run early $((over + 40)) "$((over + 10)) tap-at 50% 50%" "--width 320" "$B")
[ "$(field "$s" st)" = 2 ] && ok "not a tap before the panel's lock" || ko "early tap: $s"
exit $fail
