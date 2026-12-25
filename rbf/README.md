# The sound core for the Mega EverDrive PRO: `mega-pro.rbf`

Put one of these beside your `.32x` on the SD card, with the name `mega-pro.rbf` (and no `.cue` there). The cart loads
it into its FPGA when the ROM starts. It is krikzz's own SSF mapper, unchanged, with a sound player beside it: 6 effect
voices and a music voice, through the cart's own audio output. No Sega CD needed.

| | File | Music | Size |
|---|---|---|---|
| **kit 6** (use this one) | [`kit6/mega-pro.rbf`](kit6/mega-pro.rbf) - 227,170 bytes, md5 `9486e2775be3ae3af9a3bca51b774f58` | stereo, 44,100 Hz, 4-bit ADPCM, **streamed from the card while the game runs** (any length); also plays everything kit 3 plays | 8,756 logic elements (57 %) |
| kit 3 (the smaller, older one) | [`kit3/mega-pro.rbf`](kit3/mega-pro.rbf) - 200,863 bytes, md5 `6e26bcf6f6904ef56ffff5c06f6bf2fb` | mono, 22,050 Hz, 4-bit ADPCM, the whole track copied into the cart before it plays (4 MB at most) | about 4,700 logic elements |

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
