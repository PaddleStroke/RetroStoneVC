# Toucan Tempo (games/toucantempo): its make targets, included by the root Makefile.
#
#   make toucantempo                host builds: toucantempo (SDL2), toucantempo_headless, toucantempo_libretro.so
#   make toucantempo-check          all its tests (the rules and the balance alone, the beat against the sound over 12 minutes, a player who sees only the picture, libretro loader, smoke + bot + determinism,
#                            touch, UI screens, save states and their audit), at 320 and at each widescreen width of WIDTHS (427 520), and save states across widths
#   make toucantempo-dist           dist/windows/ToucanTempo.exe, dist/libretro/toucantempo_libretro.so (+ .armhf.so)
#   make toucantempo-windows        only the Windows exe
#   make toucantempo-armhf          the libretro core for the RetroStone2 (Cortex-A7)
#   make toucantempo-screenshots    games/toucantempo/docs/screenshots/
#   make toucantempo-art            redraw the code-drawn art (tools/make_art.py; commit art/)
#
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/toucantempo/LICENSE; the rules below follow the root Makefile.

TOUCANTEMPO_MAKE = $(MAKE) --no-print-directory GAME=toucantempo GAME_NAME=ToucanTempo
TOUCANTEMPO_DIR  = games/toucantempo
# the house style kit (games/common/src, docs/art-direction.md) is compiled in
HOUSE_UI_toucantempo = 1
# widescreen (docs/spec.md "Widescreen"; rs_game.max_width): the checks run at 320 and again at each width of WIDTHS
WIDESCREEN_toucantempo = 1

.PHONY: toucantempo toucantempo-check toucantempo-windows toucantempo-armhf toucantempo-dist toucantempo-screenshots toucantempo-art

toucantempo:
	+$(TOUCANTEMPO_MAKE) host
toucantempo-windows:
	+$(TOUCANTEMPO_MAKE) windows
toucantempo-armhf:
	+$(TOUCANTEMPO_MAKE) armhf
toucantempo-dist:
	+$(TOUCANTEMPO_MAKE) dist

TOUCANTEMPO_OBJ_HOST = $(patsubst %.c,build/host/%.o,$(wildcard $(TOUCANTEMPO_DIR)/src/*.c) $(HOUSE_SRC))

# the rules' test links play.c and bot.c alone (song.h: the song's table, made with the assets)
TOUCANTEMPO_RULES_SRC = $(TOUCANTEMPO_DIR)/src/play.c $(TOUCANTEMPO_DIR)/src/bot.c $(TOUCANTEMPO_DIR)/tests/test_rules.c
build/host/toucantempo_rules: $(TOUCANTEMPO_RULES_SRC) $(TOUCANTEMPO_DIR)/src/game.h build/gen/toucantempo/assets.c
	@mkdir -p $(dir $@)
	$(HOST_CC) $(CSTD) $(OPT) $(WARN) -Isdk/include -I$(TOUCANTEMPO_DIR)/src -Ibuild/gen/toucantempo $(TOUCANTEMPO_RULES_SRC) -o $@
# the sync test links the whole game, like the state tests
build/host/toucantempo_sync: $(TOUCANTEMPO_DIR)/tests/test_sync.c $(TOUCANTEMPO_OBJ_HOST) build/host/build/gen/toucantempo/assets.o \
                             build/host/sdk/frontends/common/rs_desktop.o build/host/librs.a
	$(HOST_CC) $(CSTD) $(OPT) $(WARN) -Isdk/include -Isdk/frontends/common -I$(TOUCANTEMPO_DIR)/src -Ibuild/gen/toucantempo $^ -o $@ -lm

# ... and so does the player that sees only the picture
build/host/toucantempo_eyes: $(TOUCANTEMPO_DIR)/tests/test_eyes.c $(TOUCANTEMPO_OBJ_HOST) build/host/build/gen/toucantempo/assets.o \
                             build/host/sdk/frontends/common/rs_desktop.o build/host/librs.a
	$(HOST_CC) $(CSTD) $(OPT) $(WARN) -Isdk/include -Isdk/frontends/common -I$(TOUCANTEMPO_DIR)/src -Ibuild/gen/toucantempo $^ -o $@ -lm

toucantempo-check:
	+$(TOUCANTEMPO_MAKE) host build/host/test_libretro build/host/toucantempo_test_states build/host/toucantempo_rules build/host/toucantempo_sync \
	                     build/host/toucantempo_eyes
	./build/host/toucantempo_rules
	./build/host/toucantempo_sync
	./build/host/toucantempo_eyes
	./build/host/test_libretro build/host/toucantempo_libretro.so 600
	sh $(TOUCANTEMPO_DIR)/tests/smoke_test.sh build/host/toucantempo_headless build
	sh $(TOUCANTEMPO_DIR)/tests/touch_test.sh build/host/toucantempo_headless build "$(WIDTHS)"
	sh $(TOUCANTEMPO_DIR)/tests/ui_test.sh build/host/toucantempo_headless build/toucantempo-ui
	sh $(TOUCANTEMPO_DIR)/tests/state_test.sh build/host/toucantempo_test_states build/states
	$(PYTHON) tools/state_audit.py --game toucantempo build/host/toucantempo_test_states $(TOUCANTEMPO_OBJ_HOST)
	set -e; for w in $(WIDTHS); do echo "== widescreen: $$w x 240"; \
	    a=$$(case $$w in 427) echo 16:9;; 520) echo Wide;; esac); \
	    [ -z "$$a" ] || ./build/host/test_libretro build/host/toucantempo_libretro.so 600 $$a $$w; \
	    RS_WIDTH=$$w sh $(TOUCANTEMPO_DIR)/tests/smoke_test.sh build/host/toucantempo_headless build/w$$w; \
	    RS_WIDTH=$$w sh $(TOUCANTEMPO_DIR)/tests/ui_test.sh build/host/toucantempo_headless build/toucantempo-ui-$$w; \
	    RS_WIDTH=$$w sh $(TOUCANTEMPO_DIR)/tests/state_test.sh build/host/toucantempo_test_states build/states-$$w; \
	    for o in 320 $(WIDTHS); do [ $$o = $$w ] || ./build/host/toucantempo_test_states --width $$o --opt bot=1 --opt ready=1 \
	        --input build/states-$$w/toucantempo-run.input --resume build/states-$$w/toucantempo-run --any-width | grep -q "all passed" \
	        || { echo "FAIL a state saved at $$w does not load at $$o"; exit 1; }; done; \
	    echo "  ok   a state saved at $$w loads at the other widths"; \
	done

toucantempo-screenshots:
	+$(TOUCANTEMPO_MAKE) build/host/toucantempo_headless
	sh $(TOUCANTEMPO_DIR)/tests/ui_test.sh build/host/toucantempo_headless $(TOUCANTEMPO_DIR)/docs/screenshots 2

toucantempo-art:
	$(PYTHON) $(TOUCANTEMPO_DIR)/tools/make_art.py
