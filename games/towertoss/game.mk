# Gibbon Gongs (games/towertoss): its make targets, included by the root Makefile.
#
#   make towertoss                host builds: towertoss (SDL2), towertoss_headless, towertoss_libretro.so
#   make towertoss-check          all its tests (the solver, the rules and every level alone, libretro loader, smoke + bot + determinism,
#                            touch, UI screens, save states, audit), at 320 and at each widescreen width of WIDTHS (427 520), and save states across widths
#   make towertoss-dist           dist/windows/GibbonGongs.exe, dist/libretro/towertoss_libretro.so (+ .armhf.so)
#   make towertoss-windows        only the Windows exe
#   make towertoss-armhf          the libretro core for the RetroStone2 (Cortex-A7)
#   make towertoss-screenshots    games/towertoss/docs/screenshots/
#   make towertoss-art            redraw the code-drawn art (tools/make_art.py; commit art/)
#
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/towertoss/LICENSE; the rules below follow the root Makefile.

TOWERTOSS_MAKE = $(MAKE) --no-print-directory GAME=towertoss GAME_NAME=GibbonGongs
TOWERTOSS_DIR  = games/towertoss
# the house style kit (games/common/src, docs/art-direction.md) is compiled in
HOUSE_UI_towertoss = 1
# widescreen (docs/spec.md "Widescreen"; rs_game.max_width): the checks run at 320 and again at each width of WIDTHS
WIDESCREEN_towertoss = 1

.PHONY: towertoss towertoss-check towertoss-windows towertoss-armhf towertoss-dist towertoss-screenshots towertoss-art

towertoss:
	+$(TOWERTOSS_MAKE) host
towertoss-windows:
	+$(TOWERTOSS_MAKE) windows
towertoss-armhf:
	+$(TOWERTOSS_MAKE) armhf
towertoss-dist:
	+$(TOWERTOSS_MAKE) dist

TOWERTOSS_OBJ_HOST = $(patsubst %.c,build/host/%.o,$(wildcard $(TOWERTOSS_DIR)/src/*.c) $(HOUSE_SRC))

# the rules' test links the solver, the rules and the bot alone; --rates and --solve measure the levels (tests/test_rules.c)
TOWERTOSS_RULES_SRC = $(addprefix $(TOWERTOSS_DIR)/,src/phys.c src/play.c src/bot.c tests/test_rules.c)
build/host/towertoss_rules: $(TOWERTOSS_RULES_SRC) $(wildcard $(TOWERTOSS_DIR)/src/*.h) $(TOWERTOSS_DIR)/tests/solutions.h
	@mkdir -p $(dir $@)
	$(HOST_CC) $(CSTD) $(OPT) $(WARN) -Isdk/include -I$(TOWERTOSS_DIR)/src $(TOWERTOSS_RULES_SRC) -o $@

towertoss-check:
	+$(TOWERTOSS_MAKE) host build/host/test_libretro build/host/towertoss_test_states build/host/towertoss_rules
	$(PYTHON) $(TOWERTOSS_DIR)/tools/levels.py --check
	./build/host/towertoss_rules
	./build/host/test_libretro build/host/towertoss_libretro.so 600
	sh $(TOWERTOSS_DIR)/tests/smoke_test.sh build/host/towertoss_headless build
	sh $(TOWERTOSS_DIR)/tests/touch_test.sh build/host/towertoss_headless build "$(WIDTHS)"
	sh $(TOWERTOSS_DIR)/tests/ui_test.sh build/host/towertoss_headless build/towertoss-ui
	sh $(TOWERTOSS_DIR)/tests/state_test.sh build/host/towertoss_test_states build/states
	$(PYTHON) tools/state_audit.py --game towertoss build/host/towertoss_test_states $(TOWERTOSS_OBJ_HOST)
	set -e; for w in $(WIDTHS); do echo "== widescreen: $$w x 240"; \
	    a=$$(case $$w in 427) echo 16:9;; 520) echo Wide;; esac); \
	    [ -z "$$a" ] || ./build/host/test_libretro build/host/towertoss_libretro.so 600 $$a $$w; \
	    RS_WIDTH=$$w sh $(TOWERTOSS_DIR)/tests/smoke_test.sh build/host/towertoss_headless build/w$$w; \
	    RS_WIDTH=$$w sh $(TOWERTOSS_DIR)/tests/ui_test.sh build/host/towertoss_headless build/towertoss-ui-$$w; \
	    RS_WIDTH=$$w sh $(TOWERTOSS_DIR)/tests/state_test.sh build/host/towertoss_test_states build/states-$$w; \
	    for o in 320 $(WIDTHS); do [ $$o = $$w ] || ./build/host/towertoss_test_states --width $$o --opt bot=1 --opt ready=1 \
	        --input build/states-$$w/towertoss-run.input --resume build/states-$$w/towertoss-run --any-width | grep -q "all passed" \
	        || { echo "FAIL a state saved at $$w does not load at $$o"; exit 1; }; done; \
	    echo "  ok   a state saved at $$w loads at the other widths"; \
	done

towertoss-screenshots:
	+$(TOWERTOSS_MAKE) build/host/towertoss_headless
	sh $(TOWERTOSS_DIR)/tests/ui_test.sh build/host/towertoss_headless $(TOWERTOSS_DIR)/docs/screenshots 2

towertoss-art:
	$(PYTHON) $(TOWERTOSS_DIR)/tools/make_art.py
