#!/bin/sh
# Gibbon Gongs: the screens as screenshots, checked: each renders, they differ, and the same run gives the same picture
# twice. Also makes games/towertoss/docs/screenshots (make towertoss-screenshots).
#   ui_test.sh <headless binary> <out dir> [scale]
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/towertoss/LICENSE.
H=$1
O=${2:-/tmp/towertoss-ui}
S=${3:-1}
mkdir -p "$O"
fail=0
ok() { echo "  ok   $1"; }
ko() { echo "  FAIL $1"; fail=1; }
run() { $H --scale "$S" --opt music=0 "$@" > "$O/log.txt" 2>&1; }
UP="--display 1080x2340 --visible"

printf "30 tap A\n" > "$O/a.input"
run --frames 130 --shot 120:"$O/title.png"
run --frames 130 $UP --opt stars=6 --shot 120:"$O/title-upright.png"
run --frames 110 --input "$O/a.input" --opt stars=16 --shot 100:"$O/map.png"
run --frames 110 $UP --input "$O/a.input" --opt stars=16 --shot 100:"$O/map-upright.png"
run --frames 130 --opt ready=1 --opt touch=1 --shot 100:"$O/first-throw.png"
run --frames 130 $UP --opt ready=1 --opt touch=1 --shot 100:"$O/first-throw-upright.png"
# a durian at the mill: aimed, burst, falling
printf "20 touch @200 @120\n24 move @190 @118\n28 move @140 @104\n40 up\n82 tap-at @200 @120\n" > "$O/hit.input"
run --frames 180 --opt ready=1 --opt level=21 --input "$O/hit.input" --shot 36:"$O/aim.png" --shot 90:"$O/burst.png" --shot 128:"$O/fall.png"
run --frames 180 $UP --opt ready=1 --opt level=21 --opt touch=1 --input "$O/hit.input" --shot 128:"$O/fall-upright.png"
printf "60 tap SELECT\n" > "$O/pause.input"
run --frames 90 --opt ready=1 --opt level=8 --input "$O/pause.input" --shot 80:"$O/pause.png"
for p in 9:harbour 16:snow 28:autumn 33:sky; do
    run --frames 60 --opt ready=1 --opt level=${p%:*} --shot 50:"$O/${p#*:}.png"
done
run --frames 60 $UP --opt ready=1 --opt touch=1 --opt level=10 --shot 50:"$O/harbour-upright.png"
run --frames 300 --opt ready=1 --opt level=20 --opt bot=1 --opt botlevel=2 --shot 170:"$O/seesaw.png"
over() {    # over <name> <screen options>: a level won, its panel
    n=$1; shift
    B="--opt bot=1 --opt botlevel=2 --opt ready=1 --opt level=19 --opt stars=3 --opt seed=2"
    run --frames 3000 $B
    f=$(sed -n 's/.*run 1 over at frame \([0-9]*\).*/\1/p' "$O/log.txt")
    if [ -n "$f" ]; then run --frames $((f + 110)) "$@" $B --shot $((f + 100)):"$O/$n.png"; else ko "$n: the bot's level did not end"; fi
}
over won
over won-upright $UP
printf "30 UP\n90 -\n100 LEFT\n140 -\n150 tap A\n600 tap A\n1000 tap A\n" > "$O/lose.input"
run --frames 2400 --opt ready=1 --input "$O/lose.input"
f=$(sed -n 's/.*run 1 over at frame \([0-9]*\).*/\1/p' "$O/log.txt"); f=${f:-1500}
run --frames $((f + 110)) --opt ready=1 --input "$O/lose.input" --shot $((f + 100)):"$O/lost.png"

shots="title title-upright map map-upright first-throw first-throw-upright aim burst fall fall-upright pause harbour snow autumn sky harbour-upright seesaw won won-upright lost"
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
rm -f "${O:?}/title.1" "${O:?}/log.txt" "${O:?}"/*.input
exit $fail
