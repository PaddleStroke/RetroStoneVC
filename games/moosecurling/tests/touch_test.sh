#!/bin/sh
# Moose Curling touch controls (DESIGN.md "Controls", docs/spec.md "Touch"; rs_game.touch_native): headless runs with
# scripted fingers, checked on the final state's log line: the title (start, a friend on the same phone), the target
# dragged or tapped, the curl, the throw held and let go, the broom rubbed or tapped, the game-over panel. The bot's run
# is the same on every screen.
#   touch_test.sh <moosecurling_headless> <out dir> [widths]
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/moosecurling/LICENSE.
H=$1
O=${2:-/tmp}/moosecurling-touch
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
START="20 tap-at 50%% 6%%\n"

s=$(run title 60 "")
[ "$(field "$s" st)" = 0 ] && ok "the title waits (no touch)" || ko "the title did not wait: $s"
s=$(run start 50 "$START")
[ "$(field "$s" st)" = 1 ] && ok "a tap on the title starts the run" || ko "start: $s"
# the curl's button in the lower left corner, the throw's in the lower right one
for w in 320 $WS upright; do
    scr="--width $w"; bx=36; tx=284; by=208; ty=208
    [ "$w" = 320 ] || [ "$w" = upright ] || { o=$(((w - 320) / 2)); bx=$((44 - o)); tx=$((276 + o)); }
    [ "$w" = upright ] && { scr="--display 1080x2340 --visible"; bx=50; tx=270; by=478; ty=478; }
    s=$(run "tap$w" 200 "${START}150 tap-at @120 @130\n" "$scr")
    [ "$(field "$s" tx)" = 120 ] && ok "$w: a tap on the ice puts the target there (120,$(field "$s" ty))" || ko "$w tap: $s"
    s=$(run "drag$w" 200 "${START}150 touch @160 @150\n160 move @190 @130\n170 up\n" "$scr")
    [ "$(field "$s" tx)" = 190 ] && [ "$(field "$s" ty)" = 84 ] && ok "$w: a finger drags the target, without covering it" || ko "$w drag: $s"
    a=$(field "$(run "nocurl$w" 200 "$START" "$scr" "--opt couch=1 --opt ready=1")" spin)
    s=$(run "nobutton$w" 200 "${START}150 tap-at @$bx @$by\n" "$scr")
    [ "$(field "$s" spin)" = "$a" ] && [ "$(field "$s" tx)" = 160 ] && ok "$w: no curl button for the very first throw" || ko "$w no button: $s"
    s=$(run "curl$w" 200 "${START}150 tap-at @$bx @$by\n" "$scr" "--opt couch=1 --opt ready=1")
    [ "$(field "$s" spin)" = "$((-a))" ] && [ "$(field "$s" tx)" = 160 ] && ok "$w: the left button turns the curl over" || ko "$w curl: $s"
    s=$(run "throw$w" 300 "${START}150 touch @$tx @$ty\n220 up\n" "$scr")
    [ "$(field "$s" phase)" = 3 ] && ok "$w: the right button held and let go: the throw" || ko "$w throw: $s"
    s=$(run "rub$w" 380 "${START}150 touch @$tx @$ty\n220 up\n280 touch @150 @120\n290 move @190 @120\n300 move @150 @120\n310 move @190 @120\n320 move @150 @120\n330 up\n340 tap-at @100 @90\n350 tap-at @100 @90\n" "$scr")
    [ "$(field "$s" strokes)" -ge 6 ] && ok "$w: a finger that rubs or taps sweeps ($(field "$s" strokes) strokes)" || ko "$w rub: $s"
done
s=$(run stone 300 "${START}150 touch @160 @500\n220 up\n" "--display 1080x2340 --visible")
[ "$(field "$s" phase)" = 3 ] && ok "upright: the stone itself held and let go: the throw too" || ko "stone: $s"
s=$(run far 600 "${START}150 touch @270 @478\n280 up\n" "--display 1080x2340 --visible")
[ "$(field "$s" learnt)" = 0 ] && [ "$(field "$s" turn)" = 1 ] && ok "a first throw far off the target: the hold is shown once more" || ko "far: $s"
# the rival hurried until its throw is over: neither one press too many nor the A still held is a throw of one's own
RIVAL="${START}150 touch @284 @208\n228 up\n"
s=$(run slip 810 "${RIVAL}600 touch @284 @208\n733 up\n745 touch @284 @208\n785 up\n")
[ "$(field "$s" phase)" = 1 ] && [ "$(field "$s" turn)" = 2 ] && ok "a press that still meant the rival throws nothing" || ko "slip: $s"
s=$(run slippad 810 "${RIVAL}600 A\n785 -\n")
[ "$(field "$s" phase)" = 1 ] && [ "$(field "$s" turn)" = 2 ] && ok "an A held since the rival's throw throws nothing" || ko "slip, pad: $s"
s=$(run after 860 "${RIVAL}600 touch @284 @208\n733 up\n775 touch @284 @208\n835 up\n")
[ "$(field "$s" phase)" -ge 2 ] && [ "$(field "$s" turn)" = 2 ] && ok "the next press does" || ko "after: $s"
s=$(run hold 300 "${START}60 touch @284 @208\n300 up\n")
[ "$(field "$s" phase)" = 1 ] && ok "a finger that skipped the rival's entrance throws nothing" || ko "hold: $s"
s=$(run two 300 "${START}150 T1 touch @284 @208\n160 T2 touch @120 @100\n200 T2 up\n220 T1 up\n")
[ "$(field "$s" st)" = 1 ] && [ "$(field "$s" phase)" = 3 ] && ok "a second finger during the charge does not stop it" || ko "two fingers: $s"
s=$(run paused 260 "${START}150 tap SELECT\n170 tap-at @100 @130\n200 tap SELECT\n")
[ "$(field "$s" tx)" = 160 ] && [ "$(field "$s" paused)" = 0 ] && ok "paused: a tap does nothing" || ko "paused: $s"

# the friends on one phone: the "+" beside player 1
P="--display 1080x2340 --visible"
s=$(run plus 60 "20 tap-at @136 @167\n" "$P")
[ "$(field "$s" st)" = 0 ] && [ "$(field "$s" players)" = 2 ] && [ "$(field "$s" couch)" = 1 ] && ok "a tap on the + seats a friend" || ko "plus: $s"
s=$(run plus4 90 "20 tap-at @136 @167\n35 tap-at @208 @167\n50 tap-at @280 @167\n" "$P")
[ "$(field "$s" players)" = 4 ] && ok "... up to four" || ko "plus4: $s"
s=$(run minus 90 "20 tap-at @136 @167\n40 tap-at @136 @167\n" "$P")
[ "$(field "$s" players)" = 1 ] && ok "a tap on the last one: it leaves" || ko "minus: $s"
s=$(run couch 1100 "160 touch @270 @478\n230 up\n1000 touch @270 @478\n1070 up\n" "$P" "--opt couch=1 --opt ready=1")
[ "$(field "$s" turn)" -ge 1 ] && [ "$(field "$s" side)" = 1 ] && ok "one phone: each throws in turn" || ko "couch: $s"

# the game over: a tap goes back to the title
B="--opt bot=1 --opt botstop=1 --opt botlevel=2 --opt ready=1 --opt seed=8 --opt botruns=1"
s=$(run over 16000 "" "--width 320" "$B")
over=$(sed -n 's/.*run 1 over at frame \([0-9]*\).*/\1/p' "$O/over.log")
if [ "$(field "$s" st)" = 2 ] && [ -n "$over" ]; then ok "a run ends (the panel at frame $over)"
else ko "no game over: $s"; over=9000; fi
s=$(run back $((over + 60)) "$((over + 50)) tap-at 50%% 50%%\n" "--width 320" "$B")
[ "$(field "$s" st)" = 0 ] && ok "a tap on the game-over panel goes back to the title" || ko "back: $s"
s=$(run early $((over + 30)) "$((over + 10)) tap-at 50%% 50%%\n" "--width 320" "$B")
[ "$(field "$s" st)" = 2 ] && ok "not a tap before the panel's lock" || ko "early tap: $s"

# every screen: the same game
bref=$(run b320 3000 "" "--width 320" "--opt bot=1")
for w in $WS 560 upright; do
    scr="--width $w"; [ "$w" = upright ] && scr="$P"
    s=$(run "b$w" 3000 "" "$scr" "--opt bot=1")
    [ "$(field "$s" hash)" = "$(field "$bref" hash)" ] && ok "screen $w: the bot's run is that of 320" || ko "screen $w (bot): $s / $bref"
done
exit $fail
