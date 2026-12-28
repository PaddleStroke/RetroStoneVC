#!/bin/sh
# Pinball Pond: the UI screens (the house kit) as screenshots, checked: each screen renders, the screens differ,
# and the same run gives the same picture twice. Also makes games/pinballpond/docs/screenshots.
#   ui_test.sh <headless binary> <out dir> [scale]
# The screens of a phone held upright too, but in the runs of another width (RS_WIDTH).
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/pinballpond/LICENSE.
H=$1
O=${2:-/tmp/pinballpond-ui}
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
printf "30 tap A\n" > "$O/hint.input"
run --frames 130 --input "$O/hint.input" --opt seed=7 --shot 120:"$O/hint.png"
run --frames 3010 --opt bot=1 --opt seed=7 --opt ready=1 --opt botlevel=2 --shot 1000:"$O/play.png" --shot 2800:"$O/play-top.png"
run --frames 1010 --opt bot=1 --opt seed=7 --opt ready=1 --opt botlevel=2 --opt quest=2 --shot 1000:"$O/multiball.png"
printf "600 tap SELECT\n" > "$O/pause.input"
run --frames 640 --opt bot=1 --opt seed=7 --opt ready=1 --input "$O/pause.input" --shot 630:"$O/pause.png"
run --frames 2500 --opt bot=2 --opt botstop=60 --opt seed=9 --opt ready=1
f=$(sed -n "s/.*player 2's turn at frame \([0-9]*\).*/\1/p" "$O/log.txt" | head -1)
run --frames $((${f:-100} + 30)) --opt bot=2 --opt botstop=60 --opt seed=9 --opt ready=1 --shot $((${f:-100} + 20)):"$O/turn-2-players.png"
# the end of a run: the bots stop playing at a score, the screen 60 frames after the panel's start
over() {    # over <name> <runner options>
    name=$1; shift
    run --frames 12000 "$@" --opt seed=5 --opt ready=1 --opt botruns=1
    f=$(sed -n 's/.*run 1 over at frame \([0-9]*\).*/\1/p' "$O/log.txt")
    if [ -n "$f" ]; then run --frames $((f + 70)) "$@" --opt seed=5 --opt ready=1 --opt botruns=1 --shot $((f + 60)):"$O/$name.png"
    else ko "the bot run for $name did not end"; fi
}
over gameover-medal --opt bot=1 --opt botstop=1700
over results-4-players --opt bot=4 --opt botstop=60
shots="title title-2-players title-3-players title-4-players hint play play-top multiball pause turn-2-players gameover-medal results-4-players"
# a phone held upright
if [ -z "$RS_WIDTH" ]; then
    P="--display 1080x2340 --visible"
    run $P --frames 130 --shot 120:"$O/phone-title.png"
    # ... with a best score (a line more), and two players
    rm -f "$O/best.srm"
    run --frames 6000 --opt bot=1 --opt botstop=100 --opt seed=5 --opt ready=1 --sram "$O/best.srm"
    run $P --frames 130 --input "$O/j1.input" --sram "$O/best.srm" --shot 120:"$O/phone-title-best.png"
    printf "20 tap-at 50%% 50%%\n" > "$O/tap.input"
    run $P --frames 130 --input "$O/tap.input" --opt seed=7 --shot 120:"$O/phone-hint.png"
    run $P --frames 2010 --opt bot=1 --opt seed=7 --opt ready=1 --opt botlevel=2 --shot 1000:"$O/phone-play.png"
    run $P --frames 1010 --opt bot=1 --opt seed=7 --opt ready=1 --opt botlevel=2 --opt quest=2 --shot 1000:"$O/phone-multiball.png"
    over phone-gameover $P --opt bot=1 --opt botstop=1700
    over phone-results $P --opt bot=4 --opt botstop=60
    shots="$shots phone-title phone-title-best phone-hint phone-play phone-multiball phone-gameover phone-results"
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
rm -f "$O/title.1" "$O/log.txt" "$O"/*.input "$O"/*.srm
exit $fail
