#!/bin/sh
# Toucan Tempo touch controls (DESIGN.md "Controls", docs/spec.md "Touch"; rs_game.touch_native): headless runs with
# scripted fingers, checked on the final state's log line. A tap starts on the title; in play a finger put down on the left
# half of the screen strikes the left log, on the right half the right one; nothing while paused; a tap on the
# game-over panel goes back to the title. The same taps (in stage pixels) play the same at every width and on a
# phone held upright, and so does the bot; a phone whose presses come late is learned.
#   touch_test.sh <toucantempo_headless> <out dir> [widths]
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/toucantempo/LICENSE.
H=$1
O=${2:-/tmp}/toucantempo-touch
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
[ "$(field "$s" st)" = 1 ] && [ "$(field "$s" touch)" = 1 ] && ok "a tap on the title starts the run" || ko "start: $s"

# round 1 is three left notes, at 369, 405 and 441 frames after the start (frame 23: the finger lifts); round 2 three right ones, 432 later;
# round 3 left, left, right. A finger comes some 60 ms late
L="396 tap-at @80 @200\n432 tap-at @40 @20\n468 tap-at @150 @120\n"
R="828 tap-at @240 @200\n864 tap-at @170 @20\n900 tap-at @300 @120\n"
s=$(run left 512 "${START}$L")
[ "$(field "$s" greats)" = 3 ] && [ "$(field "$s" band)" = 1 ] && ok "three taps anywhere on the left half: the first phrase, the first animal" || ko "left: $s"
s=$(run right 936 "${START}$L$R")
[ "$(field "$s" greats)" = 6 ] && [ "$(field "$s" band)" = 2 ] && ok "three on the right half: the second one" || ko "right: $s"
s=$(run wrong 936 "${START}${L}828 tap-at @80 @200\n864 tap-at @80 @20\n900 tap-at @80 @120\n")
[ "$(field "$s" misses)" = 3 ] && [ "$(field "$s" band)" = 1 ] && ok "the wrong half does not count (and breaks nothing: the second practice round)" || ko "wrong: $s"
s=$(run thumb 936 "${START}${L}816 touch @80 @200\n828 T2 touch @240 @200\n831 T2 up\n864 T2 touch @240 @200\n867 T2 up\n900 T2 touch @240 @200\n916 up\n")
[ "$(field "$s" greats)" -ge 5 ] && ok "a thumb that rests on the other half does not get in the way" || ko "thumb: $s"
s=$(run late 512 "${START}402 tap-at @80 @200\n438 tap-at @80 @200\n474 tap-at @80 @200\n")
[ "$(field "$s" misses)" = 0 ] && [ "$(field "$s" lag)" -gt 90 ] && ok "taps 160 ms late still count, and the delay is learned ($(field "$s" lag) ms)" || ko "late: $s"
s=$(run paused 560 "${START}60 tap SELECT\n80 tap-at @258 @120\n120 tap-at @80 @120\n")
[ "$(field "$s" paused)" = 1 ] && [ "$(field "$s" greats)" = 0 ] && ok "paused: a tap does nothing" || ko "paused: $s"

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
D="${START}$L$R"
ref=$(run w320 1200 "$D")
bref=$(run b320 2400 "" "--width 320" "--opt bot=1")
for w in $WS 560 upright; do
    scr="--width $w"; [ "$w" = upright ] && scr="--display 1080x2340 --visible"
    s=$(run "w$w" 1200 "$D" "$scr")
    [ "$(field "$s" hash)" = "$(field "$ref" hash)" ] && ok "screen $w: the same taps, the same run as at 320" || ko "screen $w: $s / $ref"
    s=$(run "b$w" 2400 "" "$scr" "--opt bot=1")
    [ "$(field "$s" hash)" = "$(field "$bref" hash)" ] && ok "screen $w: the bot's run is that of 320" || ko "screen $w (bot): $s / $bref"
done
exit $fail
