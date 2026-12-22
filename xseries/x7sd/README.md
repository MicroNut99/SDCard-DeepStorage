# x7sd - the Mega EverDrive X7 SD card probe

Can a 32X game read the X7's SD card itself? The X series has no MCU between the game and the card: the card is on
an SPI port of the cart's FPGA (krikzz's `extended_ssf-v2.txt`, 22.09.2014: SPI data `0xA130E0`, status `0xA130E4`,
config `0xA130E6`), so the game speaks the SD protocol and reads FAT32 itself (`src-md/sdx.c`, written for this
probe). The frame is the X7 mapper probe's (`../x7probe`).

    bash build.sh                          -> out/X7SD.32X
    python3 tools/make_data.py out/X7SDDATA.BIN

**Run:** X7SDDATA.BIN in the card's root, a `DOOM32XSD` folder (long name) with `DIR.BIN` and `DOOM_II.WAD`, the probe
started from the X7's menu with the 32X attached, no disc. One photograph of DONE.

| Line | Means |
|---|---|
| `1 CMD0 01 CMD8 01 01AA ACMD41 00xN` | the card answers in SPI mode (CMD0 idle, CMD8 echo, ACMD41 ready after N tries) |
| `OCR .... SDHC / SD`, `E4 ....` | the card's OCR, its kind, the status register |
| `2 SECTOR 0 AA55 CLUSTER n KB` | sector 0 read, the FAT32 volume's cluster size |
| `X7SDDATA.BIN n BYTES`, `/DOOM32XSD/ FOUND, DIR.BIN, DOOM_II.WAD` | the files found (8.3 names; the folder by its long name) |
| `3 BYTES` / `16-BIT ... KB/S`, `DATA RIGHT` | X7SDDATA.BIN read whole and checked, a byte at a time and in krikzz's 16-bit auto-read mode |
| `4 DOOM_II ... KB/S`, `SUM ........` | DOOM_II.WAD read whole; its words' sum against the PC's |

The bar (this repository's README): 150 KB/s with the data right. In ares (the PRO model, no X series SD port) the
probe answers no card and reaches DONE: a missing card never hangs it.

## On the console

Run 5D01 (22 Dec 2026, the owner's video): **the card answers the game** - CMD0 `01`, CMD8 `01 01AA`, ACMD41 ready after
70 tries, OCR `C0FF` (SDHC), status `400D`. Then it stayed on "2 FAT32...": its sector reads used CMD18 + CMD12
without waiting out the card's busy time after the stop, and its folder scan had no limit. Run 5D02: sectors with
CMD17, the busy time waited after every CMD12, at most 400 folder sectors; X7SDDATA.BIN looked for in the root and in
every top-level folder (it was beside the ROM).

Run 5D03 (the owner's videos, 94 s): sector 0 read right (R1 `00`, token `FE`, `AA55`, a FAT32 partition, type `0B`);
then the 68000 hung in the FAT32 step. The cause: the two file names it compares (`.rodata.str1.1`) stayed in the cart
(the Makefile renamed only `.text` and `.rodata` into `.data`), and with RV = 1 the cart is not at 0x880000. Run 5D04:
`.rodata.str1.1` into `.data` too.

Run 5D05 (5D04 was not run): the analysis done again. With RV = 1 a 68000 read of the cart's 0x880000 never ends, so
one string constant left in the cart stops the probe for good - which is what 5D01-5D03 did at their first file-name
compare. `sdx.c` now has no string literal at all (the names are bytes in `.data`), the Makefile stops the build if
any section of it would stay in the cart, and the linked program was checked: every symbol of it in work RAM, its
only absolute addresses the hardware registers.

**Run on a PC first** (`tools/hosttest.c`): the same `sdx.c` against a pretend SPI card over real FAT32 images made
with mkfs.vfat (an MBR with the partition at sector 2 as the owner's card has it; clusters of 512 bytes, 4 KB and
32 KB; the files in pieces; the folder by its long name; X7SDDATA.BIN in a sub-folder): the volume and all four names
found, both read modes right, DOOM_II.WAD's sum `D5BB8D40` (the PC's), no protocol error. That run found one more
fault: the sum took a byte past the end of an odd-length file. What a PC cannot show: the real port's 16-bit
auto-read mode (krikzz's sample is all that is known of it) - test 3's second line is its first trial.

Also: the byte-mode read is the first 512 KB only; the folder scan has a budget per folder.

**5D05 on the console (22 Dec 2026, the owner's video, 53 s):** the FAT32 volume read (16 KB clusters), X7SDDATA.BIN
found (2,097,152 bytes), no DOOM32XSD folder on that card; **512 KB read a byte at a time: every word right, 43 KB/s**
- with the 68000 checking each word as it read, which was about half of the time. The 16-bit pass was still running
when the video ended (33 s into it). Run 5D06 times the reads with only a sum made on the way (the sum against the
pattern's; a wrong one: the slow check, to say where), the fast loop a word from the port straight into RAM.

**5D06 on the console (22 Dec 2026, the owner's video): the X7's SD card read by a 32X game, measured.**

| Read | Size | Time | Speed | Data |
|---|---|---|---|---|
| a byte at a time (write 0xFF, read) | 512 KB | 4,953 ms | **103 KB/s** | right (sum) |
| 16-bit auto-read mode, a word from the port into RAM | 2,048 KB | 10,124 ms | **202 KB/s** | right (sum) |

Through FAT32 (16 KB clusters, CMD18 a cluster, CMD12 and its busy time after each), the 68000's C loop at -O1, RV = 1,
both SH2s waiting. Above the bar (150 KB/s) in the 16-bit mode; krikzz's auto-read mode works as his sample has it.
One X7, one SDHC card. Not measured: the folder by its long name and DOOM_II.WAD (no DOOM32XSD folder on that card).
