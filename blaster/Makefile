# the Genesis Blaster probe: ../writeprobe's start-up, screen and 68000 loop, with this folder's main.c and bl.c
#   make ROOTDIR=/opt/toolchains/sega PACK_NONCE=0x1234   -> build/probe.32x (512 KB: bank 0)
ROOTDIR ?= /opt/toolchains/sega
WP       = ../writeprobe
SH       = $(ROOTDIR)/sh-elf/bin/sh-elf-
MD       = $(ROOTDIR)/m68k-elf/bin/m68k-elf-
B        = build
PACK_NONCE ?= 0x1234
CC_VER  := $(shell $(SH)gcc -dumpversion)
SHFLAGS  = -D__32X__ -m2 -mb -O2 -Wall -Wno-unused-function -c -fomit-frame-pointer -std=gnu99 -DPACK_NONCE=$(PACK_NONCE) \
           -I$(WP)/src -I$(ROOTDIR)/sh-elf/include -I$(ROOTDIR)/sh-elf/sh-elf/include
LIBS     = -L$(ROOTDIR)/sh-elf/lib -L$(ROOTDIR)/sh-elf/lib/gcc/sh-elf/$(CC_VER) -L$(ROOTDIR)/sh-elf/sh-elf/lib -lc -lgcc -lgcc-Os-4-200 -lnosys
MDFLAGS  = -m68000 -Wall -O1 -c -fomit-frame-pointer -ffreestanding -fno-builtin -fno-jump-tables
MDOBJS   = $(B)/md_crt0.o $(B)/md_main.o $(B)/md_kos.o $(B)/md_cd.o $(B)/bl_ram.o

$(B)/probe.32x: $(B)/probe.elf
	$(SH)objcopy -O binary $< $(B)/temp.bin
	dd if=$(B)/temp.bin of=$@ bs=512K conv=sync status=none
$(B)/probe.elf: $(B)/src-md/m68k.bin $(B)/crt0.o $(B)/main.o
	$(SH)gcc -T $(WP)/probe.ld -Wl,-Map=$(B)/output.map -nostdlib $(B)/crt0.o $(B)/main.o $(LIBS) -o $@
	@$(SH)nm $@ | grep -E ' _(main|secondary|font8x8|md_park|__udivsi3|verify_range)$$' | grep -v '^06' && { echo "*** part of the program is still in the cart"; rm -f $@; exit 1; } || true
$(B)/crt0.o: $(WP)/src/crt0.s $(B)/src-md/m68k.bin
	$(SH)as --big -I$(B) -o $@ $<
$(B)/main.o: src/main.c $(WP)/src/frame.h
	$(SH)gcc $(SHFLAGS) -o $@ $<
$(B)/src-md/m68k.bin: $(MDOBJS)
	$(MD)gcc -T $(ROOTDIR)/ldscripts/mars-md.ld -Wl,-Map=$(B)/md.map -Wl,--build-id=none -nostdlib -nostartfiles -Wl,-z,noexecstack $(MDOBJS) -o $(B)/m68k.elf
	mkdir -p $(B)/src-md; $(MD)objcopy -O binary $(B)/m68k.elf $@
$(B)/bl_ram.o: src/bl.c | $(B)
	$(MD)gcc $(MDFLAGS) -o $(B)/bl.o $<
	$(MD)objcopy --rename-section .text=.data --rename-section .rodata=.data --rename-section .rodata.str1.1=.data $(B)/bl.o $@
	@! $(MD)objdump -h $@ | grep -E '^ +[0-9]+ ' | grep -v -E ' \.(data|bss|comment) ' || { echo "*** $@: a section would stay in the cart"; rm -f $@; exit 1; }
$(B)/md_main.o: $(WP)/src-md/main.c | $(B)
	$(MD)gcc $(MDFLAGS) -o $@ $<
$(B)/md_%.o: $(WP)/src-md/%.s | $(B)
	$(MD)as -m68000 --register-prefix-optional -o $@ $<
$(B):
	mkdir -p $@
.PHONY: clean
clean:
	rm -f $(B)/*.o $(B)/*.elf $(B)/*.bin $(B)/*.map $(B)/*.32x $(B)/src-md/m68k.bin
