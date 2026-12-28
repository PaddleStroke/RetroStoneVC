#!/bin/sh
# Stork Softly touch controls (DESIGN.md "Controls", docs/spec.md "Touch"; rs_game.touch_native): headless runs with
# scripted fingers, checked on the final state's log line. A finger down anywhere is the button: it starts the run on the
# title, then held the stork rises, let go it sinks; a second finger takes over without a gap; nothing while paused; a tap
# on the game-over panel goes back to the title. The same fingers play the same at every width and on a phone held
# upright, and so does the bot.
#   touch_test.sh <storkexpress_headless> <out dir> [widths]
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/storkexpress/LICENSE.
H=$1
O=${2:-/tmp}/storkexpress-touch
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
[ "$(field "$s" st)" = 1 ] && [ "$(field "$s" hs)" = 1 ] && ok "a tap on the title starts the run" || ko "start: $s"

down=$(field "$(run sink 90 "$START")" y)
up=$(field "$(run rise 90 "${START}30 touch 50%% 50%%\n")" y)
[ "$up" -lt "$down" ] && ok "a finger held: the stork is higher (y $up) than with none ($down)" || ko "held: $up / $down"
low=$(field "$(run corner 90 "${START}30 touch 3%% 97%%\n")" y)
[ "$low" = "$up" ] && ok "anywhere on the screen" || ko "a corner: $low / $up"
two=$(field "$(run two 90 "${START}30 touch 50%% 50%%\n50 T2 touch 20%% 80%%\n60 up\n")" y)
[ "$two" = "$up" ] && ok "a second finger takes over without a gap" || ko "two fingers: $two / $up"
R=$(dirname "$H")/storkexpress_rules
if [ -x "$R" ]; then
    want=$($R script 4 1500 22 touch 2>&1 > "$O/play.body" | tr -d '\r')
    { echo "20 tap START"; cat "$O/play.body"; } > "$O/play.in"
    s=$(run play 1522 "$(sed 's/%/%%/g; s/$/\\n/' "$O/play.in" | tr -d '\n')")
    echo "$s" | grep -q "${want% *} .*${want#* } " && ok "a finger alone flies the bot's run: $want" || ko "play: $want / $s"
fi

s=$(run paused 160 "${START}60 tap SELECT\n80 touch 50%% 50%%\n120 up\n")
t=$(run paused2 100 "${START}60 tap SELECT\n")
[ "$(field "$s" y)" = "$(field "$t" y)" ] && [ "$(field "$s" paused)" = 1 ] && ok "paused: a finger does nothing" || ko "paused: $s / $t"

# the game over: a tap goes back to the title
B="--opt bot=1 --opt botstop=10 --opt botruns=1"
s=$(run over 6000 "" "--width 320" "$B")
over=$(sed -n 's/.*run 1 over at frame \([0-9]*\).*/\1/p' "$O/over.log")
if [ "$(field "$s" st)" = 3 ] && [ -n "$over" ]; then ok "a run ends (the panel at frame $over)"
else ko "no game over: $s"; over=3000; fi
s=$(run back $((over + 70)) "$((over + 50)) tap-at 50%% 50%%\n" "--width 320" "$B")
[ "$(field "$s" st)" = 0 ] && ok "a tap on the game-over panel goes back to the title" || ko "back: $s"
s=$(run early $((over + 70)) "$((over + 10)) tap-at 50%% 50%%\n" "--width 320" "$B")
[ "$(field "$s" st)" = 3 ] && ok "not a tap before the panel's lock" || ko "early tap: $s"

# every screen: the same game
D="${START}60 touch 50%% 50%%\n90 up\n130 touch 20%% 60%%\n160 up\n200 touch 50%% 50%%\n230 up\n270 touch 50%% 50%%\n300 up\n"
ref=$(run w320 500 "$D")
bref=$(run b320 2400 "" "--width 320" "--opt bot=1")
for w in $WS 560 upright; do
    scr="--width $w"; [ "$w" = upright ] && scr="--display 1080x2340 --visible"
    s=$(run "w$w" 500 "$D" "$scr")
    [ "$(field "$s" hash)" = "$(field "$ref" hash)" ] && ok "screen $w: the same fingers, the same run as at 320" || ko "screen $w: $s / $ref"
    s=$(run "b$w" 2400 "" "$scr" "--opt bot=1")
    [ "$(field "$s" hash)" = "$(field "$bref" hash)" ] && ok "screen $w: the bot's run is that of 320" || ko "screen $w (bot): $s / $bref"
done
exit $fail
