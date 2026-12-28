# Badger Junction (games/badgerjunction): its make targets, included by the root Makefile.
#
#   make badgerjunction                host builds: badgerjunction (SDL2), badgerjunction_headless, badgerjunction_libretro.so
#   make badgerjunction-check          all its tests (the rules, the solver's proof, libretro loader, smoke + bot + determinism, touch, UI screens, save states, audit),
#                            at 320 and at each widescreen width of WIDTHS (427 520), and save states across widths
#   make badgerjunction-dist           dist/windows/BadgerJunction.exe, dist/libretro/badgerjunction_libretro.so (+ .armhf.so)
#   make badgerjunction-windows        only the Windows exe
#   make badgerjunction-armhf          the libretro core for the RetroStone2 (Cortex-A7)
#   make badgerjunction-screenshots    games/badgerjunction/docs/screenshots/
#   make badgerjunction-art            redraw the code-drawn art (tools/make_art.py; commit art/)
#
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/badgerjunction/LICENSE; the rules below follow the root Makefile.

BADGERJUNCTION_MAKE = $(MAKE) --no-print-directory GAME=badgerjunction GAME_NAME=BadgerJunction
BADGERJUNCTION_DIR  = games/badgerjunction
# the house style kit (games/common/src, docs/art-direction.md) is compiled in
HOUSE_UI_badgerjunction = 1
# widescreen (docs/spec.md "Widescreen"; rs_game.max_width): the checks run at 320 and again at each width of WIDTHS
WIDESCREEN_badgerjunction = 1

.PHONY: badgerjunction badgerjunction-check badgerjunction-windows badgerjunction-armhf badgerjunction-dist badgerjunction-screenshots badgerjunction-art

badgerjunction:
	+$(BADGERJUNCTION_MAKE) host
badgerjunction-windows:
	+$(BADGERJUNCTION_MAKE) windows
badgerjunction-armhf:
	+$(BADGERJUNCTION_MAKE) armhf
badgerjunction-dist:
	+$(BADGERJUNCTION_MAKE) dist

BADGERJUNCTION_OBJ_HOST = $(patsubst %.c,build/host/%.o,$(wildcard $(BADGERJUNCTION_DIR)/src/*.c) $(HOUSE_SRC))

# the rules' test links the rules, the solver and the bots alone; it proves that every train let in has a way home
BADGERJUNCTION_RULES_SRC = $(BADGERJUNCTION_DIR)/src/play.c $(BADGERJUNCTION_DIR)/src/plan.c $(BADGERJUNCTION_DIR)/src/bot.c $(BADGERJUNCTION_DIR)/tests/test_rules.c
build/host/badgerjunction_rules: $(BADGERJUNCTION_RULES_SRC) $(BADGERJUNCTION_DIR)/src/game.h
	@mkdir -p $(dir $@)
	$(HOST_CC) $(CSTD) $(OPT) $(WARN) -Isdk/include -I$(BADGERJUNCTION_DIR)/src $(BADGERJUNCTION_RULES_SRC) -o $@

# what the picture foretells (a crash, the switch to point at), against the rules
BADGERJUNCTION_LOOK_SRC = $(BADGERJUNCTION_DIR)/src/play.c $(BADGERJUNCTION_DIR)/src/plan.c $(BADGERJUNCTION_DIR)/src/bot.c $(BADGERJUNCTION_DIR)/src/look.c $(BADGERJUNCTION_DIR)/tests/test_look.c
build/host/badgerjunction_look: $(BADGERJUNCTION_LOOK_SRC) $(BADGERJUNCTION_DIR)/src/game.h
	@mkdir -p $(dir $@)
	$(HOST_CC) $(CSTD) $(OPT) $(WARN) -Isdk/include -I$(BADGERJUNCTION_DIR)/src $(BADGERJUNCTION_LOOK_SRC) -o $@

badgerjunction-check:
	+$(BADGERJUNCTION_MAKE) host build/host/test_libretro build/host/badgerjunction_test_states build/host/badgerjunction_rules build/host/badgerjunction_look
	./build/host/badgerjunction_rules
	./build/host/badgerjunction_look
	./build/host/test_libretro build/host/badgerjunction_libretro.so 600
	sh $(BADGERJUNCTION_DIR)/tests/smoke_test.sh build/host/badgerjunction_headless build
	sh $(BADGERJUNCTION_DIR)/tests/touch_test.sh build/host/badgerjunction_headless build "$(WIDTHS)"
	sh $(BADGERJUNCTION_DIR)/tests/ui_test.sh build/host/badgerjunction_headless build/badgerjunction-ui
	sh $(BADGERJUNCTION_DIR)/tests/state_test.sh build/host/badgerjunction_test_states build/states
	$(PYTHON) tools/state_audit.py --game badgerjunction build/host/badgerjunction_test_states $(BADGERJUNCTION_OBJ_HOST)
	set -e; for w in $(WIDTHS); do echo "== widescreen: $$w x 240"; \
	    a=$$(case $$w in 427) echo 16:9;; 520) echo Wide;; esac); \
	    [ -z "$$a" ] || ./build/host/test_libretro build/host/badgerjunction_libretro.so 600 $$a $$w; \
	    RS_WIDTH=$$w sh $(BADGERJUNCTION_DIR)/tests/smoke_test.sh build/host/badgerjunction_headless build/w$$w; \
	    RS_WIDTH=$$w sh $(BADGERJUNCTION_DIR)/tests/ui_test.sh build/host/badgerjunction_headless build/badgerjunction-ui-$$w; \
	    RS_WIDTH=$$w sh $(BADGERJUNCTION_DIR)/tests/state_test.sh build/host/badgerjunction_test_states build/states-$$w; \
	    for o in 320 $(WIDTHS); do [ $$o = $$w ] || ./build/host/badgerjunction_test_states --width $$o --opt bot=1 --opt ready=1 \
	        --input build/states-$$w/badgerjunction-run.input --resume build/states-$$w/badgerjunction-run --any-width | grep -q "all passed" \
	        || { echo "FAIL a state saved at $$w does not load at $$o"; exit 1; }; done; \
	    echo "  ok   a state saved at $$w loads at the other widths"; \
	done

badgerjunction-screenshots:
	+$(BADGERJUNCTION_MAKE) build/host/badgerjunction_headless
	sh $(BADGERJUNCTION_DIR)/tests/ui_test.sh build/host/badgerjunction_headless $(BADGERJUNCTION_DIR)/docs/screenshots 2

badgerjunction-art:
	$(PYTHON) $(BADGERJUNCTION_DIR)/tools/make_art.py
