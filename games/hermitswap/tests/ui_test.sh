#!/bin/sh
# Hermit Swap: the UI screens (the house kit) as screenshots, checked: each screen renders, the screens differ,
# and the same run gives the same picture twice. Also makes games/hermitswap/docs/screenshots.
#   ui_test.sh <headless binary> <out dir> [scale]
# The screens of a phone held upright too, but in the runs of another width (RS_WIDTH).
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/hermitswap/LICENSE.
H=$1
O=${2:-/tmp/hermitswap-ui}
S=${3:-1}
mkdir -p "${O:?}"
fail=0
ok() { echo "  ok   $1"; }
ko() { echo "  FAIL $1"; fail=1; }
run() { $H --scale "$S" --opt music=0 "$@" > "$O/log.txt" 2>&1; }

# the title, and with a best score
run --frames 130 --shot 120:"$O/title.png"
: > "$O/best.srm"
run --frames 9000 --opt bot=1 --opt botlevel=1 --opt seed=5 --opt ready=1 --opt botruns=1 --sram "$O/best.srm"
run --frames 130 --sram "$O/best.srm" --shot 120:"$O/title-best.png"
# the first lesson, then the beach by the hour
printf "20 tap A\n" > "$O/hint.input"
run --frames 130 --input "$O/hint.input" --opt seed=7 --shot 118:"$O/hint-jump.png"
B="--opt bot=1 --opt botlevel=3 --opt seed=11 --opt ready=1"
run --frames 5720 $B --shot 620:"$O/play-pool.png" --shot 2700:"$O/play-dunes.png" --shot 4200:"$O/play-evening.png" --shot 5700:"$O/play-night.png"
E="--opt seed=5 --opt ready=1 --opt worn=3 --opt claw=2 --opt time=300"
run --frames 310 $E --shot 298:"$O/play-tide.png"
printf "1500 tap SELECT\n" > "$O/pause.input"
run --frames 1540 $B --input "$O/pause.input" --shot 1530:"$O/pause.png"
# the end of a run, the screen 60 frames after the panel's start
over() {    # over <name> <runner options>
    name=$1; shift
    run --frames 9000 "$@"
    f=$(sed -n 's/.*run 1 over at frame \([0-9]*\).*/\1/p' "$O/log.txt")
    if [ -n "$f" ]; then run --frames $((f + 70)) "$@" --shot $((f + 60)):"$O/$name.png"
    else ko "the run for $name did not end"; fi
}
M="--opt bot=1 --opt botlevel=1 --opt seed=5 --opt ready=1 --opt botruns=1"
over gameover-medal $M
over gameover-tide $E
shots="title title-best hint-jump play-pool play-dunes play-evening play-night play-tide pause gameover-medal gameover-tide"
# a phone held upright
if [ -z "$RS_WIDTH" ]; then
    P="--display 1080x2340 --visible"
    run $P --frames 130 --shot 120:"$O/phone-title.png"
    run $P --frames 130 --sram "$O/best.srm" --shot 120:"$O/phone-title-best.png"
    printf "20 tap-at 50%% 50%%\n" > "$O/tap.input"
    run $P --frames 130 --input "$O/tap.input" --opt seed=7 --shot 118:"$O/phone-hint.png"
    run $P --frames 4210 $B --opt touch=1 --shot 2700:"$O/phone-play.png" --shot 4200:"$O/phone-evening.png"
    run $P --frames 310 $E --opt touch=1 --shot 298:"$O/phone-tide.png"
    over phone-gameover $P $M
    shots="$shots phone-title phone-title-best phone-hint phone-play phone-evening phone-tide phone-gameover"
fi
n=0
for s in $shots; do
    n=$((n + 1))
    if [ -s "$O/$s.png" ]; then ok "screen: $s"; else ko "screen $s missing"; fi
done
d=$(for s in $shots; do md5sum "$O/$s.png" 2>/dev/null; done | awk '{print $1}' | sort -u | wc -l)
if [ "$d" -ge "$n" ]; then ok "the $n screens all differ"; else ko "only $d different screens of $n"; fi
run --frames 130 --shot 120:"$O/again.png"
if cmp -s "$O/title.png" "$O/again.png"; then ok "the title renders the same twice"; else ko "the title differs between two runs"; fi
for f in again.png log.txt hint.input pause.input tap.input best.srm; do rm -f "${O:?}/$f"; done
exit $fail
