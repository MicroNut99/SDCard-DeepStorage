# SDCard-DeepStorage

**A flash cart's sdcard as a game's deep storage**: keep the game's data in files on the sdcard and fetch it while the
game runs, instead of from a CD drive or a ROM that has to hold everything. Sega Genesis / Mega Drive and 32X.

**Proven on the console: the Mega EverDrive PRO (reading, writing, making files and folders), the Mega EverDrive X5**
(reading at 932 KB/s, writing), **the Mega EverDrive X7** (reading at 939 KB/s, writing) **and, for a Genesis game, the Mega
EverDrive X3** (reading at 944 KB/s, writing; not run with a 32X yet).
**Tested and ruled out: the EverDrive-MD V3 clone** - its games cannot reach the sdcard. Other third-party carts are next; until their probe has run on a console, nothing here applies
to them.

## The bar

A cart counts as deep storage when a game can read a file from its sdcard **faster than a 1x CD-ROM (150 KB/s)**, with
the data right every time, and without stopping the game for longer than a CD read would.

## The carts

| Cart | Game-side file access | Bulk (sdcard -> cart memory) | Into the CPU's RAM | Status |
|---|---|---|---|---|
| **Mega EverDrive PRO** | yes: krikzz's MCU registers at `0xA130D0` | **~5,070 KB/s** (7 MB in 1.40 s) | **350-352 KB/s** (FIFO, 512 B a command, 16 moves in a row), 154-157 with a plain loop; **writes 400-467 KB/s** the same way, **1,261-1,306 KB/s** from the cart's memory | **proven on the console**, 16-29 Dec 2026: [medpro/](medpro/README.md), [writeprobe/](writeprobe/README.md) |
| **Mega EverDrive X7** | yes: the sdcard itself by SPI at `0xA130E0-E6` (no MCU: the game does SD + FAT32) | none (no MCU); the 68000 can write the PSRAM itself, 14 MB of it | **939 KB/s** (16-bit auto-read, 16 moves in a row), 218 KB/s with a slower loop, 176 KB/s a byte at a time; **writes 254 KB/s** a sector at a time, **618 KB/s** with one command for many | **proven on the console**, 22 and 29 Dec 2026: [writeprobe/](writeprobe/README.md), [xseries/x7sd/](xseries/x7sd/README.md); the mapper: [xseries/x7probe/](xseries/x7probe/README.md) |
| **EverDrive-MD V3 clone** (third-party, Chinese) | **no**: only the cart's own menu can read the sdcard; access is cut off when a game starts | none | none in a game (187 KB/s in the menu only) | **cannot be used for deep storage** (Genesis / 32X games), tested on the console, 23 Dec 2026: [edmdv3/](edmdv3/README.md). SSF mode (ROMs over 4 MB) not tested |
| **Mega EverDrive X5** | yes: as the X7, the same registers | none (no MCU); the 68000 can write the PSRAM itself, 7 MB of it; saves kept in the cart too | **932 KB/s** (16-bit auto-read, 16 moves in a row), 217 KB/s with a slower loop, 176 KB/s a byte at a time; **writes 196 KB/s** a sector at a time, **694 KB/s** with one command for many | **proven on the console**, 29 Dec 2026: [writeprobe/](writeprobe/README.md), [xseries/x5probe/](xseries/x5probe/README.md) |
| **Mega EverDrive X3** | yes: as the X5 and X7, the same registers | none (no MCU); the 68000 can write the PSRAM itself, 7 MB of it; no save chip of its own | **944 KB/s** (16-bit auto-read, 16 moves in a row), 218 KB/s with a slower loop, 176 KB/s a byte at a time; **writes 223 KB/s** a sector at a time, **676 KB/s** with one command for many | **proven on the console for a Genesis game**, 30 Dec 2026: [xseries/x3probe/](xseries/x3probe/README.md). With a 32X: not run |
| RetroStage Genesis / Sega Blaster | **no sdcard**: written on a PC | - | - | not deep storage; **a plain 16 MB ROM cart that works on a 32X** (bank switching, 32 KB of save RAM), console, 30 Dec 2026: [blaster/](blaster/README.md) |
| other third-party carts | most expose none | - | - | probe each one |

1x CD-ROM: 150 KB/s. Every figure above was read off the console's screen; none is an estimate.

**Saving on an X3 or X7: press the reset button on the top of the cartridge before you switch off**, and wait for the cart's
menu: the menu is what writes a game's save to the sdcard. The X5 kept its saves without it. A game that writes its own file on the
sdcard needs none of this: that save was kept on all three. [How, and which carts need
it](xseries/README.md#saving-a-game-on-the-x-series-the-reset-button-on-the-cart-before-the-power-goes-off).

## What that means in a game

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="charts/speed_dark.svg">
  <img alt="Bar chart: seconds to read a game's file from a 1x CD-ROM, the X7, the X5, the X3 and the PRO, and the time to write a save" src="charts/speed_light.svg" width="880">
</picture>

| The game reads | CD-ROM, 1x | X7 | X5 | X3 | PRO |
|---|---|---|---|---|---|
| **DOOM**: all of DOOM.WAD, 3.8 MB | 26 s | 4.2 s | 4.2 s | 4.2 s | **0.8 s** |
| **Tomb Raider**: a big level (Natla's Mines), 1.9 MB | 13 s | 2.1 s | 2.1 s | 2.1 s | **0.4 s** |
| **Diablo** (DevilutionX): a dungeon level (level 9), 1.6 MB | 11 s | 1.7 s | 1.7 s | 1.7 s | **0.3 s** |
| **Tomb Raider**: the first level (Caves), 1.5 MB | 10 s | 1.6 s | 1.6 s | 1.6 s | **0.3 s** |
| *read speed* | *150 KB/s* | *939 KB/s* | *932 KB/s* | *944 KB/s* | *5,070 KB/s* |

| The game writes | CD-ROM | X7 | X5 | X3 | PRO |
|---|---|---|---|---|---|
| **Tomb Raider**: a save, 4 KB | cannot | **16 ms** | **20 ms** | **30 ms** | **20 ms** |
| A save of 8 KB, measured | cannot | 32-33 ms; 17 with one command | 41 ms; 12 with one command | 59 ms; 17 with one command | 24-32 ms |
| *write speed, small pieces* | - | *254-275 KB/s* | *196 KB/s* | *223 KB/s* | *400-421 KB/s* |
| *write speed, one command for all* | - | *594-639 KB/s* | *694 KB/s* | *676 KB/s* | *1,261-1,306 KB/s, from the cart's memory* |

- The speeds were read off a console's screen. **The times are worked out from them** (the file's size divided by the speed);
  a game's own loading adds its unpacking to that, and a CD drive its seeking.
- **Diablo runs on the PRO only**: that port draws with the PRO's FPGA. The other bars are what reading its file would take there.
- **The X7, the X5 and the X3 are the same speed** for a game. What differs in the writing is as likely the sdcard as the cart (in the X7
  and the X3 a SanDisk, in the X5 a Samsung, by the cards' maker numbers): a card now and then takes 10 to 30 ms for one sector. The X3's
  save is from one run, slower than its own 32 KB in the same run would make it (18 ms for 4 KB).
- **The X3 was measured on a Genesis with no 32X**, with a Genesis build of the same test; the X7, the X5 and the PRO on a 32X.
- **The PRO's 5,070 KB/s is into the cart's memory**, where levels go. Straight into the console's own RAM it does 350 KB/s, and
  there the X7, the X5 and the X3 are faster.
- **The PRO's save** is the file opened (5-6 ms), written and closed (3-6 ms). The X7, X5 and X3 know where the file is on the card
  and write at once.
- The chart is made by [`charts/make_speed_chart.py`](charts/make_speed_chart.py): a new measurement goes in there.

## What the Pro gives a game

- **Between stages:** a 1.5 MB stage in ~0.3 s, all 14 MB of the cart's memory in ~2.8 s.
- **While the game runs on: a load in the background, with no pause** (console, 29 Dec 2026, the stock core). The cart's 16 MB are two
  chips of 8 MB. While the MCU copied 2 MB from the sdcard into the second (404 ms, every word right), an SH2 read the first:
  **140,352 words, none wrong**. The same with the copy going into the first chip: 134,557 of 134,560 wrong. So a game that lives in
  the first 8 MB can fetch its next level, music or pictures into the second while it plays.
- **Music that costs the game next to nothing, and does not stop for a load** (console, 29 Dec 2026, the kit 7 sound core): streamed into
  the cart's 512 KB SRAM chip while both SH2s read on, the 88 KB a second of 44,100 Hz stereo took **1 ms a second** of the game's time
  where it had taken 33, and played through 2 MB loads into either 8 MB chip without a held sample.
- **During play:** a 32 KB bulk copy costs ~7 ms (about 1 ms a command plus the bytes); the FIFO streams ~2.6 KB a
  frame at 60 fps with a plain loop, ~5.8 KB with 16 moves in a row, with the cart free for the CPUs.
- **Under a game's own FPGA core:** the MCU answers and the bulk copy runs at the same speed and lands right in every
  block (a Diablo port's renderer core, five console runs, 21 Dec 2026) - so a game can have its own mapper or
  accelerator and still use the sdcard.

The rules that come with it are in [medpro/README.md](medpro/README.md): the MCU's registers need RV = 1 on a 32X, the
CPUs keep off the 8 MB chip that a bulk copy writes to, every wait has a time limit, and so on.

## A sound core for the Mega EverDrive PRO

**All three files are for the Mega EverDrive PRO. None is for the X7**: the X series cannot load an `.rbf`.

| Your cart | File to use | Music speed and bit rate | What you get |
|---|---|---|---|
| **Mega EverDrive PRO** | **NEWEST, best sound: [`rbf/kit7/mega-pro.rbf`](rbf/kit7/mega-pro.rbf)** | **44,100 Hz stereo, 706 kbit/s** (8-bit ADPCM) | 6 effect voices, music **streamed** from the sdcard while you play, with a tenth of the 4-bit core's compression noise. No Sega CD |
| **Mega EverDrive PRO** | [`rbf/kit6/mega-pro.rbf`](rbf/kit6/mega-pro.rbf): half the data, half the game time | 44,100 Hz stereo, 353 kbit/s (4-bit ADPCM) | 6 effect voices, music **streamed** from the sdcard while you play. No Sega CD |
| **Mega EverDrive PRO** | OLD, smaller: [`rbf/kit3/mega-pro.rbf`](rbf/kit3/mega-pro.rbf) | 22,050 Hz mono, 88 kbit/s (4-bit ADPCM) | 6 effect voices, each music track loaded before it plays. No Sega CD |
| **Mega EverDrive X7** | **none** - do not copy an `.rbf` | - | the game loads from the sdcard; CD music and sampled effects need a **Sega CD** |

(An audio CD is 44,100 Hz stereo at 1,411 kbit/s.)

**The music is `.BIN` files, not WAV. How to make them from your WAVs, step by step: [rbf/MUSIC.md](rbf/MUSIC.md).**

Put the file beside the game's `.32x` on the sdcard. All have the same name because the PRO only loads a file called
`mega-pro.rbf`: the folder (`kit7`, `kit6`, `kit3`) tells them apart. A game needs the core it was built for:
DOOM32X_SDFX V20 and OpenLara32X_SDFX V5 need kit 7 and its 8-bit music files; DOOM32X_SDFX V18 / V19 and OpenLara32X_SDFX V4 need
kit 6 and its 4-bit files.

- **What each core can and cannot do, side by side:** [rbf/](rbf/README.md#what-each-one-can-and-cannot-do)
- **Using one in your own game, and the source:** [doom32xsd/](doom32xsd/README.md)

## A game built on it: DOOM32X_SDFX

DOOM CD32X Fusion with no disc: the WADs, the sound effects, the music and the intro video come from the sdcard while the
game runs. On the Mega EverDrive PRO it needs no Sega CD at all: an FPGA sound core in the cart plays the effects and
the music - from 25 Dec 2026 the music streamed from the sdcard in stereo at 44,100 Hz while the game runs, for 1.9 % of
its time. Ran on the console on the PRO (22 and 25 Dec 2026) and on the X7 (23 Dec 2026). The code, the core and how to use
them: [doom32xsd/](doom32xsd/README.md).

## A second game: OpenLara32X_SDFX

OpenLara CD32X (Tomb Raider) the same way: on the Mega EverDrive PRO with no Sega CD, the levels, pictures, movies and
saves through the cart's MCU, and the music streamed from the sdcard through the same sound core (kit 6: the `.rbf` is
DOOM's, unchanged - it is not tied to a game); on the X series the sdcard by SPI and the music from a disc. **On the console on the PRO
(25 Dec 2026: 15-18 ms a second for the music, no sample held; V11, in ares only so far, uses the background copy above and plays on through its loads; its saves written to a file on the sdcard and kept over a power-off); from 27 Dec 2026 with the 8-bit music of kit 7 (34-39 ms a second); the X series build in the ares emulator only.** Its source: [MicroNut99/OpenLaraCD32X-REV](https://github.com/MicroNut99/OpenLaraCD32X-REV),
branch `sdcard` (`OpenLaraCD32X/SD.md`).

## Layout

| Folder | What |
|---|---|
| [`medpro/`](medpro/README.md) | the Mega EverDrive PRO: the protocol, every measurement, the rules, a custom FPGA core's side |
| [`xseries/`](xseries/README.md) | the Mega EverDrive X series: the registers and rules, the X7's two probes, the X5's probe, a driver, how to save |
| [`writeprobe/`](writeprobe/README.md) | the write speed tests: one ROM for the X7 and X5, one for the PRO; run on all three |
| [`edmdv3/`](edmdv3/README.md) | EverDrive-MD V3 and clones: 187 KB/s in the menu mode, **no sdcard in the Genesis / 32X game mode** (console, a clone) |
| [`doom32xsd/`](doom32xsd/README.md) | **a whole game on it**: DOOM32X_SDFX - the SD access code it uses on the PRO and the X7, and its FPGA sound core for the PRO (`mega-pro.rbf`: kit 6, music streamed from the sdcard in stereo at 44,100 Hz, and the smaller kit 3; with its source and how to use it in another game) |
| [`rbf/`](rbf/README.md) | **the built sound cores for the PRO**: `kit7/mega-pro.rbf` (stereo 44,100 Hz music at 8 bits a sample, streamed from the sdcard), `kit6/mega-pro.rbf` (the same at 4 bits) and `kit3/mega-pro.rbf` (the smallest) |
| [`medpro/probe/`](medpro/probe) | the console probe (a 32X ROM from the EverDrive menu, no Sega CD): registers, MCU, file, bulk speed and check, FIFO speed and check, the CPUs during a copy |

The plan for every new cart: a probe first (does anything answer from the game side; can a file be opened and read;
how fast in each mode; is the data right; what may the CPUs do meanwhile), run on a console, its photographs read
into a table here; a driver only after that.

## In an emulator

[ares_android](https://github.com/MicroNut99/ares_android) models the Pro's MCU: the FIFO file commands (a folder as
the sdcard, `ARES_EDIO_SD=<folder>`) and, on its `dvfx` branch, the bulk copy with SYSSTAT's strobe and busy bit and a
CPU's cart read during a copy reading `0xD0D0` as on the console. Its MCU timer steps a millisecond a read, so speeds
measured there mean nothing. A green emulator run is never a console pass.

The X7 (`--ramcart-type x7 --sdcard <folder|image>`): the sdcard's SPI port at `0xA130E0`-`E7` as the console has it, from
branch `x7sd-console` on (v1.18's register map was a guess and is wrong). The X7 SD probe runs to its end there with the
console's data and sums, and a 68000 read of the cart with RV = 1 is reported (`ARES_RV68K_TRAP=1` stops on it).

## Known limits

- **Mega EverDrive PRO: MD+ and the sdcard exclude each other** (console, 21 Dec 2026): with MD+ on (a `.cue` beside the
  ROM) the MCU leaves the sdcard's commands unread, MD+ has no file commands, and a game cannot turn MD+ on later.
  A game reading the sdcard needs its music from elsewhere. [medpro/README.md](medpro/README.md) section 4b.
- The ROM header: a 32X SSF ROM declaring save RAM with I/O `J6CM` got no answer from the MCU; `J6` and no save RAM
  did (section 4b).

## Not known yet

- **`CMD_ROM_PATH` (0x31), a game asking the PRO which file it was started from, with a newer firmware.** On this PRO it gives no
  answer: its firmware is version `0112` of 15 Feb 2024 (read with `CMD_SYS_INF`, 29 Dec 2026), and krikzz's sample says the command
  needs v24.xxxx or newer (the first of the date-numbered ones). Until then the games keep their files in a folder with a fixed name.
- One PRO, one X7, one X5, and one or two sdcards so far.
- Loading in the background (above) in a whole game, with a game's own FPGA core, and into the 512 KB SRAM chip.

## Licence

MIT. The PRO's protocol is krikzz's (github.com/krikzz/mega-ed-pub, MIT: [medpro/probe/LICENSE-krikzz.md](medpro/probe/LICENSE-krikzz.md)),
and the X series' registers are from his `extended_ssf-v2.txt`. The probes' start-up code is Chilly Willy's Sega CD / 32X
support code (MIT, Joseph Fenton: `LICENSE-ChillyWilly.md` beside each probe). No game data, ROMs, BIOS or sdcard images
are in this repository.

## Credits

krikzz (the carts, his protocol and notes), Chilly Willy (the start-up code), the public sources on the X series
(blog-5et, Kilo on Sonic Retro, SpritesMind), DejaVu (the probes' font), ares (the emulator). Everyone, with what they
made: [CREDITS.md](CREDITS.md).

## Survey: krikzz's repositories (27 Dec 2026)

All 19 public repositories of [github.com/krikzz](https://github.com/krikzz), read in source for one thing: **does it
let a program running on the console reach files on the cart's sdcard** (and, beside it, load an FPGA core of its own)?
Each at the commit named. **Read, not run:** apart from the Mega EverDrive PRO and the X7 (the table at the top), nothing
below has been on a console here.

### What matters most

- **krikzz now ships this function himself, for the PRO: SSF-FS** (`mega-ed-pub/ssf-fs`, added 4 Dec 2026). A ROM of
  any size: its first 8 MB sit in the cart's first memory chip, and any 512 KB bank above that is read from the ROM's
  own file on the sdcard when the game asks for it, into a 14-bank cache in the second chip (the least recently used bank
  goes). His figures and rules agree with what was measured here: about 100 ms for a 512 KB bank (5 MB/s; here 5,070
  KB/s), the second chip not readable while the MCU copies into it, so the bank-switch code and the interrupt handlers
  stay in the first 8 MB. It uses the same MCU commands as this repository's driver (the ROM's path 0x31, open 0xC9,
  seek 0xCF, copy to cart memory 0xCB). On other carts and in emulators the same game falls back to plain bank
  switching. It caches banks of one file; the driver here opens any file and can write.
- **Mega-RV** (`mega-rv`, 16 Dec 2026): his engine for Doom and Duke Nukem 3D on the PRO. A RISC-V CPU in the cart's
  FPGA runs the game and reads the WAD / GRP from the sdcard while it plays ("Keep the card inserted during play"),
  through the same MCU file commands. Each game brings its own FPGA core as `mapper.rbf` in its folder.
- **The Mega EverDrive CORE** (a newer cart, in `mega-ed-pub` since Nov 2024) has the same MCU and file commands, but
  one memory chip: his SSF-FS does not run on it, because a copy would land in the memory the game runs from. Its FPGA
  core file is `mega-core.x25` beside the ROM (the PRO: `mega-pro.rbf`).
- **An FPGA core can be loaded by command**: `CMD_FPG_SDC` (0x1F, from a file on the sdcard) is in the Mega, Turbo, N8
  and GBA PRO libraries, beside `CMD_FPG_USB` and `CMD_FPG_FLA`. Not tried here.
- **Programs tied to a file type** (`mega-ed-pub/edapp`, firmware 4.08 on): a file whose extension matches a folder in
  `MEGA/edapp` is started with that folder's `app.md`, which gets the file's data or its path, and its own `mapper.rbf`.

### Every repository

| Repository (commit, last change) | What it is | FPGA | Total RAM on the cart | A program on the console reaching the sdcard |
|---|---|---|---|---|
| `mega-ed-pub` (80708be, 2026-12-04) | Mega EverDrive PRO / CORE: the MCU library (`edio`), FPGA mappers, SSF-FS, the Extended-SSF specification, MegaColor player | **PRO:** Cyclone IV E `EP4CE15F23C8` (15,408 logic elements). **CORE:** Cyclone 10 LP `10CL006YU256C8G` (6,272) | **PRO:** 16 MB (two 8 MB PSRAM chips) + a 512 KB SRAM chip + the save memory. **CORE:** 8 MB (one PSRAM chip: "CORE has no PSRAM1") | **Yes**: the MCU's file commands 0xC3-0xDA (open, read, read into cart memory, write, seek, folders), the raw disk 0xC0-0xC2. **Proven here on the PRO.** |
| `mega-rv` (221dbbd, 2026-12-16) | Doom and Duke Nukem 3D on the PRO, a RISC-V CPU in the FPGA | PRO: `EP4CE15F23C8` | PRO: 16 MB | **Yes**: the game's data read from the sdcard during play, same commands |
| `doom-68k` (31529ea, 2020-12-02) | An earlier Doom for the PRO (68000, some FPGA help) | PRO: `EP4CE15F23C8` | PRO: 16 MB | **Yes**: the WAD opened and read from the game's folder by the MCU's file commands |
| `mega-ppm` (84be6bd, 2025-07-22) | A custom mapper for the PRO with a RISC-V core written to stand in for the cart's MCU | PRO: `EP4CE15F23C8` | PRO: 16 MB | Its `mcu/everdrive.c` has the same file commands; what it does with them was not read through |
| `megadoctor` (46af45f, 2026-05-27) | A console diagnostics tool on the PRO / CORE, over USB | PRO: `EP4CE15F23C8`. CORE: `10CL006YU256C8G` | PRO: 16 MB. CORE: 8 MB | No file use found |
| `turbo-ed-pub` (b4109cf, 2026-10-26) | Turbo EverDrive PRO / CORE (PC Engine) | **PRO:** Cyclone IV E `EP4CE15F17C8` (15,408). **CORE:** Cyclone 10 LP `10CL006YU256C8G` (6,272) | 16 MB in the library (two 8 MB memories, `SIZE_RAM0` / `SIZE_RAM1`); whether the CORE has both is not stated | **By its library, yes**: the same command set (0xC9 open, 0xCA read, 0xCB into cart memory, 0xCC write...); `mul-app` shows a program with its own FPGA core. Not run here |
| `edn8-pro-pub` (1772250, 2026-10-26) | EverDrive-N8 PRO (NES) | Cyclone IV E `EP4CE6F17C8` (6,272) | 16 MB (8 MB program + 8 MB graphics memory) + 256 KB save memory | **By its library, yes**: the same command set; an NSF player and FPGA mappers as examples. Not run here |
| `gba-pro-pub` (cb1dc20, 2026-10-26) | EverDrive-GBA PRO | not stated in the repository | 32 MB for the ROM (`SIZE_ROM`), and a second memory for the menu, buffers and saves (its size not stated) | **By its library, yes**: the same command set ("copying file data into memory", "file system access"). Not run here |
| `ed64-pro-pub` (43014e2, 2026-10-14) | EverDrive-64 PRO | Cyclone 10 LP `10CL016YU256C8G` (15,408) | 128 MB (two 64 MB SDRAM chips) | **By its library, yes**: `ed_fs_file_open / read / read_fci / write`, folders, raw disk; its commands are grouped differently (0x80 for files). Not run here |
| `ed64-x-pub` (cd2b91e, 2021-11-21) | EverDrive-64 X series | not stated in the repository | not stated in the repository | **Yes, the X-series way**: no MCU for the program - it drives the sdcard itself (`bi_sd_*`, `diskRead`, with a FAT library) and can read sectors straight into ROM memory. Not run here |
| `gba-ed-pub` (addb513, 2024-12-15) | EverDrive GBA mini | not stated in the repository | not stated in the repository | **The X-series way**: the program sends the sdcard's own commands (`disk.c`); the sample reads the sdcard's first sector. Not run here |
| `open-ed` (703918e, 2024-06-18) | Open-ED, his open Genesis cart with no MCU and no FPGA | none (discrete logic) | 8 MB flash, of which 4 MB is a game; RAM in place of the game's upper 2 MB when switched in (the RAM chip's size is not stated) | The sdcard's SPI lines are bits of the cart's one control register (`0xA13000`), which its menu uses. Nothing in the design takes the register away from a game; not tried |
| `edlink` (44ed62d, 2026-10-26) | The PC's USB tool for all PRO and CORE carts | - | - | Not console code, but it says the console's programs use the same commands as USB, through the FIFO port |
| `BattleCity-online` (4f0df33, 2019-12-18) | A Genesis game with network play over the cart's USB port | - | - | No: USB only (the older Mega EverDrives' Extended-SSF USB port) |
| `msu-md` (70a882d, 2024-12-14) | A Mega CD driver for CD audio from a cartridge game | - | - | No: the CD drive, not the sdcard |
| `flashkit` (e3f3a81, 2024-12-14) | The FlashKit programmer / dumper | a CPLD: MAX II `EPM240T100C5` | - | No |
| `avrciczz` (259adce, 2024-12-14) | A CIC clone for an AVR chip | - | - | No |
| `ice40-nvcm` (6f6f1b9, 2024-06-30) | The iCE40 FPGA's programming protocol | - | - | No |
| `tot6502` (1fd34dd, 2024-12-14) | A 6502 core in SystemVerilog | - | - | No |

FPGA: the device each Quartus project in the repository names (the EverDrive-64 PRO's from its manual); the logic
element counts are the chips' own. RAM: from the libraries' memory sizes and krikzz's notes in the same repositories;
the PRO's 512 KB SRAM chip is the one measured here. "Not stated": the repository does not say, and nothing is guessed.

### This repository and krikzz's, side by side

Both use the MCU commands of krikzz's own library (`mega-ed-pub/edio/everdrive.c`). Beyond that each says things the
other does not.

**Stated here, not in krikzz's repositories:**

- **In-game writing to the sdcard by the console's own CPUs.** A game running on the console (a 32X game: the SH2s
  play it, the 68000 talks to the cart's MCU) writes its saves into a file on the sdcard while it runs, and they are
  there after a power-off: seen on a console, 25 Dec 2026. How: the file is made beforehand at its full size, 4 KB is
  rewritten in place and read back. From 29 Dec 2026 ([writeprobe/](writeprobe/README.md)) also: a file made by the game,
  64 KB added at its end, a new folder, and 2 MB of the cart's memory written by the MCU. **No program in krikzz's repositories does this**: his
  68000 programs (the `edio` sample, the MegaColor player, `doom-68k`, SSF-FS) carry the write commands in their
  library and never call them. The one game of his that writes, Mega-RV, does it from a CPU inside the cart's FPGA
  (below).
- **The 32X.** His repositories say nothing about it. Here: the MCU's registers answer only with RV = 1; that code runs
  from the 68000's work RAM with both SH2s kept off the cart; an SH2's cart reads during a bulk copy are all wrong,
  whatever RV is.
- **Figures read off a console**: 5,067-5,074 KB/s for a bulk copy over 7 MB, 32 KB in 7 ms, 350 KB/s through the FIFO
  into the CPU's RAM (157 with a plain loop); writing 467 KB/s that way and 1,261 KB/s from the cart's memory. (He gives one: about 100 ms for a 512 KB bank.)
- **MD+ and the sdcard exclude each other**: with a `.cue` beside the ROM the MCU leaves the file commands unread.
- **The ROM header**: a 32X SSF ROM declaring save RAM with I/O `J6CM` got no answer from the MCU.
- **`CMD_ROM_PATH` (0x31) gave no reply** on the firmware measured here. His SSF-FS depends on that command: the two do
  not agree, and the firmware versions may be why. Not settled.
- **Rules for a game's own FPGA core** beside the MCU: the MCU's copy takes the memory ahead of any mapper; decide
  "again or done" from synchronised signals only ([medpro/README.md](medpro/README.md) section 4).
- **The X7 measured**: a game doing SD + FAT32 itself at 939 KB/s, and writing, on a 32X. (He documents the registers.)
- **A cart ruled out**: the EverDrive-MD V3 clone, which is not his.
- **A sound core** that streams music from the sdcard through the PRO's 512 KB SRAM chip.
- **A bar**: faster than a 1x CD-ROM, the data right every time.

**Stated by krikzz, not here:**

- **Writing from a CPU inside the cart**: Mega-RV's Doom runs on a RISC-V CPU in the FPGA, not on the console's CPU.
  It makes a save folder for each WAD and writes save files, its settings and a crash log to the sdcard
  (`ed_fs_dir_make`, `FA_CREATE_ALWAYS`, `ed_fs_file_write`).
- **The first memory chip stays usable while the MCU copies into the second**: SSF-FS keeps its bank-switch code and
  the interrupt handlers running from the first 8 MB during a copy. Here the CPUs keep off the whole cart during a copy
  (on a 32X, RV = 1 takes the cart from the SH2s anyway). Not tried here on a plain Genesis.
- **A ROM of any size**, as a cache of banks from its own file (SSF-FS), with the same binary running on other carts
  and in emulators.
- **The ROM's own path from the MCU** (`CMD_ROM_PATH` with a path type: 0 the ROM, 1 the `.cue`).
- **The Mega EverDrive CORE**, and why SSF-FS does not run on it.
- **A core loaded by command** (`CMD_FPG_SDC`), a core per game as `mapper.rbf`, programs tied to a file type.
- **A CPU inside the FPGA** reading the sdcard itself (Mega-RV).

**To do from this:** a probe for the Mega EverDrive CORE; `CMD_ROM_PATH` tried again with the firmware noted; the
first chip read by the 68000 during a copy into the second, on a plain Genesis. His other PRO carts (PC Engine, NES,
GBA, N64) show the same commands in their libraries; each needs its own probe on a console before this repository says
it works there.

### What krikzz's code is missing (27 Dec 2026)

From the same reading of his 19 repositories. "Missing" means: not in his published code; it says nothing about what
his carts can do.

1. **Anything for the 32X.** No file of his mentions it. On a 32X the cart's sdcard commands answer only with RV = 1,
   with both SH2s kept off the cart and the code running from the 68000's own RAM. His library, as published, does not
   run inside a 32X game.
2. **A program on the console's own CPUs that writes to the sdcard.** His 68000 programs (the `edio` sample, the
   MegaColor player, `doom-68k`, SSF-FS) carry the write commands in their library and never call one. His one game that
   writes, Mega-RV, does it from a CPU inside the cart's FPGA. Here a game on the console's CPUs writes its saves into
   a file and they are kept over a power-off.
3. **Music streamed from the sdcard under a running game on the console's CPUs, through a sound core.** His audio from
   the sdcard is the MegaColor player's (sound packed into each picture of a video file, in a player, not a game) and
   Mega-RV's (the game inside the FPGA). Here: 44,100 Hz stereo music streamed while the 32X runs the game, with six
   effect voices, in three qualities.
4. **Figures and limits read off a console.** He gives one figure (about 100 ms for a 512 KB bank). Here: 5,070 KB/s
   in bulk, 157 KB/s through the FIFO, 32 KB in 7 ms; MD+ and the sdcard exclude each other; a 32X SSF header declaring
   save RAM with I/O `J6CM` gets no answer from the MCU.
5. **The X series' sdcard from a game.** None of his repositories has the Mega EverDrive X series' sdcard registers or
   a driver for them. Here: the X7 read at 939 KB/s and written on a console, the game doing SD and FAT32 itself.
6. **A time limit on every wait.** His library's loops wait for the MCU without one (`edio/everdrive.c`: the FIFO
   reads). The driver here gives up, so a game does not hang on another cart or in an emulator.

**Not missing** (earlier notes here said otherwise, and were wrong): his code does open a file by name and read it
during play (`doom-68k` reads its WAD so), and it does play video with sound from the sdcard (the MegaColor player).

**What his has that this repository does not:** a ROM of any size from one file (SSF-FS); a game that makes new files
and folders (Mega-RV); a core loaded by command; the Mega EverDrive CORE; the first memory chip in use while the MCU
copies into the second.
