# Tortoise Shells (games/tortoiseshells): its make targets, included by the root Makefile.
#
#   make tortoiseshells                host builds: tortoiseshells (SDL2), tortoiseshells_headless, tortoiseshells_libretro.so
#   make tortoiseshells-check          all its tests (the rules and the balance alone, libretro loader, smoke + bot + determinism,
#                            touch, UI screens, save states and their audit), at 320 and at each widescreen width of WIDTHS (427 520), and save states across widths
#   make tortoiseshells-dist           dist/windows/TortoiseShells.exe, dist/libretro/tortoiseshells_libretro.so (+ .armhf.so)
#   make tortoiseshells-windows        only the Windows exe
#   make tortoiseshells-armhf          the libretro core for the RetroStone2 (Cortex-A7)
#   make tortoiseshells-screenshots    games/tortoiseshells/docs/screenshots/
#   make tortoiseshells-art            redraw the code-drawn art (tools/make_art.py; commit art/)
#
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/tortoiseshells/LICENSE; the rules below follow the root Makefile.

TORTOISESHELLS_MAKE = $(MAKE) --no-print-directory GAME=tortoiseshells GAME_NAME=TortoiseShells
TORTOISESHELLS_DIR  = games/tortoiseshells
# the house style kit (games/common/src, docs/art-direction.md) is compiled in
HOUSE_UI_tortoiseshells = 1
# widescreen (docs/spec.md "Widescreen"; rs_game.max_width): the checks run at 320 and again at each width of WIDTHS
WIDESCREEN_tortoiseshells = 1

.PHONY: tortoiseshells tortoiseshells-check tortoiseshells-windows tortoiseshells-armhf tortoiseshells-dist tortoiseshells-screenshots tortoiseshells-art

tortoiseshells:
	+$(TORTOISESHELLS_MAKE) host
tortoiseshells-windows:
	+$(TORTOISESHELLS_MAKE) windows
tortoiseshells-armhf:
	+$(TORTOISESHELLS_MAKE) armhf
tortoiseshells-dist:
	+$(TORTOISESHELLS_MAKE) dist

TORTOISESHELLS_OBJ_HOST = $(patsubst %.c,build/host/%.o,$(wildcard $(TORTOISESHELLS_DIR)/src/*.c) $(HOUSE_SRC))

# the rules' test links the rules, the gardens and the bot alone
TORTOISESHELLS_RULES_SRC = $(TORTOISESHELLS_DIR)/src/play.c $(TORTOISESHELLS_DIR)/src/gardens.c $(TORTOISESHELLS_DIR)/src/bot.c \
	$(TORTOISESHELLS_DIR)/tests/test_rules.c
build/host/tortoiseshells_rules: $(TORTOISESHELLS_RULES_SRC) $(TORTOISESHELLS_DIR)/src/game.h
	@mkdir -p $(dir $@)
	$(HOST_CC) $(CSTD) $(OPT) $(WARN) -Isdk/include -Igames/common/src -I$(TORTOISESHELLS_DIR)/src $(TORTOISESHELLS_RULES_SRC) -o $@

tortoiseshells-check:
	+$(TORTOISESHELLS_MAKE) host build/host/test_libretro build/host/tortoiseshells_test_states build/host/tortoiseshells_rules
	./build/host/tortoiseshells_rules
	./build/host/test_libretro build/host/tortoiseshells_libretro.so 600
	sh $(TORTOISESHELLS_DIR)/tests/smoke_test.sh build/host/tortoiseshells_headless build
	sh $(TORTOISESHELLS_DIR)/tests/touch_test.sh build/host/tortoiseshells_headless build "$(WIDTHS)"
	sh $(TORTOISESHELLS_DIR)/tests/ui_test.sh build/host/tortoiseshells_headless build/tortoiseshells-ui
	sh $(TORTOISESHELLS_DIR)/tests/state_test.sh build/host/tortoiseshells_test_states build/states
	$(PYTHON) tools/state_audit.py --game tortoiseshells build/host/tortoiseshells_test_states $(TORTOISESHELLS_OBJ_HOST)
	set -e; for w in $(WIDTHS); do echo "== widescreen: $$w x 240"; \
	    a=$$(case $$w in 427) echo 16:9;; 520) echo Wide;; esac); \
	    [ -z "$$a" ] || ./build/host/test_libretro build/host/tortoiseshells_libretro.so 600 $$a $$w; \
	    RS_WIDTH=$$w sh $(TORTOISESHELLS_DIR)/tests/smoke_test.sh build/host/tortoiseshells_headless build/w$$w; \
	    RS_WIDTH=$$w sh $(TORTOISESHELLS_DIR)/tests/ui_test.sh build/host/tortoiseshells_headless build/tortoiseshells-ui-$$w; \
	    RS_WIDTH=$$w sh $(TORTOISESHELLS_DIR)/tests/state_test.sh build/host/tortoiseshells_test_states build/states-$$w; \
	    for o in 320 $(WIDTHS); do [ $$o = $$w ] || ./build/host/tortoiseshells_test_states --width $$o --opt bot=1 --opt ready=1 \
	        --input build/states-$$w/tortoiseshells-run.input --resume build/states-$$w/tortoiseshells-run --any-width | grep -q "all passed" \
	        || { echo "FAIL a state saved at $$w does not load at $$o"; exit 1; }; done; \
	    echo "  ok   a state saved at $$w loads at the other widths"; \
	done

tortoiseshells-screenshots:
	+$(TORTOISESHELLS_MAKE) build/host/tortoiseshells_headless
	sh $(TORTOISESHELLS_DIR)/tests/ui_test.sh build/host/tortoiseshells_headless $(TORTOISESHELLS_DIR)/docs/screenshots 2

tortoiseshells-art:
	$(PYTHON) $(TORTOISESHELLS_DIR)/tools/make_art.py
