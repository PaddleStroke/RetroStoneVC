#!/bin/sh
# Hippo Hose touch controls (DESIGN.md "Controls", docs/spec.md "Touch"; rs_game.touch_native): headless runs with
# scripted fingers, checked on the final state's log line. A tap starts on the title; in play a short tap on a fire puts
# it out, a finger held on the house is the jet's aim, a finger on the street is where the hippo goes; nothing while
# paused; a tap on the game-over panel goes back to the title. The same fingers play the same at every width and on a
# phone held upright, and so does the bot.
#   touch_test.sh <hippohose_headless> <out dir> [widths]
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/hippohose/LICENSE.
H=$1
O=${2:-/tmp}/hippohose-touch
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

s=$(run title 60 "")
[ "$(field "$s" st)" = 0 ] && ok "the title waits (no touch)" || ko "the title did not wait: $s"
s=$(run start 50 "$START")
[ "$(field "$s" st)" = 1 ] && [ "$(field "$s" water)" = 300 ] && ok "a tap on the title starts the run (and sprays nothing)" || ko "start: $s"

# the first fire: always the window at 160,144
s=$(run tapfire 260 "${START}110 tap-at @160 @144\n")
[ "$(field "$s" outs)" = 1 ] && ok "one short tap on a fire: the hippo puts it out by itself" || ko "tap: $s"
s=$(run near 260 "${START}110 tap-at @174 @132\n")
[ "$(field "$s" outs)" = 1 ] && ok "a tap a little beside it: the same" || ko "near: $s"
s=$(run hold 260 "${START}110 touch @160 @144\n230 up\n")
[ "$(field "$s" outs)" = 1 ] && ok "a finger held on it: the same" || ko "hold: $s"
s=$(run slide 300 "${START}110 touch @200 @100\n140 move @160 @144\n280 up\n")
[ "$(field "$s" outs)" = 1 ] && ok "a finger that slides over the house takes the jet along" || ko "slide: $s"
s=$(run wall 200 "${START}110 touch @200 @100\n190 up\n")
[ "$(field "$s" outs)" = 0 ] && [ "$(field "$s" water)" -lt 300 ] && ok "a jet beside the fire only spends water" || ko "wall: $s"

# the street
s=$(run walk 200 "${START}80 touch @250 @225\n190 up\n")
[ "$(field "$s" x)" -ge 244 ] && ok "a finger on the street: the hippo goes there" || ko "walk: $s"
s=$(run drink 420 "${START}110 tap-at @160 @144\n250 tap-at @262 @222\n")
[ "$(field "$s" outs)" = 1 ] && [ "$(field "$s" water)" = 300 ] && ok "a tap at the hydrant: it goes there and drinks" || ko "drink: $s"
s=$(run left 200 "20 touch 50%% 95%%\n60 move @250 @225\n190 up\n")
[ "$(field "$s" x)" -lt 200 ] && ok "a finger left down from the title does not count" || ko "left down: $s"

s=$(run paused 260 "${START}60 tap SELECT\n80 tap-at @160 @144\n120 tap SELECT\n")
[ "$(field "$s" outs)" = 0 ] && [ "$(field "$s" water)" = 300 ] && [ "$(field "$s" paused)" = 0 ] && ok "paused: a tap does nothing" || ko "paused: $s"

# the game over: a tap goes back to the title
B="--opt bot=1 --opt botstop=20 --opt botruns=1"
s=$(run over 6000 "" "--width 320" "$B")
over=$(sed -n 's/.*run 1 over at frame \([0-9]*\).*/\1/p' "$O/over.log")
if [ "$(field "$s" st)" = 3 ] && [ -n "$over" ]; then ok "a run ends (the panel at frame $over)"
else ko "no game over: $s"; over=3000; fi
s=$(run back $((over + 70)) "$((over + 50)) tap-at 50%% 50%%\n" "--width 320" "$B")
[ "$(field "$s" st)" = 0 ] && ok "a tap on the game-over panel goes back to the title" || ko "back: $s"
s=$(run early $((over + 70)) "$((over + 10)) tap-at 50%% 50%%\n" "--width 320" "$B")
[ "$(field "$s" st)" = 3 ] && ok "not a tap before the panel's lock" || ko "early tap: $s"

# every screen: the same game
D="${START}110 tap-at @160 @150\n250 touch @262 @222\n360 up\n400 touch @120 @150\n520 move @200 @150\n700 up\n"
ref=$(run w320 1000 "$D")
bref=$(run b320 2400 "" "--width 320" "--opt bot=1")
for w in $WS 560 upright; do
    scr="--width $w"; [ "$w" = upright ] && scr="--display 1080x2340 --visible"
    s=$(run "w$w" 1000 "$D" "$scr")
    [ "$(field "$s" hash)" = "$(field "$ref" hash)" ] && ok "screen $w: the same taps, the same run as at 320" || ko "screen $w: $s / $ref"
    s=$(run "b$w" 2400 "" "$scr" "--opt bot=1")
    [ "$(field "$s" hash)" = "$(field "$bref" hash)" ] && ok "screen $w: the bot's run is that of 320" || ko "screen $w (bot): $s / $bref"
done
exit $fail
