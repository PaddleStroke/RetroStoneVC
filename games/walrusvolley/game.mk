# Walrus Volley (games/walrusvolley): its make targets, included by the root Makefile.
#
#   make walrusvolley                host builds: walrusvolley (SDL2), walrusvolley_headless, walrusvolley_libretro.so
#   make walrusvolley-check          all its tests (the rules and the balance alone, libretro loader, smoke + bot + determinism,
#                            touch, UI screens, save states and their audit), at 320 and at each widescreen width of WIDTHS (427 520), and save states across widths
#   make walrusvolley-dist           dist/windows/WalrusVolley.exe, dist/libretro/walrusvolley_libretro.so (+ .armhf.so)
#   make walrusvolley-windows        only the Windows exe
#   make walrusvolley-armhf          the libretro core for the RetroStone2 (Cortex-A7)
#   make walrusvolley-screenshots    games/walrusvolley/docs/screenshots/
#   make walrusvolley-art            redraw the code-drawn art (tools/make_art.py; commit art/)
#
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/walrusvolley/LICENSE; the rules below follow the root Makefile.

WALRUSVOLLEY_MAKE = $(MAKE) --no-print-directory GAME=walrusvolley GAME_NAME=WalrusVolley
WALRUSVOLLEY_DIR  = games/walrusvolley
# the house style kit (games/common/src, docs/art-direction.md) is compiled in
HOUSE_UI_walrusvolley = 1
# widescreen (docs/spec.md "Widescreen"; rs_game.max_width): the checks run at 320 and again at each width of WIDTHS
WIDESCREEN_walrusvolley = 1

.PHONY: walrusvolley walrusvolley-check walrusvolley-windows walrusvolley-armhf walrusvolley-dist walrusvolley-screenshots walrusvolley-art

walrusvolley:
	+$(WALRUSVOLLEY_MAKE) host
walrusvolley-windows:
	+$(WALRUSVOLLEY_MAKE) windows
walrusvolley-armhf:
	+$(WALRUSVOLLEY_MAKE) armhf
walrusvolley-dist:
	+$(WALRUSVOLLEY_MAKE) dist

WALRUSVOLLEY_OBJ_HOST = $(patsubst %.c,build/host/%.o,$(wildcard $(WALRUSVOLLEY_DIR)/src/*.c) $(HOUSE_SRC))

# the rules' test links play.c and bot.c alone
WALRUSVOLLEY_RULES_SRC = $(WALRUSVOLLEY_DIR)/src/play.c $(WALRUSVOLLEY_DIR)/src/bot.c $(WALRUSVOLLEY_DIR)/tests/test_rules.c
build/host/walrusvolley_rules: $(WALRUSVOLLEY_RULES_SRC) $(WALRUSVOLLEY_DIR)/src/game.h
	@mkdir -p $(dir $@)
	$(HOST_CC) $(CSTD) $(OPT) $(WARN) -Isdk/include -Igames/common/src -I$(WALRUSVOLLEY_DIR)/src $(WALRUSVOLLEY_RULES_SRC) -o $@

walrusvolley-check:
	+$(WALRUSVOLLEY_MAKE) host build/host/test_libretro build/host/walrusvolley_test_states build/host/walrusvolley_rules
	./build/host/walrusvolley_rules
	./build/host/test_libretro build/host/walrusvolley_libretro.so 600
	sh $(WALRUSVOLLEY_DIR)/tests/smoke_test.sh build/host/walrusvolley_headless build
	sh $(WALRUSVOLLEY_DIR)/tests/touch_test.sh build/host/walrusvolley_headless build "$(WIDTHS)"
	sh $(WALRUSVOLLEY_DIR)/tests/ui_test.sh build/host/walrusvolley_headless build/walrusvolley-ui
	sh $(WALRUSVOLLEY_DIR)/tests/state_test.sh build/host/walrusvolley_test_states build/states
	$(PYTHON) tools/state_audit.py --game walrusvolley build/host/walrusvolley_test_states $(WALRUSVOLLEY_OBJ_HOST)
	set -e; for w in $(WIDTHS); do echo "== widescreen: $$w x 240"; \
	    a=$$(case $$w in 427) echo 16:9;; 520) echo Wide;; esac); \
	    [ -z "$$a" ] || ./build/host/test_libretro build/host/walrusvolley_libretro.so 600 $$a $$w; \
	    RS_WIDTH=$$w sh $(WALRUSVOLLEY_DIR)/tests/smoke_test.sh build/host/walrusvolley_headless build/w$$w; \
	    RS_WIDTH=$$w sh $(WALRUSVOLLEY_DIR)/tests/ui_test.sh build/host/walrusvolley_headless build/walrusvolley-ui-$$w; \
	    RS_WIDTH=$$w sh $(WALRUSVOLLEY_DIR)/tests/state_test.sh build/host/walrusvolley_test_states build/states-$$w; \
	    for o in 320 $(WIDTHS); do [ $$o = $$w ] || ./build/host/walrusvolley_test_states --width $$o --opt bot=1 --opt ready=1 \
	        --input build/states-$$w/walrusvolley-run.input --resume build/states-$$w/walrusvolley-run --any-width | grep -q "all passed" \
	        || { echo "FAIL a state saved at $$w does not load at $$o"; exit 1; }; done; \
	    echo "  ok   a state saved at $$w loads at the other widths"; \
	done

walrusvolley-screenshots:
	+$(WALRUSVOLLEY_MAKE) build/host/walrusvolley_headless
	sh $(WALRUSVOLLEY_DIR)/tests/ui_test.sh build/host/walrusvolley_headless $(WALRUSVOLLEY_DIR)/docs/screenshots 2

walrusvolley-art:
	$(PYTHON) $(WALRUSVOLLEY_DIR)/tools/make_art.py
