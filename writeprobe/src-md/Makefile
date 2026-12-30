# The write probes' 68000 side: crt0.s (Chilly Willy's start-up and command loop) + xs.c (CART=x) or ed.c (CART=pro, path).
# No C library: the m68k compiler is any gcc for the 68000 (-m68000); neither needs libgcc.
ROOTDIR ?= /opt/toolchains/sega
PREFIX   = $(ROOTDIR)/m68k-elf/bin/m68k-elf-
CC       = $(PREFIX)gcc
AS       = $(PREFIX)as
OBJC     = $(PREFIX)objcopy
CCFLAGS  = -m68000 -Wall -O1 -c -fomit-frame-pointer -ffreestanding -fno-builtin
ASFLAGS  = -m68000 --register-prefix-optional
LINKFLAGS = -T $(ROOTDIR)/ldscripts/mars-md.ld -Wl,-Map=output.map -Wl,--build-id=none -nostdlib -nostartfiles -Wl,-z,noexecstack

CART ?= x
ifneq ($(CART),x)
C = ed
ASFLAGS += --defsym PRO=1
else
C = xs
endif
ifeq ($(CART),music)
CCFLAGS += -DMUSIC
endif
OBJS = crt0.o main.o kos.o cd.o $(C)_ram.o

all: m68k.bin

m68k.bin: m68k.elf
	$(OBJC) -O binary $< $@

m68k.elf: $(OBJS)
	$(CC) $(LINKFLAGS) $(OBJS) -o $@
	@! $(PREFIX)nm $@ | grep -q ' U ' || { $(PREFIX)nm $@ | grep ' U '; echo "*** undefined symbols"; exit 1; }

# they run with RV = 1: their code and every constant in work RAM (.data), nothing left in the cart - the build stops
# if any other section with contents is left (5D03 hung on the console on string constants in .rodata.str1.1)
%_ram.o: %.o
	$(OBJC) --rename-section .text=.data --rename-section .rodata=.data --rename-section .rodata.str1.1=.data $< $@
	@! $(PREFIX)objdump -h $@ | grep -E '^ +[0-9]+ ' | grep -v -E ' \.(data|bss|comment) ' \
	  || { echo "*** $@: a section would stay in the cart"; rm -f $@; exit 1; }

xs.o ed.o: %.o: %.c
	$(CC) $(CCFLAGS) -fno-jump-tables $< -o $@

%.o: %.c
	$(CC) $(CCFLAGS) $< -o $@

%.o: %.s
	$(AS) $(ASFLAGS) $< -o $@

clean:
	rm -f *.o *.bin *.elf output.map
