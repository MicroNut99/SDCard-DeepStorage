# x3probe - the Mega EverDrive X3 probe, on a Genesis with no 32X

Is the X3 the X5's hardware, for a game that keeps its files on the sdcard? **Yes, in everything asked without a 32X, but for its
save memory.**

## Measured on an X3 (30 Dec 2026, run 5E5A, one video: power on, test, the X3's reset button, test, power off, test; one cart, one card)

| | The X3, the same in all three runs | The X5 |
|---|---|---|
| **The sdcard** | **answers a game**, with the X5's and X7's registers: SDHC, FAT32 (16 KB clusters), the file found | the same |
| **Read, 16-bit auto-read, 16 moves in a row** | **876 KB/s, all 512 KB right** (35 frames) | 829 KB/s (37 frames) |
| Read, the X7 test's loop | 191 KB/s, right | 189 |
| Read, 16-bit mode, a write for each word | 108 KB/s, right | 107 |
| Read, a byte at a time | 98 KB/s, right | 97 |
| Single sectors far apart | 1.1 ms each | 1.1 ms |
| **Write (CMD24)** | **works, and is kept**: the count in the file `0 -> 1`, over the X3's reset button `1 -> 2`, over a power-off `2 -> 3`; 16 KB right each time, 450, 667 and 450 ms, most of it the probe's own work | works, 450 to 533 ms |
| The mapper | 4 MB right as started and with `0x8000`; a bank moves; the ROM's memory protected without the W bit, written with it | the same |
| **Memory** | **7 MB**: banks 8-13 written and read right, the ROM untouched | the same |
| The 32X bit (`0xC000`) | the cart still reads right | the same |
| **Save memory** | **none of its own: bank 31's upper half is bank 15 from `0x40000`**, the last 256 KB of the 8 MB, both bytes writable | a chip that keeps its bytes without power |
| `0xA130E4` | **`4079`** | `4069` (the X7: `400D`) |
| `0xA130E6` | `EF01` | `2F01` |
| `0xA130D0`-`D4`, `E8`, `EA`, `F0`-`FE` | the bus: nothing answers a read | |

So the screen's last line was `AS THE X5: 8 OF 9`; the ninth is the status register, one bit away (`79` for `69`).

**For a game:** a file on the sdcard is a save an X3 keeps, at once, over the button and the power switch. Bank 31 is not a place
of its own there: a game that puts data in bank 15 writes over it, and with no battery it does not outlast the power (the marks
were taken out again at once: a save left there was not tried). **Not known:** the X3 on a 32X, the SH2s reading it with RV = 0.

**The reset button:** this X3 has one, and it goes to the cart's menu (`OS init...`, then the list of files, the folder kept). After the
power-off the menu started at the card's root.

## The probe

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
written. The header declares no save RAM, so the cart's menu keeps no save for it. (The three runs left the card in order: the menu listed it and started the probe each time.)

## The speed test (`ROM=speed bash build.sh`)

**Measured (30 Dec 2026, the owner's video of 01:08, run 5E62, one run; its sdcard: `SC32G`, maker 03, 29.5 GB, SDHC):**

| | X3 | X5 | X7 |
|---|---|---|---|
| **Read, 16 moves in a row** | **944 KB/s**, right | 932 | 939 |
| Straight into the cart's memory | 927 KB/s, right | 914 | 922 |
| The loop of `../x7sd` / a byte at a time | 218 / 176 KB/s, right | 217 / 176 | 218 / 176 |
| **Write, a command for each sector**: 16 in a row, bytes, 16-bit | **223**, 94, 89 KB/s, all right | 196, 73, 74 | 254, 102, 84 |
| **Write, one command for all** | **676**, 130, 108 KB/s, all right | 694, 130, 110 | 618, 130, 109 |
| The slowest sector | 7.1 to 27.4 ms with a command each, 4.0 to 5.8 ms with one for all | 2.5-30.1, 1.0-4.8 | 5.2-18.5, 5.6-11.9 |
| The card's own time a sector | 1.39 ms with a command each, 0.14 ms with one for all | 1.72, 0.10 | 1.13, 0.20 |
| A save: 512 bytes; 8 KB; 8 KB with one command | 5.1; 59.4; 16.5 ms | 30.4; 40.8; 12.3 | 6.2; 32.9; 17.1 |

The X5's and X7's are writeprobe's run 5E20, on a 32X. **Open:** bank 31 over the reset button and over a power-off (the second and the third start).

`out/X3SPEED/`: `X3SPEED.BIN` and `X3WDATA.DAT`. The X5's and X7's speed test ([writeprobe](../../writeprobe/README.md), the same
`src-md/xs.c`) with no 32X: reading, writing, a save of 512 bytes and of 8 KB, so the X3 can go beside them in the chart. One page,
under a minute, no buttons.

Its header declares save RAM, as a game's does, and line 6 shows the count left in bank 31 beside the file's: start it, press the
cart's reset button, start it again, switch off without the button, start it a third time. That says what an X3 does with an ordinary save.

## Before the console

On a PC (`../x5probe/tools/hosttest.c -DX3NAMES`, FAT32 images with clusters of 512 bytes, 4 KB and 32 KB): no failure. In ares
(`--machine md --ramcart-type x7`, a FAT32 image): DONE with a card and without one; the count 0 -> 1 -> 2 over two starts; between two
images, one run apart, 33 sectors differ, all of them the zone's. ares has no X3 or X5 model: its X7 gives `E4 AS X7`
and 8 of 9, and a test build with that model's numbers in place of the X5's gives 9 of 9.

The speed test: on a PC (`../../writeprobe/tools/hosttest_x.c -DX3NAMES`, the same three images) no failure; in ares DONE with a card, twice (0 -> 1 -> 2), and
without one. ares runs a `SEGA SSF` ROM as an EverDrive's only if it declares no save RAM, so `SRAM=0` was used there: nine bytes of
the header, nothing else.
