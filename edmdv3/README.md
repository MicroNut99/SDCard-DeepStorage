# EverDrive-MD V3 and its clones

**This cart cannot be used for deep storage.** Its menu can read the SD card, but the cart cuts that off as soon as a
Genesis or 32X game starts, so everything a game needs has to be in the one ROM it was loaded from.

**Status (console, 23 Dec 2026, a clone, probe E301): the card can be read, but only in the menu mode. In the mode the
menu gives Genesis and 32X games the port is gone, and nothing tried brings it back: no deep storage for a normal game.**

| Measured (one clone, one SDHC card, one run) | |
|---|---|
| CPLD version register | `0003` |
| The card started by our own code (CMD0, CMD8, ACMD41) | yes, SDHC |
| Read a byte at a time | 61 KB/s |
| Read in the 16-bit auto-read mode | **187 KB/s**, 2 MB in a row; 128 KB read both ways gave the same sum |
| Mode 1 (Genesis, 32X), **without** the menu's extra bit 8 | the port does not answer; the game's own ROM is seen at `0x80000` |
| Back to mode 0 from mode 1 | no, also not after `0x80004` = 2. Only a reset or a power-off (the cart's own way back to its menu) |
| Mode 3 (SSF), mode 9 | **not tried**: the cart was stuck in mode 1 by then |

The cart (a clone's board looked at, 22 Dec 2026): Altera MAX II EPM240 CPLD, 8 MB of NOR flash (the game is written into
it), 128 KB of battery SRAM, an SD socket, a 50 MHz clock. No MCU, no FPGA, no PSRAM: nothing to keep loaded data in.

The registers, as the cart's menu uses them and the probe confirmed for 0, 1, 4 and 7 (16-bit accesses): `0x80000` picks one, `0x80002` is its data, `0x80006` is not
0 while a byte is on its way.

| No. | |
|---|---|
| 0 | the card's SPI data |
| 1 | SPI config: bit 0 the card not selected, bit 1 full speed, bit 2 16 bits, bit 3 auto-read |
| 3 | which 1 MB of the flash is seen at `0x200000` in the menu mode |
| 4 | the mode: 0 menu, 1 Genesis and 32X, 3 SSF (up to 7 MB); the menu always adds 8 when it starts a game |
| 7 | the CPLD's version |

**What is left:** mode 3 by itself. And a program that stays in the menu mode has the card, but sees only 1 MB of the flash
at a time (at `0x200000`) - not enough for a 32X game that wants its 4 MB in one piece.

`probe/`: runs as `EDMD/MDOS.BIN` (the cart loads it from the card into work RAM at every start; the cart is not changed).
It reads the card in the menu mode, then tries modes 1, 3 and 9. It writes no sector and no flash command.

**Never put the official MDOS.BIN on a clone**: owners report that it damages them. Keep the cart's own file safe.
