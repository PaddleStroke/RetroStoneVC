# Moose Curling (games/moosecurling): its make targets, included by the root Makefile.
#
#   make moosecurling                host builds: moosecurling (SDL2), moosecurling_headless, moosecurling_libretro.so
#   make moosecurling-check          all its tests (the rules and the balance alone, libretro loader, smoke + bot + determinism,
#                            touch, UI screens, save states and their audit), at 320 and at each widescreen width of WIDTHS (427 520), and save states across widths
#   make moosecurling-dist           dist/windows/MooseCurling.exe, dist/libretro/moosecurling_libretro.so (+ .armhf.so)
#   make moosecurling-windows        only the Windows exe
#   make moosecurling-armhf          the libretro core for the RetroStone2 (Cortex-A7)
#   make moosecurling-screenshots    games/moosecurling/docs/screenshots/
#   make moosecurling-art            redraw the code-drawn art (tools/make_art.py; commit art/)
#
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/moosecurling/LICENSE; the rules below follow the root Makefile.

MOOSECURLING_MAKE = $(MAKE) --no-print-directory GAME=moosecurling GAME_NAME=MooseCurling
MOOSECURLING_DIR  = games/moosecurling
# the house style kit (games/common/src, docs/art-direction.md) is compiled in
HOUSE_UI_moosecurling = 1
# widescreen (docs/spec.md "Widescreen"; rs_game.max_width): the checks run at 320 and again at each width of WIDTHS
WIDESCREEN_moosecurling = 1

.PHONY: moosecurling moosecurling-check moosecurling-windows moosecurling-armhf moosecurling-dist moosecurling-screenshots moosecurling-art

moosecurling:
	+$(MOOSECURLING_MAKE) host
moosecurling-windows:
	+$(MOOSECURLING_MAKE) windows
moosecurling-armhf:
	+$(MOOSECURLING_MAKE) armhf
moosecurling-dist:
	+$(MOOSECURLING_MAKE) dist

MOOSECURLING_OBJ_HOST = $(patsubst %.c,build/host/%.o,$(wildcard $(MOOSECURLING_DIR)/src/*.c) $(HOUSE_SRC))

# the rules' test links ice.c, play.c and bot.c alone
MOOSECURLING_RULES_SRC = $(MOOSECURLING_DIR)/src/ice.c $(MOOSECURLING_DIR)/src/play.c $(MOOSECURLING_DIR)/src/bot.c $(MOOSECURLING_DIR)/tests/test_rules.c
build/host/moosecurling_rules: $(MOOSECURLING_RULES_SRC) $(MOOSECURLING_DIR)/src/game.h
	@mkdir -p $(dir $@)
	$(HOST_CC) $(CSTD) $(OPT) $(WARN) -Isdk/include -Igames/common/src -I$(MOOSECURLING_DIR)/src $(MOOSECURLING_RULES_SRC) -o $@

moosecurling-check:
	+$(MOOSECURLING_MAKE) host build/host/test_libretro build/host/moosecurling_test_states build/host/moosecurling_rules
	./build/host/moosecurling_rules
	./build/host/test_libretro build/host/moosecurling_libretro.so 600
	sh $(MOOSECURLING_DIR)/tests/smoke_test.sh build/host/moosecurling_headless build
	sh $(MOOSECURLING_DIR)/tests/touch_test.sh build/host/moosecurling_headless build "$(WIDTHS)"
	sh $(MOOSECURLING_DIR)/tests/ui_test.sh build/host/moosecurling_headless build/moosecurling-ui
	sh $(MOOSECURLING_DIR)/tests/state_test.sh build/host/moosecurling_test_states build/states
	$(PYTHON) tools/state_audit.py --game moosecurling build/host/moosecurling_test_states $(MOOSECURLING_OBJ_HOST)
	set -e; for w in $(WIDTHS); do echo "== widescreen: $$w x 240"; \
	    a=$$(case $$w in 427) echo 16:9;; 520) echo Wide;; esac); \
	    [ -z "$$a" ] || ./build/host/test_libretro build/host/moosecurling_libretro.so 600 $$a $$w; \
	    RS_WIDTH=$$w sh $(MOOSECURLING_DIR)/tests/smoke_test.sh build/host/moosecurling_headless build/w$$w; \
	    RS_WIDTH=$$w sh $(MOOSECURLING_DIR)/tests/ui_test.sh build/host/moosecurling_headless build/moosecurling-ui-$$w; \
	    RS_WIDTH=$$w sh $(MOOSECURLING_DIR)/tests/state_test.sh build/host/moosecurling_test_states build/states-$$w; \
	    for o in 320 $(WIDTHS); do [ $$o = $$w ] || ./build/host/moosecurling_test_states --width $$o --opt bot=1 --opt ready=1 \
	        --input build/states-$$w/moosecurling-run.input --resume build/states-$$w/moosecurling-run --any-width | grep -q "all passed" \
	        || { echo "FAIL a state saved at $$w does not load at $$o"; exit 1; }; done; \
	    echo "  ok   a state saved at $$w loads at the other widths"; \
	done

moosecurling-screenshots:
	+$(MOOSECURLING_MAKE) build/host/moosecurling_headless
	sh $(MOOSECURLING_DIR)/tests/ui_test.sh build/host/moosecurling_headless $(MOOSECURLING_DIR)/docs/screenshots 2

moosecurling-art:
	$(PYTHON) $(MOOSECURLING_DIR)/tools/make_art.py
