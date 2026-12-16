DEVKITPRO ?= /opt/devkitpro
DEVKITARM ?= $(DEVKITPRO)/devkitARM
CC := $(DEVKITARM)/bin/arm-none-eabi-gcc
ARCH := -march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft
CFLAGS := -O2 -g -Wall -std=gnu11 $(ARCH) -D__3DS__ -I$(DEVKITPRO)/libctru/include -I../common
LDFLAGS := $(ARCH) -specs=3dsx.specs -L$(DEVKITPRO)/libctru/lib
.PHONY: all clean
all: DualLinkClient.3dsx DualLinkMVD.3dsx DualLinkFrameTap.3dsx
COMMON := ../common/link.c ../common/net.c ../common/dvr.c ../common/h264.c
DualLinkClient.elf: main.c dvr_probe.c dvr_probe.h $(COMMON) ../common/link.h ../common/dvr.h ../common/h264.h
	$(CC) $(CFLAGS) main.c dvr_probe.c $(COMMON) $(LDFLAGS) -lctru -lm -o $@
DualLinkClient.3dsx: DualLinkClient.elf
	$(DEVKITPRO)/tools/bin/3dsxtool $< $@
DualLinkMVD.elf: mvd_test.c fixture.h ../common/h264.c ../common/h264.h
	$(CC) $(CFLAGS) mvd_test.c ../common/h264.c $(LDFLAGS) -lctru -lm -o $@
DualLinkMVD.3dsx: DualLinkMVD.elf
	$(DEVKITPRO)/tools/bin/3dsxtool $< $@
DualLinkFrameTap.elf: frametap.c panel.h audio_pcm.h host_settings.h ../common/pad.h ../common/sft.c ../common/sft.h ../common/net.c ../common/link.c ../common/link.h ../common/h264.c ../common/h264.h
	$(CC) $(CFLAGS) frametap.c ../common/sft.c ../common/net.c ../common/link.c ../common/h264.c $(LDFLAGS) -lctru -lm -o $@
DualLinkFrameTap.3dsx: DualLinkFrameTap.elf
	$(DEVKITPRO)/tools/bin/3dsxtool $< $@
DualLinkNative.elf: frametap.c updater.c panel.h audio_pcm.h host_settings.h ../common/pad.h version.h cia-build/ca_bundle.h ../common/sft.c ../common/net.c ../common/link.c ../common/h264.c
	$(CC) $(CFLAGS) -DDL_CIA -I$(DEVKITPRO)/portlibs/3ds/include frametap.c updater.c ../common/sft.c ../common/net.c ../common/link.c ../common/h264.c $(LDFLAGS) -L$(DEVKITPRO)/portlibs/3ds/lib -lcurl -lmbedtls -lmbedx509 -lmbedcrypto -lz -lctru -lm -o $@
clean:
	rm -f DualLinkClient.elf DualLinkClient.3dsx DualLinkMVD.elf DualLinkMVD.3dsx DualLinkFrameTap.elf DualLinkFrameTap.3dsx

# Native CIA packaging adds the update client and a build-time CA bundle.

