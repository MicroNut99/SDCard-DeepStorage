# Mega EverDrive PRO: the SD card from a game

Proven on the console (Genesis + 32X + Mega EverDrive PRO, no Sega CD), 16 Dec 2026 on krikzz's stock core and
21 Dec 2026 under a game's own FPGA core.

## 1. How a program reaches the card

The card belongs to the EverDrive's ARM MCU. The 68000 talks to it through krikzz's registers at `0xA130D0`
(`mega-ed-pub/edio/everdrive.c`):

| Register | Address | What |
|---|---|---|
| FIFODATA | `0xA130D1` (byte) | command and data bytes, both ways |
| FIFOSTAT | `0xA130D2` | bit 15 = nothing for the CPU to read; bits 10-0 the bytes waiting |
| SYSSTAT | `0xA130D4` | `0x55Ax`: bit 3 a strobe that toggles at each read, bit 1 the MCU busy |
| TIMER | `0xA130D6` | milliseconds |

A command is `'+'`, `'+' ^ 0xFF`, `cmd`, `cmd ^ 0xFF`, its arguments big-endian, then `CMD_STATUS` (0x10) for the result
(`0xA5` then the result byte). The ones used here:

| Command | Bytes after it | What |
|---|---|---|
| 0x10 STATUS | - | `0xA5`, the **previous** command's result |
| 0xC0 DISK_INIT, 0xC5 DIR_LD | path | mount, list (DIR_LD "/" = 0: the card is mounted) |
| 0xC9 FOPN | mode, path (u16 length + bytes) | open. FatFs' modes: 1 read, 3 read + write the file as it is, 0x0A a new file, 0x32 write at its end |
| 0xCF FPTR | u32 offset | seek |
| 0xD0 FINFO | path | size and name |
| **0xCA FRD** | u32 length (<= 512) | a result byte, then the bytes through FIFODATA |
| **0xCB FRD_MEM** | u32 cart address, u32 length | **the MCU copies the file into the cart's PSRAM**; the 68000 writes SYSSTAT = 2 and a 0 byte, then waits (in work RAM) for SYSSTAT `55A8` then `55A0` with bit 1 clear (krikzz's `ed_halt_app`) |
| **0xCC FWR** | u32 length | write: a result byte before each 1 KB, then that KB through FIFODATA; STATUS at the end |
| **0xCD FWR_MEM** | u32 cart address, u32 length | the MCU copies the cart's PSRAM into the file; started and waited for as FRD_MEM |
| 0x1D MEM_CRC | u32 cart address, u32 length, u32 the sum to go on from (0) | a sum of the cart's memory, 4 bytes; started and waited for as FRD_MEM. The SRAM chip too. For memory the CPUs cannot read |
| 0xD1 FCRC | u32 length, u32 the sum to go on from (0) | the same sum of the open file from its place: a result byte, then 4 bytes |
| 0xD2 DIR_MK | path | a new folder (`00` made, `08` there already) |
| 0xCE FCLOSE | - | close |
| 0x31 ROM_PATH | type (0 the ROM, 1 the `.cue`) | the path: u16 length + bytes, then STATUS. krikzz: firmware v24 or newer. **No reply** from this PRO (16 and 29 Dec 2026), whose firmware is `0112` of 15 Feb 2024: keep the files in a fixed folder |

The address of a bulk copy is the cart's PSRAM byte address: bank x 0x80000 (16 banks a chip, two chips).
`probe/src-md/edio.c` is a working client: krikzz's protocol with a time limit on every wait.

## 2. Measured on the console

| | Stock core, 16 Dec 2026 (the probe, 4 runs) | A game's own core, 21 Dec 2026 (DVTEST 1-5) |
|---|---|---|
| Registers, RV = 1 | answer: SYSSTAT `55A0` / `55A8` alternating, FIFOSTAT `C000`, TIMER exact | the same |
| Registers, RV = 0 | **do not answer** (open bus, the timer still) | - |
| MCU | `CMD_STATUS` = `A5xx`; the card mounted | **answers** (`A505`, `DIR 0000`) |
| Bulk, card -> PSRAM | **2 MB in 404 ms, ~5,000 KB/s**; 32 KB in 7 ms, 128 KB in 26 ms | **7 MB in 1,400-1,414 ms, 5,067-5,074 KB/s**; 512 KB in 101 ms |
| Bulk data | right for the 68000 and both SH2s | **right in every 64 KB block**, five runs; right in all 16 copies made while the core was working |
| FIFO, card -> 68000 RAM | **157 KB/s** (256 KB in 1,626 ms) | **156-157 KB/s**, right |
| SH2 cart reads during a bulk copy **into the same 8 MB chip** | **all wrong** (`D0D0`), even with RV = 0; the copy not harmed | - |

**29 Dec 2026, stock core ([../writeprobe/](../writeprobe/README.md), run 5E21), all read back and right:**

| | |
|---|---|
| FIFO, card -> 68000 RAM, 16 `move.b` in a row | **350 KB/s** (the loop above again: 154) |
| FIFO, 68000 RAM -> card, 16 `move.b` in a row | **467 KB/s** over 64 KB, 421 over 8 KB (a plain loop 170 and 163) |
| Opening a file / closing it after a write | 5-6 ms / 2-4 ms |
| A save of 8 KB: open + write + close | 24-30 ms over ten saves; 512 bytes 16 ms |
| FWR_MEM, the cart's memory -> card | **1,261 KB/s** (2 MB in 1,623 ms); 8 KB in 8 ms, 64 KB in 51, 512 KB in 426 |
| A new file, 512 KB from the cart's memory | 6 ms to make it, 404 to write, 9 to close; 64 KB more at its end: 135 ms |
| A new folder, a file in it | made, right |

## 3. The rules for a game

1. MCU code (every register access) runs from 68000 work RAM, RV = 1, interrupts off. Clear RV with
   `move.b #0,0xA15107`, never gcc's `clr.b` (the 68000's clr reads before it writes).
2. While RV = 1, both SH2s keep off the cart (their reads are garbage). SH2 code for those moments in SDRAM, interrupts
   masked or their handlers in SDRAM.
3. **While a bulk copy runs, both SH2s keep off the chip it writes to**, whatever RV is: banks 0-15 are one, 16-27 the other. The
   other chip can be read (console, 29 Dec 2026, `../writeprobe/`, run 5E32: 140,352 words read from bank 1 by an SH2 while 2 MB went into
   banks 16-19, none wrong, the copy right and as fast as alone, 404 ms; into banks 8-11: 134,557 of 134,560 wrong). For that the
   68000 starts the copy (SYSSTAT = 2, the go byte), clears RV at once, and comes back with RV = 1 to look at SYSSTAT: while RV = 1 the
   SH2s keep off the cart as ever (rule 2). **A copy into the 512 KB SRAM chip (the MCU's `0x1000000`) takes neither**: 0 of 25 million
   words that both SH2s read of the first chip meanwhile were wrong (console, 29 Dec 2026, `../writeprobe/`, run 5E40).
4. The MCU is there when a status's high byte is `A5`; its low byte is the result of the **previous** command (at the
   start, one the EverDrive's menu sent).
5. A fixed folder for the files; don't rely on `CMD_ROM_PATH`.
6. Never wait for ever: the MCU can be absent (another cart, an emulator).

## 4. A game's own FPGA core

A core built from krikzz's tree (`mega-ed-pub`, his `hub.sv` with the mapper swapped) keeps `base_io` and the MCU's
path, and the card works as on the stock core (section 2). Two things a core designer must know:

- **The MCU's copy takes the PSRAM ahead of any mapper.** krikzz's `mem_ctrl` (`lib_base/var.sv`) gives a chip to
  `dma.sv` whenever `pi.map.ce_rom0` / `ce_rom1` is up; a core reading the PSRAM in that time gets whatever the MCU
  is doing. A core that reads the PSRAM itself should treat `mai.pi.map.ce_rom0 | mai.pi.map.ce_rom1` as it treats the
  console's own cycles - and do the read again if it came in.
- **The console's own PSRAM cycles** come in at any moment: a core must give the chips up at once and do its read again.
  A core whose own reads overlap with the console's often (a CPU reading the cart all the time) has to get this exactly
  right. **Take the decision "again or done" from synchronised signals only**: the console's and the MCU's strobes are
  asynchronous; a check that reads them raw in several flip-flops at once can split near a clock edge (some take
  "again", some "done"), handing the core a wrong word now and then, or ending a read with nothing handed over - the
  core then waits for ever. Hold any access with a flag set by the strobe itself (asynchronous set), clear it at the
  edge an attempt starts, read it through two flip-flops, and decide a clock or two after the data is taken. On the
  console (21 Dec 2026): with the raw check, 8-125 of 161 pictures wrong and a renderer that stopped; with the
  synchronised one, 0 of 161, alone and with a CPU reading the cart without a pause, and with four SD copies during
  drawing - 54,000 reads done again in a run, all safely.

## 4b. MD+ and the card: one or the other (console, 21 Dec 2026)

**A game cannot have MD+ and the card's file commands at the same time.** Found while moving a 32X game's WADs to the
card with MD+ for its music (a 32X SSF ROM, 32X attached; four console runs and two probes):

| Test | Result on the console |
|---|---|
| The ROM started with a `.cue` of its name beside it (MD+ on) | the FIFO's commands are **never read**: FIFOSTAT `0x8000` right after a command (the MCU's side not empty), no answer to four statuses over 12 s; the same ROM with no `.cue`: answers at once |
| MD+ / MegaSD commands with MD+ on (0x10, 0x16, 0x17-0x3B, 0x27, 0x82, 0x87; no arguments) | only 0x10 (the ID, "MEGA..." in the buffer), 0x16 (status, 0) and 0x27 (the `.cue`'s track count) answer; every other one "done" with the answer and the buffer unchanged: **no file commands through MD+** |
| Started with no `.cue`, the game sets the features byte's MD+ bit itself (`CMD_MEM_WR`, 1 byte to FCI `0x018000FA`; `CMD_CD_MOUNT` of a `.cue` first, status 0) | the bit takes (the 8 config bytes read back `05 66 02 01 00 00 B2 A6`) and MD+'s registers appear (`0x03F7F6` = "RA"), but **the MCU never runs a command** (0x1000 times out, the next ones find it busy); the FIFO keeps answering; with the bit cleared, MD+ is gone and the FIFO answers |

Why, from krikzz's RTL (`mapper/lib_base/mdp.sv`, `everdrive.sv`): `fea_mdp` (features bit 1) takes the MCU out of its
master mode (`mcu_mode`), and the MCU's firmware (encrypted in the `.efu`: `iocore.dat`) serves MD+ instead of the FIFO -
only when it started the game that way itself. So: a game on the card has its music some other way (FM, PCM from the
card through the console, a Sega CD's CD audio). One more finding on the way: **the ROM header matters** - a 32X SSF
ROM declaring save RAM (`RA`, `0x200001-0x23FFFF`) with the I/O field `J6CM` got no answer from the MCU; with `J6` and
no save RAM entry (as this folder's probe) it did. Which of the two did it was not split.

The probe for the second and third rows: [probe/](probe) with command 0x12 / 0x13 added - not in this repository yet.

## 5. The probe

`probe/`: one 32X ROM from the EverDrive menu (32X attached, no CD), with `EDSDDATA.BIN` (2 MB of a known pattern, no
game data) beside it or in `/EDSD/`. It runs: the registers at RV 0 and 1; the MCU and the card; the file; the bulk
copy of 2 MB into banks 4-7, checked by the 68000 and both SH2s; the FIFO, 256 KB, checked; the bulk copy with the cart
lent to the slave SH2 between waits; the copy with the 68000 polling at RV 0; one copy of 32 KB and one of 128 KB.
Every step is drawn before it runs; it ends on DONE.

```
bash medpro/probe/build.sh          # -> medpro/probe/out/EDSD.32X + EDSDDATA.BIN (needs sh-elf and m68k-elf gcc)
```
