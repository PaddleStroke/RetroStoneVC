#!/bin/sh
# Crumb Parade: the screens as pictures, checked: each renders, they differ, and the same run gives the same picture
# twice. Also makes games/antparade/docs/screenshots.
#   ui_test.sh <headless binary> <out dir> [scale]
# The screens of a phone held upright too, but in the runs of another width (RS_WIDTH). What is not a screen (scripts,
# logs, the save) goes to build/antparade-ui-work, never beside the pictures.
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/antparade/LICENSE.
H=$1
O=${2:-build/antparade-ui}
S=${3:-1}
. "$(dirname "$0")/way.sh"
T=build/antparade-ui-work
mkdir -p "$O" "$T"
fail=0
ok() { echo "  ok   $1"; }
ko() { echo "  FAIL $1"; fail=1; }
run() { $H --scale "$S" --opt music=0 "$@" > "$T/log.txt" 2>&1; }

run --frames 260 --shot 250:"$O/title.png"
{ echo "20 tap A"; finger 160 "$ROUND"; } > "$T/round.input"
run --frames 820 --input "$T/round.input" --shot 140:"$O/hint.png" --shot 205:"$O/line.png"
echo "20 tap A" > "$T/wait.input"                       # nobody draws: an ant waits at the water, then it falls in
run --frames 1190 --input "$T/wait.input" --opt seed=3 --shot 900:"$O/waiting.png" --shot 1186:"$O/lost.png"
bot() { name=$1; garden=$2; stage=$3; seed=$4; frame=$5; shift 5
    run --frames $((frame + 5)) "$@" --opt bot=1 --opt botlevel=2 --opt ready=1 --opt seed=$seed --opt garden="$garden" --opt stage="$stage" --shot "$frame:$O/$name.png"; }
bot fed 1 0 7 750
bot bridge 3 1 3 470
bot shoe 4 2 4 430
bot can 9 4 9 440
bot nests 13 6 13 400
bot robin 7 7 3 520
bot island 15 9 15 520
echo "250 tap SELECT" > "$T/pause.input"
run --frames 290 --opt bot=1 --opt botlevel=2 --opt ready=1 --opt seed=5 --opt garden=11 --opt stage=3 --input "$T/pause.input" --shot 280:"$O/pause.png"
# the end of a run: the bot gives up at a score, the screen 60 frames after the panel's start
END="--opt bot=1 --opt botlevel=2 --opt seed=5 --opt ready=1 --opt botruns=1 --opt botstop=160"
over() {    # over <name> <runner options>
    name=$1; shift
    run --frames 20000 "$@" $END
    f=$(sed -n 's/.*run 1 over at frame \([0-9]*\).*/\1/p' "$T/log.txt")
    if [ -n "$f" ]; then run --frames $((f + 70)) "$@" $END --shot $((f + 60)):"$O/$name.png"
    else ko "the bot run for $name did not end"; fi
}
over gameover
shots="title hint line waiting lost fed bridge shoe can nests robin island pause gameover"
# a phone held upright
if [ -z "$RS_WIDTH" ]; then
    P="--display 1080x2340 --visible"
    run $P --frames 260 --shot 250:"$O/phone-title.png"
    # the title after a run: the best score
    run --frames 20000 $END --sram "$T/save-$$.srm"
    run $P --frames 260 --sram "$T/save-$$.srm" --shot 250:"$O/phone-title-best.png"
    { echo "20 tap-at 50% 50%"; finger 160 "$ROUND" phone; } > "$T/round.input"
    run $P --frames 210 --input "$T/round.input" --shot 140:"$O/phone-hint.png" --shot 205:"$O/phone-line.png"
    bot phone-play 12 5 6 420 $P --opt touch=1
    bot phone-nests 14 8 2 420 $P --opt touch=1
    over phone-gameover $P
    shots="$shots phone-title phone-title-best phone-hint phone-line phone-play phone-nests phone-gameover"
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
