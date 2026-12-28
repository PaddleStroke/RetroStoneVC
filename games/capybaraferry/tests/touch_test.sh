#!/bin/sh
# Capybara Ferry touch controls (DESIGN.md "Controls", docs/spec.md "Touch"; rs_game.touch_native): headless runs with
# scripted fingers, checked on the final state's log line. A tap starts on the title; in play a finger held on a half of
# the screen walks that way, let go it stops, the last of two fingers wins; nothing while paused; a tap on the game-over
# panel goes back to the title. The same fingers play the same at every width and on a phone held upright, and so does
# the bot.
#   touch_test.sh <capybaraferry_headless> <out dir> [widths]
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/capybaraferry/LICENSE.
H=$1
O=${2:-/tmp}/capybaraferry-touch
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
[ "$(field "$s" st)" = 1 ] && [ "$(field "$s" x)" = 0 ] && ok "a tap on the title starts the run (the capybara stays put)" || ko "start: $s"
s=$(run right 120 "${START}60 touch 75%% 80%%\n")
[ "$(field "$s" x)" = 54 ] && ok "a finger held on the right half: it walks to the right edge" || ko "right: $s"
s=$(run left 120 "${START}60 touch 20%% 30%%\n")
[ "$(field "$s" x)" = -54 ] && ok "... on the left half: to the left one" || ko "left: $s"
s=$(run stop 160 "${START}60 touch 75%% 80%%\n75 up\n")
x=$(field "$s" x); [ "$x" -gt 10 ] && [ "$x" -lt 45 ] && ok "let go, it stops (at $x)" || ko "stop: $s"
s=$(run two 200 "${START}60 T1 touch 75%% 80%%\n100 T2 touch 20%% 80%%\n")
[ "$(field "$s" x)" = -54 ] && ok "two fingers: the last one put down wins" || ko "two: $s"
s=$(run cross 200 "${START}60 touch 75%% 80%%\n100 move 25%% 80%%\n")
[ "$(field "$s" x)" = -54 ] && ok "a finger that crosses the middle turns it round" || ko "cross: $s"

s=$(run paused 160 "${START}60 tap SELECT\n80 touch 80%% 50%%\n110 up\n120 tap SELECT\n")
[ "$(field "$s" x)" = 0 ] && [ "$(field "$s" paused)" = 0 ] && ok "paused: a finger does nothing" || ko "paused: $s"

# the game over: a tap goes back to the title
B="--opt bot=1 --opt botstop=20 --opt botruns=1"
s=$(run over 20000 "" "--width 320" "$B")
over=$(sed -n 's/.*run 1 over at frame \([0-9]*\).*/\1/p' "$O/over.log")
if [ "$(field "$s" st)" = 3 ] && [ -n "$over" ]; then ok "a run ends (the panel at frame $over)"
else ko "no game over: $s"; over=3000; fi
s=$(run back $((over + 70)) "$((over + 50)) tap-at 50%% 50%%\n" "--width 320" "$B")
[ "$(field "$s" st)" = 0 ] && ok "a tap on the game-over panel goes back to the title" || ko "back: $s"
s=$(run early $((over + 70)) "$((over + 10)) tap-at 50%% 50%%\n" "--width 320" "$B")
[ "$(field "$s" st)" = 3 ] && ok "not a tap before the panel's lock" || ko "early tap: $s"

# every screen: the same game
D="${START}250 touch 80%% 70%%\n300 up\n380 touch 10%% 70%%\n400 up\n600 touch 90%% 20%%\n700 up\n"
ref=$(run w320 1000 "$D")
bref=$(run b320 2400 "" "--width 320" "--opt bot=1")
for w in $WS 560 upright tablet; do
    scr="--width $w"; [ "$w" = upright ] && scr="--display 1080x2340 --visible"; [ "$w" = tablet ] && scr="--display 1200x1600 --visible"
    s=$(run "w$w" 1000 "$D" "$scr")
    [ "$(field "$s" hash)" = "$(field "$ref" hash)" ] && ok "screen $w: the same fingers, the same run as at 320" || ko "screen $w: $s / $ref"
    s=$(run "b$w" 2400 "" "$scr" "--opt bot=1")
    [ "$(field "$s" hash)" = "$(field "$bref" hash)" ] && ok "screen $w: the bot's run is that of 320" || ko "screen $w (bot): $s / $bref"
done
exit $fail
