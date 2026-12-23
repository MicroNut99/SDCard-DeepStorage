# Credits

## krikzz

**krikzz** designed the carts this repository is about (the Mega EverDrive PRO and X series, and the EverDrive-MD V3
whose clones are measured here), and published what the probes are built on:

- **[mega-ed-pub](https://github.com/krikzz/mega-ed-pub)** (MIT): the PRO's MCU protocol (`edio/everdrive.c`), which
  `medpro/probe/src-md/edio.c` rewrites with the same command bytes, and the PRO's RTL (`mapper/lib_base/*.sv`), read to
  explain what the console showed (medpro/README.md). His licence is in
  [medpro/probe/LICENSE-krikzz.md](medpro/probe/LICENSE-krikzz.md).
- **`extended_ssf-v2.txt`** (22.09.2014) and his **SSF sample** (`diskReadFast`): the X series' SPI registers and the
  16-bit auto-read mode, which the X7 probes and `xseries/driver/x7_sd.h` follow (xseries/README.md).
- The **EverDrive-MD V3**'s menu: the V3 clone's registers in `edmdv3/` were read from how the cart's own menu uses them.

## Chilly Willy

**Joseph Fenton** (Chilly Willy): the Sega CD / 32X support code the probes start from (`crt0.s`, `32x.h`, the 68000's
start-up and command loop, the Kosinski decompression routine `kos.s` that comes with it), MIT. His licence is beside each
probe that uses it: `medpro/probe/`, `xseries/x7probe/`, `xseries/x7sd/` (`LICENSE-ChillyWilly.md`).

## The public sources on the X series

Listed in [xseries/README.md](xseries/README.md) ("Sources"):

- **blog-5et**, *Detecting Mega Everdrive Models* (5 Feb 2025)
- **Kilo** on the Sonic Retro forum, *Using the Mega Everdrive X7's USB Port In Your Hack* (9 Apr 2024)
- The **SpritesMind** forum, *Mega Everdrive USB programming*

## Fonts and standards

- The probes' 8 x 8 font (`font8x8.h`) is drawn from **DejaVu Sans Mono Bold** (the DejaVu fonts, based on Bitstream
  Vera).
- The SD card code follows the **SD Association**'s SD specifications (SPI mode, SDHC), and the FAT32 code follows
  **Microsoft**'s FAT file system.

## Tools

- **[ares](https://github.com/MicroNut99/ares_android)** (Near and the ares team; MicroNut99's ares_android build): the
  emulator the probes and the SD card controllers are modelled in. An emulator run is never a console pass.
- The GNU toolchains for the 68000 and the SH-2, Python, and dosfstools' `mkfs.vfat` (the FAT32 images the driver is
  tested against on a PC).

## This repository

**MicroNut99**: the project, the carts, every console run and its photographs and videos. Much of the code and the notes
were written with **Claude** (Anthropic's AI), as the commit history shows.

If you made something used here and are not named, or are named wrongly, open an issue and it will be put right.
