# x3probe - the Mega EverDrive X3 probe, on a Genesis with no 32X

**Not run on a console yet** (30 Dec 2026). Is the X3 the X5's hardware, for a game that keeps its files on the sdcard?

The one X3 at hand is wired to the motherboard of a Genesis model 2: a 32X goes into the console's slot, and the X3 is off
while anything is in there. So this is a plain Genesis ROM. That leaves little out: the sdcard is the 68000's business
on the whole X series, and with a 32X it is only spoken to with RV = 1, when the cart is on the 68000's bus as it is
here. What stays open is the other half, the SH2s reading the X3 with RV = 0.

    bash build.sh      -> out/X3PROBE/X3PROBE.BIN (4 MB) and X3SDDATA.DAT (2 MB of pattern, then a 64 KB save zone)

**Run:** the folder `X3PROBE` into the sdcard's root, nothing in the console's slot, start `X3PROBE.BIN`. About two minutes; then
its two pages take turns every 8 seconds. Film both, switch off, start it again: `RUNS IN THE FILE` must then say
`1 -> 2`. Don't copy X3SDDATA.DAT again in between, the count is in it.

## The screen

Lines 1 to 6 are [x5probe](../x5probe/README.md)'s, less the SH2s; the sdcard's side is the same file, `../x5probe/src-md/xs.c`,
compiled with the same flags. New here:

| Line | Means |
|---|---|
| `7 BANK 31 HAD`, `WROTE .. GOT` | the upper half of bank 31, where the X5 and the X7 have their save chip: four words changed, read, looked for in banks 0-15, and put back |
| `TAKES A WRITE, BOTH BYTES / ODD BYTES ONLY`, `TAKES NO WRITE` | what is there |
| `IS THE MEMORY OF BANK n AT xxxxx` | an X3 is said to have no save chip and to share the ROM's memory (a dealer's table): this says where |
| `8 CTRL0 = C000 (32X BIT)` | the cart with the mapper's 32X bit set, as a 32X game sets it |
| `9 COMPARED WITH THE X5` | the X5's own numbers (its console runs of 29 Dec 2026) beside this cart's |

**What the comparison can say.** No known register names the cart. `E4` is the one that told the X5 (`4069`) from the X7
(`400D`); only its low byte is compared, since the high one may change with the card or with the bus. The speeds are nearly all the
68000's own: they say how fast a game loads, not which cart it is. `THE SAME AS THE X5: 9 OF 9` means that everything a game
uses answered alike, not that the chips are the same.

## How it is made safe

Everything runs from work RAM, every wait has a limit, and the card's file system is never written: only the save zone's
sectors inside X3SDDATA.DAT, each after it was read and carries the zone's mark. Banks 14 and 15 are read, never
written. The header declares no save RAM, so the cart's menu keeps no save for it.

## Before the console

On a PC (`../x5probe/tools/hosttest.c -DX3NAMES`, FAT32 images with clusters of 512 bytes, 4 KB and 32 KB): no failure. In ares
(`--machine md --ramcart-type x7`, a FAT32 image): DONE with a card and without one; the count 0 -> 1 -> 2 over two starts; between two
images, one run apart, 33 sectors differ, all of them the zone's. ares has no X3 or X5 model: its X7 gives `E4 AS X7`
and 8 of 9, and a test build with that model's numbers in place of the X5's gives 9 of 9.
