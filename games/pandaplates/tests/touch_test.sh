#!/bin/sh
# Panda Plates touch controls (DESIGN.md "Controls", docs/spec.md "Touch"; rs_game.touch_native): headless runs with
# scripted fingers, checked on the final state's log line. A tap starts on the title; in play a finger put down in a
# pole's column sends the panda there and it shakes the pole by itself; a finger that slides sends it on; nothing while
# paused; a tap on the game-over panel goes back to the title. The same taps (in stage pixels) play the same at every
# width and on a phone held upright, and so does the bot.
#   touch_test.sh <pandaplates_headless> <out dir> [widths]
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/pandaplates/LICENSE.
H=$1
O=${2:-/tmp}/pandaplates-touch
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
[ "$(field "$s" st)" = 1 ] && [ "$(field "$s" hs)" = 1 ] && ok "a tap on the title starts the run (and sends the panda nowhere)" || ko "start: $s"

# pole 1 is at x 62, pole 8 at 258
s=$(run pole8 200 "${START}60 tap-at @258 @120\n")
[ "$(field "$s" x)" = 258 ] && ok "a tap in the last pole's column: the panda runs there" || ko "pole 8: $s"
s=$(run pole1 200 "${START}60 tap-at @70 @40\n")
[ "$(field "$s" x)" = 62 ] && ok "a tap near the first pole, high up: the same" || ko "pole 1: $s"
s=$(run slide 240 "${START}60 touch @258 @120\n100 move @174 @120\n104 up\n")
[ "$(field "$s" x)" = 174 ] && ok "a finger that slides to another column sends it on" || ko "slide: $s"
s=$(run roll 240 "${START}60 touch @258 @120\n100 move @246 @120\n104 up\n")
[ "$(field "$s" x)" = 258 ] && ok "a thumb that rolls a little does not" || ko "roll: $s"
s=$(run left 200 "20 touch 50%% 50%%\n30 up\n34 touch @258 @120\n")
[ "$(field "$s" x)" = 258 ] && ok "a finger held in play counts from its first frame" || ko "held: $s"
# a round of taps over the first three plates saves them (one tap each, the shaking is the panda's)
s=$(run save 900 "${START}300 tap-at @174 @120\n520 tap-at @118 @120\n640 tap-at @230 @120\n")
[ "$(field "$s" saves)" -ge 3 ] && ok "one tap a plate: $(field "$s" saves) saved, score $(field "$s" score)" || ko "saves: $s"

s=$(run paused 160 "${START}60 tap SELECT\n80 tap-at @258 @120\n120 tap SELECT\n")
[ "$(field "$s" hs)" = 1 ] && [ "$(field "$s" paused)" = 0 ] && ok "paused: a tap does nothing" || ko "paused: $s"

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
D="${START}400 tap-at @118 @120\n560 tap-at @174 @120\n720 touch @230 @120\n800 move @62 @120\n820 up\n"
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
