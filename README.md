# SDCard-DeepStorage

**A flash cart's SD card as a game's deep storage**: keep the game's data in files on the card and fetch it while the
game runs, instead of from a CD drive or a ROM that has to hold everything. Sega Genesis / Mega Drive and 32X.

**Proven on the console: the Mega EverDrive PRO (reading, and writing a file: a game's saves) and the Mega EverDrive X7**
(reading).
**Tested and ruled out: the EverDrive-MD V3 clone** - its games cannot reach the card. The X5 and other third-party carts
are next; until their probe has run on a console, nothing here applies to them.

## The bar

A cart counts as deep storage when a game can read a file from its card **faster than a 1x CD-ROM (150 KB/s)**, with
the data right every time, and without stopping the game for longer than a CD read would.

## The carts

| Cart | Game-side file access | Bulk (card -> cart memory) | Into the CPU's RAM | Status |
|---|---|---|---|---|
| **Mega EverDrive PRO** | yes: krikzz's MCU registers at `0xA130D0` | **~5,070 KB/s** (7 MB in 1.40 s) | **157 KB/s** (FIFO, 512 B a command) | **proven on the console**, 16-21 Dec 2026: [medpro/](medpro/README.md) |
| **Mega EverDrive X7** | yes: the card itself by SPI at `0xA130E0-E6` (no MCU: the game does SD + FAT32) | none (no MCU); the 68000 can write the PSRAM itself | **202 KB/s** (16-bit auto-read), 103 KB/s a byte at a time | **proven on the console**, 22 Dec 2026: [xseries/x7sd/](xseries/x7sd/README.md); the mapper: [xseries/x7probe/](xseries/x7probe/README.md) |
| **EverDrive-MD V3 clone** (third-party, Chinese) | **no**: only the cart's own menu can read the card; access is cut off when a game starts | none | none in a game (187 KB/s in the menu only) | **cannot be used for deep storage** (Genesis / 32X games), tested on the console, 23 Dec 2026: [edmdv3/](edmdv3/README.md). SSF mode (ROMs over 4 MB) not tested |
| Mega EverDrive X5 | presumably as the X7 | - | - | probe to write |
| other third-party carts | most expose none | - | - | probe each one |

1x CD-ROM: 150 KB/s. Every Pro figure above was read off the console's screen; none is an estimate.

## What the Pro gives a game

- **Between stages:** a 1.5 MB stage in ~0.3 s, all 14 MB of the cart's memory in ~2.8 s.
- **During play:** a 32 KB bulk copy costs ~7 ms (about 1 ms a command plus the bytes); the FIFO streams ~2.6 KB a
  frame at 60 fps with the cart free for the CPUs.
- **Under a game's own FPGA core:** the MCU answers and the bulk copy runs at the same speed and lands right in every
  block (a Diablo port's renderer core, five console runs, 21 Dec 2026) - so a game can have its own mapper or
  accelerator and still use the card.

The rules that come with it are in [medpro/README.md](medpro/README.md): the MCU's registers need RV = 1 on a 32X, the
CPUs keep off the cart while a bulk copy runs, every wait has a time limit, and so on.

## A sound core for the Mega EverDrive PRO

**All three files are for the Mega EverDrive PRO. None is for the X7**: the X series cannot load an `.rbf`.

| Your cart | File to use | Music speed and bit rate | What you get |
|---|---|---|---|
| **Mega EverDrive PRO** | **NEWEST, best sound: [`rbf/kit7/mega-pro.rbf`](rbf/kit7/mega-pro.rbf)** | **44,100 Hz stereo, 706 kbit/s** (8-bit ADPCM) | 6 effect voices, music **streamed** from the SD card while you play, with a tenth of the 4-bit core's compression noise. No Sega CD |
| **Mega EverDrive PRO** | [`rbf/kit6/mega-pro.rbf`](rbf/kit6/mega-pro.rbf): half the data, half the game time | 44,100 Hz stereo, 353 kbit/s (4-bit ADPCM) | 6 effect voices, music **streamed** from the SD card while you play. No Sega CD |
| **Mega EverDrive PRO** | OLD, smaller: [`rbf/kit3/mega-pro.rbf`](rbf/kit3/mega-pro.rbf) | 22,050 Hz mono, 88 kbit/s (4-bit ADPCM) | 6 effect voices, each music track loaded before it plays. No Sega CD |
| **Mega EverDrive X7** | **none** - do not copy an `.rbf` | - | the game loads from the SD card; CD music and sampled effects need a **Sega CD** |

(An audio CD is 44,100 Hz stereo at 1,411 kbit/s.)

**The music is `.BIN` files, not WAV. How to make them from your WAVs, step by step: [rbf/MUSIC.md](rbf/MUSIC.md).**

Put the file beside the game's `.32x` on the card. All have the same name because the PRO only loads a file called
`mega-pro.rbf`: the folder (`kit7`, `kit6`, `kit3`) tells them apart. A game needs the core it was built for:
DOOM32X_SDFX V20 and OpenLara32X_SDFX V5 need kit 7 and its 8-bit music files; DOOM32X_SDFX V18 / V19 and OpenLara32X_SDFX V4 need
kit 6 and its 4-bit files.

- **What each core can and cannot do, side by side:** [rbf/](rbf/README.md#what-each-one-can-and-cannot-do)
- **Using one in your own game, and the source:** [doom32xsd/](doom32xsd/README.md)

## A game built on it: DOOM32X_SDFX

DOOM CD32X Fusion with no disc: the WADs, the sound effects, the music and the intro video come from the card while the
game runs. On the Mega EverDrive PRO it needs no Sega CD at all: an FPGA sound core in the cart plays the effects and
the music - from 25 Dec 2026 the music streamed from the card in stereo at 44,100 Hz while the game runs, for 1.9 % of
its time. Ran on the console on the PRO (22 and 25 Dec 2026) and on the X7 (23 Dec 2026). The code, the core and how to use
them: [doom32xsd/](doom32xsd/README.md).

## A second game: OpenLara32X_SDFX

OpenLara CD32X (Tomb Raider) the same way: on the Mega EverDrive PRO with no Sega CD, the levels, pictures, movies and
saves through the cart's MCU, and the music streamed from the card through the same sound core (kit 6: the `.rbf` is
DOOM's, unchanged - it is not tied to a game); on the X series the card by SPI and the music from a disc. **On the console on the PRO
(25 Dec 2026: 15-18 ms a second for the music, no sample held; its saves written to a file on the card and kept over a power-off); from 27 Dec 2026 with the 8-bit music of kit 7 (34-39 ms a second); the X series build in the ares emulator only.** Its source: [MicroNut99/OpenLaraCD32X-REV](https://github.com/MicroNut99/OpenLaraCD32X-REV),
branch `sdcard` (`OpenLaraCD32X/SD.md`).

## Layout

| Folder | What |
|---|---|
| [`medpro/`](medpro/README.md) | the Mega EverDrive PRO: the protocol, every measurement, the rules, a custom FPGA core's side |
| [`xseries/`](xseries/README.md) | the Mega EverDrive X series: the X7's registers and rules, the mapper probe, the SD probe, a driver |
| [`edmdv3/`](edmdv3/README.md) | EverDrive-MD V3 and clones: 187 KB/s in the menu mode, **no SD card in the Genesis / 32X game mode** (console, a clone) |
| [`doom32xsd/`](doom32xsd/README.md) | **a whole game on it**: DOOM32X_SDFX - the SD access code it uses on the PRO and the X7, and its FPGA sound core for the PRO (`mega-pro.rbf`: kit 6, music streamed from the card in stereo at 44,100 Hz, and the smaller kit 3; with its source and how to use it in another game) |
| [`rbf/`](rbf/README.md) | **the built sound cores for the PRO**: `kit7/mega-pro.rbf` (stereo 44,100 Hz music at 8 bits a sample, streamed from the card), `kit6/mega-pro.rbf` (the same at 4 bits) and `kit3/mega-pro.rbf` (the smallest) |
| [`medpro/probe/`](medpro/probe) | the console probe (a 32X ROM from the EverDrive menu, no Sega CD): registers, MCU, file, bulk speed and check, FIFO speed and check, the CPUs during a copy |

The plan for every new cart: a probe first (does anything answer from the game side; can a file be opened and read;
how fast in each mode; is the data right; what may the CPUs do meanwhile), run on a console, its photographs read
into a table here; a driver only after that.

## In an emulator

[ares_android](https://github.com/MicroNut99/ares_android) models the Pro's MCU: the FIFO file commands (a folder as
the card, `ARES_EDIO_SD=<folder>`) and, on its `dvfx` branch, the bulk copy with SYSSTAT's strobe and busy bit and a
CPU's cart read during a copy reading `0xD0D0` as on the console. Its MCU timer steps a millisecond a read, so speeds
measured there mean nothing. A green emulator run is never a console pass.

The X7 (`--ramcart-type x7 --sdcard <folder|image>`): the card's SPI port at `0xA130E0`-`E7` as the console has it, from
branch `x7sd-console` on (v1.18's register map was a guess and is wrong). The X7 SD probe runs to its end there with the
console's data and sums, and a 68000 read of the cart with RV = 1 is reported (`ARES_RV68K_TRAP=1` stops on it).

## Known limits

- **Mega EverDrive PRO: MD+ and the card exclude each other** (console, 21 Dec 2026): with MD+ on (a `.cue` beside the
  ROM) the MCU leaves the card's commands unread, MD+ has no file commands, and a game cannot turn MD+ on later.
  A game reading the card needs its music from elsewhere. [medpro/README.md](medpro/README.md) section 4b.
- The ROM header: a 32X SSF ROM declaring save RAM with I/O `J6CM` got no answer from the MCU; `J6` and no save RAM
  did (section 4b).

## Not known yet

- Writing to the card (`CMD_F_FWR` / `CMD_F_FWR_MEM`): saves larger than the Pro's save bank.
- One console, one SD card, one EverDrive firmware so far (the one that does not answer `CMD_ROM_PATH`, 0x31).
- A core that shares the PSRAM between the MCU and the CPUs (krikzz's MegaColor player does): copies while the CPUs
  keep reading the cart.

## Licence

MIT. The PRO's protocol is krikzz's (github.com/krikzz/mega-ed-pub, MIT: [medpro/probe/LICENSE-krikzz.md](medpro/probe/LICENSE-krikzz.md)),
and the X series' registers are from his `extended_ssf-v2.txt`. The probes' start-up code is Chilly Willy's Sega CD / 32X
support code (MIT, Joseph Fenton: `LICENSE-ChillyWilly.md` beside each probe). No game data, ROMs, BIOS or SD-card images
are in this repository.

## Credits

krikzz (the carts, his protocol and notes), Chilly Willy (the start-up code), the public sources on the X series
(blog-5et, Kilo on Sonic Retro, SpritesMind), DejaVu (the probes' font), ares (the emulator). Everyone, with what they
made: [CREDITS.md](CREDITS.md).
