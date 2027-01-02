CC         ?= gcc
CFLAGS     ?= -std=c99 -Wall -Wextra -Werror -Wpedantic -O2
ENGINE_DIR ?= $(if $(wildcard ../monokernel-iso/core/monokernel.c),../monokernel-iso,../iso-engine)

CORE_SRC   := $(ENGINE_DIR)/core/monokernel.c
REN_SRC    := $(ENGINE_DIR)/render/renderer_gles3.c
GAME_SRC   := src/game.c src/roster.c
APP_SRC    := src/audio.c src/hud_gl.c src/main.c

INCS       := -I$(ENGINE_DIR)/core -I$(ENGINE_DIR)/render -Isrc
APP_LIBS   := -lSDL2 -lEGL -lGLESv2 -lm -lpthread

.PHONY: all test shots bench clean

all: build/test_bastion build/test_touch build/bastion_td

build:
	mkdir -p build

build/test_bastion: $(CORE_SRC) $(GAME_SRC) tests/test_bastion.c src/game.h src/roster.h | build
	$(CC) $(CFLAGS) $(INCS) $(CORE_SRC) $(GAME_SRC) tests/test_bastion.c -o $@ -lm

build/test_touch: $(CORE_SRC) $(REN_SRC) $(GAME_SRC) src/hud_gl.c tests/test_touch.c src/game.h src/roster.h src/hud_gl.h | build
	$(CC) $(CFLAGS) $(INCS) $(CORE_SRC) $(REN_SRC) $(GAME_SRC) src/hud_gl.c tests/test_touch.c -o $@ $(APP_LIBS)

build/bastion_td: $(CORE_SRC) $(REN_SRC) $(GAME_SRC) $(APP_SRC) src/game.h src/roster.h src/audio.h src/hud_gl.h src/input_util.h | build
	$(CC) $(CFLAGS) $(INCS) $(CORE_SRC) $(REN_SRC) $(GAME_SRC) $(APP_SRC) -o $@ $(APP_LIBS)

test: build/test_bastion build/test_touch
	./build/test_bastion
	./build/test_touch

shots: build/bastion_td
	LIBGL_ALWAYS_SOFTWARE=1 ./build/bastion_td --headless --shots build --size 960x540

bench: build/bastion_td
	./build/bastion_td --headless --bench --size 1920x1080

clean:
	rm -rf build
