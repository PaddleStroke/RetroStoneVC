#!/bin/sh
# Weasel, Again: the screens as pictures, checked: each renders, they differ, and the same run gives the same picture
# twice. Also makes games/weaselagain/docs/screenshots.
#   ui_test.sh <headless binary> <out dir> [scale]
# The screens of a phone held upright too, but in the runs of another width (RS_WIDTH).
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/weaselagain/LICENSE.
H=$1
O=${2:-/tmp/weaselagain-ui}
S=${3:-1}
mkdir -p "$O"
fail=0
ok() { echo "  ok   $1"; }
ko() { echo "  FAIL $1"; fail=1; }
run() { $H --scale "$S" --opt music=0 "$@" > "$O/log.txt" 2>&1; }

run --frames 310 --shot 302:"$O/title.png"
run --frames 70 --opt room=24 --opt title=1 --shot 60:"$O/title-room.png"
printf "20 tap A\n70 UP\n100 -\n104 RIGHT\n122 -\n190 tap A\n260 RIGHT\n400 -\n" > "$O/one.input"
run --frames 400 --input "$O/one.input" --shot 65:"$O/hint.png" --shot 170:"$O/hint-again.png" --shot 206:"$O/rewind.png" \
    --shot 290:"$O/two-weasels.png"
bot() { name=$1; room=$2; frame=$3; shift 3
    run --frames $((frame + 5)) "$@" --opt bot=1 --opt botlevel=2 --opt ready=1 --opt room="$room" --shot "$frame:$O/$name.png"; }
bot bells 13 560
bot dog 16 330
bot biscuits 22 420
bot six 30 640
printf "250 tap SELECT\n" > "$O/pause.input"
run --frames 290 --opt bot=1 --opt botlevel=2 --opt ready=1 --opt room=8 --input "$O/pause.input" --shot 280:"$O/pause.png"
# the end of a run: the bot gives up at a score, the screen 60 frames after the panel's start
over() {    # over <name> <runner options>
    name=$1; shift
    run --frames 9000 "$@" --opt bot=1 --opt seed=5 --opt ready=1 --opt botruns=1 --opt botstop=60
    f=$(sed -n 's/.*run 1 over at frame \([0-9]*\).*/\1/p' "$O/log.txt")
    if [ -n "$f" ]; then run --frames $((f + 70)) "$@" --opt bot=1 --opt seed=5 --opt ready=1 --opt botruns=1 --opt botstop=60 --shot $((f + 60)):"$O/$name.png"
    else ko "the bot run for $name did not end"; fi
}
over gameover
shots="title title-room hint hint-again rewind two-weasels bells dog biscuits six pause gameover"
# a phone held upright
if [ -z "$RS_WIDTH" ]; then
    P="--display 1080x2340 --visible"
    run $P --frames 310 --shot 302:"$O/phone-title.png"
    printf "20 tap-at 50%% 50%%\n80 tap-at @112 @88\n" > "$O/tap.input"
    run $P --frames 160 --input "$O/tap.input" --shot 70:"$O/phone-hint.png" --shot 150:"$O/phone-again.png"
    bot phone-play 30 640 $P --opt touch=1
    over phone-gameover $P
    shots="$shots phone-title phone-hint phone-again phone-play phone-gameover"
fi
n=0
for s in $shots; do
    n=$((n + 1))
    if [ -s "$O/$s.png" ]; then ok "screen: $s"; else ko "screen $s missing"; fi
done
d=$(for s in $shots; do md5sum "$O/$s.png" 2>/dev/null; done | awk '{print $1}' | sort -u | wc -l)
if [ "$d" -ge "$n" ]; then ok "the $n screens all differ"; else ko "only $d different screens of $n"; fi
cp "$O/title.png" "$O/title.1"
run --frames 310 --shot 302:"$O/title.png"
if cmp -s "$O/title.png" "$O/title.1"; then ok "the same picture twice (deterministic)"; else ko "the title is not deterministic"; fi
rm -f "${O:?}/title.1" "${O:?}/one.input" "${O:?}/pause.input" "${O:?}/tap.input" "${O:?}/log.txt"
exit $fail
