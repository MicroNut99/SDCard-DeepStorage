#!/bin/bash
# out/MDOS.BIN: the probe (any gcc for the 68000: PREFIX=)
set -e
cd "$(dirname "$0")"; mkdir -p out
P=${PREFIX:-/opt/toolchains/sega/m68k-elf/bin/m68k-elf-}
${P}gcc -m68000 -O2 -Wall -Wextra -ffreestanding -fno-builtin -fomit-frame-pointer -nostdlib -Wl,--build-id=none -T src/link.ld -o out/probe.elf src/head.s src/probe.c -lgcc
${P}objcopy -O binary -j .head -j .text out/probe.elf out/MDOS.BIN
python3 -c "
d=open('out/MDOS.BIN','rb').read(); assert len(d)<=0x8000
open('out/MDOS.BIN','wb').write(d+bytes(131072-len(d))); print(len(d),'bytes of 32768')"
rm out/probe.elf
