# Mega EverDrive X series (X3, X5, X7): the sources, and what the probes measured

**Measured on an X3 (30 Dec 2026, [x3probe/](x3probe/README.md), run 5E5A, three times; a Genesis with no 32X):** the X7's registers,
7 MB of memory, the sdcard at **876 KB/s** with every word right, **and written** (CMD24): the count in the file went 0, 1, 2, 3 over
the cart's reset button and a power-off. It has no save memory of its own: bank 31's upper half is bank 15's.
With the X5's and X7's speed test (run 5E62): read at **944 KB/s**, written at 223 KB/s (a sector at a time) to 676 KB/s (one command for
many), every byte right.

**Measured on an X5 (29 Dec 2026, [x5probe/](x5probe/README.md)):** the X7's registers, 7 MB of memory, and the sdcard at
**829 KB/s** with every word right, **and written** (CMD24). With the X7's test the same day ([../writeprobe/](../writeprobe/README.md)): read at
**932 KB/s**, written at 196 KB/s (a sector at a time) to 694 KB/s (one command for many), every byte right.

**Measured on an X7 (29 Dec 2026, [../writeprobe/](../writeprobe/README.md), run 5E20):** the sdcard read at **939 KB/s** and written at
254-275 KB/s (a sector at a time) to 594-639 KB/s (one command for many) over three runs, every byte right; **14 MB of memory**, banks 8-27 written by
the 68000 and read right by all three CPUs; an SH2 that reads the cart while RV = 1 gets wrong words, as on the X5.

**Measured on an X7 (22 Dec 2026):** the mapper ([x7probe/](x7probe/README.md)) and **the SD card, read by a 32X game at
202 KB/s with the data right** ([x7sd/](x7sd/README.md), run 5D06). A driver: [driver/](driver/README.md).

## The registers (krikzz's `extended_ssf-v2.txt`, proven on the X7)

They answer with `SEGA SSF` in the ROM's header and, on a 32X, only with RV = 1.

| Register | |
|---|---|
| `0xA130E0` | the SD card's SPI data. A write clocks a byte out and one in; a read gives the byte that came in. In the auto-read mode a read gives a word and fetches the next two bytes; the first read of the mode is a dummy, and the mode takes the sector's CRC itself |
| `0xA130E4` | status: `0x400D` on this X7 with an SDHC card, `0x4069` on this X5, `0x4079` on this X3 (one cart of each): a way to tell them apart |
| `0xA130E6` | config: bit 0 = 1 the card not selected; bits 1 + 2 the 16-bit auto-read mode |
| `0xA130F0` | the mapper's control: `0xC000` (P + X, the 32X mode), `0xE000` with the PSRAM's write bit |
| `0xA130F2`-`FE` | the 512 KB bank in windows 1-7 |

**Corrected here:** this page used to give public posts' `0xA130E2` as the SD card's data register. That is not where the
card is; `0xA130E0` is.

## What was learned building a game on it (22 Dec 2026)

- **With RV = 1 a 68000 read of the cart (`0x880000`-`0x9FFFFF`) never ends**: a black screen, no message. It stopped the
  first three SD probes and a whole game build. Every time it was one string or one never-written array that the compiler
  had put in `.rodata`, read by code that was itself safely in work RAM. Keep RV = 1 inside a few small functions in work
  RAM, do names, FAT and everything else from the cart with RV = 0, and check the *linked* program for cart addresses.
- **Test with an emulator that stops on it.** ares (below) now reports that read with its PC, as `[32X TRAP]`.
- Both SH2s wait in SDRAM while the 68000 has RV = 1 (on the X5 and the X7 an SH2 that read the cart then got wrong words, x5probe's
  test 9; Sega's manual says it would wait); let them go again between pieces of 512 bytes or a few KB.
- About half the lumps in a DOOM WAD start at an odd byte: a reader that can only do words, or that asks for the sector
  again at every odd piece, loses most of the speed. The driver keeps the last word and shifts.
- **With a Sega CD attached for its sound only**, nothing may ask its CPU to read a file: with no disc in the drive that
  command never comes back. Read the sound from the SD card into Word RAM and have the Sub-CPU copy it from there (ares,
  an empty tray; not yet on a console).
- The X7's own save area (bank 31) was lost each time the console was switched off (x7probe run 7A08; writeprobe, 29 Dec 2026: its
  marks gone, **while the count the game wrote into its file on the sdcard went on from 1 to 2**). A file on the card written by
  the game itself is the sure way; the section below is for games that do not.

## Saving a game on the X series: the reset button on the cart, before the power goes off

The X series keeps a game's save in memory on the cart and its **menu** writes it to the card. So the way to save that is right
on every one of them:

1. Save in the game.
2. **Press the reset button on the top of the cartridge** (not the power switch): the cart goes back to its menu. All
   three have the button, the X3 too (the owner pressed it between two filmed runs: `OS init...`, then the list of files).
3. Wait until the menu shows the list of files again. Now the power can go off.

| Cart | |
|---|---|
| X3 | **needed**: no save chip and no battery, the save is lost if the power goes off first. The probe agrees: what is written to bank 31 lands in the last 256 KB of the ROM's own memory (x3probe). Not tried here: a save there over the button or the power switch. The release notes (v3.15) say an X3 leaves 32X DOOM only by a power cycle (krikzz's forum, [topic 7352](https://krikzz.com/forum/index.php?topic=7352.0)) |
| X5 | **not needed**: its saves were still there after the console was switched off with the power switch and no reset before it (console, 29 Dec 2026; the owner's word for the switch, the counts of [x5probe/](x5probe/README.md)'s five runs for the saves - the area a `SEGA SSF` game uses, bank 31). With the button and the menu they are kept too (probe C, the usual header) |
| X7 | the instructions name the button too (the owner). Here a power-off with no reset before it on record lost the save area a `SEGA SSF` game uses ([x7probe/](x7probe/README.md), run 7A08) |

**For a game's readme:** tell the player to press the cart's reset button before switching off: an X3 must, and it does no harm on the
others.
**For a game that writes its own file on the card** (CMD24, proven on the X3, the X5 and the X7): the save is on the card as soon as the write is
done, and none of this is needed.

## What the public sources said (before the probes)

- krikzz's documents are on his support site and have to be downloaded by hand.
- The Pro, for comparison: status at `0xA130D4` reads `0x55Ax`; its `0xA130E4` reads `0x3F00`.

## Still open

- The X7's bank 31 with the reset button and the menu **before** the power goes off. Lost at every power-off so far (run 7A08, and
  twice with writeprobe, 29 Dec 2026; in the filmed one the owner used the power switch first and the button after it, which is
  the wrong way round for a save).
- The X3 with a 32X: the SH2s reading it with RV = 0, and everything a 32X game does. The one here is wired inside a Genesis and
  is off while anything is in the console's slot.
- More than one X7 and more than one SDHC card.

## Sources

- blog-5et, *Detecting Mega Everdrive Models* (5 Feb 2025): https://blog-5et.pages.dev/2025/02/05/detecting-mega-everdrive-models
- Sonic Retro forum, *Using the Mega Everdrive X7's USB Port In Your Hack* (Kilo, 9 Apr 2024): https://forums.sonicretro.org/posts/1068724
- SpritesMind forum, *Mega Everdrive USB programming*: https://gendev.spritesmind.net/forum/viewtopic.php?t=2488
