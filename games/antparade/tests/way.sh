# Crumb Parade: lines as runner input, sourced by the tests, in the garden's own places (src/game.h: u from the nest's end,
# v across). MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/antparade/LICENSE.
ROUND="16 92 70 74 110 52 140 44 172 52 210 74 256 92"      # garden 1: over the puddle
# finger <first frame> <u v u v ...> [phone]: one finger along these places, 6 px a frame; on a phone held upright turned
finger() {
    echo "$2" | awk -v f="$1" -v phone="$3" '
        function p(u, v) { return phone ? sprintf("@%d @%d", v + 68, 276 - u) : sprintf("@%d @%d", u + 12, v + 44) }
        { print f, "touch", p($1, $2)
          for (i = 3; i < NF; i += 2) {
              du = $i - $(i - 2); dv = $(i + 1) - $(i - 1); n = int(sqrt(du * du + dv * dv) / 12) + 1
              for (k = 1; k <= n; k++) { f += 2; print f, "move", p(int($(i - 2) + du * k / n), int($(i - 1) + dv * k / n)) }
          }
          print f + 2, "up" }'
}
