#!/bin/sh
# Tapir Trail: every level checked with the game's own rules (tests/explore.c): the end and every calf can be reached without a
# hit, the end from every checkpoint, and nothing is a trap. With "routes" the routes found (every calf, then the end) are
# written to levels/routes.txt: the bot plays them in the game itself.
#   levels_test.sh <tapirtrail_explore> <tmp dir> [routes]
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/tapirtrail/LICENSE.
X=$1
T=${2:-/tmp}/tapirtrail-levels
D=games/tapirtrail/levels
mkdir -p "$T"
fail=0
ALL=$(cd $D && ls [1-9]-[1-9].txt | sed 's/.txt//')
[ -n "$ONLY" ] && ALL=$ONLY         # ONLY="2-1 2-2": these alone (their routes replace the old ones)
for n in $ALL; do
    good=0
    for seed in 1 2 3 4; do         # the search tries at random: a way found is a proof, one not found gets another try
        if $X $D/$n.txt --budget 1500000 --seed $seed --route "$T/$n.route" > "$T/$n.log" 2>&1; then good=1; break; fi
    done
    if [ $good = 1 ]; then
        echo "  ok   level $n: $(grep -c '^  ok' "$T/$n.log") checks (all calves and the end in$(sed -n 's/.*one run, unhurt://p' "$T/$n.log"), no trap)"
    else
        echo "  FAIL level $n:"; grep FAIL "$T/$n.log"; fail=1
    fi
done
if [ "$3" = routes ] && [ $fail = 0 ]; then
    for n in $ALL; do echo "$n $(cat "$T/$n.route")"; done > "$T/new.txt"
    { [ -f $D/routes.txt ] && while read -r n r; do grep -q "^$n " "$T/new.txt" || echo "$n $r"; done < $D/routes.txt; cat "$T/new.txt"; } | sort > "$T/routes.txt"
    cp "$T/routes.txt" $D/routes.txt
    echo "  the routes are in $D/routes.txt"
fi
exit $fail
