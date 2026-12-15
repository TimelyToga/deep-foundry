# TimTech: Starfall. No runtime package manager or asset build step.
CC = clang
OUT ?= build
OPT ?= -O2
JOBS ?= 8
PKGS := sdl2 freetype2 libpng
CPPFLAGS := $(CPPFLAGS) -Isrc -DSDL_MAIN_HANDLED $(shell pkg-config --cflags $(PKGS))
# Skip dead library search paths inherited from the shell.
LINKFLAGS := $(foreach f,$(LDFLAGS),$(if $(filter -L%,$(f)),$(if $(wildcard $(patsubst -L%,%,$(f))),$(f)),$(f)))
CFLAGS += -std=c11 -Wall -Wextra -Wpedantic -Wno-missing-field-initializers $(OPT) -MMD -MP
ifeq ($(shell uname -s),Darwin)
SDL_PATH := $(shell pkg-config --variable=libdir sdl2)
FT_PATH := $(shell pkg-config --variable=libdir freetype2)
PNG_PATH := $(shell pkg-config --variable=libdir libpng)
LDLIBS := $(LDLIBS) $(SDL_PATH)/libSDL2.a $(FT_PATH)/libfreetype.a $(PNG_PATH)/libpng.a -lbz2 -lz \
          $(filter-out -L% -lSDL2,$(shell pkg-config --static --libs sdl2))
else
LDLIBS := $(LDLIBS) $(shell pkg-config --libs $(PKGS)) -lz -lm -pthread
endif
SOURCES := $(sort $(wildcard src/*.c))
OBJS := $(patsubst src/%.c,$(OUT)/%.o,$(SOURCES))
CHECKS := $(patsubst tests/%.c,$(OUT)/test-%.o,$(wildcard tests/*.c))
ENGINE := $(addprefix $(OUT)/,world.o terrain.o matter.o game.o sim.o catalog.o factory.o production.o dispatch.o save.o sound.o labs.o process_labs.o relay.o drones.o circuit.o annex.o workshop.o belt_world.o procure.o crown.o fieldwork.o port.o helios.o lift.o convoy.o sourcing.o mining_plan.o outpost.o solar.o landmark.o contracts.o lands.o pelagos.o nix.o viridia.o pyra.o nursery.o dawn.o probe.o studies.o boreline.o freight.o service.o gridwatch.o piston_labs.o sorter_labs.o loom_labs.o)
BINARY := $(OUT)/timtech
APP := $(OUT)/TimTech.app
.DEFAULT_GOAL := all
.PHONY: all build run test check balance journey tutorial bench screenshots app clean sanitize verify

all build:
	@$(MAKE) --no-print-directory -j$(JOBS) $(BINARY)

run: all
	$(BINARY) $(ARGS)

$(OUT)/%.o: src/%.c
	@mkdir -p $(OUT)
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@

$(OUT)/test-%.o: tests/%.c
	@mkdir -p $(OUT)
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@

$(BINARY): $(OBJS)
	$(CC) $(LINKFLAGS) $^ $(LDLIBS) -o $@

$(OUT)/check: $(CHECKS) $(ENGINE)
	$(CC) $(LINKFLAGS) $^ $(LDLIBS) -o $@

check:
	@$(MAKE) --no-print-directory -j$(JOBS) $(OUT)/check

test: check
	$(OUT)/check

balance: check
	$(OUT)/check --balance

journey: check
	TIMTECH_JOURNEY=$${TIMTECH_JOURNEY:-full} $(OUT)/check Journey

tutorial: all
	$(BINARY) --tutorial-test
	$(BINARY) --size 1100x700 --tutorial-test
	$(BINARY) --size 1920x1080 --tutorial-test

bench: all
	$(BINARY) --bench

screenshots: all
	mkdir -p $(OUT)/shots
	$(BINARY) --gallery $(OUT)/shots

app: all
	mkdir -p "$(APP)/Contents/MacOS" "$(APP)/Contents/Resources/assets/sprites"
	cp $(BINARY) "$(APP)/Contents/MacOS/TimTech"
	cp tools/Info.plist "$(APP)/Contents/"
	cp -R assets/fonts "$(APP)/Contents/Resources/assets/"
	cp assets/sprites/robot.png assets/sprites/laboratory.png "$(APP)/Contents/Resources/assets/sprites/"
	cp assets/TimTech.icns "$(APP)/Contents/Resources/"
	@if test -f assets/music/01.wav; then mkdir -p "$(APP)/Contents/Resources/assets/music"; \
	    cp assets/music/0[1-5].wav "$(APP)/Contents/Resources/assets/music/"; fi
	codesign --force --sign - "$(APP)"

verify: all test
	$(BINARY) --selftest
	$(BINARY) --size 1100x700 --selftest
	$(BINARY) --size 1100x700 --motion-test
	$(BINARY) --hidden --play --frames 60
	$(BINARY) --hidden --lab 9 --frames 30

sanitize:
	UBSAN_OPTIONS=halt_on_error=1 $(MAKE) OUT=build/sanitize OPT="-O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer" LDFLAGS="-fsanitize=address,undefined" verify

clean:
	rm -f $(OUT)/*.o $(OUT)/*.d $(OUT)/timtech $(OUT)/check

-include $(OBJS:.o=.d) $(CHECKS:.o=.d)

.PHONY: cards icon
cards: all
	$(BINARY) --capture labcatalog assets/sprites/laboratory.png

icon: $(OUT)/app-icon
	mkdir -p $(OUT)/TimTech.iconset
	$(OUT)/app-icon $(OUT)/TimTech.iconset
	iconutil -c icns $(OUT)/TimTech.iconset -o assets/TimTech.icns

$(OUT)/app-icon: tools/app-icon.c $(OUT)/draw.o $(OUT)/sprites.o $(ENGINE)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(LINKFLAGS) $^ $(LDLIBS) -o $@

# Optional recorded score. The default synth and normal builds need no encoder.
.PHONY: music check-music
SCORE_DIR ?= $(OUT)/score-options
music:
	bash tools/score_options/pack.sh "$(SCORE_DIR)"
check-music: $(OUT)/check-music
	$(OUT)/check-music assets
$(OUT)/check-music: tools/score_options/check.c src/sound.c src/sound.h
	@mkdir -p $(OUT)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(LINKFLAGS) $< $(LDLIBS) -o $@
