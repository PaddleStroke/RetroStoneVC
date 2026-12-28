#!/bin/sh
# Weasel, Again touch controls (DESIGN.md "Controls", docs/spec.md "Touch"; rs_game.touch_native): headless runs with
# scripted fingers, checked on the final state's log line: a tap starts on the title, a tap on a cell sends the weasel
# there, a finger that slides leads it, the d-pad and the two buttons where they are drawn, nothing while paused, a tap
# on the panel goes back. The room's taps (stage pixels) play the same at every width and on a phone held upright.
#   touch_test.sh <weaselagain_headless> <out dir> [widths]
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/weaselagain/LICENSE.
H=$1
O=${2:-/tmp}/weaselagain-touch
WS=${3:-427 520}
mkdir -p "$O"
fail=0
ok() { echo "  ok   $1"; }
ko() { echo "  FAIL $1"; fail=1; }
# run <name> <frames> <script> [screen options] [options]: the final state's log line
run() {
    printf "$3" > "$O/$1.input"
    $H ${4:---width 320} --frames "$2" --input "$O/$1.input" --opt seed=4 --opt strict=1 --opt dump=1 --opt music=0 \
        $5 2> "$O/$1.log" > /dev/null
    if grep -q "rs strict\]" "$O/$1.log"; then ko "$1: strict mode"; grep "rs strict\]" "$O/$1.log" | head -3; fi
    grep "state:" "$O/$1.log" | tail -1
}
field() { echo "$1" | sed -n "s/.* $2=\([^ ]*\).*/\1/p"; }
START="20 tap-at 50%% 50%%\n"
PLATE="@112 @88"            # room 1: the plate's cell, the sandwich's
FOOD="@240 @152"
PHONE="--display 1080x2340 --visible"

s=$(run title 60 "")
[ "$(field "$s" st)" = 0 ] && ok "the title waits (no touch)" || ko "the title did not wait: $s"
s=$(run start 200 "$START")
[ "$(field "$s" st)" = 1 ] && [ "$(field "$s" beat)" = 0 ] && ok "a tap on the title enters the room (and sends nobody anywhere)" || ko "start: $s"
s=$(run plate 200 "${START}80 tap-at $PLATE\n")
px=$(field "$s" x); py=$(field "$s" y)
[ "$px,$py" = "3,4" ] && ok "a tap on the plate: the weasel goes and stands on it" || ko "plate: $s"
s=$(run slide 260 "${START}80 touch $PLATE\n110 move @80 @72\n114 up\n")
[ "$(field "$s" x),$(field "$s" y)" = "1,3" ] && ok "a finger that slides leads it elsewhere" || ko "slide: $s"
s=$(run paused 200 "${START}60 tap SELECT\n80 tap-at $PLATE\n120 tap SELECT\n")
[ "$(field "$s" beat)" = 0 ] && [ "$(field "$s" paused)" = 0 ] && ok "paused: a tap does nothing" || ko "paused: $s"

# the whole first room with two taps in it and the big button, on each screen: the same run, frame for frame
first=
for w in 320 $WS phone; do
    if [ $w = phone ]; then d=$PHONE; b="@226 @352"; else d="--width $w"; b="@$(((264 + 160 + w / 2) / 2)) @184"; fi
    s=$(run room1-$w 420 "${START}80 tap-at $PLATE\n160 tap-at $b\n240 tap-at $FOOD\n" "$d")
    [ "$(field "$s" won)" = 1 ] && ok "$w: the first room with three taps, $(field "$s" score) points" || ko "$w: room 1: $s"
    h=$(field "$s" hash); first=${first:-$h}
    [ "$h" = "$first" ] || ko "$w: not the run of 320: $h, $first"
done

# the drawn d-pad and the broom
for w in 427 520 phone; do
    if [ $w = phone ]; then d=$PHONE; p="@104 @308"; r="@134 @338"; a="@226 @352"; f="@226 @290"
    else d="--width $w"; x=$(((56 + 160 - w / 2) / 2)); p="@$x @134"; r="@$((x + 30)) @164"; q=$(((264 + 160 + w / 2) / 2)); a="@$q @184"; f="@$q @126"; fi
    s=$(run pad-$w 200 "${START}80 touch $p\n106 up\n110 tap-at $r\n" "$d")
    [ "$(field "$s" x)" = 2 ] && [ "$(field "$s" y)" -lt 6 ] && ok "$w: the drawn d-pad walks" || ko "$w: d-pad: $s"
    s=$(run broom-$w 330 "${START}80 tap-at $PLATE\n160 tap-at $a\n240 tap-at $f\n" "$d")
    [ "$(field "$s" self)" = 0 ] && [ "$(field "$s" loops)" -ge 1 ] && ok "$w: the broom sends the past selves home" || ko "$w: broom: $s"
done

# the title's arrows, with rooms open
s=$(run next 60 "20 tap-at @240 @148\n30 tap-at @240 @148\n40 tap-at @80 @148\n" "--width 320" "--opt room=5 --opt title=1")
[ "$(field "$s" pick)" = 6 ] && [ "$(field "$s" st)" = 0 ] && ok "taps beside the room's number choose it" || ko "arrows: $s"
s=$(run hold 100 "20 touch @80 @148\n70 up\n" "--width 320" "--opt room=12 --opt title=1")
[ "$(field "$s" pick)" -le 7 ] && [ "$(field "$s" st)" = 0 ] && ok "a finger held there goes on (room $(field "$s" pick))" || ko "held arrow: $s"
# on an upright phone the number stands higher when there is a best score under it: the arrows go with it
rm -f "$O/best.srm"
$H --frames 9000 --opt music=0 --opt bot=1 --opt seed=8 --opt botstop=60 --opt ready=1 --sram "$O/best.srm" > /dev/null 2>&1
s=$(run best 60 "" "$PHONE" "--sram $O/best.srm")
p=$(field "$s" pick)
for y in 200 216; do
    [ $y = 216 ] && { o="--opt room=$p --opt title=1"; n="no best score"; } || { o="--sram $O/best.srm"; n="best $(field "$s" best)"; }
    a=$(run arrow$y 60 "20 tap-at @124 @$y\n" "$PHONE" "$o")
    [ "$(field "$a" pick)" = $((p - 1)) ] && [ "$(field "$a" st)" = 0 ] && ok "phone, $n: the arrow chooses the room" || ko "phone arrow ($n): $a"
done

# a cell tapped while the tape goes back is where the next weasel goes
s=$(run early-tap 420 "${START}80 tap-at $PLATE\n160 tap-at @272 @184\n195 tap-at $FOOD\n")
[ "$(field "$s" won)" = 1 ] && ok "a tap during the rewind counts for the next weasel" || ko "early tap in the rewind: $s"

# the game over: a tap goes back to the title, not before the panel's lock
B="--opt bot=1 --opt botstop=1 --opt botruns=1"
s=$(run over 6000 "" "--width 320" "$B")
over=$(sed -n 's/.*run 1 over at frame \([0-9]*\).*/\1/p' "$O/over.log")
if [ "$(field "$s" st)" = 2 ] && [ -n "$over" ]; then ok "a run ends (the panel at frame $over)"; else ko "no game over: $s"; over=3000; fi
s=$(run back $((over + 60)) "$((over + 50)) tap-at 50%% 50%%\n" "--width 320" "$B")
[ "$(field "$s" st)" = 0 ] && ok "a tap on the game-over panel goes back to the title" || ko "back: $s"
s=$(run early $((over + 40)) "$((over + 10)) tap-at 50%% 50%%\n" "--width 320" "$B")
[ "$(field "$s" st)" = 2 ] && ok "not a tap before the panel's lock" || ko "early tap: $s"
exit $fail
