# x3probe - the Genesis-only X3 probe.  make ROOTDIR=/opt/toolchains/sega PACK_NONCE=0x1234  -> build/x3probe.bin (bank 0)
# build.sh then adds the pattern banks (../x5probe/tools/pad_markers.py, the same nonce)
ROOTDIR ?= /opt/toolchains/sega
PREFIX   = $(ROOTDIR)/m68k-elf/bin/m68k-elf-
PACK_NONCE ?= 0x1234
CFLAGS   = -m68000 -Wall -Wextra -Wno-unused-parameter -O2 -std=gnu99 -fomit-frame-pointer -ffreestanding -fno-builtin \
           -DPACK_NONCE=$(PACK_NONCE) $(EXTRA)
OBJS     = build/head.o build/main.o build/xs.o
XS       = ../x5probe/src-md/xs.c

build/x3probe.bin: build/x3probe.elf
	$(PREFIX)objcopy -O binary $< $@
build/x3probe.elf: $(OBJS) x3probe.ld
	$(PREFIX)gcc -m68000 -T x3probe.ld -Wl,-Map=build/output.map -Wl,--build-id=none -nostdlib -nostartfiles $(OBJS) -lgcc -o $@
	@! $(PREFIX)nm $@ | grep -E ' T (main|sdx_dispatch|__udivsi3|__umodsi3|__mulsi3)$$' | grep -v -i '^00ff' || { echo "*** part of the program is still in the cart"; rm -f $@; exit 1; }
build/head.o: src/head.s | build
	$(PREFIX)as -m68000 -o $@ $<
build/main.o: src/main.c ../x5probe/src/font8x8.h | build
	$(PREFIX)gcc $(CFLAGS) -c -o $@ $<
# the card's side with x5probe's own flags (-O1): its speeds are compared with the X5's
build/xs.o: $(XS) | build
	$(PREFIX)gcc -m68000 -Wall -O1 -fomit-frame-pointer -ffreestanding -fno-builtin -fno-jump-tables -DMDONLY -DX3NAMES -c -o $@ $<
build:
	mkdir -p $@
.PHONY: clean
clean:
	rm -f build/*.o build/*.elf build/*.bin build/*.map
