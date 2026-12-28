# Moonlit Squeak (games/moonlitsqueak): its make targets, included by the root Makefile.
#
#   make moonlitsqueak                host builds: moonlitsqueak (SDL2), moonlitsqueak_headless, moonlitsqueak_libretro.so
#   make moonlitsqueak-check          all its tests (rules and balance, libretro loader, smoke + bot + determinism, touch, UI screens, save states, audit),
#                            at 320 and at each widescreen width of WIDTHS (427 520), and save states across widths
#   make moonlitsqueak-dist           dist/windows/MoonlitSqueak.exe, dist/libretro/moonlitsqueak_libretro.so (+ .armhf.so)
#   make moonlitsqueak-windows        only the Windows exe
#   make moonlitsqueak-armhf          the libretro core for the RetroStone2 (Cortex-A7)
#   make moonlitsqueak-screenshots    games/moonlitsqueak/docs/screenshots/
#   make moonlitsqueak-art            redraw the code-drawn art (tools/make_art.py; commit art/)
#
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/moonlitsqueak/LICENSE; the rules below follow the root Makefile.

MOONLITSQUEAK_MAKE = $(MAKE) --no-print-directory GAME=moonlitsqueak GAME_NAME=MoonlitSqueak
MOONLITSQUEAK_DIR  = games/moonlitsqueak
# the house style kit (games/common/src, docs/art-direction.md) is compiled in
HOUSE_UI_moonlitsqueak = 1
# widescreen (docs/spec.md "Widescreen"; rs_game.max_width): the checks run at 320 and again at each width of WIDTHS
WIDESCREEN_moonlitsqueak = 1

.PHONY: moonlitsqueak moonlitsqueak-check moonlitsqueak-windows moonlitsqueak-armhf moonlitsqueak-dist moonlitsqueak-screenshots moonlitsqueak-art

moonlitsqueak:
	+$(MOONLITSQUEAK_MAKE) host
moonlitsqueak-windows:
	+$(MOONLITSQUEAK_MAKE) windows
moonlitsqueak-armhf:
	+$(MOONLITSQUEAK_MAKE) armhf
moonlitsqueak-dist:
	+$(MOONLITSQUEAK_MAKE) dist

MOONLITSQUEAK_OBJ_HOST = $(patsubst %.c,build/host/%.o,$(wildcard $(MOONLITSQUEAK_DIR)/src/*.c) $(HOUSE_SRC))

# the rules' test links the rules, the cave and the bots alone
MOONLITSQUEAK_RULES_SRC = $(MOONLITSQUEAK_DIR)/src/play.c $(MOONLITSQUEAK_DIR)/src/cave.c $(MOONLITSQUEAK_DIR)/src/bot.c $(MOONLITSQUEAK_DIR)/tests/test_rules.c
build/host/moonlitsqueak_rules: $(MOONLITSQUEAK_RULES_SRC) $(MOONLITSQUEAK_DIR)/src/game.h
	@mkdir -p $(dir $@)
	$(HOST_CC) $(CSTD) $(OPT) $(WARN) -Isdk/include -I$(MOONLITSQUEAK_DIR)/src $(MOONLITSQUEAK_RULES_SRC) -o $@

moonlitsqueak-check:
	+$(MOONLITSQUEAK_MAKE) host build/host/test_libretro build/host/moonlitsqueak_test_states build/host/moonlitsqueak_rules
	./build/host/moonlitsqueak_rules
	./build/host/test_libretro build/host/moonlitsqueak_libretro.so 600
	sh $(MOONLITSQUEAK_DIR)/tests/smoke_test.sh build/host/moonlitsqueak_headless build
	sh $(MOONLITSQUEAK_DIR)/tests/touch_test.sh build/host/moonlitsqueak_headless build "$(WIDTHS)"
	sh $(MOONLITSQUEAK_DIR)/tests/ui_test.sh build/host/moonlitsqueak_headless build/moonlitsqueak-ui
	sh $(MOONLITSQUEAK_DIR)/tests/state_test.sh build/host/moonlitsqueak_test_states build/states
	$(PYTHON) tools/state_audit.py --game moonlitsqueak build/host/moonlitsqueak_test_states $(MOONLITSQUEAK_OBJ_HOST)
	set -e; for w in $(WIDTHS); do echo "== widescreen: $$w x 240"; \
	    a=$$(case $$w in 427) echo 16:9;; 520) echo Wide;; esac); \
	    [ -z "$$a" ] || ./build/host/test_libretro build/host/moonlitsqueak_libretro.so 600 $$a $$w; \
	    RS_WIDTH=$$w sh $(MOONLITSQUEAK_DIR)/tests/smoke_test.sh build/host/moonlitsqueak_headless build/w$$w; \
	    RS_WIDTH=$$w sh $(MOONLITSQUEAK_DIR)/tests/ui_test.sh build/host/moonlitsqueak_headless build/moonlitsqueak-ui-$$w; \
	    RS_WIDTH=$$w sh $(MOONLITSQUEAK_DIR)/tests/state_test.sh build/host/moonlitsqueak_test_states build/states-$$w; \
	    for o in 320 $(WIDTHS); do [ $$o = $$w ] || ./build/host/moonlitsqueak_test_states --width $$o --opt bot=1 --opt ready=1 \
	        --input build/states-$$w/moonlitsqueak-run.input --resume build/states-$$w/moonlitsqueak-run --any-width | grep -q "all passed" \
	        || { echo "FAIL a state saved at $$w does not load at $$o"; exit 1; }; done; \
	    echo "  ok   a state saved at $$w loads at the other widths"; \
	done

moonlitsqueak-screenshots:
	+$(MOONLITSQUEAK_MAKE) build/host/moonlitsqueak_headless
	sh $(MOONLITSQUEAK_DIR)/tests/ui_test.sh build/host/moonlitsqueak_headless $(MOONLITSQUEAK_DIR)/docs/screenshots 2

moonlitsqueak-art:
	$(PYTHON) $(MOONLITSQUEAK_DIR)/tools/make_art.py
