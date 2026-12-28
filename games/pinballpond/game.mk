# Pinball Pond (games/pinballpond): its make targets, included by the root Makefile.
#
#   make pinballpond                host builds: pinballpond (SDL2), pinballpond_headless, pinballpond_libretro.so
#   make pinballpond-check          all its tests (the table's lines, the physics, the aim and the balance alone, libretro loader, smoke + bot + determinism,
#                            touch, UI screens, save states and their audit), at 320 and at each widescreen width of WIDTHS (427 520), and save states across widths
#   make pinballpond-dist           dist/windows/PinballPond.exe, dist/libretro/pinballpond_libretro.so (+ .armhf.so)
#   make pinballpond-windows        only the Windows exe
#   make pinballpond-armhf          the libretro core for the RetroStone2 (Cortex-A7)
#   make pinballpond-screenshots    games/pinballpond/docs/screenshots/
#   make pinballpond-art            redraw the code-drawn art (tools/make_art.py; commit art/)
#
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/pinballpond/LICENSE; the rules below follow the root Makefile.

PINBALLPOND_MAKE = $(MAKE) --no-print-directory GAME=pinballpond GAME_NAME=PinballPond
PINBALLPOND_DIR  = games/pinballpond
# the house style kit (games/common/src, docs/art-direction.md) is compiled in
HOUSE_UI_pinballpond = 1
# widescreen (docs/spec.md "Widescreen"; rs_game.max_width): the checks run at 320 and again at each width of WIDTHS
WIDESCREEN_pinballpond = 1

.PHONY: pinballpond pinballpond-check pinballpond-windows pinballpond-armhf pinballpond-dist pinballpond-screenshots pinballpond-art

pinballpond:
	+$(PINBALLPOND_MAKE) host
pinballpond-windows:
	+$(PINBALLPOND_MAKE) windows
pinballpond-armhf:
	+$(PINBALLPOND_MAKE) armhf
pinballpond-dist:
	+$(PINBALLPOND_MAKE) dist

PINBALLPOND_OBJ_HOST = $(patsubst %.c,build/host/%.o,$(wildcard $(PINBALLPOND_DIR)/src/*.c) $(HOUSE_SRC))

# the rules' test links ball.c, play.c and bot.c alone
PINBALLPOND_RULES_SRC = $(PINBALLPOND_DIR)/src/ball.c $(PINBALLPOND_DIR)/src/play.c $(PINBALLPOND_DIR)/src/bot.c $(PINBALLPOND_DIR)/tests/test_rules.c
build/host/pinballpond_rules: $(PINBALLPOND_RULES_SRC) $(PINBALLPOND_DIR)/src/game.h $(PINBALLPOND_DIR)/src/table.h
	@mkdir -p $(dir $@)
	$(HOST_CC) $(CSTD) $(OPT) $(WARN) -Isdk/include -I$(PINBALLPOND_DIR)/src $(PINBALLPOND_RULES_SRC) -o $@

pinballpond-check:
	+$(PINBALLPOND_MAKE) host build/host/test_libretro build/host/pinballpond_test_states build/host/pinballpond_rules
	$(PYTHON) $(PINBALLPOND_DIR)/tools/table.py --check
	./build/host/pinballpond_rules
	./build/host/test_libretro build/host/pinballpond_libretro.so 600
	sh $(PINBALLPOND_DIR)/tests/smoke_test.sh build/host/pinballpond_headless build
	sh $(PINBALLPOND_DIR)/tests/touch_test.sh build/host/pinballpond_headless build "$(WIDTHS)"
	sh $(PINBALLPOND_DIR)/tests/ui_test.sh build/host/pinballpond_headless build/pinballpond-ui
	sh $(PINBALLPOND_DIR)/tests/state_test.sh build/host/pinballpond_test_states build/states
	$(PYTHON) tools/state_audit.py --game pinballpond build/host/pinballpond_test_states $(PINBALLPOND_OBJ_HOST)
	set -e; for w in $(WIDTHS); do echo "== widescreen: $$w x 240"; \
	    a=$$(case $$w in 427) echo 16:9;; 520) echo Wide;; esac); \
	    [ -z "$$a" ] || ./build/host/test_libretro build/host/pinballpond_libretro.so 600 $$a $$w; \
	    RS_WIDTH=$$w sh $(PINBALLPOND_DIR)/tests/smoke_test.sh build/host/pinballpond_headless build/w$$w; \
	    RS_WIDTH=$$w sh $(PINBALLPOND_DIR)/tests/ui_test.sh build/host/pinballpond_headless build/pinballpond-ui-$$w; \
	    RS_WIDTH=$$w sh $(PINBALLPOND_DIR)/tests/state_test.sh build/host/pinballpond_test_states build/states-$$w; \
	    for o in 320 $(WIDTHS); do [ $$o = $$w ] || ./build/host/pinballpond_test_states --width $$o --opt bot=1 --opt ready=1 \
	        --input build/states-$$w/pinballpond-run.input --resume build/states-$$w/pinballpond-run --any-width | grep -q "all passed" \
	        || { echo "FAIL a state saved at $$w does not load at $$o"; exit 1; }; done; \
	    echo "  ok   a state saved at $$w loads at the other widths"; \
	done

pinballpond-screenshots:
	+$(PINBALLPOND_MAKE) build/host/pinballpond_headless
	sh $(PINBALLPOND_DIR)/tests/ui_test.sh build/host/pinballpond_headless $(PINBALLPOND_DIR)/docs/screenshots 2

pinballpond-art:
	$(PYTHON) $(PINBALLPOND_DIR)/tools/make_art.py
