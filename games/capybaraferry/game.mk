# Capybara Ferry (games/capybaraferry): its make targets, included by the root Makefile.
#
#   make capybaraferry                host builds: capybaraferry (SDL2), capybaraferry_headless, capybaraferry_libretro.so
#   make capybaraferry-check          all its tests (the rules and the balance alone, libretro loader, smoke + bot + determinism,
#                            touch, UI screens, save states and their audit), at 320 and at each widescreen width of WIDTHS (427 520), and save states across widths
#   make capybaraferry-dist           dist/windows/CapybaraFerry.exe, dist/libretro/capybaraferry_libretro.so (+ .armhf.so)
#   make capybaraferry-windows        only the Windows exe
#   make capybaraferry-armhf          the libretro core for the RetroStone2 (Cortex-A7)
#   make capybaraferry-screenshots    games/capybaraferry/docs/screenshots/
#   make capybaraferry-art            redraw the code-drawn art (tools/make_art.py; commit art/)
#
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/capybaraferry/LICENSE; the rules below follow the root Makefile.

CAPYBARAFERRY_MAKE = $(MAKE) --no-print-directory GAME=capybaraferry GAME_NAME=CapybaraFerry
CAPYBARAFERRY_DIR  = games/capybaraferry
# the house style kit (games/common/src, docs/art-direction.md) is compiled in
HOUSE_UI_capybaraferry = 1
# widescreen (docs/spec.md "Widescreen"; rs_game.max_width): the checks run at 320 and again at each width of WIDTHS
WIDESCREEN_capybaraferry = 1

.PHONY: capybaraferry capybaraferry-check capybaraferry-windows capybaraferry-armhf capybaraferry-dist capybaraferry-screenshots capybaraferry-art

capybaraferry:
	+$(CAPYBARAFERRY_MAKE) host
capybaraferry-windows:
	+$(CAPYBARAFERRY_MAKE) windows
capybaraferry-armhf:
	+$(CAPYBARAFERRY_MAKE) armhf
capybaraferry-dist:
	+$(CAPYBARAFERRY_MAKE) dist

CAPYBARAFERRY_OBJ_HOST = $(patsubst %.c,build/host/%.o,$(wildcard $(CAPYBARAFERRY_DIR)/src/*.c) $(HOUSE_SRC))

# the rules' test links play.c and bot.c alone
CAPYBARAFERRY_RULES_SRC = $(CAPYBARAFERRY_DIR)/src/play.c $(CAPYBARAFERRY_DIR)/src/bot.c $(CAPYBARAFERRY_DIR)/tests/test_rules.c
build/host/capybaraferry_rules: $(CAPYBARAFERRY_RULES_SRC) $(CAPYBARAFERRY_DIR)/src/game.h
	@mkdir -p $(dir $@)
	$(HOST_CC) $(CSTD) $(OPT) $(WARN) -Isdk/include -I$(CAPYBARAFERRY_DIR)/src $(CAPYBARAFERRY_RULES_SRC) -o $@

capybaraferry-check:
	+$(CAPYBARAFERRY_MAKE) host build/host/test_libretro build/host/capybaraferry_test_states build/host/capybaraferry_rules
	./build/host/capybaraferry_rules
	./build/host/test_libretro build/host/capybaraferry_libretro.so 600
	sh $(CAPYBARAFERRY_DIR)/tests/smoke_test.sh build/host/capybaraferry_headless build
	sh $(CAPYBARAFERRY_DIR)/tests/touch_test.sh build/host/capybaraferry_headless build "$(WIDTHS)"
	sh $(CAPYBARAFERRY_DIR)/tests/ui_test.sh build/host/capybaraferry_headless build/capybaraferry-ui
	sh $(CAPYBARAFERRY_DIR)/tests/state_test.sh build/host/capybaraferry_test_states build/states
	$(PYTHON) tools/state_audit.py --game capybaraferry build/host/capybaraferry_test_states $(CAPYBARAFERRY_OBJ_HOST)
	set -e; for w in $(WIDTHS); do echo "== widescreen: $$w x 240"; \
	    a=$$(case $$w in 427) echo 16:9;; 520) echo Wide;; esac); \
	    [ -z "$$a" ] || ./build/host/test_libretro build/host/capybaraferry_libretro.so 600 $$a $$w; \
	    RS_WIDTH=$$w sh $(CAPYBARAFERRY_DIR)/tests/smoke_test.sh build/host/capybaraferry_headless build/w$$w; \
	    RS_WIDTH=$$w sh $(CAPYBARAFERRY_DIR)/tests/ui_test.sh build/host/capybaraferry_headless build/capybaraferry-ui-$$w; \
	    RS_WIDTH=$$w sh $(CAPYBARAFERRY_DIR)/tests/state_test.sh build/host/capybaraferry_test_states build/states-$$w; \
	    for o in 320 $(WIDTHS); do [ $$o = $$w ] || ./build/host/capybaraferry_test_states --width $$o --opt bot=1 --opt ready=1 \
	        --input build/states-$$w/capybaraferry-run.input --resume build/states-$$w/capybaraferry-run --any-width | grep -q "all passed" \
	        || { echo "FAIL a state saved at $$w does not load at $$o"; exit 1; }; done; \
	    echo "  ok   a state saved at $$w loads at the other widths"; \
	done

capybaraferry-screenshots:
	+$(CAPYBARAFERRY_MAKE) build/host/capybaraferry_headless
	sh $(CAPYBARAFERRY_DIR)/tests/ui_test.sh build/host/capybaraferry_headless $(CAPYBARAFERRY_DIR)/docs/screenshots 2

capybaraferry-art:
	$(PYTHON) $(CAPYBARAFERRY_DIR)/tools/make_art.py
