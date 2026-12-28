# Firefly Lasso (games/fireflylasso): its make targets, included by the root Makefile.
#
#   make fireflylasso                host builds: fireflylasso (SDL2), fireflylasso_headless, fireflylasso_libretro.so
#   make fireflylasso-check          all its tests (the rules and the balance alone, libretro loader, smoke + bot + determinism,
#                            touch, UI screens, save states and their audit), at 320 and at each widescreen width of WIDTHS (427 520), and save states across widths
#   make fireflylasso-dist           dist/windows/FireflyLasso.exe, dist/libretro/fireflylasso_libretro.so (+ .armhf.so)
#   make fireflylasso-windows        only the Windows exe
#   make fireflylasso-armhf          the libretro core for the RetroStone2 (Cortex-A7)
#   make fireflylasso-screenshots    games/fireflylasso/docs/screenshots/
#   make fireflylasso-art            redraw the code-drawn art (tools/make_art.py; commit art/)
#
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/fireflylasso/LICENSE; the rules below follow the root Makefile.

FIREFLYLASSO_MAKE = $(MAKE) --no-print-directory GAME=fireflylasso GAME_NAME=FireflyLasso
FIREFLYLASSO_DIR  = games/fireflylasso
# the house style kit (games/common/src, docs/art-direction.md) is compiled in
HOUSE_UI_fireflylasso = 1
# widescreen (docs/spec.md "Widescreen"; rs_game.max_width): the checks run at 320 and again at each width of WIDTHS
WIDESCREEN_fireflylasso = 1

.PHONY: fireflylasso fireflylasso-check fireflylasso-windows fireflylasso-armhf fireflylasso-dist fireflylasso-screenshots fireflylasso-art

fireflylasso:
	+$(FIREFLYLASSO_MAKE) host
fireflylasso-windows:
	+$(FIREFLYLASSO_MAKE) windows
fireflylasso-armhf:
	+$(FIREFLYLASSO_MAKE) armhf
fireflylasso-dist:
	+$(FIREFLYLASSO_MAKE) dist

FIREFLYLASSO_OBJ_HOST = $(patsubst %.c,build/host/%.o,$(wildcard $(FIREFLYLASSO_DIR)/src/*.c) $(HOUSE_SRC))

# the rules' test links play.c and bot.c alone
FIREFLYLASSO_RULES_SRC = $(FIREFLYLASSO_DIR)/src/play.c $(FIREFLYLASSO_DIR)/src/bot.c $(FIREFLYLASSO_DIR)/tests/test_rules.c
build/host/fireflylasso_rules: $(FIREFLYLASSO_RULES_SRC) $(FIREFLYLASSO_DIR)/src/game.h
	@mkdir -p $(dir $@)
	$(HOST_CC) $(CSTD) $(OPT) $(WARN) -Isdk/include -I$(FIREFLYLASSO_DIR)/src $(FIREFLYLASSO_RULES_SRC) -o $@

fireflylasso-check:
	+$(FIREFLYLASSO_MAKE) host build/host/test_libretro build/host/fireflylasso_test_states build/host/fireflylasso_rules
	./build/host/fireflylasso_rules
	./build/host/test_libretro build/host/fireflylasso_libretro.so 600
	sh $(FIREFLYLASSO_DIR)/tests/smoke_test.sh build/host/fireflylasso_headless build
	sh $(FIREFLYLASSO_DIR)/tests/touch_test.sh build/host/fireflylasso_headless build "$(WIDTHS)"
	sh $(FIREFLYLASSO_DIR)/tests/ui_test.sh build/host/fireflylasso_headless build/fireflylasso-ui
	sh $(FIREFLYLASSO_DIR)/tests/state_test.sh build/host/fireflylasso_test_states build/states
	$(PYTHON) tools/state_audit.py --game fireflylasso build/host/fireflylasso_test_states $(FIREFLYLASSO_OBJ_HOST)
	set -e; for w in $(WIDTHS); do echo "== widescreen: $$w x 240"; \
	    a=$$(case $$w in 427) echo 16:9;; 520) echo Wide;; esac); \
	    [ -z "$$a" ] || ./build/host/test_libretro build/host/fireflylasso_libretro.so 600 $$a $$w; \
	    RS_WIDTH=$$w sh $(FIREFLYLASSO_DIR)/tests/smoke_test.sh build/host/fireflylasso_headless build/w$$w; \
	    RS_WIDTH=$$w sh $(FIREFLYLASSO_DIR)/tests/ui_test.sh build/host/fireflylasso_headless build/fireflylasso-ui-$$w; \
	    RS_WIDTH=$$w sh $(FIREFLYLASSO_DIR)/tests/state_test.sh build/host/fireflylasso_test_states build/states-$$w; \
	    for o in 320 $(WIDTHS); do [ $$o = $$w ] || ./build/host/fireflylasso_test_states --width $$o --opt bot=1 --opt ready=1 \
	        --input build/states-$$w/fireflylasso-run.input --resume build/states-$$w/fireflylasso-run --any-width | grep -q "all passed" \
	        || { echo "FAIL a state saved at $$w does not load at $$o"; exit 1; }; done; \
	    echo "  ok   a state saved at $$w loads at the other widths"; \
	done

fireflylasso-screenshots:
	+$(FIREFLYLASSO_MAKE) build/host/fireflylasso_headless
	sh $(FIREFLYLASSO_DIR)/tests/ui_test.sh build/host/fireflylasso_headless $(FIREFLYLASSO_DIR)/docs/screenshots 2

fireflylasso-art:
	$(PYTHON) $(FIREFLYLASSO_DIR)/tools/make_art.py
