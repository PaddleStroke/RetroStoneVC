# Magpie Heist: a way through a room (u r d l, . waits; tests/solve.h makes them) as runner input, a hop each 8 frames,
# sourced by the tests. MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/magpieheist/LICENSE.
# (build/host/magpieheist_rules --way prints these two)
ALL=uuuullllrrrrrrrrllluuuuluuuu         # room 1: everything, unseen
JEWEL=uuuulluuuurruuuu                  # room 1: the jewel alone
# way <first frame> <way>: taps on the d-pad
way() {
    f=$1; w=$2
    while [ -n "$w" ]; do
        r=${w#?}; c=${w%"$r"}; w=$r
        case $c in u) b=UP;; r) b=RIGHT;; d) b=DOWN;; l) b=LEFT;; *) b=;; esac
        [ -z "$b" ] || echo "$f tap $b"
        f=$((f + 8))
    done
}
# swipe <first frame> <way> <x> <y>: the same with one finger that stays down (stage pixels): it pulls, comes back, pulls
swipe() {
    f=$1; w=$2; x=$3; y=$4
    echo "$((f - 4)) touch @$x @$y"
    while [ -n "$w" ]; do
        r=${w#?}; c=${w%"$r"}; w=$r
        case $c in u) p="@$x @$((y - 16))";; r) p="@$((x + 16)) @$y";; d) p="@$x @$((y + 16))";; l) p="@$((x - 16)) @$y";; *) p=;; esac
        [ -z "$p" ] || { echo "$f move $p"; echo "$((f + 4)) move @$x @$y"; }
        f=$((f + 8))
    done
    echo "$f up"
}
