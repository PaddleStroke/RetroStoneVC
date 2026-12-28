#!/bin/sh
# Walrus Volley with a finger (DESIGN.md "Controls", docs/spec.md "Touch"; rs_game.touch_native): headless runs with
# scripted fingers, checked on the final state's log line. A tap starts on the title (on its sides: another rival; on the
# second place: a friend on the same phone); in play the left thumb runs, sliding from one button to the other, the right
# one jumps; two friends have half of the screen each; a tap on the game-over panel goes back to the title. The same taps
# play the same at every width and on a phone held upright, and so does the bot.
#   touch_test.sh <walrusvolley_headless> <out dir> [widths]
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/walrusvolley/LICENSE.
H=$1
O=${2:-/tmp}/walrusvolley-touch
WS=${3:-427 520}
mkdir -p "$O"
fail=0
ok() { echo "  ok   $1"; }
ko() { echo "  FAIL $1"; fail=1; }
# run <name> <frames> <script> [screen options] [options]: the final state's log line
run() {
    printf "$3" > "$O/$1.input"
    $H ${4:---width 320} --frames "$2" --input "$O/$1.input" --opt seed=4 --opt dump=1 --opt music=0 \
        $5 2> "$O/$1.log" > /dev/null
    grep "state:" "$O/$1.log" | tail -1
}
field() { echo "$1" | sed -n "s/.* $2=\([^ ]*\).*/\1/p"; }
START="20 tap-at 50%% 12%%\n"           # (the sky: nothing to choose there)
UP="--display 1080x2340 --visible"
L="6%% 88%%"; R="30%% 88%%"; J="88%% 88%%"

s=$(run title 60 "")
[ "$(field "$s" st)" = 0 ] && ok "the title waits (no touch)" || ko "the title did not wait: $s"
for w in "--width 320" "$UP" "--display 2340x1080 --visible"; do
    s=$(run start 50 "$START" "$w")
    [ "$(field "$s" st)" = 1 ] && ok "$w: a tap on the title starts the run" || ko "$w: start: $s"
    s=$(run right 150 "${START}60 touch $R\n140 up\n" "$w")
    [ "$(field "$s" x)" = 141 ] && ok "$w: a thumb on the right button runs to the net" || ko "$w: right: $s"
    s=$(run left 180 "${START}60 touch $R\n100 move $L\n170 up\n" "$w")
    [ "$(field "$s" x)" = 49 ] && ok "$w: sliding to the left button runs back, to the pillar" || ko "$w: left: $s"
    s=$(run jump 88 "${START}60 touch $J\n87 up\n" "$w")
    [ "$(field "$s" y)" -lt 155 ] && [ "$(field "$s" x)" = 96 ] && ok "$w: a thumb on the right side jumps" || ko "$w: jump: $s"
    s=$(run both 88 "${START}50 T1 touch $R\n60 T2 touch $J\n87 T2 up\n" "$w")
    [ "$(field "$s" y)" -lt 155 ] && [ "$(field "$s" x)" -gt 130 ] && ok "$w: two thumbs run and jump" || ko "$w: both: $s"
done

# the hints: running to the ring teaches the arrows; a ball lost far from the walrus brings them back
s=$(run hint 200 "${START}60 touch $R\n200 up\n" "$UP")
[ "$(field "$s" learnt)" = 0 ] && ok "running anywhere is not yet having learnt it" || ko "hint: $s"
s=$(run hint2 1500 "" "$UP" "--opt bot=1")
[ "$(field "$s" learnt)" = 3 ] && ok "running to the ring is, and a smash teaches the jump" || ko "hint2: $s"

# the title's choices, on a phone held upright (where they are: DESIGN.md "Screens")
s=$(run pick 60 "20 tap-at @80 @52\n" "$UP" "--opt rung=3")
[ "$(field "$s" st)" = 0 ] && [ "$(field "$s" pick)" = 2 ] && ok "a tap left of the rival's name: the one before" || ko "pick: $s"
s=$(run pick2 60 "20 tap-at @240 @52\n" "$UP" "--opt rung=3")
[ "$(field "$s" st)" = 0 ] && [ "$(field "$s" pick)" = 3 ] && ok "... right of it: not one that is still locked" || ko "pick2: $s"
s=$(run couch 60 "20 tap-at @135 @4\n" "$UP")
[ "$(field "$s" st)" = 0 ] && [ "$(field "$s" players)" = 2 ] && [ "$(field "$s" couch)" = 1 ] && ok "a tap on the second place: a friend plays on this phone" || ko "couch: $s"
s=$(run couch2 130 "20 tap-at @135 @4\n40 tap-at 50%% 12%%\n60 T1 touch 38%% 95%%\n62 T2 touch 58%% 95%%\n120 T1 up\n120 T2 up\n" "$UP")
[ "$(field "$s" players)" = 2 ] && [ "$(field "$s" x)" = 141 ] && [ "$(field "$s" x2)" = 179 ] && ok "... each has a half of the screen" || ko "couch2: $s"

# the game over: a tap goes back to the title
over=$(run over 6000 "$START" | cat; sed -n 's/.*run 1 over at frame \([0-9]*\).*/over \1/p' "$O/over.log")
over=$(echo "$over" | sed -n 's/^over //p')
if [ -n "$over" ]; then ok "a run ends (the panel at frame $over)"; else ko "no game over"; over=3000; fi
s=$(run back $((over + 70)) "$START$((over + 50)) tap-at 50%% 50%%\n")
[ "$(field "$s" st)" = 0 ] && ok "a tap on the game-over panel goes back to the title" || ko "back: $s"
s=$(run early $((over + 70)) "$START$((over + 10)) tap-at 50%% 50%%\n")
[ "$(field "$s" st)" = 2 ] && ok "not a tap before the panel's lock" || ko "early tap: $s"

# every screen: the same game
D="${START}210 touch $R\n230 up\n300 T2 touch $J\n330 T2 up\n420 touch $L\n445 move $R\n470 up\n700 T2 touch $J\n720 T2 up\n"
ref=$(run w320 1000 "$D")
bref=$(run b320 2400 "" "--width 320" "--opt bot=1")
for w in $WS 560 upright; do
    scr="--width $w"; [ "$w" = upright ] && scr=$UP
    s=$(run "w$w" 1000 "$D" "$scr")
    [ "$(field "$s" hash)" = "$(field "$ref" hash)" ] && ok "screen $w: the same taps, the same run as at 320" || ko "screen $w: $s / $ref"
    s=$(run "b$w" 2400 "" "$scr" "--opt bot=1")
    [ "$(field "$s" hash)" = "$(field "$bref" hash)" ] && ok "screen $w: the bot's run is that of 320" || ko "screen $w (bot): $s / $bref"
done
exit $fail
