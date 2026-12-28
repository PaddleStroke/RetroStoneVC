#!/bin/sh
# Wingcase with one thumb (docs/spec.md "Touch"; rs_game.touch_native): scripted fingers, checked on the last state's log line.
#   touch_test.sh <headless binary> <out dir>
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/wingcase/LICENSE.
H=$1
O=${2:-/tmp}/wingcase-touch
mkdir -p "$O"
fail=0
ok() { echo "  ok   $1"; }
ko() { echo "  FAIL $1"; fail=1; }
run() {     # run <name> <frames> <script> [options]
    n=$1; f=$2
    printf "$3" > "$O/$n.input"
    shift 3
    $H $SCR --frames "$f" --input "$O/$n.input" --opt seed=4 --opt dump=1 --opt music=0 "$@" 2>&1 | grep "state:" | tail -1
}
field() { echo "$1" | sed -n "s/.* $2=\([^ ]*\).*/\1/p"; }
START="20 tap-at 50%% 50%%\n"
for scr in 320 427 520 1080x2340 1080x2520; do
    case $scr in *x*) SCR="--display $scr --visible";; *) SCR="--width $scr";; esac
    s=$(run title 60 "")
    [ "$(field "$s" scene)" = 0 ] && ok "$scr: the title waits" || ko "$scr title: $s"
    s=$(run start 60 "$START")
    [ "$(field "$s" scene)" = 2 ] && ok "$scr: a tap starts" || ko "$scr start: $s"
    y0=$(field "$s" y)
    s=$(run walk 100 "${START}60 touch 50%% 50%%\n62 move 50%% 56%%\n64 move 50%% 66%%\n95 up\n")
    y1=$(field "$s" y)
    [ "$y1" -gt $((y0 + 40)) ] && ok "$scr: a thumb that drags walks ($((y1 - y0)) px)" || ko "$scr walk: $y0 $s"
    if [ "${scr#*x}" = "$scr" ]; then a=$((scr / 2)); m="move $a 164"; t="touch $a 150"; else m="move 160 314"; t="touch 160 300"; fi
    s=$(run tip 100 "${START}60 $t\n62 $m\n95 up\n")
    y2=$(field "$s" y)
    [ "$y2" -gt $((y0 + 8)) ] && [ "$y2" -lt $((y0 + (y1 - y0) * 3 / 4)) ] && ok "$scr: a short drag tiptoes ($((y2 - y0)) px)" || ko "$scr tiptoe: $y0 $s"
    s=$(run talk 180 "${START}60 touch 50%% 60%%\n62 move 58%% 55%%\n64 move 62%% 48%%\n130 up\n150 tap-at 50%% 50%%\n")
    [ "$(field "$s" scene)" = 3 ] && ok "$scr: beside Aunt Sorrel a tap talks" || ko "$scr talk: $s"
    if [ "${scr#*x}" = "$scr" ]; then a="$((scr / 2 + 41)) 58"; else a="201 195"; fi
    s=$(run far 180 "${START}60 tap-at $a\n")
    [ "$(field "$s" scene)" = 3 ] && ok "$scr: a tap on Aunt Sorrel from afar: Tansy walks there and talks" || ko "$scr far: $s"
    # beside her (the talk tapped away) a tap on the path far below walks off and does not talk again
    t=""; for f in 240 300 360 420 480 540; do t="$t$f tap-at 50%% 50%%\\n"; done
    s=$(run beside 700 "${START}60 tap-at $a\n$t")
    y0=$(field "$s" y); sc=$(field "$s" scene)
    s=$(run leave 900 "${START}60 tap-at $a\n${t}720 tap-at 40%% 78%%\n")
    [ "$sc" = 2 ] && [ "$(field "$s" scene)" = 2 ] && [ "$(field "$s" y)" -gt $((y0 + 15)) ] && ok "$scr: a tap elsewhere walks away from her" || ko "$scr leave: $y0 $sc $s"
    # (the corner, from the visible edge)
    if [ "${scr#*x}" = "$scr" ]; then bx=18; by=222; else bx=78; by=460; fi
    s=$(run book 100 "${START}60 tap-at $bx $by\n")
    [ "$(field "$s" scene)" = 6 ] && ok "$scr: the notebook's button" || ko "$scr book: $s"
    s=$(run close 130 "${START}60 tap-at $bx $by\n100 tap-at 50%% $((by > 300 ? 456 : 216))\n")
    [ "$(field "$s" scene)" = 2 ] && ok "$scr: ... and its Close button" || ko "$scr close: $s"
    s=$(run page 100 "40 tap-at 50%% $((by > 300 ? 160 : 60))\n" --opt scene=book)
    [ "$(field "$s" sel)" -ge 0 ] && ok "$scr: a tap opens a page ($(field "$s" sel))" || ko "$scr page: $s"
    if [ "$scr" = 320 ]; then                           # 4:3: the tabs stand between the app's two corner buttons
        s=$(run tab 100 "40 tap-at 240 20\n" --opt scene=book)
        s2=$(run corner 100 "40 tap-at 300 20\n" --opt scene=book)
        [ "$(field "$s" tab)" = 2 ] && [ "$(field "$s2" tab)" = 0 ] && ok "$scr: the notebook's tabs, clear of the corners" || ko "$scr tab: $s / $s2"
    fi
    # the close-up: the ring glides to the finger, which goes to the ladybird
    if [ "${scr#*x}" = "$scr" ]; then r=52; else r=44; fi
    s=$(run ring 200 "20 touch 50%% 80%%\n26 move 50%% $r%%\n" --opt scene=catch --opt sp=0)
    s2=$(run noring 200 "" --opt scene=catch --opt sp=0)
    [ "$(field "$s" beads)" -gt "$(field "$s2" beads)" ] && ok "$scr: the ring comes to the finger ($(field "$s" beads) beads, $(field "$s2" beads) without)" || ko "$scr ring: $s / $s2"
    # the stump: a tap on a button plays a round
    if [ "${scr#*x}" = "$scr" ]; then tx=$((scr > 390 ? scr - 80 : scr - 50)); ty=60; else tx=100; ty=360; fi
    s=$(run show 130 "90 tap-at $tx $ty\n" --opt scene=show --opt who=1)
    [ "$(field "$s" phase)" = 2 ] && ok "$scr: a tap on a move plays it" || ko "$scr show: $s"
done
exit $fail
