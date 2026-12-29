# x7_sd.h - reading the X7's card from a 32X game

A FAT32 reader for the 68000 (SPI, CMD18 streams, long and 8.3 names, files in pieces, reads from odd places), and a
writer for one sector. The rules and how to use it are at the top of the file.

| | Status |
|---|---|
| the registers, the card's start, FAT32, both read modes | **console** (the probe, [../x7sd](../x7sd/README.md), run 5D06) |
| this driver's reads | PC (`hosttest.c`) and ares; **not yet on a console** |
| the fast loop (`x_fast` 3: 16 moves in a row) | the same moves read 512 KB right at 829 KB/s on an X5 (../x5probe, run 5E05) |
| writing a sector (CMD24) | the same commands wrote right on an X5 (../x5probe, run 5E05); this driver's own code in ares only |

    cc -O1 -o hosttest hosttest.c && ./hosttest disk.img /FOLDER/ NAME.EXT a_copy_of_that_file

Run on 22 Dec 2026 over three FAT32 images (clusters of 512 bytes, 4 KB and 32 KB, the files in pieces, a partition at
sector 2): 30,000 reads each way at odd and even places, lengths and destinations - no byte wrong, no protocol error.
