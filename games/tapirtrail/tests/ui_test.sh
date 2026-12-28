#!/bin/sh
# Tapir Trail: the screens as screenshots, checked: each renders, they differ, the same run gives the same picture twice.
# Also makes games/tapirtrail/docs/screenshots (make tapirtrail-screenshots: with "all", the tall and wide screens too).
# What it needs on the way (the scripts, the log) stays in build/tapirtrail-ui-work.
#   ui_test.sh <headless binary> <out dir> [scale] [all]
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/tapirtrail/LICENSE.
H=$1
O=${2:-/tmp/tapirtrail-ui}
S=${3:-1}
A=$4
K=build/tapirtrail-ui-work
mkdir -p "$O" $K
fail=0
ok() { echo "  ok   $1"; }
ko() { echo "  FAIL $1"; fail=1; }
run() { $H --scale "$S" --opt music=0 "$@" > $K/log.txt 2>&1; }
P="--opt bot=1 --opt ready=1"

run --frames 190 --shot 185:"$O/title.png"
run --frames 130 --opt map=1 --shot 125:"$O/map.png"
run --frames 710 $P --shot 700:"$O/meadow.png"
run --frames 910 $P --opt level=3 --shot 900:"$O/orchard.png"
run --frames 910 $P --opt level=4 --shot 900:"$O/burrow.png"
run --frames 210 $P --opt level=5 --shot 200:"$O/ridge.png"
run --frames 910 $P --opt level=6 --shot 900:"$O/boss.png"
run --frames 910 $P --opt level=8 --shot 900:"$O/springs.png"
run --frames 910 $P --opt level=14 --shot 900:"$O/moths.png"
run --frames 910 $P --opt level=20 --shot 900:"$O/frost.png"
run --frames 910 $P --opt level=26 --shot 900:"$O/winds.png"
run --frames 910 $P --opt level=30 --shot 900:"$O/drought.png"
run --frames 710 --opt end=1 --shot 700:"$O/ending.png"
printf "150 tap START\n" > $K/pause.input
run --frames 170 $P --input $K/pause.input --shot 165:"$O/pause.png"
run --frames 3500 $P --opt botruns=1 --opt level=4
f=$(sed -n 's/.*level 4 done at frame \([0-9]*\).*/\1/p' $K/log.txt)
shots="title map meadow orchard burrow ridge boss springs moths frost winds drought ending pause"
if [ -n "$f" ]; then
    run --frames $((f + 80)) $P --opt botruns=1 --opt level=4 --shot $((f + 70)):"$O/end.png"; shots="$shots end"
else
    ko "the bot did not finish level 4 (no end panel)"
fi
if [ -n "$A" ]; then
    run --frames 190 --display 1080x2340 --visible --shot 185:"$O/title-tall.png"
    run --frames 510 $P --display 1080x2340 --visible --opt touch=1 --shot 500:"$O/play-tall.png"
    run --frames 510 $P --display 2340x1080 --visible --opt touch=1 --shot 500:"$O/play-wide.png"
    shots="$shots title-tall play-tall play-wide"
fi
n=0
for s in $shots; do
    n=$((n + 1))
    if [ -s "$O/$s.png" ]; then ok "screen: $s"; else ko "screen $s missing"; fi
done
d=$(for s in $shots; do md5sum "$O/$s.png" 2>/dev/null; done | awk '{print $1}' | sort -u | wc -l)
if [ "$d" -ge "$n" ]; then ok "the $n screens all differ"; else ko "only $d different screens of $n"; fi
run --frames 190 --shot 185:$K/title-again.png
if cmp -s "$O/title.png" $K/title-again.png; then ok "the title renders the same twice"; else ko "the title differs between two runs"; fi
exit $fail
