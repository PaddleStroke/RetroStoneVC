#!/bin/sh
# Firefly Lasso touch controls (DESIGN.md "Controls", docs/spec.md "Touch"; rs_game.touch_native): headless runs with
# scripted fingers, checked on the final state's log line. A tap starts on the title; in a run the hero flies the line a
# finger draws: a circle round fireflies catches them, wherever it begins, and one that is not quite closed when the finger
# goes up closes itself; half a circle does not. A finger that stays down: the hero waits there. Nothing while paused; a tap
# on the game-over panel goes back to the title. The same fingers (in stage pixels) play the same at every width; a phone
# held upright has its tall glade.
#   touch_test.sh <fireflylasso_headless> <out dir> [widths]
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/fireflylasso/LICENSE.
H=$1
O=${2:-/tmp}/fireflylasso-touch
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
# arc <frame> <x> <y> <radius> <from, degrees> <degrees> <frames>: a finger draws it (stage px), then goes up
arc() {
    awk -v f="$1" -v x="$2" -v y="$3" -v r="$4" -v a="$5" -v d="$6" -v n="$7" 'BEGIN {
        for (k = 0; k <= n; k += 2) {
            b = (a + d * k / n) * 3.14159265 / 180
            printf "%d %s @%d @%d\\n", f + k, k ? "move" : "touch", x + r * cos(b), y + r * sin(b)
        }
        printf "%d up\\n", f + n + 2 }'
}
field() { echo "$1" | sed -n "s/.* $2=\([^ ]*\).*/\1/p"; }
START="20 tap-at 50%% 50%%\n"

s=$(run title 60 "")
[ "$(field "$s" st)" = 0 ] && ok "the title waits (no touch)" || ko "the title did not wait: $s"
s=$(run start 50 "$START")
[ "$(field "$s" st)" = 1 ] && [ "$(field "$s" path)" = 0 ] && ok "a tap on the title starts the run (and sends the hero nowhere)" || ko "start: $s"
near() { [ "$1" -ge $(($2 - 3)) ] && [ "$1" -le $(($2 + 3)) ]; }

# the glade's corner is at (8, 26) of the stage, the first three fireflies in its middle, (160, 120)
for a in 0 135 200 290; do
    s=$(run "circle$a" 230 "$START$(arc 60 160 120 36 $a 360 50)")
    [ "$(field "$s" loops)" = 1 ] && [ "$(field "$s" caught)" = 3 ] && ok "a circle round the first three catches them (from $a degrees)" || ko "circle $a: $s"
done
s=$(run left 230 "$START$(arc 60 160 120 40 90 -360 40)")
[ "$(field "$s" caught)" = 3 ] && ok "... the other way round too" || ko "left: $s"
s=$(run open 230 "$START$(arc 60 160 120 38 0 305 50)")
[ "$(field "$s" caught)" = 3 ] && ok "a circle that is not quite closed when the finger goes up closes itself" || ko "open: $s"
s=$(run half 150 "$START$(arc 60 160 120 44 20 170 40)")
[ "$(field "$s" loops)" = 0 ] && ok "half a circle does not" || ko "half: $s"
s=$(run fast 300 "$START$(arc 60 160 120 46 45 360 14)")
[ "$(field "$s" caught)" = 3 ] && ok "a circle drawn in a quarter of a second: the hero flies all of it" || ko "fast: $s"
s=$(run hold 260 "${START}60 touch @76 @162\n")
near "$(field "$s" x)" 68 && near "$(field "$s" y)" 136 && ok "a finger that stays down: the hero waits under it" || ko "hold: $s"
s=$(run held 90 "20 touch 50%% 50%%\n30 tap A\n60 move @76 @162\n")
[ "$(field "$s" path)" = 0 ] && [ "$(field "$s" x)" -gt 200 ] && ok "a finger that was down before the run draws nothing until it is put down again" || ko "held: $s"
s=$(run paused 160 "${START}60 tap SELECT\n$(arc 80 160 120 36 0 360 30)120 tap SELECT\n")
[ "$(field "$s" loops)" = 0 ] && [ "$(field "$s" paused)" = 0 ] && ok "paused: a finger does nothing" || ko "paused: $s"

# the game over: a tap goes back to the title
B="--opt bot=1 --opt botstop=30 --opt botruns=1"
s=$(run over 9000 "" "--width 320" "$B")
over=$(sed -n 's/.*run 1 over at frame \([0-9]*\).*/\1/p' "$O/over.log")
if [ "$(field "$s" st)" = 3 ] && [ -n "$over" ]; then ok "a run ends (the panel at frame $over)"
else ko "no game over: $s"; over=3000; fi
s=$(run back $((over + 70)) "$((over + 50)) tap-at 50%% 50%%\n" "--width 320" "$B")
[ "$(field "$s" st)" = 0 ] && ok "a tap on the game-over panel goes back to the title" || ko "back: $s"
s=$(run early $((over + 70)) "$((over + 10)) tap-at 50%% 50%%\n" "--width 320" "$B")
[ "$(field "$s" st)" = 3 ] && ok "not a tap before the panel's lock" || ko "early tap: $s"

# every width: the same game
D="$START$(arc 60 160 120 36 135 360 50)$(arc 200 100 80 40 0 360 60)400 touch @40 @150\n480 up\n"
ref=$(run w320 700 "$D")
bref=$(run b320 2400 "" "--width 320" "--opt bot=1")
for w in $WS 560; do
    s=$(run "w$w" 700 "$D" "--width $w")
    [ "$(field "$s" hash)" = "$(field "$ref" hash)" ] && ok "screen $w: the same fingers, the same run as at 320" || ko "screen $w: $s / $ref"
    s=$(run "b$w" 2400 "" "--width $w" "--opt bot=1")
    [ "$(field "$s" hash)" = "$(field "$bref" hash)" ] && ok "screen $w: the bot's run is that of 320" || ko "screen $w (bot): $s / $bref"
done
# a phone held upright: its first fireflies are at (160, 132) of the stage
s=$(run upright 230 "$START$(arc 60 160 132 34 0 360 50)" "--display 1080x2340 --visible")
[ "$(field "$s" caught)" = 3 ] && ok "upright: a circle round the first three catches them" || ko "upright: $s"
s=$(run quick 540 "$START$(arc 60 160 132 34 0 360 40)$(arc 200 184 238 28 90 350 24)$(arc 240 198 4 36 0 350 26)" "--display 1080x2340 --visible")
[ "$(field "$s" loops)" = 3 ] && [ "$(field "$s" caught)" = 9 ] && ok "upright: three quick circles, the last one while the hero still flies the second: all three" || ko "quick: $s"
s=$(run finger 4000 "" "--display 1080x2340 --visible" "--opt bot=1 --opt botfinger=1")
[ "$(field "$s" score)" -ge 50 ] && ok "upright: the bot's finger scores $(field "$s" score) in a minute" || ko "bot finger: $s"
exit $fail
