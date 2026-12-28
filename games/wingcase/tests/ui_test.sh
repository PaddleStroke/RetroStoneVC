#!/bin/sh
# Wingcase: the screens as pictures: each one renders, they differ, and the same run gives the same picture twice. Also makes
# games/wingcase/docs/screenshots.
#   ui_test.sh <headless binary> <out dir> [scale]
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/wingcase/LICENSE.
H=$1
O=${2:-/tmp/wingcase-ui}
S=${3:-1}
mkdir -p "$O"
X=$(mktemp -d "${TMPDIR:-/tmp}/wingcase-ui.XXXXXX")            # (the log and the copy to compare: not among the pictures)
fail=0
ok() { echo "  ok   $1"; }
ko() { echo "  FAIL $1"; fail=1; }
run() { $H --scale "$S" --opt music=0 --opt sound=0 --opt seed=7 "$@" > "$X/log.txt" 2>&1; }
shots=""
shot() {    # shot <name> <frame> <options>
    n=$1; f=$2; shift 2
    run --frames $((f + 2)) "$@" --shot "$f:$O/$n.png"
    shots="$shots $n"
}
all() {     # all <prefix> <runner options>
    p=$1; shift
    shot ${p}title 120 "$@"
    shot ${p}meadow 100 "$@" --opt scene=early --opt x=44 --opt y=47
    shot ${p}night 100 "$@" --opt scene=night --opt x=17 --opt y=17
    shot ${p}station 100 "$@" --opt scene=room
    shot ${p}talk 60 "$@" --opt scene=talk --opt sp=3 --opt tab=1 --opt sub=0
    shot ${p}closeup 300 "$@" --opt scene=catch --opt sp=1
    shot ${p}newpage 60 "$@" --opt scene=page --opt sp=1
    shot ${p}notebook 60 "$@" --opt scene=book
    shot ${p}page 60 "$@" --opt scene=book --opt sp=8
    shot ${p}growing 60 "$@" --opt scene=book --opt sp=1 --opt sub=2
    shot ${p}letter 60 "$@" --opt scene=book --opt tab=1
    shot ${p}map 60 "$@" --opt scene=book --opt tab=2
    shot ${p}stump 100 "$@" --opt scene=show --opt who=5 --opt sp=2
    shot ${p}jar 60 "$@" --opt scene=jars
    shot ${p}wood 100 "$@" --opt scene=free --opt area=1 --opt x=38 --opt y=48
    shot ${p}stream 100 "$@" --opt scene=free --opt area=2
    shot ${p}heath 100 "$@" --opt scene=free --opt area=3
    shot ${p}town 100 "$@" --opt scene=night --opt area=4
    shot ${p}woodstump 100 "$@" --opt scene=show --opt area=1 --opt who=10 --opt sp=16
    shot ${p}pages 60 "$@" --opt scene=book --opt area=3
    shot ${p}travel 60 "$@" --opt scene=book --opt area=2 --opt tab=2
    shot ${p}chapter 100 "$@" --opt scene=end --opt area=1 --opt sub=1
}
all "" --width "${RS_WIDTH:-320}"
[ -n "$RS_WIDTH" ] || all phone- --display 1080x2340 --visible
n=0
for s in $shots; do
    n=$((n + 1))
    if [ -s "$O/$s.png" ]; then ok "screen: $s"; else ko "screen $s missing"; fi
done
d=$(for s in $shots; do md5sum "$O/$s.png" 2>/dev/null; done | awk '{print $1}' | sort -u | wc -l)
if [ "$d" -ge "$n" ]; then ok "the $n screens all differ"; else ko "only $d different screens of $n"; fi
cp "$O/stump.png" "$X/stump.png"
shot stump 100 --width "${RS_WIDTH:-320}" --opt scene=show --opt who=5 --opt sp=2
if cmp -s "$O/stump.png" "$X/stump.png"; then ok "the stump renders the same twice"; else ko "the stump differs between two runs"; fi
rm -r "$X"
exit $fail
