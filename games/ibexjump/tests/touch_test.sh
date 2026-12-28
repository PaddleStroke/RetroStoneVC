#!/bin/sh
# Ibex Ski Jump touch controls (DESIGN.md "Controls", docs/spec.md "Touch"; rs_game.touch_native): headless runs with
# scripted fingers, checked on the final state's log line. A tap starts on the title, a tap on the "+" makes room for a
# friend on the same phone; in play a finger anywhere is the button; nothing while paused; a tap on the game-over panel goes
# back to the title. The same fingers play the same at every width and on a phone held upright, and so does the bot.
#   touch_test.sh <ibexjump_headless> <out dir> [widths]
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/ibexjump/LICENSE.
H=$1
O=${2:-/tmp}/ibexjump-touch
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
[ "$(field "$s" st)" = 1 ] && [ "$(field "$s" phase)" = 0 ] && ok "a tap on the title starts the run" || ko "start: $s"
s=$(run gate 130 "${START}110 tap-at 10%% 90%%\n")
[ "$(field "$s" phase)" = 2 ] && ok "a tap anywhere: off the bar" || ko "gate: $s"
J="${START}110 tap-at 80%% 80%%\n247 touch 60%% 70%%\n440 up\n"
s=$(run jump 470 "$J")
[ "$(field "$s" jumps)" = 1 ] && [ "$(field "$s" jumped)" -ge 5 ] && [ "$(field "$s" beat)" = 1 ] && ok "a finger down at the lip, held, let go near the snow: $(field "$s" metres) m" || ko "jump: $s"
s=$(run move 470 "${START}110 tap-at 80%% 80%%\n247 touch 60%% 70%%\n300 move 20%% 30%%\n440 up\n")
[ "$(field "$s" metres)" = "$(field "$(run jump2 470 "$J")" metres)" ] && ok "a finger that wanders is still the button" || ko "move: $s"
s=$(run paused 200 "${START}100 tap SELECT\n120 tap-at 80%% 50%%\n140 tap SELECT\n")
[ "$(field "$s" phase)" = 1 ] && [ "$(field "$s" paused)" = 0 ] && ok "paused: a finger does nothing" || ko "paused: $s"

# friends on one phone: the "+" beside player 1, then again to leave
V="--display 1080x2340 --visible"
s=$(run plus 60 "20 tap-at 41%% 41.5%%\n" "$V")
[ "$(field "$s" st)" = 0 ] && [ "$(field "$s" players)" = 2 ] && [ "$(field "$s" couch)" = 1 ] && ok "a tap on the +: a friend joins on this phone" || ko "plus: $s"
s=$(run minus 80 "20 tap-at 41%% 41.5%%\n50 tap-at 41%% 41.5%%\n" "$V")
[ "$(field "$s" st)" = 0 ] && [ "$(field "$s" players)" = 1 ] && ok "... another one there: the friend leaves" || ko "minus: $s"
s=$(run couch 760 "${START}110 tap-at 80%% 80%%\n720 tap-at 50%% 80%%\n" "--width 320" "--opt couch=1 --opt players=2")
[ "$(field "$s" who)" = 1 ] && [ "$(field "$s" phase)" = 2 ] && ok "the same finger plays for the friend whose turn it is" || ko "couch: $s"

# the game over: a tap goes back to the title
B="--opt bot=1 --opt botstop=300 --opt botruns=1"
s=$(run over 20000 "" "--width 320" "$B")
over=$(sed -n 's/.*run 1 over at frame \([0-9]*\).*/\1/p' "$O/over.log")
if [ "$(field "$s" st)" = 2 ] && [ -n "$over" ]; then ok "a run ends (the panel at frame $over)"
else ko "no game over: $s"; over=3000; fi
s=$(run back $((over + 70)) "$((over + 50)) tap-at 50%% 50%%\n" "--width 320" "$B")
[ "$(field "$s" st)" = 0 ] && ok "a tap on the game-over panel goes back to the title" || ko "back: $s"
s=$(run early $((over + 70)) "$((over + 10)) tap-at 50%% 50%%\n" "--width 320" "$B")
[ "$(field "$s" st)" = 2 ] && ok "not a tap before the panel's lock" || ko "early tap: $s"

# every screen: the same game
D="${J}700 tap-at 70%% 70%%\n842 touch 30%% 60%%\n980 up\n"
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
