# Ibex Ski Jump (games/ibexjump): its make targets, included by the root Makefile.
#
#   make ibexjump                host builds: ibexjump (SDL2), ibexjump_headless, ibexjump_libretro.so
#   make ibexjump-check          all its tests (the rules and the balance alone, libretro loader, smoke + bot + determinism,
#                            touch, UI screens, save states and their audit), at 320 and at each widescreen width of WIDTHS (427 520), and save states across widths
#   make ibexjump-dist           dist/windows/IbexSkiJump.exe, dist/libretro/ibexjump_libretro.so (+ .armhf.so)
#   make ibexjump-windows        only the Windows exe
#   make ibexjump-armhf          the libretro core for the RetroStone2 (Cortex-A7)
#   make ibexjump-screenshots    games/ibexjump/docs/screenshots/
#   make ibexjump-art            redraw the code-drawn art (tools/make_art.py; commit art/)
#
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/ibexjump/LICENSE; the rules below follow the root Makefile.

IBEXJUMP_MAKE = $(MAKE) --no-print-directory GAME=ibexjump GAME_NAME=IbexSkiJump
IBEXJUMP_DIR  = games/ibexjump
# the house style kit (games/common/src, docs/art-direction.md) is compiled in
HOUSE_UI_ibexjump = 1
# widescreen (docs/spec.md "Widescreen"; rs_game.max_width): the checks run at 320 and again at each width of WIDTHS
WIDESCREEN_ibexjump = 1

.PHONY: ibexjump ibexjump-check ibexjump-windows ibexjump-armhf ibexjump-dist ibexjump-screenshots ibexjump-art

ibexjump:
	+$(IBEXJUMP_MAKE) host
ibexjump-windows:
	+$(IBEXJUMP_MAKE) windows
ibexjump-armhf:
	+$(IBEXJUMP_MAKE) armhf
ibexjump-dist:
	+$(IBEXJUMP_MAKE) dist

IBEXJUMP_OBJ_HOST = $(patsubst %.c,build/host/%.o,$(wildcard $(IBEXJUMP_DIR)/src/*.c) $(HOUSE_SRC))

# the rules' test links play.c and bot.c alone
IBEXJUMP_RULES_SRC = $(IBEXJUMP_DIR)/src/play.c $(IBEXJUMP_DIR)/src/bot.c $(IBEXJUMP_DIR)/tests/test_rules.c
build/host/ibexjump_rules: $(IBEXJUMP_RULES_SRC) $(IBEXJUMP_DIR)/src/game.h
	@mkdir -p $(dir $@)
	$(HOST_CC) $(CSTD) $(OPT) $(WARN) -Isdk/include -I$(IBEXJUMP_DIR)/src $(IBEXJUMP_RULES_SRC) -o $@

ibexjump-check:
	+$(IBEXJUMP_MAKE) host build/host/test_libretro build/host/ibexjump_test_states build/host/ibexjump_rules
	./build/host/ibexjump_rules
	./build/host/test_libretro build/host/ibexjump_libretro.so 600
	sh $(IBEXJUMP_DIR)/tests/smoke_test.sh build/host/ibexjump_headless build
	sh $(IBEXJUMP_DIR)/tests/touch_test.sh build/host/ibexjump_headless build "$(WIDTHS)"
	sh $(IBEXJUMP_DIR)/tests/ui_test.sh build/host/ibexjump_headless build/ibexjump-ui
	sh $(IBEXJUMP_DIR)/tests/state_test.sh build/host/ibexjump_test_states build/states
	$(PYTHON) tools/state_audit.py --game ibexjump build/host/ibexjump_test_states $(IBEXJUMP_OBJ_HOST)
	set -e; for w in $(WIDTHS); do echo "== widescreen: $$w x 240"; \
	    a=$$(case $$w in 427) echo 16:9;; 520) echo Wide;; esac); \
	    [ -z "$$a" ] || ./build/host/test_libretro build/host/ibexjump_libretro.so 600 $$a $$w; \
	    RS_WIDTH=$$w sh $(IBEXJUMP_DIR)/tests/smoke_test.sh build/host/ibexjump_headless build/w$$w; \
	    RS_WIDTH=$$w sh $(IBEXJUMP_DIR)/tests/ui_test.sh build/host/ibexjump_headless build/ibexjump-ui-$$w; \
	    RS_WIDTH=$$w sh $(IBEXJUMP_DIR)/tests/state_test.sh build/host/ibexjump_test_states build/states-$$w; \
	    for o in 320 $(WIDTHS); do [ $$o = $$w ] || ./build/host/ibexjump_test_states --width $$o --opt bot=1 --opt ready=1 \
	        --input build/states-$$w/ibexjump-run.input --resume build/states-$$w/ibexjump-run --any-width | grep -q "all passed" \
	        || { echo "FAIL a state saved at $$w does not load at $$o"; exit 1; }; done; \
	    echo "  ok   a state saved at $$w loads at the other widths"; \
	done

ibexjump-screenshots:
	+$(IBEXJUMP_MAKE) build/host/ibexjump_headless
	sh $(IBEXJUMP_DIR)/tests/ui_test.sh build/host/ibexjump_headless $(IBEXJUMP_DIR)/docs/screenshots 2

ibexjump-art:
	$(PYTHON) $(IBEXJUMP_DIR)/tools/make_art.py
