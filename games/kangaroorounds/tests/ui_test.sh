#!/bin/sh
# Kangaroo Rounds: the UI screens (the house kit) as screenshots, checked: each screen renders, the screens differ, and the
# same run gives the same picture twice. Also makes games/kangaroorounds/docs/screenshots (make kangaroorounds-screenshots).
#   ui_test.sh <headless binary> <out dir> [scale]
# A phone's screens too, but in the runs of another width (RS_WIDTH). The scripts and the logs are written in
# build/kangaroorounds-ui-work, not beside the pictures.
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/kangaroorounds/LICENSE.
H=$1
O=${2:-/tmp/kangaroorounds-ui}
S=${3:-1}
T=build/kangaroorounds-ui-work
mkdir -p "$O" "$T"
fail=0
ok() { echo "  ok   $1"; }
ko() { echo "  FAIL $1"; fail=1; }
run() { $H --scale "$S" --opt music=0 "$@" > "$T/log.txt" 2>&1; }

run --frames 130 --opt rung=2 --shot 122:"$O/title.png"
printf "112 P2 tap A\n" > "$T/join.input"
run --frames 130 --input "$T/join.input" --shot 120:"$O/title-2-players.png"
BOT="--opt bot=1 --opt botlevel=2 --opt ready=1 --opt seed=7"
run --frames 80 --opt ready=1 --opt rung=4 --shot 70:"$O/next-rival.png"
run --frames 260 --opt ready=1 --opt seed=7 --shot 250:"$O/lesson.png"
run --frames 170 $BOT --opt rung=2 --shot 160:"$O/sweep.png"
run --frames 420 $BOT --opt rung=3 --shot 194:"$O/play.png"
run --frames 180 $BOT --opt rung=5 --shot 170:"$O/spikes.png"
run --frames 180 $BOT --opt rung=6 --shot 142:"$O/night.png"
run --frames 180 $BOT --opt rung=7 --shot 150:"$O/champion.png"
printf "200 tap SELECT\n" > "$T/pause.input"
run --frames 240 $BOT --input "$T/pause.input" --shot 230:"$O/pause.png"
run --frames 310 --opt bot=2 --opt seed=9 --opt ready=1 --shot 300:"$O/play-2-players.png"
# a rival beaten: the frame its log line gives, a second later
run --frames 3000 $BOT
f=$(sed -n 's/.*rival 0 .*beaten at frame \([0-9]*\).*/\1/p' "$T/log.txt")
if [ -n "$f" ]; then run --frames $((f + 80)) $BOT --shot $((f + 72)):"$O/beaten.png"; else ko "no rival beaten"; fi
# the end of a run, the screen 60 frames after the panel's start
over() {    # over <name> <runner options>
    name=$1; shift
    run --frames 20000 "$@" --opt seed=5 --opt ready=1 --opt botruns=1
    f=$(sed -n 's/.*run 1 over at frame \([0-9]*\).*/\1/p' "$T/log.txt")
    if [ -n "$f" ]; then run --frames $((f + 70)) "$@" --opt seed=5 --opt ready=1 --opt botruns=1 --shot $((f + 60)):"$O/$name.png"
    else ko "the bot run for $name did not end"; fi
}
over gameover-medal --opt bot=1 --opt botlevel=1
over results-2-players --opt bot=2
shots="title title-2-players next-rival lesson sweep play spikes night champion pause play-2-players beaten gameover-medal results-2-players"
# a phone held upright, a phone lying
if [ -z "$RS_WIDTH" ]; then
    P="--display 1080x2340 --visible"
    run --frames 6000 --opt bot=1 --opt seed=5 --opt ready=1 --opt botstop=22 --sram "$T/best.$$.srm"
    run $P --frames 130 --sram "$T/best.$$.srm" --shot 122:"$O/phone-title.png"
    run $P --frames 260 --opt ready=1 --opt seed=7 --shot 250:"$O/phone-lesson.png"
    run $P --frames 420 $BOT --opt rung=3 --shot 194:"$O/phone-play.png"
    run $P --frames 310 --opt couch=1 --opt ready=1 --opt seed=7 --shot 300:"$O/phone-2-players.png"
    run --display 2340x1080 --visible --frames 310 --opt touch=1 --opt ready=1 --opt rung=4 --opt seed=7 --shot 150:"$O/phone-lying.png"
    over phone-gameover $P --opt bot=1 --opt botlevel=1
    over phone-results $P --opt bot=2
    shots="$shots phone-title phone-lesson phone-play phone-2-players phone-lying phone-gameover phone-results"
fi
n=0
for s in $shots; do
    n=$((n + 1))
    if [ -s "$O/$s.png" ]; then ok "screen: $s"; else ko "screen $s missing"; fi
done
d=$(for s in $shots; do md5sum "$O/$s.png" 2>/dev/null; done | awk '{print $1}' | sort -u | wc -l)
if [ "$d" -ge "$n" ]; then ok "the $n screens all differ"; else ko "only $d different screens of $n"; fi
run --frames 130 --opt rung=2 --shot 122:"$T/title.png"
if cmp -s "$O/title.png" "$T/title.png"; then ok "the title renders the same twice"; else ko "the title differs between two runs"; fi
exit $fail
