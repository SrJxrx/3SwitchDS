DEVKITPRO ?= /opt/devkitpro
DEVKITA64 ?= $(DEVKITPRO)/devkitA64
CC := $(DEVKITA64)/bin/aarch64-none-elf-gcc
ARCH := -march=armv8-a+crc+crypto -mtune=cortex-a57 -mtp=soft -fPIE
CFLAGS := -O2 -g -Wall -std=gnu11 $(ARCH) -D__SWITCH__ -I$(DEVKITPRO)/libnx/include -I$(DEVKITPRO)/portlibs/switch/include
LDFLAGS := $(ARCH) -specs=$(DEVKITPRO)/libnx/switch.specs -L$(DEVKITPRO)/libnx/lib -L$(DEVKITPRO)/portlibs/switch/lib
.PHONY: all clean
all: 3SwitchDS.nro
3SwitchDS.elf: main.c ui.c updater.c ui.h updater.h fonts.generated.h
	$(CC) $(CFLAGS) main.c ui.c updater.c $(LDFLAGS) -lcurl -lminizip -ljansson -lz -lnx -o $@
fonts.generated.h: fontgen.py
	python3 fontgen.py
3SwitchDS.nacp: Makefile
	$(DEVKITPRO)/tools/bin/nacptool --create "3SwitchDS Host" "SrJxrx" "0.1.2" $@
3SwitchDS.nro: 3SwitchDS.elf 3SwitchDS.nacp icon.jpg
	$(DEVKITPRO)/tools/bin/elf2nro $< $@ --icon=icon.jpg --nacp=3SwitchDS.nacp
clean:
	rm -f 3SwitchDS.elf 3SwitchDS.nro 3SwitchDS.nacp fonts.generated.h
