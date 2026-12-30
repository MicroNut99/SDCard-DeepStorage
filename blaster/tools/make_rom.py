#!/usr/bin/env python3
"""make_rom.py <probe.32x> <nonce> <out> [banks] - the probe in bank 0, then banks 1..n-1 (default 32: 16 MB) of the pattern
word i = (i & 0xFFFF) ^ ((i >> 16) << 12) ^ (bank * 0x1F3D) ^ nonce, and the header for a cart of that size: SEGA 32X, the ROM's end,
32 KB of save RAM on the odd bytes, the checksum."""
import struct, sys
rom = bytearray(open(sys.argv[1], 'rb').read()); nonce = int(sys.argv[2], 0); n = int(sys.argv[4]) if len(sys.argv) > 4 else 32
assert len(rom) <= 0x80000
rom += b'\xff' * (0x80000 - len(rom))
for b in range(1, n):
    s = ((b * 0x1F3D) ^ nonce) & 0xFFFF
    for q in range(4):
        rom += struct.pack('>65536H', *[(i ^ s ^ (q << 12)) & 0xFFFF for i in range(65536)])
name = b'GENESIS BLASTER PROBE'.ljust(48)
rom[0x100:0x110] = b'SEGA 32X        '
rom[0x120:0x150] = name; rom[0x150:0x180] = name
rom[0x1A0:0x1A8] = struct.pack('>II', 0, len(rom) - 1)
rom[0x1B0:0x1BC] = b'RA\xf8\x20' + struct.pack('>II', 0x200001, 0x20FFFF)
rom[0x18E:0x190] = b'\0\0'
rom[0x18E:0x190] = struct.pack('>H', sum(struct.unpack('>%dH' % ((len(rom) - 0x200) // 2), rom[0x200:])) & 0xFFFF)
open(sys.argv[3], 'wb').write(rom)
print('%s: %d MB, nonce %04X, checksum %s' % (sys.argv[3], len(rom) >> 20, nonce, rom[0x18E:0x190].hex()))
