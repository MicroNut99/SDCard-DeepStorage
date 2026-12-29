#!/usr/bin/env python3
"""make_data.py <out> - X5SDDATA.BIN for the X5 probe: 2 MB of a pattern, word i (big-endian) =
(i & 0xFFFF) ^ (((i >> 16) * 0x1F3D) & 0xFFFF) ^ 0xA5C3, then the save zone: 128 sectors, each starting with DEEPSTOR,
its number (2 bytes) and a run counter of 0. The probe writes only over sectors that carry that mark."""
import struct, sys
n = 0x100000
w = [((i & 0xFFFF) ^ (((i >> 16) * 0x1F3D) & 0xFFFF) ^ 0xA5C3) for i in range(n)]
zone = b''.join((b'DEEPSTOR' + struct.pack('>HHI', z, 0, 0)).ljust(512, b'\0') for z in range(128))
open(sys.argv[1], 'wb').write(struct.pack('>%dH' % n, *w) + zone)
