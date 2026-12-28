#!/bin/sh
# Bunny Bedlam: the screens as pictures, checked: each renders, they differ, and the same run gives the same picture twice.
# Also makes games/mazeherd/docs/screenshots.
#   ui_test.sh <headless binary> <out dir> [scale]
# The screens of a phone held upright too, but in the runs of another width (RS_WIDTH). What is not a screen (scripts, logs,
# the save) goes to build/mazeherd-ui-work, never beside the pictures.
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/mazeherd/LICENSE.
H=$1
O=${2:-build/mazeherd-ui}
S=${3:-1}
T=build/mazeherd-ui-work
mkdir -p "$O" "$T"
fail=0
ok() { echo "  ok   $1"; }
ko() { echo "  FAIL $1"; fail=1; }
run() { $H --scale "$S" --opt music=0 "$@" > "$T/log.txt" 2>&1; }

run --frames 260 --shot 250:"$O/title.png"
printf "20 tap A\n60 UP\n100 -\n" > "$T/walk.input"
run --frames 120 --input "$T/walk.input" --opt seed=3 --shot 90:"$O/dusk.png"
HUG="--opt bot=1 --opt botlevel=0 --opt seed=1 --opt ready=1"
run --frames 2430 $HUG --shot 2290:"$O/hugged.png" --shot 2420:"$O/over.png"
GOOD="--opt bot=1 --opt botlevel=2 --opt seed=5 --opt ready=1"
run --frames 10460 $GOOD --opt night=3 --shot 10457:"$O/lullaby.png"
run --frames 12340 $GOOD --opt night=5 --opt seed=8 --shot 12334:"$O/night5.png"
run --frames 4400 --opt players=4 --opt bot=2 --opt ready=1 --opt night=3 --opt seed=8 --shot 4300:"$O/four.png"
echo "1250 tap SELECT" > "$T/pause.input"
run --frames 1300 --opt bot=1 --opt ready=1 --opt seed=5 --input "$T/pause.input" --shot 1290:"$O/pause.png"
END="--opt bot=1 --opt botlevel=2 --opt seed=3 --opt ready=1"
run --frames 11100 $END --shot 10880:"$O/dawn.png" --shot 11050:"$O/morning.png" --sram "$T/save-$$.srm"
shots="title dusk hugged over lullaby night5 four pause dawn morning"
# a phone held upright
if [ -z "$RS_WIDTH" ]; then
    P="--display 1080x2340 --visible --touch-screen"
    run $P --frames 260 --shot 250:"$O/phone-title.png"
    run $P --frames 260 --sram "$T/save-$$.srm" --shot 250:"$O/phone-title-best.png"       # the best score, a second night
    printf "20 tap-at 50%% 50%%\n58 T1 touch @98 @358\n62 T1 move @98 @334\n" > "$T/swipe.input"
    run $P --frames 90 --input "$T/swipe.input" --opt seed=3 --shot 80:"$O/phone-dusk.png"
    run $P --frames 2430 --opt touch=1 $HUG --shot 2290:"$O/phone-hugged.png" --shot 2420:"$O/phone-over.png"
    run $P --frames 12340 --opt touch=1 $GOOD --opt night=5 --opt seed=8 --shot 12334:"$O/phone-night5.png"
    run $P --frames 11100 --opt touch=1 $END --shot 10880:"$O/phone-dawn.png" --shot 11050:"$O/phone-morning.png"
    shots="$shots phone-title phone-title-best phone-dusk phone-hugged phone-over phone-night5 phone-dawn phone-morning"
fi
n=0
for s in $shots; do
    n=$((n + 1))
    if [ -s "$O/$s.png" ]; then ok "screen: $s"; else ko "screen $s missing"; fi
done
d=$(for s in $shots; do md5sum "$O/$s.png" 2>/dev/null; done | awk '{print $1}' | sort -u | wc -l)
if [ "$d" -ge "$n" ]; then ok "the $n screens all differ"; else ko "only $d different screens of $n"; fi
run --frames 260 --shot 250:"$T/title.png"
if cmp -s "$O/title.png" "$T/title.png"; then ok "the same picture twice (deterministic)"; else ko "the title is not deterministic"; fi
exit $fail
