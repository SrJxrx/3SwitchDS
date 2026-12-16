DEVKITPRO ?= /opt/devkitpro
DEVKITA64 ?= $(DEVKITPRO)/devkitA64
CC := $(DEVKITA64)/bin/aarch64-none-elf-gcc
ARCH := -march=armv8-a+crc+crypto -mtune=cortex-a57 -mtp=soft -fPIE
CFLAGS := -O2 -g -Wall -std=gnu11 $(ARCH) -D__SWITCH__ -I$(DEVKITPRO)/libnx/include
LDFLAGS := $(ARCH) -specs=$(DEVKITPRO)/libnx/switch.specs -L$(DEVKITPRO)/libnx/lib
.PHONY: all clean
all: 3SwitchDS.nro
3SwitchDS.elf: main.c
	$(CC) $(CFLAGS) $< $(LDFLAGS) -lnx -o $@
3SwitchDS.nacp:
	$(DEVKITPRO)/tools/bin/nacptool --create "3SwitchDS Host" "SrJxrx" "0.1.0" $@
3SwitchDS.nro: 3SwitchDS.elf 3SwitchDS.nacp icon.jpg
	$(DEVKITPRO)/tools/bin/elf2nro $< $@ --icon=icon.jpg --nacp=3SwitchDS.nacp
clean:
	rm -f 3SwitchDS.elf 3SwitchDS.nro 3SwitchDS.nacp
