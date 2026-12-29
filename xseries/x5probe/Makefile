# x5probe - the Mega EverDrive X5 probe
#   make ROOTDIR=/opt/toolchains/sega PACK_NONCE=0x1234 [PROBE=B|C]   -> x5probe.32x (512 KB: bank 0)
#   build.sh then adds the pattern banks with tools/pad_markers.py (the same nonce)
ROOTDIR ?= /opt/toolchains/sega
SHROOT  ?= $(ROOTDIR)
MDROOT  ?= $(ROOTDIR)
PROBE   ?= A

TARGET  = x5probe
BUILD   = build

SHPREFIX = $(SHROOT)/sh-elf/bin/sh-elf-
SHCC     = $(SHPREFIX)gcc
SHAS     = $(SHPREFIX)as
SHOBJC   = $(SHPREFIX)objcopy
SHNM     = $(SHPREFIX)nm
CC_VER  := $(shell $(SHCC) -dumpversion)

LIBPATH  = -L$(SHROOT)/sh-elf/lib -L$(SHROOT)/sh-elf/lib/gcc/sh-elf/$(CC_VER) -L$(SHROOT)/sh-elf/sh-elf/lib
INCPATH  = -Isrc -I$(SHROOT)/sh-elf/include -I$(SHROOT)/sh-elf/sh-elf/include
CCFLAGS  = -D__32X__ -m2 -mb -O2 -Wall -c -fomit-frame-pointer -std=gnu99
PACK_NONCE ?= 0x1234
CCFLAGS += -DPACK_NONCE=$(PACK_NONCE)
ASFLAGS  = --big
# A: the SEGA SSF header; B and C: SEGA 32X
ifneq ($(PROBE),A)
CCFLAGS += -DPROBE_$(PROBE)
ASFLAGS += --defsym PROBE_B=1
endif
# x5probe.ld: only the start-up stays in the cart, everything else runs from SDRAM
LDFLAGS  = -T x5probe.ld -Wl,-Map=$(BUILD)/output.map -nostdlib
LIBS     = $(LIBPATH) -lc -lgcc -lgcc-Os-4-200 -lnosys

# crt0.o must be first: it holds the ROM header, the 32X header and the SH2 start-up
OBJS = $(BUILD)/crt0.o $(BUILD)/main.o

all: $(TARGET).32x

$(TARGET).32x: $(TARGET).elf
	$(SHOBJC) -O binary $< $(BUILD)/temp.bin
	dd if=$(BUILD)/temp.bin of=$@ bs=512K conv=sync status=none

$(TARGET).elf: src-md/m68k.bin $(OBJS) x5probe.ld
	$(SHCC) $(LDFLAGS) $(OBJS) $(LIBS) -o $@
	@$(SHNM) $@ | grep -E ' _(main|secondary|font8x8|md_park|__udivsi3|verify_range)$$' | grep -v '^06' && { echo "*** part of the program is still in the cart"; rm -f $@; exit 1; } || true

src-md/m68k.bin:
	$(MAKE) -C src-md ROOTDIR=$(MDROOT)

$(BUILD)/crt0.o: src/crt0.s src-md/m68k.bin | $(BUILD)
	$(SHAS) $(ASFLAGS) -I. -o $@ $<

$(BUILD)/%.o: src/%.c src/32x.h | $(BUILD)
	$(SHCC) $(CCFLAGS) $(INCPATH) -o $@ $<

$(BUILD):
	mkdir -p $@

clean:
	$(MAKE) -C src-md clean ROOTDIR=$(MDROOT)
	rm -rf $(BUILD) $(TARGET).elf $(TARGET).32x
