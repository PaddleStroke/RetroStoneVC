#!/bin/sh
# Kangaroo Rounds with a finger (DESIGN.md "Controls", docs/spec.md "Touch"; rs_game.touch_native): headless runs with
# scripted fingers, checked on the final state's log line. A tap starts on the title (beside the rival's name: another
# rival; on the second place: a friend on the same phone); in a bout the left half of the screen hops, the right half boops,
# wherever the thumb lands; two friends have a side each; a tap on the game-over panel goes back to the title. The same taps
# play the same at every width and on a phone held upright, and so does the bot.
#   touch_test.sh <kangaroorounds_headless> <out dir> [widths]
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/kangaroorounds/LICENSE.
H=$1
O=${2:-/tmp}/kangaroorounds-touch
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
START="20 tap-at 50%% 8%%\n"           # (the sky: nothing to choose there)
UP="--display 1080x2340 --visible"
NT="--opt teach=0"

s=$(run title 60 "")
[ "$(field "$s" st)" = 0 ] && ok "the title waits (no touch)" || ko "the title did not wait: $s"
for w in "--width 320" "$UP" "--display 1080x2200 --visible" "--display 720x1280 --visible" "--display 2340x1080 --visible"; do
    s=$(run start 50 "$START" "$w")
    [ "$(field "$s" st)" = 1 ] && ok "$w: a tap on the title starts the run" || ko "$w: start: $s"
    for at in "4%% 96%%" "24%% 90%%" "45%% 30%%"; do
        s=$(run hop 144 "${START}140 tap-at $at\n" "$w" "$NT")
        [ "$(field "$s" act)" = 1 ] && ok "$w: a tap at $at hops" || ko "$w: hop at $at: $s"
    done
    for at in "96%% 96%%" "76%% 90%%" "55%% 30%%"; do
        s=$(run boop 144 "${START}140 tap-at $at\n" "$w" "$NT")
        [ "$(field "$s" act)" = 2 ] && ok "$w: a tap at $at boops" || ko "$w: boop at $at: $s"
    done
    s=$(run kick 155 "${START}140 T1 touch 20%% 90%%\n148 T2 touch 80%% 90%%\n150 T1 up\n153 T2 up\n" "$w" "$NT")
    [ "$(field "$s" act)" = 3 ] && ok "$w: two thumbs, one after the other, still down: a kick" || ko "$w: kick: $s"
done
s=$(run held 230 "${START}140 touch 20%% 90%%\n225 up\n" "$UP" "$NT")
[ "$(field "$s" act)" != 1 ] && ok "a thumb that stays down hops once" || ko "held: $s"

# the title's choices, on a phone held upright (where they are: DESIGN.md "Screens")
s=$(run pick 60 "20 tap-at @84 @4\n" "$UP" "--opt rung=3")
[ "$(field "$s" st)" = 0 ] && [ "$(field "$s" pick)" = 2 ] && ok "a tap left of the rival's name: the one before" || ko "pick: $s"
s=$(run pick2 60 "20 tap-at @236 @4\n" "$UP" "--opt rung=3")
[ "$(field "$s" st)" = 0 ] && [ "$(field "$s" pick)" = 3 ] && ok "... right of it: not one that is still locked" || ko "pick2: $s"
s=$(run couch 60 "20 tap-at @218 @-20\n" "$UP")
[ "$(field "$s" st)" = 0 ] && [ "$(field "$s" players)" = 2 ] && [ "$(field "$s" couch)" = 1 ] && ok "a tap on the second place: a friend plays on this phone" || ko "couch: $s"
C="20 tap-at @218 @-20\n40 tap-at 50%% 8%%\n"
s=$(run couch2 163 "${C}158 T1 touch 23%% 93%%\n159 T2 touch 77%% 78%%\n161 T1 up\n162 T2 up\n" "$UP")
[ "$(field "$s" players)" = 2 ] && [ "$(field "$s" act)" = 1 ] && [ "$(field "$s" act2)" = 2 ] && ok "... each has a side: one hops, the other boops" || ko "couch2: $s"
s=$(run couch3 163 "${C}158 T1 touch 23%% 78%%\n159 T2 touch 77%% 93%%\n161 T1 up\n162 T2 up\n" "$UP")
[ "$(field "$s" act)" = 2 ] && [ "$(field "$s" act2)" = 1 ] && ok "... and the other way round" || ko "couch3: $s"

# the game over: a tap goes back to the title
s=$(run over 6000 "$START")
over=$(sed -n 's/.*run 1 over at frame \([0-9]*\).*/\1/p' "$O/over.log")
if [ -n "$over" ]; then ok "a run ends (the panel at frame $over)"; else ko "no game over"; over=3000; fi
s=$(run back $((over + 70)) "$START$((over + 50)) tap-at 50%% 50%%\n")
[ "$(field "$s" st)" = 0 ] && ok "a tap on the game-over panel goes back to the title" || ko "back: $s"
s=$(run early $((over + 70)) "$START$((over + 10)) tap-at 50%% 50%%\n")
[ "$(field "$s" st)" = 2 ] && ok "not a tap before the panel's lock" || ko "early tap: $s"

# every screen: the same game
D="${START}190 tap-at 20%% 90%%\n240 tap-at 20%% 90%%\n262 tap-at 80%% 90%%\n330 tap-at 80%% 90%%\n371 tap-at 20%% 90%%\n386 tap-at 80%% 90%%\n500 tap-at 80%% 90%%\n"
ref=$(run w320 900 "$D")
bref=$(run b320 2400 "" "--width 320" "--opt bot=1")
for w in $WS 560 upright; do
    scr="--width $w"; [ "$w" = upright ] && scr=$UP
    s=$(run "w$w" 900 "$D" "$scr")
    [ "$(field "$s" hash)" = "$(field "$ref" hash)" ] && ok "screen $w: the same taps, the same run as at 320" || ko "screen $w: $s / $ref"
    s=$(run "b$w" 2400 "" "$scr" "--opt bot=1")
    [ "$(field "$s" hash)" = "$(field "$bref" hash)" ] && ok "screen $w: the bot's run is that of 320" || ko "screen $w (bot): $s / $bref"
done
exit $fail
