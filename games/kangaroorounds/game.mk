# Kangaroo Rounds (games/kangaroorounds): its make targets, included by the root Makefile.
#
#   make kangaroorounds                host builds: kangaroorounds (SDL2), kangaroorounds_headless, kangaroorounds_libretro.so
#   make kangaroorounds-check          all its tests (the rules and the balance alone, libretro loader, smoke + bot + determinism,
#                            touch, UI screens, save states and their audit), at 320 and at each widescreen width of WIDTHS (427 520), and save states across widths
#   make kangaroorounds-dist           dist/windows/KangarooRounds.exe, dist/libretro/kangaroorounds_libretro.so (+ .armhf.so)
#   make kangaroorounds-windows        only the Windows exe
#   make kangaroorounds-armhf          the libretro core for the RetroStone2 (Cortex-A7)
#   make kangaroorounds-screenshots    games/kangaroorounds/docs/screenshots/
#   make kangaroorounds-art            redraw the code-drawn art (tools/make_art.py; commit art/)
#
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/kangaroorounds/LICENSE; the rules below follow the root Makefile.

KANGAROOROUNDS_MAKE = $(MAKE) --no-print-directory GAME=kangaroorounds GAME_NAME=KangarooRounds
KANGAROOROUNDS_DIR  = games/kangaroorounds
# the house style kit (games/common/src, docs/art-direction.md) is compiled in
HOUSE_UI_kangaroorounds = 1
# widescreen (docs/spec.md "Widescreen"; rs_game.max_width): the checks run at 320 and again at each width of WIDTHS
WIDESCREEN_kangaroorounds = 1

.PHONY: kangaroorounds kangaroorounds-check kangaroorounds-windows kangaroorounds-armhf kangaroorounds-dist kangaroorounds-screenshots kangaroorounds-art

kangaroorounds:
	+$(KANGAROOROUNDS_MAKE) host
kangaroorounds-windows:
	+$(KANGAROOROUNDS_MAKE) windows
kangaroorounds-armhf:
	+$(KANGAROOROUNDS_MAKE) armhf
kangaroorounds-dist:
	+$(KANGAROOROUNDS_MAKE) dist

KANGAROOROUNDS_OBJ_HOST = $(patsubst %.c,build/host/%.o,$(wildcard $(KANGAROOROUNDS_DIR)/src/*.c) $(HOUSE_SRC))

# the rules' test links play.c, rivals.c and bot.c alone
KANGAROOROUNDS_RULES_SRC = $(addprefix $(KANGAROOROUNDS_DIR)/, src/play.c src/rivals.c src/bot.c tests/test_rules.c)
build/host/kangaroorounds_rules: $(KANGAROOROUNDS_RULES_SRC) $(KANGAROOROUNDS_DIR)/src/game.h
	@mkdir -p $(dir $@)
	$(HOST_CC) $(CSTD) $(OPT) $(WARN) -Isdk/include -Igames/common/src -I$(KANGAROOROUNDS_DIR)/src $(KANGAROOROUNDS_RULES_SRC) -o $@

kangaroorounds-check:
	+$(KANGAROOROUNDS_MAKE) host build/host/test_libretro build/host/kangaroorounds_test_states build/host/kangaroorounds_rules
	./build/host/kangaroorounds_rules
	./build/host/test_libretro build/host/kangaroorounds_libretro.so 600
	sh $(KANGAROOROUNDS_DIR)/tests/smoke_test.sh build/host/kangaroorounds_headless build
	sh $(KANGAROOROUNDS_DIR)/tests/touch_test.sh build/host/kangaroorounds_headless build "$(WIDTHS)"
	sh $(KANGAROOROUNDS_DIR)/tests/ui_test.sh build/host/kangaroorounds_headless build/kangaroorounds-ui
	sh $(KANGAROOROUNDS_DIR)/tests/state_test.sh build/host/kangaroorounds_test_states build/states
	$(PYTHON) tools/state_audit.py --game kangaroorounds build/host/kangaroorounds_test_states $(KANGAROOROUNDS_OBJ_HOST)
	set -e; for w in $(WIDTHS); do echo "== widescreen: $$w x 240"; \
	    a=$$(case $$w in 427) echo 16:9;; 520) echo Wide;; esac); \
	    [ -z "$$a" ] || ./build/host/test_libretro build/host/kangaroorounds_libretro.so 600 $$a $$w; \
	    RS_WIDTH=$$w sh $(KANGAROOROUNDS_DIR)/tests/smoke_test.sh build/host/kangaroorounds_headless build/w$$w; \
	    RS_WIDTH=$$w sh $(KANGAROOROUNDS_DIR)/tests/ui_test.sh build/host/kangaroorounds_headless build/kangaroorounds-ui-$$w; \
	    RS_WIDTH=$$w sh $(KANGAROOROUNDS_DIR)/tests/state_test.sh build/host/kangaroorounds_test_states build/states-$$w; \
	    for o in 320 $(WIDTHS); do [ $$o = $$w ] || ./build/host/kangaroorounds_test_states --width $$o --opt bot=1 --opt ready=1 \
	        --input build/states-$$w/kangaroorounds-run.input --resume build/states-$$w/kangaroorounds-run --any-width | grep -q "all passed" \
	        || { echo "FAIL a state saved at $$w does not load at $$o"; exit 1; }; done; \
	    echo "  ok   a state saved at $$w loads at the other widths"; \
	done

kangaroorounds-screenshots:
	+$(KANGAROOROUNDS_MAKE) build/host/kangaroorounds_headless
	sh $(KANGAROOROUNDS_DIR)/tests/ui_test.sh build/host/kangaroorounds_headless $(KANGAROOROUNDS_DIR)/docs/screenshots 2

kangaroorounds-art:
	$(PYTHON) $(KANGAROOROUNDS_DIR)/tools/make_art.py
