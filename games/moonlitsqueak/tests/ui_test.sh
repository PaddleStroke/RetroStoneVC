#!/bin/sh
# Moonlit Squeak: the screens as pictures, checked: each renders, they differ, and the same run gives the same picture
# twice. Also makes games/moonlitsqueak/docs/screenshots.
#   ui_test.sh <headless binary> <out dir> [scale]
# The screens of a phone held upright too, but in the runs of another width (RS_WIDTH). What is not a screen (scripts,
# logs, the save) goes to build/moonlitsqueak-ui-work, never beside the pictures.
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/moonlitsqueak/LICENSE.
H=$1
O=${2:-build/moonlitsqueak-ui}
S=${3:-1}
T=build/moonlitsqueak-ui-work
mkdir -p "$O" "$T"
fail=0
ok() { echo "  ok   $1"; }
ko() { echo "  FAIL $1"; fail=1; }
run() { $H --scale "$S" --opt music=0 "$@" > "$T/log.txt" 2>&1; }

TITLE=2060                                  # the ring round the title's bat
run --frames $((TITLE + 5)) --shot $TITLE:"$O/title.png"
play() {    # play <prefix> <runner options>: a bot's run in eight pictures
    p=$1; shift
    run --frames 60 "$@" --opt ready=1 --opt seed=5 --shot 55:"$O/${p}start.png"
    run --frames 1310 "$@" --opt ready=1 --opt bot=1 --opt seed=5 --shot 1196:"$O/${p}ring.png" --shot 1250:"$O/${p}gold.png" --shot 1304:"$O/${p}loud.png"
    run --frames 1510 "$@" --opt ready=1 --opt bot=1 --opt botlevel=3 --opt seed=7 --shot 884:"$O/${p}owl.png" --shot 1500:"$O/${p}hall.png"
}
play ""
echo "250 tap SELECT" > "$T/pause.input"
run --frames 290 --opt bot=1 --opt ready=1 --opt seed=5 --input "$T/pause.input" --shot 280:"$O/pause.png"
# (the bot sleeps from 90 points on: a run of a minute)
over() {    # over <name> <runner options>: the panel, 70 frames after it came
    name=$1; shift
    run --frames 5600 "$@" --opt seed=5 --opt ready=1
    f=$(sed -n 's/.*run 1 over at frame \([0-9]*\).*/\1/p' "$T/log.txt")
    if [ -n "$f" ]; then run --frames $((f + 80)) "$@" --opt seed=5 --opt ready=1 --shot $((f + 70)):"$O/$name.png"
    else ko "the run for $name did not end"; fi
}
over gameover --opt bot=1 --opt botstop=90
over gameover-first
shots="title start loud gold ring hall owl pause gameover gameover-first"
# a phone held upright
if [ -z "$RS_WIDTH" ]; then
    P="--display 1080x2340 --visible"
    run $P --frames $((TITLE + 5)) --shot $TITLE:"$O/phone-title.png"
    rm -f "$T/save-$$.srm"
    run --frames 5600 --opt bot=1 --opt botstop=90 --opt seed=5 --sram "$T/save-$$.srm"       # the title after a run: a best score
    run $P --frames $((TITLE + 5)) --sram "$T/save-$$.srm" --shot $TITLE:"$O/phone-title-best.png"
    rm -f "$T/save-$$.srm"
    play phone- $P --opt touch=1
    over phone-gameover $P --opt bot=1 --opt botstop=90
    for s in title title-best start loud gold ring hall owl gameover; do shots="$shots phone-$s"; done
fi
n=0
for s in $shots; do
    n=$((n + 1))
    if [ -s "$O/$s.png" ]; then ok "screen: $s"; else ko "screen $s missing"; fi
done
d=$(for s in $shots; do md5sum "$O/$s.png" 2>/dev/null; done | awk '{print $1}' | sort -u | wc -l)
if [ "$d" -ge "$n" ]; then ok "the $n screens all differ"; else ko "only $d different screens of $n"; fi
run --frames $((TITLE + 5)) --shot $TITLE:"$T/title.png"
if cmp -s "$O/title.png" "$T/title.png"; then ok "the same picture twice (deterministic)"; else ko "the title is not deterministic"; fi
exit $fail
