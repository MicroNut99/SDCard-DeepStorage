# blaster - RetroStage's Genesis / Sega Blaster

A flash cart with **no sdcard**: a game is written to it on a PC (RetroStage's RetroBlaster programmer). By its shop page 16 MB of ROM with the
SSF2 mapper above 4 MB, and 32 KB of save RAM with a battery. So it is not deep storage as the other carts here are. The
question is what it gives a 32X game, and whether a running game could use its flash chip as storage.

## Measured on a Blaster (30 Dec 2026, the owner's video of 02:12, run 5E72, one run; a Genesis with the 32X)

| | |
|---|---|
| **The cart on a 32X** | starts; the first 4 MB right |
| **Bank switching** | Sega's mapper (`0xA130F3`-`FF`), with RV = 1; with RV = 0 the write does not arrive. All seven windows move |
| **ROM** | **16 MB, banks 1-31 right for the 68000 and both SH2s**; bank 33 is bank 1 again |
| **Save RAM** | at `0x200001` while `0xA130F1` = 1: **32 KB, odd bytes** (`0x7FF0` and `0xFFF0` are the same byte, which is why the third of four marks reads `--`); the ROM is back with a 0. Over a power-off: not run yet |
| **The flash chip answers a running game** | ID `0001 227E 2221 2201`, CFI: AMD command set, 16 MB, a write buffer of 64 bytes, 128 blocks of 128 KB - a Spansion / Cypress S29GL128. After the reset command it reads as the ROM again. **Erasing or writing it from a game: not tried** |

So a game of up to 16 MB runs from it as a plain cartridge, with everything in ROM and nothing to load. And since the chip takes commands from
the console, a program could perhaps write the cart itself (from a Sega CD's disc, say): that needs a test of its own.

## The probe

    bash build.sh      -> out/BLASTER1.BIN, 16 MB (BANKS=16: 8 MB, BANKS=8: 4 MB)

**Run:** write it to the cart (it replaces what is there), 32X attached, no disc. About two minutes, one page, no buttons. Then switch
off, wait, switch on: the second run shows whether the battery kept the marks (with 32 KB of save RAM, at `@0000`, `@3FFA` and `@FFF0`).

| Line | Asks |
|---|---|
| `1 AS STARTED` | the first 4 MB, read by both SH2s |
| `WINDOW 1 = BANK 9`, `WITH RV = 0` | Sega's mapper (`0xA130F3`-`FF`, a byte each) with RV = 1, and whether a game could switch without RV |
| `WINDOWS 2-7`, `BANKS 1-31`, `BANK 33` | every window moves; all 16 MB for the 68000 and both SH2s; what lies above |
| `2 SAVE RAM` | `0x200001` by `0xA130F1`: four places read before any is written, a run count, which bytes of the word are there |
| `3 FLASH ID`, `CFI` | the chip's ID and its own description, asked by the 68000 through window 1. `NO ANSWER`: the board does not let a game's writes through |
| `4 THE ROM AFTERWARDS` | the first 4 MB again |

**How it is made safe:** the only flash commands in it ask or reset (`90`, `98`, `F0`, `FF`); no erase or program command is in `src/bl.c`. All three
CPUs run from RAM, every wait has a limit.

**Before the console:** in ares (its standard 32X board, 16 MB): DONE with and without a flash chip that answers (a test model, not in
the emulator's repository, which would have reported any erase or program command: none came), and the marks kept over a restart.

The start-up, the screen and the 68000's loop are [../writeprobe](../writeprobe/README.md)'s; Chilly Willy's start-up code under his licence
([LICENSE-ChillyWilly.md](../writeprobe/LICENSE-ChillyWilly.md)).
