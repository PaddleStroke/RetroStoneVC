# Hippo Hose (games/hippohose): its make targets, included by the root Makefile.
#
#   make hippohose                host builds: hippohose (SDL2), hippohose_headless, hippohose_libretro.so
#   make hippohose-check          all its tests (the rules and the balance alone, libretro loader, smoke + bot + determinism,
#                            touch, UI screens, save states and their audit), at 320 and at each widescreen width of WIDTHS (427 520), and save states across widths
#   make hippohose-dist           dist/windows/HippoHose.exe, dist/libretro/hippohose_libretro.so (+ .armhf.so)
#   make hippohose-windows        only the Windows exe
#   make hippohose-armhf          the libretro core for the RetroStone2 (Cortex-A7)
#   make hippohose-screenshots    games/hippohose/docs/screenshots/
#   make hippohose-art            redraw the code-drawn art (tools/make_art.py; commit art/)
#
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/hippohose/LICENSE; the rules below follow the root Makefile.

HIPPOHOSE_MAKE = $(MAKE) --no-print-directory GAME=hippohose GAME_NAME=HippoHose
HIPPOHOSE_DIR  = games/hippohose
# the house style kit (games/common/src, docs/art-direction.md) is compiled in
HOUSE_UI_hippohose = 1
# widescreen (docs/spec.md "Widescreen"; rs_game.max_width): the checks run at 320 and again at each width of WIDTHS
WIDESCREEN_hippohose = 1

.PHONY: hippohose hippohose-check hippohose-windows hippohose-armhf hippohose-dist hippohose-screenshots hippohose-art

hippohose:
	+$(HIPPOHOSE_MAKE) host
hippohose-windows:
	+$(HIPPOHOSE_MAKE) windows
hippohose-armhf:
	+$(HIPPOHOSE_MAKE) armhf
hippohose-dist:
	+$(HIPPOHOSE_MAKE) dist

HIPPOHOSE_OBJ_HOST = $(patsubst %.c,build/host/%.o,$(wildcard $(HIPPOHOSE_DIR)/src/*.c) $(HOUSE_SRC))

# the rules' test links play.c and bot.c alone
HIPPOHOSE_RULES_SRC = $(HIPPOHOSE_DIR)/src/play.c $(HIPPOHOSE_DIR)/src/bot.c $(HIPPOHOSE_DIR)/tests/test_rules.c
build/host/hippohose_rules: $(HIPPOHOSE_RULES_SRC) $(HIPPOHOSE_DIR)/src/game.h
	@mkdir -p $(dir $@)
	$(HOST_CC) $(CSTD) $(OPT) $(WARN) -Isdk/include -I$(HIPPOHOSE_DIR)/src $(HIPPOHOSE_RULES_SRC) -o $@

hippohose-check:
	+$(HIPPOHOSE_MAKE) host build/host/test_libretro build/host/hippohose_test_states build/host/hippohose_rules
	./build/host/hippohose_rules
	./build/host/test_libretro build/host/hippohose_libretro.so 600
	sh $(HIPPOHOSE_DIR)/tests/smoke_test.sh build/host/hippohose_headless build
	sh $(HIPPOHOSE_DIR)/tests/touch_test.sh build/host/hippohose_headless build "$(WIDTHS)"
	sh $(HIPPOHOSE_DIR)/tests/ui_test.sh build/host/hippohose_headless build/hippohose-ui
	sh $(HIPPOHOSE_DIR)/tests/state_test.sh build/host/hippohose_test_states build/states
	$(PYTHON) tools/state_audit.py --game hippohose build/host/hippohose_test_states $(HIPPOHOSE_OBJ_HOST)
	set -e; for w in $(WIDTHS); do echo "== widescreen: $$w x 240"; \
	    a=$$(case $$w in 427) echo 16:9;; 520) echo Wide;; esac); \
	    [ -z "$$a" ] || ./build/host/test_libretro build/host/hippohose_libretro.so 600 $$a $$w; \
	    RS_WIDTH=$$w sh $(HIPPOHOSE_DIR)/tests/smoke_test.sh build/host/hippohose_headless build/w$$w; \
	    RS_WIDTH=$$w sh $(HIPPOHOSE_DIR)/tests/ui_test.sh build/host/hippohose_headless build/hippohose-ui-$$w; \
	    RS_WIDTH=$$w sh $(HIPPOHOSE_DIR)/tests/state_test.sh build/host/hippohose_test_states build/states-$$w; \
	    for o in 320 $(WIDTHS); do [ $$o = $$w ] || ./build/host/hippohose_test_states --width $$o --opt bot=1 --opt ready=1 \
	        --input build/states-$$w/hippohose-run.input --resume build/states-$$w/hippohose-run --any-width | grep -q "all passed" \
	        || { echo "FAIL a state saved at $$w does not load at $$o"; exit 1; }; done; \
	    echo "  ok   a state saved at $$w loads at the other widths"; \
	done

hippohose-screenshots:
	+$(HIPPOHOSE_MAKE) build/host/hippohose_headless
	sh $(HIPPOHOSE_DIR)/tests/ui_test.sh build/host/hippohose_headless $(HIPPOHOSE_DIR)/docs/screenshots 2

hippohose-art:
	$(PYTHON) $(HIPPOHOSE_DIR)/tools/make_art.py
