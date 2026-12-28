#!/bin/sh
# Badger Junction smoke tests: scripted runs through the headless runner (the title, the first train by hand and without a hand,
# the D-pad's cursor, the end of a run, pause, save RAM), the bot hook, strict mode and determinism.
#   smoke_test.sh <headless binary> <tmp dir>
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/badgerjunction/LICENSE.
H=$1
T=${2:-/tmp}/badgerjunction-tests
mkdir -p "$T"
fail=0
ok() { echo "  ok   $1"; }
ko() { echo "  FAIL $1"; fail=1; }
check() {   # check <name> <expected regexp> <output>
    if echo "$3" | grep -q "$2"; then ok "$1"; else ko "$1: expected '$2' in: $(echo "$3" | grep 'state:\|strict')"; fi
}
strict() { if echo "$2" | grep -q "rs strict"; then ko "$1: strict mode: $(echo "$2" | grep 'rs strict' | head -3)"; else ok "$1: no strict-mode warning"; fi; }
run() { $H --opt music=0 --opt dump=1 --opt seed=6 "$@" 2>&1; }

out=$(run --frames 900 --opt strict=1)
check "title: nothing happens without input" "state: st=0 .*score=0 .*runs=0 " "$out"
strict "title" "$out"

echo "20 tap A" > "$T/start.input"
out=$(run --frames 300 --input "$T/start.input")
check "A on the title starts a run at once, and throws nothing; one train is on its way" "state: st=1 phase=0 sent=1 home=0 .*throws=0 sw=00000 " "$out"
out=$(run --frames 2000 --input "$T/start.input")
check "nobody throws a switch: the first train ends in the wrong shed" "state: st=2 .*home=0 score=0 .*throws=0 .*crash=2 .*runs=1 " "$out"
f=$(echo "$out" | sed -n 's/.*crash at frame \([0-9]*\).*/\1/p')
if [ "${f:-0}" -ge 440 ]; then ok "... not before 7 seconds (frame $f)"; else ko "the run ended too early (frame $f)"; fi

printf "20 tap A\n200 tap A\n" > "$T/pad.input"
out=$(run --frames 800 --input "$T/pad.input" --opt strict=1)
check "one more press brings the first train home (the cursor begins on its switch)" "state: st=1 phase=0 .*home=[1-9] score=[1-9] .*throws=1 sw=00100 .*taught=1 " "$out"
strict "the first train" "$out"
printf "20 tap A\n60 tap RIGHT\n80 tap B\n" > "$T/pad2.input"
out=$(run --frames 100 --input "$T/pad2.input")
check "the D-pad moves the cursor, B throws as well" "throws=1 sw=000\(10\|01\) cur=[34] " "$out"

# the bot gives up at the first point
END="--opt bot=1 --opt botstop=1"
out=$(run --frames 6000 $END)
check "one train too many in a wrong place: game over" "state: st=2 .*runs=1 " "$out"
over=$(echo "$out" | sed -n 's/.*run 1 over at frame \([0-9]*\).*/\1/p')
echo "$((over + 60)) tap A" > "$T/back.input"
out=$(run --frames $((over + 65)) $END --input "$T/back.input")
check "game over: one press goes back to the title (the only menu)" "state: st=0 .*runs=1 " "$out"

printf "20 tap A\n60 tap A\n300 tap SELECT\n350 tap A\n" > "$T/pause.input"
a=$(run --frames 320 --input "$T/pause.input" | sed -n 's/.*throws=\([0-9]*\) .*paused=\([0-9]\) hash=\(.*\)/\2 \1 \3/p')
b=$(run --frames 600 --input "$T/pause.input" | sed -n 's/.*throws=\([0-9]*\) .*paused=\([0-9]\) hash=\(.*\)/\2 \1 \3/p')
if [ "$a" = "$b" ] && [ "${a%% *}" = "1" ]; then ok "Select pauses: no train moves, no switch either"; else ko "pause: '$a' vs '$b'"; fi

rm -f "${T:?}/save.srm"
out=$(run --frames 20000 --opt bot=1 --opt botstop=20 --sram "$T/save.srm")
s=$(echo "$out" | sed -n 's/.*state: .* score=\([0-9]*\) .*/\1/p')
out=$(run --frames 10 --sram "$T/save.srm")
if [ "${s:-0}" -ge 20 ]; then check "save RAM: the best score ($s) persists" "score=0 best=$s " "$out"; else ko "save RAM: no run of 20 points ($s)"; fi
printf 'X' | dd of="$T/save.srm" bs=1 seek=9 conv=notrunc 2>/dev/null
out=$(run --frames 10 --sram "$T/save.srm")
check "save RAM: a damaged save is let go" "score=0 best=0 " "$out"

# the bot hook (bot.c): the good player with a finger and with a D-pad, and the one who follows the solver's plan
for pad in 0 1; do
    out=$(run --frames 24000 --opt bot=1 --opt botpad=$pad --opt strict=1)
    s=$(echo "$out" | sed -n 's/.*state: .* score=\([0-9]*\) .*/\1/p')
    if [ "${s:-0}" -ge 40 ]; then ok "the bot (botpad=$pad) reaches $s"; else ko "the bot (botpad=$pad) only reached $s: $(echo "$out" | grep state)"; fi
    strict "the bot's run" "$out"
done
out=$(run --frames 20000 --opt bot=1 --opt botlevel=2 --opt touch=1 --opt strict=1)
check "the solver's bot plays on for more than five minutes" "state: st=1 phase=0 .*runs=0 " "$out"
strict "its run (every kind of train, four and five at once)" "$out"

# the app's pause button is a pad's Start: whoever plays with a finger keeps the finger's signs (no cursor)
printf "20 tap-at 50%% 50%%\n60 tap START\n90 tap START\n" > "$T/app_pause.input"
out=$(run --frames 120 --input "$T/app_pause.input")
check "the app's pause button does not bring the pad's cursor" "state: st=1 .*touch=1 .*paused=0 " "$out"

# a window made wider or narrower, a phone turned, in the middle of a run and on the title: the picture is the one of the new screen
W=${RS_WIDTH:-320}
for o in 320 427 520; do
    [ "$o" = "$W" ] && continue
    for at in "play --opt bot=1 --opt botlevel=2 --opt ready=1 --opt sent=40" "title --opt title=1"; do
        run ${at#* } --frames 610 --width "$o" --png "$T/size1.png" > /dev/null
        run ${at#* } --frames 610 --width "$W" --resize "300:$o" --png "$T/size2.png" > /dev/null
        if cmp -s "$T/size1.png" "$T/size2.png"; then ok "${at%% *}: from $W to $o wide, the same picture"; else ko "${at%% *}: from $W to $o wide, another picture"; fi
    done
done
for d in "2340x1080 1080x2340" "1080x2340 2340x1080"; do
    a="--opt bot=1 --opt botlevel=2 --opt ready=1 --opt sent=40"
    run $a --frames 610 --display "${d#* }" --png "$T/size1.png" | grep "state:" | tail -1 > "$T/size1.txt"
    run $a --frames 610 --display "${d% *}" --resize "300:${d#* }" --png "$T/size2.png" | grep "state:" | tail -1 > "$T/size2.txt"
    if cmp -s "$T/size1.png" "$T/size2.png" && cmp -s "$T/size1.txt" "$T/size2.txt"; then ok "a phone turned (${d% *} to ${d#* }): the same run, the same picture"
    else ko "a phone turned (${d% *} to ${d#* }): another run or picture"; fi
done

# determinism: the same inputs, the same run (state hash and picture), twice
for k in 1 2; do
    run --frames 700 --input "$T/pad.input" --png "$T/det$k.png" | grep "state:" > "$T/det$k.txt"
    run --frames 5000 --opt bot=1 --png "$T/bot$k.png" | grep "state:" > "$T/bot$k.txt"
done
if cmp -s "$T/det1.txt" "$T/det2.txt" && cmp -s "$T/det1.png" "$T/det2.png"; then ok "determinism: a scripted run twice, same state and picture"
else ko "determinism (script)"; fi
if cmp -s "$T/bot1.txt" "$T/bot2.txt" && cmp -s "$T/bot1.png" "$T/bot2.png"; then ok "determinism: a bot run twice, same state and picture"
else ko "determinism (bot)"; fi
exit $fail
