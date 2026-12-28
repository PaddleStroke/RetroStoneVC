#!/bin/sh
# The titles on a touch screen (rs_touch_ask; games/common/src/house_ui.h "the tapping finger"), for any game with the
# house kit: with --touch-screen the title shows a finger instead of PRESS A, a pad brings PRESS A
# back pixel for pixel, and no language has a layout error, at 320, wide and upright.
#   touch_title_test.sh <headless binary> <out dir>
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft).
H=$1
O=${2:-build/touch-title}
mkdir -p "$O"
fail=0
ok() { echo "  ok   $1"; }
ko() { echo "  FAIL $1"; fail=1; }
same() { cmp -s "$O/$1.png" "$O/$2.png"; }
run() { out=$1; shift; $H --opt music=0 --frames 72 --png "$O/$out.png" "$@" 2>&1; }
printf "10 P2 tap B\n" > "$O/pad.input"                       # (B on a pad that has not joined does nothing)
for view in "320 --width 320" "wide --width 520" "tall --display 1080x2340"; do
    n=${view%% *}
    v=${view#* }
    run "$n-pad" $v > /dev/null
    run "$n-touch" $v --touch-screen > /dev/null
    if same "$n-pad" "$n-touch"; then ko "$n: the touch screen's title is the pad's"; else ok "$n: a finger on the title"; fi
    run "$n-back" $v --touch-screen --input "$O/pad.input" > /dev/null
    if same "$n-pad" "$n-back"; then ok "$n: a pad brings PRESS A back, the same picture"; else ko "$n: not the pad's title after a pad"; fi
    bad=""
    for l in en fr de es it pt_BR pt_PT nl da sv nb fi pl cs tr id ru uk el ja zh_CN ko; do
        run "$n-lang" $v --touch-screen --lang $l | grep "i18n:" && bad="$bad $l"
    done
    if [ -z "$bad" ]; then ok "$n: no layout error in 22 languages"; else ko "$n: layout errors in$bad"; fi
done
exit $fail
