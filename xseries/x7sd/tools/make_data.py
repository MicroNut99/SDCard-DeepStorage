#!/usr/bin/env python3
"""make_data.py <out> - X7SDDATA.BIN for the X7 SD probe: 2 MB, word i (big-endian) =
(i & 0xFFFF) ^ (((i >> 16) * 0x1F3D) & 0xFFFF) ^ 0xA5C3 (src-md/sdx.c checks it)."""
import struct, sys
n = 0x100000
w = [((i & 0xFFFF) ^ (((i >> 16) * 0x1F3D) & 0xFFFF) ^ 0xA5C3) for i in range(n)]
open(sys.argv[1], 'wb').write(struct.pack('>%dH' % n, *w))
