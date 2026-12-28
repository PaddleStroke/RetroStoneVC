#!/bin/sh
# Tapir Trail touch controls (DESIGN.md "Controls", docs/spec.md "Touch"; rs_game.touch_native): headless runs with scripted
# fingers, checked on the final state's log line. The left half runs (which side of the thumb's turning point; sliding across
# turns), the right half jumps, the drop button uses the water; map, pause and the end panel by taps. The same fingers play the
# same at every width and on a phone held upright, and so does the bot.
#   touch_test.sh <tapirtrail_headless> <out dir> [widths]
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/tapirtrail/LICENSE.
H=$1
O=${2:-/tmp}/tapirtrail-touch
WS=${3:-427 520}
mkdir -p "$O"
fail=0
ok() { echo "  ok   $1"; }
ko() { echo "  FAIL $1"; fail=1; }
run() {     # run <name> <frames> <script> [screen options] [options]: the final state's log line
    printf "$3" > "$O/$1.input"
    $H ${4:---width 320} --frames "$2" --input "$O/$1.input" --opt strict=$STRICT --opt dump=1 --opt music=0 $5 2> "$O/$1.log" > /dev/null
    if grep -q "rs strict\]" "$O/$1.log"; then echo "  FAIL $1: strict mode" >&2; fi
    grep "state:" "$O/$1.log" | tail -1
}
field() { echo "$1" | sed -n "s/.* $2=\([^ ]*\).*/\1/p"; }
P="--opt ready=1"
STRICT=1
s0=$(run rest 60 "" "" "$P"); X=$(field "$s0" x) Y=$(field "$s0" y)

s=$(run title 80 "30 tap-at 50%% 50%%\n"); [ "$(field "$s" st)" = 1 ] && ok "a tap on the title: the map" || ko "title: $s"
s=$(run map 140 "30 tap-at 50%% 50%%\n90 tap-at 50%% 30%%\n"); [ "$(field "$s" st)" = 2 ] && ok "a tap on the map: the level" || ko "map: $s"
STRICT=0                                                      # (a tall screen, see below)
s=$(run tree 300 "60 tap-at 60%% 67%%\n220 tap-at 60%% 28%%\n" "--display 1080x2340 --visible" "--opt map=1 --opt unlock=1"); [ "$(field "$s" st)" = 2 ] && [ "$(field "$s" level)" = 2 ] && ok "upright: a tap on the second tree, then on the card: level 2" || ko "tree: $s"
s=$(run ending 420 "260 tap-at 70%% 80%%\n" "--display 1080x2340 --visible" "--opt end=1"); [ "$(field "$s" st)" = 4 ] && ok "the ending: a stray tap does not end it" || ko "ending: $s"
STRICT=1
s=$(run right 100 "60 touch 30%% 90%%\n" "" "$P"); [ "$(field "$s" x)" -gt $((X + 50)) ] && ok "the left thumb right of its middle: runs right" || ko "right: $s"
s=$(run left 200 "60 touch 30%% 90%%\n120 up\n121 touch 8%% 90%%\n160 up\n" "" "$P"); r=$(run left0 120 "60 touch 30%% 90%%\n" "" "$P")
[ "$(field "$s" x)" -lt "$(field "$r" x)" ] && ok "... left of it: back left" || ko "left: $s / $r"
s=$(run slide 112 "60 touch 30%% 90%%\n90 move 22%% 90%%\n" "" "$P"); r=$(run slide0 112 "60 touch 30%% 90%%\n" "" "$P")
[ "$(field "$s" x)" -lt $(($(field "$r" x) - 20)) ] && ok "a small slide of the resting thumb turns round" || ko "slide: $s / $r"
s=$(run stop 200 "60 touch 30%% 90%%\n90 up\n" "" "$P"); r=$(run stop2 260 "60 touch 30%% 90%%\n90 up\n" "" "$P")
[ "$(field "$s" x)" = "$(field "$r" x)" ] && ok "the thumb lifted: it stands" || ko "stop: $s / $r"
s=$(run jump 76 "60 touch 80%% 80%%\n" "" "$P"); [ "$(field "$s" y)" -lt $((Y - 30)) ] && [ "$(field "$s" x)" = "$X" ] && ok "the right thumb anywhere on its half: a jump" || ko "jump: $s"
a=$(run short 80 "60 touch 80%% 50%%\n63 up\n" "" "$P"); [ "$(field "$a" y)" -gt "$(field "$s" y)" ] && ok "a short touch: a lower jump" || ko "short: $a / $s"
s=$(run both 90 "60 T1 touch 30%% 90%%\n70 T2 touch 80%% 80%%\n" "" "$P"); [ "$(field "$s" y)" -lt "$Y" ] && [ "$(field "$s" x)" -gt $((X + 30)) ] && ok "both thumbs: a running jump" || ko "both: $s"
s=$(run paused 200 "60 tap SELECT\n80 T1 touch 70%% 90%%\n84 T1 up\n" "" "$P"); [ "$(field "$s" paused)" = 0 ] && [ "$(field "$s" y)" = "$Y" ] && ok "paused: a tap goes on, without a jump" || ko "paused: $s"
s=$(run quit 140 "60 tap SELECT\n80 tap-at 30%% 62%%\n" "" "$P"); [ "$(field "$s" st)" = 1 ] && ok "paused: a tap on MAP goes to the map" || ko "quit: $s"

s=$(run palm 196 "60 T2 touch 90%% 90%%\n180 T3 touch 75%% 70%%\n" "" "$P"); [ "$(field "$s" y)" -lt $((Y - 30)) ] && ok "a palm resting on the right half: a new touch jumps all the same" || ko "palm: $s"
s=$(run drift 90 "60 touch 30%% 90%%\n64 move 28%% 90%%\n" "" "$P"); r=$(run drift0 90 "60 touch 30%% 90%%\n" "" "$P")
[ "$(field "$s" x)" = "$(field "$r" x)" ] && ok "a thumb that drifts a little does not turn round" || ko "drift: $s / $r"

# every screen: the same game
D="60 T1 touch 30%% 90%%\n150 T2 touch 80%% 80%%\n165 T2 up\n240 T2 touch 90%% 50%%\n270 T2 up\n400 T1 up\n"
ref=$(run w320 600 "$D" "" "$P")
bref=$(run b320 1500 "" "--width 320" "$P --opt bot=1")
for w in $WS upright tablet; do
    STRICT=1; case $w in upright|tablet) STRICT=0;; esac      # (a tall screen's maps are taller than the guideline's console)
    scr="--width $w"; [ "$w" = upright ] && scr="--display 1080x2340 --visible"; [ "$w" = tablet ] && scr="--display 1200x1600 --visible"
    s=$(run "w$w" 600 "$D" "$scr" "$P")
    [ "$(field "$s" hash)" = "$(field "$ref" hash)" ] && ok "screen $w: the same fingers, the same run as at 320" || ko "screen $w: $s / $ref"
    s=$(run "b$w" 1500 "" "$scr" "$P --opt bot=1")
    [ "$(field "$s" hash)" = "$(field "$bref" hash)" ] && ok "screen $w: the bot's run is that of 320" || ko "screen $w (bot): $s / $bref"
done
exit $fail
