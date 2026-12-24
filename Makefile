.RECIPEPREFIX = >
CC     ?= gcc
CFLAGS ?= -O2
CFLAGS += -Wall -Wextra -std=gnu99 -D_GNU_SOURCE
ifeq ($(shell uname -m),aarch64)
CFLAGS += -mcpu=cortex-a53
endif
SDLCFG ?= sdl2-config
CORE    = scan.c keep.c about.c sound.c names.c net.c qr.c ports.c view.c gfx.c log.c
APP     = main.c input.c play.c live.c battery.c linemix.c volkeys.c light.c
# names over Wi-Fi: Mbed TLS goes inside the app (make TLS=1)
ifdef TLS
CFLAGS += -DWITH_TLS
TLSLIB  = -Wl,-Bstatic -lmbedtls -lmbedx509 -lmbedcrypto -Wl,-Bdynamic
endif
HDR     = $(wildcard *.h)

wand: $(APP) $(CORE) $(HDR)
> $(CC) $(CFLAGS) $(shell $(SDLCFG) --cflags) -o $@ $(APP) $(CORE) $(shell $(SDLCFG) --libs) $(TLSLIB) -lpthread -lm

# the Brick Pro's own system: copy the Apps folder onto the SD card
trimui: wand
> rm -rf dist && mkdir -p dist/Apps/WAND
> cp -r wand README.txt licenses trimui/launch.sh trimui/sound.sh trimui/config.json trimui/icon.png trimui/controls.cfg dist/Apps/WAND/
> cp /etc/ssl/certs/ca-certificates.crt dist/Apps/WAND/certs.pem
> chmod +x dist/Apps/WAND/wand dist/Apps/WAND/launch.sh

# without a Brick (see test/try.c)
try: test/try.c $(CORE) $(HDR)
> $(CC) -g -O1 -fsanitize=address,undefined -Wall -Wextra -std=gnu99 -D_GNU_SOURCE -DWAND_TEST -o $@ test/try.c $(CORE) -lpthread -lm

# do the lists still answer? (needs the internet)
ask: test/ask.c names.c net.c keep.c about.c log.c $(HDR)
> $(CC) $(CFLAGS) -o $@ test/ask.c names.c net.c keep.c about.c log.c $(TLSLIB) -lpthread

trysound: test/sound.c sound.c live.c about.c $(HDR)
> $(CC) -g -O2 -fsanitize=address,undefined -Wall -Wextra -std=gnu99 -D_GNU_SOURCE -o $@ test/sound.c sound.c live.c about.c -lm

clean:
> rm -rf wand dist try trysound ask rehearse

.PHONY: trimui clean

# the whole app with everything around it pretended (test/rehearsal)
rehearse: $(APP) $(CORE) $(HDR) test/rehearsal/run.c
> $(CC) -g -O1 -fsanitize=address,undefined -Wall -Wextra -std=gnu99 -D_GNU_SOURCE -DWAND_TEST -Itest/rehearsal -o $@ $(filter-out input.c,$(APP)) $(filter-out net.c,$(CORE)) test/rehearsal/run.c -lpthread -lm
