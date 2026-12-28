#!/bin/sh
# Pinball Pond touch controls (DESIGN.md "Controls", docs/spec.md "Touch"; rs_game.touch_native): headless runs with
# scripted fingers, checked on the final state's log line. A tap starts on the title, or adds a player on the next free
# place; in play each half of the screen is a flipper, held as long as the finger, and either one launches the ball when it
# is let go; nothing while paused; a tap on the results goes back to the title. The same taps (in stage pixels) play the
# same at every width and on a phone held upright, and so does the bot.
#   touch_test.sh <pinballpond_headless> <out dir> [widths]
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/pinballpond/LICENSE.
H=$1
O=${2:-/tmp}/pinballpond-touch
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
s=$(run start 90 "$START")
[ "$(field "$s" st)" = 1 ] && [ "$(field "$s" ball)" = 1 ] && ok "a tap on the title starts the run (and launches nothing)" || ko "start: $s"
s=$(run launch 140 "${START}60 touch @60 @200\n80 up\n")
[ "$(field "$s" ball)" = 2 ] && ok "a finger held and let go launches the ball" || ko "launch: $s"
P="${START}60 touch @60 @200\n80 up\n"
s=$(run left 310 "${P}300 touch @60 @120\n")
[ "$(field "$s" up)" = 10 ] && ok "a finger on the left half holds the left flipper up" || ko "left: $s"
s=$(run right 310 "${P}300 touch @260 @120\n")
[ "$(field "$s" up)" = 01 ] && ok "on the right half the right one" || ko "right: $s"
s=$(run both 320 "${P}300 T1 touch @60 @120\n304 T2 touch @260 @60\n")
[ "$(field "$s" up)" = 11 ] && ok "two fingers: both" || ko "both: $s"
s=$(run letgo 330 "${P}300 touch @60 @120\n310 up\n")
[ "$(field "$s" up)" = 00 ] && ok "let go, it falls back" || ko "let go: $s"
s=$(run paused 340 "${P}200 tap SELECT\n220 touch @60 @120\n300 tap SELECT\n")
[ "$(field "$s" up)" = 00 ] && [ "$(field "$s" paused)" = 0 ] && ok "a finger put down while paused does nothing" || ko "paused: $s"
# the next player's place: on a 4:3 stage slot 2 is at (156, 148) (the kit's hu_slot_pos)
s=$(run plus 60 "20 tap-at @140 @148\n")
[ "$(field "$s" players)" = 2 ] && [ "$(field "$s" st)" = 0 ] && ok "a tap on the next free place: two players on this phone" || ko "plus: $s"

# the game over: a tap goes back to the title
B="--opt bot=1 --opt botstop=60 --opt botruns=1"
s=$(run over 6000 "" "--width 320" "$B")
over=$(sed -n 's/.*run 1 over at frame \([0-9]*\).*/\1/p' "$O/over.log")
if [ "$(field "$s" st)" = 2 ] && [ -n "$over" ]; then ok "a run ends (the panel at frame $over)"
else ko "no game over: $s"; over=3000; fi
s=$(run back $((over + 70)) "$((over + 50)) tap-at 50%% 50%%\n" "--width 320" "$B")
[ "$(field "$s" st)" = 0 ] && ok "a tap on the game-over panel goes back to the title" || ko "back: $s"
s=$(run early $((over + 70)) "$((over + 10)) tap-at 50%% 50%%\n" "--width 320" "$B")
[ "$(field "$s" st)" = 2 ] && ok "not a tap before the panel's lock" || ko "early tap: $s"

# every screen: the same game
D="${START}60 touch @60 @200\n80 up\n300 tap-at @60 @120\n360 tap-at @260 @60\n420 touch @60 @120\n470 up\n520 tap-at @260 @120\n580 tap-at @60 @60\n"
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
