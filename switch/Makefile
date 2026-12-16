DEVKITPRO ?= /opt/devkitpro
DEVKITA64 ?= $(DEVKITPRO)/devkitA64
CC := $(DEVKITA64)/bin/aarch64-none-elf-gcc
ARCH := -march=armv8-a+crc+crypto -mtune=cortex-a57 -mtp=soft -fPIE
CFLAGS := -O2 -g -Wall -ffunction-sections -fdata-sections -std=gnu11 $(ARCH) -D__SWITCH__ -I$(DEVKITPRO)/libnx/include -I../common
LDFLAGS := $(ARCH) -specs=$(DEVKITPRO)/libnx/switch.specs -L$(DEVKITPRO)/libnx/lib
TOOLS := $(DEVKITPRO)/tools/bin
ICON := $(DEVKITPRO)/libnx/default_icon.jpg
.PHONY: all clean
all: DualLinkHost.nro DualLinkBootTest.nro
DualLinkHost.elf: main.c diaglog.h ../common/link.c ../common/net.c ../common/link.h
	$(CC) $(CFLAGS) main.c ../common/link.c ../common/net.c $(LDFLAGS) -lnx -o $@
DualLinkBootTest.elf: boot_test.c diaglog.h
	$(CC) $(CFLAGS) boot_test.c $(LDFLAGS) -lnx -o $@
DualLinkHost.nacp: Makefile
	$(TOOLS)/nacptool --create "DualLink Host" "DualLink" "0.2.4" $@
DualLinkBootTest.nacp: Makefile
	$(TOOLS)/nacptool --create "DualLink Boot Test" "DualLink" "0.2.1" $@
%.nro: %.elf %.nacp
	$(TOOLS)/elf2nro $< $@ --icon=$(ICON) --nacp=$*.nacp
clean:
	rm -f DualLinkHost.elf DualLinkBootTest.elf DualLinkHost.nro DualLinkBootTest.nro DualLinkHost.nacp DualLinkBootTest.nacp
