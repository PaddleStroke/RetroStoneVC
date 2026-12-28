#!/bin/sh
# Bunny Bedlam touch controls (DESIGN.md "Controls", docs/spec.md "Touch"; rs_game.touch_native): headless runs with scripted
# fingers, checked on the final state's log line: a tap starts on the title, one finger anywhere steers, the drawn button
# builds, held it goes on, nothing while paused, a tap on the panel goes back; at every width and on a phone held upright.
#   touch_test.sh <mazeherd_headless> <out dir> [widths]
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/mazeherd/LICENSE.
H=$1
O=${2:-/tmp}/mazeherd-touch
WS=${3:-427 520}
mkdir -p "$O"
fail=0
ok() { echo "  ok   $1"; }
ko() { echo "  FAIL $1"; fail=1; }
# run <name> <frames> <script> [screen options] [options]: the final state's log line
run() {
    echo "$3" > "$O/$1.input"
    $H ${4:---width 320} --frames "$2" --input "$O/$1.input" --opt strict=1 --opt dump=1 --opt music=0 --opt seed=3 \
        $5 2> "$O/$1.log" > /dev/null
    if grep -q "rs strict\]" "$O/$1.log"; then ko "$1: strict mode"; grep "rs strict\]" "$O/$1.log" | head -3; fi
    grep "state:" "$O/$1.log" | tail -1
}
field() { echo "$1" | sed -n "s/.* $2=\([^ ]*\).*/\1/p"; }
START="20 tap-at 50% 50%"

s=$(run title 60 "")
[ "$(field "$s" st)" = 0 ] && ok "the title waits (no touch)" || ko "the title did not wait: $s"
s=$(run arrow 60 "20 tap-at @124 @84" "--width 320" "--opt night=3")
[ "$(field "$s" st)" = 0 ] && [ "$(field "$s" night)" = 2 ] && ok "a tap on the title's arrow: another night" || ko "arrow: $s"
s=$(run tap 200 "$START
80 tap-at @150 @100")
[ "$(field "$s" st)" = 1 ] && [ "$(field "$s" y)" = 472 ] && [ "$(field "$s" moved)" = 0 ] && ok "a tap starts; a plain tap in the garden does nothing" || ko "tap: $s"
s=$(run paused 200 "$START
60 tap SELECT
80 T1 touch @100 @150
82 T1 move @100 @120
110 T1 up
120 tap SELECT")
[ "$(field "$s" y)" = 472 ] && [ "$(field "$s" paused)" = 0 ] && ok "paused: a finger does nothing" || ko "paused: $s"

s=$(run rest 200 "$START
58 T1 touch @98 @186
70 T1 move @102 @182")
[ "$(field "$s" y)" = 472 ] && [ "$(field "$s" moved)" = 0 ] && ok "a thumb that rests does not walk" || ko "rest: $s"
s=$(run lift 200 "$START
58 T1 touch @98 @186
62 T1 move @98 @160
70 T1 up")
a=$(run lift2 120 "$(cat "$O/lift.input")")
[ "$(field "$s" y)" -lt 472 ] && [ "$(field "$s" y)" = "$(field "$a" y)" ] && ok "a lifted finger lets it stand" || ko "lift: $s"

first=
for w in 320 $WS phone; do
    if [ $w = phone ]; then d="--display 1080x2340 --visible"; b="@238 @404"; y=358
    else d="--width $w"; b="@$((160 + w / 2 - 36)) @204"; y=186; fi
    STEER="$START
58 T1 touch @98 @$y
62 T1 move @98 @$((y - 24))"
    s=$(run steer-$w 100 "$STEER" "$d")
    [ "$(field "$s" y)" -lt 440 ] && [ "$(field "$s" picked)" -ge 1 ] && ok "$w: a finger steers, the first star is picked up" || ko "$w: steer: $s"
    s=$(run build-$w 110 "$STEER
84 T2 tap-at $b" "$d")
    [ "$(field "$s" blocks)" = 1 ] && [ "$(field "$s" built)" = 1 ] && ok "$w: a second one shuts the doorway while it runs" || ko "$w: build: $s"
    h=$(field "$s" hash); first=${first:-$h}
    [ "$h" = "$first" ] || ko "$w: not the run of 320: $h, $first"
done

# the end of a night: a tap goes back to the title, not before the panel's lock
B="--opt bot=1 --opt botlevel=2 --opt seed=3 --opt ready=1"
s=$(run over 11100 "" "--width 320" "$B")
over=$(sed -n 's/.*over at frame \([0-9]*\).*/\1/p' "$O/over.log")
if [ "$(field "$s" st)" = 2 ] && [ -n "$over" ]; then ok "a night ends (the panel at frame $over)"; else ko "no end: $s"; over=3000; fi
s=$(run back $((over + 60)) "$((over + 50)) tap-at 50% 50%" "--width 320" "$B")
[ "$(field "$s" st)" = 0 ] && ok "a tap on the results goes back to the title" || ko "back: $s"
s=$(run early $((over + 40)) "$((over + 10)) tap-at 50% 50%" "--width 320" "$B")
[ "$(field "$s" st)" = 2 ] && ok "not a tap before the panel's lock" || ko "early tap: $s"
exit $fail
