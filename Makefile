.PHONY: test switch 3ds clean
CC ?= cc
CFLAGS ?= -O2 -Wall -Wextra -Werror -std=c11
build/test: common/link.c common/net.c common/link.h tests/test.c
	mkdir -p build
	$(CC) $(CFLAGS) -Icommon common/link.c common/net.c tests/test.c -pthread -o $@
build/test_video: tests/test_video.c common/dvr.c common/h264.c common/net.c common/link.c common/dvr.h common/h264.h
	mkdir -p build
	$(CC) $(CFLAGS) -Icommon common/link.c common/net.c common/dvr.c common/h264.c tests/test_video.c -pthread -o $@
build/test_sft: tests/test_sft.c common/sft.c common/sft.h common/net.c common/link.c common/link.h
	mkdir -p build
	$(CC) $(CFLAGS) -Icommon common/sft.c common/net.c common/link.c tests/test_sft.c -pthread -o $@
test: build/test build/test_video build/test_sft
	./build/test
	./build/test_video
	./build/test_sft
switch:
	$(MAKE) -C switch
3ds:
	$(MAKE) -C 3ds
clean:
	rm -rf build
