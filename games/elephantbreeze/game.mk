# Elephant Breeze (games/elephantbreeze): its make targets, included by the root Makefile.
#
#   make elephantbreeze                host builds: elephantbreeze (SDL2), elephantbreeze_headless, elephantbreeze_libretro.so
#   make elephantbreeze-check          all its tests (the rules and the balance alone, libretro loader, smoke + bot + determinism,
#                            touch, UI screens, save states and their audit), at 320, 427 and 520
#   make elephantbreeze-dist           dist/windows/ElephantBreeze.exe, dist/libretro/elephantbreeze_libretro.so (+ .armhf.so)
#   make elephantbreeze-windows        only the Windows exe
#   make elephantbreeze-armhf          the libretro core for the RetroStone2 (Cortex-A7)
#   make elephantbreeze-screenshots    games/elephantbreeze/docs/screenshots/
#   make elephantbreeze-art            redraw the code-drawn art (tools/make_art.py; commit art/)
#
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/elephantbreeze/LICENSE; the rules below follow the root Makefile.

ELEPHANTBREEZE_MAKE = $(MAKE) --no-print-directory GAME=elephantbreeze GAME_NAME=ElephantBreeze
ELEPHANTBREEZE_DIR  = games/elephantbreeze
# the house style kit (games/common/src, docs/art-direction.md) is compiled in
HOUSE_UI_elephantbreeze = 1
# widescreen (docs/spec.md "Widescreen"; rs_game.max_width): the checks run at 320 and again at each width of WIDTHS
WIDESCREEN_elephantbreeze = 1

.PHONY: elephantbreeze elephantbreeze-check elephantbreeze-windows elephantbreeze-armhf elephantbreeze-dist elephantbreeze-screenshots elephantbreeze-art

elephantbreeze:
	+$(ELEPHANTBREEZE_MAKE) host
elephantbreeze-windows:
	+$(ELEPHANTBREEZE_MAKE) windows
elephantbreeze-armhf:
	+$(ELEPHANTBREEZE_MAKE) armhf
elephantbreeze-dist:
	+$(ELEPHANTBREEZE_MAKE) dist

ELEPHANTBREEZE_OBJ_HOST = $(patsubst %.c,build/host/%.o,$(wildcard $(ELEPHANTBREEZE_DIR)/src/*.c) $(HOUSE_SRC))

# the rules' test links play.c, gardens.c and bot.c alone
ELEPHANTBREEZE_RULES_SRC = $(addprefix $(ELEPHANTBREEZE_DIR)/,src/play.c src/gardens.c src/bot.c tests/test_rules.c)
build/host/elephantbreeze_rules: $(ELEPHANTBREEZE_RULES_SRC) $(ELEPHANTBREEZE_DIR)/src/game.h
	@mkdir -p $(dir $@)
	$(HOST_CC) $(CSTD) $(OPT) $(WARN) -Isdk/include -I$(ELEPHANTBREEZE_DIR)/src $(ELEPHANTBREEZE_RULES_SRC) -o $@

elephantbreeze-check:
	+$(ELEPHANTBREEZE_MAKE) host build/host/test_libretro build/host/elephantbreeze_test_states build/host/elephantbreeze_rules
	./build/host/elephantbreeze_rules
	./build/host/test_libretro build/host/elephantbreeze_libretro.so 600
	sh $(ELEPHANTBREEZE_DIR)/tests/smoke_test.sh build/host/elephantbreeze_headless build
	sh $(ELEPHANTBREEZE_DIR)/tests/touch_test.sh build/host/elephantbreeze_headless build "$(WIDTHS)"
	sh $(ELEPHANTBREEZE_DIR)/tests/ui_test.sh build/host/elephantbreeze_headless build/elephantbreeze-ui
	sh $(ELEPHANTBREEZE_DIR)/tests/state_test.sh build/host/elephantbreeze_test_states build/states
	$(PYTHON) tools/state_audit.py --game elephantbreeze build/host/elephantbreeze_test_states $(ELEPHANTBREEZE_OBJ_HOST)
	set -e; for w in $(WIDTHS); do echo "== widescreen: $$w x 240"; \
	    a=$$(case $$w in 427) echo 16:9;; 520) echo Wide;; esac); \
	    [ -z "$$a" ] || ./build/host/test_libretro build/host/elephantbreeze_libretro.so 600 $$a $$w; \
	    RS_WIDTH=$$w sh $(ELEPHANTBREEZE_DIR)/tests/smoke_test.sh build/host/elephantbreeze_headless build/w$$w; \
	    RS_WIDTH=$$w sh $(ELEPHANTBREEZE_DIR)/tests/ui_test.sh build/host/elephantbreeze_headless build/elephantbreeze-ui-$$w; \
	    RS_WIDTH=$$w sh $(ELEPHANTBREEZE_DIR)/tests/state_test.sh build/host/elephantbreeze_test_states build/states-$$w; \
	    for o in 320 $(WIDTHS); do [ $$o = $$w ] || ./build/host/elephantbreeze_test_states --width $$o --opt bot=1 --opt ready=1 \
	        --input build/states-$$w/elephantbreeze-run.input --resume build/states-$$w/elephantbreeze-run --any-width | grep -q "all passed" \
	        || { echo "FAIL a state saved at $$w does not load at $$o"; exit 1; }; done; \
	    echo "  ok   a state saved at $$w loads at the other widths"; \
	done

elephantbreeze-screenshots:
	+$(ELEPHANTBREEZE_MAKE) build/host/elephantbreeze_headless
	sh $(ELEPHANTBREEZE_DIR)/tests/ui_test.sh build/host/elephantbreeze_headless $(ELEPHANTBREEZE_DIR)/docs/screenshots 2

elephantbreeze-art:
	$(PYTHON) $(ELEPHANTBREEZE_DIR)/tools/make_art.py
