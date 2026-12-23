# EverDrive-MD V3 and its clones

**Status: nothing proven on a console yet.** The probe below is ready; it has run on a PC only (an emulated 68000 with a
pretend cart: `probe/tools/bench.py`). Not a word here is a measurement.

The cart (a clone's board looked at, 22 Dec 2026): Altera MAX II EPM240 CPLD, 8 MB of NOR flash (the game is written into
it), 128 KB of battery SRAM, an SD socket, a 50 MHz clock. No MCU, no FPGA, no PSRAM: nothing to keep loaded data in.

The registers, as the cart's menu uses them (16-bit accesses): `0x80000` picks one, `0x80002` is its data, `0x80006` is not
0 while a byte is on its way.

| No. | |
|---|---|
| 0 | the card's SPI data |
| 1 | SPI config: bit 0 the card not selected, bit 1 full speed, bit 2 16 bits, bit 3 auto-read |
| 3 | which 1 MB of the flash is seen at `0x200000` in the menu mode |
| 4 | the mode: 0 menu, 1 Genesis and 32X, 3 SSF (up to 7 MB); the menu always adds 8 when it starts a game |
| 7 | the CPLD's version |

**The question:** the port lies inside the game's own ROM space, so it may be switched off in the game modes, or by that
bit 8. If it stays without bit 8, a program started in place of the menu can start a game with the card in reach.

`probe/`: runs as `EDMD/MDOS.BIN` (the cart loads it from the card into work RAM at every start; the cart is not changed).
It reads the card in the menu mode, then tries modes 1, 3 and 9. It writes no sector and no flash command.

**Never put the official MDOS.BIN on a clone**: owners report that it damages them. Keep the cart's own file safe.
