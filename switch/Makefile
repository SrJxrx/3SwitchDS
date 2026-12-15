DEVKITPRO ?= /opt/devkitpro
DEVKITA64 ?= $(DEVKITPRO)/devkitA64
CC := $(DEVKITA64)/bin/aarch64-none-elf-gcc
ARCH := -march=armv8-a+crc+crypto -mtune=cortex-a57 -mtp=soft -fPIE
CFLAGS := -O2 -g -Wall -std=gnu11 $(ARCH) -D__SWITCH__ -I$(DEVKITPRO)/libnx/include -I../common
LDFLAGS := $(ARCH) -specs=$(DEVKITPRO)/libnx/switch.specs -L$(DEVKITPRO)/libnx/lib
.PHONY: all clean
all: DualLinkHost.nro
DualLinkHost.elf: main.c ../common/link.c ../common/net.c ../common/link.h
	$(CC) $(CFLAGS) main.c ../common/link.c ../common/net.c $(LDFLAGS) -lnx -o $@
DualLinkHost.nro: DualLinkHost.elf
	$(DEVKITPRO)/tools/bin/elf2nro $< $@
clean:
	rm -f DualLinkHost.elf DualLinkHost.nro
