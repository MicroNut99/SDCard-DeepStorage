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

**They are not tied to a game.** The core takes commands and plays files in two formats; any 32X game on the PRO that
keeps its few rules can use the same file. The rules, the commands, the file formats, the source and how to build it:
[../doom32xsd/README.md](../doom32xsd/README.md#the-sound-core-mega-prorbf).

Mega EverDrive PRO only (not the CORE, not the X series). MIT; krikzz's mapper tree is MIT
([../doom32xsd/LICENSE-krikzz.md](../doom32xsd/LICENSE-krikzz.md)).
