#!/bin/sh
# Moonlit Squeak touch controls (DESIGN.md "Controls", docs/spec.md "Touch"; rs_game.touch_native): headless runs with
# scripted fingers, checked on the final state's log line: a tap starts on the title; a finger put down squeaks, slid it
# steers, held it is silence; a second finger squeaks; the way back starts at once at the cave's end; nothing while paused;
# a tap on the panel goes back. The same fingers play the same at every width and on a phone held upright.
#   touch_test.sh <moonlitsqueak_headless> <out dir> [widths]
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/moonlitsqueak/LICENSE.
H=$1
O=${2:-/tmp}/moonlitsqueak-touch
WS=${3:-427 520}
mkdir -p "$O"
fail=0
ok() { echo "  ok   $1"; }
ko() { echo "  FAIL $1"; fail=1; }
# run <name> <frames> <script> [screen options] [options]: the final state's log line
run() {
    echo "$3" > "$O/$1.input"
    $H ${4:---width 320} --frames "$2" --input "$O/$1.input" --opt seed=5 --opt strict=1 --opt dump=1 --opt music=0 \
        $5 2> "$O/$1.log" > /dev/null
    if grep -q "rs strict\]" "$O/$1.log"; then ko "$1: strict mode"; grep "rs strict\]" "$O/$1.log" | head -3; fi
    grep "state:" "$O/$1.log" | tail -1
}
field() { echo "$1" | sed -n "s/.* $2=\([^ ]*\).*/\1/p"; }
is() {      # is <what> <state line> <field=value>...
    what=$1; line=$2; shift 2
    for f in "$@"; do case " $line " in *" $f "*) ;; *) ko "$what: no $f in: $line"; return ;; esac; done
    ok "$what"
}
near() {    # near <what> <state line> <y> <field=value>...: the height within a pixel (it eases in)
    v=$(field "$2" y); w1=$1; l1=$2; y1=$3; shift 3
    if [ "$v" -ge $((y1 - 1)) ] && [ "$v" -le $((y1 + 1)) ]; then is "$w1" "$l1" "$@"; else ko "$w1: y=$v, not $y1"; fi
}
START="20 tap-at 50% 50%"
PHONE="--display 1080x2340 --visible"

is "the title waits (no touch)" "$(run title 60 "")" st=0
is "a tap on the title starts, and is not a squeak" "$(run start 100 "$START")" st=1 squeaks=0 y=128
is "... and the hints show a finger from then on" "$(run hints 60 "$START")" st=1 finger=1
is "a button on the title: the hints show the pad" "$(run pad 60 "20 tap A")" st=1 finger=0

first=
for w in 320 $WS phone; do
    if [ $w = phone ]; then d=$PHONE; y=230; else d="--width $w"; y=120; fi
    is "$w: a tap squeaks, the bat keeps its height" "$(run tap-$w 110 "$START
60 tap-at @150 @$y" "$d")" squeaks=1 y=128 steered=0
    is "$w: a finger held still: one squeak, then silence" "$(run hold-$w 200 "$START
60 touch @150 @$y" "$d")" squeaks=1 y=128 moon=4
    s=$(run slide-$w 110 "$START
60 touch @150 @$y
70 move @150 @$((y + 30))" "$d")
    near "$w: slid 30 px down, the bat 40" "$s" 168 squeaks=1 steered=1
    h=$(field "$s" hash); first=${first:-$h}
    [ "$h" = "$first" ] || ko "$w: not the run of 320: $h, $first"
    near "$w: lifted and put down elsewhere, the bat does not jump there" "$(run regrip-$w 150 "$START
60 touch @150 @$y
64 move @150 @$((y + 15))
80 up
110 touch @190 @$((y - 60))" "$d")" 148 squeaks=2
    is "$w: a second finger squeaks, the first still steers" "$(run second-$w 160 "$START
56 T1 touch @110 @$y
58 T1 move @110 @$((y + 15))
100 T2 tap-at @190 @$((y - 40))
120 T1 move @110 @$y" "$d")" squeaks=2 y=128
    # far past the cave's end and 15 px back: the bat is back in the air at once
    s=$(run past-$w 120 "$START
56 touch @110 @$((y - 30))
60 move @110 @$((y + 110))
90 move @110 @$((y + 95))" "$d" "--opt god=1")
    v=$(field "$s" y); if [ "$v" -ge 160 ] && [ "$v" -le 225 ]; then ok "$w: past the end, the way back starts at once ($v)"; else ko "$w: past the end: $s"; fi
done

is "paused: a finger does nothing" "$(run paused 200 "$START
50 tap SELECT
80 touch @150 @120
90 move @150 @160
110 up
120 tap SELECT")" squeaks=0 y=128 paused=0

# the game over: a tap goes back to the title, not before the panel's lock
s=$(run over 6000 "$START")
over=$(sed -n 's/.*run 1 over at frame \([0-9]*\).*/\1/p' "$O/over.log")
if [ "$(field "$s" st)" = 3 ] && [ -n "$over" ]; then ok "a run ends (the panel at frame $over)"; else ko "no game over: $s"; over=3000; fi
is "a tap on the game-over panel goes back to the title" "$(run back $((over + 65)) "$START
$((over + 50)) tap-at 50% 50%")" st=0
is "not a tap before the panel's lock" "$(run early $((over + 30)) "$START
$((over + 10)) tap-at 50% 50%")" st=3
exit $fail
