# Panda Plates (games/pandaplates): its make targets, included by the root Makefile.
#
#   make pandaplates                host builds: pandaplates (SDL2), pandaplates_headless, pandaplates_libretro.so
#   make pandaplates-check          all its tests (the rules and the balance alone, libretro loader, smoke + bot + determinism,
#                            touch, UI screens, save states and their audit), at 320 and at each widescreen width of WIDTHS (427 520), and save states across widths
#   make pandaplates-dist           dist/windows/PandaPlates.exe, dist/libretro/pandaplates_libretro.so (+ .armhf.so)
#   make pandaplates-windows        only the Windows exe
#   make pandaplates-armhf          the libretro core for the RetroStone2 (Cortex-A7)
#   make pandaplates-screenshots    games/pandaplates/docs/screenshots/
#   make pandaplates-art            redraw the code-drawn art (tools/make_art.py; commit art/)
#
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/pandaplates/LICENSE; the rules below follow the root Makefile.

PANDAPLATES_MAKE = $(MAKE) --no-print-directory GAME=pandaplates GAME_NAME=PandaPlates
PANDAPLATES_DIR  = games/pandaplates
# the house style kit (games/common/src, docs/art-direction.md) is compiled in
HOUSE_UI_pandaplates = 1
# widescreen (docs/spec.md "Widescreen"; rs_game.max_width): the checks run at 320 and again at each width of WIDTHS
WIDESCREEN_pandaplates = 1

.PHONY: pandaplates pandaplates-check pandaplates-windows pandaplates-armhf pandaplates-dist pandaplates-screenshots pandaplates-art

pandaplates:
	+$(PANDAPLATES_MAKE) host
pandaplates-windows:
	+$(PANDAPLATES_MAKE) windows
pandaplates-armhf:
	+$(PANDAPLATES_MAKE) armhf
pandaplates-dist:
	+$(PANDAPLATES_MAKE) dist

PANDAPLATES_OBJ_HOST = $(patsubst %.c,build/host/%.o,$(wildcard $(PANDAPLATES_DIR)/src/*.c) $(HOUSE_SRC))

# the rules' test links play.c and bot.c alone
PANDAPLATES_RULES_SRC = $(PANDAPLATES_DIR)/src/play.c $(PANDAPLATES_DIR)/src/bot.c $(PANDAPLATES_DIR)/tests/test_rules.c
build/host/pandaplates_rules: $(PANDAPLATES_RULES_SRC) $(PANDAPLATES_DIR)/src/game.h
	@mkdir -p $(dir $@)
	$(HOST_CC) $(CSTD) $(OPT) $(WARN) -Isdk/include -I$(PANDAPLATES_DIR)/src $(PANDAPLATES_RULES_SRC) -o $@

pandaplates-check:
	+$(PANDAPLATES_MAKE) host build/host/test_libretro build/host/pandaplates_test_states build/host/pandaplates_rules
	./build/host/pandaplates_rules
	./build/host/test_libretro build/host/pandaplates_libretro.so 600
	sh $(PANDAPLATES_DIR)/tests/smoke_test.sh build/host/pandaplates_headless build
	sh $(PANDAPLATES_DIR)/tests/touch_test.sh build/host/pandaplates_headless build "$(WIDTHS)"
	sh $(PANDAPLATES_DIR)/tests/ui_test.sh build/host/pandaplates_headless build/pandaplates-ui
	sh $(PANDAPLATES_DIR)/tests/state_test.sh build/host/pandaplates_test_states build/states
	$(PYTHON) tools/state_audit.py --game pandaplates build/host/pandaplates_test_states $(PANDAPLATES_OBJ_HOST)
	set -e; for w in $(WIDTHS); do echo "== widescreen: $$w x 240"; \
	    a=$$(case $$w in 427) echo 16:9;; 520) echo Wide;; esac); \
	    [ -z "$$a" ] || ./build/host/test_libretro build/host/pandaplates_libretro.so 600 $$a $$w; \
	    RS_WIDTH=$$w sh $(PANDAPLATES_DIR)/tests/smoke_test.sh build/host/pandaplates_headless build/w$$w; \
	    RS_WIDTH=$$w sh $(PANDAPLATES_DIR)/tests/ui_test.sh build/host/pandaplates_headless build/pandaplates-ui-$$w; \
	    RS_WIDTH=$$w sh $(PANDAPLATES_DIR)/tests/state_test.sh build/host/pandaplates_test_states build/states-$$w; \
	    for o in 320 $(WIDTHS); do [ $$o = $$w ] || ./build/host/pandaplates_test_states --width $$o --opt bot=1 --opt ready=1 \
	        --input build/states-$$w/pandaplates-run.input --resume build/states-$$w/pandaplates-run --any-width | grep -q "all passed" \
	        || { echo "FAIL a state saved at $$w does not load at $$o"; exit 1; }; done; \
	    echo "  ok   a state saved at $$w loads at the other widths"; \
	done

pandaplates-screenshots:
	+$(PANDAPLATES_MAKE) build/host/pandaplates_headless
	sh $(PANDAPLATES_DIR)/tests/ui_test.sh build/host/pandaplates_headless $(PANDAPLATES_DIR)/docs/screenshots 2

pandaplates-art:
	$(PYTHON) $(PANDAPLATES_DIR)/tools/make_art.py
