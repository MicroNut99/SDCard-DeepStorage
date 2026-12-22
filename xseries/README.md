# Mega EverDrive X series (X3, X5, X7): what is known before a probe

**Nothing here is measured yet.** The X7 probe is written (`x7probe/`, 22 Dec 2026): on the console every mapper test passed; the bank-31 save area does not survive a power-off - x7probe/README.md. This page collects what public sources say, so the X7 / X5 probe can be written
against it; every line is to be confirmed or corrected on a console.

## What the sources say

- The X series answer at `0xA130xx` only when the ROM's header has **`SEGA SSF`** at 0x100 (the "extended SSF" mapper),
  the same switch the Pro uses. (blog-5et, "Detecting Mega Everdrive Models", Feb 2025; Sonic Retro forum, Apr 2024)
- **`0xA130F0`**: the mapper's control word; written with **`0x8000`** to enable register access. `0xA130F2-FE`: the
  512 KB bank of windows 1-7 (as on the Pro).
- **`0xA130E4`**: an I/O status word. On an X7: `0x4009` / `0x0009` idle without USB, `0x4003` / `0x0003` with USB;
  the high byte `0x40` with an SDHC card, `0x00` with an SD card. Bit 1 = ready to write (USB), bit 2 = ready to read.
- **`0xA130E2`**: a data register. Its high byte at `0xA130E3` is the USB byte; the word register is, in one author's
  words, "used to send word sized data to the SD card" - i.e. **the card is reached directly (SPI), not through an MCU
  with a file system** as on the Pro. The game would do the SD protocol and FAT itself.
- **`0xA130E6`**: a configuration word (written with 1 for USB). Its other bits presumably select the SPI side, its speed,
  chip select and 8/16-bit transfers - **not documented in the sources found**.
- krikzz published a register description (`ssf-v2.txt`) and a USB sample for the Mega EverDrive v2 / X series on his
  support site; that site refuses automated fetching, so it has to be downloaded by hand.
- The Pro, for comparison: status at `0xA130D4` reads `0x55Ax`; its `0xA130E4` reads `0x3F00`.

## What the probe must answer

1. With `SEGA SSF` and `0xA130F0 = 0x8000`: do `0xA130E2-E6` answer (the values above), with the 32X attached and RV = 0 / 1?
2. The SPI side: chip select, clock speed, 8- and 16-bit transfers - the SD card's CMD0 / CMD8 / ACMD41 in SPI mode
   answered?
3. A block read (CMD17 / CMD18): the speed with the 68000 moving words in a tight loop from work RAM; the data right?
4. The FAT on top of that (a small driver, e.g. FatFs's read-only part): a file found and read at what speed?
5. Can the cart's own memory (the PSRAM) be filled from the card by anything other than the 68000?
6. What may the SH2s do meanwhile (on a 32X): can they read the cart while the 68000 reads the card?

A 68000 moving 16-bit words from a register in a tight loop does in the order of a word every 2-3 us, so the bar
(150 KB/s, a word every 13 us) looks reachable even without DMA - an estimate, to be measured.

## Needed from the owner

- krikzz's `ssf-v2.txt` and the Mega EverDrive v2 / X USB sample (his support site, mega-everdrive folder), saved
  into the work folder - the bits of `0xA130E6` and the exact data register behaviour are in them.

## Sources

- blog-5et, *Detecting Mega Everdrive Models* (5 Feb 2025): https://blog-5et.pages.dev/2025/02/05/detecting-mega-everdrive-models
- Sonic Retro forum, *Using the Mega Everdrive X7's USB Port In Your Hack* (Kilo, 9 Apr 2024): https://forums.sonicretro.org/posts/1068724
- SpritesMind forum, *Mega Everdrive USB programming*: https://gendev.spritesmind.net/forum/viewtopic.php?t=2488
