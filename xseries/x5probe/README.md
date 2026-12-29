# x5probe - the Mega EverDrive X5 probe

**Status: built, run on a PC and in ares. Not run on a console yet: nothing on this page is a measurement of an X5.**

Can a 32X game use the X5's sdcard the way it uses the X7's ([../x7sd](../x7sd/README.md)), and what else does the cart
give a game? Everything is asked in one run, on two pages of screen.

What a dealer's table says about the X5 (dragonbox.de, not measured): 8 MB of PSRAM, 7 MB the largest ROM, 128 KB of
battery RAM, a Lattice iCE40 FPGA, and "Extended SSF2 mapper support: **partial**" where the X7 has "yes". What "partial"
leaves out is what this probe is for.

## Two ROMs, because the header picks the cart's mapper

| | Header | Asks |
|---|---|---|
| `X5PROBEA.32X` | `SEGA SSF` | all nine tests: the extended mapper, the sdcard, 7 MB of memory, saves in bank 31 |
| `X5PROBEB.32X` | `SEGA 32X` | the same with the usual header: does the sdcard answer there too, and does the standard save RAM (`0x200001`, `0xA130F1`) keep a save? |

    bash build.sh      -> out/X5PROBE/: both ROMs and X5SDDATA.BIN (2 MB of pattern, then a 64 KB save zone)

**Run:** the folder `X5PROBE` into the sdcard's root. 32X attached, no disc. Start A, wait for DONE, photograph both
pages (they take turns every 8 seconds); the same with B. Power off for a minute, then A and B once more: only the
second round shows which saves survive.

## The screen

| Line | Means |
|---|---|
| `1 RV1 D0: .... .... ....` | three registers from that address (`D0 D2 D4`, `E0 E2 E4`, `E6 E8 EA`, `F0 F2 F4`, `FA FC FE`), with RV = 1; a `/` and three more: the second read differed. `RV0`: the same with RV = 0. On the X7 `E4` was `400D`, `E6` `0001`, `F0`-`FE` `0000` |
| `2 ROM AS STARTED`, `CTRL0 = C000`, `WINDOW 1 = BANK 7` | the 4 MB before any mapper write, with P + X set, and whether a bank moves |
| `3 CMD0 01 CMD8 01 01AA ACMD41 00Xn` | the card answers in SPI mode. `SLOW`: tried again, waiting for the ready bit after every byte |
| `FAT32 OK`, `X5SDDATA.BIN size, n PIECES` | the volume and the file (in `/X5PROBE/`, the root, or any folder of the root) |
| `4 BYTES` | read a byte at a time |
| `16-BIT` | the 16-bit mode with a write for each word (not tried on the X7) |
| `AUTO (X7)` | the auto-read mode with the X7 probe's loop: compare with its 202 KB/s |
| `AUTO FAST` | the auto-read mode, 16 moves in a row |
| `AUTO WAIT` | only when both were wrong: the ready bit waited for before each word |
| `... KB/S, ALL n KB RIGHT` | timed without a check, then read again with every word checked. `n BAD @pp=vvvv`: wrong words, the first one's place in its sector and what came |
| `60 FAR SECTORS: n MS EACH` | single sectors far apart, each with its own command |
| `5 RUNS IN THE FILE: n -> n+1 WRITTEN` | a counter in the file's save zone: read, one more written (CMD24), read back. **The second round must show 1 -> 2**: a save on the sdcard that survived a power-off |
| `16 KB WRITTEN: RIGHT, n MS` | 32 sectors, one command each, read back. `ZONE NOT OURS`: nothing was written |
| `6 ROM WRITE, W OFF / W ON` | is the ROM's memory protected, and can the game write it with `0xE000`? |
| `BANKS 8-13`, `ROM AFTERWARDS` | 4 to 7 MB: filled, then read by three CPUs; the ROM must not have changed (banks 14 and 15 are never touched: the menu's) |
| `7 SAVE RAM` | marks at three offsets: the bytes found, `RUNS n -> n+1`. `NO MARK` in the second round: lost at the power-off. `W?`: written without the write bit |
| `8 CTRL0 = 8000` | the cart without the 32X bit |
| `9 TOGETHER` | the 68000 reads the sdcard, RV = 0 between the sectors, while an SH2 reads the cart: both speeds; red with `SH2 BAD` if the SH2 got wrong words |

A stop: the last blue line says in which test. `68000 NO ANSWER, CMD xxxx`: the 68000 has not come back for about a
minute; the pages go on taking turns.

## How it is made safe

- All three CPUs run from RAM (`x5probe.ld` leaves only the start-up in the cart, `src-md/xs.c` is in work RAM and the
  build stops if a constant is not): no bank test can take the program away.
- Every wait has a limit. No card, or no port: the card tests are skipped and the rest runs.
- The card's file system is never written. The only sectors written are the save zone's inside `X5SDDATA.BIN`, and each
  one only after it was read and carries the zone's mark.
- Page 1 (the sdcard) is finished and held on the screen before page 2 starts to move the cart's memory about.

## Before the console

**On a PC** (`tools/hosttest.c`: the same `xs.c` against a pretend card, five FAT32 images, clusters of 512 bytes to
32 KB, the file in 1 to 23 pieces, in the folder, the root and another folder): every way of reading right, the counters
0, 1, 2 over three rounds, no protocol error, 66 sectors of the whole card changed and all of them the zone's.

**In ares** (its X7 model, `--ramcart-type x7`; runs 5E05 and 5E06, 29 Dec 2026): A and B reach DONE with a card; A
(run 5E01, the same tests) also without a card and on the PRO's model, which has no such port. B's card tests
are skipped there, since ares answers for the port only with the `SEGA SSF` header. Two of A's lines are red because of
the emulator: it does not model the plain 16-bit mode, and its SH2s read rubbish from the cart while RV = 1.
Its speeds are no speeds: a transfer takes no time in it.
