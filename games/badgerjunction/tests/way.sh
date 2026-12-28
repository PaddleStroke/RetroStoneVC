# Badger Junction: a finger on a switch as runner input, sourced by the tests; the switches by number, as in src/play.c.
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/badgerjunction/LICENSE.
# at <frame> <switch> [phone] [finger, T2...]: a tap on its plate; on a phone held upright the yard is turned
at() {
    set -- "$1" $(echo "80 48 80 144 160 96 240 48 240 144" | awk -v s="$2" '{ print $(s * 2 + 1), $(s * 2 + 2) }') "$3" "$4"
    if [ "$4" = phone ]; then echo "$1 $5 tap-at @$(($3 + 64)) @$(($2 - 40))"; else echo "$1 $5 tap-at @$2 @$(($3 + 40))"; fi
}
