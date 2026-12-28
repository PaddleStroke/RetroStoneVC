#!/bin/sh
# Elephant Breeze touch controls (DESIGN.md "Controls", docs/spec.md "Touch"; rs_game.touch_native): headless runs with
# scripted fingers, checked on the final state's log line. A tap starts on the title; in play the elephant walks to the
# finger's column and blows there for as long as it is held, the last of two fingers wins; nothing while paused; a tap on the game-over
# panel goes back to the title. The same fingers play the same at every width and on a phone held upright, and so does
# the bot.
#   touch_test.sh <elephantbreeze_headless> <out dir> [widths]
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/elephantbreeze/LICENSE.
H=$1
O=${2:-/tmp}/elephantbreeze-touch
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
[ "$(field "$s" st)" = 1 ] && [ "$(field "$s" blow)" = 0 ] && ok "a tap on the title starts the run (nobody blows yet)" || ko "start: $s"
x0=$(field "$(run still 130 "$START")" x)
s=$(run right 130 "${START}70 touch 200 150\n")
x1=$(field "$s" x)
[ "$x1" -gt $((x0 + 40)) ] && [ "$(field "$s" blow)" = 12 ] && ok "a finger to the right: it walks there ($x0 -> $x1) and blows" || ko "right: $s"
s=$(run left 130 "${START}70 touch 70 60\n")
[ "$(field "$s" x)" -lt "$x0" ] && [ "$(field "$s" blow)" = 12 ] && ok "... to the left, at any height" || ko "left: $s"
s=$(run far 85 "${START}70 touch 250 150\n")
[ "$(field "$s" blow)" = 0 ] && ok "not a breath on its way there" || ko "far: $s"
s=$(run stop 160 "${START}70 touch 200 150\n130 up\n")
[ "$(field "$s" blow)" = 0 ] && ok "let go, it stops" || ko "stop: $s"
s=$(run two 160 "${START}70 T1 touch 200 150\n100 T2 touch 70 150\n")
[ "$(field "$s" x)" -lt "$x0" ] && ok "two fingers: the last one put down wins" || ko "two: $s"
s=$(run slide 160 "${START}70 touch 200 150\n100 move 70 150\n")
[ "$(field "$s" x)" -lt "$x0" ] && ok "it follows a finger that slides" || ko "slide: $s"

t0=$(field "$(run pause0 62 "${START}60 tap SELECT\n")" t)
s=$(run paused 120 "${START}60 tap SELECT\n80 touch 200 150\n110 up\n")
[ "$(field "$s" t)" = "$t0" ] && [ "$(field "$s" paused)" = 1 ] && ok "paused: a finger does nothing" || ko "paused: $s"

# the game over: a tap goes back to the title
B="--opt bot=1 --opt botstop=8 --opt botruns=1"
s=$(run over 20000 "" "--width 320" "$B")
over=$(sed -n 's/.*run 1 over at frame \([0-9]*\).*/\1/p' "$O/over.log")
if [ "$(field "$s" st)" = 2 ] && [ -n "$over" ]; then ok "a run ends (the panel at frame $over)"
else ko "no game over: $s"; over=3000; fi
s=$(run back $((over + 70)) "$((over + 50)) tap-at 50%% 50%%\n" "--width 320" "$B")
[ "$(field "$s" st)" = 0 ] && ok "a tap on the game-over panel goes back to the title" || ko "back: $s"
s=$(run early $((over + 70)) "$((over + 10)) tap-at 50%% 50%%\n" "--width 320" "$B")
[ "$(field "$s" st)" = 2 ] && ok "not a tap before the panel's lock" || ko "early tap: $s"

# every screen: the same game
# (a finger's place is a column of the stage: the script puts it on the same one on each screen)
script() { printf '%s' "${START}100 touch $(($1 + 90)) 120\n170 up\n200 touch $(($1 + 110)) 150\n260 move $(($1 + 160)) 150\n330 up\n400 touch $(($1 + 100)) 60\n430 up\n"; }
ref=$(run w320 600 "$(script 0)")
bref=$(run b320 2400 "" "--width 320" "--opt bot=1")
for w in $WS 560 upright tablet; do
    scr="--width $w"; dx=0
    case $w in upright) scr="--display 1080x2340 --visible";; tablet) scr="--display 1200x1600 --visible";; *) dx=$(((w - 320) / 2));; esac
    s=$(run "w$w" 600 "$(script $dx)" "$scr")
    [ "$(field "$s" hash)" = "$(field "$ref" hash)" ] && ok "screen $w: the same fingers, the same run as at 320" || ko "screen $w: $s / $ref"
    s=$(run "b$w" 2400 "" "$scr" "--opt bot=1")
    [ "$(field "$s" hash)" = "$(field "$bref" hash)" ] && ok "screen $w: the bot's run is that of 320" || ko "screen $w (bot): $s / $bref"
done
exit $fail
