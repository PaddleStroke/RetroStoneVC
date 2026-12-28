#!/bin/sh
# Stork Softly: the UI screens (the house kit) as screenshots, checked: each screen renders, the screens differ,
# and the same run gives the same picture twice. Also makes games/storkexpress/docs/screenshots.
#   ui_test.sh <headless binary> <out dir> [scale]
# The screens of a phone held upright too, but in the runs of another width (RS_WIDTH).
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/storkexpress/LICENSE.
H=$1
O=${2:-/tmp/storkexpress-ui}
S=${3:-1}
mkdir -p "$O"
fail=0
ok() { echo "  ok   $1"; }
ko() { echo "  FAIL $1"; fail=1; }
run() { $H --scale "$S" --opt music=0 "$@" > "$O/log.txt" 2>&1; }

# the title with 0, 1, 2 and 3 players joined (the last one mid-pop, with its sparkles)
run --frames 130 --shot 120:"$O/title.png"
printf "20 P2 tap A\n" > "$O/j1.input"
run --frames 130 --input "$O/j1.input" --shot 120:"$O/title-2-players.png"
printf "20 P2 tap A\n30 P3 tap A\n" > "$O/j2.input"
run --frames 130 --input "$O/j2.input" --shot 120:"$O/title-3-players.png"
printf "20 P2 tap A\n30 P3 tap A\n112 P4 tap A\n" > "$O/j3.input"
run --frames 130 --input "$O/j3.input" --shot 120:"$O/title-4-players.png"
run --frames 1140 --opt bot=1 --opt botlevel=2 --opt seed=7 --opt ready=1 --shot 1100:"$O/play.png"
# the other lands (god=1: nothing is a crash)
L="--opt bot=1 --opt botlevel=2 --opt seed=7 --opt ready=1 --opt god=1"
run --frames 2820 $L --shot 2790:"$O/play-woods.png"
run --frames 4320 $L --shot 4300:"$O/play-harbour.png"
run --frames 5720 $L --shot 5700:"$O/play-town.png"
printf "30 tap A\n" > "$O/hint.input"
run --frames 330 --input "$O/hint.input" --opt seed=7 --shot 320:"$O/hint.png"
printf "1200 tap SELECT\n" > "$O/pause.input"
# a crash: nobody plays, the stork meets the ground (frame 412)
run --frames 440 --opt ready=1 --opt seed=7 --shot 425:"$O/crash.png"
run --frames 1240 --opt bot=1 --opt seed=7 --opt ready=1 --input "$O/pause.input" --shot 1230:"$O/pause.png"
run --frames 920 --opt bot=2 --opt seed=7 --opt ready=1 --shot 900:"$O/play-2-players.png"
run --frames 920 --opt bot=4 --opt seed=7 --opt ready=1 --shot 900:"$O/play-4-players.png"
# the end of a run: the bots stop playing at a score, the screen 60 frames after the panel's start
over() {    # over <name> <runner options>
    name=$1; shift
    run --frames 9000 "$@" --opt seed=5 --opt ready=1 --opt botruns=1
    f=$(sed -n 's/.*run 1 over at frame \([0-9]*\).*/\1/p' "$O/log.txt")
    if [ -n "$f" ]; then run --frames $((f + 70)) "$@" --opt seed=5 --opt ready=1 --opt botruns=1 --shot $((f + 60)):"$O/$name.png"
    else ko "the bot run for $name did not end"; fi
}
over gameover-medal --opt bot=1 --opt botstop=40
over results-4-players --opt bot=4 --opt botstop=10
shots="title title-2-players title-3-players title-4-players hint play play-woods play-harbour play-town crash pause play-2-players play-4-players gameover-medal results-4-players"
# a phone held upright
if [ -z "$RS_WIDTH" ]; then
    P="--display 1080x2340 --visible"
    run $P --frames 130 --shot 120:"$O/phone-title.png"
    printf "20 tap-at 50%% 50%%\n" > "$O/tap.input"
    run $P --frames 330 --input "$O/tap.input" --opt seed=7 --shot 320:"$O/phone-hint.png"
    run $P --frames 1320 --opt bot=1 --opt botlevel=2 --opt seed=7 --opt ready=1 --shot 1200:"$O/phone-play.png"
    over phone-gameover $P --opt bot=1 --opt botstop=40
    over phone-results $P --opt bot=4 --opt botstop=10
    shots="$shots phone-title phone-hint phone-play phone-gameover phone-results"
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
rm -f "$O/title.1" "$O/log.txt" "$O"/*.input
exit $fail
