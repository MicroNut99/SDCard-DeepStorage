# The sound core for the Mega EverDrive PRO: `mega-pro.rbf`

Put one of these beside your `.32x` on the SD card, with the name `mega-pro.rbf` (and no `.cue` there). The cart loads
it into its FPGA when the ROM starts. It is krikzz's own SSF mapper, unchanged, with a sound player beside it: 6 effect
voices and a music voice, through the cart's own audio output. No Sega CD needed.

**All three files here are for the Mega EverDrive PRO. None is for the X7**: the X series cannot load an `.rbf`. An X7
game reads the SD card without one, and its CD music and sampled effects come from a Sega CD.

| | **NEWEST: kit 7** (best sound) | kit 6 (half the data, half the game time) | OLD: kit 3 (smallest) |
|---|---|---|---|
| File | [`kit7/mega-pro.rbf`](kit7/mega-pro.rbf) | [`kit6/mega-pro.rbf`](kit6/mega-pro.rbf) | [`kit3/mega-pro.rbf`](kit3/mega-pro.rbf) |
| Cart | Mega EverDrive **PRO** | Mega EverDrive **PRO** | Mega EverDrive **PRO** |
| Music | **stereo, 44,100 Hz, 8 bits a sample** | stereo, 44,100 Hz, 4 bits a sample | mono, 22,050 Hz, 4 bits a sample |
| How a track plays | **streamed** from the card while the game runs, any length | **streamed**, any length | copied whole into the cart first, 4 MB at most |
| Effects | 6 voices | 6 voices (the same) | 6 voices (the same) |
| Games | DOOM32X_SDFX V20, OpenLara32X_SDFX V5 | DOOM32X_SDFX V18 / V19, OpenLara32X_SDFX V4 | DOOM32X_SDFX V11-V15 |
| FPGA used | 11,826 logic elements (77 %) | 8,756 logic elements (57 %) | about 4,700 logic elements |
| Bytes | 249,161 | 227,170 | 200,863 |
| md5 | `b7ae805f086fd30e15fbb2bd1fc0f710` | `9486e2775be3ae3af9a3bca51b774f58` | `6e26bcf6f6904ef56ffff5c06f6bf2fb` |

All three have the same file name because the PRO only loads a file called `mega-pro.rbf`. The folder tells them
apart; the size in bytes does too, once the file is on your card. A newer core also plays the older ones' music files.
**A game asks for the core it was built for**: DOOM32X_SDFX V20 plays no music on kit 6, and V19's music files are not
V20's.

### Speed and bit rate of the music

| | NEWEST: kit 7 | kit 6 | OLD: kit 3 | an audio CD, to compare |
|---|---|---|---|---|
| Sample rate | **44,100 Hz** | **44,100 Hz** | 22,050 Hz | 44,100 Hz |
| Channels | **stereo** | **stereo** | mono | stereo |
| Bits a sample | **8** (ADPCM) | 4 (IMA ADPCM) | 4 (IMA ADPCM) | 16 |
| **Bit rate** | **706 kbit/s** | **353 kbit/s** | **88 kbit/s** | 1,411 kbit/s |
| Compression noise, under the music | **46-57 dB** | 28-34 dB | 28-34 dB | - |
| Read from the card | 88 KB a second, while it plays | 44 KB a second, while it plays | the whole track before it plays | - |
| On the card, a minute | 5.3 MB | 2.6 MB | 0.7 MB | 10.6 MB |
| Game time it takes | **3.4-3.9 % on the console** when both SH2s wait for each copy; **0.1-0.4 %** when they run on (console, 29 Dec 2026, [`../writeprobe/`](../writeprobe/README.md), `TRMUSIC1`) (DOOM32X_SDFX V20: 36.8-37.7 ms a second; OpenLara32X_SDFX V5: 34-39; no sample held) | 1.5-1.9 % on the console (15-19 ms a second) | none while it plays; the game stops for the load first | - |

The noise figures are measured on four music tracks (two loud, two quiet): kit 7's 8-bit codes leave 19 to 22 dB less
noise than the 4-bit ones - about a tenth of it.

The sound effects are the same on all three: 16-bit, 11,025 Hz, mono sounds placed left to right by the core.

**The music must be made into `MUSnn.BIN` files first. Step by step, from a WAV: [MUSIC.md](MUSIC.md).**

### What each one can and cannot do

| | NEWEST: kit 7 | kit 6 | OLD: kit 3 |
|---|---|---|---|
| Play 6 sound effects at once, in stereo, with pitch, distance and room echo | yes | yes | yes |
| Play music with no Sega CD | yes | yes | yes |
| Music in stereo | **yes** | **yes** | **no**, mono only |
| Music at 44,100 Hz (the full frequency range) | **yes** | **yes** | **no**, 22,050 Hz: nothing above about 10 kHz |
| Music at 8 bits a sample (a tenth of the 4-bit noise) | **yes** | **no**, 4 bits | **no**, 4 bits |
| Stream a track from the card while the game runs | **yes** | **yes** | **no**, the game stops while the whole track is copied in |
| Tracks of any length | **yes** | **yes** | **no**, 4 MB a track (about 6 minutes) |
| Play the older cores' music files | yes, kit 6's and kit 3's | yes, kit 3's | - |
| Play a newer core's music files | - | **no**, not kit 7's 8-bit files | **no** |
| Uncompressed CD-quality music | **no**, 8-bit ADPCM: half of a CD's data | **no**, 4-bit ADPCM: a quarter | **no**, 4-bit ADPCM |
| Play WAV or MP3 files | **no**, convert them first: [MUSIC.md](MUSIC.md) | **no** | **no** |
| Play two music tracks at once | **no** | **no** | **no** |
| Add sound to a game that was not written for it | **no** | **no** | **no** |
| Draw graphics or speed a game up | **no**, sound only | **no**, sound only | **no**, sound only |
| Work beside MD+ (a `.cue` by the ROM) | **no**, MD+ blocks the game's access to the card | **no** | **no** |
| Work on the X7 or the CORE | **no** | **no** | **no** |

All three ran on the console: kit 3 under DOOM32X_SDFX V11-V15 (22 Dec 2026), kit 6 under DOOM32X_SDFX V18 / V19 and
OpenLara32X_SDFX V4 (25 Dec 2026), kit 7 under DOOM32X_SDFX V20 (27 Dec 2026: "The new 8bit rbf works"; 36.8 and 37.7 ms a second for the music in two
levels, 0 samples held - the emulator had said 38) and OpenLara32X_SDFX V5 (27 Dec 2026: 34-39 ms a second, 0 held).

## Making music for it

The core plays its own `MUSnn.BIN` files, not WAV. **[MUSIC.md](MUSIC.md)** shows how to turn a WAV into one (and back,
to hear it on a computer), with two small tools that need only Python: [`tools/`](tools).

## Are these cores tied to a game? No

The `.rbf` knows nothing about the game it runs under. It is krikzz's stock mapper with a sound player beside it. The
player takes a small set of commands (play this sound on this voice, start the music, set a volume) and plays files in
two formats: a bank of sound effects and a music track. DOOM32X_SDFX and OpenLara32X_SDFX use the very same file:
OpenLara ran on the console with the `.rbf` built for DOOM, no rebuild.

What it is tied to:

- **The cart.** The Mega EverDrive PRO only. It is built for that cart's FPGA chip, so it does not work on the X7 or
  the CORE.
- **A few rules the game must keep.** The ROM leaves its last 1 KB below 4 MB free (cart `0x3FFC00-0x3FFFFF`): that is
  where the core listens for commands and answers with its status. The game leaves the memory the core plays from
  alone (the cart's second memory chip for the effects' bank, its small SRAM chip for the music stream).
- **The file formats.** Sounds and music are converted with the tools in
  [`../doom32xsd/fpga/tools/`](../doom32xsd/fpga/tools).

So any 32X game on the PRO can use it, but the game has to be written to talk to it. Dropping the `.rbf` beside an
unmodified game does nothing: that game never sends it a command.

Across versions: a game written for the older core should work on the newer one, because the newer one only adds
commands, and the game reads the kit number to know what it may ask for. That is checked in simulation (kit 7 plays
kit 6's and kit 3's files sample for sample as its model does); an older game has not been tried on a newer core on a
console.

This is about these sound cores. An FPGA core that draws a game's picture, or runs its machine, is another matter: such
a core is built around one game.

The rules in full, the commands, the file formats, the source and how to build it:
[../doom32xsd/README.md](../doom32xsd/README.md#the-sound-core-mega-prorbf).

Mega EverDrive PRO only (not the CORE, not the X series). MIT; krikzz's mapper tree is MIT
([../doom32xsd/LICENSE-krikzz.md](../doom32xsd/LICENSE-krikzz.md)).
