# Sheepdog Dash (games/sheepdogdash): its make targets, included by the root Makefile.
#
#   make sheepdogdash                host builds: sheepdogdash (SDL2), sheepdogdash_headless, sheepdogdash_libretro.so
#   make sheepdogdash-check          all its tests (the rules and the balance alone, libretro loader, smoke + bot + determinism,
#                            touch, UI screens, save states and their audit), at 320 and at each widescreen width of WIDTHS (427 520), and save states across widths
#   make sheepdogdash-dist           dist/windows/SheepdogDash.exe, dist/libretro/sheepdogdash_libretro.so (+ .armhf.so)
#   make sheepdogdash-windows        only the Windows exe
#   make sheepdogdash-armhf          the libretro core for the RetroStone2 (Cortex-A7)
#   make sheepdogdash-screenshots    games/sheepdogdash/docs/screenshots/
#   make sheepdogdash-art            redraw the code-drawn art (tools/make_art.py; commit art/)
#
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/sheepdogdash/LICENSE; the rules below follow the root Makefile.

SHEEPDOGDASH_MAKE = $(MAKE) --no-print-directory GAME=sheepdogdash GAME_NAME=SheepdogDash
SHEEPDOGDASH_DIR  = games/sheepdogdash
# the house style kit (games/common/src, docs/art-direction.md) is compiled in
HOUSE_UI_sheepdogdash = 1
# widescreen (docs/spec.md "Widescreen"; rs_game.max_width): the checks run at 320 and again at each width of WIDTHS
WIDESCREEN_sheepdogdash = 1

.PHONY: sheepdogdash sheepdogdash-check sheepdogdash-windows sheepdogdash-armhf sheepdogdash-dist sheepdogdash-screenshots sheepdogdash-art

sheepdogdash:
	+$(SHEEPDOGDASH_MAKE) host
sheepdogdash-windows:
	+$(SHEEPDOGDASH_MAKE) windows
sheepdogdash-armhf:
	+$(SHEEPDOGDASH_MAKE) armhf
sheepdogdash-dist:
	+$(SHEEPDOGDASH_MAKE) dist

SHEEPDOGDASH_OBJ_HOST = $(patsubst %.c,build/host/%.o,$(wildcard $(SHEEPDOGDASH_DIR)/src/*.c) $(HOUSE_SRC))

# the rules' test links play.c and bot.c alone
SHEEPDOGDASH_RULES_SRC = $(SHEEPDOGDASH_DIR)/src/play.c $(SHEEPDOGDASH_DIR)/src/bot.c $(SHEEPDOGDASH_DIR)/tests/test_rules.c
build/host/sheepdogdash_rules: $(SHEEPDOGDASH_RULES_SRC) $(SHEEPDOGDASH_DIR)/src/game.h
	@mkdir -p $(dir $@)
	$(HOST_CC) $(CSTD) $(OPT) $(WARN) -Isdk/include -I$(SHEEPDOGDASH_DIR)/src $(SHEEPDOGDASH_RULES_SRC) -o $@

sheepdogdash-check:
	+$(SHEEPDOGDASH_MAKE) host build/host/test_libretro build/host/sheepdogdash_test_states build/host/sheepdogdash_rules
	./build/host/sheepdogdash_rules
	./build/host/test_libretro build/host/sheepdogdash_libretro.so 600
	sh $(SHEEPDOGDASH_DIR)/tests/smoke_test.sh build/host/sheepdogdash_headless build
	sh $(SHEEPDOGDASH_DIR)/tests/touch_test.sh build/host/sheepdogdash_headless build "$(WIDTHS)"
	sh $(SHEEPDOGDASH_DIR)/tests/ui_test.sh build/host/sheepdogdash_headless build/sheepdogdash-ui
	sh $(SHEEPDOGDASH_DIR)/tests/state_test.sh build/host/sheepdogdash_test_states build/states
	$(PYTHON) tools/state_audit.py --game sheepdogdash build/host/sheepdogdash_test_states $(SHEEPDOGDASH_OBJ_HOST)
	set -e; for w in $(WIDTHS); do echo "== widescreen: $$w x 240"; \
	    a=$$(case $$w in 427) echo 16:9;; 520) echo Wide;; esac); \
	    [ -z "$$a" ] || ./build/host/test_libretro build/host/sheepdogdash_libretro.so 600 $$a $$w; \
	    RS_WIDTH=$$w sh $(SHEEPDOGDASH_DIR)/tests/smoke_test.sh build/host/sheepdogdash_headless build/w$$w; \
	    RS_WIDTH=$$w sh $(SHEEPDOGDASH_DIR)/tests/ui_test.sh build/host/sheepdogdash_headless build/sheepdogdash-ui-$$w; \
	    RS_WIDTH=$$w sh $(SHEEPDOGDASH_DIR)/tests/state_test.sh build/host/sheepdogdash_test_states build/states-$$w; \
	    for o in 320 $(WIDTHS); do [ $$o = $$w ] || ./build/host/sheepdogdash_test_states --width $$o --opt bot=1 --opt ready=1 \
	        --input build/states-$$w/sheepdogdash-run.input --resume build/states-$$w/sheepdogdash-run --any-width | grep -q "all passed" \
	        || { echo "FAIL a state saved at $$w does not load at $$o"; exit 1; }; done; \
	    echo "  ok   a state saved at $$w loads at the other widths"; \
	done

sheepdogdash-screenshots:
	+$(SHEEPDOGDASH_MAKE) build/host/sheepdogdash_headless
	sh $(SHEEPDOGDASH_DIR)/tests/ui_test.sh build/host/sheepdogdash_headless $(SHEEPDOGDASH_DIR)/docs/screenshots 2

sheepdogdash-art:
	$(PYTHON) $(SHEEPDOGDASH_DIR)/tools/make_art.py
