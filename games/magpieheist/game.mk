# Magpie Heist (games/magpieheist): its make targets, included by the root Makefile.
#
#   make magpieheist                host builds: magpieheist (SDL2), magpieheist_headless, magpieheist_libretro.so
#   make magpieheist-check          all its tests (every room solved, libretro loader, smoke + bot + determinism, touch, UI screens, save states, audit),
#                            at 320 and at each widescreen width of WIDTHS (427 520), and save states across widths
#   make magpieheist-dist           dist/windows/MagpieHeist.exe, dist/libretro/magpieheist_libretro.so (+ .armhf.so)
#   make magpieheist-windows        only the Windows exe
#   make magpieheist-armhf          the libretro core for the RetroStone2 (Cortex-A7)
#   make magpieheist-screenshots    games/magpieheist/docs/screenshots/
#   make magpieheist-art            redraw the code-drawn art (tools/make_art.py; commit art/)
#
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/magpieheist/LICENSE; the rules below follow the root Makefile.

MAGPIEHEIST_MAKE = $(MAKE) --no-print-directory GAME=magpieheist GAME_NAME=MagpieHeist
MAGPIEHEIST_DIR  = games/magpieheist
# the house style kit (games/common/src, docs/art-direction.md) is compiled in
HOUSE_UI_magpieheist = 1
# widescreen (docs/spec.md "Widescreen"; rs_game.max_width): the checks run at 320 and again at each width of WIDTHS
WIDESCREEN_magpieheist = 1

.PHONY: magpieheist magpieheist-check magpieheist-windows magpieheist-armhf magpieheist-dist magpieheist-screenshots magpieheist-art

magpieheist:
	+$(MAGPIEHEIST_MAKE) host
magpieheist-windows:
	+$(MAGPIEHEIST_MAKE) windows
magpieheist-armhf:
	+$(MAGPIEHEIST_MAKE) armhf
magpieheist-dist:
	+$(MAGPIEHEIST_MAKE) dist

MAGPIEHEIST_OBJ_HOST = $(patsubst %.c,build/host/%.o,$(wildcard $(MAGPIEHEIST_DIR)/src/*.c) $(HOUSE_SRC))

# the rules' test links the rules, the light, the rooms and the bot alone; it solves every room (tests/solve.h)
MAGPIEHEIST_RULES_SRC = $(MAGPIEHEIST_DIR)/src/play.c $(MAGPIEHEIST_DIR)/src/light.c $(MAGPIEHEIST_DIR)/src/rooms.c $(MAGPIEHEIST_DIR)/src/bot.c $(MAGPIEHEIST_DIR)/tests/test_rooms.c
build/host/magpieheist_rules: $(MAGPIEHEIST_RULES_SRC) $(MAGPIEHEIST_DIR)/src/game.h $(MAGPIEHEIST_DIR)/tests/solve.h
	@mkdir -p $(dir $@)
	$(HOST_CC) $(CSTD) $(OPT) $(WARN) -Isdk/include -Igames/common/src -I$(MAGPIEHEIST_DIR)/src $(MAGPIEHEIST_RULES_SRC) -o $@

magpieheist-check:
	+$(MAGPIEHEIST_MAKE) host build/host/test_libretro build/host/magpieheist_test_states build/host/magpieheist_rules
	./build/host/magpieheist_rules
	./build/host/test_libretro build/host/magpieheist_libretro.so 600
	sh $(MAGPIEHEIST_DIR)/tests/smoke_test.sh build/host/magpieheist_headless build
	sh $(MAGPIEHEIST_DIR)/tests/touch_test.sh build/host/magpieheist_headless build "$(WIDTHS)"
	sh $(MAGPIEHEIST_DIR)/tests/ui_test.sh build/host/magpieheist_headless build/magpieheist-ui
	sh $(MAGPIEHEIST_DIR)/tests/state_test.sh build/host/magpieheist_test_states build/states
	$(PYTHON) tools/state_audit.py --game magpieheist build/host/magpieheist_test_states $(MAGPIEHEIST_OBJ_HOST)
	set -e; for w in $(WIDTHS); do echo "== widescreen: $$w x 240"; \
	    a=$$(case $$w in 427) echo 16:9;; 520) echo Wide;; esac); \
	    [ -z "$$a" ] || ./build/host/test_libretro build/host/magpieheist_libretro.so 600 $$a $$w; \
	    RS_WIDTH=$$w sh $(MAGPIEHEIST_DIR)/tests/smoke_test.sh build/host/magpieheist_headless build/w$$w; \
	    RS_WIDTH=$$w sh $(MAGPIEHEIST_DIR)/tests/ui_test.sh build/host/magpieheist_headless build/magpieheist-ui-$$w; \
	    RS_WIDTH=$$w sh $(MAGPIEHEIST_DIR)/tests/state_test.sh build/host/magpieheist_test_states build/states-$$w; \
	    for o in 320 $(WIDTHS); do [ $$o = $$w ] || ./build/host/magpieheist_test_states --width $$o --opt bot=1 --opt ready=1 \
	        --input build/states-$$w/magpieheist-run.input --resume build/states-$$w/magpieheist-run --any-width | grep -q "all passed" \
	        || { echo "FAIL a state saved at $$w does not load at $$o"; exit 1; }; done; \
	    echo "  ok   a state saved at $$w loads at the other widths"; \
	done

magpieheist-screenshots:
	+$(MAGPIEHEIST_MAKE) build/host/magpieheist_headless
	sh $(MAGPIEHEIST_DIR)/tests/ui_test.sh build/host/magpieheist_headless $(MAGPIEHEIST_DIR)/docs/screenshots 2

magpieheist-art:
	$(PYTHON) $(MAGPIEHEIST_DIR)/tools/make_art.py
