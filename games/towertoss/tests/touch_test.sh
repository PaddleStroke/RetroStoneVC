#!/bin/sh
# Gibbon Gongs touch controls (DESIGN.md "Controls", docs/spec.md "Touch"; rs_game.touch_native): headless runs with
# scripted fingers, checked on the final state's log line. The pull starts anywhere; only its direction and length count.
# The same fingers (in stage pixels) play the same at every width and on a phone held upright, and so does the bot.
#   touch_test.sh <towertoss_headless> <out dir> [widths]
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/towertoss/LICENSE.
H=$1
O=${2:-/tmp}/towertoss-touch
WS=${3:-427 520}
mkdir -p "$O"
fail=0
ok() { echo "  ok   $1"; }
ko() { echo "  FAIL $1"; fail=1; }
# run <name> <frames> <script> [screen options] [options]: the final state's log line
run() {
    printf "$3" > "$O/$1.input"
    $H ${4:---width 320} --frames "$2" --input "$O/$1.input" --opt strict=1 --opt dump=1 --opt music=0 \
        $5 2> "$O/$1.log" > /dev/null
    if grep -q "rs strict\]" "$O/$1.log"; then ko "$1: strict mode"; grep "rs strict\]" "$O/$1.log" | head -3; fi
    grep "state:" "$O/$1.log" | tail -1
}
field() { echo "$1" | sed -n "s/.* $2=\([^ ]*\).*/\1/p"; }
START="20 tap-at 50%% 50%%\n"

s=$(run title 60 "")
[ "$(field "$s" st)" = 0 ] && ok "the title waits (no touch)" || ko "the title did not wait: $s"
s=$(run start 90 "$START")
[ "$(field "$s" st)" = 2 ] && [ "$(field "$s" phase)" = 0 ] && ok "a tap on the title starts level 1 (and throws nothing)" || ko "start: $s"
s=$(run pull 100 "${START}60 touch @200 @120\n66 move @160 @140\n72 move @158 @162\n")
[ "$(field "$s" pulling)" = 1 ] && [ "$(field "$s" ang)" = 180 ] && [ "$(field "$s" used)" = 0 ] && ok "a finger down and back: it aims, 45 degrees" || ko "pull: $s"
s=$(run pull2 100 "${START}60 touch @280 @40\n66 move @240 @60\n72 move @238 @82\n")
[ "$(field "$s" ang)" = 180 ] && ok "... the same wherever the finger went down" || ko "pull elsewhere: $s"
P="${START}60 touch @200 @120\n66 move @160 @120\n72 move @140 @160\n"
s=$(run go 100 "${P}80 up\n")
[ "$(field "$s" phase)" = 2 ] && [ "$(field "$s" used)" = 1 ] && ok "let go: thrown" || ko "let go: $s"
s=$(run cancel 100 "${P}76 move @199 @121\n80 up\n")
[ "$(field "$s" used)" = 0 ] && ok "back where it was, let go: no throw" || ko "cancel: $s"
a=$(field "$(run flat 100 "${P}80 up\n")" ang)
s=$(run lift 100 "${P}78 move @137 @165\n80 up\n")
[ "$(field "$s" used)" = 1 ] && [ "$(field "$s" ang)" = "$a" ] && ok "a thumb that rolls as it lifts: the aim stays" || ko "lift: $s ($a)"
s=$(run flick 100 "${P}78 move @160 @176\n80 up\n")
[ "$(field "$s" used)" = 1 ] && [ "$(field "$s" ang)" != "$a" ] && ok "... a real move just before counts" || ko "flick: $s ($a)"
s=$(run after 400 "${P}80 up\n100 tap-at @40 @200\n112 touch @200 @120\n118 move @160 @130\n390 up\n")
[ "$(field "$s" used)" = 2 ] && ok "after the tap in flight a finger may pull for the next throw at once" || ko "after: $s"
s=$(run tap 110 "${P}80 up\n100 tap-at @40 @200\n")
[ "$(field "$s" tapped)" = 1 ] && ok "a tap anywhere in flight: the coconut dives" || ko "tap: $s"
s=$(run paused 140 "${START}50 tap SELECT\n60 touch @200 @120\n66 move @160 @120\n80 up\n120 tap SELECT\n")
[ "$(field "$s" used)" = 0 ] && [ "$(field "$s" paused)" = 0 ] && ok "a pull while paused does nothing" || ko "paused: $s"
s=$(run restart 160 "${P}80 up\n100 tap-at @214 @14\n")
[ "$(field "$s" st)" = 2 ] && [ "$(field "$s" level)" = 1 ] && [ "$(field "$s" used)" = 0 ] && ok "a tap on the arrow at the top, in flight: the level again" || ko "restart: $s"
s=$(run restart2 160 "${START}60 touch @214 @14\n66 move @180 @14\n72 move @160 @14\n80 up\n")
[ "$(field "$s" used)" = 0 ] && ok "... and a finger that went down on it throws nothing" || ko "restart2: $s"
for b in "map 120 1 0" "again 160 2 0" "on 200 2 1"; do
    set -- $b
    s=$(run "q$1" 170 "${P}80 up\n100 tap SELECT\n120 tap-at @$2 @146\n" "--width 320")
    [ "$(field "$s" st)" = "$3" ] && [ "$(field "$s" paused)" = 0 ] && { [ "$1" = map ] || [ "$(field "$s" used)" = "$4" ]; } && ok "the pause: a tap on '$1'" || ko "pause $1: $s"
done
# a finger already down when the next fruit comes to the hand pulls at once (the first throw is slowed down for the hand that shows the trick)
s=$(run early 700 "${P}80 up\n270 touch @200 @120\n276 move @150 @130\n600 up\n")
[ "$(field "$s" used)" = 2 ] && ok "a finger down before the next fruit is in the hand pulls it as soon as it is" || ko "early: $s"

# the map and the panel by finger (a level's place on the screen: draw.c cell_x, cell_y)
s=$(run map 120 "${START}60 tap-at @140 @52\n" "--width 320" "--opt stars=7")
[ "$(field "$s" st)" = 2 ] && [ "$(field "$s" level)" = 3 ] && ok "a tap on the map's third gong: level 3" || ko "map: $s"
s=$(run locked 120 "${START}60 tap-at @260 @198\n" "--width 320" "--opt stars=7")
[ "$(field "$s" st)" = 1 ] && ok "a locked one stays shut" || ko "locked: $s"
B="--opt bot=1 --opt ready=1 --opt botlevel=2 --opt seed=2"
s=$(run over 3000 "" "--width 320" "$B")
over=$(sed -n 's/.*run 1 over at frame \([0-9]*\).*/\1/p' "$O/over.log"); over=${over:-600}
for b in "map 120 1" "again 160 2" "on 200 2"; do
    set -- $b
    s=$(run "p$1" $((over + 100)) "$((over + 60)) tap-at @$2 @146\n" "--width 320" "$B")
    l=1; [ "$1" = on ] && l=2
    if [ "$(field "$s" st)" = "$3" ] && { [ "$1" = map ] || [ "$(field "$s" level)" = $l ]; }; then ok "the panel: a tap on '$1'"; else ko "panel $1: $s"; fi
done
s=$(run early2 $((over + 60)) "$((over + 10)) tap-at @200 @146\n" "--width 320" "$B")
[ "$(field "$s" st)" = 3 ] && ok "not a tap before the panel's lock" || ko "early tap: $s"

# every screen: the same game
D="${P}80 up\n105 tap-at @40 @200\n420 touch @200 @120\n426 move @160 @130\n432 move @142 @136\n450 up\n"
ref=$(run w320 900 "$D")
bref=$(run b320 1500 "" "--width 320" "--opt bot=1 --opt level=22 --opt ready=1 --opt botruns=3")
for w in $WS 560 upright; do
    scr="--width $w"; [ "$w" = upright ] && scr="--display 1080x2340 --visible"
    s=$(run "w$w" 900 "$D" "$scr")
    [ "$(field "$s" hash)" = "$(field "$ref" hash)" ] && ok "screen $w: the same fingers, the same fall as at 320" || ko "screen $w: $s / $ref"
    s=$(run "b$w" 1500 "" "$scr" "--opt bot=1 --opt level=22 --opt ready=1 --opt botruns=3")
    [ "$(field "$s" hash)" = "$(field "$bref" hash)" ] && ok "screen $w: the bot's run is that of 320" || ko "screen $w (bot): $s / $bref"
done
exit $fail
