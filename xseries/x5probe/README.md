# x5probe - the Mega EverDrive X5 probe

Can a 32X game use the X5's sdcard the way it uses the X7's ([../x7sd](../x7sd/README.md)), and what else does the cart
give a game? Everything is asked in one run, on two pages of screen.

## Measured on an X5 (29 Dec 2026, the owner's six videos: run 5E05 three times, 5E06, and 5E07 twice; every read speed the same each time; one cart, one card)

| | With the `SEGA SSF` header (A) |
|---|---|
| **The sdcard** | **answers a 32X game**: an SDHC card started, FAT32 (16 KB clusters), the file found, at the X7's addresses |
| **Read, 16-bit auto-read, 16 moves in a row** | **829 KB/s, all 512 KB right** - 5.5 times a 1x CD-ROM |
| Read, the X7 test's loop | 189 KB/s, right |
| Read, 16-bit mode, a write for each word | 107 KB/s, right |
| Read, a byte at a time | 97 KB/s, right |
| Single sectors far apart | 1.1 ms each |
| **Write (CMD24)** | **works**: a counter and 16 KB written into the file and read back right; the 16 KB took 450 to 533 ms, most of it this probe's own work (a byte at a time, the data made on the way: 417 ms in ares, whose card takes no time) |
| The mapper | 4 MB right as started and with `0xC000`; a bank moves; the ROM's memory protected without the W bit, written with it (`0xE000`) |
| **Memory** | **7 MB**: banks 8-13 written by the 68000 and read right by all three CPUs, the ROM untouched |
| `0xA130E4` | `4069` (the X7: `400D`). `E0` `FF00`, `E6` `2F01`, `F0`-`FE` `0040`, which is also what an address with nothing there reads |
| CTRL0 without the 32X bit (`0x8000`) | the cart still reads right, as on the X7 |
| **An SH2 reading the cart while RV = 1** | **wrong words**: 449,857, 449,935 and 449,943 of about 672,000 in three runs, with the 68000 reading the sdcard and giving the cart back between sectors. The same words read right just before (test 8). As on the PRO; Sega's manual says the SH2 would wait. So both SH2s stay in SDRAM while the 68000 has RV = 1 |
| **A save written into the file on the sdcard** | **kept**: the counter read 3 at the start of the fourth run and 4 at the start of the fifth, one more each time (the owner's videos of 29 Dec 2026, 16:04 and 16:06; runs 2 and 3 not filmed) |
| Save RAM, bank 31's upper half | **kept in the same runs**, at offsets `0`, `0x3FFA` and `0xF800`: `RUNS 3` in the fourth, `RUNS 4` in the fifth, in step with the file, so none of the four restarts lost it. **At least one of them was the console's power switch with no press of the cart's reset button before it** (the owner): the X5 keeps this area without power, where the X7 lost it (../x7probe, run 7A08) |

| | With the `SEGA 32X` header (B and C) |
|---|---|
| The sdcard, the mapper | **not there**: a game needs `SEGA SSF` for them. 4 MB, no bank switching |
| Save RAM, `0x200001` by `0xA130F1` | written and read back, the ROM right again after a 0; writable with `0xA130F1` = 3 too (no write protection). **Kept through the cart's reset button and the menu**: the owner pressed the button on the cart (the instructions' way to save), started C again, and it found its marks (`58 35 00 01 ..`, `RUNS 1`) at offsets `0`, `0x3FFA` and `0xFFF0`. The power was not switched off |
| `0xA130F1`-`FF` | **every one of them brings up the save RAM with a 1 and takes it away with a 0** (C, run 5E07: `F1 F3 F5 F7 F9 FB FD FF`). So a game with the usual header must not write bank numbers there: B's `F3` = 1 did, and its writes at `0x300000` went into the save RAM |
| The save RAM's size | byte offsets `0x7FF0` and `0xFFF0` are the same byte (C: the second round read `0xFFF0`'s mark at both): it repeats, at the latest every 32 KB of odd bytes. Offsets `0` and `0x3FFA`, the two ends of the 16 KB that `0x200001`-`0x207FFF` declares, kept their own marks |
| A new ROM's save RAM | all `FF` at the start of A and of C, though B had filled it before C: the X5's menu gives each ROM its own |

**How a save gets onto the card.** By krikzz's forum the X3 has no save chip and no battery: after saving in the game, go
back to the menu with the reset button, wait for the file list, then switch off; the X5 and X7 are said not to need it
(["Save function on x5 / x3"](https://krikzz.com/forum/index.php?topic=7352.0)). So a player of an X3 has to be told. On the X5 it is
so: a power-off without the button lost nothing.

**B's own fault:** because of the `0xA130F1`-`FF` line its test 6 writes over the save RAM before test 7 looks for the marks, so a
second round of B can never show a save that survived. Probe C asks that alone, and reads before it writes anything.

What a dealer's table says about the X5 (dragonbox.de, not measured): 8 MB of PSRAM, 7 MB the largest ROM, 128 KB of
battery RAM, a Lattice iCE40 FPGA, and "Extended SSF2 mapper support: **partial**" where the X7 has "yes". What "partial"
leaves out is what this probe is for.

## Three ROMs, because the header picks the cart's mapper

| | Header | Asks |
|---|---|---|
| `X5PROBEA.32X` | `SEGA SSF` | all nine tests: the extended mapper, the sdcard, 7 MB of memory, saves in bank 31 |
| `X5PROBEB.32X` | `SEGA 32X` | the same with the usual header: does the sdcard answer there too, and does the standard save RAM (`0x200001`, `0xA130F1`) keep a save? |
| `X5PROBEC.32X` | `SEGA 32X` | the save RAM alone (one screen): four places, read before anything is written; which of `0xA130F1`-`FF` show it |

    bash build.sh      -> out/X5PROBE/: the ROMs and X5SDDATA.BIN (2 MB of pattern, then a 64 KB save zone)

**Run:** the folder `X5PROBE` into the sdcard's root. 32X attached, no disc. Start A, wait for DONE, photograph both
pages (they take turns every 8 seconds); the same with B, and C (one screen). Then the cart's reset button, back to the
menu, and A and C once more: the second round shows whether the menu kept the saves. A third round after a power-off with
no button before it shows whether the battery does. Don't copy X5SDDATA.BIN again in between: A's counter is in it.

**On an X3 or an X7:** the same. For an X3 with no 32X there is [../x3probe](../x3probe/README.md) (run on one, 30 Dec 2026).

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
| `5 RUNS IN THE FILE: n -> n+1 WRITTEN` | a counter in the file's save zone: read, one more written (CMD24), read back. **The second round must show 1 -> 2**: a save on the sdcard, read by a fresh start |
| `16 KB WRITTEN: RIGHT, n MS` | 32 sectors, one command each, read back. `ZONE NOT OURS`: nothing was written |
| `6 ROM WRITE, W OFF / W ON` | is the ROM's memory protected, and can the game write it with `0xE000`? |
| `BANKS 8-13`, `ROM AFTERWARDS` | 4 to 7 MB: filled, then read by three CPUs; the ROM must not have changed (banks 14 and 15 are never touched: the menu's) |
| `7 SAVE RAM` | marks at three offsets: the bytes found, `RUNS n -> n+1`. `NO MARK` in a later round: lost. `W?`: written without the write bit |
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

C's screen: `@place` and the six bytes found there (`58 35`, the run count, the place's number, the count turned over),
`RUNS n` or `NO MARK`; `WRITTEN, READ BACK` for the four places (the first two are inside the 32 KB the header declares);
`SHOWN BY A 1 AT` / `GONE WITH A 0 AT` the registers `0xA130xx`; the ROM behind it at the end.

## Before the console

**On a PC** (`tools/hosttest.c`: the same `xs.c` against a pretend card, five FAT32 images, clusters of 512 bytes to
32 KB, the file in 1 to 23 pieces, in the folder, the root and another folder): every way of reading right, the counters
0, 1, 2 over three rounds, no protocol error, 66 sectors of the whole card changed and all of them the zone's.

**In ares** (its X7 model, `--ramcart-type x7`; runs 5E05 and 5E06, 29 Dec 2026): A and B reach DONE with a card; A
(run 5E01, the same tests) also without a card and on the PRO's model, which has no such port. B's card tests
are skipped there, since ares answers for the port only with the `SEGA SSF` header. Two of A's lines are red because of
the emulator: it does not model the plain 16-bit mode, and its SH2s read rubbish from the cart while RV = 1.
Its speeds are no speeds: a transfer takes no time in it - which is why the console's 829 KB/s beside its 853 says that
the X5's port is about as fast as the 68000 can ask. C (run 5E07): its counts go from none to 1 over two runs in ares.
