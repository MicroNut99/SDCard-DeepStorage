# writeprobe - how fast can a game write the sdcard?

Two ROMs, one for the Mega EverDrive X7 / X5 and one for the PRO.

## Measured on an X7 (29 Dec 2026, the owner's video of 18:10, run 5E20; one cart, one sdcard: `SC32G`, maker 03, 29.5 GB, SDHC)

| | |
|---|---|
| **Read, 16 moves in a row** | **939 KB/s**, right; straight into the cart's memory 922 KB/s, right |
| Read, the loop of `../xseries/x7sd` / a byte at a time | 218 / 176 KB/s, right |
| **Write, a command for each sector (CMD24)** | **254 KB/s** with 16 moves in a row, 102 a byte at a time, 84 in the 16-bit mode with the ready bit waited for; all right |
| **Write, one command for all (CMD25)** | **618 KB/s**, 130, 109; all right |
| The slowest sector | 5.2 to 18.5 ms with a command each, 5.6 to 11.9 ms with one for all |
| The card's own time a sector | 1.13 ms with a command each, 0.20 ms with one for all |
| **A save** | 512 bytes 6.2 ms; **8 KB 32.9 ms**, with one command 17.1 ms |
| **Memory** | banks 8-27 right for all three CPUs, the ROM untouched: **14 MB** |
| **The file's count and bank 31, over a restart** | two more runs in one video (`x7`): the count in the file went on, `1 -> 2`; **bank 31 had lost its marks in all three places**. The console was switched off first and the reset button pressed after that (the owner), so this does not say what the button does before a power-off |
| An SH2 on the cart while the 68000 has RV = 1 | 401,731 wrong words of 622,592: keep it off, as on the X5 and the PRO |

Three runs in all: 939 KB/s each time; writes 254, 275, 265 and 618, 594, 639 KB/s; 8 KB in 32.9, 31.9, 33.0 ms and 17.1, 17.4, 17.6.

## Measured on a PRO (29 Dec 2026, the owner's video of 18:12, run 5E21; the stock core)

| | |
|---|---|
| Read by the MCU into the cart's memory | 2 MB in 401 ms, 5,107 KB/s, right |
| **Read by the 68000 through the FIFO** | **350 KB/s with 16 moves in a row**, 154 with a plain loop, both right |
| **Write by the 68000 through the FIFO** | 64 KB: **467 KB/s** with 16 moves in a row, 170 with a plain loop; 8 KB: 421 and 163 |
| **A save: open + write + close** | 512 bytes 6 + 6 + 4 = 16 ms; **8 KB 5 + 19 + 3 = 27 ms**, ten in a row 24 to 30 ms; 64 KB 144 ms |
| **Write by the MCU from the cart's memory** | **2 MB in 1,623 ms, 1,261 KB/s**, right; 8 KB in 8 ms, 64 KB in 51, 512 KB in 426 |
| **A new file made by the game** | 512 KB: 6 ms to make it, 404 to write, 9 to close; 64 KB more at its end 135 ms, its size and data right |
| A new folder, a file in it | made; the file right |

A second run (the video `pro`, 18:28): 352 KB/s read and 447 KB/s written through the FIFO, 8 KB in 32 ms, ten in a row 24 to 31 ms, the
MCU's 2 MB in 1,567 ms (1,306 KB/s), the folder there already (`08`), all right.

## Measured on an X5 (29 Dec 2026, the owner's video `x5`, run 5E20; its sdcard: `GB1QT`, maker 1B, 29.5 GB, SDHC)

| | |
|---|---|
| **Read, 16 moves in a row** | **932 KB/s**, right; straight into the cart's memory 914 KB/s, right |
| Read, the loop of `../xseries/x7sd` / a byte at a time | 217 / 176 KB/s, right |
| **Write, a command for each sector** | **196 KB/s** with 16 moves in a row, 73 a byte at a time, 74 in the 16-bit mode with the ready bit waited for; all right |
| **Write, one command for all** | **694 KB/s**, 130, 110; all right |
| The slowest sector | 2.5 to 30.1 ms with a command each, 1.0 to 4.8 ms with one for all |
| The card's own time a sector | 1.72 ms with a command each, 0.10 ms with one for all |
| **A save** | 512 bytes 30.4 ms (the card took its time: one try); **8 KB 40.8 ms**, with one command 12.3 ms |
| **Memory** | banks 8-13 right for all three CPUs, the ROM untouched: 7 MB |
| An SH2 on the cart while the 68000 has RV = 1 | 404,786 wrong words of 622,592 |

`../xseries/x5probe` gave 829 KB/s on this cart: its loop does more around the same 16 moves.

| Sdcard folder | Start | Cart |
|---|---|---|
| `XWRITE/` | `XWRITE1.32X` | X7, X5 |
| `PROWRITE/` | `PROWRITE1.32X` | PRO |

32X attached, no disc. Copy the folder to the sdcard's root, start the ROM from the menu, wait for DONE, photograph the
screen (the X7 / X5's has two pages that take turns). About 2 minutes on an X7, less on the others.

**Saves over a power-off (X7):** run it a second time. Once with the reset button on the cart and the menu before the power goes
off, once without: page 2's test 7 shows the count bank 31 kept beside the count in the file.

**`PROTEST2.32X`** (`ONLY=path bash build.sh`; the PRO, from any folder; it reads `/PROWRITE/PWDATA.BIN`; half a minute). **On the console,
29 Dec 2026 (the owner's video of 18:46, run 5E32, the stock core):**

| | |
|---|---|
| The cart's firmware (`CMD_SYS_INF`) | version `0112`, 15 Feb 2024; hardware `0001`, boot `0101`, device `18` |
| `CMD_STATUS2` ("supported since fw v24.xxxx") | no answer |
| `CMD_ROM_PATH`, twice as krikzz's library and once without its type byte | **no answer** in 4.2 s each; the MCU answers the next command (`A500`) |
| **2 MB from the sdcard into banks 16-19 (the second chip) while an SH2 reads bank 1 (the first)** | the copy right, 404 ms; **the SH2: 0 wrong of 140,352 words** |
| The same into banks 8-11 (the first chip) | the copy right, 404 ms; the SH2: 134,557 wrong of 134,560 |

**`TRMUSIC/TRMUSIC2.32X`** (`V=2 ONLY=music bash build.sh`; the PRO, with `../rbf/kit7`'s sound core beside it; a little over a minute):
a game's music streamed from the sdcard into the cart's 512 KB SRAM chip, a tune made for it (`tools/make_tune.py`), while the game
runs and while 2 MB load. **On the console, 29 Dec 2026 (the owner's video of 19:46, `TRMUSIC1`, run 5E40):**

| | |
|---|---|
| 2 The way of the games until then: both SH2s wait for each 8 KB copy | **33 ms a second** of the game's time, 0 samples held |
| **3 The SH2s run on, reading the first 8 MB, while the MCU copies the piece into the SRAM chip** | **4 ms a second; 0 of 12,478,320 words wrong**; the ring right (`CMD_MEM_CRC` against `CMD_F_FCRC`), 0 held |
| **4 The same with pieces of 16 KB** | **1 ms a second; 0 of 12,507,136 wrong**; the ring right, 0 held |
| **5 2 MB into the first chip as a level's, 32 KB at a time, the music playing from what the ring holds** | 490 ms, the data right for all three CPUs, **0 samples held**, 442 KB of music still ahead after it |
| 6 2 MB into the second chip, the SH2s reading the first | 459 ms, 0 held, 0 of 7,473,568 wrong. Its `DATA BAD` was the test's own fault: **with this core no CPU can read banks 16-31** (`map_doomsfx.sv` gives that chip's pins to the core), so its check read something else. `TRMUSIC2` asks the MCU for a sum instead (in ares only) |

In the video's sound the five plays of the tune are the same in every 50 ms window (0.988 at the least), the loads included: no stop, no
click. `CMD_MEM_CRC` (0x1D) and `CMD_F_FCRC` (0xD1) both answer on this firmware, the SRAM chip included, and give the same sum for the
same bytes: a way to check memory the CPUs cannot see.

    bash build.sh        -> out/XWRITE/ and out/PROWRITE/, each with its data file (no game data)

## What is measured, X7 / X5 (`src/main_x.c`, `src-md/xs.c`)

| Line | |
|---|---|
| `1 CART` | `0xA130E4`: `400D` an X7, `4069` an X5; the sdcard's own name, maker and size; the file |
| `2 READ` | a byte at a time; the loop `../xseries/x7sd` used (202 KB/s on the X7); **16 moves in a row (829 KB/s on the X5 with its own probe)**; the same straight into the cart's memory. Each timed, then again with every word checked |
| `3 WRITE` | 32 KB with a command for each sector (CMD24) and 64 KB with one for all (CMD25), each a byte at a time, in the 16-bit mode with the ready bit waited for, and 16 moves in a row. All of it read back. `MAX` the slowest sector |
| `CARD BUSY A SECTOR` | how long the card itself took, with a command each / one for all: that part no loop makes faster |
| `4 SAVE` | 512 bytes; 8 KB with a command for each sector / with one |
| `5 RUNS IN THE FILE` | a count kept in the file, one more each run |
| `6 BANKS` | X7: 8-27 (14 MB); any other cart: 8-13 (7 MB). Banks 28-31 are never touched |
| `7 SAVE RAM` | bank 31's upper half, three places: the count found there and the file's |
| `8 TOGETHER` | the 68000 reads the sdcard while an SH2 reads the cart |

A write that goes wrong: `BAD n @sector/byte +m`, m the bytes the card was still waiting for (words the port lost), or `ERR`. The
only sectors ever written are the 257 of the save zone inside `XWDATA.BIN`, after each one was seen to carry its mark; the
card's file system is never written.

## What is measured, PRO (`src/main_pro.c`, `src-md/ed.c`)

| Line | |
|---|---|
| `2 READ` | 2 MB by the cart's MCU into the cart (5,000 KB/s before); 256 KB through the FIFO by the 68000 (157 KB/s before) and with 16 moves in a row (`X16`) |
| `3 BY THE 68000` | written through the FIFO (`CMD_F_FWR`) into the file as it is: open + write + close in ms, then the writing alone in KB/s. Ten saves of 8 KB: the quickest and the slowest |
| `4 BY THE MCU` | the cart's memory written into the file (`CMD_F_FWR_MEM`), 8 KB to 2 MB; the 2 MB loaded back and checked |
| `5 A NEW FILE` | made by the game, 512 KB, then 64 KB more at its end; a folder (`00` made, `08` there already) and a file in it |
| `6 RUNS IN THE FILE` | a count kept in the file |

The times are the MCU's own milliseconds. Written: `PWDATA.BIN` past its first 2 MB, `NEWFILE.BIN` and `NEWDIR/A.BIN`, all in
`/PROWRITE/`.

## Before the console

- **On a PC** (`tools/hosttest_x.c`, `gcc -O1 -DHOSTTEST`): `xs.c` against a pretend card on four FAT32 images (clusters of 512
  bytes to 32 KB, the file in one piece and in many, in the folder, the root and another folder): every way of writing read
  back right, the count 0 then 1, 257 sectors of the whole card changed. With a port that loses every 37th word: seen as wrong,
  and the card still answers afterwards.
- **In ares** (branch `sdwrite` of MicroNut99/ares_android: the X7's 16-bit writes and the PRO's `FWR_MEM` added to its models for
  this): both reach DONE, twice in a row, and without the file or the sdcard. Its speeds are no speeds.

Made from the X5 probe and the PRO's probe: krikzz's protocol under his MIT licence ([LICENSE-krikzz.md](LICENSE-krikzz.md)),
Chilly Willy's start-up code ([LICENSE-ChillyWilly.md](LICENSE-ChillyWilly.md)).
