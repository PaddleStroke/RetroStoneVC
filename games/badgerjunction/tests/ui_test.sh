#!/bin/sh
# Badger Junction: the screens as pictures, checked: each renders, they differ, and the same run gives the same picture
# twice. Also makes games/badgerjunction/docs/screenshots.
#   ui_test.sh <headless binary> <out dir> [scale]
# The screens of a phone held upright too, but in the runs of another width (RS_WIDTH). What is not a screen (scripts,
# logs, the save) goes to build/badgerjunction-ui-work, never beside the pictures.
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/badgerjunction/LICENSE.
H=$1
O=${2:-build/badgerjunction-ui}
S=${3:-1}
T=build/badgerjunction-ui-work
mkdir -p "$O" "$T"
fail=0
ok() { echo "  ok   $1"; }
ko() { echo "  FAIL $1"; fail=1; }
run() { $H --scale "$S" --opt music=0 "$@" > "$T/log.txt" 2>&1; }

run --frames 260 --shot 250:"$O/title.png"
echo "20 tap A" > "$T/first.input"
run --frames 220 --input "$T/first.input" --opt seed=6 --shot 210:"$O/hint.png"
# bot <name> <trains sent before> <seed> <frame> [runner options]
bot() { name=$1; sent=$2; seed=$3; frame=$4; shift 4
    run --frames $((frame + 5)) "$@" --opt bot=1 --opt botlevel=2 --opt ready=1 --opt seed=$seed --opt sent=$sent --shot "$frame:$O/$name.png"; }
bot early 4 6 700
bot freight 10 6 900
bot busy 30 5 900
bot evening 40 9 1000
bot night 54 9 900
echo "250 tap SELECT" > "$T/pause.input"
run --frames 290 --opt bot=1 --opt botlevel=2 --opt ready=1 --opt seed=5 --opt sent=25 --input "$T/pause.input" --shot 280:"$O/pause.png"
# lost <name> <bot> <seed> <sent before> [runner options]: the picture 60 frames after the crash
lost() { name=$1; set -- "$2" "$3" "$4" "$5" "$6" "$7"
    w="$4 $5 $6 --opt bot=1 --opt botlevel=$1 --opt ready=1 --opt seed=$2 --opt sent=$3"
    run --frames 9000 $w
    f=$(sed -n 's/.*crash at frame \([0-9]*\).*/\1/p' "$T/log.txt" | head -1)
    if [ -n "$f" ]; then run --frames $((f + 65)) $w --shot $((f + 60)):"$O/$name.png"; else ko "no crash for $name"; fi; }
lost wrong 4 5 0
lost crash 0 13 40
# the end of a run: the bot gives up at a score, the screen 60 frames after the panel's start
END="--opt bot=1 --opt botlevel=2 --opt seed=5 --opt ready=1 --opt botruns=1 --opt botstop=42"
over() {    # over <name> <runner options>
    name=$1; shift
    run --frames 20000 "$@" $END
    f=$(sed -n 's/.*run 1 over at frame \([0-9]*\).*/\1/p' "$T/log.txt")
    if [ -n "$f" ]; then run --frames $((f + 70)) "$@" $END --shot $((f + 60)):"$O/$name.png"
    else ko "the bot run for $name did not end"; fi
}
over gameover
shots="title hint early freight busy evening night wrong crash pause gameover"
# a phone held upright
if [ -z "$RS_WIDTH" ]; then
    P="--display 1080x2340 --visible"
    run $P --frames 260 --shot 250:"$O/phone-title.png"
    # the title after a run: the best score
    rm -f "$T/save.srm"
    run --frames 20000 $END --sram "$T/save.srm"
    run $P --frames 260 --sram "$T/save.srm" --shot 250:"$O/phone-title-best.png"
    echo "20 tap-at 50% 50%" > "$T/first.input"
    run $P --frames 220 --input "$T/first.input" --opt seed=6 --shot 210:"$O/phone-hint.png"
    bot phone-busy 30 5 900 $P --opt touch=1
    bot phone-night 54 9 900 $P --opt touch=1
    lost phone-wrong 4 5 0 $P
    lost phone-crash 0 13 40 $P
    over phone-gameover $P
    shots="$shots phone-title phone-title-best phone-hint phone-busy phone-night phone-wrong phone-crash phone-gameover"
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
