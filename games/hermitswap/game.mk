# Hermit Swap (games/hermitswap): its make targets, included by the root Makefile.
#
#   make hermitswap                host builds: hermitswap (SDL2), hermitswap_headless, hermitswap_libretro.so
#   make hermitswap-check          all its tests (the rules and the balance alone, libretro loader, smoke + bot + determinism,
#                            touch, UI screens, save states and their audit), at 320 and at each widescreen width of WIDTHS (427 520), and save states across widths
#   make hermitswap-dist           dist/windows/HermitSwap.exe, dist/libretro/hermitswap_libretro.so (+ .armhf.so)
#   make hermitswap-windows        only the Windows exe
#   make hermitswap-armhf          the libretro core for the RetroStone2 (Cortex-A7)
#   make hermitswap-screenshots    games/hermitswap/docs/screenshots/
#   make hermitswap-art            redraw the code-drawn art (tools/make_art.py; commit art/)
#
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/hermitswap/LICENSE; the rules below follow the root Makefile.

HERMITSWAP_MAKE = $(MAKE) --no-print-directory GAME=hermitswap GAME_NAME=HermitSwap
HERMITSWAP_DIR  = games/hermitswap
# the house style kit (games/common/src, docs/art-direction.md) is compiled in
HOUSE_UI_hermitswap = 1
# widescreen (docs/spec.md "Widescreen"; rs_game.max_width): the checks run at 320 and again at each width of WIDTHS
WIDESCREEN_hermitswap = 1

.PHONY: hermitswap hermitswap-check hermitswap-windows hermitswap-armhf hermitswap-dist hermitswap-screenshots hermitswap-art

hermitswap:
	+$(HERMITSWAP_MAKE) host
hermitswap-windows:
	+$(HERMITSWAP_MAKE) windows
hermitswap-armhf:
	+$(HERMITSWAP_MAKE) armhf
hermitswap-dist:
	+$(HERMITSWAP_MAKE) dist

HERMITSWAP_OBJ_HOST = $(patsubst %.c,build/host/%.o,$(wildcard $(HERMITSWAP_DIR)/src/*.c) $(HOUSE_SRC))

# the rules' test links play.c and bot.c alone
HERMITSWAP_RULES_SRC = $(HERMITSWAP_DIR)/src/play.c $(HERMITSWAP_DIR)/src/bot.c $(HERMITSWAP_DIR)/tests/test_rules.c
build/host/hermitswap_rules: $(HERMITSWAP_RULES_SRC) $(HERMITSWAP_DIR)/src/game.h
	@mkdir -p $(dir $@)
	$(HOST_CC) $(CSTD) $(OPT) $(WARN) -Isdk/include -I$(HERMITSWAP_DIR)/src $(HERMITSWAP_RULES_SRC) -o $@

hermitswap-check:
	+$(HERMITSWAP_MAKE) host build/host/test_libretro build/host/hermitswap_test_states build/host/hermitswap_rules
	./build/host/hermitswap_rules
	./build/host/test_libretro build/host/hermitswap_libretro.so 600
	sh $(HERMITSWAP_DIR)/tests/smoke_test.sh build/host/hermitswap_headless build
	sh $(HERMITSWAP_DIR)/tests/touch_test.sh build/host/hermitswap_headless build "$(WIDTHS)"
	sh $(HERMITSWAP_DIR)/tests/ui_test.sh build/host/hermitswap_headless build/hermitswap-ui
	sh tools/touch_title_test.sh build/host/hermitswap_headless build/hermitswap-touch
	sh $(HERMITSWAP_DIR)/tests/state_test.sh build/host/hermitswap_test_states build/states
	$(PYTHON) tools/state_audit.py --game hermitswap build/host/hermitswap_test_states $(HERMITSWAP_OBJ_HOST)
	set -e; for w in $(WIDTHS); do echo "== widescreen: $$w x 240"; \
	    a=$$(case $$w in 427) echo 16:9;; 520) echo Wide;; esac); \
	    [ -z "$$a" ] || ./build/host/test_libretro build/host/hermitswap_libretro.so 600 $$a $$w; \
	    RS_WIDTH=$$w sh $(HERMITSWAP_DIR)/tests/smoke_test.sh build/host/hermitswap_headless build/w$$w; \
	    RS_WIDTH=$$w sh $(HERMITSWAP_DIR)/tests/ui_test.sh build/host/hermitswap_headless build/hermitswap-ui-$$w; \
	    RS_WIDTH=$$w sh $(HERMITSWAP_DIR)/tests/state_test.sh build/host/hermitswap_test_states build/states-$$w; \
	    for o in 320 $(WIDTHS); do [ $$o = $$w ] || ./build/host/hermitswap_test_states --width $$o --opt bot=1 --opt ready=1 \
	        --input build/states-$$w/hermitswap-run.input --resume build/states-$$w/hermitswap-run --any-width | grep -q "all passed" \
	        || { echo "FAIL a state saved at $$w does not load at $$o"; exit 1; }; done; \
	    echo "  ok   a state saved at $$w loads at the other widths"; \
	done

hermitswap-screenshots:
	+$(HERMITSWAP_MAKE) build/host/hermitswap_headless
	sh $(HERMITSWAP_DIR)/tests/ui_test.sh build/host/hermitswap_headless $(HERMITSWAP_DIR)/docs/screenshots 2

hermitswap-art:
	$(PYTHON) $(HERMITSWAP_DIR)/tools/make_art.py
