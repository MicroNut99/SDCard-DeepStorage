# DOOM32X_SDFX: DOOM on the 32X from the SD card

The first full game built on this repository's findings: **DOOM CD32X Fusion with its WADs, sound and music read from the
flash cart's SD card while it runs**, instead of from a disc in a Sega CD. One 4 MB `.32x` and a folder of files.

The game: [MicroNut99/D32XR_FX](https://github.com/MicroNut99/D32XR_FX), branch `sdcard`. This folder holds the parts
that are about the SD card and the cart's FPGA, taken from that build as they are:

| Here | What |
|---|---|
| [`src/sd_fs.c`](src/sd_fs.c) | the 68000's SD access: the Mega EverDrive PRO's MCU, and the calls the game makes |
| [`src/x7_sd.h`](src/x7_sd.h) | the same calls for the Mega EverDrive X7: the card by SPI, FAT32, a cache in the cart's memory |
| [`src/fx_cmds.c`](src/fx_cmds.c) | the SH2's side of the sound core: effects and music commands |
| [`rbf/kit7/mega-pro.rbf`](../rbf/kit7/mega-pro.rbf) | **the sound core for the Mega EverDrive PRO**, built: kit 7 - 6 effect voices, and music streamed from the card in stereo at 44,100 Hz, 8 bits a sample |
| [`rbf/kit6/mega-pro.rbf`](../rbf/kit6/mega-pro.rbf) | the core before it, built: kit 6 - the same with 4 bits a sample (half the data, half the game time) |
| [`rbf/kit3/mega-pro.rbf`](../rbf/kit3/mega-pro.rbf) | the smaller core before it, built: kit 3 - the same effects, music mono at 22,050 Hz, a whole track in the cart first |
| [`fpga/`](fpga) | the core's source: the C model, the RTL, the mapper wrapper, the Quartus project, the test bench, the tools |
| [`tools/`](tools) | `make_sd_dir.py` (the folder's listing), `make_x7sav.py` (the X7's empty save file), `rvlint.py` (the build check) |

No game data is here: no WADs, sounds or music. The tools make the card's files from your own.

## On the console

| Cart | What ran | When |
|---|---|---|
| **Mega EverDrive PRO**, no Sega CD | the games from the card, effects and music from the FPGA core. The owner: "Works on both. Perfect" (V7), "completely passes the function and stability test" (V10) | 22 Dec 2026 |
| **Mega EverDrive PRO** + Sega CD | the same, with CD music from a disc in the drive | 22 Dec 2026 |
| **Mega EverDrive X7** + Sega CD | the games from the card, sound through the Sega CD. The owner: "No FMV on the X7, otherwise working well" (X7 V5) | 23 Dec 2026 |

| **Mega EverDrive PRO**, no Sega CD | **kit 6**: the music streamed from the card in stereo at 44,100 Hz while the game runs (V17: 22,050 Hz, "music plays"; V18: 19.0 ms a second of the game's time for it, measured on the console; V19, the levels halved: "sound really good") | 24-25 Dec 2026 |

Not yet on a console: the PRO's saves kept over a power-off, the intro video on the X7 (X7 V6: the ares emulator only).

## The card

```
/DOOM32X_SDFX/                the folder's name is fixed: the game opens /DOOM32X_SDFX/<name>
    DOOM32X_SDFX_Vnn.32x      the game (it can be anywhere on the card; here is simplest)
    mega-pro.rbf              PRO only: the sound core. Beside the .32x, with this exact name
    DIR.BIN                   the list of the files (tools/make_sd_dir.py)
    DOOM.WAD ...              the game's WADs
    SOUNDS.WAD                the effects for a Sega CD's PCM chip
    SFXBANK.BIN               PRO: the effects for the sound core (fpga/tools/make_sfxbank.py)
    MUS02.BIN ... MUSnn.BIN   PRO: the music for the sound core, one file a CD track (fpga/tools/make_music.py)
    IDLOGO.ROQ                the intro video
    DOOM32X.SAV               X7: the save file (tools/make_x7sav.py)
```
**No `.cue` beside the `.32x` on the PRO.** With one, the EverDrive turns MD+ on, and then its MCU no longer answers
the card's commands ([medpro/README.md](../medpro/README.md), section 4b).

## How the game reads the card: Mega EverDrive PRO

The 68000 does it, through the cart's MCU (krikzz's edio protocol; the registers at `0xA130D0`). `src/sd_fs.c`:

| The game asks for | `sd_fs.c` | How |
|---|---|---|
| is the card there? | `sd_probe` | the MCU's status (tried up to four times), the card mounted, `DIR.BIN` found |
| the list of files | `sd_dir` | `DIR.BIN`, in the form the Sega CD's directory call gives |
| a file | `sd_open`, `sd_length` | by name, in the fixed folder |
| a piece of it | `sd_read` | **the FIFO**: 512 bytes a command (`FRD`), straight into the 32X's frame buffer, as words. About 157 KB/s |
| the effects' bank | `sd_probe`, `sd_sfxpack` | **the bulk copy** (`FRD_MEM`): the MCU writes the file into the cart's second memory chip itself, about 5 MB/s |
| a music track | `sd_music` | the bulk copy, to cart `0xA00000` |
| an FM song | `sd_song`, `sd_songrd` | the bulk copy into the first chip's free half (bank 8); the 68000 then reads it a piece at a time through window 6 |
| the intro video | `sd_roq`, `sd_roq_end` | the bulk copy into banks 8-9; windows 4 and 5 show them while it plays |

The rules it follows, each one from a console run (the measurements are in [medpro/](../medpro/README.md)):

1. **The MCU's registers answer only with RV = 1** on a 32X. So every function that touches them is in work RAM
   (`SD_ATTR`: the `.data` section), with the 68000's interrupts off, and uses no string or table from the cart.
2. **With RV = 1 nothing may read the cart.** Both SH2s wait in a loop in their own RAM first (`sd_park` /
   `sd_unpark`: the game's "wait" interrupt to both SH2s, and its "go on" after). `tools/rvlint.py` checks the linked
   68000 program for a cart address in any such function and stops the build.
3. **Every wait has a limit**: no MCU, or another cart, means "no card", never a hang.
4. **A bulk copy owns the memory chip it writes.** The sound core is told to stop reading (`ALLOFF`, `MUSOFF`) before
   the MCU writes a bank or a track.
5. **The frame buffer takes words.** A 0 byte written alone is dropped, so an odd byte is put back into its word.

## How the game reads the card: Mega EverDrive X7

The X series has no MCU for a game. The card is on an SPI port of the cart (`0xA130E0`, `0xA130E6`), so the game does
it all itself: the SD commands, FAT32, the files. `src/x7_sd.h` is included by `sd_fs.c` in place of the MCU's part and
gives the same calls. Measured on the X7: 202 KB/s ([xseries/x7sd/](../xseries/x7sd/README.md)).

- **A cache in the cart's memory.** There is no bulk copy, so the sectors read are kept in the cart's memory past the
  game's 4 MB (banks 8-27, found and tested at the start). A level started again comes from the cart.
- **The save is a file**, `DOOM32X.SAV`: the X7's own save area is lost at a power-off. The game writes only that
  file's own sectors, and only while they carry its mark; it never touches the FAT.
- **Sound needs a Sega CD** (its tray can be empty): the X series has no FPGA a game can load a core into.
- The same RV rules as above, and one more: **a 68000 read of the cart with RV = 1 never ends** on the console.

## The sound core: `mega-pro.rbf`

A Mega EverDrive PRO loads `mega-pro.rbf` into its FPGA when it lies in the same folder as the ROM that is started.
This one is **krikzz's own SSF mapper, unchanged, with a sound core beside it**. The game runs as on the stock cart,
and the core adds, through the cart's own audio output (the one MD+ uses):

- **6 effect voices**, 16-bit stereo at 44,100 Hz: left / right volume, pitch, a low-pass for distance, a room echo
- **1 music voice**: a track from the card

So a 32X game on the PRO has full sound **with no Sega CD attached**, and the two SH2s spend nothing on mixing.

Three builds are in [`../rbf/`](../rbf/README.md), compared there side by side: **kit 7** (the newest: the music at 8
bits a sample, 706 kbit/s; DOOM32X_SDFX V20; 11,826 logic elements, md5 `b7ae805f086fd30e15fbb2bd1fc0f710`; on the
console 27 Dec 2026), kit 6 and kit 3. `fpga/` here is kit 7's source. The table below is kit 6 against kit 3; kit 7
is kit 6 with the 8-bit codes (`fpga/model/doomsfx.h` `SFX_MUSIC_8BIT`: 19-22 dB less noise on the tracks measured),
a queue of 256 words filled 4 a sample, and twice the data: 88 KB a second, and 36.8-37.7 ms a second of the game's time
on the console (3.7 %; the emulator had said 38), with no sample held.

| | **kit 6** - [`rbf/kit6/mega-pro.rbf`](../rbf/kit6/mega-pro.rbf) | kit 3 - [`rbf/kit3/mega-pro.rbf`](../rbf/kit3/mega-pro.rbf) |
|---|---|---|
| Music | **stereo, 44,100 Hz, 4-bit IMA ADPCM** (44 KB a second: a quarter of a CD's data), **streamed**: a track of any length plays while it comes from the card | mono, 22,050 Hz, 4-bit IMA ADPCM; the whole track copied into the cart first, 4 MB at most (about 6 minutes) |
| Also plays | kit 3's files (mono), stereo and 22,050 Hz files, a file copied whole into the cart (beside the bank, or from the chip's start for a game with no bank) | |
| What the music costs the game | 19 ms a second on the console (1.9 %): both SH2s wait while the MCU copies each 8 KB piece | nothing while it plays; the game stops for the whole copy before it (about a second for 4 MB) |
| File | 227,170 bytes, md5 `9486e2775be3ae3af9a3bca51b774f58`. DOOM32X_SDFX V18, V19 | 200,863 bytes, md5 `6e26bcf6f6904ef56ffff5c06f6bf2fb`. DOOM32X_SDFX V11-V15 |
| Size (Quartus Lite 25.1) | 8,756 logic elements (57 %), 376,832 memory bits (73 %), every slack positive (the tightest 0.150 ns) | 4,706 logic elements (31 %) for kit 2b; kit 3 adds the music voice |
| Source | this repository's history (the commit before kit 7's) | this repository's history: commit `e220095`, `doom32xsd/fpga/` |

Both: Mega EverDrive PRO only (Cyclone IV EP4CE15; not the CORE, not the X series). MIT; krikzz's mapper tree is MIT
([LICENSE-krikzz.md](LICENSE-krikzz.md)).

**Is the `.rbf` tied to DOOM? No.** It knows nothing of the game: it is the stock mapper plus a sound player that
takes commands and plays files in two formats (below). Any 32X game on the PRO that keeps the six rules below can use
the same file; a second game (OpenLara32X_SDFX; on the console, 25 Dec 2026) uses kit 6's music voice with no effects bank
at all. A game written for an older kit should run on a newer one: the commands only grew, kit 6 plays a kit 3 file
sample for sample as its model does (Verilator), and the game reads the kit number to know what it may ask for - but
DOOM's kit 3 versions have not been tried on kit 6 on a console. What is fixed: the cart (PRO), the command window at the end of the first 4 MB, and the two memory chips it plays
from.

### Using it in your own game

1. **Put `mega-pro.rbf` beside your `.32x`**, with that name. No `.cue` there.
2. **Keep the end of your ROM free.** The core answers reads of cart `0x3FFE00-0x3FFFFF` (its status), and reads of
   `0x3FFC00-0x3FFDFF` are its commands. A 4 MB ROM must end below `0x3FFC00`.
3. **Leave the cart's second memory chip to the core** (banks 16-31, cart `0x800000` on). Your game maps none of it.
4. **Ask if the core is there**: status word 0 (`0x3FFE00`) reads `0x5346` ('SF'), word 1 the kit (3, 6 or 7). Without the
   `.rbf` those addresses read the cart's memory.
5. **Load the sounds**: the 68000 has the MCU copy `SFXBANK.BIN` to cart `0x800000` (2 MB at most), with the bulk copy
   (`sd_fs.c` `ram_tomem`). **Music, kit 6: streamed** - the 68000 has the MCU copy the track 8 KB at a time into the
   cart's 512 KB SRAM chip (the MCU's address `0x1000000`; krikzz's mapper does not use that chip) as a ring
   (`sd_fs.c` `sd_stream_open`, `sd_stream_piece`), and the SH2 asks for the next piece when the core's place (status
   word 8) leaves room (`fx_cmds.c` `fx_stream_feed`). The core plays through a queue of its own, so a copy never
   interrupts it. Music, kit 3: the whole track to cart `0xA00000` (4 MB at most) before it plays.
6. **Send commands by reading.** The SH2s cannot write the cart, so a read of `0x3FFC00 + 2b` sends the byte `b`. Read
   past the cache (`0x22000000 +` the address). `src/fx_cmds.c` has every command as a small function.

| Command | Bytes after it (each 0-127) | Does |
|---|---|---|
| `0x80 + voice` PLAY | sound, left, right, pitch high, pitch low, muffle, reverb | starts a sound on voice 0-5 |
| `0x90 + voice` UPDATE | left, right, pitch high, pitch low, muffle, reverb | changes a playing voice |
| `0xA0 + voice` STOP | | stops it |
| `0xB0` ROOM | size, mix | the echo: its delay (46-254 ms) and how much is heard |
| `0xC0` ALLOFF | | every effect voice stopped |
| `0xD0` MUSIC | volume, flags (bit 0: loop; kit 4 on, bit 1: the file is at `0x800000`; kit 5 on, bit 2: the stream) | the music from its start |
| `0xE0` MUSOFF | | the music stopped |
| `0xF0` MUSVOL | volume | the music's volume |

Pitch is 14 bits: 1024 plays the sound at its own rate (11,025 Hz). Status word 2 (`0x3FFE04`): bits 0-5 the voices
playing, bit 8 the music playing. Words 3 and 4 count the commands and the bad bytes. Kit 6: word 8 (`0x3FFE10`) the
stream's place (the ring's word the core fetches next, / 4), word 9 (`0x3FFE12`) the samples the stream held because
its queue was empty (29-30 a track on the console, once at its start). The whole interface, with the
two file formats, is [`fpga/model/doomsfx.h`](fpga/model/doomsfx.h).

**Leave headroom.** A voice at volume 127, or the music at 127, is the core's whole output range, and the mix clamps.
DOOM V18 sent both at full scale: on the console busy scenes crackled. V19 sends the voices at 0-63 and the music at
0-64 (half), and the crackling was gone. `fx_cmds.c` has V19's levels.

### The files it plays

(From a WAV, step by step, with tools that need only Python: [../rbf/MUSIC.md](../rbf/MUSIC.md).)

- **`SFXBANK.BIN`** (`fpga/tools/make_sfxbank.py`): 'SB', the count, a table of start and length, then the sounds as
  16-bit mono at 11,025 Hz. The tool reads DOOM's `SOUNDS.WAD`; for another game, write the same layout.
- **`MUSnn.BIN`** (`fpga/tools/make_music.py <a disc's .cue, or a folder of TrackNN.wav> <folder>`): each audio track
  as IMA ADPCM, 4 bits a sample - 'MU', a flags word (bit 0 stereo, bit 1 44,100 Hz), the count of frames, then a byte
  a stereo frame (the left sample's nibble high) or a byte for two mono samples. Kit 7: 8-bit codes (flags bit 2), a
  byte a sample, left then right - what the tool writes now (`--4bit`: kit 6's files). Kit 6: stereo at 44,100 Hz, the whole
  track (`--22k`: 22,050 Hz, half the size, nothing above 10 kHz). Kit 3 plays mono 22,050 Hz files only (the tool as
  it was in commit `e220095`).

### Its source, and building it

| | |
|---|---|
| `fpga/model/` | **the definition**: the core in C. The RTL and the emulator's model give the same samples, word for word |
| `fpga/rtl/doomsfx_core.sv` | the core |
| `fpga/mapper/` | `map_doomsfx.sv`: krikzz's `map_ssf` with the core beside it; `hub.sv`: his mapper hub with that in the SSF mapper's place |
| `fpga/sim/` | Verilator: the RTL against the model (0 samples different) |
| `fpga/quartus/` | the project and `build_doomsfx.bat`: set its two paths (Quartus Lite, your copy of krikzz's `mega-ed-pub/fpga`), run it, and `mega-pro.rbf` is beside it in 5-10 minutes |
| [`../rbf/`](../rbf) | the two built files |

It builds inside krikzz's FPGA tree ([krikzz/mega-ed-pub](https://github.com/krikzz/mega-ed-pub), MIT): the `.bat`
copies these files in and uses his `map_ssf.sv` as it is. For the emulator, the model is in the ares build this
project tests with ([MicroNut99/ares_android](https://github.com/MicroNut99/ares_android), `main` has kit 6; kit 7: branch `doomsfx-kit7`).

## Building these files into a game

`sd_fs.c` is DOOM's file as it is, so it names DOOM's own things. What it needs from a game:

- `sd_park()` / `sd_unpark()`: stop both SH2s in their RAM, and let them go on. In DOOM these are its `sh2_wait` /
  `sh2_cont` (a command interrupt to both SH2s, answered in COMM0 and COMM4).
- `bump_fm()`: DOOM's FM music refill, called during long reads. Leave it empty elsewhere.
- Built with `-DCARTSD` for the PRO; `-DCARTSD -DCARTX` for the X7 (`x7_sd.h` in place of the MCU's part).
- Linked so that `.data` is in the 68000's work RAM, then `tools/rvlint.py <the 68000 .elf>` after every link.

The licences: these files are MIT ([LICENSE](../LICENSE)). The MCU's protocol and the mapper tree are krikzz's, MIT
([LICENSE-krikzz.md](LICENSE-krikzz.md)). DOOM's engine is not here; it has its own licence in its repository.
