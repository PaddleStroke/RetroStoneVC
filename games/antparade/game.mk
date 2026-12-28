# Crumb Parade (games/antparade): its make targets, included by the root Makefile.
#
#   make antparade                host builds: antparade (SDL2), antparade_headless, antparade_libretro.so
#   make antparade-check          all its tests (the rules, every garden fed, libretro loader, smoke + bot + determinism, touch, UI screens, save states, audit),
#                            at 320 and at each widescreen width of WIDTHS (427 520), and save states across widths
#   make antparade-dist           dist/windows/CrumbParade.exe, dist/libretro/antparade_libretro.so (+ .armhf.so)
#   make antparade-windows        only the Windows exe
#   make antparade-armhf          the libretro core for the RetroStone2 (Cortex-A7)
#   make antparade-screenshots    games/antparade/docs/screenshots/
#   make antparade-art            redraw the code-drawn art (tools/make_art.py; commit art/)
#
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/antparade/LICENSE; the rules below follow the root Makefile.

ANTPARADE_MAKE = $(MAKE) --no-print-directory GAME=antparade GAME_NAME=CrumbParade
ANTPARADE_DIR  = games/antparade
# the house style kit (games/common/src, docs/art-direction.md) is compiled in
HOUSE_UI_antparade = 1
# widescreen (docs/spec.md "Widescreen"; rs_game.max_width): the checks run at 320 and again at each width of WIDTHS
WIDESCREEN_antparade = 1

.PHONY: antparade antparade-check antparade-windows antparade-armhf antparade-dist antparade-screenshots antparade-art

antparade:
	+$(ANTPARADE_MAKE) host
antparade-windows:
	+$(ANTPARADE_MAKE) windows
antparade-armhf:
	+$(ANTPARADE_MAKE) armhf
antparade-dist:
	+$(ANTPARADE_MAKE) dist

ANTPARADE_OBJ_HOST = $(patsubst %.c,build/host/%.o,$(wildcard $(ANTPARADE_DIR)/src/*.c) $(HOUSE_SRC))

# the rules' test links the rules, the gardens and the bot alone; it feeds every garden without losing an ant
ANTPARADE_RULES_SRC = $(ANTPARADE_DIR)/src/play.c $(ANTPARADE_DIR)/src/gardens.c $(ANTPARADE_DIR)/src/bot.c $(ANTPARADE_DIR)/tests/test_rules.c
build/host/antparade_rules: $(ANTPARADE_RULES_SRC) $(ANTPARADE_DIR)/src/game.h
	@mkdir -p $(dir $@)
	$(HOST_CC) $(CSTD) $(OPT) $(WARN) -Isdk/include -I$(ANTPARADE_DIR)/src $(ANTPARADE_RULES_SRC) -o $@

antparade-check:
	+$(ANTPARADE_MAKE) host build/host/test_libretro build/host/antparade_test_states build/host/antparade_rules
	./build/host/antparade_rules
	./build/host/test_libretro build/host/antparade_libretro.so 600
	sh $(ANTPARADE_DIR)/tests/smoke_test.sh build/host/antparade_headless build
	sh $(ANTPARADE_DIR)/tests/touch_test.sh build/host/antparade_headless build "$(WIDTHS)"
	sh $(ANTPARADE_DIR)/tests/ui_test.sh build/host/antparade_headless build/antparade-ui
	sh $(ANTPARADE_DIR)/tests/state_test.sh build/host/antparade_test_states build/states
	$(PYTHON) tools/state_audit.py --game antparade build/host/antparade_test_states $(ANTPARADE_OBJ_HOST)
	set -e; for w in $(WIDTHS); do echo "== widescreen: $$w x 240"; \
	    a=$$(case $$w in 427) echo 16:9;; 520) echo Wide;; esac); \
	    [ -z "$$a" ] || ./build/host/test_libretro build/host/antparade_libretro.so 600 $$a $$w; \
	    RS_WIDTH=$$w sh $(ANTPARADE_DIR)/tests/smoke_test.sh build/host/antparade_headless build/w$$w; \
	    RS_WIDTH=$$w sh $(ANTPARADE_DIR)/tests/ui_test.sh build/host/antparade_headless build/antparade-ui-$$w; \
	    RS_WIDTH=$$w sh $(ANTPARADE_DIR)/tests/state_test.sh build/host/antparade_test_states build/states-$$w; \
	    for o in 320 $(WIDTHS); do [ $$o = $$w ] || ./build/host/antparade_test_states --width $$o --opt bot=1 --opt ready=1 \
	        --input build/states-$$w/antparade-run.input --resume build/states-$$w/antparade-run --any-width | grep -q "all passed" \
	        || { echo "FAIL a state saved at $$w does not load at $$o"; exit 1; }; done; \
	    echo "  ok   a state saved at $$w loads at the other widths"; \
	done

antparade-screenshots:
	+$(ANTPARADE_MAKE) build/host/antparade_headless
	sh $(ANTPARADE_DIR)/tests/ui_test.sh build/host/antparade_headless $(ANTPARADE_DIR)/docs/screenshots 2

antparade-art:
	$(PYTHON) $(ANTPARADE_DIR)/tools/make_art.py
