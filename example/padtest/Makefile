# make: padtest.self, after the library itself
export PSL1GHT ?= $(PS3DEV)
PREFIX  := $(PS3DEV)/ppu/bin/powerpc64-ps3-elf-
LIBS    := -linput-ps3 -lio -lsysmodule -lsysutil -lrt -llv2 -lm

padtest.self: padtest.elf
	$(PREFIX)strip $< -o stripped.elf
	$(PS3DEV)/bin/sprxlinker stripped.elf
	$(PS3DEV)/bin/fself stripped.elf $@

padtest.elf: main.c ../../lib/libinput-ps3.a
	$(PREFIX)gcc -O2 -mcpu=cell -Wall -I../../include -I$(PSL1GHT)/ppu/include $< -o $@ -L../../lib -L$(PSL1GHT)/ppu/lib $(LIBS)

clean:
	rm -f *.elf *.self
