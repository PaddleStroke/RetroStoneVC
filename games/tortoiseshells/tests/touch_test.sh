#!/bin/sh
# Tortoise Shells touch controls (DESIGN.md "Controls", docs/spec.md "Touch"; rs_game.touch_native): headless runs with
# scripted fingers, checked on the final state's log line. A tap starts on the title; in play the left half is a stick, the
# right half the shell button (held: hides; tapped: spits a pea), both at once too; nothing while paused; a tap on the
# game-over panel goes back to the title. The bot's run is the same at every width and on a phone held upright, where the
# garden is only shown turned: the same moves, a quarter turned, play the same.
#   touch_test.sh <tortoiseshells_headless> <out dir> [widths]
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/tortoiseshells/LICENSE.
H=$1
O=${2:-/tmp}/tortoiseshells-touch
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
s=$(run start 95 "$START")
[ "$(field "$s" st)" = 1 ] && [ "$(field "$s" peas)" = 0 ] && ok "a tap on the title starts the run (and spits nothing)" || ko "start: $s"

x0=$(field "$s" x); y0=$(field "$s" y)
s=$(run right 150 "${START}100 touch @60 @150\n104 move @84 @150\n140 up\n")
[ "$(field "$s" x)" -gt $((x0 + 30)) ] && [ "$(field "$s" y)" = "$y0" ] && ok "a finger on the left half is a stick: right" || ko "right: $s"
s=$(run slant 150 "${START}100 touch @60 @150\n104 move @76 @134\n140 up\n")
[ "$(field "$s" x)" -gt $((x0 + 15)) ] && [ "$(field "$s" y)" -lt $((y0 - 15)) ] && ok "... and any direction" || ko "slant: $s"
s=$(run rest 150 "${START}100 touch @60 @150\n104 move @63 @152\n")
[ "$(field "$s" x)" = "$x0" ] && ok "a thumb that only rests there does not walk" || ko "rest: $s"
s=$(run hide 130 "${START}100 touch @260 @180\n140 up\n")
[ "$(field "$s" ts)" = 3 ] && ok "a finger held on the right half: into the shell" || ko "hide: $s"
s=$(run out 150 "${START}100 touch @260 @180\n130 up\n")
[ "$(field "$s" ts)" = 2 ] && [ "$(field "$s" peas)" = 0 ] && ok "... lifted: out again, no pea" || ko "out: $s"
s=$(run spit 125 "${START}100 tap-at @200 @60\n")
[ "$(field "$s" peas)" = 1 ] && ok "a tap there: a pea" || ko "spit: $s"
s=$(run both 160 "${START}100 touch @60 @150\n104 move @84 @150\n120 T2 touch @260 @180\n126 T2 up\n150 up\n")
[ "$(field "$s" peas)" = 1 ] && [ "$(field "$s" x)" -gt $((x0 + 40)) ] && ok "both thumbs: it walks and spits" || ko "both: $s"
s=$(run paused 160 "${START}100 tap SELECT\n110 touch @260 @180\n130 up\n140 tap SELECT\n")
[ "$(field "$s" ts)" = 2 ] && [ "$(field "$s" peas)" = 0 ] && [ "$(field "$s" paused)" = 0 ] && ok "paused: a finger does nothing" || ko "paused: $s"

# the game over: a tap goes back to the title
B="--opt bot=1 --opt botstop=6 --opt botruns=1"
s=$(run over 9000 "" "--width 320" "$B")
over=$(sed -n 's/.*run 1 over at frame \([0-9]*\).*/\1/p' "$O/over.log")
if [ "$(field "$s" st)" = 3 ] && [ -n "$over" ]; then ok "a run ends (the panel at frame $over)"
else ko "no game over: $s"; over=3000; fi
s=$(run back $((over + 70)) "$((over + 50)) tap-at 50%% 50%%\n" "--width 320" "$B")
[ "$(field "$s" st)" = 0 ] && ok "a tap on the game-over panel goes back to the title" || ko "back: $s"
s=$(run early $((over + 70)) "$((over + 10)) tap-at 50%% 50%%\n" "--width 320" "$B")
[ "$(field "$s" st)" = 3 ] && ok "not a tap before the panel's lock" || ko "early tap: $s"

# every screen: the same game. Upright the garden is turned: what goes right goes up there
D="${START}100 touch @60 @150\n104 move @84 @150\n150 up\n170 tap-at @260 @150\n230 touch @260 @150\n270 up\n"
U="${START}100 touch @110 @380\n104 move @110 @356\n150 up\n170 tap-at @220 @380\n230 touch @220 @380\n270 up\n"
ref=$(run w320 600 "$D")
bref=$(run b320 2400 "" "--width 320" "--opt bot=1")
for w in $WS 560 upright; do
    scr="--width $w"; d=$D; [ "$w" = upright ] && scr="--display 1080x2340 --visible" && d=$U
    s=$(run "w$w" 600 "$d" "$scr")
    [ "$(field "$s" hash)" = "$(field "$ref" hash)" ] && ok "screen $w: the same moves, the same run as at 320" || ko "screen $w: $s / $ref"
    s=$(run "b$w" 2400 "" "$scr" "--opt bot=1")
    [ "$(field "$s" hash)" = "$(field "$bref" hash)" ] && ok "screen $w: the bot's run is that of 320" || ko "screen $w (bot): $s / $bref"
done
exit $fail
