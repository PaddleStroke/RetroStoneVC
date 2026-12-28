#!/bin/sh
# Meerkat Freeze touch controls (DESIGN.md "Controls", docs/spec.md "Touch"; rs_game.touch_native): headless runs with
# scripted fingers, checked on the final state's log line. A tap starts on the title; in play a finger down anywhere runs,
# a finger up stops; nothing while paused; a tap on the game-over panel goes back to the title. The same fingers play the
# same at every width and on a phone held upright, and so does the bot.
#   touch_test.sh <meerkatfreeze_headless> <out dir> [widths]
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/meerkatfreeze/LICENSE.
H=$1
O=${2:-/tmp}/meerkatfreeze-touch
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
[ "$(field "$s" st)" = 1 ] && [ "$(field "$s" x)" = 0 ] && ok "a tap on the title starts the run (and does not run yet)" || ko "start: $s"

s=$(run hold 100 "${START}40 touch 50%% 80%%\n")
x1=$(field "$s" x)
[ "$(field "$s" ms)" = 2 ] && [ "$x1" -gt 60 ] && ok "a finger down runs (60 frames: $x1 px)" || ko "hold: $s"
s=$(run up 140 "${START}40 touch 50%% 80%%\n100 up\n")
x2=$(field "$s" x)
[ "$(field "$s" ms)" = 1 ] && [ $((x2 - x1)) -lt 24 ] && ok "a finger up stops ($((x2 - x1)) px on)" || ko "up: $s"
s=$(run corner 140 "${START}40 touch 5%% 5%%\n100 up\n")
[ "$(field "$s" x)" = "$x2" ] && ok "anywhere on the screen: the same" || ko "corner: $s"
s=$(run move 140 "${START}40 touch 5%% 5%%\n70 move 90%% 90%%\n100 up\n")
[ "$(field "$s" x)" = "$x2" ] && ok "a finger that wanders: the same" || ko "move: $s"
s=$(run first 100 "10 touch 50%% 50%%\n30 tap A\n")
[ "$(field "$s" st)" = 1 ] && [ "$(field "$s" x)" = 0 ] && ok "a finger left from the title does not run" || ko "first: $s"
s=$(run paused 160 "${START}60 tap SELECT\n80 touch 50%% 50%%\n120 tap SELECT\n")
[ "$(field "$s" x)" = 0 ] && [ "$(field "$s" paused)" = 0 ] && ok "a finger put down in the pause does not run after it" || ko "paused: $s"
# the whole of the red "!" is safe on a phone: the finger goes up 8 frames (touch and display) after its last picture; 12 more
# and the bird has seen it
s=$(run held 330 "${START}40 touch 50%% 80%%\n")
look=$(sed -n 's/.*bird looks at frame \([0-9]*\).*/\1/p' "$O/held.log" | head -1)
[ "$(field "$s" seen)" = 1 ] && [ "$(field "$s" score)" = 0 ] && ok "a finger that stays down is seen, the end (the look at frame ${look:=250})" || ko "held: $s"
s=$(run late 330 "${START}40 touch 50%% 80%%\n$((look + 7)) up\n")
[ "$(field "$s" seen)" = 0 ] && [ "$(field "$s" score)" -gt 0 ] && ok "let go 8 frames after the last picture of the \"!\": safe, $(field "$s" score) points" || ko "late: $s"
s=$(run toolate 330 "${START}40 touch 50%% 80%%\n$((look + 20)) up\n")
[ "$(field "$s" seen)" = 1 ] && ok "12 frames later still: seen" || ko "toolate: $s"
s=$(run bank 260 "${START}40 touch 50%% 80%%\n140 up\n")
[ "$(field "$s" score)" -gt 0 ] && [ "$(field "$s" seen)" = 0 ] && ok "a dash and a stop: $(field "$s" score) points" || ko "bank: $s"

# the game over: a tap goes back to the title
B="--opt bot=1 --opt botstop=300 --opt botruns=1"
s=$(run over 16000 "" "--width 320" "$B")
over=$(sed -n 's/.*run 1 over at frame \([0-9]*\).*/\1/p' "$O/over.log")
if [ "$(field "$s" st)" = 3 ] && [ -n "$over" ]; then ok "a run ends (the panel at frame $over)"
else ko "no game over: $s"; over=3000; fi
s=$(run back $((over + 70)) "$((over + 50)) tap-at 50%% 50%%\n" "--width 320" "$B")
[ "$(field "$s" st)" = 0 ] && ok "a tap on the game-over panel goes back to the title" || ko "back: $s"
s=$(run early $((over + 70)) "$((over + 10)) tap-at 50%% 50%%\n" "--width 320" "$B")
[ "$(field "$s" st)" = 3 ] && ok "not a tap before the panel's lock" || ko "early tap: $s"

# every screen: the same game
D="${START}40 touch 50%% 80%%\n140 up\n300 touch 20%% 60%%\n420 up\n600 touch 50%% 50%%\n760 up\n"
ref=$(run w320 1000 "$D")
bref=$(run b320 2400 "" "--width 320" "--opt bot=1")
for w in $WS 560 upright; do
    scr="--width $w"; [ "$w" = upright ] && scr="--display 1080x2340 --visible"
    s=$(run "w$w" 1000 "$D" "$scr")
    [ "$(field "$s" hash)" = "$(field "$ref" hash)" ] && ok "screen $w: the same fingers, the same run as at 320" || ko "screen $w: $s / $ref"
    s=$(run "b$w" 2400 "" "$scr" "--opt bot=1")
    [ "$(field "$s" hash)" = "$(field "$bref" hash)" ] && ok "screen $w: the bot's run is that of 320" || ko "screen $w (bot): $s / $bref"
done
exit $fail
