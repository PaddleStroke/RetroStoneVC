# Tapir Trail (games/tapirtrail): its make targets, included by the root Makefile.
#
#   make tapirtrail                host builds: tapirtrail (SDL2), tapirtrail_headless, tapirtrail_libretro.so
#   make tapirtrail-check          all its tests: the rules (tests/test_rules.c), every level checked with the real rules
#                                  (tests/explore.c: the end, the calves, every checkpoint, no trap), the libretro loader,
#                                  the smoke tests (flow, save RAM, the bot through every level, determinism), the touch
#                                  controls, the UI screens, the save states and their audit, at 320 and at each widescreen
#                                  width of WIDTHS (427 520), states across widths, the tall screen, the frame cost
#   make tapirtrail-levels         only the levels' check; ROUTES=1 also records the bot's routes (levels/routes.txt)
#   make tapirtrail-dist           dist/windows/TapirTrail.exe, dist/libretro/tapirtrail_libretro.so (+ .armhf.so)
#   make tapirtrail-windows        only the Windows exe
#   make tapirtrail-armhf          the libretro core for the RetroStone2 (Cortex-A7)
#   make tapirtrail-screenshots    games/tapirtrail/docs/screenshots/
#   make tapirtrail-art            redraw the code-drawn art (tools/make_art.py; commit art/)
#
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/tapirtrail/LICENSE; the rules below follow the root Makefile.

TAPIRTRAIL_MAKE = $(MAKE) --no-print-directory GAME=tapirtrail GAME_NAME=TapirTrail
TAPIRTRAIL_DIR  = games/tapirtrail
# the house style kit (games/common/src, docs/art-direction.md) is compiled in
HOUSE_UI_tapirtrail = 1
# widescreen (docs/spec.md "Widescreen"; rs_game.max_width): the checks run at 320 and again at each width of WIDTHS
WIDESCREEN_tapirtrail = 1

.PHONY: tapirtrail tapirtrail-check tapirtrail-levels tapirtrail-windows tapirtrail-armhf tapirtrail-dist \
        tapirtrail-screenshots tapirtrail-art

tapirtrail:
	+$(TAPIRTRAIL_MAKE) host
tapirtrail-windows:
	+$(TAPIRTRAIL_MAKE) windows
tapirtrail-armhf:
	+$(TAPIRTRAIL_MAKE) armhf
tapirtrail-dist:
	+$(TAPIRTRAIL_MAKE) dist

TAPIRTRAIL_OBJ_HOST = $(patsubst %.c,build/host/%.o,$(wildcard $(TAPIRTRAIL_DIR)/src/*.c) $(HOUSE_SRC))
TAPIRTRAIL_RULES = $(TAPIRTRAIL_DIR)/src/level.c $(TAPIRTRAIL_DIR)/src/world.c $(TAPIRTRAIL_DIR)/src/boss.c

# the rules alone with their tests, and the level checker
build/host/tapirtrail_rules: $(TAPIRTRAIL_RULES) $(TAPIRTRAIL_DIR)/src/game.h $(TAPIRTRAIL_DIR)/tests/test_rules.c
	@mkdir -p $(dir $@)
	$(HOST_CC) $(CSTD) $(OPT) $(WARN) -I$(TAPIRTRAIL_DIR)/src $(TAPIRTRAIL_RULES) $(TAPIRTRAIL_DIR)/tests/test_rules.c -o $@
build/host/tapirtrail_explore: $(TAPIRTRAIL_RULES) $(TAPIRTRAIL_DIR)/src/game.h $(TAPIRTRAIL_DIR)/tests/explore.c
	@mkdir -p $(dir $@)
	$(HOST_CC) $(CSTD) $(OPT) $(WARN) -I$(TAPIRTRAIL_DIR)/src $(TAPIRTRAIL_RULES) $(TAPIRTRAIL_DIR)/tests/explore.c -o $@

tapirtrail-levels:
	+$(TAPIRTRAIL_MAKE) build/host/tapirtrail_explore
	sh $(TAPIRTRAIL_DIR)/tests/levels_test.sh build/host/tapirtrail_explore build $(if $(ROUTES),routes)

tapirtrail-check:
	+$(TAPIRTRAIL_MAKE) host build/host/test_libretro build/host/tapirtrail_test_states build/host/tapirtrail_rules \
	    build/host/tapirtrail_explore
	./build/host/tapirtrail_rules
	sh $(TAPIRTRAIL_DIR)/tests/levels_test.sh build/host/tapirtrail_explore build
	./build/host/test_libretro build/host/tapirtrail_libretro.so 600
	sh $(TAPIRTRAIL_DIR)/tests/smoke_test.sh build/host/tapirtrail_headless build
	sh $(TAPIRTRAIL_DIR)/tests/touch_test.sh build/host/tapirtrail_headless build
	sh $(TAPIRTRAIL_DIR)/tests/ui_test.sh build/host/tapirtrail_headless build/tapirtrail-ui
	sh $(TAPIRTRAIL_DIR)/tests/state_test.sh build/host/tapirtrail_test_states build/states
	$(PYTHON) tools/state_audit.py --game tapirtrail build/host/tapirtrail_test_states $(TAPIRTRAIL_OBJ_HOST)
	set -e; for w in $(WIDTHS); do echo "== widescreen: $$w x 240"; \
	    a=$$(case $$w in 427) echo 16:9;; 520) echo Wide;; esac); \
	    [ -z "$$a" ] || ./build/host/test_libretro build/host/tapirtrail_libretro.so 600 $$a $$w; \
	    RS_WIDTH=$$w sh $(TAPIRTRAIL_DIR)/tests/smoke_test.sh build/host/tapirtrail_headless build/w$$w quick; \
	    RS_WIDTH=$$w sh $(TAPIRTRAIL_DIR)/tests/ui_test.sh build/host/tapirtrail_headless build/tapirtrail-ui-$$w; \
	    RS_WIDTH=$$w sh $(TAPIRTRAIL_DIR)/tests/state_test.sh build/host/tapirtrail_test_states build/states-$$w quick; \
	    for o in 320 $(WIDTHS); do [ $$o = $$w ] || ./build/host/tapirtrail_test_states --width $$o --opt bot=1 --opt ready=1 \
	        --input build/states-$$w/tapirtrail-run.input --resume build/states-$$w/tapirtrail-run --any-width | grep -q "all passed" \
	        || { echo "FAIL a state saved at $$w does not load at $$o"; exit 1; }; done; \
	    echo "  ok   a state saved at $$w loads at the other widths"; \
	done
	sh $(TAPIRTRAIL_DIR)/tests/tall_test.sh build/host/tapirtrail_headless build
	sh $(TAPIRTRAIL_DIR)/tests/bench_test.sh build/host/tapirtrail_headless

tapirtrail-screenshots:
	+$(TAPIRTRAIL_MAKE) build/host/tapirtrail_headless
	sh $(TAPIRTRAIL_DIR)/tests/ui_test.sh build/host/tapirtrail_headless $(TAPIRTRAIL_DIR)/docs/screenshots 2 all

tapirtrail-art:
	$(PYTHON) $(TAPIRTRAIL_DIR)/tools/make_art.py
