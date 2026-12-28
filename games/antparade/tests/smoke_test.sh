#!/bin/sh
# Crumb Parade smoke tests: scripted runs through the headless runner (the title, the first garden by hand, with a D-pad and
# without a line at all; the end of a run, pause, save RAM), the bot hook and determinism.
#   smoke_test.sh <headless binary> <tmp dir>
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/antparade/LICENSE.
H=$1
T=${2:-/tmp}/antparade-tests
. "$(dirname "$0")/way.sh"
mkdir -p "$T"
fail=0
ok() { echo "  ok   $1"; }
ko() { echo "  FAIL $1"; fail=1; }
check() {   # check <name> <expected regexp> <output>
    if echo "$3" | grep -q "$2"; then ok "$1"; else ko "$1: expected '$2' in: $(echo "$3" | grep 'state:\|strict')"; fi
}
strict() { if echo "$2" | grep -q "rs strict"; then ko "$1: strict mode: $(echo "$2" | grep 'rs strict' | head -3)"; else ok "$1: no strict-mode warning"; fi; }
run() { $H --opt music=0 --opt dump=1 "$@" 2>&1; }

out=$(run --frames 900 --opt strict=1)
check "title: nothing happens without input" "state: st=0 .*score=0 .*runs=0 " "$out"
strict "title" "$out"

echo "20 tap A" > "$T/start.input"
out=$(run --frames 400 --input "$T/start.input")
check "A on the title enters the first garden at once; the ants wait for the player" "state: st=1 stage=0 garden=1 phase=1 .*waited=0 .*lost=0 .*drawn=0 " "$out"
out=$(run --frames 1000 --input "$T/start.input")
check "... but not for ever: without a scent they walk to the puddle and stop there" "state: st=1 stage=0 garden=1 .*waited=1 .*fed=0 lost=0" "$out"
out=$(run --frames 2000 --input "$T/start.input")
check "... nobody helps: the first that falls in ends the run" "state: st=2 stage=0 .*fed=0 lost=1 .*runs=1 " "$out"
f=$(echo "$out" | sed -n 's/.*run 1 over at frame \([0-9]*\).*/\1/p')
if [ "${f:-0}" -ge 900 ]; then ok "... not before 15 seconds (frame $f)"; else ko "the run ended too early (frame $f)"; fi

# garden 1 by hand, with the D-pad: B to the nest, A held, round the puddle: up and right, right, down and right
printf "20 tap A\n70 tap B\n80 A+UP+RIGHT\n105 A+RIGHT\n150 A+DOWN+RIGHT\n172 A+RIGHT\n190 -\n" > "$T/pad.input"
out=$(run --frames 640 --input "$T/pad.input" --opt strict=1)
check "a line with the D-pad and A: the ants follow it to the picnic, nobody is lost" "state: st=1 stage=0 .*fed=[3-9] lost=0 " "$out"
strict "the first garden" "$out"

# the bot gives up at the first point: the first ant that goes astray is the end
END="--opt bot=1 --opt botstop=1 --opt seed=3"
out=$(run --frames 6000 $END)
check "one ant lost: game over" "state: st=2 .*lost=1 .*runs=1 " "$out"
over=$(echo "$out" | sed -n 's/.*run 1 over at frame \([0-9]*\).*/\1/p')
echo "$((over + 60)) tap A" > "$T/back.input"
out=$(run --frames $((over + 65)) $END --input "$T/back.input")
check "game over: one press goes back to the title (the only menu)" "state: st=0 .*runs=1 " "$out"

printf "20 tap A\n70 tap B\n80 A+UP+RIGHT\n105 A+RIGHT\n150 -\n300 tap SELECT\n" > "$T/pause.input"
a=$(run --frames 320 --input "$T/pause.input" | sed -n 's/.*paused=\([0-9]\) hash=\(.*\)/\1 \2/p')
b=$(run --frames 600 --input "$T/pause.input" | sed -n 's/.*paused=\([0-9]\) hash=\(.*\)/\1 \2/p')
if [ "$a" = "$b" ] && [ "${a% *}" = "1" ]; then ok "Select pauses (the scent does not fade)"; else ko "pause: '$a' vs '$b'"; fi

rm -f "${T:?}/save.srm"
out=$(run --frames 20000 --opt bot=1 --opt seed=8 --opt botstop=60 --sram "$T/save.srm")
s=$(echo "$out" | sed -n 's/.*state: .* score=\([0-9]*\) .*/\1/p')
out=$(run --frames 10 --sram "$T/save.srm")
if [ "${s:-0}" -ge 60 ]; then check "save RAM: the best score ($s) persists" "score=0 best=$s " "$out"; else ko "save RAM: no run of 60 points ($s)"; fi
python3 "$(dirname "$0")/old_save.py" "$T/save.srm"
out=$(run --frames 10 --sram "$T/save.srm")
check "save RAM: a best of the old rules (version 1, ten ants to lose) is let go" "score=0 best=0 " "$out"

# the bot hook (bot.c), with a finger and with a D-pad: it must reach 100, 80 with the default settings
for pad in 0 1; do
    out=$(run --frames 24000 --opt bot=1 --opt botpad=$pad --opt seed=2 --opt strict=1)
    s=$(echo "$out" | sed -n 's/.*state: .* score=\([0-9]*\) .*/\1/p')
    if [ "${s:-0}" -ge $((100 - pad * 20)) ]; then ok "the bot (botpad=$pad) reaches $s"; else ko "the bot (botpad=$pad) only reached $s: $(echo "$out" | grep state)"; fi
    strict "the bot's run" "$out"
done
for g in 3 7 8 9 13 14 17 18; do
    out=$(run --frames 1500 --opt bot=1 --opt botlevel=2 --opt ready=1 --opt touch=1 --opt strict=1 --opt garden=$g --opt stage=20 --opt seed=4)
    strict "garden $g, the fastest pace" "$out"
done

# determinism: the same inputs, the same run (state hash and picture), twice
for k in 1 2; do
    run --frames 330 --input "$T/pad.input" --png "$T/det$k.png" | grep "state:" > "$T/det$k.txt"
    run --frames 5000 --opt bot=1 --opt seed=5 --png "$T/bot$k.png" | grep "state:" > "$T/bot$k.txt"
done
if cmp -s "$T/det1.txt" "$T/det2.txt" && cmp -s "$T/det1.png" "$T/det2.png"; then ok "determinism: a scripted run twice, same state and picture"
else ko "determinism (script)"; fi
if cmp -s "$T/bot1.txt" "$T/bot2.txt" && cmp -s "$T/bot1.png" "$T/bot2.png"; then ok "determinism: a bot run twice, same state and picture"
else ko "determinism (bot)"; fi
exit $fail
