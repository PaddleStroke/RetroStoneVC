#!/bin/sh
# Elephant Breeze: the UI screens (the house kit) as screenshots, checked: each screen renders, the screens differ,
# and the same run gives the same picture twice. Also makes games/elephantbreeze/docs/screenshots.
#   ui_test.sh <headless binary> <out dir> [scale]
# The screens of a phone held upright too, but in the runs of another width (RS_WIDTH).
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/elephantbreeze/LICENSE.
H=$1
O=${2:-/tmp/elephantbreeze-ui}
S=${3:-1}
mkdir -p "$O"
fail=0
ok() { echo "  ok   $1"; }
ko() { echo "  FAIL $1"; fail=1; }
run() { $H --scale "$S" --opt music=0 "$@" > "$O/log.txt" 2>&1; }

# the title alone and with player 2 (mid-pop, with its sparkles), and with a best score
run --frames 130 --shot 120:"$O/title.png"
printf "20 P2 tap A\n" > "$O/j1.input"
run --frames 130 --input "$O/j1.input" --shot 120:"$O/title-2-players.png"
rm -f "$O/best.srm"
run --frames 9000 --opt bot=1 --opt botstop=26 --opt seed=9 --opt ready=1 --opt botruns=1 --sram "$O/best.srm"
run --frames 130 --sram "$O/best.srm" --shot 120:"$O/title-best.png"
# the first lesson, then gardens at each hour of the day: hedges, wind, bees, a fountain
printf "30 tap A\n" > "$O/hint.input"
run --frames 130 --input "$O/hint.input" --opt seed=7 --shot 124:"$O/hint.png"
B="--opt bot=1 --opt botlevel=3 --opt seed=7 --opt ready=1"
run --frames 1000 $B --shot 900:"$O/play.png"
run --frames 400 $B --opt gate=5 --opt garden=3 --shot 380:"$O/play-hedge.png"
run --frames 400 $B --opt gate=9 --opt garden=21 --shot 330:"$O/play-wind.png"
run --frames 400 $B --opt gate=13 --opt garden=22 --shot 330:"$O/play-bees.png"
run --frames 400 $B --opt gate=6 --opt garden=8 --shot 290:"$O/play-fountain.png"
printf "300 tap SELECT\n" > "$O/pause.input"
run --frames 340 $B --input "$O/pause.input" --shot 330:"$O/pause.png"
run --frames 700 --opt bot=2 --opt seed=9 --opt ready=1 --shot 690:"$O/play-2-players.png"
# the end of a run: the bots stop playing at a score, the screen 60 frames after the panel's start
over() {    # over <name> <runner options>
    name=$1; shift
    run --frames 9000 "$@" --opt seed=9 --opt ready=1 --opt botruns=1
    f=$(sed -n 's/.*run 1 over at frame \([0-9]*\).*/\1/p' "$O/log.txt")
    if [ -n "$f" ]; then run --frames $((f + 70)) "$@" --opt seed=9 --opt ready=1 --opt botruns=1 --shot $((f + 60)):"$O/$name.png"
    else ko "the bot run for $name did not end"; fi
}
over gameover-medal --opt bot=1 --opt botstop=26
over gameover-2-players --opt bot=2 --opt botstop=20
shots="title title-2-players title-best hint play play-hedge play-wind play-bees play-fountain pause play-2-players gameover-medal gameover-2-players"
# a phone held upright
if [ -z "$RS_WIDTH" ]; then
    P="--display 1080x2340 --visible"
    run $P --frames 130 --shot 120:"$O/phone-title.png"
    run $P --frames 130 --sram "$O/best.srm" --shot 120:"$O/phone-title-best.png"
    printf "20 tap-at 50%% 50%%\n" > "$O/tap.input"
    run $P --frames 130 --input "$O/tap.input" --opt seed=7 --shot 124:"$O/phone-hint.png"
    run $P --frames 1000 $B --shot 900:"$O/phone-play.png"
    run $P --frames 400 $B --opt gate=13 --opt garden=22 --shot 330:"$O/phone-dusk.png"
    over phone-gameover $P --opt bot=1 --opt botstop=26
    shots="$shots phone-title phone-title-best phone-hint phone-play phone-dusk phone-gameover"
fi
n=0
for s in $shots; do
    n=$((n + 1))
    if [ -s "$O/$s.png" ]; then ok "screen: $s"; else ko "screen $s missing"; fi
done
d=$(for s in $shots; do md5sum "$O/$s.png" 2>/dev/null; done | awk '{print $1}' | sort -u | wc -l)
if [ "$d" -ge "$n" ]; then ok "the $n screens all differ"; else ko "only $d different screens of $n"; fi
cp "$O/title.png" "$O/title.1"
run --frames 130 --shot 120:"$O/title.png"
if cmp -s "$O/title.png" "$O/title.1"; then ok "the title renders the same twice"; else ko "the title differs between two runs"; fi
rm -f "$O/title.1" "$O/log.txt" "$O"/*.input "$O/best.srm"
exit $fail
