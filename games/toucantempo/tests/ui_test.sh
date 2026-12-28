#!/bin/sh
# Toucan Tempo: the UI screens (the house kit) as screenshots, checked: each screen renders, the screens differ,
# and the same run gives the same picture twice. Also makes games/toucantempo/docs/screenshots.
#   ui_test.sh <headless binary> <out dir> [scale]
# The screens of a phone held upright too, but in the runs of another width (RS_WIDTH).
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/toucantempo/LICENSE.
H=$1
O=${2:-/tmp/toucantempo-ui}
S=${3:-1}
X=build/toucantempo-ui-tmp              # the scripts and the log: never among the pictures
mkdir -p "$O" "$X"
fail=0
ok() { echo "  ok   $1"; }
ko() { echo "  FAIL $1"; fail=1; }
run() { $H --scale "$S" --opt music=0 "$@" > "$X/log.txt" 2>&1; }

# the title with 0, 1, 2 and 3 players joined (the last one mid-pop, with its sparkles)
run --frames 130 --shot 120:"$O/title.png"
printf "20 P2 tap A\n" > "$X/j1.input"
run --frames 130 --input "$X/j1.input" --shot 120:"$O/title-2-players.png"
printf "20 P2 tap A\n30 P3 tap A\n" > "$X/j2.input"
run --frames 130 --input "$X/j2.input" --shot 120:"$O/title-3-players.png"
printf "20 P2 tap A\n30 P3 tap A\n112 P4 tap A\n" > "$X/j3.input"
run --frames 130 --input "$X/j3.input" --shot 120:"$O/title-4-players.png"
run --frames 310 --opt bot=1 --opt seed=7 --opt ready=1 --opt round=15 --opt band=4 --shot 300:"$O/play.png"
run --frames 300 --opt bot=1 --opt seed=7 --opt ready=1 --opt round=16 --opt band=4 --shot 290:"$O/play-gold.png"
printf "30 tap A\n" > "$X/hint.input"
run --frames 415 --input "$X/hint.input" --opt seed=7 --shot 365:"$O/run-up.png" --shot 408:"$O/hint.png"
run --frames 260 --opt bot=1 --opt seed=7 --opt ready=1 --opt round=23 --opt band=3 --shot 250:"$O/night-echo.png"
run --frames 460 --opt bot=1 --opt botlevel=3 --opt seed=7 --opt ready=1 --opt round=26 --opt band=4 --shot 275:"$O/dawn.png"
run --frames 460 --opt bot=1 --opt botlevel=3 --opt seed=7 --opt ready=1 --opt round=36 --opt band=4 --shot 270:"$O/day-solo.png"
run --frames 460 --opt bot=1 --opt botlevel=3 --opt seed=7 --opt ready=1 --opt round=42 --opt band=4 --shot 265:"$O/sunset.png"
# nobody plays: the slip that cracks the logs, the one that splits them
run --frames 3000 --input "$X/hint.input" --opt seed=7
f=$(sed -n 's/.*phrase [0-9]* broken by player 1 at frame \([0-9]*\).*/\1/p' "$X/log.txt")
run --frames $((f + 60)) --input "$X/hint.input" --opt seed=7 --shot $((f - 8)):"$O/cracked.png" --shot $((f + 45)):"$O/broken.png"
printf "500 tap SELECT\n" > "$X/pause.input"
run --frames 540 --opt bot=1 --opt seed=7 --opt ready=1 --input "$X/pause.input" --shot 530:"$O/pause.png"
printf "500 tap SELECT\n540 tap SELECT\n" > "$X/count.input"
run --frames 580 --opt bot=1 --opt seed=7 --opt ready=1 --input "$X/count.input" --shot 552:"$O/count.png"
run --frames 700 --opt bot=2 --opt seed=9 --opt ready=1 --opt round=12 --opt band=2 --shot 326:"$O/play-2-players.png"
run --frames 700 --opt bot=4 --opt seed=9 --opt ready=1 --opt round=24 --opt band=4 --shot 270:"$O/play-4-players.png"
# the end of a run: the bots stop playing at a score, the screen 60 frames after the panel's start
over() {    # over <name> <runner options>
    name=$1; shift
    run --frames 9000 "$@" --opt seed=5 --opt ready=1 --opt botruns=1
    f=$(sed -n 's/.*run 1 over at frame \([0-9]*\).*/\1/p' "$X/log.txt")
    if [ -n "$f" ]; then run --frames $((f + 70)) "$@" --opt seed=5 --opt ready=1 --opt botruns=1 --shot $((f + 60)):"$O/$name.png"
    else ko "the bot run for $name did not end"; fi
}
over gameover-medal --opt bot=1 --opt botstop=260
over results-4-players --opt bot=4 --opt botstop=20
shots="title title-2-players title-3-players title-4-players run-up hint play play-gold night-echo dawn day-solo sunset cracked broken pause count play-2-players play-4-players gameover-medal results-4-players"
# a phone held upright
if [ -z "$RS_WIDTH" ]; then
    P="--display 1080x2340 --visible"
    run $P --frames 130 --shot 120:"$O/phone-title.png"
    printf "20 tap-at 50%% 50%%\n" > "$X/tap.input"
    run $P --frames 405 --input "$X/tap.input" --opt seed=7 --shot 355:"$O/phone-run-up.png" --shot 398:"$O/phone-hint.png"
    run $P --frames 700 --opt bot=1 --opt seed=7 --opt ready=1 --opt round=15 --opt band=4 --shot 300:"$O/phone-play.png"
    run $P --frames 700 --opt bot=4 --opt seed=7 --opt ready=1 --opt round=23 --opt band=4 --shot 262:"$O/phone-4-players.png"
    over phone-gameover $P --opt bot=1 --opt botstop=260
    over phone-results $P --opt bot=4 --opt botstop=20
    shots="$shots phone-title phone-run-up phone-hint phone-play phone-4-players phone-gameover phone-results"
fi
n=0
for s in $shots; do
    n=$((n + 1))
    if [ -s "$O/$s.png" ]; then ok "screen: $s"; else ko "screen $s missing"; fi
done
d=$(for s in $shots; do md5sum "$O/$s.png" 2>/dev/null; done | awk '{print $1}' | sort -u | wc -l)
if [ "$d" -ge "$n" ]; then ok "the $n screens all differ"; else ko "only $d different screens of $n"; fi
cp "$O/title.png" "$X/title.1"
run --frames 130 --shot 120:"$O/title.png"
if cmp -s "$O/title.png" "$X/title.1"; then ok "the title renders the same twice"; else ko "the title differs between two runs"; fi
exit $fail
