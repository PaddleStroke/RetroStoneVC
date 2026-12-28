#!/bin/sh
# Ibex Ski Jump: the UI screens (the house kit) as screenshots, checked: each screen renders, the screens differ,
# and the same run gives the same picture twice. Also makes games/ibexjump/docs/screenshots.
#   ui_test.sh <headless binary> <out dir> [scale]
# The screens of a phone held upright too, but in the runs of another width (RS_WIDTH).
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/ibexjump/LICENSE.
H=$1
O=${2:-/tmp/ibexjump-ui}
S=${3:-1}
mkdir -p "$O"
fail=0
ok() { echo "  ok   $1"; }
ko() { echo "  FAIL $1"; fail=1; }
run() { $H --scale "$S" --opt music=0 "$@" > "$O/log.txt" 2>&1; }

# the title alone, with friends (mid-pop, with their sparkles), and with a best score
run --frames 130 --shot 120:"$O/title.png"
printf "20 P2 tap A\n60 P3 tap A\n" > "$O/j1.input"
run --frames 130 --input "$O/j1.input" --shot 120:"$O/title-3-players.png"
rm -f "$O/best.srm"
run --frames 9000 --opt bot=1 --opt botlevel=0 --opt seed=5 --opt ready=1 --opt botruns=1 --sram "$O/best.srm"
run --frames 130 --sram "$O/best.srm" --shot 120:"$O/title-best.png"
# the lesson of the first hill, then the hills, by day and in the tour's second round
printf "30 tap A\n" > "$O/hint.input"
run --frames 180 --input "$O/hint.input" --opt seed=7 --shot 170:"$O/hint.png"
hill() {    # hill <name> <stage> <frame> [runner options]
    name=$1; stage=$2; f=$3; shift 3
    run "$@" --frames $((f + 5)) --opt bot=1 --opt botlevel=2 --opt seed=7 --opt ready=1 --opt stage=$stage --shot $f:"$O/$name.png"
}
hill meadow 0 300
hill meadow-landing 0 452
hill forest 1 400
hill village 2 380
hill glacier 3 440
hill gorge 4 385
hill giant 5 460
hill night-forest 7 420
hill night-giant 11 480
# nobody at the button on the second hill: short of the flag
shorter() { # shorter <name> [runner options]
    name=$1; shift
    run "$@" --frames 3000 --opt seed=7 --opt ready=1 --opt stage=1
    f=$(sed -n 's/^.*jump 1 on hill 1 at frame \([0-9]*\).*/\1/p' "$O/log.txt")
    run "$@" --frames $((f + 70)) --opt seed=7 --opt ready=1 --opt stage=1 --shot $((f + 66)):"$O/$name.png"
}
shorter short
printf "300 tap SELECT\n" > "$O/pause.input"
hill pause 0 320 --input "$O/pause.input"
run --frames 1500 --opt bot=4 --opt seed=9 --opt ready=1 --shot 1000:"$O/play-4-players.png"
# the end of a run: the screen 60 frames after the panel's start
over() {    # over <name> <runner options>
    name=$1; shift
    run --frames 20000 "$@" --opt seed=5 --opt ready=1 --opt botruns=1
    f=$(sed -n 's/.*run 1 over at frame \([0-9]*\).*/\1/p' "$O/log.txt")
    if [ -n "$f" ]; then run --frames $((f + 70)) "$@" --opt seed=5 --opt ready=1 --opt botruns=1 --shot $((f + 60)):"$O/$name.png"
    else ko "the bot run for $name did not end"; fi
}
over gameover-medal --opt bot=1 --opt botlevel=0
over results-3-players --opt bot=3 --opt botlevel=0
shots="title title-3-players title-best hint meadow meadow-landing forest village glacier gorge giant night-forest night-giant short pause
    play-4-players gameover-medal results-3-players"
# a phone held upright
if [ -z "$RS_WIDTH" ]; then
    P="--display 1080x2340 --visible --opt touch=1"
    run $P --frames 130 --shot 120:"$O/phone-title.png"
    run $P --frames 130 --sram "$O/best.srm" --shot 120:"$O/phone-title-best.png"
    printf "20 tap-at 50%% 50%%\n" > "$O/tap.input"
    run $P --frames 180 --input "$O/tap.input" --opt seed=7 --shot 160:"$O/phone-hint.png"
    hill phone-meadow 0 330 $P
    hill phone-village 2 380 $P
    hill phone-gorge 4 385 $P
    hill phone-giant 5 460 $P
    shorter phone-short $P
    run $P --frames 1500 --opt bot=4 --opt seed=9 --opt ready=1 --shot 1000:"$O/phone-4-players.png"
    over phone-gameover $P --opt bot=1 --opt botlevel=0
    over phone-results $P --opt bot=3 --opt botlevel=0
    shots="$shots phone-title phone-title-best phone-hint phone-meadow phone-village phone-gorge phone-giant phone-short phone-4-players phone-gameover phone-results"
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
