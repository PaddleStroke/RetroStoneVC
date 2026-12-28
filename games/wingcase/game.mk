# Wingcase (games/wingcase): its make targets, included by the root Makefile.
#
#   make wingcase                host builds: wingcase (SDL2), wingcase_headless, wingcase_libretro.so
#   make wingcase-check          all its tests (the stump's rules and balance, libretro loader, smoke, touch, UI screens, save states, audit,
#                            the whole story by the test player),
#                            at 320 and at each widescreen width of WIDTHS (427 520), and save states across widths
#   make wingcase-dist           dist/windows/Wingcase.exe, dist/libretro/wingcase_libretro.so (+ .armhf.so)
#   make wingcase-windows        only the Windows exe
#   make wingcase-armhf          the libretro core for the RetroStone2 (Cortex-A7)
#   make wingcase-screenshots    games/wingcase/docs/screenshots/
# (the pictures are drawn by tools/art_world.py and tools/art_insects.py while building)
#
# MIT licence, (c) 2026 Pierre-Louis Boyer (8BCraft): games/wingcase/LICENSE; the rules below follow the root Makefile.

WINGCASE_MAKE = $(MAKE) --no-print-directory GAME=wingcase GAME_NAME=Wingcase
WINGCASE_DIR  = games/wingcase
# the house style kit (games/common/src, docs/art-direction.md) is compiled in
HOUSE_UI_wingcase = 1
# widescreen (docs/spec.md "Widescreen"; rs_game.max_width): the checks run at 320 and again at each width of WIDTHS
WIDESCREEN_wingcase = 1

# the texts, the map and the rules of nature are data: a change makes the tables again
ifeq ($(GAME),wingcase)
build/gen/wingcase/assets.c: $(wildcard $(WINGCASE_DIR)/text/*/*.txt $(WINGCASE_DIR)/data/* $(WINGCASE_DIR)/tools/*.py)
endif

.PHONY: wingcase wingcase-check wingcase-windows wingcase-armhf wingcase-dist wingcase-screenshots

wingcase:
	+$(WINGCASE_MAKE) host
wingcase-windows:
	+$(WINGCASE_MAKE) windows
wingcase-armhf:
	+$(WINGCASE_MAKE) armhf
wingcase-dist:
	+$(WINGCASE_MAKE) dist

WINGCASE_OBJ_HOST = $(patsubst %.c,build/host/%.o,$(wildcard $(WINGCASE_DIR)/src/*.c) $(HOUSE_SRC))

# the stump's rules and their balance: show.c with the real tables, no SDK
build/host/wingcase_show: $(WINGCASE_DIR)/src/show.c $(WINGCASE_DIR)/src/show.h $(WINGCASE_DIR)/tests/test_show.c build/gen/wingcase/assets.c
	@mkdir -p $(dir $@)
	$(HOST_CC) $(CSTD) $(OPT) $(WARN) -Isdk/include -Ibuild/gen/wingcase -I$(WINGCASE_DIR)/src $(WINGCASE_DIR)/src/show.c \
	    $(WINGCASE_DIR)/tests/test_show.c build/gen/wingcase/assets.c build/host/librs.a -lm -o $@

# the runner without picture and sound, for the story test: a whole game in about a second
build/host/wingcase_quick: $(WINGCASE_DIR)/tests/nodraw.c $(WINGCASE_OBJ_HOST) build/host/wingcase_headless
	$(HOST_CC) $(CSTD) $(OPT) $(WARN) -Wl,--wrap=ppu_render -Wl,--wrap=apu_render -o $@ $< $(WINGCASE_OBJ_HOST) \
	    build/host/build/gen/wingcase/assets.o build/host/build/gen/wingcase/game_text.o \
	    build/host/sdk/frontends/headless/rs_headless.o build/host/sdk/frontends/common/rs_desktop.o build/host/librs.a -lm

wingcase-check:
	+$(WINGCASE_MAKE) host build/host/test_libretro build/host/wingcase_test_states build/host/wingcase_show build/host/wingcase_quick
	./build/host/wingcase_show
	./build/host/test_libretro build/host/wingcase_libretro.so 600
	sh $(WINGCASE_DIR)/tests/smoke_test.sh build/host/wingcase_headless build
	sh $(WINGCASE_DIR)/tests/touch_test.sh build/host/wingcase_headless build
	sh $(WINGCASE_DIR)/tests/ui_test.sh build/host/wingcase_headless build/wingcase-ui
	sh $(WINGCASE_DIR)/tests/state_test.sh build/host/wingcase_test_states build/states
	$(PYTHON) tools/state_audit.py --game wingcase build/host/wingcase_test_states $(WINGCASE_OBJ_HOST)
	set -e; for w in $(WIDTHS); do echo "== widescreen: $$w x 240"; \
	    a=$$(case $$w in 427) echo 16:9;; 520) echo Wide;; esac); \
	    [ -z "$$a" ] || ./build/host/test_libretro build/host/wingcase_libretro.so 600 $$a $$w; \
	    RS_WIDTH=$$w sh $(WINGCASE_DIR)/tests/smoke_test.sh build/host/wingcase_headless build/w$$w; \
	    RS_WIDTH=$$w sh $(WINGCASE_DIR)/tests/ui_test.sh build/host/wingcase_headless build/wingcase-ui-$$w; \
	    RS_WIDTH=$$w sh $(WINGCASE_DIR)/tests/state_test.sh build/host/wingcase_test_states build/states-$$w; \
	    for o in 320 $(WIDTHS); do [ $$o = $$w ] || ./build/host/wingcase_test_states --width $$o --opt bot=1 --opt seed=5 \
	        --input build/states-$$w/wingcase-run.input --resume build/states-$$w/wingcase-run --any-width | grep -q "all passed" \
	        || { echo "FAIL a state saved at $$w does not load at $$o"; exit 1; }; done; \
	    echo "  ok   a state saved at $$w loads at the other widths"; \
	done
	sh $(WINGCASE_DIR)/tests/story_test.sh build/host/wingcase_quick build

wingcase-screenshots:
	+$(WINGCASE_MAKE) build/host/wingcase_headless
	sh $(WINGCASE_DIR)/tests/ui_test.sh build/host/wingcase_headless $(WINGCASE_DIR)/docs/screenshots 2

