#!/usr/bin/env python3
"""make_data.py x|pro|load <out> - the data file of a write probe; no game data.

x (XWDATA.BIN, the X series): 2 MB of a pattern, word i (big-endian) = (i & 0xFFFF) ^ (((i >> 16) * 0x1F3D) & 0xFFFF) ^ 0xA5C3,
then the save zone: 257 sectors, each starting with DEEPSTOW and its number (2 bytes); sector 0 has the run count (4 bytes
at 12). The probe writes only over sectors that carry that mark.
pro (PWDATA.BIN, the PRO): 2 MB, four blocks of 512 KB, block b's word i = (i & 0xFFFF) ^ ((i >> 16) << 12) ^ 0xD5A0 ^
((b * 0x1F3D) & 0xFFFF); then 2 MB + 128 KB of zeros to write over and a last KB with the run count.
load (LOAD.BIN, the music test): the first 2 MB of pro's."""
import struct, sys
n = 0x100000
pat = struct.pack('>%dH' % n, *[((i & 0xFFFF) ^ (((i >> 16) * 0x1F3D) & 0xFFFF) ^ 0xA5C3) for i in range(n)])
if len(sys.argv) != 3 or sys.argv[1] not in ('x', 'pro', 'load'):
    sys.exit(__doc__)
if sys.argv[1] == 'x':
    zone = b''.join((b'DEEPSTOW' + struct.pack('>HHI', z, 0, 0)).ljust(512, b'\0') for z in range(257))
else:
    pat = b''.join(struct.pack('>262144H', *[(i & 0xFFFF) ^ ((i >> 16) << 12) ^ 0xD5A0 ^ ((b * 0x1F3D) & 0xFFFF) for i in range(262144)]) for b in range(4))
    zone = bytes(0x200000 + 0x20000) + (b'DEEPSTOW' + bytes(8)).ljust(1024, b'\0')
open(sys.argv[2], 'wb').write(pat + (b'' if sys.argv[1] == 'load' else zone))
