# Miyoo PocketPip — desktop + device builds
APP_NAME := PocketPip
SRC := \
	src/main.c \
	src/core/input.c \
	src/core/theme.c \
	src/core/gfx.c \
	src/core/date_hijri.c \
	src/core/hijri_events.c \
	src/core/hadith_quotes.c \
	src/core/pray_times.c \
	src/core/storage.c \
	src/core/ui.c \
	src/core/utf8.c \
	src/core/arabic.c \
	src/core/audio.c \
	src/core/vkb.c \
	src/core/timekeep.c \
	src/core/app.c \
	src/screens/screen_time.c \
	src/screens/screen_cal.c \
	src/screens/screen_journal.c \
	src/screens/screen_notes.c \
	src/screens/screen_quests.c \
	src/screens/screen_calc.c \
	src/screens/screen_play.c \
	src/screens/screen_util.c \
	src/screens/screen_system.c

CFLAGS_COMMON := -std=c99 -Wall -Wextra -O2 -Isrc
LIBS := -lSDLmain -lSDL -lm

ifeq ($(OS),Windows_NT)
  TARGET := $(APP_NAME).exe
  LIBS := -mconsole -lSDL -lm -lwinmm -limm32 -lole32 -loleaut32 -lversion -lsetupapi -luser32 -lgdi32
  SDL_DIR ?= third_party/SDL-1.2.15
  CFLAGS_COMMON += -I$(SDL_DIR)/include -I$(SDL_DIR)/include/SDL
  LDFLAGS += -L$(SDL_DIR)/lib
  CC ?= i686-w64-mingw32-gcc
else
  TARGET := $(APP_NAME)
  CFLAGS_COMMON += $(shell sdl-config --cflags 2>/dev/null || pkg-config --cflags sdl 2>/dev/null)
  LIBS += $(shell sdl-config --libs 2>/dev/null || pkg-config --libs sdl 2>/dev/null)
endif

.PHONY: all desktop clean package device dirs

all: desktop

dirs:
	@mkdir -p build dist/PocketPip/data/journal dist/PocketPip/data/notes

desktop: dirs
	$(CC) $(CFLAGS_COMMON) $(SRC) -o build/$(TARGET) $(LDFLAGS) $(LIBS)
	@cp -f build/$(TARGET) dist/PocketPip/$(TARGET) 2>/dev/null || copy /Y build\$(TARGET) dist\PocketPip\$(TARGET)

# Cross-compile with union-miyoomini-toolchain Docker image
# docker pull ghcr.io/shauninman/union-miyoomini-toolchain (or local tag miyoo-toolchain)
DEVICE_CC ?= arm-linux-gnueabihf-gcc
DEVICE_CFLAGS := -std=c99 -Wall -O2 -DMIYOO -Isrc -I/opt/miyoomini-toolchain/usr/arm-linux-gnueabihf/sysroot/usr/include/SDL
DEVICE_LDFLAGS := -L/opt/miyoomini-toolchain/usr/arm-linux-gnueabihf/sysroot/usr/lib -lSDL -lpthread -lm

device: dirs
	docker run --rm -v "$(CURDIR)":/work -w /work shauninman/union-miyoomini-toolchain \
		/bin/bash -lc '$(DEVICE_CC) $(DEVICE_CFLAGS) $(SRC) -o dist/PocketPip/PocketPip $(DEVICE_LDFLAGS)'

package: desktop
	@cp -f dist/PocketPip/config.json dist/PocketPip/config.json
	@echo "Package ready in dist/PocketPip — copy to /mnt/SDCARD/App/PocketPip"

clean:
	rm -rf build/$(TARGET) build/$(APP_NAME) dist/PocketPip/$(TARGET) dist/PocketPip/PocketPip
