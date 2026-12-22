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
