# Stork Softly (games/storkexpress): its make targets, included by the root Makefile.
#
#   make storkexpress                host builds: storkexpress (SDL2), storkexpress_headless, storkexpress_libretro.so
#   make storkexpress-check          all its tests (the rules and the balance alone, libretro loader, smoke + bot + determinism,
#                            touch, UI screens, save states and their audit), at 320 and at each widescreen width of WIDTHS (427 520), and save states across widths
#   make storkexpress-dist           dist/windows/StorkSoftly.exe, dist/libretro/storkexpress_libretro.so (+ .armhf.so)
#   make storkexpress-windows        only the Windows exe
#   make storkexpress-armhf          the libretro core for the RetroStone2 (Cortex-A7)
#   make storkexpress-screenshots    games/storkexpress/docs/screenshots/
#   make storkexpress-art            redraw the code-drawn art (tools/make_art.py; commit art/)
#
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/storkexpress/LICENSE; the rules below follow the root Makefile.

STORKEXPRESS_MAKE = $(MAKE) --no-print-directory GAME=storkexpress GAME_NAME=StorkSoftly
STORKEXPRESS_DIR  = games/storkexpress
# the house style kit (games/common/src, docs/art-direction.md) is compiled in
HOUSE_UI_storkexpress = 1
# widescreen (docs/spec.md "Widescreen"; rs_game.max_width): the checks run at 320 and again at each width of WIDTHS
WIDESCREEN_storkexpress = 1

.PHONY: storkexpress storkexpress-check storkexpress-windows storkexpress-armhf storkexpress-dist storkexpress-screenshots storkexpress-art

storkexpress:
	+$(STORKEXPRESS_MAKE) host
storkexpress-windows:
	+$(STORKEXPRESS_MAKE) windows
storkexpress-armhf:
	+$(STORKEXPRESS_MAKE) armhf
storkexpress-dist:
	+$(STORKEXPRESS_MAKE) dist

STORKEXPRESS_OBJ_HOST = $(patsubst %.c,build/host/%.o,$(wildcard $(STORKEXPRESS_DIR)/src/*.c) $(HOUSE_SRC))

# the rules' test links play.c and bot.c alone
STORKEXPRESS_RULES_SRC = $(STORKEXPRESS_DIR)/src/play.c $(STORKEXPRESS_DIR)/src/bot.c $(STORKEXPRESS_DIR)/tests/test_rules.c
build/host/storkexpress_rules: $(STORKEXPRESS_RULES_SRC) $(STORKEXPRESS_DIR)/src/game.h
	@mkdir -p $(dir $@)
	$(HOST_CC) $(CSTD) $(OPT) $(WARN) -Isdk/include -I$(STORKEXPRESS_DIR)/src $(STORKEXPRESS_RULES_SRC) -o $@

storkexpress-check:
	+$(STORKEXPRESS_MAKE) host build/host/test_libretro build/host/storkexpress_test_states build/host/storkexpress_rules
	./build/host/storkexpress_rules
	./build/host/test_libretro build/host/storkexpress_libretro.so 600
	sh $(STORKEXPRESS_DIR)/tests/smoke_test.sh build/host/storkexpress_headless build
	sh $(STORKEXPRESS_DIR)/tests/touch_test.sh build/host/storkexpress_headless build "$(WIDTHS)"
	sh $(STORKEXPRESS_DIR)/tests/ui_test.sh build/host/storkexpress_headless build/storkexpress-ui
	sh $(STORKEXPRESS_DIR)/tests/state_test.sh build/host/storkexpress_test_states build/states
	$(PYTHON) tools/state_audit.py --game storkexpress build/host/storkexpress_test_states $(STORKEXPRESS_OBJ_HOST)
	set -e; for w in $(WIDTHS); do echo "== widescreen: $$w x 240"; \
	    a=$$(case $$w in 427) echo 16:9;; 520) echo Wide;; esac); \
	    [ -z "$$a" ] || ./build/host/test_libretro build/host/storkexpress_libretro.so 600 $$a $$w; \
	    RS_WIDTH=$$w sh $(STORKEXPRESS_DIR)/tests/smoke_test.sh build/host/storkexpress_headless build/w$$w; \
	    RS_WIDTH=$$w sh $(STORKEXPRESS_DIR)/tests/ui_test.sh build/host/storkexpress_headless build/storkexpress-ui-$$w; \
	    RS_WIDTH=$$w sh $(STORKEXPRESS_DIR)/tests/state_test.sh build/host/storkexpress_test_states build/states-$$w; \
	    for o in 320 $(WIDTHS); do [ $$o = $$w ] || ./build/host/storkexpress_test_states --width $$o --opt bot=1 --opt ready=1 \
	        --input build/states-$$w/storkexpress-run.input --resume build/states-$$w/storkexpress-run --any-width | grep -q "all passed" \
	        || { echo "FAIL a state saved at $$w does not load at $$o"; exit 1; }; done; \
	    echo "  ok   a state saved at $$w loads at the other widths"; \
	done

storkexpress-screenshots:
	+$(STORKEXPRESS_MAKE) build/host/storkexpress_headless
	sh $(STORKEXPRESS_DIR)/tests/ui_test.sh build/host/storkexpress_headless $(STORKEXPRESS_DIR)/docs/screenshots 2

storkexpress-art:
	$(PYTHON) $(STORKEXPRESS_DIR)/tools/make_art.py
