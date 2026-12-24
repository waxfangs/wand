.RECIPEPREFIX = >
CC     ?= gcc
CFLAGS ?= -O2
CFLAGS += -Wall -Wextra -std=gnu99
ifeq ($(shell uname -m),aarch64)
CFLAGS += -mcpu=cortex-a53
endif
SDLCFG ?= sdl2-config
CORE    = scan.c keep.c about.c ports.c view.c gfx.c log.c
HDR     = $(wildcard *.h)

wand: main.c input.c $(CORE) $(HDR)
> $(CC) $(CFLAGS) $(shell $(SDLCFG) --cflags) -o $@ main.c input.c $(CORE) $(shell $(SDLCFG) --libs) -lpthread -lm

# the Brick Pro's own system: copy the Apps folder onto the SD card
trimui: wand
> rm -rf dist && mkdir -p dist/Apps/WAND
> cp -r wand README.txt licenses trimui/launch.sh trimui/config.json trimui/icon.png trimui/controls.cfg dist/Apps/WAND/
> chmod +x dist/Apps/WAND/wand dist/Apps/WAND/launch.sh

# without a Brick (see test/try.c)
try: test/try.c $(CORE) $(HDR)
> $(CC) -g -O1 -fsanitize=address,undefined -Wall -Wextra -std=gnu99 -DWAND_TEST -o $@ test/try.c $(CORE) -lpthread -lm

clean:
> rm -rf wand dist try

.PHONY: trimui clean
