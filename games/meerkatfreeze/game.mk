# Meerkat Freeze (games/meerkatfreeze): its make targets, included by the root Makefile.
#
#   make meerkatfreeze                host builds: meerkatfreeze (SDL2), meerkatfreeze_headless, meerkatfreeze_libretro.so
#   make meerkatfreeze-check          all its tests (the rules and the balance alone, libretro loader, smoke + bot + determinism,
#                                   touch, UI screens, save states and their audit), at 320 and at each widescreen width of WIDTHS (427 520), and save states across widths
#   make meerkatfreeze-dist           dist/windows/MeerkatFreeze.exe, dist/libretro/meerkatfreeze_libretro.so (+ .armhf.so)
#   make meerkatfreeze-windows        only the Windows exe
#   make meerkatfreeze-armhf          the libretro core for the RetroStone2 (Cortex-A7)
#   make meerkatfreeze-screenshots    games/meerkatfreeze/docs/screenshots/
#   make meerkatfreeze-art            redraw the code-drawn art (tools/make_art.py; commit art/)
#
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/meerkatfreeze/LICENSE; the rules below follow the root Makefile.

MEERKATFREEZE_MAKE = $(MAKE) --no-print-directory GAME=meerkatfreeze GAME_NAME=MeerkatFreeze
MEERKATFREEZE_DIR  = games/meerkatfreeze
# the house style kit (games/common/src, docs/art-direction.md) is compiled in
HOUSE_UI_meerkatfreeze = 1
# widescreen (docs/spec.md "Widescreen"; rs_game.max_width): the checks run at 320 and again at each width of WIDTHS
WIDESCREEN_meerkatfreeze = 1

.PHONY: meerkatfreeze meerkatfreeze-check meerkatfreeze-windows meerkatfreeze-armhf meerkatfreeze-dist meerkatfreeze-screenshots meerkatfreeze-art

meerkatfreeze:
	+$(MEERKATFREEZE_MAKE) host
meerkatfreeze-windows:
	+$(MEERKATFREEZE_MAKE) windows
meerkatfreeze-armhf:
	+$(MEERKATFREEZE_MAKE) armhf
meerkatfreeze-dist:
	+$(MEERKATFREEZE_MAKE) dist

MEERKATFREEZE_OBJ_HOST = $(patsubst %.c,build/host/%.o,$(wildcard $(MEERKATFREEZE_DIR)/src/*.c) $(HOUSE_SRC))

# the rules' test links play.c and bot.c alone
MEERKATFREEZE_RULES_SRC = $(MEERKATFREEZE_DIR)/src/play.c $(MEERKATFREEZE_DIR)/src/bot.c $(MEERKATFREEZE_DIR)/tests/test_rules.c
build/host/meerkatfreeze_rules: $(MEERKATFREEZE_RULES_SRC) $(MEERKATFREEZE_DIR)/src/game.h
	@mkdir -p $(dir $@)
	$(HOST_CC) $(CSTD) $(OPT) $(WARN) -Isdk/include -I$(MEERKATFREEZE_DIR)/src $(MEERKATFREEZE_RULES_SRC) -o $@

meerkatfreeze-check:
	+$(MEERKATFREEZE_MAKE) host build/host/test_libretro build/host/meerkatfreeze_test_states build/host/meerkatfreeze_rules
	./build/host/meerkatfreeze_rules
	./build/host/test_libretro build/host/meerkatfreeze_libretro.so 600
	sh $(MEERKATFREEZE_DIR)/tests/smoke_test.sh build/host/meerkatfreeze_headless build
	sh $(MEERKATFREEZE_DIR)/tests/touch_test.sh build/host/meerkatfreeze_headless build "$(WIDTHS)"
	sh $(MEERKATFREEZE_DIR)/tests/ui_test.sh build/host/meerkatfreeze_headless build/meerkatfreeze-ui
	sh $(MEERKATFREEZE_DIR)/tests/state_test.sh build/host/meerkatfreeze_test_states build/states
	$(PYTHON) tools/state_audit.py --game meerkatfreeze build/host/meerkatfreeze_test_states $(MEERKATFREEZE_OBJ_HOST)
	set -e; for w in $(WIDTHS); do echo "== widescreen: $$w x 240"; \
	    a=$$(case $$w in 427) echo 16:9;; 520) echo Wide;; esac); \
	    [ -z "$$a" ] || ./build/host/test_libretro build/host/meerkatfreeze_libretro.so 600 $$a $$w; \
	    RS_WIDTH=$$w sh $(MEERKATFREEZE_DIR)/tests/smoke_test.sh build/host/meerkatfreeze_headless build/w$$w; \
	    RS_WIDTH=$$w sh $(MEERKATFREEZE_DIR)/tests/ui_test.sh build/host/meerkatfreeze_headless build/meerkatfreeze-ui-$$w; \
	    RS_WIDTH=$$w sh $(MEERKATFREEZE_DIR)/tests/state_test.sh build/host/meerkatfreeze_test_states build/states-$$w; \
	    for o in 320 $(WIDTHS); do [ $$o = $$w ] || ./build/host/meerkatfreeze_test_states --width $$o --opt bot=1 --opt ready=1 \
	        --input build/states-$$w/meerkatfreeze-run.input --resume build/states-$$w/meerkatfreeze-run --any-width | grep -q "all passed" \
	        || { echo "FAIL a state saved at $$w does not load at $$o"; exit 1; }; done; \
	    echo "  ok   a state saved at $$w loads at the other widths"; \
	done

meerkatfreeze-screenshots:
	+$(MEERKATFREEZE_MAKE) build/host/meerkatfreeze_headless
	sh $(MEERKATFREEZE_DIR)/tests/ui_test.sh build/host/meerkatfreeze_headless $(MEERKATFREEZE_DIR)/docs/screenshots 2

meerkatfreeze-art:
	$(PYTHON) $(MEERKATFREEZE_DIR)/tools/make_art.py
