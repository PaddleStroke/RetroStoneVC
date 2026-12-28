#!/bin/sh
# Capybara Ferry: the UI screens (the house kit) as screenshots, checked: each screen renders, the screens differ,
# and the same run gives the same picture twice. Also makes games/capybaraferry/docs/screenshots.
#   ui_test.sh <headless binary> <out dir> [scale]
# The screens of a phone held upright too, but in the runs of another width (RS_WIDTH).
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/capybaraferry/LICENSE.
H=$1
O=${2:-/tmp/capybaraferry-ui}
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
run --frames 9000 --opt bot=1 --opt botstop=60 --opt seed=5 --opt ready=1 --opt botruns=1 --sram "$O/best.srm"
run --frames 130 --sram "$O/best.srm" --shot 120:"$O/title-best.png"
# the first lesson, then the river's four moods
printf "30 tap A\n" > "$O/hint.input"
run --frames 330 --input "$O/hint.input" --opt seed=7 --shot 320:"$O/hint.png"
B="--opt bot=1 --opt botlevel=2 --opt seed=7 --opt ready=1"
run --frames 3700 $B --shot 1000:"$O/play.png" --shot 1700:"$O/play-swell.png" --shot 2700:"$O/play-wind.png" --shot 3560:"$O/play-rain.png"
# somebody clings to the raft (an arrow: over there!), falls in; a capybara that wears a lifebuoy
C="--opt bot=1 --opt seed=8 --opt ready=1"
run --frames 4480 $C --shot 4400:"$O/clings.png" --shot 4470:"$O/falls-in.png"
run --frames 4010 --opt bot=1 --opt seed=3 --opt ready=1 --shot 4000:"$O/lifebuoy.png"
printf "1500 tap SELECT\n" > "$O/pause.input"
run --frames 1540 $B --input "$O/pause.input" --shot 1530:"$O/pause.png"
run --frames 1520 --opt bot=2 --opt seed=9 --opt ready=1 --shot 1500:"$O/play-2-players.png"
# the end of a run: the bots stop playing at a score, the screen 60 frames after the panel's start
over() {    # over <name> <runner options>
    name=$1; shift
    run --frames 9000 "$@" --opt seed=5 --opt ready=1 --opt botruns=1
    f=$(sed -n 's/.*run 1 over at frame \([0-9]*\).*/\1/p' "$O/log.txt")
    if [ -n "$f" ]; then run --frames $((f + 70)) "$@" --opt seed=5 --opt ready=1 --opt botruns=1 --shot $((f + 60)):"$O/$name.png"
    else ko "the bot run for $name did not end"; fi
}
over gameover-medal --opt bot=1 --opt botstop=60
over results-2-players --opt bot=2 --opt botstop=20
shots="title title-2-players title-best hint play play-swell play-wind play-rain clings falls-in lifebuoy pause play-2-players gameover-medal results-2-players"
# a phone held upright
if [ -z "$RS_WIDTH" ]; then
    P="--display 1080x2340 --visible"
    run $P --frames 130 --shot 120:"$O/phone-title.png"
    run $P --frames 130 --sram "$O/best.srm" --shot 120:"$O/phone-title-best.png"
    printf "20 tap-at 50%% 50%%\n" > "$O/tap.input"
    run $P --frames 330 --input "$O/tap.input" --opt seed=7 --shot 320:"$O/phone-hint.png"
    run $P --frames 3600 $B --shot 2700:"$O/phone-play.png" --shot 3560:"$O/phone-rain.png"
    run $P --frames 4480 $C --shot 4400:"$O/phone-clings.png"
    over phone-gameover $P --opt bot=1 --opt botstop=60
    over phone-results $P --opt bot=2 --opt botstop=20
    shots="$shots phone-title phone-title-best phone-hint phone-play phone-rain phone-clings phone-gameover phone-results"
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
