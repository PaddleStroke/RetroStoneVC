#!/bin/sh
# Magpie Heist: the screens as pictures, checked: each renders, they differ, and the same run gives the same picture
# twice. Also makes games/magpieheist/docs/screenshots.
#   ui_test.sh <headless binary> <out dir> [scale]
# The screens of a phone held upright too, but in the runs of another width (RS_WIDTH). What is not a screen (scripts,
# logs, the save) goes to build/magpieheist-ui-work, never beside the pictures.
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/magpieheist/LICENSE.
H=$1
O=${2:-build/magpieheist-ui}
S=${3:-1}
. "$(dirname "$0")/way.sh"
T=build/magpieheist-ui-work
mkdir -p "$O" "$T"
fail=0
ok() { echo "  ok   $1"; }
ko() { echo "  FAIL $1"; fail=1; }
run() { $H --scale "$S" --opt music=0 "$@" > "$T/log.txt" 2>&1; }

run --frames 130 --shot 125:"$O/title.png"
{ echo "20 tap A"; way 55 $ALL; } > "$T/all.input"
run --frames 360 --input "$T/all.input" --shot 80:"$O/room1.png" --shot 326:"$O/unseen.png"
{ echo "20 tap A"; way 55 uuuuu; } > "$T/seen.input"
run --frames 330 --input "$T/seen.input" --shot 185:"$O/seen.png" --shot 250:"$O/caught.png"
{ echo "20 tap A"; way 55 uuuurr; echo "120 tap A"; } > "$T/flap.input"
run --frames 140 --input "$T/flap.input" --shot 129:"$O/flap.png"
bot() { name=$1; room=$2; frame=$3; shift 3
    run --frames $((frame + 5)) "$@" --opt bot=1 --opt botlevel=2 --opt ready=1 --opt seed=5 --opt room="$room" --shot "$frame:$O/$name.png"; }
bot gallery 7 200
bot library 15 240
bot vault 23 200
bot theatre 27 220
bot curator 36 260
echo "250 tap SELECT" > "$T/pause.input"
run --frames 290 --opt bot=1 --opt botlevel=2 --opt ready=1 --opt seed=5 --opt room=8 --input "$T/pause.input" --shot 280:"$O/pause.png"
# the end of a run: the bot stands still from a score on, the screen 60 frames after the panel's start
END="--opt bot=1 --opt botlevel=2 --opt seed=5 --opt ready=1 --opt botruns=1 --opt botstop=90"
over() {    # over <name> <runner options>
    name=$1; shift
    run --frames 20000 "$@" $END
    f=$(sed -n 's/.*run 1 over at frame \([0-9]*\).*/\1/p' "$T/log.txt")
    if [ -n "$f" ]; then run --frames $((f + 70)) "$@" $END --shot $((f + 60)):"$O/$name.png"
    else ko "the bot run for $name did not end"; fi
}
over gameover
shots="title room1 unseen seen caught flap gallery library vault theatre curator pause gameover"
# a phone held upright
if [ -z "$RS_WIDTH" ]; then
    P="--display 1080x2340 --visible"
    run $P --frames 130 --shot 125:"$O/phone-title.png"
    # the title after a run: the best score, the jewels
    run --frames 20000 $END --sram "$T/save-$$.srm"
    run $P --frames 130 --sram "$T/save-$$.srm" --shot 125:"$O/phone-title-best.png"
    { echo "20 tap-at 50% 50%"; swipe 58 uuuu 100 330; } > "$T/swipe.input"
    run $P --frames 90 --input "$T/swipe.input" --shot 80:"$O/phone-room1.png"
    bot phone-play 34 300 $P --opt touch=1
    run $P --frames 320 --opt touch=1 --opt ready=1 --opt room=9 --opt bot=1 --opt botlevel=0 --opt seed=2 --shot 315:"$O/phone-gallery.png"
    over phone-gameover $P
    shots="$shots phone-title phone-title-best phone-room1 phone-play phone-gallery phone-gameover"
fi
n=0
for s in $shots; do
    n=$((n + 1))
    if [ -s "$O/$s.png" ]; then ok "screen: $s"; else ko "screen $s missing"; fi
done
d=$(for s in $shots; do md5sum "$O/$s.png" 2>/dev/null; done | awk '{print $1}' | sort -u | wc -l)
if [ "$d" -ge "$n" ]; then ok "the $n screens all differ"; else ko "only $d different screens of $n"; fi
run --frames 130 --shot 125:"$T/title.png"
if cmp -s "$O/title.png" "$T/title.png"; then ok "the same picture twice (deterministic)"; else ko "the title is not deterministic"; fi
exit $fail
