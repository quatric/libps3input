# libps3input: make (needs PS3DEV and PSL1GHT), make install, make test (host), make padtest
CC_HOST ?= cc
ifneq ($(MAKECMDGOALS),test)
ifeq ($(strip $(PS3DEV)),)
$(error "Please set PS3DEV in your environment. export PS3DEV=<path to>/ps3dev")
endif
endif
PSL1GHT ?= $(PS3DEV)

PREFIX  := $(PS3DEV)/ppu/bin/powerpc64-ps3-elf-
CC      := $(PREFIX)gcc
AR      := $(PREFIX)ar
CFLAGS  := -O2 -mcpu=cell -Wall -Wextra -ffunction-sections -fdata-sections -Iinclude -I$(PSL1GHT)/ppu/include

SRCS    := $(wildcard source/*.c)
OBJS    := $(SRCS:source/%.c=build/%.o)
LIB     := lib/libinput-ps3.a

all: $(LIB)

$(LIB): $(OBJS)
	@mkdir -p lib
	@rm -f $@
	$(AR) rcs $@ $^

build/%.o: source/%.c source/libinput_internal.h include/input_ps3.h Makefile
	@mkdir -p build
	$(CC) $(CFLAGS) -c $< -o $@

install: $(LIB)
	@mkdir -p $(PS3DEV)/portlibs/ppu/include $(PS3DEV)/portlibs/ppu/lib
	cp include/input_ps3.h $(PS3DEV)/portlibs/ppu/include/
	cp $(LIB) $(PS3DEV)/portlibs/ppu/lib/

padtest: $(LIB)
	$(MAKE) -C example/padtest

test:
	@mkdir -p build
	$(CC_HOST) -std=gnu11 -Wall -Wextra -Iinclude tests/decode_test.c source/libinput_decode.c -lm -o build/decode_test
	./build/decode_test

clean:
	rm -rf build lib
	@$(MAKE) --no-print-directory -C example/padtest clean

.PHONY: all install padtest test clean
