# Bunny Bedlam (games/mazeherd): its make targets, included by the root Makefile.
#
#   make mazeherd                host builds: mazeherd (SDL2), mazeherd_headless, mazeherd_libretro.so
#   make mazeherd-check          all its tests (the rules, libretro loader, smoke + bot + determinism, touch, UI screens, save states, audit),
#                            at 320 and at each widescreen width of WIDTHS (427 520), and save states across widths
#   make mazeherd-dist           dist/windows/BunnyBedlam.exe, dist/libretro/mazeherd_libretro.so (+ .armhf.so)
#   make mazeherd-windows        only the Windows exe
#   make mazeherd-armhf          the libretro core for the RetroStone2 (Cortex-A7)
#   make mazeherd-screenshots    games/mazeherd/docs/screenshots/
#   make mazeherd-art            redraw the code-drawn art (tools/make_art.py; commit art/)
#
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/mazeherd/LICENSE; the rules below follow the root Makefile.

MAZEHERD_MAKE = $(MAKE) --no-print-directory GAME=mazeherd GAME_NAME=BunnyBedlam
MAZEHERD_DIR  = games/mazeherd
# the house style kit (games/common/src, docs/art-direction.md) is compiled in
HOUSE_UI_mazeherd = 1
# widescreen (docs/spec.md "Widescreen"; rs_game.max_width): the checks run at 320 and again at each width of WIDTHS
WIDESCREEN_mazeherd = 1

.PHONY: mazeherd mazeherd-check mazeherd-windows mazeherd-armhf mazeherd-dist mazeherd-screenshots mazeherd-art

mazeherd:
	+$(MAZEHERD_MAKE) host
mazeherd-windows:
	+$(MAZEHERD_MAKE) windows
mazeherd-armhf:
	+$(MAZEHERD_MAKE) armhf
mazeherd-dist:
	+$(MAZEHERD_MAKE) dist

MAZEHERD_OBJ_HOST = $(patsubst %.c,build/host/%.o,$(wildcard $(MAZEHERD_DIR)/src/*.c) $(HOUSE_SRC))

# the rules' test links the rules alone; --bots N prints the balance (DESIGN.md)
MAZEHERD_RULES_SRC = $(addprefix $(MAZEHERD_DIR)/src/,rules.c field.c garden.c brain.c) $(MAZEHERD_DIR)/tests/test_rules.c
build/host/mazeherd_rules: $(MAZEHERD_RULES_SRC) $(MAZEHERD_DIR)/src/rules.h
	@mkdir -p $(dir $@)
	$(HOST_CC) $(CSTD) $(OPT) $(WARN) -Isdk/include -I$(MAZEHERD_DIR)/src $(MAZEHERD_RULES_SRC) -o $@

mazeherd-check:
	+$(MAZEHERD_MAKE) host build/host/test_libretro build/host/mazeherd_test_states build/host/mazeherd_rules
	./build/host/mazeherd_rules
	./build/host/test_libretro build/host/mazeherd_libretro.so 600
	sh $(MAZEHERD_DIR)/tests/smoke_test.sh build/host/mazeherd_headless build
	sh $(MAZEHERD_DIR)/tests/touch_test.sh build/host/mazeherd_headless build "$(WIDTHS)"
	sh $(MAZEHERD_DIR)/tests/ui_test.sh build/host/mazeherd_headless build/mazeherd-ui
	sh $(MAZEHERD_DIR)/tests/state_test.sh build/host/mazeherd_test_states build/states
	$(PYTHON) tools/state_audit.py --game mazeherd build/host/mazeherd_test_states $(MAZEHERD_OBJ_HOST)
	set -e; for w in $(WIDTHS); do echo "== widescreen: $$w x 240"; \
	    a=$$(case $$w in 427) echo 16:9;; 520) echo Wide;; esac); \
	    [ -z "$$a" ] || ./build/host/test_libretro build/host/mazeherd_libretro.so 600 $$a $$w; \
	    RS_WIDTH=$$w sh $(MAZEHERD_DIR)/tests/smoke_test.sh build/host/mazeherd_headless build/w$$w; \
	    RS_WIDTH=$$w sh $(MAZEHERD_DIR)/tests/ui_test.sh build/host/mazeherd_headless build/mazeherd-ui-$$w; \
	    RS_WIDTH=$$w sh $(MAZEHERD_DIR)/tests/state_test.sh build/host/mazeherd_test_states build/states-$$w; \
	    for o in 320 $(WIDTHS); do [ $$o = $$w ] || ./build/host/mazeherd_test_states --width $$o --opt bot=1 --opt ready=1 \
	        --input build/states-$$w/mazeherd-run.input --resume build/states-$$w/mazeherd-run --any-width | grep -q "all passed" \
	        || { echo "FAIL a state saved at $$w does not load at $$o"; exit 1; }; done; \
	    echo "  ok   a state saved at $$w loads at the other widths"; \
	done

mazeherd-screenshots:
	+$(MAZEHERD_MAKE) build/host/mazeherd_headless
	sh $(MAZEHERD_DIR)/tests/ui_test.sh build/host/mazeherd_headless $(MAZEHERD_DIR)/docs/screenshots 2

mazeherd-art:
	$(PYTHON) $(MAZEHERD_DIR)/tools/make_art.py
