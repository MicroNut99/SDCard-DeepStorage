# The sound core for the Mega EverDrive PRO: `mega-pro.rbf`

Put one of these beside your `.32x` on the SD card, with the name `mega-pro.rbf` (and no `.cue` there). The cart loads
it into its FPGA when the ROM starts. It is krikzz's own SSF mapper, unchanged, with a sound player beside it: 6 effect
voices and a music voice, through the cart's own audio output. No Sega CD needed.

**Both files here are for the Mega EverDrive PRO. Neither is for the X7**: the X series cannot load an `.rbf`. An X7
game reads the SD card without one, and its CD music and sampled effects come from a Sega CD.

| | **NEW: kit 6** (use this one) | OLD: kit 3 (smaller) |
|---|---|---|
| File | [`kit6/mega-pro.rbf`](kit6/mega-pro.rbf) | [`kit3/mega-pro.rbf`](kit3/mega-pro.rbf) |
| Cart | Mega EverDrive **PRO** | Mega EverDrive **PRO** |
| Music | **stereo, 44,100 Hz** | mono, 22,050 Hz |
| How a track plays | **streamed** from the card while the game runs, any length | copied whole into the cart first, 4 MB at most |
| Effects | 6 voices | 6 voices (the same) |
| Games | DOOM32X_SDFX V18 and later, OpenLara32X_SDFX V4 | DOOM32X_SDFX V11-V15 |
| FPGA used | 8,756 logic elements (57 %) | about 4,700 logic elements |
| Bytes | 227,170 | 200,863 |
| md5 | `9486e2775be3ae3af9a3bca51b774f58` | `6e26bcf6f6904ef56ffff5c06f6bf2fb` |

Both have the same file name because the PRO only loads a file called `mega-pro.rbf`. The folder tells them apart; the
size in bytes does too, once the file is on your card. Kit 6 also plays kit 3's music files.

### Speed and bit rate of the music

| | NEW: kit 6 | OLD: kit 3 | an audio CD, to compare |
|---|---|---|---|
| Sample rate | **44,100 Hz** | 22,050 Hz | 44,100 Hz |
| Channels | **stereo** | mono | stereo |
| Bits a sample | 4 (IMA ADPCM) | 4 (IMA ADPCM) | 16 |
| **Bit rate** | **353 kbit/s** | **88 kbit/s** | 1,411 kbit/s |
| Read from the card | 44 KB a second, while it plays | the whole track before it plays | - |
| On the card, a minute | 2.6 MB | 0.7 MB | 10.6 MB |
| Game time it takes, on the console | 1.5-1.9 % (15-19 ms a second) | none while it plays; the game stops for the load first | - |

The sound effects are the same on both: 16-bit, 11,025 Hz, mono sounds placed left to right by the core.

**The music must be made into `MUSnn.BIN` files first. Step by step, from a WAV: [MUSIC.md](MUSIC.md).**

### What each one can and cannot do

| | NEW: kit 6 | OLD: kit 3 |
|---|---|---|
| Play 6 sound effects at once, in stereo, with pitch, distance and room echo | yes | yes |
| Play music with no Sega CD | yes | yes |
| Music in stereo | **yes** | **no**, mono only |
| Music at 44,100 Hz (the full frequency range) | **yes** | **no**, 22,050 Hz: nothing above about 10 kHz |
| Stream a track from the card while the game runs | **yes** | **no**, the game stops while the whole track is copied in |
| Tracks of any length | **yes** | **no**, 4 MB a track (about 6 minutes) |
| Play the other one's music files | yes, kit 3's | **no**, not kit 6's |
| Uncompressed CD-quality music | **no**, 4-bit ADPCM: a quarter of a CD's data | **no**, 4-bit ADPCM |
| Play WAV or MP3 files | **no**, convert them first: [MUSIC.md](MUSIC.md) | **no** |
| Play two music tracks at once | **no** | **no** |
| Add sound to a game that was not written for it | **no** | **no** |
| Draw graphics or speed a game up | **no**, sound only | **no**, sound only |
| Work beside MD+ (a `.cue` by the ROM) | **no**, MD+ blocks the game's access to the card | **no** |
| Work on the X7 or the CORE | **no** | **no** |

Both ran on the console: kit 3 under DOOM32X_SDFX V11-V15 (22 Dec 2026), kit 6 under DOOM32X_SDFX V18 / V19 and
OpenLara32X_SDFX V4 (25 Dec 2026).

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
commands, and the game reads the kit number to know what it may ask for. That is checked in simulation (kit 6 plays a
kit 3 file sample for sample as its model does); DOOM's kit 3 versions have not been tried on kit 6 on a console.

This is about these sound cores. An FPGA core that draws a game's picture, or runs its machine, is another matter: such
a core is built around one game.

The rules in full, the commands, the file formats, the source and how to build it:
[../doom32xsd/README.md](../doom32xsd/README.md#the-sound-core-mega-prorbf).

Mega EverDrive PRO only (not the CORE, not the X series). MIT; krikzz's mapper tree is MIT
([../doom32xsd/LICENSE-krikzz.md](../doom32xsd/LICENSE-krikzz.md)).
