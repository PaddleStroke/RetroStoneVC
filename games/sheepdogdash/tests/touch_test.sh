#!/bin/sh
# Sheepdog Dash touch controls (DESIGN.md "Controls", docs/spec.md "Touch"; rs_game.touch_native): headless runs with
# scripted fingers, checked on the final state's log line. A tap starts on the title; in play the dog runs to a finger that
# stays down (22 px above it) and stops when it goes up; a quick tap barks, and so does a second finger; nothing while
# paused; a tap on the game-over panel goes back to the title. The same fingers (in stage pixels) play the same at every
# width; a phone held upright has its tall fields.
#   touch_test.sh <sheepdogdash_headless> <out dir> [widths]
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/sheepdogdash/LICENSE.
H=$1
O=${2:-/tmp}/sheepdogdash-touch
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
[ "$(field "$s" st)" = 1 ] && [ "$(field "$s" barks)" = 0 ] && ok "a tap on the title starts the run (and barks at nobody)" || ko "start: $s"
near() { [ "$1" -ge $(($2 - 3)) ] && [ "$1" -le $(($2 + 3)) ]; }

# the field's corner is at (16, 40) of the stage: a finger at (x, y) sends the dog to (x - 16, y - 40 - 22)
s=$(run hold 220 "${START}60 touch @76 @162\n")
near "$(field "$s" x)" 60 && near "$(field "$s" y)" 100 && ok "the dog runs to a finger that stays down, just above it" || ko "hold: $s"
s=$(run drag 300 "${START}60 touch @76 @162\n140 move @266 @142\n")
near "$(field "$s" x)" 250 && near "$(field "$s" y)" 80 && ok "... and follows it" || ko "drag: $s"
s=$(run up 300 "${START}60 touch @76 @162\n75 up\n")
[ "$(field "$s" x)" -gt 65 ] && [ "$(field "$s" barks)" = 0 ] && ok "a finger that goes up: it stops (x $(field "$s" x))" || ko "up: $s"
s=$(run bark 200 "${START}100 tap-at @76 @162\n")
[ "$(field "$s" barks)" = 1 ] && [ "$(field "$s" x)" = 144 ] && ok "a quick tap barks, the dog stays" || ko "bark: $s"
s=$(run two 200 "${START}60 touch @76 @162\n120 T2 touch @250 @100\n126 T2 up\n")
[ "$(field "$s" barks)" = 1 ] && near "$(field "$s" x)" 60 && ok "a second finger barks while the first one steers" || ko "two fingers: $s"
s=$(run held 200 "20 touch 50%% 50%%\n60 move @76 @162\n")
[ "$(field "$s" x)" = 144 ] && ok "the finger that started the run steers nothing until it is put down again" || ko "held: $s"
s=$(run paused 160 "${START}60 tap SELECT\n80 tap-at @258 @120\n120 tap SELECT\n")
[ "$(field "$s" barks)" = 0 ] && [ "$(field "$s" paused)" = 0 ] && ok "paused: a tap does nothing" || ko "paused: $s"

# the game over: a tap goes back to the title
B="--opt bot=1 --opt botstop=30 --opt botruns=1"
s=$(run over 6000 "" "--width 320" "$B")
over=$(sed -n 's/.*run 1 over at frame \([0-9]*\).*/\1/p' "$O/over.log")
if [ "$(field "$s" st)" = 3 ] && [ -n "$over" ]; then ok "a run ends (the panel at frame $over)"
else ko "no game over: $s"; over=3000; fi
s=$(run back $((over + 70)) "$((over + 50)) tap-at 50%% 50%%\n" "--width 320" "$B")
[ "$(field "$s" st)" = 0 ] && ok "a tap on the game-over panel goes back to the title" || ko "back: $s"
s=$(run early $((over + 70)) "$((over + 10)) tap-at 50%% 50%%\n" "--width 320" "$B")
[ "$(field "$s" st)" = 3 ] && ok "not a tap before the panel's lock" || ko "early tap: $s"

# every width: the same game
D="${START}60 touch @160 @230\n70 move @160 @180\n150 move @170 @120\n220 up\n300 tap-at @100 @100\n400 touch @40 @150\n480 up\n"
ref=$(run w320 700 "$D")
bref=$(run b320 2400 "" "--width 320" "--opt bot=1")
for w in $WS 560; do
    s=$(run "w$w" 700 "$D" "--width $w")
    [ "$(field "$s" hash)" = "$(field "$ref" hash)" ] && ok "screen $w: the same fingers, the same run as at 320" || ko "screen $w: $s / $ref"
    s=$(run "b$w" 2400 "" "--width $w" "--opt bot=1")
    [ "$(field "$s" hash)" = "$(field "$bref" hash)" ] && ok "screen $w: the bot's run is that of 320" || ko "screen $w (bot): $s / $bref"
done
# a phone held upright: a finger that pushes the flock up to the gate
s=$(run upright 700 "${START}60 touch 50%% 86%%\n70 move 50%% 78%%\n110 move 50%% 70%%\n160 move 50%% 60%%\n210 move 50%% 50%%\n260 move 50%% 40%%\n310 move 50%% 32%%\n360 move 50%% 27%%\n420 up\n" "--display 1080x2340 --visible")
[ "$(field "$s" st)" = 1 ] && [ "$(field "$s" score)" -ge 3 ] && ok "upright: one long stroke brings sheep through the gate (score $(field "$s" score))" || ko "upright: $s"
exit $fail
