# Weasel, Again (games/weaselagain): its make targets, included by the root Makefile.
#
#   make weaselagain                host builds: weaselagain (SDL2), weaselagain_headless, weaselagain_libretro.so
#   make weaselagain-check          all its tests (the rules and the balance alone, libretro loader, smoke + bot + determinism,
#                            touch, UI screens, save states and their audit), at 320 and at each widescreen width of WIDTHS (427 520), and save states across widths
#   make weaselagain-dist           dist/windows/WeaselAgain.exe, dist/libretro/weaselagain_libretro.so (+ .armhf.so)
#   make weaselagain-windows        only the Windows exe
#   make weaselagain-armhf          the libretro core for the RetroStone2 (Cortex-A7)
#   make weaselagain-screenshots    games/weaselagain/docs/screenshots/
#   make weaselagain-art            redraw the code-drawn art (tools/make_art.py; commit art/)
#
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/weaselagain/LICENSE; the rules below follow the root Makefile.

WEASELAGAIN_MAKE = $(MAKE) --no-print-directory GAME=weaselagain GAME_NAME=WeaselAgain
WEASELAGAIN_DIR  = games/weaselagain
# the house style kit (games/common/src, docs/art-direction.md) is compiled in
HOUSE_UI_weaselagain = 1
# widescreen (docs/spec.md "Widescreen"; rs_game.max_width): the checks run at 320 and again at each width of WIDTHS
WIDESCREEN_weaselagain = 1

.PHONY: weaselagain weaselagain-check weaselagain-windows weaselagain-armhf weaselagain-dist weaselagain-screenshots weaselagain-art

weaselagain:
	+$(WEASELAGAIN_MAKE) host
weaselagain-windows:
	+$(WEASELAGAIN_MAKE) windows
weaselagain-armhf:
	+$(WEASELAGAIN_MAKE) armhf
weaselagain-dist:
	+$(WEASELAGAIN_MAKE) dist

WEASELAGAIN_OBJ_HOST = $(patsubst %.c,build/host/%.o,$(wildcard $(WEASELAGAIN_DIR)/src/*.c) $(HOUSE_SRC))

# the rules' test links the rules, the rooms and the bot alone; it solves every room (tests/solve.h)
WEASELAGAIN_RULES_SRC = $(WEASELAGAIN_DIR)/src/play.c $(WEASELAGAIN_DIR)/src/rooms.c $(WEASELAGAIN_DIR)/src/bot.c $(WEASELAGAIN_DIR)/tests/test_rooms.c
build/host/weaselagain_rules: $(WEASELAGAIN_RULES_SRC) $(WEASELAGAIN_DIR)/src/game.h $(WEASELAGAIN_DIR)/src/solutions.h $(WEASELAGAIN_DIR)/tests/solve.h
	@mkdir -p $(dir $@)
	$(HOST_CC) $(CSTD) $(OPT) $(WARN) -Isdk/include -I$(WEASELAGAIN_DIR)/src $(WEASELAGAIN_RULES_SRC) -o $@

weaselagain-check:
	+$(WEASELAGAIN_MAKE) host build/host/test_libretro build/host/weaselagain_test_states build/host/weaselagain_rules
	./build/host/weaselagain_rules
	./build/host/test_libretro build/host/weaselagain_libretro.so 600
	sh $(WEASELAGAIN_DIR)/tests/smoke_test.sh build/host/weaselagain_headless build
	sh $(WEASELAGAIN_DIR)/tests/touch_test.sh build/host/weaselagain_headless build "$(WIDTHS)"
	sh $(WEASELAGAIN_DIR)/tests/ui_test.sh build/host/weaselagain_headless build/weaselagain-ui
	sh $(WEASELAGAIN_DIR)/tests/state_test.sh build/host/weaselagain_test_states build/states
	$(PYTHON) tools/state_audit.py --game weaselagain build/host/weaselagain_test_states $(WEASELAGAIN_OBJ_HOST)
	set -e; for w in $(WIDTHS); do echo "== widescreen: $$w x 240"; \
	    a=$$(case $$w in 427) echo 16:9;; 520) echo Wide;; esac); \
	    [ -z "$$a" ] || ./build/host/test_libretro build/host/weaselagain_libretro.so 600 $$a $$w; \
	    RS_WIDTH=$$w sh $(WEASELAGAIN_DIR)/tests/smoke_test.sh build/host/weaselagain_headless build/w$$w; \
	    RS_WIDTH=$$w sh $(WEASELAGAIN_DIR)/tests/ui_test.sh build/host/weaselagain_headless build/weaselagain-ui-$$w; \
	    RS_WIDTH=$$w sh $(WEASELAGAIN_DIR)/tests/state_test.sh build/host/weaselagain_test_states build/states-$$w; \
	    for o in 320 $(WIDTHS); do [ $$o = $$w ] || ./build/host/weaselagain_test_states --width $$o --opt bot=1 --opt ready=1 \
	        --input build/states-$$w/weaselagain-run.input --resume build/states-$$w/weaselagain-run --any-width | grep -q "all passed" \
	        || { echo "FAIL a state saved at $$w does not load at $$o"; exit 1; }; done; \
	    echo "  ok   a state saved at $$w loads at the other widths"; \
	done

weaselagain-screenshots:
	+$(WEASELAGAIN_MAKE) build/host/weaselagain_headless
	sh $(WEASELAGAIN_DIR)/tests/ui_test.sh build/host/weaselagain_headless $(WEASELAGAIN_DIR)/docs/screenshots 2

weaselagain-art:
	$(PYTHON) $(WEASELAGAIN_DIR)/tools/make_art.py
